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


def D(entry, image, ova, sym, n=8, args='', ecx='', seed=1, **kw):
    """A differential case on emucheck's generated inputs: n inputs of seed, argument classes `args`, ecx `ecx`."""
    c = {'name': entry, 'entry': entry, 'image': image, 'ova': ova, 'sym': sym, 'switches': [],
         'ret': emucheck.name_info(sym)[0],
         'off': lambda: random_cases(n, seed, args, ecx)}
    c.update(kw)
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


CASES = [
    A('EnvSim!CPEnvSim_NightFar', 'envsim', '?CPEnvSim_NightFar@@YAMPAVFogTable@@N@Z', nightfar_checks),
    A('EnvSim!CPEnvSim_WeatherTimer', 'envsim', '?CPEnvSim_WeatherTimer@@YA_NPAVSEnvMgr@@MH@Z', weathertimer_checks),
    A('EnvSim!CPEnvSim_WeatherCycle', 'envsim', '?CPEnvSim_WeatherCycle@@YA_NPAVSEnvMgr@@MH@Z', weathercycle_checks),
    A('EnvSim!CPEnvSim_StieblerWind', 'envsim', '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z', stieblerwind_checks),
    A('EnvSim!StabAnyFaceInRange', 'envsim', '?StabAnyFaceInRange@@YA_NPAUsGeometry@@PAMM@Z', anyface_checks),
]
