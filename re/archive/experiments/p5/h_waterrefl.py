"""p4emu harness (P5): WaterReflection::Action (0x100132d0).  ecx = a WaterReflection (m_b68, m_bFrustumTest 0/1,
clip height above / below -20, visible-dim range); target = an object with a geometry (null or with 0 / n faces)
and a parent chain of 0..3 objects of fake class 17 (IsKindOf false) ending at an object of class 16 (IsKindOf
true, --ret-of in cases.sh) whose visible flag +0xb0 is 0 / 1."""
import random

POPS = {0x06800000 + 16 * 0x1000 + 2 * 16: 4, 0x06800000 + 17 * 0x1000 + 2 * 16: 4}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 271828 + case)
    this = mem.alloc(0x80)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.vt(obj, 17)
    mem.i(this + 0x2c, obj)
    geo = 0
    if rng.random() < 0.85:
        geo = mem.alloc(0xb0)
        mem.i(geo + 0x2c, rng.choice([0, rng.randint(1, 50)]))
    mem.i(obj + 0x28, geo)
    o = obj
    for _ in range(rng.randint(0, 3)):
        p = mem.alloc(0xb4)
        mem.vt(p, 17)
        mem.i(o + 0x2c, p)
        o = p
    top = mem.alloc(0xb4)
    mem.vt(top, 16)
    mem.b(top + 0xb0, rng.randint(0, 1))
    mem.i(o + 0x2c, top)
    mem.f(this + 0x50, rng.choice([-30.0, -20.0, rng.uniform(-10, 10)]), rng.uniform(0, 3), rng.uniform(3, 9))
    mem.b(this + 0x68, rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1))
