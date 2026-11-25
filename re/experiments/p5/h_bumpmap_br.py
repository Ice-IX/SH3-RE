"""p4emu harness (P5): BumpMap::BeforeRender (SH3Controllers 0x10003e00).  ecx = a BumpMap (m_b2E shader path
0/1, random parameters) whose target is an sObject with a geometry; arg1 = a camera with 0..5 lights at +0x10c
(count +0x15c) drawn from three fake light classes whose GetClassID (vftable slot 1) returns 0xE, 0xD or 5
(--ret-of in cases.sh), so first-0xE / last-0xD selection and their absence are all exercised; arg2 = a
transform of random floats."""
import random

CLS_E, CLS_D, CLS_X = 2, 3, 4


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 104729 + case)
    this = mem.alloc(0x80)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    mem.f(obj + 0x38, *[rng.uniform(-2, 2) for _ in range(26)])
    geo = mem.alloc(0xb0)
    mem.i(obj + 0x28, geo)
    mem.i(geo + 0x64, rng.getrandbits(32))
    mem.b(geo + 0xa5, rng.getrandbits(8))
    mem.f(this + 0x40, *[rng.uniform(-1, 1) for _ in range(3)])
    mem.i(this + 0x4c, rng.getrandbits(32), rng.getrandbits(32))
    mem.f(this + 0x54, *[rng.uniform(0, 4) for _ in range(5)])
    mem.b(this + 0x6c, rng.randint(0, 1), rng.randint(0, 1), 0 if rng.random() < 0.2 else 1)
    cam = mem.alloc(0x180)
    args[0] = cam
    n = rng.randint(0, 5)
    lights = []
    for _ in range(n):
        l = mem.alloc(0xd0)
        mem.vt(l, rng.choice([CLS_E, CLS_D, CLS_X]))
        mem.f(l + 0x6c, *[rng.uniform(-1, 1) for _ in range(13)])
        mem.f(l + 0xc0, *[rng.uniform(0, 2) for _ in range(3)])
        lights.append(l)
    if lights:
        mem.i(cam + 0x10c, *lights)
    mem.i(cam + 0x15c, n)
    mem.f(cam + 0xf0, *[rng.uniform(-3, 3) for _ in range(4)])
    mem.f(cam + 0x6c, *[rng.uniform(-3, 3) for _ in range(13)])
    tr = mem.alloc(0x34)
    mem.f(tr, *[rng.uniform(-3, 3) for _ in range(12)])
    args[1] = tr
    args[2] = rng.randint(0, 1)
