r"""runcount6.py [LIMIT]: P9c audit (coordinator 2026-11-25) of P6's re/experiments/p6col/cases6.py, read
only (imported, not edited): the number of runs each of its generators yields, and the functions above LIMIT
(default 160, cases6.py's own --max-runs default, which subsamples them by a stride; 200 is cases9.py's).
Also prints whether the function is recorded in re/tools/data/func_eq/sh3collisions.json.
Environment: H6_NEW as p6col/h6.py (a build with its map; default p6's).  (docs/dll-rebuild/P9.md)"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P6 = os.path.normpath(os.path.join(HERE, '..', 'p6col'))
sys.path.insert(0, P6)
import cases6  # noqa: E402


def main(argv):
    limit = int(argv[0]) if argv else 160
    fe = json.load(open(os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3collisions.json')))
    n_all = 0
    for f, g in sorted(cases6.CASES.items()):
        try:
            n = sum(1 for _ in g())
        except Exception as e:  # noqa: BLE001
            print('%s ERROR %r' % (f, e))
            continue
        n_all += 1
        if n > limit:
            print('%s %d runs > %d (recorded: %s)' % (f, n, limit, f in fe or f.lower() in fe))
    print('%d generators counted' % n_all)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
