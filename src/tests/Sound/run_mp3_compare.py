r"""run_mp3_compare.py: Sound.act's MP3 decoder, OUR CMp3File (dr_mp3 0.7.4 since 2026-12-17, the user's decision)
against 1.4b's (its mpglib port, emulated from the original Sound.act).

Usage: python run_mp3_compare.py [--vs2022] [--no-cache]

  * the file: Gramophone1.mp3 of the Steam installation (the only MP3 the game ships; else GWX's copy; SKIP when
    neither exists).  It is read in place, never copied; the test variants below are written under
    <repo>\build\sound_mp3 (git-ignored) and deleted again.
  * 1.4b: the original Sound.act (dll_recipes' Steam copy, read as data) in unicorn: CMp3File's constructor
    (0x10006750, 2 buffers as CSSource creates it), Open (0x10006810), SetBuffer (0x10005c40) with the bytes of one
    second and Read (0x10005e90) of that many bytes until a short read, as CSSource streams a file.  Its imports are
    Python stand-ins (fopen / fread / fseek / ftell / fclose on the file's bytes, EngAlloc / malloc on a bump heap,
    memmove / memcpy / memset) or emucheck's x87 helpers (_ftol, _CIpow, floor, ceil, ...); the FPU control word is
    Windows' 0x027F.  The result is cached under build\sound_mp3 by the SHA-256 of Sound.act and the MP3.
  * ours: test_mp3.cpp linked with SoundFile.cpp, Mp3Stream.cpp and DrMp3.cpp of this checkout, built by VC7.1 (as
    font/run_tests.py) or, with --vs2022, by VS2022 (vs2022.build_stub_test); the same calls.
  * compared: channels, rate, sample count (a difference is explained by the frame alignment found: the offset of
    ours against 1.4b's that matches best, searched over +-4 frames), and on the aligned samples the maximum and the
    RMS difference in LSB.  Limits: equal channels and rate; |offset| and the count difference at most 2 frames each;
    max <= MAX_LSB, RMS <= RMS_LSB.
  * teeth: ours with the channels swapped, and ours with one frame dropped in the middle, must FAIL the comparison.
  * robustness (ours): truncated copies (0, 1, 4, 417, 4096 bytes, 37 %, all but the last 100 bytes) and corrupted
    ones (1 % of the bytes flipped, a zeroed 64 KB block, random bytes after the first 1 KB, random bytes only, all
    zero from the first frame header on) decode or
    refuse without a crash, within TIMEOUT seconds each, and return no more than 2 x the original's PCM.
Exit status 0 = PASS (or SKIP).
"""
import hashlib
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
import buildlib as S  # noqa: E402
import toolpaths  # noqa: E402

_SRC = HERE.rsplit(os.sep + 'tests' + os.sep, 1)[0]
REPO = os.path.dirname(_SRC)
PROJ = os.path.join(_SRC, r'silenthunter_root\silenthunter3\src\Sound')
TUS = ['SoundFile.cpp', 'Mp3Stream.cpp', 'DrMp3.cpp']
WORK = os.path.join(REPO, 'build', 'sound_mp3')
MP3_PATHS = [r'E:\SteamLibrary\steamapps\common\Silent Hunter 3\data\Sound\Gramophone\Gramophone1.mp3',
             r'E:\SH3\GWX\data\Sound\Gramophone\Gramophone1.mp3']
FRAME = 1152          # samples a channel in an MPEG-1 layer 3 frame
# measured 2026-12-17 on Gramophone1.mp3, VC7.1 and VS2022 alike: max 3 LSB, RMS 0.837 LSB, same sample count and
# offset 0.  Most of it is the rounding: dr_mp3 rounds to 16 bits, 1.4b truncated (int)(f * 32767.0f).
MAX_LSB = 8
RMS_LSB = 1.0
TIMEOUT = 60

# ------------------------------------------------------------------------------------------------ ours
REAL = {'__imp_?EngAlloc@@YAPAXIPBDH@Z': '_stub_pEngAlloc', '__imp_?EngFree@@YAXPAX@Z': '_stub_pEngFree'}
STUB_C = r'''
#include <stdio.h>
#include <stdlib.h>
static void *EngAllocStub(unsigned size, const char *f, int l) { (void)f; (void)l; return calloc(1, size ? size : 1); }
static void EngFreeStub(void *p) { free(p); }
static void Unexpected(void) { printf("unexpected engine call\n"); fflush(stdout); exit(3); }
void *stub_pEngAlloc = (void *)EngAllocStub;
void *stub_pEngFree = (void *)EngFreeStub;
void *stub_pUnexpected = (void *)Unexpected;
void stub_Unexpected(void) { Unexpected(); }
int g_link_dummy;
'''


def _run(cmd, env=None, cwd=None):
    r = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, errors='replace')
    if r.returncode:
        raise SystemExit('failed: %s\n%s' % (' '.join(cmd[:2]), (r.stdout + r.stderr)[-4000:]))
    return r


def _includes(vs=False):
    cfg = S.find_build_json(os.path.join(PROJ, 'SoundFile.cpp'))[1]
    incs = cfg.get('includes', [])
    if vs:
        import vs2022
        incs = [i for i in incs if vs2022.vs_include(i)]
    return [PROJ] + [toolpaths.tool_path(i) for i in incs]


def build_vc71(out):
    """test_mp3.exe by VC7.1 (font/run_tests.py's way: the TUs by buildlib.compile_tu, every other engine import a
    stand-in that aborts)."""
    from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC
    from coff import CoffObject
    os.makedirs(out, exist_ok=True)
    objs, undefined = [], set()
    for tu in TUS:
        proj_dir, cfg = S.find_build_json(os.path.join(PROJ, tu))
        obj = os.path.join(out, os.path.splitext(tu)[0] + '.obj')
        S.compile_tu(os.path.join(PROJ, tu), proj_dir, cfg, obj)
        objs.append(obj)
        undefined |= {s.name for s in CoffObject.load(obj).symbols if s.secnum == 0 and s.sclass == 2}
    defined = set()
    for obj in objs:
        defined |= {s.name for s in CoffObject.load(obj).symbols if s.secnum != 0 and s.sclass == 2}
    lines = [STUB_C]
    for name in sorted(undefined - defined):
        if name.startswith('__imp__') and name[7:8] != '?' or name in ('__fltused',) or name.startswith('__real@'):
            continue                                       # CRT (msvcrt.lib) and the compiler's constants
        if name in REAL:
            target = REAL[name]
        elif name.startswith('__imp_'):
            target = '_stub_pUnexpected'
        elif 'Link@@3HA' in name:
            target = '_g_link_dummy'
        elif name.startswith('?') or name.startswith('_ov_') or name.startswith('_Wave'):
            target = '_stub_Unexpected'
        else:
            continue                                       # CRT (memcpy, _ftol, ...)
        lines.append('#pragma comment(linker, "/alternatename:%s=%s")' % (name, target))
    stub_c = os.path.join(out, 'stubs.c')
    with open(stub_c, 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    msvcrt = toolpaths.VC7LIB                # msvcrt.lib (msvcr71.dll), as font/run_tests.py
    env = dict(os.environ, INCLUDE=os.pathsep.join(_includes() + SYSTEM_INCLUDES),
               LIB=os.pathsep.join([msvcrt] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl = os.path.join(VC, 'bin', 'cl.exe')
    flags = ['/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG']
    _run([cl] + flags + ['/Fo' + os.path.join(out, 'test_mp3.obj'), os.path.join(HERE, 'test_mp3.cpp')], env=env)
    _run([cl] + flags + ['/Fo' + os.path.join(out, 'stubs.obj'), stub_c], env=env)
    exe = os.path.join(out, 'test_mp3.exe')
    _run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/subsystem:console', '/out:' + exe,
          os.path.join(out, 'test_mp3.obj'), os.path.join(out, 'stubs.obj')] + objs + ['msvcrt.lib', 'kernel32.lib'],
         env=env)
    return exe


def build_vs2022(out, jobs):
    """test_mp3.exe by VS2022 (vs2022.build_stub_test; it runs the program once, here on `jobs`)."""
    import vs2022
    os.environ['SH3_MP3_JOBS'] = jobs
    rc = vs2022.build_stub_test(PROJ, TUS, os.path.join(HERE, 'test_mp3.cpp'), STUB_C, REAL, out, _includes(True))
    exe = os.path.join(out, 'test_mp3.exe')
    if not os.path.isfile(exe):
        raise SystemExit('VS2022 build of test_mp3.exe failed (exit %s)' % rc)
    return exe


def run_ours(exe, pairs, timeout=TIMEOUT):
    """{input: (status, channels, rate, bytes)}, or the failure text of a crash / hang (per job: one process)."""
    from cc import VC
    env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))  # msvcr71.dll
    res = {}
    for src, dst in pairs:
        jobs = dst + '.jobs'
        with open(jobs, 'w') as f:
            f.write('%s\t%s\n' % (src, dst))
        t = time.time()
        try:
            r = subprocess.run([exe, jobs], capture_output=True, text=True, timeout=timeout, errors='replace', env=env)
        except subprocess.TimeoutExpired:
            res[src] = 'hang (no exit in %d s)' % timeout
            continue
        lines = [ln.split('\t') for ln in r.stdout.splitlines() if ln.startswith('RESULT\t')]
        if r.returncode or len(lines) != 1:
            res[src] = 'exit 0x%08x: %s' % (r.returncode & 0xffffffff, (r.stdout + r.stderr)[-500:])
            continue
        _, _, st, ch, rate, n, _reads = lines[0]
        res[src] = (st, int(ch), int(rate), int(n), time.time() - t)
    return res


# ------------------------------------------------------------------------------------------------ 1.4b
CTOR, OPEN, SETBUFFER, READ = 0x10006750, 0x10006810, 0x10005c40, 0x10005e90
OBJ_SIZE = 0x14000          # 1.4b's CMp3File ends below +0x13810 (Open writes +0x13808)
HEAP, HEAP_SIZE = 0x20000000, 0x04000000
STACK, STACK_SIZE = 0x00100000, 0x00100000
STUBS = 0x00e00000
MAGIC = 0x00f00000          # the return address of the calls from here
FILE_HANDLE = 0x00e80000


class Emu14b:
    def __init__(self, image, data):
        import pefile
        import unicorn as U
        import unicorn.x86_const as X
        import emucheck
        self.U, self.X = U, X
        pe = pefile.PE(image)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        mem = pe.get_memory_mapped_image()
        size = (len(mem) + 0xfff) & ~0xfff
        uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(self.base, max(size, pe.OPTIONAL_HEADER.SizeOfImage + 0xfff & ~0xfff))
        uc.mem_write(self.base, mem)
        uc.mem_map(HEAP, HEAP_SIZE)
        uc.mem_map(STACK, STACK_SIZE)
        uc.mem_map(STUBS, 0x00100000)
        uc.mem_map(MAGIC, 0x1000)
        uc.mem_write(MAGIC, b'\xf4')
        self.imports = {}
        i = 0
        for e in pe.DIRECTORY_ENTRY_IMPORT:
            dll = e.dll.decode().lower()
            for imp in e.imports:
                name = imp.name.decode() if imp.name else '#%d' % imp.ordinal
                at = STUBS + 0x40 * i
                i += 1
                uc.mem_write(imp.address, struct.pack('<I', at))
                code = emucheck.INTRINSICS.get('imp:%s!%s' % (dll, name))
                uc.mem_write(at, code if code else b'\xc3')
                self.imports[at] = (dll, name, code is not None)
        self.uc = uc
        self.heap = HEAP + 0x1000
        self.sizes = {}
        self.data = data
        self.pos = 0
        self.error = None
        uc.hook_add(U.UC_HOOK_CODE, self._stub, begin=STUBS, end=STUBS + 0x00100000 - 1)
        uc.reg_write(X.UC_X86_REG_FPCW, 0x027f)
        self.insns = 0

    # -- memory helpers
    def rd(self, va, n):
        return bytes(self.uc.mem_read(va, n))

    def arg(self, k):
        esp = self.uc.reg_read(self.X.UC_X86_REG_ESP)
        return struct.unpack('<I', self.rd(esp + 4 + 4 * k, 4))[0]

    def alloc(self, n):
        n = max(n, 1)
        p = self.heap
        self.heap = (self.heap + n + 0x1f) & ~0xf
        if self.heap >= HEAP + HEAP_SIZE:
            raise MemoryError('emulated heap exhausted')
        self.uc.mem_write(p, b'\0' * n)
        self.sizes[p] = n
        return p

    def _stub(self, uc, addr, size, user):
        imp = self.imports.get(addr)
        if imp is None or imp[2]:
            return
        dll, name, _ = imp
        X = self.X
        ret = 0
        try:
            if name == '?EngAlloc@@YAPAXIPBDH@Z' or name == 'malloc':
                ret = self.alloc(self.arg(0))
            elif name == 'calloc':
                ret = self.alloc(self.arg(0) * self.arg(1))
            elif name == 'realloc':
                old, n = self.arg(0), self.arg(1)
                ret = self.alloc(n)
                if old:
                    uc.mem_write(ret, self.rd(old, min(n, self.sizes.get(old, 0))))
            elif name in ('?EngFree@@YAXPAX@Z', 'free'):
                ret = 0
            elif name == 'fopen':
                ret = FILE_HANDLE
                self.pos = 0
            elif name == 'fclose':
                ret = 0
            elif name == 'fread':
                buf, sz, cnt, fp = self.arg(0), self.arg(1), self.arg(2), self.arg(3)
                want = sz * cnt
                chunk = self.data[self.pos:self.pos + want]
                uc.mem_write(buf, chunk)
                self.pos += len(chunk)
                ret = len(chunk) // sz if sz else 0
            elif name == 'fseek':
                off = struct.unpack('<i', struct.pack('<I', self.arg(1)))[0]
                whence = self.arg(2)
                self.pos = max(0, [0, self.pos, len(self.data)][whence] + off)
                ret = 0
            elif name == 'ftell':
                ret = self.pos
            elif name in ('memmove', 'memcpy'):
                d, s, n = self.arg(0), self.arg(1), self.arg(2)
                if n:
                    uc.mem_write(d, self.rd(s, n))
                ret = d
            elif name == 'memset':
                d, c, n = self.arg(0), self.arg(1) & 0xff, self.arg(2)
                uc.mem_write(d, bytes([c]) * n)
                ret = d
            else:
                raise RuntimeError('1.4b called %s!%s (no stand-in)' % (dll, name))
        except Exception as e:      # noqa: BLE001  reported by call()
            self.error = '%s: %s' % (name, e)
            uc.emu_stop()
            return
        uc.reg_write(X.UC_X86_REG_EAX, ret & 0xffffffff)

    def call(self, fn, this, args):
        X = self.X
        sp = STACK + STACK_SIZE - 0x100
        frame = struct.pack('<I', MAGIC) + b''.join(struct.pack('<I', a & 0xffffffff) for a in args)
        sp -= len(frame)
        self.uc.mem_write(sp, frame)
        self.uc.reg_write(X.UC_X86_REG_ESP, sp)
        self.uc.reg_write(X.UC_X86_REG_ECX, this)
        self.error = None
        try:
            self.uc.emu_start(fn, MAGIC, timeout=0, count=0)
        except self.U.UcError as e:
            eip = self.uc.reg_read(X.UC_X86_REG_EIP)
            raise RuntimeError('1.4b faulted at 0x%08x: %s' % (eip, e))
        if self.error:
            raise RuntimeError(self.error)
        if self.uc.reg_read(X.UC_X86_REG_EIP) != MAGIC:
            raise RuntimeError('1.4b stopped at 0x%08x' % self.uc.reg_read(X.UC_X86_REG_EIP))
        return self.uc.reg_read(X.UC_X86_REG_EAX)


def decode_14b(image, data):
    """(channels, rate, pcm bytes) of 1.4b's CMp3File on `data`, or (0, 0, b'') when Open fails."""
    e = Emu14b(image, data)
    this = e.alloc(OBJ_SIZE)
    name = e.alloc(16)
    e.uc.mem_write(name, b'x.mp3\0')
    e.call(CTOR, this, [2])
    if not (e.call(OPEN, this, [name]) & 0xff):
        return 0, 0, b''
    ch, rate, avg = struct.unpack('<HII', e.rd(this + 6, 10))
    e.call(SETBUFFER, this, [avg])
    buf = e.alloc(avg)
    out = []
    for _ in range(100000):
        got = e.call(READ, this, [buf, avg])
        if got > avg:
            raise RuntimeError('1.4b Read returned %d of %d' % (got, avg))
        out.append(e.rd(buf, got))
        if got < avg:
            break
    return ch, rate, b''.join(out)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def cached_14b(image, mp3, no_cache=False):
    key = '%s_%s' % (sha256(image)[:16], sha256(mp3)[:16])
    meta = os.path.join(WORK, 'orig_%s.json' % key)
    pcm = os.path.join(WORK, 'orig_%s.pcm' % key)
    if not no_cache and os.path.isfile(meta) and os.path.isfile(pcm):
        m = json.load(open(meta))
        return m['channels'], m['rate'], open(pcm, 'rb').read(), True
    t = time.time()
    ch, rate, data = decode_14b(image, open(mp3, 'rb').read())
    with open(pcm, 'wb') as f:
        f.write(data)
    with open(meta, 'w') as f:
        json.dump({'channels': ch, 'rate': rate, 'bytes': len(data), 'image': image, 'mp3': mp3,
                   'seconds': round(time.time() - t, 1)}, f)
    return ch, rate, data, False


# ------------------------------------------------------------------------------------------------ compare
def compare(a, b, ch):
    """{'offset', 'n', 'max', 'rms', 'count_diff'} of PCM b (ours) against a (1.4b): b's frame offset that matches
    best over +-4 frames (on 8 probe windows), then the differences on the overlap."""
    import numpy as np
    x = np.frombuffer(a, dtype='<i2').astype(np.int64).reshape(-1, ch)
    y = np.frombuffer(b, dtype='<i2').astype(np.int64).reshape(-1, ch)
    best = None
    span = 4 * FRAME
    win = 4096
    probes = [int(len(x) * k / 9) for k in range(1, 9)]
    for off in range(-span, span + 1):
        err = 0
        for p in probes:
            q = p + off
            if q < 0 or q + win > len(y) or p + win > len(x):
                err = None
                break
            err += int(np.abs(x[p:p + win] - y[q:q + win]).sum())
        if err is not None and (best is None or err < best[1]):
            best = (off, err)
    off = best[0] if best else 0
    if off >= 0:
        xs, ys = x, y[off:]
    else:
        xs, ys = x[-off:], y
    n = min(len(xs), len(ys))
    d = xs[:n] - ys[:n]
    return {'offset': off, 'n': n, 'max': int(np.abs(d).max()) if n else 0,
            'rms': float(np.sqrt((d.astype(np.float64) ** 2).mean())) if n else 0.0,
            'count_diff': len(y) - len(x), 'len14b': len(x), 'lenours': len(y)}


def verdict(r, ch_a, ch_b, rate_a, rate_b):
    bad = []
    if ch_a != ch_b:
        bad.append('channels %d / %d' % (ch_a, ch_b))
    if rate_a != rate_b:
        bad.append('rate %d / %d' % (rate_a, rate_b))
    if abs(r['offset']) > 2 * FRAME:
        bad.append('alignment offset %d samples (> 2 frames)' % r['offset'])
    if abs(r['count_diff']) > 2 * FRAME:
        bad.append('sample count differs by %d (> 2 frames)' % r['count_diff'])
    if r['max'] > MAX_LSB:
        bad.append('max difference %d LSB > %d' % (r['max'], MAX_LSB))
    if r['rms'] > RMS_LSB:
        bad.append('RMS difference %.3f LSB > %.1f' % (r['rms'], RMS_LSB))
    return bad


def variants(data, d):
    """The truncated / corrupted copies: [(label, path)]."""
    rng = random.Random(1217)
    out = []

    def put(label, b):
        p = os.path.join(d, 'v_%02d.mp3' % len(out))
        with open(p, 'wb') as f:
            f.write(b)
        out.append((label, p))
    for n in (0, 1, 4, 417, 4096):
        put('truncated to %d bytes' % n, data[:n])
    put('truncated to 37 %', data[:len(data) * 37 // 100])
    put('all but the last 100 bytes', data[:-100])
    b = bytearray(data)
    for i in rng.sample(range(len(b)), len(b) // 100):
        b[i] ^= 1 << rng.randrange(8)
    put('1 % of the bytes with one bit flipped', bytes(b))
    m = len(data) // 2
    put('a zeroed 64 KB block in the middle', data[:m] + b'\0' * 0x10000 + data[m + 0x10000:])
    put('random bytes after the first 1 KB', data[:1024] + bytes(rng.randrange(256) for _ in range(256 * 1024)))
    put('random bytes only', bytes(rng.randrange(256) for _ in range(128 * 1024)))
    hdr = data.find(b'\xff\xfb')
    put('zeroed from the first frame header on', data[:hdr] + bytes(len(data) - hdr) if hdr >= 0 else data)
    return out


def main():
    vs = '--vs2022' in sys.argv
    no_cache = '--no-cache' in sys.argv
    tc = 'VS2022' if vs else 'VC7.1'
    mp3 = next((p for p in MP3_PATHS if os.path.isfile(p)), None)
    if not mp3:
        print('SKIP: Gramophone1.mp3 not found (%s)' % ' / '.join(MP3_PATHS))
        return 0
    import dll_recipes
    image = dll_recipes.RECIPES['sound']['original']
    if not os.path.isfile(image):
        print('SKIP: the original Sound.act is not at %s' % image)
        return 0
    os.makedirs(WORK, exist_ok=True)
    out = os.path.join(WORK, 'vs2022' if vs else 'vc71')
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    fails = []

    print('MP3: %s (%d bytes, SHA-256 %s)' % (mp3, os.path.getsize(mp3), sha256(mp3)))
    print('1.4b: %s (SHA-256 %s)' % (image, sha256(image)))
    t = time.time()
    ch_a, rate_a, pcm_a, hit = cached_14b(image, mp3, no_cache)
    print('1.4b decode (emulated%s): %d channel(s), %d Hz, %d bytes = %d samples a channel (%.1f s)'
          % (', cached' if hit else '', ch_a, rate_a, len(pcm_a), len(pcm_a) // 2 // max(ch_a, 1), time.time() - t))
    if not ch_a or not pcm_a:
        print('FAIL: 1.4b decoded nothing')
        return 1

    main_pcm = os.path.join(out, 'ours.pcm')
    if vs:
        jobs = os.path.join(out, 'main.jobs')
        with open(jobs, 'w') as f:
            f.write('%s\t%s\n' % (mp3, main_pcm))
        exe = build_vs2022(out, jobs)
    else:
        exe = build_vc71(out)
    res = run_ours(exe, [(mp3, main_pcm)])[mp3]
    if isinstance(res, str):
        print('FAIL: ours on %s: %s' % (mp3, res))
        return 1
    st, ch_b, rate_b, nbytes, secs = res
    pcm_b = open(main_pcm, 'rb').read()
    print('ours (%s): %s, %d channel(s), %d Hz, %d bytes = %d samples a channel (%.1f s)'
          % (tc, st, ch_b, rate_b, nbytes, nbytes // 2 // max(ch_b, 1), secs))
    if st != 'open' or len(pcm_b) != nbytes:
        print('FAIL: ours did not decode the file')
        return 1
    r = compare(pcm_a, pcm_b, ch_a)
    bad = verdict(r, ch_a, ch_b, rate_a, rate_b)
    print('compare: offset %+d samples (ours against 1.4b), count difference %+d samples a channel (%+.2f frames; '
          '1.4b %d, ours %d), %d samples a channel compared: max %d LSB, RMS %.4f LSB'
          % (r['offset'], r['count_diff'], r['count_diff'] / FRAME, r['len14b'], r['lenours'], r['n'], r['max'],
             r['rms']))
    print('%s: ours against 1.4b%s' % ('FAIL' if bad else 'PASS', (': ' + '; '.join(bad)) if bad else ''))
    if bad:
        fails.append('ours against 1.4b')

    # teeth: the same comparison must fail for a known-bad decoder output
    import numpy as np
    y = np.frombuffer(pcm_b, dtype='<i2').reshape(-1, ch_b)
    swapped = y[:, ::-1].copy().tobytes() if ch_b == 2 else (-y.astype(np.int32)).clip(-32768, 32767).astype('<i2').tobytes()
    mid = (len(y) // 2) // FRAME * FRAME
    dropped = np.concatenate([y[:mid], y[mid + FRAME:]]).tobytes()
    for label, bad_pcm in (('channels swapped', swapped), ('one frame dropped in the middle', dropped)):
        rb = compare(pcm_a, bad_pcm, ch_a)
        vb = verdict(rb, ch_a, ch_b, rate_a, rate_b)
        print('%s: teeth (%s) %s (max %d, RMS %.2f LSB%s)' % ('PASS' if vb else 'FAIL', label,
              'fails as it must' if vb else 'PASSED THE COMPARISON', rb['max'], rb['rms'],
              (': ' + '; '.join(vb)) if vb else ''))
        if not vb:
            fails.append('teeth ' + label)

    # robustness: truncated / corrupted copies (ours; each its own process with a timeout)
    data = open(mp3, 'rb').read()
    vdir = os.path.join(out, 'variants')
    os.makedirs(vdir)
    vs_list = variants(data, vdir)
    rv = run_ours(exe, [(p, p + '.pcm') for _, p in vs_list])
    for label, p in vs_list:
        x = rv[p]
        if isinstance(x, str):
            print('FAIL: %s: %s' % (label, x))
            fails.append(label)
            continue
        st, ch, rate, n, secs = x
        ok = n <= 2 * len(pcm_a)
        print('%s: %s: %s, %d ch, %d Hz, %d bytes (%.1f s)' % ('PASS' if ok else 'FAIL', label, st, ch, rate, n, secs))
        if not ok:
            fails.append(label)
    shutil.rmtree(vdir, ignore_errors=True)
    for f in os.listdir(out):
        if f.endswith('.pcm'):
            os.remove(os.path.join(out, f))
    print('%s: %d failure(s)%s' % ('FAIL' if fails else 'PASS', len(fails), (': ' + ', '.join(fails)) if fails else ''))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
