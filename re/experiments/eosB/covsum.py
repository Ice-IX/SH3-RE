r"""covsum.py DIR: sums the cov.py --json results in DIR (one <image>.json per image): per image the records and
the original's jccs taken both ways / one way / never, and the WEAK records (a never-reached jcc, or more than
20% one way) sorted by the number of jccs not covered both ways."""
import glob
import json
import os
import sys


def main(argv):
    rows, weak = [], []
    for p in sorted(glob.glob(os.path.join(argv[0], '*.json'))):
        image = os.path.splitext(os.path.basename(p))[0]
        d = json.load(open(p))
        t = [0, 0, 0, 0]
        for addr, r in d.items():
            c = r['original']
            t = [t[0] + c['jcc'], t[1] + c['both'], t[2] + c['one'], t[3] + c['never']]
            if c['jcc'] and (c['never'] or c['one'] > 0.2 * c['jcc']):
                weak.append((c['one'] + c['never'], image, addr, r['symbol'], c))
        rows.append((image, len(d), t))
    print('%-16s %5s %6s %6s %6s %6s' % ('image', 'recs', 'jcc', 'both', 'one', 'never'))
    tot = [0, 0, 0, 0, 0]
    for image, n, t in rows:
        print('%-16s %5d %6d %6d %6d %6d' % (image, n, *t))
        tot = [tot[0] + n] + [a + b for a, b in zip(tot[1:], t)]
    print('%-16s %5d %6d %6d %6d %6d' % ('all', *tot))
    print('\nWEAK records (%d):' % len(weak))
    for k, image, addr, sym, c in sorted(weak, reverse=True):
        print('  %-14s %s %-60s jcc %3d both %3d one %3d never %3d' % (image, addr, (sym or '?')[:60], c['jcc'],
                                                                     c['both'], c['one'], c['never']))


if __name__ == '__main__':
    main(sys.argv[1:])
