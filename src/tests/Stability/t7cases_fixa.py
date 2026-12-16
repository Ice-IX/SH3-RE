r"""t7cases_fixa.py: emulator cases (t7emu.py, run by run_t7_fixa.py) of the category A stability fixes of round 2's
slice "fix_a" (status/fixes.tsv: COL, SIM, MP, KRN, K-*, GD, GE, GC, GW-*, A2-SIM, A2-MP, A3-COL, A3-KES).

Each case is run_t7.py's category A shape: `off` (normal inputs, Enabled=0) = the emulated 1.4b; `normal` (default:
the off inputs) with Enabled=1 = 1.4b (a crash fix must not change ordinary play); `trigger`: the trigger input of
the FIX_STATUS.md row, run on 1.4b and on ours with Enabled=1: no fault and the documented fallback.
Object layouts are those of our headers (the offsets are named in each helper); a wrong offset makes the off check
differ from 1.4b or the trigger miss, so the off check verifies them.
"""
import math
import struct

from t7emu import obj, fbytes, ibytes, wint, wfloat, written
from t7cases import P, regs, a_trigger, a_normal, returned, st0, f32_, NAN32, fake_vtable, slot

NOARGS = [0] * 12


def args(*a):
    return [v & 0xffffffff for v in a] + [0] * (12 - len(a))


def with_rets(rets, fn):
    """Run fn() with emucheck.RET_OF holding rets (stubbed callees' return values) and restore it."""
    import emucheck
    emucheck.RET_OF.update(rets)
    try:
        return fn()
    finally:
        for n in rets:
            emucheck.RET_OF.pop(n, None)


def trig_rets(rets, items):
    """a_trigger with stub return values."""
    return lambda pair, f: with_rets(rets, lambda: a_trigger(items)(pair, f))


def no_writes(r, lo=None, hi=None):
    w = [a for a in r['writes'] if lo is None or lo <= a < hi]
    return not w


def _upd(d, e):
    d = dict(d)
    d.update(e)
    return d


def isfinite32(b):
    return b is not None and math.isfinite(struct.unpack('<f', b)[0])


# =========================================================================== Kernel.dll: Math.cpp
def _quat(x, y, z, w):
    return {obj(0): fbytes(x, y, z, w)}


QUATS = [(0.0, 0.5, 1.0, 0.25), (-1.0, 2.0, 0.999, 0.0), (1.0, 1.0, 1.0, 1.0), (0.1, 0.2, 0.3, 0.4)]


def _ppl(a, b, p, unit):
    return {obj(0): fbytes(*a), obj(1): fbytes(*b), obj(2): fbytes(*p)}, args(obj(0), obj(1), obj(2), unit)


PPL = [((0, 0, 0), (1, 0, 0), (2, 3, 4), 0), ((1, 2, 3), (4, 6, 3), (0, 0, 1), 0), ((1, 2, 3), (0, 1, 0), (5, 5, 5), 1),
       ((1, 1, 1), (1, 1, 1), (2, 2, 2), 1)]


def _ppl_cases(sets):
    return [(regs(), _ppl(*s)[1], _ppl(*s)[0]) for s in sets]


def _m3(rows):
    return {obj(0): fbytes(*[v for r in rows for v in r])}


def _rot(ax, ang, mirror=(1, 1, 1)):
    c, s = math.cos(ang), math.sin(ang)
    if ax == 0:
        m = [[1, 0, 0], [0, c, s], [0, -s, c]]
    elif ax == 1:
        m = [[c, 0, -s], [0, 1, 0], [s, 0, c]]
    else:
        m = [[c, s, 0], [-s, c, 0], [0, 0, 1]]
    return [[m[i][j] * mirror[i] for j in range(3)] for i in range(3)]


MATS = [_rot(0, 0.3), _rot(1, 2.9), _rot(2, 3.1), _rot(0, 3.0, (-1, 1, 1)), _rot(1, 0.2, (1, -1, -1)),
        [[-1, 0, 0], [0, -1, 0], [0, 0, -1]], [[-2, 0.5, 0], [0.5, -3, 0], [0, 0, 1]],
        [[0.2, 4.0, 0], [0, -1, 0], [0, 0, 0.5]], [[1e-30, 0, 0], [0, -1e-30, 0], [0, 0, 0]]]


def _mtq_cases():
    return [(regs(), args(obj(0), obj(1)), _m3(m)) for m in MATS]


def _mtq_trigger(pair, f):
    out = []
    for m in MATS[3:]:
        ro = pair.run_orig(f, regs(), args(obj(0), obj(1)), _m3(m))
        rn = pair.run_new(f, regs(), args(obj(0), obj(1)), _m3(m), (), True)
        q_o = [written(ro, obj(1) + 4 * i) for i in range(4)]
        q_n = [written(rn, obj(1) + 4 * i) for i in range(4)]
        out.append(('trace <= 0, mirrored / sheared %s: the quaternion is finite and equals 1.4b (the guarded '
                    'sqrt argument is >= 1 there)' % [[round(v, 2) for v in r] for r in m],
                    returned(rn) and q_n == q_o and all(isfinite32(b) for b in q_n)))
    return out


# =========================================================================== Kernel.dll: Kernel.cpp (sFloatArrayController)
# =========================================================================== Utils.dll
ENGALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _cstring(s):
    """CString(const char *): vtable +0, m_pBuf +4, m_nSize +8; EngAlloc (a stub) answers obj(1)."""
    ov = {obj(0): b'\x55' * 8}
    if s is not None:
        ov[obj(2)] = s
    return regs(ecx=obj(0)), args(obj(2) if s is not None else 0), ov


def _cstring_cases():
    return [_cstring(s) + ({ENGALLOC: obj(1)},) for s in (b'abc\0', b'\0', b'a longer name\0')]


def _cstring_trigger(pair, f):
    rg, a, ov = _cstring(None)
    return with_rets({ENGALLOC: obj(1)}, lambda: a_trigger([
        ('CString(NULL): a 1-byte buffer holding "" (m_nSize 1), no read through NULL', rg, a, ov,
         lambda rn, ro: returned(rn) and written(rn, obj(1), 1) == b'\0' and wint(rn, obj(0) + 4) == obj(1) and
         wint(rn, obj(0) + 8) == 1)])(pair, f))


def _sphere_mesh(faces=True, verts=True, far=True, nv=3, nf=1):
    """IntersectSphereMesh(geom, s, pt, n, dist): sGeometry numVertices +0x28, numFaces +0x2C, vertices +0x38,
    faceIndices +0x40, faces +0x44 (planes)."""
    g, v, fi, pl, s = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {g + 0x28: P(nv) + P(nf), g + 0x38: P(v if verts else 0), g + 0x40: P(fi if faces else 0), g + 0x44: P(pl),
          v: fbytes(0, 0, 0, 1, 0, 0, 0, 1, 0), fi: ibytes(0, 1, 2), pl: fbytes(0, 0, 1, 0),
          s: fbytes(50.0 if far else 0.2, 50.0 if far else 0.2, 50.0 if far else 0.1, 0.5), obj(7): fbytes(1e30)}
    return regs(), args(g, s, obj(5), obj(6), obj(7)), ov


def _sphere_trigger():
    out = []
    for fc, vt in ((False, True), (True, False), (False, False)):
        rg, a, ov = _sphere_mesh(fc, vt, far=False)
        out.append(('a geometry without %s (stripped to its draw list): false, no read through NULL' % (
            'faceIndices and vertices' if not fc and not vt else 'faceIndices' if not fc else 'vertices'),
            rg, a, ov, lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0))
    return out


# =========================================================================== MessageNet.dll: CIDManager
def _idm(n_slots=4, used=(1, 2), worlds=1, crt=0):
    """CIDManager: m_firstFree +0x04 (first +0x08), m_lastFree +0x14 (first +0x18), m_crtWorld +0x24, m_tables +0x28
    (first +0x2C, last +0x30, end +0x34) -> vector<SIDEntry> * (first +4, last +8, end +0xC; SIDEntry: next +0,
    obj +4, 8 bytes), m_worlds +0x40 (first +0x44, last +0x48; SWorldInfo: empty +0, count +4)."""
    this, tabs, vec, ent, ff, lf, wi = obj(0), obj(1), obj(2), obj(3), obj(4), obj(5), obj(6)
    entries = b''
    for i in range(n_slots):
        entries += struct.pack('<HHI', 0xfffe if i in used else (i + 1 if i + 1 < n_slots else 0xffff), 0,
                               (0x7000 + i) if i in used else 0)
    ov = {this + 0x04: P(0) + P(ff) + P(ff + 2 * worlds) + P(ff + 2 * worlds),
          this + 0x14: P(0) + P(lf) + P(lf + 2 * worlds) + P(lf + 2 * worlds),
          this + 0x24: bytes([crt, 0, 0, 0]),
          this + 0x28: P(0) + P(tabs) + P(tabs + 4 * worlds) + P(tabs + 4 * worlds),
          this + 0x40: P(0) + P(wi) + P(wi + 8 * worlds) + P(wi + 8 * worlds),
          tabs: b''.join(P(vec + 0x10 * w) for w in range(worlds)),
          ff: struct.pack('<H', 0) * worlds, lf: struct.pack('<H', 3) * worlds,
          wi: (bytes([0, 0, 0, 0]) + P(len(used))) * worlds}
    for w in range(worlds):
        ov[vec + 0x10 * w] = P(0) + P(ent) + P(ent + 8 * n_slots) + P(ent + 8 * n_slots)
    ov[ent] = entries
    return this, ov


def sid(i, m):
    return (i & 0xffff) | (m & 0xff) << 16


IDM_OWN = [(obj(0) + 0x2c, obj(0) + 0x38), (obj(2), obj(2) + 0x40), (obj(3), obj(3) + 0x100),
           (obj(0) + 0x44, obj(0) + 0x50)]     # (the fixes' bound tests read the vectors' ends and the slot's next)
IDM_FOLLOW = [(0x100017b0, '?IsNil@SIDNet@MsgNet@@QAE_NXZ')]


def _findobj_cases():
    this, ov = _idm()
    return [(regs(ecx=this), args(sid(i, 0)), ov) for i in (0, 1, 2, 3, 0xffff)] + \
        [(regs(ecx=this), args(sid(1, 0xff)), ov)]


def _findobj_trigger():
    this, ov = _idm()
    return [('id 4 of a 4-slot table: NULL', regs(ecx=this), args(sid(4, 0)), ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0),
            ('world 3 of 1 (a message for an unknown machine): NULL', regs(ecx=this), args(sid(1, 3)), ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)]


def _world_cases():
    this, ov = _idm(worlds=2, crt=1)
    return [(regs(ecx=this), args(w), ov) for w in (0, 1, 0xff)]


def _world_trigger(want):
    this, ov = _idm(worlds=2, crt=1)
    return [('world 5 of 2: %#x' % want, regs(ecx=this), args(5), ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & (0xffff if want == 0xffff else 0xffffffff) == want),
            ('the current world set to 7 (of 2), world 0xFF: %#x' % want, regs(ecx=this), args(0xff),
             _upd(ov, {this + 0x24: bytes([7, 0, 0, 0])}),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & (0xffff if want == 0xffff else 0xffffffff) == want)]


def _release_cases():
    this, ov = _idm()
    return [(regs(ecx=this), args(sid(i, 0)), ov) for i in (1, 2)] + \
        [(regs(ecx=this), args(sid(1, 0xff)), ov), (regs(ecx=this), args(sid(0xffff, 0)), ov)]


def _release_trigger():
    this, ov = _idm()
    return [('id 0 not in use (a free slot): nothing changes (1.4b cuts the free list, the count drops)',
             regs(ecx=this), args(sid(0, 0)), ov, lambda rn, ro: returned(rn) and no_writes(rn)),
            ('id 9 past the 4-slot table: nothing changes', regs(ecx=this), args(sid(9, 0)), ov,
             lambda rn, ro: returned(rn) and no_writes(rn)),
            ('world 2 of 1: nothing changes', regs(ecx=this), args(sid(1, 2)), ov,
             lambda rn, ro: returned(rn) and no_writes(rn))]


# =========================================================================== the cases
CASES = [
    {'name': 'QuatToColor', 'image': 'kernel', 'ova': 0x1000aea0, 'sym': '?QuatToColor@@YAIAAUQuat@@@Z', 'ret': 'int',
     'switches': [], 'fixes': ['GE-27'], 'entry': 'GE-27',
     'off': a_normal([(regs(), args(obj(0)), _quat(*q)) for q in QUATS]),
     'trigger': a_trigger([('a NaN component gives the byte 0', regs(), args(obj(0)), _quat(0.5, float('nan'), 1.0, 0.0),
                            lambda rn, ro: returned(rn) and (rn['regs']['eax'] >> 16) & 0xff == 0 and
                            rn['regs']['eax'] & 0xff00ff00 == (ro['regs']['eax'] & 0xff00ff00))]),
     'fix_spec': 'trigger: COLORBYTE(NaN) is 0, the other bytes as 1.4b'},
    {'name': 'PointProjectionOnLine', 'image': 'kernel', 'ova': 0x1000b450,
     'sym': '?PointProjectionOnLine@@YAMAAY02M00_N@Z', 'ret': 'float', 'switches': [], 'fixes': ['GE-28'],
     'entry': 'GE-28', 'off': lambda: _ppl_cases(PPL),
     'trigger': a_trigger([('a == b (a zero-length line), unit false: 0 (1.4b 0/0 = NaN)', regs(),
                            _ppl((1, 2, 3), (1, 2, 3), (4, 5, 6), 0)[1], _ppl((1, 2, 3), (1, 2, 3), (4, 5, 6), 0)[0],
                            lambda rn, ro: returned(rn) and st0(rn) == 0.0)]),
     'fix_spec': 'trigger: PointProjectionOnLine(a, a, p, false) is 0'},
    {'name': 'MatrixToQuat', 'note': 'finding FA-1: the MatrixToQuat guard is never taken for a finite matrix (its argument is >= 1 when trace <= 0)', 'image': 'kernel', 'ova': 0x1000b990, 'sym': '?MatrixToQuat@@YAXAAY122MAAUQuat@@@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GE-28'], 'entry': 'GE-28', 'off': _mtq_cases, 'trigger': _mtq_trigger,
     'fix_spec': 'trigger: mirrored / sheared matrices (trace <= 0): finite and = 1.4b (the guard is never taken: '
                 'finding FA-GE28)'},
    {'name': 'CString::CString(const char *)', 'image': 'utils', 'ova': 0x10003ab0, 'sym': '??0CString@utl@@QAE@PBD@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['KRN-32'], 'entry': 'KRN-32', 'off': _cstring_cases,
     'trigger': _cstring_trigger, 'fix_spec': 'trigger: CString(NULL) is ""'},
    {'name': 'IntersectSphereMesh', 'partial': 'normal input: a mesh without vertices / faces (the loops write unnamed statics whose addresses differ)', 'image': 'utils', 'ova': 0x100051a0,
     'sym': '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['KRN-12'], 'entry': 'KRN-12',
     # (normal input without the vertex / face loops: they write the image's unnamed statics s_x / s_y / s_z,
     # whose addresses differ between the images; and the > 1024 report's varargs Trace is not compared)
     'off': a_normal([_sphere_mesh(nv=0, nf=0)]),
     'own_reads': [(obj(0) + 0x38, obj(0) + 0x44)],
     'trigger': lambda pair, f: a_trigger(_sphere_trigger())(pair, f),
     'fix_spec': 'trigger: a geometry without faceIndices / vertices gives false'},
    {'name': 'CIDManager::FindObject', 'image': 'messagenet', 'ova': 0x10001ea0,
     'sym': '?FindObject@CIDManager@MsgNet@@UAEPAVIBaseObject@2@USIDNet@2@@Z', 'ret': 'ptr', 'switches': [],
     'fixes': ['MP-15'], 'entry': 'MP-15', 'follow': IDM_FOLLOW, 'off': _findobj_cases, 'own_reads': IDM_OWN,
     'trigger': lambda pair, f: a_trigger(_findobj_trigger())(pair, f),
     'fix_spec': 'trigger: an id or world outside the tables gives NULL'},
    {'name': 'CIDManager::GetMaxID', 'image': 'messagenet', 'ova': 0x10001ee0,
     'sym': '?GetMaxID@CIDManager@MsgNet@@UAEGE@Z', 'ret': 'short', 'switches': [], 'fixes': ['MP-15'], 'entry': 'MP-15',
     'own_reads': IDM_OWN, 'off': _world_cases, 'trigger': lambda pair, f: a_trigger(_world_trigger(0xffff))(pair, f),
     'fix_spec': 'trigger: an invalid world gives 0xFFFF'},
    {'name': 'CIDManager::GetNumIDs', 'image': 'messagenet', 'ova': 0x10001f80,
     'sym': '?GetNumIDs@CIDManager@MsgNet@@UAEIE@Z', 'ret': 'int', 'switches': [], 'fixes': ['MP-15'], 'entry': 'MP-15',
     'own_reads': IDM_OWN, 'off': _world_cases, 'trigger': lambda pair, f: a_trigger(_world_trigger(0))(pair, f),
     'fix_spec': 'trigger: an invalid world gives 0'},
    {'name': 'CIDManager::ReleaseID', 'image': 'messagenet', 'ova': 0x10001df0,
     'sym': '?ReleaseID@CIDManager@MsgNet@@UAEXUSIDNet@2@@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-16'],
     'entry': 'MP-16', 'off': _release_cases, 'own_reads': IDM_OWN, 'trigger': lambda pair, f: a_trigger(_release_trigger())(pair, f),
     'fix_spec': 'trigger: an id out of range or not in use is ignored'},
]


# =========================================================================== sh3.exe: game/TerUtils.cpp (RLE tiles)
def _rle(src, cap=0x9000):
    """RleDecode8 / 16(dst, src, len): dst obj(0) (a guard page past the tile: obj(0) + cap), src obj(2)."""
    return regs(), args(obj(0), obj(2), len(src)), {obj(2): bytes(src)}


def _s16(*vals):
    return b''.join(struct.pack('<h', v) for v in vals)


RLE8_OK = [bytes([3, 0x41, 0xfe, 0x78, 0x79, 1, 0x7a]), bytes([0x81]) + bytes(range(127)), b'', bytes([0])]
RLE16_OK = [_s16(3) + b'A' + _s16(-2) + b'xy', _s16(-5) + b'abcde' + _s16(0), _s16(600) + b'Q']


def _rle8_trigger():
    big = bytes([127, 0x55]) * 126          # 126 runs of 127 = 16002 bytes > the 126 x 126 tile
    return [('a run count without its value byte: -1', *_rle(bytes([5])),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('a copy run past the source (-4 with 1 byte left): -1', *_rle(bytes([0xfc, 0x41])),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('the count -128: -1', *_rle(bytes([0x80]) + bytes(128)),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('runs past the 126 x 126 tile: -1, nothing written past it', *_rle(big),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff and
             not any(a >= obj(0) + 126 * 126 and a < obj(0) + 0x10000 for a in rn['writes']))]


def _rle16_trigger():
    return [('a cut count (1 byte): -1', *_rle(b'\x05'),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('a run count without its value byte: -1', *_rle(_s16(7)),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('a copy run past the source: -1', *_rle(_s16(-9) + b'ab'),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff),
            ('the count -32768: -1', *_rle(_s16(-32768) + b'ab'),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0xffffffff)]
    # (runs past the 601 x 601 mask are not run: 361201 bytes are more than the emulator's write limit)


# =========================================================================== sh3.exe: game/Env.cpp (CTerrainTypes)
def _ttypes(n_types=3, default=2, types=((1, 100, 4000), (2, 0, 9999), (5, 4000, 4500))):
    """CTerrainTypes: m_dimX +0x04, m_dimY +0x08, m_default +0x0C, m_idx[256] +0x18, m_map +0x118, m_types +0x11C
    (TVector: m_data +0x120, m_size +0x124); CTerrainType: m_type +4, m_startDate +8, m_endDate +0xC."""
    this, tab = obj(0), obj(1)
    ov = {this + 4: P(360) + P(180) + bytes([default, 0, 0, 0]), this + 0x18: bytes((i * 7 + 3) & 0xff for i in range(256)),
          this + 0x118: P(obj(9)) + P(16) + P(tab) + P(n_types) + P(64),
          tab: b''.join(P(obj(2 + i)) for i in range(n_types))}
    for i in range(n_types):
        t, a, b = types[i]
        ov[obj(2 + i) + 4] = bytes([t, 0, 0, 0]) + P(a) + P(b)
    return this, ov


def _gettype_cases():
    this, ov = _ttypes()
    return [(regs(ecx=this), args(x, z), ov) for x, z in ((0, 0), (-21000000, 10000000), (21000000, -10700000),
                                                          (1200000, 6000000))]


def _gettype_trigger():
    this, ov = _ttypes()
    want = (2 * 7 + 3) & 0xff        # m_idx[m_default = 2]
    return [('a position south of the raster (z -2e7, a ship past the map): m_idx[m_default]', regs(ecx=this),
             args(0, -20000000), ov, lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == want and
             not any(obj(9) + 360 * 180 <= a < obj(9) + 0x100000 for a, _ in rn['reads'])),
            ('a position north of the raster (z 1.2e7): m_idx[m_default]', regs(ecx=this), args(0, 12000000), ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == want)]


def _find_cases():
    this, ov = _ttypes()
    return [(regs(ecx=this), args(d, t), ov) for d, t in ((200, 1), (5000, 1), (4200, 5), (4200, 9), (0, 0))] + \
        [(regs(ecx=_ttypes(0)[0]), args(200, 1), _ttypes(0)[1])]


def _find_trigger():
    this, ov = _ttypes(default=7)
    return [('neither the type nor the default type (7) defined: the first type', regs(ecx=this), args(200, 9), ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == obj(2)),
            ('no type at all: NULL as 1.4b', regs(ecx=_ttypes(0, 7)[0]), args(200, 9), _ttypes(0, 7)[1],
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)]


# =========================================================================== SH3Sim.act: masts and sensors (Init)
SIMATT_INIT = '?Init@CSimController@@UAEHXZ'     # (CSimAttached::Init, folded)


def _mast(kind):
    """obj_Extensible / obj_Snorkel / obj_Sensor::Init: m_Link.m_pTarget +0x84 (the boat: m_pParts[6] +0x4A0),
    m_ppSelf +0x9C, m_nType +0xAC; FindController (a stub) answers the boat / the armament obj(2)."""
    this, sub = obj(0), obj(1)
    ov = {this + 0x84: P(sub), this + 0x9c: P(0), this + 0xac: P(kind), this + 0xb0: fbytes(10.0),
          sub + 0x4a0: bytes(24), obj(2) + 0x0c: bytes(16)}
    return regs(ecx=this), NOARGS, ov


def _mast_rets(pair):
    return {SIMATT_INIT: 0, '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z': obj(2)}


def _mast_cases(kinds):
    return lambda pair: [_mast(k) + (_mast_rets(pair),) for k in kinds]


def _mast_trigger(kind, n):
    def run(pair, f):
        rg, a, ov = _mast(kind)
        return with_rets(_mast_rets(pair), lambda: a_trigger([
            ('type %d (outside 0..%d): Init fails (1), no slot written' % (kind, n), rg, a, ov,
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 1 and
             not any(obj(1) + 0x4a0 + 24 <= x < obj(1) + 0x600 or obj(2) + 0x1c <= x < obj(2) + 0x100
                     for x in rn['writes']))])(pair, f))
    return run


CASES += [
    {'name': 'RleDecode8', 'image': 'sh3exe', 'ova': 0x00506cf0, 'sym': '?RleDecode8@@YAHPAD0H@Z', 'ret': 'int',
     'switches': [], 'fixes': ['SIM-204'], 'entry': 'SIM-204', 'off': a_normal([_rle(s) for s in RLE8_OK]),
     'trigger': lambda pair, f: a_trigger(_rle8_trigger())(pair, f),
     'fix_spec': 'trigger: a cut run, the -128 count and runs past the tile give -1 (LoadTile\'s error path)'},
    {'name': 'RleDecode16', 'partial': 'the 601 x 601 total bound not run (beyond the emulator write limit)', 'image': 'sh3exe', 'ova': 0x00506da0, 'sym': '?RleDecode16@@YAHPAD0H@Z', 'ret': 'int',
     'switches': [], 'fixes': ['SIM-204'], 'entry': 'SIM-204', 'off': a_normal([_rle(s) for s in RLE16_OK]),
     'trigger': lambda pair, f: a_trigger(_rle16_trigger())(pair, f),
     'fix_spec': 'trigger: a cut count / run and the -32768 count give -1 (the 601 x 601 bound not run)'},
    {'name': 'CTerrainTypes::GetType', 'partial': "GetType only: the TerrainTypes.raw size test (Env.cpp CTerrainTypes ctor) and LoadFilePart's fopen test (TerUtils.cpp) need the files: not run", 'image': 'sh3exe', 'ova': 0x0050b020, 'sym': '?GetType@CTerrainTypes@@QAEEHH@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['SIM-224'], 'entry': 'SIM-224', 'off': _gettype_cases,
     'trigger': lambda pair, f: a_trigger(_gettype_trigger())(pair, f),
     'fix_spec': 'trigger: a cell outside the raster gives the default type\'s index (GetType part)'},
    {'name': 'CTerrainTypes::Find', 'image': 'sh3exe', 'ova': 0x0050b240,
     'sym': '?Find@CTerrainTypes@@QAEPAVCTerrainType@@HD@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['SIM-205'],
     'entry': 'SIM-205', 'off': _find_cases, 'trigger': lambda pair, f: a_trigger(_find_trigger())(pair, f),
     'fix_spec': 'trigger: no matching and no default type gives the first type'},
    {'name': 'obj_Extensible::Init', 'image': 'sh3sim', 'ova': 0x1002e960, 'sym': '?Init@obj_Extensible@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-09'], 'entry': 'SIM-09', 'off': _mast_cases((0, 3, 5)),
     'trigger': _mast_trigger(6, 5), 'fix_spec': 'trigger: a mast type outside 0..5 fails Init (1)'},
    {'name': 'obj_Snorkel::Init', 'image': 'sh3sim', 'ova': 0x1002ecd0, 'sym': '?Init@obj_Snorkel@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-09'], 'entry': 'SIM-09', 'off': _mast_cases((5, 0)),
     'trigger': _mast_trigger(9, 5), 'fix_spec': 'trigger: a snorkel type outside 0..5 fails Init (1)'},
    {'name': 'obj_Sensor::Init', 'image': 'sh3sim', 'ova': 0x1002ff40, 'sym': '?Init@obj_Sensor@@UAEHXZ',
     'ret': 'int', 'switches': [], 'fixes': ['SIM-10'], 'entry': 'SIM-10', 'off': _mast_cases((0, 1, 2, 3)),
     'trigger': _mast_trigger(4, 3), 'fix_spec': 'trigger: a sensor type outside 0..3 fails Init (1)'},
]


# =========================================================================== SH3Controllers.act: WrapAngle, CDial, CmdMatch
def _wrap(a, d):
    return regs(), args(f32_(a), f32_(d)), {}


WRAP_OK = [(10.0, 20.0), (350.0, 20.0), (-30.0, 5.0), (720.5, 0.0), (0.0, 0.0), (-1000.0, -3.0), (360.0, 0.0)]


def _wrap_trigger():
    out = [('+inf (a sweep step of SweepPeriod 0): 0 (1.4b loops for ever)', *_wrap(float('inf'), 0.0),
            lambda rn, ro: returned(rn) and st0(rn) == 0.0),
           ('-inf: 0', *_wrap(float('-inf'), 0.0), lambda rn, ro: returned(rn) and st0(rn) == 0.0),
           ('1e10 (r - 360 == r as a float): ends inside [0, 360]', *_wrap(1e10, 0.0),
            lambda rn, ro: returned(rn) and 0.0 <= st0(rn) <= 360.0),
           ('-3e12: ends inside [0, 360]', *_wrap(-3e12, 0.0), lambda rn, ro: returned(rn) and 0.0 <= st0(rn) <= 360.0)]
    return out


def _dial(value, vmin, vmax, amin=0.0, amax=6.0, flags=0):
    """CDial (DialCore.h, 0x48 bytes): m_value +0x04, m_cmd +0x08, m_min +0x0C, m_max +0x10, m_valMin +0x14, m_valMax
    +0x18, m_flags +0x1C, m_logBase +0x20, m_lastAngle +0x24, ..., m_sndCount +0x34, m_wrap +0x40."""
    this = obj(0)
    ov = {this: P(0) + P(obj(1)) + P(7) + fbytes(amin, amax, vmin, vmax) + P(flags) + fbytes(0, 0, 0, 0, 0) + P(0) +
          P(0) + P(0) + fbytes(0.0) + bytes(4), obj(1): fbytes(value), obj(2): fbytes(value)}
    return this, ov


def _getvalue_cases():
    return [(regs(ecx=_dial(*s)[0]), args(0), _dial(*s)[1]) for s in ((5.0, 0.0, 10.0), (-1.0, 0.0, 10.0),
                                                                     (3.0, 2.0, 2.5), (20.0, 0.0, 10.0))]


def _setangle_cases():
    return [(regs(ecx=_dial(*s)[0]), args(obj(2), obj(3), 0), _dial(*s)[1]) for s in
            ((1.0, 0.0, 10.0), (7.0, 0.0, 10.0, 0.0, 6.0), (2.0, 5.0, 9.0, 1.0, 3.0))]


def _getvalue_trigger():
    this, ov = _dial(3.0, 3.0, 3.0, 1.5, 4.0)
    return [('an empty value range at its value (valMin = valMax = 3): the dial minimum 1.5 (1.4b 0/0)',
             regs(ecx=this), args(0), ov, lambda rn, ro: returned(rn) and st0(rn) == 1.5)]


def _setangle_trigger():
    this, ov = _dial(2.0, 4.0, 8.0, 2.0, 2.0)
    return [('an empty angle range (min = max = 2): the value minimum 4 (1.4b 0/0)', regs(ecx=this),
             args(obj(2), obj(3), 0), ov, lambda rn, ro: returned(rn) and st0(rn) == 4.0)]


TOLOWER = bytes.fromhex('8B442404' '83F841' '7C08' '83F85A' '7F03' '83C020' 'C3')


def _intrinsics():
    import emucheck
    emucheck.INTRINSICS.setdefault('imp:msvcr71.dll!tolower', TOLOWER)     # (cdecl tolower for ASCII)


def _cmd(a, b):
    return regs(), args(obj(0), obj(1)), {obj(0): a + b'\0', obj(1): b + b'\0'}


CMD_OK = [(b'Periscope', b'periscope'), (b'Attack scope', b'attack_scope'), (b'abc', b'abcd'), (b'', b''),
          (b'Hydrophone', b'Hydrophone')]


def _cmd_off():
    _intrinsics()
    return [_cmd(a, b) for a, b in CMD_OK]


def _cmd_trigger(pair, f):
    _intrinsics()
    return a_trigger([('"Radar" / "Sonar" (equal length, other letters): no match (1.4b: a match)', *_cmd(b'Radar', b'Sonar'),
                       lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0),
                      ('"a_b" / "a b": a match (blank and underscore)', *_cmd(b'a_b', b'a b'),
                       lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1)])(pair, f)


# =========================================================================== property.act: CStrProp::LoadValue
def _strprop(size, data, n):
    """CStrProp::LoadValue(inst, base, data, size): m_nSize +0x1C; GetAddr (virtual: a stub of the fake vtable obj(4))
    answers the destination obj(1)."""
    this, vt = obj(0), obj(4)
    ov = {this: P(vt), this + 0x1c: P(size), obj(1): b'\x77' * 16, obj(2): data}
    ov.update(fake_vtable(vt))
    rets = {slot(vt, i): obj(1) for i in range(24)}
    return regs(ecx=this), args(obj(5), obj(6), obj(2), n), ov, rets


def _strprop_cases():
    # (the last: the smallest realistic value, its terminator alone (size 1: a 0-byte copy at 0x10002173).  Size 0 is
    # left out here: 1.4b copies size - 1 = 0xFFFFFFFF bytes (0x10002163 lea edx, [esi - 1]), a run that never ends
    # in the emulator and faults in the game; the trigger tests it with the fix on)
    return [_strprop(16, b'hello\0', 6), _strprop(4, b'hello\0', 6), _strprop(16, b'x\0', 2), _strprop(16, b'\0', 1)]


def _strprop_trigger(pair, f):
    rg, a, ov, rets = _strprop(16, b'', 0)
    return with_rets(rets, lambda: a_trigger([
        ('an empty value (size 0): "" stored, no 4 GB copy (1.4b: memcpy of 0xFFFFFFFF bytes)', rg, a, ov,
         lambda rn, ro: returned(rn) and written(rn, obj(1), 1) == b'\0' and
         not [c for c in rn['calls'] if any('memcpy' in n for n in c['callee'])])])(pair, f))


# =========================================================================== EnvSim.act: FindSkyTextures / FindSkyEntries
def _sky(angles, tex=None):
    """EnvSkyParams (0xC bytes): m_fSunAltitudeAngle +0, m_fSunRelativeSize +4, m_nSkyTextureIndex +8; 13 entries."""
    tex = tex or [i for i in range(len(angles))]
    return b''.join(fbytes(a, 1.0) + P(t) for a, t in zip(angles, tex))


SKY = [90, 60, 45, 30, 20, 10, 5, 2, 0, -2, -5, -10, -18]
SKY_EQ = [90, 60, 45, 30, 30, 10, 5, 2, 0, -2, -5, -10, -18]


def _skyc(alt, angles=SKY, tex=None):
    return regs(), args(obj(0), obj(0) + 4, obj(0) + 8, obj(1), f32_(alt)), {obj(1): _sky(angles, tex)}


SKY_OK = [_skyc(a) for a in (1.5, 0.5, -0.01, 0.2)] + [_skyc(0.3, tex=[0, -1, -1, 3, 4, -1, 6, 7, 8, 9, 10, 11, 12])]


def _sky_trigger():
    return [('the sun below every entry (-1.0 rad < -18 deg): hi stays 12, t finite (1.4b reads m_sky[13])',
             *_skyc(-1.0), lambda rn, ro: returned(rn) and wint(rn, obj(0) + 4) == 12 and isfinite32(written(rn, obj(0) + 8))),
            ('two entries at the same angle around the sun: t = 0, not 0/0', *_skyc(0.5236, SKY_EQ),
             lambda rn, ro: returned(rn) and isfinite32(written(rn, obj(0) + 8)))]


CASES += [
    {'name': 'WrapAngle', 'image': 'sh3controllers', 'ova': 0x1000ef00, 'sym': '?WrapAngle@@YAMMM@Z', 'ret': 'float',
     'switches': [], 'fixes': ['COL-62'], 'entry': 'COL-62', 'off': a_normal([_wrap(*w) for w in WRAP_OK]),
     'trigger': lambda pair, f: a_trigger(_wrap_trigger())(pair, f),
     'partial': 'WrapAngle only (the SweepPeriod <= 0 step in Rotate / RotateToTarget not run)',
     'fix_spec': 'trigger: +-inf give 0, huge angles end inside [0, 360] (1.4b loops for ever)'},
    {'name': 'CDial::GetValue', 'image': 'sh3controllers', 'ova': 0x10005a70, 'sym': '?GetValue@CDial@@QAEMPAH@Z',
     'ret': 'float', 'switches': [], 'fixes': ['COL-99'], 'entry': 'COL-99', 'off': _getvalue_cases,
     'trigger': lambda pair, f: a_trigger(_getvalue_trigger())(pair, f),
     'partial': 'GetValue / SetAngle (Dial::Setup\'s Type 0..63 test not run)',
     'fix_spec': 'trigger: an empty value range gives the dial minimum'},
    {'name': 'CDial::SetAngle', 'image': 'sh3controllers', 'ova': 0x10005ba0, 'sym': '?SetAngle@CDial@@QAEMPAMPAH_N@Z',
     'ret': 'float', 'switches': [], 'fixes': ['COL-99'], 'entry': 'COL-99', 'off': _setangle_cases,
     'trigger': lambda pair, f: a_trigger(_setangle_trigger())(pair, f),
     'fix_spec': 'trigger: an empty angle range gives the value minimum'},
    {'name': 'CmdMatch', 'image': 'sh3controllers', 'ova': 0x10008340, 'sym': '?CmdMatch@@YA_NPAD0@Z', 'ret': 'bool',
     'switches': [], 'fixes': ['COL-82'], 'entry': 'COL-82', 'off': _cmd_off, 'trigger': _cmd_trigger,
     'note': 'FA-2: a behaviour change, not a crash fix (1.4b matches any two names of equal length); kept, USER '
             'decided 2026-12-16 (TEST_DECISIONS item 7), recorded in GAMEPLAY_FIXES.md COL-82',
     'fix_spec': 'trigger: different letters do not match; blank / underscore do'},
    {'name': 'CStrProp::LoadValue', 'image': 'property', 'ova': 0x10002140,
     'sym': '?LoadValue@CStrProp@@UAEXPAUsRuntimeInstance@@PAXPADI@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-71'], 'entry': 'COL-71', 'off': _strprop_cases,
     'pops': {obj(4) + 0x800 + 16 * i: 8 for i in range(24)},      # (GetAddr(inst, base): thiscall, ret 8)
     'normal': lambda: _strprop_cases()[:3],
     'trigger': _strprop_trigger, 'fix_spec': 'trigger: an empty value stores ""'},
    {'name': 'FindSkyTextures', 'image': 'envsim', 'ova': 0x10008280,
     'sym': '?FindSkyTextures@@YAXPAH0PAMPAUEnvSkyParams@@M@Z', 'ret': 'void', 'switches': [], 'fixes': ['GC-09'],
     'entry': 'GC-09', 'off': a_normal(SKY_OK), 'trigger': lambda pair, f: a_trigger(_sky_trigger())(pair, f),
     'fix_spec': 'trigger: a sun below every entry keeps hi at 12; equal angles give t = 0'},
    {'name': 'FindSkyEntries', 'image': 'envsim', 'ova': 0x100083b0,
     'sym': '?FindSkyEntries@@YAXPAH0PAMPAUEnvSkyParams@@M@Z', 'ret': 'void', 'switches': [], 'fixes': ['GC-09'],
     'entry': 'GC-09', 'off': a_normal(SKY_OK), 'trigger': lambda pair, f: a_trigger(_sky_trigger())(pair, f),
     'fix_spec': 'trigger: a sun below every entry keeps hi at 12; equal angles give t = 0'},
]


# =========================================================================== Multiplayer.act
GET_USER_PATH = 'imp:Kernel.dll!?GetUserPath@@YAPADXZ'


def _bpath(name):
    return regs(), args(obj(0), 0, 2), {obj(0): name + b'\0', obj(3): b'C:/Users/x/SH3\0'}


def _bpath_cases():
    return [_bpath(n) + ({GET_USER_PATH: obj(3)},) for n in (b'Data/Cfg/PlayerSettings.cfg', b'a.b.c', b'.x')]


def _bpath_trigger(pair, f):
    return with_rets({GET_USER_PATH: obj(3)}, lambda: a_trigger([
        ('a received name without a dot: NULL (1.4b scans before the name)', *_bpath(b'PlayerSettings'),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)])(pair, f))


def _ping(n=3, ids=(10, 11, 12)):
    """CClient (the function is a virtual of the library callback interface at +0x28: ecx = this + 0x28): m_Players[8] +0xCC (SPlayerId 0x20 bytes: m_nId +0, m_nPing +0x14), m_nPlayers +0x1CC, m_bChanged +0x398."""
    this = obj(0)
    ov = {this + 0xcc + 0x20 * i: struct.pack('<H', ids[i]) for i in range(n)}
    ov[this + 0x1cc] = P(n)
    ov[this + 0x398] = P(0)
    return this, ov


def _ping_cases():
    this, ov = _ping()
    return [(regs(ecx=this + 0x28), args(i, 120, 3), ov) for i in (10, 12, 11)]


def _ping_trigger():
    this, ov = _ping()
    return [('a ping for an unknown player id: nothing written (1.4b writes m_Players[-1].m_nPing)', regs(ecx=this + 0x28),
             args(99, 120, 3), ov, lambda rn, ro: returned(rn) and
             not any(this + 0xc0 <= a < this + 0xc4 or this + 0x398 <= a < this + 0x39c for a in rn['writes']))]


def _gsadd(count):
    """CGSPlayerTable::Add(p): m_nNextId +0x04, m_nCount +0x08, m_Players[8] +0x0C."""
    this = obj(0)
    return regs(ecx=this), args(obj(1)), {this + 4: P(40) + P(count) + bytes(4 * 9)}


def _gsadd_trigger():
    return [('a ninth player (8 in the table): refused (0), m_Players[8] not written', *_gsadd(8),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and
             not any(obj(0) + 0x2c <= a < obj(0) + 0x30 for a in rn['writes']))]


CASES += [
    {'name': 'BuildPath', 'image': 'multiplayer', 'ova': 0x10002e20, 'sym': '?BuildPath@@YAPADPADPAUSPlayerId@@E@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['MP-109'], 'entry': 'MP-109', 'off': _bpath_cases,
     'trigger': _bpath_trigger, 'partial': 'BuildPath (OnReceive\'s "" for a NULL path not run)',
     'fix_spec': 'trigger: a name without a dot gives NULL'},
    {'name': 'CClient::OnReceive_PlayerPing', 'image': 'multiplayer', 'ova': 0x10001bd0,
     'sym': '?OnReceive_PlayerPing@CClient@@UAEXGII@Z', 'ret': 'void', 'switches': [], 'fixes': ['MP-105'],
     'entry': 'MP-105', 'off': _ping_cases, 'trigger': lambda pair, f: a_trigger(_ping_trigger())(pair, f),
     'fix_spec': 'trigger: an unknown id returns without a write'},
    {'name': 'CGSPlayerTable::Add', 'image': 'multiplayer', 'ova': 0x100451a0,
     'sym': '?Add@CGSPlayerTable@@QAEHPAVServerPlayer@@@Z', 'ret': 'int', 'switches': [], 'fixes': ['MP-202'],
     'entry': 'MP-202', 'off': a_normal([_gsadd(0), _gsadd(3), _gsadd(7)]),
     'trigger': lambda pair, f: a_trigger(_gsadd_trigger())(pair, f),
     'partial': 'Add only (TGSList::Get\'s i < m_nCount not run: an inline template)',
     'fix_spec': 'trigger: Add refuses a ninth player'},
]


# =========================================================================== BezierWaypoint.act: BezierWP::Load
def _bwp(block):
    """BezierWP::Load(data, size): m_Link[2] +0x48, m_fSpeed +0x50, m_Tangent +0x58, m_nFlags +0x64 (the old fixed
    24-byte record: link ids, tangent, speed; a record named "BezierWP" at +8 goes to the class's property loader)."""
    this = obj(0)
    ov = {this + 0x44: bytes(0x30), obj(1): block + b'\0' * 8}
    return regs(ecx=this), args(obj(1), len(block)), ov


BWP_OLD = struct.pack('<II', 7, 1) + fbytes(1.0, 0.0, -1.0, 12.5)


def _bwp_trigger():
    return [('a 12-byte block: 0, nothing read past it or stored (1.4b reads 24 bytes)', *_bwp(BWP_OLD[:12]),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and no_writes(rn, obj(0), obj(0) + 0x100)),
            ('a 20-byte block (not the BezierWP record): 0, no link stored', *_bwp(BWP_OLD[:20]),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and no_writes(rn, obj(0), obj(0) + 0x100))]


CASES += [
    {'name': 'BezierWP::Load', 'image': 'bezierwaypoint', 'ova': 0x100017a0, 'sym': '?Load@BezierWP@@UAEHPADH@Z',
     'ret': 'int', 'switches': [], 'fixes': ['COL-100'], 'entry': 'COL-100',
     'off': a_normal([_bwp(BWP_OLD), _bwp(BWP_OLD + b'\0' * 8)]),
     'trigger': lambda pair, f: a_trigger(_bwp_trigger())(pair, f),
     'partial': 'Load\'s block size part (the no-parent identity rotation of UpdateBezier and GetEventCoef / '
                'GetEventName\'s index test not run)',
     'fix_spec': 'trigger: a block too short for the fixed record gives 0'},
]


# =========================================================================== more cases: t7cases_fixa_<part>.py
def _more():
    import glob
    import importlib
    import os
    here = os.path.dirname(os.path.abspath(__file__))
    for p in sorted(glob.glob(os.path.join(here, 't7cases_fixa_*.py'))):
        m = importlib.import_module(os.path.splitext(os.path.basename(p))[0])
        for c in m.CASES:
            c.setdefault('_file', 'src/tests/Stability/' + os.path.basename(p))
            CASES.append(c)


_more()
