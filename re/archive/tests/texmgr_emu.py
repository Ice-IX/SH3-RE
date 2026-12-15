"""Call-tree differential emulation for Kernel.dll's texture code (package K5, docs/dll-rebuild/K5.md).

A helper module, not a test (test_texmgr_emu.py drives it).  Unlike re/tools/emucheck.py, which stubs
every callee, this runs ONE entry function of the original (from a copy, read as data) and of our build
with its whole call tree executed for real: each side runs its own callees, so the LTCG register
conventions of static callees are self-consistent.  Only the outside world is modelled in Python:
  * msvcr71 imports (malloc/free/_msize as a deterministic bump heap, memcpy/memmove/memset/strlen/strcpy/
    abs); any other import stops the run ("unhandled call");
  * Direct3D 9 objects as fake COM objects: surfaces with real pixel memory (padded pitch, deterministic
    initial content), textures / cube textures with their mip surfaces, a device and IDirect3D9 (which
    formats are "supported" is a per-case policy);
  * the D3DX entry points D3DXLoadSurfaceFromMemory / D3DXFilterTexture (the SDK library, the same code
    on both sides) as stubs that record their arguments and a hash of the source pixels.
Memory is strict (image, stack, heap, input and fake regions only; anything else faults).  Compared by the
caller: outcome, return value, callee-saved registers, the trace of COM / D3DX / malloc / free calls with
normalised arguments (fake objects by label, stack pointers as 'stack', image addresses by symbol), every
surface's pixels, the whole heap, and image bytes written (by symbol + offset).
"""
import bisect
import hashlib
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import emucheck as E  # noqa: E402
import unicorn as U  # noqa: E402
from unicorn import x86_const as X  # noqa: E402

PAGE = 0x1000
STACK_LO, STACK_HI, STACK_TOP = 0x00100000, 0x00200000, 0x001f0000
RET = 0x00300000
HOOK_LO, HOOK_HI = 0x00600000, 0x00800000      # import targets and COM method addresses
HOOK_COM = 0x00700000                           # COM method addresses start here (imports below)
FAKE_LO, FAKE_HI = 0x00800000, 0x00900000      # fake COM objects / vtables
HEAP_LO, HEAP_HI = 0x02000000, 0x06000000
INPUT_LO, INPUT_HI = 0x07000000, 0x07400000
SURF_LO = 0x08000000                           # surface pixel memory (mapped per surface, in creation order)
R = {n: getattr(X, 'UC_X86_REG_' + n.upper()) for n in ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi', 'eip')}


def original_dll():
    import build_kernel
    return build_kernel.RECIPES['kernel']['original']


def load_side(label, dll, mutate=None):
    """An emucheck.Side with its image bytes prepared (IAT bound to hook addresses).  The original is read
    through a temporary copy.  mutate: [(symbol, offset, bytes)] patched into THIS side's image (negative
    tests; only ever used on our build)."""
    if label == 'original':
        tmp = tempfile.mkdtemp(prefix='texmgr_emu_')
        try:
            copy = os.path.join(tmp, 'Kernel.dll')
            shutil.copyfile(dll, copy)
            s = E.Side('original', copy, image='kernel')
        finally:
            shutil.rmtree(tmp, True)
    else:
        s = E.Side('new', dll, map_path=os.path.splitext(dll)[0] + '.map')
    buf = bytearray(s.hi - s.lo)
    hdr = s.pe.raw[:PAGE]
    buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
    for name, va, vsize, ch, rawp, rawn in s.pe.sections:
        data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
        buf[va - s.lo:va - s.lo + len(data)] = data
    s.emu_imports = {}
    nxt = HOOK_LO
    for slot, name in sorted(s.pe.iat.items()):
        struct.pack_into('<I', buf, slot - s.lo, nxt)
        s.emu_imports[nxt] = name
        nxt += 16
    # COM method hooks from a fixed base, so their addresses (read from the fake vtables and compared) do not move
    # with the number of imports (a fix that adds an import must not count as a difference)
    assert nxt <= HOOK_COM
    s.emu_hook_next = HOOK_COM
    for sym, off, b in mutate or ():
        va = s.by_name[sym] + off
        buf[va - s.lo:va - s.lo + len(b)] = b
    s.image_bytes = bytes(buf)
    return s


def find_bytes(side, pattern):
    i = side.image_bytes.find(pattern)
    return side.lo + i if i >= 0 else None


class Stop(Exception):
    pass


class Emu:
    def __init__(self, side, heap_fill=0xcd):
        self.s = side
        uc = self.uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(side.lo, side.hi - side.lo)
        uc.mem_write(side.lo, side.image_bytes)
        for lo, hi in ((STACK_LO, STACK_HI), (RET, RET + PAGE), (HOOK_LO, HOOK_HI), (FAKE_LO, FAKE_HI),
                       (HEAP_LO, HEAP_HI), (INPUT_LO, INPUT_HI)):
            uc.mem_map(lo, hi - lo)
        uc.mem_write(RET, b'\xf4' * PAGE)
        uc.mem_write(HOOK_LO, b'\xc3' * (HOOK_HI - HOOK_LO))
        self.heap_fill = heap_fill
        self.heap_next = HEAP_LO + 0x10
        self.blocks = {}
        self.fake_next = FAKE_LO
        self.hooks = {}            # address -> (label, handler(emu) -> eax | (eax, bytes popped))
        self.trace = []
        self.hook_next = side.emu_hook_next
        for va, name in side.emu_imports.items():
            self.hooks[va] = ('imp:' + name, IMPORTS.get(name))
        uc.hook_add(U.UC_HOOK_CODE, self._on_hook, None, HOOK_LO, HOOK_HI - 1)
        self.error = None
        self.img_writes = None
        # kread: memory reads outside the stack (emucheck.py "memory reads"), compared by compare_reads
        self.rstate = {'reads': {}, 'writes': {}}
        if E.READS:
            for lo, hi in ((0, STACK_LO - 1), (STACK_HI, 0xffffffff)):
                uc.hook_add(U.UC_HOOK_MEM_WRITE, self._on_any_write, None, lo, hi)
            E.install_read_hooks(uc, self.rstate, skip=[(RET, RET + PAGE), (HOOK_LO, HOOK_HI)])
        self.inputs = ({}, [])

    def _on_any_write(self, uc, access, addr, size, value, data):
        w = self.rstate['writes']
        for i in range(size):
            w[addr + i] = 1

    def read_record(self):
        """This run's input reads (for compare_reads)."""
        return {'reads': self.rstate['reads'], 'inputs': self.inputs, 'read_pcs': self.rstate.get('read_pcs'),
                'read_overflow': self.rstate.get('read_overflow', False)}

    # ---- memory helpers
    def rd(self, a):
        return struct.unpack('<I', self.uc.mem_read(a, 4))[0]

    def rdb(self, a, n):
        return bytes(self.uc.mem_read(a, n))

    def wr(self, a, v):
        self.uc.mem_write(a, struct.pack('<I', v & 0xffffffff) if isinstance(v, int) else bytes(v))

    def arg(self, i):
        return self.rd(self.uc.reg_read(R['esp']) + 4 + 4 * i)

    def malloc(self, n):
        a = self.heap_next
        n = max(n, 1)
        self.heap_next = (a + n + 0x1f) & ~0xf
        if self.heap_next >= HEAP_HI:
            raise Stop('heap exhausted')
        self.uc.mem_write(a, bytes([self.heap_fill]) * n)
        self.blocks[a] = n
        return a

    def fake_alloc(self, n):
        a = self.fake_next
        self.fake_next = (a + n + 0xf) & ~0xf
        return a

    def new_hook(self, label, fn):
        a = self.hook_next
        self.hook_next += 16
        self.hooks[a] = (label, fn)
        return a

    def com(self, label, methods, size=0x40):
        """A fake COM object: methods {slot: (name, handler)}; a call of an unlisted slot stops the run."""
        nslots = max(list(methods) + [2]) + 1
        vt = self.fake_alloc(4 * nslots)
        obj = self.fake_alloc(size)
        for i in range(nslots):
            name, fn = methods.get(i, ('slot%d' % i, None))
            self.wr(vt + 4 * i, self.new_hook('%s.%s' % (label, name), fn))
        self.wr(obj, vt)
        return obj

    def g(self, name):
        va = self.s.by_name.get(name)
        if va is None:
            raise KeyError('%s: no %s' % (self.s.label, name))
        return va

    def stub_at(self, addr, label, fn):
        """Replace the in-image function at addr by a Python handler."""
        self.hooks[addr] = (label, fn)
        self.uc.hook_add(U.UC_HOOK_CODE, self._on_hook, None, addr, addr)

    def count_at(self, addr, key, counter):
        def cb(uc, a, size, data):
            counter[key] = counter.get(key, 0) + 1
        self.uc.hook_add(U.UC_HOOK_CODE, cb, None, addr, addr)

    def _on_img_write(self, uc, access, addr, size, value, data):
        for i in range(size):
            self.img_writes[addr + i] = (value >> (8 * i)) & 0xff

    def track_image_writes(self):
        self.img_writes = {}
        self.uc.hook_add(U.UC_HOOK_MEM_WRITE, self._on_img_write, None, self.s.lo, self.s.hi - 1)

    def _on_hook(self, uc, addr, size, data):
        h = self.hooks.get(addr)
        if h is None:
            return
        label, fn = h
        esp = uc.reg_read(R['esp'])
        ret = self.rd(esp)
        if fn is None:
            self.error = 'unhandled call %s' % label
            uc.emu_stop()
            return
        try:
            r = fn(self)
        except Stop as e:
            self.error = str(e)
            uc.emu_stop()
            return
        eax, pop = r if isinstance(r, tuple) else (r, 0)
        if eax is not None:
            uc.reg_write(R['eax'], eax & 0xffffffff)
        uc.reg_write(R['esp'], esp + 4 + pop)
        uc.reg_write(R['eip'], ret)

    def call(self, fn_va, args, regs=None, max_insns=20000000):
        uc = self.uc
        esp = STACK_TOP - 0x100
        self.wr(esp, RET)
        for i, a in enumerate(args):
            self.wr(esp + 4 + 4 * i, a)
        for n in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp'):
            uc.reg_write(R[n], (regs or {}).get(n, 0x0badf00d))
        uc.reg_write(R['esp'], esp)
        uc.reg_write(X.UC_X86_REG_FPCW, 0x027f)
        self.inputs = (dict((n, uc.reg_read(R[n])) for n in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')),
                       list(args))
        try:
            uc.emu_start(fn_va, RET, count=max_insns)
        except U.UcError as e:
            self.error = self.error or 'fault %s at %#x' % (e, uc.reg_read(R['eip']))
        if not self.error and uc.reg_read(R['eip']) != RET:
            self.error = 'timeout'
        return {'outcome': self.error or 'return', 'eax': uc.reg_read(R['eax']),
                'esp': uc.reg_read(R['esp']) - esp,
                'saved': [uc.reg_read(R[n]) for n in ('ebx', 'esi', 'edi', 'ebp')]}

    def heap(self):
        return bytes(self.uc.mem_read(HEAP_LO, self.heap_next - HEAP_LO))


# ---------------------------------------------------------------------- msvcr71 imports (cdecl)
def _malloc(e):
    n = e.arg(0)
    a = e.malloc(n)
    e.trace.append(('malloc', n))
    return a


def _free(e):
    p = e.arg(0)
    if p and p not in e.blocks:
        raise Stop('free of a non-block %#x' % p)
    e.trace.append(('free', p))
    return 0


def _memcpy(e):
    d, s, n = e.arg(0), e.arg(1), e.arg(2)
    if n:
        e.uc.mem_write(d, bytes(e.uc.mem_read(s, n)))
    return d


def _memset(e):
    d, c, n = e.arg(0), e.arg(1), e.arg(2)
    if n:
        e.uc.mem_write(d, bytes([c & 0xff]) * n)
    return d


def _abs(e):
    v = e.arg(0)
    return abs(v - (1 << 32) if v & 0x80000000 else v)


def _msize(e):
    p = e.arg(0)
    if p not in e.blocks:
        raise Stop('_msize of a non-block %#x' % p)
    return e.blocks[p]


def _cstr(e, a):
    out = bytearray()
    while True:
        c = e.uc.mem_read(a + len(out), 1)[0]
        if not c:
            return bytes(out)
        out.append(c)


def _strlen(e):
    return len(_cstr(e, e.arg(0)))


def _strcpy(e):
    d = e.arg(0)
    e.uc.mem_write(d, _cstr(e, e.arg(1)) + b'\0')
    return d


IMPORTS = {
    'msvcr71.dll!strlen': _strlen, 'msvcr71.dll!strcpy': _strcpy, 'msvcr71.dll!_msize': _msize,
    'msvcr71.dll!malloc': _malloc, 'msvcr71.dll!free': _free, 'msvcr71.dll!memcpy': _memcpy,
    'msvcr71.dll!memmove': _memcpy, 'msvcr71.dll!memset': _memset, 'msvcr71.dll!abs': _abs,
}

# ---------------------------------------------------------------------- Direct3D 9 model
BPP = {20: 3, 21: 4, 22: 4, 23: 2, 24: 2, 25: 2, 26: 2, 27: 1, 28: 1, 29: 2, 30: 2, 31: 4, 32: 4, 33: 4,
       34: 4, 35: 4, 36: 8, 40: 2, 41: 1, 50: 1, 51: 2, 52: 1, 60: 2, 61: 2, 62: 4, 63: 4, 64: 4, 67: 4,
       77: 4, 80: 2, 111: 2, 112: 4, 113: 8, 114: 4, 115: 8, 116: 16, 117: 1}
D3D_OK, NOTAVAILABLE = 0, 0x8876086a


class Model:
    """Fake D3D objects in one Emu.  supported(usage, rtype, fmt) -> bool is CheckDeviceFormat's answer."""

    def __init__(self, emu, supported=None, backbuffer=(22, 64, 48), seed=0):
        self.e = emu
        self.objs = {}            # object address -> label
        self.surf_next = SURF_LO
        self.surfaces = []
        self.n = {'surf': 0, 'tex': 0, 'cube': 0}
        self.supported = supported if supported is not None else (lambda usage, rtype, fmt: True)
        self.seed = seed
        s = emu.s
        self.names = sorted((va, n) for n, va in s.by_name.items() if s.lo <= va < s.hi)
        self.name_va = [va for va, _ in self.names]
        self.backbuffer = self.surface(*backbuffer, label='backbuffer')
        self.device = emu.com('device', {
            2: ('Release', self._release), 18: ('GetBackBuffer', self.GetBackBuffer),
            23: ('CreateTexture', self.CreateTexture), 25: ('CreateCubeTexture', self.CreateCubeTexture),
            29: ('CreateDepthStencilSurface', self.CreateDepthStencilSurface),
            34: ('StretchRect', self.StretchRect),
            36: ('CreateOffscreenPlainSurface', self.CreateOffscreenPlainSurface),
            65: ('SetTexture', self._traced('SetTexture', 2)),
            69: ('SetSamplerState', self._traced('SetSamplerState', 3)),
        })
        self.objs[self.device] = 'device'
        self.d3d = emu.com('d3d', {10: ('CheckDeviceFormat', self.CheckDeviceFormat),
                                   12: ('CheckDepthStencilMatch', self.CheckDepthStencilMatch)})
        self.objs[self.d3d] = 'd3d'

    def norm(self, v):
        if v in self.objs:
            return self.objs[v]
        if STACK_LO <= v < STACK_HI:
            return 'stack'
        s = self.e.s
        if s.lo <= v < s.hi:
            i = bisect.bisect_right(self.name_va, v) - 1
            if i >= 0 and v - self.names[i][0] < 0x1000:
                return '%s+%#x' % (self.names[i][1], v - self.names[i][0])
            return 'image?'
        return v

    def trace(self, name, nargs, extra=()):
        a = [self.norm(self.e.arg(1 + i)) for i in range(nargs)]
        self.e.trace.append((name, self.norm(self.e.arg(0))) + tuple(a) + tuple(extra))

    def _traced(self, name, nargs, ret=D3D_OK):
        def h(e):
            self.trace(name, nargs)
            return ret, 4 * (nargs + 1)
        return h

    def _addref(self, e):
        self.trace('AddRef', 0)
        return 1, 4

    def _release(self, e):
        self.trace('Release', 0)
        return 0, 4

    def surface(self, fmt, w, h, label=None):
        bpp = BPP.get(fmt, 4)
        pitch = w * bpp + 8                       # padded: a pitch error shows
        size = pitch * h
        addr = self.surf_next
        self.surf_next = (addr + size + 0xfff) & ~0xfff
        self.e.uc.mem_map(addr, max((size + 0xfff) & ~0xfff, 0x1000))
        rnd = hashlib.sha256(b'%d/%d' % (self.seed, addr)).digest()
        self.e.uc.mem_write(addr, (rnd * (size // 32 + 1))[:size])
        self.n['surf'] += 1
        label = label or 'surf%d' % self.n['surf']
        st = {'fmt': fmt, 'w': w, 'h': h, 'pitch': pitch, 'bpp': bpp, 'addr': addr, 'label': label}
        obj = self.e.com(label, {
            1: ('AddRef', self._addref), 2: ('Release', self._release),
            12: ('GetDesc', lambda e, st=st: self.GetDesc(st)),
            13: ('LockRect', lambda e, st=st: self.LockRect(st)),
            14: ('UnlockRect', self._traced('UnlockRect', 0)),
        })
        self.objs[obj] = label
        st['obj'] = obj
        self.surfaces.append(st)
        return obj

    def GetDesc(self, st):
        p = self.e.arg(1)
        self.trace('GetDesc', 1)
        self.e.wr(p, struct.pack('<8I', st['fmt'], 1, 0, 0, 0, 0, st['w'], st['h']))
        return D3D_OK, 8

    def LockRect(self, st):
        lr, rect = self.e.arg(1), self.e.arg(2)
        r = struct.unpack('<4i', self.e.rdb(rect, 16)) if rect else None
        self.trace('LockRect', 3, (r,))
        off = (r[1] * st['pitch'] + r[0] * st['bpp']) if r else 0
        self.e.wr(lr, struct.pack('<iI', st['pitch'], (st['addr'] + off) & 0xffffffff))
        return D3D_OK, 16

    def texture(self, kind, w, h, levels, usage, fmt, pool):
        if levels == 0:
            levels, a, b = 1, w, h
            while a > 1 or b > 1:
                a, b = max(a >> 1, 1), max(b >> 1, 1)
                levels += 1
        faces = 6 if kind == 'cube' else 1
        self.n[kind] += 1
        label = '%s%d' % (kind, self.n[kind])
        surfs = {}
        for f in range(faces):
            a, b = w, h
            for lv in range(levels):
                surfs[(f, lv)] = self.surface(fmt, a, b, label='%s.f%d.l%d' % (label, f, lv))
                a, b = max(a >> 1, 1), max(b >> 1, 1)
        if kind == 'cube':
            get = ('GetCubeMapSurface', lambda e: self.GetSurf(surfs, e.arg(1), e.arg(2), e.arg(3), 16))
        else:
            get = ('GetSurfaceLevel', lambda e: self.GetSurf(surfs, 0, e.arg(1), e.arg(2), 12))
        obj = self.e.com(label, {1: ('AddRef', self._addref), 2: ('Release', self._release),
                                 16: ('GenerateMipSubLevels', self._traced('GenerateMipSubLevels', 0)),
                                 18: get})
        self.objs[obj] = label
        return obj

    def GetSurf(self, surfs, face, level, pp, pop):
        self.trace('GetSurface', pop // 4 - 1)
        s = surfs.get((face, level))
        if s is None:
            raise Stop('surface %d/%d not in the texture' % (face, level))
        self.e.wr(pp, s)
        return D3D_OK, pop

    def GetBackBuffer(self, e):
        self.trace('GetBackBuffer', 4)
        e.wr(e.arg(4), self.backbuffer)
        return D3D_OK, 20

    def CreateTexture(self, e):
        w, h, lv, usage, fmt, pool, pp = (e.arg(1 + i) for i in range(7))
        self.trace('CreateTexture', 8)
        e.wr(pp, self.texture('tex', w, h, lv, usage, fmt, pool))
        return D3D_OK, 36

    def CreateCubeTexture(self, e):
        w, lv, usage, fmt, pool, pp = (e.arg(1 + i) for i in range(6))
        self.trace('CreateCubeTexture', 7)
        e.wr(pp, self.texture('cube', w, w, lv, usage, fmt, pool))
        return D3D_OK, 32

    def CreateDepthStencilSurface(self, e):
        self.trace('CreateDepthStencilSurface', 8)
        e.wr(e.arg(7), self.surface(e.arg(3), e.arg(1), e.arg(2)))
        return D3D_OK, 36

    def CreateOffscreenPlainSurface(self, e):
        self.trace('CreateOffscreenPlainSurface', 6)
        e.wr(e.arg(5), self.surface(e.arg(3), e.arg(1), e.arg(2)))
        return D3D_OK, 28

    def StretchRect(self, e):
        rs = [struct.unpack('<4i', e.rdb(e.arg(i), 16)) if e.arg(i) else None for i in (2, 4)]
        self.trace('StretchRect', 5, tuple(rs))
        return D3D_OK, 24

    def CheckDeviceFormat(self, e):
        usage, rtype, fmt = e.arg(4), e.arg(5), e.arg(6)
        self.trace('CheckDeviceFormat', 6)
        return (D3D_OK if self.supported(usage, rtype, fmt) else NOTAVAILABLE), 28

    def CheckDepthStencilMatch(self, e):
        self.trace('CheckDepthStencilMatch', 5)
        return D3D_OK, 24

    def install_d3dx(self):
        """D3DX (the SDK library, the same on both sides) as recording stubs."""
        def load(e_):
            a = [e_.arg(i) for i in range(10)]
            dr = struct.unpack('<4i', e_.rdb(a[2], 16)) if a[2] else None
            sr = struct.unpack('<4i', e_.rdb(a[7], 16)) if a[7] else None
            src = None
            if sr and a[3]:
                n = a[5] * (sr[3] - sr[1])
                if 0 < n < 1 << 22:
                    src = hashlib.sha256(e_.rdb(a[3], n)).hexdigest()[:16]
            e_.trace.append(('D3DXLoadSurfaceFromMemory', self.norm(a[0]), a[1], dr, a[4], a[5], a[6], sr, a[8],
                             a[9], src))
            return D3D_OK, 40

        def filt(e_):
            e_.trace.append(('D3DXFilterTexture',) + tuple(self.norm(e_.arg(i)) for i in range(4)))
            return D3D_OK, 16
        self.e.stub_at(self.e.g('_D3DXLoadSurfaceFromMemory@40'), 'D3DXLoadSurfaceFromMemory', load)
        self.e.stub_at(self.e.g('_D3DXFilterTexture@16'), 'D3DXFilterTexture', filt)

    def install_globals(self, desktop_fmt=22):
        e = self.e
        e.wr(e.g('?pD3DDevice@@3PAUIDirect3DDevice9@@A'), self.device)
        e.wr(e.g('?pD3D@@3PAUIDirect3D9@@A'), self.d3d)
        e.wr(e.g('?DesktopMode@@3U_D3DDISPLAYMODE@@A') + 0xc, desktop_fmt)

    def pixels(self):
        return [(st['label'], self.e.rdb(st['addr'], st['pitch'] * st['h'])) for st in self.surfaces]


_TRANSLATORS = {}
READSTATS = {'located': 0, 'width': 0, 'const_soft': 0, 'overflow': 0}


def compare_reads(orig, new, ra, rb):
    """kread: [difference text] of two Emu.read_record()s (emucheck.compare_reads: image data by name +
    offset or content, heap / input / fake-object / surface memory by address, which the deterministic
    allocators make the same on both sides)."""
    if not E.READS:
        return []
    key = (id(orig), id(new))
    if key not in _TRANSLATORS:
        _TRANSLATORS[key] = E.Translator(orig, new)
    return E.compare_reads(_TRANSLATORS[key], ra, rb, READSTATS)
