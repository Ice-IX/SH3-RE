"""p4emu harness (P4b): SEnvMgr::UpdateMoon 0x1000b610.  ecx = an SEnvMgr: m_pMoonObj (+0xE0) an sObject or NULL,
m_pSunObj (+0xDC) an sObject or NULL, m_nMoonSide (+0xE8) 0 / 1 / 2, m_fMoonAzimuth (+0xA4) in [-7, 7] (the last
azimuth static starts at 0: the |difference| > pi test both ways), m_pMoon (+0x384) a Moon or NULL; the moon's
geometry (+0x28) radius (+0x80) and world y (+0x94) of both signs (visible both ways)."""
import random


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 3571 + case)
    this = mem.alloc(0x500)
    regs['ecx'] = this
    moon = 0 if rng.random() < 0.1 else mem.alloc(0x100)
    sun = 0 if rng.random() < 0.25 else mem.alloc(0x100)
    mem.i(this + 0xe0, moon)
    mem.i(this + 0xdc, sun)
    mem.i(this + 0xe8, rng.choice([0, 1, 2]))
    mem.f(this + 0xa4, rng.uniform(-7, 7))
    mem.i(this + 0x384, 0 if rng.random() < 0.3 else mem.alloc(0x40))
    for o in (moon, sun):
        if o:
            mem.f(o + 0x5c, *[rng.uniform(-5, 5) for _ in range(3)])
    if moon:
        g = mem.alloc(0x100)
        mem.i(moon + 0x28, g)
        mem.f(g + 0x80, rng.uniform(0, 2))
        mem.f(moon + 0x94, rng.uniform(-3, 2))
