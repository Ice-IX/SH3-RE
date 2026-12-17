r"""fn_dll_cases.py: the cases of run_fn_dll.py (the functions list of the DLLs and plugins, TEST_PLAN.md T3 / T4).

Each case is a Stability/t7emu.py case (the format of t7cases.py, run by run_t7.run_case) with no switches: `off` gives
the inputs, on which our VC7.1 function (every [Stability] variable 0) must equal the emulated 1.4b original.  The
inputs are emucheck's generated ones (value class "p": a dword that is a valid pointer into generated memory and a
float in +-[0.125, 8) at the same time; generated memory is the same on both sides), or fixed ones where random
inputs never reach the function's arithmetic.  `ova` is the original's address (the FUNCTION annotation of our
source); a function the original folded with an identical one (ICF) is compared with that one's address.
Optional: `checks(pair, f)` -> [(description, ok)]: properties of our build on fixed inputs (our additions: the spec).
"""
import struct

import emucheck
import fn_bounds
import known_findings
from fn_bounds import I, F as FB, chain, array, const
from t7emu import obj, random_cases, wfloat

P = lambda v: struct.pack('<I', v & 0xffffffff)     # noqa: E731
F = lambda v: struct.pack('<f', v)                  # noqa: E731
ZERO_REGS = {'eax': 0, 'ecx': 0, 'edx': 0, 'ebx': 0, 'esi': 0, 'edi': 0, 'ebp': 0}

# images every case image links against (built with them)
DEPENDENCIES = {'kernel', 'drawlib', 'property', 'statemachine', 'messagenet', 'filemanager', 'utils', 'simdata'}


def regs(**kw):
    r = dict(ZERO_REGS)
    r.update(kw)
    return r


def f32(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def D(entry, image, ova, sym, n=8, args='', ecx='', seed=1, dev=False, **kw):
    """A differential case on emucheck's generated inputs: n inputs of seed, argument classes `args`, ecx `ecx`
    (or the case's own `off`); dev: Kernel's D3D device is a fake one (with_device)."""
    c = {'name': entry, 'entry': entry, 'image': image, 'ova': ova, 'sym': sym, 'switches': [],
         'ret': emucheck.name_info(sym)[0],
         'off': lambda: random_cases(n, seed, args, ecx)}
    c.update(kw)
    if dev:
        c['off'] = with_device(c['off'])
    return c


def A(entry, image, sym, checks, **kw):
    """A function of ours only (no original): `checks` test it against its specification."""
    c = {'name': entry, 'entry': entry, 'image': image, 'ova': None, 'sym': sym, 'switches': [], 'checks': checks}
    c.update(kw)
    return c


# --------------------------------------------------------------------------- helpers of the `checks` (our build only)
def ours(pair, sym, args=(), regs_=None, ov=None, data=(), rets=None, follow=()):
    """Run our function `sym` (or an address) once: args are dwords (stack order), data [(our address, bytes)] image
    data, rets {callee name: eax}, follow [(lo, hi)] code of ours run for real.  Returns emucheck's result."""
    va = sym if isinstance(sym, int) else pair.new.by_name[sym]
    f = (None, None, va, pair.new.extent(va))
    emucheck.FOLLOW_RANGES.clear()
    for lo, hi in follow:
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append((lo, hi))
    pair.data = [(None, a, b) for a, b in data]
    emucheck.RET_OF.update(rets or {})
    try:
        return pair.run_new(f, regs_ or regs(), (list(args) + [0] * 12)[:12], ov or {})
    finally:
        for n in (rets or {}):
            emucheck.RET_OF.pop(n, None)
        pair.data = ()
        emucheck.FOLLOW_RANGES.clear()


def returned(r):
    return r['outcome'] == 'return'


def st0(r):
    return r['st0']


def al(r):
    return r['regs']['eax'] & 0xff


def wbytes(r, a, n=4):
    w = r['writes']
    return bytes(w[a + i] for i in range(n)) if all(a + i in w for i in range(n)) else None


def wf(r, a):
    b = wbytes(r, a)
    return None if b is None else struct.unpack('<f', b)[0]


def wi(r, a):
    b = wbytes(r, a)
    return None if b is None else struct.unpack('<i', b)[0]


def rf(x):
    """x rounded to float32"""
    return struct.unpack('<f', struct.pack('<f', x))[0]


def near(a, b, rel=1e-6):
    return a is not None and abs(a - b) <= rel * max(1.0, abs(b))


def fn_range(pair, sym):
    va = pair.new.by_name[sym]
    return (va, pair.new.extent(va))


R32 = 'imp:kernel.dll!?Random32@@YAIXZ'


def ops(pair, sym):
    """The image data operands of our function sym ([disp] or [reg + disp], disp in the image's data), in order."""
    import capstone
    va = pair.new.by_name[sym]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo], va):
        for o in i.operands:
            if o.type == capstone.x86.X86_OP_MEM:
                a = o.mem.disp & 0xffffffff
                if pair.new.in_image(a) and not pair.new.pe.is_code(a) and a not in pair.new.pe.iat:
                    out.append(a)
    return out


# --------------------------------------------------------------------------- EnvSim: the community-patch weather
# (our additions: the spec is the comment of each function in CPEnvSim.cpp, the ports of H.sie's / Stiebler's /
# OneAlex's EnvSim.act caves).  Layouts: SEnvMgr m_fog.m_nTarget +0x2bc (byte), m_pSunLight +0xec (fog-relative:
# CPEnvSim_NightFar gets &m_fog), m_fWeatherTimer +0x3b8, m_fEndWindSpeed +0x3d4, m_fMinWindSpeed +0x3dc,
# m_fMaxWindSpeed +0x3e0; sObject world.m[1][1] +0x7c; CPEnvSimGate (CPEnvSim.h); CPPluginOptions (CPInterface.h):
# nightVisionFactor +0x08, foggyStormsChangeHours +0x44, foggyStormsRainFogHours +0x50, foggyStormsResetWind +0x54;
# CPStieblerState: count +0, now +8, rainStart +0xc, prevFog +0x10 (byte), lastChange +0x14.
GATE = '?g_cpEnvSim@@3UCPEnvSimGate@@A'
STIEB = '?g_cpStiebler@@3UCPStieblerState@@A'
OPTS = obj(9)


def _gate(pair, **kw):
    """g_cpEnvSim with options = OPTS and the named byte fields"""
    g = bytearray(0x18)
    struct.pack_into('<I', g, 4, OPTS)
    for k, v in kw.items():
        g[{'randomFirstPeriod': 2, 'monthWrap': 8, 'rainTime': 9, 'variant': 0xa, 'rewind': 0x14}[k]] = v
    return (pair.new.by_name[GATE], bytes(g))


def _stieb(pair, count=0, now=0, rain=0, prev=0, last=0):
    return (pair.new.by_name[STIEB], struct.pack('<iiiiBxxxi', count, 0, now, rain, prev, last))


def nightfar_checks(pair, f):
    out = []
    hi, lo = pair.new.by_name['?g_cpEnvSimSunHigh@@3MA'], pair.new.by_name['?g_cpEnvSimSunLow@@3MA']
    v, far = 0.3, 1000.0
    for y in (0.5, 0.0, -0.1, -0.2588, -0.3, None):
        fog, light = obj(0), obj(1)
        ov = {fog + 0xec: P(light if y is not None else 0), OPTS + 8: F(v)}
        if y is not None:
            ov[light + 0x7c] = F(y)
        r = ours(pair, '?CPEnvSim_NightFar@@YAMPAVFogTable@@N@Z', [fog] + list(struct.unpack('<II', struct.pack('<d', far))),
                 ov=ov, data=[_gate(pair), (hi, F(0.0)), (lo, F(-0.2588))])
        yy = 1.0 if y is None else rf(y)
        want = far if yy >= 0.0 else far * v if yy < rf(-0.2588) else far * ((yy - 0.0) * (1 - rf(v)) / (0.0 - rf(-0.2588)) + 1)
        out.append(('CPEnvSim_NightFar: sun height %s, factor 0.3: far %.4f' % (y, want),
                    returned(r) and near(st0(r), want, 1e-5)))
    return out


def weathertimer_checks(pair, f):
    out = []
    mgr = obj(0)
    rr = fn_range(pair, '?RandomRange@@YAMMM@Z')
    for timer, dt, period, want_t, want_r in ((10.0, 1.0, 20, 11.0, 0), (19.5, 1.0, 20, 0.5, 1),
                                              (0.0, 1.0, 20, 0.95 * 0.5 * 20, 0)):
        r = ours(pair, '?CPEnvSim_WeatherTimer@@YA_NPAVSEnvMgr@@MH@Z', [mgr, f32(dt), period],
                 ov={mgr + 0x3b8: F(timer)}, data=[_gate(pair)], rets={R32: 0x80000000}, follow=[rr])
        out.append(('CPEnvSim_WeatherTimer: timer %g + %g, period %d -> timer %g, change %d' % (timer, dt, period, want_t,
                                                                                               want_r),
                    returned(r) and al(r) == want_r and near(wf(r, mgr + 0x3b8), want_t, 1e-6)))
    return out


def weathercycle_checks(pair, f):
    out = []
    mgr = obj(0)
    st = pair.new.by_name[STIEB]
    sym = '?CPEnvSim_WeatherCycle@@YA_NPAVSEnvMgr@@MH@Z'
    loaded = pair.mem_operands(sym)[4]      # s_cpCycleLoaded (the 5th absolute operand)
    rr = fn_range(pair, '?RandomRange@@YAMMM@Z')
    stamp = {'?WeatherStamp@@YAHPAVSEnvMgr@@@Z': 1000}
    for desc, kw, last, ld, timer, want_r, want_t, want_last in (
            ('18 h after the last change: a change, the timer loses a period', {}, 900, 0, 100.0, 1, 51.0, 1000),
            ('within 18 h: no change', {}, 990, 0, 100.0, 0, 101.0, None),
            ('rewind on, after a load: no change, the clock restarts now', {'rewind': 1}, 900, 1, 100.0, 0, 101.0, 1000),
            ('rewind on, game time before the last change: no change, restart', {'rewind': 1}, 2000, 0, 100.0, 0, 101.0,
             1000),
            ('random first period: timer 0 starts at RandomRange(0, 0.95) * period', {'randomFirstPeriod': 1}, 990, 0, 0.0,
             0, 0.475 * 50, None)):
        r = ours(pair, sym, [mgr, f32(1.0), 50], ov={mgr + 0x3b8: F(timer), OPTS + 0x44: P(18)},
                 data=[_gate(pair, **kw), _stieb(pair, last=last), (loaded, bytes([ld]))], rets=dict(stamp, **{R32: 0x80000000}),
                 follow=[rr])
        ok = returned(r) and al(r) == want_r and near(wf(r, mgr + 0x3b8), want_t, 1e-6)
        if want_last is not None:
            ok = ok and wi(r, st + 0x14) == want_last
        out.append(('CPEnvSim_WeatherCycle: ' + desc, ok))
    return out


def stieblerwind_checks(pair, f):
    out = []
    mgr = obj(0)
    st = pair.new.by_name[STIEB]
    sym = '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z'
    stamp = {'?WeatherStamp@@YAHPAVSEnvMgr@@@Z': 1000}
    for desc, count, end, fog, prev, rain, now, w_end, w_count, w_fog, w_rain in (
            ('two wraps in a row: reset to 3 m/s, rain fog ends', 2, 20.0, 3, 3, 900, 0, 3.0, 0, 1, -0x66666667),
            ('over the maximum, rain fog within 72 h: wraps to the excess', 0, 20.0, 1, 1, 950, 0, 5.0, 1, 1, 950),
            ('over the maximum, rain fog older than 72 h: reset', 0, 20.0, 1, 1, 900, 0, 3.0, 0, 1, 900),
            ('at most the maximum, rain fog begins: stamped with the last check', 0, 10.0, 3, 1, 0, 777, 10.0, 0, 3, 777)):
        ov = {mgr + 0x2bc: bytes([fog]), mgr + 0x3d4: F(end), mgr + 0x3dc: F(2.0), mgr + 0x3e0: F(15.0),
              OPTS + 0x50: P(72), OPTS + 0x54: F(3.0)}
        r = ours(pair, sym, [mgr], ov=ov, data=[_gate(pair), _stieb(pair, count, now, rain, prev, 0)], rets=stamp)
        e = wf(r, mgr + 0x3d4)
        ok = returned(r) and (e if e is not None else end) == w_end and \
            (wi(r, st) if wi(r, st) is not None else count) == w_count and \
            r['writes'].get(mgr + 0x2bc, fog) == w_fog and (wi(r, st + 0xc) if wi(r, st + 0xc) is not None else rain) == w_rain
        out.append(('CPEnvSim_StieblerWind: ' + desc, ok))
    return out


def anyface_checks(pair, f):
    """COL-25's helper: true iff some face plane passes OnHit's range test |n . p + d| <= range"""
    out = []
    g, planes, p = obj(0), obj(1), obj(2)
    pl = [(0.0, 1.0, 0.0, -5.0), (1.0, 0.0, 0.0, 0.0), (0.0, 0.0, 1.0, 10.0)]
    for desc, n, pt, rng, want in (('a plane within range', 3, (0.5, 5.5, 3.0), 1.0, 1),
                                   ('no plane within range', 3, (4.0, 9.0, 3.0), 1.0, 0),
                                   ('the last plane only', 3, (4.0, 9.0, -10.5), 1.0, 1),
                                   ('no faces', 0, (0.5, 5.0, 0.0), 1.0, 0)):
        ov = {g + 0x2c: P(n), g + 0x44: P(planes), planes: b''.join(F(x) for q in pl for x in q),
              p: b''.join(F(x) for x in pt)}
        r = ours(pair, '?StabAnyFaceInRange@@YA_NPAUsGeometry@@PAMM@Z', [g, p, f32(rng)], ov=ov)
        out.append(('StabAnyFaceInRange: %s -> %d' % (desc, want), returned(r) and al(r) == want))
    return out


# --------------------------------------------------------------------------- SH3Controllers: our helpers
def sqr_inv_checks(pair, f):
    """BirdCtrl.cpp's Sqr / Inv: x * x and 1 / x rounded to float; their only uses are the dynamic initializers of
    g_fBirdDist2 = Sqr(1) = 1 and g_fBirdRepel = Inv(1 - 0.8f) = 5.0000005 (0x40a00001, the original's value)"""
    out = []
    for x in (1.0, 0.5, -3.0, 7.25):
        r = ours(pair, '?Sqr@@YAMM@Z', [f32(x)])
        out.append(('Sqr(%g) = %g' % (x, x * x), returned(r) and rf(st0(r)) == rf(x * x)))
    for x, want in ((rf(1.0 - rf(0.8)), 0x40a00001), (4.0, f32(0.25)), (-0.5, f32(-2.0))):
        r = ours(pair, '?Inv@@YAMM@Z', [f32(x)])
        out.append(('Inv(%.8g) = 0x%08x' % (x, want), returned(r) and f32(st0(r)) == want))
    return out


def spotkey_checks(pair, f):
    out = []
    for a, b, rng in ((2.0, 3.0, 100.0), (1.0, 0.05, 250.0), (0.5, 1.0, 1.0)):
        r = ours(pair, '?SpotKey@@YAMMMM@Z', [f32(a), f32(b), f32(rng)])
        out.append(('SpotKey(%g, %g, %g) = B x Range / A = %g' % (a, b, rng, b * rng / a),
                    returned(r) and rf(st0(r)) == rf(b * rng / a)))
    return out


def acquirespot_checks(pair, f):
    """COL-95 (FixSearchlightFalloff): one spot material per K = B x Range / A, refcounted, 16 slots"""
    sym = '?AcquireSpotMaterial@@YAPAUsRefTarget@@MMM@Z'
    tab = ops(pair, sym)[1]                 # s_SpotMats (key, material) x 16
    follow = [fn_range(pair, '?SpotKey@@YAMMMM@Z')]
    a, b, rng = 2.0, 3.0, 100.0
    k = rf(b * rng / a)
    out = []
    mat = obj(3)
    slots = bytearray(16 * 8)
    struct.pack_into('<fI', slots, 5 * 8, k, mat)
    struct.pack_into('<fI', slots, 2 * 8, k + 1, obj(4))
    r = ours(pair, sym, [f32(a), f32(b), f32(rng)], ov={mat + 0x18: P(2)}, data=[(tab, bytes(slots))], follow=follow)
    out.append(('a material with the same K: returned, refcount 2 -> 3, nothing created',
                returned(r) and r['regs']['eax'] == mat and wi(r, mat + 0x18) == 3 and not r['calls']))
    full = b''.join(struct.pack('<fI', 1000.0 + i, obj(4) + 0x40 * i) for i in range(16))
    r = ours(pair, sym, [f32(a), f32(b), f32(rng)], data=[(tab, full)], follow=follow)
    out.append(('all 16 slots in use with other K: 0 (the caller falls back to the shared material)',
                returned(r) and r['regs']['eax'] == 0 and not r['calls']))
    slots = bytearray(16 * 8)
    struct.pack_into('<fI', slots, 0, k + 1, obj(4))
    r = ours(pair, sym, [f32(a), f32(b), f32(rng)], data=[(tab, bytes(slots))], follow=follow)
    m = wi(r, tab + 12)
    out.append(('a new K: a material is created in the first free slot (1) with its K and returned',
                returned(r) and wf(r, tab + 8) == k and m not in (None, 0) and r['regs']['eax'] == m & 0xffffffff
                and wi(r, tab) is None))
    return out


# --------------------------------------------------------------------------- Kernel: fixed objects
def fake_vtable(at, n=40):
    """a vtable at `at` whose slot i points to the fake code address at + 0x800 + 16 i (an indirect call there is a
    stub: emucheck records 'indirect:0x...' and returns RET_OF's value for it)"""
    return {at: b''.join(P(at + 0x800 + 16 * i) for i in range(n))}


def vslot(at, i):
    return 'indirect:0x%08x' % (at + 0x800 + 16 * i)


def activatelight_off():
    """ActivateLight (LTCG: l in ecx, on in al, then t, tr, frame on the stack): the light's slot (-1, a device light,
    the ambient slot 8), owned by the light or not, on / off, the light classes (GetClassID: every virtual of the
    fake vtable returns the class id)"""
    out = []
    light, tab, tr, vt = obj(0), obj(1), obj(2), obj(3)
    k = 0
    for slot in (-1, 2, 8):
        for own in (0, 1):
            for on in (0, 1):
                for cid in (0xd, 0xe, 0x10):      # (0xf, the spherical light: every input loops on stub calls)
                    if not on and cid != 0xe:
                        continue
                    k += 1
                    r, _ = emucheck.make_inputs(1, k, '', '')
                    r.update(ecx=light, eax=on)
                    ov = dict(fake_vtable(vt))
                    ov[light] = P(vt)
                    ov[light + 0xdc] = P(slot)
                    slots = bytearray(0x98)
                    for i in range(9):
                        struct.pack_into('<iIiB', slots, 16 * i, i, light if own and i == slot else obj(4), 7, (i + k) & 1)
                    slots[0x90:0x98] = bytes([(3 + i) % 8 for i in range(8)])
                    ov[tab] = bytes(slots)
                    rets = {vslot(vt, i): cid for i in range(40)}
                    out.append((r, [tab, tr, 7 + (k & 1)] + [0] * 9, ov, rets))
    return out


DEV_SYM = '?pD3DDevice@@3PAUIDirect3DDevice9@@A'
DEV, DEV_VT = obj(14), obj(15)


# What IDirect3DDevice9's methods pop (stdcall: this and the arguments), in vtable order: the DirectX 9 SDK's
# d3d9.h, DECLARE_INTERFACE_(IDirect3DDevice9, IUnknown), 4 bytes per parameter
D3D9_POPS = [12, 4, 4, 4, 4, 4, 8, 8, 12, 8, 16, 16, 8, 12, 12, 4, 8, 20, 20, 12, 8, 16, 12, 36, 40, 32, 28, 28, 36, 36,
             20, 12, 12, 12, 24, 16, 28, 12, 12, 8, 8, 4, 4, 28, 12, 12, 12, 8, 8, 8, 8, 12, 12, 12, 12, 12, 12, 12, 12,
             12, 4, 8, 8, 8, 12, 12, 16, 16, 16, 16, 8, 12, 12, 8, 8, 8, 8, 8, 4, 8, 4, 16, 28, 20, 36, 28, 12, 8, 8, 8,
             8, 12, 8, 8, 16, 16, 16, 16, 16, 16, 20, 20, 12, 12, 8, 8, 12, 8, 8, 16, 16, 16, 16, 16, 16, 16, 16, 8, 12]


def with_device(cases):
    """Kernel's pD3DDevice (0 in the image) set to a fake device whose methods are stubs, on both sides"""
    def off(pair):
        ova = pair.orig.by_name[DEV_SYM]
        pair.opts['pops'].update({DEV_VT + 0x800 + 16 * i: n for i, n in enumerate(D3D9_POPS)})
        out = []
        for c in (cases(pair) if cases.__code__.co_argcount else cases()):
            ov = dict(c[2])
            ov.update(fake_vtable(DEV_VT, 120))
            ov[DEV] = P(DEV_VT)
            out.append((c[0], c[1], ov, c[3] if len(c) > 3 else {}, [(ova, DEV_SYM, P(DEV))]))
        return out
    return off


def rnd(n, args='', ecx='', seed=1):
    return lambda: random_cases(n, seed, args, ecx)


ENGALLOC = '?EngAlloc@@YAPAXIPBDH@Z'
# --------------------------------------------------------------------------- the generated-input differentials
# id, image, the original's address, our symbol: emucheck's generated inputs (8 of seed 1, every argument and ecx of
# value class "p") reach the function's arithmetic and return on both sides.  (An id with several symbols: one case
# per overload, named id#2 ...)
SIMPLE = '''
BezierWaypoint!BezierWP::SetLink bezierwaypoint 10001f70 ?SetLink@BezierWP@@UAEXPAIPAU1@@Z
BezierWaypoint!BezierWP::UpdateBezier bezierwaypoint 10001d90 ?UpdateBezier@BezierWP@@UAEPAUsBezier@@_N@Z
BezierWaypoint!Rotate bezierwaypoint 10001880 ?Rotate@@YAXAAY02MAAY122M0@Z
BezierWaypoint!Sub bezierwaypoint 100018e0 ?Sub@@YAXAAY02M00@Z
BezierWaypoint!sBezier::Draw bezierwaypoint 10001070 ?Draw@sBezier@@UAEXPAUsCamera@@I@Z
BezierWaypoint!sBezier::GetLength bezierwaypoint 10001a90 ?GetLength@sBezier@@UAEMM@Z
BezierWaypoint!sBezier::GetPoint bezierwaypoint 100019d0 ?GetPoint@sBezier@@UAEXAAY02MM@Z
BezierWaypoint!sBezier::GetTangent bezierwaypoint 10001a40 ?GetTangent@sBezier@@UAEXAAY02MM@Z
CameraBehavior!AxisRender::Action camerabehavior 10001200 ?Action@AxisRender@@UAEXM@Z
CameraBehavior!AxisRender::Render camerabehavior 100012d0 ?Render@AxisRender@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
CameraBehavior!CAxisRotation::Action camerabehavior 10001c00 ?Action@CAxisRotation@@UAEXM@Z
CameraBehavior!CAxisRotation::GetData camerabehavior 10001920 ?GetData@CAxisRotation@@UAEPADHPAH@Z
CameraBehavior!CAxisRotation::Load camerabehavior 10001fe0 ?Load@CAxisRotation@@UAEHPADH@Z
CameraBehavior!CAxisRotation::Message camerabehavior 10001730 ?Message@CAxisRotation@@UAEHHII@Z
CameraBehavior!CCameraGlareEffect::Action camerabehavior 100028c0 ?Action@CCameraGlareEffect@@UAEXM@Z
CameraBehavior!CCameraParams::Action camerabehavior 10003050 ?Action@CCameraParams@@UAEXM@Z
CameraBehavior!CCameraParams::Apply camerabehavior 10003370 ?Apply@CCameraParams@@UAEX_N@Z
CameraBehavior!CCameraParams::Message camerabehavior 10003130 ?Message@CCameraParams@@UAEHHII@Z
CameraBehavior!CElasticPendulum::Action camerabehavior 10004d70 ?Action@CElasticPendulum@@UAEXM@Z
CameraBehavior!CElasticPendulum::Init camerabehavior 10004a60 ?Init@CElasticPendulum@@QAEXXZ
CameraBehavior!CFollowPath::Action camerabehavior 10005ed0 ?Action@CFollowPath@@UAEXM@Z
CameraBehavior!CFreeMove::Initialize camerabehavior 10006e70 ?Initialize@CFreeMove@@QAEXXZ
CameraBehavior!CFreeMove::Message camerabehavior 10006fe0 ?Message@CFreeMove@@UAEHHII@Z
CameraBehavior!CMechPendulum::Action camerabehavior 100050e0 ?Action@CMechPendulum@@UAEXM@Z
CameraBehavior!COptical::Message camerabehavior 100081f0 ?Message@COptical@@UAEHHII@Z
CameraBehavior!COptical::SetZoom camerabehavior 10007f50 ?SetZoom@COptical@@QAEXM@Z
CameraBehavior!CReportCamera::Render camerabehavior 100088f0 ?Render@CReportCamera@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
CameraBehavior!CRestrictedRotation::Action camerabehavior 100091d0 ?Action@CRestrictedRotation@@UAEXM@Z
CameraBehavior!CRestrictedRotation::Init camerabehavior 10009150 ?Init@CRestrictedRotation@@QAEXXZ
CameraBehavior!CRestrictedRotation::Message camerabehavior 100095a0 ?Message@CRestrictedRotation@@UAEHHII@Z
CameraBehavior!CRotSpring::Action camerabehavior 1000ac90 ?Action@CRotSpring@@UAEXM@Z
CameraBehavior!CShocksCollision::Action camerabehavior 10009ac0 ?Action@CShocksCollision@@UAEXM@Z
CameraBehavior!CSphericalMove::Action camerabehavior 1000a6a0 ?Action@CSphericalMove@@UAEXM@Z
CameraBehavior!CSphericalMove::Init camerabehavior 1000a540 ?Init@CSphericalMove@@QAEXXZ
CameraBehavior!CSpring::Action camerabehavior 1000aa90 ?Action@CSpring@@UAEXM@Z
CameraBehavior!InvSqrt camerabehavior 10004830 ?InvSqrt@@YAMM@Z
CameraBehavior!RotatePoint camerabehavior 100018c0 ?RotatePoint@@YAXPAMPAUTransform3D@@0@Z
CameraBehavior!ScaleVector camerabehavior 100019b0 ?ScaleVector@@YAXPAM0M@Z
CameraBehavior!TransformPoint camerabehavior 100010c0 ?TransformPoint@@YAXPAMPAUTransform3D@@0@Z
DrawLib!CDrawingBitmap::Render drawlib 10001c90 ?Render@CDrawingBitmap@@UAEXPAUsCamera@@MM@Z
DrawLib!CDrawingLines::Ellipse drawlib 10002200 ?Ellipse@CDrawingLines@@QAEXMMMMM@Z
DrawLib!CDrawingLines::EllipseArc drawlib 10002350 ?EllipseArc@CDrawingLines@@QAEXMMMMMMM_N@Z
DrawLib!CDrawingLines::RenderLines drawlib 10001f70 ?RenderLines@CDrawingLines@@QAEXPAUsCamera@@MM@Z
DrawLib!CDrawingPrimitive::Render drawlib 10002810 ?Render@CDrawingPrimitive@@UAEXPAUsCamera@@MM@Z
DrawLib!CDrawingText::Render drawlib 10001e40 ?Render@CDrawingText@@UAEXPAUsCamera@@MM@Z
DrawLib!TransformPoint drawlib 10001de0 ?TransformPoint@@YAXPAUsPoint@@AAUTransform3D@@0@Z
EffectManagers!EffectLauncher::Action effectmanagers 100012f0 ?Action@EffectLauncher@@UAEXM@Z
EffectManagers!HullIntegrity::Execute effectmanagers 10003c50 ?Execute@HullIntegrity@@UAE_NPAXPAD@Z
EffectManagers!InteriorEffectsManager::PlayRandom effectmanagers 100016c0 ?PlayRandom@InteriorEffectsManager@@UAEXH@Z
EffectManagers!RandomInt effectmanagers 10001690 ?RandomInt@@YAHH@Z
EffectManagers!TransformPoint effectmanagers 10001070 ?TransformPoint@@YAXAAY02MAAUTransform3D@@0@Z
EnvSim!Clouds::Action envsim 100017f0 ?Action@Clouds@@UAEXM@Z
EnvSim!Clouds::BeforeRender envsim 10001cb0 ?BeforeRender@Clouds@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!Clouds::GetFresnel envsim 10002260 ?GetFresnel@Clouds@@QAEMXZ
EnvSim!Clouds::GetReflectionIntensity envsim 100021f0 ?GetReflectionIntensity@Clouds@@QAEMXZ
EnvSim!Clouds::GetWeather envsim 100021a0 ?GetWeather@Clouds@@QAEMXZ
EnvSim!Clouds::SetWindHeading envsim 10001650 ?SetWindHeading@Clouds@@QAEXM@Z
EnvSim!DrawStars envsim 10006e50 ?DrawStars@@YA_NPAUsCamera@@MM@Z
EnvSim!EnvColors::FindWeather envsim 10002cb0 ?FindWeather@EnvColors@@QAEXMPAH0PAM@Z
EnvSim!EnvColors::GetColorAt envsim 10002e30 ?GetColorAt@EnvColors@@QAEIPAUEnvWeatherType@@MH@Z
EnvSim!EnvColors::GetFloat envsim 10002f30 ?GetFloat@EnvColors@@QAEMMMH@Z
EnvSim!EnvColors::GetFloatAt envsim 10002d60 ?GetFloatAt@EnvColors@@QAEMPAUEnvWeatherType@@MH@Z
EnvSim!EnvSim::Action envsim 1000e790 ?Action@EnvSim@@UAEXM@Z
EnvSim!EnvSim::BeforeRender envsim 1000b820 ?BeforeRender@EnvSim@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!FindSkyEntries envsim 100083b0 ?FindSkyEntries@@YAXPAH0PAMPAUEnvSkyParams@@M@Z
EnvSim!FindSkyTextures envsim 10008280 ?FindSkyTextures@@YAXPAH0PAMPAUEnvSkyParams@@M@Z
EnvSim!Flash::Action envsim 100033a0 ?Action@Flash@@UAEXM@Z
EnvSim!FogTable::GetAB envsim 10003c10 ?GetAB@FogTable@@QAEXPAM0@Z
EnvSim!FogTable::GetEF envsim 10003c60 ?GetEF@FogTable@@QAEXPAM0@Z
EnvSim!FogTable::GetG envsim 10003cb0 ?GetG@FogTable@@QAEMXZ
EnvSim!FogTable::Update envsim 10003b90 ?Update@FogTable@@QAEXM@Z
EnvSim!InitStarBrightness envsim 10006de0 ?InitStarBrightness@@YAXXZ
EnvSim!LerpColor envsim 10002b10 ?LerpColor@@YAIIIM@Z
EnvSim!Moon::SetSunAltitude envsim 10004cf0 ?SetSunAltitude@Moon@@QAEXM@Z
EnvSim!MoonLatitudeTerms envsim 10006890 ?MoonLatitudeTerms@@YANNNNNNN@Z
EnvSim!MoonLongitudeTerms envsim 10006420 ?MoonLongitudeTerms@@YANNNNNNN@Z
EnvSim!Rain::Action envsim 10005a20 ?Action@Rain@@UAEXM@Z
EnvSim!Rain::Wrap envsim 10005480 ?Wrap@Rain@@QAE_NPAURainDrop@@PAM@Z
EnvSim!RandomRange envsim 10003290 ?RandomRange@@YAMMM@Z
EnvSim!SEnvMgr::SetTime envsim 10009c40 ?SetTime@SEnvMgr@@QAEXMH@Z
EnvSim!SEnvMgr::UpdateMoon envsim 1000b610 ?UpdateMoon@SEnvMgr@@QAE_NXZ
EnvSim!SEnvMgr::UpdateMoonPhase envsim 10008eb0 ?UpdateMoonPhase@SEnvMgr@@QAEXXZ
EnvSim!SEnvMgr::UpdateSun envsim 10008b60 ?UpdateSun@SEnvMgr@@QAE_NXZ
EnvSim!ShipWake::Action envsim 1000f860 ?Action@ShipWake@@UAEXM@Z
EnvSim!ShipWake::Message envsim 10010eb0 ?Message@ShipWake@@UAEHHII@Z
EnvSim!ShipWakeRender::Action envsim 10011190 ?Action@ShipWakeRender@@UAEXM@Z
EnvSim!ShipWakeRender::BeforeRender envsim 10011370 ?BeforeRender@ShipWakeRender@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!Sky::BeforeRender envsim 10011d50 ?BeforeRender@Sky@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!Sun::AfterRender envsim 10012200 ?AfterRender@Sun@@UAEXPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!Sun::BeforeRender envsim 10012160 ?BeforeRender@Sun@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
EnvSim!SunEquatorial envsim 10007660 ?SunEquatorial@@YAXNPAN0@Z
EnvSim!VectorLerp envsim 10004380 ?VectorLerp@@YAXAAY02M00M@Z
EnvSim!VectorTransform envsim 10003630 ?VectorTransform@@YAXAAY02MAAUTransform3D@@0@Z
EnvSim!VisualDamage::Action envsim 10013820 ?Action@VisualDamage@@UAEXM@Z
EnvSim!VisualDamage::AfterRender envsim 100127f0 ?AfterRender@VisualDamage@@UAEXPAUsCamera@@PAUTransform3D@@_N@Z
EventCamera!CEventCamera::Action eventcamera 10002a50 ?Action@CEventCamera@@UAEXM@Z
EventCamera!CEventCamera::Message eventcamera 10001f50 ?Message@CEventCamera@@UAEHHII@Z
EventCamera!ShakeAxis eventcamera 10001340 ?ShakeAxis@@YAXPAUTransform3D@@HMM@Z
EventCamera!Sub3 eventcamera 10001020 ?Sub3@@YAXPAM00@Z
EventCamera!sCameraShake::Apply eventcamera 100013c0 ?Apply@sCameraShake@@QAEXAAUTransform3D@@@Z
EventCamera!sCameraShake::Start eventcamera 10001440 ?Start@sCameraShake@@QAEXMMM@Z
EventCamera!sCameraShake::Update eventcamera 100016c0 ?Update@sCameraShake@@QAEXM@Z
Kernel!ActivateMaterial kernel 10011d10 ?ActivateMaterial@@YAXPAUsMaterial@@_N@Z
Kernel!ChooseFormat kernel 1001b010 ?ChooseFormat@@YA?AW4_D3DFORMAT@@W41@K_NW4_D3DRESOURCETYPE@@@Z
Kernel!ComposeTransform kernel 10001180 ?ComposeTransform@@YAXAAUTransform3D@@00@Z
Kernel!ConnectFaces kernel 1000d900 ?ConnectFaces@@YAXPAUsGeometry@@HHPAUsStripFace@@H@Z
Kernel!Init3DEngine kernel 10010c40 ?Init3DEngine@@YA_NHHH_NH0I@Z
Kernel!InitSinTable kernel 1000bc50 ?InitSinTable@@YAHXZ
Kernel!RelativeTransform kernel 100011f0 ?RelativeTransform@@YAXAAUTransform3D@@00@Z
Kernel!TransformPoint kernel 10001120 ?TransformPoint@@YAXAAUTransform3D@@AAY02M1@Z
Kernel!VectorMulAdd kernel 1000c5e0 ?VectorMulAdd@@YAXAAY02M0M0@Z
Kernel!VectorRotate kernel 1000a250 ?VectorRotate@@YAXAAY02MAAY122M0@Z
Kernel!sBiCubicEvaluator::ComputeMeshNormals kernel 1000c050 ?ComputeMeshNormals@sBiCubicEvaluator@@SAXPAY02M0PAY02GHM@Z
Kernel!sCamera::DrawBitmap kernel 100146b0 ?DrawBitmap@sCamera@@QAEXMMMMMMMMMMMMM@Z
Kernel!sCamera::DrawPrimitive kernel 10014b90 ?DrawPrimitive@sCamera@@QAEXPAPAUsPoint@@_N@Z
Kernel!sCamera::EnableTexGen kernel 100125d0 ?EnableTexGen@sCamera@@SA_NEEEW4TexGenMode@@PAUQuat@@PAUTransform3D@@1@Z
Kernel!sCamera::LineTo2D kernel 10015070 ?LineTo2D@sCamera@@QAEXMMI@Z
Kernel!sCamera::LoadModelViewMatrix kernel 10012a90 ?LoadModelViewMatrix@sCamera@@SA_NPAUTransform3D@@@Z
Kernel!sCamera::Pick kernel 1000fe30 ?Pick@sCamera@@QAEPAUsObject@@HHPAHPAY02M1P6A_NPAU2@@Z@Z
Kernel!sCamera::RenderStripList kernel 100139d0 ?RenderStripList@sCamera@@AAEXPAUsObject@@AAUTransform3D@@@Z
Kernel!sConicLight::Affect kernel 10006820 ?Affect@sConicLight@@UAE_NPAUsObject@@@Z
Kernel!sConicLight::sConicLight kernel 10006390 ??0sConicLight@@QAE@PAUsObject@@PAUsGeometry@@IMMMPAPAUsRuntimeInstance@@@Z
Kernel!sFloatArrayController::ComputeValue kernel 10005860 ?ComputeValue@sFloatArrayController@@UAE_NHM@Z
Kernel!sFloatController::ComputeValue kernel 10004950 ?ComputeValue@sFloatController@@UAE_NHM@Z
Kernel!sGeometry::ComputeBoundingBox kernel 1000d110 ?ComputeBoundingBox@sGeometry@@QAEXXZ
Kernel!sLight::UpdateColor kernel 100066f0 ?UpdateColor@sLight@@QAEXXZ
Kernel!sLight::sLight kernel 10006590 ??0sLight@@QAE@PAUsObject@@PAUsGeometry@@IMPAPAUsRuntimeInstance@@@Z
Kernel!sMaterial::SetColor kernel 1000f3e0 ?SetColor@sMaterial@@QAEXPAUQuat@@@Z
Kernel!sMaterial::sMaterial kernel 1000f1c0 ??0sMaterial@@QAE@IIMMMIPAUsTexture@@PAPAUsRuntimeInstance@@@Z
Kernel!sObject::RayIntersect kernel 1000eca0 ?RayIntersect@sObject@@QAEHD@Z
Kernel!sQuatController::ComputeValue kernel 10004ea0 ?ComputeValue@sQuatController@@UAE_NHM@Z
Kernel!sQuatController::InitCacheData kernel 10004ce0 ?InitCacheData@sQuatController@@QAEXH@Z
Kernel!sQuatController::Reset kernel 10004f50 ?Reset@sQuatController@@UAEXXZ
Kernel!sRGBAController::ComputeValue kernel 100050d0 ?ComputeValue@sRGBAController@@UAE_NHM@Z
Kernel!sRGBAController::Load kernel 10004fe0 ?Load@sRGBAController@@UAEHPADH@Z
Kernel!sSectorAlignedBox::InSector kernel 1000f0d0 ?InSector@sSectorAlignedBox@@UAE_NAAY02M@Z
Kernel!sSphericalLight::Affect kernel 10006730 ?Affect@sSphericalLight@@UAE_NPAUsObject@@@Z
Kernel!sVectorController::ComputeValue kernel 10004b80 ?ComputeValue@sVectorController@@UAE_NHM@Z
LipsSync!FacialExpression::ChangeSet lipssync 10001921 ?ChangeSet@FacialExpression@@UAE_NPAD@Z
LipsSync!TransformPoint lipssync 100011a6 ?TransformPoint@@YAXPAMAAUTransform3D@@0@Z
LipsSync!VectorLerp lipssync 10001258 ?VectorLerp@@YAXAAY02M00M@Z
LipsSync!VectorSub lipssync 10001233 ?VectorSub@@YAXAAY02M00@Z
Particles!ColorOverLife particles 10006960 ?ColorOverLife@@YAXMPAUColorKey@@HAAY02M@Z
Particles!FastParticleGenerator::Message particles 100033d0 ?Message@FastParticleGenerator@@UAEHHII@Z
Particles!FastParticleGenerator::Update particles 10003930 ?Update@FastParticleGenerator@@QAEXPAUFastBitmapParticle@@HM@Z
Particles!InitParticle particles 10003050 ?InitParticle@@YAXPAUFastParticle@@PAUFastBitmapParticle@@PAVFastParticleGenerator@@M@Z
Particles!MatVec particles 10002070 ?MatVec@@YAXAAY02MAAY122M0@Z
Particles!OverLife particles 10002fe0 ?OverLife@@YAMMAAUFastParticleParam@@@Z
Particles!OverLife particles 100068f0 ?OverLife@@YAMMAAUParticleParam@@@Z
Particles!ParticleGenerator::Message particles 10006ae0 ?Message@ParticleGenerator@@UAEHHII@Z
Particles!Random particles 100020d0 ?Random@@YAMMM@Z
SH3Controllers!BirdCtrl::BirdAhead sh3controllers 10002330 ?BirdAhead@BirdCtrl@@QAEXPAM00@Z
SH3Controllers!BirdCtrl::GetCenter sh3controllers 10002380 ?GetCenter@BirdCtrl@@QAEXPAM@Z
SH3Controllers!BirdCtrl::Message sh3controllers 100013a0 ?Message@BirdCtrl@@UAEHHII@Z
SH3Controllers!BirdCtrl::Scatter sh3controllers 10001550 ?Scatter@BirdCtrl@@QAEXPAM@Z
SH3Controllers!BumpMap::Action sh3controllers 10003930 ?Action@BumpMap@@UAEXM@Z
SH3Controllers!CDial::GetValue sh3controllers 10005a70 ?GetValue@CDial@@QAEMPAH@Z
SH3Controllers!CDial::Init sh3controllers 100054c0 ?Init@CDial@@QAEXPADPAMHMMMMIM@Z
SH3Controllers!CDial::SetAngle sh3controllers 10005ba0 ?SetAngle@CDial@@QAEMPAMPAH_N@Z
SH3Controllers!CRadarView::DrawProfile sh3controllers 1000c800 ?DrawProfile@CRadarView@@UAEXPAUsCamera@@MMII@Z
SH3Controllers!CRadarView::DrawScales sh3controllers 1000c470 ?DrawScales@CRadarView@@QAEXPAUsCamera@@@Z
SH3Controllers!CRadarView::Init sh3controllers 1000d010 ?Init@CRadarView@@QAE_NXZ
SH3Controllers!CRadarView::Update sh3controllers 1000cd70 ?Update@CRadarView@@QAEXMM@Z
SH3Controllers!CSensorData::Action sh3controllers 1000f5b0 ?Action@CSensorData@@UAEXM@Z
SH3Controllers!CSensorData::RotateToTarget sh3controllers 1000f9f0 ?RotateToTarget@CSensorData@@UAEXM@Z
SH3Controllers!CSensorData::Sweep sh3controllers 1000f760 ?Sweep@CSensorData@@UAEXHM@Z
SH3Controllers!CSensorData::UpdateObject sh3controllers 1000fcc0 ?UpdateObject@CSensorData@@UAEXXZ
SH3Controllers!CUnitMark::Action sh3controllers 10011800 ?Action@CUnitMark@@UAEXM@Z
SH3Controllers!Caustics::Action sh3controllers 100045c0 ?Action@Caustics@@UAEXM@Z
SH3Controllers!CityLights::Action sh3controllers 10004d90 ?Action@CityLights@@UAEXM@Z
SH3Controllers!ClipPlane::BeforeRender sh3controllers 10005090 ?BeforeRender@ClipPlane@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Controllers!Dial::Message sh3controllers 10005f90 ?Message@Dial@@UAEHHII@Z
SH3Controllers!DialExp sh3controllers 100059e0 ?DialExp@@YAMMM@Z
SH3Controllers!DialLog sh3controllers 10005960 ?DialLog@@YAMMM@Z
SH3Controllers!EffectChoices::Action sh3controllers 10006360 ?Action@EffectChoices@@UAEXM@Z
SH3Controllers!Environment::BeforeRender sh3controllers 10007160 ?BeforeRender@Environment@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Controllers!FadeObject::Action sh3controllers 10007470 ?Action@FadeObject@@UAEXM@Z
SH3Controllers!FadeObject::BeforeRender sh3controllers 100074f0 ?BeforeRender@FadeObject@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Controllers!Focusable3DObj::HitTest sh3controllers 100085e0 ?HitTest@Focusable3DObj@@UAEMPAUsCamera@@PAM_N@Z
SH3Controllers!MeshAnimation::ComputeNormals sh3controllers 1000b2e0 ?ComputeNormals@MeshAnimation@@QAEXPAUsGeometry@@@Z
SH3Controllers!MoveCannon::Message sh3controllers 1000be10 ?Message@MoveCannon@@UAEHHII@Z
SH3Controllers!RayPlane sh3controllers 10008520 ?RayPlane@@YAMPAM000@Z
SH3Controllers!RayTracedHalo::BeforeRender sh3controllers 1000d4e0 ?BeforeRender@RayTracedHalo@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Controllers!RotatePoint sh3controllers 10003730 ?RotatePoint@@YAXPAMPAUTransform3D@@0@Z
SH3Controllers!ShiftTexture::Action sh3controllers 10010d00 ?Action@ShiftTexture@@UAEXM@Z
SH3Controllers!TransformPoint sh3controllers 10003790 ?TransformPoint@@YAXPAMPAUTransform3D@@0@Z
SH3Controllers!UnderWaterFloatingObject::Action sh3controllers 100115b0 ?Action@UnderWaterFloatingObject@@UAEXM@Z
SH3Controllers!VecLerp sh3controllers 10007940 ?VecLerp@@YAXPAM00M@Z
SH3Controllers!VecMulAdd sh3controllers 100012a0 ?VecMulAdd@@YAXPAM00M@Z
SH3Controllers!VecScale sh3controllers 100012e0 ?VecScale@@YAXPAM0M@Z
SH3Controllers!WatchMan::Action sh3controllers 10012a20 ?Action@WatchMan@@UAEXM@Z
SH3Controllers!WaterInteraction::Action sh3controllers 10012ef0 ?Action@WaterInteraction@@UAEXM@Z
SH3Controllers!WaterReflection::BeforeRender sh3controllers 10013540 ?BeforeRender@WaterReflection@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Controllers!WrapAngle sh3controllers 1000ef00 ?WrapAngle@@YAMMM@Z
SH3Sound!FadeCurve sh3sound 10004010 ?FadeCurve@@YAMM@Z
SH3Sound!Gust::Get sh3sound 100020a0 ?Get@Gust@@QAEMXZ
SH3Sound!Gust::Init sh3sound 10001ea0 ?Init@Gust@@QAEXM@Z
SH3Sound!Gust::Update sh3sound 10001710 ?Update@Gust@@QAEPAU1@M@Z
SH3Sound!InSphere sh3sound 10001dd0 ?InSphere@@YA_NPAM0@Z
SH3Sound!IsSubmerged sh3sound 10006c80 ?IsSubmerged@@YA_NPAUsObject@@I@Z
SH3Sound!Map sh3sound 100011c0 ?Map@@YAMMMMMMMM@Z
SH3Sound!RandomRange sh3sound 10001750 ?RandomRange@@YAMMM@Z
SH3Sound!RotateVector sh3sound 10008cd0 ?RotateVector@@YAXPAM00@Z
SH3Sound!SdAmbient::SetVolume sh3sound 100022b0 ?SetVolume@SdAmbient@@QAEXHM@Z
SH3Sound!SdDetect::Action sh3sound 100031c0 ?Action@SdDetect@@UAEXM@Z
SH3Sound!SdDetect::Ping sh3sound 100034b0 ?Ping@SdDetect@@UAEXXZ
SH3Sound!SdDetect::Recalc sh3sound 10003040 ?Recalc@SdDetect@@UAEXXZ
SH3Sound!SdMusic::Action sh3sound 10004850 ?Action@SdMusic@@UAEXM@Z
SH3Sound!SdMusic::StartLoad sh3sound 10004540 ?StartLoad@SdMusic@@QAEXXZ
SH3Sound!SdProxyStop::Action sh3sound 100053d0 ?Action@SdProxyStop@@UAEXM@Z
SH3Sound!SdProxyStop::BeforeRender sh3sound 10005440 ?BeforeRender@SdProxyStop@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Sound!SdShipCtl::BeforeRender sh3sound 100057b0 ?BeforeRender@SdShipCtl@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Sound!SonarCtl::Action sh3sound 10009250 ?Action@SonarCtl@@UAEXM@Z
SH3Sound!SonarCtl::BeforeRender sh3sound 100095c0 ?BeforeRender@SonarCtl@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z
SH3Sound!SonarCtl::Turn sh3sound 10008d40 ?Turn@SonarCtl@@UAEXM_N@Z
SH3Sound!TransformPoint sh3sound 10007f60 ?TransformPoint@@YAXPAMAAUTransform3D@@0@Z
Sound!CMp3File::Decode sound 10005d00 ?Decode@CMp3File@@UAEXXZ
Sound!CPlaylist::Action sound 10002b90 ?Action@CPlaylist@@UAEXM@Z
Sound!CPlaylist::IsLoaded sound 10001cb0 ?IsLoaded@CPlaylist@@QAEHH@Z
Sound!CPlaylist::PlayNext sound 10002870 ?PlayNext@CPlaylist@@QAEXM@Z
Sound!CPlaylist::WaitLoaded sound 10001d60 ?WaitLoaded@CPlaylist@@QAEHH@Z
Sound!CSSource::GetPlayPos sound 10004e30 ?GetPlayPos@CSSource@@QAEMXZ
Sound!CSSource::GetPlaySize sound 100045a0 ?GetPlaySize@CSSource@@QAEMXZ
Sound!CSSource::SetPitch sound 10005090 ?SetPitch@CSSource@@QAEXM@Z
Sound!CSSource::SetVolume sound 10005020 ?SetVolume@CSSource@@QAEXM@Z
Sound!CSoundFile::GetDecoded sound 100015f0 ?GetDecoded@CSoundFile@@QAEMXZ
Sound!CSoundFile::GetPlayed sound 10001630 ?GetPlayed@CSoundFile@@QAEMXZ
Sound!III_antialias sound 1000d030 ?III_antialias@@YAXQAY0BC@MPAUgr_info_s@@@Z
Sound!RandInt sound 10003d10 ?RandInt@@YAHH@Z
Sound!RandRange sound 10001a90 ?RandRange@@YAMMM@Z
Sound!SMicrophone::Action sound 100040e0 ?Action@SMicrophone@@UAEXM@Z
Sound!SMicrophone::Message sound 10004270 ?Message@SMicrophone@@UAEHHII@Z
Sound!SdPlaylist::Action sound 10003980 ?Action@SdPlaylist@@UAEXM@Z
Sound!SoundMgr::GetCatVolume sound 10006ff0 ?GetCatVolume@SoundMgr@@UAEMH@Z
Sound!SoundSourceCtl::Action sound 100084d0 ?Action@SoundSourceCtl@@UAEXM@Z
Sound!SoundSourceCtl::ApplyVolume sound 100080d0 ?ApplyVolume@SoundSourceCtl@@QAEXXZ
Sound!SoundSourceCtl::Create sound 10007d80 ?Create@SoundSourceCtl@@UAEXPBD_N@Z
Sound!SoundSourceCtl::Message sound 100081c0 ?Message@SoundSourceCtl@@UAEHHII@Z
Sound!TransformPoint sound 10003f30 ?TransformPoint@@YAXPAM00@Z
Sound!dct12 sound 1000d7c0 ?dct12@@YAXPAM0000@Z
Sound!dct36 sound 1000d220 ?dct36@@YAXPAM0000@Z
Sound!dct64_1 sound 100094e0 ?dct64_1@@YAXPAM0000@Z
Sound!get_gain sound 1000bea0 ?get_gain@@YAMPAUgr_info_s@@H@Z
Sound!init_layer2 sound 1000a390 ?init_layer2@@YAXXZ
Sound!make_decode_tables sound 1000e510 ?make_decode_tables@@YAXJ@Z
Sound!mpstr::do_layer3 sound 1000e020 ?do_layer3@mpstr@@QAEHPAMPAH@Z
Sound!synth_window sound 10009de0 ?synth_window@@YAXPAM00H@Z
StateMachineCtl!RandomAction::Execute statemachinectl 10003a80 ?Execute@RandomAction@@UAE_NPAXPAD@Z
StateMachineCtl!SMActionInst::WaitUntilElapsed statemachinectl 100033e0 ?WaitUntilElapsed@SMActionInst@@UAE_NPAD@Z
Utils!CBSphereFinder::Message utils 10005340 ?Message@CBSphereFinder@@UAEHHII@Z
Utils!TransformPoint utils 10002a30 ?TransformPoint@@YAXPAMPAUTransform3D@@0@Z
Utils!VectorMAdd utils 10003ff0 ?VectorMAdd@@YAXPAM00M@Z
Utils!utl::GetDistance utils 10004290 ?GetDistance@utl@@YAMAAY02M00000PAUQuat@@@Z
Utils!utl::GetDistance utils 10004150 ?GetDistance@utl@@YAMAAY02M000PAY02M@Z
Utils!utl::IntersectBBwithBB utils 10004850 ?IntersectBBwithBB@utl@@YA_NAAUTransform3D@@AAY112M01@Z
Utils!utl::IntersectSphereWithBB utils 100050d0 ?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z
Utils!utl::Solve3x3System utils 10004030 ?Solve3x3System@utl@@YA_NAAY122MAAY02M1@Z
anim!ExtAnimCtl::Action anim 10001ff0 ?Action@ExtAnimCtl@@UAEXM@Z
anim!ExtAnimCtl::Update anim 10002180 ?Update@ExtAnimCtl@@UAE_NM@Z
anim!MngExtAnim::Action anim 10002740 ?Action@MngExtAnim@@UAEXM@Z
movietex!CAnimatedTexture::Action movietex 100017d0 ?Action@CAnimatedTexture@@UAEXM@Z
'''


def _simple():
    out, seen = [], {}
    for line in SIMPLE.strip().splitlines():
        fid, image, ova, sym = line.split()
        seen[fid] = seen.get(fid, 0) + 1
        out.append(D(fid if seen[fid] == 1 else '%s#%d' % (fid, seen[fid]), image, int(ova, 16), sym,
                     **SIMPLE_KW.get(fid, {})))
    return out


# options of some SIMPLE entries: Kernel's vector helpers that write the caller's locals modelled (a stub leaves
# them as stack garbage, different on the two sides once a wild call returns through the nop page)
def _fx_category(k, j, rng):
    """InteriorEffectsManager's category {effects, count, to play}: up to 12 effects (as PlayRandomEffects' case)"""
    return P(obj(2 + j)) + P(rng.randrange(13)) + P(rng.randrange(13))


def _wake_ring(k, rng, put):
    n = (1, 16, 4, 1)[k] if k < 4 else rng.randint(1, 16)
    c = (0, 2 * n + 2, 2 * n + 2, 1)[k] if k < 4 else rng.randint(0, 2 * n + 2)
    return {0x170: P(n), 0x40: P(c), 0x17c: P(min(c, rng.randint(0, 2 * n + 2)))}


_WAKE_VT = fn_bounds.node(2220)


def _wake_geometry(k, rng, put):
    for at, b in fake_vtable(_WAKE_VT, 20).items():
        put(at, b)
    return {0: P(_WAKE_VT)}


def _bitmap_particles(e):
    """FastBitmapParticle e (0x190 bytes each, 0x10003e82) of FastParticleGenerator::Update: the ring of particles
    +0x14 (its size: 1.4b wraps the index to it, 0x10003b19 / 0x10003c7b), the time to the next particle +0x18 and the
    period +0x1c (the emission loop 0x10003b93-0x10003e78 runs while the time exceeds the period; a period <= 0
    loops for ever: not realistic), the particles alive +0xd0 (the loop 0x10003b10-0x10003b55 counts them down)
    and +0xd4 / +0xd8 / +0xe0 / +0xe4 within the ring"""
    def gen(k, rng, put):
        n = rng.randint(1, 32)
        alive = rng.randint(0, n)
        return {0x14: P(n), 0x18: F(rng.uniform(0, 0.5)), 0x1c: F(rng.uniform(0.05, 0.5)), 0x2c: F(rng.uniform(0, 1)),
                0xd0: P(alive), 0xd4: P(rng.randint(0, alive)), 0xd8: P(rng.randint(0, alive)),
                0xe0: P(rng.randint(0, n)), 0xe4: P(rng.randint(0, n)), 0xe8: P(rng.randint(0, 64))}
    return gen


def _mesh_shape(k):
    """(vertices, faces) of input k: a triangle, a quad, a box, then small random meshes"""
    import random
    return ((3, 1), (4, 2), (8, 12), (3, 1))[k] if k < 4 else (lambda r: (r.randint(3, 24), r.randint(1, 24)))(
        random.Random(7100 + k))


def _mesh_faces(k, rng, put):
    """a pointer to the faces (3 word vertex indices each, below the vertex count) of _mesh_shape(k)"""
    nv, nf = _mesh_shape(k)
    a = fn_bounds.node(2000 + k)
    put(a, b''.join(struct.pack('<HHH', *(rng.randrange(nv) for _ in range(3))) for _ in range(nf)))
    return P(a)


def _grid(k):
    """a bicubic patch's tessellation (what ComputeMeshNormals smooths): a W x H grid of quads (two faces each) over a
    gentle height field, unit spacing in x / z: (vertex bytes, face bytes, faces)"""
    import random
    rng = random.Random(7200 + k)
    w, h = ((1, 1), (2, 2), (3, 2), (2, 1))[k] if k < 4 else (rng.randint(1, 4), rng.randint(1, 3))
    vb = b''.join(struct.pack('<3f', x, rng.uniform(-0.3, 0.3), z) for z in range(h + 1) for x in range(w + 1))
    fb = b''
    for z in range(h):
        for x in range(w):
            a, b, c, d = z * (w + 1) + x, z * (w + 1) + x + 1, (z + 1) * (w + 1) + x, (z + 1) * (w + 1) + x + 1
            fb += struct.pack('<6H', a, c, b, b, c, d)
    return vb, fb, 2 * w * h


def _grid_arg(i):
    def gen(k, rng, put):
        vb, fb, nf = _grid(k)
        if i == 3:
            return P(nf)
        a = fn_bounds.node((2500 if i == 0 else 2000) + k)
        put(a, vb if i == 0 else fb)
        return P(a)
    return gen


def _strip_list(k, rng, put):
    """an sGeometry's strip list (+0x9c; RenderStripList's reading 0x10013a7e-0x10013c13): a byte of groups; per group
    a byte material (an index into the materials +0x5c), a word of strips; per strip a byte n (1: one face) and n
    entries of a word vertex and a byte"""
    groups = (1, 2, 1, 3)[k] if k < 4 else rng.randint(1, 3)
    b = bytes([groups])
    for g in range(groups):
        strips = rng.randint(1, 3)
        b += bytes([rng.randrange(4)]) + struct.pack('<H', strips)
        for _ in range(strips):
            n = (1, 3, 6)[rng.randrange(3)]
            b += bytes([n]) + b''.join(struct.pack('<HB', rng.randrange(24), rng.randrange(256)) for _ in range(n))
    a = fn_bounds.node(2100 + k)
    put(a, b)
    return P(a)


def _movie(k, rng, put):
    """movietex: the catch-up loop 0x10002500-0x1000272f plays frames while the time +0x6c (less dt) is below 0, each
    adding 1 / fps (+0x4c, an int: 1.4b's fild 0x100026df); a Bink video's 1 .. 60 fps (the edges 1 and 60), the time
    -0.05 .. 0.05 s, the frames +0x50 (1 .. 200) and the frame +0x60 within them, the play mode +0x54 0 .. 3 (the jump
    table 0x1000250c), the direction +0x74 +-1, the texture +0x64 x +0x68 (1 .. 64 texels a side: the copy loops
    0x10002767-0x100027a5)"""
    fps = (1, 60, 25)[k] if k < 3 else rng.randint(1, 60)
    frames = rng.randint(1, 200)
    return {0x44: FB(0.0, 1.0)(k + 8, rng, put), 0x48: FB(0.0, 1.0)(k + 8, rng, put), 0x4c: P(fps), 0x50: P(frames),
            0x54: P(rng.randrange(4)), 0x60: P(rng.randrange(frames)), 0x64: P(rng.randint(1, 64)),
            0x68: P(rng.randint(1, 64)), 0x6c: FB(-0.05, 0.05)(k + 8, rng, put), 0x74: P(rng.choice((1, -1)))}


_CHOICES_VT = fn_bounds.node(2200)


def _choices(k, rng, put):
    """EffectChoices::Action: the member +0x40's first virtual (thiscall, 2 arguments: its vtable here _CHOICES_VT)
    picks the choice; the target itself (input 0) ends the action (0x100063a4).  Then 1.4b updates this controller and
    the ones after it (next +4, 0x100063b0-0x100063bc) and the target's controllers (+0xa0, 0x100063be-0x100063d4),
    both walks ending at a null next: 1 .. 4 and 0 .. 4 of them"""
    target = fn_bounds.node(2300 + k)
    put(target + 0xa0, chain(4, (0, 1, 2, 4, 3, 1, 0, 2), first=2900)(k, rng, put))
    put(('ret', vslot(_CHOICES_VT, 0)), target if k == 0 else fn_bounds.node(2310 + k))
    for at, b in fake_vtable(_CHOICES_VT, 1).items():
        put(at, b)
    return {4: chain(4, (0, 1, 3, 2, 0, 1, 2, 3), first=2400)(k, rng, put), 0x2c: P(target), 0x40: P(_CHOICES_VT)}


_PLAYFX_VT = fn_bounds.node(2210)


def _playfx_vt(k, rng, put):
    """this's vtable: PlayEffect [14] is thiscall with 2 arguments (pops 8; 0x1000185b-0x10001860); a generated vtable's
    stub pops 0 and the stack moved under 1.4b's loop (as sBezier::Draw)"""
    for at, b in fake_vtable(_PLAYFX_VT, 20).items():
        put(at, b)
    return P(_PLAYFX_VT)


# an sGeometry's materials: the count +0x34, the array +0x5c (RenderStripList indexes it by a byte, 0x10013a97):
# none, one, then 2 .. 8 materials
_MATERIALS = I(2, 8, edges=(0, 1))
_EARC = ((0.0, 1.0, 1.0), (0.0, 1.0, 0.999), (1.0, 0.0, 1.0), (1.0, 0.0, 0.999), (-3.0, 3.0, 0.25))
# EnvWeatherType {entries, count}: entries of 0x48 bytes (SunAltitudeAngle and 17 colours / factors); the shipped
# data/Env/EnvColors_{Atl,Arct,Med}.dat hold 21 entries (SunAltitudeAngle 21 times) in all.  The scans 0x10002e69 /
# 0x10002d99 run to count - 1: 0 and 1 (no scan, 0x10002e41), 2, 21, then 3 .. 20
_ENVCOUNT = [(('arg0', 4), I(3, 20, edges=(0, 1, 2, 21)))]
# CRadarView's profile: +0x1cc points (Init: the texture width +0x48 less twice the margin +0x4c, 0x1000d22b; the
# array +0x1d0 holds count + 1, 0x1000d23e): 0 (Init's floor, 0x1000d258), 1, 256 (a 256-texel radar texture), then
# 2 .. 255
_RADAR = [(('ecx', 0x1cc), I(2, 255, edges=(0, 1, 256)))]
SIMPLE_KW = {
    # the damaged object's geometry (target +0xa0, its geometry +0x28): its materials (the loop 0x10013ba0-0x10013c03)
    'EnvSim!VisualDamage::Action': {'bounds': [(('ecx', 0xa0, 0x28, 0x34), _MATERIALS)]},
    # the target's geometry (+0x2c, +0x28): its materials (the loop 0x10013720-0x10013773)
    'SH3Controllers!WaterReflection::BeforeRender': {'bounds': [(('ecx', 0x2c, 0x28, 0x34), _MATERIALS)]},
    # a bicubic patch's tessellation (_grid): the vertices (arg0), the faces (arg2: word vertex indices; 1.4b scans
    # them for the largest, 0x1000c070-0x1000c09d) and their number (arg3), the tolerance (arg4) 0.001 .. 0.1 of the
    # smoothing iterations (they run until the largest change is below it: random vertices and faces diverge)
    # known_finding: on these meshes our normals differ from 1.4b by up to 85 ULP (values near 0) and 6e-8, from the
    # second smoothing iteration on
    # (1.4b keeps a per-vertex sum of the face loop 0x1000c2f2-0x1000c492 in st, faddp st(2) at 0x1000c47e; ours
    # rounds it to a float local each face): exactly the x / z of the normals (arg1, 12 bytes a vertex, at most 20
    # vertices: _grid), within 128 ULP and 1e-7; any other difference fails
    'Kernel!sBiCubicEvaluator::ComputeMeshNormals': {'known_finding': {
        'id': 'ComputeMeshNormals ULP (open: restore 1.4b\'s float rounding?)',
        'fix': known_findings.float_ulps(1, 12, (0, 8), 20, 128, 1e-7)}, 'bounds': [
        (('arg0',), _grid_arg(0)), (('arg2',), _grid_arg(2)), (('arg3',), _grid_arg(3)),
        (('arg4',), FB(0.001, 0.1))]},
    # numVertices +0x28 (the loop 0x1000d187-0x1000d206; 1.4b reads vertex 0 before it): 1, 2, a box's 8, then to 64
    'Kernel!sGeometry::ComputeBoundingBox': {'bounds': [(('ecx', 0x28), I(3, 64, edges=(1, 2, 8)))]},
    # the object's strip list (_strip_list) and its geometry's materials; dev: the render states go to the D3D device
    # (SetRenderState pops 12, 0x10013a72 / 0x10013adb; a generated device's stub pops 0)
    # (the object's geometry +0x28: 1.4b reads its strip list with no null test, 0x100139d8-0x100139db; a generated
    # small int there is no geometry: a node's)
    'Kernel!sCamera::RenderStripList': {'dev': True, 'bounds': [
        (('arg0', 0x28), lambda k, rng, put: P(fn_bounds.node(2600 + k))), (('arg0', 0x28, 0x9c), _strip_list),
                                                   (('arg0', 0x28, 0x34), I(4, 8))]},
    # the geometry's numVertices +0x28 (1.4b clears 3 floats a vertex, 0x1000b300 rep stosd) and numFaces +0x2c
    'SH3Controllers!MeshAnimation::ComputeNormals': {'bounds': [
        (('arg0', 0), lambda k, rng, put: {0x28: P(_mesh_shape(k)[0]), 0x2c: P(_mesh_shape(k)[1])})]},
    # gr_info (eax: LTCG, 0x1000d030): block_type +0x14 (2: short blocks), mixed_block_flag +0x18, maxb +0x38 (the subbands with
    # data, at most SBLIMIT 32: the loop 0x1000d060-0x1000d217 runs maxb - 1 times): 0, 1, 32, then 2 .. 31
    'Sound!III_antialias': {'bounds': [(('eax', 0), lambda k, rng, put: {
        0x14: P(rng.randrange(4)), 0x18: P(rng.randrange(2)), 0x38: I(2, 31, edges=(0, 1, 32))(k, rng, put)})]},
    'SH3Controllers!EffectChoices::Action': {'bounds': [(('ecx', 0), _choices)], 'pops': {_CHOICES_VT + 0x800: 8}},
    # the strip list's render states go to the D3D device (SetRenderState pops 12: a generated device's stub pops 0)
    # the target's controllers (+0x2c, +0xa0: next +4, 1.4b's walk 0x10012f73-0x10012fa8 ends at a null next)
    'SH3Controllers!WaterInteraction::Action': {'bounds': [(('ecx', 0x2c, 0xa0), chain(4, (0, 1, 2, 4, 3, 1, 0, 2)))]},
    # StartLoad waits for the loader thread to set +0x1a8 (the Sleep(15) loop 0x10004558-0x10004564): one thread
    # here, so Sleep is the loader finishing (it sets the flag of THIS); 0 (one wait) or already loaded
    'SH3Sound!SdMusic::StartLoad': {'ecx': 'k:%d' % obj(12), 'bounds': [(('ecx', 0x1a8), I(0, 1, edges=(0, 1), size=1))],
                                    'intrinsics': {'imp:kernel32.dll!Sleep': b'\xc6\x05' + P(obj(12) + 0x1a8) + b'\x01\xc2\x04\x00'}},
    'SH3Controllers!CRadarView::DrawProfile': {'bounds': _RADAR},     # (the loop 0x1000c874-0x1000c8a7)
    'SH3Controllers!CRadarView::Update': {'bounds': _RADAR},          # (the loop 0x1000cdb0-0x1000ce62, count + 1)
    # m_nRangeSteps +0x50 (the loop 0x1000d1f0-0x1000d223 runs to it): 0 .. 5 as DrawScale's case
    'SH3Controllers!CRadarView::Init': {'bounds': [(('ecx', 0x50), I(0, 5, edges=(0, 1, 5)))]},
    # count (arg1): the bitmap particles, 0 .. 2 (Action's m_nBitmapParticles +0x9c, as its case), each a
    # realistic FastBitmapParticle (_bitmap_particles); dt (arg2) a frame, 0 .. 0.1 s (as Action's case)
    'Particles!FastParticleGenerator::Update': {'bounds': [
        (('arg1',), I(0, 2, edges=(0, 1, 2))), (('arg2',), FB(0.0, 0.1)),
        (('arg0', 0), _bitmap_particles(0)), (('arg0', 0x190), _bitmap_particles(1))],
        # (dead_reads: 1.4b compares 4 bytes of the particle at +4 with a constant, 0x10003aef-0x10003af9 repe cmpsb,
        # and overwrites the flags before any test, 0x10003aff / 0x10003b05: ours has no such compare)
        'dead_reads': [0x10003af9]},
    # m_nDrops +0x58 (the drop loop 0x10005eb0-0x10005fba runs to it): the drops are an array of 0x20-byte RainDrop at
    # +0x84 up to +0xfa84 (the next members, 0xfa90...), 2000 at most: 0 (no loop, 0x10005e9d), 1, 2000 (full; a
    # realistic input that needs about 300 000 instructions: max_insns raised for it), then 2 .. 40 (as BeforeRender's
    # case).  The target's ancestors (sObject parent +0x2c: 1.4b's walk up 0x10005a50-0x10005a77 ends at the root, a
    # null parent): none to 4
    # (free_iat_reads: 1.4b keeps Random32's import address in ebp for the drop loop, 0x10005ea3; ours calls through
    # the slot each time: codegen, the calls themselves are compared)
    'EnvSim!Rain::Action': {'max_insns': 600000, 'free_iat_reads': True, 'bounds': [
        (('ecx', 0x58), I(2, 40, edges=(0, 1, 2000))), (('ecx', 0x2c, 0x2c), chain(0x2c, (0, 1, 2, 4, 3, 1, 0, 2)))]},
    'EnvSim!EnvColors::GetColorAt': {'bounds': _ENVCOUNT},
    'EnvSim!EnvColors::GetFloatAt': {'bounds': _ENVCOUNT},
    # count (arg0): the effects to play, drawn from the 30-entry index table (0x100017f4 mov edx, 0x1e; the loop
    # 0x10001874 runs count times): 0 (none, 0x100017ee), 1, 30, 31 (just past: 1.4b clamps the category's count to 30,
    # 0x10001806), then 2 .. 29.  The categories +0xd8 / +0xdc: 0, 1 or 3 (as PlayRandomEffects' case) of up to 12
    # effects each (their count indexes the same 30-entry table, 0x1000173e)
    'EffectManagers!InteriorEffectsManager::PlayRandom': {'bounds': [
        (('arg0',), I(2, 29, edges=(0, 1, 30, 31))),
        (('ecx', 0xd8), array([3], _fx_category)), (('ecx', 0xdc), I(0, 3, edges=(0, 1, 3))), (('ecx', 0), _playfx_vt)],
        'pops': {_PLAYFX_VT + 0x800 + 16 * 14: 8}},
    # this is an sBezier (its vtable: GetPoint [1], thiscall, pops 8: 0x100010ce); a generated vtable's stub pops 0 and
    # the stack slot of 1.4b's loop variable t (0.05 .. 1 in steps of 0.05, 0x100010ee) moved under it
    'BezierWaypoint!sBezier::Draw': {'off': lambda pair: vt_cases('sBezier')(pair)},
    # the step in degrees (x pi / 180, 0x10002208; the loop runs to 2 pi, 0x10002333; no caller in the shipped
    # binaries): 360 (one segment), 359 (just under: two), 1 (360 segments), then 2 .. 45; a step <= 0 loops for
    # ever in 1.4b (not realistic).  The lines so far (this +0x30, next +4: the walk 0x10002300 ends at a null next)
    'DrawLib!CDrawingLines::Ellipse': {'bounds': [(('arg4',), FB(2.0, 45.0, edges=(360.0, 359.0, 1.0))),
                                                  (('ecx', 0x30), chain(4, (0, 1, 3, 0, 2, 5, 1, 0)))]},
    # from angle a0 (arg4) to a1 (arg5) in steps (arg6), radians (no caller in the shipped binaries): |a1 - a0| =
    # step (no step, 0x10002445) and just over it, both directions, then a0, a1 in [-2 pi, 2 pi], the step 0.1 ..
    # 1; a step <= 0 loops for ever in 1.4b (not realistic).  The lines so far: this +0x30, next +4 (0x10002616)
    'DrawLib!CDrawingLines::EllipseArc': {'bounds': [
        (('arg4',), FB(-6.28, 6.28, edges=[e[0] for e in _EARC])),
        (('arg5',), FB(-6.28, 6.28, edges=[e[1] for e in _EARC])),
        (('arg6',), FB(0.1, 1.0, edges=[e[2] for e in _EARC])),
        (('ecx', 0x30), chain(4, (0, 1, 3, 0, 2, 5, 1, 0)))]},
    # the lines (this +0x30, next +4: 1.4b's walk 0x10001fe4 ends at a null next), none to 6
    'DrawLib!CDrawingLines::RenderLines': {'bounds': [(('ecx', 0x30), chain(4, (0, 1, 2, 6, 3, 1, 4, 2)))]},
    # the vertices (this +0x30 the count, +0x34 the array of 0x3c-byte vertices, the loops 0x100028a6 / 0x10002a29 /
    # 0x10002ab9): 0 (no loop, 0x1000287a), 1, 3 (a triangle), 4, then up to 32
    'DrawLib!CDrawingPrimitive::Render': {'bounds': [(('ecx', 0x30), I(0, 32, edges=(0, 1, 3, 4)))]},
    # the number of floats +0x64 (the loops 0x10005946 / 0x100059f2 / 0x10005a46 / 0x10005a9d run to it; a mask byte
    # +0x60 per 8 floats, 0x1000593c): 0 (no loop, 0x100058f6), 1, 8, 9 (one mask byte and just past it), then to 24
    'Kernel!sFloatArrayController::ComputeValue': {'bounds': [(('ecx', 0x64), I(0, 24, edges=(0, 1, 8, 9)))]},
    # the wake points: a ring of 2 n + 2 (n = +0x170; 1.4b clamps the count +0x40 to it, 0x100104e4, and its loop
    # 0x100105a0-0x100105cf runs to the count): n 1 .. 16, the count 0, full (2 n + 2) or in between.  The wake
    # object's geometry (+0x50, +0xa0: 1.4b writes its vertices with no null test, 0x10010614-0x1001061d and
    # 0x10010ca3...; a generated small int there is no geometry): a node's
    # The wake object's geometry (+0x50, +0x28; 1.4b calls it with no null test, 0x10010244 / 0x10010a9b) is an
    # sGeometry: its virtual [12] (0x10010aa3-0x10010b03, 3 arguments) pops 12; a generated vtable's stub pops 0 and the
    # stack moved under 1.4b's locals (as sBezier::Draw)
    'EnvSim!ShipWake::Action': {'bounds': [(('ecx', 0), _wake_ring),
                                           (('ecx', 0x50, 0xa0), lambda k, rng, put: P(fn_bounds.node(2700 + k))),
                                           (('ecx', 0x50, 0x28), lambda k, rng, put: P(fn_bounds.node(2730 + k))),
                                           (('ecx', 0x50, 0x28, 0), _wake_geometry)],
                                'pops': {_WAKE_VT + 0x800 + 16 * 12: 12}, 'seed': 2, 'intrinsics': {'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z': bytes.fromhex(
        '8b4424048b4c240c8b118910 8b5104895004 8b5108895008c3'.replace(' ', ''))}},
}


CASES = [
    D('Kernel!sGeometry::RayIntersect', 'kernel', 0x1000d4e0, '?RayIntersect@sGeometry@@QAEHAAY02M0MPAM_N@Z', n=12,
      names=[(ENGALLOC, 0x1000c5b0, ENGALLOC)]),     # (the original's EngAlloc is named operator new in its reports)
    D('Kernel!sCamera::SetAlphaFunc', 'kernel', 0x10015630, '?SetAlphaFunc@sCamera@@SAXW4Func@@M@Z', args='i:0:8,f',
      dev=True),
    D('Kernel!sCamera::SetGlobalTransparencyFactor', 'kernel', 0x10012370, '?SetGlobalTransparencyFactor@sCamera@@SAXM@Z',
      dev=True),
    D('Kernel!ActivateLight', 'kernel', 0x10006c80, '?ActivateLight@@YGXPAUsLight@@_NPAUsLightTable@@PAUTransform3D@@H@Z',
      off=activatelight_off, dev=True),
    A('EnvSim!CPEnvSim_NightFar', 'envsim', '?CPEnvSim_NightFar@@YAMPAVFogTable@@N@Z', nightfar_checks),
    A('EnvSim!CPEnvSim_WeatherTimer', 'envsim', '?CPEnvSim_WeatherTimer@@YA_NPAVSEnvMgr@@MH@Z', weathertimer_checks),
    A('EnvSim!CPEnvSim_WeatherCycle', 'envsim', '?CPEnvSim_WeatherCycle@@YA_NPAVSEnvMgr@@MH@Z', weathercycle_checks),
    A('EnvSim!CPEnvSim_StieblerWind', 'envsim', '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z', stieblerwind_checks),
    A('EnvSim!StabAnyFaceInRange', 'envsim', '?StabAnyFaceInRange@@YA_NPAUsGeometry@@PAMM@Z', anyface_checks),
    A('SH3Controllers!Sqr', 'sh3controllers', '?Sqr@@YAMM@Z', sqr_inv_checks),
    A('SH3Controllers!Inv', 'sh3controllers', '?Inv@@YAMM@Z', lambda pair, f: []),     # (sqr_inv_checks)
    A('SH3Controllers!SpotKey', 'sh3controllers', '?SpotKey@@YAMMMM@Z', spotkey_checks),
    A('SH3Controllers!AcquireSpotMaterial', 'sh3controllers', '?AcquireSpotMaterial@@YAPAUsRefTarget@@MMM@Z',
      acquirespot_checks),
]
CASES += [
    D('Kernel!sTextureManager::MakeActive', 'kernel', 0x1001a9b0, '?MakeActive@sTextureManager@@QAEXPAUsTexture@@H@Z',
      args='p,i:0:7'),
    # (our ActionComposeOriginal, ActionOrder.cpp, runs for real: the two ComposeTransform inlines of 1.4b's Action)
    D('Kernel!sTransform3DController::Action', 'kernel', 0x10005310, '?Action@sTransform3DController@@UAEXM@Z', n=10,
      follow=[(None, '_ActionComposeOriginal')],
      # sub-controllers this+0x24: a null-terminated list, next +4 (1.4b's three walks end at a null next: 0x1000534a,
      # 0x10005389, 0x100053b5), 0 (the empty list, tested at 0x10005322) to 5 controllers
      bounds=[(('ecx', 0x24), chain(4, (0, 1, 2, 3, 5, 1, 2, 4, 3, 0)))]),
]


def _geometry(k, nv=4, nf=3):
    """an sGeometry at obj(0): numVertices +0x28, numFaces +0x2c, vertices +0x38, normals +0x3c, faceIndices +0x40
    (int[3]), faces +0x44 (planes), the arrays in obj(1..4)"""
    import random
    rng = random.Random(1000 + k)
    g = obj(0)
    ov = {g + 0x28: P(nv) + P(nf), g + 0x38: P(obj(1)) + P(obj(2)) + P(obj(3)) + P(obj(4)),
          obj(1): b''.join(F(rng.uniform(-8, 8)) for _ in range(3 * nv)),
          obj(2): b''.join(F(rng.uniform(-1, 1)) for _ in range(3 * nv)),
          obj(3): b''.join(P(rng.randrange(nv)) for _ in range(3 * nf)),
          obj(4): b''.join(F(rng.uniform(-1, 1)) for _ in range(4 * nf))}
    return g, ov


def computenormals_off():
    out = []
    for k in range(8):
        g, ov = _geometry(k)
        r, _ = emucheck.make_inputs(1, k, '', '')
        r['ecx'] = g
        out.append((r, [k & 1, (k >> 1) & 1, (k >> 2) & 1] + [0] * 9, ov))
    return out


CASES += [
    D('Kernel!sGeometry::ComputeNormals', 'kernel', 0x1000d2d0, '?ComputeNormals@sGeometry@@QAEX_N00@Z',
      off=computenormals_off, follow=[(0x1000b610, '?ComputeFaceNormal@@YAXAAUQuat@@AAY02M11_N@Z')]),
]


def writetext_off():
    out = []
    txt = obj(5)
    for k, s in enumerate((b'Hello 42\0', b'A\0', b'\0', b'x=1.5, y=-3!\0', b'SH3 1.4b\0', b'09:30\0')):
        r, a = emucheck.make_inputs(1, k, 'i:0:800,i:0:600,i:0:1,k:%d,x,i:0:20' % txt, '')
        out.append((r, a, {txt: s}))
    return out


CASES += [
    D('Kernel!sCamera::WriteText', 'kernel', 0x10010020, '?WriteText@sCamera@@QAEXHHHPADIH@Z', off=writetext_off,
      max_insns=400000, pair_ops=False,
      names=[('?FontBits@@3PAIA', 0x10068178, '?FontBits@@3PAIA')]),   # (the original's copy of the table, by content)
]


VT = obj(13)


def class_vtable(pair, cls, at=VT):
    """A fake vtable at `at` for an object of our class `cls`: slot i is a stub ('indirect:...') that pops what our
    cls::vftable[i] pops (its `ret n`), so a virtual call on the object keeps the stack.  Returns the overlay; the
    pops go into pair.opts (call it from an `off(pair)`)."""
    vt = pair.new.by_name['??_7%s@@6B@' % cls]
    ov = fake_vtable(at, 64)
    for i in range(64):
        fn = struct.unpack('<I', pair.new.image_bytes[vt + 4 * i - pair.new.lo:vt + 4 * i + 4 - pair.new.lo])[0]
        if not pair.new.pe.is_code(fn):
            break
        pair.opts['pops'][at + 0x800 + 16 * i] = _pop_of(pair.new, fn)
    return ov


_IMPORT_POPS = {}


def _pop_of(side, fn):
    """what the code at fn pops; an import thunk (jmp [IAT]): what the original DLL's export pops"""
    code = side.image_bytes[fn - side.lo:fn - side.lo + 6]
    if code[:2] == b'\xff\x25':
        slot = struct.unpack('<I', code[2:6])[0]
        name = side.pe.iat.get(slot, '')
        if name not in _IMPORT_POPS:
            import capstone
            import check_dll
            import dll_recipes
            dll, _, sym = name.partition('!')
            image = [k for k, r in dll_recipes.RECIPES.items() if r['dll'].lower() == dll.lower()]
            pop = 0
            if image:
                pe = check_dll.PE(dll_recipes.RECIPES[image[0]]['original'])
                if sym in pe.exports:
                    va = pe.exports[sym][1]
                    for ins in capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32).disasm(pe.read(va, 0x4000), va):
                        if ins.mnemonic == 'ret':
                            pop = int(ins.op_str, 0) if ins.op_str else 0
                            break
            _IMPORT_POPS[name] = pop
        return _IMPORT_POPS[name]
    return side.callee_pop(fn) or 0


def vt_cases(cls, n=8, args='', seed=1, extra=None):
    """generated inputs with `this` (ecx) an object of cls with a fake vtable of the right pops; extra(k, this) -> more
    overlay bytes"""
    def off(pair):
        out = []
        for k in range(n):
            r, a = emucheck.make_inputs(seed, k, args, '')
            this = obj(12)
            r['ecx'] = this
            ov = class_vtable(pair, cls)
            ov[this] = P(VT)
            if extra:
                ov.update(extra(k, this))
            out.append((r, a, ov))
        return out
    return off
def _keys(k, this):
    """sKeyController: self +0x28 (0, or the object itself: Reset / Action through the fake vtable), lastKey +0x48,
    keyCount +0x4c (2..5), keyTimes +0x50 (ascending, from 0)"""
    n = 2 + k % 4
    times = [0.0] + [0.5 * (i + 1) + 0.25 * (k % 3) for i in range(n - 1)]
    return {this + 0x28: P(this if k % 2 else 0), this + 0x48: P(k % n) + P(n) + P(obj(11)),
            obj(11): b''.join(F(t) for t in times)}


CASES += [
    D('Kernel!sFloatArrayController::Reset', 'kernel', 0x10005ab0, '?Reset@sFloatArrayController@@UAEXXZ',
      off=vt_cases('sFloatArrayController'),
      # the number of floats +0x64 (1.4b's loops 0x10005b5d / 0x10005bf5 / 0x10005c9b run to it; the mask bytes +0x60
      # cover 8 floats each, 0x10005b5a): 0 (the loops skip, 0x10005b08 / 0x10005c7d), 1, 8, 9 (one mask byte and just
      # past it), then up to 24
      bounds=[(('ecx', 0x64), I(0, 24, edges=(0, 1, 8, 9)))]),
    D('Kernel!sKeyController::Action', 'kernel', 0x10004690, '?Action@sKeyController@@UAEXM@Z', n=10,
      off=vt_cases('sFloatController', n=10, args='f:-2:6', extra=_keys)),   # (a concrete class: ComputeValue pops 8)
]


THIS = obj(12)


def M(entry, image, ova, sym, own, n=8, args='', **kw):
    """D() with `this` fixed at THIS (its members generated memory) and own = [(offset from ecx, size)]: members of
    our class only (stage-2 bookkeeping beyond the original layout, or a member a switch's test reads first), whose
    reads / writes by our side alone are not compared"""
    return D(entry, image, ova, sym, n=n, args=args, ecx='k:%d' % THIS,
             own_reads=[(THIS + o, THIS + o + s) for o, s in own],
             own_members=[(THIS + o, THIS + o + s) for o, s in own], **kw)


CASES += [
    M('SH3Controllers!WatchMan::Turn', 'sh3controllers', 0x10012880, '?Turn@WatchMan@@QAEXM@Z', [(0xac, 2)], args='f'),
    M('SH3Controllers!WatchMan::SetSector', 'sh3controllers', 0x10012400, '?SetSector@WatchMan@@UAEXMM@Z', [(0x6c, 2)],
      args='f,f'),
    M('SH3Controllers!WatchMan::StartRotate', 'sh3controllers', 0x100124a0, '?StartRotate@WatchMan@@UAEXM_N@Z', [(0x6c, 2)],
      args='f,i:0:1'),   # (a virtual of the base at +0x40: m_bTargetSet / m_nRadMask at ecx+0x6c),
    M('Particles!ParticleGenerator::CreateParticles', 'particles', 0x10008380,
      '?CreateParticles@ParticleGenerator@@QAEXPAUParticleDesc@@HMP6AXPAUParticle@@0PAV1@M@ZHH@Z', [(0x10f, 1)],
      args='p,i:0:6,f,x,i:0:3,i:0:3'),
]
CASES += [
    # (the community-patch gates are zero here, as with the Steam exe: our side alone reads them)
    D('EnvSim!FogTable::GetRange', 'envsim', 0x10003bc0, '?GetRange@FogTable@@QAEXPAM0@Z',
      gates=[('?g_cpEnvSim@@3UCPEnvSimGate@@A', 1)]),
    D('CameraBehavior!CCameraEffects::Action', 'camerabehavior', 0x100025f0, '?Action@CCameraEffects@@UAEXM@Z', args='f',
      gates=[('?g_cpCamVibration@@3PBHB', 4)]),
]
CASES += [
    # (our Map is run for real: LTCG keeps m_fRpm / the top rpm in edx / ecx across the call, which Map leaves alone)
    D('SH3Sound!SdAirplane::Action', 'sh3sound', 0x100013e0, '?Action@SdAirplane@@UAEXM@Z', args='f',
      follow=[(0x100011c0, '?Map@@YAMMMMMMMM@Z')]),
]
CASES += [
    # (SetVolume run for real: an LTCG convention, its environment in a register)
    # (m_nFade +0x108 within 0..4: it indexes g_afFade; SoundVolume's parameter type is named differently in the
    # original's reports)
    D('SH3Sound!SdAmbient::Action', 'sh3sound', 0x10002330, '?Action@SdAmbient@@UAEXM@Z',
      off=lambda: random_cases(8, 1, 'f', 'k:%d' % THIS, overlays=lambda c, r: {THIS + 0x108: P(c % 5)}),
      follow=[(0x100022b0, '?SetVolume@SdAmbient@@QAEXHM@Z')],
      names=[('?SoundVolume@@YAXPAVSoundSourceCtl@@M@Z', 0x10001c80, '?SoundVolume@@YAXPAVSoundSourceCtl@@M@Z')]),
]


GETVARS = 'imp:utils.dll!?GetLocalVarsFrom@@YAPAVIVariables@@PAUsRefTarget@@@Z'


def vars_off(args='', n=8, bearing=(0.0, 45.0, -10.0, 0.0, 359.0, 0.0, 1.5, 0.0)):
    """the target's variable set (GetLocalVarsFrom) a fake IVariables at obj(6) (none in case 0): GetFloat (slot 2)
    pops its name and returns the bearings in turn, IsEqual (slot 3) pops 8"""
    def off(pair):
        vt = obj(7)
        pair.opts['pops'].update({vt + 0x800 + 16 * i: p for i, p in ((0, 0), (1, 8), (2, 4), (3, 8), (4, 12), (5, 4))})
        out = []
        for k in range(n):
            r, a = emucheck.make_inputs(1, k, args, '')
            r['ecx'] = THIS
            v = obj(6) if k else 0
            ov = dict(fake_vtable(vt, 6))
            ov[obj(6)] = P(vt)
            out.append((r, a, ov, {GETVARS: v, vslot(vt, 2): struct.unpack('<I', F(bearing[k % len(bearing)]))[0]}))
        return out
    return off


CASES += [
    M('SH3Controllers!WatchMan::RotateToTarget', 'sh3controllers', 0x100124f0, '?RotateToTarget@WatchMan@@UAEXXZ',
      [(0x6c, 2)], off=vars_off()),
]
CASES += [
    # (the rotation / translation masks +0x94 / +0x98 within 0..7: they index s_Modes)
    D('SH3Controllers!FollowParent::Action', 'sh3controllers', 0x10009100, '?Action@FollowParent@@UAEXM@Z', n=12,
      off=lambda: random_cases(12, 1, 'f', 'k:%d' % THIS, overlays=lambda c, r: {
          THIS + 0x94: P(c % 8) + P((c * 3) % 8) + bytes([c > 1])})),
]


# Models of Kernel's vector helpers whose results land in the caller's locals (a stub would leave them
# uninitialised, different stack garbage on the two sides): VectorInverseTransform(out, tr, v) copies v,
# Normalize(out, v) copies v and returns 1.  (cdecl, both)
VECTOR_MODELS = {
    'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z':
        bytes.fromhex('8b442404 8b4c240c 8b11 8910 8b5104 895004 8b5108 895008 c3'.replace(' ', '')),
    'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z':
        bytes.fromhex('8b442404 8b4c2408 8b11 8910 8b5104 895004 8b5108 895008 d9e8 c3'.replace(' ', '')),
}


def lod_off(pair):
    """Lod::BeforeRender: `this` a Lod and g_LodClass.m_pCamera (0x1001f570; ours +0x1c in g_LodClass) a LodCamera,
    both with fake vtables of the right pops (the virtual calls between keep the object on the stack: a wrong pop
    would move it)"""
    out = []
    cam_vt = obj(15)
    for k in range(8):
        r, a = emucheck.make_inputs(1, k, 'p,p,i:0:1', '')
        r['ecx'] = THIS
        ov = class_vtable(pair, 'Lod')
        ov.update(class_vtable(pair, 'LodCamera', cam_vt))
        ov[THIS] = P(VT)
        ov[obj(14)] = P(cam_vt)
        out.append((r, a, ov, {}, [(0x1001f570, pair.new.by_name['?g_LodClass@@3VLodClass@@A'] + 0x1c, P(obj(14)))]))
    return out


CASES += [
    D('SH3Controllers!Lod::BeforeRender', 'sh3controllers', 0x1000ac90,
      '?BeforeRender@Lod@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', off=lod_off, intrinsics=VECTOR_MODELS),
]
CASES += [
    # (1.4b's one copy, 0x10003290, is RandomRange: our RandomBetween, Rain.cpp, is folded with it in both builds)
    D('EnvSim!RandomBetween', 'envsim', 0x10003290, '?RandomBetween@@YAMMM@Z', args='f:-5:5,f:-5:5',
      names=[('?RandomBetween@@YAMMM@Z', 0x10003290, '?RandomBetween@@YAMMM@Z')]),
]


def float_off():
    """Float::Action: m_pWater +0x40 a water object at obj(1) (m_sea at +0xb4: x / z tile factors +0xc4 / +0xcc,
    ScaleY +0xc8; its geometry +0x28 at obj(2), vertices +0x38 a 65 x 66 grid at obj(3)); the target at +0x2c an
    object at obj(4) whose world.t (+0x90) lies within some tiles; m_bInit 0 / 1, the flags 0 / 1"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(500 + k)
        r, a = emucheck.make_inputs(1, k, 'f', '')
        r['ecx'] = THIS
        w, g, o = obj(1), obj(2), obj(4)
        ov = {THIS + 0x2c: P(o), THIS + 0x40: P(w) + F(rng.uniform(-2, 2)) + F(rng.choice((90.0, 80.0, 60.0))) +
              bytes([k & 1]),
              w + 0x28: P(g), w + 0xc4: F(rng.uniform(1, 30)) + F(rng.uniform(0.5, 2)) + F(rng.uniform(1, 30)),
              g + 0x38: P(obj(3)),
              obj(3): b''.join(F(rng.uniform(-3, 3)) for _ in range(65 * 66 * 3)),
              o + 0x68: bytes([k >> 1 & 1]), o + 0x90: F(rng.uniform(-5000, 5000)) + F(rng.uniform(-5, 5)) +
              F(rng.uniform(-5000, 5000)), o + 0x9c: bytes([k >> 2 & 1])}
        out.append((r, a, ov))
    return out


CASES += [
    # (1.4b inlines FloatGetHeight into Float::Action, ours calls it: run for real; floor, an msvcr71 import, is a
    # stub on both sides)
    D('EnvSim!Float::Action', 'envsim', 0x100037f0, '?Action@Float@@UAEXM@Z', off=float_off,
      follow=[(None, '?FloatGetHeight@@YAMPAVCWaterObject@@MM@Z')]),
]
CASES += [
    D('EnvSim!VisualDamage::OnHit', 'envsim', 0x10012a20, '?OnHit@VisualDamage@@QAE_NPAUSRayHit@@M@Z', args='p,f',
      # the hit mesh (this +0x2c, its geometry +0x28): numVertices +0x28 and numFaces +0x2c (the loops 0x10012b60 /
      # 0x10012be0 / 0x10012f42 run to them; a triangle, a quad, a box, small meshes); the damaged object's geometry
      # (+0xa0, +0x28): its materials (1.4b copies count x 4 bytes and appends one, 0x10012f76-0x10012fb5) and its
      # numVertices +0x28, numFaces +0x2c, its texture vertices +0x30 (1.4b copies each array to a grown one,
      # 0x100130cb-0x100133a4)
      bounds=[(('ecx', 0x2c, 0x28, 0), lambda k, rng, put: {0x28: P(_mesh_shape(k)[0]), 0x2c: P(_mesh_shape(k)[1])}),
              (('ecx', 0xa0, 0x28, 0), lambda k, rng, put: {0x28: P(_mesh_shape(k + 8)[0]), 0x2c: P(_mesh_shape(k + 8)[1]),
                                                          0x30: P(_mesh_shape(k + 8)[0]),
                                                          0x34: _MATERIALS(k, rng, put)})]),
]
CASES += [
    # (InitStarBrightness runs for real: our ctor's call; 1.4b inlines it)
    D('EnvSim!SEnvMgr::SEnvMgr', 'envsim', 0x100084a0, '??0SEnvMgr@@QAE@PAUsCamera@@PAUsRuntimeInstance@@@Z', n=4,
      follow=[(0x10006de0, '?InitStarBrightness@@YAXXZ')]),
]
GES = '?GetEventSetup@CEventCamera@@QAE_NPAHPAUsObject@@1PAPAU2@2PAUTransform3D@@3@Z'
CASES += [
    # (the static identity Transform3D, 0x10006144, and its guard, 0x10006178: unnamed in both builds)
    D('EventCamera!CEventCamera::GetEventSetup', 'eventcamera', 0x100018a0, GES, n=10,
      off=lambda: random_cases(10, 1, 'k:%d' % obj(5), '', overlays=lambda c, r: {obj(5): P((1, 5, 10, 2, 0)[c % 5])}),
      names=[('GetEventSetup_identity', 0x10006144, (GES, 2, 'abs')), ('GetEventSetup_guard', 0x10006178, (GES, 0, 'abs'))]),
]


# The EvLaunch* controllers: UI-38 inserts m_CamRef (an sAutoPointer, 0x2c bytes) after m_pEventCamera (+0x48), so
# the members after it lie 0x2c further on in our build (layout, run_fn_dll._relayout).
TORPEDO_LAYOUT = (THIS, 0xb0, [(0, 0, 0x4c), (0x4c, 0x78, 4), (0x50, 0x7c, 0x2c), (0x7c, 0xa8, 8)])


def _autoptr(to):
    """an sAutoPointer (0x2c bytes) whose Get() (Kernel: [[this + 0x28]]) gives `to`: +0x28 points at obj(9) + 4k"""
    return bytes(0x28) + P(to)


def evlaunch_off(blob_of, n=8, args=''):
    """generated inputs, `this` THIS whose (original-layout) object bytes and other overlays blob_of(k, rng) gives
    (a pair); the event camera obj(2) has a fake vtable of CEventCamera's pops"""
    import random

    def off(pair):
        out = []
        for k in range(n):
            rng = random.Random(900 + k)
            r, a = emucheck.make_inputs(1, k, args, '')
            r['ecx'] = THIS
            ov = class_vtable(pair, 'CEventCamera', obj(13))
            ov[obj(2)] = P(obj(13))
            ov[THIS], more = blob_of(k, rng)
            ov.update(more)
            out.append((r, a, ov, {FINDBYID: obj(2)}))      # (the first Action's search finds the event camera)
        return out
    return off


FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _torpedo(k, rng):
    """target +0x2c obj(1) (world.t +0x90), m_pEventCamera +0x48 (obj(2), or 0 in case 0), m_Target +0x50 -> a
    target object obj(3) (or none in case 1) 0..40 units away, m_fCruiseTime +0x7c, m_bTargetSent +0x80"""
    t0 = [rng.uniform(-100, 100) for _ in range(3)]
    t1 = [x + rng.uniform(-25, 25) for x in t0]
    b = bytearray(rng.getrandbits(8) for _ in range(0x84))
    b[0x2c:0x30] = P(obj(1))
    b[0x48:0x4c] = P(obj(2) if k else 0)
    slot = obj(9) + 4 * k
    b[0x50:0x7c] = _autoptr(slot)
    return bytes(b), {slot: P(obj(3) if k != 1 else 0), obj(1) + 0x90: b''.join(F(x) for x in t0),
                      obj(3) + 0x90: b''.join(F(x) for x in t1)}


CASES += [
    D('EventCamera!EvLaunchTorpedo::~EvLaunchTorpedo', 'eventcamera', 0x10002c90, '??1EvLaunchTorpedo@@UAE@XZ',
      off=evlaunch_off(_torpedo), layout=TORPEDO_LAYOUT,
      names=[('??_7EvLaunchTorpedo@@6B@', 0x100047c0, '??_7EvLaunchTorpedo@@6B@')]),
]


def _evl_layout(size):
    """our EvLaunch* layout: the original's members from +0x4c on lie 0x2c further (after our m_CamRef)"""
    return (THIS, size + 0x2c, [(0, 0, 0x4c), (0x4c, 0x78, size - 0x4c)])


def _evl_blob(size, members):
    """an EvLaunch* object (original layout, `size` bytes): random bytes; target +0x2c obj(1) (world.t +0x90 within
    40 units of obj(3)'s), m_pOwner +0x40 obj(4), m_bFlag +0x44 (0 in every 4th case), m_pEventCamera +0x48 obj(2)
    (0 in case 1; its m_nEvent +0x210 14 in odd cases), then members(k, rng, bytearray)"""
    def blob(k, rng):
        b = bytearray(rng.getrandbits(8) for _ in range(size))
        b[0x2c:0x30] = P(obj(1))
        b[0x40:0x48] = P(obj(4)) + bytes([k % 4 != 0]) + bytes(3)
        b[0x48:0x4c] = P(obj(2) if k != 1 else 0)
        t0 = [rng.uniform(-100, 100) for _ in range(3)]
        more = {obj(1) + 0x90: b''.join(F(x) for x in t0),
                obj(3) + 0x90: b''.join(F(x + rng.uniform(-20, 20)) for x in t0),
                obj(2) + 0x210: P(14 if k & 1 else rng.randrange(20))}
        more.update(members(k, rng, b) or {})
        return bytes(b), more
    return blob


def _torpedo_m(k, rng, b):
    slot = obj(9) + 4 * k
    b[0x50:0x7c] = _autoptr(slot)
    b[0x7c:0x84] = F(rng.choice((0.0, 0.5, 3.0))) + P(k >> 2 & 1)
    return {slot: P(obj(3) if k != 2 else 0)}


def _charge_m(k, rng, b):
    b[0x4c:0x54] = P(obj(5) if k != 3 else 0) + P(k >> 2 & 1)
    return {obj(5) + 0x2c: P(obj(3))}


def _plane_m(k, rng, b):
    b[0x4c:0x58] = P(obj(5) if k != 3 else 0) + P(k % 3) + F(rng.choice((0.0, 0.01, 2.0)))
    return {obj(5) + 0x3c: bytes([k >> 1 & 1])}


def _bomb_m(k, rng, b):
    b[0x4c:0x58] = P(obj(5)) + P(obj(6) if k != 3 else 0) + P(k >> 2 & 1)
    return {}


CASES += [
    D('EventCamera!EvLaunchTorpedo::Action', 'eventcamera', 0x10002dc0, '?Action@EvLaunchTorpedo@@UAEXM@Z',
      off=evlaunch_off(_evl_blob(0x84, _torpedo_m), args='f'), layout=_evl_layout(0x84)),
    D('EventCamera!EvLaunchDepthCharge::Action', 'eventcamera', 0x10002f70, '?Action@EvLaunchDepthCharge@@UAEXM@Z',
      off=evlaunch_off(_evl_blob(0x54, _charge_m), args='f'), layout=_evl_layout(0x54)),
    D('EventCamera!EvLaunchPlane::Action', 'eventcamera', 0x100030a0, '?Action@EvLaunchPlane@@UAEXM@Z',
      off=evlaunch_off(_evl_blob(0x58, _plane_m), args='f'), layout=_evl_layout(0x58)),
    # (the static cosMax, 0x100061b4, and its guard, 0x100061b8: unnamed in both builds)
    D('EventCamera!EvLaunchBomb::Action', 'eventcamera', 0x100031e0, '?Action@EvLaunchBomb@@UAEXM@Z',
      off=evlaunch_off(_evl_blob(0x58, _bomb_m), args='f'), layout=_evl_layout(0x58),
      names=[('EvLaunchBomb_cosMax', 0x100061b4, ('?Action@EvLaunchBomb@@UAEXM@Z', 4, 'abs')),
             ('EvLaunchBomb_guard', 0x100061b8, ('?Action@EvLaunchBomb@@UAEXM@Z', 0, 'abs'))]),
]
CASES += [
    # (UI-38 appends m_pReg, m_RegRef at +0x49c: members of ours only, their writes and the sAutoPointer
    # constructor call not compared)
    D('EventCamera!CEventCamera::CEventCamera', 'eventcamera', 0x10002470,
      '??0CEventCamera@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z', n=4, ecx='k:%d' % THIS,
      layout=(THIS, 0x4cc, [(0, 0, 0x49c)]), own_members=[(THIS + 0x49c, THIS + 0x4cc)],
      intrinsics={'imp:kernel.dll!??0sAutoPointer@@QAE@XZ': b'\x8b\xc1\xc3'}),   # (mov eax, ecx: no stub, no call number)
]
CASES += [
    # (exact: FN-DLL-01, until 2026-12-16 our VC7.1 build kept a partial sum of the particle velocity in an x87
    # register where 1.4b rounds it to float - the positions differed by 1-3 ulp, e.g. 0x3f07ae09 / 0x3f07ae0c -
    # and the cases had ftol 1e-6; 1.4b's rounding restored, TEST_DECISIONS.md item 16)
    D('Particles!UpdateBitmapParticle', 'particles', 0x10006cb0,
      '?UpdateBitmapParticle@@YAXPAUBitmapParticleData@@PAUBitmapParticle@@PAVParticleGenerator@@M@Z'),
    D('Particles!UpdateObjectParticle', 'particles', 0x100079a0,
      '?UpdateObjectParticle@@YAXPAUObjectParticleData@@PAUObjectParticle@@PAVParticleGenerator@@M@Z'),
]
CASES += [
    # (exact: FN-DLL-01, until 2026-12-16 the y / z steps of the birds' positions were not rounded to float as in
    # 1.4b and the case had ftol 1e-4; 1.4b's rounding restored, TEST_DECISIONS.md item 16)
    D('SH3Controllers!BirdCtrl::Action', 'sh3controllers', 0x10002960, '?Action@BirdCtrl@@UAEXM@Z', seed=2),
]
CASES += [
    # (1.4b's g_pDialValues, 0x1001f308, falls inside g_ConfigureBumpMapClass in its reports' names)
    D('SH3Controllers!Dial::Setup', 'sh3controllers', 0x10005860, '?Setup@Dial@@QAE_NXZ',
      names=[('?g_pDialValues@@3PAMA', 0x1001f308, '?g_pDialValues@@3PAMA')]),
]
CASES += [
    D('EnvSim!Rain::InitDrops', 'envsim', 0x100057d0, '?InitDrops@Rain@@QAEXXZ', n=3, max_insns=3000000),
    D('Sound!init_layer3', 'sound', 0x1000acd0, '?init_layer3@@YAXXZ', n=2, max_insns=3000000),
]


TREE_INC_MF = ('?_Inc@const_iterator@?$_Tree@V?$_Tmap_traits@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@'
               'MU?$less@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@V?$allocator@U?$pair@$$CBV?$'
               'basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@M@std@@@2@$0A@@std@@@std@@QAEXXZ')


def timers_off():
    """CTimers::Update: m_Timers (+4; its head node +8) a std::map<string, float> (VC7.1 _Tree nodes: left +0, parent
    +4, right +8, the pair +0xc, the float +0x28, isnil +0x2d) of 0..3 timers, a right chain under the head obj(1),
    the times -1, 0, 0.5, 2"""
    out = []
    for k in range(6):
        r, a = emucheck.make_inputs(1, k, 'f:0:1', '')
        r['ecx'] = THIS
        n = k % 4
        h, nodes = obj(1), [obj(2 + i) for i in range(n)]
        ov = {THIS + 8: P(h)}
        ov[h] = P(nodes[0] if n else h) + P(nodes[0] if n else h) + P(nodes[-1] if n else h) + bytes(0x21) + b'\1\1'
        for i, nd in enumerate(nodes):
            ov[nd] = (P(h) + P(nodes[i - 1] if i else h) + P(nodes[i + 1] if i + 1 < n else h) + bytes(0x1c) +
                      F((-1.0, 0.0, 0.5, 2.0)[(i + k) % 4]) + b'\1\0')
        out.append((r, a, ov))
    return out


CASES += [
    D('EffectManagers!CTimers::Update', 'effectmanagers', 0x100021c0, '?Update@CTimers@@UAEXM@Z', off=timers_off,
      follow=[(0x10001b10, TREE_INC_MF)]),
]
CASES += [
    # (case 1 calls a generated vtable entry 8: run_fn_dll's nop low pages)
    D('SH3Controllers!Flag::Action', 'sh3controllers', 0x10007a60, '?Action@Flag@@UAEXM@Z'),
]
CASES += [
    D('CameraBehavior!CShocksCollision::OnHit', 'camerabehavior', 0x10009ce0, '?OnHit@CShocksCollision@@UAE_NPAUSRayHit@@@Z'),
    D('CameraBehavior!CMechShocksPendulum::OnHit', 'camerabehavior', 0x10009ef0,
      '?OnHit@CMechShocksPendulum@@UAE_NPAUSRayHit@@@Z'),
    D('CameraBehavior!CMechShocksPendulum::OnImpact', 'camerabehavior', 0x1000a030,
      '?OnImpact@CMechShocksPendulum@@UAE_NPAUSTerrainHit@@@Z'),
]


def radarscale_off(pair):
    """CRadarView::DrawScale: m_nRangeSteps +0x50 (0..5), m_pSteps +0x1c4 (marks 0..1), m_pFont +0x1d4 (none, or a
    fake IRadarFont: Print slot 2 pops 4 * 14, GetHeight slot 4 pops 4); min / step small"""
    vt = obj(7)
    pair.opts['pops'].update({vt + 0x800 + 16 * 2: 56, vt + 0x800 + 16 * 4: 4})
    out = []
    for k in range(8):
        r, a = emucheck.make_inputs(1, k, 'p,f:0:500,f:0:500,f:-80:80,f:10:200,i:0:1000,i:1:500,x', '')
        r['ecx'] = THIS
        ov = dict(fake_vtable(vt, 6))
        ov[THIS + 0x50] = P(k % 6)
        ov[THIS + 0x1c4] = P(obj(3))
        ov[THIS + 0x1d4] = P(obj(2) if k & 1 else 0)
        ov[obj(2)] = P(vt)
        ov[obj(3)] = b''.join(F(i / 6.0) for i in range(6))
        out.append((r, a, ov, {vslot(vt, 4): 12}))
    return out


CASES += [
    D('SH3Controllers!CRadarView::DrawScale', 'sh3controllers', 0x1000c590,
      '?DrawScale@CRadarView@@UAEXPAUsCamera@@MMMMHHI@Z', off=radarscale_off),
]


# What an sController's virtuals pop (Kernel.h: sVirtual [0] ~ [1] GetClassID [2] IsKindOf [3] Message, [4]
# SweepSubObjects, sRuntimeInstance [5] Clone [6] GetRuntimeClass [7] Load [8] GetData, sRefTarget [9] Action [10]
# DeleteMe, sController [11] Reset [12] Stop [13] Assign)
CONTROLLER_POPS = [4, 0, 4, 12, 8, 0, 0, 8, 8, 4, 0, 0, 0, 12]
FINDSOUND = '?FindSound@@YAPAVSoundSourceCtl@@PAUsObject@@PAD@Z'
CREATE = 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'


def fake_controller(pair, at, vt):
    """an sController at `at` (a fake vtable vt of CONTROLLER_POPS): the overlay"""
    pair.opts['pops'].update({vt + 0x800 + 16 * i: n for i, n in enumerate(CONTROLLER_POPS)})
    ov = dict(fake_vtable(vt, len(CONTROLLER_POPS)))
    ov[at] = P(vt)
    return ov


def created_controller_off(args='', n=8, ecx=None):
    """generated inputs; sRuntimeClass::Create gives a controller obj(2) with CONTROLLER_POPS (none in case 0)"""
    def off(pair):
        out = []
        for k in range(n):
            r, a = emucheck.make_inputs(1, k, args, '')
            if ecx:
                r['ecx'] = ecx
            out.append((r, a, fake_controller(pair, obj(2), obj(7)), {CREATE: obj(2) if k else 0}))
        return out
    return off


CASES += [
    # (FindSound's parameter type is named differently in the original's reports)
    D('SH3Sound!SdShipCtl::Init', 'sh3sound', 0x10005890, '?Init@SdShipCtl@@QAEXXZ', off=created_controller_off(),
      names=[(FINDSOUND, 0x10008e60, FINDSOUND)]),
]


def shipctl_off(pair):
    """SdShipCtl::Action: target +0x2c obj(1) (world.t[1] about -1..1: sinking or not), m_pOwner +0x40 obj(4)
    (its loader generated: World() takes no argument), m_bFlag +0x44 1 (0 in case 0: Init), m_fStdByMaxRpm..
    m_bLowDetail +0x48..+0x54, m_pSound[5] +0x58 fake controllers obj(2) (some 0), m_pEngine +0x6c generated (or 0),
    no SonarTargets (+0x70 / +0x74 0: their deletes are not emulated), m_bSinking +0x88"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1300 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = fake_controller(pair, obj(2), obj(7))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x40] = P(obj(4)) + bytes([k != 0]) + bytes(3)
        ov[THIS + 0x48] = F(0.5) + F(rng.choice((0.0, 50.0))) + F(30.0) + bytes([k >> 1 & 1]) + bytes(3)
        ov[THIS + 0x58] = b''.join(P(obj(2) if rng.random() < 0.8 else 0) for _ in range(5)) + \
            P(obj(5) if k & 1 else 0) + P(0) + P(0)
        ov[THIS + 0x88] = bytes([k >> 2 & 1])
        ov[obj(1) + 0x94] = F(rng.uniform(-1, 1))
        out.append((r, a, ov, {CREATE: obj(2)}))
    return out


CASES += [
    D('SH3Sound!SdShipCtl::Action', 'sh3sound', 0x10005c90, '?Action@SdShipCtl@@UAEXM@Z', off=shipctl_off,
      follow=[(0x100011c0, '?Map@@YAMMMMMMMM@Z')], names=[(FINDSOUND, 0x10008e60, FINDSOUND)]),
]


def subctl_off(pair):
    """SdSubCtl::Action: target obj(1) (depth: world.t[1] -3..1), m_bFlag +0x44 (0 in case 0: Init), m_pSound[10]
    +0x4c and the interior sounds +0x7c..+0x88 fake controllers obj(2) (some 0), m_pInterior +0x78 obj(8)
    (SdPlaylist: our own code, stubbed) or 0, m_pEngine +0x8c generated or 0, m_pHydro +0x90 0, m_pInside +0x94
    obj(9) or 0, m_pSky +0x98 generated, the rpm maxima, m_nEngine +0xc4 0 / 1, the timers"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1400 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:2', '')
        r['ecx'] = THIS
        ov = fake_controller(pair, obj(2), obj(7))
        snd = lambda: P(obj(2) if rng.random() < 0.85 else 0)
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x44] = bytes([k != 0]) + bytes(3) + P(10) + b''.join(snd() for _ in range(10)) + P(5) + \
            P(obj(8) if k & 2 else 0) + b''.join(snd() for _ in range(4)) + P(obj(5) if k & 1 else 0) + P(0) + \
            P(obj(9) if k & 4 else 0) + P(obj(6)) + F(240.0) + F(150.0) + F(1.0) + F(100.0) + bytes([k & 1]) + \
            bytes(3) + F(rng.choice((1000.0, 3.0, 0.1))) + P(rng.randrange(-1, 4)) + F(rng.uniform(0, 25)) + \
            F(rng.choice((-1.0, 0.5, 5.0))) + bytes([rng.randrange(2)]) + bytes(3) + P(k >> 1 & 1) + P(rng.randrange(3))
        ov[obj(1) + 0x94] = F(rng.uniform(-3, 1))
        ov[obj(8) + 4] = P(rng.randrange(1, 6))
        out.append((r, a, ov, {CREATE: obj(2)}))
    return out


CASES += [
    D('SH3Sound!SdSubCtl::Action', 'sh3sound', 0x10007460, '?Action@SdSubCtl@@UAEXM@Z', off=subctl_off,
      follow=[(0x100011c0, '?Map@@YAMMMMMMMM@Z')], names=[(FINDSOUND, 0x10008e60, FINDSOUND)]),
]


GETRTCLASS = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'


# SoundMgr (Sound/SoundMgr.h): the sRuntimeClass slots (Kernel.h: [4] SweepSubObjects [5] CreateInstance [6] GetInfo
# [7] Load [8] GetData), then [9] Action [10] Init [11] Clean [12] SetVolume
# [13] GetVolume [14] GetCatVolume [15] SetFade [16] SetMute [17] GetMute [18] LoadSoundData [19] GetStats
# [20] GetFileCache
SOUNDMGR_POPS = [4, 0, 4, 12, 8, 12, 0, 12, 12] + [4, 0, 0, 8, 4, 4, 8, 8, 4, 4, 4, 0]


def shsound_off(pair):
    """SHSound::Action: m_pOwner +0x40 a fake controller obj(4) whose IsKindOf (slot 2) is true (false in case 0),
    m_bFlag +0x44 (0 in case 1: the manager and receivers created), m_pMenu.. m_pMusic +0x48..+0x58 fake
    controllers obj(2) (some 0; m_pMgr +0x4c a fake SoundMgr obj(11)), the fade / blur timers +0x1c4 / +0x1c8, m_pBlur +0x1cc, m_nFrame +0x1d0"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1500 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:1', '')
        if k == 2:
            a[0] = 0
        r['ecx'] = THIS
        ov = fake_controller(pair, obj(2), obj(7))
        ov.update(fake_controller(pair, obj(4), obj(10)))
        ctl = lambda: P(obj(2) if rng.random() < 0.8 else 0)
        mgr = SOUNDMGR_POPS
        pair.opts['pops'].update({obj(12) + 0x800 + 16 * i: n for i, n in enumerate(mgr)})
        ov.update(fake_vtable(obj(12), len(mgr)))
        ov[obj(11)] = P(obj(12))
        ov[THIS + 0x40] = P(obj(4)) + bytes([k != 1]) + bytes(3) + ctl() + P(obj(11) if k != 3 else 0) + \
            b''.join(ctl() for _ in range(3))
        ov[THIS + 0x1c4] = F(rng.choice((0.0, 0.5, 3.0))) + F(rng.choice((0.0, 1.0, 3.0, 5.2))) + ctl() + P(rng.randrange(3))
        out.append((r, a, ov, {vslot(obj(10), 2): int(k != 0), CREATE: obj(2), GETRTCLASS: obj(11)}))
    return out


CASES += [
    # (1.4b calls CreateSoundSource, ours inlines it: run it)
    D('SH3Sound!SHSound::Action', 'sh3sound', 0x10008170, '?Action@SHSound@@UAEXM@Z', off=shsound_off,
      follow=[(0x10007bb0, '?CreateSoundSource@@YAPAVSoundSourceCtl@@PAPAUsRuntimeInstance@@PAXIPAD2H_N3@Z')]),
]


# IBezierWaypoint (BezierWaypoint.h; BezierWP's second base, at +0x40): GetSpeed, SetSpeed, IsLinInterpSpeed,
# SetLinInterpSpeed, GetNext, GetLink, GetBezier, UpdateBezier, GetWaitTime, SetTangent, GetTangent, SetLink,
# ClearLink, GetEventCount, GetEventCoef, GetEventName, GetName, Draw
IBEZIERWP_POPS = [0, 4, 0, 4, 0, 0, 0, 4, 0, 4, 0, 8, 0, 0, 4, 4, 0, 4]


def drawpath_off(pair):
    """BezierWP::DrawPath: target +0x2c obj(1) (or 0 in case 0), the IBezierWaypoint vtable +0x40, m_bDrawn +0x69 vs on, m_pBezier +0x6c a fake
    sBezier obj(3) (Init pops 16, GetPoint / GetTangent / Draw 8, GetLength 4), m_pNext +0x70 obj(2) or 0 (its own
    target / m_bDrawn end the walk)"""
    vt, vw = obj(7), obj(10)
    pair.opts['pops'].update({vt + 0x800 + 16 * i: n for i, n in enumerate((16, 8, 8, 8, 4))})
    pair.opts['pops'].update({vw + 0x800 + 16 * i: n for i, n in enumerate(IBEZIERWP_POPS)})
    out = []
    for k in range(8):
        r, a = emucheck.make_inputs(1, k, 'p,i:0:1', '')
        r['ecx'] = THIS
        a[1] = k >> 1 & 1
        ov = dict(fake_vtable(vt, 5))
        ov.update(fake_vtable(vw, len(IBEZIERWP_POPS)))
        ov[THIS + 0x40] = ov[obj(2) + 0x40] = P(vw)
        ov[THIS + 0x2c] = P(obj(1) if k else 0)
        ov[THIS + 0x69] = bytes([k & 1 if k < 6 else 1 - (k >> 1 & 1)])
        ov[THIS + 0x6c] = P(obj(3)) + P(obj(2) if k != 7 else 0)
        ov[obj(3)] = P(vt)
        ov[obj(2) + 0x2c] = P(obj(1) if k & 4 else 0)     # (the recursion is a loop in 1.4b and ours: m_pNext's
        ov[obj(2) + 0x69] = bytes([a[1]])                   # target 0, or its m_bDrawn == on, ends it)
        out.append((r, a, ov, {}))
    return out


CASES += [
    D('BezierWaypoint!BezierWP::DrawPath', 'bezierwaypoint', 0x100014f0, '?DrawPath@BezierWP@@QAEXPAUsCamera@@E@Z',
      off=drawpath_off),
]

# a local sVirtual-derived finder: 1.4b calls the import constructor / destructor of its base, ours inlines them
SVIRTUAL_INLINE = {'imp:kernel.dll!??0sVirtual@@QAE@XZ': b'\x8b\xc1\xc3', 'imp:kernel.dll!??1sVirtual@@UAE@XZ': b'\xc3'}

CASES += [
    # (1.4b calls FindInterface 0x100071f0, ours inlines it: run it)
    D('CameraBehavior!CFreeMove::Action', 'camerabehavior', 0x100072b0, '?Action@CFreeMove@@UAEXM@Z',
      follow_orig=[0x100071f0], intrinsics=SVIRTUAL_INLINE),
]


def fastgenspeed_off(pair):
    """FastGenSpeedControl::Action: target +0x2c obj(1) (0 in case 7) whose renderControllers +0xa0 chain two fake
    controllers obj(2) -> obj(3) (next +4; their IsKindOf: fast generator or not, m_bStopped +0x8d), m_bInit +0x40 (0
    in cases 0 / 1: the generators' parameters saved), m_fMin / m_fMax +0x44 / +0x48, m_nSaved +0x4c 1..2, m_pSaved
    +0x50 obj(4); VectorInverseRotate (the forward speed) modelled as a copy"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1600 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        if k == 6:
            a[0] = 0
        r['ecx'] = THIS
        ov = fake_controller(pair, obj(2), obj(7))
        ov.update(fake_controller(pair, obj(3), obj(10)))
        ov[THIS + 0x2c] = P(obj(1) if k != 7 else 0)
        ov[THIS + 0x40] = bytes([k > 1]) + bytes(3) + F(rng.choice((0.0, 2.0, 5.0))) + F(rng.choice((-1.0, 8.0, 20.0))) + \
            P(rng.randrange(1, 3)) + P(obj(4))
        ov[THIS + 0x84] = F(rng.uniform(0, 30))
        ov[obj(1) + 0xa0] = P(obj(2))
        ov[obj(2) + 4] = P(obj(3))
        ov[obj(3) + 4] = P(0)
        ov[obj(2) + 0x8d] = bytes([rng.random() < 0.3])
        ov[obj(3) + 0x8d] = bytes([rng.random() < 0.3])
        ov[obj(2) + 0xc0] = F(rng.uniform(-5, 30)) + F(rng.uniform(-5, 30)) + F(rng.uniform(-5, 30))
        ov[obj(3) + 0xc0] = F(rng.uniform(-5, 30)) + F(rng.uniform(-5, 30)) + F(rng.uniform(-5, 30))
        out.append((r, a, ov, {vslot(obj(7), 2): int(rng.random() < 0.8), vslot(obj(10), 2): int(rng.random() < 0.7)}))
    return out


CASES += [
    D('EnvSim!FastGenSpeedControl::Action', 'envsim', 0x10004670, '?Action@FastGenSpeedControl@@UAEXM@Z',
      off=fastgenspeed_off, intrinsics={'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z':
                                        VECTOR_MODELS['imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z']}),
]


def code_vtable(pair, vt, codes):
    """a vtable at vt whose slot i runs the x86 bytes codes[i] (at vt + 0x800 + 0x40 i, run for real on both sides:
    a fake that writes its out-parameters or returns a float); the overlay"""
    ov = {vt: b''.join(P(vt + 0x800 + 0x40 * i) for i in range(len(codes)))}
    for i, c in enumerate(codes):
        ov[vt + 0x800 + 0x40 * i] = c
    pair.follow_code([(vt + 0x800, vt + 0x800 + 0x40 * len(codes))])
    return ov


RET = lambda n=0: bytes([0xc2, n, 0]) if n else b'\xc3'     # noqa: E731
# fake IBezierWP methods over the object's fields: [vt, speed, next, bezier, wait time, event count, coefs...]
BEZIERWP_CODE = [bytes.fromhex('d94104c3'), RET(4), bytes.fromhex('33c0c3'), RET(4), bytes.fromhex('8b4108c3'),
                 bytes.fromhex('33c0c3'), bytes.fromhex('8b410cc3'), bytes.fromhex('8b410cc20400'),
                 bytes.fromhex('d94110c3'), RET(4), bytes.fromhex('33c0c3'), RET(8), RET(),
                 bytes.fromhex('8b4114c3'), bytes.fromhex('8b442404d9448118c20400'), bytes.fromhex('8bc1c20400')]
# fake sBezier: Init; GetPoint(p, t) = (t, t, 1); GetTangent(p, t) = the object's three floats at +4
SBEZIER_CODE = [RET(16), bytes.fromhex('8b4424048b54240889108950 04c7400800 00803fc20800'.replace(' ', '')),
                bytes.fromhex('8b4424048b5104 89108b5108 8950048b510c 895008c20800'.replace(' ', ''))]


def followpath_move_off(pair):
    """CFollowPath::ActionMove(dt, bz, next, pos): m_pWP +0x94, m_fT +0x98, m_fWait +0x9c, m_bFrozen +0xa0; the
    waypoints obj(2) -> obj(3) -> obj(5) -> 0 and the curves obj(4) / obj(6) are code fakes (BEZIERWP_CODE,
    SBEZIER_CODE: their results land in the caller's locals)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1700 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:3,p,p,p', '')
        r['ecx'] = THIS
        a[1:4] = [obj(4), obj(3), obj(8)]
        ov = code_vtable(pair, obj(7), BEZIERWP_CODE)
        ov.update(code_vtable(pair, obj(10), SBEZIER_CODE))
        for wp, nxt, bz in ((obj(2), obj(3), obj(4)), (obj(3), obj(5), obj(6)), (obj(5), 0, obj(4))):
            ov[wp] = P(obj(7)) + F(rng.choice((0.0, 1.0, 5.0, 20.0))) + P(nxt if rng.random() < 0.9 else 0) + P(bz) + \
                F(rng.choice((0.0, 2.0))) + P(rng.randrange(3)) + F(rng.random()) + F(rng.random())
        for bz in (obj(4), obj(6)):
            ov[bz] = P(obj(10)) + b''.join(F(rng.choice((0.0, 0.5, 3.0))) for _ in range(3))
        ov[THIS + 0x94] = P(obj(2)) + F(rng.uniform(0, 1)) + F(rng.choice((0.0, 0.0, 1.0))) + bytes([k == 1])
        out.append((r, a, ov))
    return out


CASES += [
    D('CameraBehavior!CFollowPath::ActionMove', 'camerabehavior', 0x10005be0,
      '?ActionMove@CFollowPath@@QAEXMPAUsBezier@@PAVIBezierWP@@AAY02M@Z', off=followpath_move_off),
]


# What an sObject's virtuals pop (Kernel.h: the sRefTarget slots, then [11] AddChild [12] RemoveChild
# [13] ComputeCurrentSector [14] Render [15] AfterRender [16] HierarchySweep)
SOBJECT_POPS = CONTROLLER_POPS[:11] + [4, 12, 4, 12, 12, 12]


def fake_sobject(pair, at, vt):
    """an sObject at `at` (a fake vtable vt of SOBJECT_POPS): the overlay"""
    pair.opts['pops'].update({vt + 0x800 + 16 * i: n for i, n in enumerate(SOBJECT_POPS)})
    ov = dict(fake_vtable(vt, len(SOBJECT_POPS)))
    ov[at] = P(vt)
    return ov


# a scalar deleting destructor that unlinks an sAutoList node (*pprev = next, next->pprev = pprev): ret 4
UNLINK_DTOR = bytes.fromhex('8b41088b5104891085d27403894208c20400')
FINDBYID_K = '?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'     # (Kernel's own; FINDBYID is the import)


def createclones_off(pair):
    """cEngAnswer::CreateClones(top): clones +0x201c a chain of two sCloneRequests obj(2) -> obj(3) (code destructors
    that unlink them; ID +0xc, flags +0x40), objectList +0x2244 -> a global list obj(9) -> obj(10) whose IDs match
    a request's or not, top one of them (FindByID, Sweep and sStdIDFinder::Message run for real; the objects' stub
    sObject vtable obj(12): Clone gives obj(13))"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1800 + k)
        r, a = emucheck.make_inputs(1, k, 'p', '')
        r['ecx'] = THIS
        ov = code_vtable(pair, obj(7), [UNLINK_DTOR])
        ov.update(fake_sobject(pair, obj(9), obj(12)))     # (obj(9) itself is set below)
        ids = [(rng.randrange(1, 4), rng.randrange(1, 4)) for _ in range(4)]
        ov[THIS + 0x201c] = P(obj(2) if k else 0)
        ov[obj(2)] = P(obj(7)) + P(obj(3)) + P(THIS + 0x201c) + P(ids[0][0]) + P(ids[0][1])
        ov[obj(3)] = P(obj(7)) + P(0) + P(obj(2) + 4) + P(ids[1][0]) + P(ids[1][1])
        for c in (obj(2), obj(3)):      # d.parent / d.source: one of the list's IDs or not
            ov[c + 0x18] = b''.join(P(x) for x in rng.choice(ids[2:] + [(7, 7)])) + \
                b''.join(P(x) for x in rng.choice(ids[2:] + ids[2:] + [(7, 7)]))
            ov[c + 0x40] = P(rng.randrange(2))
        ov[THIS + 0x2244] = P(obj(8))
        ov[obj(8)] = P(obj(9) if k != 1 else 0)
        ov[obj(9)] = P(obj(12)) + P(obj(10)) + P(obj(8)) + P(ids[2][0]) + P(ids[2][1])
        ov[obj(10)] = P(obj(12)) + P(0) + P(obj(9) + 4) + P(ids[3][0]) + P(ids[3][1])
        a[0] = obj(9) if k & 2 else obj(10)
        ov[obj(13)] = P(obj(12)) + P(0) + P(0)      # the clone (Clone: slot 5; its parent +0x2c the list's first or 0)
        ov[obj(13) + 0x2c] = P(rng.choice((0, obj(9))))
        ov[THIS + 0x2240] = P(rng.choice((0, obj(10))))     # root (the parent when none is found)
        out.append((r, a, ov, {vslot(obj(12), 5): obj(13)}))
    return out


CASES += [
    D('Kernel!cEngAnswer::CreateClones', 'kernel', 0x100093d0, '?CreateClones@cEngAnswer@@QAEXPAUsObject@@@Z',
      off=createclones_off, follow=[(0x100187b0, '?Message@sStdIDFinder@@UAEHHII@Z'), (0x10018850, FINDBYID_K),
                                    (0x10018330, '?Sweep@sAutoList@@QAEPAU1@PAUsVirtual@@I@Z'),
                                    (0x1000a320, '?Rotate@Transform3D@@QAEXIMH@Z'),     # (ours inlines Rotate,
                                    (0x1000a2a0, '?Init@Transform3D@@QAEX_N0@Z')]),     # 1.4b's Rotate Init)
]


def sphere_mesh_off(pair):
    """IntersectSphereMesh(geom, s, pt, n, dist): a small mesh obj(1) (numVertices +0x28 6, or 2000: the too-many
    trace; numFaces +0x2c 4; vertices +0x38 obj(2), faceIndices +0x40 obj(3), faces (planes) +0x44 obj(4)), the sphere
    obj(5) (x, y, z, radius), out pt / n obj(6) / obj(8), dist obj(9) (large or small)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(1900 + k)
        r = dict(ZERO_REGS)
        a = [obj(1), obj(5), obj(6), obj(8), obj(9)] + [0] * 7
        ov = {obj(1) + 0x28: P(2000 if k == 0 else 6) + P(4), obj(1) + 0x38: P(obj(2)),
              obj(1) + 0x40: P(obj(3)) + P(obj(4)),
              obj(2): b''.join(F(rng.uniform(-2, 2)) for _ in range(18)),
              obj(3): b''.join(P(rng.randrange(6)) for _ in range(12)),
              obj(4): b''.join(F(rng.uniform(-1, 1)) for _ in range(16)),
              obj(5): b''.join(F(rng.uniform(-1, 1)) for _ in range(3)) + F(rng.uniform(0.2, 3)),
              obj(9): F(rng.choice((1e30, 0.5)))}
        out.append((r, a, ov))
    return out


TRACE = '?Trace@@YAXPBDZZ'
ISM = '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z'

CASES += [
    # (Trace: ours folds the empty Trace with IInit::OnRelease and WriteLog by ICF; s_z / s_y / s_x: Geometry.cpp's
    # unnamed static arrays; ours: by IntersectSphereMesh's operands, not by address: the build's layout moves them;
    # its operands 0 / 8: the stability switch statics our side reads, zero: off)
    D('Utils!utl::IntersectSphereMesh', 'utils', 0x100051a0,
      '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', off=sphere_mesh_off,
      names=[(TRACE, 0x10006c40, TRACE), ('s_z', 0x1000dd50, ('+', (ISM, 4, 'abs'), -4)),
             ('s_y', 0x1000ed50, ('+', (ISM, 3, 'abs'), -4)), ('s_x', 0x1000fd50, ('+', (ISM, 2, 'abs'), -4))],
      own_reads=[((ISM, 0, 'abs'), 4), ((ISM, 8, 'abs'), 4)],
      follow=[(0x10003ee0, '?FaceOutside@@YA_NPAUsGeometry@@PAMHM@Z'),
              (0x10004290, '?GetDistance@utl@@YAMAAY02M00000PAUQuat@@@Z'),
              (0x10004150, '?GetDistance@utl@@YAMAAY02M000PAY02M@Z'), (0x10003ff0, '?VectorMAdd@@YAXPAM00M@Z')],
      intrinsics=VECTOR_MODELS),
]



def fastgen_action_off(pair):
    """FastParticleGenerator::Action: target +0x2c obj(1) (visible +0xaf; 0 in case 0), m_pOwner +0xa4 a fake sObject
    obj(4) whose Message (hidden / ship wake asks) gives 0 (1 in case 1), m_RunMode +0x40 0..2, m_LifeTime +0x60,
    m_fAge +0x80, m_nBitmapParticles +0x9c 0..2 (obj(5)), m_bInit +0xf0 (0 in cases 2 / 3: the static materials
    and the geometry built: obj(1)'s geometry 0, the allocations stubbed), m_bShipWake +0xf9"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2000 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = fake_sobject(pair, obj(4), obj(10))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x40] = P(rng.randrange(3))
        ov[THIS + 0x60] = F(rng.choice((0.0, 5.0)))
        ov[THIS + 0x80] = F(rng.choice((0.2, 0.999, 1.5)))
        ov[THIS + 0x98] = P(obj(5)) + P(rng.randrange(3))
        ov[THIS + 0xa4] = P(obj(4))
        ov[THIS + 0xf0] = bytes([k not in (2, 3)])
        ov[THIS + 0xf9] = bytes([rng.randrange(2)])
        ov[obj(1) + 0x28] = P(0)
        ov[obj(1) + 0xaf] = bytes([k != 0, 0, rng.choice((0, 4))])
        out.append((r, a, ov, {vslot(obj(10), 3): int(k == 1)}))
    return out


FPGEOM_VT = '??_7FastParticleGeometry@@6B@'
FA, GA = '?Action@FastParticleGenerator@@UAEXM@Z', '?Action@ParticleGenerator@@UAEXM@Z'     # (ours: by the functions' operands, see run_fn_dll.ours)
GB = '?BeforeRender@ParticleGenerator@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z'

CASES += [
    # (Action's static local materials, their guard and their atexit destructors, InvDt: unnamed on both
    # sides; the geometry's vtable: unnamed in 1.4b)
    D('Particles!FastParticleGenerator::Action', 'particles', 0x10003eb0, '?Action@FastParticleGenerator@@UAEXM@Z',
      off=fastgen_action_off,
      names=[('s_Mat', 0x1000e180, (FA, 2, 'abs')), ('s_MatOpaque', 0x1000e0d8, (FA, 7, 'abs')),
             ('s_MatGuard', 0x1000e228, (FA, 0, 'abs')), ('s_MatDtor', 0x10009ee0, (FA, 0, 'code')),
             ('s_MatOpaqueDtor', 0x10009ed0, (FA, 1, 'code')), ('InvDt', 0x1000e078, (FA, 11, 'abs')),
             (FPGEOM_VT, 0x1000b9e0, FPGEOM_VT)],
      # the target's children (sObject +0x30 first child, +0x34 next sibling): a null-terminated list (1.4b's walk
      # 0x10004480-0x1000448f ends at a null next), none to 4
      bounds=[(('ecx', 0x2c, 0x30), chain(0x34, (0, 1, 2, 4, 1, 3, 0, 2)))]),
]


def gen_action_off(pair):
    """ParticleGenerator::Action: target +0x2c obj(1) (visible +0xaf; 0 in case 0), m_pOwner +0xc0 a fake sObject
    obj(4) whose Message (hidden) gives 0 (1 in case 1), m_RunMode +0x40, m_LifeTime +0x60, m_fAge +0x80, m_bDead
    +0x8c, the bitmap / object particles +0x98..+0xa4 (obj(5) / obj(6), 0..2 each), m_bInit +0x10c (0 in cases
    2 / 3: the pools and geometry set up; obj(1)'s geometry 0)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2100 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = fake_sobject(pair, obj(4), obj(10))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x40] = P(rng.randrange(3))
        ov[THIS + 0x60] = F(rng.choice((0.0, 5.0)))
        ov[THIS + 0x80] = F(rng.choice((0.2, 0.999, 1.5)))
        ov[THIS + 0x8c] = bytes([rng.randrange(2)])
        ov[THIS + 0x98] = P(obj(5)) + P(rng.randrange(3)) + P(obj(6)) + P(rng.randrange(3))
        ov[THIS + 0xc0] = P(obj(4))
        ov[THIS + 0x10c] = bytes([k not in (2, 3)])
        ov[obj(1) + 0x28] = P(0)
        ov[obj(1) + 0xaf] = bytes([k != 0, 0, rng.choice((0, 4))])
        out.append((r, a, ov, {vslot(obj(10), 3): int(k == 1)}))
    return out


CASES += [
    # (Action's static local materials, their guard and atexit destructors, s_fInvDt: unnamed on both sides)
    D('Particles!ParticleGenerator::Action', 'particles', 0x10008960, '?Action@ParticleGenerator@@UAEXM@Z',
      off=gen_action_off,
      names=[('TransparentMaterial', 0x1000e2f8, (GA, 2, 'abs')), ('OpaqueMaterial', 0x1000e250, (GA, 7, 'abs')),
             ('s_MaterialGuard', 0x1000e3a0, (GA, 0, 'abs')), ('TransparentMaterialDtor', 0x10009f10, (GA, 0, 'code')),
             ('OpaqueMaterialDtor', 0x10009f00, (GA, 1, 'code')), ('s_fInvDt', 0x1000e22c, (GA, 11, 'abs'))],
      # the target's children (sObject +0x30 first child, +0x34 next sibling): a null-terminated list (1.4b's walk
      # 0x10008ef0-0x10008eff ends at a null next), none to 4
      bounds=[(('ecx', 0x2c, 0x30), chain(0x34, (0, 1, 2, 4, 1, 3, 0, 2)))]),
]


# What an sGeometry's virtuals pop (Kernel.h: the sRefTarget slots, then [11] CreateDrawList [12] UpdateDrawList)
SGEOMETRY_POPS = CONTROLLER_POPS[:11] + [16, 12]


def fastgen_before_off(pair):
    """FastParticleGenerator::BeforeRender(cam, tr, draw): m_pOwner +0xa4 a fake sObject obj(4) (Message: hidden in
    case 1), draw 0 in case 0, the camera obj(2) (nLights +0x15c 0..2 of fake lights obj(3) whose GetClassID gives
    0xd), target obj(1) with a fake geometry obj(5) (materials +0x5c), m_nBitmapParticles +0x9c 0..2 (obj(9))"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2200 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(2), obj(11), int(k != 0)] + [0] * 9
        ov = fake_sobject(pair, obj(4), obj(10))
        ov.update(fake_sobject(pair, obj(3), obj(12)))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x98] = P(obj(9)) + P(rng.randrange(3))
        ov[THIS + 0xa4] = P(obj(4))
        ov[obj(2) + 0x10c] = P(obj(3)) + P(obj(3))
        ov[obj(2) + 0x15c] = P(rng.randrange(3))
        ov[obj(1) + 0x28] = P(obj(5))
        ov[obj(5) + 0x5c] = P(obj(6))
        pair.opts['pops'].update({obj(13) + 0x800 + 16 * i: n for i, n in enumerate(SGEOMETRY_POPS)})
        ov.update(fake_vtable(obj(13), len(SGEOMETRY_POPS)))
        ov[obj(5)] = P(obj(13))
        out.append((r, a, ov, {vslot(obj(10), 3): int(k == 1), vslot(obj(12), 1): 0xd}))
    return out


PPROGRAM = '?ParticlesProgram@@3UsVertexProgram@@A'

CASES += [
    D('Particles!FastParticleGenerator::BeforeRender', 'particles', 0x10002120,
      '?BeforeRender@FastParticleGenerator@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', off=fastgen_before_off,
      names=[(PPROGRAM, 0x1000e07c, PPROGRAM)]),     # (unnamed in 1.4b)
]


def gen_before_off(pair):
    """ParticleGenerator::BeforeRender(cam, tr, render): render 0 in case 0, m_bDead +0x8c (0 in case 1), the camera
    obj(2) (nLights +0x15c 0..2 of fake lights obj(3): GetClassID 0xd; zNear +0xe0), target obj(1) (its geometry
    generated), m_nBitmapParticles +0x9c 0..2 descriptions obj(9) (0x264 each: m_pParticles +0x18 obj(14) or 0,
    m_nFirst +0x20 0 / 0x100 / -1, m_Alignement +0x144 0..2, m_Blending +0); particles obj(14) +0 and +0x100,
    next -1 or the other"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2300 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(2), obj(11), int(k != 0)] + [0] * 9
        ov = fake_sobject(pair, obj(3), obj(12))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x8c] = bytes([k != 1])
        nb = rng.randrange(3)
        ov[THIS + 0x98] = P(obj(9)) + P(nb)
        for i in range(2):
            b = obj(9) + 0x264 * i
            ov[b] = P(rng.randrange(3))
            ov[b + 0x18] = P(obj(14) if rng.random() < 0.8 else 0) + P(0) + P(rng.choice((0, 0x100, -1)))
            ov[b + 0x144] = P(rng.randrange(3))
            ov[b + 0x178] = F(rng.uniform(0, 1)) + F(rng.uniform(0, 1))
            ov[b + 0x1b0] = bytes([1, rng.randrange(2), rng.randrange(2), rng.randrange(2)]) + P(rng.choice((0, obj(6))))
        ov[obj(14)] = P(rng.choice((0x100, -1)))
        ov[obj(14) + 0x100] = P(-1)
        ov[obj(2) + 0xe0] = F(rng.choice((-1e6, 0.5)))
        ov[obj(2) + 0x10c] = P(obj(3)) + P(obj(3))
        ov[obj(2) + 0x15c] = P(rng.randrange(3))
        out.append((r, a, ov, {vslot(obj(12), 1): 0xd}))
    return out


CASES += [
    # (the function's statics: unnamed on both sides)
    D('Particles!ParticleGenerator::BeforeRender', 'particles', 0x10008f40,
      '?BeforeRender@ParticleGenerator@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', off=gen_before_off,
      names=[('One', 0x1000e05c, (GB, 5, 'abs')), ('Points', 0x1000e3a8, (GB, 16, 'abs')),
             ('PointList', 0x1000e498, (GB, 2, 'abs')), ('DefaultMaterialGuard', 0x1000e540, (GB, 0, 'abs'))]),
]


def searchlight_after_off(pair):
    """SearchLightEffect::AfterRender(cam, tr, b): `this` THIS (generated) with COL-95's m_pSpotMat +0x188 (ours only)
    0, as with the fix off (it is set by the fix's Action only)"""
    out = []
    for k in range(8):
        r, a = emucheck.make_inputs(1, k, 'p,p,i:0:1', '')
        r['ecx'] = THIS
        out.append((r, a, {THIS + 0x188: P(0)}))
    return out


CASES += [
    D('SH3Controllers!SearchLightEffect::AfterRender', 'sh3controllers', 0x1000e510,
      '?AfterRender@SearchLightEffect@@UAEXPAUsCamera@@PAUTransform3D@@_N@Z', off=searchlight_after_off,
      own_reads=[(THIS + 0x188, THIS + 0x18c)]),
]


def _set_global_ps_model():
    """sMaterial::SetGlobalPixelShader(m, ps) (Kernel 0x10002110; ours inlines it from Kernel.h): PSMode = m,
    pGlobalPixelShader = ps, stored where both sides see the imported data (emucheck's fake import addresses)"""
    ps = emucheck.imp_target('kernel.dll!?PSMode@sMaterial@@2W4PixelShaderMode@@A')
    gp = emucheck.imp_target('kernel.dll!?pGlobalPixelShader@sMaterial@@2PAUsPixelShader@@A')
    return bytes.fromhex('8b442404') + b'\xa3' + P(ps) + bytes.fromhex('8b442408') + b'\xa3' + P(gp) + b'\xc3'


SET_GLOBAL_PS = {'imp:kernel.dll!?SetGlobalPixelShader@sMaterial@@SAXW4PixelShaderMode@@PAUsPixelShader@@@Z':
                 _set_global_ps_model()}

CASES += [
    D('SH3Controllers!BumpMap::BeforeRender', 'sh3controllers', 0x10003e00,
      '?BeforeRender@BumpMap@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', intrinsics=SET_GLOBAL_PS),
]


def unitmark_off(pair):
    """CUnitMark::BeforeRender(cam, tr, b): m_bShow +0x160 (0 in case 0), m_pMaterial +0x15c, target +0x2c obj(1),
    m_pOwner +0x40 the game root obj(4) whose sea m_water (+0x2a8) is a code fake: GetHeight (slot 17, x, z) gives
    the float at +4 (the sea height); m_fXDim / m_fYDim / m_fDepth / m_fWaterY +0x14c..+0x158; the camera obj(2)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2400 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(2), obj(11), 1] + [0] * 9
        water = obj(4) + 0x2a8
        ov = code_vtable(pair, obj(10), [RET()] * 17 + [bytes.fromhex('d94104c20800')])
        ov[water] = P(obj(10)) + F(rng.uniform(-1, 1))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x40] = P(obj(4))
        ov[THIS + 0x14c] = F(rng.uniform(1, 5)) + F(rng.uniform(1, 5)) + F(rng.uniform(-3, 1)) + F(rng.uniform(-2, 1)) + \
            P(obj(6) if k != 2 else 0) + bytes([k != 0])
        ov[obj(1) + 0x6c] = b''.join(F(rng.uniform(-1, 1)) for _ in range(9)) + F(rng.uniform(-10, 10)) + \
            F(rng.uniform(-3, 1)) + F(rng.uniform(-10, 10))
        ov[obj(2) + 0x6c] = b''.join(F(rng.uniform(-1, 1)) for _ in range(9)) + F(rng.uniform(-10, 10)) + \
            F(rng.uniform(-1, 3)) + F(rng.uniform(-10, 10))
        out.append((r, a, ov))
    return out


CASES += [
    D('SH3Controllers!CUnitMark::BeforeRender', 'sh3controllers', 0x10011a90,
      '?BeforeRender@CUnitMark@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', off=unitmark_off,
      own_reads=[(THIS + 0x14c, THIS + 0x154)]),   # (COL-88's selects read XDim / YDim before the early returns)
]


def sensor_off(args):
    """CSensorData: SweepPeriod / SweepArc +0x70 / +0x74, m_bSkipSweep +0x7d, m_fAngle / m_fPrev / m_fStep /
    m_fTotalArc +0x84..+0x90, the bearing sectors +0x9c obj(3) (m_nBearing +0xa0: 0..3 {Min, Max}), m_fTarget +0xac;
    a fake vtable (InBearing's answer random)"""
    def off(pair):
        import random
        vt = obj(7)       # (the virtuals: InBearing slot 20 pops 4, Sweep slot 21 pops 8)
        pair.opts['pops'].update({vt + 0x800 + 16 * 20: 4, vt + 0x800 + 16 * 21: 8})
        out = []
        for k in range(8):
            rng = random.Random(2500 + k)
            r, a = emucheck.make_inputs(1, k, args, '')
            r['ecx'] = THIS
            nb = rng.randrange(4)
            ov = dict(fake_vtable(vt, 22))
            ov.update({THIS: P(vt), THIS + 0x70: F(rng.choice((0.0, 4.0))) + F(rng.uniform(0, 360)),
                  THIS + 0x7c: bytes([rng.randrange(2), k & 1]),
                  THIS + 0x84: b''.join(F(rng.uniform(-10, 370)) for _ in range(4)),
                  THIS + 0x9c: P(obj(3)) + P(nb), THIS + 0xac: F(rng.uniform(0, 360)),
                  obj(3): b''.join(F(x) for i in range(3) for x in sorted((rng.uniform(0, 360), rng.uniform(0, 360))))})
            out.append((r, a, ov, {vslot(vt, 20): rng.randrange(2)}))
        return out
    return off


CASES += [
    D('SH3Controllers!CSensorData::Rotate', 'sh3controllers', 0x1000f660, '?Rotate@CSensorData@@UAEXHM@Z',
      off=sensor_off('i:0:1,f:0:2')),
    D('SH3Controllers!CSensorData::SetAngle', 'sh3controllers', 0x1000fad0, '?SetAngle@CSensorData@@UAEXM@Z',
      off=sensor_off('f:-20:380')),
    D('SH3Controllers!CSensorData::SetTarget', 'sh3controllers', 0x1000fbd0, '?SetTarget@CSensorData@@UAEXM@Z',
      off=sensor_off('f:-20:380')),
]
CASES += [
    D('SH3Controllers!GenSpeedControl::Action', 'sh3controllers', 0x10009c00, '?Action@GenSpeedControl@@UAEXM@Z'),
    D('SH3Controllers!MoveCannon::Action', 'sh3controllers', 0x1000bb20, '?Action@MoveCannon@@UAEXM@Z'),
]


def eyeball_off(pair):
    """EyeBall::Action: target +0x2c obj(1) (parent +0x2c obj(3); 0 in case 0), m_pTarget +0x44 a fake sObject obj(4)
    (or 0; IsKindOf(12): a camera), m_vDir / m_fTimer +0x48..+0x54, m_bInit +0x58, m_bMouse +0x90, the limits
    +0x94..+0xa0"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2600 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = fake_sobject(pair, obj(4), obj(10))
        ov[obj(1) + 0x2c] = P(obj(3) if k else 0)
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x44] = P(obj(4) if k != 1 else 0) + b''.join(F(rng.uniform(-1, 1)) for _ in range(3)) + \
            F(rng.choice((0.0, 0.3))) + bytes([k != 2])
        ov[THIS + 0x90] = bytes([rng.randrange(2)]) + bytes(3) + b''.join(F(rng.uniform(0, 40)) for _ in range(3)) + \
            F(rng.choice((0.0, 0.5)))
        out.append((r, a, ov, {vslot(obj(10), 2): rng.randrange(2)}))
    return out


CASES += [
    D('LipsSync!EyeBall::Action', 'lipssync', 0x100014cf, '?Action@EyeBall@@UAEXM@Z', off=eyeball_off),
]
CASES += [
    # (the lookup tables and their flag: unnamed statics, at the same addresses on both sides; the
    # import address 1.4b keeps in a register is another than ours)
    D('movietex!movietex::Action', 'movietex', 0x10001c30, '?Action@movietex@@UAEXM@Z',
      names=[('s_bInitTables', 0x10005020, ('?Action@movietex@@UAEXM@Z', 0, 'abs')), ('s_Alpha', 0x10005038, ('?Action@movietex@@UAEXM@Z', 23, 'abs')),
             ('s_Expand', 0x10005138, ('?Action@movietex@@UAEXM@Z', 3, 'abs'))], free_iat_reads=True,
      bounds=[(('ecx', 0), _movie), (('arg0',), FB(0.0, 0.1))]),      # (dt: a frame, 0 .. 0.1 s)
]


# a fake IExtAnim (anim/ExtAnim.h; an ExtAnimCtl's second base at +0x40): [0] SetValue(v, i) true, [4] GetMin /
# [5] GetMax the floats at +4 / +8
IEXTANIM_CODE = [bytes.fromhex('b001c20800'), RET(), RET(), RET(), bytes.fromhex('d94104c3'), bytes.fromhex('d94108c3')]


def mngextanim_off(pair):
    """MngExtAnim::SetValue(value, index) (`this` its IExtAnim base at +0x40: m_fMin / m_fMax at +4 / +8, m_pLinks
    +0x20): a chain of links obj(2) -> obj(3) (next +4, m_pCtl +0xc) to fake controllers obj(5) / obj(6) (their
    IExtAnim at +0x40: a code fake with their range); index -1 or 0..1"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2700 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [struct.unpack('<I', F(rng.uniform(-5, 15)))[0], rng.choice((-1, 0, 1)) & 0xffffffff] + [0] * 10
        ov = code_vtable(pair, obj(10), IEXTANIM_CODE)
        ov[THIS + 4] = F(rng.uniform(-2, 2)) + F(rng.uniform(3, 10))
        ov[THIS + 0x20] = P(obj(2) if k else 0)
        ov[obj(2) + 4] = P(obj(3) if k > 1 else 0)
        ov[obj(2) + 0xc] = P(obj(5))
        ov[obj(3) + 4] = P(0)
        ov[obj(3) + 0xc] = P(obj(6))
        for c in (obj(5), obj(6)):
            ov[c + 0x40] = P(obj(10)) + F(rng.uniform(-1, 1)) + F(rng.uniform(1, 4))
        out.append((r, a, ov))
    return out


CASES += [
    D('anim!MngExtAnim::SetValue', 'anim', 0x10002790, '?SetValue@MngExtAnim@@UAE_NMH@Z', off=mngextanim_off),
]


def extanimctl_off(pair):
    """ExtAnimCtl::SetValue(value, index) (`this` its IExtAnim base at +0x40: m_fMin / m_fMax / m_fValue at +4..+0xc,
    m_fLength +0x14; Update(t), slot 3, a code fake: true); max > min, or equal in case 0"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2800 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [struct.unpack('<I', F(rng.uniform(-5, 15)))[0], 0xffffffff] + [0] * 10
        lo = rng.uniform(-2, 2)
        ov = code_vtable(pair, obj(10), [RET(8), RET(), RET(), bytes.fromhex('b001c20400')])
        ov[THIS] = P(obj(10))
        ov[THIS + 4] = F(lo) + F(lo if k == 0 else rng.uniform(3, 10)) + F(0) + P(0) + F(rng.uniform(0, 5))
        out.append((r, a, ov))
    return out


CASES += [
    D('anim!ExtAnimCtl::SetValue', 'anim', 0x100021f0, '?SetValue@ExtAnimCtl@@UAE_NMH@Z', off=extanimctl_off),
]


def musicfades_off(pair):
    """SdMusic::UpdateFades: m_fFadeTime +0x50, the tracks / gramophone / noise +0x60..+0x6c fake controllers obj(2)
    (some 0), the fade timers +0x7c..+0x84, m_bFade / m_bFadeGramophone +0x8c / +0x8d"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(2900 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        ov = fake_controller(pair, obj(2), obj(7))
        ov[THIS + 0x50] = F(rng.choice((3.0, 0.5)))
        ov[THIS + 0x60] = b''.join(P(obj(2) if rng.random() < 0.8 else 0) for _ in range(4))
        ov[THIS + 0x7c] = b''.join(F(rng.uniform(0, 3)) for _ in range(3))
        ov[THIS + 0x8c] = bytes([k & 1, k >> 1 & 1])
        out.append((r, [0] * 12, ov))
    return out


CASES += [
    D('SH3Sound!SdMusic::UpdateFades', 'sh3sound', 0x10004080, '?UpdateFades@SdMusic@@QAEXXZ', off=musicfades_off),
]


def ambient_before_off(pair):
    """SdAmbient::BeforeRender (the wind debug plot): m_pOwner +0x40 a fake controller obj(4) (IsKindOf: the game
    root, not in case 0), the gust m_Gust +0x74 (m_fTime, 16 keys, m_fPitch, m_nKeys 1..16, m_nKey 0)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(3000 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        ov = fake_controller(pair, obj(4), obj(10))
        ov[THIS + 0x40] = P(obj(4))
        ov[THIS + 0x74] = P(1) + F(rng.choice((0.0, -1.0, 1000.0))) + \
            b''.join(F(rng.uniform(0.3, 3)) + F(rng.uniform(0.5, 1.2)) for _ in range(16)) + F(rng.uniform(0.5, 1.5)) + \
            P(rng.randrange(1, 17)) + P(0)
        out.append((r, [obj(2), obj(11), 1] + [0] * 9, ov, {vslot(obj(10), 2): int(k != 0)}))
    return out


CASES += [
    D('SH3Sound!SdAmbient::BeforeRender', 'sh3sound', 0x100029c0,
      '?BeforeRender@SdAmbient@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', off=ambient_before_off,
      follow=[(0x100020a0, '?Get@Gust@@QAEMXZ')]),
]


def ambientvol_off(pair):
    """SdAmbientVol::Action: target +0x2c obj(1) (world y +0x94 about the water line), m_bFlag +0x44 (0 in case 0: the
    sources looked up), m_ObjectWaterLevel +0x48, the entries m_pSounds +0x4c obj(3) (0x58 each, m_nSounds +0x50
    0..3), m_bDirty / m_bAbove +0x54 / +0x55, m_ppSources +0x58 obj(5) (fake controllers obj(2) or 0), m_nFrame +0x5c"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(3100 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        if k == 1:
            a[0] = 0
        r['ecx'] = THIS
        ov = fake_controller(pair, obj(2), obj(7))
        ov.update(fake_sobject(pair, obj(1), obj(12)))     # (HierarchySweep, slot 16: the sound found)
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x44] = bytes([k != 0]) + bytes(3) + F(rng.uniform(-1, 1)) + P(obj(3)) + P(rng.randrange(4)) + \
            bytes([rng.randrange(2), rng.randrange(2)]) + bytes(2) + P(obj(5) if rng.random() < 0.9 else 0) + \
            P(rng.randrange(3))
        ov[obj(1) + 0x94] = F(rng.uniform(-2, 2))
        ov[obj(3)] = b''.join(bytes(0x40) + b''.join(F(rng.uniform(0, 1)) for _ in range(6)) for _ in range(3))
        ov[obj(5)] = b''.join(P(obj(2) if rng.random() < 0.8 else 0) for _ in range(3))
        out.append((r, a, ov, {GETRTCLASS: obj(2), vslot(obj(12), 16): rng.choice((0, obj(2)))}))
    return out


FINDSRC = '?FindSoundSource@@YAPAVSoundSourceCtl@@PAUsObject@@PAD@Z'

CASES += [
    D('SH3Sound!SdAmbientVol::Action', 'sh3sound', 0x10002e40, '?Action@SdAmbientVol@@UAEXM@Z', off=ambientvol_off,
      follow=[(0x10006f20, FINDSRC)], intrinsics=SVIRTUAL_INLINE),     # (both sides' copies take their arguments in other registers: run them)
]


def splashwave_off(pair):
    """SdSplashWave::Action: target +0x2c obj(1), m_bFlag +0x44 (0 in case 0: the sub-objects looked up), m_pWave /
    m_pBow +0x48 / +0x4c obj(3) / obj(4) (m_bStopped +0x8d; m_fSpeedFactor +0x88), m_pSound +0x50 a fake sound obj(2)
    (stub vtable with the pops: Action 9, Play 15, SetVolume 18; GetPlaySize, slot 26, a code fake: the float at +4),
    m_fStrength / m_fLength / m_bOn / m_fTimer +0x54..+0x60"""
    import random
    vt = obj(7)
    pair.opts['pops'].update({vt + 0x800 + 16 * i: n for i, n in ((9, 4), (15, 8), (18, 4))})
    code = obj(7) + 0x400
    pair.follow_code([(code, code + 4)])
    out = []
    for k in range(8):
        rng = random.Random(3200 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.5', '')
        r['ecx'] = THIS
        ov = dict(fake_vtable(vt, 27))
        ov[vt + 4 * 26] = P(code)
        ov[code] = bytes.fromhex('d94104c3')
        ov[obj(2)] = P(vt) + F(rng.uniform(1, 5))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x44] = bytes([k != 0]) + bytes(3) + P(obj(3)) + P(obj(4)) + P(obj(2) if k != 1 else 0) + \
            F(rng.uniform(0, 1)) + F(rng.choice((0.0, 2.0))) + bytes([rng.randrange(2)]) + bytes(3) + \
            F(rng.choice((0.0, 0.1, 2.0)))
        ov[obj(3) + 0x8d] = bytes([rng.randrange(2)])
        ov[obj(4) + 0x88] = F(rng.uniform(-0.5, 1.5))
        out.append((r, a, ov))
    return out


CASES += [
    D('SH3Sound!SdSplashWave::Action', 'sh3sound', 0x100067a0, '?Action@SdSplashWave@@UAEXM@Z', off=splashwave_off,
      names=[(FINDSOUND, 0x10008e60, FINDSOUND)]),
]


def searchlight_action_off(pair):
    """SearchLightEffect::Action after the first call (m_bInit +0x184 set; the first call builds shared materials and
    lights through the engine): target +0x2c obj(1) (an sObject: world +0x6c..+0x9c, visible +0xaf, AddChild slot 11),
    m_Corner +0x44, m_fRange +0x170, m_pLight +0x180 obj(5) (parent +0x2c: 0 or obj(6), whose RemoveChild runs)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(3300 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.5', '')
        r['ecx'] = THIS
        ov = fake_sobject(pair, obj(1), obj(10))
        ov.update(fake_sobject(pair, obj(6), obj(11)))
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x44] = b''.join(F(rng.uniform(-1, 1)) for _ in range(12))
        ov[THIS + 0x170] = F(rng.uniform(10, 300))
        ov[THIS + 0x180] = P(obj(5)) + b'\x01'
        ov[obj(1) + 0x6c] = b''.join(F(rng.uniform(-1, 1)) for _ in range(9)) + \
            F(rng.uniform(-50, 50)) + F(rng.choice((rng.uniform(-30, 30), 0.0))) + F(rng.uniform(-50, 50))
        ov[obj(1) + 0xaf] = bytes([rng.randrange(2)])
        ov[obj(5) + 0x2c] = P(rng.choice((0, obj(6))))
        out.append((r, a, ov))
    return out


CASES += [
    D('SH3Controllers!SearchLightEffect::Action', 'sh3controllers', 0x1000dd40, '?Action@SearchLightEffect@@UAEXM@Z',
      off=searchlight_action_off),
]


def waterrefl_action_off(pair):
    """WaterReflection::Action: target +0x2c obj(1) (geometry +0x28 obj(8) with numFaces +0x2c, or 0), the parent chain
    obj(1) -> obj(2) -> obj(3) -> obj(4) (parent +0x2c; IsKindOf, slot 2, a code fake: the byte at +0x40; obj(4) is
    kind 9: the walk ends there), inView +0xb0; m_fClipHeight / MinVisDim / MaxVisDim +0x50..+0x58, m_bInit +0x68,
    m_bFrustumTest +0x6b; AddTexture returns obj(9) (its refcount +0x18 counted up)"""
    import random
    vt = obj(10)
    out = []
    for k in range(8):
        rng = random.Random(3400 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = code_vtable(pair, vt, [RET(), RET(), bytes.fromhex('8a4140c20400')])
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x50] = F(rng.choice((-30.0, rng.uniform(-10, 10)))) + F(rng.uniform(0, 50)) + F(rng.uniform(60, 500))
        ov[THIS + 0x68] = bytes([k % 3 == 2, 0, 0, rng.randrange(4) != 0])
        ov[obj(1) + 0x28] = P(rng.choice((0, obj(8))))
        ov[obj(8) + 0x2c] = P(rng.choice((0, 12)))
        for i in range(1, 5):
            ov[obj(i)] = P(vt)
            ov[obj(i) + 0x2c] = P(obj(i + 1) if i < 4 else 0)
            ov[obj(i) + 0x40] = bytes([i == 4 or rng.randrange(3) == 0])
            ov[obj(i) + 0xb0] = bytes([rng.randrange(2)])
        out.append((r, a, ov, {ADDTEX: obj(9)}))
    return out


ADDTEX = 'imp:kernel.dll!?AddTexture@sTextureManager@@QAEPAUsTexture@@PAD0W4MatFlag@@W4TexFormat@@HHW4DataFormat@@' \
    'W4TexType@@H_N@Z'

CASES += [
    D('SH3Controllers!WaterReflection::Action', 'sh3controllers', 0x100132d0, '?Action@WaterReflection@@UAEXM@Z',
      off=waterrefl_action_off),
]


def aimcannon_off(pair):
    """AimCannon::Action: target +0x2c obj(1) (world +0x6c, parent +0x2c obj(2): parent +0x2c 0 / obj(3)),
    m_bFound +0x40 (0 in half the cases: FindSubObjectByID on the parents returns the gun obj(5) or 0), m_Cannon +0x44
    (an sAutoPointer: ref +0x28 -> its bindings +0x14, the gun or 0); the gun obj(5): a stub vtable obj(11) (Action 9,
    OrderYaw 31, OrderPitch 32), target +0x2c obj(8), m_Link.m_pTarget +0x84 obj(6) (target +0x2c the barrel obj(7),
    world +0x6c), m_nMode +0x130"""
    import random
    vt = obj(11)
    pair.opts['pops'].update({vt + 0x800 + 16 * i: 4 for i in (9, 31, 32)})
    out = []
    for k in range(8):
        rng = random.Random(3500 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = dict(fake_vtable(vt, 33))
        found = k % 2
        ov[THIS + 0x2c] = P(obj(1))
        ov[THIS + 0x40] = bytes([found])
        ov[THIS + 0x44 + 0x14] = P(obj(5) if found and k != 1 else 0)
        ov[THIS + 0x44 + 0x28] = P(THIS + 0x44 + 0x14)
        ov[obj(1) + 0x2c] = P(obj(2))
        ov[obj(2) + 0x2c] = P(rng.choice((0, obj(3))))
        for o in (1, 2, 7):
            ov[obj(o) + 0x6c] = b''.join(F(rng.uniform(-1, 1)) for _ in range(12))
        ov[obj(5)] = P(vt)
        ov[obj(5) + 0x2c] = P(obj(8))
        ov[obj(5) + 0x84] = P(obj(6))
        ov[obj(5) + 0x130] = bytes([rng.randrange(4)])
        ov[obj(6) + 0x2c] = P(obj(7))
        out.append((r, a, ov, {FINDSUB: rng.choice((0, obj(5)))}))
    return out


FINDSUB = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'

CASES += [
    D('SH3Controllers!AimCannon::Action', 'sh3controllers', 0x100010f0, '?Action@AimCannon@@UAEXM@Z',
      off=aimcannon_off),
]


BIRDROOT = '?g_pBirdRoot@@3PAUsObject@@A'
FINDBYPID = 'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z'


def bird_scene(pair, rng, ov):
    """BirdCtrl's world: g_pBirdRoot (0x1001f184, a static of ours elsewhere) the scene obj(1): m_terrain +0x79c obj(9)
    (m_sectors +0 obj(14) -> sectors obj(16)..obj(19): gridX / gridY +0xc4 / +0xc8, m_maxHeight +0xb8, local.t +0x5c;
    m_numSectors +4, m_curX / m_curZ +0x60 / +0x64), m_player +0x7f8 obj(2) (local.t +0x5c, controllers +0x24 obj(3));
    FindBypID returns obj(4) (a stub vtable obj(10): slot 17, Get44980, the contact list obj(5) -> obj(6) (next +4,
    m_pCtl +0xc obj(7) / obj(8): IsKindOf, slot 2, a code fake: the byte at +0x40; target +0x2c a unit obj(12) /
    obj(13), the player or 0)); the per-side data entry for g_pBirdRoot"""
    ov.update(fake_vtable(obj(10), 18))
    ov.update(code_vtable(pair, obj(11), [RET(), RET(), bytes.fromhex('8a4140c20400')]))
    ov[obj(1) + 0x79c] = P(obj(9))
    ov[obj(1) + 0x7f8] = P(obj(2))
    n = rng.randrange(5)
    ov[obj(9)] = P(obj(14)) + P(n)
    ov[obj(9) + 0x60] = P(rng.randrange(3)) + P(rng.randrange(3))
    ov[obj(14)] = b''.join(P(obj(16 + i)) for i in range(4))
    for i in range(4):
        ov[obj(16 + i) + 0x5c] = b''.join(F(rng.uniform(-500, 500)) for _ in range(3))
        ov[obj(16 + i) + 0xb8] = F(rng.choice((0.0, 3.0)))
        ov[obj(16 + i) + 0xc4] = P(rng.randrange(-1, 5) & 0xffffffff) + P(rng.randrange(-1, 5) & 0xffffffff)
    for o in (2, 12, 13):
        ov[obj(o) + 0x5c] = b''.join(F(rng.uniform(-90, 90)) for _ in range(3))
    ov[obj(2) + 0x24] = P(obj(3))
    ov[obj(4)] = P(obj(10))
    ov[obj(5) + 4] = P(obj(6))
    ov[obj(5) + 0xc] = P(obj(7))
    ov[obj(6) + 4] = P(0)
    ov[obj(6) + 0xc] = P(obj(8))
    for o, u in ((7, 12), (8, 13)):
        ov[obj(o)] = P(obj(11))
        ov[obj(o) + 0x2c] = P(rng.choice((obj(u), obj(u), obj(2), 0)))
        ov[obj(o) + 0x40] = bytes([rng.randrange(3) != 0])
        ov[obj(o) + 0x48] = F(rng.uniform(1, 30))       # (a geometry radius, if read)
    return [(0x1001f184, BIRDROOT, P(obj(1)))]


def birdunit_off(pair):
    import random
    out = []
    for k in range(8):
        rng = random.Random(3600 + k)
        r, a = dict(ZERO_REGS, ecx=THIS), [obj(15)] + [0] * 11
        ov = {}
        data = bird_scene(pair, rng, ov)
        out.append((r, a, ov, {FINDBYPID: obj(4), vslot(obj(10), 17): obj(5) if k else 0}, data))
    return out


def birdgroup_off(pair):
    import random
    out = []
    for k in range(8):
        rng = random.Random(3700 + k)
        r, a = dict(ZERO_REGS, ecx=THIS), [obj(15), obj(15) + 0x10] + [0] * 10
        ov = {obj(15): b'\x55' * 0x20}
        data = bird_scene(pair, rng, ov)
        out.append((r, a, ov, {FINDBYPID: obj(4), vslot(obj(10), 17): obj(5)}, data))
    return out


CASES += [
    D('SH3Controllers!BirdCtrl::FindBirdUnit', 'sh3controllers', 0x10002110, '?FindBirdUnit@BirdCtrl@@QAE_NPAPAUsObject@@@Z',
      off=birdunit_off),
    D('SH3Controllers!BirdCtrl::FindBirdGroup', 'sh3controllers', 0x10002020,
      '?FindBirdGroup@BirdCtrl@@QAEXPA_NPAM@Z', off=birdgroup_off),
]


VECTORIAL = 'imp:kernel.dll!?VectorialProduct@@YAXAAY02M00@Z'
VECTORIAL_MODEL = bytes.fromhex('8b4424048b4c24088b1189108b5104895004 8b510889 5008c3'.replace(' ', ''))


def updateflock_off(pair):
    """BirdCtrl::UpdateFlock: the ten birds m_Birds +0x40 (0x70 bytes each: pos, dir, speed +0x34, pitch / yaw /
    roll / turn +0x38..+0x44; within one unit of each other or not), m_Goal +0x4c8, the world of bird_scene with the
    units near the birds (geometry +0x28 obj(20), radius +0x94); g_fBirdDist2 / g_fBirdRepel (dynamic initialisers:
    0 in both images) set per side to 1 and 0x40a00001; Normalize / VectorialProduct modelled (copies)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(3800 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.5', '')
        r['ecx'] = THIS
        ov = {}
        data = bird_scene(pair, rng, ov)
        spread = rng.choice((0.6, 1.5, 4.0))
        for i in range(10):
            b = THIS + 0x40 + 0x70 * i
            ov[b] = F(rng.uniform(-spread, spread)) + F(rng.choice((rng.uniform(0, 3), rng.uniform(0, 0.1)))) + \
                F(rng.uniform(-spread, spread)) + b''.join(F(rng.uniform(-1, 1)) for _ in range(3))
            ov[b + 0x34] = b''.join(F(rng.uniform(-1, 1)) for _ in range(5))
        ov[THIS + 0x4c8] = b''.join(F(rng.uniform(-20, 20)) for _ in range(3))
        for o in (2, 12, 13):
            ov[obj(o) + 0x5c] = b''.join(F(rng.uniform(-2, 2)) for _ in range(3))
            ov[obj(o) + 0x28] = P(obj(20))
        ov[obj(20) + 0x94] = F(rng.uniform(0.3, 2))
        data += [(0x1001f1a4, '?g_fBirdDist2@@3MA', F(1.0)), (0x1001f1a8, '?g_fBirdRepel@@3MA', P(0x40a00001))]
        out.append((r, a, ov, {FINDBYPID: obj(4), vslot(obj(10), 17): obj(5) if k else 0}, data))
    return out


CASES += [
    D('SH3Controllers!BirdCtrl::UpdateFlock', 'sh3controllers', 0x10001680, '?UpdateFlock@BirdCtrl@@QAEXM@Z',
      off=updateflock_off, own_reads=[(('?UpdateFlock@BirdCtrl@@QAEXM@Z', 21, 'abs'), 4)],     # (a stability gate of ours)
      intrinsics={'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z': VECTOR_MODELS['imp:kernel.dll!?Normalize@@YAMAAY02M0@Z'],
                  VECTORIAL: VECTORIAL_MODEL}),
]


def lighteffect_off(pair):
    """CLightEffect::Action: target +0x2c the light obj(1) (IsKindOf, slot 2, a code fake: the byte at +0x40; false
    in case 0: the error path, Remove and DeleteMe (slot 10 of a stub vtable obj(10) of `this`); intensity +0xd8,
    dirty +0xe0), m_pSets +0x48 obj(2) (3 sets of {steps, count}: steps obj(3 + i), {value, time} each), m_nSets
    +0x4c, m_nSetToPlay +0x50, m_nStep +0x54, m_fSaved +0x58, m_fTime +0x5c"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(3900 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.6', '')
        r['ecx'] = THIS
        ov = code_vtable(pair, obj(11), [RET(), RET(), bytes.fromhex('8a4140c20400')])
        ov.update(fake_vtable(obj(10), 11))
        ov[THIS] = P(obj(10))
        ov[THIS + 0x2c] = P(obj(1) if k != 1 else 0)
        ov[obj(1)] = P(obj(11))
        ov[obj(1) + 0x40] = bytes([k != 0])
        ov[obj(1) + 0xd8] = F(rng.uniform(0, 2))
        ov[obj(2)] = b''.join(P(obj(3 + i)) + P(rng.randrange(5)) for i in range(3))
        for i in range(3):
            ov[obj(3 + i)] = b''.join(F(rng.uniform(0, 2)) + F(rng.uniform(0, 0.5)) for _ in range(5))
        ov[THIS + 0x48] = P(obj(2)) + P(rng.randrange(4)) + P(rng.randrange(-1, 4) & 0xffffffff) + \
            P(rng.randrange(-1, 4) & 0xffffffff) + F(rng.uniform(0, 2)) + F(rng.uniform(0, 0.5))
        out.append((r, a, ov))
    return out


CASES += [
    D('EffectManagers!CLightEffect::Action', 'effectmanagers', 0x10004220, '?Action@CLightEffect@@UAEXM@Z',
      off=lighteffect_off),
]


def playrandomfx_off(pair):
    """InteriorEffectsManager::PlayRandomEffects(category, count): m_pCategories +0xd8 obj(1) (3 categories of
    {objects, count, -}: objects obj(2 + i), up to 12 effect objects obj(8)..obj(19) with refcount +0x18 1 or 2),
    m_nCategories +0xdc; PlayEffect is slot 14 of a stub vtable obj(10) of `this`; Random32 a random value per case"""
    import random
    vt = obj(10)
    pair.opts['pops'][vt + 0x800 + 16 * 14] = 8
    out = []
    for k in range(8):
        rng = random.Random(4000 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [rng.choice((1, 2, 3, 3, 4)), rng.randrange(6)] + [0] * 10
        ov = dict(fake_vtable(vt, 15))
        ov[THIS] = P(vt)
        ov[THIS + 0xd8] = P(obj(1)) + P(3)
        ov[obj(1)] = b''.join(P(obj(2 + i)) + P(rng.randrange(13)) + P(0) for i in range(3))
        for i in range(3):
            ov[obj(2 + i)] = b''.join(P(obj(8 + j)) for j in range(12))
        for j in range(12):
            ov[obj(8 + j) + 0x18] = P(rng.randrange(1, 3))
        out.append((r, a, ov, {'imp:kernel.dll!?Random32@@YAIXZ': rng.randrange(1 << 32)}))
    return out


CASES += [
    D('EffectManagers!InteriorEffectsManager::PlayRandomEffects', 'effectmanagers', 0x10001890,
      '?PlayRandomEffects@InteriorEffectsManager@@UAE_NHH@Z', off=playrandomfx_off,
      names=[(TRACE, 0x10004f5c, TRACE)]),
]


def rain_before_off(pair):
    """Rain::BeforeRender(cam, tr, render): m_nDrops +0x58 (0..6, or 40 in case 7),
    m_fIntensity +0x74, the colours +0x64 / +0x68, the drops +0x84 (0x20 bytes each), m_fRadius +0xfaa0, m_pRoot
    +0xfac8 obj(3) (Message, slot 3 of a stub vtable obj(10): a random answer; or 0); the camera obj(1) (world +0x6c,
    zNear +0xe0); ProjectToViewport answers at random; VectorInverseTransform modelled (a copy)"""
    import random
    pair.opts['pops'][obj(10) + 0x800 + 16 * 3] = 12
    out = []
    for k in range(8):
        rng = random.Random(4100 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(1), 0, 1] + [0] * 9
        nd = 40 if k == 7 else rng.randrange(7)
        ov = dict(fake_vtable(obj(10), 4))
        ov[THIS + 0x58] = P(nd)
        ov[THIS + 0x64] = P(rng.randrange(1 << 32)) + P(rng.randrange(1 << 32))
        ov[THIS + 0x74] = F(rng.choice((1.0, rng.uniform(0, 1))))
        ov[THIS + 0x84] = b''.join(F(rng.uniform(-0.3, 0.3)) for _ in range(8 * 8))
        ov[THIS + 0xfaa0] = F(rng.uniform(0.1, 1))
        ov[THIS + 0xfac8] = P(rng.choice((0, obj(3), obj(3))))
        ov[obj(3)] = P(obj(10))
        ov[obj(1) + 0x6c] = b''.join(F(rng.uniform(-1, 1)) for _ in range(9)) + \
            b''.join(F(rng.uniform(-100, 100)) for _ in range(3))
        ov[obj(1) + 0xe0] = F(rng.uniform(0.1, 1))
        out.append((r, a, ov, {vslot(obj(10), 3): rng.choice((0, 0, 1)), PROJECT: rng.randrange(2)}))
    return out


PROJECT = 'imp:kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z'

CASES += [
    D('EnvSim!Rain::BeforeRender', 'envsim', 0x10005510, '?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z',
      off=rain_before_off, own_reads=[(('?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 0, 'abs'), 4)],      # (a stability gate of ours)
      intrinsics={'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z':
                  VECTOR_MODELS['imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z']},
      # (BeforeRender's static locals s_pos / s_dir / s_view and the guard: unnamed on both sides)
      names=[('s_pos', 0x10020188, ('?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 8, 'abs')), ('s_dir', 0x10020194, ('?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 4, 'abs')),
             ('s_view', 0x100201a0, ('?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 6, 'abs')), ('s_guard', 0x100201d4, ('?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 1, 'abs'))]),
]


ENV_CHILD_NAMES = [b'SkyColor', b'Sun', b'Moon', b'Clouds', b'Flash', b'Rain', b'SunLight', b'SunReflection', b'Other']
GETIDMGR = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'


def envmgr_init_off(pair):
    """SEnvMgr::Init(obj, time, date, lon, lat): sObject::globallist (a data import) obj(17) (FindByName returns
    obj(18) or 0); obj obj(1) (a code vtable obj(11): GetClassID, slot 1, the dword at +0x44; IsKindOf, slot 2, the
    byte at +0x40; parent +0x2c obj(7) (kind 9) or 0; subObjects +0x20; children +0x30 obj(30)..: name +0x1c (the
    sky's names, at random), sibling +0x34, renderControllers +0xa0 (FindByID returns obj(20): the sky, sun, moon,
    clouds, flash and rain); m_bUseControllersWeatherData +0x60; m_pRoot +0x394 obj(2) (CGameSim: mission +0x7e4
    obj(3) or 0, loader +0xc4 obj(4) (+0x2240 the loader root obj(5)), player +0x7f8 obj(6), foam +0x5f8 obj(8));
    MsgNet's ID manager obj(21) (a code vtable obj(22): SetCrtWorld, slot 5, stores the world's byte (the
    original passes it in a stack dword whose upper bytes are stale) and answers 3; IsServer 18 at random;
    RegisterObject 19 writes an id and stores the object), the
    messages' memory obj(14) (EngAlloc), GetRuntimeClass returns obj(15) (a stub vtable obj(16): CreateInstance 5,
    FindByID 3, GetMode 31); the sky's local helpers (sun and moon positions, the fog, the waves) are stubs"""
    import random
    pair.opts['pops'].update({obj(16) + 0x800 + 16 * i: n for i, n in ((3, 12), (5, 12), (31, 0))})
    out = []
    for k in range(8):
        rng = random.Random(4200 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(1), rng.randrange(2400), rng.randrange(19380101, 19451231), 0, 0] + [0] * 7
        a[3], a[4] = struct.unpack('<2I', F(rng.uniform(-30, 30)) + F(rng.uniform(-60, 60)))
        ov = code_vtable(pair, obj(11), [RET(), bytes.fromhex('8b4144c3'), bytes.fromhex('8a4140c20400')])
        mgr = [RET()] * 20
        mgr[5] = bytes.fromhex('8a442404a2') + P(obj(25) + 0x20) + bytes.fromhex('b803000000c20400')    # SetCrtWorld
        mgr[18] = bytes([0xb0, rng.randrange(2), 0xc3])                                               # IsServer
        mgr[19] = bytes.fromhex('8b442404c70034120a008b4c2408890d') + P(obj(25) + 0x24) + bytes.fromhex('c20800')
        ov.update(code_vtable(pair, obj(22), mgr))
        ov.update(fake_vtable(obj(16), 32))
        ov[emucheck.imp_target('kernel.dll!?globallist@sObject@@2PAU1@A')] = P(obj(17))
        ov[THIS] = bytes(rng.randrange(256) for _ in range(0x500))
        ov[THIS + 0x60] = bytes([k % 3 == 2])
        for o in range(0x37c, 0x3ac, 4):
            ov[THIS + o] = P(0)
        ov[THIS + 0x394] = P(obj(2))
        ov[obj(21)] = P(obj(22))
        ov[obj(15)] = P(obj(16))
        ov[obj(1)] = P(obj(11))
        ov[obj(1) + 0x20] = P(obj(9))
        ov[obj(1) + 0x2c] = P(rng.choice((0, obj(7))))
        n = rng.randrange(len(ENV_CHILD_NAMES) + 1)
        ov[obj(1) + 0x30] = P(obj(30) if n else 0)
        ov[obj(7)] = P(obj(11))
        ov[obj(7) + 0x40] = b'\x01'
        for i in range(n):
            c = obj(30 + i)
            ov[c] = P(obj(11))
            ov[c + 0x1c] = P(c + 0x200)
            ov[c + 0x200] = rng.choice(ENV_CHILD_NAMES) + b'\0'
            ov[c + 0x34] = P(obj(31 + i) if i + 1 < n else 0)
            ov[c + 0x40] = b'\x00'
            ov[c + 0x44] = P(rng.choice((0xd, 0xe, 3)))
            ov[c + 0xa0] = P(obj(19))
        ov[obj(2) + 0x7e4] = P(rng.choice((0, obj(3), obj(3))))
        ov[obj(2) + 0xc4] = P(obj(4))
        ov[obj(2) + 0x7f8] = P(obj(6))
        ov[obj(2) + 0x5f8] = P(obj(8))
        ov[obj(2) + 0x820] = F(rng.uniform(0, 1))
        ov[obj(4) + 0x2240] = P(obj(5))
        for o in (5, 6):
            ov[obj(o) + 0x5c] = b''.join(F(rng.uniform(-1e5, 1e5)) for _ in range(3))
        ov[obj(3) + 0x275c] = P(rng.randrange(5)) + P(0) + P(rng.randrange(3)) + P(0) + P(rng.randrange(3)) + \
            P(0) + P(rng.randrange(360)) + F(rng.uniform(0, 15))
        ov[obj(3) + 0x2788] = P(rng.randrange(24)) + P(rng.randrange(60)) + P(rng.randrange(1938, 1946)) + \
            P(rng.randrange(1, 13)) + P(rng.randrange(1, 29))
        out.append((r, a, ov, {GETIDMGR: obj(21), ENGALLOC_IMP: obj(14), GETRTCLASS: obj(15),
                               'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z': rng.choice((0, obj(18), obj(18))),
                               FINDBYID_IMP: obj(20), '??0CNSEnvMgrMsg@@QAE@_N@Z': obj(14), '??0CNSEnvMgrTimeMsg@@QAE@_N@Z': obj(14),
                               '??0CNSEnvMgrDateTimeMsg@@QAE@_N@Z': obj(14), vslot(obj(16), 5): obj(15), vslot(obj(16), 3): obj(15),
                               vslot(obj(16), 31): rng.randrange(2)}))
    return out


def args_to(at, n):
    """a cdecl fake that stores its n stack arguments at The AT command has been deprecated. Please use schtasks.exe instead.

The binding handle is invalid. (compared as memory on both sides)"""
    return b''.join(bytes([0x8b, 0x44, 0x24, 4 + 4 * i, 0xa3]) + P(at + 4 * i) for i in range(n)) + b'\xc3'


ENGALLOC_IMP = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'
FINDBYID_IMP = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'

CASES += [
    D('EnvSim!SEnvMgr::Init', 'envsim', 0x1000cdf0, '?Init@SEnvMgr@@UAE_NPAUsObject@@HHMM@Z', off=envmgr_init_off,
      # (the original's SunHorizontal never reads its sixth argument, ours spills into it: the counts by the slots
      # read differ, 5 / 6, though both callers push 6; a fake that stores the six arguments compares them)
      intrinsics={'?SunHorizontal@@YA_NMMPAUEnvDate@@PAM11@Z': args_to(obj(25), 6)}),
]


# III_i_stereo's tables (static, filled by init_layer3; unnamed on both sides): pow1_1, pow2_1, pow1_2, pow2_2
# (2 x 16 floats each), tan1_1, tan2_1, tan1_2, tan2_2 (16 floats each), and the constant bandInfo
# (ours: III_i_stereo's operands (see run_fn_dll.ours): the checkout's path strings move our build's layout)
IS = '?III_i_stereo@@YAXQAY1CA@BC@MPAHPAUgr_info_s@@HHH@Z'
ISTEREO_TABLES = [('pow1_1', 0x100383a8, (IS, 2, 'abs'), 0x100), ('pow2_1', 0x100384a8, (IS, 1, 'abs'), 0x100),
                  ('pow1_2', 0x100385a8, (IS, 4, 'abs'), 0x100), ('pow2_2', 0x100386a8, (IS, 3, 'abs'), 0x100),
                  ('tan1_1', 0x100387a8, (IS, 6, 'abs'), 0x80), ('tan2_1', 0x10038828, (IS, 5, 'abs'), 0x80),
                  ('tan1_2', 0x100388a8, (IS, 8, 'abs'), 0x80), ('tan2_2', 0x10038928, (IS, 7, 'abs'), 0x80)]


def istereo_off(pair):
    """III_i_stereo(xr, scalefac, gr_info, sfreq, ms_stereo, lsf) (both builds: xr in ecx, sfreq in eax,
    ms_stereo in edx, the others on the stack): xr obj(1) (2 x 576 floats), scalefac obj(2)
    (39 ints: 0..15, 7 and some negative or > 31), gr_info obj(3) (scalefac_compress +0xc, block_type +0x14 (2 or
    not), mixed_block_flag +0x18, maxband +0x28, maxbandl +0x34), sfreq 0..8; the tables random per case"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(4300 + k)
        r = dict(ZERO_REGS, ecx=obj(1), eax=rng.randrange(9), edx=rng.randrange(2))
        a = [obj(2), obj(3), (k >> 1) & 1] + [0] * 9
        ov = {obj(1): b''.join(F(rng.uniform(-1, 1)) for _ in range(1152)),
              obj(2): b''.join(P(rng.choice((rng.randrange(16), 7, -1 & 0xffffffff, 40))) for _ in range(40)),
              obj(3) + 0xc: P(rng.randrange(512)) + P(0) + P(2 if k & 1 else rng.randrange(2)) + P(rng.randrange(2)),
              obj(3) + 0x28: b''.join(P(rng.randrange(3, 13)) for _ in range(3)) + P(rng.randrange(22))}
        data = [(ova, nm, b''.join(F(rng.uniform(0, 1.5)) for _ in range(n // 4))) for nm, ova, _, n in ISTEREO_TABLES]
        out.append((r, a, ov, {}, data))
    return out


CASES += [
    D('Sound!III_i_stereo', 'sound', 0x1000cbd0, '?III_i_stereo@@YAXQAY1CA@BC@MPAHPAUgr_info_s@@HHH@Z', off=istereo_off,
      names=[(n, ova, nva) for n, ova, nva, _ in ISTEREO_TABLES] + [('bandInfo', 0x10021b90, (IS, 0, 'abs'))]),
]


# III_dequantize_sample's tables (static; unnamed on both sides): filled by init_layer3 (map, mapend, ispow,
# gainpow2, shortLimit, longLimit: set per case) or constant (ht, htc, pretab1 / pretab2)
DQ = '?III_dequantize_sample@mpstr@@QAEHQAY0BC@MPAHPAUgr_info_s@@HH@Z'     # (ours: its operands (see run_fn_dll.ours), the tables' own symbols or the pointers in ht / htc)
DEQ_TABLES = [('map', 0x10039618, (DQ, 0, 'abs'), 0x6c), ('mapend', 0x100395a8, (DQ, 1, 'abs'), 0x6c),
              ('ispow', 0x1003d960, (DQ, 6, 'abs'), 8207 * 4), ('gainpow2', 0x1003cd98, (DQ, 19, 'abs'), 378 * 4),
              ('shortLimit', 0x1003c808, '?shortLimit@@3PAY0O@HA', 9 * 14 * 4),
              ('longLimit', 0x1003ca00, '?longLimit@@3PAY0BH@HA', 9 * 23 * 4)]
DEQ_CONST = [('ht', 0x1002b5d0, (DQ, 4, 'abs')), ('htc', 0x10023764, (DQ, 18, 'abs')),
             ('pretab1', 0x100220a0, (DQ, 27, 'abs')), ('pretab2', 0x100220f8, (DQ, 28, 'abs'))]
# (the Huffman tables: the pointers of ht[i] (ht's operand: the table) and htc[i] (htc's operand: its first pointer))
DEQ_CONST += [('htab_%x' % o, o, ('ptr', (DQ, 4, 'abs'), 8 * i + 4)) for o, i in (
    (0x10022150, 0), (0x10022154, 1), (0x10022164, 2), (0x10022188, 3), (0x100221ac, 5), (0x100221ec, 6),
    (0x10022230, 7), (0x100222c0, 8), (0x10022350, 9), (0x100223e0, 10), (0x100224e0, 11), (0x100225e0, 12),
    (0x100226e0, 13), (0x10022ae0, 15), (0x10022ee0, 16), (0x100232e0, 24))]
DEQ_CONST += [('htab_%x' % o, o, ('ptr', (DQ, 18, 'abs'), 8 * i)) for o, i in ((0x100236e0, 0), (0x10023720, 1))]


def dequantize_off(pair):
    """mpstr::III_dequantize_sample(xr, scf, gr_info, sfreq, part2bits): this (the bit reader: bitbuf +0, bitcnt +4,
    the frame wordpointer +8 obj(6) (random bytes), inpos / insize +0xc / +0x10, the ring +0x3580, bsrem / bspos
    +0xb580 / +0xb584; get1bit / getbits run for real), xr obj(1), scf obj(2) (39 small ints), gr_info obj(3)
    (part2_3_length, big_values, block_type 2 or not, mixed, table_select, regions, preflag, scalefac_scale,
    count1table_select, subblock_gain, global_gain); the tables: map[s][j] -> obj(5) + 0x1000 j (short: {count,
    xr offset, window, band} groups, long: {count, band}), mapend after 8 groups, ispow / gainpow2 random,
    the limits small"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(4400 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        sfreq = rng.randrange(9)
        a = [obj(1), obj(2), obj(3), sfreq, rng.randrange(0, 60)] + [0] * 7
        short = k % 2 == 0
        ov = {THIS: P(rng.randrange(1 << 32)) + P(rng.randrange(33)) + P(obj(6)) + P(0) + P(rng.randrange(100, 700)),
              THIS + 0x3580: bytes(rng.randrange(256) for _ in range(0x400)),
              THIS + 0xb580: P(rng.choice((0, 0, 40))) + P(rng.randrange(0x400)),
              obj(6): bytes(rng.randrange(256) for _ in range(0x400)),
              obj(1): bytes(4 * 576),
              obj(2): b''.join(P(rng.randrange(6)) for _ in range(40)),
              obj(3) + 4: P(rng.randrange(60, 3000)) + P(rng.randrange(0, 289)) + P(rng.randrange(512)) + P(0) +
              P(2 if short else rng.randrange(2)) + P(rng.randrange(2)) +
              b''.join(P(rng.randrange(32)) for _ in range(3)),
              obj(3) + 0x3c: P(rng.randrange(0, 200)) + P(rng.randrange(100, 300)) + P(0) + P(0) +
              P(rng.randrange(2)) + P(rng.randrange(2)) + P(rng.randrange(2)) + b''.join(P(rng.randrange(8)) for _ in range(3)) +
              P(rng.randrange(150, 260))}
        for j in range(2):
            ov[obj(5) + 0x1000 * j] = b''.join(P(rng.randrange(1, 9)) + P(rng.randrange(0, 560)) + P(rng.choice((0, 1, 2, 3))) +
                                               P(rng.randrange(13)) for _ in range(8))
        ov[obj(5) + 0x2000] = b''.join(P(rng.randrange(1, 30)) + P(rng.randrange(22)) for _ in range(30))
        mp = b''.join(P(obj(5) + 0x1000 * j) for _ in range(9) for j in range(3))
        me = b''.join(P(obj(5) + 0x1000 * j + 0x80) for _ in range(9) for j in range(3))
        vals = {'map': mp, 'mapend': me,
                'ispow': b''.join(F(rng.uniform(0, 100)) for _ in range(8207)),
                'gainpow2': b''.join(F(rng.uniform(0, 2)) for _ in range(378)),
                'shortLimit': b''.join(P(rng.randrange(32)) for _ in range(9 * 14)),
                'longLimit': b''.join(P(rng.randrange(32)) for _ in range(9 * 23))}
        data = [(ova, n, vals[n]) for n, ova, _, _ in DEQ_TABLES]
        out.append((r, a, ov, {}, data))
    return out


CASES += [
    D('Sound!mpstr::III_dequantize_sample', 'sound', 0x1000bee0, '?III_dequantize_sample@mpstr@@QAEHQAY0BC@MPAHPAUgr_info_s@@HH@Z',
      off=dequantize_off, max_insns=2000000,
      follow=[(0x100093a0, '?get1bit@mpstr@@QAEIXZ'), (0x10009490, '?getbits@mpstr@@QAEII@Z')],
      names=[(n, ova, nva) for n, ova, nva, _ in DEQ_TABLES] + DEQ_CONST),
]


# II_step_two's tables (unnamed on both sides): muls and the grp tables (filled by init_layer2: set per case), the
# two static local arrays of grp table pointers (constant)
# (ours: muls's symbol, II_step_two's operands and the pointers in table_1, see run_fn_dll.ours)
S2 = '?II_step_two@mpstr@@QAEHPAIQAY13CA@MPAHPAUframe@@H@Z'
STEP2_TABLES = [('muls', 0x10033020, '?muls@@3PAY0EA@MA', 27 * 64 * 4),
                ('grp_3tab', 0x10034b20, ('ptr', (S2, 1, 'abs'), 3 * 4), 32 * 3 * 4),
                ('grp_5tab', 0x10034ca0, ('ptr', (S2, 1, 'abs'), 5 * 4), 128 * 3 * 4),
                ('grp_9tab', 0x100352a0, ('ptr', (S2, 1, 'abs'), 9 * 4), 1024 * 3 * 4)]
STEP2_CONST = [('table_1', 0x1002b594, (S2, 1, 'abs')), ('table_2', 0x1002b56c, (S2, 7, 'abs'))]


def step_two_off(pair):
    """mpstr::II_step_two(bit_alloc, fraction, scale, fr, x1): this the bit reader (as III_dequantize_sample's:
    getbits runs for real over the frame obj(6)), bit_alloc obj(1) (indices below 1 << step), fraction obj(2),
    scale obj(3) (< 64), fr obj(4) (stereo 1 / 2, jsbound, II_sblimit +0x40 <= 32, alloc +0x44 obj(5): per subband
    a {step, 0} entry and its (1 << step) - 1 {bits, d} entries: d < 0, or 3 / 5 / 9 with bits that keep the
    group index in its table), x1 0..2"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(4500 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        stereo = 1 + (k & 1)
        sbl = rng.randrange(4, 33)
        js = rng.randrange(0, sbl + 1)
        alloc, steps = b'', []
        for _ in range(32):
            st = rng.randrange(2, 5)
            steps.append(st)
            alloc += struct.pack('<hh', st, 0)
            for _ in range((1 << st) - 1):
                d = rng.choice((-1, -3, -7, 3, 5, 9))
                bits = {3: rng.randrange(2, 6), 5: rng.randrange(2, 8), 9: rng.randrange(2, 11)}.get(d, rng.randrange(2, 17))
                alloc += struct.pack('<hh', bits, d)
        # (bit_alloc: stereo entries per subband below jsbound, two from there on; each below 1 << step)
        bita = b''.join(P(rng.randrange(1 << steps[i]) if rng.randrange(4) else 0)
                        for i in range(32) for _ in range(stereo if i < js else 2))
        a = [obj(1), obj(2), obj(3), obj(4), rng.randrange(3)] + [0] * 7
        ov = {THIS: P(rng.randrange(1 << 32)) + P(rng.randrange(33)) + P(obj(6)) + P(0) + P(0x400),
              THIS + 0xb580: P(0) + P(0),
              obj(6): bytes(rng.randrange(256) for _ in range(0x400)),
              obj(1): bita, obj(2): bytes(2 * 4 * 32 * 4),
              obj(3): b''.join(P(rng.randrange(64)) for _ in range(32 * 6 + 8)),
              obj(4): P(stereo) + P(js), obj(4) + 0x40: P(sbl) + P(obj(5)), obj(5): alloc}
        vals = {'muls': b''.join(F(rng.uniform(-2, 2)) for _ in range(27 * 64)),
                'grp_3tab': b''.join(P(rng.randrange(27)) for _ in range(96)),
                'grp_5tab': b''.join(P(rng.randrange(27)) for _ in range(384)),
                'grp_9tab': b''.join(P(rng.randrange(27)) for _ in range(3072))}
        data = [(ova, n, vals[n]) for n, ova, _, _ in STEP2_TABLES]
        out.append((r, a, ov, {}, data))
    return out


CASES += [
    D('Sound!mpstr::II_step_two', 'sound', 0x1000a700, '?II_step_two@mpstr@@QAEHPAIQAY13CA@MPAHPAUframe@@H@Z',
      off=step_two_off, max_insns=1000000,
      follow=[(0x100093a0, '?get1bit@mpstr@@QAEIXZ'), (0x10009490, '?getbits@mpstr@@QAEII@Z')],
      names=[(n, ova, nva) for n, ova, nva, _ in STEP2_TABLES] + STEP2_CONST),
]


def playlist_update_off(pair):
    """CPlaylist::Update: m_ppSounds +0x374 obj(1) (or 0 in case 0) of fake sounds obj(2)..obj(5) (a code vtable
    obj(10): Action 9 a ret 4, GetPlayPos 25 / GetPlaySize 26 the floats at +8 / +4, IsEnded 27 the byte at +0xc;
    m_bFarStopped +0x298, m_pSound +0x2bc obj(6) or 0 (m_bStreamed +0x150)), m_nCurrent +0x378 0..3,
    m_nPlayMode +0x340 0 or 1; Stop / PlayNext stubs"""
    import random
    codes = [RET()] * 28
    codes[9] = RET(4)
    codes[25] = bytes.fromhex('d94108c3')
    codes[26] = bytes.fromhex('d94104c3')
    codes[27] = bytes.fromhex('8a410cc3')
    out = []
    for k in range(8):
        rng = random.Random(4600 + k)
        r, a = emucheck.make_inputs(1, k, 'f:0:0.1', '')
        r['ecx'] = THIS
        ov = code_vtable(pair, obj(10), codes)
        ov[THIS + 0x340] = P(rng.randrange(2))
        ov[THIS + 0x374] = P(obj(1) if k else 0) + P(rng.randrange(4))
        ov[obj(1)] = b''.join(P(obj(2 + i)) for i in range(4))
        for i in range(4):
            s = obj(2 + i)
            ov[s] = P(obj(10)) + F(rng.uniform(0, 60)) + F(rng.uniform(0, 60)) + bytes([rng.randrange(2)])
            ov[s + 0x298] = bytes([rng.randrange(2)])
            ov[s + 0x2bc] = P(rng.choice((0, obj(6))))
        ov[obj(6) + 0x150] = bytes([rng.randrange(2)])
        out.append((r, a, ov))
    return out


CASES += [
    D('Sound!CPlaylist::Update', 'sound', 0x100032c0, '?Update@CPlaylist@@QAEXM@Z', off=playlist_update_off),
]


def sobject_load_off(pair):
    """sObject::Load(data, size): the chunk obj(1) (IDs, flags +0x18 / +0x19, position, three angles, the material
    count and {pointer, -} pairs (fake materials obj(10)..obj(13), refcount +0x18, DeleteMe slot 10 of a stub vtable
    obj(9)), the colour count and colours); `this` geometry +0x28 obj(2) or 0 (numVertices +0x28, numFaces +0x2c,
    numMaterials +0x34, faceFlags +0x58 obj(3), materials +0x5c (old ones obj(4) or 0), colours +0x64 obj(5) or 0,
    source +0x98, strips +0x9c, drawList +0xa0, flags +0xa5: values that skip CreateStrips / CreateDrawList and the
    release of the source arrays (those are Kernel's own functions, checked on their own)); malloc returns obj(20),
    allocsize large (no "Memory OK"), WriteMessage 0"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(4700 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(1), 0x200] + [0] * 10
        nm = rng.randrange(1, 4)
        nc = rng.randrange(0, 6)
        chunk = P(rng.randrange(1 << 32)) + P(rng.randrange(1 << 32)) + bytes(0x10) + bytes([rng.randrange(4), rng.randrange(2)]) + \
            b''.join(F(rng.uniform(-100, 100)) for _ in range(3)) + b''.join(F(rng.uniform(-3, 3)) for _ in range(3)) + \
            P(nm) + b''.join(P(obj(10 + i)) + P(0) for i in range(nm)) + P(nc) + \
            b''.join(P(rng.randrange(1 << 32)) for _ in range(nc))
        ov = dict(fake_vtable(obj(9), 11))
        ov[obj(1)] = chunk
        ov[THIS + 0x28] = P(obj(2) if k else 0)
        nf = 0 if k == 1 else rng.randrange(1, 5)
        ov[obj(2) + 0x28] = P(rng.randrange(0, 5)) + P(nf) + P(0) + P(rng.randrange(1, 3))
        ov[obj(2) + 0x58] = P(obj(3)) + P(rng.choice((0, obj(4)))) + bytes(4) + P(rng.choice((0, obj(5))))
        ov[obj(2) + 0x98] = P(obj(6)) + P(obj(7)) + P(obj(8))
        ov[obj(2) + 0xa5] = bytes([rng.choice((0, 1, 2, 3, 4))])
        ov[obj(3)] = bytes(rng.randrange(nm + 1) for _ in range(8))
        ov[obj(4)] = b''.join(P(obj(10 + i)) for i in range(4))
        for i in range(4):
            ov[obj(10 + i)] = P(obj(9))
        data = [(0x10077518, '?allocsize@@3HA', P(0x100000)), (0x10077510, '?WriteMessage@@3P6AXPAD@ZA', P(0))]
        out.append((r, a, ov, {'imp:msvcr71.dll!malloc': obj(20), 'imp:msvcr71.dll!_msize': 16}, data))
    return out


CASES += [
    D('Kernel!sObject::Load', 'kernel', 0x10009600, '?Load@sObject@@UAEHPADH@Z', off=sobject_load_off,
      # (ours inlines Rotate and calls InitTransform and Init; 1.4b inlines InitTransform, its Rotate Init: all run
      # for real; InitTransform has no copy in 1.4b, its pair entry names Init's)
      follow=[(0x1000a320, '?Rotate@Transform3D@@QAEXIMH@Z'), (0x1000a2a0, '?Init@Transform3D@@QAEX_N0@Z'),
              (0x1000a2a0, '?InitTransform@@YAXAAUTransform3D@@_N1@Z'),
              (0x1000c5b0, ENGALLOC), (0x10001000, '?EngFree@@YAXPAX@Z')],    # (1.4b inlines EngAlloc / EngFree here)
      names=[('?allocsize@@3HA', 0x10077518, '?allocsize@@3HA'),
             ('?WriteMessage@@3P6AXPAD@ZA', 0x10077510, '?WriteMessage@@3P6AXPAD@ZA')]),
]


def lowrender_off(pair):
    """sCamera::LowRender(obj, flags) over a hierarchy without drawable geometry (geometry +0x28 0, or visible +0xaf
    false: the drawing path runs Kernel's renderer, checked on its own): obj(1) with children +0x30 / siblings +0x34
    among obj(2)..obj(6) (a random tree), light flags +0xae (bit 0: a light, bit 1: keep it on), +0xb1 bit 0 (skip
    the children), IsKindOf (slot 2 of a code vtable obj(11): the byte at +0x40), slot +0xdc -1; the camera's
    lights +0x10c and nLights +0x15c (0..3 lights already on)"""
    import random
    out = []
    for k in range(8):
        rng = random.Random(4800 + k)
        r = dict(ZERO_REGS, ecx=THIS)
        a = [obj(1), rng.randrange(4)] + [0] * 10
        ov = code_vtable(pair, obj(11), [RET(), RET(), bytes.fromhex('8a4140c20400')])
        nl = rng.randrange(4)
        ov[THIS + 0x10c] = b''.join(P(obj(20 + i)) for i in range(nl))
        ov[THIS + 0x15c] = P(nl)
        for i in range(1, 7):
            o = obj(i)
            ov[o] = P(obj(11))
            ov[o + 0x28] = P(rng.choice((0, obj(9))))
            ov[o + 0x30] = P(obj(i + 1 + rng.randrange(2)) if i < 5 and rng.randrange(3) else 0)
            ov[o + 0x34] = P(obj(i + 1) if i < 6 and rng.randrange(2) else 0)
            ov[o + 0x40] = bytes([rng.randrange(2)])
            ov[o + 0xae] = bytes([rng.randrange(4), 0, 0, rng.randrange(2)])
            ov[o + 0xdc] = P(0xffffffff)
        ov[obj(9) + 0x2c] = P(4)
        for i in range(nl):
            ov[obj(20 + i) + 0xdc] = P(0xffffffff)
        out.append((r, a, ov))
    return out


CASES += [
    D('Kernel!sCamera::LowRender', 'kernel', 0x10012c90, '?LowRender@sCamera@@QAEXPAUsObject@@H@Z', off=lowrender_off),
]
CASES += _simple()
