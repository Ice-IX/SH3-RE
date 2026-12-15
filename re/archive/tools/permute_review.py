r"""permute_review.py ADDR [ADDR ..]: show a permute.py result for review -- the rewrite chain, the score detail and a
unified diff of the pretty-printed original body against the best body (E:\SH3\build\permute\results\<addr>).
With --all, one line per searched function (baseline, best, chain length), sorted by gain.
Usage: permute_review.py ADDR [ADDR ..] | permute_review.py --all
(The results directory is fixed here; it does not follow PERMUTE_SCRATCH / PERMUTE_RESULTS.)"""
import difflib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
OUT = r'E:\SH3\build\permute\results'


def show(addr):
    """Print one result: summary line, score detail, rewrite chain and the original-vs-best diff."""
    import permute as P
    import permute_ast as pa
    d = os.path.join(OUT, '%08x' % int(addr, 16))
    s = json.load(open(os.path.join(d, 'summary.json')))
    print('== %s %s %s: baseline %s best %s (%s)' % (s['address'], s['tu'], s['symbol'], s['baseline'], s['best'], s['status']))
    print('   detail', json.dumps(s.get('detail')))
    for c in s.get('chain') or []:
        print('   -', c)
    t = P.Target(os.path.join(P.SRC, s['tu']), int(addr, 16))
    o, c, params = pa.find_function(t.src, t.line)
    f = pa.Func(t.src, o, c, pa.type_names([t.src]), set())
    a = pa.pretty(f.body).splitlines()
    bp = os.path.join(d, 'best.cpp.txt')
    if not os.path.exists(bp):
        print('   (no best body)')
        return
    b = open(bp).read().splitlines()
    for l in difflib.unified_diff(a, b, 'original', 'best', lineterm='', n=2):
        print('   ' + l)


def table():
    """--all: one line per searched result, largest gain first."""
    rows = []
    for a in sorted(os.listdir(OUT)):
        p = os.path.join(OUT, a, 'summary.json')
        if not os.path.exists(p):
            continue
        s = json.load(open(p))
        if s.get('status') != 'searched':
            continue
        rows.append((s['baseline'] - (s['best'] or s['baseline']), s))
    rows.sort(key=lambda r: -r[0])
    for g, s in rows:
        print('%s %-34s %-50s base %8.2f best %8.2f gain %8.2f chain %d n %s' % (
            s['address'], s['tu'].split('\\')[-1][:34], s['symbol'][:50], s['baseline'], s['best'], g,
            len(s.get('chain') or []), s.get('n')))


if __name__ == '__main__':
    if sys.argv[1:] == ['--all']:
        table()
    else:
        for x in sys.argv[1:]:
            show(x)
