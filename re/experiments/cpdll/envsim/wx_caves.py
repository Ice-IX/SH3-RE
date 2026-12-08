r"""wx_caves.py OUR_ENVSIM.act [--seeds N] [--steps N] [--break KEY=VALUE]

The weather code of GWX's and OneAlex Extended 1.5.2's EnvSim.act (the patched bytes themselves, run in unicorn)
against our EnvSim.act's helpers (CPEnvSim.cpp) with the matching [Stiebler] FoggyStorms... parameter set, as
state machines over random weather sequences (the state blocks persist over a sequence on both sides):

  OneAlex timing  original 0x1000dc9e (H.sie's timer cave 0x1002401d, the period test, OneAlex's cave 0x10014a1b
                  with its stamp helper 0x10014b04) up to 0x1000e3d5 (no change) or 0x1000dccc (change, after the
                  timer store)  ==  CPEnvSim_WeatherCycle + (when a change is due) CPEnvSim_OneAlexRainFog
  OneAlex wind    original 0x1000ddbe (cave 0x10014aac) up to 0x1000dddd  ==  CPEnvSim_StieblerWind, variant 1
  GWX wind        original 0x1000ddbe (cave 0x10014a1b, stamp helper 0x10014ada) up to 0x1000dddd
                  ==  CPEnvSim_StieblerWind, variant 0 with the default numbers (72 hours, reset wind 3.0)

Compared after every step: the whole SEnvMgr block, the change flag, the state (count; OneAlex's last-change
stamp +0x0C against our lastChange +0x14; GWX: the first 0x11 bytes), the Random32 seed and the call count.
Random32 is Kernel.dll's own generator on both sides.  x87 control words 0x027f and 0x007f.
--break KEY=VALUE changes one of OUR parameters (negative control: the run must then report differences).
Only reads the three DLLs; runs nothing of the game.  Evidence: docs/community-patches/N3.md "Weather variants".
OUR_ENVSIM.act needs its EnvSim.map next to it (build.cmd: OUT\dlls\envsim\)."""
import os
import random
import re
import struct
import sys

import pefile
import unicorn as U
from unicorn import x86_const as X

ROOT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
GWX = os.path.join(ROOT_DIR, 'GWX', 'EnvSim.act')                               # read only
OA = os.path.join(ROOT_DIR, 'OneAlex Extended 1.5.2', 'EnvSim.act')            # read only
MGR, ROOT, OPTS, STACK, STUB, FRAME = 0x20000000, 0x20010000, 0x00a00000, 0x30000000, 0x31000000, 0x32000000
SEED, COUNT = STUB + 0x100, STUB + 0x104
HALT = STUB + 0x200
G_PSIM, EXE_RANDOM32 = 0x554a88, 0x51d57c
STATE_ORIG = 0x10014c00
OPT_OFF = {'variant': (0x41, 'B'), 'changeHours': (0x44, 'i'), 'minWind': (0x48, 'f'), 'polar': (0x4c, 'f'),
           'rainFogHours': (0x50, 'i'), 'resetWind': (0x54, 'f'), 'rainFogChanges': (0x58, 'i'),
           'calm': (0x5c, 'i'), 'reroll': (0x60, 'i')}
DEFAULTS = {'variant': 0, 'changeHours': 0, 'minWind': 3.0, 'polar': 7.5, 'rainFogHours': 72, 'resetWind': 3.0,
            'rainFogChanges': 2, 'calm': 3, 'reroll': 15}
ONEALEX = dict(DEFAULTS, variant=1, changeHours=18, minWind=0.0, polar=5.0)


def mapsyms(mp):
    out = {}
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


class Side:
    def __init__(self, path, fpcw):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        img = self.pe.get_memory_mapped_image()
        uc = self.uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(self.base, (len(img) + 0xfff) & ~0xfff)
        uc.mem_write(self.base, bytes(img))
        for a, n in ((MGR, 0x10000), (ROOT, 0x10000), (OPTS, 0x1000), (STACK, 0x20000), (STUB, 0x1000),
                     (FRAME, 0x1000), (0x554000, 0x1000), (0x51d000, 0x1000)):
            uc.mem_map(a, n)
        # Kernel.dll's Random32 (0x1000bbe0) with its seed at SEED, plus a call counter
        code = (b'\xff\x05' + struct.pack('<I', COUNT) + b'\xa1' + struct.pack('<I', SEED) +
                b'\x69\xc0\xed\xa3\xf8\x7f' + b'\x05\x31\x1d\xa0\x2a' + b'\xa3' + struct.pack('<I', SEED) + b'\xc3')
        uc.mem_write(STUB, code)
        uc.mem_write(HALT, b'\xf4')
        uc.mem_write(EXE_RANDOM32, struct.pack('<I', STUB))
        uc.mem_write(G_PSIM, struct.pack('<I', ROOT))
        for d in self.pe.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                if i.name and b'Random32' in i.name:
                    uc.mem_write(i.address, struct.pack('<I', STUB))
        self.fpcw = fpcw

    def w(self, a, fmt, *v):
        self.uc.mem_write(a, struct.pack('<' + fmt, *v))

    def r(self, a, fmt):
        return struct.unpack('<' + fmt, bytes(self.uc.mem_read(a, struct.calcsize('<' + fmt))))

    def reset_cpu(self):
        uc = self.uc
        for reg in (X.UC_X86_REG_EAX, X.UC_X86_REG_EBX, X.UC_X86_REG_ECX, X.UC_X86_REG_EDX, X.UC_X86_REG_EDI):
            uc.reg_write(reg, 0x5a5a5a5a)
        uc.reg_write(X.UC_X86_REG_ESI, MGR)
        uc.reg_write(X.UC_X86_REG_EBP, FRAME)
        uc.reg_write(X.UC_X86_REG_ESP, STACK + 0x10000)
        uc.reg_write(X.UC_X86_REG_EFLAGS, 0x202)
        uc.reg_write(X.UC_X86_REG_FPCW, self.fpcw)
        uc.reg_write(X.UC_X86_REG_FPSW, 0)
        uc.reg_write(X.UC_X86_REG_FPTAG, 0xffff)

    def run(self, start, stops):
        """Run from start until one of stops; returns the stop reached."""
        self.reset_cpu()
        uc = self.uc
        pc = start
        for _ in range(4000):
            uc.emu_start(pc, 0, count=1)
            pc = uc.reg_read(X.UC_X86_REG_EIP)
            if pc in stops:
                return pc
        raise RuntimeError('no stop reached from %#x (at %#x)' % (start, pc))

    def call(self, fn, *args):
        """cdecl call of our helper; returns eax."""
        self.reset_cpu()
        uc = self.uc
        sp = STACK + 0x10000
        for a in reversed(args):
            sp -= 4
            uc.mem_write(sp, a if isinstance(a, bytes) else struct.pack('<I', a & 0xffffffff))
        sp -= 4
        uc.mem_write(sp, struct.pack('<I', HALT))
        uc.reg_write(X.UC_X86_REG_ESP, sp)
        uc.emu_start(fn, HALT, count=20000)
        if uc.reg_read(X.UC_X86_REG_EIP) != HALT:
            raise RuntimeError('our helper %#x did not return' % fn)
        return uc.reg_read(X.UC_X86_REG_EAX)


class Ours(Side):
    def __init__(self, path, fpcw, params, random_first=1, month_wrap=0):
        Side.__init__(self, path, fpcw)
        s = self.syms = mapsyms(path[:path.rfind('.')] + '.map')
        self.gate = s['?g_cpEnvSim@@3UCPEnvSimGate@@A']
        self.state = s['?g_cpStiebler@@3UCPStieblerState@@A']
        self.fn_cycle = s['?CPEnvSim_WeatherCycle@@YA_NPAVSEnvMgr@@MH@Z']
        self.fn_fog = s['?CPEnvSim_OneAlexRainFog@@YAXPAVSEnvMgr@@@Z']
        self.fn_wind = s['?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z']
        for k, v in params.items():
            off, fmt = OPT_OFF[k]
            self.w(OPTS + off, fmt, v)
        # the gate as CPEnvSimInit fills it (CPEnvSim.cpp): night, bad, randomFirst, foggy, options, monthWrap,
        # rainTime, variant, cycle, minWind, polarMinWind, cycleRewind (FixFoggyStormsCycleRewind, shipped 1: game
        # time only moves forward here, so it must change nothing)
        self.w(self.gate, 'BBBBIBBBBffB', 0, 0, random_first, 1, OPTS, month_wrap, 0,
               1 if params['variant'] == 1 else 0, 1 if params['changeHours'] > 0 else 0,
               params['minWind'], params['polar'], 1)


def set_inputs(sides, rng, t):
    """One weather step's inputs, the same on every side.  t = (year, month, day, hour)."""
    mgr = bytearray(rng.getrandbits(8) for _ in range(0x500))
    def put(off, fmt, *v):
        struct.pack_into('<' + fmt, mgr, off, *v)
    put(0x394, 'I', ROOT)
    fog = rng.choice([0, 1, 2, 3, 3, 3])
    put(0x2bc, 'I', fog)
    put(0x3c0, 'II', rng.randint(0, 2), rng.randint(0, 2))
    put(0x3d4, 'f', rng.choice([rng.uniform(0, 22), rng.uniform(14, 16), 15.0, 0.0]))
    mn = rng.choice([0.45, 5.0, 3.0, 7.5])
    mx = rng.choice([15.0, 15.0, 6.0, 10.0, 20.0])
    put(0x3dc, 'f', mn)
    put(0x3e0, 'f', mx)
    period = rng.randint(1, 96) * 3600
    k = rng.randrange(6)
    if k == 0:
        put(0x3b8, 'I', 0)                      # +0.0: H.sie's random first period
    elif k == 1:
        put(0x3b8, 'I', 0x80000000)
    elif k == 2:
        put(0x3b8, 'f', period + rng.uniform(-1, 100))
    else:
        put(0x3b8, 'f', rng.uniform(-5 * period, 5 * period))
    dt = rng.uniform(0, 40)
    st = struct.pack('<8H', t[0], t[1], 0, t[2], t[3], rng.randint(0, 59), rng.randint(0, 59), 0)
    for s in sides:
        s.uc.mem_write(MGR, bytes(mgr))
        s.uc.mem_write(ROOT + 0x82c, st)
        s.w(FRAME + 8, 'f', dt)
        s.w(STACK + 0x10000 + 0x30, 'i', period)
    return dt, period


def advance(rng, t):
    """Game time moves on by 0..40 hours (months of 28 days: the stamps only use day * 24 + hour)."""
    y, m, d, h = t
    h += rng.choice([0, 0, 1, 1, 2, 5, 17, 18, 19, 20, rng.randint(0, 40)])
    while h > 23:
        h -= 24
        d += 1
    while d > 28:
        d -= 28
        m += 1
    while m > 12:
        m -= 12
        y += 1
    return (y, m, d, h)


def mgr_of(s):
    return bytes(s.uc.mem_read(MGR, 0x500))


def diff_mgr(a, b):
    return ['+%#x: %s / %s' % (i, a[i:i + 4].hex(), b[i:i + 4].hex()) for i in range(0, 0x500, 4) if a[i:i + 4] != b[i:i + 4]]


def run_onealex(ours_path, fpcw, seed, steps, params, month_wrap=0):
    rng = random.Random(seed)
    o = Side(OA, fpcw)
    n = Ours(ours_path, fpcw, params, month_wrap=month_wrap)
    bad = []
    count0 = rng.choice([0, 0, 0, 1, 4, 5])
    t = (rng.randint(1939, 1945), rng.randint(1, 12), rng.randint(1, 28), rng.randint(0, 23))
    last0 = rng.choice([0, 0, ((t[0] - 1938) << 24 | t[1] << 16) + t[2] * 24 + t[3] - rng.randint(0, 30)])
    o.w(STATE_ORIG, 'i', count0)
    o.w(STATE_ORIG + 0xc, 'i', last0)
    n.w(n.state, 'i', count0)
    n.w(n.state + 0x14, 'i', last0)
    rseed = rng.getrandbits(32)
    for s in (o, n):
        s.w(SEED, 'II', rseed, 0)
    changes = clears = rerolls = 0
    for step in range(steps):
        t = advance(rng, t)
        dt, period = set_inputs((o, n), rng, t)
        fog_in = o.r(MGR + 0x2bc, 'B')[0]
        stop = o.run(0x1000dc9e, (0x1000e3d5, 0x1000dccc))
        changed_o = stop == 0x1000dccc
        changed_n = n.call(n.fn_cycle, MGR, struct.pack('<f', dt), period) & 0xff
        if changed_n:
            n.call(n.fn_fog, MGR)
        tag = 'seed %d step %d %s' % (seed, step, t)
        if bool(changed_o) != bool(changed_n):
            bad.append('%s: change %d / %d' % (tag, changed_o, changed_n))
        d = diff_mgr(mgr_of(o), mgr_of(n))
        if d:
            bad.append('%s: timing: SEnvMgr %s' % (tag, d[:4]))
        so = (o.r(STATE_ORIG, 'i')[0], o.r(STATE_ORIG + 0xc, 'i')[0], o.r(SEED, 'II'))
        sn = (n.r(n.state, 'i')[0], n.r(n.state + 0x14, 'i')[0], n.r(SEED, 'II'))
        if so != sn:
            bad.append('%s: timing: state %s / %s' % (tag, so, sn))
        if changed_o:
            changes += 1
            clears += fog_in == 3 and o.r(MGR + 0x2bc, 'B')[0] == 0
            # the wind after the change's own roll and minimum clamp (random here), then the over-maximum rule
            mn, mx = o.r(MGR + 0x3dc, 'ff')
            wind = max(mn, rng.choice([rng.uniform(0, 25), mx, mx + 0.001, rng.uniform(mx - 1, mx + 3)]))
            for s in (o, n):
                s.w(MGR + 0x3d4, 'f', wind)
            before = o.r(SEED, 'II')[1]
            o.run(0x1000ddbe, (0x1000dddd,))
            n.call(n.fn_wind, MGR)
            rerolls += o.r(SEED, 'II')[1] != before
            d = diff_mgr(mgr_of(o), mgr_of(n))
            if d:
                bad.append('%s: wind: SEnvMgr %s' % (tag, d[:4]))
            if o.r(SEED, 'II') != n.r(SEED, 'II'):
                bad.append('%s: wind: Random32 %s / %s' % (tag, o.r(SEED, 'II'), n.r(SEED, 'II')))
            if o.r(STATE_ORIG, 'i') != n.r(n.state, 'i'):
                bad.append('%s: wind: count' % tag)
    return bad, (steps, changes, clears, rerolls)


def run_gwx(ours_path, fpcw, seed, steps, params):
    rng = random.Random(seed)
    o = Side(GWX, fpcw)
    n = Ours(ours_path, fpcw, params)
    bad = []
    t = (rng.randint(1939, 1945), rng.randint(1, 12), rng.randint(1, 28), rng.randint(0, 23))
    stamp = ((t[0] - 1938) << 24 | t[1] << 16) + t[2] * 24 + t[3]
    st0 = struct.pack('<iiiiB', rng.choice([0, 0, 1, 2, 0x101]), 2, rng.choice([0, stamp - 5]),
                      rng.choice([0, -0x66666667, stamp - rng.randint(0, 100)]), rng.choice([0, 3]))
    o.uc.mem_write(STATE_ORIG, st0)
    n.uc.mem_write(n.state, st0)
    rseed = rng.getrandbits(32)
    for s in (o, n):
        s.w(SEED, 'II', rseed, 0)
    wraps = resets = 0
    for step in range(steps):
        t = advance(rng, t)
        set_inputs((o, n), rng, t)
        mn, mx = o.r(MGR + 0x3dc, 'ff')
        wind = max(mn, rng.choice([rng.uniform(0, 25), mx, mx + 0.001, rng.uniform(mx - 1, mx + 3)]))
        for s in (o, n):
            s.w(MGR + 0x3d4, 'f', wind)
        c0 = o.r(STATE_ORIG, 'i')[0]
        o.run(0x1000ddbe, (0x1000dddd,))
        n.call(n.fn_wind, MGR)
        c1 = o.r(STATE_ORIG, 'i')[0]
        wraps += c1 == c0 + 1
        resets += c1 == 0 and o.r(MGR + 0x3d4, 'f')[0] != wind
        tag = 'seed %d step %d %s' % (seed, step, t)
        d = diff_mgr(mgr_of(o), mgr_of(n))
        if d:
            bad.append('%s: SEnvMgr %s' % (tag, d[:4]))
        so, sn = bytes(o.uc.mem_read(STATE_ORIG, 0x11)), bytes(n.uc.mem_read(n.state, 0x11))
        if so != sn:
            bad.append('%s: state %s / %s' % (tag, so.hex(), sn.hex()))
        if o.r(SEED, 'II') != n.r(SEED, 'II'):
            bad.append('%s: Random32' % tag)
    return bad, (steps, wraps, resets)


def main(argv):
    ours = argv[0]
    seeds, steps, brk = 40, 60, {}
    i = 1
    while i < len(argv):
        if argv[i] == '--seeds':
            seeds = int(argv[i + 1])
        elif argv[i] == '--steps':
            steps = int(argv[i + 1])
        elif argv[i] == '--break':
            k, v = argv[i + 1].split('=')
            brk[k] = float(v) if OPT_OFF[k][1] == 'f' else int(v)
        i += 2
    rc = 0
    for name, fn, params in (('OneAlex', run_onealex, ONEALEX), ('GWX', run_gwx, DEFAULTS)):
        params = dict(params, **brk)
        for fpcw in (0x037f, 0x027f, 0x007f):
            bad, tot = [], None
            for seed in range(1, seeds + 1):
                b, c = fn(ours, fpcw, seed, steps, params)
                bad += b
                tot = c if tot is None else tuple(x + y for x, y in zip(tot, c))
            what = ('steps %d, weather changes %d, fog clears %d, wind re-rolls %d' if name == 'OneAlex'
                    else 'steps %d, wraps %d, resets %d') % tot
            print('%-8s fpcw %#06x: %s: %s' % (name, fpcw, what, 'PASS (0 differences)' if not bad else
                                                'DIFFERENT (%d)' % len(bad)))
            for line in bad[:6]:
                print('   ', line)
            rc |= bool(bad)
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
