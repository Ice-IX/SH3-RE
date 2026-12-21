r"""Load harness of OUR rebuilt Kernel.dll (package K7, docs/dll-rebuild/K7.md).

Usage: python run_tests.py [--out DIR] [--dll KERNEL_DLL] [--cases N] [--seed S] [--no-oracle] [--json F] [--vs2022]

 1. Builds Kernel.dll from source with re/tools/build_kernel.py into OUT\dll (or takes --dll, a DLL of
    OURS with its Kernel.map and Kernel.lib next to it) and copies the toolchain's msvcr71.dll next to it.
 2. Reads the export table of a COPY of the original Kernel.dll (OUT\orig; read as data with pefile,
    never loaded or run) and checks that our DLL exports the same names under the same ordinals.
 3. kernel_probe.exe (no import library) LoadLibrary's our DLL, resolves all 637 exports by name AND by
    ordinal and unloads it; every export must resolve, name and ordinal must give the same address and
    that address must be our export table's.
 4. test_kernel_calls.exe (Kernel.h client view, linked with our Kernel.lib) runs the hand tests of the
    side-effect-free exports (math, vectors/matrices/quaternions, Random, fastsin, EngAlloc accounting,
    runtime-class lists, hash/association tables, finders, auto pointers, TGA decoding from memory,
    bicubic evaluator) and then the differential cases of step 5.
 5. Differential cases (unless --no-oracle): for each pure math export, N input sets are generated; the
    ORIGINAL function (from the copy) and our function are emulated on them with re/tools/emucheck.py's
    emulator, and our function is also run natively by test_kernel_calls.exe on the same inputs.  The
    native results are compared with the emulated original (bytes of every argument buffer, return value)
    and, for triage, with our emulated function.  Functions whose original calls anything but an
    emulated CRT helper (the callee would be a stub) are reported and not compared, unless FOLLOW names the
    callee: then it runs for real on both sides (ComputeFaceNormal, Transform3D::Rotate).

 6. Replay (TEST_PLAN.md T2): the inputs the instrumented build recorded in play (re/tools/arglog.py; the repository's
    src/tests/replay/recordings, or --arglog FILE_OR_DIR) are added as cases of the same functions (case ids
    NAME#rK) and compared the same way: the recorded arguments and the recorded bytes of the pointed-to buffers and
    of the object laid over the generated buffers.  No recording: the step prints SKIP and adds nothing.

--vs2022 (stage 3a): step 1 builds Kernel.dll with build_vs.cmd into OUT\vs2022 (or takes --dll, a build_vs.cmd
Kernel.dll: its import library in <dir>\obj\Kernel\), and the test programs are compiled and linked with the pinned
VS2022 toolset and the 3a flags (../vs2022.py) instead of VC7.1; the checks are the same.

No D3D device, window or file outside OUT is created.  Exit status 0 = everything passed.
Environment: SH3_TOOLS etc. via re/tools/toolpaths.py; SH3MATCH_TMP for the build (default OUT\tmp).
"""
import argparse
import json
import os
import random
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(ROOT, 're', 'tools')
sys.path.insert(0, os.path.dirname(HERE))
import thistree  # noqa: E402,F401  SH3_UBI -> this checkout's src (build_kernel.py compiles through it)
sys.path.insert(0, TOOLS)
import toolpaths  # noqa: E402
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
sys.path.insert(0, os.path.dirname(HERE))
import vs2022  # noqa: E402

VS2022 = False      # --vs2022: the test programs are built with the pinned VS2022 toolset (use_vs2022)

KERNEL_SRC = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src', 'Kernel')
MSVCR71 = os.path.normpath(os.path.join(toolpaths.VC7LIB, '..', '..', 'SDK', 'v1.1', 'Bin', 'msvcr71.dll'))
FLAGS = '/nologo /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS'.split()
BUF, OFS = 256, 64             # argument buffer size and pointer offset (test_kernel_calls.cpp)

# ------------------------------------------------------------------ differential case specifications
# name (test_kernel_calls.cpp's wrapper) -> (decorated-name prefix, this spec, argument specs[, fixed cases])
# b = 256-byte buffer, b? = buffer or null, f = float in +-[0.125, 8), B = bool, i:LO:HI, x = dword, h = word,
# r:LO:HI = float32 uniform in [LO, HI], l:LO:HI = float32 log-uniform in [LO, HI] (0 < LO < HI: realistic magnitudes
# such as a far plane in the thousands); the buffer kinds of BUFFERS (c, cam, pt, px: the sCamera cases of
# run_cam_tests.py).  Fixed cases: a list of {argument index: float value, or a generator key such as 'zn'}; case k
# (k < len(fixed)) uses entry k over the generated values (exact cases such as znear 0.03 / zfar 2200).
SPECS = {
    'MatrixTranspose': ('?MatrixTranspose@@', None, ['b']),
    'MatrixProduct': ('?MatrixProduct@@', None, ['b', 'b', 'b']),
    'MatrixProductWithTranspose': ('?MatrixProductWithTranspose@@', None, ['b', 'b', 'b']),
    'VectorInverseRotate': ('?VectorInverseRotate@@', None, ['b', 'b', 'b']),
    'VectorInverseTransform': ('?VectorInverseTransform@@', None, ['b', 'b', 'b']),
    'VectorialProduct': ('?VectorialProduct@@', None, ['b', 'b', 'b']),
    'Normalize': ('?Normalize@@', None, ['b', 'b']),
    'FastNormalize': ('?FastNormalize@@', None, ['b', 'b']),
    'GetNormalVector': ('?GetNormalVector@@', None, ['b', 'b']),
    'ColorToVector': ('?ColorToVector@@', None, ['x', 'b', 'B']),
    'ColorToQuat': ('?ColorToQuat@@', None, ['x', 'b', 'B']),
    'QuatToColor': ('?QuatToColor@@', None, ['b']),
    'PointInsideTriangleQuad': ('?PointInsideTriangleQuad@@', None, ['b', 'b', 'b', 'b', 'b', 'b?']),
    'PointInsideExtendedTriangleQuad': ('?PointInsideExtendedTriangleQuad@@', None,
                                        ['b', 'b', 'b', 'b', 'b', 'f', 'b?']),
    'PointInsideEqPolygon': ('?PointInsideEqPolygon@@', None, ['b', 'i:0:5', 'b', 'f']),
    'PointInsideEqPolyhedron': ('?PointInsideEqPolyhedron@@', None, ['b', 'i:0:4', 'b', 'f']),
    'PointProjectionOnLine': ('?PointProjectionOnLine@@', None, ['b', 'b', 'b', 'B']),
    'GetReflexionTransform': ('?GetReflexionTransform@@', None, ['b', 'b']),
    'Reflect': ('?Reflect@@', None, ['b', 'b', 'b']),
    'GetLineFrom2Points': ('?GetLineFrom2Points@@', None, ['b', 'b', 'b']),
    'ComputeFaceNormal': ('?ComputeFaceNormal@@', None, ['b', 'b', 'b', 'b', 'B']),
    'QuatToMatrix': ('?QuatToMatrix@@', None, ['b', 'b']),
    'QuatToVersorAngle': ('?QuatToVersorAngle@@', None, ['b', 'b']),
    'QuatProduct': ('?QuatProduct@@', None, ['b', 'b', 'b']),
    'MatrixToQuat': ('?MatrixToQuat@@', None, ['b', 'b']),
    'GetBezierCoefs': ('?GetBezierCoefs@@', None, ['b', 'f', 'f', 'f', 'f']),
    'GetDefBezierTangents': ('?GetDefBezierTangents@@', None, ['b', 'i:1:5', 'i:1:3', 'i:0:4', 'b']),
    'copyoverlap': ('?copyoverlap@@', None, ['b', 'b', 'i:0:128']),
    'shiftright': ('?shiftright@@', None, ['b', 'i:0:40']),
    'dwrev': ('?dwrev@@', None, ['x']),
    'wrev': ('?wrev@@', None, ['h']),
    'Transform3D::Init': ('?Init@Transform3D@@', 'b', ['B', 'B']),
    'Transform3D::Rotate': ('?Rotate@Transform3D@@', 'b', ['i:0:3', 'f', 'i:0:1']),
    'Transform3D::ToRadAngles': ('?ToRadAngles@Transform3D@@', 'b', ['b', 'i:0:5']),
    'Transform3D::SetRotation': ('?SetRotation@Transform3D@@', 'b', ['f', 'f', 'f', 'i:0:5']),
    'Transform3D::Inverse': ('?Inverse@Transform3D@@', 'b', ['b']),
    'sBiCubicEvaluator::SetTriangle': ('?SetTriangle@sBiCubicEvaluator@@', 'b', ['b'] * 6),
    'sBiCubicEvaluator::EvalY': ('?EvalY@sBiCubicEvaluator@@', 'b', ['f', 'f', 'b?', 'b?']),
}
# callees executed for real on both sides (emucheck's --follow): the functions whose original calls another export,
# which would otherwise be a stub (and the function "not compared"); the callees are in the differential set too
FOLLOW = {
    'ComputeFaceNormal': ['?VectorialProduct@@', '?Normalize@@'],
    'Transform3D::Rotate': ['?MatrixProduct@@'],
}
# not in the differential set, hand-tested only: fastsin / fastcos / VersorAngleToQuat read the sine
# table that the DLL's static initializer fills (zero in an emulated image); Random32 / RandomSeed /
# EngAlloc / EngFree use global state.
NOT_DIFFERENTIAL = {
    'fastsin': 'sine table filled by a static initializer (zero in the emulated image)',
    'fastcos': 'sine table filled by a static initializer (zero in the emulated image)',
    'VersorAngleToQuat': 'calls/inlines fastsin/fastcos (sine table)',
}
FTOL = 2e-6                    # relative bound for "close" float results (x87 vs host libm, see K7.md)
# --vs2022 only, the "3a" column (STAGE3A_WORKPLAN decision 1: the same within float tolerance): VC7.1 keeps a
# function's float temporaries in x87 registers (64-bit mantissa), VS2022 /fp:precise rounds every named float to 24
# bits, so a result that is a difference of nearly equal terms (cancellation: QuatToMatrix's zw + xy, Reflect's
# v - t, ...) differs by about one float ulp of the largest term, not of the result.  The inputs are below 8 in
# magnitude (products below 64: ulp 7.6e-6), hence the absolute bound; the relative one covers results above 1.
VS_RTOL = 1e-5
VS_ATOL = 1e-5
# known x87 precision differences of OUR code, under review in another package: name -> (relative bound,
# reason); compared with the wider bound, counted separately ("known") and printed, never silently passed.
# (2026-11-20: sBiCubicEvaluator::EvalY differed in the last bits in an earlier build of the day, about 1e-5
# relative in 3 of 5 cases; a fresh build of the later sources compares exact in 40 of 40, so it is empty.)
KNOWN = {
    # VC7.1 only: cleanup C7 step 5 (2130f0d6) removed EvalY's volatile s / t; VC7.1 keeps them in x87 registers
    # (the VC7.1 build may drift from 1.4b: CLEANUP_WORKPLAN section 5); VS2022 compares exact.
    'sBiCubicEvaluator::EvalY': (2e-5, 'cleanup C7 step 5: x87 s / t no longer rounded to float (VC7.1)'),
}


def log(*a):
    print(*a)
    sys.stdout.flush()


def env_for_cl():
    return dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
                LIB=os.pathsep.join(SYSTEM_LIBS + [toolpaths.VC7LIB]),
                PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))


def use_vs2022(on=True, arch='x86'):
    """arch x64 (stage 3c X3): the test programs and Kernel.dll built for x64 (vs2022.set_arch)."""
    global VS2022
    VS2022 = on or arch == 'x64'
    vs2022.set_arch(arch)


def build_dll_vs2022(out):
    """Kernel.dll built by build_vs.cmd into OUT\\vs2022 (--vs2022 without --dll)."""
    bdir = os.path.join(out, 'vs2022')
    log('build_vs.cmd -Project Kernel -Out %s' % bdir)
    bdir = vs2022.build_images(['Kernel'], bdir)     # (the guarded heap: bdir + '_guard')
    return os.path.join(bdir, 'Kernel.dll')


def kernel_lib(dll):
    """Kernel.lib of our DLL: next to it (build_kernel.py), or in obj\\Kernel\\ (build_vs.cmd)."""
    return vs2022.import_lib(dll) if VS2022 else os.path.join(os.path.dirname(dll), 'Kernel.lib')


def compile_exe(src, exe, objdir, extra_libs, extra_flags=()):
    if VS2022:
        cmd = [vs2022.cl()] + FLAGS + list(extra_flags) + vs2022.compile_flags() + [
            '/I', KERNEL_SRC, '/Fo' + objdir + '\\', '/Fe' + exe, src] + [o for o in [vs2022.ftol_obj(objdir)] if o] + [
            '/link', '/NOLOGO'] + extra_libs
        r = vs2022.run(cmd, objdir)
    else:
        cmd = [os.path.join(VC, 'bin', 'cl.exe')] + FLAGS + list(extra_flags) + [
            '/I', KERNEL_SRC, '/Fo' + objdir + '\\', '/Fe' + exe, src, '/link', '/NOLOGO'] + extra_libs
        r = subprocess.run(cmd, env=env_for_cl(), capture_output=True, text=True, cwd=objdir)
    if r.returncode:
        raise SystemExit('compile %s failed:\n%s%s' % (os.path.basename(src), r.stdout, r.stderr))
    warn = [l for l in r.stdout.splitlines() if ': warning ' in l]
    for w in warn:
        log('  ' + w)


# ------------------------------------------------------------------ export tables
def export_table(path):
    import check_dll
    pe = check_dll.PE(path)
    return {name: (o, va - pe.base, pe.is_code(va)) for name, (o, va) in pe.exports.items()}, pe.base


def check_exports(orig, ours, probe_out):
    """Failures of the export comparison and the probe's results.  An export the original lacks is accepted
    only when check_dll.ALLOWED_NEW_EXPORTS['kernel'] names it and its ordinal lies above the original's
    (the deliberate additions of the functional build: KERNEL_ASSESSMENT.md section 11)."""
    import check_dll
    allowed = check_dll.ALLOWED_NEW_EXPORTS.get('kernel', {})
    max_ord = max([v[0] for v in orig.values()] or [0])
    fails = []
    for n in sorted(set(orig) | set(ours)):
        if n not in ours:
            fails.append('missing export %s' % n)
        elif n not in orig:
            if n not in allowed or ours[n][0] <= max_ord or not ours[n][2]:
                fails.append('extra export %s' % n)
        elif orig[n][0] != ours[n][0]:
            fails.append('ordinal of %s: original %d, ours %d' % (n, orig[n][0], ours[n][0]))
        elif orig[n][2] != ours[n][2]:
            fails.append('kind of %s: original %s, ours %s' % (n, 'code' if orig[n][2] else 'data',
                                                                 'code' if ours[n][2] else 'data'))
    seen = set()
    freed = None
    for line in open(probe_out):
        p = line.split()
        if p[0] == 'base':
            continue
        if p[0] == 'free':
            freed = (int(p[1]), int(p[2]))
            continue
        o, n, rn, ro = int(p[0]), p[1], int(p[2]), int(p[3])
        seen.add(n)
        if rn < 0:
            fails.append('GetProcAddress by name failed: %s' % n)
        elif ro < 0:
            fails.append('GetProcAddress by ordinal %d failed: %s' % (o, n))
        elif rn != ro:
            fails.append('%s: by name rva %x, by ordinal %d rva %x' % (n, rn, o, ro))
        elif n in ours and rn != ours[n][1]:
            fails.append('%s: resolved rva %x, export table rva %x' % (n, rn, ours[n][1]))
    for n in set(orig) - seen:
        fails.append('not probed: %s' % n)
    if freed != (1, 0):
        fails.append('FreeLibrary/unload: %r' % (freed,))
    return fails, len(seen)


# ------------------------------------------------------------------ differential cases
def find_symbol(prefix, names):
    hits = [n for n in names if n.startswith(prefix)]
    if len(hits) != 1:
        raise SystemExit('symbol for %s: %r' % (prefix, hits))
    return hits[0]


def f32(v):
    """The float32 bits of a Python float (round to nearest)."""
    return struct.unpack('<I', struct.pack('<f', v))[0]


def gen_float(rng, spec):
    """r:LO:HI (uniform) or l:LO:HI (log-uniform) as a Python float, not yet rounded to float32."""
    kind, lo, hi = spec[0], float(spec[2:].split(':')[0]), float(spec[2:].split(':')[1])
    if kind == 'r':
        return rng.uniform(lo, hi)
    if kind == 'l':
        import math
        return math.exp(rng.uniform(math.log(lo), math.log(hi)))
    raise ValueError(spec)


def gen_scalar(rng, spec):
    import emucheck
    if spec == 'f':
        return emucheck.pval(rng)
    if spec[:2] in ('r:', 'l:'):
        return f32(gen_float(rng, spec))
    if spec == 'B':
        return rng.randint(0, 1)
    if spec == 'x':
        return rng.getrandbits(32)
    if spec == 'h':
        return rng.getrandbits(16)
    if spec.startswith('i:'):
        lo, hi = (int(v, 0) for v in spec[2:].split(':'))
        return rng.randint(lo, hi)
    raise ValueError(spec)


# ------------------------------------------------------------------ buffer kinds
# kind -> (size in bytes, generator or None).  The pointer is buffer + OFS; the bytes are the emulator's generated
# page content (random floats), and a generator's fields are laid over them (emucheck.OVERLAYS, so that the emulated
# functions read the same bytes the native run gets).  A generator gets (rng, fixed, ctx) and returns {offset from the
# pointer: bytes}; ctx is shared by the buffers of one case (the camera's near / far planes and viewport for the point
# generators).  The sCamera layout is Kernel.h's (sCamera, ENG_ASSERT_SIZE 0x1DC; SetParameters writes up to +0x1D0).
CAMBUF = OFS + 0x200


def _fx(fixed, key, value):
    return fixed[key] if key in fixed else value


def gen_camera(rng, fixed, ctx):
    """A camera in a realistic projection state (as SetParameters leaves it, computed here in double): near plane
    0.01-2, far plane 1-20000 (above 1.5 x near), a screen of a common size, a viewport of fractions of it, x scale
    0.1-3, centre offset 0 or +-0.5."""
    zn = _fx(fixed, 'zn', gen_float(rng, 'l:0.01:2'))
    zf = _fx(fixed, 'zf', gen_float(rng, 'l:1:20000'))
    if 'zf' not in fixed and zf < 1.5 * zn:
        zf = zn * (1.5 + 10 * rng.random())
    zn, zf = struct.unpack('<ff', struct.pack('<ff', zn, zf))
    w, h = rng.choice(((800, 600), (1024, 768), (1280, 1024), (1600, 1200), (1920, 1080), (2560, 1440)))
    l, t = rng.choice((0.0, rng.uniform(0, 0.45))), rng.choice((0.0, rng.uniform(0, 0.45)))
    r, b = rng.choice((1.0, rng.uniform(0.55, 1))), rng.choice((1.0, rng.uniform(0.55, 1)))
    vl, vt, vr, vb = int(l * w), int(t * h), int(r * w), int(b * h)
    sx = gen_float(rng, 'l:0.1:3')
    sy = gen_float(rng, 'l:0.1:3')
    asp = (b - t) * h * sx / ((r - l) * w * sy)
    cx = rng.choice((0.0, rng.uniform(-0.5, 0.5)))
    cy = rng.choice((0.0, rng.uniform(-0.5, 0.5)))
    q = zf / (zf - zn)
    ctx.update(zn=zn, zf=zf, vw=vr - vl, vh=vb - vt)
    fl = struct.pack('<4f', l, t, r, b) + struct.pack('<4i', vl, vt, vr, vb) + \
        struct.pack('<13f', zf, cx, cy, zn, sx, asp, sy, 1 / sx, 1 / asp, q, (1 - q) * zf, 1.0 / (vr - vl),
                    1.0 / (vb - vt))
    return {0xb4: fl}


def gen_point(rng, fixed, ctx):
    """A camera-space point: z mostly between the camera's planes (log-uniform), some in front of the near plane,
    beyond the far plane, exactly on either, or (without a camera) at z <= 0; x, y within +-1.5 z."""
    zn, zf = ctx.get('zn'), ctx.get('zf')
    u = rng.random()
    if zn is None:
        z = gen_float(rng, 'l:0.01:20000') if u < 0.85 else (0.0 if u < 0.9 else -gen_float(rng, 'l:0.01:100'))
    elif u < 0.6:
        z = gen_float(rng, 'l:%r:%r' % (zn, zf))
    elif u < 0.75:
        z = zn * rng.uniform(0.1, 1)
    elif u < 0.9:
        z = zf * rng.uniform(1, 3)
    else:
        z = zn if u < 0.95 else zf
    z = _fx(fixed, 'pz', z)
    if z == 'zn':
        z = zn
    elif z == 'zf':
        z = zf
    m = max(abs(z), 1e-3)
    return {0: struct.pack('<3f', rng.uniform(-1.5, 1.5) * m, rng.uniform(-1.5, 1.5) * m, z)}


def gen_pixel(rng, fixed, ctx):
    """A viewport point (pixels of the camera's viewport, some outside it) and a depth between the planes."""
    vw, vh = ctx.get('vw', 1024), ctx.get('vh', 768)
    z = gen_float(rng, 'l:%r:%r' % (ctx.get('zn', 0.01), ctx.get('zf', 20000)))
    return {0: struct.pack('<3f', rng.uniform(-0.1, 1.1) * vw, rng.uniform(-0.1, 1.1) * vh, z)}


BUFFERS = {'b': (BUF, None), 'b?': (BUF, None), 'c': (CAMBUF, None), 'cam': (CAMBUF, gen_camera),
           'pt': (BUF, gen_point), 'px': (BUF, gen_pixel)}


REPLAY_CASE = 100000         # the case number (generated background memory) of recorded input k: REPLAY_CASE + k


def make_case(spec, seed, case, rec=None):
    """(regs, stack args, tokens for the case file, windows {address: (index, bytes)}).  rec: a recorded input
    (arglog.Record) laid over the generated one: its values at their argument slots, its pointed-to and object bytes
    over the buffers (after a buffer generator's), a null pointer where it recorded one."""
    import emucheck
    this_spec, arg_specs = spec[1], spec[2]
    fixed = spec[3][case] if len(spec) > 3 and case < len(spec[3]) and rec is None else {}
    regs, _ = emucheck.make_inputs(seed, case, '', '')
    rng = random.Random(seed * 104729 + case)
    grng = random.Random(seed * 15485863 + case)        # the buffer generators' (the K7 cases' inputs unchanged)
    windows = {}
    ctx = {}
    emucheck.OVERLAYS.clear()

    def buffer(index, kind):
        size, gen = BUFFERS[kind]
        page = 0x20000000 + (index + 2) * 0x10000      # one page per argument: no aliasing
        addr = page + 0x100
        if gen:
            for o, b in gen(grng, fixed, ctx).items():
                emucheck.OVERLAYS[addr + o] = b
        for it in (rec.items if rec is not None else ()):
            if it.kind in 'PT' and it.data and it.slot == (0xff if index < 0 else index):
                emucheck.OVERLAYS[addr + it.off] = it.data
        content = emucheck.page_content(seed, case, page, 'floats')
        data = content[0x100 - OFS:0x100 - OFS + size]
        windows[addr] = (index, data)
        return addr, 'b' + data.hex()

    this_tok = '-'
    if this_spec:
        regs['ecx'], this_tok = buffer(-1, this_spec)
    args, toks = [], []
    for i, s in enumerate(arg_specs):
        if s in BUFFERS:
            if (rec is None and s == 'b?' and rng.random() < 0.3) or \
                    (rec is not None and any(it.kind == 'Z' and it.slot == i for it in rec.items)):
                args.append(0)
                toks.append('n')
            else:
                a, t = buffer(i, s)
                args.append(a)
                toks.append(t)
        else:
            v = gen_scalar(rng, s) & 0xffffffff
            if i in fixed:
                v = f32(fixed[i])
            rv = rec.value(i) if rec is not None else None
            if rv is not None:
                v = struct.unpack('<I', rv[:4])[0]
            args.append(v)
            toks.append('v%08x' % v)
    while len(args) < emucheck.NARGS:
        args.append(emucheck.pval(rng))
    return regs, args, this_tok, toks, windows


def expected_from(res, windows, kind):
    """(return dword, {window address: bytes}, [problems]) of one emulated run."""
    probs = []
    if res['outcome'] != 'return':
        probs.append('outcome %s' % res['outcome'])
    out = {a: bytearray(d) for a, (i, d) in windows.items()}
    for addr, byte in res['writes'].items():
        for a, d in out.items():
            if a - OFS <= addr < a - OFS + len(d):
                d[addr - (a - OFS)] = byte
                break
        else:
            probs.append('write outside the argument buffers at %08x' % addr)
            break
    eax = res['regs']['eax']
    if kind == 'float':
        ret = struct.unpack('<I', struct.pack('<f', res['st0']))[0]
    elif kind == 'bool':
        ret = eax & 0xff
    elif kind == 'short':
        ret = eax & 0xffff
    elif kind == 'void':
        ret = None
    else:
        ret = eax
    return ret, {a: bytes(d) for a, d in out.items()}, probs


def foreign_calls(res):
    import emucheck
    bad = set()
    for c in res['calls']:
        names = set(c['callee'])
        if not names & set(emucheck.INTRINSICS):
            bad.add(sorted(names)[0])
    return bad


def cmp_dwords(a, b, known_tol=None):
    """('exact' | 'close' | 'known' | 'diff', worst relative difference) for two byte strings of equal
    length (dword-wise float tolerance)."""
    if a == b:
        return 'exact', 0.0
    worst, rel = 'exact', 0.0
    for o in range(0, len(a), 4):
        x, y = a[o:o + 4], b[o:o + 4]
        if x == y:
            continue
        fx, fy = struct.unpack('<f', x)[0], struct.unpack('<f', y)[0]
        if not (fx == fx and fy == fy):
            return 'diff', float('inf')
        r = abs(fx - fy) / max(abs(fx), abs(fy), 1e-30)
        rel = max(rel, r)
        if r <= FTOL:
            worst = 'close' if worst == 'exact' else worst
        elif known_tol is not None and r <= known_tol:
            worst = 'known'
        elif VS2022 and (r <= VS_RTOL or abs(fx - fy) <= VS_ATOL):
            worst = '3a' if worst in ('exact', 'close') else worst
        else:
            return 'diff', r
    return worst, rel


def build_cases(dll, orig_copy, cases, seed, specs=None, replay=True):
    """The emulated original's and our emulated function's results on the generated cases and (replay) the recorded
    inputs of re/tools/arglog.py: (case file lines, {case id: expected}, {function: info})."""
    import emucheck
    import arglog
    import check_dll  # noqa: F401
    sides = {}
    for label, path, kw in (('original', orig_copy, {'image': 'kernel'}),
                            ('new', dll, {'map_path': os.path.splitext(dll)[0] + '.map'})):
        s = emucheck.Side(label, path, **kw)
        buf = bytearray(s.hi - s.lo)
        hdr = s.pe.raw[:emucheck.PAGE]
        buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
        for name, va, vsize, ch, rawp, rawn in s.pe.sections:
            data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
            buf[va - s.lo:va - s.lo + len(data)] = data
        for slot, name in s.pe.iat.items():
            struct.pack_into('<I', buf, slot - s.lo, emucheck.imp_target(name))
        s.image_bytes = bytes(buf)
        sides[label] = s
    sides['original'].sig_names = emucheck.signature_names(sides['new'])
    opts = {'fill': 'floats', 'max_insns': 200000, 'pops': {}, 'fpcw': 0x027f}
    lines, expect, info = [], {}, {}
    names_orig = list(sides['original'].by_name)
    for fname, spec in (specs or SPECS).items():
        sym = find_symbol(spec[0], names_orig)
        kind = emucheck.name_info(sym)[0]
        ova, nva = sides['original'].by_name[sym], sides['new'].by_name.get(sym)
        oend, nend = sides['original'].extent(ova), sides['new'].extent(nva)
        info[fname] = {'symbol': sym, 'original': '%08x' % ova, 'kind': kind, 'skipped': None, 'cases': 0,
                       'replay': 0, 'replay_recs': {}}
        calls = set()
        emucheck.FOLLOW_RANGES.clear()
        for prefix in FOLLOW.get(fname, ()):
            for label, side in sides.items():
                va = side.by_name.get(find_symbol(prefix, names_orig))
                if va is not None:          # (our build may have inlined it)
                    emucheck.FOLLOW_RANGES.setdefault(label, []).append((va, side.extent(va)))
        # the generated cases, then the recorded inputs of this function (T2 replay; none without a recording)
        recs = arglog.records('Kernel!' + fname) if replay else []
        for case, cid, rec in [(c, '%s#%d' % (fname, c), None) for c in range(cases)] + \
                [(REPLAY_CASE + k, '%s#r%d' % (fname, k), r) for k, r in enumerate(recs)]:
            regs, args, this_tok, toks, windows = make_case(spec, seed, case, rec)
            ro = emucheck.emulate(sides['original'], ova, oend, dict(regs), args, seed, case, opts)
            rn = emucheck.emulate(sides['new'], nva, nend, dict(regs), args, seed, case, opts)
            calls |= foreign_calls(ro)
            eo = expected_from(ro, windows, kind)
            en = expected_from(rn, windows, kind)
            order = sorted(windows, key=lambda a: windows[a][0])     # this (-1) first, then the arguments
            expect[cid] = (fname, eo, en, order)
            lines.append('%s %s %s %d %s' % (cid, fname, this_tok, len(toks), ' '.join(toks)))
            info[fname]['cases'] += 1
            if rec is not None:
                info[fname]['replay'] += 1
                info[fname]['replay_recs'][cid] = rec
        if calls:
            info[fname]['skipped'] = 'the original calls %s (emulated as a stub)' % ', '.join(sorted(calls))
    emucheck.OVERLAYS.clear()
    emucheck.FOLLOW_RANGES.clear()
    return lines, expect, info


def compare_cases(results_path, expect, info):
    per = {f: {'exact': 0, 'close': 0, 'known': 0, '3a': 0, 'diff': 0, 'new_emu_exact': 0, 'max_rel': 0.0,
               'examples': [], 'replay_diff': 0, 'replay_max_rel': 0.0} for f in info}
    got = {}
    for line in open(results_path):
        p = line.split()
        got[p[0]] = p
    for cid, (fname, eo, en, order) in expect.items():
        st = per[fname]
        p = got.get(cid)
        if p is None:
            st['diff'] += 1
            st['examples'].append('%s: no result' % cid)
            continue
        ret = int(p[1], 16)
        bufs = [bytes.fromhex(x) for x in p[2:] if x != '-']
        oret, obufs, oprobs = eo
        nret, nbufs, nprobs = en
        kind = info[fname]['kind']
        mask = {'bool': 0xff, 'short': 0xffff}.get(kind, 0xffffffff)
        native = struct.pack('<I', ret & mask) + b''.join(bufs)
        want_o = (struct.pack('<I', oret) if oret is not None else struct.pack('<I', ret & mask)) + \
            b''.join(obufs[a] for a in order)
        want_n = (struct.pack('<I', nret) if nret is not None else struct.pack('<I', ret & mask)) + \
            b''.join(nbufs[a] for a in order)
        if oprobs:
            verdict, rel = 'diff', float('inf')
        else:
            verdict, rel = cmp_dwords(native, want_o, KNOWN.get(fname, (None,))[0])
        st[verdict] += 1
        st['max_rel'] = max(st['max_rel'], rel)
        rec = info[fname].get('replay_recs', {}).get(cid)
        if rec is not None:
            st['replay_diff'] += verdict == 'diff'
            st['replay_max_rel'] = max(st['replay_max_rel'], rel)
        st['new_emu_exact'] += native == want_n
        if verdict == 'diff' and len(st['examples']) < 3:
            where = []
            for o in range(0, len(native), 4):
                if native[o:o + 4] != want_o[o:o + 4]:
                    where.append('%s+%d: ours %s original %s' % ('ret' if o == 0 else 'buf', o,
                                                                 native[o:o + 4].hex(), want_o[o:o + 4].hex()))
                    if len(where) >= 3:
                        break
            st['examples'].append('%s: %s%s%s' % (cid, '; '.join(oprobs) + ' ' if oprobs else '', ' | '.join(where),
                                                  ' [recorded: %s]' % __import__('arglog').describe(rec)
                                                  if rec is not None else ''))
    return per


def print_differential(per, info, specs):
    """The table of compare_cases' verdicts; returns the number of differing cases."""
    dfail = 0
    log('differential: our function run natively vs the original emulated (ownemu = native equals our '
        'emulated function)')
    if VS2022:
        log('  (3a = beyond "close" but within the stage-3a bound: relative %g or absolute %g, VS_RTOL / VS_ATOL)'
            % (VS_RTOL, VS_ATOL))
    log('  %-32s %6s %6s %6s %s%6s %6s %9s' % ('function', 'exact', 'close', 'known', '%6s ' % '3a' if VS2022 else '',
                                              'diff', 'ownemu', 'max rel'))
    for fname in specs:
        st, inf = per[fname], info[fname]
        if inf['skipped']:
            log('  %-32s not compared: %s' % (fname, inf['skipped']))
            continue
        note = ('  known: ' + KNOWN[fname][1]) if st['known'] else ''
        log('  %-32s %6d %6d %6d %s%6d %6d %9.2g%s' % (fname, st['exact'], st['close'], st['known'],
                                                      '%6d ' % st['3a'] if VS2022 else '', st['diff'],
                                                      st['new_emu_exact'], st['max_rel'], note))
        dfail += st['diff']
        for e in st['examples']:
            log('      ' + e)
    print_replay(per, info, specs)
    return dfail


def print_replay(per, info, specs):
    """The replay line (TEST_PLAN T2): how many recorded inputs ran and how many differ (counted in the table above)."""
    import arglog
    n = sum(info[f].get('replay', 0) for f in specs)
    if not n:
        log('replay: SKIP (no recorded inputs of these functions in %s)' % arglog.source())
        return
    fns = [f for f in specs if info[f].get('replay')]
    bad = sum(per[f]['replay_diff'] for f in fns if not info[f]['skipped'])
    log('replay: %d recorded inputs of %d function(s) (%s): %d differ' % (n, len(fns), ', '.join(
        os.path.basename(p) for p in arglog.files()) or arglog.source(), bad))
    for f in fns:
        if info[f]['skipped']:
            log('  %-32s %4d recorded, not compared (%s)' % (f, info[f]['replay'], info[f]['skipped']))
            continue
        log('  %-32s %4d recorded, %d differ, max rel %.2g' % (f, info[f]['replay'], per[f]['replay_diff'],
                                                              per[f]['replay_max_rel']))


# ------------------------------------------------------------------ main
def copy_msvcr71(folder):
    """msvcr71.dll next to a VC7.1 Kernel.dll (its C runtime; .NET SDK 1.1 below the tools folder).  A VS2022 build
    links the UCRT and needs none: on a machine without the VC7.1 tools nothing is copied."""
    if os.path.exists(MSVCR71):
        shutil.copyfile(MSVCR71, os.path.join(folder, 'msvcr71.dll'))
    elif not VS2022:
        raise SystemExit('msvcr71.dll missing (%s): the VC7.1 tools (sh3paths.ini tools / SH3_TOOLS)' % MSVCR71)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS (Kernel.map, Kernel.lib next to it); default: build one')
    ap.add_argument('--cases', type=int, default=40)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--no-oracle', action='store_true')
    ap.add_argument('--json')
    ap.add_argument('--vs2022', action='store_true', help='Kernel.dll and the test programs built with VS2022 (3a)')
    ap.add_argument('--arglog', help='replay this ArgLog.bin or folder (default: src/tests/replay/recordings; none: no '
                                     'replay)')
    a = ap.parse_args(argv)
    import build_kernel
    toolpaths.skip_unless('K7 (a differential of the original Kernel.dll)', build_kernel.RECIPES['kernel']['original'])
    use_vs2022(a.vs2022)
    if a.arglog:
        os.environ['SH3_ARGLOG_REPLAY'] = os.path.abspath(a.arglog) if a.arglog.lower() != 'none' else 'none'
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    summary = {'ok': False}

    # 1. our DLL
    if a.dll:
        dll = os.path.abspath(a.dll)
    elif VS2022:
        dll = build_dll_vs2022(out)
    else:
        bdir = os.path.join(out, 'dll')
        env = dict(os.environ)
        env.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
        log('build_kernel.py %s' % bdir)
        r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_kernel.py'), bdir, '--jobs', '2'],
                           capture_output=True, text=True, env=env)
        tail = (r.stdout + r.stderr).strip().splitlines()[-3:]
        for l in tail:
            log('  ' + l)
        if r.returncode:
            raise SystemExit('build_kernel.py failed (rc %d)' % r.returncode)
        dll = os.path.join(bdir, 'Kernel.dll')
    ddir = os.path.dirname(dll)
    copy_msvcr71(ddir)

    # 2. export tables (the original only through a copy, read as data)
    import build_kernel
    odir = os.path.join(out, 'orig')
    os.makedirs(odir, exist_ok=True)
    orig_copy = os.path.join(odir, 'Kernel.dll')
    shutil.copyfile(build_kernel.RECIPES['kernel']['original'], orig_copy)
    orig_exp, _ = export_table(orig_copy)
    our_exp, our_base = export_table(dll)
    lst = os.path.join(out, 'exports.txt')
    with open(lst, 'w', newline='\n') as f:
        for n, (o, rva, code) in sorted(orig_exp.items(), key=lambda kv: kv[1][0]):
            f.write('%d %s\n' % (o, n))

    # 3. probe (LoadLibrary, names and ordinals)
    odir_obj = os.path.join(out, 'obj')
    os.makedirs(odir_obj, exist_ok=True)
    probe = os.path.join(ddir, 'kernel_probe.exe')
    calls = os.path.join(ddir, 'test_kernel_calls.exe')
    compile_exe(os.path.join(HERE, 'kernel_probe.cpp'), probe, odir_obj, [])
    compile_exe(os.path.join(HERE, 'test_kernel_calls.cpp'), calls, odir_obj,
                [kernel_lib(dll), 'user32.lib'])
    pout = os.path.join(out, 'probe.txt')
    r = subprocess.run([probe, dll, lst, pout], capture_output=True, text=True, cwd=ddir)
    log(r.stdout.strip() or r.stderr.strip())
    if not os.path.exists(pout):
        raise SystemExit('kernel_probe failed (rc %d): %s' % (r.returncode, r.stderr))
    efails, nprobed = check_exports(orig_exp, our_exp, pout)
    log('exports: original %d, ours %d, probed %d, %d failure(s)' % (len(orig_exp), len(our_exp), nprobed,
                                                                      len(efails)))
    for f in efails[:20]:
        log('  ' + f)
    summary.update(exports=[len(orig_exp), len(our_exp)], probed=nprobed, export_failures=efails,
                   probe_rc=r.returncode)

    # 5. differential cases (generated before the native run)
    cases_path = os.path.join(out, 'cases.txt')
    res_path = os.path.join(out, 'results.txt')
    expect, info = {}, {}
    if not a.no_oracle:
        log('emulating %d functions x %d cases (original copy and ours)...' % (len(SPECS), a.cases))
        lines, expect, info = build_cases(dll, orig_copy, a.cases, a.seed)
        with open(cases_path, 'w', newline='\n') as f:
            f.write('\n'.join(lines) + '\n')

    # 4. native calls
    cmd = [calls] + ([cases_path, res_path] if expect else [])
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=ddir)
    log(r.stdout.strip())
    hand = [l for l in r.stdout.splitlines() if l.startswith('hand tests:')]
    hand_fail = [l for l in r.stdout.splitlines() if l.startswith('FAIL ')]
    summary.update(calls_rc=r.returncode, hand=hand[0] if hand else None, hand_failures=hand_fail)
    if r.returncode < 0 or r.returncode > 0xffff or not hand:
        log('test_kernel_calls.exe crashed or did not finish: rc %d %s' % (r.returncode, r.stderr))

    dfail = 0
    if expect:
        per = compare_cases(res_path, expect, info)
        dfail = print_differential(per, info, SPECS)
        summary['differential'] = {f: dict(per[f], **{k: v for k, v in info[f].items() if k != 'replay_recs'})
                                   for f in SPECS}
        summary['differential_not_run'] = NOT_DIFFERENTIAL
    summary['differential_failures'] = dfail
    summary['ok'] = not efails and r.returncode == 0 and not hand_fail and bool(hand) and dfail == 0
    log('RESULT: %s' % ('PASS' if summary['ok'] else 'FAIL'))
    if a.json:
        with open(a.json, 'w', newline='\n') as f:
            json.dump(summary, f, indent=1, sort_keys=True)
            f.write('\n')
    return 0 if summary['ok'] else 1


if __name__ == '__main__':
    sys.exit(main())
