"""SonarCtl::Action (SH3Sound 0x10009250): a hand-made g_pSonarList of 6 SonarTargets (link +4 next, +0xC owner;
target +0x2C object, +0x88 sound (+0x254 min radius), +0x90 level) at distances near (< m_fNear), < 100,
< range, beyond range, in / out of the beam; target without object / without sound; m_fCos 0 / set,
m_bOn, every ambient environment; the listener object (this +0x2C) at the origin with an identity-ish
world matrix.  RotateVector / Normalize run as stubs (the same on both sides)."""
import math, random, struct, sys
from p2fuzz import fuzz, enc
from p2lib import run_set, vt_args, VT
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
log = sys.argv[1]
del sys.argv[2:]
OBJ = 0x20012000
LINKS, TGTS, OBJS, SNDS = 0x20020000, 0x20030000, 0x20040000, 0x20050000
rng = random.Random(3)
NORM = ('8B442408' '8B4C2404' 'D900D8C8' 'D94004D8C8DEC1' 'D94008D8C8DEC1' 'D9FA'
        'D900D8F1D919' 'D94004D8F1D95904' 'D94008D8F1D95908' 'C3')
variants = []
for k in range(60):
    mems = []
    n = 6
    for i in range(n):
        link = bytearray(0x10)
        struct.pack_into('<II', link, 4, LINKS + 0x100 * (i + 1) if i + 1 < n else 0, 0)
        struct.pack_into('<I', link, 0xc, TGTS + 0x100 * i)
        mems.append('%08x=%s' % (LINKS + 0x100 * i, link.hex()))
        t = bytearray(0x98)
        kind = rng.choice(['ok'] * 6 + ['noobj', 'nosnd'])
        struct.pack_into('<I', t, 0x2c, 0 if kind == 'noobj' else OBJS + 0x100 * i)
        struct.pack_into('<I', t, 0x88, 0 if kind == 'nosnd' else SNDS + 0x400 * i)
        struct.pack_into('<f', t, 0x90, rng.choice([100.0, 50.0]))
        mems.append('%08x=%s' % (TGTS + 0x100 * i, t.hex()))
        d = rng.choice([3.0, 8.0, 50.0, 90.0, 500.0, 3999.0, 5000.0])
        ang = rng.uniform(-math.pi, math.pi) if rng.random() < 0.5 else rng.uniform(-0.1, 0.1)
        o = bytearray(0xa0)
        struct.pack_into('<fff', o, 0x90, d * math.cos(ang), rng.uniform(-2, 2), d * math.sin(ang))
        mems.append('%08x=%s' % (OBJS + 0x100 * i + 0x90, o[0x90:0x9c].hex()))
        mems.append('%08x=%s' % (SNDS + 0x400 * i + 0x254, enc('f', rng.choice([0.0, 50.0, 500.0]))))
        mems.append('%08x=%s' % (SNDS + 0x400 * i, enc('i', VT)))     # the p2lib vftable (SetVolume pops 4)
    me = bytearray(0xa0)
    for r_, row in enumerate(((1, 0, 0), (0, 1, 0), (0, 0, 1))):
        struct.pack_into('<fff', me, 0x6c + 12 * r_, *row)
    struct.pack_into('<fff', me, 0x90, 0.0, 0.0, 0.0)
    mems.append('%08x=%s' % (OBJ + 0x6c, me[0x6c:0x9c].hex()))
    this = {0x2c: enc('i', OBJ if k % 15 else 0), 0x48: enc('f', rng.choice([0.0, 0.985])),
            0x4c: enc('f', 0.17), 0x50: enc('f', 0.1745), 0x54: enc('f', 4000.0), 0x58: enc('f', 10.0),
            0x5c: enc('f', rng.uniform(0, 360)), 0x78: enc('b', rng.choice([1, 1, 1, 0]))}
    v = ['--reg', 'ecx=0x20000000']
    for off, h in this.items():
        v += ['--mem', '%08x=%s' % (0x20000000 + off, h)]
    for m in mems:
        v += ['--mem', m]
    v += ['--set', '?g_pSonarList@@3PAUsAutoList@@A=%d' % LINKS,
          '--set', '?g_nAmbientEnv@@3HA=%d' % rng.choice([4, 4, 4, 1, 3]),
          '--set', '?g_fMusicVolume@@3MA=%d' % fb(rng.choice([1.0, 0.5])), '--args', 'p']
    if k % 2:       # a real Normalize (len = sqrt(x*x + y*y + z*z), dst = src / len) so the beam tests are reached
        v += ['--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' + NORM]
    variants.append(v)
# the empty list
variants.append(['--reg', 'ecx=0x20000000', '--mem', '20000078=01', '--mem', '2000002c=%s' % enc('i', OBJ),
                 '--set', '?g_pSonarList@@3PAUsAutoList@@A=0', '--set', '?g_nAmbientEnv@@3HA=4', '--args', 'p'])
# RotateVector (same TU, MATCH) runs for real: ours keeps `dir` in a register cl knows the callee preserves
run_set('sh3sound', log, '10009250', variants, cases=1,
        common=vt_args() + ['--pair-statics', '--follow', '?RotateVector@@YAXPAM00@Z'])
