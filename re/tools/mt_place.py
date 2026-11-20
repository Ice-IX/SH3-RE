"""Placement of the relinked movietex.act's functions (link map) against the original addresses
annotated in movietex.cpp (FUNCTION lines are matched to symbols through sh3match's binding
report in re/progress/movietex).  Prints every movietex.obj / CRT symbol of .text with its
relinked address and, when known, the original one.

Usage: mt_place.py [map]
"""
import glob
import json
import os
import re
import sys

MAP = r'E:\SH3\build\relink\movietex\movietex.map'
PROGRESS = r'E:\SH3\re\progress\movietex'


def main(argv):
    mp = argv[0] if argv else MAP
    orig = {}
    for rep in glob.glob(os.path.join(PROGRESS, '**', '*.json'), recursive=True):
        try:
            for f in json.load(open(rep))['functions']:
                if f.get('symbol'):
                    orig[f['symbol']] = int(f['address'], 16)
        except (ValueError, KeyError):
            pass
    rows = []
    for line in open(mp, encoding='latin1'):
        m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f\s+)?(i\s+)?(\S+)', line)
        if m:
            rows.append((int(m.group(3), 16), m.group(2), m.group(6)))
    rows.sort()
    for va, sym, obj in rows:
        o = orig.get(sym)
        mark = '' if o is None else ('=' if o == va else '! orig %08x (%+d)' % (o, va - o))
        print('%08x %-70s %-22s %s' % (va, sym[:70], obj[:22], mark))


if __name__ == '__main__':
    main(sys.argv[1:])
