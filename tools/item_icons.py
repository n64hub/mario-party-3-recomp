"""Draw the party items' pictures (patches/party_items.c) into patches/party_item_icons.h.

Usage: python -I tools/item_icons.py [--preview out.png]

Every picture is drawn for the project from plain shapes, and nothing in one comes from the game. Each item has a large
one, 24 wide, and a small one, 16 wide, both from one drawing: a function that gives the colour at a point of it, its
middle at 0, 0, x to the right and y down, or None outside it. What is drawn is given a dark edge. A picture is
written as the game's own picture file, which func_80055810_main reads: a header of 0x2C bytes, a byte for each pixel,
then the palette, RGBA 5551.
"""
import argparse
import math
import multiprocessing
import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FINE = 6  # samples a pixel, each way
AROUND = [(math.cos(i * math.pi / 8), math.sin(i * math.pi / 8)) for i in range(16)]


def to_segment(x, y, a, b):
    ax, ay, bx, by = *a, *b
    t = max(0, min(1, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)))
    return math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay))


def to_path(x, y, points):
    return min(to_segment(x, y, a, b) for a, b in zip(points, points[1:]))


def turn(x, y, degrees):
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return x * c - y * s, x * s + y * c


def blend(a, b, t):
    t = max(0, min(1, t))
    return tuple(int(p + (q - p) * t) for p, q in zip(a, b))


def in_polygon(x, y, points):
    inside = False
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            inside = not inside
    return inside


# An orange mushroom with two arrow heads that run to the right, and the wind behind it.
def dash_mushroom(x, y):
    for line, start in ((-5.0, -10.6), (-1.0, -11.4), (5.6, -9.6)):
        if abs(y - line) < 0.75 and start < x < start + 4:
            return (255, 244, 170)
    x -= 1.2
    if (x / 9.0) ** 2 + ((y - 0.6) / 9.6) ** 2 < 1 and y < 1.6:
        for tip in (-0.2, 4.6):
            if abs(abs(y + 4.0) - (tip - x) * 0.85) < 1.45 and tip - 4 < x < tip + 0.6 and abs(y + 4.0) < 3.6:
                return (255, 255, 255)
        return blend((255, 190, 60), (226, 84, 16), (y + 9 + x * 0.5) / 11)
    if 1.6 <= y < 9.4 and abs(x) < 4.6 + math.sin((y - 1.6) / 7.8 * math.pi) * 0.9:
        return blend((255, 240, 206), (222, 176, 122), (x + 2) / 6)
    return None


# A golden flower: a fire flower's shape in gold, with eyes.
def gold_flower(x, y):
    v = y + 3.0
    if abs(x) < 1.1 and 3 < y < 11.2:
        return (46, 170, 60)
    for side in (1, -1):
        u, w = turn(x * side - 3.8, y - 8.6, 28)
        if (u / 3.6) ** 2 + (w / 1.6) ** 2 < 1:
            return (126, 232, 90) if w < 0 else (32, 140, 52)
    if (x / 10.4) ** 2 + (v / 6.6) ** 2 < 1:
        if (x / 6.2) ** 2 + (v / 3.6) ** 2 < 1:
            if abs(abs(x) - 1.8) < 0.7 and abs(v) < 1.8:
                return (40, 24, 10)
            return (255, 252, 214)
        return blend((255, 236, 96), (226, 150, 16), (v + 6.6) / 13.2)
    return None


# A green pipe with its dark mouth.
def warp_pipe(x, y):
    if (x / 8.4) ** 2 + ((y + 7.2) / 2.5) ** 2 < 1:
        return (6, 40, 20)
    in_rim = abs(x) < 10.2 and -7.2 < y < -1.0 or (x / 10.2) ** 2 + ((y + 7.2) / 3.6) ** 2 < 1
    in_rim = in_rim or y >= -1.0 and (x / 10.2) ** 2 + ((y + 1.0) / 1.6) ** 2 < 1
    in_body = abs(x) < 7.8 and -1 < y < 9.4 or y >= 9.4 and (x / 7.8) ** 2 + ((y - 9.4) / 1.6) ** 2 < 1
    if not in_rim and not in_body:
        return None
    if not in_rim and y < 1.9:
        return (10, 84, 34)  # the rim's shadow
    across = (x + (10.2 if in_rim else 7.8)) / (20.4 if in_rim else 15.6)
    if 0.14 < across < 0.3:
        return (206, 255, 170)
    return blend((110, 226, 84), (12, 112, 42), (across - 0.2) / 0.8)


# A purple block seen from a corner, with two arrows that change places.
def super_warp_block(x, y):
    left, right, top, bottom = -9.0, 6.2, -5.4, 9.8
    if top - 4.4 < y <= top and left + (top - y) * 0.8 < x < right + (top - y) * 0.8:
        return (232, 176, 255)
    if right <= x < right + 3.5 and top - (x - right) / 0.8 < y < bottom - (x - right) / 0.8:
        return (92, 22, 138)
    if not (left < x < right and top < y < bottom):
        return None
    u, v = x - (left + right) / 2, y - (top + bottom) / 2
    for way in (1, -1):
        p, q = u * way, v * way + 2.8
        if -5 < p < 1.6 and abs(q) < 1.05 or 1.2 <= p < 5.4 and abs(q) < (5.4 - p) * 0.75:
            return (255, 244, 120) if way > 0 else (128, 246, 255)
    if min(x - left, y - top) < 1.1:
        return (206, 120, 250)
    if min(right - x, bottom - y) < 1.1:
        return (94, 24, 142)
    return blend((170, 66, 226), (124, 34, 184), (v + 7) / 14)


def digit_path(u, v, digit):
    paths = {
        1: [[(-0.8, -1.8), (0.4, -2.6), (0.4, 2.6)]],
        2: [[(-1.6, -1.4), (-0.6, -2.6), (1.0, -2.4), (1.4, -1.0), (-1.6, 2.6), (1.8, 2.6)]],
        3: [[(-1.6, -2.4), (1.4, -2.4), (-0.2, -0.2), (1.4, 0.8), (0.8, 2.4), (-1.6, 2.2)]],
    }
    return min(to_path(u, v, path) for path in paths[digit])


# A gold block with white number faces: 1 at the front, 2 at the side, 3 on top.
def custom_dice_block(x, y):
    faces = [
        (in_polygon(x, y, [(-9.6, -3.6), (2.0, -3.6), (2.0, 10.0), (-9.6, 10.0)]), (-3.8, 3.2), 1),
        (in_polygon(x, y, [(3.4, -4.4), (9.8, -9.0), (9.8, 4.4), (3.4, 9.2)]), (6.6, 0.2), 2),
        (in_polygon(x, y, [(-8.6, -5.0), (-2.4, -10.6), (8.4, -10.6), (2.6, -5.0)]), (0.0, -7.8), 3),
    ]
    whole = in_polygon(x, y, [(-11.0, -3.6), (-3.0, -11.8), (11.4, -11.8), (11.4, 4.8), (3.0, 11.4), (-11.0, 11.4)])
    if not whole:
        return None
    for inside, (cx, cy), digit in faces:
        if inside:
            u, v = x - cx, y - cy
            if digit == 3:
                v *= 1.8
            if digit == 2:
                v -= u * -0.7
            if digit_path(u, v, digit) < (0.9 if digit != 3 else 1.2):
                return (30, 90, 200)
            return blend((250, 254, 255), (176, 220, 250), (x + y + 20) / 40)
    sparkle = (int(x * 3) * 7 + int(y * 3) * 13) % 11 == 0
    return (255, 250, 200) if sparkle else blend((255, 214, 60), (196, 120, 0), (x + y + 20) / 40)


ITEMS = [dash_mushroom, gold_flower, warp_pipe, super_warp_block, custom_dice_block]
EDGE = (38, 10, 70)


def draw(item, size, edge):
    scale = 24 / size
    rows = []
    for py in range(size):
        row = []
        for px in range(size):
            found = []
            for i in range(FINE):
                for j in range(FINE):
                    x = ((px + (i + 0.5) / FINE) - size / 2) * scale
                    y = ((py + (j + 0.5) / FINE) - size / 2) * scale
                    c = item(x, y)
                    if c is None and any(item(x + edge * dx, y + edge * dy) for dx, dy in AROUND):
                        c = EDGE
                    if c:
                        found.append(c)
            row.append(tuple(sum(c[k] for c in found) // len(found) >> 3 for k in range(3))
                       if len(found) * 2 >= FINE * FINE else None)
        rows.append(row)
    return rows


def picture(rows):
    size = len(rows)
    palette = [None] + sorted({c for row in rows for c in row if c})
    if len(palette) > 256:
        raise SystemExit("more than 255 colours in a picture")
    end = 0x2C + size * size
    head = struct.pack(">4I2H2H2HI", 0x20, 0x2C, 0x2C, end, 1, 0, size, size, 8, len(palette) << 8, 0)
    head += struct.pack(">I4H", 0x2C, size, size, size // 2, size // 2)
    data = head + bytes(palette.index(c) for row in rows for c in row)
    data += b"".join(struct.pack(">H", c[0] << 11 | c[1] << 6 | c[2] << 1 | 1 if c else 0) for c in palette)
    return data + bytes(-len(data) % 4)


def preview(path, pictures):
    zoom = 8
    cell = 24 * zoom
    raw = bytearray()
    for y in range(cell):
        raw += b"\0"
        for p in pictures:
            for x in range(len(p) * zoom):
                c = p[y // zoom][x // zoom] if y // zoom < len(p) else None
                raw += bytes(v << 3 for v in c) if c else b"\x5a\x5a\x96"
    wide = sum(len(p) for p in pictures) * zoom

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", wide, cell, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(raw))) + chunk(b"IEND", b""))


def both(item):
    return item.__name__, draw(item, 24, 1.0), draw(item, 16, 1.3)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--preview", help="a PNG to see the pictures in")
    args = parser.parse_args()
    with multiprocessing.Pool(min(8, os.cpu_count() or 1)) as pool:
        drawn = pool.map(both, ITEMS, chunksize=1)
    if args.preview:
        preview(args.preview, [p for _, large, small in drawn for p in (large, small)])
    with open(os.path.join(ROOT, "patches", "party_item_icons.h"), "w", newline="\n") as f:
        f.write("// Written by tools/item_icons.py, which draws the pictures: change them there.\n")
        for name, large, small in drawn:
            for kind, rows in (("large", large), ("small", small)):
                data = picture(rows)
                words = struct.unpack(f">{len(data) // 4}I", data)
                f.write(f"\nstatic const u32 {name}_{kind}[] = {{\n")
                for i in range(0, len(words), 8):
                    f.write("    " + " ".join(f"0x{w:08X}," for w in words[i:i + 8]) + "\n")
                f.write("};\n")


if __name__ == "__main__":
    main()
