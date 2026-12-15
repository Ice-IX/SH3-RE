r"""MessageNet.dll relink: differing bytes per section and per original .text object range.

  mn_residue.py [image]      (default build\relink\messagenet\MessageNet.dll)
"""
import os
import struct
import sys

ORIG = r'E:\SH3\GWX\MessageNet.dll'
OURS = r'E:\SH3\build\relink\messagenet\MessageNet.dll'
RANGES = [('MessageNet', 0x10001000, 0x100016b0), ('IDManager', 0x100016b0, 0x10002cc0),
          ('Message', 0x10002cc0, 0x10005940), ('DefaultIDMgr', 0x10005940, 0x10005ac0),
          ('StdAfx', 0x10005ac0, 0x10005d10), ('CRT', 0x10005d10, 0x10007000)]


def sections(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    so = struct.unpack_from('<H', d, pe + 20)[0]
    out = []
    for i in range(n):
        name, vs, va, rs, ro = struct.unpack_from('<8sIIII', d, pe + 24 + so + 40 * i)
        out.append((name.rstrip(b'\0').decode(), va, ro, rs))
    return out


def main(argv):
    a = open(ORIG, 'rb').read()
    b = open(argv[0] if argv else OURS, 'rb').read()
    secs = sections(a)
    diff = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
    total, ranges, first = {}, {}, {}
    for i in diff:
        where = 'headers'
        for name, va, ro, rs in secs:
            if ro <= i < ro + rs:
                where = name
                v = 0x10000000 + va + i - ro
                if name == '.text':
                    r = next((n for n, lo, hi in RANGES if lo <= v < hi), '?')
                    ranges[r] = ranges.get(r, 0) + 1
                    first.setdefault(r, v)
                else:
                    first.setdefault(name, v)
        total[where] = total.get(where, 0) + 1
    print('%d differing bytes' % len(diff))
    for k, v in total.items():
        print('  %-8s %6d  first %s' % (k, v, hex(first[k]) if k in first else ''))
    for n, lo, hi in RANGES:
        if n in ranges:
            print('    .text %-13s %6d  first at %08x' % (n, ranges[n], first[n]))


if __name__ == '__main__':
    main(sys.argv[1:])
