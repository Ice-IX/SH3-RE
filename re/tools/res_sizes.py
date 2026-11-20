"""Compiled vs original size of the non-matching functions of an image (EnvSim / SH3Collisions
from-source work, docs/envsim.md "Sixth pass"), from sh3match's progress reports.

    python re/tools/res_sizes.py IMAGE_KEY [TU-substring]

The original size is the distance to the next annotated function of the image (any TU), minus
trailing int3 padding: an estimate for functions the analysis did not delimit.
"""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def main(argv):
    key = argv[0]
    sub = argv[1].lower() if len(argv) > 1 else ''
    import sh3match
    from image import Image
    img = Image(sh3match.IMAGES[key])
    reports = []
    for p in glob.glob(os.path.join(HERE, '..', 'progress', key, '**', '*.json'), recursive=True):
        try:
            reports.append(json.load(open(p)))
        except Exception:
            pass
    starts = sorted({int(f['address'], 16) for r in reports for f in r.get('functions', [])})
    tot_c = tot_o = 0
    for r in reports:
        if sub and sub not in r.get('tu', '').lower():
            continue
        for f in r.get('functions', []):
            if f.get('status') == 'MATCH':
                continue
            a = int(f['address'], 16)
            nxt = [s for s in starts if s > a]
            if not nxt:
                continue
            end = nxt[0]
            while end > a and img.read(end - 1, 1) == b'\xcc':
                end -= 1
            o = end - a
            c = f.get('size', 0)
            tot_c += c
            tot_o += o
            print('%s %-6s %6d %6d %+6d  %s' % (f['address'], f.get('status'), c, o, c - o,
                                              os.path.basename(r.get('tu', ''))))
    print('total compiled %d original %d (%+d)' % (tot_c, tot_o, tot_c - tot_o))


if __name__ == '__main__':
    main(sys.argv[1:])
