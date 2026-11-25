"""p4emu harness (P4b): SEnvMgr::RandomWeather 0x100099e0 (double x, double z, unsigned seed), ecx = an SEnvMgr
whose m_pRoot (+0x394) is a game root with a real date (month +0x82E 1..12, day +0x832 1..31, as unsigned short)
and a mission block (+0x7E4); z covers both hemispheres, |latitude| < 20 (the season weighting), 20..60 and
beyond +-60 degrees (the wind minimum), and the edges (z = 0, +-20, +-60 degrees exactly)."""
import random
import struct


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 6007 + case)
    this = mem.alloc(0x400)
    root = mem.alloc(0x840)
    mis = mem.alloc(0x2790)
    regs['ecx'] = this
    mem.i(this + 0x394, root)
    mem.i(root + 0x7E4, mis)
    mem.h(root + 0x82E, rng.choice([1, 12, rng.randint(1, 12)]))
    mem.h(root + 0x832, rng.choice([1, 31, rng.randint(1, 31)]))
    r = rng.random()
    if r < 0.15:
        lat = rng.choice([0.0, 20.0, -20.0, 60.0, -60.0])
    elif r < 0.5:
        lat = rng.uniform(-20, 20)
    else:
        lat = rng.uniform(-80, 80)
    z = lat / 8.3333e-05
    args[0], args[1] = struct.unpack('<II', struct.pack('<d', rng.uniform(-1e6, 1e6)))
    args[2], args[3] = struct.unpack('<II', struct.pack('<d', z))
    args[4] = rng.getrandbits(32)
