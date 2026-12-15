"""cpenv / p4emu harness (N3): FogTable::GetRange(float *a, float *b), ecx = SEnvMgr::m_fog (an SEnvMgr block at
ecx - 0x2B8).  The table: m_nCurrent / m_nTarget 0..3 (+0 / +4), m_fBlend 0..1 (+0xC; 0, 1 and between),
m_fScale (+0x10), the four parameter rows (+0x14, 0x2C each; m_fNear +0, m_fFar +4) generated floats; a and b
point to fresh slots.

--hopt mode=on (the night-vision cave): the sun height y is fed to both sides: GWX's exe g_sunDirection[1]
(0x541CF0) and our SEnvMgr::m_pSunLight (+0x3A4) -> world.m[1][1] (+0x6C + 0x10 = +0x7C); one case in eight
has no light (ours: 1.0; GWX's 0x541CF0 then holds 1.0, g_sunDirection's initial value).  y covers above the
horizon, 0, -0.0, the band (-0.2588 < y < 0), exactly -0.2588f, below, a NaN.  Val2 V (GWX 0x63C0E8 = our
CPPluginOptions::nightVisionFactor at 0x00A00008) 0.2 .. 1.0; GWX's band constants 0x63C0EC = 0.0 and
0x63C0F0 = -0.2588f; GWX's selector 0x63CF14 = 0xFF (our gate: cpenv --set-side, on.sh)."""
import random
import struct

OPTS = 0x00a00000
BAND_LO = struct.unpack('<f', bytes.fromhex('6f8184be'))[0]     # -0.2588f, GWX's 0x63c0f0 bytes


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 6151 + case)
    mgr = mem.alloc(0x400)
    fog = mgr + 0x2b8
    regs['ecx'] = fog
    mem.i(fog, rng.randint(0, 3), rng.randint(0, 3))
    mem.f(fog + 0xc, rng.choice([0.0, 1.0, rng.uniform(0, 1)]), rng.uniform(0.2, 3.0))
    for k in range(4):
        mem.f(fog + 0x14 + 0x2c * k, rng.uniform(0.1, 3), rng.uniform(0.5, 8))
    args[0] = mem.alloc(4)
    args[1] = mem.alloc(4)
    if opts.get('mode') != 'on':
        return
    ys = [rng.uniform(0.001, 1.0), 0.0, -0.0, rng.uniform(BAND_LO, 0.0), BAND_LO, rng.uniform(-1.0, BAND_LO),
          float('nan'), rng.uniform(-0.2, -0.05)]
    y = ys[case % len(ys)]
    if case % 8 == 7:
        mem.i(mgr + 0x3a4, 0)
        y = 1.0
    else:
        light = mem.alloc(0xe0)
        mem.i(mgr + 0x3a4, light)
        mem.f(light + 0x7c, y)
    v = rng.choice([0.2, 0.5, 1.0, rng.uniform(0.2, 1.0)])
    mem.f(0x541cf0, y)
    mem.f(0x63c0e8, v)
    mem.f(0x63c0ec, 0.0)
    mem.raw(0x63c0f0, bytes.fromhex('6f8184be'))
    mem.b(0x63cf14, 0xff)
    mem.f(OPTS + 8, v)
