r"""t7cases_fixa_gcd.py: emulator cases of fix_a's GC (EnvSim / SH3Controllers), GD (camera, Menu) and COL-29 entries
(status/fixes.tsv), loaded by t7cases_fixa.py and run by run_t7_fixa.py (run_t7.py's method)."""
import os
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


# =========================================================================== EnvSim.act: the copy constructors (GC-12)
ENGALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _pattern(n, seed):
    return bytes(((i * 37 + seed) & 0x7f) | 1 for i in range(n))


# class: (Clone ova, our Clone, our copy constructor, [(offset, size) copied], [(offset, size) reset to 0],
#         {offset: bytes} of the source for every input (fields that must hold a fresh instance's values for the
#         normal inputs, or that would need more fakes: the EffectNames list, the textures))
CLONES = {
    'Sun': (0x10012090, [(0x40, 12), (0x54, 4)], [(0x4c, 1), (0x50, 4)], {}),
    'Moon': (0x10004e10, [(0x44, 4)], [(0x40, 1)], {}),
    'DisableTransparentSorting': (0x100023a0, [], [(0x40, 1)], {}),
    'Sky': (0x10011c00, [(0x40, 8), (0x4c, 0x40)], [], {0x48: b'\0', 0x8c: bytes(8)}),
    'ShipWakeRender': (0x100118f0, [(0x40, 0x50), (0xa0, 4)], [(0xa4, 1)], {0x90: bytes(16)}),
    'Rain': (0x10005970, [(0x40, 0x44), (0xfa84, 0x2c), (0xfab4, 0x18)], [(0xfab0, 1)], {}),
    'Flash': (0x10003580, [(0x40, 4), (0x4c, 0x15)], [(0x44, 8), (0x61, 1), (0x64, 4)], {0x44: bytes(8)}),
}


def _clone_io(cls, fresh):
    """Clone(): this obj(0) the source, EngAlloc answers obj(1) (the copy).  fresh: the source holds a fresh
    instance's reset values and the copy already holds the source's bytes (our copies are then no-ops: the
    normal input for Enabled=1); else the copy is the generated memory."""
    _, cp, zero, extra = CLONES[cls]
    src = obj(0)
    ov = {}
    for o, n in cp:
        ov[src + o] = _pattern(n, o & 0xff)
    for o, n in zero:
        ov[src + o] = bytes(n) if fresh else b'\x5a' * n
    for o, b in extra.items():
        ov[src + o] = b
    if fresh:
        for a, b in list(ov.items()):
            ov[a - src + obj(1)] = b
    return regs(ecx=src), [0] * 12, ov, {ENGALLOC: obj(1)}


def _mem(r, ov, lo, hi):
    """The bytes of [lo, hi) after a run: its writes over the input overlays (None where neither set a byte)."""
    out = []
    for a in range(lo, hi):
        if a in r['writes']:
            out.append(r['writes'][a])
        else:
            out.append(next((b[a - at] for at, b in ov.items() if at <= a < at + len(b)), None))
    return out


def _clone_end(cls):
    _, cp, zero, _ = CLONES[cls]
    return max([o + n for o, n in cp + zero] + [0x44])


def _clone_trigger(cls):
    def run(pair, f):
        import emucheck
        emucheck.INTRINSICS.pop(ENGALLOC, None)
        _, cp, zero, extra = CLONES[cls]
        end = _clone_end(cls)
        out = []
        emucheck.RET_OF.update({ENGALLOC: obj(1)})
        try:
            for fresh, enabled, desc in ((False, False, 'Enabled=0, a clone of a running instance'),
                                         (True, False, 'Enabled=0, a clone of a fresh instance'),
                                         (True, True, 'Enabled=1, a clone of a fresh instance')):
                rg, a, ov, _ = _clone_io(cls, fresh)
                ro = pair.run_orig(f, rg, a, ov)
                rn = pair.run_new(f, rg, a, ov, (), enabled)
                same = _mem(ro, ov, obj(1) + 4, obj(1) + end) == _mem(rn, ov, obj(1) + 4, obj(1) + end)
                out.append(('%s: the copy\'s members (past the vtable) as 1.4b leaves them' % desc,
                            returned(rn) and returned(ro) and rn['regs']['eax'] == obj(1) and same))
            rg, a, ov, _ = _clone_io(cls, False)
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), True)
        finally:
            emucheck.RET_OF.pop(ENGALLOC, None)
        ok_cp = all(written(rn, obj(1) + o, n) == _pattern(n, o & 0xff) for o, n in cp)
        ok_zero = all(written(rn, obj(1) + o, n) == bytes(n) for o, n in zero)
        orig_none = not any(obj(1) + 4 <= x < obj(1) + 0x10000 for x in ro['writes'])
        out.append(('Enabled=1, a clone of a running instance: the properties copied, the runtime members reset (1.4b: '
                    '%s)' % ('nothing written past the vtable' if orig_none else 'writes past the vtable'),
                    returned(rn) and rn['regs']['eax'] == obj(1) and ok_cp and ok_zero))
        return out
    return run


def _clone_case(cls):
    ova = CLONES[cls][0]
    sym = '?Clone@%s@@UAEPAUsRuntimeInstance@@XZ' % cls
    def null():
        import emucheck     # (a failed allocation, as an intrinsic: no call recorded, so the images' different
        emucheck.INTRINSICS[ENGALLOC] = b'\x31\xc0\xc3'     # __FILE__ / __LINE__ arguments are not compared; the
        return [(regs(ecx=obj(0)), [0] * 12, {})]             # trigger removes it)
    return {'name': '%s::Clone' % cls, 'image': 'envsim', 'ova': ova, 'sym': sym, 'ret': 'ptr', 'switches': [],
            'fixes': ['GC-12'], 'entry': 'GC-12', 'follow': [(None, '??0%s@@QAE@AAV0@@Z' % cls)],
            'off': null, 'trigger': _clone_trigger(cls),
            'partial': 'the off / normal comparison of the copy is in the trigger step, member bytes past the vtable '
                       '(the vtable pointer and the operator new __FILE__ / __LINE__ arguments differ between the '
                       'images: our Clone is out of line); the automatic off step runs a failed allocation only; '
                       'Clouds not run (its copy also creates a CloudsProgram vertex program)',
            'fix_spec': 'trigger: %s\'s clone copies the properties and resets the runtime members; with Enabled=0 '
                        'and for a fresh instance the copy\'s members equal 1.4b\'s' % cls}


CASES += [_clone_case(c) for c in CLONES]


# =========================================================================== allocating functions (Clone, CreateInstance)
ALLOC_CUR = obj(0x3f)
BUMP = (b'\xa1' + P(ALLOC_CUR) + b'\x8b\x4c\x24\x04' + b'\x83\xc1\x0f' + b'\x83\xe1\xf0' + b'\x01\x0d' + P(ALLOC_CUR) +
        b'\xc3')        # EngAlloc(size, file, line): a bump allocator from obj(1) (its cursor at ALLOC_CUR)


def _alloc_case(name, image, ova, sym, entry, follow, rg, argv, running, fresh, end, spec, spec_desc, partial='',
                skip=(), ignore=()):
    """A function that allocates its result with operator new (EngAlloc) and constructs it (a Clone or a
    CreateInstance whose constructor is inline in 1.4b and out of line in ours).  The images' vtable pointers and
    the __FILE__ / __LINE__ arguments of operator new differ, so the automatic off step runs a failed allocation;
    the trigger step compares the object's members past the vtable ([obj(1) + 4, obj(1) + end)) with 1.4b for
    `running` (Enabled=0) and `fresh` (Enabled=0 and 1) inputs, and checks spec [(offset, bytes or a callable on
    our run)] for `running` with Enabled=1.  EngAlloc is a bump allocator from obj(1) there."""
    def off():
        import emucheck
        emucheck.INTRINSICS[ENGALLOC] = b'\x31\xc0\xc3'
        return [(rg, argv, running)]

    def trig(pair, f):
        import emucheck
        emucheck.INTRINSICS[ENGALLOC] = BUMP
        out = []
        try:
            for ov, enabled, desc in ((running, False, 'Enabled=0, %s' % spec_desc[0]),
                                      (fresh, False, 'Enabled=0, %s' % spec_desc[1]),
                                      (fresh, True, 'Enabled=1, %s' % spec_desc[1])):
                ov = dict(ov)
                ov[ALLOC_CUR] = P(obj(1))
                ro = pair.run_orig(f, rg, argv, ov)
                rn = pair.run_new(f, rg, argv, ov, (), enabled)
                mo, mn = _mem(ro, ov, obj(1) + 4, obj(1) + end), _mem(rn, ov, obj(1) + 4, obj(1) + end)
                diff = ['%#x:%s/%s' % (4 + i, mo[i], mn[i]) for i in range(len(mo)) if mo[i] != mn[i] and not (enabled and 4 + i in skip) and 4 + i not in ignore]
                out.append(('%s: the new object\'s members (past the vtable) as 1.4b leaves them%s' % (
                    desc, (' (differ at %s)' % ' '.join(diff[:8])) if diff else ''),
                    returned(rn) and returned(ro) and rn['regs']['eax'] == obj(1) and not diff))
            ov = dict(running)
            ov[ALLOC_CUR] = P(obj(1))
            rn = pair.run_new(f, rg, argv, ov, (), True)
            bad = [hex(o) for o, want in spec if not (want(rn) if callable(want) else written(rn, obj(1) + o, len(want)) == want)]
            out.append(('Enabled=1, %s: %s%s' % (spec_desc[0], spec_desc[2], (' (wrong: %s)' % bad) if bad else ''),
                        returned(rn) and rn['regs']['eax'] == obj(1) and not bad))
        finally:
            emucheck.INTRINSICS.pop(ENGALLOC, None)
        return out

    return {'name': name, 'image': image, 'ova': ova, 'sym': sym, 'ret': 'ptr', 'switches': [], 'fixes': [entry],
            'entry': entry, 'follow': follow, 'off': off, 'trigger': trig,
            'partial': 'the off / normal comparison is in the trigger step (members past the vtable: the vtable '
                       'pointer and the operator new __FILE__ / __LINE__ arguments differ between the images); the '
                       'automatic off step runs a failed allocation' + (('; ' + partial) if partial else ''),
            'fix_spec': 'trigger: ' + spec_desc[2]}


# ---- SH3Controllers.act: RayTracedHalo (GC-03), ShiftTexture (GC-13)
def _rth_clone(fresh):
    src = obj(0)
    ov = {src + 0x40: P(obj(7)) + bytes([1, 1, 0, 0]) + P(5) + bytes([1, 0, 0, 0]) + P(9) + P(obj(8))}
    if fresh:
        ov[obj(1) + 0x40] = bytes(4)
        ov[obj(1) + 0x48] = bytes(12)
        ov[obj(1) + 0x54] = P(obj(8))
    return ov


def _rth_new(fresh):
    return {obj(1) + 0x40: bytes(4), obj(1) + 0x50: bytes(4)} if fresh else {}


def _st_clone(unit):
    return {obj(0) + 0x40: P(unit) + fbytes(0.2, 0.5, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0)}


CASES += [
    _alloc_case('RayTracedHalo::Clone', 'sh3controllers', 0x1000d440, '?Clone@RayTracedHalo@@UAEPAUsRuntimeInstance@@XZ',
                'GC-03', [(None, '??0RayTracedHalo@@QAE@AAV0@@Z')], regs(ecx=obj(0)), [0] * 12, _rth_clone(False),
                _rth_clone(True), 0x58,
                [(0x40, bytes(4)), (0x44, b'\x01\x00'), (0x48, bytes(4)), (0x4c, b'\x00'), (0x50, bytes(4)),
                 (0x54, P(obj(8)))],
                ('a clone of a running halo', 'a clone into zeroed runtime members',
                 'the copy constructor zeroes m_pLight / m_n48 / m_b4C / m_n50 and copies m_bHalo, m_pSea')),
    _alloc_case('RayTracedHaloClass::CreateInstance', 'sh3controllers', 0x1000d480,
                '?CreateInstance@RayTracedHaloClass@@UAEPAUsRuntimeInstance@@PAPAU2@II@Z', 'GC-03',
                [(0x1000d310, '??0RayTracedHalo@@QAE@PAPAUsRuntimeInstance@@I@Z')], regs(ecx=obj(0)), args(obj(2), 0, 0),
                _rth_new(False), _rth_new(True), 0x58, [(0x40, bytes(4)), (0x50, bytes(4))],
                ('a new halo in used memory', 'a new halo in zeroed memory',
                 'the constructor zeroes m_pLight and m_n50 (BeforeRender tests m_pLight before the first Action)')),
    _alloc_case('ShiftTexture::Clone', 'sh3controllers', 0x10010e50, '?Clone@ShiftTexture@@UAEPAUsRuntimeInstance@@XZ',
                'GC-13', [(None, '??0ShiftTexture@@QAE@AAV0@@Z')], regs(ecx=obj(0)), [0] * 12, _st_clone(2),
                _st_clone(0), 0x64, [(0x40, P(2)), (0x44, fbytes(0.2, 0.5, 0.0)), (0x50, bytes(0x14))],
                ('a clone of a ShiftTexture on texture unit 2', 'a clone of one on unit 0',
                 'the copy keeps TexUnit (2; 1.4b resets it to 0)')),
]


# ---- CameraBehavior.act: CReportCamera (GD-05)
RC_NAME = b'EscapeNow\0'


def _rc_src():
    s = obj(0)
    return {s + 0x40: bytes([1, 0, 0, 0]) + P(7) + bytes([1, 0, 0, 0]) + P(0x41) + fbytes(3.0, 2.0, 0.5) +
            P(s + 0x200) + P(9) + P(obj(7)) + bytes([1, 0, 0, 0]),
            s + 0xa0: fbytes(4.0) + P(obj(8)) + P(obj(9)), s + 0x200: RC_NAME}


def _rc_fresh():
    ov = _rc_src()
    ov[obj(1) + 0x40] = bytes(8) + bytes([1, 0, 0, 0]) + P(0x41) + fbytes(3.0, 2.0, 0.5) + bytes(4) + bytes(4) + \
        bytes(4) + bytes(4)
    ov[obj(1) + 0xa0] = bytes(4) + P(obj(8)) + P(obj(9))
    return ov


def _rc_name(rn):
    p = int.from_bytes(written(rn, obj(1) + 0x5c, 4) or b'\0' * 4, 'little')
    return p not in (0, obj(0) + 0x200) and written(rn, p, len(RC_NAME)) == RC_NAME


def _rc_mat(rn):
    p = int.from_bytes(written(rn, obj(1) + 0x64, 4) or b'\0' * 4, 'little')
    return p not in (0, obj(7))


CASES += [
    _alloc_case('CReportCamera::Clone', 'camerabehavior', 0x10008a30, '?Clone@CReportCamera@@UAEPAUsRuntimeInstance@@XZ',
                'GD-05', [(None, '??0CReportCamera@@QAE@AAV0@@Z')], regs(ecx=obj(0)), [0] * 12, _rc_src(), _rc_fresh(),
                0xac,
                [(0x40, b'\0'), (0x44, bytes(4)), (0x48, b'\x01'), (0x4c, P(0x41) + fbytes(3.0, 2.0, 0.5)),
                 (0x60, bytes(4)), (0x68, b'\0'), (0xa0, bytes(4)), (0xa4, P(obj(8)) + P(obj(9))), (0x5c, _rc_name),
                 (0x64, _rc_mat)],
                ('a clone of a started report camera', 'a clone into memory holding the copy\'s values',
                 'the copy constructor copies the properties, owner and flags, makes its own material and its own '
                 'EscapeEventName string, and resets the runtime state'),
                partial='Enabled=1 fresh comparison skips m_szEscapeEvent / m_pMat (new allocations by design); '
                        'm_Tr.flag (+0x9c) not compared: 1.4b calls the Kernel import Transform3D::Transform3D(bool) '
                        '(stubbed here, writes nothing; the real one clears the flag), ours has its inline body',
                skip=set(range(0x5c, 0x60)) | set(range(0x64, 0x68)), ignore={0x9c}),
]


# =========================================================================== EnvSim.act: FastGenSpeedControl::Action (GC-05, GC-04)
VIR = 'imp:Kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z'
VIR_COPY = bytes.fromhex('8B442404' '8B4C240C' '8B11' '8910' '8B5104' '895004' '8B5108' '895008' 'C3')
# (VectorInverseRotate(v, m, w) with an identity rotation: v = w.  An intrinsic while the two FastGen cases run:
#  set by their off step, removed by their last step)
FG_FOLLOW = [(0x10004380, '?VectorLerp@@YAXAAY02M00M@Z')]
FG_GEN = [obj(4) + 0x200 * k for k in range(4)]


def _fg(kinds, n_saved, speed, dt=0.05, smin=2.0, srange=8.0):
    """FastGenSpeedControl obj(0) (initialised; m_fMax already Max - Min) on the object obj(1), whose render
    controllers are FG_GEN[k] for kinds[k]: 'f' a running fast generator, 's' a stopped one, 'o' another
    controller (fake vtables obj(5) / obj(6): IsKindOf 1 / 0); every generator moves forward at `speed` and the
    smoothed speed already equals it.  The saved parameters of slot k at obj(3): 10 (k + 1) + j."""
    ov = {obj(0) + 0x2c: P(obj(1)),
          obj(0) + 0x40: bytes([1, 0, 0, 0]) + fbytes(smin, srange) + P(n_saved) + P(obj(3)) +
          fbytes(1, 2, 3, 0.5, 0.25, 0.75, 0.1, 0.2, 0.3) + fbytes(-1, -2, -3) + fbytes(speed, 0.0),
          obj(1) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1),
          obj(1) + 0xa0: P(FG_GEN[0] if kinds else 0),
          obj(3): fbytes(*[10 * (k + 1) + j for k in range(4) for j in range(9)])}
    for k, c in enumerate(kinds):
        g = FG_GEN[k]
        ov[g] = P(obj(6) if c == 'o' else obj(5)) + P(FG_GEN[k + 1] if k + 1 < len(kinds) else 0)
        ov[g + 0x40] = bytes(4) + fbytes(*[0.5] * 13)
        ov[g + 0x8c] = bytes([0, 1 if c == 's' else 0, 0, 0])
        ov[g + 0xc0] = fbytes(0.0, 0.0, speed)
    fov, fcode = _vt(obj(5), [b'\xc3', b'\xc3', eax_ret(1, 4)])
    oov, ocode = _vt(obj(6), [b'\xc3', b'\xc3', eax_ret(0, 4)])
    ov.update(fov)
    ov.update(oov)
    return regs(ecx=obj(0)), args(f32_(dt)), ov, [fcode, ocode]


FG_NORMAL = [('fff', 3, 6.0), ('fof', 2, 1.0), ('ff', 2, 20.0), ('ss', 2, 6.0), ('ffs', 3, 6.0), ('fff', 3, 0.0),
             ('', 1, 6.0), ('fo', 1, 9.0)]
FG_STOPPED = [('fsf', 3, 6.0), ('sff', 3, 9.0)]


def _fg_cases(pair, specs, extra=None):
    import emucheck
    emucheck.INTRINSICS[VIR] = VIR_COPY
    out = []
    for kinds, n, speed in specs:
        rg, a, ov, code = _fg(kinds, n, speed)
        pair.follow_code(code)
        out.append((rg, a, ov))
    rg, a, ov, code = _fg('ff', 2, 6.0, dt=0.0)
    out.append((rg, a, ov))
    return out


def _f32at(r, addr):
    b = written(r, addr)
    return struct.unpack('<f', b)[0] if b else None


def _fg_trigger(pair, f):
    import emucheck
    out = []
    try:
        for kinds, speed, last, desc in (('fsf', 6.0, 2, 'running, stopped, running'),
                                         ('sff', 9.0, 2, 'stopped, running, running')):
            rg, a, ov, code = _fg(kinds, 3, speed)
            pair.follow_code(code)
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), True)
            t = min(1.0, (speed - 2.0) / 6.0)
            want = (10 * (last + 1) - 1.0) * t + 1.0       # saved[last].velocity lerped from MinParameters' 1
            wind = (10 * (last + 1) + 6 - 0.1) * t + 0.1      # wind[0] from MinParameters' wind (slot != 1)
            got, gw = _f32at(rn, FG_GEN[2] + 0x4c), _f32at(rn, FG_GEN[2] + 0x64)
            old = _f32at(ro, FG_GEN[2] + 0x4c)
            out.append(('%s: the third generator takes its own saved slot 2 (velocity %.3f, wind %.3f; 1.4b: %s)' % (
                desc, want, wind, ('%.3f, slot 1' % old) if old is not None else ro['outcome']),
                returned(rn) and got is not None and abs(got - want) < 1e-3 and gw is not None and abs(gw - wind) < 1e-3))
    finally:
        emucheck.INTRINSICS.pop(VIR, None)
    return out


def _fg_on(pair, f):
    import emucheck
    out = []
    try:
        for speed, want, old in ((6.0, 0.5, 4 / 6), (9.0, 0.875, 1.0), (10.0, 1.0, 1.0), (2.5, 0.0625, 0.5 / 6)):
            rg, a, ov, code = _fg('ff', 2, speed)
            pair.follow_code(code)
            rn = pair.run_new(f, rg, a, ov, ['FixSpraySpeedRamp'], True)
            ro = pair.run_orig(f, rg, a, ov)
            t, to = _f32at(rn, obj(0) + 0x88), _f32at(ro, obj(0) + 0x88)
            out.append(('Min 2, Max 10, speed %g: factor %.4f = (speed - Min) / (Max - Min) (1.4b: %.4f)' % (
                speed, want, to if to is not None else float('nan')),
                returned(rn) and t is not None and abs(t - want) < 1e-5 and to is not None and abs(to - old) < 1e-5))
    finally:
        emucheck.INTRINSICS.pop(VIR, None)
    return out


CASES += [
    {'name': 'FastGenSpeedControl::Action', 'image': 'envsim', 'ova': 0x10004670, 'sym': '?Action@FastGenSpeedControl@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GC-05'], 'entry': 'GC-05', 'follow': FG_FOLLOW,
     'off': lambda pair: _fg_cases(pair, FG_NORMAL + FG_STOPPED), 'normal': lambda pair: _fg_cases(pair, FG_NORMAL),
     'trigger': _fg_trigger,
     'fix_spec': 'trigger: a stopped fast generator keeps its saved slot: the generators after it take their own '
                 'saved parameters (1.4b: the next slot, and slot 1\'s LocalWind2)'},
    {'name': 'FastGenSpeedControl::Action (FixSpraySpeedRamp)', 'image': 'envsim', 'ova': 0x10004670,
     'sym': '?Action@FastGenSpeedControl@@UAEXM@Z', 'ret': 'void', 'switches': ['FixSpraySpeedRamp'], 'entry': 'GC-04', 'follow': FG_FOLLOW,
     'off': lambda pair: _fg_cases(pair, FG_NORMAL), 'on': _fg_on,
     'fix_spec': 'on: the spray / wake ramp is (speed - Min) / (Max - Min), full at the authored Max (1.4b: '
                 '/ (Max - 2 Min), full at Max - Min)'},
]


# =========================================================================== EnvSim.act: SEnvMgr's sky / weather updates (GC-07)
def _sun(alt, geom=True, sunobj=True):
    """SEnvMgr::UpdateSun: SEnvMgr obj(0) (m_fSunAltitude +0x80, m_pSunObj +0xDC, Over / Under / LightOverHorizon
    +0xEC, m_pSun / m_pSunLight / m_pSunReflection 0); the "Sun" object obj(1) (geometry +0x28 -> obj(2), world.t
    +0x90; the geometry's bboxMax +0x7C)."""
    ov = {obj(0) + 0x80: fbytes(alt), obj(0) + 0xdc: P(obj(1) if sunobj else 0),
          obj(0) + 0xec: fbytes(0.1, -0.2, 0.3), obj(0) + 0x380: bytes(4), obj(0) + 0x3a4: bytes(8),
          obj(1) + 0x28: P(obj(2) if geom else 0), obj(1) + 0x90: fbytes(0.0, -5.0, 0.0),
          obj(2) + 0x7c: fbytes(1.0, 8.0, 1.0)}
    return regs(ecx=obj(0)), [0] * 4, ov


def _moon(frac, geom=True, n=4, tc=True):
    """SEnvMgr::UpdateMoonPhase: m_fDayFraction +0xC0, m_pMoonObj +0xE0 -> obj(1) (geometry +0x28 -> obj(2):
    numTexCoords +0x30, texCoords +0x60 -> obj(3), a quad's 4 UVs)."""
    ov = {obj(0) + 0xc0: fbytes(frac), obj(0) + 0xe0: P(obj(1)), obj(1) + 0x28: P(obj(2) if geom else 0),
          obj(2) + 0x30: P(n), obj(2) + 0x60: P(obj(3) if tc else 0), obj(3): fbytes(0, 0, 1, 0, 1, 1, 0, 1)}
    return regs(ecx=obj(0)), [0] * 4, ov


SEA = obj(1) + 0x2a8 + 0xb4     # the game root's CWaterObject::m_sea (CSeaWaves)


def _waves(wind, clouds=True, dt=0.5):
    """SEnvMgr::UpdateWaves(dt): m_waves +0x1A4 (4 x 0x3C: wind speeds 0 / 10 / 20 / 30, Fresnel coefficient 2,
    4 large-wave harmonics, reflection intensity 3), m_fStartWindHeading / Speed +0x3C8, m_pClouds +0x388 ->
    obj(2), m_pRoot +0x394 -> obj(1) (the sea's m_cutoff +0x7C already 4: no Init).  Clouds: weather 1 -> 2
    half way, the scenes' Fresnel / reflection intensity."""
    w = b''
    for k in range(4):
        w += fbytes(10.0 * k, 1 + k, 2, 3, 4, 0.5 * k, 0.25, 0.75, 2.0) + P(4) + fbytes(0.5, 1.5, 3.0, 0.1, 0.2)
    ov = {obj(0) + 0x1a4: w, obj(0) + 0x3c8: fbytes(90.0, wind), obj(0) + 0x388: P(obj(2) if clouds else 0),
          obj(0) + 0x394: P(obj(1)), SEA + 0x7c: fbytes(4.0), SEA + 0x40: fbytes(0.0) * 8,
          obj(2) + 0x68: P(2), obj(2) + 0x80: P(1), obj(2) + 0x160: fbytes(0.5),
          obj(2) + 0x110: fbytes(0.1, 0.6, 1.1, 0.2, 0.7, 1.2, 0.3, 0.8, 1.3)}
    return regs(ecx=obj(0)), args(f32_(dt)), ov


def _wmsg(rain=True, clouds=True):
    """SEnvMgr::FillWeatherMsg(x, z, seed): m_pRoot +0x394 -> obj(1) (m_mission +0x7E4 -> obj(3)), m_pMsg +0x400
    -> obj(4), m_pRain +0x390 -> obj(5), m_pClouds +0x388 -> obj(2)."""
    ov = {obj(0) + 0x388: P(obj(2) if clouds else 0), obj(0) + 0x390: P(obj(5) if rain else 0),
          obj(0) + 0x394: P(obj(1)), obj(0) + 0x400: P(obj(4)), obj(1) + 0x7e4: P(obj(3))}
    return regs(ecx=obj(0)), args(0, 0x40590000, 0, 0x40490000, 77), ov


ENVUPD_FOLLOW = [(0x100021a0, '?GetWeather@Clouds@@QAEMXZ'), (0x100021f0, '?GetReflectionIntensity@Clouds@@QAEMXZ'),
                 (0x10002260, '?GetFresnel@Clouds@@QAEMXZ')]


def _noflt(desc, inp, check=None):
    """a trigger row: our run returns (and check(rn) holds); the 1.4b outcome reported"""
    def row(pair, f):
        rg, a, ov = inp
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        return ('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and (check is None or check(rn)))
    return row


def _rows(*rows):
    return lambda pair, f: [r(pair, f) for r in rows]


def _uv_untouched(rn):
    return not any(obj(3) + 0x10 <= a < obj(3) + 0x20 for a in rn['writes'])


CASES += [
    {'name': 'SEnvMgr::UpdateSun', 'image': 'envsim', 'ova': 0x10008b60, 'sym': '?UpdateSun@SEnvMgr@@QAE_NXZ',
     'ret': 'bool', 'switches': [], 'fixes': ['GC-07'], 'entry': 'GC-07',
     'off': lambda: [_sun(a) for a in (0.5, 0.2, 0.05, -0.1, -0.3)] + [_sun(0.5, sunobj=False)],
     'trigger': _rows(_noflt('a "Sun" object without geometry: returns false', _sun(0.5, geom=False),
                             lambda rn: rn['regs']['eax'] & 0xff == 0)),
     'fix_spec': 'trigger: a "Sun" object without geometry: UpdateSun returns false (1.4b: a NULL read)'},
    {'name': 'SEnvMgr::UpdateMoonPhase', 'image': 'envsim', 'ova': 0x10008eb0, 'sym': '?UpdateMoonPhase@SEnvMgr@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['GC-07'], 'entry': 'GC-07',
     'own_reads': [(obj(2) + 0x30, obj(2) + 0x34)],      # (the fix's numTexCoords test)
     'off': lambda: [_moon(x) for x in (0.0, 0.2, 0.5, 0.7, 0.99)] + [_moon(0.3, n=6)],
     'normal': lambda: [_moon(x) for x in (0.0, 0.2, 0.5, 0.7, 0.99)] + [_moon(0.3, n=6)],
     'trigger': _rows(_noflt('a moon object without geometry: returns', _moon(0.3, geom=False)),
                      _noflt('a moon geometry without texture coordinates: returns', _moon(0.3, tc=False)),
                      _noflt('a moon geometry with 2 texture coordinates: returns, nothing written past them',
                             _moon(0.3, n=2), _uv_untouched)),
     'fix_spec': 'trigger: a moon object without geometry, without texture coordinates or with fewer than 4: '
                 'UpdateMoonPhase returns (1.4b: NULL reads, writes past the UVs)'},
    {'name': 'SEnvMgr::UpdateWaves', 'image': 'envsim', 'ova': 0x10009150, 'sym': '?UpdateWaves@SEnvMgr@@QAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GC-07'], 'entry': 'GC-07', 'follow': ENVUPD_FOLLOW,
     'off': lambda: [_waves(w) for w in (0.0, 5.0, 15.0, 27.0, 40.0)],
     'trigger': _rows(_noflt('no Clouds child: the Fresnel and reflection intensity factors are 1.0',
                             _waves(15.0, clouds=False),
                             lambda rn: written(rn, SEA + 0x50) == fbytes(2.0) and written(rn, SEA + 0x60) == fbytes(3.0))),
     'fix_spec': 'trigger: without a Clouds child UpdateWaves uses 1.0 for the clouds\' Fresnel / reflection '
                 'intensity (1.4b: a NULL read)'},
    {'name': 'SEnvMgr::FillWeatherMsg', 'image': 'envsim', 'ova': 0x100095a0, 'sym': '?FillWeatherMsg@SEnvMgr@@QAEXNNI@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GC-07'], 'entry': 'GC-07',
     'off': lambda: [_wmsg()],
     'trigger': _rows(_noflt('no Rain child: the rain fields skipped', _wmsg(rain=False)),
                      _noflt('no Clouds child: the clouds fields skipped', _wmsg(clouds=False)),
                      _noflt('neither', _wmsg(False, False))),
     'fix_spec': 'trigger: without a Rain / Clouds child FillWeatherMsg skips their fields (1.4b: NULL reads)'},
]


# =========================================================================== EnvSim.act: Sky::BeforeRender (GC-10)
def _sky(w, h, tex=True, init=True):
    """Sky obj(0) (target +0x2C -> obj(1), m_fAlpha / m_pOwner / m_bInit / m_fBlend / m_nTile0 / m_nTile1 +0x40,
    m_pTexture / m_pReflTexture +0x8C) drawn by a camera obj(5) that is not sCamera::camlist (a reflection: no
    owner Message, texture 1); the object's geometry obj(2) -> materials obj(3) -> material obj(6); the atlas
    obj(4) (width +0x28, height +0x2C)."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: fbytes(0.8) + P(obj(7)) + bytes([1 if init else 0, 0, 0, 0]) +
          fbytes(0.25) + P(5) + P(6), obj(0) + 0x8c: P(obj(8)) + P(obj(4) if tex else 0),
          obj(1) + 0x28: P(obj(2)), obj(2) + 0x5c: P(obj(3)), obj(3): P(obj(6)), obj(4) + 0x28: P(w) + P(h)}
    return regs(ecx=obj(0)), args(obj(5), 0, 1), ov


def _sky_same(w, h):
    def row(pair, f):
        rg, a, ov = _sky(w, h)
        res = []
        for en in (False, True):
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), en)
            res.append(returned(rn) and returned(ro) and rn['regs']['eax'] & 0xff == ro['regs']['eax'] & 0xff == 1 and
                       written(rn, obj(6) + 0x50, 8) == written(ro, obj(6) + 0x50, 8) == P(obj(4)) * 2)
        return ('a %d x %d atlas, Enabled=0 and 1: returns true with the reflection texture on stages 0 and 1, as 1.4b'
                % (w, h), all(res))
    return row


CASES += [
    {'name': 'Sky::BeforeRender', 'image': 'envsim', 'ova': 0x10011d50,
     'sym': '?BeforeRender@Sky@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['GC-10'], 'entry': 'GC-10',
     'off': lambda: [_sky(512, 512, init=False)],
     'trigger': _rows(*[_sky_same(w, h) for w, h in ((512, 512), (1024, 256), (128, 128), (256, 1))], *[_noflt('%s: returns false' % d, i, lambda rn: rn['regs']['eax'] & 0xff == 0) for d, i in (
         ('no reflection texture', _sky(0, 0, tex=False)), ('a 64 px wide atlas', _sky(64, 512)),
         ('a 0 px wide atlas', _sky(0, 512)), ('a 0 px high atlas', _sky(512, 0)))]),
     'partial': 'the drawing path (an initialised sky) is compared in the trigger step (return value, the '
                'material\'s textures), not by the off step: 1.4b calls the Kernel import Transform3D::Transform3D(true), '
                'ours its inline body (the import Init): a different call list, both stubs here',
     'fix_spec': 'trigger: a missing atlas, one narrower than 128 px or 0 px high: BeforeRender returns false '
                 '(the sky not drawn by that camera; 1.4b: a NULL read / an integer divide by zero)'},
]


# =========================================================================== CameraBehavior.act: one-function guards (GD-06, GD-10, GD-14, GD-16)
FP_EVENT = 0xC1525E07


def _rcmsg(name, ev=b'Escape\0'):
    """CReportCamera::Message(FOLLOWPATH_EVENT, event name obj(2), path): m_szEscapeEvent +0x5C -> obj(1)."""
    ov = {obj(0) + 0x5c: P(obj(1) if name is not None else 0), obj(2): ev}
    if name is not None:
        ov[obj(1)] = name
    return regs(ecx=obj(0)), args(FP_EVENT, obj(2), obj(3)), ov


def _sph(parent=True, geom=True):
    """CSphericalMove::Action(dt): the target obj(1) (+0x2C of the controller): parent +0x2C -> obj(2) (geometry
    +0x28)."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(1) + 0x2c: P(obj(2) if parent else 0), obj(2) + 0x28: P(obj(3) if geom else 0),
          obj(1) + 0x38: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 2, 3) + bytes(4)}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov


def _opt(zoom):
    """COptical::Message(0xCE48E01F, zoom): m_fZoom +0x4C."""
    return regs(ecx=obj(0)), args(0xCE48E01F, f32_(zoom), 0), {obj(0) + 0x4c: fbytes(3.0)}


def _fm(geom=True):
    """CFreeMove::Initialize: m_pRef +0x9C -> obj(1) (geometry +0x28 -> obj(2): bboxMax[1] +0x80 = 4; world.t
    (2, 10, 3)); the target obj(3) without parent."""
    ov = {obj(0) + 0x2c: P(obj(3)), obj(0) + 0x9c: P(obj(1)), obj(1) + 0x28: P(obj(2) if geom else 0),
          obj(1) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 2, 10, 3), obj(2) + 0x80: fbytes(4.0), obj(3) + 0x2c: P(0)}
    return regs(ecx=obj(0)), [0] * 4, ov


def _f32w(rn, addr, want):
    return written(rn, addr) == fbytes(want)


CASES += [
    {'name': 'CReportCamera::Message', 'image': 'camerabehavior', 'ova': 0x10008830, 'sym': '?Message@CReportCamera@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['GD-06'], 'entry': 'GD-06',
     'off': lambda: [_rcmsg(b'Escape\0'), _rcmsg(b'Other\0'), _rcmsg(b'\0'), _rcmsg(b'Escape\0', b'\0')],
     'trigger': _rows(_noflt('no EscapeEventName: no strcmp, returns 1, no escape', _rcmsg(None),
                             lambda rn: rn['regs']['eax'] == 1 and not rn['calls'])),
     'fix_spec': 'trigger: a report camera without EscapeEventName: the follow-path event is not compared (1.4b: '
                 'strcmp(NULL))'},
    {'name': 'CSphericalMove::Action', 'image': 'camerabehavior', 'ova': 0x1000a6a0, 'sym': '?Action@CSphericalMove@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-10'], 'entry': 'GD-10',
     'off': lambda: [_sph(), _sph(geom=False)],
     'trigger': _rows(_noflt('a camera object without parent: returns, nothing written', _sph(parent=False),
                             lambda rn: not rn['writes'] and not rn['calls'])),
     'fix_spec': 'trigger: a spherical camera whose object has no parent returns (1.4b: NULL->geometry)'},
    {'name': 'COptical::Message', 'image': 'camerabehavior', 'ova': 0x100081f0, 'sym': '?Message@COptical@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['GD-14'], 'entry': 'GD-14',
     'off': lambda: [_opt(z) for z in (1.0, 2.5, 6.0, 0.25, 0.0, -2.0, float('nan'))],
     'normal': lambda: [_opt(z) for z in (1.0, 2.5, 6.0, 0.25, 1e-6)],
     'trigger': _rows(*[_noflt('zoom %s: m_fZoom = 1.0' % z, _opt(z), lambda rn: _f32w(rn, obj(0) + 0x4c, 1.0))
                        for z in (0.0, -2.0, float('nan'))]),
     'fix_spec': 'trigger: a zoom message with 0, a negative value or NaN sets zoom 1.0 (1.4b: the value as sent)'},
    {'name': 'CFreeMove::Initialize', 'image': 'camerabehavior', 'ova': 0x10006e70, 'sym': '?Initialize@CFreeMove@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['GD-16'], 'entry': 'GD-16',
     'off': lambda: [_fm()],
     'trigger': _rows(_noflt('a reference object without geometry: height term 0, m_vPos[1] = 10 + 0.3',
                             _fm(geom=False), lambda rn: _f32w(rn, obj(0) + 0x88, 10.3))),
     'fix_spec': 'trigger: a free camera reference without geometry: the bounding-box height counts 0 (1.4b: '
                 'NULL->geometry)'},
]


# =========================================================================== CameraBehavior.act: sAutoPointer-followed senders / targets (GD-07, GD-24)
MARK = obj(9)
MARK_RET4 = b'\xc7\x05' + P(MARK) + P(1) + b'\xc2\x04\x00'     # mov dword [MARK], 1; ret 4
MARK_RET = b'\xc7\x05' + P(MARK) + P(1) + b'\xc3'


def _fpm(arg=b'On\0', live=True, mon=True):
    """CFPMFreezeAction / CFPMGoNowAction::Execute(owner, args): m_pMon +0x0C -> the monitor obj(1) (m_pFP +0x58
    -> obj(2), an IFollowPath whose Freeze / GoNow (code, vtable obj(4)) set MARK; m_FPRef +0x5C: its ref +0x84 ->
    the slot obj(3) = obj(2), or 0 once the sender was deleted)."""
    vov, code = _vt(obj(4), [MARK_RET4, MARK_RET, b'\xc2\x04\x00'])
    ov = {obj(0) + 0xc: P(obj(1) if mon else 0), obj(1) + 0x58: P(obj(2)), obj(1) + 0x84: P(obj(3)),
          obj(3): P(obj(2) if live else 0), obj(2): P(obj(4)), obj(5): arg, MARK: bytes(4)}
    ov.update(vov)
    return regs(ecx=obj(0)), args(obj(6), obj(5)), ov, [code]


def _fpm_in(spec):
    def run(pair):
        out = []
        for kw in spec:
            rg, a, ov, code = _fpm(**kw)
            pair.follow_code(code)
            out.append((rg, a, ov))
        return out
    return run


def _fpm_trig(pair, f):
    rg, a, ov, code = _fpm(live=False)
    pair.follow_code(code)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    called = lambda r: written(r, MARK) == P(1)      # noqa: E731
    return [('the sender was deleted (m_FPRef cleared): returns false, the path not called (1.4b: %s)' % (
        'called through the stale pointer' if called(ro) else ro['outcome']),
        returned(rn) and rn['regs']['eax'] & 0xff == 0 and not called(rn))]


def _rs(live=True, tgt=True):
    """CRotSpring::Action(dt): m_pTarget +0x78 -> obj(2); m_TargetRef's ref +0xB0 -> slot obj(3) (= obj(2), or 0
    once the target was deleted); the camera object obj(1) (target +0x2C, parent obj(5))."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: fbytes(20.0, 10.0), obj(0) + 0x78: P(obj(2) if tgt else 0) +
          fbytes(0, 0, 1), obj(0) + 0xb0: P(obj(3)), obj(3): P(obj(2) if live else 0),
          obj(1) + 0x2c: P(obj(5)), obj(1) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0),
          obj(2) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 0, 5), obj(5) + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1)}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov


def _assign_rows(msg_in, slot_desc, adj=0):
    """Message cases: Enabled=0 = 1.4b in the off step; here Enabled=1 calls sAutoPointer::Assign with the sender"""
    def run(pair, f):
        import emucheck
        emucheck.INTRINSICS.pop(ENGALLOC, None)
        out = []
        for p, desc in slot_desc:
            rg, a, ov = msg_in(p)
            rn = pair.run_new(f, rg, a, ov, (), True)
            hit = [c for c in rn['calls'] if any('Assign@sAutoPointer' in n for n in c['callee'])]
            want = p - adj if p else 0
            out.append(('Enabled=1, %s: sAutoPointer::Assign(%#x)' % (desc, want),
                        returned(rn) and len(hit) == 1 and hit[0]['args'][:1] == [want]))
        return out
    return run


def _fpm_msg(p):
    import emucheck
    emucheck.INTRINSICS[ENGALLOC] = BUMP        # (the images' __LINE__ arguments differ; removed by the trigger)
    return regs(ecx=obj(0)), args(FP_EVENT, obj(5), p), {obj(0) + 0x48: P(0), obj(5): b'ev\0', ALLOC_CUR: P(obj(7))}


def _rs_msg_off():
    return [(regs(ecx=obj(0)), args(0xCE48E008, obj(2), 0), {}), (regs(ecx=obj(0)), args(0, obj(2), 0), {})]


def _rs_msg_same(pair, f):
    """0xCE48E007 itself: 1.4b's SendToHierarchy builds its sweeper through the Kernel imports sVirtual::sVirtual /
    ~sVirtual, ours inline (no import calls): compared here on the members written, not the call list"""
    out = []
    for p in (obj(2), 0):
        rg, a, ov = _rs_msg(p)
        ro = pair.run_orig(f, rg, a, ov)
        ok = True
        for en in (False, True):
            rn = pair.run_new(f, rg, a, ov, (), en)
            ok = ok and returned(rn) and _mem(rn, ov, obj(0) + 0x40, obj(0) + 0x88) == _mem(ro, ov, obj(0) + 0x40, obj(0) + 0x88)
        out.append(('Enabled=0 and 1, target %#x: m_pTarget and the zeroed velocity as 1.4b' % p, ok))
    return out


def _rs_msg(p):
    return regs(ecx=obj(0)), args(0xCE48E007, p, 0), {obj(0) + 0x2c: P(obj(1))}


CASES += [
    {'name': 'CFPMFreezeAction::Execute', 'image': 'camerabehavior', 'ova': 0x10006230,
     'sym': '?Execute@CFPMFreezeAction@@UAE_NPAXPAD@Z', 'ret': 'bool', 'switches': [], 'fixes': ['GD-07'], 'entry': 'GD-07',
     'own_reads': [(obj(1) + 0x84, obj(1) + 0x88), (obj(3), obj(3) + 4)],     # (m_FPRef.Get())
     'off': _fpm_in([{}, {'arg': b'Off\0'}, {'mon': False}]), 'trigger': _fpm_trig,
     'fix_spec': 'trigger: Freeze after the sending FollowPath was deleted: not called (1.4b: through the stale '
                 'm_pFP)'},
    {'name': 'CFPMGoNowAction::Execute', 'image': 'camerabehavior', 'ova': 0x10006280,
     'sym': '?Execute@CFPMGoNowAction@@UAE_NPAXPAD@Z', 'ret': 'bool', 'switches': [], 'fixes': ['GD-07'], 'entry': 'GD-07',
     'own_reads': [(obj(1) + 0x84, obj(1) + 0x88), (obj(3), obj(3) + 4)],
     'off': _fpm_in([{}, {'mon': False}]), 'trigger': _fpm_trig,
     'fix_spec': 'trigger: GoNow after the sending FollowPath was deleted: not called (1.4b: through the stale m_pFP)'},
    {'name': 'CFollowPathMonitor::Message', 'image': 'camerabehavior', 'ova': 0x100063e0,
     'sym': '?Message@CFollowPathMonitor@@UAEHHII@Z', 'ret': 'int', 'switches': [], 'fixes': [], 'entry': 'GD-07',
     'off': lambda: [_fpm_msg(obj(2) + 0x40), _fpm_msg(0)],
     'trigger': _assign_rows(_fpm_msg, [(obj(2) + 0x40, 'an event from a FollowPath (its IFollowPath at +0x40)')], 0x40),
     'fix_spec': 'trigger: the event\'s sender is followed by m_FPRef (by design an extra Kernel call with the fixes '
                 'on: no Enabled=1 comparison)'},
    {'name': 'CRotSpring::Action', 'image': 'camerabehavior', 'ova': 0x1000ac90, 'sym': '?Action@CRotSpring@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-24'], 'entry': 'GD-24',
     'own_reads': [(obj(0) + 0xb0, obj(0) + 0xb4), (obj(3), obj(3) + 4)],
     'off': lambda: [_rs(), _rs(tgt=False)],
     'trigger': _rows(_noflt('the locked target was deleted (m_TargetRef cleared): returns, nothing written',
                             _rs(live=False), lambda rn: not rn['writes'] and not rn['calls'])),
     'fix_spec': 'trigger: a spring whose target was deleted while locked keeps the last view (1.4b: reads the '
                 'freed object)'},
    {'name': 'CRotSpring::Message', 'image': 'camerabehavior', 'ova': 0x1000ad70, 'sym': '?Message@CRotSpring@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': [], 'entry': 'GD-24',
     'off': _rs_msg_off,
     'trigger': lambda pair, f: _rs_msg_same(pair, f) + _assign_rows(_rs_msg, [(obj(2), 'a target'), (0, 'no target (unlinks)')])(pair, f),
     'fix_spec': 'trigger: m_TargetRef follows every 0xCE48E007 target (by design an extra Kernel call with the fixes '
                 'on: no Enabled=1 comparison)'},
]


# =========================================================================== CameraBehavior.act: CCommandForward::Message (GD-15)
SWEEP = 'Sweep@FullHSweep@utl@@'


def _cf(msg, cam=True, extra=None):
    """CCommandForward::Message(msg, 5, 6): m_Camera's ref (+0x44 + 0x28) -> the slot obj(1) = the virtual camera
    obj(2) (or 0)."""
    ov = {obj(0) + 0x6c: P(obj(1)), obj(1): P(obj(2) if cam else 0)}
    ov.update(extra or {})
    return regs(ecx=obj(0)), args(msg, 5, 6), ov


# 1.4b calls the Kernel imports sAutoPointer::Get and sVirtual::sVirtual / ~sVirtual (the sweeper), ours has
# their inline bodies: while this case runs they are intrinsics doing what Kernel's do (Get: *ref; the sVirtual
# constructor / destructor: nothing past the vtable), not recorded as calls, and the read comparison is off (the
# IAT slots read by 1.4b only); restored by the trigger step.
CF_INTR = {'imp:Kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ': bytes.fromhex('8B4128' '8B00' 'C3'),
           'imp:Kernel.dll!??0sVirtual@@QAE@XZ': bytes.fromhex('8BC1' 'C3'),
           'imp:Kernel.dll!??1sVirtual@@UAE@XZ': bytes.fromhex('C3')}


def _cf_off(specs):
    def run():
        import emucheck
        emucheck.INTRINSICS.update(CF_INTR)
        emucheck.SILENT.update(CF_INTR)
        emucheck.READS = False
        return [_cf(*s) for s in specs]
    return run


def _cf_restore():
    import emucheck
    for k in CF_INTR:
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)
    emucheck.READS = os.environ.get('EMUCHECK_READS', '1') != '0'


def _cf_trig(pair, f):
    try:
        return _cf_trig2(pair, f)
    finally:
        _cf_restore()


def _cf_trig2(pair, f):
    depth = pair.mem_operands('?Message@CCommandForward@@UAEHHII@Z')[1]     # (the function-local static s_nDepth)
    out = []
    for d, msg, ret, desc in ((8, 0xCE48E010, 1, 'the 9th nested forward'), (8, 0xCE48E01E, 0, 'the 9th nested 0xCE48E01E'),
                              (7, 0xCE48E010, 1, 'the 8th nested forward')):
        rg, a, ov = _cf(msg)
        pair.set_switches((), True)         # (Enabled=1, and the static preset in our image: run_new's steps)
        buf = bytearray(pair.new.image_bytes)
        buf[depth - pair.new.lo:depth - pair.new.lo + 4] = P(d)
        pair.new.image_bytes = bytes(buf)
        try:
            rn = pair._emulate(pair.new, f[2], f[3], rg, a, 1, 0, ov)
        finally:
            pair.new.image_bytes = pair.base_new
        swept = [c for c in rn['calls'] if any(SWEEP in n for n in c['callee'])]
        want = 0 if d >= 8 else 1
        out.append(('%s (depth %d): returns %d, %s' % (desc, d, ret, 'not forwarded' if not want else
                                                      'forwarded, the depth back to 7 after'),
                    returned(rn) and rn['regs']['eax'] == ret and len(swept) == want and
                    (d >= 8 or written(rn, depth) in (None, P(7)))))
    return out


CASES += [
    {'name': 'CCommandForward::Message', 'image': 'camerabehavior', 'ova': 0x10004130,
     'sym': '?Message@CCommandForward@@UAEHHII@Z', 'ret': 'int', 'switches': [], 'fixes': ['GD-15'], 'entry': 'GD-15',
     'own_zero_reads': True,
     'off': _cf_off([(0xCE48E010,), (0xCE48E01E,), (0xCE48E010, False), (0x1234,)]),
     'trigger': _cf_trig,
     'partial': 'the cycle itself needs camera objects whose CommandForward controllers forward to each other '
                '(Sweep is a Utils import, a stub here): the trigger presets the depth counter as the 9th nested call '
                'finds it',
     'fix_spec': 'trigger: at depth 8 the message is not forwarded (returns 1, 0 for 0xCE48E01E); below it is '
                 'forwarded once and the depth restored'},
]


# =========================================================================== CameraBehavior.act: ~CFollowPath (GD-01)
FP_THIS = 0x00200000 - 0x50     # (the two vtable pointers the destructor stores, +0 and +0x40, differ between the
#   images: they fall in the emulator's stack region, whose writes are not compared; the members from +0x50 on
#   are generated memory with the overlays)
MARK2 = obj(9) + 0x10


def _fpd(target=True, parent=True):
    """~CFollowPath: m_pTarget +0x90 -> obj(1) (vtable obj(4): DeleteMe, slot 10, sets MARK; parent +0x2C ->
    obj(2), vtable obj(5): RemoveChild(child, b, b), slot 12, stores the child in MARK2)."""
    tv, tcode = _vt(obj(4), [b'\xc3'] * 10 + [MARK_RET])
    pv, pcode = _vt(obj(5), [b'\xc3'] * 12 + [bytes.fromhex('8B442404') + b'\xa3' + P(MARK2) + b'\xc2\x0c\x00'])
    ov = {FP_THIS + 0x90: P(obj(1) if target else 0), obj(1): P(obj(4)), obj(1) + 0x2c: P(obj(2) if parent else 0),
          obj(2): P(obj(5)), MARK: bytes(4), MARK2: bytes(4)}
    ov.update(tv)
    ov.update(pv)
    return regs(ecx=FP_THIS), [0] * 4, ov, [tcode, pcode]


def _fpd_in(specs):
    def run(pair):
        out = []
        for kw in specs:
            rg, a, ov, code = _fpd(**kw)
            pair.follow_code(code)
            out.append((rg, a, ov))
        return out
    return run


def _fpd_trig(pair, f):
    rg, a, ov, code = _fpd()
    pair.follow_code(code)
    ro = pair.run_orig(f, rg, a, ov)
    rn = pair.run_new(f, rg, a, ov, (), True)
    return [('a target with a parent: the parent\'s RemoveChild(target) and the target\'s DeleteMe (1.4b: %s)' % (
        'RemoveChild not called' if written(ro, MARK2) is None else 'RemoveChild called'),
        returned(rn) and written(rn, MARK2) == P(obj(1)) and written(rn, MARK) == P(1))]


CASES += [
    {'name': 'CFollowPath::~CFollowPath', 'image': 'camerabehavior', 'ova': 0x10005490, 'sym': '??1CFollowPath@@UAE@XZ',
     'ret': 'void', 'switches': [], 'fixes': ['GD-01'], 'entry': 'GD-01',
     'own_reads': [(obj(1) + 0x2c, obj(1) + 0x30)],      # (the fix's parent test)
     'off': _fpd_in([{}, {'parent': False}, {'target': False}]),
     'normal': _fpd_in([{'parent': False}, {'target': False}]),
     'trigger': _fpd_trig,
     'fix_spec': 'trigger: the destroyed path\'s CameraTarget# is also removed from its parent (deferred '
                 'RemoveChild), so it is freed (1.4b: only DeleteMe, the parent keeps its reference)'},
]


# =========================================================================== CameraBehavior.act: CFollowPath::Initialize (GD-02)
FINDSUB = 'imp:Kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
FIRSTWP = '?GetFirstBezierWP@CFollowPath@@QAEPAVIBezierWP@@XZ'
FP_CTOR = '??0CFollowPath@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z'     # (stubs: they answer the bump allocator's
MM_CTOR = '??0CFollowPathMsgMonitor@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z'     # blocks, as this)


def _fpi(existing):
    """CFollowPath::Initialize with its CameraTarget# obj(1) already made (m_pTarget +0x90, m_szTarget +0x64 "T").
    FindSubObjectByID (a Kernel import) answers obj(5) when the target already has its FollowPath and monitor
    (existing), else 0; obj(5)'s vtable obj(6) and the monitor's vtable obj(8) are code (every slot returns
    4 / 8 / 12 bytes as needed: Action(dt) slot 9, Reset 11, Assign(t, a, b) 13); EngAlloc is a bump allocator
    from obj(7) (every 16 bytes there a vtable pointer obj(8): the constructors are stubs here); GetFirstBezierWP
    answers 0."""
    v6, c6 = _vt(obj(6), [b'\xc3'] * 9 + [b'\xc2\x04\x00', b'\xc3', b'\xc3', b'\xc3', b'\xc2\x0c\x00'])
    v8, c8 = _vt(obj(8), [b'\xc3'] * 9 + [b'\xc2\x04\x00', b'\xc3', b'\xc3', b'\xc3', b'\xc2\x0c\x00'])
    ov = {obj(0) + 0x2c: P(obj(2)), obj(0) + 0x44: b'S\0', obj(0) + 0x64: b'T\0', obj(0) + 0x88: P(obj(3)),
          obj(0) + 0x90: P(obj(1)), obj(5): P(obj(6)), obj(5) + 0x2c: P(obj(4)), ALLOC_CUR: P(obj(7)),
          obj(7): (P(obj(8)) + bytes(12)) * 0x40}
    ov.update(v6)
    ov.update(v8)
    return (regs(ecx=obj(0)), [0] * 4, ov, {FINDSUB: obj(5) if existing else 0, FIRSTWP: 0, FP_CTOR: obj(7),
                                            MM_CTOR: obj(7) + 0xb0}), [c6, c8]


def _fpi_off(pair):
    import emucheck
    emucheck.INTRINSICS[ENGALLOC] = BUMP
    out = []
    for ex in (False,):
        c, code = _fpi(ex)
        pair.follow_code(code)
        out.append(c)
    return out


def _fpi_normal(pair):
    import emucheck
    FPI_CASE['own_reads'] = _iat_reads(pair, '?EngAlloc@')     # (1.4b loads EngAlloc's IAT slot before the target test)
    emucheck.INTRINSICS[ENGALLOC] = BUMP
    (rg, a, ov, rets), code = _fpi(False)
    pair.follow_code(code)
    ov = dict(ov)
    ov[obj(0) + 0x64] = b'\0'
    ov[obj(0) + 0x90] = P(0)
    return [(rg, a, ov, {FIRSTWP: 0})]


def _fpi_trig(pair, f):
    import emucheck
    try:
        (rg, a, ov, rets), code = _fpi(False)
        pair.follow_code(code)
        emucheck.RET_OF.update(rets)
        rn1 = pair.run_new(f, rg, a, ov, (), True)
        ro1 = pair.run_orig(f, rg, a, ov)
        first = returned(rn1) and written(rn1, ALLOC_CUR) is not None and written(rn1, ALLOC_CUR) == written(ro1, ALLOC_CUR)
        emucheck.RET_OF.pop(FINDSUB, None)
        (rg, a, ov, rets), code = _fpi(True)
        pair.follow_code(code)
        emucheck.RET_OF.update(rets)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        ro0 = pair.run_new(f, rg, a, ov, (), False)
    finally:
        emucheck.RET_OF.pop(FINDSUB, None)
        for k in (FIRSTWP, FP_CTOR, MM_CTOR):
            emucheck.RET_OF.pop(k, None)
        emucheck.INTRINSICS.pop(ENGALLOC, None)
    allocs = lambda r: written(r, ALLOC_CUR) not in (None, P(obj(7)))     # noqa: E731 (the bump cursor moved)
    return [('Enabled=1, a target without FollowPath / monitor: both made (the same allocations as 1.4b)', first),
            ('the target already has its FollowPath and monitor: no second CFollowPathMsgMonitor (1.4b: %s; '
             'Enabled=0: %s)' % ('one more made' if allocs(ro) else 'none', 'one more made' if allocs(ro0) else 'none'),
             returned(rn) and not allocs(rn) and allocs(ro) and allocs(ro0))]


FPI_CASE = {}


def _iat_reads(pair, name):
    """[(lo, hi)] of both images' IAT slots of the import 'name' (own_reads: a slot loaded early by one side)"""
    out = [(a, a + 4) for a, n in pair.orig.pe.iat.items() if name in n]
    out += [(a, a + 4) for a, n in pair.new.pe.iat.items() if name in n]
    return out


CASES += [
    {'name': 'CFollowPath::Initialize', 'image': 'camerabehavior', 'ova': 0x10005880, 'sym': '?Initialize@CFollowPath@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['GD-02'], 'entry': 'GD-02',
     'off': _fpi_off, 'normal': _fpi_normal, 'trigger': _fpi_trig,
     'partial': 'Enabled=1 normal input: a path without Target_waypoint (no target, nothing looked up); with a '
                'target the fix adds one FindSubObjectByID lookup by design, so the trigger step checks that a '
                'target without monitor still gets exactly one (as 1.4b)',
     'fix_spec': 'trigger: re-initialising a path whose target already has a monitor makes no second one (1.4b: one '
                 'more CFollowPathMsgMonitor per Initialize)'},
]
FPI_CASE = CASES[-1]


# =========================================================================== CameraBehavior.act: CShocksCollision::Message (GD-09)
MARK2_RET4 = b'\xc7\x05' + P(MARK2) + P(1) + b'\xc2\x04\x00'


def _shk(msg, live=True, mgr=True):
    """CShocksCollision::Message(msg): vtable obj(3) (Reset slot 11, Stop 12: code); m_pMgr +0x88 -> obj(1)
    (Message slot 3 answers the listener registry obj(2): Register slot 1 sets MARK, Unregister slot 2 MARK2);
    m_MgrRef's ref +0xB4 -> slot obj(6) = obj(1), or 0 once the manager was deleted."""
    v3, c3 = _vt(obj(3), [b'\xc3'] * 13)
    v4, c4 = _vt(obj(4), [b'\xc3', b'\xc3', b'\xc3', eax_ret(obj(2), 0xc)])
    v5, c5 = _vt(obj(5), [b'\xc3', MARK_RET4, MARK2_RET4])
    ov = {obj(0): P(obj(3)), obj(0) + 0x88: P(obj(1) if mgr else 0), obj(0) + 0xb4: P(obj(6)),
          obj(6): P(obj(1) if live else 0), obj(1): P(obj(4)), obj(2): P(obj(5)), MARK: bytes(4), MARK2: bytes(4)}
    for v in (v3, v4, v5):
        ov.update(v)
    return regs(ecx=obj(0)), args(msg, 0, 0), ov, [c3, c4, c5]


def _shk_in(specs):
    def run(pair):
        out = []
        for sp in specs:
            rg, a, ov, code = _shk(*sp)
            pair.follow_code(code)
            out.append((rg, a, ov))
        return out
    return run


def _shk_trig(pair, f):
    out = []
    for msg, desc in ((0xCE48E005, 'start (0xCE48E005): no Register'), (0xCE48E004, 'stop (0xCE48E004): no Unregister')):
        rg, a, ov, code = _shk(msg, live=False)
        pair.follow_code(code)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        hit = lambda r: written(r, MARK) == P(1) or written(r, MARK2) == P(1)     # noqa: E731
        out.append(('the collision manager was deleted (m_MgrRef cleared), %s (1.4b: %s)' % (
            desc, 'called through the stale pointer' if hit(ro) else ro['outcome']), returned(rn) and not hit(rn)))
    return out


CASES += [
    {'name': 'CShocksCollision::Message', 'image': 'camerabehavior', 'ova': 0x10009c60,
     'sym': '?Message@CShocksCollision@@UAEHHII@Z', 'ret': 'int', 'switches': [], 'fixes': ['GD-09'], 'entry': 'GD-09',
     'own_reads': [(obj(0) + 0xb4, obj(0) + 0xb8), (obj(6), obj(6) + 4)],
     'off': _shk_in([(0xCE48E005,), (0xCE48E004,), (0xCE48E005, True, False), (0x1234,)]),
     'trigger': _shk_trig,
     'fix_spec': 'trigger: start / stop after the collision manager was deleted: its registry is not called (1.4b: '
                 'through the stale m_pMgr)'},
]


# =========================================================================== sh3.exe: CMapView (NavMap.cpp) drawing guards (GD-17, GD-19)
MAPBG = (0x554440, '?g_pMapBackground@@3PAPAUsMaterial@@A')     # sMaterial *g_pMapBackground[9]
MAT, NOTEX = obj(5), obj(9)     # a material with a 16 x 16 texture obj(6); one without texture


GCP = '?g_cp@@3UCommunityPatchOptions@@A'
TYCHO_SCALE = 0x400     # g_cp.tycho.mapScaleLineColors[4], mapScaleTextColors[4] (CommunityPatches.h)
SPRINTF = 'imp:msvcr71.dll!sprintf'
SPRINTF_0 = bytes.fromhex('8B442404' '66C7003000' '33C0' '40' 'C3')     # (writes "0": the images' "%d" addresses differ)


def _mapbg(pair, entries):
    """the image data: g_pMapBackground[i] = entries.get(i, MAT); ours only: the Tycho scale colours at their
    defaults (= 1.4b's constants; the emulator does not load the ini)"""
    return [(MAPBG[0], MAPBG[1], b''.join(P(entries.get(i, MAT)) for i in range(9))),
            (None, pair.new.by_name[GCP] + TYCHO_SCALE, P(0x11111177) * 2 + P(0x11111133) * 2 + P(0x222222ff) * 4)]


def _mapview(extra=None):
    """CMapView obj(0): vtable obj(3) (every slot code: fldz; ret 8, as MapToScreenX / Y(double)); screen rect
    (0, 600, 800, 0), map rect (0, 10000, 10000, 0), zoom 0 of the zoom list obj(7) = {1000}; the material MAT
    (textures[0] +0x50 -> obj(6): 16 x 16), NOTEX (textures[0] = 0)."""
    v3, c3 = _vt(obj(3), [b'\xd9\xee\xc2\x08\x00'] * 24)
    ov = {obj(0): P(obj(3)), obj(0) + 0x38: fbytes(0, 600, 800, 0, 0, 10000, 10000, 0),
          obj(0) + 0x68: P(0) + P(1) + P(obj(7)), obj(7): P(1000), MAT + 0x50: P(obj(6)), NOTEX + 0x50: P(0),
          obj(6) + 0x28: P(16) + P(16), obj(4): fbytes(1, 1, 1, 1), obj(4) + 0x10: fbytes(1, 0, 0)}
    ov.update(v3)
    ov.update(extra or {})
    return ov, [c3]


def _map_in(make):
    """make() -> [(args, extra overlays, bg entries)]: the off inputs (the data entries: the 5-tuple form)"""
    def run(pair):
        g = pair.new.by_name[GCP] + TYCHO_SCALE     # (the Tycho colours: read by ours only, 1.4b has immediates)
        for c in CASES:
            if c['name'].startswith('CMapView::'):
                c['own_reads'] = [(g, g + 0x20)]
        bg5 = pair.new.by_name[MAPBG[1]] + 0x14     # (DrawSymbol: ours loads g_pMapBackground[5] before the selection test)
        next(c for c in CASES if c['name'] == 'CMapView::DrawSymbol')['own_reads'] += [(bg5, bg5 + 4), (MAPBG[0] + 0x14, MAPBG[0] + 0x18)]
        out = []
        for a, extra, bg in make():
            ov, code = _mapview(extra)
            pair.follow_code(code)
            out.append((regs(ecx=obj(0)), a, ov, {}, _mapbg(pair, bg)))
        return out
    return run


def _map_trig(rows):
    """rows: [(desc, args, extra, bg, check(rn) or None)]: our run returns (and the check holds), 1.4b reported"""
    def run(pair, f):
        import emucheck
        emucheck.INTRINSICS.pop(SPRINTF, None)
        out = []
        for desc, a, extra, bg, check in rows:
            ov, code = _mapview(extra)
            pair.follow_code(code)
            pair.data = _mapbg(pair, bg)
            try:
                ro = pair.run_orig(f, regs(ecx=obj(0)), a, ov)
                rn = pair.run_new(f, regs(ecx=obj(0)), a, ov, (), True)
            finally:
                pair.data = ()
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and (check is None or check(rn))))
        return out
    return run


def _sprintf0():
    import emucheck     # (removed by the trigger step)
    emucheck.INTRINSICS[SPRINTF] = SPRINTF_0


def _ret0(rn):
    return rn['regs']['eax'] & 0xff == 0


def _nocalls(rn):
    return not rn['calls']


CAM = obj(2)
CASES += [
    {'name': 'CMapView::DrawMarker', 'image': 'sh3exe', 'ova': 0x004a4360, 'sym': '?DrawMarker@CMapView@@QAE_NPAUsCamera@@MMPAM_N@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['GD-19'], 'entry': 'GD-19',
     'off': _map_in(lambda: [(args(CAM, f32_(100), f32_(100), obj(4), 1), {}, {}),
                             (args(CAM, f32_(100), f32_(100), obj(4), 0), {}, {6: 0})]),
     'trigger': _map_trig([('no marker material: returns false, nothing drawn', args(CAM, f32_(100), f32_(100), obj(4), 1),
                            {}, {6: 0}, lambda rn: _ret0(rn) and _nocalls(rn)),
                           ('a marker material without texture: returns false', args(CAM, f32_(100), f32_(100), obj(4), 1),
                            {}, {6: NOTEX}, lambda rn: _ret0(rn) and _nocalls(rn))]),
     'fix_spec': 'trigger: the map marker without its material / texture is skipped (1.4b: a NULL read)'},
    {'name': 'CMapView::DrawScale', 'image': 'sh3exe', 'ova': 0x004a4480, 'sym': '?DrawScale@CMapView@@QAEXPAUsCamera@@J@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-19'], 'entry': 'GD-19',
     'off': _map_in(lambda: [(args(CAM, 1000), {}, {}), (args(CAM, 250), {}, {})]),
     'trigger': _map_trig([('no scale material: nothing drawn', args(CAM, 1000), {}, {3: 0}, _nocalls),
                           ('a scale material without texture: nothing drawn', args(CAM, 1000), {}, {3: NOTEX}, _nocalls)]),
     'fix_spec': 'trigger: the scale strips without their material / texture are skipped (1.4b: a NULL read)'},
    {'name': 'CMapView::DrawRuler', 'image': 'sh3exe', 'ova': 0x004a5f20, 'sym': '?DrawRuler@CMapView@@QAEXPAUsCamera@@JH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-19'], 'entry': 'GD-19',
     'off': _map_in(lambda: _sprintf0() or [(args(CAM, 500, 4), {}, {}), (args(CAM, 5000, 3), {}, {})]),
     'trigger': _map_trig([('no ruler material: nothing drawn', args(CAM, 500, 4), {}, {3: 0}, _nocalls),
                           ('a ruler material without texture: nothing drawn', args(CAM, 500, 4), {}, {3: NOTEX}, _nocalls)]),
     'fix_spec': 'trigger: the scale bar without its material / texture is skipped (1.4b: a NULL read)'},
    {'name': 'CMapView::AddMask', 'image': 'sh3exe', 'ova': 0x004a5e60, 'sym': '?AddMask@CMapView@@QAEXPAUsMaterial@@MMMMI@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-19'], 'entry': 'GD-19',
     'off': _map_in(lambda: [(args(0, f32_(0), f32_(10), f32_(10), f32_(0), 7), {obj(0) + 0xc0: P(obj(8))}, {}),
                             (args(MAT, f32_(0), f32_(10), f32_(10), f32_(0), 7), {obj(0) + 0xc0: P(0)}, {})]),
     'trigger': _map_trig([('a terrain material without texture: no bitmap added', args(NOTEX, f32_(0), f32_(10), f32_(10), f32_(0), 7),
                            {obj(0) + 0xc0: P(obj(8))}, {}, _nocalls)]),
     'fix_spec': 'trigger: a terrain mask material without texture adds no bitmap (1.4b: NULL->width)'},
    {'name': 'CMapView::DrawGrid', 'image': 'sh3exe', 'ova': 0x004a4620, 'sym': '?DrawGrid@CMapView@@QAEXPAUsCamera@@MHMM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GD-17'], 'entry': 'GD-17',
     'off': _map_in(lambda: [(args(CAM, f32_(r), w, f32_(5), f32_(5)), {}, {}) for r, w in ((1000.0, 20), (2500.0, 50), (100.0, 2))]),
     'trigger': _map_trig([('cell %s: returns at once, nothing drawn' % r, args(CAM, f32_(r), 20, f32_(5), f32_(5)), {}, {}, _nocalls)
                           for r in (0.0, 0.5, -1000.0, float('nan'))]),
     'fix_spec': 'trigger: a grid cell below 1 (0, negative, NaN from the map .cfg) draws nothing (1.4b: the loops '
                 'never advance)'},
]
CASES += [
    {'name': 'CMapView::DrawSymbol', 'image': 'sh3exe', 'ova': 0x004a3eb0,
     'sym': '?DrawSymbol@CMapView@@QAE_NPAUsCamera@@MMPAY0CA@DPAUsMaterial@@PAM3_N4@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['GD-19'], 'entry': 'GD-19',
     'off': _map_in(lambda: [(args(CAM, f32_(100), f32_(100), 0, MAT, obj(4), obj(4) + 0x10, sel, 0), {}, {})
                             for sel in (0, 1)] + [(args(CAM, f32_(100), f32_(100), 0, 0, obj(4), obj(4) + 0x10, 1, 0), {}, {})]),
     'trigger': _map_trig([('a selected symbol without the highlight material: no highlight, the symbol drawn',
                            args(CAM, f32_(100), f32_(100), 0, MAT, obj(4), obj(4) + 0x10, 1, 0), {}, {5: 0}, None),
                           ('a selected symbol with a highlight material without texture',
                            args(CAM, f32_(100), f32_(100), 0, MAT, obj(4), obj(4) + 0x10, 1, 0), {}, {5: NOTEX}, None)]),
     'fix_spec': 'trigger: a selected / hovered unit symbol without the highlight material (5) or its texture skips '
                 'the highlight (1.4b: a NULL read)'},
]


# =========================================================================== CameraBehavior.act: CCameraParams::Action (GD-13, ClampCameraZoom)
def _camlist(pair):
    """image data: both images' IAT slot of sCamera::camlist (Kernel's variable) pointing to obj(1), which holds
    the camera obj(2) (the emulator's import area takes no overlays)"""
    slot = lambda side: next(a for a, n in side.pe.iat.items() if '?camlist@sCamera@@' in n)     # noqa: E731
    return [(slot(pair.orig), slot(pair.new), P(obj(1)))]


def _cp(pair, zoom, fov, dt=0.1):
    """CCameraParams::Action(dt): m_fZoom +0x80; sCamera::camlist -> obj(2) (scaleX +0xE4 = tan(fov / 2))"""
    return (regs(ecx=obj(0)), args(f32_(dt)), {obj(0) + 0x80: fbytes(zoom), obj(1): P(obj(2)), obj(2) + 0xe4: fbytes(fov)},
            {}, _camlist(pair))


def _setparams_fov(r):
    c = [c for c in r['calls'] if any('SetParameters@sCamera' in n for n in c['callee'])]
    return struct.unpack('<f', struct.pack('<I', c[0]['args'][6] & 0xffffffff))[0] if c and len(c[0]['args']) > 6 else None


CP_OK = [(0.15, 1.0), (-0.15, 1.0), (0.05, 0.5), (-0.3, 2.0), (0.0, 1.0)]
CP_EDGE = [(0.15, 0.1, 0.05, 'zoom in at tan 0.1: stops at 0.05'), (0.3, 0.02, 0.02, 'zoom in below 0.05 already: kept'),
           (-0.15, 2.95, 3.0, 'zoom out at tan 2.95: stops at 3'), (-0.15, 4.0, 4.0, 'zoom out above 3 already: kept')]


def _cp_on(pair, f):
    out = []
    for z, fov, want, desc in CP_EDGE:
        rg, a, ov, _, data = _cp(pair, z, fov)
        pair.data = data
        try:
            rn = pair.run_new(f, rg, a, ov, ['ClampCameraZoom'], True)
            ro = pair.run_orig(f, rg, a, ov)
        finally:
            pair.data = ()
        got, old = _setparams_fov(rn), _setparams_fov(ro)
        out.append(('%s (1.4b: %s)' % (desc, '%.4f' % old if old is not None else ro['outcome']),
                    returned(rn) and got is not None and abs(got - want) < 1e-5))
    return out


CASES += [
    {'name': 'CCameraParams::Action', 'image': 'camerabehavior', 'ova': 0x10003050, 'sym': '?Action@CCameraParams@@UAEXM@Z',
     'ret': 'void', 'switches': ['ClampCameraZoom'], 'entry': 'GD-13',
     'off': lambda pair: [_cp(pair, z, fov) for z, fov in CP_OK] + [_cp(pair, z, fov) for z, fov, _, _ in CP_EDGE],
     'on': _cp_on,
     'fix_spec': 'on: a zoom step keeps tan(fov / 2) within 0.05..3 in its direction; a camera already outside is not '
                 'snapped (1.4b: the step applied unclamped)'},
]
