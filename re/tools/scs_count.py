"""MATCH counts per TU of an image from re/progress (SH3Controllers / Sound work).

    python re/tools/scs_count.py sound|sh3controllers
"""
import glob
import json
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'progress')


def main(argv):
    t = m = 0
    for p in sorted(glob.glob(os.path.join(ROOT, argv[0], '**', '*.json'), recursive=True)):
        r = json.load(open(p))
        f = r.get('functions', [])
        mm = sum(1 for x in f if x.get('status') == 'MATCH')
        t += len(f)
        m += mm
        print('%-24s %3d/%3d' % (os.path.basename(p)[:-5], mm, len(f)))
    print('total %d/%d' % (m, t))


if __name__ == '__main__':
    main(sys.argv[1:])
