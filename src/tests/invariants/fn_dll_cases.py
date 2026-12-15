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


def with_device(cases):
    """Kernel's pD3DDevice (0 in the image) set to a fake device whose methods are stubs, on both sides"""
    def off(pair):
        ova = pair.orig.by_name[DEV_SYM]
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
CASES = [
    D('Kernel!sGeometry::RayIntersect', 'kernel', 0x1000d4e0, '?RayIntersect@sGeometry@@QAEHAAY02M0MPAM_N@Z', n=12,
      names=[(ENGALLOC, 0x1000c5b0, ENGALLOC)]),     # (the original's EngAlloc is named operator new in its reports)
    D('Kernel!sCamera::SetAlphaFunc', 'kernel', 0x10015630, '?SetAlphaFunc@sCamera@@SAXW4Func@@M@Z', args='i:0:8,f',
      dev=True),
    D('Kernel!sCamera::SetGlobalTransparencyFactor', 'kernel', 0x10012370, '?SetGlobalTransparencyFactor@sCamera@@SAXM@Z',
      dev=True),
    D('Kernel!ActivateLight', 'kernel', 0x10006c80, '?ActivateLight@@YGXPAUsLight@@_NPAUsLightTable@@PAUTransform3D@@H@Z',
      off=activatelight_off),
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
