"""Multiplayer.act (eighteenth pass): the original functions of an address range next to a TU's annotations and
its emission order.

Usage: python re/tools/mp18_order.py REPORT.json LO HI [OBJ]
  REPORT.json  a sh3match report of the TU (e.g. the scratch run's)
  LO HI        the original address range (hex)
  OBJ          the compiled object (sh3match --show keeps it in E:\\SH3\\build\\show_obj): adds our emission rank

Prints one line per original function in [LO, HI): address, size, status, source line, emission rank, symbol.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)


def orig_functions(lo, hi):
    out = []
    for ln in open(os.path.join(RE, 'analysis', 'Multiplayer', 'functions.jsonl')):
        f = json.loads(ln)
        a = int(f['entry'], 16)
        if lo <= a < hi:
            end = max(int(e, 16) for _, e in f['body']) + 1
            out.append((a, end - a))
    return sorted(out)


def main(argv):
    rep = json.load(open(argv[0]))
    lo, hi = int(argv[1], 16), int(argv[2], 16)
    ann = {int(r['address'], 16): r for r in rep['functions']}
    rank = {}
    if len(argv) > 3:
        import sh3match
        from coff import CoffObject
        order = [n for n, _ in sh3match.compiled_functions(CoffObject.load(argv[3]))]
        sym = {r['symbol']: a for a, r in ann.items()}
        k = 0
        for n in order:
            if n in sym:
                rank[sym[n]] = k
                k += 1
    prev = -1
    for a, size in orig_functions(lo, hi):
        r = ann.get(a)
        rk = rank.get(a)
        flag = ''
        if rk is not None:
            if rk < prev:
                flag = ' <'
            prev = rk
        print('%08x %5d  %-5s %5s %4s%s  %s' % (a, size, r['status'] if r else '-', r['line'] if r else '',
                                             '' if rk is None else rk, flag, r['symbol'] if r else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
