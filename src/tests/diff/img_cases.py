r"""img_cases.py: the image-side cases of the differential-function harness (run_diff.py; STAGE3A_WORKPLAN 6.3).

Each case calls one function of a game image by address (imgdrv.cpp): Kernel.dll's exported math, EnvSim.act's
time / sun / moon / star functions, GlobalWind::SetWind and the iterated SEnvMgr::UpdateTime, SH3Sim.act's TDC
(wpn_SubTorpedoSys::SolveTDC, the firing solution).  Inputs are made here from a seeded random.Random (both runs read
the same cases.bin); a case names its outputs: (name, kind, where), kind f (float, ulp), d (double, ulp),
i (int, equal), b (bool: low byte, equal), x (raw dword, equal); where ('eax',) ('st0f',) ('st0d',)
('buf', i, off) ('dump', j, off).  Every case also has the discrete outputs fault, control word after the call
and the x87 stack top after it (equal).
"""
import os
import random
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CW64 = 0x037f           # the game's DoFrame: _controlfp(_PC_64, _MCW_PC), round to nearest, all masked
MAP_LINE = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{16}|[0-9a-fA-F]{8})\b')   # (x64: 16 digits)


def read_map(path):
    """{decorated name: RVA} of a link .map (Publics by Value and Static symbols)."""
    base, out = 0x10000000, {}
    for line in open(path, errors='replace'):
        if 'Preferred load address is' in line:
            base = int(line.split()[-1], 16)
            continue
        m = MAP_LINE.match(line)
        if m:
            va = int(m.group(2), 16)
            if va >= base:
                out.setdefault(m.group(1), va - base)
    return out


def f2u(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def d2u(x):
    return struct.unpack('<Q', struct.pack('<d', x))[0]


class Case:
    def __init__(self, func, sym, conv='c', ret='eax', cw=CW64, repeat=0, every=1):
        self.func, self.sym, self.conv, self.ret, self.cw = func, sym, conv, ret, cw
        self.repeat, self.every = repeat, every
        self.bufs, self.fixes, self.this, self.args, self.pokes, self.dumps = [], [], 0xff, [], [], []
        self.outputs, self.inputs = [], []      # inputs: (name, value) for the reports
        self.hi_args = set()                    # the high dwords of dbl() arguments

    def buf(self, data):
        self.bufs.append(bytes(data))
        return len(self.bufs) - 1

    def fix(self, b, off, tb, toff=0):
        self.fixes.append((b, off, tb, toff))

    def dword(self, v):
        self.args.append((0, v & 0xffffffff, 0))

    def fl(self, x):
        self.dword(f2u(x))

    def dbl(self, x):
        u = d2u(x)
        self.dword(u & 0xffffffff)
        self.dword(u >> 32)
        self.hi_args.add(len(self.args) - 1)    # (encode(x64=True): kind 3, joined to the low dword in one slot)

    def ptr(self, b, off=0):
        self.args.append((1, b, off))

    def null(self):
        self.args.append((2, 0, 0))

    def poke(self, sym, data):
        self.pokes.append((sym, bytes(data)))

    def dump(self, sym, size):
        self.dumps.append((sym, size))
        return len(self.dumps) - 1

    def out(self, name, kind, *where):
        self.outputs.append((name, kind, where))

    def records(self):
        rep = self.repeat or 1
        return sum(1 for k in range(rep) if k % self.every == self.every - 1 or k == rep - 1)

    def encode(self, x64=False):
        s = self.sym.encode('ascii')
        b = struct.pack('<H', len(s)) + s
        b += struct.pack('<BBHII', {'c': 0, 't': 1, 's': 2}[self.conv], 1 if self.ret == 'st0' else 0, self.cw,
                         self.repeat, self.every)
        b += struct.pack('<B', len(self.bufs)) + b''.join(struct.pack('<I', len(x)) + x for x in self.bufs)
        b += struct.pack('<B', len(self.fixes)) + b''.join(struct.pack('<BIBI', *f) for f in self.fixes)
        b += struct.pack('<B', self.this)
        args = [(3,) + a[1:] if x64 and i in self.hi_args else a for i, a in enumerate(self.args)]
        b += struct.pack('<B', len(args)) + b''.join(struct.pack('<BII', *a) for a in args)
        b += struct.pack('<B', len(self.pokes))
        for sym, data in self.pokes:
            t = sym.encode('ascii')
            b += struct.pack('<H', len(t)) + t + struct.pack('<I', len(data)) + data
        b += struct.pack('<B', len(self.dumps))
        for sym, size in self.dumps:
            t = sym.encode('ascii')
            b += struct.pack('<H', len(t)) + t + struct.pack('<I', size)
        return b

    def symbols(self):
        return [self.sym] + [p[0] for p in self.pokes] + [d[0] for d in self.dumps]


def encode_all(cases, x64=False):
    """cases.bin; x64: for the x64 imgdrv (run_diff_x64.py), a double argument's high dword marked (kind 3)"""
    return b'SH3C' + struct.pack('<I', len(cases)) + b''.join(c.encode(x64) for c in cases)


REC = struct.Struct('<IIIQHHI')


def decode(cases, data):
    """[(case, [record, ...])], record = [(name, kind, value bits)] incl. the discrete call outputs (a name can
    repeat: StarPositions' 500 stars)"""
    pos, out = 0, []
    for c in cases:
        recs = []
        for _ in range(c.records()):
            eax, edx, f, d, cw, sw, fault = REC.unpack_from(data, pos)
            pos += REC.size
            bufs = []
            for x in c.bufs:
                bufs.append(data[pos:pos + len(x)])
                pos += len(x)
            dumps = []
            for _, size in c.dumps:
                dumps.append(data[pos:pos + size])
                pos += size
            r = [('fault', 'x', fault), ('cw after', 'x', cw), ('x87 top after', 'x', (sw >> 11) & 7)]
            for name, kind, where in c.outputs:
                if where[0] == 'eax':
                    raw = eax
                elif where[0] == 'st0f':
                    raw = f
                elif where[0] == 'st0d':
                    raw = d
                else:
                    src = bufs[where[1]] if where[0] == 'buf' else dumps[where[1]]
                    raw = struct.unpack_from('<Q' if kind == 'd' else '<I', src, where[2])[0]
                if kind == 'b':
                    raw &= 0xff
                r.append((name, kind, raw))
            recs.append(r)
        out.append((c, recs))
    if pos != len(data):
        raise SystemExit('imgdrv output: %d bytes left over (expected %d)' % (len(data) - pos, pos))
    return out


# ------------------------------------------------------------------ input helpers
def sfloat(rng, lo=0.125, hi=8.0):
    """a float of magnitude in [lo, hi), random sign (the K7 distribution)"""
    v = rng.uniform(lo, hi) * rng.choice((-1, 1))
    return struct.unpack('<f', struct.pack('<f', v))[0]


def floats_buf(rng, n=64, lo=0.125, hi=8.0):
    return struct.pack('<%df' % n, *[sfloat(rng, lo, hi) for _ in range(n)])


def ret_kind(sym):
    """the return type code of a decorated name (YA / QAE / SA / UAE ...) -> eax / st0 and the output kind"""
    m = re.match(r'\?[^@]+@(?:[^@]+@)*@(?:YA|QAE|SA|UAE|QBE|SG|YG|AAE|IAE|QEAA|UEAA|QEBA|AEAA|IEAA)(_N|[A-Z])', sym)
    code = m.group(1) if m else 'H'
    if code == 'M':
        return 'st0', 'f'
    if code == 'N':
        return 'st0', 'd'
    if code == 'X':
        return 'eax', None
    if code == '_N':
        return 'eax', 'b'
    return 'eax', 'x'


# ------------------------------------------------------------------ Kernel.dll: the exported math
# name -> (decorated-name prefix, this?, argument specs); b = 256-byte float buffer (pointer at +64),
# b? = buffer or null, f = float +-[0.125, 8), B = bool, i:LO:HI, x = dword, h = word, a = angle (+-7 rad)
KERNEL = {
    'MatrixTranspose': ('?MatrixTranspose@@', False, ['b']),
    'MatrixProduct': ('?MatrixProduct@@', False, ['b', 'b', 'b']),
    'MatrixProductWithTranspose': ('?MatrixProductWithTranspose@@', False, ['b', 'b', 'b']),
    'VectorInverseRotate': ('?VectorInverseRotate@@', False, ['b', 'b', 'b']),
    'VectorInverseTransform': ('?VectorInverseTransform@@', False, ['b', 'b', 'b']),
    'GetMatrix': ('?GetMatrix@@', False, ['b', 'b', 'b', 'i:0:3']),
    'VectorialProduct': ('?VectorialProduct@@', False, ['b', 'b', 'b']),
    'Normalize': ('?Normalize@@', False, ['b', 'b']),
    'FastNormalize': ('?FastNormalize@@', False, ['b', 'b']),
    'GetNormalVector': ('?GetNormalVector@@', False, ['b', 'b']),
    'ColorToVector': ('?ColorToVector@@', False, ['x', 'b', 'B']),
    'ColorToQuat': ('?ColorToQuat@@', False, ['x', 'b', 'B']),
    'QuatToColor': ('?QuatToColor@@', False, ['b']),
    'PointInsideTriangleQuad': ('?PointInsideTriangleQuad@@', False, ['b', 'b', 'b', 'b', 'b', 'b?']),
    'PointInsideExtendedTriangleQuad': ('?PointInsideExtendedTriangleQuad@@', False,
                                        ['b', 'b', 'b', 'b', 'b', 'f', 'b?']),
    'PointInsideEqPolygon': ('?PointInsideEqPolygon@@', False, ['b', 'i:0:5', 'b', 'f']),
    'PointInsideEqPolyhedron': ('?PointInsideEqPolyhedron@@', False, ['b', 'i:0:4', 'b', 'f']),
    'PointProjectionOnLine': ('?PointProjectionOnLine@@', False, ['b', 'b', 'b', 'B']),
    'GetReflexionTransform': ('?GetReflexionTransform@@', False, ['b', 'b']),
    'Reflect': ('?Reflect@@', False, ['b', 'b', 'b']),
    'GetLineFrom2Points': ('?GetLineFrom2Points@@', False, ['b', 'b', 'b']),
    'ComputeFaceNormal': ('?ComputeFaceNormal@@', False, ['b', 'b', 'b', 'b', 'B']),
    'QuatToMatrix': ('?QuatToMatrix@@', False, ['b', 'b']),
    'QuatToVersorAngle': ('?QuatToVersorAngle@@', False, ['b', 'b']),
    'VersorAngleToQuat': ('?VersorAngleToQuat@@', False, ['b', 'b']),
    'QuatProduct': ('?QuatProduct@@', False, ['b', 'b', 'b']),
    'MatrixToQuat': ('?MatrixToQuat@@', False, ['b', 'b']),
    'GetBezierCoefs': ('?GetBezierCoefs@@', False, ['b', 'f', 'f', 'f', 'f']),
    'GetDefBezierTangents': ('?GetDefBezierTangents@@', False, ['b', 'i:1:5', 'i:1:3', 'i:0:4', 'b']),
    'fastsin': ('?fastsin@@', False, ['a']),
    'fastcos': ('?fastcos@@', False, ['a']),
    'dwrev': ('?dwrev@@', False, ['x']),
    'wrev': ('?wrev@@', False, ['h']),
    'Transform3D::Init': ('?Init@Transform3D@@', True, ['B', 'B']),
    'Transform3D::Rotate': ('?Rotate@Transform3D@@', True, ['i:0:3', 'a', 'i:0:1']),
    'Transform3D::ToRadAngles': ('?ToRadAngles@Transform3D@@', True, ['b', 'i:0:5']),
    'Transform3D::SetRotation': ('?SetRotation@Transform3D@@', True, ['a', 'a', 'a', 'i:0:5']),
    'Transform3D::Inverse': ('?Inverse@Transform3D@@', True, ['b']),
    'sBiCubicEvaluator::SetTriangle': ('?SetTriangle@sBiCubicEvaluator@@', True, ['b'] * 6),
    'sBiCubicEvaluator::EvalY': ('?EvalY@sBiCubicEvaluator@@', True, ['f', 'f', 'b?', 'b?']),
}
BUF, OFS = 256, 64


def find_symbol(prefix, names):
    hits = sorted(n for n in names if n.startswith(prefix))
    if len(hits) != 1:
        raise SystemExit('symbol for %s: %r' % (prefix, hits))
    return hits[0]


def kernel_cases(names, n, seed):
    rng = random.Random(seed * 7919 + 1)
    cases = []
    for func, (prefix, this, specs) in KERNEL.items():
        sym = 'Kernel!' + find_symbol(prefix, names)
        ret, rkind = ret_kind(sym.split('!', 1)[1])
        for k in range(n):
            c = Case(func, sym, 't' if this else 'c', ret)
            if this:
                c.this = c.buf(floats_buf(rng))     # (the member's object at the buffer's start)
                c.out_buf_all = True
            for s in specs:
                if s in ('b', 'b?'):
                    if s == 'b?' and rng.random() < 0.3:
                        c.null()
                    else:
                        c.ptr(c.buf(floats_buf(rng)), OFS)
                elif s == 'f':
                    c.fl(sfloat(rng))
                elif s == 'a':
                    c.fl(struct.unpack('<f', struct.pack('<f', rng.uniform(-7.0, 7.0)))[0])
                elif s == 'B':
                    c.dword(rng.randint(0, 1))
                elif s == 'x':
                    c.dword(rng.getrandbits(32))
                elif s == 'h':
                    c.dword(rng.getrandbits(16))
                else:
                    lo, hi = map(int, s.split(':')[1:])
                    c.dword(rng.randint(lo, hi))
            if rkind:
                c.out('ret', rkind, 'st0f' if rkind == 'f' else ('st0d' if rkind == 'd' else 'eax'))
            for bi, data in enumerate(c.bufs):
                for off in range(0, len(data), 4):
                    c.out('buf%d+%d' % (bi, off), 'f', 'buf', bi, off)
            cases.append(c)
    # Random32 after RandomSeed (global state: the seed case runs first, then 1000 draws in one case)
    for s in (0, 1, 12345, 0xdeadbeef):
        c = Case('RandomSeed+Random32', 'Kernel!' + find_symbol('?RandomSeed@@', names))
        c.dword(s)
        cases.append(c)
        c = Case('RandomSeed+Random32', 'Kernel!' + find_symbol('?Random32@@', names), repeat=1000)
        c.out('ret', 'x', 'eax')
        cases.append(c)
    return cases


# ------------------------------------------------------------------ EnvSim.act
def env_date(rng, edge=False):
    if edge:
        y = rng.choice((1582, 1583, 1600, 1900, 1938, 1939, 1940, 1944, 1945, 2000))
    else:
        y = rng.randint(1938, 1946)
    m = rng.randint(1, 12)
    d = rng.randint(1, 31 if edge else 28)
    return [y, m, d, rng.randint(0, 23), rng.randint(0, 59), rng.randint(0, 59), rng.randint(-12, 12)]


def date_buf(v):
    return struct.pack('<7i', *v)


def date_outputs(c, b, prefix='date'):
    for i, n in enumerate(('year', 'month', 'day', 'hour', 'minute', 'second', 'zone')):
        c.out('%s.%s' % (prefix, n), 'i', 'buf', b, 4 * i)


def rnd_f(rng, lo, hi):
    return struct.unpack('<f', struct.pack('<f', rng.uniform(lo, hi)))[0]


def envsim_cases(names, n, seed, steps):
    rng = random.Random(seed * 7919 + 2)
    E = lambda prefix: 'EnvSim!' + find_symbol(prefix, names)   # noqa: E731
    cases = []
    for k in range(n):
        edge = k % 8 == 7
        dv = env_date(rng, edge)
        T = rng.uniform(-0.7, 0.5)          # Julian centuries from J2000: 1930 .. 2050
        lon, lat = rnd_f(rng, -3.1, 3.1), rnd_f(rng, -1.5, 1.5)
        # EnvDate members (thiscall)
        c = Case('EnvDate::JulianDay', E('?JulianDay@EnvDate@@'), 't', 'st0')
        c.this = c.buf(date_buf(dv))
        c.out('ret', 'd', 'st0d')
        cases.append(c)
        c = Case('DayFraction', E('?DayFraction@@'), 'c', 'st0')
        c.ptr(c.buf(date_buf(dv)))
        c.out('ret', 'd', 'st0d')
        cases.append(c)
        for nm, arg in (('SetTime', 'f'), ('SetZoneFromLongitude', 'lon'), ('SetZone', 'zone'),
                        ('MoveToLongitude', 'lon'), ('NextDay', None), ('PrevDay', None), ('GetTime', None)):
            sym = E('?%s@EnvDate@@' % nm)
            ret, rk = ret_kind(sym.split('!', 1)[1])
            c = Case('EnvDate::' + nm, sym, 't', ret)
            c.this = c.buf(date_buf(dv))
            if arg == 'f':
                c.fl(rnd_f(rng, -100.0, 90000.0))
            elif arg == 'lon':
                c.fl(rnd_f(rng, -3.3, 3.3))
            elif arg == 'zone':
                c.dword(rng.randint(-12, 12))
            if rk:
                c.out('ret', rk, 'st0f' if rk == 'f' else 'eax')
            date_outputs(c, c.this)
            cases.append(c)
        c = Case('GreenwichSiderealTime', E('?GreenwichSiderealTime@@'), 'c', 'st0')
        c.dbl(T)
        c.out('ret', 'd', 'st0d')
        cases.append(c)
        c = Case('DeltaT', E('?DeltaT@@'), 'c', 'st0')
        c.dbl(T)
        c.out('ret', 'd', 'st0d')
        cases.append(c)
        for nm in ('Nutation', 'MoonEquatorial'):
            c = Case(nm, E('?%s@@' % nm))
            c.dbl(T)
            b = c.buf(bytes(16))
            c.ptr(b, 0)
            c.ptr(b, 8)
            c.out('out0', 'd', 'buf', b, 0)
            c.out('out1', 'd', 'buf', b, 8)
            cases.append(c)
        c = Case('HorizontalCoords', E('?HorizontalCoords@@'))
        c.dbl(T)
        c.fl(lon)
        c.fl(lat)
        c.dbl(rng.uniform(-3.2, 3.2))
        c.dbl(rng.uniform(-1.4, 1.4))
        b = c.buf(bytes(8))
        c.ptr(b, 0)
        c.ptr(b, 4)
        c.out('az', 'f', 'buf', b, 0)
        c.out('alt', 'f', 'buf', b, 4)
        cases.append(c)
        for nm in ('SunHorizontal', 'MoonHorizontal'):
            c = Case(nm, E('?%s@@' % nm))
            c.fl(lon)
            c.fl(lat)
            c.ptr(c.buf(date_buf(dv)))
            b = c.buf(bytes(20))
            c.ptr(b, 0)
            c.ptr(b, 4)
            c.ptr(b, 8)
            c.out('ret', 'b', 'eax')
            c.out('alt', 'f', 'buf', b, 0)
            c.out('az', 'f', 'buf', b, 4)
            cases.append(c)
        c = Case('SphericalToCartesian', E('?SphericalToCartesian@@'))
        c.fl(rnd_f(rng, -7, 7))
        c.fl(rnd_f(rng, -1.6, 1.6))
        c.fl(rnd_f(rng, 1, 5000))
        b = c.buf(bytes(12))
        c.ptr(b)
        for i in range(3):
            c.out('out%d' % i, 'f', 'buf', b, 4 * i)
        cases.append(c)
        c = Case('SplitDate', E('?SplitDate@@'))
        c.dword(rng.randint(19380101, 19461231) if not edge else rng.randint(-99999999, 99999999))
        b = c.buf(bytes(12))
        for i in range(3):
            c.ptr(b, 4 * i)
            c.out('out%d' % i, 'i', 'buf', b, 4 * i)
        cases.append(c)
        c = Case('ColorToRGB', E('?ColorToRGB@@'))
        b = c.buf(bytes(12))
        c.ptr(b)
        c.dword(rng.getrandbits(32))
        for i in range(3):
            c.out('out%d' % i, 'f', 'buf', b, 4 * i)
        cases.append(c)
        c = Case('GlobalWind::SetWind', E('?SetWind@GlobalWind@@'))
        c.fl(rnd_f(rng, -10, 370))
        c.fl(rnd_f(rng, 0, 1.2))
        j = c.dump(E('?s_vWind@GlobalWind@@'), 12)
        for i in range(3):
            c.out('wind%d' % i, 'f', 'dump', j, 4 * i)
        cases.append(c)
        if k % 16 == 0:
            c = Case('StarPositions', E('?StarPositions@@'))
            c.fl(lon)
            c.fl(lat)
            c.ptr(c.buf(date_buf(dv)))
            c.fl(rnd_f(rng, 100, 5000))
            j = c.dump(E('?g_Stars@@'), 500 * 0x18)
            for s in range(500):
                for i in range(3):
                    c.out('star.pos%d' % i, 'f', 'dump', j, s * 0x18 + 12 + 4 * i)
            cases.append(c)
    # SEnvMgr::UpdateTime iterated at a fixed dt on a manager without camera / root (m_pCamera = m_pRoot = 0):
    # the time of day, the date, the sun and the moon (SunHorizontal / MoonHorizontal / DayFraction every
    # m_fUpdateTime seconds)
    for dt, upd, dv in ((0.01, 1.0, [1939, 9, 1, 4, 30, 0, 0]), (1.0, 10.0, [1941, 3, 15, 22, 0, 0, 0]),
                        (8.0, 60.0, [1943, 12, 30, 12, 0, 0, 0]), (1.0 / 30, 2.0, [1944, 6, 6, 0, 0, 0, 0])):
        mgr = bytearray(0x400)
        t0 = float(dv[3] * 3600 + dv[4] * 60 + dv[5])
        struct.pack_into('<f', mgr, 0x08, t0)
        struct.pack_into('<7i', mgr, 0x0c, *dv)
        struct.pack_into('<7i', mgr, 0x28, *dv)
        struct.pack_into('<ff', mgr, 0x70, -0.1745329, 0.8726646)     # 10 W, 50 N
        struct.pack_into('<ff', mgr, 0x78, upd, t0)
        struct.pack_into('<f', mgr, 0xc4, 2000.0)
        struct.pack_into('<f', mgr, 0xc8, 1800.0)
        struct.pack_into('<f', mgr, 0xd0, 1.0)
        struct.pack_into('<f', mgr, 0xd8, 10.0)
        c = Case('SEnvMgr::UpdateTime (dt %g)' % dt, E('?UpdateTime@SEnvMgr@@'), 't', 'eax',
                 repeat=steps, every=max(1, steps // 400))
        c.this = c.buf(mgr)
        c.fl(dt)
        c.iterated = True
        c.out('ret', 'b', 'eax')
        c.out('m_fTime', 'f', 'buf', 0, 0x08)
        date_outputs(c, 0, 'm_date')
        for off, nm in ((0x7c, 'm_fLastUpdate'), (0x80, 'sun alt'), (0x84, 'sun az'), (0x88, 'sunpos0'),
                        (0x8c, 'sunpos1'), (0x90, 'sunpos2'), (0xa0, 'moon alt'), (0xa4, 'moon az'),
                        (0xa8, 'moonpos0'), (0xac, 'moonpos1'), (0xb0, 'moonpos2'), (0xc0, 'm_fDayFraction')):
            c.out(nm, 'f', 'buf', 0, off)
        cases.append(c)
    return cases


# ------------------------------------------------------------------ SH3Sim.act: the TDC
def sh3sim_cases(names, n, seed):
    """wpn_SubTorpedoSys::SolveTDC (virtual, so the standard thiscall even under LTCG; SimTdcSolve itself gets a
    custom register convention): the firing solution of both sides from m_anTdcInBits (target bearing, range, course,
    speed), m_fTorpSpeed (torpedo speed), m_fEjectTime (eject time), m_anTdcOutBits[4..5] (the launch points) and the boat's own
    velocity (m_Link.m_pTarget + 0x2a0; m_Link at +0x58, m_pTarget at +0x84, checked in the disassembly)."""
    rng = random.Random(seed * 7919 + 3)
    sym = 'SH3Sim!' + find_symbol('?SolveTDC@wpn_SubTorpedoSys@@', names)
    cases = []
    for k in range(n):
        w = bytearray(0x150)
        tgt = bytearray(0x2b0)
        struct.pack_into('<4f', w, 0x10c, rnd_f(rng, -3.1416, 3.1416), rnd_f(rng, 200, 8000),
                         rnd_f(rng, -3.1416, 3.1416), rnd_f(rng, 0, 15))
        struct.pack_into('<ff', w, 0x11c, rng.choice((15.4499807, 22.6, 7.2, rnd_f(rng, 5, 25))), 4.0)
        struct.pack_into('<ff', w, 0x124 + 16, rnd_f(rng, 20, 35), rnd_f(rng, -35, -20))
        struct.pack_into('<f', w, 0x144, 1.2)
        struct.pack_into('<3f', tgt, 0x2a0, rnd_f(rng, -1, 1), 0.0, rnd_f(rng, -8, 8))
        c = Case('wpn_SubTorpedoSys::SolveTDC (TDC)', sym, 't')
        c.this = c.buf(w)
        tb = c.buf(tgt)
        c.fix(c.this, 0x84, tb)
        for i, nm in enumerate(('gyro bow', 'gyro stern', 'run time bow', 'run time stern')):
            c.out(nm, 'f', 'buf', c.this, 0x124 + 4 * i)
        cases.append(c)
    return cases

# ------------------------------------------------------------------ SH3Collisions.act (run_diff_x64.py only)
def sh3col_cases(names, n, seed):
    """SphereOverlap (X3 round 4, STAGE3C_WORKPLAN section 10): x86 returns r1 + r2 - sqrt in ST0 unrounded (two
    53-bit steps), x64 the same steps in double (x87float): the result compared as the double (st0d / xmm0), plus the
    contact point and normal.  Spheres of radius 0.1 .. 60 at most 100 apart (most of them overlapping); one case in
    eight has edge radii (0, -0, subnormal, 1e30)."""
    rng = random.Random(seed * 7919 + 5)
    sym = 'SH3Collisions!' + find_symbol('?SphereOverlap@@', names)
    edge = (0.0, -0.0, 1e-45, 1e-30, 1e30, 3.4e38)
    cases = []
    for k in range(n):
        c = Case('SphereOverlap', sym, 'c', 'st0')
        bufs = []
        for j in range(4):
            if j in (0, 2):
                v = [rnd_f(rng, -100, 100) for _ in range(3)]
            elif rng.random() < 0.125:
                v = [rng.choice(edge)]
            else:
                v = [rnd_f(rng, 0.1, 60)]
            bufs.append(c.buf(struct.pack('<%df' % len(v), *v)))
        pt, nm = c.buf(bytes(12)), c.buf(bytes(12))
        for b in bufs + [pt, nm]:
            c.ptr(b)
        c.out('ret', 'd', 'st0d')
        for i in range(3):
            c.out('point%d' % i, 'f', 'buf', pt, 4 * i)
            c.out('normal%d' % i, 'f', 'buf', nm, 4 * i)
        cases.append(c)
    return cases
