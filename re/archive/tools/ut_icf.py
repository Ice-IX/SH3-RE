r"""Utils.dll relink: /OPT:ICF model of our link and the original's survivor layout
(docs/utils.md, "ICF survivors").

  ut_icf.py [--refresh]

Builds the linkicf model input from the relinked objects in build\relink\utils (code COMDATs
in link order, /OPT:REF discards from link.log) plus the CRT members' keys of the real link
(dumped with icfcheck.real_icf_array, cached in ut_icf_lib.json in the build directory;
--refresh re-dumps), runs linkicf.fold and checks every fold group's survivor against the
wanted one (ut_icf_want.json next to this script).

ut_icf_want.json is derived from the ORIGINAL Utils.dll by icf_want_from_image.py (per fold
group: the copies whose position, between the nearest unfolded neighbours found in the
original, holds the group's code there; several copies in one slot are equivalent, "layout
equivalence").  Regenerate it with `icf_want_from_image.py utils --write` when the set of
fold groups changes.  (Until 2026-10-28 the want was the kept-section layout of one of our own
links, saved with --save-want; wrong() still accepts that list format.)
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icfcheck  # noqa: E402
import linkicf  # noqa: E402

import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('utils', 'UT_ICF_BUILD')   # a fresh private relink unless $UT_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\utils)
WANT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ut_icf_want.json')


def objs(build=BUILD):
    rsp = open(os.path.join(build, 'link.rsp')).read().splitlines()
    return [os.path.basename(l) for l in rsp if l.lower().endswith('.obj') and not l.endswith('_res.obj')]


def lib_array(build=BUILD, refresh=False):
    path = os.path.join(build, 'ut_icf_lib.json')
    if refresh or not os.path.exists(path):
        real = icfcheck.real_icf_array(build)
        secs = icfcheck.model_input(build, objs(build), [])
        extra = []
        for b, arr in zip(icfcheck.BUCKETS, real + [[]] * (len(icfcheck.BUCKETS) - len(real))):
            n = len([x for x in secs if x['bucket'] == b])
            extra.append(arr[n:])
        json.dump(extra, open(path, 'w'))
    return [[tuple(x) for x in ex] for ex in json.load(open(path))]


def model(build=BUILD, refresh=False):
    """(sections, owner, aux) of the current link."""
    ob = objs(build)
    secs = icfcheck.model_input(build, ob, lib_array(build, refresh))
    aux = icfcheck.aux_sections(build, ob)
    owner = {}
    for o in ob:
        for s in icfcheck.code_comdats(os.path.join(build, o)):
            owner.setdefault(s['name'], o[:-4])
    return secs, owner, aux


def layout(secs, m):
    """Survivor layout: per kept .text survivor in link order, its group members joined by '|'."""
    groups = {}
    for k, v in m.items():
        groups.setdefault(v, []).append(k)
    out = []
    for s in secs:
        n = s['name']
        if s['bucket'] != '.text' or n.startswith('<') or s.get('removed') or m.get(n, n) != n:
            continue
        mem = sorted(x for x in groups.get(n, [n]) if not x.startswith('<'))
        out.append('|'.join(mem))
    return out


def live_groups(secs, m):
    """{survivor: sorted live members} of the .text fold groups with >= 2 live members."""
    g = {}
    for s in secs:
        n = s['name']
        if s.get('bucket', '.text') == '.text' and not n.startswith('<') and not s.get('removed'):
            g.setdefault(m.get(n, n), []).append(n)
    return {k: sorted(v) for k, v in g.items() if len(v) > 1}


def check_groups(secs, aux, want, m=None):
    """want: the icf_want_from_image.py format ({'groups': [{'members', 'keep'}]}).  Returns the
    wrong groups as strings: survivor not one of the original's copies, or a fold group whose
    live members differ from the want's (empty list: every survivor right)."""
    if m is None:
        m = linkicf.fold([dict(s) for s in secs], aux=aux)
    ours = live_groups(secs, m)
    bykey = {tuple(g['members']): g for g in want['groups']}
    out = []
    for rep, mem in ours.items():
        g = bykey.pop(tuple(mem), None)
        if g is None:
            out.append('group not in want: %s' % rep)
        elif g['keep'] and rep not in g['keep']:
            out.append('survivor %s, want %s' % (rep, ' or '.join(g['keep'])))
    out += ['want group missing: %s' % g['members'][0] for g in bykey.values()]
    if not out:
        import icf_want_from_image
        out += ['order: %s before %s' % xy for xy in
                icf_want_from_image.order_errors(secs, m, want['groups'], want.get('anchors', []))]
    return out


def wrong(secs, aux, want):
    """Wrong survivors (empty list: every survivor right).  want: the address-derived format
    of icf_want_from_image.py (check_groups), or the old kept-section layout list (indices where
    the layout differs)."""
    if isinstance(want, dict):
        return check_groups(secs, aux, want)
    lay = layout(secs, linkicf.fold([dict(s) for s in secs], aux=aux))
    if len(lay) != len(want):
        return ['length %d vs %d' % (len(lay), len(want))]
    return [i for i, (a, b) in enumerate(zip(lay, want)) if a != b]


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--refresh', action='store_true')
    ap.add_argument('--save-want', action='store_true')
    a = ap.parse_args(argv)
    if a.save_want:
        raise SystemExit('the want is derived from the original image: icf_want_from_image.py utils --write')
    secs, owner, aux = model(refresh=a.refresh)
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    want = json.load(open(WANT))
    if isinstance(want, dict):
        bad = check_groups(secs, aux, want, m)
        for x in bad:
            print(' ', x[:200])
        print('%d wrong fold groups (of %d)' % (len(bad), len(want['groups'])))
        return
    lay = layout(secs, m)
    import difflib
    moved = 0
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, lay, want, autojunk=False).get_opcodes():
        if op == 'equal':
            continue
        moved += max(i2 - i1, j2 - j1)
        for x in lay[i1:i2]:
            print('  ours %3d  %s  (%s)' % (i1, x[:110], owner.get(x.split('|')[0], '?')))
        for y in want[j1:j2]:
            print('  want %3d  %s  (%s)' % (j1, y[:110], owner.get(y.split('|')[0], '?')))
        print()
    print('%d kept-section positions differ' % moved)


if __name__ == '__main__':
    main(sys.argv[1:])
