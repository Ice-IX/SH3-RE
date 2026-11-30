"""air.py [N] [--steps K --starts S]: unit_Airplane::vf35 (SH3SIM 0x10003990), original vs ours, realistic
flight states (metres, m/s; SimUnit.h: m_Frame at +0x8C (r 3x3, t +0x24), m_vV +0xF4, Hydro.h: m_v2A0 body
velocity, m_v2AC body angular velocity, m_300.m_f18 max speed; Airplane: +0x3D8 autopilot speed (float bits,
0 = off), +0x3DC cruise height, +0x3E0 target point).
unit_Ship::vf35 and the three SAirWing::Act calls are stubs (their own functions), FastNormalize /
VectorInverseRotate are computed (h9 OUT hooks, the same on both sides); the outputs are the arguments of
FastNormalize (d, |v|), vf41 (throttle) and the four Message calls (rudder, elevator, wings).
"""
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fpm  # noqa: E402
from fpm import Mem, F, B, E, h9  # noqa: E402
import torp  # noqa: E402  (SetRotation matrix helper)

sys.path.insert(0, fpm.P9)
import cases9_defs as C  # noqa: E402

NEW = os.environ.get('FPM_SIM_NEW') or os.path.join(fpm.BUILD, 'dlls', 'sh3sim', 'SH3Sim.act')
ORIG = r'E:\SH3\vanilla\steam\SH3Sim.act'
r32 = torp.r32


def build(rng, kind='any'):
    m = Mem()
    pitch, yaw, roll = rng.uniform(-0.3, 0.3), rng.uniform(-math.pi, math.pi), rng.uniform(-0.8, 0.8)
    if rng.random() < 0.15:
        roll = 0.0
    R = torp.setrot_matrix(r32(pitch), r32(yaw), r32(roll), 2)
    mag = rng.choice(('near', 'mid', 'far'))

    def coord():
        if mag == 'near':
            v = rng.uniform(0, 1000)
        elif mag == 'mid':
            v = 10 ** rng.uniform(3, 5)
        else:
            v = 10 ** rng.uniform(5, 6.3)       # 100 km .. 2000 km (metres)
        return v * rng.choice((-1, 1))
    alt = rng.choice((rng.uniform(5, 150), rng.uniform(100, 3000), rng.uniform(0.5, 30)))
    pos = [coord(), alt, coord()]
    vmax = rng.uniform(70.0, 150.0)
    sp = rng.uniform(0.45, 1.05) * vmax
    vb = [rng.uniform(-5, 5), rng.uniform(-5, 5), sp]
    if rng.random() < 0.03:
        vb = [0.0, 0.0, 0.0]           # parked / zero speed (the SIM-03 0/0 path)
    # world velocity = R^T vb (rows of R are the body axes) - any consistent choice
    vw = [R[0 + j] * vb[0] + R[3 + j] * vb[1] + R[6 + j] * vb[2] for j in range(3)]
    auto = 0.0 if rng.random() < 0.15 else rng.uniform(40.0, 160.0)
    cruise = rng.choice((0.0, rng.uniform(100.0, 3000.0), rng.uniform(50.0, 500.0)))
    dist = 10 ** rng.uniform(-0.5, 4.5) if rng.random() < 0.9 else rng.uniform(0.0, 1.5)
    ang = rng.uniform(-math.pi, math.pi)
    if kind == 'tie':
        # the h2 != s*s tie: a horizontal distance whose square is within an ulp of a clamp value squared
        # (s clamped to 1, 100 (target behind) or 3000), coordinates small enough for exact differences
        pos = [float(rng.randint(-2000, 2000)), alt, float(rng.randint(-2000, 2000))]
        cl = rng.choice((1.0, 100.0, 100.0, 3000.0))
        ang = rng.choice((0.0, math.pi / 2, math.pi, -math.pi / 2, math.atan2(3, 4), math.atan2(-4, 3), ang))
        dx, dz = cl * math.cos(ang), cl * math.sin(ang)
        dx, dz = r32(dx) + rng.choice((0.0, 1, -1, 2, -2)) * 2 ** (math.frexp(max(abs(dx), 1e-9))[1] - 24), r32(dz)
        tgt = [pos[0] + dx, rng.uniform(0, 3000), pos[2] + dz]
    else:
     tgt = [pos[0] + dist * math.cos(ang), rng.choice((0.0, rng.uniform(0, 3000), pos[1] + rng.uniform(-50, 50))),
           pos[2] + dist * math.sin(ang)]
    f = {0x2c: m.obj({}), 0x48: m.obj({}), 0x320: 0, 0x324: 0}
    for i in range(9):
        f[0x8c + 4 * i] = F(R[i])
    for j in range(3):
        f[0xb0 + 4 * j] = F(pos[j])
        f[0xf4 + 4 * j] = F(vw[j])
        f[0x2a0 + 4 * j] = F(vb[j])
        f[0x2ac + 4 * j] = F(rng.uniform(-0.3, 0.3))
        f[0x3e0 + 4 * j] = F(tgt[j])
    f[0x318] = F(vmax)
    f[0x3d8] = F(auto)
    f[0x3dc] = F(cruise)
    vt = C.vt(m, C.UNIT, {40: ('v:vf40', 0x10), 41: ('v:vf41', 8)}, prefix='unit_Airplane')
    this = m.obj(f, vt=vt, size=0x400)
    dt = rng.choice((0.01, 1 / 60.0, 1 / 30.0, 1 / 20.0, rng.uniform(0.01, 0.05)))
    label = 'mag=%s alt=%.0f v=%.0f auto=%.0f cruise=%.0f dist=%.3g roll=%.2f' % (mag, alt, sp, auto, cruise, dist, roll)
    return m, {'ecx': this}, [fpm.u32(dt)], {}, label, {'this': this}


def make_ctx():
    return fpm.Ctx('sh3sim', NEW, ORIG, '10003990', follow=['?SimApproach@@YA_NPAMMMM@Z'],
                   names=h9.all_names('10003990', ()))


if __name__ == '__main__':
    import time
    argv = sys.argv[1:]
    n = int(argv[0]) if argv and argv[0].isdigit() else 200
    ctx = make_ctx()
    E.DEREF = 12
    st = fpm.Stats(final=lambda w: 'vf41' in w or 'Message' in w)
    rng = random.Random(4242)
    t = time.time()
    kind = 'tie' if '--tie' in argv else 'any'
    for i in range(n):
        m, regs, args, ret_of, label, info = build(rng, kind)
        ctx.LABELS = [(info['this'], 0x400, 'this')]
        for cw in fpm.STD:
            ra, rb = ctx.case(m, regs, args, seed=3, case=i, fpcw=cw, ret_of=ret_of)
            res = ctx.analyse(ra, rb)
            st.add(cw, res, ra, rb, label)
        if '-v' in argv and i < 3:
            print(label, ra['outcome'], [sorted(c['callee'])[0][:30] for c in ra['calls']], len(ra['path']))
    print(st.summary('airplane'))
    for cw in fpm.STD:
        for x in st.path_report(cw)['odd']:
            print('ODD', fpm.PREC[cw], x[4], 'path len o/n', x[6], x[7], x[5])
    print('  (%.0f s)' % (time.time() - t))
