"""Dump the Rich header (comp.id -> count) of one or two PE files.

Usage: richdump.py <pe> [<pe2>]   (with two files, prints a side-by-side diff)
prodid 1 = Import (import objects), 19/25 etc. = Implib versions; build = low word.
"""
import struct
import sys


def rich(path):
    """{(prodid, build): count} of a PE file's Rich header ({} when there is none)."""
    data = open(path, 'rb').read()
    end = data.find(b'Rich', 0x80, 0x400)
    if end < 0:
        return {}
    key = struct.unpack_from('<I', data, end + 4)[0]
    start = data.find(struct.pack('<I', 0x536E6144 ^ key), 0x80, end)  # 'DanS'
    out = {}
    for off in range(start + 16, end, 8):
        cid, cnt = struct.unpack_from('<II', data, off)
        cid ^= key
        cnt ^= key
        out[(cid >> 16, cid & 0xffff)] = cnt
    return out


def main(argv):
    a = rich(argv[0])
    b = rich(argv[1]) if len(argv) > 1 else None
    for k in sorted(set(a) | set(b or {})):
        line = 'prodid %3d build %5d : %4d' % (k[0], k[1], a.get(k, 0))
        if b is not None:
            line += '   vs %4d%s' % (b.get(k, 0), '' if a.get(k, 0) == b.get(k, 0) else '   <--')
        print(line)


if __name__ == '__main__':
    main(sys.argv[1:])
