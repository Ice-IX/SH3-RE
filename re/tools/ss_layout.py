"""SH3Sound.act .text layout: original function starts (ss_funcs inventory) next to the address and
padded size of the bound symbol in our relinked image (link map), in original address order.

Usage: ss_layout.py [--all]
Bindings come from re/progress/sh3sound/**.json (run sh3match on the TUs first); our addresses from
E:\\SH3\\build\\relink\\sh3sound\\SH3Sound.map (run relink.py first).  Rows where the start offset
(ours - original) changes are marked '*'; --all prints every row, otherwise only the changes and
size differences.
"""
import glob
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402

MAP = r'E:\SH3\build\relink\sh3sound\SH3Sound.map'
PROG = r'E:\SH3\re\progress\sh3sound'


def main(argv):
    show_all = '--all' in argv
    path, starts, hi = ss_dis.inventory('sh3sound')
    ends = starts + [hi]
    osize = {s: ends[i + 1] - s for i, s in enumerate(starts)}
    bound = {}
    for f in glob.glob(os.path.join(PROG, '**', '*.json'), recursive=True):
        d = json.load(open(f))
        tu = os.path.basename(f)[:-5]
        for e in d['functions']:
            if e.get('symbol'):
                bound[int(e['address'], 16)] = (e['symbol'], e['status'], tu)
    ours = []
    for line in open(MAP):
        m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', line)
        if m:
            ours.append((int(m.group(3), 16), m.group(2)))
    ours.sort()
    oaddr = {n: a for a, n in ours}
    onext = {a: (ours[i + 1][0] if i + 1 < len(ours) else None) for i, (a, n) in enumerate(ours)}
    last = None
    for s in starts:
        sym, st, tu = bound.get(s, ('?', '', ''))
        a = oaddr.get(sym)
        osz = (onext[a] - a) if a is not None and onext.get(a) else None
        delta = (a - s) if a is not None else None
        mark = '*' if delta != last else ' '
        if delta is not None:
            last = delta
        if show_all or mark == '*' or osz != osize[s]:
            print('%s %08x %5d | %s %5s  %+6s  %-5s %-12s %s' % (
                mark, s, osize[s], '%08x' % a if a else '--------', osz if osz else '',
                delta if delta is not None else '', st, tu, sym[:70]))


if __name__ == '__main__':
    main(sys.argv[1:])
