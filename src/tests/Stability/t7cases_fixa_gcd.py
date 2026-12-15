r"""t7cases_fixa_gcd.py: emulator cases of fix_a's GC (EnvSim / SH3Controllers), GD (camera, Menu) and COL-29 entries
(status/fixes.tsv), loaded by t7cases_fixa.py and run by run_t7_fixa.py (run_t7.py's method)."""
import struct

from t7emu import obj, fbytes, wint, written
from t7cases import P, regs, a_trigger, a_normal, returned, f32_
from t7cases_fixa import args

CASES = []


# =========================================================================== EnvSim.act: SEnvMgr::UpdateTime (GC-08)
def _envtime(t, last, upd, dt, day=10, month=5):
    """SEnvMgr::UpdateTime(dt): m_fTime +0x008, m_date +0x00C (EnvDate: year, month, day, hour, minute, second, zone),
    m_pCamera +0x064 (0: no position update), m_fLongitude / m_fLatitude +0x070, m_fUpdateTime +0x078, m_fLastUpdate +0x07C, the sun / moon radii and scales +0x0C4..+0x0DB, m_fog +0x2B8 (FogTable:
    current, target, speed, blend, scale)."""
    this = obj(0)
    ov = {this + 0x008: fbytes(t) + struct.pack('<7i', 1941, month, day, 3, 0, 0, 0),
          this + 0x064: P(0) + fbytes(0.0, 0.0, 0.2, 0.9) + fbytes(upd, last),
          this + 0x0c4: fbytes(100.0, 90.0, 80.0, 1.0, 0.5, 10.0),
          this + 0x2b8: struct.pack('<ii', 1, 1) + fbytes(0.0, 1.0, 1.0)}
    return regs(ecx=this), args(f32_(dt)), ov


ENV_TIME_FOLLOW = [(0x100061b0, '?NextDay@EnvDate@@QAEXXZ'), (0x10006230, '?SetTime@EnvDate@@QAEXM@Z'),
                   (0x10006300, '?SphericalToCartesian@@YAXMMMPAM@Z'), (0x10007790, '?DayFraction@@YANPAUEnvDate@@@Z'),
                   (0x10007c10, '?SunHorizontal@@YA_NMMPAUEnvDate@@PAM11@Z'),
                   (0x10008050, '?MoonHorizontal@@YA_NMMPAUEnvDate@@PAM11@Z'), (0x10003b90, '?Update@FogTable@@QAEXM@Z'),
                   (0x10006340, '?DeltaT@@YANN@Z'), (0x10007380, '?SetZone@EnvDate@@QAEXH@Z'),
                   (0x10007530, '?JulianDay@EnvDate@@QAENXZ'), (0x10007660, '?SunEquatorial@@YAXNPAN0@Z'),
                   (0x100078b0, '?HorizontalCoords@@YAXNMMNNPAM0@Z'), (0x10007ce0, '?MoonEquatorial@@YAXNPAN0@Z'),
                   (0x100062b0, '?GreenwichSiderealTime@@YANN@Z'), (0x100077c0, '?Nutation@@YAXNPAN0@Z')]
TIME_OK = [_envtime(1000.0, 990.0, 60.0, 5.0), _envtime(1000.0, 1000.0, 60.0, 5.0), _envtime(86399.0, 86000.0, 60.0, 5.0),
           _envtime(1000.0, 600.0, 60.0, 0.5), _envtime(40000.0, 100.0, 60.0, 1.0)]


def _time_trigger():
    this = obj(0)
    last = lambda r: struct.unpack('<f', written(r, this + 0x7c) or b'\0\0\0\0')[0]     # noqa: E731
    tm = lambda r: struct.unpack('<f', written(r, this + 0x08) or b'\0\0\0\0')[0]       # noqa: E731
    return [('UpdateTime 0 (a zero update period): returns, m_fLastUpdate = m_fTime + 1 (1.4b loops for ever)',
             *_envtime(1000.0, 900.0, 0.0, 5.0), lambda rn, ro: returned(rn) and last(rn) == tm(rn) + 1.0),
            ('UpdateTime -5: returns, m_fLastUpdate = m_fTime + 1', *_envtime(1000.0, 900.0, -5.0, 5.0),
             lambda rn, ro: returned(rn) and last(rn) == tm(rn) + 1.0),
            ('UpdateTime 1e-6 at m_fTime 80000 (below half an ulp): returns, m_fLastUpdate = m_fTime + 1',
             *_envtime(80000.0, 79000.0, 1e-6, 5.0), lambda rn, ro: returned(rn) and last(rn) == tm(rn) + 1.0)]


CASES += [
    {'name': 'SEnvMgr::UpdateTime', 'image': 'envsim', 'ova': 0x10008920, 'sym': '?UpdateTime@SEnvMgr@@QAE_NM@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['GC-08'], 'entry': 'GC-08', 'off': a_normal(TIME_OK),
     'follow': ENV_TIME_FOLLOW, 'trigger': lambda pair, f: a_trigger(_time_trigger())(pair, f),
     'fix_spec': 'trigger: UpdateTime 0, negative or below half an ulp of the time ends the catch-up loop with '
                 'm_fLastUpdate = m_fTime + 1 (1.4b loops for ever)'},
]


# =========================================================================== code objects (fake methods run for real)
def _vt(at, methods):
    """A vtable at `at` whose slot i points to methods[i] (x86 bytes) placed at at + 0x100 + 0x40 i; returns
    (overlays, code range for pair.follow_code)."""
    ov, tab = {}, b''
    for i, code in enumerate(methods):
        m = at + 0x100 + 0x40 * i
        tab += P(m)
        if code:
            ov[m] = code
    ov[at] = tab
    return ov, (at + 0x100, at + 0x100 + 0x40 * len(methods))


def fld_ret(addr, pop=0):
    """fld dword [addr]; ret (pop)"""
    return b'\xd9\x05' + P(addr) + (b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3')


def eax_ret(v, pop=0):
    return b'\xb8' + P(v) + (b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3')


def copy3_ret(src, pop):
    """the first stack argument is a float[3]: copy 3 floats from src there; ret pop"""
    c = b'\x8b\x44\x24\x04'                         # mov eax, [esp+4]
    for k in range(3):
        c += b'\x8b\x15' + P(src + 4 * k)           # mov edx, [src + 4k]
        c += b'\x89\x50' + bytes([4 * k])           # mov [eax + 4k], edx
    return c + b'\xc2' + struct.pack('<H', pop)


RET8 = b'\xc2\x08\x00'


# =========================================================================== CameraBehavior.act: CFollowPath::ActionMove (GD-04)
def _fpath(tan, dt, t=0.2, speed=10.0):
    """CFollowPath::ActionMove(dt, bz, next, pos): m_pWP +0x94, m_fT +0x98, m_fWait +0x9C, m_bFrozen +0xA0.  The
    waypoint obj(1) (IBezierWP: GetSpeed 0, GetNext 4 -> NULL, GetBezier 6 -> obj(2), GetWaitTime 8 -> 0,
    GetEventCount 13 -> 0) is also `next`; the curve obj(2) (sBezier: GetPoint 1 writes nothing, GetTangent 2
    copies the tangent from obj(9)).  The fake methods are code run on both sides."""
    this, wp, bz, data = obj(0), obj(1), obj(2), obj(9)
    wm = [fld_ret(data + 0x10), RET8[:1], None, None, eax_ret(0), None, eax_ret(bz), None, fld_ret(data + 0x14),
          None, None, None, None, eax_ret(0), RET8[:1] + b'\x04\x00', RET8[:1] + b'\x04\x00']
    wm[14] = b'\xd9\xee\xc2\x04\x00'        # GetEventCoef(i): fldz; ret 4
    wm[15] = eax_ret(data + 0x20, 4)        # GetEventName(i)
    wov, wcode = _vt(obj(4), [m or b'\xc3' for m in wm])
    bov, bcode = _vt(obj(5), [RET8 + b'\x00', RET8, copy3_ret(data, 8)])
    bov[obj(5) + 0x100] = b'\xc2\x10\x00'   # Init(p0, p1, t0, t1)
    ov = {this + 0x94: P(wp) + fbytes(t, 0.0) + bytes(4), wp: P(obj(4)), bz: P(obj(5)),
          data: fbytes(*tan) + bytes(4) + fbytes(speed, 0.0) + bytes(8) + b'ev\0\0', obj(3): fbytes(0, 0, 0)}
    ov.update(wov)
    ov.update(bov)
    return regs(ecx=this), args(f32_(dt), bz, wp, obj(3)), ov, [wcode, bcode]


FPATH_OK = [((1.0, 2.0, 2.0), 0.5), ((0.0, 0.0, 3.0), 0.1), ((1e-3, 0.0, 0.0), 0.01), ((5.0, 0.0, 0.0), 10.0),
            ((0.3, 0.4, 0.0), 2.0)]


def _fpath_off(pair):
    out = []
    for tan, dt in FPATH_OK:
        rg, a, ov, code = _fpath(tan, dt)
        pair.follow_code(code)
        out.append((rg, a, ov))
    return out


def _fpath_trigger(pair, f):
    import math
    out = []
    for tan, desc in (((0.0, 0.0, 0.0), 'a zero tangent (two waypoints at one place)'),
                      ((float('nan'), 0.0, 0.0), 'a NaN tangent')):
        rg, a, ov, code = _fpath(tan, 0.5)
        pair.follow_code(code)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        t_n = written(rn, obj(0) + 0x98)
        t_o = written(ro, obj(0) + 0x98)
        fin = lambda b: b is not None and math.isfinite(struct.unpack('<f', b)[0])     # noqa: E731
        out.append(('%s: the step uses length 1e-6, m_fT stays finite (1.4b: %s)' % (
            desc, 'finite' if fin(t_o) else 'not finite / %s' % ro['outcome']), returned(rn) and fin(t_n)))
    return out


CASES += [
    {'name': 'CFollowPath::ActionMove', 'image': 'camerabehavior', 'ova': 0x10005be0,
     'sym': '?ActionMove@CFollowPath@@QAEXMPAUsBezier@@PAVIBezierWP@@AAY02M@Z', 'ret': 'void', 'switches': [],
     'fixes': ['GD-04'], 'entry': 'GD-04', 'off': _fpath_off, 'trigger': _fpath_trigger,
     'fix_spec': 'trigger: a zero or NaN tangent length is replaced by 1e-6: m_fT stays finite (1.4b: inf / NaN)'},
]
