r"""t7cases_fixa_krn.py: T7 emulator cases of round 2's slice "fix_a", part "krn" (KRN-*, K-*, GE-*; loaded by
t7cases_fixa.py, run by run_t7_fixa.py).  The method is run_t7.py's: off (Enabled=0) = the emulated 1.4b, Enabled=1
on normal inputs = 1.4b, the trigger input of the FIX_STATUS row: no fault and the documented fallback.
"""
import struct

from t7emu import obj, fbytes, ibytes, wint, wfloat, written
from t7cases import P, regs, a_trigger, a_normal, returned, st0, f32_, fake_vtable, slot
from t7cases_fixa import args, with_rets, no_writes, _upd, isfinite32

CASES = []


def calls_to(r, name):
    return [c for c in r['calls'] if any(name in n for n in c['callee'])]


def f32v(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


# =========================================================================== Kernel.dll: sKeyController::Action
def _key(times, time=0.0, last=-1, vt=None):
    """sKeyController::Action(dt): vtable +0 (fake: Stop slot 12, ComputeValue slot 14), self +0x28, speed +0x30,
    changedFlag +0x34, enableFlag +0x38, running +0x3C, source +0x40, time +0x44, lastKey +0x48, keyCount +0x4C,
    keyTimes +0x50."""
    this, kt, vt = obj(0), obj(1), vt or obj(3)
    ov = {this: P(vt), this + 0x28: P(0) + P(obj(2)) + fbytes(1.0) + P(0) + P(0) + b'\x01\0\0\0' + P(0) +
          fbytes(time) + P(last & 0xffffffff) + P(len(times)) + P(kt) + P(obj(4)),
          kt: fbytes(*times)}
    ov.update(fake_vtable(vt))
    return this, ov


KEY_POPS = {obj(3) + 0x800 + 16 * 14: 8, obj(3) + 0x800 + 16 * 12: 0}
KEY_RETS = {slot(obj(3), 14): 1}


def _key_case(times, dt, time=0.0, last=-1):
    this, ov = _key(times, time, last)
    return regs(ecx=this), args(f32_(dt)), ov, KEY_RETS


KEY_OK = [((0.0, 1.0, 2.0), 0.5), ((0.0, 1.0, 2.0), 1.5, 0.0, 0), ((0.0, 0.5, 3.0, 4.0), 3.2, 0.0, 3),
          ((0.0, 1.0, 2.0), 0.0), ((0.0, 2.0), 5.0, 1.0, 1), ((0.0, 1.0, 2.0), 0.25, 1.0, 2)]


def _cv(r):
    """(key, t) of the ComputeValue call (fake vtable slot 14)."""
    c = calls_to(r, slot(obj(3), 14).split(':', 1)[1])
    return (c[0]['args'][0], f32v(c[0]['args'][1])) if c and len(c[0]['args']) >= 2 else None


def _key_trigger(pair, f):
    return with_rets(KEY_RETS, lambda: a_trigger([
        ('a time before key 0 (keys at 0.5 / 1 / 2, time 0.1): ComputeValue(0, 0), lastKey 0 (1.4b walks to key -1)',
         *_key_case((0.5, 1.0, 2.0), 0.1)[:3],
         lambda rn, ro: returned(rn) and _cv(rn) == (0, 0.0) and wint(rn, obj(0) + 0x48) == 0),
        ('two keys at the same time (0 / 1 / 1), clamped time 1: ComputeValue(1, 1.0), no 0/0 (1.4b: NaN)',
         *_key_case((0.0, 1.0, 1.0), 1.0, 0.0, 1)[:3],
         lambda rn, ro: returned(rn) and _cv(rn) == (1, 1.0))])(pair, f))


CASES += [
    {'name': 'sKeyController::Action', 'image': 'kernel', 'ova': 0x10004690, 'sym': '?Action@sKeyController@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-08'], 'entry': 'KRN-08', 'pops': KEY_POPS,
     'off': lambda: [_key_case(*k) for k in KEY_OK], 'trigger': _key_trigger,
     'fix_spec': 'trigger: a time before key 0 stops at key 0 with t = 0; a zero key span gives t = 1'},
]


# =========================================================================== Utils.dll: IntersectSphereMesh (KRN-12)
from t7cases_fixa import _sphere_mesh, _sphere_trigger  # noqa: E402

def name_statics(pair, pairs):
    """Give unnamed statics one name on both sides ([(name, original va, our va)]), so emucheck compares their writes
    and pointer arguments by name + offset (the addresses differ between the images)."""
    for n, ova, nva in pairs:
        for side, va in ((pair.orig, ova), (pair.new, nva)):
            if n not in side.by_name:
                side.pe.add_name(va, n)
                side.by_name[n] = va
    pair.t.__dict__.pop('_dkey', None)


# s_x / s_y / s_z (float[1024] each): the original's 0x1000fd58 / ed58 / dd58, ours 0x1000fd78 / ed78 / dd78 (both
# found as FaceOutside's second argument and the loop's writes; checked by the off case: other addresses differ)
SPHERE_STATICS = [('fixa:s_x', 0x1000fd58, 0x1000fd78), ('fixa:s_y', 0x1000ed58, 0x1000ed78),
                  ('fixa:s_z', 0x1000dd58, 0x1000dd78)]


SPHERE_FOLLOW = [(0x10003ee0, '?FaceOutside@@YA_NPAUsGeometry@@PAMHM@Z'),
                 (0x10004290, '?GetDistance@utl@@YAMAAY02M00000PAUQuat@@@Z'),
                 (0x10004150, '?GetDistance@utl@@YAMAAY02M000PAY02M@Z')]


def _mesh(verts, faces, planes, sphere, dist=1e30):
    """IntersectSphereMesh(geom, s, pt, n, dist) on a real mesh: sGeometry numVertices +0x28, numFaces +0x2C,
    vertices +0x38, faceIndices +0x40, faces +0x44 (planes); FaceOutside / GetDistance run for real (follow)."""
    g, v, fi, pl, s = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {g + 0x28: P(len(verts)) + P(len(faces)), g + 0x38: P(v), g + 0x40: P(fi), g + 0x44: P(pl),
          v: fbytes(*[c for x in verts for c in x]), fi: ibytes(*[c for x in faces for c in x]),
          pl: fbytes(*[c for x in planes for c in x]), s: fbytes(*sphere), obj(7): fbytes(dist)}
    return regs(), args(g, s, obj(5), obj(6), obj(7)), ov


QUAD = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
MESHES = [
    _mesh(QUAD, [(0, 1, 2), (0, 2, 3)], [(0, 0, 1, 0), (0, 0, 1, 0)], (0.5, 0.5, 0.2, 0.5)),
    _mesh(QUAD, [(0, 1, 2), (0, 2, 3)], [(0, 0, 1, 0), (0, 0, 1, 0)], (0.2, 0.7, -0.3, 0.5)),
    _mesh(QUAD, [(0, 1, 2), (0, 2, 3)], [(0, 0, 1, 0), (0, 0, 1, 0)], (5.0, 5.0, 5.0, 0.5)),
    _mesh(QUAD, [(0, 1, 2)], [(0, 0, 1, 0)], (0.6, 0.3, 0.1, 0.5), 0.05),
    _mesh([(0, 0, 0), (0, 0, 1), (0, 1, 0), (2, 0, 0)], [(0, 1, 2), (0, 2, 3)], [(1, 0, 0, 0), (0, 0, -1, 0)],
          (0.1, 0.3, 0.3, 0.4)),
]
# a zero-area face (three points on a line) beside a real one, the sphere touching both
DEGEN = _mesh([(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0)], [(0, 1, 2), (0, 1, 3)], [(0, 0, 1, 0), (0, 0, 1, 0)],
              (0.5, 0.05, 0.05, 0.5))
DEGEN_ONLY = _mesh([(0, 0, 0), (1, 0, 0), (2, 0, 0)], [(0, 1, 2)], [(0, 0, 1, 0)], (0.5, 0.0, 0.05, 0.5))


def _sphere_off(pair):
    name_statics(pair, SPHERE_STATICS)
    return [_sphere_mesh(nv=3, nf=1), _sphere_mesh(nv=3, nf=1, far=False)] + MESHES


CASES += [
    {'name': 'IntersectSphereMesh (meshes)', 'image': 'utils', 'ova': 0x100051a0,
     'sym': '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['KRN-12'], 'entry': 'KRN-12',
     'off': _sphere_off,
     'own_reads': [(obj(0) + 0x38, obj(0) + 0x44)], 'follow': SPHERE_FOLLOW,
     'trigger': lambda pair, f: a_trigger(_sphere_trigger())(pair, f),
     'fix_spec': 'trigger: a geometry without faceIndices / vertices gives false'},
]


def _degen_on(pair, f):
    name_statics(pair, SPHERE_STATICS)
    out = []
    rn = pair.run_new(f, *DEGEN_ONLY, ['FixDegenerateCollisionFaces'], True)
    ro = pair.run_orig(f, *DEGEN_ONLY)
    out.append(('only a zero-area face in reach: no hit (false, dist / pt / n not written; 1.4b: %s)' % (
        'a hit' if ro['regs']['eax'] & 0xff else 'no hit'),
        returned(rn) and rn['regs']['eax'] & 0xff == 0 and written(rn, obj(7)) is None and
        written(rn, obj(5)) is None))
    rn = pair.run_new(f, *DEGEN, ['FixDegenerateCollisionFaces'], True)
    n = [wfloat(rn, obj(6) + 4 * i) for i in range(3)]
    out.append(('a zero-area face beside a real one: the hit is the real face (normal (0, 0, +-1), not zero)',
                returned(rn) and rn['regs']['eax'] & 0xff == 1 and n[2] is not None and abs(n[2]) > 0.5))
    return out


def _degen_off(pair):
    name_statics(pair, SPHERE_STATICS)
    return MESHES + [DEGEN, DEGEN_ONLY]


def _degen_teeth(pair):
    name_statics(pair, SPHERE_STATICS)
    return [DEGEN, DEGEN_ONLY]


CASES += [
    {'name': 'IntersectSphereMesh (FixDegenerateCollisionFaces)', 'image': 'utils', 'ova': 0x100051a0,
     'sym': '?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z', 'ret': 'bool',
     'switches': ['FixDegenerateCollisionFaces'], 'fixes': ['GE-16'], 'entry': 'GE-16',
     'own_reads': [(obj(0) + 0x38, obj(0) + 0x44)], 'follow': SPHERE_FOLLOW,
     'off': _degen_off, 'teeth_cases': _degen_teeth, 'on': _degen_on,
     'fix_spec': 'on (category B, FixDegenerateCollisionFaces): a zero-area face is not a hit; the real face '
                 'beside it still is'},
]


# =========================================================================== Utils.dll: CBSphereFinder::Message (GE-17)
def _bsf(c=(0.0, 0.0, 0.0), r=0.0, sph=(1.0, 2.0, 3.0, 50.0), t=(10.0, 20.0, 30.0), geom=True, visible=1, faces=4):
    """CBSphereFinder::Message(msg, obj, p2): m_pRoot +4, m_c +8, m_r +0x14; sObject geometry +0x28, world +0x6C
    (Transform3D: m[3][3], t[3]), visible +0xAF; sGeometry numFaces +0x2C, center / radius +0x88.  TransformPoint
    (Utils, 0x10002a30) runs for real; VectorInverseTransform and Normalize are Kernel imports (stubs: the root's
    transform leaves v as it is, as an identity root does; Normalize's length is the stub's value, the same on both
    sides, and with the sub-object's radius 50 the "contains the old sphere" branch is taken for every value)."""
    this, o, g, root = obj(0), obj(1), obj(2), obj(3)
    ov = {this: P(obj(4)) + P(root) + fbytes(*c) + fbytes(r),
          o + 0x28: P(g if geom else 0), o + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, *t), o + 0xaf: bytes([visible]),
          g + 0x2c: P(faces), g + 0x88: fbytes(*sph), root + 0x6c: fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)}
    return regs(ecx=this), args(0, o, 0), ov


BSF_FOLLOW = [(0x10002a30, '?TransformPoint@@YAXPAMPAUTransform3D@@0@Z')]
BSF_OK = [_bsf(), _bsf(c=(1.0, 1.0, 1.0), r=2.0), _bsf(geom=False), _bsf(visible=0), _bsf(faces=0),
          _bsf(r=5.0, sph=(1.0, 2.0, 3.0, 0.1)), _bsf(c=(-4.0, 0.0, 2.0), r=1.0, sph=(0.0, 0.0, 0.0, 30.0))]


def _bsf_on(pair, f):
    rn = pair.run_new(f, *_bsf(c=(1.0, 1.0, 1.0), r=2.0), ['FixOrbitCameraCentre'], True)
    ro = pair.run_orig(f, *_bsf(c=(1.0, 1.0, 1.0), r=2.0))
    cn = [wfloat(rn, obj(0) + 8 + 4 * i) for i in range(3)]
    co = [wfloat(ro, obj(0) + 8 + 4 * i) for i in range(3)]
    return [('a sub-object sphere (centre (1, 2, 3), radius 50, at (10, 20, 30)) containing the old one: the centre '
             'becomes its root-space centre (11, 22, 33), radius 50 (1.4b copies the stored centre: %s)' % co,
             returned(rn) and cn == [11.0, 22.0, 33.0] and wfloat(rn, obj(0) + 0x14) == 50.0)]


CASES += [
    {'name': 'CBSphereFinder::Message', 'image': 'utils', 'ova': 0x10005340, 'sym': '?Message@CBSphereFinder@@UAEHHII@Z',
     'ret': 'int', 'switches': ['FixOrbitCameraCentre'], 'fixes': ['GE-17'], 'entry': 'GE-17', 'follow': BSF_FOLLOW,
     'off': a_normal(BSF_OK), 'on': _bsf_on,
     'fix_spec': 'on (category B, FixOrbitCameraCentre): a sub-object sphere that contains the running one gives '
                 'its transformed (root-space) centre, not the stored one'},
]


# =========================================================================== Sound.act: SdPlaylist (GE-03), Mp3Stream (GE-15)
def _plist(play, sounds=True, cur=1, n=3, nxt=0):
    """SdPlaylist: m_fVolume +0x40, m_nFiles +0x178, m_nCurrent +0x17C, m_nNext +0x180, m_ppSounds +0x188, m_bPlay /
    m_bLoop / m_bWait +0x18C; the SoundSourceCtl's virtuals (fake vtable obj(3)): Play [15] (2 args), SetVolume [18],
    Action (one float)."""
    this, arr = obj(0), obj(1)
    ov = {this + 0x40: fbytes(80.0), this + 0x178: P(n) + P(cur) + P(nxt) + P(0) + P(arr if sounds else 0) + b'\x01\x01\x00\x00',
          arr: P(obj(2)) * 4, obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3), 32))
    return regs(ecx=this), args(play), ov


PLIST_POPS = _upd({obj(3) + 0x800 + 16 * i: 4 for i in range(32)}, {obj(3) + 0x800 + 16 * 15: 8})


def _sel(i, nxt, n=3):
    return _plist(0, n=n, nxt=nxt)[0], args(i), _plist(0, n=n, nxt=nxt)[2]


CASES += [
    {'name': 'SdPlaylist::Enable', 'image': 'sound', 'ova': 0x10003c40, 'sym': '?Enable@SdPlaylist@@UAEX_N@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GE-03'], 'entry': 'GE-03', 'pops': PLIST_POPS,
     'off': a_normal([_plist(1), _plist(0), _plist(0, cur=0), _plist(1, sounds=False)]),
     'trigger': lambda pair, f: a_trigger([
         ('stop with no tracks built (m_ppSounds NULL: an empty playlist): only m_bPlay / m_bWait cleared, no read '
          'through NULL', *_plist(0, sounds=False),
          lambda rn, ro: returned(rn) and not rn['calls'] and
          set(rn['writes']) <= {obj(0) + 0x18c, obj(0) + 0x18e})])(pair, f),
     'fix_spec': 'trigger: Enable(false) without a track array stops nothing and reads no track'},
    {'name': 'SdPlaylist::Select', 'image': 'sound', 'ova': 0x10003e10, 'sym': '?Select@SdPlaylist@@UAEXH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GE-03'], 'entry': 'GE-03',
     'off': a_normal([_sel(1, 0), _sel(-1, 2), _sel(-2, 2), _sel(-3, 0), _sel(5, 1), _sel(-2, 1), _sel(0, 0, n=0)]),
     'trigger': lambda pair, f: a_trigger([
         ('"previous" (-2) from track 0 of 3: track 2 (1.4b: -1, later read as m_ppSounds[-1])', *_sel(-2, 0),
          lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x180) == 2)])(pair, f),
     'fix_spec': 'trigger: Select(-2) from track 0 wraps to the last track'},
]


def _mp3(pos, ln, data=b'', fread_n=0):
    """Mp3Stream: m_pFile +4, m_buf[0x8000] +8, m_nPos +0x8008, m_nLen +0x800C; fread (msvcr71) is a stub answering
    fread_n (no bytes are stored by it)."""
    this = obj(0)
    ov = {this + 4: P(obj(1)), this + 0x8008: P(pos) + P(ln)}
    if data:
        ov[this + 8] = data
    return regs(ecx=this), args(obj(2)), ov, {'imp:msvcr71.dll!fread': fread_n}


MP3_FRAME = b'\x00\x11\xff\xfb\x90\x00' + bytes(40)


CASES += [
    {'name': 'Mp3Stream::Fill', 'image': 'sound', 'ova': 0x10001060, 'sym': '?Fill@Mp3Stream@@QAEHXZ', 'ret': 'int',
     'switches': [], 'fixes': ['GE-15'], 'entry': 'GE-15',
     'off': lambda: _no_fread_intrinsic() or [_mp3(4, 46, MP3_FRAME, 100), _mp3(0, 0, b'', 0), _mp3(46, 46, MP3_FRAME, 7), _mp3(10, 46, MP3_FRAME, 0)],
     'trigger': lambda pair, f: _no_fread_intrinsic() or with_rets({'imp:msvcr71.dll!fread': 5}, lambda: a_trigger([
         ('the position past the data (pos 50, len 46): the length becomes 0 + the read (5), no 4 GB memmove (1.4b: '
          'len - pos wraps)', *_mp3(50, 46, MP3_FRAME, 5)[:3],
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and wint(rn, obj(0) + 0x8008) == 0 and
          wint(rn, obj(0) + 0x800c) == 5)])(pair, f)),
     'fix_spec': 'trigger: Fill with the position past the data keeps nothing and reads anew'},
    {'name': 'Mp3Stream::Sync', 'image': 'sound', 'ova': 0x100010e0, 'sym': '?Sync@Mp3Stream@@QAEHPAI@Z', 'ret': 'int',
     'switches': [], 'fixes': ['GE-15'], 'entry': 'GE-15',
     'off': lambda: _no_fread_intrinsic() or [_mp3(0, 46, MP3_FRAME, 0), _mp3(1, 46, MP3_FRAME, 0), _mp3(3, 46, MP3_FRAME, 0)],
     'trigger': lambda pair, f: _no_fread_intrinsic() or with_rets({'imp:msvcr71.dll!fread': 0}, lambda: a_trigger([
         ('2 valid bytes left and the file at its end (fread 0): 1 (end), no header read past the data',
          *_mp3(44, 46, MP3_FRAME, 0)[:3],
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 1 and written(rn, obj(2)) is None and
          not any(obj(0) + 8 + 46 <= a < obj(0) + 8 + 0x8000 for a, _ in rn['reads']))])(pair, f)),
     'fix_spec': 'trigger: Sync with fewer than 4 valid bytes refills first and ends (1) at the end of the file'},
]


# =========================================================================== Kernel.dll: EngAlloc (KRN-10), gliReadTGA (GE-24)
MALLOC, MSIZE = 'imp:msvcr71.dll!malloc', 'imp:msvcr71.dll!_msize'


def _ealloc(size, got):
    return regs(), args(size, 0, 0), {}, {MALLOC: got, MSIZE: 64}


CASES += [
    {'name': 'EngAlloc', 'image': 'kernel', 'ova': 0x1000c5b0, 'sym': '?EngAlloc@@YAPAXIPBDH@Z', 'ret': 'ptr',
     'switches': [], 'fixes': ['KRN-10'], 'entry': 'KRN-10',
     'off': lambda: [_ealloc(16, obj(1)), _ealloc(0, obj(1)), _ealloc(0x10000, obj(2))],
     'trigger': lambda pair, f: with_rets({MALLOC: 0, MSIZE: 64}, lambda: a_trigger([
         ('malloc fails (NULL): NULL, no _msize(NULL) (1.4b passes NULL to _msize: the CRT\'s invalid-parameter '
          'path) and allocsize unchanged', *_ealloc(32, 0)[:3],
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not calls_to(rn, '_msize') and
          not rn['writes'])])(pair, f)),
     'partial': 'the size-0 case keeps 1.4b\'s NULL (FIX_STATUS: partly fixed)',
     'fix_spec': 'trigger: a failed malloc gives NULL without _msize(NULL)'},
]

ENGALLOC_IN = '?EngAlloc@@YAPAXIPBDH@Z'


def _tga(itype, bpp, w, h, cmap=None, desc=0x20, pix=b''):
    """gliReadTGA(data): the 18-byte TGA header (idLength, colorMapType, imageType, cmap index / length / entry
    size, origin, width, height, bpp, descriptor), then the colour map and the pixels."""
    cm_len, cm_type = (len(cmap) // 3, 1) if cmap else (0, 0)
    hdr = bytes([0, cm_type, itype, 0, 0, cm_len & 0xff, cm_len >> 8, 24 if cmap else 0, 0, 0, 0, 0,
                 w & 0xff, w >> 8, h & 0xff, h >> 8, bpp, desc])
    return regs(), args(obj(0)), {obj(0): hdr + (cmap or b'') + pix + bytes(64)}


TGA_OK = [_tga(2, 24, 2, 2, pix=bytes(range(12))), _tga(2, 32, 2, 1, pix=bytes(range(8))),
          _tga(3, 8, 3, 1, pix=b'\x01\x02\x03'), _tga(1, 8, 2, 1, cmap=bytes(range(6)), pix=b'\x00\x01'),
          _tga(10, 24, 2, 1, pix=b'\x81\x10\x20\x30'), _tga(7, 8, 1, 1)]


TGA_FOLLOW = [(0x1000c5b0, ENGALLOC_IN), (None, '__allmul')]     # (EngAlloc = operator new; 1.4b mostly inlines it; our 64-bit test)


def _tga_cases():
    return [c + ({MALLOC: obj(1), MSIZE: 64},) for c in TGA_OK]


def _tga_trigger(pair, f):
    out = with_rets({MALLOC: obj(1), MSIZE: 64}, lambda: a_trigger([
        ('65535 x 65535 x 32 bit (16 GB: 1.4b\'s int size wraps): NULL, no pixel block allocated',
         *_tga(2, 32, 0xffff, 0xffff),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and len(calls_to(rn, 'malloc')) == 0)])(pair, f))
    out += with_rets({MALLOC: 0, MSIZE: 0}, lambda: a_trigger([
        ('the pixel allocation fails (NULL): NULL, nothing written through NULL', *_tga(2, 24, 2, 2, pix=bytes(12)),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not any(a < 0x10000 for a in rn['writes'])),
        ('the colour-map allocation fails (NULL): NULL, nothing written through NULL',
         *_tga(1, 8, 2, 1, cmap=bytes(6), pix=b'\x00\x01'),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not any(a < 0x10000 for a in rn['writes']))])(pair, f))
    return out


CASES += [
    {'name': 'gliReadTGA', 'image': 'kernel', 'ova': 0x1001bf50, 'sym': '?gliReadTGA@@YAPAUgliGenericImage@@PAD@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['GE-24'], 'entry': 'GE-24', 'off': lambda: _no_fread_intrinsic() or _tga_cases(), 'follow': TGA_FOLLOW,
     'trigger': lambda pair, f: _no_fread_intrinsic() or _tga_trigger(pair, f),
     'partial': 'gliReadTGA (the Caustics.cpp img->pixels test is COL-74\'s)',
     'fix_spec': 'trigger: a pixel block over 1 GB and failed colour-map / pixel allocations give NULL'},
]


FREAD = 'imp:msvcr71.dll!fread'


IMG_DTOR = '??1gliGenericImage@@QAE@XZ'
MY_INTRINSICS = (FREAD, IMG_DTOR)


def _no_fread_intrinsic(**kw):
    """The scripted intrinsics of this module (cAnswer::Load's fread, sTexture::Load's early return at the image's
    destructor) are global: every case here meeting those callees first removes them, then installs its own (kw:
    {name: code})."""
    import emucheck
    for n in MY_INTRINSICS:
        emucheck.INTRINSICS.pop(n, None)
    emucheck.INTRINSICS.update(kw.get('code', {}))


# =========================================================================== Kernel.dll: sGeometry::Load (KRN-05, K-TMAP)
def _geo_chunk(verts, faces, tcs=(), blocks=b'', nv=None, nf=None, ntc=None):
    """A sGeometry chunk: ID (8), flags (1), numVertices + 12-byte vertices, numFaces + 13-byte faces (3 vertex
    indices, 3 texture-coordinate indices as shorts, the material byte), numTexCoords + 8-byte coordinates, then the
    TMAP / NORM blocks.  The allocations (new: EngAlloc) are stubs answering pointers of their own (the same on both
    sides); ComputeNormals / ComputeBoundingBox are stubs."""
    b = P(0x1234) + P(0x5678) + b'\x02' + P(len(verts) if nv is None else nv) + fbytes(*[c for v in verts for c in v])
    b += P(len(faces) if nf is None else nf) + b''.join(struct.pack('<6HB', *f) for f in faces)
    b += P(len(tcs) if ntc is None else ntc) + fbytes(*[c for t in tcs for c in t]) + blocks
    return b


def _geo(chunk, size=None):
    this = obj(0)
    ov = {this + 0x28: bytes(0x80), obj(1): chunk + bytes(16)}
    return regs(ecx=this), args(obj(1), len(chunk) if size is None else size), ov


TRI = [(0, 0, 0), (1, 0, 0), (0, 1, 0)]
F1 = [(0, 1, 2, 0, 1, 2, 0)]
F2 = [(0, 1, 2, 0, 1, 2, 1), (2, 1, 0, 2, 1, 0, 0)]
TC3 = [(0, 0), (1, 0), (0, 1)]


def _tmap(sets):
    return b'TMAP' + bytes([len(sets)]) + b''.join(bytes([k]) + d for k, d in sets)


GEO_OK = [_geo(_geo_chunk(TRI, F1, TC3)), _geo(_geo_chunk(TRI, F2, TC3)), _geo(_geo_chunk(TRI, F1)),
          _geo(_geo_chunk(TRI, F2, TC3, _tmap([(2, struct.pack('<6H', 0, 1, 2, 2, 1, 0))]))),
          _geo(_geo_chunk(TRI, F1, TC3, b'NORM' + fbytes(0, 0, 1, 0, 0, 1, 0, 0, 1))),
          _geo(_geo_chunk([], []))]


def _alloc_calls(r):
    return [c for c in r['calls'] if any('??2' in n or '??_U' in n or 'EngAlloc' in n for n in c['callee'])]


def _geo_trigger():
    this = obj(0)
    big_v = _geo_chunk(TRI, F1, TC3, nv=0x10000000)
    big_f = _geo_chunk(TRI, F1, TC3, nf=0x7ffffff)
    bad_ix = _geo_chunk(TRI, [(0, 9, 2, 0, 1, 2, 0)], TC3)
    set0 = _geo_chunk(TRI, F1, TC3, _tmap([(0, struct.pack('<3H', 0, 1, 2))]))
    cut_set = _geo_chunk(TRI, F2, TC3, b'TMAP\x02\x02' + struct.pack('<6H', 0, 1, 2, 2, 1, 0))
    cut_norm = _geo_chunk(TRI, F1, TC3, b'NORM' + fbytes(0, 0, 1))

    def faces_block_untouched(rn):
        fb = wint(rn, this + 0x44)
        fb = fb & 0xffffffff if fb is not None else None
        return fb is not None and not any(fb <= a < fb + 16 for a in rn['writes'])

    def fi0(rn):
        p = wint(rn, this + 0x40)
        p = p & 0xffffffff if p is not None else None
        return p is not None and [wint(rn, p + 4 * i) for i in range(3)]

    return [('numVertices 0x10000000 in a 0x60-byte chunk: 0, numVertices 0, nothing allocated (1.4b: a 3 GB block '
             'and its copy)', *_geo(big_v),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and wint(rn, this + 0x28) == 0 and not _alloc_calls(rn)),
            ('numFaces 0x7FFFFFF: 0, numFaces 0', *_geo(big_f),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and wint(rn, this + 0x2c) == 0),
            ('a face naming vertex 9 of 3: that index becomes 0', *_geo(bad_ix),
             lambda rn, ro: returned(rn) and fi0(rn) == [0, 0, 2]),
            ('a TMAP set byte 0 (set -1): skipped, the faces block (tcIndex[-1]) not written', *_geo(set0),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == len(set0) and faces_block_untouched(rn)),
            ('a TMAP header announcing 2 sets with the data of one: the load ends at the chunk end (n = size)',
             *_geo(cut_set), lambda rn, ro: returned(rn) and rn['regs']['eax'] == len(cut_set)),
            ('a NORM block shorter than numVertices normals: ends at the chunk end, the block not copied',
             *_geo(cut_norm), lambda rn, ro: returned(rn) and rn['regs']['eax'] == len(cut_norm) and
             not calls_to(rn, 'memcpy')[2:])]


CASES += [
    {'name': 'sGeometry::Load', 'image': 'kernel', 'ova': 0x10009d60, 'sym': '?Load@sGeometry@@UAEHPADH@Z',
     'ret': 'int', 'switches': [], 'fixes': ['KRN-05', 'K-TMAP'], 'entry': 'KRN-05', 'off': a_normal(GEO_OK),
     'follow': [(0x1000c5b0, ENGALLOC_IN)],
     'trigger': lambda pair, f: a_trigger(_geo_trigger())(pair, f),
     'partial': 'sGeometry::Load (the sObject::Load colours and cEngAnswer::Answer\'s material / sector IDs are the '
                'cases sObject::Load and cEngAnswer::Answer)',
     'fix_spec': 'trigger: vertex / face counts past the chunk give 0; a vertex index past the vertices becomes 0; '
                 'TMAP set 0 is skipped; TMAP / NORM data past the chunk end the load'},
]


# =========================================================================== Kernel.dll: cEngAnswer::Answer (KRN-14, KRN-02, KRN-05, KRN-06)
class Seq:
    """A stub return value that changes call by call (emucheck packs RET_OF values with struct: __index__), for a
    callee whose calls need different answers; reset() before each run."""
    def __init__(self, *vals, cycle=False):
        self.vals, self.i, self.cycle = vals, 0, cycle

    def reset(self):
        self.i = 0
        return self

    def __index__(self):
        v = self.vals[self.i % len(self.vals) if self.cycle else min(self.i, len(self.vals) - 1)]
        self.i += 1
        return v


FINDBYPID = '?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z'
FINDBYID = '?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'     # (FindBypID is inlined: its FindByID call)
NEWTEX = '?NewTexture@@YAPAUsTexture@@PAD0W4MatFlag@@W4TexFormat@@@Z'
RC_GET = '?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
RC_CREATE = '?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'
ADDSECTOR = 'AddVisibleSectorID'


def _ans(cmd, sub, chunk, pending=0, from_file=1):
    """cEngAnswer::Answer(cmd, sub, size): data +0x2010, dataSize +0x2014, pendingTex +0x2230, fromFile +0x2234,
    merging +0x2238, world +0x223C, root +0x2240, objectList / materialList / geometryList +0x2244 (each a pointer to
    the list head: obj(6)).  new (EngAlloc, followed) gets malloc's obj(5), an instance whose vtable is the fake
    obj(4) (Load [7]: 2 args)."""
    this = obj(0)
    ov = {this + 0x2010: P(obj(1) if chunk is not None else 0) + P(len(chunk or b'')),
          this + 0x2230: P(pending) + P(from_file) + P(0) + P(obj(10)) + P(obj(10)) + P(obj(6)) * 3,
          obj(6): P(obj(7)), obj(5): P(obj(4)) + bytes(0xc0), obj(9): bytes(0x40), obj(11) + 0x12: struct.pack('<H', 1002)}
    if chunk:
        ov[obj(1)] = chunk + bytes(16)
    ov.update(fake_vtable(obj(4)))
    return regs(ecx=this), args(cmd, sub, len(chunk or b'')), ov


ANS_POPS = _upd({obj(4) + 0x800 + 16 * i: 4 for i in range(24)}, {obj(4) + 0x800 + 16 * 7: 8, obj(14) + 0x800 + 16 * 10: 28})
ANS_RETS = {'??0sObject@@QAE@PAU0@PAUsGeometry@@PAPAUsRuntimeInstance@@@Z': obj(5),     # (a ctor answers this)
            '??0sSectorAlignedBox@@QAE@PAUsObject@@PAUsGeometry@@PAPAUsRuntimeInstance@@@Z': obj(5),
            FINDBYPID: obj(9), FINDBYID: 0, MALLOC: obj(5), MSIZE: 0x100, NEWTEX: obj(12), RC_GET: obj(11), RC_CREATE: obj(5)}


def _obj_chunk(nmat, mats=b'', tail=b''):
    """cmd 4: ID (8), parent ID (8: 0 = the root), geometry ID (8), then (2 bytes on) 40 bytes of flags / transform,
    the material count and IDs (8 each), the vertex-colour count and colours, then the kind's own data."""
    return P(0x11) + P(0x22) + bytes(8) + bytes(8) + bytes(2) + bytes(40 - 16) + P(nmat) + mats + tail


def _box_tail(count, ids):
    return P(0) + b'\x00' + fbytes(0, 0, 0, 1, 1, 1) + P(count) + b''.join(P(a) + P(b) for a, b in ids)


MATS = P(0x61) + P(0x62) + P(0x63) + P(0x64)     # (found: obj(9); ID 0 or none would store &stdmat, an image address)
ANS_OK = [_ans(4, 100, _obj_chunk(1, MATS[:8], P(0))), _ans(4, 100, _obj_chunk(2, MATS, P(0))),
          _ans(4, 3, _obj_chunk(1, MATS[:8], _box_tail(2, [(1, 2), (3, 4)]))), _ans(0, 3, P(7)),
          _ans(3, 0, P(1) * 8, pending=obj(8)), _ans(3, 0, P(1) * 8, pending=0)]


def _found_by_id(nmat):
    """FindByID along one run (FindBypID is followed on both sides; 1.4b inlines it at the material lookups),
    repeated for each side: the object-exists test finds nothing, the geometry and the materials are found (obj(9))."""
    return Seq(0, *[obj(9)] * (1 + nmat), cycle=True)


WORLDID = [('fixa:worldID', 0x100680d0, 0x1006b120)]     # (Load.cpp's static worldID: the root sector's ID)


def _ans_cases(pair):
    name_statics(pair, WORLDID)
    n = [1, 2, 1, 0, 0, 0]
    return [c + (_upd(ANS_RETS, {FINDBYID: _found_by_id(k)}),) for c, k in zip(ANS_OK, n)]


PD3D = (0x100775a0, '?pD3D@@3PAUIDirect3D9@@A')


def _d3d_refusing():
    """pD3D: a fake IDirect3D9 (vtable obj(14)) whose CheckDeviceFormat [10] (stdcall, 7 dwords) fails."""
    ov = {obj(13): P(obj(14))}
    ov.update(fake_vtable(obj(14)))
    return [(PD3D[0], PD3D[1], P(obj(13)))], ov, {slot(obj(14), 10): 0x8876086a}


def _ans_run(pair, f, case, rets, check, data=()):
    """1.4b and ours (Enabled=1) on one input; Seq values restart for each side."""
    rg, a, ov = case
    seqs = [v for v in rets.values() if isinstance(v, Seq)]
    out = {}
    pair.data = data
    try:
        for side in ('orig', 'new'):
            for s in seqs:
                s.reset()
            out[side] = with_rets(rets, lambda: pair.run_orig(f, rg, a, ov) if side == 'orig' else
                                  pair.run_new(f, rg, a, ov, (), True))
    finally:
        pair.data = ()
    return check(out['new'], out['orig']), out['orig']['outcome']


def _ans_trigger(pair, f):
    name_statics(pair, WORLDID)
    this = obj(0)
    d3d_data, d3d_ov, d3d_rets = _d3d_refusing()
    tex3 = _ans(3, 0, P(1) * 8, pending=obj(8))
    tex3[2].update(d3d_ov)
    tex3[2][this + 0x2220] = P(0) + P(0xc00) + P(0x51) + P(0x52)
    items = [
        ('an object chunk (cmd 4) arriving without data (an empty chunk): 0, nothing read through NULL',
         _ans(4, 100, None), ANS_RETS,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not rn['calls']),
        ('texture data (cmd 3) in the compressed format the device refuses (NewTexture 0): pendingTex cleared, no '
         'refcount write through NULL', tex3, _upd(ANS_RETS, d3d_rets),
         lambda rn, ro: returned(rn) and wint(rn, this + 0x2230) == 0 and not any(a < 0x10000 for a in rn['writes'])),
        ('an object chunk with 0x10000000 material IDs in 0x4C bytes: 0, no material pointer written',
         _ans(4, 100, _obj_chunk(0x10000000, bytes(8), P(0))), ANS_RETS,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and no_writes(rn, obj(1), obj(1) + 0x1000)),
        ('a sector box listing 1000 visible sectors with 2 in the chunk: the 2 and the two own IDs only',
         _ans(4, 3, _obj_chunk(1, MATS[:8], _box_tail(1000, [(1, 2), (3, 4)]))), ANS_RETS,
         lambda rn, ro: returned(rn) and len(calls_to(rn, ADDSECTOR)) == 4),
        ('a sub-object controller (category 1002) whose class creation fails (Create 0): 0, no ID copied to NULL',
         _ans(10, 9, P(0x31) + P(0x32) + P(0x41) + P(0x42) + b'\x00' + b'Unknown\0'),
         _upd(ANS_RETS, {FINDBYID: Seq(obj(9), 0), RC_CREATE: 0}),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not any(a < 0x10000 for a in rn['writes'])),
        ('texture data (cmd 3) to save (not from a file) while tex/ cannot be written (fopen 0 twice) and no '
         'WriteMessage callback is set: 0, no fwrite / fclose on NULL (KRN-04)',
         _ans(3, 0, P(1) * 8, pending=obj(8), from_file=0), _upd(ANS_RETS, {'imp:msvcr71.dll!fopen': 0}),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not calls_to(rn, 'fwrite') and
         calls_to(ro, 'fwrite'))]
    out = []
    for desc, case, rets, check in items:
        ok, oo = _ans_run(pair, f, case, rets, check, d3d_data if case is tex3 else ())
        out.append(('%s (1.4b: %s)' % (desc, oo), ok))
    return out


CASES += [
    {'name': 'cEngAnswer::Answer', 'image': 'kernel', 'ova': 0x100078a0, 'sym': '?Answer@cEngAnswer@@UAEHHHH@Z',
     'ret': 'int', 'switches': [], 'fixes': ['KRN-14', 'KRN-02', 'KRN-05', 'KRN-06', 'KRN-04'], 'entry': 'KRN-14',
     'follow': [(0x1000c5b0, ENGALLOC_IN), (None, NEWTEX), (0x10001790, FINDBYPID)], 'pops': ANS_POPS, 'off': _ans_cases, 'trigger': _ans_trigger,
     'own_reads': [(obj(0) + 0x2010, obj(0) + 0x2014)],
     'fix_spec': 'trigger: a data-less chunk returns 0; a failed NewTexture clears pendingTex; material / sector '
                 'IDs past the chunk are refused / not read; a failed controller creation returns 0'},
]


# =========================================================================== Kernel.dll: cAnswer::Load (KRN-14, the file side)
FREAD_STATE = obj(15)     # [calls so far, the header's three dwords]


def _fread_code():
    """A cdecl fread(buf, size, n, f) for cAnswer::Load: the first call writes the header at FREAD_STATE + 4 and
    returns 12, the second returns n (the chunk data read: its bytes are not written), later calls 0 (end of file)."""
    x = struct.pack('<I', FREAD_STATE)
    return (b'\xa1' + x + b'\xff\x05' + x +                       # mov eax, [X]; inc dword [X]
            b'\x85\xc0\x75\x1b' +                                 # test eax, eax; jnz L1
            b'\x8b\x4c\x24\x04' +                                 # mov ecx, [esp + 4]
            b'\x8b\x15' + struct.pack('<I', FREAD_STATE + 4) + b'\x89\x11' +
            b'\x8b\x15' + struct.pack('<I', FREAD_STATE + 8) + b'\x89\x51\x04' +
            b'\xb8\x0c\x00\x00\x00\xc3' +                         # (the third dword below) mov eax, 12; ret
            b'\x48\x75\x05' +                                     # L1: dec eax; jnz L2
            b'\x8b\x44\x24\x0c\xc3' +                             # mov eax, [esp + 12]; ret
            b'\x31\xc0\xc3')                                      # L2: xor eax, eax; ret


def _fread_code_full():
    """_fread_code with the header's third dword too (patched in: one more load / store before mov eax, 12)."""
    c = _fread_code()
    third = b'\x8b\x15' + struct.pack('<I', FREAD_STATE + 12) + b'\x89\x51\x08'
    i = c.index(b'\xb8\x0c\x00\x00\x00\xc3')
    c = c[:i] + third + c[i:]
    return c.replace(b'\x85\xc0\x75\x1b', b'\x85\xc0\x75' + bytes([0x1b + len(third)]))


def _cload(header, data=obj(3)):
    """cAnswer::Load(file): fopen gives obj(2); CheckVersion ([2], 1 arg) a nonzero stub; Answer [1] (3 args)."""
    _no_fread_intrinsic(code={FREAD: _fread_code_full()})
    this = obj(0)
    ov = {this: P(obj(4)), this + 0x2010: P(data) + P(0x55), FREAD_STATE: P(0) + b''.join(P(h) for h in header),
          obj(1): b'x.dat\0'}
    ov.update(fake_vtable(obj(4)))
    return regs(ecx=this), args(obj(1)), ov


CLOAD_POPS = _upd({obj(4) + 0x800 + 16 * i: 4 for i in range(24)}, {obj(4) + 0x800 + 16 * 1: 12})
CLOAD_RETS = {'imp:msvcr71.dll!fopen': obj(2), slot(obj(4), 2): 1}


def _cload_off():
    return [_cload((1, 2, 4)) + (CLOAD_RETS,), _cload((4, 100, 0x40)) + (CLOAD_RETS,),
            _cload((1, 2, 4), data=0) + (CLOAD_RETS,), _cload((1, 2, 20000000)) + (CLOAD_RETS,)]


def _cload_trigger(pair, f):
    def answers(r):
        return calls_to(r, 'indirect:0x%08x' % (obj(4) + 0x810))

    def check(rn, ro):
        names = [sorted(c['callee'])[0] for c in rn['calls']]
        frees = [c['args'][0] for c in rn['calls'] if '??3@YAXPAX@Z' in c['callee']]
        first_answer = names.index('indirect:0x%08x' % (obj(4) + 0x810)) if answers(rn) else -1
        return (returned(rn) and len(answers(rn)) == 2 and frees == [obj(3)] and
                names.index('??3@YAXPAX@Z') < first_answer and wint(rn, obj(0) + 0x2010) == 0)
    return with_rets(CLOAD_RETS, lambda: a_trigger([
        ('an empty chunk (begin: 0, 0, size 0) after a chunk\'s data: the old data freed and cleared before the '
         'dispatch (1.4b: Answer sees the previous chunk\'s data, then frees it once at the end)', *_cload((0, 0, 0)),
         check)])(pair, f))


CASES += [
    {'name': 'cAnswer::Load', 'image': 'kernel', 'ova': 0x10047270, 'sym': '?Load@cAnswer@@QAE_NPAD@Z', 'ret': 'bool',
     'switches': [], 'fixes': ['KRN-14'], 'entry': 'KRN-14',
     'follow': [(0x1000c5b0, '??2@YAPAXI@Z'), (None, ENGALLOC_IN)],     # (our plain new calls EngAlloc; 1.4b inlines it)
     'pops': CLOAD_POPS,
     'off': _cload_off, 'trigger': _cload_trigger,
     'fix_spec': 'trigger: an empty chunk frees and clears the previous data before it is dispatched'},
]


# =========================================================================== Kernel.dll: sObject::Load (KRN-05: the vertex colours)
def _oload(ncol, nvert=4, existing=True, geometry=True, nmat=1):
    """sObject::Load(data, size): this obj(0) (geometry +0x28); the geometry obj(1) (numVertices +0x28, numFaces
    +0x2C, numMaterials +0x34, faceFlags +0x58 -> obj(8) (material 0), materials +0x5C (0: none old), vertexColors
    +0x64 -> obj(7) or 0, GEO_FLAGS +0xA5 0); the chunk obj(2): ID, flags, position, rotation, the material count
    and pointers (8 bytes each, to obj(9)), the colour count and colours."""
    this, g = obj(0), obj(1)
    chunk = P(0x11) + P(0x22) + bytes(16) + b'\x00\x01' + fbytes(1, 2, 3, 0, 0, 0) + P(nmat)
    chunk += b''.join(P(obj(9)) + P(0) for _ in range(nmat)) + P(ncol) + b''.join(P(0x112233 + i) for i in range(ncol))
    gb = bytearray(0xb0)
    struct.pack_into('<ii', gb, 0x28, nvert, 1)
    struct.pack_into('<I', gb, 0x58, obj(8))
    struct.pack_into('<I', gb, 0x64, obj(7) if existing else 0)
    ov = {this: bytes(0xb4), this + 0x28: P(g if geometry else 0), g: bytes(gb), obj(8): bytes(4), obj(9): bytes(0x40),
          obj(7): b'\xaa' * 64, obj(2): chunk + bytes(32)}
    return regs(ecx=this), args(obj(2), len(chunk)), ov


OLOAD_OK = [_oload(4), _oload(6), _oload(0), _oload(4, geometry=False), _oload(4, existing=False), _oload(4, nmat=2)]


def _oload_trigger():
    def colours_written(rn):
        return sorted({(a - obj(7)) // 4 for a in rn['writes'] if obj(7) <= a < obj(7) + 64})
    return [('2 colours for 4 vertices into the existing colour array: entries 0 and 1 only (1.4b: 4, the last two '
             'from the bytes past the chunk)', *_oload(2),
             lambda rn, ro: returned(rn) and colours_written(rn) == [0, 1] and colours_written(ro) == [0, 1, 2, 3])]


CASES += [
    {'name': 'sObject::Load', 'image': 'kernel', 'ova': 0x10009600, 'sym': '?Load@sObject@@UAEHPADH@Z', 'ret': 'int',
     'switches': [], 'fixes': ['KRN-05'], 'entry': 'KRN-05',
     'follow': [(0x1000c5b0, ENGALLOC_IN), (None, '?InitTransform@@YAXAAUTransform3D@@_N1@Z'),     # (inlined
                (0x1000a320, '?Rotate@Transform3D@@QAEXIMH@Z'), (0x1000a2a0, '?Init@Transform3D@@QAEX_N0@Z'),  # differently)
                (0x1000a930, '?MatrixProduct@@YAXAAY122M00@Z')],
     'off': a_normal(OLOAD_OK), 'trigger': lambda pair, f: a_trigger(_oload_trigger())(pair, f),
     'partial': 'sObject::Load (the vertex colours: n < numVertices)',
     'fix_spec': 'trigger: a short colour list fills only its own entries of an existing colour array'},
]


# =========================================================================== Kernel.dll: sGeometry's copy constructor (KRN-03)
def _gcopy(ntc, shared_tc=True, shared_v=False, colours=False):
    """sGeometry::sGeometry(sGeometry &o): this obj(0); o obj(1) with numVertices 3, numFaces 1, numTexCoords ntc,
    numMaterials 1 (materials -> obj(8) -> obj(9)), vertices obj(2), texCoords obj(3) (ntc * 12 bytes readable),
    a controller obj(4) (next 0, target +0x2C) aimed at the texture coordinates (sharedFlags 2) or the vertices."""
    this, o = obj(0), obj(1)
    gb = bytearray(0xb0)
    struct.pack_into('<iiii', gb, 0x28, 3, 1, ntc, 1)
    struct.pack_into('<II', gb, 0x38, obj(2), obj(5))
    struct.pack_into('<I', gb, 0x44, obj(6))
    struct.pack_into('<II', gb, 0x5c, obj(8), obj(3))
    struct.pack_into('<I', gb, 0x64, obj(10) if colours else 0)
    struct.pack_into('<I', gb, 0x24, obj(4) if (shared_tc or shared_v) else 0)
    cb = bytearray(0x40)
    struct.pack_into('<I', cb, 0x2c, obj(3) if shared_tc else obj(2))
    ov = {this: bytes(0xb0), o: bytes(gb), obj(4): bytes(cb), obj(8): P(obj(9)), obj(9): bytes(0x40),
          obj(2): fbytes(*range(9)), obj(3): fbytes(*range(ntc * 3)) + b'\x77' * 16, obj(5): fbytes(*range(9)),
          obj(6): bytes(16), obj(10): bytes(12)}
    return regs(ecx=this), args(o), ov


GCOPY_OK = [_gcopy(3, shared_tc=False), _gcopy(3, shared_tc=False, shared_v=True), _gcopy(0),
            _gcopy(0, shared_tc=False, colours=True)]


def _gcopy_trigger():
    def tc_copied(rn):
        p = wint(rn, obj(0) + 0x60)
        p = p & 0xffffffff if p is not None else None
        return p is not None and max([a - p for a in rn['writes'] if p <= a < p + 0x100] or [-1]) + 1
    return [('a clone sharing animated texture coordinates (3 of them): 24 bytes copied (1.4b: 36, past the block)',
             *_gcopy(3), lambda rn, ro: returned(rn) and tc_copied(rn) == 24 and tc_copied(ro) == 36)]


CASES += [
    {'name': 'sGeometry::sGeometry(sGeometry &)', 'image': 'kernel', 'ova': 0x1000c9b0, 'sym': '??0sGeometry@@QAE@AAU0@@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['KRN-03'], 'entry': 'KRN-03', 'follow': [(0x1000c5b0, ENGALLOC_IN)],
     'off': a_normal(GCOPY_OK), 'trigger': lambda pair, f: a_trigger(_gcopy_trigger())(pair, f),
     'fix_spec': 'trigger: the texture coordinates of a vertex-sharing clone are copied as numTexCoords * 8 bytes'},
]


# =========================================================================== Kernel.dll: cEngAnswer::CreateTexture (KRN-04)
GETTEX = '?GetTexture@sTextureManager@@QAEPAUsTexture@@PAD@Z'
CTEX_RETS = {'imp:msvcr71.dll!strchr': 0, GETTEX: 0, 'imp:msvcr71.dll!_stat': 0, 'imp:msvcr71.dll!fopen': obj(2),
             'imp:msvcr71.dll!ftell': 16, MALLOC: obj(5), MSIZE: 16}


def _ctex(name, rets=None, fmt=0x101):
    """cEngAnswer::CreateTexture(name, time, format): path +0x2020 (0x200 bytes); a texture found by GetTexture,
    else _stat / fopen / ftell / fread of the file and a new sTexture (its ctor a stub)."""
    this = obj(0)
    ov = {this + 0x2020: bytes(0x210), obj(1): name + b'\0', obj(5): bytes(32)}
    return regs(ecx=this), args(obj(1), 1000, fmt), ov, _upd(CTEX_RETS, rets or {})


def _rows_with_rets(rows):
    """a_trigger for rows (desc, regs, args, ov, rets, check): each row run with its stub returns."""
    def run(pair, f):
        out = []
        for desc, rg, a, ov, rets, check in rows:
            out += with_rets(rets, lambda: a_trigger([(desc, rg, a, ov, check)])(pair, f))
        return out
    return run


CTEX_OK = [_ctex(b'a.tga', {GETTEX: obj(9)}), _ctex(b'a.tga', {'imp:msvcr71.dll!_stat': 0xffffffff}), _ctex(b'a.tga'),
           _ctex(b'x' * 0x1fb, {GETTEX: obj(9)})]


def _ctex_trigger():
    return [('a 0x1FC-character name (path "tex/" + name + NUL: 0x201 bytes): 0, nothing looked up (1.4b: strcat '
             'past path[0x200])', *_ctex(b'x' * 0x1fc, {GETTEX: obj(9)}),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not calls_to(rn, 'GetTexture')),
            ('_stat finds the file, fopen fails (a locked file): 0, no fseek / ftell / fread on NULL',
             *_ctex(b'a.tga', {'imp:msvcr71.dll!fopen': 0}),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not calls_to(rn, 'fseek') and
             not calls_to(rn, 'fread') and calls_to(ro, 'fseek'))]


CASES += [
    {'name': 'cEngAnswer::CreateTexture', 'image': 'kernel', 'ova': 0x10007690,
     'sym': '?CreateTexture@cEngAnswer@@QAEPAUsTexture@@PADII@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['KRN-04'],
     'entry': 'KRN-04', 'follow': [(0x1000c5b0, ENGALLOC_IN), (None, NEWTEX)], 'off': lambda: CTEX_OK,
     'trigger': lambda pair, f: _rows_with_rets(_ctex_trigger())(pair, f),
     'fix_spec': 'trigger: a name too long for path[0x200] gives 0; a failed fopen gives 0'},
]



# =========================================================================== Kernel.dll: sGeometry::ComputeNormals (K-ComputeNormals)
def _cnorm(normals=True, nv=3, nf=1, flags=(1, 1, 1)):
    """sGeometry::ComputeNormals(unitFaces, vertexNormals, unitVertices): numVertices +0x28, numFaces +0x2C,
    vertices +0x38 (obj(2)), normals +0x3C (obj(3) or 0), faceIndices +0x40 (obj(4)), faces +0x44 (obj(5), 16 bytes
    each), sharedFlags +0xA6 (1: own arrays), source +0x98 0.  ComputeFaceNormal / Normalize are stubs."""
    this = obj(0)
    gb = bytearray(0xb0)
    struct.pack_into('<ii', gb, 0x28, nv, nf)
    struct.pack_into('<IIII', gb, 0x38, obj(2), obj(3) if normals else 0, obj(4), obj(5))
    gb[0xa6] = 5
    ov = {this: bytes(gb), obj(2): fbytes(0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0),
          obj(3): fbytes(*[9] * 12), obj(4): ibytes(*([0, 1, 2, 1, 3, 2][:3 * nf])), obj(5): fbytes(0, 0, 1, 0) * 2}
    return regs(ecx=this), args(*flags), ov


CNORM_OK = [_cnorm(), _cnorm(nv=4, nf=2), _cnorm(flags=(1, 0, 0)), _cnorm(normals=False, flags=(1, 0, 0)),
            _cnorm(normals=False, flags=(0, 0, 1)), _cnorm(nv=0)]

CASES += [
    {'name': 'sGeometry::ComputeNormals', 'image': 'kernel', 'ova': 0x1000d2d0,
     'sym': '?ComputeNormals@sGeometry@@QAEX_N00@Z', 'ret': 'void', 'switches': [], 'fixes': ['K-ComputeNormals'],
     'entry': 'K-ComputeNormals', 'off': a_normal(CNORM_OK),
     'trigger': lambda pair, f: a_trigger([
         ('a geometry without a normal array (draw-list only), vertex normals asked for: the face planes computed, '
          'no sum / normalise through NULL normals (1.4b: writes at 0 + index * 12)', *_cnorm(normals=False),
          lambda rn, ro: returned(rn) and not any(a < 0x10000 for a in rn['writes']) and
          not calls_to(rn, 'Normalize') and len(calls_to(rn, 'ComputeFaceNormal')) == 1)])(pair, f),
     'fix_spec': 'trigger: no vertex-normal sum or normalise when normals is NULL'},
]


# =========================================================================== Kernel.dll: sTexture::Load's colour-mapped TGA (K-gliReadTGA)
READTGA = '?gliReadTGA@@YAPAUgliGenericImage@@PAD@Z'


def _texload(pixels, entries=2):
    """sTexture::Load (TGA data, DataFormat 2): this obj(0) (depth +0x30 1, pixels +0x3C obj(1), dataFormat +0x40 2,
    data +0x4C obj(2)); gliReadTGA (stub) answers obj(3): a 2 x 2 colour-indexed image (format 3), cmapEntries
    `entries`, cmap obj(4) (RGB triples 0x10.., 0x20.., ...), pixels obj(5); the expanded pixels go to new's obj(6).
    The device part after the expansion runs on stubs (both sides alike)."""
    tb = bytearray(0x58)
    struct.pack_into('<iiiIiIiiiI', tb, 0x28, 3, 3, 1, 0, 0, obj(1), 2, 0, 0, obj(2))
    ov = {obj(0): bytes(tb), obj(1): bytes(16), obj(2): bytes(16),
          obj(3): struct.pack('<iiiiII', 2, 2, 3, entries, obj(4), obj(5)),
          obj(4): bytes(range(0x10, 0x10 + 3 * entries)) + b'\xee' * 0x400, obj(5): bytes(pixels), obj(6): bytes(16)}
    return regs(ecx=obj(0), edi=obj(0), eax=obj(0)), args(), ov     # (this: 1.4b edi, ours eax: local conventions)


TEXLOAD_RETS = {READTGA: obj(3), MALLOC: obj(6), MSIZE: 16}
# ~gliGenericImage (the image deleted after the expansion): return from Load there, with the entry's callee-saved
# registers (ebx / esi / ebp 0, edi this) and esp; the device texture part that follows needs Direct3D
STOP_AT_DTOR = (b'\x31\xdb\x31\xf6\xbf' + struct.pack('<I', obj(0)) + b'\x31\xed\xbc' + struct.pack('<I', 0x001f0000) +
                b'\x31\xc0\xc3')


def _texload_px(r):
    return [(wint(r, obj(6) + 4 * i) or 0) & 0xffffffff for i in range(4)]


CASES += [
    {'name': 'sTexture::Load (colour-mapped TGA)', 'image': 'kernel', 'ova': 0x10019910, 'sym': '?Load@sTexture@@QAE_NXZ',
     'ret': 'bool', 'switches': [], 'fixes': ['K-gliReadTGA'], 'entry': 'K-gliReadTGA',
     'follow': [(0x1000c5b0, ENGALLOC_IN)], 'own_reads': [(obj(3) + 0xc, obj(3) + 0x10)],     # (the clamp's cmapEntries)
     'off': lambda: _no_fread_intrinsic(code={IMG_DTOR: STOP_AT_DTOR}) or
     [c + (TEXLOAD_RETS,) for c in (_texload([0, 1, 1, 0]), _texload([2, 0, 1, 2], 3))],
     'trigger': lambda pair, f: _no_fread_intrinsic(code={IMG_DTOR: STOP_AT_DTOR}) or with_rets(TEXLOAD_RETS, lambda: a_trigger([
         ('pixel indices 2 and 200 in a 2-entry colour map: they take the last entry (0xFF151413; 1.4b: the bytes '
          'past the map)', *_texload([0, 2, 200, 1]),
          lambda rn, ro: _texload_px(rn) == [0xff121110, 0xff151413, 0xff151413, 0xff151413] and
          _texload_px(ro)[1:3] != _texload_px(rn)[1:3])])(pair, f)),
     'partial': 'sTexture::Load (the palette expansion; gliReadTGA\'s own fixes: the case gliReadTGA)',
     'fix_spec': 'trigger: a palette index past cmapEntries reads the last entry'},
]


# =========================================================================== FileManager.dll: CIniFile::FindSection (KRN-21)
def ini_hash(s):
    h = 0
    for c in s:
        h = (h * 33 + c) & 0xffffffff
    return h


def _tree(nodes_at, head, items):
    """A VC7.1 std::map / multimap <key, pointer> as memory: the head node `head` (isnil) and one node per item at
    nodes_at + 0x40 i, chained as a right spine (keys ascending; each node black: a valid but unbalanced tree is
    enough for find / lower_bound).  Node: _Left +0, _Parent +4, _Right +8, key +0xC, value +0x10, _Color +0x14,
    _Isnil +0x15."""
    ov = {}
    items = sorted(items)
    addr = [nodes_at + 0x40 * i for i in range(len(items))]
    root = addr[0] if addr else head
    for i, (k, v) in enumerate(items):
        parent = addr[i - 1] if i else head
        right = addr[i + 1] if i + 1 < len(addr) else head
        ov[addr[i]] = P(head) + P(parent) + P(right) + P(k) + P(v) + b'\x01\x00\x00\x00'
    ov[head] = P(addr[0] if addr else head) + P(root) + P(addr[-1] if addr else head) + bytes(8) + b'\x01\x01\x00\x00'
    return ov


def _section(at, name_at, name, nxt=0):
    """strSection {name, comment, hash, entries, next} at `at` (its name string at name_at; name None: a deleted one,
    name 0 with the hash kept)."""
    ov = {at: P(name_at if name is not None else 0) + P(0) + P(ini_hash(name if name is not None else b'A')) + P(0) +
          P(nxt)}
    if name is not None:
        ov[name_at] = name + b'\0'
    return ov


def _findsec(query, last=None, nxt=None, mapped=()):
    """CIniFile::FindSection(name): m_pLastSection +0x108 (obj(1), its next obj(2)), m_pData +0x110 -> the map
    obj(5) {comparator, head obj(6), size}; the map's sections obj(8) + 0x20 i (named b'S<i>' or as given)."""
    this = obj(0)
    ov = {this: bytes(0x120), this + 0x108: P(obj(1) if last is not None else 0) + P(0) + P(obj(5)),
          obj(10): query + b'\0'}
    if last is not None:
        ov.update(_section(obj(1), obj(1) + 0x100, last, obj(2) if nxt is not False else 0))
    if nxt not in (None, False) or (last is not None and nxt is None):
        pass
    if nxt not in (False,) and last is not None:
        ov.update(_section(obj(2), obj(2) + 0x100, nxt))
    secs = []
    for i, nm in enumerate(mapped):
        ov.update(_section(obj(8) + 0x20 * i, obj(9) + 0x20 * i, nm))
        secs.append((ini_hash(nm), obj(8) + 0x20 * i))
    ov.update(_tree(obj(7), obj(6), secs))
    ov[obj(5)] = P(0) + P(obj(6)) + P(len(secs))
    return regs(ecx=this), args(obj(10)), ov


FINDSEC_OK = [_findsec(b'Alpha', b'Alpha', b'Beta'), _findsec(b'Beta', b'Alpha', b'Beta'),
              _findsec(b'Gamma', b'Alpha', b'Beta', [b'Gamma', b'Delta']), _findsec(b'Gamma', mapped=[b'Gamma']),
              _findsec(b'Zeta', b'Alpha', b'Beta', [b'Gamma']), _findsec(b''), _findsec(b'Delta', None, None, [b'Delta'])]

CASES += [
    {'name': 'CIniFile::FindSection', 'image': 'filemanager', 'ova': 0x10005760,
     'sym': '?FindSection@CIniFile@@IAEPAUstrSection@1@PBD@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['KRN-21'],
     'entry': 'KRN-21', 'off': a_normal(FINDSEC_OK),
     'trigger': lambda pair, f: a_trigger([
         ('the current section\'s successor is a deleted one (name 0, the hash of the asked name kept): not taken, '
          'the index has none: 0 (1.4b: strcmp(NULL, name))', *_findsec(b'A', b'Alpha', None),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and wint(rn, obj(0) + 0x108) in (None, obj(1)))])(pair, f),
     'fix_spec': 'trigger: a successor section with a NULL name is not compared'},
]


# =========================================================================== FileManager.dll: CBigFileManager::FindFile (KRN-23)
def _findfile(query, files):
    """CBigFileManager::FindFile(file): m_Files (+0xC: comparator, head obj(6), size) maps BigFileHash(name) to the
    SBigFileEntry {name, offset, size, archive} obj(8) + 0x20 i (names at obj(9) + 0x40 i); new char[] (EngAlloc)
    answers obj(3) (RET_OF), tolower is the ASCII intrinsic.  'aa' and 'b@' share a hash (98 * 33 + 64 = 97 * 33 + 97)."""
    from t7cases_fixa import _intrinsics
    _intrinsics()
    this = obj(0)
    ov = {this: bytes(0x20), this + 0xc: P(0) + P(obj(6)) + P(len(files)), obj(10): query + b'\0', obj(3): bytes(0x100)}
    items = []
    for i, nm in enumerate(files):
        ov[obj(8) + 0x20 * i] = P(obj(9) + 0x40 * i) + P(0x100 * i) + P(10) + P(0)
        ov[obj(9) + 0x40 * i] = nm + b'\0'
        items.append((ini_hash(nm), obj(8) + 0x20 * i))
    ov.update(_tree(obj(7), obj(6), items))
    return regs(ecx=this), args(obj(10)), ov


FF_RETS = {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(3)}
FF_FIND = '?find@?$_Tree@V?$_Tmap_traits@KPAUSBigFileEntry@@U?$less@K@std@@V?$allocator@U?$pair@$$CBKPAUSBigFileEntry@@@std@@@3@$0A@@std@@@std@@QAE?AViterator@12@ABK@Z'
FF_OK = [_findfile(b'data/a.dat', [b'data/a.dat', b'data/b.dat']), _findfile(b'DATA\\B.DAT', [b'data/a.dat', b'data/b.dat']),
         _findfile(b'data/c.dat', [b'data/a.dat']), _findfile(b'x', [])]

CASES += [
    {'name': 'CBigFileManager::FindFile', 'image': 'filemanager', 'ova': 0x10001ff0,
     'sym': '?FindFile@CBigFileManager@@QAEPAUSBigFileEntry@@PBD@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['KRN-23'],
     'entry': 'KRN-23', 'follow': [(0x10001aa0, FF_FIND)],     # (map::find run on both sides)
     'own_reads': [(obj(8), obj(8) + 0x100), (obj(9), obj(9) + 0x200)],     # (the fix's name compare)
     'off': lambda: [c + (FF_RETS,) for c in FF_OK],
     'trigger': lambda pair, f: with_rets(FF_RETS, lambda: a_trigger([
         ('"b@" asked, the archive holds only "aa" (the same hash): not found (1.4b: "aa"\'s entry)',
          *_findfile(b'b@', [b'aa']),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and ro['regs']['eax'] == obj(8)),
         ('"aa" asked and held: found (the name check passes)', *_findfile(b'aa', [b'aa']),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == obj(8))])(pair, f)),
     'fix_spec': 'trigger: a hash hit whose entry has another name is "not found"'},
]


# =========================================================================== Sound.dll: CPlaylist::IsLoaded / WaitLoaded (KRN-42)
def _plload(snd=True, stream=True, filled=0, streamed=0, mode=2, wait=1, slot=None):
    """CPlaylist: m_nPreloadMode +0x348, m_nWaitMode +0x34C, m_ppSounds +0x374 -> obj(1) (slot 0: the
    SoundSourceCtl obj(2), or `slot`); the ctl's m_pSound +0x2BC -> the CSSource obj(3) (m_pStream +0x44 obj(4),
    m_bStreamed +0x150, m_nFilled +0x178).  GetDecoded / GetPlayed are stubs (float: the same on both sides)."""
    this = obj(0)
    sb = bytearray(0x180)
    struct.pack_into('<I', sb, 0x44, obj(4) if stream else 0)
    sb[0x150] = streamed
    struct.pack_into('<i', sb, 0x178, filled)
    ov = {this + 0x348: P(mode) + P(wait), this + 0x374: P(obj(1)), obj(1): P(obj(2) if slot is None else slot),
          obj(2) + 0x2bc: P(obj(3) if snd else 0), obj(3): bytes(sb), obj(4): bytes(16)}
    return regs(ecx=this), args(0), ov


PLLOAD_OK = [_plload(), _plload(filled=1), _plload(streamed=1), _plload(mode=0), _plload(slot=0),
             _plload(slot=0xffffffff), _plload(wait=0)]


def _plload_trigger(name):
    return lambda pair, f: a_trigger([
        ('%s: the slot\'s SoundSourceCtl has no CSSource (the sound system off): 1 (1.4b: reads NULL->m_nFilled)'
         % name, *_plload(snd=False),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 1),
        ('%s: a CSSource without its reader (the file could not be opened): 1, no GetDecoded(NULL) (1.4b: calls it)'
         % name, *_plload(stream=False),
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 1 and not calls_to(rn, 'GetDecoded') and
         calls_to(ro, 'GetDecoded'))])(pair, f)


CASES += [
    {'name': 'CPlaylist::IsLoaded', 'image': 'sound', 'ova': 0x10001cb0, 'sym': '?IsLoaded@CPlaylist@@QAEHH@Z',
     'ret': 'int', 'switches': [], 'fixes': ['KRN-42'], 'entry': 'KRN-42', 'off': a_normal(PLLOAD_OK),
     'trigger': _plload_trigger('IsLoaded'),
     'fix_spec': 'trigger: a NULL CSSource or reader gives 1'},
    {'name': 'CPlaylist::WaitLoaded', 'image': 'sound', 'ova': 0x10001d60, 'sym': '?WaitLoaded@CPlaylist@@QAEHH@Z',
     'ret': 'int', 'switches': [], 'fixes': ['KRN-42'], 'entry': 'KRN-42',
     'off': a_normal([c for c in PLLOAD_OK if c[2][obj(1)] != P(0xffffffff)]),
     'trigger': _plload_trigger('WaitLoaded'), 'fix_spec': 'trigger: a NULL CSSource or reader gives 1'},
]


# =========================================================================== Sound.dll: CPlaylist::Message 5 / Decode (KRN-42)
def _plmsg(slot, msg=5, mode=2, streamed=0, stream=True, snd=True):
    """CPlaylist: m_fDelay +0x358 / m_fTime +0x35C 0 (the pause over), m_ppSounds +0x374 -> obj(1), m_nCurrent +0x378
    0, m_nNext +0x37C 0, m_nPreloadMode +0x348; slot 0 `slot` ('ctl': obj(2), a SoundSourceCtl with the fake
    vtable obj(5): Message [3], IsEnded [27]; m_pSound +0x2BC -> obj(3), m_pStream +0x44 -> obj(4))."""
    this = obj(0)
    s = obj(2) if slot == 'ctl' else slot
    sb = bytearray(0x180)
    struct.pack_into('<I', sb, 0x44, obj(4) if stream else 0)
    sb[0x150] = streamed
    ov = {this + 0x348: P(mode) + P(1) + bytes(8) + P(0) + P(0), this + 0x370: P(0) + P(obj(1)) + P(0) + P(0),
          obj(1): P(s), obj(2): P(obj(5)), obj(2) + 0x2bc: P(obj(3) if snd else 0), obj(3): bytes(sb),
          obj(4): bytes(16)}
    ov.update(fake_vtable(obj(5), 32))
    return regs(ecx=this), args(msg, 0, 0) if msg is not None else args(0), ov


PLMSG_POPS = _upd({obj(5) + 0x800 + 16 * i: 0 for i in range(32)}, {obj(5) + 0x800 + 16 * 3: 12})

CASES += [
    {'name': 'CPlaylist::Message (5)', 'image': 'sound', 'ova': 0x10002970, 'sym': '?Message@CPlaylist@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['KRN-42'], 'entry': 'KRN-42', 'pops': PLMSG_POPS,
     'off': a_normal([_plmsg('ctl'), _plmsg('ctl', msg=1)]),
     'trigger': lambda pair, f: a_trigger([
         ('message 5 (resume) with slot 0 empty (NULL): nothing, 0 (1.4b: NULL->IsEnded())', *_plmsg(0),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not rn['calls']),
         ('message 5 with slot 0 being loaded by the thread (-1): nothing, 0 (1.4b: (-1)->IsEnded())',
          *_plmsg(0xffffffff), lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not rn['calls'])])(pair, f),
     'fix_spec': 'trigger: message 5 skips a NULL / -1 slot'},
    {'name': 'CPlaylist::Decode', 'image': 'sound', 'ova': 0x10002e40, 'sym': '?Decode@CPlaylist@@QAEXH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-42'], 'entry': 'KRN-42',
     'own_reads': [(obj(3) + 0x44, obj(3) + 0x48)],     # (the fix tests m_pStream before m_bStreamed)
     'off': a_normal([_plmsg('ctl', None), _plmsg('ctl', None, streamed=1), _plmsg('ctl', None, mode=1),
                      _plmsg(0, None), _plmsg(0xffffffff, None)]),
     'trigger': lambda pair, f: a_trigger([
         ('a SoundSourceCtl without a CSSource (sound system off): no decode (1.4b: NULL->m_bStreamed)',
          *_plmsg('ctl', None, snd=False), lambda rn, ro: returned(rn) and not rn['calls']),
         ('a CSSource without its reader: no decode through NULL (1.4b: CSoundFile::Decode inlined on NULL)',
          *_plmsg('ctl', None, stream=False),
          lambda rn, ro: returned(rn) and not rn['calls'] and not returned(ro))])(pair, f),
     'fix_spec': 'trigger: no decode without a CSSource or reader'},
]


def _plact(slot, **kw):
    """CPlaylist::Action(dt) in status 0x81 (waiting, stop when loaded), m_bInit +0x36C 1: the 0x80 block's decode
    of the current slot (layout as _plmsg)."""
    rg, a, ov = _plmsg(slot, None, **kw)
    ov[obj(0) + 0x36c] = P(1) + P(0x81) + P(obj(1)) + P(0) + P(0)
    return rg, args(f32_(0.05)), ov


CASES += [
    {'name': 'CPlaylist::Action (0x80)', 'image': 'sound', 'ova': 0x10002b90, 'sym': '?Action@CPlaylist@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-42'], 'entry': 'KRN-42', 'pops': PLMSG_POPS,
     'own_reads': [(obj(3) + 0x44, obj(3) + 0x48)],
     'off': a_normal([_plact('ctl'), _plact('ctl', streamed=1), _plact(0), _plact(0xffffffff)]),
     'trigger': lambda pair, f: a_trigger([
         ('status 0x81, the current slot\'s SoundSourceCtl without a CSSource: no decode / played test (1.4b: '
          'NULL->m_bStreamed)', *_plact('ctl', snd=False),
          lambda rn, ro: returned(rn) and not calls_to(rn, 'GetPlayed') and not returned(ro)),
         ('status 0x81, a CSSource without its reader: no GetPlayed(NULL) (1.4b: calls it)',
          *_plact('ctl', stream=False),
          lambda rn, ro: returned(rn) and not calls_to(rn, 'GetPlayed') and calls_to(ro, 'GetPlayed'))])(pair, f),
     'fix_spec': 'trigger: the waiting state skips a slot without CSSource or reader'},
]


# =========================================================================== Sound.dll: CSSource's constructor, failed buffer (KRN-40)
SOUND_OK = [(0x10032544, '?g_bSoundOK@@3_NA', b'\x01')]     # (the sound system up)
CSS_RETS = {'?FindLoaded@CSSource@@QAEPAUsHolderList@@XZ': 0, 'imp:msvcr71.dll!strrchr': 0,
            'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(5), '??0CWaveFile@@QAE@XZ': obj(5),
            slot(obj(6), 1): 1, '?CreateBuffer@CSSource@@QAE_NPAU_DSBUFFERDESC@@PAUIDirectSoundBuffer@@@Z': 0}
CSS_POPS = {obj(6) + 0x800: 4, obj(6) + 0x810: 4, obj(6) + 0x820: 0, obj(6) + 0x830: 4, obj(6) + 0x840: 0,
            obj(6) + 0x850: 8}


def _css(file=True, rets=None, sound_ok=True):
    """CSSource::CSSource(b3D, file, bList, fx, eq, prefill) on obj(0): FindLoaded none, no extension (a CWaveFile:
    new obj(5), the reader with the fake vtable obj(6): Open [1] 1, a 1-second 22 kHz 16-bit mono format),
    CreateBuffer (stub) as `rets` say (0: failed)."""
    rb = bytearray(0x40)
    struct.pack_into('<HHIIHHHI', rb, 4, 1, 1, 22050, 44100, 2, 16, 0, 44100)
    ov = {obj(0): bytes(0x300), obj(1): b'sound\0', obj(5): P(obj(6)) + bytes(rb[4:])}
    ov.update(fake_vtable(obj(6)))
    return (regs(ecx=obj(0)), args(0, obj(1) if file else 0, 1, 0, 0, 1), ov, _upd(CSS_RETS, rets or {}),
            SOUND_OK if sound_ok else ())


def _css_alloc(on):
    """EngAlloc (import) as an intrinsic answering obj(5) for the normal runs (its __LINE__ argument differs between
    the builds; an intrinsic's arguments are not compared); removed again by the trigger, which runs last."""
    import emucheck
    n = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'
    if on:
        emucheck.INTRINSICS[n] = b'\xb8' + struct.pack('<I', obj(5)) + b'\xc3'
    else:
        emucheck.INTRINSICS.pop(n, None)


CASES += [
    {'name': 'CSSource::CSSource', 'image': 'sound', 'ova': 0x10005130, 'sym': '??0CSSource@@QAE@_NPAD0HHH@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['KRN-40'], 'entry': 'KRN-40', 'pops': CSS_POPS,
     'off': lambda: _css_alloc(True) or [_css(file=False), _css(sound_ok=False), _css(rets={slot(obj(6), 1): 0})],
     'trigger': lambda pair, f: _css_alloc(False) or _rows_with_rets([
         ('CreateSoundBuffer fails after the sound was entered in g_SoundList: the entry removed and m_pEntry 0 '
          '(1.4b: kept, ~CSSource removes the freed entry again)', *_css()[:3], _css()[3],
          lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x40) == 0 and (wint(ro, obj(0) + 0x40) or 0) != 0)])(
         _DataPair(pair, SOUND_OK), f),
     'fix_spec': 'trigger: a failed buffer creation clears m_pEntry after removing it'},
]


class _DataPair:
    """A pair whose runs carry image data (globals) for a trigger (run_orig / run_new with pair.data set)."""
    def __init__(self, pair, data):
        self.p, self.d = pair, data

    def run_orig(self, *a, **k):
        self.p.data = self.d
        try:
            return self.p.run_orig(*a, **k)
        finally:
            self.p.data = ()

    def run_new(self, *a, **k):
        self.p.data = self.d
        try:
            return self.p.run_new(*a, **k)
        finally:
            self.p.data = ()


# =========================================================================== SH3Sound.dll: SdMusic::StartLoad (KRN-45, KRN-46)
SDM_RETS = {'imp:kernel.dll!?Random32@@YAIXZ': 0, 'imp:kernel32.dll!CreateThread': 0x1234}


def _sdm(states=True, state=0, ntracks=2, playing=b't0.mp3'):
    """SdMusic: m_nStates +0x58 (1), m_pStates +0x5C -> obj(1) (MusicState: m_nTracks +0x44, m_pTracks +0x48 ->
    obj(2): 't0.mp3', 't1.mp3'), m_pTrack +0x60 -> obj(3) (waveName +0x140), m_Load +0x98, m_bLoaded +0x1A8 1
    (the previous load done), m_nState +0x1AC.  Random32 0: track 0."""
    this = obj(0)
    mb = bytearray(0x50)
    struct.pack_into('<iI', mb, 0x44, ntracks, obj(2) if ntracks else 0)
    ov = {this: bytes(0x1d0), this + 0x58: P(1) + P(obj(1) if states else 0) + P(obj(3)), this + 0x1a8: P(1) + P(state),
          obj(1): bytes(mb), obj(2): b't0.mp3'.ljust(0x100, b'\0') + b't1.mp3'.ljust(0x100, b'\0'),
          obj(3): bytes(0x140) + playing + b'\0'}
    return regs(ecx=this), args(), ov


CASES += [
    {'name': 'SdMusic::StartLoad', 'image': 'sh3sound', 'ova': 0x10004540, 'sym': '?StartLoad@SdMusic@@QAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-45', 'KRN-46'], 'entry': 'KRN-45',
     'own_reads': [(obj(0) + 0x58, obj(0) + 0x5c)],     # (the fix's m_nStates bound)
     'off': lambda: [c + (SDM_RETS,) for c in (_sdm(), _sdm(ntracks=1))],
     'trigger': lambda pair, f: _rows_with_rets([
         ('no states (music.cfg missing): returns, m_bLoaded stays 1 (1.4b: reads NULL[state])', *_sdm(states=False),
          SDM_RETS, lambda rn, ro: returned(rn) and rn['writes'].get(obj(0) + 0x1a8, 1) == 1 and not calls_to(rn, 'Random32')),
         ('state 5 of 1: returns (1.4b: reads past the states)', *_sdm(state=5), SDM_RETS,
          lambda rn, ro: returned(rn) and not calls_to(rn, 'Random32')),
         ('a state with no tracks: returns (1.4b: track 0 of none, strcmp through NULL)', *_sdm(ntracks=0), SDM_RETS,
          lambda rn, ro: returned(rn) and not calls_to(rn, 'Random32')),
         ('a new track whose loader thread cannot be created (CreateThread 0): m_bLoaded 1 (KRN-46; 1.4b: 0, '
          'the next StartLoad waits forever)', *_sdm(playing=b'other.mp3'),
          _upd(SDM_RETS, {'imp:kernel32.dll!CreateThread': 0}),
          lambda rn, ro: returned(rn) and rn['writes'].get(obj(0) + 0x1a8) == 1 and
          ro['writes'].get(obj(0) + 0x1a8) == 0)])(pair, f),
     'partial': 'StartLoad (Switch\'s same-track test: the case SdMusic::Switch)',
     'fix_spec': 'trigger: no / missing / empty state returns; a failed CreateThread sets m_bLoaded'},
]


def _sdsw(state=0, playing=b't0.mp3', track=0, new=1):
    """SdMusic::Switch(true) with m_bNewTrack +0x79 `new`, m_pTrack obj(3) (a SoundSourceCtl: fake vtable obj(5) at
    +0, waveName +0x140), m_nTrack +0x74, m_Load (+0x98) not owned (Switch returns after the replace)."""
    rg, a, ov = _sdm(state=state, playing=playing)
    ov[obj(3)] = P(obj(5)) + bytes(0x13c) + playing + b'\0'
    ov[obj(0) + 0x74] = P(track) + bytes([0, new])
    ov.update(fake_vtable(obj(5), 32))
    return rg, args(1), ov


SDSW_POPS = _upd({obj(5) + 0x800 + 16 * i: 0 for i in range(32)},
                 {obj(5) + 0x800: 4, obj(5) + 0x830: 12, obj(5) + 0x890: 4})     # (dtor, Message, Action)

CASES += [
    {'name': 'SdMusic::Switch', 'image': 'sh3sound', 'ova': 0x10004160, 'sym': '?Switch@SdMusic@@QAEX_N@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-45'], 'entry': 'KRN-45', 'pops': SDSW_POPS,
     'own_reads': [(obj(0) + 0x58, obj(0) + 0x60), (obj(0) + 0x1ac, obj(0) + 0x1b0), (obj(0) + 0x74, obj(0) + 0x78),
                   (obj(1) + 0x44, obj(1) + 0x48)],
     'off': lambda: [_sdsw(), _sdsw(playing=b'other.mp3'), _sdsw(track=1, playing=b't1.mp3'), _sdsw(new=0)],
     'trigger': lambda pair, f: a_trigger([
         ('a new track while m_nState is 5 of 1 state: no same-track test, the track replaced (1.4b: reads '
          'm_pStates[5])', *_sdsw(state=5),
          lambda rn, ro: returned(rn) and calls_to(rn, 'indirect:0x%08x' % (obj(5) + 0x800)) and
          not calls_to(rn, 'indirect:0x%08x' % (obj(5) + 0x890))),
         ('a new track with m_nTrack 7 of 2: no same-track test (1.4b: reads past the track names)',
          *_sdsw(track=7), lambda rn, ro: returned(rn) and not calls_to(rn, 'indirect:0x%08x' % (obj(5) + 0x890)))])(pair, f),
     'fix_spec': 'trigger: the same-track test only with a valid state and track index'},
]


# =========================================================================== LipsSync.dll: LipsSync::Play (KRN-50)
LSMNG = (0x100070f8, 0x10007108)     # the static g_pLipsSyncMng (LipsSync.cpp; both found as Play's first load)


def _lsplay(nkeys, morph0=True, speech=True, phrase=b'hello'):
    """LipsSync::Play(phrase): m_pSpeech +0x68 -> obj(3) (vtable obj(4): Speak [14], 1 arg), m_ppMorphs +0x6C ->
    obj(1) (set 0: obj(2) or NULL), m_bFinished +0x78; g_pLipsSyncMng -> obj(5) (vtable obj(6): GetPhrase [9],
    2 args, answering nkeys)."""
    this = obj(0)
    ov = {this: bytes(0x80), this + 0x68: P(obj(3) if speech else 0) + P(obj(1)), obj(1): P(obj(2) if morph0 else 0),
          obj(2): bytes(0x40), obj(3): P(obj(4)), obj(5): P(obj(6)), obj(7): phrase + b'\0'}
    ov.update(fake_vtable(obj(4), 32))
    ov.update(fake_vtable(obj(6), 32))
    return (regs(ecx=this), args(obj(7)), ov, {slot(obj(6), 9): nkeys}, [(LSMNG[0], LSMNG[1], P(obj(5)))])


LS_POPS = _upd(_upd({obj(4) + 0x800 + 16 * i: 0 for i in range(32)}, {obj(4) + 0x800 + 16 * 14: 4}),
               _upd({obj(6) + 0x800 + 16 * i: 0 for i in range(32)}, {obj(6) + 0x800 + 16 * 9: 8}))

CASES += [
    {'name': 'LipsSync::Play', 'image': 'lipssync', 'ova': 0x100022e4, 'sym': '?Play@LipsSync@@UAE_NPAD@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['KRN-50'], 'entry': 'KRN-50', 'pops': LS_POPS,
     'off': lambda: [_lsplay(0), _lsplay(0, morph0=False)],
     'trigger': lambda pair, f: _rows_with_rets([
         ('a phrase of 3 keys while the morph set 0 was dropped (NULL): the voice speaks it, 1, no morph access '
          '(1.4b: NULL->m_nNeutral)', *_lsplay(3, morph0=False)[:3], _lsplay(3)[3],
          lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and
          len(calls_to(rn, slot(obj(4), 14))) == 1 and not returned(ro)),
         ('"sil" in the same state: 1, no Speak (strcmp: an import, scripted 0)', *_lsplay(3, morph0=False, phrase=b'sil')[:3],
          _upd(_lsplay(3)[3], {'imp:msvcr71.dll!strcmp': 0}),
          lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and not calls_to(rn, slot(obj(4), 14)))])(
         _DataPair(pair, [(LSMNG[0], LSMNG[1], P(obj(5)))]), f),
     'partial': 'LipsSync::Play (the normal inputs: phrases not found; a found phrase reads the keys GetPhrase '
                'returns through its out parameter, which a stub cannot write)',
     'fix_spec': 'trigger: a missing morph set 0 plays the voice only'},
]


# =========================================================================== Kernel.dll: sFloatArrayController::Reset (K-Controllers, A part)
def _fareset(vals, mask=None):
    """sFloatArrayController::Reset with flags +0x58 0x80 (re-encode the current frame): vtable +0 obj(4)
    (ComputeValue [14], 2 args), target +0x2C -> obj(1) (the floats), keyValues +0x54 -> obj(2) (frame index 0),
    frames +0x5C -> obj(3) (per frame: scale, mid, width shorts), mask +0x60 (obj(5) or 0), width +0x64."""
    this = obj(0)
    width = bin(mask).count('1') if mask else len(vals)
    ov = {this: P(obj(4)) + bytes(0x80), this + 0x2c: P(obj(1)), this + 0x54: P(obj(2)) + b'\x80\0\0\0' +
          P(obj(3)) + P(obj(5) if mask else 0) + P(width) + P(1), obj(1): fbytes(*vals), obj(2): bytes(4),
          obj(3): bytes(64), obj(5): bytes([mask or 0, 0])}
    ov.update(fake_vtable(obj(4)))
    return regs(ecx=this), args(), ov


def _fa_shorts(r, n):
    return [struct.unpack('<h', bytes(r['writes'].get(obj(3) + 8 + 2 * i + k, 0x55) for k in range(2)))[0]
            for i in range(n)]


CASES += [
    {'name': 'sFloatArrayController::Reset', 'image': 'kernel', 'ova': 0x10005ab0,
     'sym': '?Reset@sFloatArrayController@@UAEXXZ', 'ret': 'void', 'switches': [], 'fixes': ['K-Controllers'],
     'entry': 'K-Controllers', 'pops': {obj(4) + 0x800 + 16 * 14: 8},
     'off': a_normal([_fareset([1, 2, 3]), _fareset([-4, 0.5, 9, 2]), _fareset([1, 1, 1, 1], mask=0b1011)]),
     # (a masked frame with a range: FA-krn-1, its last short 1 LSB off 1.4b also with the fixes off: not in the inputs)
     'trigger': lambda pair, f: a_trigger([
         ('a flat frame (all 5.0: scale 0): inv 0, the shorts 0, written exactly as 1.4b\'s (+inf, NaN through _ftol2: '
          '0): nothing visible changes', *_fareset([5, 5, 5]),
          lambda rn, ro: returned(rn) and _fa_shorts(rn, 3) == [0, 0, 0] and rn['writes'] == ro['writes']),
         ('a flat masked frame: the same', *_fareset([5, 5, 5, 5], mask=0b0101),
          lambda rn, ro: returned(rn) and _fa_shorts(rn, 2) == [0, 0] and rn['writes'] == ro['writes'])])(pair, f),
     'partial': 'K-Controllers (A part: FaInvScale; the step interpolation is category B FixKernelControllers)',
     'fix_spec': 'trigger: a flat frame encodes as 1.4b (no observable difference: the A part removes the +inf / '
                 'NaN intermediate only)'},
]


# =========================================================================== Sound.dll: CPlaylist::Prepare (KRN-41, KRN-43)
def _plprep(mode, i=0, wait=1):
    """CPlaylist::Prepare(i): m_nPreloadMode +0x348, m_nWaitMode +0x34C, m_nStatus +0x370, m_ppSounds +0x374 ->
    obj(1), m_nCurrent +0x378 0.  PrepareSound (in-image) is a stub."""
    this = obj(0)
    ov = {this + 0x348: P(mode) + P(wait), this + 0x370: P(2) + P(obj(1)) + P(0) + P(0), obj(1): bytes(16)}
    return regs(ecx=this), args(i), ov


CASES += [
    {'name': 'CPlaylist::Prepare', 'image': 'sound', 'ova': 0x10002490, 'sym': '?Prepare@CPlaylist@@QAEXH@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-41', 'KRN-43'], 'entry': 'KRN-41',
     'off': a_normal([_plprep(0), _plprep(2), _plprep(2, wait=0), _plprep(2, i=1), _plprep(3)]),
     'trigger': lambda pair, f: a_trigger([
         ('PreloadMode 1 (CPL_THREAD): the track prepared at once (PrepareSound(i, 1)), no worker thread (1.4b: '
          'CreateThread, a thread the destructor does not wait for)', *_plprep(1),
          lambda rn, ro: returned(rn) and [c['args'][:2] for c in calls_to(rn, 'PrepareSound')] == [[0, 1]] and
          not calls_to(rn, 'CreateThread') and calls_to(ro, 'CreateThread'))])(pair, f),
     'fix_spec': 'trigger: CPL_THREAD prepares synchronously as CPL_IMMEDIATELY'},
]


# =========================================================================== SH3Sound.dll: SdMusic::~SdMusic (KRN-44)
def _sdmdtor(loaded, handle=0):
    """~SdMusic: m_nStates +0x58 0, m_pStates +0x5C 0, m_Load +0x98 (none), m_bLoaded +0x1A8, m_StabLoad.h +0x1C4
    (ours only: the loader thread's handle, 0 in 1.4b's layout end)."""
    this = obj(0)
    ov = {this: bytes(0x1d0), this + 0x1a8: bytes([loaded]), this + 0x1c4: P(handle)}
    return regs(ecx=this), args(), ov


WFSO = 'imp:kernel32.dll!WaitForSingleObject'
_COMPARE = []
_SDM_SLOTS = [0, 0]     # our WaitForSingleObject and Sleep IAT slots (by name: our images move with the build path)


def _iat_slot_unlocated(on):
    """Both builds load an IAT slot at 0x1000B020 in the prologue (1.4b: Sleep's, ours: WaitForSingleObject's,
    hoisted before the loop): the comparer names reads by import, so the same slot read differs by name.  For this
    case's normal runs that one read is dropped on both sides (codegen only); restored by the trigger (run last)."""
    import emucheck
    if on and not _COMPARE:
        _COMPARE.append(emucheck.compare)

        def compare(t, ra, rb, *a, **k):
            ra['reads'].pop((0x1000b020, 4), None)          # (1.4b's Sleep slot)
            rb['reads'].pop((_SDM_SLOTS[0], 4), None)       # (our WaitForSingleObject slot)
            return _COMPARE[0](t, ra, rb, *a, **k)
        emucheck.compare = compare
    elif not on and _COMPARE:
        emucheck.compare = _COMPARE.pop()


def _sdm_off(pair):
    from t7cases_fixa_col import _map_range, _nsym
    _map_range(pair, 0x1000bb30, _nsym(pair, '??_7SdMusic@@6B@'), 4)     # (the vtable the destructor stores: by name)
    _SDM_SLOTS[:] = [pair.new.by_name['__imp__WaitForSingleObject@8'], pair.new.by_name['__imp__Sleep@4']]
    c = [x for x in CASES if x['name'] == 'SdMusic::~SdMusic'][0]
    c['own_reads'] = [(obj(0) + 0x1c4, obj(0) + 0x1c8), (_SDM_SLOTS[1], _SDM_SLOTS[1] + 4)]
    _iat_slot_unlocated(True)
    return [_sdmdtor(1)]


CASES += [
    {'name': 'SdMusic::~SdMusic', 'image': 'sh3sound', 'ova': 0x10003e30, 'sym': '??1SdMusic@@UAE@XZ', 'ret': 'void',
     'switches': [], 'fixes': ['KRN-44'], 'entry': 'KRN-44',
     'own_reads': [(obj(0) + 0x1c4, obj(0) + 0x1c8)],     # (m_StabLoad.h; our Sleep slot: added by _sdm_off)
     'off': lambda pair: _sdm_off(pair),
     'trigger': lambda pair, f: _iat_slot_unlocated(False) or _rows_with_rets([
         ('a load in progress (m_bLoaded 0), the loader thread running (its handle not signalled): waits up to 2000 '
          'x 15 ms (1.4b: 200, then frees the object under the thread)', *_sdmdtor(0, 0x77), {WFSO: 0x102},
          lambda rn, ro: returned(rn) and len(calls_to(rn, 'Sleep')) == 2000 and len(calls_to(ro, 'Sleep')) == 200),
         ('the loader thread has ended without setting m_bLoaded (handle signalled): no wait, the handle closed',
          *_sdmdtor(0, 0x77), {WFSO: 0},
          lambda rn, ro: returned(rn) and not calls_to(rn, 'Sleep') and calls_to(rn, 'CloseHandle')),
         ('a copy without a loader thread (no handle): no wait', *_sdmdtor(0, 0), {WFSO: 0x102},
          lambda rn, ro: returned(rn) and not calls_to(rn, 'Sleep'))])(pair, f),
     'fix_spec': 'trigger: the destructor waits for the loader (30 s cut-off) unless it has ended or there is none'},
]


# =========================================================================== Kernel.dll: BeginPrimitives / FlushPrimitives (KRN-01)
PRIM = {'bInScene': (0x1007756d, '?bInScene@@3_NA'), 'PrimVB': (0x10077580, '?PrimVB@@3PAUIDirect3DVertexBuffer9@@A'),
        'PrimBase': (0x1007734c, '?PrimBase@@3HA'), 'PrimCount': (0x10077348, '?PrimCount@@3HA'),
        'PrimLock': (0x1007759c, '?PrimLock@@3PAMA')}
S_PRIMSCRATCH = [None]     # ours only: BeginPrimitives' static s_PrimScratch (A2-CPK-16), no map symbol: _prim_at
BEGINPRIM = '?BeginPrimitives@@YAXW4_D3DPRIMITIVETYPE@@@Z'


def _prim_at(pair):
    """s_PrimScratch's address in our Kernel image: BeginPrimitives' 5th absolute memory operand (its first read of s_PrimScratch),
    read from the code, so it follows the image's layout."""
    a = pair.mem_operands(BEGINPRIM)[4]
    S_PRIMSCRATCH[0] = a
    c = [x for x in CASES if x['name'] == 'BeginPrimitives'][0]
    c['own_reads'] = [(a, a + 4)]


def _prim(vb=True, base=0, count=0, type_=4):
    """The batch globals as image data: bInScene 1 (no BeginScene), PrimVB obj(2) (an IDirect3DVertexBuffer9: the
    fake vtable obj(3), Lock [11] 5 dwords, Unlock [12] 1) or 0, PrimBase, PrimCount; our s_PrimScratch preset
    (obj(9)), so the fixed path takes no malloc.  The primitive type goes in esi (both builds' local convention)."""
    data = [(PRIM['bInScene'][0], PRIM['bInScene'][1], b'\x01'),
            (PRIM['PrimVB'][0], PRIM['PrimVB'][1], P(obj(2) if vb else 0)),
            (PRIM['PrimBase'][0], PRIM['PrimBase'][1], P(base)),
            (PRIM['PrimCount'][0], PRIM['PrimCount'][1], P(count)),
            (None, S_PRIMSCRATCH[0], P(obj(9)))]
    ov = {obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3)))
    return regs(esi=type_), args(), ov, {}, data


PRIM_POPS = {obj(3) + 0x800 + 16 * 11: 20, obj(3) + 0x800 + 16 * 12: 4, obj(3) + 0x800 + 16 * 2: 4}


CASES += [
    {'name': 'BeginPrimitives', 'image': 'kernel', 'ova': 0x10011b30, 'sym': '?BeginPrimitives@@YAXW4_D3DPRIMITIVETYPE@@@Z',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-01'], 'entry': 'KRN-01', 'pops': PRIM_POPS,
     'own_reads': [],     # (s_PrimScratch: set by _prim_at)
     'off': lambda pair: _prim_at(pair) or [_prim(), _prim(base=100), _prim(base=100, type_=2)],
     'trigger': lambda pair, f: a_trigger([
         ('no dynamic vertex buffer (PrimVB 0 after a failed reset): the batch goes to the scratch block, no Lock '
          '(1.4b: NULL->Lock)', *_prim(vb=False)[:3],
          lambda rn, ro: returned(rn) and not rn['calls'] and not returned(ro))])(_DataPair(pair, _prim(vb=False)[4]), f),
     'partial': 'Begin / FlushPrimitives (the guarded PrimVB / dl->vb releases are in the device reset path)',
     'fix_spec': 'trigger: BeginPrimitives without PrimVB writes into the scratch block'},
    {'name': 'FlushPrimitives', 'image': 'kernel', 'ova': 0x10011bc0, 'sym': '?FlushPrimitives@@YAXXZ', 'ret': 'void',
     'switches': [], 'fixes': ['KRN-01'], 'entry': 'KRN-01', 'pops': PRIM_POPS,
     'off': lambda pair: _prim_at(pair) or [_prim(), _prim(base=100)],
     'trigger': lambda pair, f: a_trigger([
         ('no dynamic vertex buffer: nothing unlocked or drawn, the batch emptied (1.4b: NULL->Unlock)',
          *_prim(vb=False, count=6)[:3],
          lambda rn, ro: returned(rn) and not rn['calls'] and not returned(ro))])(_DataPair(pair, _prim(vb=False, count=6)[4]), f),
     'fix_spec': 'trigger: FlushPrimitives without PrimVB unlocks and draws nothing'},
]


# =========================================================================== Kernel.dll: ResetDevice (KRN-01, KRN-07)
DEV = (0x100775a4, '?pD3DDevice@@3PAUIDirect3DDevice9@@A')
RESET_GLOBALS = {'CurStreamSource': (0x10077584, '?CurStreamSource@@3PAUIDirect3DVertexBuffer9@@A'),
                 'DrawLists': (0x100775f8, '?DrawLists@@3PAUsRuntimeInstance@@A'),
                 'QuerryList': (0x100775fc, '?QuerryList@sOcclusionQuery@@2PAU1@A'),
                 'texlist': (0x10077688, '?globallist@sTexture@@2PAU1@A')}
DEVSLOT = lambda i: slot(obj(10), i)     # noqa: E731  the fake IDirect3DDevice9's vtable obj(10)
VBSLOT = lambda i: slot(obj(3), i)       # noqa: E731  the fake vertex buffers' vtable obj(3)


def _reset(primvb=True, dl=None, cur=0):
    """ResetDevice() with pD3DDevice obj(11) (the fake vtable obj(10): Reset [16], CreateVertexBuffer [26],
    SetStreamSource [100]), PrimVB obj(2) or 0, CurStreamSource `cur`, no textures / queries, DrawLists `dl`: None
    or the vb of one dynamic draw list obj(4) (remap set, stride 16, 3 vertices; the vb obj(5) or 0)."""
    data = [(DEV[0], DEV[1], P(obj(11))), (PRIM['PrimVB'][0], PRIM['PrimVB'][1], P(obj(2) if primvb else 0))]
    for k, v in (('CurStreamSource', cur), ('DrawLists', obj(4) if dl is not None else 0), ('QuerryList', 0),
                 ('texlist', 0)):
        data.append((RESET_GLOBALS[k][0], RESET_GLOBALS[k][1], P(v)))
    ov = {obj(11): P(obj(10)), obj(2): P(obj(3)), obj(5): P(obj(3)), obj(12): bytes(64)}
    if dl is not None:
        b = bytearray(0x48)
        struct.pack_into('<IIIIIII', b, 0x28, obj(5) if dl else 0, 0, 16, 0x142, 3, obj(12), 8)
        ov[obj(4)] = bytes(b)
    ov.update(fake_vtable(obj(10), 120))
    ov.update(fake_vtable(obj(3)))
    return regs(), args(), ov, data


RESET_POPS = _upd({obj(10) + 0x800 + 16 * i: 4 for i in range(120)},
                  {obj(10) + 0x800 + 16 * 16: 8, obj(10) + 0x800 + 16 * 26: 28, obj(10) + 0x800 + 16 * 100: 20,
                   obj(3) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 11: 20, obj(3) + 0x800 + 16 * 12: 4})
RESET_FAIL = {DEVSLOT(16): 0x88760869}      # D3DERR_DEVICELOST
RESET_OK = {DEVSLOT(16): 0, DEVSLOT(26): 0}


def _reset_rows():
    return [
        ('a second reset after a failed one (PrimVB 0), the stream source another buffer: no PrimVB->Release (1.4b: '
         'NULL->Release)', _reset(primvb=False, cur=obj(6)), RESET_FAIL,
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not calls_to(rn, VBSLOT(2)) and not returned(ro)),
        ('a dynamic draw list whose vertex buffer is already gone (0, a failed reset before): not released again '
         '(1.4b: NULL->Release)', _reset(dl=False), RESET_FAIL,
         lambda rn, ro: returned(rn) and len(calls_to(rn, VBSLOT(2))) == 1 and not returned(ro)),
        ('a failed reset with a dynamic draw list: its vb released and cleared (1.4b: the stale pointer kept, '
         'released again by the next reset)', _reset(dl=True), RESET_FAIL,
         lambda rn, ro: returned(rn) and len(calls_to(rn, VBSLOT(2))) == 2 and wint(rn, obj(4) + 0x28) == 0 and
         wint(ro, obj(4) + 0x28) is None),
        ('the device reset succeeds, recreating a draw list\'s vertex buffer fails (E_OUTOFMEMORY): vb 0, no Lock '
         '(KRN-07; 1.4b: Lock on the released buffer, memset through its unset pointer)', _reset(dl=True),
         {DEVSLOT(16): 0, DEVSLOT(26): 0x8007000e},
         lambda rn, ro: returned(rn) and rn['regs']['eax'] == 2 and wint(rn, obj(4) + 0x28) == 0 and
         not calls_to(rn, VBSLOT(11)) and calls_to(ro, VBSLOT(11)))]


def _reset_trigger(pair, f):
    out = []
    for desc, (rg, a, ov, data), rets, check in _reset_rows():
        out += with_rets(rets, lambda: a_trigger([(desc, rg, a, ov, check)])(_DataPair(pair, data), f))
    return out


CASES += [
    {'name': 'ResetDevice', 'image': 'kernel', 'ova': 0x10011350, 'sym': '?ResetDevice@@YAHXZ', 'ret': 'int',
     'switches': [], 'fixes': ['KRN-01', 'KRN-07'], 'entry': 'KRN-01', 'pops': RESET_POPS,
     'off': lambda: [c[:3] + (rets, c[3]) for c, rets in ((_reset(), RESET_FAIL),
                                                         (_reset(cur=obj(2)), RESET_FAIL), (_reset(), RESET_OK))],
     'trigger': _reset_trigger,
     'partial': 'ResetDevice (Close3DEngine\'s guarded PrimVB->Release is the same one-line test)',
     'fix_spec': 'trigger: no Release of a NULL PrimVB / dl->vb; a failed CreateVertexBuffer leaves vb 0'},
]


# =========================================================================== Kernel.dll: sCamera::SetRenderTarget (K-SetRenderTarget)
def _setrt(tex=True, data=True, fmt=0, dtex=True):
    """sCamera::SetRenderTarget(t, level, face, x, y, w, h, aspect) on camera obj(0); t obj(1) (width / height 256,
    dataFormat +0x40, data +0x4C -> obj(2): the sTexData {tex obj(3) or 0, ...}).  pRenderTargetSurface and
    pD3DDevice keep their image values (0)."""
    tb = bytearray(0x58)
    struct.pack_into('<ii', tb, 0x28, 256, 256)
    struct.pack_into('<i', tb, 0x40, fmt)
    struct.pack_into('<I', tb, 0x4c, obj(2) if data else 0)
    ov = {obj(0): bytes(0x200), obj(1): bytes(tb), obj(2): P(obj(3) if dtex else 0) + bytes(16)}
    return regs(ecx=obj(0)), args(obj(1) if tex else 0, 0, 0, *[f32_(v) for v in (0, 0, 1, 1, 1.333)]), ov


CASES += [
    {'name': 'sCamera::SetRenderTarget', 'image': 'kernel', 'ova': 0x100156d0,
     'sym': '?SetRenderTarget@sCamera@@QAEXPAUsTexture@@HHMMMMM@Z', 'ret': 'void', 'switches': [],
     'fixes': ['K-SetRenderTarget'], 'entry': 'K-SetRenderTarget', 'off': a_normal([_setrt(), _setrt(fmt=2)]),
     'trigger': lambda pair, f: a_trigger([
         ('a NULL texture slot: returns, nothing read (1.4b: t->data of NULL)', *_setrt(tex=False),
          lambda rn, ro: returned(rn) and not rn['calls'] and not returned(ro)),
         ('a texture without device data (data 0): returns (1.4b: NULL->tex)', *_setrt(data=False),
          lambda rn, ro: returned(rn) and not rn['calls'] and not returned(ro)),
         ('a render target (DataFormat 6) whose creation failed (tex 0): no target switch, no device call (1.4b: '
          'GetCubeMapSurface / GetSurfaceLevel on NULL)', *_setrt(fmt=6, dtex=False),
          lambda rn, ro: returned(rn) and not rn['calls'])])(pair, f),
     'fix_spec': 'trigger: a NULL texture, NULL data or a failed target is skipped'},
]


# =========================================================================== Sound.act: SoundDataLib::Serialize, the load (GE-04)
SDL_STREAM = obj(14)          # [read position, end] of the file's bytes (obj(13))
SDL_HEAP = obj(12)            # [the next free block] of the EngAlloc intrinsic (blocks in obj(11))
ENGALLOC_IMP = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _fread_stream_code():
    """A cdecl fread(buf, size, n, f) over the bytes [SDL_STREAM] .. [SDL_STREAM + 4]: copies size * n bytes and
    returns n, or returns 0 (nothing copied) when fewer are left."""
    s, e = struct.pack('<I', SDL_STREAM), struct.pack('<I', SDL_STREAM + 4)
    return (b'\x56\x57\x8b\x7c\x24\x0c\x8b\x44\x24\x10\x0f\xaf\x44\x24\x14' +
            b'\x8b\x35' + s + b'\x8b\x15' + e + b'\x29\xf2\x39\xd0\x77\x11' +
            b'\x89\xc1\xf3\xa4\x89\x35' + s + b'\x8b\x44\x24\x14\x5f\x5e\xc3' +
            b'\x31\xc0\x5f\x5e\xc3')


def _bump_alloc_code():
    """EngAlloc as an intrinsic: a new 0x240-byte block of obj(11) per call (its __LINE__ argument differs between
    the builds; an intrinsic's arguments are not compared)."""
    h = struct.pack('<I', SDL_HEAP)
    return b'\xa1' + h + b'\x81\x05' + h + b'\x40\x02\x00\x00\xc3'


def _sdl_intrinsics(on):
    import emucheck
    _no_fread_intrinsic(code={FREAD: _fread_stream_code()} if on else {})
    if on:
        emucheck.INTRINSICS[ENGALLOC_IMP] = _bump_alloc_code()
    else:
        emucheck.INTRINSICS.pop(ENGALLOC_IMP, None)


SDL_DATA = [(0x10032eec, '?pData@SoundDataLib@@2PAUSSourceData@@A', P(0)),
            (0x10033010, None, P(obj(10)))]      # g_SoundInfoProp.m_pProp (ours: g_SoundInfoProp + 4, by _sdl_at)


def _sdl_at(pair):
    """SDL_DATA's g_SoundInfoProp.m_pProp at our map address of g_SoundInfoProp + 4 (in place: the rows hold the list)."""
    SDL_DATA[1] = (0x10033010, pair.new.by_name['?g_SoundInfoProp@@3USoundInfoProp@@A'] + 4, P(obj(10)))


def _sdl(lengths):
    """SoundDataLib::Serialize("lib\\x.sdl", true): the file is one record per length (u16 length, then that many
    bytes of 0x41); fopen answers obj(2)."""
    body = b''.join(struct.pack('<H', n) + b'\x41' * n for n in lengths)
    ov = {obj(1): b'lib\\x.sdl\0', obj(13): body + bytes(16), SDL_STREAM: P(obj(13)) + P(obj(13) + len(body)),
          SDL_HEAP: P(obj(11)), obj(11): bytes(0x1000), obj(10): bytes(0x40)}
    return regs(), args(obj(1), 1), ov, {'imp:msvcr71.dll!fopen': obj(2)}


def _sdl_engallocs(r):
    return [c for c in r['calls'] if ENGALLOC_IMP[4:] in str(c['callee']) or 'EngAlloc' in str(c['callee'])]


def _sdl_trigger(pair, f):
    _sdl_at(pair)
    _sdl_intrinsics(True)
    try:
        return _rows_with_rets([
            ('a record of 0x4000 bytes (longer than buf[16000]) after a 20-byte one: the load ends there, true, the '
             'first record kept (1.4b: fread writes 0x4000 bytes into the 16000-byte stack buffer)',
             *_sdl([20, 0x4000, 20]),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and
             wint(rn, SDL_HEAP) == obj(11) + 0x240 and not (returned(ro) and wint(ro, SDL_HEAP) == obj(11) + 0x240))])(
            _DataPair(pair, SDL_DATA), f)
    finally:
        _sdl_intrinsics(False)


CASES += [
    {'name': 'SoundDataLib::Serialize (load)', 'image': 'sound', 'ova': 0x10008bf0,
     'sym': '?Serialize@SoundDataLib@@SA_NPBD_N@Z', 'ret': 'bool', 'switches': [], 'fixes': ['GE-04'], 'entry': 'GE-04',
     'follow': [(0x10007250, '??0SoundInfo@@QAE@XZ'), (0x100079e0, '?Load@SoundInfoProp@@QAEHPAUSoundInfo@@PADH@Z')],
     'off': lambda pair: _sdl_at(pair) or _sdl_intrinsics(True) or [c[:3] + (c[3], SDL_DATA) for c in
                                             (_sdl([20, 30]), _sdl([]), _sdl([16000, 5]), _sdl([20, 30])[:3] + ({},))],
     'trigger': _sdl_trigger,
     'fix_spec': 'trigger: a record longer than the 16000-byte buffer ends the load'},
]


# =========================================================================== Sound.act: SoundSourceCtl::Create (GE-05)
def _ssc_create(folder=b'lib\\', wave=b'engine.wav', flags=0x40000000):
    """SoundSourceCtl::Create(file, reset) on obj(0) (m_nFlags +0x26C; the volumes +0x248 / +0x2DC / +0x2E4);
    SoundDataLib::szFolder `folder`; SoundMgr::mgr's vtable the fake obj(3) (GetCatVolume [14]); EngAlloc (the
    CSSource) an intrinsic answering 0 (its __LINE__ argument differs between the builds), so no CSSource."""
    tb = bytearray(0x2f0)
    struct.pack_into('<I', tb, 0x26c, flags)
    struct.pack_into('<f', tb, 0x248, 100.0)
    struct.pack_into('<ff', tb, 0x2dc, 100.0, 1.0)
    struct.pack_into('<f', tb, 0x2e4, 1.0)
    ov = {obj(0): bytes(tb), obj(1): wave + b'\0'}
    ov.update(fake_vtable(obj(3)))
    data = [(0x10032ef0, '?szFolder@SoundDataLib@@2PADA', folder + b'\0'),
            (0x100325d0, '?mgr@SoundMgr@@1V1@A', P(obj(3)))]
    return regs(ecx=obj(0)), args(obj(1), 0), ov, data


def _ssc_alloc0(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[ENGALLOC_IMP] = b'\x31\xc0\xc3'
    else:
        emucheck.INTRINSICS.pop(ENGALLOC_IMP, None)


def _ssc_create_trigger(pair, f):
    _ssc_alloc0(True)
    try:
        rg, a, ov, data = _ssc_create(wave=b'w' * 300)
        return a_trigger([
            ('a 300-character WaveName after the library folder (the path buffer is 256 bytes): the path cut, the '
             'stack intact, returns (1.4b: strcat writes 305 bytes into path[256], over the saved registers and the '
             'return address)', rg, a, ov,
             lambda rn, ro: returned(rn) and not (returned(ro) and ro['regs']['ebx'] == rn['regs']['ebx']))])(
            _DataPair(pair, data), f)
    finally:
        _ssc_alloc0(False)


CASES += [
    {'name': 'SoundSourceCtl::Create', 'image': 'sound', 'ova': 0x10007d80, 'sym': '?Create@SoundSourceCtl@@UAEXPBD_N@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GE-05'], 'entry': 'GE-05', 'pops': {obj(3) + 0x800 + 16 * 14: 4},
     'follow': [(None, '?StabCopy@@YAPADPADPBDI@Z')],
     'off': lambda: _ssc_alloc0(True) or [c[:3] + ({}, c[3]) for c in
                                          (_ssc_create(), _ssc_create(flags=0), _ssc_create(wave=b'x' * 200))],
     'trigger': _ssc_create_trigger,
     'fix_spec': 'trigger: a WaveName longer than the path buffer is cut, not written past it'},
]


# =========================================================================== Sound.act: SoundSourceCtl::Action, the creation (GE-06)
def _ssc_act(sound_ok=1, created=0, sound=0, dt=0.1):
    """SoundSourceCtl::Action(dt) on obj(0): its vtable the fake obj(4) (Create [14]: a stub, m_pSound stays as
    given), no target, m_nSiblings 0, m_nFlags 0 (no library lookup), m_pSound `sound`, m_bCreated `created`;
    g_bSoundOK `sound_ok`.  Trace (a call in the image) is not run."""
    tb = bytearray(0x2f0)
    struct.pack_into('<I', tb, 0, obj(4))
    struct.pack_into('<I', tb, 0x2bc, sound)
    tb[0x2ec] = created
    ov = {obj(0): bytes(tb), obj(5): bytes(0x80)}
    ov.update(fake_vtable(obj(4)))
    return regs(ecx=obj(0)), args(f32_(dt)), ov, [(0x10032544, '?g_bSoundOK@@3_NA', bytes([sound_ok]))]


def _ssc_act_trigger(pair, f):
    out = []
    for desc, c, check in [
        ('no sound device (g_bSoundOK 0), the creation fails: marked created (m_bCreated 1), no error line; the next '
         'frames do not retry (1.4b: m_bCreated stays 0: Create and the error line every frame)', _ssc_act(sound_ok=0),
         lambda rn, ro: returned(rn) and rn['writes'].get(obj(0) + 0x2ec) in (1, b'\x01') and
         ro['writes'].get(obj(0) + 0x2ec) is None and len(rn['calls']) == 1 and len(ro['calls']) == 2),
        ('marked created without a sound (as above), the device has appeared since (g_bSoundOK 1): Create once more '
         '(1.4b: never marked so; the case cannot arise)', _ssc_act(created=1),
         lambda rn, ro: returned(rn) and calls_to(rn, slot(obj(4), 14)) and not calls_to(ro, slot(obj(4), 14)))]:
        out += a_trigger([(desc, *c[:3], check)])(_DataPair(pair, c[3]), f)
    return out


CASES += [
    {'name': 'SoundSourceCtl::Action (creation)', 'image': 'sound', 'ova': 0x100084d0,
     'sym': '?Action@SoundSourceCtl@@UAEXM@Z', 'ret': 'void', 'switches': [], 'fixes': ['GE-06'], 'entry': 'GE-06',
     'pops': {obj(4) + 0x800 + 16 * 14: 8},
     'own_reads': [(obj(0) + 0x2bc, obj(0) + 0x2c0), (0x10033460, 0x10033461)],     # (the fix's m_pSound / g_bSoundOK tests)
     'off': lambda: [c[:3] + ({}, c[3]) for c in (_ssc_act(), _ssc_act(created=1, sound=obj(5), dt=-1.0),
                                                   _ssc_act(sound=obj(5), dt=-1.0))],
     'trigger': _ssc_act_trigger,
     'fix_spec': 'trigger: without a sound device a failed creation is marked done; a device appearing later retries'},
]


# =========================================================================== SH3Sound.act: SdMenu::Action, the first update (GE-11)
CSS_FN = '?CreateSoundSource@@YAPAVSoundSourceCtl@@PAPAUsRuntimeInstance@@PAXIPAD2H_N3@Z'
CSS_FN_ORIG = '?CreateSoundSource@@YAPAUSoundSource@@PAPAUsRuntimeInstance@@PAXIPAD2H_N3@Z'     # (1.4b's map name)


def _css_alias():
    """1.4b's map names CreateSoundSource's return type SoundSource, ours SoundSourceCtl: the same function."""
    import emucheck
    emucheck.ALIASES[CSS_FN_ORIG] = CSS_FN


def _sdmenu(flag=0):
    """SdMenu::Action(dt) on obj(0) (m_bFlag +0x44, the 35 slots after it); CreateSoundSource (a call in the image,
    not run) answers the controller obj(5) (vtable the fake obj(6): Action [9]) or, in the trigger, 0."""
    ov = {obj(0): bytes(0x100), obj(0) + 0x44: bytes([flag]), obj(5): P(obj(6)) + bytes(0x2f0)}
    ov.update(fake_vtable(obj(6)))
    return regs(ecx=obj(0)), args(f32_(0.5)), ov


CASES += [
    {'name': 'SdMenu::Action', 'image': 'sh3sound', 'ova': 0x10003710, 'sym': '?Action@SdMenu@@UAEXM@Z', 'ret': 'void',
     'switches': [], 'fixes': ['GE-11'], 'entry': 'GE-11', 'pops': {obj(6) + 0x800 + 16 * 9: 4},
     'off': lambda: _css_alias() or [c + ({CSS_FN: obj(5)},) for c in (_sdmenu(), _sdmenu(flag=1))],
     'trigger': lambda pair, f: with_rets({CSS_FN: 0}, lambda: a_trigger([
         ('no "SoundSource" class (Sound.act not loaded): every CreateSoundSource gives NULL, the slots stay NULL, the '
          'menu marked done (1.4b: the music track\'s flags written through NULL)', *_sdmenu(),
          lambda rn, ro: returned(rn) and rn['writes'].get(obj(0) + 0x44) in (1, b'\x01') and not returned(ro))])(
         pair, f)),
     'fix_spec': 'trigger: a NULL CreateSoundSource result is skipped'},
]


# =========================================================================== SH3Sound.act: SdAmbient::Action, the local rain (GE-13)
AMB_FOLLOW = [(0x10001100, '?Clamp@@YAMMMM@Z'), (0x10001710, '?Update@Gust@@QAEPAU1@M@Z'),
              (0x100020a0, '?Get@Gust@@QAEMXZ'), (0x10001e20, '?InRainArea@@YA_NPAMPAUsObject@@@Z')]


def _amb(player=True):
    """SdAmbient::Action(dt) on obj(0) in a cross-fade (m_nFade 2: SetVolume, a call in the image, not run) above
    water (g_nAmbientEnv 1) while it rains (m_pSky obj(5): m_mgr.m_nPrecipitation +0x404 = 1): target set, the owner
    obj(1) (an SdScene: vtable the fake obj(2), IsKindOf [2] 1; wind +0x3D0 3.0; m_player +0x7F8 obj(6), a unit
    without geometry, or 0), the camera mode object obj(3) (vtable obj(4): Message [3] answers 3, exterior), the gust
    over (m_fTime 1000, 6 keys: Update / Get / Clamp / InRainArea run in the image), no sounds."""
    tb = bytearray(0x110)
    struct.pack_into('<I', tb, 0x2c, obj(7))
    struct.pack_into('<I', tb, 0x40, obj(1))
    tb[0x44] = 1
    struct.pack_into('<I', tb, 0x6c, obj(3))
    struct.pack_into('<f', tb, 0x74 + 4, 1000.0)
    struct.pack_into('<f', tb, 0x74 + 0x88, 1.0)
    struct.pack_into('<i', tb, 0x74 + 0x8c, 6)
    struct.pack_into('<iI', tb, 0x108, 2, obj(5))
    ob = bytearray(0x800)
    struct.pack_into('<I', ob, 0, obj(2))
    struct.pack_into('<f', ob, 0x3d0, 3.0)
    struct.pack_into('<I', ob, 0x7f8, obj(6) if player else 0)
    ov = {obj(0): bytes(tb), obj(1): bytes(ob), obj(3): P(obj(4)), obj(5): bytes(0x404) + P(1), obj(6): bytes(0x100)}
    ov.update(fake_vtable(obj(2)))
    ov.update(fake_vtable(obj(4)))
    data = [(0x1000f964, '?g_nAmbientEnv@@3HA', P(1)), (0x1000f968, '?g_nAmbientEnvOld@@3HA', P(1))]
    return regs(ecx=obj(0)), args(f32_(0.05)), ov, {slot(obj(2), 2): 1, slot(obj(4), 3): 3}, data


CASES += [
    {'name': 'SdAmbient::Action', 'image': 'sh3sound', 'ova': 0x10002330, 'sym': '?Action@SdAmbient@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['GE-13'], 'entry': 'GE-13', 'follow': AMB_FOLLOW,
     'pops': {obj(2) + 0x800 + 16 * 2: 4, obj(4) + 0x800 + 16 * 3: 12},
     'off': lambda: [_amb()],
     'trigger': lambda pair, f: _rows_with_rets([
         ('raining above water with no player unit (the museum, the menus: m_player 0): no rain test, the rain '
          'loop off (1.4b: InRainArea reads NULL->geometry)', *_amb(player=False)[:4],
          lambda rn, ro: returned(rn) and not returned(ro))])(_DataPair(pair, _amb()[4]), f),
     'fix_spec': 'trigger: no player unit skips the local rain test'},
]


# =========================================================================== Kernel.dll: sVertexProgram::Load, a failed assembly (GE-20)
VSP_ERR = obj(14)      # the errors buffer the D3DXAssembleShader intrinsic hands back (0: none)


def _vsp_assemble_code():
    """D3DXAssembleShader (stdcall, 7 arguments) failing: *ppErrorMsgs = [VSP_ERR], E_FAIL."""
    return (b'\x8b\x44\x24\x1c\x8b\x15' + struct.pack('<I', VSP_ERR) + b'\x89\x10' +
            b'\xb8\x05\x40\x00\x80\xc2\x1c\x00')


VSP_ASM = ('code:0x10020400', '_D3DXAssembleShader@28')


def _vsp_intrinsic(on):
    """(1.4b's static D3DX code is unnamed: our import thunk is aliased to its address.)"""
    import emucheck
    emucheck.ALIASES[VSP_ASM[1]] = VSP_ASM[0]
    for n in VSP_ASM:
        if on:
            emucheck.INTRINSICS[n] = _vsp_assemble_code()
        else:
            emucheck.INTRINSICS.pop(n, None)


def _vsp(errors=True):
    """sVertexProgram::Load() on obj(0) (loaded +0x39 0, code +0x28 obj(1), codeSize +0x2C, errorText +0x34 0);
    bAvailable 1; the assembly fails, its error buffer obj(8) (vtable the fake obj(9): GetBufferPointer [3] answers
    the text obj(10)) or none."""
    tb = bytearray(0x40)
    struct.pack_into('<II', tb, 0x28, obj(1), 16)
    ov = {obj(0): bytes(tb), obj(1): bytes(16), obj(8): P(obj(9)), obj(10): b'error X1234\0', VSP_ERR: P(obj(8) if errors else 0),
          obj(11): bytes(64)}
    ov.update(fake_vtable(obj(9)))
    data = [(0x10077538, '?bAvailable@sVertexProgram@@2_NA', b'\x01'), (0x10077598, '?VSCode@@3PAUID3DXBuffer@@A', P(0))]
    return regs(ecx=obj(0)), args(), ov, {slot(obj(9), 3): obj(10), 'imp:msvcr71.dll!malloc': obj(11)}, data


CASES += [
    {'name': 'sVertexProgram::Load', 'image': 'kernel', 'ova': 0x10016c60, 'sym': '?Load@sVertexProgram@@AAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['GE-20'], 'entry': 'GE-20', 'pops': {obj(9) + 0x800 + 16 * 3: 4},
     'follow': [(None, ENGALLOC_IN)],     # (1.4b inlines EngAlloc: malloc, _msize, the statistics)
     'off': lambda: _vsp_intrinsic(True) or [_vsp()],
     'trigger': lambda pair, f: _rows_with_rets([
         ('the assembly fails without an error buffer (D3DX leaves it NULL): errorText "D3DXAssembleShader failed" '
          '(1.4b: NULL->GetBufferPointer)', *_vsp(errors=False)[:4],
          lambda rn, ro: returned(rn) and not returned(ro))])(_DataPair(pair, _vsp()[4]), f),
     'fix_spec': 'trigger: a failed assembly without an error buffer gives a fixed text'},
]


# =========================================================================== Kernel.dll: SetStageState, the argument sources (GE-22)
STAGE_POPS = _upd({obj(10) + 0x800 + 16 * i: 4 for i in range(120)},
                  {obj(10) + 0x800 + 16 * 57: 12, obj(10) + 0x800 + 16 * 67: 16, obj(10) + 0x800 + 16 * 69: 16})


def _stage(src, stage=1):
    """SetStageState(stage, m, func, mask): the material obj(1) (texFactor +0x80 0, lodBias +0x90 0), func = colour
    op 5 (not a preset) with arg1 source `src` (the field after the 6-bit op), the mask those two fields (0x3FF); the device
    obj(11) (vtable the fake obj(10): SetTextureStageState [67])."""
    func = 5 | (src << 6)
    ov = {obj(1): bytes(0xb0), obj(11): P(obj(10))}
    ov.update(fake_vtable(obj(10), 120))
    return (regs(), args(stage, obj(1), func, 0, 0x3ff, 0), ov, {},
            [(DEV[0], DEV[1], P(obj(11)))])


def _stage_args(r):
    return [c['args'][3] for c in calls_to(r, slot(obj(10), 67)) if len(c['args']) > 3]     # (this, stage, type, value)


CASES += [
    {'name': 'SetStageState', 'image': 'kernel', 'ova': 0x10011710,
     'sym': '?SetStageState@@YAXHPAUsMaterial@@_K1@Z', 'ret': 'void', 'switches': [], 'fixes': ['GE-22'],
     'entry': 'GE-22', 'pops': STAGE_POPS, 'follow': [(0x100476d0, '__aullshr')],
     'off': lambda: [_stage(s) for s in (0, 1, 2, 3, 4)],
     'trigger': lambda pair, f: _rows_with_rets([
         ('an argument source code 5 (only 0..4 exist): D3DTA_CURRENT | D3DTA_ALPHAREPLICATE = 0x21 (1.4b: '
          'ArgSource[5], the float 1.0 after the table: 0x3F800020; codes 6, 7 happen to read 1, 8 reads -1)', *_stage(5)[:4],
          lambda rn, ro: returned(rn) and returned(ro) and 0x21 in _stage_args(rn) and 0x21 not in _stage_args(ro))])(
         _DataPair(pair, _stage(5)[4]), f),
     'fix_spec': 'trigger: an argument source above 4 maps to D3DTA_CURRENT'},
]


# =========================================================================== Kernel.dll: sCamera::LowRender, the light list (GE-01)
def _lowrender(n):
    """sCamera::LowRender(obj, 0) on the camera obj(0) holding n lights (lights[20] +0x10C, nLights +0x15C); obj the
    light obj(1) (vtable the fake obj(2): IsKindOf [2] answers 1; _unk_0xae 3: a light, kept for its subtree; no
    geometry: nothing drawn; its other bytes 0xFF, so its slot is -1: LIGHT_OFF touches no device)."""
    cam = bytearray(0x200)
    for i in range(n):
        struct.pack_into('<I', cam, 0x10c + 4 * i, obj(1))
    struct.pack_into('<i', cam, 0x15c, n)
    lt = bytearray(b'\xff' * 0x200)
    struct.pack_into('<II', lt, 0, obj(2), 0)
    struct.pack_into('<I', lt, 0x28, 0)
    lt[0xae] = 3
    ov = {obj(0): bytes(cam), obj(1): bytes(lt)}
    ov.update(fake_vtable(obj(2)))
    return regs(ecx=obj(0)), args(obj(1), 0), ov, {slot(obj(2), 2): 1}


CASES += [
    {'name': 'sCamera::LowRender (lights)', 'image': 'kernel', 'ova': 0x10012c90,
     'sym': '?LowRender@sCamera@@QAEXPAUsObject@@H@Z', 'ret': 'void', 'switches': [], 'fixes': ['GE-01'],
     'entry': 'GE-01', 'pops': {obj(2) + 0x800 + 16 * 2: 4},
     'off': lambda: [_lowrender(0), _lowrender(5), _lowrender(19)],
     'trigger': lambda pair, f: _rows_with_rets([
         ('a 21st light (20 already in lights[20]): not added, nLights stays 20 (1.4b: lights[20] is nLights: the '
          'light\'s address written into the count, then the count walked down from there)', *_lowrender(20),
          lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x15c) in (None, 20) and
          not (returned(ro) and wint(ro, obj(0) + 0x15c) in (None, 20)))])(pair, f),
     'fix_spec': 'trigger: a light past the 20 slots is not added'},
]
