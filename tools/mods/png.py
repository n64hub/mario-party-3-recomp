"""Read a PNG with the standard library alone: read(path) gives (width, height, [(r, g, b, a), ...] row by row)."""
import struct
import zlib

CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}


def read(path):
    with open(path, "rb") as f:
        return parse(f.read(), path)


def parse(data, path="its data"):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG: " + path)
    at, packed, palette, alpha = 8, b"", b"", b""
    while at + 8 <= len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + size]
        at += 12 + size
        if kind == b"IHDR":
            w, h, depth, colour, _, _, interlaced = struct.unpack(">2I5B", body)
        elif kind == b"PLTE":
            palette = body
        elif kind == b"tRNS":
            alpha = body
        elif kind == b"IDAT":
            packed += body
    if interlaced or (depth != 8 and colour != 3):
        raise ValueError("a kind of PNG this does not read: " + path)
    channels = CHANNELS[colour]
    stride, step = (w * channels * depth + 7) // 8, max(1, channels * depth // 8)
    raw, before, pixels = zlib.decompress(packed), bytearray(stride), []
    for y in range(h):
        kind = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - step] if i >= step else 0
            b, c = before[i], before[i - step] if i >= step else 0
            if kind == 1:
                line[i] = (line[i] + a) & 255
            elif kind == 2:
                line[i] = (line[i] + b) & 255
            elif kind == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif kind == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        before = line
        for x in range(w):
            if colour == 3:
                v = (line[x * depth // 8] >> (8 - depth - (x * depth) % 8)) & ((1 << depth) - 1)
                pixels.append((*palette[3 * v:3 * v + 3], alpha[v] if v < len(alpha) else 255))
            else:
                p = line[x * channels:(x + 1) * channels]
                grey = channels < 3
                pixels.append((p[0], p[0] if grey else p[1], p[0] if grey else p[2],
                               255 if channels in (1, 3) else p[-1]))
    return w, h, pixels
