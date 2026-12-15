"""Find 32-bit absolute references to addresses (or ranges) in sh3.exe.vanilla.

Usage: sh3_xref32.py ADDR[-END] ...   (hex; END exclusive)
Scans .text/.rdata/.data for little-endian dwords equal to (or within) the target(s)
and prints the referencing address (a raw scan: data that happens to match shows too).
"""
import struct
import sys

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'


def load():
    sys.path.insert(0, r'E:\SH3\re\tools')
    from image import Image
    return Image(IMAGE)


def scan(img, lo, hi):
    out = []
    for name, va, vsize, raw, rsize in img.sections:
        if name == '.rsrc':
            continue
        data = img.raw[raw:raw + min(vsize, rsize)]
        for i in range(0, len(data) - 3):
            v = struct.unpack_from('<I', data, i)[0]
            if lo <= v < hi:
                out.append((va + i, v))
    return out


def main(argv):
    img = load()
    for a in argv:
        lo, _, hi = a.partition('-')
        lo = int(lo, 16)
        hi = int(hi, 16) if hi else lo + 1
        for site, v in scan(img, lo, hi):
            print('%08x -> %08x' % (site, v))


if __name__ == '__main__':
    main(sys.argv[1:])
