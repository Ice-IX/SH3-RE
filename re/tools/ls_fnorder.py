"""LipsSync.act helper: the relinked image's functions (from the link map) in address order, next
to the original address sh3match bound each symbol to (progress/lipssync), with the byte
identity at the relinked position.  Images without int3 padding (/O1) cannot be split by
sm_fnorder.py; this uses the map instead.

Usage: python ls_fnorder.py [relink-dir]     (default E:\\SH3\\build\\relink\\lipssync)
Columns: ours va, size, '=' if the bytes at ours va equal the original's at the same va,
orig va (bound annotation, '-' if none), '@' if ours va == orig va, symbol.
"""
import glob
import json
import os
import re
import sys

import pefile

ORIG = r'E:\SH3\vanilla\steam\LipsSync.act'


def bound():
    out = {}
    for f in glob.glob(r'E:\SH3\re\progress\lipssync\**\*.json', recursive=True):
        for fn in json.load(open(f))['functions']:
            if fn.get('symbol') and not fn['symbol'].startswith('_$'):
                out.setdefault(fn['symbol'], int(fn['address'], 16))
    return out


def main(argv):
    d = argv[0] if argv else r'E:\SH3\build\relink\lipssync'
    mp = open(os.path.join(d, 'LipsSync.map')).read().splitlines()
    syms = []
    for l in mp:
        m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8}) f', l)
        if m:
            syms.append((int(m.group(3), 16), m.group(2)))
    syms.sort()
    a = pefile.PE(ORIG).get_memory_mapped_image()
    b = pefile.PE(os.path.join(d, 'LipsSync.act')).get_memory_mapped_image()
    bd = bound()
    for i, (va, s) in enumerate(syms):
        end = syms[i + 1][0] if i + 1 < len(syms) else va
        n = end - va
        off = va - 0x10000000
        same = '=' if n and a[off:off + n] == b[off:off + n] else ' '
        o = bd.get(s)
        print('%08x %4x %s %s %s %s' % (va, n, same, '%08x' % o if o else '-       ',
                                       '@' if o == va else ' ', s[:90]))


if __name__ == '__main__':
    main(sys.argv[1:])
