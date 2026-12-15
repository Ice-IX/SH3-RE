r"""FileManager.dll relink: differing bytes per section / per original .text object range.

  fm_residue.py [image]      (default FileManager.dll of fm_icf.BUILD: a fresh private relink,
                              or $FM_ICF_BUILD)

Compares with the Steam original byte by byte (same file size required) and prints the
count per PE section (headers before the first section) and, inside .text, per object range
of TU_MAP.md (fm_icf.RANGES), plus the first differing address of each range.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm_icf  # noqa: E402

ORIG = r'E:\SH3\vanilla\steam\FileManager.dll'
OURS = os.path.join(fm_icf.BUILD, 'FileManager.dll')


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
    if len(a) != len(b):
        print('size differs: %d vs %d' % (len(a), len(b)))
    secs = sections(a)
    diff = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
    total = {}
    ranges = {}
    first = {}
    for i in diff:
        where = 'headers'
        for name, va, ro, rs in secs:
            if ro <= i < ro + rs:
                where = name
                if name == '.text':
                    v = 0x10000000 + va + i - ro
                    r = fm_icf.obj_of_addr(v)
                    ranges[r] = ranges.get(r, 0) + 1
                    first.setdefault(r, v)
        total[where] = total.get(where, 0) + 1
    print('%d differing bytes' % len(diff))
    for k, v in total.items():
        print('  %-8s %6d' % (k, v))
    for _, lo, hi in fm_icf.RANGES:
        pass
    for n, lo, hi in fm_icf.RANGES + [('?', 0, 0)]:
        if n in ranges:
            print('    .text %-13s %6d  first at %08x' % (n, ranges[n], first[n]))


if __name__ == '__main__':
    main(sys.argv[1:])
