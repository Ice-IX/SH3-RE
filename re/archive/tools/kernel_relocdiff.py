"""Compare the base relocations and the IAT of a Kernel.dll relink with the original.

Usage: kernel_relocdiff.py [<relinked dll>]
"""
import sys

import pefile

ORIG = r'E:\SH3\GWX\Kernel.dll'


def relocs(path):
    pe = pefile.PE(path)
    out = set()
    for blk in pe.DIRECTORY_ENTRY_BASERELOC:
        for e in blk.entries:
            if e.type == 3:
                out.add(pe.OPTIONAL_HEADER.ImageBase + e.rva)
    return out


def iat(path):
    pe = pefile.PE(path)
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            out.append((i.address, d.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal))
    return sorted(out)


def runs(vals):
    vals = sorted(vals)
    out = []
    for v in vals:
        if out and v - out[-1][1] <= 64:
            out[-1][1] = v
            out[-1][2] += 1
        else:
            out.append([v, v, 1])
    return out


def main(argv):
    new = argv[0] if argv else r'E:\SH3\build\relink\kernel\Kernel.dll'
    a, b = relocs(ORIG), relocs(new)
    print('base relocs: original %d, relinked %d, missing %d, extra %d' % (len(a), len(b), len(a - b), len(b - a)))
    for name, s in (('missing', a - b), ('extra', b - a)):
        for lo, hi, n in runs(s)[:15]:
            print('  %s %#x-%#x (%d)' % (name, lo, hi, n))
    ia, ib = iat(ORIG), iat(new)
    bad = [(x, y) for x, y in zip(ia, ib) if x != y]
    print('IAT: %d slots, %d differ' % (len(ia), len(bad)))
    for x, y in bad[:12]:
        print('  %#x %s!%s  /  %#x %s!%s' % (x + y))


if __name__ == '__main__':
    main(sys.argv[1:])
