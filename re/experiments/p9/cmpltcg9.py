r"""cmpltcg9.py A_TREE B_TREE: compare the per-function ltcgmatch statuses of two SH3Sim report trees
(<tree>\sh3sim\silenthunter3\src\SH3Sim\*.ltcg.json, e.g. re/progress and a private p8sim/ltcg.sh OUTDIR):
prints every function whose status differs and the MATCH counts per tree.  (P9c, docs/dll-rebuild/P9.md)"""
import glob
import json
import os
import sys


def load(tree):
    out = {}
    for p in glob.glob(os.path.join(tree, 'sh3sim', 'silenthunter3', 'src', 'SH3Sim', '*.ltcg.json')):
        tu = os.path.basename(p).split('.')[0]
        for f in json.load(open(p))['functions']:
            out[(tu, f.get('address', '?'), f.get('symbol', '?'))] = f.get('status')
    return out


def main(argv):
    a, b = load(argv[0]), load(argv[1])
    for k in sorted(set(a) | set(b)):
        if a.get(k) != b.get(k):
            print('%-16s %s %-60s %s -> %s' % (k[0], k[1], k[2][:60], a.get(k), b.get(k)))
    for n, d in (('A', a), ('B', b)):
        print('%s: %d functions, %d MATCH' % (n, len(d), sum(1 for v in d.values() if v == 'MATCH')))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
