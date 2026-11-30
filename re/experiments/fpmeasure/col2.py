"""col2.py FUNC [N]: CTerrainCollider::Collide ('collide') and CollidePair ('pair'), original vs ours, realistic
geometry (scene units = 10 m).  Kernel math imports modelled identically on both sides (Python, float-rounded):
VectorInverseTransform / VectorInverseRotate (h9), MatrixProduct / MatrixProductWithTranspose (here), Normalize
(x87 code), FastNormalize (h9).  Collide: the virtual Constrain (CMoveConstraint slot 0) is modelled by the
source's algorithm in Python on the object's constraint state (so its own 1-ulp form is NOT part of this run;
Constrain is measured on its own by col.py); the static-object path is not exercised (g_StaticObjects 0).
CollidePair: SweptSphere and its TransformPoint run for real (followed: the measurement includes SweptSphere's
own difference), GetCenter is real code (lea eax, [ecx + 0x1c]).
"""
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fpm  # noqa: E402
from fpm import Mem, F, B, E, h9  # noqa: E402
import torp  # noqa: E402
import col  # noqa: E402
from col import rotm, unitv, r32, matvec, matTvec  # noqa: E402

NEW, ORIG = col.NEW, col.ORIG
G_COL, G_STAT = '?g_ColisionableObjects@@3PAUsAutoList@@A', '?g_StaticObjects@@3PAUsAutoList@@A'
ISBB = 'imp:utils.dll!?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z'


def _rd(uc, a, n):
    return list(struct.unpack('<%df' % n, bytes(uc.mem_read(a, 4 * n))))


def out_mp(uc, args):           # MatrixProduct(r, a, b): r[i][j] = sum_k b[i][k] a[k][j]
    a, b = _rd(uc, args[1], 9), _rd(uc, args[2], 9)
    h9._wr(uc, args[0], [sum(b[3 * i + k] * a[3 * k + j] for k in range(3)) for i in range(3) for j in range(3)])


def out_mpt(uc, args):          # MatrixProductWithTranspose(r, a, b): r[i][j] = sum_k b[k][i] a[k][j]
    a, b = _rd(uc, args[1], 9), _rd(uc, args[2], 9)
    h9._wr(uc, args[0], [sum(b[3 * k + i] * a[3 * k + j] for k in range(3)) for i in range(3) for j in range(3)])


def out_constrain(uc, args):    # CMoveConstraint::Constrain (ColisionableObject.cpp) on the state at this
    this, fr, to = args[0], args[1], args[2]
    st = _rd(uc, this + 4, 4)
    n, dep = st[:3], st[3]
    f = _rd(uc, fr, 3)
    f32 = r32
    if dep == 0.0:
        ln = math.sqrt(sum(x * x for x in f)) or 1.0
        h9._wr(uc, this + 4, [x / ln for x in f] + [ln])
        h9._wr(uc, to, f)
        return
    d = f32(n[0] * f[0] + (n[1] * f[1] + n[2] * f[2]))
    if d >= 0 and d > dep:
        dep = d
    t = [f[i] - n[i] * d for i in range(3)]
    nn = [n[i] * dep + t[i] for i in range(3)]
    ln = math.sqrt(sum(x * x for x in nn)) or 1.0
    h9._wr(uc, to, t)
    h9._wr(uc, this + 4, [x / ln for x in nn] + [ln])


h9.OUT['?MatrixProductWithTranspose@'] = out_mpt
h9.OUT['?MatrixProduct@@'] = out_mp
h9.OUT['?Constrain@CMoveConstraintV@'] = out_constrain


def wmat(R, t):
    return R + list(t)


def put_world(f, base, R, t):
    for i in range(9):
        f[base + 4 * i] = F(R[i])
    for j in range(3):
        f[base + 0x24 + 4 * j] = F(t[j])


# --------------------------------------------------------------------------------------------- Collide
CNODE = 0x60000000       # the collisionable-object list node: always Mem's first object (g_ColisionableObjects)
TCOUNT_AT = 0x5f000100


def b_collide(rng, m):
    cnode = m.obj({})                                   # (first: CNODE)
    assert cnode == CNODE
    Rc = rotm(rng)
    tc, mag = col.world(rng)
    half = [rng.uniform(1.0, 1.8), rng.uniform(1.0, 2.5), rng.uniform(5.0, 12.5)]     # beam, height, length
    box = [-half[0], -rng.uniform(0.8, 1.5), -half[2], half[0], half[1], half[2] * rng.uniform(0.9, 1.0)]
    geo = m.obj({0x94: F(max(half) * 1.1)})       # sGeometry::radius (+0x94)
    cf = {0x28: geo}
    put_world(cf, 0x6c, Rc, tc)
    co = m.obj(cf, vt=m.vtable({}, prefix='sObjectC'))
    colo = m.obj({0x2c: co, **{0x154 + 4 * i: F(box[i]) for i in range(6)}}, vt=m.vtable({}, prefix='CColObj'))
    m.put(cnode, {4: 0, 0xc: colo})
    rad = rng.uniform(0.1, 1.0)
    # the object's position in the ship's frame: inside the ellipsoid (pushed out) or near it
    u = unitv(rng)
    s = rng.choice((rng.uniform(0.3, 0.99), rng.uniform(0.9, 1.1), rng.uniform(0.98, 1.02)))
    ext = [abs(box[(u[i] >= 0) * 3 + i]) * 1.2 + rad + 0.1 for i in range(3)]
    dl = [u[i] * ext[i] * s for i in range(3)]
    pw = [x + y for x, y in zip(matTvec(Rc, dl) if rng.random() < 0.5 else matvec(Rc, dl), tc)]
    Rp = rotm(rng)
    parent = m.obj({**{0x6c + 4 * i: F(Rp[i]) for i in range(9)}, 0x90: F(tc[0] + rng.uniform(-50, 50)),
                    0x94: F(0.0), 0x98: F(tc[2] + rng.uniform(-50, 50))}, vt=m.vtable({}, prefix='sObjectP'))
    obj = m.obj({0x2c: parent, 0x90: F(pw[0]), 0x94: F(pw[1]), 0x98: F(pw[2])}, vt=m.vtable({}, prefix='sObjectO'))
    terr = rng.random() < 0.35
    th = m.obj({0x18: F(0.0), 0x1c: F(1.0), 0x20: F(0.0), 0x3c: F(10 ** rng.uniform(-3, -0.5))})
    if terr:
        nn = unitv(rng)
        nn = [nn[0] * 0.3, abs(nn[1]) + 0.5, nn[2] * 0.3]
        ln = math.sqrt(sum(x * x for x in nn))
        m.put(th, {0x18: F(nn[0] / ln), 0x1c: F(nn[1] / ln), 0x20: F(nn[2] / ln)})
    m.over[TCOUNT_AT] = struct.pack('<I', 0)
    code = ('a1' + struct.pack('<I', TCOUNT_AT).hex() + '85c0' + '750e' + 'ff05' + struct.pack('<I', TCOUNT_AT).hex() +
            'b8' + struct.pack('<I', th if terr else 0).hex() + 'c20c00' + '31c0' + 'c20c00')
    mgr = m.obj({}, vt=m.vtable({15: ('p:TerrainCollide', 0xc)}, prefix='ColMgr'))
    col.CODE[torp.C.mname('p:TerrainCollide', 'ColMgr')] = code
    cvt = m.vtable({0: ('v:Constrain', 8), 1: ('v:Clear', 4), 2: ('v:Reset', 0)}, prefix='CMoveConstraintV')
    if rng.random() < 0.4:
        cn, cd = [0.0, 0.0, 0.0], 0.0
    else:
        cn, cd = unitv(rng), 10 ** rng.uniform(-3, -0.7)
    mask = rng.choice((0xffffffff, 0xffffffff, 4, 5))
    this = m.obj({0x2c: obj, 0x48: cvt, 0x4c: F(cn[0]), 0x50: F(cn[1]), 0x54: F(cn[2]), 0x58: F(cd), 0x5c: F(rad),
                  0x68: mgr, 0x70: F(pw[0]), 0x74: F(pw[1]), 0x78: F(pw[2]), 0x7c: mask},
                 vt=m.vtable({}, prefix='TC'))
    return {'ecx': this}, [], 'mag=%s s=%.3f terr=%d mask=%x' % (mag, s, terr, mask), {'this': this, 'obj': obj}


# --------------------------------------------------------------------------------------------- CollidePair
def ship(m, rng, R, t, Rprev, tprev, nz, zvt):
    """A ColisionableObject view with nz zone controllers (each 1-4 collision spheres along the hull)."""
    rf = {}
    put_world(rf, 0x6c, R, t)
    root = m.obj(rf, vt=m.vtable({}, prefix='sObjectR'))
    nxt = 0
    spheres = []
    for zi in range(nz):
        if zi == 0 and rng.random() < 0.5:
            zo = root
            Rz, tz = R, t
        else:
            off = [rng.uniform(-1, 1), rng.uniform(-0.5, 1.5), rng.uniform(-8, 8)]
            Rz, tz = R, [a + b for a, b in zip(matvec(R, off), t)]
            zf = {0x2c: root, 0xaf: B(1)}
            put_world(zf, 0x6c, Rz, tz)
            zo = m.obj(zf, vt=m.vtable({}, prefix='sObjectZ'))
        n = rng.randint(1, 4)
        data = {}
        allz = m.alloc(0x2c * n + 0x10)
        for i in range(n):
            c = [rng.uniform(-1.5, 1.5), rng.uniform(-1.0, 1.0), rng.uniform(-12, 12)]
            r = rng.uniform(0.5, 3.0)
            base = allz + 0x2c * i
            m.put(base, {0: zvt, 4: 0, 8: 0, 0xc: B(1), 0x10: F(-1.0), 0x14: 0, 0x18: 0, 0x1c: F(c[0]),
                         0x20: F(c[1]), 0x24: F(c[2]), 0x28: F(r)})
            spheres.append((zo, Rz, tz, c, r))
        mesh = m.obj({0x14: allz, 0x18: n})
        zc = m.obj({0x2c: mesh, 0x30: zo})
        nxt = m.obj({4: nxt, 0xc: zc})
    lf = {}
    for i in range(9):
        lf[0xd4 + 4 * i] = F(Rprev[i])
    for j in range(3):
        lf[0xf8 + 4 * j] = F(tprev[j])
    obj = m.obj({0x44: nxt, 0xd0: 1, 0x2c: root, **lf}, vt=m.vtable({}, prefix='ColObj'), size=0x200)
    return obj, spheres


def b_pair(rng, m):
    zvt = m.vtable({7: ('p:GetCenter', 0)}, prefix='CSphereZone')
    col.CODE[torp.C.mname('p:GetCenter', 'CSphereZone')] = '8d411cc3'
    Ra = rotm(rng)
    ta, mag = col.world(rng)
    dt = rng.choice((0.01, 1 / 30.0, 1 / 20.0))
    va = [rng.uniform(-1.5, 1.5), 0.0, rng.uniform(-1.5, 1.5)]
    vb = [rng.uniform(-1.5, 1.5), 0.0, rng.uniform(-1.5, 1.5)]

    def prev(R, t, v):
        yaw = rng.uniform(-0.02, 0.02) * dt
        Ry = torp.setrot_matrix(0.0, r32(yaw), 0.0, 2)
        Rp = [sum(R[3 * i + k] * Ry[3 * k + j] for k in range(3)) for i in range(3) for j in range(3)]
        return [r32(x) for x in Rp], [r32(t[i] - v[i] * dt) for i in range(3)]
    a, sa = ship(m, rng, Ra, ta, *prev(Ra, ta, va), rng.randint(1, 2), zvt)
    # place b so that one of its spheres is at contact distance (+- the frame motion) from one of a's
    Rb = rotm(rng)
    za, Rza, tza, ca, raa = rng.choice(sa)
    wa = [x + y for x, y in zip(matvec(Rza, ca), tza)]
    cb = [rng.uniform(-1.5, 1.5), rng.uniform(-1.0, 1.0), rng.uniform(-12, 12)]
    rb_ = rng.uniform(0.5, 3.0)
    d = unitv(rng)
    d[1] *= 0.2
    step = math.sqrt(sum((va[i] - vb[i]) ** 2 for i in range(3))) * dt
    gap = rng.choice((step * rng.uniform(-1, 2), rng.uniform(-0.2, 0.5), rng.uniform(0, 5)))
    wb = [wa[i] + d[i] * (raa + rb_ + gap) for i in range(3)]
    tb = [wb[i] - matvec(Rb, cb)[i] for i in range(3)]
    b, sb = ship(m, rng, Rb, tb, *prev(Rb, tb, vb), rng.randint(1, 2), zvt)
    hit = m.obj({}, size=0x80)
    for i in range(0x48 // 4):
        m.put(hit, {4 * i: 0})
    return {}, [a, b, hit], 'mag=%s gap=%.4f step=%.4f' % (mag, gap, step), {'hit': hit}


FUNCS = {
    'collide': ('?Collide@CTerrainCollider@@QAE_NXZ', b_collide),
    'pair': ('?CollidePair@@YA_NPAVColisionableObject@@0PAUSColPair@@@Z', b_pair),
}
FINAL = {
    'collide': lambda w: w.startswith('obj+') or w.startswith('this+'),
    'pair': lambda w: w.startswith('hit+'),
}


def run(name, n, seed=77):
    sym, builder = FUNCS[name]
    if name == 'collide':
        ctx0 = None
        sets = [(G_COL, 0, CNODE, 4), (G_STAT, 0, 0, 4)]
        names = [(G_COL, 0x100202d4, None), (G_STAT, 0x100206dc, None)]
        follow = []
    else:
        sets, names, follow = [], [], ['?SweptSphere@@YAMPAM0000@Z', '?TransformPoint@@YAXPAM00@Z']
    # our addresses of the named statics
    import emucheck as EE
    nside = EE.Side('new', NEW, map_path=os.path.splitext(NEW)[0] + '.map')
    names = [(nm, o, nside.by_name[nm]) for nm, o, _ in names]
    ctx = fpm.Ctx('sh3collisions', NEW, ORIG, sym, follow=follow, sets=sets, names=names,
                  code={col.NORMALIZE: col.NORM_CODE})
    E.DEREF = 12
    st = fpm.Stats(final=FINAL[name])
    rng = random.Random(seed)
    nret = [0, 0]
    for i in range(n):
        m = Mem()
        col.CODE.clear()
        regs, args, label, info = builder(rng, m)
        ctx.LABELS = [(v, 0x200, k) for k, v in info.items() if isinstance(v, int)]
        for k, h in col.CODE.items():
            E.INTRINSICS[k] = bytes.fromhex(h)
        for cw in fpm.STD:
            ra, rb = ctx.case(m, regs, args, seed=5, case=i, fpcw=cw)
            res = ctx.analyse(ra, rb)
            st.add(cw, res, ra, rb, label)
        nret[ra['regs']['eax'] & 1] += 1
        if '-v' in sys.argv and i < 4:
            print(label, ra['outcome'], rb['outcome'], [sorted(c['callee'])[0][:34] for c in ra['calls']][:14],
                  len(ra['writes']), ra['regs']['eax'] & 0xff)
    print('%s: return true in %d of %d cases (24-bit run)' % (name, nret[1], n))
    return st


if __name__ == '__main__':
    import time
    name = sys.argv[1]
    n = int(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2].isdigit() else 100
    t = time.time()
    st = run(name, n)
    print(st.summary(name))
    for cw in fpm.STD:
        for x in st.path_report(cw)['odd'][:6]:
            print('ODD', fpm.PREC[cw], x[4], 'path len o/n', x[6], x[7], x[5][:3])
    print('  (%.0f s)' % (time.time() - t))
