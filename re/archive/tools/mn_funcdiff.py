r"""MessageNet.dll relink: differing bytes per function of our map (.text), with the
original address of the same symbol when the annotation is known.

  mn_funcdiff.py [build dir] [--lo 0x.. --hi 0x..]
"""
import os
import re
import sys

ORIG = r'E:\SH3\GWX\MessageNet.dll'


def mapsyms(path):
    out = []
    for l in open(path, encoding='latin1'):
        m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+[fi ]*\s*(\S+)', l)
        if m:
            out.append((int(m.group(3), 16), m.group(2), m.group(4)))
    out.sort()
    return out


def main(argv):
    d = argv[0] if argv and not argv[0].startswith('--') else r'E:\SH3\build\relink\messagenet'
    lo = int(argv[argv.index('--lo') + 1], 16) if '--lo' in argv else 0x10001000
    hi = int(argv[argv.index('--hi') + 1], 16) if '--hi' in argv else 0x10007000
    a = open(ORIG, 'rb').read()
    b = open(os.path.join(d, 'MessageNet.dll'), 'rb').read()
    syms = mapsyms(os.path.join(d, 'MessageNet.map'))
    for i, (va, name, obj) in enumerate(syms):
        end = syms[i + 1][0] if i + 1 < len(syms) else va + 0x10
        if va < lo or va >= hi:
            continue
        off = va - 0x10000000 - 0x1000 + 0x1000
        n = sum(1 for k in range(off, end - 0x10000000) if a[k] != b[k])
        print('%08x %5x %4d %-18s %s' % (va, end - va, n, obj[:18], name[:90]))


if __name__ == '__main__':
    main(sys.argv[1:])
