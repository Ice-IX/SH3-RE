r"""p6merge.py RESULTS.jsonl... [--apply]: merges the P6 evidence (cases6.py --save lines) into
re/tools/data/func_eq/sh3collisions.json: a fresh read, only the P6 addresses touched (P7's entries kept).
Per function: an `emucheck` line from the saved run (only when it passed), the P6 review line (the generic one,
or the function's verdict from p6review_special.json, which also covers the documented remainders of the
functions whose --fpx run did not pass), and nothing for a function that neither passed nor has a verdict
(its old P6 lines are removed)."""
import datetime
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import runcases  # noqa: E402

PATH = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3collisions.json')
DAY = datetime.date.today().isoformat()
GENERIC = ('review %s P6: side by side with the original (re/experiments/p6col/static.py: calls in order, '
           'virtual slots, constants and strings by value, data by name; control flow and NaN compare forms '
           'checked) (docs/dll-rebuild/P6.md)' % DAY)


def main(argv):
    apply = '--apply' in argv
    files = [a for a in argv if a != '--apply']
    res = {}
    for p in files:
        for line in open(p):
            if line.strip():
                d = json.loads(line)
                res[d['original']] = d
    special = json.load(open(os.path.join(HERE, 'p6review_special.json')))
    mine = {a: s for t, a, s in runcases.diff_funcs()}
    data = json.load(open(PATH)) if os.path.exists(PATH) else {}
    rows = []
    for a, sym in sorted(mine.items()):
        r = res.get(a)
        e = data.get(a, {'symbol': sym, 'evidence': []})
        ev = [x for x in e.get('evidence', []) if 'P6' not in x]
        if r and r['ok']:
            t = r['tot']
            ev.append('emucheck %s: %d cases (%d hand-made runs x 53/24-bit, P6 cases6.py), %d equal, %d within ftol, '
                      '%d timeout, %d fault, 0 different; memory reads compared%s (P6)' % (
                          DAY, t['cases'], r['runs'], t['equal'], t['close'], t['timeout'], t['fault'],
                          ', x87 values compared (EMUCHECK_FPX)' if r.get('fpx') else ''))
        if a in special:
            ev.append('review %s P6: %s' % (DAY, special[a]))
        elif r and r['ok']:
            ev.append(GENERIC)
        status = 'FUNC-EQ' if (r and r['ok']) or a in special else 'DIFF'
        rows.append((a, sym, status, r and r['ok'], a in special))
        if status == 'FUNC-EQ':
            e['symbol'] = e.get('symbol', sym)
            e['evidence'] = ev
            data[a] = e
        elif a in data:
            if ev:
                data[a]['evidence'] = ev
            else:
                del data[a]
    for row in rows:
        print('%s %-60s %s emu_ok=%s review=%s' % (row[0], row[1][:60], row[2], row[3], row[4]))
    print('%d FUNC-EQ of %d' % (sum(r[2] == 'FUNC-EQ' for r in rows), len(rows)))
    if apply:
        with open(PATH, 'w', newline='\n') as f:
            json.dump(data, f, indent=1, sort_keys=True)
            f.write('\n')
        print('written', PATH)


if __name__ == '__main__':
    main(sys.argv[1:])
