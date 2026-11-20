r"""Utils.dll: two-knob ICF fit (ut_icf.py / ut_icfplace.py): the key of RuntimeCtl.obj's free
helper LookAtMiscKeys (relocation count >= 4: its four literals) and one dead node of
Placeholder3.obj at any object boundary.  Prints the combinations that restore the wanted
survivor layout.

  ut_icffit2.py [--nmax N] [--pmax N] [--first]

--nmax: max relocations of LookAtMiscKeys (default 6); --pmax: max relocations of the
placeholder node (default 0); --first: stop at the first hit.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ut_icf  # noqa: E402
from ut_icfplace import node  # noqa: E402


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--nmax', type=int, default=6, help='max relocations of LookAtMiscKeys')
    ap.add_argument('--pmax', type=int, default=0, help='max relocations of the placeholder node')
    ap.add_argument('--first', action='store_true')
    a = ap.parse_args(argv)
    secs, owner, aux = ut_icf.model()
    secs = [s for s in secs if owner.get(s['name']) != 'Placeholder3']
    want = json.load(open(ut_icf.WANT))
    lk = [s for s in secs if 'LookAtMiscKeys' in s['name']][0]
    text = [s for s in secs if s['bucket'] == '.text']

    def sizes(n, lo=1):
        z = {lo}
        for s in text:
            if len(s['relocs']) == n and len(s['data']) >= lo:
                z |= {len(s['data']), len(s['data']) + 1}
        return sorted(z)
    ours = [i for i, s in enumerate(secs) if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    bounds, prev = {}, None
    for i in ours:
        o = owner.get(secs[i]['name'])
        if o != prev:
            bounds[i] = 'before ' + str(o)
            prev = o
    bounds[max(ours) + 1] = 'end'
    base = len(lk['data'])
    lkeys = [(n, z) for n in range(4, a.nmax + 1) for z in sizes(n, base)]
    pkeys = [(n, z) for n in range(a.pmax + 1) for z in sizes(n)]
    print('%d LookAtMiscKeys keys x %d placeholder keys x %d boundaries' % (len(lkeys), len(pkeys), len(bounds)))
    orig = (lk['data'], lk['relocs'])
    hits = 0
    for n, z in lkeys:
        lk['data'] = (orig[0] * (z // len(orig[0]) + 1))[:z]
        lk['relocs'] = [(4 * j, 6, '<lk %d>' % j) for j in range(n)]
        if not ut_icf.wrong(secs, aux, want):
            print('OK LookAtMiscKeys (%d, %d), no placeholder node' % (n, z), flush=True)
            hits += 1
        for pos, lab in bounds.items():
            for key in pkeys:
                t = secs[:pos] + [node(0, *key)] + secs[pos:]
                if not ut_icf.wrong(t, aux, want):
                    hits += 1
                    print('OK LookAtMiscKeys (%d, %d) + placeholder %s (%d, %d)' % (n, z, lab, key[0], key[1]), flush=True)
                    if a.first:
                        return
    print('%d hits' % hits)


if __name__ == '__main__':
    main(sys.argv[1:])
