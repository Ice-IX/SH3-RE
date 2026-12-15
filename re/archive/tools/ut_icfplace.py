r"""Utils.dll relink: search for dead code COMDATs that restore the original's /OPT:ICF survivor
layout (ut_icf.py, docs/utils.md "ICF survivors").

  ut_icfplace.py [--nodes 1|2] [--nmax N] [--at TEXT] [--drop-obj OBJ]

Starts from ut_icf.model() of the current relink (optionally without the nodes of --drop-obj,
e.g. Placeholder3 to re-fit it), inserts --nodes dead nodes at every object boundary (label
'before <obj>' / 'end'; --at restricts to labels containing TEXT) with every key (relocation
count <= nmax; sizes: each existing size of that count and that size + 1, only the rank of a key
matters to the qsort) and prints the placements whose layout equals ut_icf_want.json.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ut_icf  # noqa: E402


def node(k, n, size):
    return {'name': '<add%d>' % k, 'data': bytes([0xf0 + k]) * size, 'removed': True, 'bucket': '.text',
            'relocs': [(4 * j, 6, '<add%d %d>' % (k, j)) for j in range(n)]}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--nodes', type=int, default=1)
    ap.add_argument('--nmax', type=int, default=3)
    ap.add_argument('--at', default=None)
    ap.add_argument('--drop-obj', default=None)
    ap.add_argument('--first', action='store_true', help='stop at the first hit per boundary')
    a = ap.parse_args(argv)
    secs, owner, aux = ut_icf.model()
    if a.drop_obj:
        secs = [s for s in secs if owner.get(s['name']) != a.drop_obj]
    want = json.load(open(ut_icf.WANT))
    text = [s for s in secs if s['bucket'] == '.text']
    ours = [i for i, s in enumerate(secs) if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    bounds, prev = {}, None
    for i in ours:
        o = owner.get(secs[i]['name'])
        if o != prev:
            bounds[i] = 'before ' + str(o)
            prev = o
    bounds[max(ours) + 1] = 'end'
    keys = []
    for n in range(a.nmax + 1):
        sizes = {1}
        for s in text:
            if len(s['relocs']) == n:
                sizes |= {len(s['data']), len(s['data']) + 1}
        keys += [(n, z) for z in sorted(sizes)]
    print('base: %d differences; %d keys, %d boundaries' % (len(ut_icf.wrong(secs, aux, want)), len(keys), len(bounds)))
    hits = 0
    combos = [(k,) for k in keys] if a.nodes == 1 else [(x, y) for x in keys for y in keys]
    for pos, lab in bounds.items():
        if a.at and a.at not in lab:
            continue
        for c in combos:
            t = secs[:pos] + [node(k, *key) for k, key in enumerate(c)] + secs[pos:]
            if not ut_icf.wrong(t, aux, want):
                hits += 1
                print('OK %-24s %s' % (lab, ' '.join('(%d, %d)' % k for k in c)), flush=True)
                if a.first:
                    break
        print('done %s: %d' % (lab, hits), flush=True)
    print('%d placements' % hits)


if __name__ == '__main__':
    main(sys.argv[1:])
