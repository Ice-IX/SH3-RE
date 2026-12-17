r"""arglog.py: ArgLog.bin, the inputs the instrumented build recorded (docs/modernization/TEST_PLAN.md T2, record and
replay; the recorder: src/.../Kernel/ArgLog.cpp, the recording macro and the item format: Kernel/ArgLog.h).

The file: b"SH3ARGL1", then records: u16 name length, the function id ("Kernel!MatrixProduct": the id of
src/tests/invariants/functions_list.tsv), u32 the function's call number while recording, u16 items length, the items.
An item: u8 kind, u8 slot, u16 offset, u16 size, size bytes.  Kinds:
  'V'  an argument's value (4 bytes; 8 for a double, which takes slots N and N+1)
  'P'  the bytes a pointer argument's function reads, from pointer + offset (size 0: only "not null")
  'Z'  a null pointer argument
  'T'  bytes of the object (this + offset); slot 0xff
SLOT = the argument's position in dwords on the stack of the original's convention (this not counted).

Replay (the differential harnesses): a recorded input becomes a case of the harness's own kind.  The generated input of
the case (registers, arguments, generated memory) is the background; 'V' / 'Z' items replace argument slots, 'P' and
'T' items are laid over generated memory at the generated pointer (+ offset) and at ecx (+ offset).  Pointers INSIDE an
object are never recorded (the instrumentation records only pointer-free fields: see ArgLog.h), so a replayed object's
pointer fields are the harness's generated ones, as for its generated cases.

The repository's recordings: src/tests/replay/recordings/*.bin (re/tools/arglog_import.py writes them; at most
PER_FN records per function and MAX_BYTES per file).  SH3_ARGLOG_REPLAY=FILE_OR_DIR (or a runner's --arglog) replays
another file or folder instead; "none" replays nothing.
"""
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
RECORDINGS = os.path.join(REPO, 'src', 'tests', 'replay', 'recordings')
MAGIC = b'SH3ARGL1'
PER_FN = 64                 # records per function kept in the repository
MAX_BYTES = 512 * 1024      # size cap of one recordings file

# The instrumented functions (Kernel/ArgLog.h's SH3_ARGLOG sites) and the harness that replays each:
#   k7   src/tests/Kernel/run_tests.py (K7): our function natively (VC7.1 or VS2022) against the emulated 1.4b
#   cam  src/tests/Kernel/run_cam_tests.py: the same for the sCamera members
#   fn_dll / fn_sim  src/tests/invariants/run_fn_dll.py / run_fn_sim.py: our VC7.1 function emulated against the
#        emulated 1.4b (as their generated cases; --vs2022 runs none)
FUNCTIONS = {
    'Kernel!MatrixTranspose': 'k7', 'Kernel!MatrixProduct': 'k7', 'Kernel!MatrixProductWithTranspose': 'k7',
    'Kernel!VectorInverseRotate': 'k7', 'Kernel!VectorInverseTransform': 'k7', 'Kernel!VectorialProduct': 'k7',
    'Kernel!Normalize': 'k7', 'Kernel!FastNormalize': 'k7', 'Kernel!GetNormalVector': 'k7',
    'Kernel!PointProjectionOnLine': 'k7', 'Kernel!Reflect': 'k7', 'Kernel!ComputeFaceNormal': 'k7',
    'Kernel!QuatToMatrix': 'k7', 'Kernel!QuatToVersorAngle': 'k7', 'Kernel!QuatProduct': 'k7',
    'Kernel!MatrixToQuat': 'k7', 'Kernel!GetBezierCoefs': 'k7', 'Kernel!Transform3D::Rotate': 'k7',
    'Kernel!Transform3D::ToRadAngles': 'k7', 'Kernel!Transform3D::SetRotation': 'k7',
    'Kernel!Transform3D::Inverse': 'k7', 'Kernel!sBiCubicEvaluator::SetTriangle': 'k7',
    'Kernel!sBiCubicEvaluator::EvalY': 'k7',
    'Kernel!sCamera::SetParameters': 'cam', 'Kernel!sCamera::ProjectToViewport': 'cam',
    'Kernel!sCamera::ViewportTo3D': 'cam', 'Kernel!sCamera::Projection': 'cam',
    'EnvSim!LerpColor': 'fn_dll', 'EnvSim!VectorLerp': 'fn_dll', 'EnvSim!MoonLongitudeTerms': 'fn_dll',
    'EnvSim!MoonLatitudeTerms': 'fn_dll', 'EnvSim!SunEquatorial': 'fn_dll', 'EnvSim!FogTable::GetAB': 'fn_dll',
    'EnvSim!FogTable::GetEF': 'fn_dll', 'EnvSim!FogTable::GetG': 'fn_dll',
    'SH3Sim!SimWrap': 'fn_sim', 'SH3Sim!SimApproach': 'fn_sim', 'SH3Sim!SimRound': 'fn_sim',
    'SH3Sim!SimMadV': 'fn_sim', 'SH3Sim!SimMulM3': 'fn_sim', 'SH3Sim!SimTdcIntercept': 'fn_sim',
    'SH3Sim!SimClampAngle': 'fn_sim',
}


class Item(object):
    __slots__ = ('kind', 'slot', 'off', 'data')

    def __init__(self, kind, slot, off, data):
        self.kind, self.slot, self.off, self.data = kind, slot, off, data

    def __repr__(self):
        return 'Item(%s, %d, %d, %s)' % (self.kind, self.slot, self.off, self.data.hex())


class Record(object):
    __slots__ = ('fn', 'call', 'raw', 'items')

    def __init__(self, fn, call, raw):
        self.fn, self.call, self.raw = fn, call, raw
        self.items = parse_items(raw)

    def key(self):
        return (self.fn, self.raw)

    def value(self, slot):
        """The 'V' item's bytes at slot, or None."""
        for it in self.items:
            if it.kind == 'V' and it.slot == slot:
                return it.data
        return None


def parse_items(raw):
    out, i = [], 0
    while i < len(raw):
        if i + 6 > len(raw):
            raise ValueError('truncated item header')
        kind, slot, off, size = struct.unpack_from('<BBHH', raw, i)
        if chr(kind) not in 'VPZT' or i + 6 + size > len(raw):
            raise ValueError('bad item %r at %d' % (chr(kind), i))
        out.append(Item(chr(kind), slot, off, bytes(raw[i + 6:i + 6 + size])))
        i += 6 + size
    return out


def read(path, strict=False):
    """(records, problems): the records of ArgLog.bin; a truncated or corrupt tail (the game ended while writing) ends
    the list with a problem line unless strict."""
    data = open(path, 'rb').read()
    if data[:8] != MAGIC:
        raise ValueError('%s: not an ArgLog.bin (no %r header)' % (path, MAGIC))
    recs, probs, i = [], [], 8
    while i < len(data):
        try:
            (n,) = struct.unpack_from('<H', data, i)
            fn = data[i + 2:i + 2 + n].decode('ascii')
            call, size = struct.unpack_from('<IH', data, i + 2 + n)
            j = i + 2 + n + 6
            if j + size > len(data):
                raise ValueError('truncated record')
            recs.append(Record(fn, call, data[j:j + size]))
            i = j + size
        except (struct.error, ValueError, UnicodeDecodeError) as e:
            probs.append('%s: %s at byte %d (%d bytes left): the rest is ignored' % (path, e, i, len(data) - i))
            if strict:
                raise ValueError(probs[-1])
            break
    return recs, probs


def write(path, records):
    with open(path, 'wb') as f:
        f.write(MAGIC)
        for r in records:
            name = r.fn.encode('ascii')
            f.write(struct.pack('<H', len(name)) + name + struct.pack('<IH', r.call, len(r.raw)) + r.raw)


def source():
    """The replay source: SH3_ARGLOG_REPLAY (a file, a folder, or 'none'), else the repository's recordings folder."""
    return os.environ.get('SH3_ARGLOG_REPLAY') or RECORDINGS


def load(src=None):
    """({function id: [Record]}, [file names]) from a file or every *.bin of a folder (sorted), or ({}, []) when there is
    none (no recording yet: the replay steps then SKIP)."""
    src = src or source()
    if src.lower() == 'none':
        return {}, []
    if os.path.isdir(src):
        files = [os.path.join(src, f) for f in sorted(os.listdir(src)) if f.lower().endswith('.bin')]
    elif os.path.isfile(src):
        files = [src]
    else:
        files = []
    out = {}
    for p in files:
        recs, probs = read(p, strict=True)
        for r in recs:
            out.setdefault(r.fn, []).append(r)
    return out, files


_CACHE = {}


def records(fid, src=None):
    """The recorded inputs of one function (an empty list when there are none)."""
    key = src or source()
    if key not in _CACHE:
        _CACHE[key] = load(key)
    return list(_CACHE[key][0].get(fid, []))


def files(src=None):
    key = src or source()
    if key not in _CACHE:
        _CACHE[key] = load(key)
    return list(_CACHE[key][1])


def emu_inputs(rec, regs, args):
    """A recorded input over a generated one of an emucheck harness (t7emu / run_fn_sim / run_fn_dll): (regs, args,
    overlays).  args are the stack dwords (generated values of class 'p' where a pointer goes: valid pointers into
    generated memory, which the recorded bytes then fill)."""
    regs, args, ov = dict(regs), list(args), {}
    for it in rec.items:
        if it.kind == 'V':
            for k in range(0, len(it.data), 4):
                args[it.slot + k // 4] = struct.unpack_from('<I', it.data, k)[0]
        elif it.kind == 'Z':
            args[it.slot] = 0
        elif it.kind == 'P':
            if it.data:
                ov[(args[it.slot] + it.off) & 0xffffffff] = it.data
        elif it.kind == 'T':
            ov[(regs['ecx'] + it.off) & 0xffffffff] = it.data
    return regs, args, ov


def over_cases(recs, base):
    """The recorded inputs as cases of an emucheck harness: record k over the harness's generated case k (modulo their
    number), keeping its other parts (fixed fields, callee results, image data); the recorded bytes win where they
    overlap the case's own overlays."""
    out = []
    for k, rec in enumerate(recs):
        b = base[k % len(base)]
        regs, args, ov = emu_inputs(rec, b[0], b[1])
        merged = {a: v for a, v in (b[2] or {}).items() if a not in ov}
        merged.update(ov)
        out.append((regs, args, merged) + tuple(b[3:]))
    return out


def describe(rec, limit=6):
    """A short text of a record's scalar inputs (for failure reports)."""
    out = []
    for it in rec.items:
        if it.kind == 'V' and len(it.data) == 4:
            out.append('a%d=%.9g' % (it.slot, struct.unpack('<f', it.data)[0]))
        elif it.kind == 'V':
            out.append('a%d=%.17g' % (it.slot, struct.unpack('<d', it.data)[0]))
        elif it.kind == 'P' and it.data:
            n = min(len(it.data) // 4, 3)
            out.append('*a%d=(%s%s)' % (it.slot, ', '.join('%.7g' % v for v in struct.unpack('<%df' % n, it.data[:4 * n])),
                                         ', ...' if len(it.data) > 12 else ''))
        elif it.kind == 'T':
            out.append('this+0x%x[%d]' % (it.off, len(it.data)))
        elif it.kind == 'Z':
            out.append('a%d=null' % it.slot)
    return ' '.join(out[:limit]) + (' ...' if len(out) > limit else '')
