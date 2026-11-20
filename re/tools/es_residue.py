"""Residue of a relinked image by region: differing bytes in the headers and per section, with
--pages also per 0x1000-byte page of each section.  (EnvSim/SH3Collisions/SH3Sim first pass.)

Usage: python re/tools/es_residue.py <original> <relinked> [--pages]
"""
import sys

import pefile


def main(argv):
    a = open(argv[0], 'rb').read()
    b = open(argv[1], 'rb').read()
    pe = pefile.PE(argv[0])
    n = min(len(a), len(b))
    print('sizes %d %d' % (len(a), len(b)))
    regions = [('headers', 0, pe.sections[0].PointerToRawData, 0)]
    for s in pe.sections:
        regions.append((s.Name.rstrip(b'\0').decode(), s.PointerToRawData, s.PointerToRawData + s.SizeOfRawData,
                        pe.OPTIONAL_HEADER.ImageBase + s.VirtualAddress))
    total = 0
    for name, lo, hi, va in regions:
        d = [i for i in range(lo, min(hi, n)) if a[i] != b[i]]
        total += len(d)
        print('%-8s %6d' % (name, len(d)))
        if '--pages' in argv and d:
            pages = {}
            for i in d:
                pages.setdefault((i - lo) >> 12, 0)
                pages[(i - lo) >> 12] += 1
            for p in sorted(pages):
                print('    %#x %d' % (va + (p << 12), pages[p]))
    print('total %d (+%d size)' % (total, abs(len(a) - len(b))))


if __name__ == '__main__':
    main(sys.argv[1:])
