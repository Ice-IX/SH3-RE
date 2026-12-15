"""(generalised mt_place.py) Placement of the relinked anim.act/Particles.act's functions (link map) against the original addresses
annotated in movietex.cpp (FUNCTION lines are matched to symbols through sh3match's binding
report in re/progress/movietex).  Prints every movietex.obj / CRT symbol of .text with its
relinked address and, when known, the original one.

Usage: an_place.py [anim|particles]
"""
import glob
import json
import os
import re
import sys

MAPS = {'anim': r'E:\SH3\build\relink\anim\anim.map',
        'particles': r'E:\SH3\build\relink\particles\Particles.map'}
PROGRESS = r'E:\SH3\re\progress'


def main(argv):
    t = argv[0] if argv else 'anim'
    mp = MAPS[t]
    progress = os.path.join(PROGRESS, t)
    orig = {}
    for rep in glob.glob(os.path.join(progress, '**', '*.json'), recursive=True):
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
