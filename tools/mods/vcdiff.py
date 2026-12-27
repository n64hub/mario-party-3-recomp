"""Apply a VCDIFF patch (RFC 3284), the format xdelta3 and Delta Patcher write, without either program.

Usage: python -I tools/mods/vcdiff.py source patch out

Only what those tools write is read: the default code table, and no secondary compressor or xdelta3's LZMA one
(tools/mods/character_pack.py uses decode()). A window's checksum, which xdelta3 adds and Delta
Patcher does not, is checked where there is one.
"""
import lzma
import sys
import zlib

VCD_SOURCE, VCD_TARGET, VCD_ADLER32 = 0x01, 0x02, 0x04
NOOP, ADD, RUN, COPY = 0, 1, 2, 3
NEAR, SAME = 4, 3
LZMA = 2  # xdelta3's number for its secondary compressor


def code_table():
    """RFC 3284's default code table, section 5.6: 256 entries of two instructions, each (type, size, mode)."""
    table = [((RUN, 0, 0), (NOOP, 0, 0))]
    table += [((ADD, size, 0), (NOOP, 0, 0)) for size in [0] + list(range(1, 18))]
    for mode in range(9):
        table.append(((COPY, 0, mode), (NOOP, 0, 0)))
        table += [((COPY, size, mode), (NOOP, 0, 0)) for size in range(4, 19)]
    for mode in range(6):
        for add in range(1, 5):
            table += [((ADD, add, 0), (COPY, size, mode)) for size in range(4, 7)]
    for mode in range(6, 9):
        table += [((ADD, add, 0), (COPY, 4, mode)) for add in range(1, 5)]
    table += [((COPY, 4, mode), (ADD, 1, 0)) for mode in range(9)]
    assert len(table) == 256
    return table


TABLE = code_table()


class Reader:
    def __init__(self, data, at=0):
        self.data, self.at = data, at

    def byte(self):
        self.at += 1
        return self.data[self.at - 1]

    def number(self):
        value = 0
        while True:
            b = self.byte()
            value = (value << 7) | (b & 0x7F)
            if not b & 0x80:
                return value

    def take(self, n):
        self.at += n
        return self.data[self.at - n:self.at]


def decode(source, patch):
    """The target that patch makes from source, both bytes."""
    r = Reader(patch)
    if r.take(4) != b"\xd6\xc3\xc4\x00":
        raise ValueError("not a VCDIFF patch")
    header = r.byte()
    if header & 0x01 and r.byte() != LZMA:
        raise ValueError("the patch uses a secondary compressor other than LZMA, which is not supported")
    # One stream for each kind of section (data, instructions, addresses), going on from window to window.
    streams = [lzma.LZMADecompressor() for _ in range(3)]

    def section(kind, raw, compressed):
        if not compressed & (1 << kind):
            return Reader(raw)
        packed = Reader(raw)
        size = packed.number()
        plain = streams[kind].decompress(raw[packed.at:])
        if len(plain) != size:
            raise ValueError("a compressed section decoded to the wrong length")
        return Reader(plain)

    if header & 0x02:
        raise ValueError("the patch uses its own code table, which is not supported")
    if header & 0x04:
        r.take(r.number())  # the application's header, a note such as "Created with Delta Patcher."
    out = bytearray()
    while r.at < len(patch):
        indicator = r.byte()
        if indicator & (VCD_SOURCE | VCD_TARGET):
            length, position = r.number(), r.number()
            if indicator & VCD_SOURCE:
                segment = source[position:position + length]
            else:
                segment = bytes(out[position:position + length])
        else:
            segment = b""
        r.number()  # the delta's length
        target_length = r.number()
        compressed = r.byte()
        data_length, inst_length, addr_length = r.number(), r.number(), r.number()
        if indicator & VCD_ADLER32:
            checksum = int.from_bytes(r.take(4), "big")
        data = section(0, r.take(data_length), compressed)
        inst = section(1, r.take(inst_length), compressed)
        addr = section(2, r.take(addr_length), compressed)
        window = bytearray()
        near, near_next, same = [0] * NEAR, 0, [0] * (SAME * 256)

        def address(here, mode):
            nonlocal near_next
            if mode == 0:
                a = addr.number()
            elif mode == 1:
                a = here - addr.number()
            elif mode < 2 + NEAR:
                a = near[mode - 2] + addr.number()
            else:
                a = same[(mode - 2 - NEAR) * 256 + addr.byte()]
            near[near_next] = a
            near_next = (near_next + 1) % NEAR
            same[a % (SAME * 256)] = a
            return a

        while inst.at < len(inst.data):
            for kind, size, mode in TABLE[inst.byte()]:
                if kind == NOOP:
                    continue
                if size == 0:
                    size = inst.number()
                if kind == ADD:
                    window += data.take(size)
                elif kind == RUN:
                    window += bytes([data.byte()]) * size
                else:
                    here = len(segment) + len(window)
                    a = address(here, mode)
                    if a + size <= len(segment):
                        window += segment[a:a + size]
                        continue
                    for i in range(size):  # a copy may overlap what it writes, byte by byte
                        p = a + i
                        window.append(segment[p] if p < len(segment) else window[p - len(segment)])
        if len(window) != target_length:
            raise ValueError("a window decoded to the wrong length")
        if indicator & VCD_ADLER32 and zlib.adler32(window) != checksum:
            raise ValueError("a window's checksum differs: the source is not the file the patch is for")
        out += window
    return bytes(out)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        source = f.read()
    with open(sys.argv[2], "rb") as f:
        patch = f.read()
    with open(sys.argv[3], "wb") as f:
        f.write(decode(source, patch))


if __name__ == "__main__":
    main()
