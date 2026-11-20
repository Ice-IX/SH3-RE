"""SH3Sound.act: emission order of one TU against the original addresses.

Usage: ss_order.py <TU.cpp>
Compiles the TU with its build.json and lists its code COMDATs in object order with their size,
padded size (16) and the original address/padded size of the same symbol (bindings from
re/progress/sh3sound/**/<TU>.json, i.e. run sh3match first; unbound symbols show '-').
The original-address column should increase; '<' marks a step back.
"""
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
import ss_dis  # noqa: E402
from coff import CoffObject  # noqa: E402

PROG = r'E:\SH3\re\progress\sh3sound'


def main(argv):
    cpp = argv[0]
    proj, cfg = sh3match.find_build_json(cpp)
    out = os.path.join(os.environ.get('TEMP', '.'), 'ss_order_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    bound = {}
    for f in glob.glob(os.path.join(PROG, '**', '*.json'), recursive=True):
        for e in json.load(open(f))['functions']:
            if e.get('symbol'):
                bound.setdefault(e['symbol'], (int(e['address'], 16), e['status']))
    path, starts, hi = ss_dis.inventory('sh3sound')
    ends = starts + [hi]
    osz = {s: ends[i + 1] - s for i, s in enumerate(starts)}
    last = 0
    for name, sec in sh3match.compiled_functions(obj):
        n = len(sec.data)
        a, st = bound.get(name, (None, ''))
        mark = ' '
        if a is not None:
            if a < last:
                mark = '<'
            last = a
        print('%s %5d %5d  %s %5s %-5s %s' % (mark, n, (n + 15) & ~15, '%08x' % a if a else '--------',
                                             osz.get(a, '') if a else '', st, name[:90]))


if __name__ == '__main__':
    main(sys.argv[1:])
