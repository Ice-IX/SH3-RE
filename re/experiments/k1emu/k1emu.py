"""K1 driver (docs/dll-rebuild/K1.md): re/tools/emucheck.py with hand-made objects for the Kernel.cpp
key-framed controllers.

Overrides emucheck's generated page content with per-case structured blobs (the controller object, its
key buffers, frames, masks, sub-controllers and the target) and its inputs (ecx = the object, stack args
= key / t / data / size).  Out-of-line callees whose effect the function's result depends on run as
small x87 stand-ins (emucheck INTRINSICS): sKeyController::CreateKeys (always; fixed key buffers),
GetDefBezierTangents (--tangents: writes *in, returns a key difference) and QuatToMatrix (--quat2m:
copies the quaternion into the target).  sCamera::MaxColor is varied per case in both images.
Usage: python k1emu.py FUNCADDR --new OUR\\Kernel.dll [--cases N] [--seed S] [--fpcw CW] [--tangents]
       [--quat2m] [--record]
The original is used only through emucheck (a copy, single functions, in the emulator).
"""
import argparse
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
if '--follow-new' in sys.argv:
    # kfinal: k3emu's followed-callee support (it patches emucheck in place): a callee of OUR side that is
    # executed instead of stubbed (sTransform3DController::Action -> ActionComposeOriginal, ActionOrder.cpp)
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'k3emu'))
    import k3emu  # noqa: E402,F401
import emucheck as E  # noqa: E402

THIS = 0x20000000
DATA = 0x21000000
KEYT = 0x21100000
KEYV = 0x21200000
CACHE = 0x21300000
TGT = 0x22000000
AUX = 0x22100000
MASK = 0x22200000
SUB = 0x22300000      # sub-controllers
VT = 0x23000000       # fake vtable
FAKEFN = 0x23100000   # fake virtual functions (each 16 bytes apart)

F = lambda v: struct.pack('<f', v)
I = lambda v: struct.pack('<i', v)
U = lambda v: struct.pack('<I', v & 0xffffffff)


class Layout:
    def __init__(self):
        self.blobs = {}
        self.ecx = THIS
        self.args = []
        self.maxcolor = None

    def put(self, addr, data):
        self.blobs[addr] = bytes(data)


def rfloat(r, lo=-8.0, hi=8.0):
    return r.uniform(lo, hi)


def key_ctl(r, L, nkeys, vsize, flags=None, lastkey=None):
    """A sKeyController at THIS with nkeys keys of vsize floats each."""
    obj = bytearray(0x100)
    for i in range(0, 0x100, 4):
        struct.pack_into('<I', obj, i, E.pval(r))
    times = sorted(rfloat(r, 0, 10) for _ in range(nkeys))
    vals = [rfloat(r) for _ in range(nkeys * vsize)]
    L.put(KEYT, b''.join(F(t) for t in times))
    L.put(KEYV, b''.join(F(v) for v in vals))
    struct.pack_into('<I', obj, 0x2c, TGT)
    struct.pack_into('<i', obj, 0x48, lastkey if lastkey is not None else r.choice((-1, 0, 1, 2)))
    struct.pack_into('<i', obj, 0x4c, nkeys)
    struct.pack_into('<I', obj, 0x50, KEYT)
    struct.pack_into('<I', obj, 0x54, KEYV)
    obj[0x58] = flags if flags is not None else r.choice((0, 1, 2, 3, 0x80, 0x82, 0x81))
    obj[0x59] = r.randrange(256)
    return obj


def b_load(vsize_bytes, kind):
    def build(r, case):
        L = Layout()
        obj = bytearray(0x100)
        for i in range(0, 0x100, 4):
            struct.pack_into('<I', obj, i, E.pval(r))
        if r.random() < 0.9:
            struct.pack_into('<I', obj, 0x50, 0)
            struct.pack_into('<I', obj, 0x54, 0)
        elif r.random() < 0.5:
            struct.pack_into('<I', obj, 0x50, 0)
        else:
            struct.pack_into('<I', obj, 0x54, 0)
        L.put(THIS, obj)
        n = r.choice((0, 1, 2, 3, 5, 9))
        d = bytearray([r.randrange(256), r.randrange(256)]) + struct.pack('<H', n)
        if kind == 'float':
            for _ in range(n):
                d += F(rfloat(r, 0, 10)) + F(rfloat(r))
        elif kind == 'byte':
            for _ in range(n):
                d += F(rfloat(r, 0, 10)) + bytes([r.randrange(256)])
        elif kind == 'vector':
            for _ in range(n):
                d += F(rfloat(r, 0, 10)) + F(rfloat(r)) + F(rfloat(r)) + F(rfloat(r))
        elif kind == 'quat':
            for _ in range(n):
                q = [rfloat(r, -1, 1) for _ in range(4)]
                s = sum(x * x for x in q) ** 0.5 or 1.0
                if r.random() < 0.7:
                    q = [x / s for x in q]
                d += F(rfloat(r, 0, 10)) + b''.join(F(x) for x in q)
            struct.pack_into('<I', obj, 0x5c, r.choice((0, CACHE)))
            L.put(THIS, obj)
        elif kind == 'rgba':
            for _ in range(n):
                d += F(rfloat(r, 0, 10)) + U(r.getrandbits(32))
            L.maxcolor = r.choice((1.0, 255.0, 0.5))
        elif kind == 'farray':
            for _ in range(n):
                d += F(rfloat(r, 0, 10)) + struct.pack('<h', r.randrange(-40000, 40000) & 0xffff
                                                       if False else r.randrange(-32768, 32767))
            cnt, wid = r.randrange(0, 4), r.randrange(0, 6)
            d += I(cnt) + I(wid)
            nb = (wid + 4) * cnt * 2
            d += bytes(r.randrange(256) for _ in range(nb + 16))
            used = nb + (n + 2) * 6
            size = used + r.choice((-3, 0, 0, 1, 2, 5))
            L.args = [DATA, size & 0xffffffff]
            L.put(DATA, d)
            return L
        d += bytes(r.randrange(256) for _ in range(16))
        L.put(DATA, d)
        L.args = [DATA, r.randrange(0, 200)]
        return L
    return build


def unit_quat(r):
    q = [rfloat(r, -1, 1) for _ in range(4)]
    s = sum(x * x for x in q) ** 0.5 or 1.0
    return [x / s for x in q]


def b_compute(kind):
    def build(r, case):
        L = Layout()
        vs = {'float': 1, 'vector': 3, 'quat': 4, 'rgba': 4}[kind]
        n = r.choice((2, 3, 4, 6))
        obj = key_ctl(r, L, n, vs, flags=r.choice((0, 1, 2, 3, 0x82, 0x80, 0x42)))
        if kind == 'quat':
            qs = []
            for i in range(n):
                q = unit_quat(r)
                if i and r.random() < 0.3:     # nearly equal neighbour: the lerp branch
                    q = [a + rfloat(r, -1e-4, 1e-4) for a in qs[-1]]
                qs.append(q)
            L.put(KEYV, b''.join(F(x) for q in qs for x in q))
            cache = []
            for i in range(n - 1):
                cache += [rfloat(r, -3, 3), rfloat(r, 0, 3), rfloat(r, -3, 3), r.choice((0.0, 1.0, 0.0))]
            L.put(CACHE, b''.join(F(x) for x in cache))
            struct.pack_into('<I', obj, 0x5c, CACHE)
        L.put(THIS, obj)
        L.args = [r.randrange(0, n - 1), struct.unpack('<I', F(r.uniform(0, 1)))[0]]
        return L
    return build


def b_initcache(r, case):
    L = Layout()
    n = r.choice((2, 3, 5))
    obj = key_ctl(r, L, n, 4)
    qs = []
    for i in range(n):
        q = unit_quat(r)
        c = r.random()
        if i and c < 0.25:
            q = [a + rfloat(r, -1e-6, 1e-6) for a in qs[-1]]
        elif i and c < 0.4:
            q = [-a for a in qs[-1]]
        qs.append(q)
    L.put(KEYV, b''.join(F(x) for q in qs for x in q))
    struct.pack_into('<I', obj, 0x5c, CACHE)
    L.put(THIS, obj)
    L.args = [r.randrange(0, n - 1)]
    return L


def b_farray_compute(r, case, reset=False):
    L = Layout()
    n = r.choice((2, 3, 4))
    obj = key_ctl(r, L, n, 1)
    frames = r.randrange(1, 4)
    wid = r.randrange(0, 12)
    L.put(KEYV, b''.join(struct.pack('<H', r.randrange(frames)) for _ in range(n + 2)))
    fr = b''
    for _ in range(frames):
        fr += F(rfloat(r, -2, 2)) + F(rfloat(r)) + b''.join(struct.pack('<h', r.randrange(-32768, 32767))
                                                              for _ in range(wid))
    L.put(AUX, fr)
    mask = 0
    if r.random() < 0.5:
        # mask bytes with exactly enough set bits in total (plus trailing ones) so the loops end
        bits, out = 0, bytearray()
        while bits < wid:
            if _cur.get('zeromask') and r.random() < 0.3:
                b = 0                   # --zeromask (kfinal): empty mask bytes (the inner loops' skip path)
            else:
                b = r.randrange(1, 256)
            out.append(b)
            bits += bin(b).count('1')
        out += bytes(r.randrange(256) for _ in range(4))
        L.put(MASK, out)
        mask = MASK
    struct.pack_into('<I', obj, 0x5c, AUX)
    struct.pack_into('<I', obj, 0x60, mask)
    struct.pack_into('<i', obj, 0x64, wid)
    struct.pack_into('<i', obj, 0x68, frames)
    key = r.randrange(0, n - 1)
    if r.random() < 0.3:
        struct.pack_into('<i', obj, 0x48, key)
    if reset:
        obj[0x58] = r.choice((0x80, 0x81, 0x80, 0, 1, 0x82))
        struct.pack_into('<I', obj, 0, VT)
        L.put(VT, b''.join(U(FAKEFN + 16 * i) for i in range(20)))
        tv = [rfloat(r) for _ in range(8 * 16)]
        if r.random() < 0.15:
            tv = [1.5] * len(tv)        # hi == lo: division by zero (inf), as the original
        L.put(TGT, b''.join(F(x) for x in tv))
    else:
        obj[0x58] = r.choice((0, 1, 2, 3, 0x80, 0x81))
    L.put(THIS, obj)
    L.args = [key, struct.unpack('<I', F(r.uniform(0, 1)))[0]]
    if reset:
        L.args = []
    return L


def b_action(r, case):
    L = Layout()
    obj = bytearray(0x100)
    for i in range(0, 0x100, 4):
        struct.pack_into('<I', obj, i, E.pval(r))
    struct.pack_into('<I', obj, 0, VT)
    L.put(VT, b''.join(U(FAKEFN + 16 * i) for i in range(20)))
    nsub = r.choice((0, 1, 2, 3))
    subs = []
    for k in range(nsub):
        s = bytearray(0x60)
        for i in range(0, 0x60, 4):
            struct.pack_into('<I', s, i, E.pval(r))
        struct.pack_into('<I', s, 0, VT)
        struct.pack_into('<I', s, 4, SUB + 0x100 * (k + 1) if k + 1 < nsub else 0)
        s[0x3c] = r.choice((0, 1))
        struct.pack_into('<i', s, 0x4c, r.randrange(1, 4))
        struct.pack_into('<I', s, 0x50, KEYT + 0x40 * k)
        subs.append(s)
        L.put(SUB + 0x100 * k, s)
    L.put(KEYT, b''.join(F(rfloat(r, 0, 10)) for _ in range(0x40 * 4)))
    struct.pack_into('<I', obj, 0x24, SUB if nsub else 0)
    struct.pack_into('<f', obj, 0xf8, r.choice((-1.0, -1.0, 2.5)))
    struct.pack_into('<I', obj, 0x2c, TGT)
    struct.pack_into('<I', obj, 0x34, r.choice((0, AUX)))
    struct.pack_into('<I', obj, 0x38, r.choice((0, AUX + 0x10, AUX + 0x20)))
    L.put(AUX, bytes([0] * 0x10 + [1] * 0x10 + [0] * 0x10))
    obj[0x3c] = r.choice((0, 1))
    # tr = +0x5c Transform3D (0x34 bytes): floats, flag byte at its end
    for i in range(0x5c, 0xf8, 4):
        struct.pack_into('<f', obj, i, rfloat(r, -2, 2))
    # tr.flag: Transform3D layout m[3][3], t[3], flag -> +0x5c + 0x30
    obj[0x5c + 0x30] = r.choice((0, 1))
    L.put(THIS, obj)
    L.put(TGT, b''.join(F(rfloat(r, -2, 2)) for _ in range(16)))
    L.args = [struct.unpack('<I', F(r.uniform(-1, 1)))[0]]
    return L


BUILDERS = {
    0x100048e0: b_load(4, 'float'),
    0x10004a50: b_load(1, 'byte'),
    0x10004b00: b_load(12, 'vector'),
    0x10004dc0: b_load(16, 'quat'),
    0x10004fe0: b_load(16, 'rgba'),
    0x10005710: b_load(2, 'farray'),
    0x10004950: b_compute('float'),
    0x10004b80: b_compute('vector'),
    0x10004ea0: b_compute('quat'),
    0x100050d0: b_compute('rgba'),
    0x10004ce0: b_initcache,
    0x10005860: lambda r, c: b_farray_compute(r, c),
    0x10005ab0: lambda r, c: b_farray_compute(r, c, reset=True),
    0x10005310: b_action,
}

_cache = {}
_cur = {'build': None, 'seed': 1}
_orig_page = E.page_content
_orig_emulate = E.emulate


def layout(case):
    key = (_cur['seed'], case)
    if key not in _cache:
        r = random.Random(0x4b31 * 1000 + _cur['seed'] * 100003 + case)
        _cache[key] = _cur['build'](r, case)
    return _cache[key]


def page_content(seed, case, page, fill):
    out = bytearray(_orig_page(seed, case, page, fill))
    for addr, blob in layout(case).blobs.items():
        lo, hi = max(addr, page), min(addr + len(blob), page + E.PAGE)
        if lo < hi:
            out[lo - page:hi - page] = blob[lo - addr:hi - addr]
    return bytes(out)


def make_inputs(seed, case, args_spec, ecx_spec):
    regs, args = _orig_make(seed, case, args_spec, ecx_spec)
    L = layout(case)
    regs['ecx'] = L.ecx
    for i, a in enumerate(L.args):
        args[i] = a
    return regs, args


_orig_make = E.make_inputs


def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
    L = layout(case)
    if L.maxcolor is not None:
        va = side.by_name['?MaxColor@sCamera@@2MA']
        if not hasattr(side, '_img0'):
            side._img0 = side.image_bytes
        b = bytearray(side._img0)
        struct.pack_into('<f', b, va - side.lo, L.maxcolor)
        side.image_bytes = bytes(b)
    return _orig_emulate(side, fn_va, fn_end, regs, args, seed, case, opts)


NEWT, NEWV = 0x24000000, 0x24100000
# sKeyController::CreateKeys (MATCH) as an x86 intrinsic: keyCount = count, keyTimes / keyValues = two
# fixed buffers (stand-ins for the two new[]), priority = data[0], flags = data[1]; edx preserved
CREATEKEYS = bytes.fromhex('8B442404' '89414C' 'C74150' + struct.pack('<I', NEWT).hex() +
                           'C74154' + struct.pack('<I', NEWV).hex() +
                           '52' '8B44240C' '8A10' '885159' '8A5001' '885158' '5A' 'C20C00')


# GetDefBezierTangents(v, n, stride, i, in) stand-in (cdecl): q = v + stride*i; *in = q[0] + (q[stride] - q[0]);
# returns q[stride] - q[0] (both vary with the keys, so m0 and m1 are exercised)
TANGENTS = bytes.fromhex('8B442404' '8B4C240C' '0FAF4C2410' '8D0488' '8B4C240C' 'D90488' 'D820'
                         '8B542414' 'D900' 'D8C1' 'D91A' 'C3')


# QuatToMatrix(Quat &q, float (&m)[3][3]) stand-in (cdecl): copies q's four floats to m (so the quaternion a
# caller builds on its stack reaches compared memory)
QUAT2M = bytes.fromhex('8B442404' '8B542408' '8B08890A' '8B4804894A04' '8B4808894A08' '8B480C894A0C' 'C3')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('func')
    ap.add_argument('--cases', type=int, default=200)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--new', required=True, help='our build_kernel.py OUT\\Kernel.dll (its .map next to it)')
    ap.add_argument('--ftol', type=float, default=0.0)
    ap.add_argument('--pop', action='append', default=[])
    ap.add_argument('--record', action='store_true')
    ap.add_argument('--tangents', action='store_true', help='execute a GetDefBezierTangents stand-in')
    ap.add_argument('--quat2m', action='store_true', help='execute a QuatToMatrix stand-in')
    ap.add_argument('--fpcw', type=lambda s: int(s, 0), default=0x027f)
    ap.add_argument('--zeromask', action='store_true', help='float-array masks with empty bytes (kfinal)')
    ap.add_argument('--follow-new', action='append', default=[], metavar='SYM',
                    help='our-side callee (map symbol) executed instead of stubbed (kfinal)')
    a = ap.parse_args()
    if a.follow_new:
        _find = E.find_function

        def find_function(func, orig, new, image):
            r = _find(func, orig, new, image)
            for sym in a.follow_new:
                va = new.by_name[sym]
                E.FOLLOW.setdefault(new.label, []).append((va, new.extent(va)))
                print('  following (ours only) %s at 0x%08x' % (sym, va))
            return r
        E.find_function = find_function
    if a.quat2m:
        E.INTRINSICS['?QuatToMatrix@@YAXAAUQuat@@AAY122M@Z'] = QUAT2M
    if a.tangents:
        E.INTRINSICS['?GetDefBezierTangents@@YAMPAMHHH0@Z'] = TANGENTS
    fva = int(a.func, 16)
    _cur['build'] = BUILDERS[fva]
    _cur['seed'] = a.seed
    _cur['zeromask'] = a.zeromask
    E.page_content = page_content
    E.make_inputs = make_inputs
    E.emulate = emulate
    E.INTRINSICS['?CreateKeys@sKeyController@@QAEXHPADH@Z'] = CREATEKEYS
    pops = {}
    for p in a.pop:
        k, v = p.split('=')
        pops[int(k, 0)] = int(v, 0)
    for i in range(20):
        pops.setdefault(FAKEFN + 16 * i, {9: 4, 11: 0, 14: 8}.get(i, 0))
    import build_kernel
    orig = build_kernel.RECIPES['kernel']['original']
    res = E.run(a.func, a.new, orig, cases=a.cases, seed=a.seed, ftol=a.ftol, pops=pops, fpcw=a.fpcw)
    if a.record and res['ok']:
        extra = [n for n, on in (('CreateKeys', True), ('GetDefBezierTangents', a.tangents),
                                 ('QuatToMatrix', a.quat2m)) if on]
        print(E.record('kernel', res, 'K1 driver: hand-made controller, keys and target; x87 stand-ins for %s; '
                                      'fpcw 0x%x' % (', '.join(extra), a.fpcw)))
    sys.exit(0 if res['ok'] else 1)


if __name__ == '__main__':
    main()
