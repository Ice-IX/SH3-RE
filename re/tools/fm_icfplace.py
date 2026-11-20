r"""FileManager.dll relink: search for dead code COMDATs of an extra object (the Rich header's
14th C++ object, Placeholder.cpp) that give every /OPT:ICF fold group the original's
survivor (docs/filemanager.md, "ICF survivors").

  fm_icfplace.py [--nodes 1|2] [--nmax N] [--minrel R] [--at LABEL] [--set NAME=SIZE[:N]]

Starts from fm_icf.model() of the current relink (fm_icf's fresh build or $FM_ICF_BUILD) WITHOUT the
Placeholder nodes, inserts --nodes dead nodes at every object boundary (LABEL 'before <obj>' or
'end'; --at restricts to labels containing the text) with every key (relocation count <= nmax,
size = each existing size of that relocation count and that size + 1: only the rank of a key
matters to the qsort), and prints the placements with 0 wrong groups (fm_icfsearch.bad_groups).
--minrel R keeps only placements whose nodes have >= R relocations together (e.g. 5, the DIR32
fixups the original's discarded code has in excess, .reloc VirtualSize).  Two nodes at all
boundaries with nmax 6 take ~15 min per boundary; run one process per --at label.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm_icf  # noqa: E402
import fm_icfsearch as S  # noqa: E402


def node(k, n, size):
    """The k-th extra dead .text node with n relocations and the given size."""
    return {'name': '<add%d>' % k, 'data': bytes([0xf0 + k]) * size, 'removed': True, 'bucket': '.text',
            'relocs': [(4 * j, 6, '<add%d %d>' % (k, j)) for j in range(n)]}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--nodes', type=int, default=2)
    ap.add_argument('--nmax', type=int, default=2)
    ap.add_argument('--minrel', type=int, default=0)
    ap.add_argument('--at', default=None)
    ap.add_argument('--set', action='append', default=[])
    a = ap.parse_args(argv)
    secs, owner, m, aux = fm_icf.model(a.set, (), ())
    S.AUX.update(aux)
    secs = [s for s in secs if owner.get(s['name']) != 'Placeholder']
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
    print('base wrong groups: %d; %d keys, %d boundaries' % (len(S.run(secs, owner)), len(keys), len(bounds)))
    hits = 0
    combos = [(k,) for k in keys] if a.nodes == 1 else [(x, y) for x in keys for y in keys]
    for pos, lab in bounds.items():
        if a.at and a.at not in lab:
            continue
        for c in combos:
            if sum(k[0] for k in c) < a.minrel:
                continue
            t = secs[:pos] + [node(k, *key) for k, key in enumerate(c)] + secs[pos:]
            if not S.run(t, owner):
                hits += 1
                print('OK %-22s %s' % (lab, ' '.join('(%d, %d)' % k for k in c)), flush=True)
        print('done %s: %d' % (lab, hits), flush=True)
    print('%d placements' % hits)


if __name__ == '__main__':
    main(sys.argv[1:])
