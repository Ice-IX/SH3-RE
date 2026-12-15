r"""MessageNet.dll relink: search dead code COMDATs for Placeholder2.obj (the Rich header's
unidentified C++ object) that give the /OPT:ICF fold groups the original's survivors
(docs/messagenet.md, "ICF survivors"; the method of fm_icfplace.py / ut_icfplace.py).

  mn_icfplace.py [build dir] [--nodes 1|2] [--nmax N] [--at OBJ] [--nokeep] [--only TEXT]

--nokeep: only require the WANT survivors (skip the layout check of the other groups);
--only: check only the WANT entries / groups whose names contain TEXT.

Model input: mn_icf.model(build) without Placeholder2.obj's own nodes except its type_info
function.  WANT: the survivor of each listed group (by member name), every other group keeps
the survivor the model gives for the unmodified input.  Dead nodes are inserted in front of
each object (and at the end); keys: relocation count 0..nmax, sizes = every existing size of
that relocation count, +1, and 1 (only the rank of a key matters to the qsort).
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import linkicf  # noqa: E402
import mn_icf  # noqa: E402

WANT = {  # any member of the group -> acceptable survivors
    '?SetTraceFile@CIDManager@MsgNet@@UAEXPBD@Z': (
        '?Set_To@IMessage@MsgNet@@UAEXUSIDNet@2@@Z', '?Set_From@IMessage@MsgNet@@UAEXUSIDNet@2@@Z',
        '?Set_ToMacID@IMessage@MsgNet@@UAEXE@Z', '?Set_DispatchRate@IMessage@MsgNet@@UAEXM@Z',
        '?Set_TimePosted@IMessage@MsgNet@@UAEXM@Z', '?Set_TimeToDispatch@IMessage@MsgNet@@UAEXM@Z',
        '?ConfigObject@ISaveLoad@MsgNet@@UAEXI@Z'),
    '?clear@?$list@PAVIMessage@MsgNet@@V?$allocator@PAVIMessage@MsgNet@@@std@@@std@@QAEXXZ': (
        '?clear@?$list@PAVIBaseObject@MsgNet@@V?$allocator@PAVIBaseObject@MsgNet@@@std@@@std@@QAEXXZ',),
}


# groups whose survivor is left free: wrong for other reasons (Message.obj's head-node
# _Buynode() emission order, the StdAfx.obj tail order), see messagenet.md
FREE = ('?_Buynode@?$list', '?_Incsize@?$list', '??4I', '?_Tidy@?$list')


def node(k, n, size):
    """A dead (/OPT:REF-removed) .text COMDAT with n relocations and `size` bytes: one ICF key."""
    return {'name': '<add%d>' % k, 'data': bytes([0xf0 + k]) * size, 'removed': True, 'bucket': '.text',
            'relocs': [(4 * j, 6, '<add%d %d>' % (k, j)) for j in range(n)]}


def survivors(secs, aux):
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    return m


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('build', nargs='?', default=mn_icf.BUILD)
    ap.add_argument('--nodes', type=int, default=1)
    ap.add_argument('--nmax', type=int, default=3)
    ap.add_argument('--at', default=None)
    ap.add_argument('--nokeep', action='store_true')
    ap.add_argument('--only', default=None, help='check only WANT entries containing this text')
    a = ap.parse_args(argv)
    secs, owner, aux = mn_icf.model(a.build)
    ph = [s for s in secs if (owner.get(s['name']) == 'Placeholder2' and 'TypeInfo' not in s['name'])
          or 'FittedDead' in s['name']]
    secs = [s for s in secs if s not in ph]
    base = survivors(secs, aux)
    fixed = {k: v for k, v in base.items() if not k.startswith('<') and k not in WANT and base.get(k) != k or False}
    groups = {}
    for k, v in base.items():
        if not k.startswith('<'):
            groups.setdefault(v, []).append(k)
    keep = {}   # members of other multi-member groups -> their current survivor
    for v, ks in groups.items():
        if len(ks) > 1 and not any(w in ks for w in WANT) and not any(f in k for k in ks for f in FREE):
            for k in ks:
                keep[k] = v

    def good(m, secs_):
        # accept a fold result: WANT survivors only (--nokeep), else every non-FREE group placed
        if a.nokeep:
            for w, ok in WANT.items():
                if (not a.only or a.only in w) and m.get(w) not in ok:
                    return False
            return True
        reps = {}
        for k, v in m.items():
            if not k.startswith('<'):
                reps.setdefault(v, []).append(k)
        for v, ks in reps.items():
            if len(ks) < 2 or v.startswith('<') or any(f in k for k in ks for f in FREE):
                continue
            if a.only and not any(a.only in k for k in ks):
                continue
            if mn_icf.placed(secs_, m, v) is False:
                return False
        return True
    print('base: ok = %s' % good(base, secs))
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
    combos = [(k,) for k in keys] if a.nodes == 1 else [(x, y) for x in keys for y in keys]
    print('%d keys, %d boundaries' % (len(keys), len(bounds)), flush=True)
    hits = 0
    for pos, lab in bounds.items():
        if a.at and a.at not in lab:
            continue
        for c in combos:
            t = secs[:pos] + [node(k, *key) for k, key in enumerate(c)] + secs[pos:]
            mm = survivors(t, aux)
            if good(mm, t):
                hits += 1
                print('OK %-22s %s' % (lab, ' '.join('(%d, %d)' % k for k in c)), flush=True)
        print('done %s: %d' % (lab, hits), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
