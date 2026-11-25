"""p4emu harness (P4b): SEnvMgr::Animate 0x1000d8c0 (float dt), the multiplayer weather and the wind.
ecx = an SEnvMgr (generated floats elsewhere) with: m_pRoot (+0x394) a game root (NULL in 1 case of 12): its
player (+0xC4 -> +0x2240) and camera (+0x7F8) positions, the 32 ship slots (+0x7EC -> [0x6E + i]) each NULL or a
ship (doubles at +8 / +0x10), the mission block (+0x7E4: weather hours 1..12 at +0x2780, the variation fields
0..2), the +0x5F8 block and an empty ship map (+0x79C: its walk is not covered); flags m_bUseControllersWeatherData (+0x60),
m_bMaster (+0x4DB), m_bMPMode3 (+0x4DC), m_bNetWeather (+0x4D8), m_bNetTime (+0x4D9), m_bGenActive (+0x3FC) both
ways; m_pOwner (+0x40C) an EnvSim with m_nTimeScale (+0x53C) 1 / 2 / 1024 (g_n10020048 starts at 1: the
time-scale message both ways); m_pMsg / m_pTimeMsg (+0x400 / +0x404) blocks; m_pClouds (+0x388) / m_pRain (+0x390)
set (the original dereferences clouds when only the rain exists: both set) or both NULL; m_fWeatherTimer (+0x3B8)
near the period; the winds (+0x3C8..+0x3E0) in range, start / end headings on both sides of a 180-degree turn;
m_nCloudsType (+0x3C0) 0..2; dt 0..400."""
import random
import struct


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 8117 + case)
    this = mem.alloc(0x600)
    regs['ecx'] = this
    root = 0 if rng.random() < 1 / 12 else mem.alloc(0x900)
    mem.i(this + 0x394, root)
    if root:
        q = mem.alloc(0x2300)
        p = mem.alloc(0x80)
        c = mem.alloc(0x80)
        mem.i(root + 0xc4, q)
        mem.i(q + 0x2240, p)
        mem.i(root + 0x7f8, c)
        mem.f(p + 0x5c, rng.uniform(-1e5, 1e5), 0.0, rng.uniform(-1e5, 1e5))
        mem.f(c + 0x5c, rng.uniform(-100, 100), 0.0, rng.uniform(-100, 100))
        ships = mem.alloc((0x6e + 32) * 4, fill=0)
        mem.i(root + 0x7ec, ships)
        for k in range(32):
            if rng.random() < 0.3:
                s = mem.alloc(0x20)
                mem.d(s + 8, rng.uniform(-1e6, 1e6), rng.uniform(-1e6, 1e6))
                mem.i(ships + 4 * (0x6e + k), s)
        mis = mem.alloc(0x2800)
        mem.i(root + 0x7e4, mis)
        mem.i(mis + 0x2780, rng.randint(1, 12))
        mem.i(mis + 0x2760, rng.randint(0, 2), rng.randint(0, 2), rng.randint(0, 2), rng.randint(0, 2),
              rng.randint(0, 2), rng.randint(0, 2), rng.randint(0, 3), rng.randint(0, 2))
        mem.i(root + 0x5f8, mem.alloc(0x100))
        mem.i(root + 0x79c, mem.alloc(0x40, fill=0))     # the ship map: no ships (the fast-generator walk not run)
    for off in (0x60, 0x4db, 0x4dc, 0x4d8, 0x4d9, 0x3fc):
        mem.b(this + off, rng.randint(0, 1))
    own = mem.alloc(0x600)
    mem.i(this + 0x40c, own)
    mem.i(own + 0x53c, rng.choice([1, 1, 2, 1024]))
    mem.i(this + 0x400, mem.alloc(0x100))
    mem.i(this + 0x404, mem.alloc(0x40))
    if rng.random() < 0.8:
        mem.i(this + 0x388, mem.alloc(0x100))
        r = mem.alloc(0x10000)
        mem.i(this + 0x390, r)
        mem.f(r + 0xfaa8, rng.choice([0.0, 0.5, 1.0]))
    else:
        mem.i(this + 0x388, 0, 0, 0)
    mem.f(this + 0x3b0, rng.uniform(0.5, 5), rng.uniform(0.1, 2), rng.uniform(0, 4 * 3600))
    mem.i(this + 0x3bc, rng.randint(0, 3), rng.randint(0, 2), rng.randint(0, 2))
    hs = rng.uniform(0, 360)
    he = rng.choice([hs + rng.uniform(-5, 5), hs + rng.uniform(-300, 300), hs])
    ss = rng.uniform(0, 15)
    mem.f(this + 0x3c8, hs, ss, he % 360, rng.choice([ss, rng.uniform(0, 15)]), rng.uniform(0, 1),
          rng.choice([0.45, 7.5]), 15.0)
    args[0] = _f(rng.choice([rng.uniform(0, 2), rng.uniform(0, 400), 0.0]))
