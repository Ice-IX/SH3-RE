"""P3_GEN generators of eosB fork A (EOS1_eosB.md, audit 4).  gen_sticks: IntersectBBwithBB (Utils 0x10004850) with
two long thin boxes ("sticks") whose centres are near each other and whose axes are random, so that the face
axes overlap and the edge-cross axes (the last 7 separating-axis tests, never separating in P3's gen_bb runs)
decide.  Uses P3's gen_geom helpers (read only)."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'p3'))
import gen_geom as G  # noqa: E402


def gen_vecobj_null(rng, case, regs, args, ov):
    """P3's gen_vecobj (operator= / copy ctor of TVector-member classes), then in each object a random half of the
    TVectors made empty with a NULL data pointer (P3's always had storage: the `data == NULL` branches of the
    element copy / free were one way)."""
    import struct
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'p3'))
    import gen_misc as M
    M.gen_vecobj(rng, case, regs, args, ov)
    offs = [int(x, 16) for x in os.environ.get('P3_VECS', '10,20,30,40,50').split(',')]
    for base in (M.BASE, M.BASE + 0x10000):
        o = bytearray(ov[base])
        for off in offs:
            if rng.random() < 0.5:
                o[off + 4:off + 16] = struct.pack('<IIi', 0, 0, 0)
        ov[base] = bytes(o)


def _stick(rng):
    ln, th = rng.uniform(2, 6), rng.uniform(0.02, 0.2)
    ax = rng.randrange(3)
    lo, hi = [-th] * 3, [th] * 3
    lo[ax], hi[ax] = -ln, ln
    return G.f32(*(lo + hi))


def gen_sticks(rng, case, regs, args, ov):
    ov[G.BASE] = G.transform(rng, False, 0.3)
    ov[G.BASE + 0x100] = _stick(rng)
    ov[G.BASE + 0x200] = G.transform(rng, rng.random() < 0.2, 0.3)
    ov[G.BASE + 0x300] = _stick(rng)
    args[0:4] = [G.BASE, G.BASE + 0x100, G.BASE + 0x200, G.BASE + 0x300]
