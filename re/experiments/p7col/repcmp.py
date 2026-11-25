"""repcmp.py DIR_A DIR_B: per-function status / byte_diffs changes between two sh3match report roots
(SH3MATCH_REPORT_DIR runs) of the P7 TUs; a MATCH that is lost is printed with LOST."""
import json
import os
import sys

SUB = os.path.join('sh3collisions', 'silenthunter3', 'src', 'SH3Collisions')
TUS = ['SH3ColManager', 'SH3CollisionEffects', 'SH3ZonesCtrl', 'SH3ZonesProps', 'DamageMessages']


def load(root, tu):
    p = os.path.join(root, SUB, tu + '.json')
    if not os.path.exists(p):
        return {}
    return {f['address']: f for f in json.load(open(p))['functions']}


def main(a, b):
    for tu in TUS:
        A, B = load(a, tu), load(b, tu)
        if not A or not B:
            continue
        nm = [sum(1 for f in X.values() if f['status'] == 'MATCH') for X in (A, B)]
        print('%-20s MATCH %d -> %d' % (tu, nm[0], nm[1]))
        for ad in sorted(set(A) | set(B)):
            x, y = A.get(ad), B.get(ad)
            sx = (x['status'], x.get('byte_diffs')) if x else None
            sy = (y['status'], y.get('byte_diffs')) if y else None
            if sx != sy:
                tag = 'LOST ' if sx and sx[0] == 'MATCH' else ('GAIN ' if sy and sy[0] == 'MATCH' else '     ')
                print('  %s%s %-55s %s -> %s' % (tag, ad, (x or y)['symbol'][:55], sx, sy))


if __name__ == '__main__':
    main(*sys.argv[1:3])
