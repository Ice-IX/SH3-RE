"""ICF what-if for the CameraManager.act relink (copy of mt_icf.py; docs/link710-icf.md).

Runs the linkicf model on the objects of a CameraManager relink (a fresh private relink made by
freshbuild.Lazy, or the directory in $CM_ICF_BUILD; CRT keys from the real link, cached in
cm_icf_crt.json next to this file, --refresh re-dumps) and prints the survivor of every
fold group and whether it is the one the original keeps.  Options edit the model input:
  --drop NAME            remove a COMDAT of ours from the array
  --add POS:SIZE:NREL    insert a dead node with that key before index POS of our COMDATs
  --set NAME=SIZE        change a COMDAT's size
  --search               try every single --drop and every dead node (POS x keys of ours)

Usage: cm_icf.py [--drop ...] [--add ...] [--set ...] [--search] [--refresh]
"""
import argparse
import copy
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icfcheck  # noqa: E402
import linkicf  # noqa: E402

import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('cameramanager', 'CM_ICF_BUILD')   # a fresh private relink unless $CM_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\cameramanager)
OBJS = ['CameraManager.obj', 'GameCameras.obj', 'Placeholder.obj']
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cm_icf_crt.json')
# survivors of the original (fold group member -> the member whose copy the image keeps)
WANT = {
    '?GetClassID@CCameraManager@@UAEIXZ': '?GetClassID@CCameraManager@@UAEIXZ',
    '?GetClassID@CCameraManagerClass@@UAEIXZ': '?GetClassID@CCameraManager@@UAEIXZ',
    '??_GsMessageSweep@@UAEPAXI@Z': '??_GCConfiguratorSweep@@UAEPAXI@Z',
    '??_GCConfiguratorSweep@@UAEPAXI@Z': '??_GCConfiguratorSweep@@UAEPAXI@Z',
    '??_GCRuntimeCamUserData@@UAEPAXI@Z': '??_GCRuntimeCamUserData@@UAEPAXI@Z',
}


def crt_keys(refresh=False):
    """Per ICF bucket, the (size, relocation count) keys of the CRT members' COMDATs that follow
    ours in the real link's array (cached in CACHE)."""
    if refresh or not os.path.exists(CACHE):
        real = icfcheck.real_icf_array(BUILD)
        ours = icfcheck.model_input(BUILD, OBJS, [])
        extra = []
        for b, arr in zip(icfcheck.BUCKETS, real + [[]] * (len(icfcheck.BUCKETS) - len(real))):
            mine = [(len(s['data']), len(s['relocs'])) for s in ours if s['bucket'] == b]
            if arr[:len(mine)] != mine:
                raise SystemExit('object COMDAT keys differ from the link array (%s)' % b)
            extra.append(arr[len(mine):])
        json.dump(extra, open(CACHE, 'w'))
    return [[tuple(k) for k in b] for b in json.load(open(CACHE))]


def run(secs):
    m = linkicf.fold(secs, aux=icfcheck.aux_sections(BUILD, OBJS))
    return m


def score(m):
    return sum(1 for k, v in WANT.items() if m.get(k) == v)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--drop', action='append', default=[])
    ap.add_argument('--add', action='append', default=[])
    ap.add_argument('--search', action='store_true')
    ap.add_argument('--set', action='append', default=[], help='NAME=SIZE: change a COMDAT size')
    ap.add_argument('--refresh', action='store_true')
    a = ap.parse_args(argv)
    extra = crt_keys(a.refresh)
    base = icfcheck.model_input(BUILD, OBJS, extra)
    ours = [s for s in base if not s['name'].startswith('<lib')]
    for kv in a.set:
        n, size = kv.rsplit('=', 1)
        for s in ours:
            if s['name'] == n:
                s['data'] = (bytes(s['data']) + bytes(int(size)))[:int(size)]
    libs = [s for s in base if s['name'].startswith('<lib')]

    def build(drop=(), add=()):
        # model input with COMDATs dropped and dead nodes (pos, size, nrel) inserted
        o = [s for s in ours if s['name'] not in drop]
        for pos, size, nrel in sorted(add, reverse=True):
            o.insert(pos, {'name': '<dead %d:%d:%d>' % (pos, size, nrel), 'data': bytes([0x90 + pos % 7]) * size,
                           'bucket': '.text', 'removed': True,
                           'relocs': [(4 * j, 6, '<d%d_%d>' % (pos, j)) for j in range(nrel)]})
        return copy.deepcopy(o + libs)

    adds = [tuple(int(x) for x in s.split(':')) for s in a.add]
    m = run(build(a.drop, adds))
    for i, s in enumerate(ours):
        tag = ' removed' if s.get('removed') else ''
        sv = m.get(s['name'])
        note = '' if sv == s['name'] else '  -> %s' % sv
        want = WANT.get(s['name'])
        if want:
            note += '   [%s]' % ('ok' if sv == want else 'WANT %s' % want)
        print('%3d %-70s %4d %2d%s%s' % (i, s['name'][:70], len(s['data']), len(s['relocs']), tag, note))
    print('score %d/%d' % (score(m), len(WANT)))
    if a.search:
        keys = sorted({(len(s['data']), len(s['relocs'])) for s in ours})
        hits = []
        for s in ours:
            if s.get('removed'):
                if score(run(build(a.drop + [s['name']], adds))) == len(WANT):
                    hits.append('drop %s' % s['name'])
        for pos in range(len(ours) + 1):
            for size, nrel in keys:
                if score(run(build(a.drop, adds + [(pos, size, nrel)]))) == len(WANT):
                    hits.append('add %d:%d:%d' % (pos, size, nrel))
        print('\n'.join(hits) or 'no single edit')


if __name__ == '__main__':
    main(sys.argv[1:])
