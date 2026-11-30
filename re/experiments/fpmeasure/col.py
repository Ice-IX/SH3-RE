"""col.py FUNC [N] [--steps K --starts S]: SH3Collisions functions, original vs ours, realistic geometry.

Scene units = 10 m (ships 5-25 units long, zone spheres 0.2-3 units, contact depths 0.001-0.3 units, speeds
0-1.5 units/s, frame motion 0.0005-0.08 units, world coordinates up to 2e5 units).  Kernel math imports are
modelled identically on both sides: Normalize as x87 code (returns the length), VectorInverseRotate /
VectorInverseTransform / MatrixProductWithTranspose by h9 / local OUT hooks (Python, float-rounded results).
FUNC: swept | constrain | ios | ib | push | pair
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

NEW = os.environ.get('FPM_COL_NEW') or os.path.join(fpm.BUILD, 'dlls', 'sh3collisions', 'SH3Collisions.act')
ORIG = r'E:\SH3\vanilla\steam\SH3Collisions.act'
r32 = torp.r32
NORMALIZE = 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z'
NORM_CODE = ('8b442408' 'd900' 'd8c8' 'd94004' 'd8c8' 'dec1' 'd94008' 'd8c8' 'dec1' 'd9fa' '8b4c2404'
             'd900' 'd8f1' 'd919' 'd94004' 'd8f1' 'd95904' 'd94008' 'd8f1' 'd95908' 'c3')
XFORM_FOLLOW = ['100016a0=' + '%08x']       # TransformPoint: filled in make_ctx (our address from the map)
CONST_AT = 0x5f000000        # per-case constants returned by float stubs (fld dword [CONST_AT + 4i]; ret n)


def fret_code(i, pop):
    return 'd905' + struct.pack('<I', CONST_AT + 4 * i).hex() + ('c2%s' % struct.pack('<H', pop).hex() if pop else 'c3')


def rotm(rng, big=False):
    yaw = rng.uniform(-math.pi, math.pi)
    pitch = rng.uniform(-0.15, 0.15) if not big else rng.uniform(-1.2, 1.2)
    roll = rng.uniform(-0.3, 0.3) if not big else rng.uniform(-1.2, 1.2)
    return torp.setrot_matrix(r32(pitch), r32(yaw), r32(roll), 2)


def unitv(rng):
    while True:
        v = [rng.gauss(0, 1) for _ in range(3)]
        n = math.sqrt(sum(x * x for x in v))
        if n > 1e-3:
            return [x / n for x in v]


def world(rng):
    mag = rng.choice(('near', 'mid', 'far'))
    def c():
        v = rng.uniform(0, 100) if mag == 'near' else (10 ** rng.uniform(2, 4) if mag == 'mid' else 10 ** rng.uniform(4, 5.3))
        return v * rng.choice((-1, 1))
    return [c(), rng.uniform(-3, 1), c()], mag


def fl(m, vals):
    return m.obj({4 * i: F(v) for i, v in enumerate(vals)}, size=max(0x40, 4 * len(vals) + 4))


def matvec(M, v):
    return [M[3 * i] * v[0] + M[3 * i + 1] * v[1] + M[3 * i + 2] * v[2] for i in range(3)]


def matTvec(M, v):
    return [M[j] * v[0] + M[3 + j] * v[1] + M[6 + j] * v[2] for j in range(3)]


# --------------------------------------------------------------------------------------------- the functions
def b_swept(rng, m):
    """SweptSphere(s1, p1, s2, p2, tr): two zone spheres moving in a's frame; tr places b's sphere near a's."""
    r1, r2 = rng.uniform(0.2, 3.0), rng.uniform(0.2, 3.0)
    s1 = [rng.uniform(-12, 12), rng.uniform(-1.5, 2.0), rng.uniform(-3, 3)]
    R = rotm(rng)
    s2 = [rng.uniform(-12, 12), rng.uniform(-1.5, 2.0), rng.uniform(-3, 3)]
    d = unitv(rng)
    step = rng.choice((rng.uniform(0.0005, 0.01), rng.uniform(0.01, 0.08)))
    gap = rng.choice((step * rng.uniform(-1.0, 2.0), step * rng.uniform(-0.5, 1.0), rng.uniform(-0.3, 0.3),
                      rng.uniform(0.0, 3.0)))
    c = [s1[i] + d[i] * (r1 + r2 + gap) for i in range(3)]
    Rs2 = matvec(R, s2)
    t = [c[i] - Rs2[i] for i in range(3)]
    va, vb = unitv(rng), unitv(rng)
    # s1 / s2 are the current centres, p1 / p2 the previous ones (CollidePair: p = the saved transform's
    # position in the current frame): the spheres were further apart along d by up to 2 steps (closing)
    p1 = [s1[i] + va[i] * step * 0.3 for i in range(3)]
    p2 = [c[i] + d[i] * step * rng.uniform(0, 2) + vb[i] * step * 0.3 for i in range(3)]
    args = [fl(m, s1 + [r1]), fl(m, p1), fl(m, s2 + [r2]), fl(m, p2), fl(m, R + t)]
    return {}, args, 'gap=%.3f step=%.4f' % (gap, step), {}


def b_constrain(rng, m, state=None):
    """CMoveConstraint::Constrain(from, to): this = {vptr, normal +4, depth +0x10}; a push vector from."""
    if state is None:
        if rng.random() < 0.3:
            n, dep = [0.0, 0.0, 0.0], 0.0
        else:
            n, dep = unitv(rng), 10 ** rng.uniform(-3, -0.5)
    else:
        n, dep = state
    mag = 10 ** rng.uniform(-3, -0.5)
    fr = [x * mag for x in unitv(rng)]
    if n != [0.0, 0.0, 0.0] and rng.random() < 0.5:      # a push mostly along the existing normal
        fr = [n[i] * mag * rng.uniform(0.5, 1.5) + fr[i] * 0.3 for i in range(3)]
    vt = m.vtable({}, prefix='CMoveConstraint')
    this = m.obj({4: F(n[0]), 8: F(n[1]), 0xc: F(n[2]), 0x10: F(dep)}, vt=vt)
    to = fl(m, [0.0, 0.0, 0.0])
    return {'ecx': this}, [fl(m, fr), to], 'dep=%.3g mag=%.3g' % (dep, mag), {'this': this, 'to': to}


def rigid_body(m, rng, prefix, vel, fac_i):
    """A CRigidBody view: slot 26 GetPointVelocity (OUT hook: a constant velocity + w x r), 27 GetPairFactor,
    28 GetFactor (x87 code: per-case constants), 29 ApplyImpulse (stub: its impulse vector compared)."""
    vt = m.vtable({25: ('f:GetEnergy', 0), 26: ('v:GetPointVelocity', 8), 27: ('f:GetPairFactor', 16),
                   28: ('f:GetFactor', 8), 29: ('v:ApplyImpulse', 8)}, prefix=prefix)
    R = rotm(rng)
    f = {0x8c + 4 * i: F(R[i]) for i in range(9)}
    body = m.obj(f, vt=vt, size=0x200)
    BODYVEL[body] = vel
    CODE[torp.C.mname('f:GetFactor', prefix)] = fret_code(fac_i, 8)
    CODE[torp.C.mname('f:GetPairFactor', prefix)] = fret_code(fac_i + 1, 16)
    return body, R


BODYVEL = {}
CODE = {}


def out_gpv(uc, args):
    v = BODYVEL.get(args[0])
    if v is not None:
        h9._wr(uc, args[1], v)


h9.OUT['?GetPointVelocity@'] = out_gpv


def inv_mass(rng):
    # 1 / effective mass in game units: ships 500 t .. 50000 t, boats / debris lighter
    return 10 ** rng.uniform(-7.7, -2.0)


def b_ios(rng, m):
    """ImpulseOnSurface(body, rebound, p, n): a hull against the sea floor / a static object."""
    v = [rng.uniform(-1.5, 1.5), rng.uniform(-0.5, 0.5), rng.uniform(-1.5, 1.5)]
    body, R = rigid_body(m, rng, 'CRigidBodyA', v, 0)
    n = unitv(rng)
    if rng.random() < 0.8:          # approaching (vn < 0) in most calls that reach here
        vn = sum(v[i] * n[i] for i in range(3))
        if vn > 0:
            n = [-x for x in n]
    p, mag = world(rng)
    fa = inv_mass(rng)
    m.over[CONST_AT] = struct.pack('<f', fa)
    m.over[CONST_AT + 4] = struct.pack('<f', fa)
    return {}, [body, fpm.u32(rng.choice((0.0, 0.2, rng.uniform(0, 1)))), fl(m, p), fl(m, n)], \
        'mag=%s fa=%.3g' % (mag, fa), {}


def b_ib(rng, m):
    """ImpulseBetween(a, b, rebound, pa, pb, hit): two hulls in contact (normal in hit +0x10)."""
    va = [rng.uniform(-1.5, 1.5), rng.uniform(-0.2, 0.2), rng.uniform(-1.5, 1.5)]
    vb = [rng.uniform(-1.5, 1.5), rng.uniform(-0.2, 0.2), rng.uniform(-1.5, 1.5)]
    a, _ = rigid_body(m, rng, 'CRigidBodyA', va, 0)
    b, _ = rigid_body(m, rng, 'CRigidBodyB', vb, 2)
    n = unitv(rng)
    if rng.random() < 0.8:
        vn = sum((va[i] - vb[i]) * n[i] for i in range(3))
        if vn > 0:
            n = [-x for x in n]
    p, mag = world(rng)
    pb = [p[i] + rng.uniform(-0.01, 0.01) for i in range(3)]
    fa, fb = inv_mass(rng), inv_mass(rng)
    for i, x in enumerate((fa, fa + fb, fb, fa + fb)):
        m.over[CONST_AT + 4 * i] = struct.pack('<f', x)
    hit = m.obj({0x10: F(n[0]), 0x14: F(n[1]), 0x18: F(n[2])}, size=0x80)
    return {}, [a, b, fpm.u32(rng.choice((0.0, 0.2, rng.uniform(0, 1)))), fl(m, p), fl(m, pb), hit], \
        'mag=%s' % mag, {'hit': hit}


ISM = {}


def out_ism(uc, args):
    """utl::IntersectSphereMesh(geometry, sphere, p, n, depth&): the contact point, normal (model space) and the
    distance of the centre to the mesh (< radius: a penetration of cm .. m)."""
    st = ISM.get('state')
    if not st:
        return
    k = st['k']
    st['k'] += 1
    n, depth, p = st['seq'][min(k, len(st['seq']) - 1)]
    h9._wr(uc, args[2], p)
    h9._wr(uc, args[3], n)
    h9._wr(uc, args[4], [depth])


h9.OUT['?IntersectSphereMesh@'] = out_ism


def b_push(rng, m):
    """RestrictMovement::Push(sphere): an object (radius 0.5-3 units) pushed out of a model's mesh, 4 steps."""
    r = rng.uniform(0.5, 3.0)
    pos, mag = world(rng)
    Rm, Rp = rotm(rng), rotm(rng)
    geo = m.obj({})
    model = m.obj({0x28: geo, **{0x6c + 4 * i: F(Rm[i]) for i in range(9)},
                   0x90: F(pos[0] + rng.uniform(-20, 20)), 0x94: F(pos[1]), 0x98: F(pos[2] + rng.uniform(-20, 20))},
                  vt=m.vtable({}, prefix='sObjectM'))
    parent = m.obj({**{0x6c + 4 * i: F(Rp[i]) for i in range(9)}}, vt=m.vtable({}, prefix='sObjectP'))
    obj = m.obj({0x2c: parent, 0x5c: F(pos[0]), 0x60: F(pos[1]), 0x64: F(pos[2]),
                 0x90: F(pos[0]), 0x94: F(pos[1]), 0x98: F(pos[2])}, vt=m.vtable({}, prefix='sObjectO'))
    this = m.obj({0x2c: obj, 0x94: model}, vt=m.vtable({}, prefix='RestrictMovement'))
    seq = []
    for i in range(4):
        pen = 10 ** rng.uniform(-3, -0.3) if i == 0 else 10 ** rng.uniform(-4, -1.5)
        seq.append((unitv(rng), max(r - pen, 0.0), [rng.uniform(-5, 5) for _ in range(3)]))
    ISM['state'] = {'k': 0, 'seq': seq}
    sphere = fl(m, [0.0, 0.0, 0.0, r])
    return {'ecx': this}, [sphere], 'mag=%s r=%.2f' % (mag, r), {'obj': obj, 'reset': seq}


FUNCS = {
    'swept': ('?SweptSphere@@YAMPAM0000@Z', b_swept),
    'constrain': ('?Constrain@CMoveConstraint@@UAEXAAY02M0@Z', b_constrain),
    'ios': ('?ImpulseOnSurface@@YAXPAUCRigidBody@@MPAM1@Z', b_ios),
    'ib': ('?ImpulseBetween@@YAXPAUCRigidBody@@0MPAM1PAUSColPair@@@Z', b_ib),
    'push': ('?Push@RestrictMovement@@QAEXPAM@Z', b_push),
}


def make_ctx(func, follow=()):
    return fpm.Ctx('sh3collisions', NEW, ORIG, func, follow=list(follow), code={NORMALIZE: NORM_CODE})


def run(name, n, seed=99):
    sym, builder = FUNCS[name]
    ctx = make_ctx(sym, follow=['?TransformPoint@@YAXPAM00@Z'] if name == 'swept' else [])
    E.DEREF = 12
    ctx.pre = lambda side: ISM.get('state') and ISM['state'].update(k=0)
    st = fpm.Stats(final=FINAL.get(name))
    rng = random.Random(seed)
    hits = 0
    for i in range(n):
        m = Mem()
        CODE.clear()
        regs, args, label, info = builder(rng, m)
        ctx.LABELS = [(v, 0x200, k) for k, v in info.items() if isinstance(v, int)]
        for k, h in CODE.items():
            E.INTRINSICS[k] = bytes.fromhex(h)
        for cw in fpm.STD:
            ra, rb = ctx.case(m, regs, args, seed=5, case=i, fpcw=cw)
            res = ctx.analyse(ra, rb)
            st.add(cw, res, ra, rb, label)
        if name == 'swept' and ra['st0'] != 1.0:
            hits += 1
        if '-v' in sys.argv and i < 3:
            print(label, ra['outcome'], [sorted(c['callee'])[0][:30] for c in ra['calls']], len(ra['writes']),
                  ra['st0'], rb['st0'])
    if name == 'swept':
        print('swept: %d of %d cases return a hit time < 1' % (hits, n))
    return st


FINAL = {
    'swept': lambda w: w == 'ret st0',
    'constrain': lambda w: w.startswith('this+') or w.startswith('to+'),
    'ios': lambda w: 'ApplyImpulse' in w,
    'ib': lambda w: 'ApplyImpulse' in w or w.startswith('hit+'),
    'push': lambda w: w.startswith('obj+'),
}


if __name__ == '__main__':
    import time
    name = sys.argv[1]
    n = int(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2].isdigit() else 200
    t = time.time()
    st = run(name, n)
    print(st.summary(name))
    print('  (%.0f s)' % (time.time() - t))
