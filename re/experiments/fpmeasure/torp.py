"""torp.py [N] [--steps K]: amun_Torpedo::Update (SH3SIM 0x10021fc0), original vs ours, realistic states.

Units: scene units = 10 m (Torpedo.cpp: m_vFC[0] = knots * 0.0515, -30 = 300 m).  Scenarios:
  run   : in the water, running at depth, no hit (the common case); steer none / contact / magnetic (Trace 0)
  surf  : launch / near the surface: out-of-water gravity branch, splash
  hit   : Trace returns a hull hit near the step's end point (bounce / dud / boom)
  mag   : magnetic pistol: first Trace 0, the 2 m proximity trace returns a hull point
Multi-step (--steps K): run scenario from one start, K calls of Update(dt), each side its own state.
"""
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fpm  # noqa: E402
from fpm import Mem, F, B, E, h9  # noqa: E402

sys.path.insert(0, fpm.P9)
import cases9_defs as C  # noqa: E402

NEW = os.path.join(fpm.BUILD, 'dlls', 'sh3sim', 'SH3Sim.act')
ORIG = r'E:\SH3\vanilla\steam\SH3Sim.act'
SETROT = 'imp:kernel.dll!?SetRotation@Transform3D@@QAEXMMMW4AxisMode@@@Z'
HEIGHT = C.mname('f:Height', 'CSimSea')
TRACE = C.mname('p:Trace', 'CSimHitMgr')
AXIS = [(0, 1, 2), (1, 2, 0), (2, 0, 1), (0, 2, 1), (1, 0, 2), (2, 1, 0)]


def r32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def setrot_matrix(a, b, c, mode):
    """Transform3D::SetRotation (Kernel/Math.cpp) in Python, float-rounded results: 9 floats row-major."""
    ang = [a, b, c] if mode <= 2 else [-a, -b, -c]
    ax = AXIS[mode]
    sc = []
    for k in range(3):
        x = ang[ax[k]]
        sc.append((r32(math.sin(x)) if x else 0.0, r32(math.cos(x)) if x else 1.0))
    (s0, c0), (s1, c1), (s2, c2) = sc
    m = [[0.0] * 3 for _ in range(3)]
    m[ax[0]][ax[0]] = c2 * c1
    m[ax[0]][ax[1]] = s2 * c0 + c2 * (s0 * s1)
    m[ax[0]][ax[2]] = s2 * s0 - c2 * (c0 * s1)
    m[ax[1]][ax[0]] = -(s2 * c1)
    m[ax[1]][ax[1]] = c0 * c2 - s2 * s1 * s0
    m[ax[1]][ax[2]] = s2 * s1 * c0 + s0 * c2
    m[ax[2]][ax[0]] = s1
    m[ax[2]][ax[1]] = -(s0 * c1)
    m[ax[2]][ax[2]] = c0 * c1
    return [r32(v) for row in m for v in row]


def out_setrot(uc, args):
    this = args[0]
    a, b, c = (fpm.f32(x) for x in args[1:4])
    mode = args[4] & 0xff
    mat = struct.pack('<9f', *setrot_matrix(a, b, c, mode))
    h9._wr(uc, this, list(struct.unpack('<9f', mat)))


SETROT_LOG = []


h9.OUT['?SetRotation@Transform3D@@'] = out_setrot

HEIGHT_AT = 0x5f000000      # the wave height the Height stub returns (fld dword [HEIGHT_AT]; ret 8)
HEIGHT_CODE = 'd905' + struct.pack('<I', HEIGHT_AT).hex() + 'c20800'


def build(rng, scen, steps_mode=False):
    """(mem, regs, args, ret_of, label, info) of one realistic case."""
    m = Mem()
    ovt = C.vt(m, C.OBJ, prefix='sObject')
    ret_of = {}
    yaw = rng.uniform(-math.pi, math.pi)
    pitch = rng.uniform(-0.25, 0.25)
    mag = rng.choice(('near', 'mid', 'far', 'far'))
    def coord():
        if mag == 'near':
            v = rng.uniform(0, 100)
        elif mag == 'mid':
            v = 10 ** rng.uniform(2, 4)
        else:
            v = 10 ** rng.uniform(4, 5.3)        # 100 km .. 2000 km
        return v * rng.choice((-1, 1))
    x, z = coord(), coord()
    spd_ms = 0.0 if rng.random() < 0.08 else rng.uniform(10.0, 23.0)      # 20..45 kn
    set_spd = r32(spd_ms * 0.1)
    if scen == 'surf':
        y = rng.uniform(-0.15, 0.3)
        v = [rng.uniform(-0.03, 0.03), rng.uniform(-0.6, 0.1), set_spd * rng.uniform(0.0, 1.0)]
        pitch = rng.uniform(-0.6, 0.1)
    else:
        y = -rng.uniform(0.05, 3.0)
        v = [rng.uniform(-0.05, 0.05), rng.uniform(-0.08, 0.08), set_spd * rng.uniform(0.6, 1.03)]
    rot = setrot_matrix(r32(pitch), r32(yaw), 0.0, 2)
    wave = r32(rng.uniform(-0.25, 0.25))
    m.over[HEIGHT_AT] = struct.pack('<f', wave)
    geo = m.obj({0x94: F(rng.uniform(0.25, 0.4))})
    tf = {0x28: geo, 0x2c: m.obj({}, vt=ovt)}
    for i in range(9):
        tf[0x38 + 4 * i] = F(rot[i])
    tf.update({0x5c: F(x), 0x60: F(y), 0x64: F(z)})
    tgt = m.obj(tf, vt=ovt, size=0x200)
    seavt = m.vtable({17: ('f:Height', 8)}, prefix='CSimSea')
    rngv = rng.uniform(500.0, 1250.0)
    run = rng.uniform(0.0, rngv * 0.95) if rng.random() < 0.85 else rng.uniform(0.0, 3.0)
    steer_kind = rng.choice(('none', 'contact', 'magnetic')) if scen in ('run', 'surf') else \
        ('magnetic' if scen == 'mag' else rng.choice(('none', 'contact', 'magnetic')))
    hit = 0
    own = m.obj({}, size=0x200)
    unit = 0
    hit_at = None
    if scen in ('hit', 'mag'):
        uvel = [rng.uniform(-0.8, 0.8), 0.0, rng.uniform(-0.8, 0.8)]
        unit = m.obj({0xf4: F(uvel[0]), 0xf8: F(uvel[1]), 0xfc: F(uvel[2])},
                     vt=C.vt(m, C.UNIT, prefix='CSimUnitBase'), size=0x200)
        # the step's end point ~ position + R v dt; the hull point a little behind it along the torpedo axis
        fwd = (rot[2], rot[5], rot[8])     # column z of the rotation (local z = forward)
        back = rng.uniform(0.0, 0.08)
        hit_at = [x - fwd[0] * back + rng.uniform(-0.02, 0.02), y - fwd[1] * back, z - fwd[2] * back]
        if scen == 'mag':
            hit_at = [x + rng.uniform(-0.15, 0.15), y + rng.uniform(0.0, 0.2), z + rng.uniform(-0.15, 0.15)]
        # normal: against the torpedo direction, tilted
        th = rng.uniform(0, math.pi * 0.45)
        ph = rng.uniform(-math.pi, math.pi)
        nx, ny, nz = -fwd[0], -fwd[1], -fwd[2]
        # perturb
        px, py, pz = math.cos(ph) * math.sin(th), math.sin(ph) * math.sin(th) * 0.3, math.cos(th)
        nn = [nx * pz + px, ny * pz + py, nz * pz + rng.uniform(-0.3, 0.3) * math.sin(th)]
        ln = math.sqrt(sum(t * t for t in nn))
        nn = [r32(t / ln) for t in nn]
        hv = [rng.uniform(-1, 1), rng.uniform(-0.2, 0.2), rng.uniform(-1, 1)]
        hit = m.obj({0: F(hit_at[0]), 4: F(hit_at[1]), 8: F(hit_at[2]),
                     0x18: F(nn[0]), 0x1c: F(nn[1]), 0x20: F(nn[2]),
                     0x24: F(hv[0]), 0x28: F(hv[1]), 0x2c: F(hv[2]),
                     0x58: unit if rng.random() < 0.9 else 0})
    mgr, ro2 = C.hitmgr(m, hit if scen == 'hit' else 0)
    if scen == 'mag':
        # first Trace (the length trace) 0, the proximity trace (radius 0.2) the hit: an x86 stub that returns
        # the hit only when its third argument (the radius) is non-zero
        ro2 = {}
        mag_code = ('8b44240c' '85c0' '7408' 'b8' + struct.pack('<I', hit).hex() + 'c21000' '31c0' 'c21000')
        CODE_EXTRA[TRACE] = mag_code
    else:
        CODE_EXTRA.pop(TRACE, None)
    ret_of.update(ro2)
    game = m.obj({0x2a8: seavt, 0x818: mgr}, size=0x900)
    steer = 0
    if steer_kind != 'none':
        tab = [rng.uniform(-1, 1) for _ in range(8)]
        st = {0: F(rng.uniform(0.0, 30.0) if rng.random() < 0.7 else run + 1.0e6),
              0x24: B(steer_kind == 'magnetic'), 0x28: F(rng.uniform(0.0, 0.6) if scen == 'mag' and rng.random() < 0.5 else 0.0), 0x2c: F(rng.uniform(0.0, 0.002))}
        for i in range(8):
            st[4 + 4 * i] = F(sorted(tab)[i] if i % 2 == 0 else rng.uniform(0.0, 1.0))
        steer = m.obj(st)
    splash = 0
    if scen == 'surf' and rng.random() < 0.7:
        splash, r3, sc = C.obj_cloning(m, 'TSplash')
        ret_of.update(r3)
        lst, ro4 = C.ctl_list(m, [0, 1], 'Spl')
        m.put(sc, {0xa0: lst})
        ret_of.update(ro4)
    dud = 0
    if scen == 'hit' and rng.random() < 0.7:
        dud, r5, _ = C.obj_cloning(m, 'TDud')
        ret_of.update(r5)
    tvt = C.vt(m, C.SIMCTL, {29: ('v:vf29', 4)}, prefix='amun_Torpedo')
    master = 1 if rng.random() < 0.85 or scen in ('hit', 'mag') else 0
    this = m.obj({0x2c: tgt, 0x48: game, 0x50: B(master), 0x84: own, 0xbc: F(rng.uniform(0.1, 2.5)),
                  0xc0: F(0.34906587), 0xd0: splash, 0xd4: dud, 0xe8: steer, 0xd8: 0, 0xdc: 0, 0xe0: 0,
                  0x54: m.obj({}, vt=C.vt(m, C.NETCTL, prefix='CSimNetCtl')),
                  0xf4: F(rng.uniform(-math.pi, math.pi)), 0xf8: F(rng.uniform(0.0, 2.0)), 0xfc: F(set_spd),
                  0x100: F(rngv), 0x104: F(run), 0x108: F(yaw), 0x10c: F(pitch),
                  0x110: F(r32(set_spd / 9.5) if set_spd else 0.15), 0x114: F(v[0]), 0x118: F(v[1]),
                  0x11c: F(v[2])}, vt=tvt, size=0x200)
    simman = m.obj({0xdb8: F(rng.uniform(0.0, 3.0))}, size=0x1000)
    ret_of[C.RANDOM32] = rng.getrandbits(32)
    SIMMAN[0] = simman
    if steps_mode:
        dt = 1.0 / 30
    else:
        dt = rng.choice((0.01, 1 / 60.0, 1 / 30.0, 1 / 20.0, 0.05, rng.uniform(0.01, 0.1),
                         rng.uniform(0.1, 0.6)))
    label = '%s mag=%s steer=%s master=%d spd=%.1f y=%.2f dt=%.4f' % (scen, mag, steer_kind, master, spd_ms, y, dt)
    return m, {'ecx': this}, [fpm.u32(dt)], ret_of, label, {'this': this, 'tgt': tgt, 'dt': dt}


SIMMAN = [0]
CODE_EXTRA = {}


def make_ctx():
    # s_pSimMan: a fixed address in generated memory (Mem's first object of each case is laid out identically)
    ctx = fpm.Ctx('sh3sim', NEW, ORIG, '10021fc0', follow=C.TORP_UPD_FOLLOW,
                  sets=[('?s_pSimMan@CSimController@@2PAV_SimMan@@A', 0, SIMMAN_ADDR, 4)],
                  names=h9.all_names('10021fc0', ()), code={HEIGHT: HEIGHT_CODE})
    # FixMagneticPistolAxis (s_stabSw_ at our 0x10046abc) ON: the original reads d[1] (its frame: fld [esp+0x24]
    # after the two pushes = d[1]); our switch-off path reads d[2] (found here; see RESULTS.md)
    if os.environ.get('FPM_MAGSW', '1') == '1':
        b = bytearray(ctx.n.image_bytes)
        b[0x46abc - (ctx.n.lo - 0x10000000)] = 1
        ctx.n.image_bytes = bytes(b)
    return ctx


SIMMAN_ADDR = 0x5e000000


def fix_simman(m, info):
    """Copy the case's simman object (the waves) to the fixed address the image's s_pSimMan points at."""
    for a in list(m.over):
        if SIMMAN[0] <= a < SIMMAN[0] + 0x1000:
            m.over[SIMMAN_ADDR + (a - SIMMAN[0])] = m.over[a]


def float_fields(info):
    s = set()
    for off in range(0xf4, 0x120, 4):
        s.add(info['this'] + off)
    for off in range(0x38, 0x68, 4):
        s.add(info['tgt'] + off)
    return s


def one(ctx, rng, scen, stats, n, label_extra=''):
    for i in range(n):
        m, regs, args, ret_of, label, info = build(rng, scen)
        fix_simman(m, info)
        for k in list(E.INTRINSICS):
            if k == TRACE:
                E.INTRINSICS.pop(k)
        for k, h in CODE_EXTRA.items():
            E.INTRINSICS[k] = bytes.fromhex(h)
        ctx.LABELS = [(info['this'], 0x200, 'this'), (info['tgt'], 0x200, 'obj')]
        for cw in fpm.STD:
            ra, rb = ctx.case(m, regs, args, seed=7, case=i, fpcw=cw, ret_of=ret_of)
            res = ctx.analyse(ra, rb)
            stats.add(cw, res, ra, rb, label)


def steps(ctx, rng, scen, nsteps, fpcw):
    """One start, nsteps calls; returns [(step, |dpos| abs, max ulp of pos, any state diff)]."""
    m, regs, args, ret_of, label, info = build(rng, scen, steps_mode=True)
    fix_simman(m, info)
    for k, h in CODE_EXTRA.items():
        E.INTRINSICS[k] = bytes.fromhex(h)
    base = {}
    for a, b in m.over.items():
        for i, x in enumerate(b):
            base[a + i] = bytes([x])
    over = [dict(base), dict(base)]
    out = []
    tg = info['tgt']
    first = None
    for k in range(nsteps):
        rs = []
        for si, side in enumerate((ctx.o, ctx.n)):
            E.RET_OF.clear()
            E.RET_OF.update(ret_of)
            del SETROT_LOG[:]
            rg = {r: 0 for r in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')}
            rg.update(regs)
            r = ctx.emulate(side, rg, list(args) + [0] * (E.NARGS - len(args)), over[si], m, 7, 0, fpcw)
            for a_, v_ in r['writes'].items():
                if not (0x10000000 <= a_ < 0x20000000):
                    over[si][a_] = bytes([v_])
            rs.append(r)
        ra, rb = rs
        if ra['outcome'] != 'return' or rb['outcome'] != 'return':
            out.append((k, None, None, 'outcome %s/%s' % (ra['outcome'], rb['outcome'])))
            break
        def rd(side, a):
            return struct.unpack('<I', b''.join(over[side].get(a + i, bytes(1)) for i in range(4)))[0]
        pos = [[fpm.f32(rd(s, tg + 0x5c + 4 * j)) for j in range(3)] for s in (0, 1)]
        ul = max(abs(fpm.ford(rd(0, tg + 0x5c + 4 * j)) - fpm.ford(rd(1, tg + 0x5c + 4 * j))) for j in range(3))
        d = math.sqrt(sum((pos[0][j] - pos[1][j]) ** 2 for j in range(3)))
        state = []
        for off in range(0xf4, 0x120, 4):
            if rd(0, info['this'] + off) != rd(1, info['this'] + off):
                state.append(off)
        if first is None and (ul or state):
            first = k
        out.append((k, d, ul, state, pos[0]))
    return label, first, out


SIMMAN_FIELD = 0


if __name__ == '__main__':
    import time
    argv = sys.argv[1:]
    n = int(argv[0]) if argv and argv[0].isdigit() else 200
    ctx = make_ctx()
    E.DEREF = 12
    if '--steps' in argv:
        k = int(argv[argv.index('--steps') + 1])
        nstart = int(argv[argv.index('--starts') + 1]) if '--starts' in argv else 10
        scen = argv[argv.index('--scen') + 1] if '--scen' in argv else 'run'
        for cw in fpm.STD:
            rng = random.Random(12345)
            for st in range(nstart):
                label, first, out = steps(ctx, rng, scen, k, cw)
                last = out[-1]
                marks = [x for x in out if x[0] in (9, 99, 299, 499, 999, 1999) or x is last]
                print('%s-bit start %d (%s): first diff at step %s; %s' % (
                    fpm.PREC[cw], st, label, first,
                    '; '.join('step %d: |dpos| %s, %s ulp, state %s' % (x[0] + 1, x[1] if x[1] is None else '%.3g' % x[1], x[2],
                                                                      [hex(o) for o in x[3]] if isinstance(x[3], list) else x[3])
                              for x in marks)))
                sys.stdout.flush()
        sys.exit(0)
    scens = [a for a in argv if a in ('run', 'surf', 'hit', 'mag')] or ['run', 'surf', 'hit', 'mag']
    for scen in scens:
        st = fpm.Stats()
        t = time.time()
        one(ctx, random.Random(sum(map(ord, scen)) * 7), scen, st, n)
        print(st.summary('torpedo/%s' % scen))
        print('  (%.0f s)' % (time.time() - t))
        sys.stdout.flush()
