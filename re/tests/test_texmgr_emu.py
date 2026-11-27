"""Functional equivalence of Kernel.dll's texture code (package K5, docs/dll-rebuild/K5.md): the original's
functions against our build's, by call-tree differential emulation (texmgr_emu.py; user decision Q5:
single original functions from a copy of the original DLL, in an emulator).

Entry points and what they reach (every callee runs natively on its own side):
  tga      gliReadTGA (exported) -> std_read / rle_read, EngAlloc, EngFree: generated TGA files of every
           image type (1/2/3/9/10/11 and invalid ones), bpp, descriptor bits, colour maps (index > 0
           too), mixed RLE packets, malformed headers;
  surface  UploadSurface (LTCG convention: w in ecx, stride in eax, the other six on the stack, the same
           on both sides) -> WriteSurface, D3DX fallback; ReadSurface through the exported
           GetScreenPixels and sTexture::GetPixels; fake surfaces of 31 D3D formats;
  load     sTexture::Load (LTCG: `this` in edi on both sides) -> gliReadTGA, ChooseFormat,
           FirstSupported, ValidDim, Log2, FindDepthFormat, ScaleImage, UploadMipChain, UploadSurface,
           WriteSurface, GrabScreen; every DataFormat (0-7), TexType 0/1/2, MatFlag bits, TexFormat
           bits 0x40/0x80, device capabilities and globals at random;
  ctor     the sTexture constructor with load = true (LTCG: `this` in ecx, TexType in eax), then Load.
Compared per case: outcome, return value, callee-saved registers, esp, the COM / D3DX / malloc / free
trace, every surface's pixels, the whole heap, and image bytes written (by symbol; sTexture::Load's
static format table is found by content on each side).  A negative test patches OUR build's Load (the
colour-key mask 0xffffff -> 0xfffffe) and must be detected.

Run: python -m pytest re/tests/test_texmgr_emu.py   (builds Kernel.dll privately; about two minutes)
     python re/tests/test_texmgr_emu.py --dll OUT\\Kernel.dll [--tga N] [--surface N] [--load N] [--ctor N]
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py).
"""
import argparse
import bisect
import hashlib
import os
import random
import struct
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402

try:
    import unicorn  # noqa: F401
    import capstone  # noqa: F401
    import texmgr_emu as M
    HAVE_EMU = True
except ImportError:
    HAVE_EMU = False

TOOL = os.path.join(RE, 'tools', 'build_kernel.py')
LINK = os.path.join(toolpaths.VC71, 'bin', 'link.exe')
TGA = '?gliReadTGA@@YAPAUgliGenericImage@@PAD@Z'
UPLOAD = '?UploadSurface@@YAXPAUIDirect3DSurface9@@HHHHHPAEH@Z'
SCREEN = '?GetScreenPixels@@YAXHHHHPAXPAW4PixelFormat@@PAW4DataType@@@Z'
GETPIX = '?GetPixels@sTexture@@QAEXPAXHHPAW4PixelFormat@@PAW4DataType@@@Z'
LOAD = '?Load@sTexture@@QAE_NXZ'
CTOR = '??0sTexture@@QAE@PAD0W4MatFlag@@W4TexFormat@@HHW4DataFormat@@W4TexType@@HPAPAUsRuntimeInstance@@_N@Z'
ACTMAT = '?ActivateMaterial@@YAXPAUsMaterial@@_N@Z'
REACH = ['?UploadMipChain@@YAXPAUsTexture@@HHHHPAEHH@Z', '?FirstSupported@@YA?AW4_D3DFORMAT@@PBW41@HKW4_D3DRESOURCETYPE@@@Z',
         '?WriteSurface@@YAHPAUIDirect3DSurface9@@HHHHHPAEH@Z', '?ReadSurface@@YAXPAUIDirect3DSurface9@@HHHHPAXPAW4PixelFormat@@@Z',
         '?gliReadTGA@@YAPAUgliGenericImage@@PAD@Z', '?ScaleImage@@YAHHHHPAEHH0@Z',
         '?FindDepthFormat@@YA?AW4_D3DFORMAT@@HW41@_NW4_D3DRESOURCETYPE@@@Z']
# the first 12 dwords of sTexture::Load's static TexFormatTable[45] (an LTCG static, not in the map)
TABLE_HEAD = struct.pack('<12I', 0, 0x17, 0x17, 0x1a, 0x19, 0x1a, 0x1c, 0x32, 0x14, 0x15, 0x33, 0x34)


# ---------------------------------------------------------------------- TGA files
def rle_encode(rng, data, pel):
    out = bytearray()
    n = len(data) // pel
    i = 0
    while i < n:
        k = min(rng.randint(1, 140), 128, n - i)
        if rng.random() < 0.5:
            out.append(0x80 | (k - 1))
            out += data[i * pel:(i + 1) * pel]
        else:
            out.append(k - 1)
            out += data[i * pel:(i + k) * pel]
        i += k
    return bytes(out)


def make_tga(rng):
    itype = rng.choice([1, 2, 3, 9, 10, 11])
    if rng.random() < 0.08:
        itype = rng.choice([0, 4, 5, 8, 12, 32, 33, 255])
    rle = itype >= 9
    base = itype & 7
    if base == 1:
        bpp, cmt = 8, 1
    elif base == 3:
        bpp, cmt = 8, 0
    else:
        bpp, cmt = rng.choice([15, 16, 24, 32]), 0
    if rng.random() < 0.1:
        bpp = rng.choice([0, 8, 15, 16, 24, 32, 7, 64])
    if rng.random() < 0.08:
        cmt = rng.choice([0, 1, 2])
    w, h = rng.randint(1, 9), rng.randint(1, 7)
    idlen = rng.choice([0, 0, 3, 17])
    cmidx, cmlen, cms = 0, 0, 24
    cmap = b''
    if cmt == 1:
        cmidx = rng.choice([0, 0, 2, 5])
        cmlen = rng.choice([1, 4, 16, 40])
        if rng.random() < 0.05:
            cmlen = 0
        if rng.random() < 0.05:
            cms = rng.choice([16, 32])
        cmap = bytes(rng.getrandbits(8) for _ in range(cmlen * (cms // 8)))
    desc = rng.choice([0, 0x10, 0x20, 0x30, 0x08, 0x28]) | (rng.getrandbits(8) & 0xc7 if rng.random() < 0.2 else 0)
    hdr = struct.pack('<BBBHHBHHHHBB', idlen, cmt, itype, cmidx, cmlen, cms, 0, 0, w, h, bpp, desc)
    pel = max(bpp // 8, 1)
    if base == 1:
        pix = bytes(rng.randrange(max(cmidx + cmlen, 1)) for _ in range(w * h))
    else:
        pix = bytes(rng.getrandbits(8) for _ in range(w * h * pel))
    body = rle_encode(rng, pix, pel) if rle else pix
    return hdr + bytes(rng.getrandbits(8) for _ in range(idlen)) + cmap + body + bytes(64)


def big_tga(rng):
    itype = rng.choice([1, 2, 3, 9, 10, 11])
    base = itype & 7
    bpp = 8 if base in (1, 3) else rng.choice([16, 24, 32])
    w, h = rng.choice([(4, 4), (8, 8), (8, 12), (16, 24), (5, 7), (16, 16), (32, 8), (12, 18), (4, 24)])
    cmt = 1 if base == 1 else 0
    cmlen = 16 if cmt else 0
    hdr = struct.pack('<BBBHHBHHHHBB', 0, cmt, itype, 0, cmlen, 24, 0, 0, w, h, bpp, rng.choice([0, 0x20]))
    cmap = bytes(rng.getrandbits(8) for _ in range(cmlen * 3))
    pel = bpp // 8
    if base == 1:
        pix = bytes(rng.randrange(cmlen) for _ in range(w * h))
    else:
        pix = bytes(rng.getrandbits(8) for _ in range(w * h * pel))
    body = rle_encode(rng, pix, pel) if itype >= 9 else pix
    return hdr + cmap + body + bytes(64)


def tga_case(side, case):
    data = make_tga(random.Random(1000 + case))
    e = M.Emu(side)
    e.wr(M.INPUT_LO, data)
    r = e.call(side.by_name[TGA], [M.INPUT_LO])
    return [r, e.heap(), e.trace, e.read_record()], ('image' if r['eax'] else 'rejected')


# ---------------------------------------------------------------------- surfaces
WRITE_FMTS = [20, 21, 22, 23, 24, 25, 26, 28, 30, 50, 51, 52, 60, 63]
OTHER_FMTS = [27, 29, 31, 32, 36, 64, 113, 114, 116, 0x31545844]
READ_FMTS = [21, 20, 22, 23, 25, 24, 26, 30, 31, 29, 27, 51, 50, 52, 28, 32, 60]


def upload_case(side, case):
    rng = random.Random(case)
    fmt_data = rng.choice([0, 1, 4, 5, 0, 1, 4, 5, 7])
    e = M.Emu(side)
    m = M.Model(e, seed=rng.getrandbits(16))
    m.install_d3dx()
    sf = rng.choice(WRITE_FMTS * 3 + OTHER_FMTS)
    sw, sh = rng.randint(1, 12), rng.randint(1, 9)
    surf = m.surface(sf, sw, sh)
    w, h = rng.randint(1, sw), rng.randint(1, sh)
    x, y = rng.randint(0, sw - w), rng.randint(0, sh - h)
    if rng.random() < 0.12:
        x += rng.choice([-1, 1, 3])
    if rng.random() < 0.08:
        y += rng.choice([-2, 1])
    stride = rng.choice([0, w, w, w + 3, max(w - 1, 0)])
    e.wr(M.INPUT_LO, bytes(rng.getrandbits(8) for _ in range(16 * 20 * 12)))
    r = e.call(e.g(UPLOAD), [surf, x, y, h, fmt_data, M.INPUT_LO], {'ecx': w, 'eax': stride})
    return [r, e.trace, m.pixels(), e.heap(), e.read_record()], 'upload/fmt%d' % fmt_data


def read_case(side, case, via):
    rng = random.Random(case)
    e = M.Emu(side)
    m = M.Model(e, seed=rng.getrandbits(16))
    sf = rng.choice(READ_FMTS)
    sw, sh = rng.randint(1, 12), rng.randint(1, 9)
    pfv = rng.choice(list(range(12)))
    pf, dt, out = M.INPUT_LO + 0x10000, M.INPUT_LO + 0x10010, M.INPUT_LO
    e.wr(out, b'\xee' * 0x8000)
    e.wr(pf, pfv)
    e.wr(dt, 0x77)
    m.install_globals()
    if via == 'screen':
        m.backbuffer = m.surface(sf, sw, sh, label='bb2')
        x, y = rng.randint(0, sw - 1), rng.randint(0, sh - 1)
        w, h = rng.randint(1, sw + 2), rng.randint(1, sh + 2) * rng.choice([1, -1])
        r = e.call(e.g(SCREEN), [x, y, w, h, out, pf if rng.random() < 0.9 else 0, dt])
    else:
        cube = rng.random() < 0.5
        tex = m.texture('cube' if cube else 'tex', sw, sh, 1, 0, sf, 1)
        t = e.malloc(0x60)
        e.wr(t + 0x48, 2 if cube else 0)
        td = e.malloc(0x28)
        e.wr(td, tex)
        e.wr(t + 0x4c, td)
        r = e.call(e.g(GETPIX), [out, 0, rng.randint(0, 5) if cube else 0, pf if rng.random() < 0.9 else 0, dt],
                   {'ecx': t})
    return [r, e.trace, e.rdb(out, 0x8000), e.rd(pf), e.rd(dt), m.pixels(), e.read_record()], via


# ---------------------------------------------------------------------- sTexture::Load / ctor
DFB = [4, 1, 1, 1, 4, 3, 16]


def load_inputs(case):
    rng = random.Random(case)
    p = {'df': rng.choice([2, 2, 2, 0, 0, 1, 4, 5, 3, 6, 6, 7]), 'type': rng.choice([0, 0, 0, 1, 2, 2]), 'flags': 0}
    for bit in (1, 4, 8, 0x20, 0x40, 0x80, 0x100):
        if rng.random() < 0.4:
            p['flags'] |= bit
    if rng.random() < 0.2:
        p['flags'] |= 0x104
    p['tf'] = rng.choice(list(range(0, 23)) + [12, 12, 30, 40]) | (0x40 if rng.random() < 0.25 else 0) | \
        (0x80 if rng.random() < 0.3 else 0)
    p['w'], p['h'] = rng.choice([(4, 4), (8, 8), (4, 6), (8, 12), (16, 24), (5, 7), (3, 3), (16, 16), (1, 1), (2, 8),
                                 (12, 12), (32, 16), (6, 9), (64, 4)])
    p['depth'] = 6 if p['type'] == 2 else (1 if p['type'] == 0 else rng.choice([1, 2, 3]))
    p['DepthBits'] = rng.choice([16, 24, 32])
    p['ColorBits'] = rng.choice([16, 32])
    p['StencilBits'] = rng.choice([0, 8])
    p['generic'] = rng.random() < 0.3
    p['automip'] = rng.random() < 0.5
    p['tex3d'] = rng.random() < 0.5
    p['pow2'] = rng.random() < 0.7
    p['maxdim'] = rng.choice([4, 8, 16, 256, 2048])
    p['crt'], p['maxani'] = rng.choice([(1.0, 1.0), (4.0, 8.0), (1.0, 8.0), (2.0, 1.0)])
    p['desk'] = rng.choice([22, 21, 23])
    p['bb'] = rng.choice([22, 21, 23])
    p['support'] = rng.choice([1.0, 0.8, 0.5, 0.2])
    p['seed'] = rng.getrandbits(16)
    p['rt'] = rng.random() < 0.5
    if p['df'] == 2:
        trng = random.Random(10000 + case)
        for _ in range(50):
            data = make_tga(trng)
            if data[2] in (1, 2, 3, 9, 10, 11) and data[16] in (8, 16, 24, 32):
                break
        p['data'] = big_tga(rng) if rng.random() < 0.6 else data
    else:
        n = p['w'] * p['h'] * max(p['depth'], 1) * DFB[min(p['df'], 6)] * 2 + 64
        raw = bytearray(rng.getrandbits(8) for _ in range(n))
        if p['df'] in (0, 4) and rng.random() < 0.5:            # colour-key hits
            for i in range(0, len(raw) - 4, 4):
                if rng.random() < 0.3:
                    raw[i:i + 3] = raw[0:3]
        p['data'] = bytes(raw)
    return p


class DataNames:
    def __init__(self, side):
        items = [(va, n) for n, va in side.by_name.items() if side.lo <= va < side.hi and not side.pe.is_code(va)]
        tab = M.find_bytes(side, TABLE_HEAD)
        if tab:
            items.append((tab, 'sTexture::Load::TexFormatTable'))
        items.sort()
        self.va = [v for v, _ in items]
        self.items = items

    def key(self, a):
        i = bisect.bisect_right(self.va, a) - 1
        return '%s+%#x' % (self.items[i][1], a - self.items[i][0]) if i >= 0 else hex(a)


FLAG_CASES = bool(os.environ.get('TEXMGR_EMU_FLAGS'))   # kfinal: flag/bool values the default cases keep fixed


def load_case(side, case, via_ctor=False, reach=None):
    p = load_inputs(case)
    e = M.Emu(side)
    e.track_image_writes()
    for sym in REACH if reach is not None else ():
        if sym in side.by_name:
            e.count_at(side.by_name[sym], sym.split('@')[0][1:], reach)

    def supported(usage, rtype, fmt):
        h = int(hashlib.sha256(b'%d/%d/%d/%d' % (p['seed'], usage, rtype, fmt)).hexdigest()[:4], 16)
        return p['support'] >= 1.0 or h < p['support'] * 65536
    m = M.Model(e, seed=p['seed'], supported=supported, backbuffer=(p['bb'], 64, 48))
    m.install_d3dx()
    m.install_globals(p['desk'])
    e.wr(e.g('?PresentParams@@3U_D3DPRESENT_PARAMETERS_@@A') + 8, p['bb'])
    for name, key in (('?DepthBits@sCamera@@2EA', 'DepthBits'), ('?ColorBits@sCamera@@2EA', 'ColorBits'),
                      ('?StencilBits@sCamera@@2EA', 'StencilBits'), ('?bGenericCompression@sTextureManager@@2_NA', 'generic'),
                      ('?bAutoMipMap@sTexture@@2_NA', 'automip'), ('?b3DTexAvailable@sTexture@@2_NA', 'tex3d'),
                      ('?bForcePow2@sTexture@@2_NA', 'pow2')):
        e.uc.mem_write(e.g(name), bytes([int(p[key])]))
    e.wr(e.g('?maxdimensions@sTexture@@2HA'), p['maxdim'])
    e.uc.mem_write(e.g('?CrtMaxAnisotropy@sTexture@@2MA'), struct.pack('<f', p['crt']))
    e.uc.mem_write(e.g('?MaxMaxAnisotropy@sTexture@@2MA'), struct.pack('<f', p['maxani']))
    if p['rt']:
        e.wr(e.g('?pRenderTargetSurface@@3PAUIDirect3DSurface9@@A'), m.surface(p['bb'], 64, 48, label='rtsurf'))
    e.img_writes.clear()
    e.uc.mem_write(M.INPUT_LO, p['data'])
    t = e.malloc(0x58)
    extra = []
    if via_ctor:
        e.stub_at(e.g(ACTMAT), 'ActivateMaterial',
                  lambda e_: (e_.trace.append(('ActivateMaterial', e_.arg(0), e_.arg(1) & 0xff)), 0)[1])
        glist = M.INPUT_LO + 0x300000
        e.wr(glist, 0)
        name = 0
        if p['seed'] & 1:
            name = M.INPUT_LO + 0x300100
            e.uc.mem_write(name, b'tex_%d\0' % p['seed'])
        # LTCG convention (both sides): this in ecx, TexType in eax, the other ten on the stack
        load = 0 if FLAG_CASES and case % 6 == 3 else 1      # kfinal: the ctor's `load` false too
        r = e.call(e.g(CTOR), [name, M.INPUT_LO, p['flags'], p['tf'], p['w'], p['h'], p['df'],
                               p['depth'] if p['type'] == 1 else 1, glist, load], {'ecx': t, 'eax': p['type']})
        vt = e.rd(t)
        e.wr(t, 0)                       # the vftable pointer is compared by name
        extra = [m.norm(vt), e.rd(glist) == t]
        r['eax'] = 0                     # void
    else:
        td = e.malloc(0x28)
        e.wr(td, struct.pack('<10I', 0, 0, 0, 1, 0, 1, 1, 1, 0x3f800000, 0))
        # kfinal (TEXMGR_EMU_FLAGS=1): also no pixels, and renderTarget already set
        pix = 0 if FLAG_CASES and case % 6 == 1 else M.INPUT_LO
        e.wr(t + 0x28, struct.pack('<6I', p['w'], p['h'], p['depth'], 0, p['flags'], pix))
        e.wr(t + 0x40, struct.pack('<4I', p['df'], p['tf'], p['type'], td))
        e.uc.mem_write(t + 0x50, b'\1\0' if FLAG_CASES and case % 6 == 2 else b'\0\0')
        r = e.call(e.g(LOAD), [], {'ecx': t, 'edi': t})      # LTCG: `this` in edi on both sides
        r['eax'] &= 0xff
    names = DataNames(side)
    imgw = sorted((names.key(a), v) for a, v in e.img_writes.items())
    return [r, e.trace, m.pixels(), e.heap(), imgw] + extra + [e.read_record()], 'df%d/t%d' % (p['df'], p['type'])


# ---------------------------------------------------------------------- driver
def compare(orig, new, kind, n, start=0, log=print, reach=None):
    """{'equal', 'different', 'not returned', 'classes'} over n cases of one kind."""
    res = {'equal': 0, 'different': 0, 'not returned': 0, 'classes': {}, 'examples': []}
    for case in range(start, start + n):
        if kind == 'tga':
            a, cls = tga_case(orig, case)
            b, _ = tga_case(new, case)
        elif kind == 'upload':
            a, cls = upload_case(orig, case)
            b, _ = upload_case(new, case)
        elif kind in ('screen', 'getpixels'):
            a, cls = read_case(orig, case, kind)
            b, _ = read_case(new, case, kind)
        else:
            a, cls = load_case(orig, case, kind == 'ctor')
            b, _ = load_case(new, case, kind == 'ctor', reach)
        if a[0]['outcome'] != 'return':
            res['not returned'] += 1
        # kread: the last element is the run's memory reads; compared by M.compare_reads (set of input reads,
        # image data by name + offset or content), only when both sides returned
        rda, rdb = a.pop(), b.pop()
        if a == b and a[0]['outcome'] == 'return':
            rdiff = M.compare_reads(orig, new, rda, rdb)
            if rdiff:
                a, b = a + [rdiff], b + [[]]
        if a == b:
            res['equal'] += 1
            res['classes'][cls] = res['classes'].get(cls, 0) + 1
        else:
            res['different'] += 1
            if len(res['examples']) < 3:
                part = next(i for i, (x, y) in enumerate(zip(a, b)) if x != y)
                res['examples'].append((case, part, str(a[part])[:300], str(b[part])[:300]))
    return res


def _original():
    import build_kernel
    return build_kernel.RECIPES['kernel']['original']


@unittest.skipUnless(HAVE_EMU and os.path.exists(LINK) and os.path.exists(_original()),
                     'unicorn/capstone, toolchain or original missing')
class TexmgrEmu(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import faulthandler
        cls.fh = faulthandler.is_enabled()
        faulthandler.disable()           # unicorn's internal first-chance exceptions (harmless noise)
        cls.out = relinktmp.mkdtemp('texmgr_emu_')
        env = dict(os.environ, SH3MATCH_TMP=os.path.join(cls.out, 'tmp'))
        cls.proc = subprocess.run([sys.executable, TOOL, cls.out, '--no-check', '--no-stability'], capture_output=True, text=True,
                                  env=env)
        cls.dll = os.path.join(cls.out, 'Kernel.dll')
        if os.path.exists(cls.dll):
            cls.orig = M.load_side('original', _original())
            cls.new = M.load_side('new', cls.dll)

    @classmethod
    def tearDownClass(cls):
        if cls.fh:
            import faulthandler
            faulthandler.enable()

    def check(self, kind, n, minimum):
        self.assertTrue(os.path.exists(self.dll), self.proc.stdout + self.proc.stderr)
        r = compare(self.orig, self.new, kind, n, log=lambda s: None)
        self.assertEqual(r['different'], 0, r['examples'])
        self.assertEqual(r['not returned'], 0, r)
        for cls, k in minimum.items():
            self.assertGreaterEqual(sum(v for c, v in r['classes'].items() if c.startswith(cls)), k, r['classes'])
        return r

    def test_tga(self):
        self.check('tga', 300, {'image': 150, 'rejected': 30})

    def test_surfaces(self):
        self.check('upload', 150, {'upload/fmt0': 10, 'upload/fmt1': 10, 'upload/fmt4': 10, 'upload/fmt5': 10})
        self.check('screen', 100, {'screen': 100})
        self.check('getpixels', 100, {'getpixels': 100})

    def test_load(self):
        reach = {}
        r = compare(self.orig, self.new, 'load', 300, reach=reach)
        self.assertEqual(r['different'], 0, r['examples'])
        self.assertEqual(r['not returned'], 0, r)
        for df in range(8):
            self.assertGreater(sum(v for c, v in r['classes'].items() if c.startswith('df%d/' % df)), 0, r['classes'])
        for f in ('UploadMipChain', 'FirstSupported', 'WriteSurface', 'gliReadTGA', 'ScaleImage', 'FindDepthFormat'):
            self.assertGreater(reach.get(f, 0), 0, reach)

    def test_ctor(self):
        self.check('ctor', 100, {'df2/': 10})

    def test_modified_copy_differs(self):
        """Our Load's colour-key mask `and r32, 0xffffff` changed to 0xfffffe (in memory, our side only)."""
        self.assertTrue(os.path.exists(self.dll), self.proc.stdout + self.proc.stderr)
        side = M.load_side('new', self.dll)
        va = side.by_name[LOAD]
        code = side.image_bytes[va - side.lo:va - side.lo + 0x1000]
        hits = [i for i in range(len(code) - 6) if code[i] == 0x81 and code[i + 1] & 0xf8 == 0xe0 and
                code[i + 2:i + 6] == b'\xff\xff\xff\x00']
        self.assertTrue(hits)
        bad = M.load_side('new', self.dll, mutate=[(LOAD, hits[0] + 2, b'\xfe')])
        r = compare(self.orig, bad, 'load', 200)
        self.assertGreater(r['different'], 0)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--dll', required=True)
    ap.add_argument('--original', default=None)
    for k, d in (('tga', 1500), ('surface', 600), ('load', 2000), ('ctor', 800)):
        ap.add_argument('--' + k, type=int, default=d)
    a = ap.parse_args(argv)
    orig = M.load_side('original', a.original or _original())
    new = M.load_side('new', a.dll)
    bad = 0
    for kind, n in (('tga', a.tga), ('upload', a.surface), ('screen', a.surface), ('getpixels', a.surface),
                    ('load', a.load), ('ctor', a.ctor)):
        reach = {}
        for k in M.READSTATS:
            M.READSTATS[k] = 0
        r = compare(orig, new, kind, n, reach=reach if kind in ('load', 'ctor') else None)
        bad += r['different']
        print('%-9s %5d cases: %d equal, %d different, %d not returned; %s%s; %s' % (
            kind, n, r['equal'], r['different'], r['not returned'],
            ' '.join('%s:%d' % kv for kv in sorted(r['classes'].items())),
            ('; reached ' + ' '.join('%s:%d' % kv for kv in sorted(reach.items()))) if reach else '',
            M.E.read_summary(M.READSTATS)))
        for ex in r['examples']:
            print('   case %d part %d\n     orig %s\n     new  %s' % ex)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
