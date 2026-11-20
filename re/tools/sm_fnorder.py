"""StateMachineCtl.act / EffectManagers.act helper: function starts (int3-padded boundaries) of the
original and of the relinked image side by side, with sizes and a byte-identity mark, to see where
the emission order diverges.

Usage: python sm_fnorder.py [--image NAME] [lo hi]
"""
import os
import sys

import pefile


def starts(path):
    """Function starts of the first section: offset 0 and every non-int3 byte after an int3."""
    pe = pefile.PE(path)
    t = pe.sections[0]
    code = t.get_data()[:t.Misc_VirtualSize]
    base = 0x10000000 + t.VirtualAddress
    out = [0]
    for i in range(1, len(code)):
        if code[i - 1] == 0xCC and code[i] != 0xCC:
            out.append(i)
    res = []
    for k, s in enumerate(out):
        e = out[k + 1] if k + 1 < len(out) else len(code)
        b = code[s:e].rstrip(b'\xcc')
        res.append((base + s, b))
    return res


def main(argv):
    name = 'StateMachineCtl'
    if argv[:1] == ['--image']:
        name, argv = argv[1], argv[2:]
    lo = int(argv[0], 16) if argv else 0
    hi = int(argv[1], 16) if len(argv) > 1 else 0xffffffff
    a = starts(r'E:\SH3\vanilla\steam\%s.act' % name)
    b = starts(os.path.join(r'E:\SH3\build\relink', name.lower(), '%s.act' % name))
    # identify each of our functions by its first 12 non-relocated bytes and size
    sig = {}
    for va, code in a:
        sig.setdefault((len(code), code[:3]), []).append(va)
    n = max(len(a), len(b))
    for i in range(n):
        x = a[i] if i < len(a) else (0, b'')
        y = b[i] if i < len(b) else (0, b'')
        if not (lo <= x[0] < hi or lo <= y[0] < hi):
            continue
        same = 'same' if x[1] == y[1] else ('size' if len(x[1]) == len(y[1]) else '')
        cand = sig.get((len(y[1]), y[1][:3]), [])
        print('%08x %4x | %08x %4x %-4s  ours~orig %s' % (x[0], len(x[1]), y[0], len(y[1]), same,
                                                     ','.join('%x' % c for c in cand[:3])))


if __name__ == '__main__':
    main(sys.argv[1:])
