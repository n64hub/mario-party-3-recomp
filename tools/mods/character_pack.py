"""Install a character from a Mario Party 3 character pack made for a patched ROM (such as WolfGC64's Character
Modpack) as a character mod the recompilation loads (src/game/character_mods.cpp), without patching the game's file.

Usage: python -I tools/mods/character_pack.py --rom MP3.z64 --pack PACK --character "Rosalina over Peach"
           --out MODS [--id rosalina] [--name Rosalina]

PACK is the pack's archive (.rar or .zip, opened with the system's tar) or the folder it was extracted to. MODS is the
character_mods folder beside the recompilation's saves. The pack's files are read, never run.

Such a pack has a base patch, which turns the game's file into a "base ROM" whose file system and text are stored
uncompressed and whose character names sit in a table of fixed width, and for each character a patch of that base ROM
(the character's voices, name, text and computer item choices) and a mainfs folder of replacement models, motions and
pictures, directory/file as the game numbers them. This script applies both patches (tools/mods/vcdiff.py) and writes
what they change as the recompilation reads it:

- files/DIR/FILE: a file of the main file system, stored whole and uncompressed: the mainfs folder's, then any the
  character's patch changes.
- text/LANGUAGE/GROUP: a group of the game's text, uncompressed, LANGUAGE 0 to 5 in the game's order (Japanese,
  English, German, French, Italian, Spanish). GROUP.changed beside it lists the strings of it the character changes, as
  big-endian u16s, so that two characters in one match each keep their own.
- faces/DIR/FILE/FRAME: the character's face for a picture sheet all characters share (FACES), which the pack leaves
  as the game's and gives only as an emulator's texture replacement: its pixels as the game has them, RGBA5551.
- faces/DIR/FILE/sheet: the game's own sheet, uncompressed, that the faces go into.
- base.bin: what the base patch changes in the code's sections (a name table of fixed width, and the tables that point
  at it), records of a big-endian offset and length and then the bytes. Its changes to code are among them, and are no
  matter: the recompiled code does not read its own instructions.
- rom.bin: what the character's patch changes in the code's sections (its name, the computer players' item choices)
  and in the sound bank (its voice), records the same way, only the bytes it changes, so that two characters' changes
  side by side keep each other's.
- character.json: the character's name, the character it plays as (the one its patch is made "over") and where it
  came from.

A character's files are its author's: they stay in the mods folder and never go in this repository.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png  # noqa: E402
import vcdiff  # noqa: E402

# The game's file, as the decomp's marioparty3.yaml lays it out.
CODE_END = 0x557620  # the code's sections end here; the base patch blanks the block after
HEADER_END = 0x40  # the header's checksum changes with any patch
MAINFS = 0x557E20
TEXT = [0x1209850, 0x121CAA0, 0x12355C0, 0x124D440, 0x1261F90, 0x12765F0]
SOUND_BANK = (0x1A56870, 0x1EFD040)  # audio_sbf0
CHARACTERS = ["mario", "luigi", "peach", "yoshi", "wario", "dk", "waluigi", "daisy"]
# The sheets of all characters' faces: (dir, file), and by character the frame and the replacement's name, the checksum
# emulators know the game's own frame by. 24/8 the minigame results' (three each: plain, glad, sad), 77/16 and 31/4 one
# each, 28/2 the battle's.
FACES = {
    (24, 8): {0: ["96AE1B74", "CB3F3902", "1FE0E095"], 1: ["391D53B9", "DC4A73D7", "3A929B6D"],
              2: ["FFF975F6", "5B81D1E6", "CCAD4920"], 6: ["2361396C", "FC019730", "22F03AC8"]},
    (77, 16): {0: ["E7D1ACDF"], 1: ["C72EB589"], 2: ["C967DC36"], 6: ["2A8818B8"]},
    (31, 4): {0: ["B815AD43"], 1: ["C6B2099B"], 2: ["C189DE43"], 6: ["92265C86"]},
    (28, 2): {0: ["C26C9A16"], 1: ["752B90FD"], 2: ["1F940EF7"], 6: ["0B9C1A49"]},
}
# Portraits a pack drew closer than the game's own: the pack's round picture of the whole character to make them from, and
# how wide, of 32 pixels, the character is to be in the character select's portrait and in the one it changes to when
# picked. The smaller and the larger portrait (18 and 21) follow the first. None is one the pack already drew to size.
PORTRAITS = {
    "Toad over Mario": ((64, 5), 27, 28),
    "Game Guy over Mario": ((64, 5), 31, 32),
    "Red Baby Bowser over Luigi": ((64, 6), 30, 32),
    "Baby Bowser over Luigi": ((64, 6), 30, 32),
    "Battle T over Luigi": ((64, 6), 27, 28),
    "Rosalina over Peach": ((64, 7), None, 28),
}
SAME_GAP = 0  # only bytes that change: another character's changes may sit between


def u32(data, at):
    return struct.unpack(">I", data[at:at + 4])[0]


def file_system(rom, at):
    """{(dir, file): (offset of its data, size, compression)} of the main file system at at."""
    files = {}
    for d in range(u32(rom, at)):
        dir_at = at + u32(rom, at + 4 + 4 * d)
        for f in range(u32(rom, dir_at)):
            file_at = dir_at + u32(rom, dir_at + 4 + 4 * f)
            files[(d, f)] = (file_at + 8, u32(rom, file_at), u32(rom, file_at + 4))
    return files


def find_header(rom, like, start):
    """Where a table whose count and first offset are like's starts in rom, from start."""
    want = like[:8]
    at = rom.find(want, start)
    while at >= 0 and at % 4:
        at = rom.find(want, at + 1)
    if at < 0:
        raise ValueError("the base ROM is not laid out as expected")
    return at


def groups(rom, at):
    """A text block's groups: [(offset of data, size)], each uncompressed, as the base ROM stores them."""
    out = []
    for g in range(u32(rom, at)):
        group_at = at + u32(rom, at + 4 + 4 * g)
        if u32(rom, group_at + 4) != 0:
            raise ValueError("the base ROM's text is compressed, which is not expected")
        out.append((group_at + 8, u32(rom, group_at)))
    return out


def strings(group):
    """An uncompressed text group's strings, in order."""
    n = u32(group, 0)
    at = [u32(group, 4 + 4 * i) for i in range(n)] + [len(group)]
    return [group[a:b] for a, b in zip(at, at[1:])]


def changed_strings(old, new):
    a, b = strings(old), strings(new)
    if len(a) != len(b):
        raise ValueError("a text group's strings are not as many as the game's")
    return [i for i in range(len(a)) if a[i].rstrip(b"\0") != b[i].rstrip(b"\0")]


def portrait_files(character):
    """The portraits to make for a character of PORTRAITS: {(dir, file): (width, height, how wide the character is)}."""
    whole, wide, picked = PORTRAITS[character]
    n = whole[1] - 5
    files = {(20, 20 + n): (32, 32, picked)}
    if wide:
        files.update({(19, 54 + n): (32, 32, wide), (18, 45 + n): (20, 22, round(wide * 19 / 32)),
                      (21, 4 + n): (40, 40, round(wide * 40 / 32))})
    return files


def without_ring(source, w, h):
    """Take the one-coloured ring behind the character out of source, from its outer edge in."""
    def near(x, y):
        return [(x + i, y + j) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= x + i < w and 0 <= y + j < h]

    edge = [(x, y) for y in range(h) for x in range(w) if source[y][x]
            and (len(near(x, y)) < 4 or any(not source[b][a] for a, b in near(x, y)))]
    counts = {}
    for x, y in edge:
        counts[source[y][x]] = counts.get(source[y][x], 0) + 1
    ring = max(counts, key=counts.get)

    def is_ring(x, y):
        return source[y][x] and max(abs(a - b) for a, b in zip(source[y][x], ring)) == 0

    reach = [at for at in edge if is_ring(*at)]
    while reach:
        x, y = reach.pop()
        if source[y][x]:
            source[y][x] = None
            reach += [at for at in near(x, y) if is_ring(*at)]
    # What was blended into the ring stays behind as specks: only the largest piece is the character.
    left, pieces = {(x, y) for y in range(h) for x in range(w) if source[y][x]}, []
    while left:
        piece, reach = set(), [left.pop()]
        while reach:
            at = reach.pop()
            piece.add(at)
            for other in near(*at):
                if other in left:
                    left.remove(other)
                    reach.append(other)
        pieces.append(piece)
    for piece in sorted(pieces, key=len)[:-1]:
        for x, y in piece:
            source[y][x] = None


def fitted_portrait(picture, width, height, wide):
    """A width by height picture file with picture's character, wide pixels across, on black and standing on the lower
    edge. The ring behind the character is left out."""
    pixels_at, palette_at = u32(picture, 0x20), u32(picture, 12)
    w, h = struct.unpack(">2H", picture[0x24:0x28])

    def colour(x, y):
        c = struct.unpack(">H", picture[palette_at + 2 * picture[pixels_at + y * w + x]:][:2])[0]
        return (c >> 11, c >> 6 & 31, c >> 1 & 31) if c & 1 else None

    source = [[colour(x, y) for x in range(w)] for y in range(h)]
    without_ring(source, w, h)
    columns = [x for x in range(w) if any(row[x] for row in source)]
    rows = [y for y in range(h) if any(source[y])]
    left, across = columns[0], columns[-1] + 1 - columns[0]
    top, down = rows[0], rows[-1] + 1 - rows[0]
    scale = max(across / wide, down / (height - 1))
    side, above = (width - across / scale) / 2, height - down / scale
    fine = 4  # samples each way for each pixel
    out = []
    for y in range(height):
        for x in range(width):
            total, n = [0, 0, 0], fine * fine
            for j in range(fine):
                for i in range(fine):
                    sx = left + (x - side + (i + 0.5) / fine) * scale
                    sy = top + (y - above + (j + 0.5) / fine) * scale
                    if left <= sx < left + across and top <= sy < top + down:
                        c = source[int(sy)][int(sx)]
                        if c:
                            total = [a + b for a, b in zip(total, c)]
            out.append(tuple(round(t / n) for t in total))
    # The palette's size is a byte: the rarest colours become the nearest of the others.
    counts = {}
    for c in out:
        counts[c] = counts.get(c, 0) + 1
    ranked = sorted(counts, key=lambda c: (-counts[c], c))
    colours = sorted(ranked[:255])
    for c in ranked[255:]:
        nearest = min(colours, key=lambda k: sum((a - b) ** 2 for a, b in zip(k, c)))
        out = [nearest if o == c else o for o in out]
    index = {c: i for i, c in enumerate(colours)}
    data = bytes(index[c] for c in out)
    palette = b"".join(struct.pack(">H", r << 11 | g << 6 | b << 1 | 1) for r, g, b in colours)
    head = struct.pack(">4I4HBBH", 0x20, 0x2C, 0x2C, 0x2C + len(data), 1, 0, width, height, 0, 8, len(colours) << 8)
    return (head + b"\0" * 4 + struct.pack(">I4H", 0x2C, width, height, width // 2, height // 2) + data + palette)


def write_faces(folder, plays_as, sheets, out):
    """The faces of the pack's texture replacements, by sheet and frame; how many."""
    count = 0
    for (d, f), by_character in FACES.items():
        names = by_character.get(plays_as, [])
        frames = frame_sizes(sheets[(d, f)])
        for i, name in enumerate(names):
            path = find(folder, ".*#%s#.*[.]png" % name)
            if not path:
                continue
            w, h, pixels = png.read(path)
            frame = plays_as * len(names) + i
            if (w, h) != frames[frame]:
                fw, fh = frames[frame]  # one the pack made larger: shrunk to fit
                pixels = [pixels[(y * h // fh) * w + x * w // fw] for y in range(fh) for x in range(fw)]
            to = os.path.join(out, "faces", str(d), str(f))
            os.makedirs(to, exist_ok=True)
            with open(os.path.join(to, str(frame)), "wb") as file:
                file.write(b"".join(struct.pack(">H", (r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | (a > 127))
                                    for r, g, b, a in pixels))
            with open(os.path.join(to, "sheet"), "wb") as file:
                file.write(sheets[(d, f)])
            count += 1
    return count


def frame_sizes(sheet):
    """A picture file's frames' sizes."""
    return [struct.unpack(">2H", sheet[0x24 + 12 * i:0x28 + 12 * i]) for i in range((u32(sheet, 4) - 0x20) // 12)]


def changes(a, b, start, end, to):
    """Records (offset in the game's file, bytes) where b differs from a in start..end; to maps an offset there."""
    out, run = [], None
    step = 4096
    for block in range(start, end, step):
        stop = min(block + step, end)
        if a[block:stop] == b[block:stop]:
            continue
        for i in range(block, stop):
            if a[i] != b[i]:
                if run and i - run[1] <= SAME_GAP:
                    run[1] = i + 1
                else:
                    if run:
                        out.append(run)
                    run = [i, i + 1]
    if run:
        out.append(run)
    return [(to(s), b[s:e]) for s, e in out]


def open_pack(pack, work):
    if os.path.isdir(pack):
        return pack
    # Windows' own tar (bsdtar) reads .rar and .zip; it only writes files out.
    tar = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "tar.exe")
    subprocess.run([tar if os.path.exists(tar) else "tar", "-xf", pack, "-C", work], check=True)
    return work


def find(root, pattern, folders=False):
    for path, dirs, files in os.walk(root):
        for name in (dirs if folders else files):
            if re.fullmatch(pattern, name, re.IGNORECASE):
                return os.path.join(path, name)
    return None


# What a character's patch calls it in the game, where that is not the name its skin has here.
NAMED = {"Red Baby Bowser over Luigi": "B Bowser R"}


def renamed(made, old, new):
    """The ROM with the character called NEW in the name table and the text, in the room OLD has there."""
    if len(new) > len(old):
        sys.exit("%s is longer than %s, the name it takes the place of" % (new, old))
    for was, now in ((old, new), (old.upper(), new.upper())):
        was, now = was.encode("ascii"), now.encode("ascii")
        spare = len(was) - len(now)
        # A name that ends its string is filled up with zeros as the game's are, one inside a sentence with spaces.
        made = made.replace(was + b"\0", now + b"\0" * (spare + 1)).replace(was, now + b" " * spare)
    return made


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--rom", required=True)
    p.add_argument("--pack", required=True)
    p.add_argument("--character", required=True, help='the pack\'s folder for it, such as "Rosalina over Peach"')
    p.add_argument("--out", required=True)
    p.add_argument("--id")
    p.add_argument("--name")
    p.add_argument("--source", default="", help="where the pack came from, kept in character.json")
    a = p.parse_args()

    match = re.fullmatch(r"(.+?) over (\w+)", a.character)
    if not match or match.group(2).lower() not in CHARACTERS:
        sys.exit('--character is the pack\'s folder for it, "NAME over CHARACTER"')
    name = a.name or match.group(1)
    plays_as = CHARACTERS.index(match.group(2).lower())
    ident = a.id or re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_")

    with open(a.rom, "rb") as f:
        rom = f.read()
    if rom[:4] != b"\x80\x37\x12\x40" or rom[0x3B:0x3F] != b"NMVE":
        sys.exit("--rom is not Mario Party 3 (USA) in .z64 order")

    with tempfile.TemporaryDirectory() as work:
        root = open_pack(a.pack, work)
        base_patch = find(root, r".*base patch\.xdelta")
        folder = find(root, re.escape(a.character), folders=True)
        if not base_patch or not folder:
            sys.exit("the pack has no base patch or no folder " + a.character)
        own_patch = find(folder, r".*\.xdelta")
        with open(base_patch, "rb") as f:
            base = vcdiff.decode(rom, f.read())
        with open(own_patch, "rb") as f:
            made = vcdiff.decode(base, f.read())
        if a.character in NAMED:
            made = renamed(bytes(made), NAMED[a.character], name)

        out = os.path.join(a.out, ident)
        if os.path.isdir(out):
            shutil.rmtree(out)
        os.makedirs(out)

        # The game's own file: the code's sections, where base and original share offsets, and the sound bank, which
        # the base ROM stores unchanged somewhere else.
        # The base patch's changes first, the same for every character, then the character's own over them.
        base_records = changes(rom, base, HEADER_END, CODE_END, lambda x: x)
        with open(os.path.join(out, "base.bin"), "wb") as f:
            for at, data in base_records:
                f.write(struct.pack(">II", at, len(data)) + data)
        records = changes(base, made, HEADER_END, CODE_END, lambda x: x)
        bank_length = SOUND_BANK[1] - SOUND_BANK[0]
        bank = base.find(rom[SOUND_BANK[0]:SOUND_BANK[0] + 64])
        if bank < 0 or base[bank:bank + bank_length] != rom[SOUND_BANK[0]:SOUND_BANK[1]]:
            sys.exit("the base ROM's sound bank is not the game's")
        records += changes(base, made, bank, bank + bank_length, lambda x: x - bank + SOUND_BANK[0])
        with open(os.path.join(out, "rom.bin"), "wb") as f:
            for at, data in records:
                f.write(struct.pack(">II", at, len(data)) + data)

        # The main file system's files the patch changes, then the mainfs folder's.
        original = file_system(rom, MAINFS)
        base_fs = find_header(base, rom[MAINFS:MAINFS + 8], CODE_END)
        base_files, made_files = file_system(base, base_fs), file_system(made, base_fs)
        written = {}
        for key, (at, size, comp) in made_files.items():
            if comp != 0:
                sys.exit("the base ROM's files are compressed, which is not expected")
            b_at, b_size, _ = base_files[key]
            if made[at:at + size] != base[b_at:b_at + b_size]:
                written[key] = made[at:at + size]
        mainfs = os.path.join(folder, "mainfs")
        skipped = []
        for d in sorted(os.listdir(mainfs), key=lambda s: (not s.isdigit(), s)):
            if not d.isdigit():
                continue
            for name_ in os.listdir(os.path.join(mainfs, d)):
                number = re.match(r"(\d+)(\.\w+)?$", name_)
                if not number:
                    continue  # desktop.ini and folder icons
                key = (int(d), int(number.group(1)))
                if key not in original:
                    skipped.append(key)  # no such file in the game: nothing reads it
                    continue
                with open(os.path.join(mainfs, d, name_), "rb") as f:
                    written[key] = f.read()
        if a.character in PORTRAITS:
            whole = written[PORTRAITS[a.character][0]]
            for key, size in portrait_files(a.character).items():
                written[key] = fitted_portrait(whole, *size)
        for (d, f_), data in written.items():
            os.makedirs(os.path.join(out, "files", str(d)), exist_ok=True)
            with open(os.path.join(out, "files", str(d), str(f_)), "wb") as f:
                f.write(data)

        faces = write_faces(folder, plays_as, {k: base[at:at + size] for k, (at, size, _) in base_files.items()
                                               if k in FACES}, out)

        # The text groups the patch changes, by language.
        text_written = 0
        at = max(at + size for at, size, _ in base_files.values())  # the text follows the file system
        for language, start in enumerate(TEXT):
            at = find_header(base, rom[start:start + 8], at)
            for g, ((b_at, b_size), (m_at, m_size)) in enumerate(zip(groups(base, at), groups(made, at))):
                if base[b_at:b_at + b_size] != made[m_at:m_at + m_size]:
                    os.makedirs(os.path.join(out, "text", str(language)), exist_ok=True)
                    with open(os.path.join(out, "text", str(language), str(g)), "wb") as f:
                        f.write(made[m_at:m_at + m_size])
                    which = changed_strings(base[b_at:b_at + b_size], made[m_at:m_at + m_size])
                    with open(os.path.join(out, "text", str(language), str(g) + ".changed"), "wb") as f:
                        f.write(struct.pack(">%dH" % len(which), *which))
                    text_written += 1
            at += 8

        with open(os.path.join(out, "character.json"), "w", encoding="utf-8") as f:
            json.dump({"name": name, "plays_as": plays_as, "from": a.character, "source": a.source}, f, indent=2)

    print("%s: %d files, %d faces, %d text groups, %d changes to the game's file (%d bytes) in %s" % (
        name, len(written), faces, text_written, len(records), sum(len(d) for _, d in records), out))
    if skipped:
        print("skipped, not in the game:", ", ".join("%d/%d" % k for k in skipped))


if __name__ == "__main__":
    main()
