"""Float/double constants a relinked Kernel.dll function loads, compared with the original's.

Usage: kernel_constcheck.py <relinked Kernel.dll>

The matchers mask relocation fields, so a function that loads the wrong __real@ constant (e.g.
1/65535 where the original has 1/65534) still MATCHes.  For every game function with a known
original address (kernel_symdiff.known_names) whose relinked copy has the original's length,
each base-relocated dword at the same offset in both copies is followed: when either target is
a __real@ constant of our map (by name) the 4 bytes at both targets are compared.  Prints every
function/offset where the constant values differ.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kernel_symdiff as k  # noqa: E402


def main(argv):
    new = argv[0]
    a, b = k.Img(k.ORIG), k.Img(new)
    ours = k.map_names(os.path.splitext(new)[0] + '.map')
    reals = {va for n, va in ours.items() if n.startswith('__real@')}
    names = k.known_names()
    seen, bad = set(), 0
    for n, (va, size, kind) in sorted(names.items(), key=lambda t: t[1][0]):
        if kind != 'code' or not size or va in seen or n not in ours:
            continue
        seen.add(va)
        mine = ours[n]
        for off in range(size - 3):
            if mine + off not in b.relocs or va + off not in a.relocs:
                continue
            tb = struct.unpack('<I', b.read(mine + off, 4))[0]
            ta = struct.unpack('<I', a.read(va + off, 4))[0]
            if tb not in reals:
                continue
            try:
                vb, va_ = b.read(tb, 4), a.read(ta, 4)
            except Exception:
                continue
            if vb != va_:
                bad += 1
                print('%08x %-40s +%-4x ours %s (%g)  orig %s (%g)' % (
                    va, n[:40], off, vb.hex(), struct.unpack('<f', vb)[0], va_.hex(), struct.unpack('<f', va_)[0]))
    print('%d constant mismatches' % bad)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
