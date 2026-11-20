"""Two-edit search over the an_icf.py model (drop up to two dead COMDATs of ours, optionally
plus one dead node of an existing key): prints the edit sets that give every wanted survivor.

Usage: an_icfsearch.py anim|particles [--adds]
"""
import copy
import itertools
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import an_icf  # noqa: E402
import icfcheck  # noqa: E402
import mt_icf  # noqa: E402


def main(argv):
    t = argv[0]
    mt_icf.BUILD, mt_icf.OBJS, mt_icf.WANT = an_icf.TARGETS[t]
    # work on a snapshot: header_guard / other relinks rewrite the build directory meanwhile
    import shutil
    import tempfile
    snap = tempfile.mkdtemp(prefix='an_icfsearch_')
    for f in os.listdir(mt_icf.BUILD):
        if os.path.isfile(os.path.join(mt_icf.BUILD, f)):
            shutil.copy(os.path.join(mt_icf.BUILD, f), snap)
    mt_icf.BUILD = snap
    mt_icf.CACHE = os.path.join(an_icf.HERE, 'an_icf_crt_%s.json' % t)
    extra = mt_icf.crt_keys()
    base = icfcheck.model_input(mt_icf.BUILD, mt_icf.OBJS, extra)
    ours = [s for s in base if not s['name'].startswith('<lib')]
    libs = [s for s in base if s['name'].startswith('<lib')]
    dead = [s['name'] for s in ours if s.get('removed')]
    keys = sorted({(len(s['data']), len(s['relocs'])) for s in ours})

    def build(drop, add=()):
        o = [s for s in ours if s['name'] not in drop]
        for pos, size, nrel in add:
            o.insert(pos, {'name': '<dead>', 'data': bytes([0x90 + pos % 7]) * size, 'bucket': '.text',
                           'removed': True, 'relocs': [(4 * j, 6, '<d%d_%d>' % (pos, j)) for j in range(nrel)]})
        return copy.deepcopy(o + libs)
    best = (-1, None)
    for k in (0, 1, 2):
        for drop in itertools.combinations(dead, k):
            sc = mt_icf.score(mt_icf.run(build(drop)))
            if sc > best[0]:
                best = (sc, drop)
            if sc == len(mt_icf.WANT):
                print('drop', drop)
    print('best drops', best)
    if '--adds' in argv:
        for drop in [()] + [(d,) for d in dead]:
            for pos in range(len(ours) + 1):
                for size, nrel in keys:
                    if mt_icf.score(mt_icf.run(build(drop, [(pos, size, nrel)]))) == len(mt_icf.WANT):
                        print('drop', drop, 'add', (pos, size, nrel), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
