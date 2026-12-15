"""Raw dword cross-reference scan: which code (by piece-A function or other address) refers to
addresses in [lo, hi).  Byte-sliding scan of .text (may produce rare false positives).

Usage: game_xref.py <lo> <hi> [--funcs funcs.txt]
Prints: target  referencing-sites (site addresses; 'A:<func>' when inside a piece-A function).
"""
import bisect
import os
import struct
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    starts = []
    if '--funcs' in argv:
        for line in open(argv[argv.index('--funcs') + 1]):
            starts.append(int(line.split()[0], 16))
    img = Image(IMG)
    name, va, vs, raw, rs = [s for s in img.sections if s[0] == '.text'][0]
    data = img.raw[raw:raw + rs]
    hits = defaultdict(list)
    for i in range(len(data) - 3):
        v = struct.unpack_from('<I', data, i)[0]
        if lo <= v < hi:
            site = va + i
            if starts and 0x4d68f0 <= site < 0x50ecb4:
                k = bisect.bisect_right(starts, site) - 1
                hits[v].append('A:%x' % starts[k])
            else:
                hits[v].append('%x' % site)
    for v in sorted(hits):
        print('%08x %s' % (v, ' '.join(sorted(set(hits[v])))))


if __name__ == '__main__':
    main(sys.argv[1:])
