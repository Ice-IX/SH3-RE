"""p4emu harness (P4b): SEnvMgr::Update 0x1000c400.  ecx = an SEnvMgr whose object pointers are each NULL or set:
m_pClouds (+0x388), m_pFlash (+0x38C; m_bDebug +0x60 and m_bActive +0x61 both ways), m_pRoot (+0x394, its +0x5F8
block set), m_pColors (+0x39C), m_pAmbientLight / m_pSunLight / m_pSunReflection (+0x3A0 / +0x3A4 / +0x3A8),
m_pFastGenClass (+0x3AC, a fake vftable: SetColor = slot 3, thiscall, 3 arguments); m_f3d8 (+0x3D8) on both
sides of 0.5.  Clouds::GetWeather (a stub) returns 0..3 so that `w >= 2` goes both ways."""
import random

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(32, 3): 12}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 6421 + case)
    this = mem.alloc(0x500)
    regs['ecx'] = this

    def maybe(off, n, p=0.25):
        a = 0 if rng.random() < p else mem.alloc(n)
        mem.i(this + off, a)
        return a
    maybe(0x388, 0x80)
    fl = maybe(0x38c, 0x80)
    if fl:
        mem.b(fl + 0x60, rng.randint(0, 1), rng.randint(0, 1))
    root = maybe(0x394, 0x800)
    if root:
        mem.i(root + 0x5f8, mem.alloc(0x40))
    maybe(0x39c, 0x40, 0.15)
    for off in (0x3a0, 0x3a4, 0x3a8):
        maybe(off, 0x100)
    fg = maybe(0x3ac, 0x40)
    if fg:
        mem.vt(fg, 32)
    mem.f(this + 0x3d8, rng.choice([0.2, 0.5, 0.8, rng.uniform(0, 1)]))
    mem.f(this + 0x80, rng.uniform(-1, 1))
