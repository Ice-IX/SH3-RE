"""e8cases.py: eosB fork E's added P8 runs (EOS1_eosB.md audit 4), CASES in p8sim/cases.py's format, run by
e8run.py (p8sim's runcases.py with this module as its `cases`).  unit_Ship / unit_Submarine / unit_Airplane ::Init
(10007450 / 10009230 / 10003600) with P8's init_env world PLUS controllers in the walks P8 left empty: the game
object's (+0x48) and the target's (+0x2c) controller lists (+0x20 controllers, +0xa0 children, +0x24 siblings)
get one or two controllers whose IsKindOf (slot 2) answers 1 (found) or 0 (walked past), so the inline
SimFindCtl walks of the parts' lookups run both ways."""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P8 = os.path.join(HERE, '..', 'p8sim')
sys.path.insert(0, P8)
import cases as P  # noqa: E402  (p8sim's: helpers and constants)
from mk8 import Heap, gobj, tree  # noqa: E402

CASES = {}
ONLY_CLASSES = os.environ.get('E8_SET') == 'classes'


def allocn(n):
    """EngAlloc as code: a counter at 0x07f00000; the n-th call returns NULL, the others 0x07000000 + count<<16
    (fork B's allocn device, runs_B.sh)"""
    return ['--mem', '07f00000=00000000', '--code', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=ff050000f007a10000f00783f8'
            '%02x7409c1e01005000000' '07c331c0c3' % n]


def add(func, *runs):
    CASES.setdefault(func, []).extend(list(r) for r in runs)


def ctl_chain(h, n, found):
    """n controllers chained by +4, each with a fake vftable whose IsKindOf (slot 2, 1 arg) answers `found`"""
    vt, base = h.vtable(16, pops={2: 4})
    nodes = [h.obj(0x40, {}) for _ in range(n)]
    for i, c in enumerate(nodes):
        h.put(c, 0, vt)
        h.put(c, 4, nodes[i + 1] if i + 1 < n else 0)
    return nodes[0] if nodes else 0, ['--ret-of', 'indirect:0x%08x=%d' % (base + 8, found)]


for f, cls in (() if ONLY_CLASSES else
               (('10007450', 'unit_Ship'), ('10009230', 'unit_Submarine'), ('10003600', 'unit_Airplane'))):
    for seed in range(8):
        rng = random.Random(100 + seed)
        h = Heap()
        nrec = rng.randint(0, 2)
        name = h.alloc(8, b'prop1\0')
        recs = h.alloc(0x40, *([0] * 16))
        part = h.obj(0xc0, {})
        air = cls == 'unit_Airplane'
        for i in range(nrec):
            h.put(recs, 0x20 * i + 0x10, part if air else rng.choice([name, 0]))
        extra = {0x320: recs if nrec else 0, 0x324: nrec, 0x2d4: part if air else rng.choice([0, name]),
                 0x2d8: rng.choice([0, name]),
                 0x188: rng.choice([10.0, 50.0]), 0x184: rng.choice([0.1, 0.3, 0.9]),
                 0x310: rng.choice([0.0, 1000.0]), 0x318: rng.choice([0.0, 20.0])}
        if cls == 'unit_Submarine':
            extra.update({0x298: 0x3fed0000, 0x29c: rng.randint(0, 2)})
        o, _ = P.init_env(h, rng, cls, extra)
        found = seed % 2
        n = 1 + (seed // 2) % 2
        lists = {}
        ro = []
        for where in (0x20, 0xa0, 0x24):
            if (seed >> 2) % 3 == {0x20: 0, 0xa0: 1, 0x24: 2}[where] or seed < 2:
                head, r = ctl_chain(h, n, found)
                lists[where] = head
                ro = r                              # (one answer per run: every walk sees the same kind)
        if lists.get(0xa0):                          # a child object holds the controllers, not the list itself
            child = h.obj(0xc0, {0x20: lists[0xa0], 0x24: 0, 0xa0: 0})
            lists[0xa0] = child
        if lists.get(0x24):
            sib = h.obj(0xc0, {0x20: lists[0x24], 0x24: 0, 0xa0: 0})
            lists[0x24] = sib
        g = {0xb4: 0, 0x20: lists.get(0x20, 0), 0xa0: lists.get(0xa0, 0), 0x24: lists.get(0x24, 0)}
        o += gobj(P.GAME, g) + gobj(P.OBJ, {0x30: 0, 0x20: lists.get(0x20, 0), 0xa0: lists.get(0xa0, 0),
                                              0x24: lists.get(0x24, 0), 0x28: P.GEOM})
        o += gobj(0x3feb0000, {0x20: 0, 0x2c: P.OBJ})
        o += ['--ret-of', '%s=%d' % (P.BASE_INIT[f], 0),
              '--ret-of', '?SimFindByName@@YAPAUsObject@@PAU1@PBD@Z=0x%08x' % rng.choice([0, 0x3feb0000])] + ro
        add(f, ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o +
            tree(6, P.BASE_INIT[f].split('@')[0][1:] + '@' + P.BASE_INIT[f].split('@')[1], 'SimFindCtl',
                 'SimFindByName') + P.msgnet(h) + h.opts())

# the class constructors (no inputs; P8 ran each with every allocation succeeding): EngAlloc failing at its
# n-th call, n = 1 .. the number of property allocations, so each `new` result's NULL test goes the other way;
# the base-class constructor chain followed (tree(4)) as P8's second set
for f, nmax in (('10008710', 64), ('100047c0', 23), ('10006800', 48), ('1002fab0', 12), ('100031e0', 40),
                ('1002e730', 4), ('1002f670', 3), ('10015900', 3), ('1002e460', 2)):
    for n in range(1, nmax + 1):
        if f in ('10006800', '100031e0', '10008710'):
            # (LTCG convention of both links: `this` on the stack, ret 4; the inherited property tree, P8's set)
            h = Heap()
            add(f, ['--cases', '2', 'nofp'] + P.args(P.k(P.THIS)) + gobj(P.THIS, {0x18: P.proptree(h, n)}) +
                allocn(n) + tree(4) + h.opts())
        else:
            add(f, ['--cases', '2', 'nofp'] + allocn(n) + tree(4))

