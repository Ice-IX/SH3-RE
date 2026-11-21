"""emuk4.py --new OUT\\Kernel.dll [OPTION ...] FUNC <emucheck_k4 args>: differential emulation of the
OTLENG_dx functions (package K4, docs/dll-rebuild/K4.md; the commands are in cases.sh).

Adds to emucheck_k4.py:
  * TU-static data named on both sides: emucheck translates image addresses by name + offset, and TU
    statics have no name in our link map.  Pairs come from the relocated operands of every function whose
    masked bytes are identical (as kernel_audit.py) and from pairs.txt / --pair ORIG=NEW (read from the
    disassembly of the functions that use them; each pair is named 'k4s_<orig va>' on both sides).
  * a fake IDirect3DDevice9 in pD3DDevice (methods named dev:<name>, callee pops from the SDK's d3d9.h),
    and fake vertex/index buffers: CreateVertexBuffer / CreateIndexBuffer return 0x840000 / 0x840800,
    their Lock returns this << 4 as the data pointer, so uploads are compared as memory (--nodev: off)
  * --crt: malloc / _msize / free as a deterministic bump allocator (0x0a000000)
  * the CRT's 64-bit shift / multiply helpers run for real
  * --poke ORIG:NEW=V[/W] initial global values; --mem ADDR=V dwords of generated memory;
    --u16buf ADDR:N:MAX per-case random u16 arrays
"""
import os
import struct
import sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import check_dll  # noqa: E402
import toolpaths  # noqa: E402
sys.path.insert(0, HERE)
import emucheck_k4 as emucheck  # noqa: E402
import kernel_audit  # noqa: E402
import kernel_symdiff as k  # noqa: E402
import build_kernel  # noqa: E402

ORIG = build_kernel.RECIPES['kernel']['original']


def pairs(new_dll, extra):
    A, B = k.Img(ORIG), k.Img(new_dll)
    ours = k.map_names(os.path.splitext(new_dll)[0] + '.map')
    xl = {}
    for tu, va, size, sym, aliases in kernel_audit.reports():
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is None:
            continue
        x, y = A.read(va, size), B.read(mine, size)
        ma, mb = A.mask(va, size, True), B.mask(mine, size, True)
        if any(not ma[i] and not mb[i] and x[i] != y[i] for i in range(size)):
            continue
        for off in range(size - 3):
            if va + off in A.relocs and mine + off in B.relocs:
                xl.setdefault(struct.unpack('<I', A.read(va + off, 4))[0],
                              struct.unpack('<I', B.read(mine + off, 4))[0])
    # automatic pairs: .data/.bss only; explicit --pair anywhere
    xl = {o: n for o, n in xl.items() if o >= 0x10068000 and n >= 0x10068000}
    xl.update(extra)
    return xl


DEV, VTBL, METH = 0x00800000, 0x00800100, 0x00810000
POKES = []
MEMS = []
U16BUFS = []
D3D9_H = os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Include', 'd3d9.h')


def device_methods():
    """[(name, argument dwords incl. this)] of IDirect3DDevice9's vtable, from the SDK header."""
    import re
    txt = open(D3D9_H).read()
    body = txt[txt.index('DECLARE_INTERFACE_(IDirect3DDevice9,'):txt.index('DECLARE_INTERFACE_(IDirect3DStateBlock9')]
    out = []
    for m in re.finditer(r'STDMETHOD_?\(([^)]*)\)\s*\((THIS_?)([^)]*)\)', body):
        name = m.group(1).split(',')[-1].strip()
        params = m.group(3).strip()
        n = 1 + (len([p for p in params.split(',') if p.strip()]) if m.group(2) == 'THIS_' else 0)
        out.append((name, n))
    assert len(out) == 119, len(out)
    return out


BUFOBJ, BUFVT, BUFMETH = 0x00840000, 0x00840100, 0x00850000
BUF_METHODS = [('QueryInterface', 3), ('AddRef', 1), ('Release', 1), ('GetDevice', 2), ('SetPrivateData', 5),
               ('GetPrivateData', 4), ('FreePrivateData', 2), ('SetPriority', 2), ('GetPriority', 1),
               ('PreLoad', 1), ('GetType', 1), ('Lock', 5), ('Unlock', 1), ('GetDesc', 2)]


def install_crt():
    """malloc / _msize / free as a bump allocator at 0x0a000000 (state at 0x0047fff0, zeroed stub memory)."""
    emucheck.INTRINSICS['imp:msvcr71.dll!malloc'] = bytes.fromhex(
        '8B4C2404' 'A1F0FF4700' '8D540817' '83E2F0' '8915F0FF4700' '051000000A' '8948FC' 'C3')
    emucheck.INTRINSICS['imp:msvcr71.dll!_msize'] = bytes.fromhex('8B442404' '8B40FC' 'C3')
    emucheck.INTRINSICS['imp:msvcr71.dll!free'] = bytes.fromhex('C3')


def install_device(dev_globals):
    """Both images' pD3DDevice point at a fake device whose methods have known stdcall pops and names."""
    meths = device_methods()
    names = {METH + 16 * i: 'dev:%s' % n for i, (n, _) in enumerate(meths)}
    pops = {METH + 16 * i: 4 * c for i, (_, c) in enumerate(meths)}
    # vertex / index buffers: CreateVertexBuffer -> 0x840000, CreateIndexBuffer -> 0x840800 (one vtable);
    # Lock returns this << 4 (0x08400000 / 0x08408000) as the data pointer, so the uploads are compared
    names.update({BUFMETH + 16 * i: 'buf:%s' % n for i, (n, _) in enumerate(BUF_METHODS)})
    pops.update({BUFMETH + 16 * i: 4 * c for i, (_, c) in enumerate(BUF_METHODS)})
    emucheck.CODEHOOK['dev:CreateVertexBuffer'] = bytes.fromhex('8B4C2418' 'C70100008400')
    emucheck.CODEHOOK['dev:CreateIndexBuffer'] = bytes.fromhex('8B4C2418' 'C70100088400')
    emucheck.CODEHOOK['buf:Lock'] = bytes.fromhex('8B442404' 'C1E004' '8B4C2410' '8901')
    pc = emucheck.page_content

    def page_content(seed, case, page, fill):
        b = bytearray(pc(seed, case, page, fill))
        for a, n, mx in U16BUFS:      # per-case random u16 arrays (index buffers)
            import random as _r
            rng = _r.Random(seed * 1000 + case)
            vals = [rng.randrange(mx) for _ in range(n)]
            for j, v in enumerate(vals):
                if page <= a + 2 * j < page + 0x1000:
                    struct.pack_into('<H', b, a + 2 * j - page, v)
        for a, v in MEMS:
            if page <= a < page + 0x1000:
                struct.pack_into('<I', b, a - page, v)
        if page == BUFOBJ:
            struct.pack_into('<I', b, 0, BUFVT)
            struct.pack_into('<I', b, 0x800, BUFVT)
            for i in range(len(BUF_METHODS)):
                struct.pack_into('<I', b, BUFVT - BUFOBJ + 4 * i, BUFMETH + 16 * i)
        if page == DEV:
            struct.pack_into('<I', b, 0, VTBL)
            for i in range(len(meths)):
                struct.pack_into('<I', b, VTBL - DEV + 4 * i, METH + 16 * i)
        return bytes(b)
    emucheck.page_content = page_content
    ident = emucheck.Side.identity

    def identity(self, va):
        if va in names:
            return frozenset([names[va]])
        return ident(self, va)
    emucheck.Side.identity = identity

    def get_img(self):
        return self.__dict__['_img']

    def set_img(self, b):
        g = dev_globals.get(self.label)
        b = bytearray(b)
        if g:
            struct.pack_into('<I', b, g - self.lo, DEV)
        for o, n, v, w in POKES:
            va = o if self.label == 'original' else n
            b[va - self.lo:va - self.lo + w] = v.to_bytes(w, 'little')
        self.__dict__['_img'] = bytes(b)
    emucheck.Side.image_bytes = property(get_img, set_img)
    return pops


# Layout shift (kmsaa, 2026-11-21): pairs.txt and the NEW parts of cases.sh's --poke values are addresses of
# the K4 layout (build_kernel.py without KERNEL_MSAA, = build\kernel_build3).  A build whose .rdata or
# .data/.bss start elsewhere (the KERNEL_MSAA build: .text grew past a page) has the same blocks shifted
# as a whole; the shifts are read from two named items of our map, and those K4-layout addresses are moved
# by them (0 for the K4 layout itself).  Three blocks, each with an anchor of Kernel's own data (the
# addresses this harness uses are all Kernel game data): .rdata, initialised .data, .bss.
K4_ANCHORS = [  # (K4-layout block start, block end, anchor symbol, its K4-layout address)
    (0x10048000, 0x1005f000, '?TexFormats@@3QBW4_D3DFORMAT@@B', 0x10056680),
    (0x1005f000, 0x1006a000, '?NumTMU@sTextureManager@@2HA', 0x100686c0),
    (0x1006a000, 0x10080000, '?pRenderTargetSurface@@3PAUIDirect3DSurface9@@A', 0x100775e8)]


def layout_shift(new_dll):
    """a function K4-layout address -> this build's address (identity for the K4 layout)"""
    mp = dict((nm, va) for va, nm in check_dll.read_map(os.path.splitext(new_dll)[0] + '.map'))
    shifts = [(lo, hi, mp.get(sym, k4) - k4) for lo, hi, sym, k4 in K4_ANCHORS]

    def move(a):
        for lo, hi, d in shifts:
            if lo <= a < hi:
                return a + d
        return a
    return move


def main(argv):
    extra = {}
    move = layout_shift(argv[argv.index('--new') + 1]) if '--new' in argv else (lambda a: a)
    pf = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pairs.txt')
    for line in open(pf):
        if '=' in line:
            o, n = line.split('#')[0].strip().split('=')
            extra[int(o, 16)] = move(int(n, 16))
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] == '--poke':          # ORIG:NEW=VALUE[/WIDTH]: an initial global value on both sides
            loc, val = argv[i + 1].split('=')
            o, n = loc.split(':')
            w = 4
            if '/' in val:
                val, w = val.split('/')
                w = int(w)
            POKES.append((int(o, 16), move(int(n, 16)), int(val, 0) & ((1 << 8 * w) - 1), w))
            i += 2
            continue
        if argv[i] == '--u16buf':        # ADDR:N:MAX
            a, n, mx = argv[i + 1].split(':')
            U16BUFS.append((int(a, 16), int(n, 0), int(mx, 0)))
            i += 2
            continue
        if argv[i] == '--mem':           # ADDR=VALUE: a dword of the generated memory (both sides)
            a, v = argv[i + 1].split('=')
            MEMS.append((int(a, 16), int(v, 0) & 0xffffffff))
            i += 2
            continue
        if argv[i] == '--pair':
            o, n = argv[i + 1].split('=')
            extra[int(o, 16)] = int(n, 16)
            i += 2
            continue
        rest.append(argv[i])
        i += 1
    if '--new' not in rest:
        raise SystemExit('emuk4: --new OUT\\Kernel.dll is required')
    new = rest[rest.index('--new') + 1]
    xl = pairs(new, extra)
    # the CRT's 64-bit helpers run for real (their code from our DLL; position-independent, no relocs)
    mp0 = dict((nm, va) for va, nm in check_dll.read_map(os.path.splitext(new)[0] + '.map'))
    pe = check_dll.PE(new)
    for h in ('__aullshr', '__allshl', '__allshr', '__allmul'):
        if h in mp0:
            code = pe.read(mp0[h], 0x40)
            emucheck.INTRINSICS[h] = code
            emucheck.SILENT.add(h)
    if '--crt' in rest:
        rest.remove('--crt')
        install_crt()
    if '--nodev' in rest:
        rest.remove('--nodev')
    else:
        mp = dict((nm, va) for va, nm in check_dll.read_map(os.path.splitext(new)[0] + '.map'))
        dev = mp['?pD3DDevice@@3PAUIDirect3DDevice9@@A']
        pops = install_device({'original': 0x100775a4, 'new': dev})
        for a, n in pops.items():
            rest += ['--pop', '%x=%d' % (a, n)]
    init = emucheck.Side.__init__

    def patched(self, label, path, map_path=None, image=None, mapnames=None):
        init(self, label, path, map_path, image, mapnames)
        for o, n in xl.items():
            va = o if label == 'original' else n
            nm = 'k4s_%08x' % o
            self.pe.add_name(va, nm)
            self.by_name.setdefault(nm, va)
    emucheck.Side.__init__ = patched
    return emucheck.main(rest)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
