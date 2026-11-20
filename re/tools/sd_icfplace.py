r"""SimData.dll relink: search dead code COMDATs for the Placeholder objects (the Rich header's three
unidentified C++ objects) that give the /OPT:ICF fold groups the original's survivors
(docs/simdata.md, "Fourth pass"; the method of fm_icfplace.py / mn_icfplace.py).

  sd_icfplace.py BUILD [--nmax N] [--rounds R] [--at TEXT] [--fixed POS:N:SIZE ...] [--must TEXT ...]

BUILD: a relink directory of re/layouts/simdata.py (link.rsp, link.log, objects, map).
WANT: icf_want_from_image.audit('simdata', BUILD): for each fold group the members whose copy
the original keeps (groups without a decided want are free).  The Placeholder objects' own dead
nodes are removed from the model; candidate dead nodes (relocation count 0..nmax, sizes = every
existing size of that count, +1, and 1: only the rank of a key matters to the qsort) are inserted
at every object boundary.  Greedy: each round adds the node that satisfies the most groups
(ties: fewest positions changed); prints the best candidates of each round.  --fixed starts from
given nodes (POS = 'before OBJ' label or 'end'); --must gives weight 100 to the groups with a
member containing TEXT.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icf_want_from_image as W  # noqa: E402
import linkicf  # noqa: E402


def node(k, n, size):
    return {'name': '<add%d>' % k, 'data': bytes([0xe0 + k]) * size, 'removed': True, 'bucket': '.text',
            'relocs': [(4 * j, 6, '<add%d %d>' % (k, j)) for j in range(n)]}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('build')
    ap.add_argument('--nmax', type=int, default=3)
    ap.add_argument('--rounds', type=int, default=2)
    ap.add_argument('--at', default=None)
    ap.add_argument('--fixed', action='append', default=[])
    ap.add_argument('--must', action='append', default=[], help='weight 100 for groups with a member containing this text')
    a = ap.parse_args(argv)
    r = W.audit('simdata', a.build)
    # groups whose members are in different objects decide object sizes: weight 10
    wants = [(g['members'], set(g['keep']),
              100 if any(t in x for t in a.must for x in g['members'])
              else 10 if len(set(g['owners'].values())) > 1 else 1)
             for g in r['groups'] if g['keep']]
    print('%d groups with a decided want, %d BAD now' % (len(wants), len(r['bad'])))
    secs, owner, aux = W.generic_model(a.build)
    secs = [s for s in secs if not owner.get(s['name'], '').startswith('Placeholder')]
    text = [s for s in secs if s['bucket'] == '.text']
    ours = [i for i, s in enumerate(secs) if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    bounds, prev = {}, None
    for i in ours:
        o = owner.get(secs[i]['name'])
        if o != prev:
            bounds['before ' + str(o)] = i
            prev = o
    bounds['end'] = max(ours) + 1
    keys = []
    for n in range(a.nmax + 1):
        sizes = {1}
        for s in text:
            if len(s['relocs']) == n:
                sizes |= {len(s['data']), len(s['data']) + 1}
        keys += [(n, z) for z in sorted(sizes)]

    def score(nodes):
        """nodes: [(label, (nrel, size))] -> number of satisfied groups."""
        t = list(secs)
        ins = sorted(((bounds[lab], k, key) for k, (lab, key) in enumerate(nodes)), key=lambda x: (-x[0], -x[1]))
        for pos, k, key in ins:
            t.insert(pos, node(k, *key))
        m = linkicf.fold([dict(s) for s in t], aux=aux)
        ok = 0
        for mem, keep, w in wants:
            surv = {m.get(x, x) for x in mem}
            if len(surv) == 1 and surv.pop() in keep:
                ok += w
        return ok

    fixed = []
    for f in a.fixed:
        lab, n, z = f.rsplit(':', 2)
        fixed.append((lab, (int(n), int(z))))
    best = score(fixed)
    print('start: score %d of %d' % (best, sum(w[2] for w in wants)), flush=True)
    for rnd in range(a.rounds):
        res = []
        for lab in bounds:
            if a.at and a.at not in lab:
                continue
            for key in keys:
                s = score(fixed + [(lab, key)])
                res.append((s, lab, key))
            print('  scanned %s (best so far %d)' % (lab, max(x[0] for x in res)), flush=True)
        res.sort(key=lambda x: -x[0])
        top = res[0][0]
        print('round %d: best score %d' % (rnd + 1, top))
        for s, lab, key in [x for x in res if x[0] == top][:40]:
            print('   %d %-22s (%d, %d)' % (s, lab, key[0], key[1]))
        if top <= best:
            break
        best = top
        fixed.append((res[0][1], res[0][2]))
        print('fixed:', fixed, flush=True)
        if best == sum(w[2] for w in wants):
            break


if __name__ == '__main__':
    main(sys.argv[1:])
