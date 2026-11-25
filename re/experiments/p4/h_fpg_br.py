"""p4emu harness: FastParticleGenerator::BeforeRender (Particles 0x10002120).

args: cam (an sCameraView: viewport, proj, 0..3 lights of class 0xd / 0xe / other), tr, draw (0 / 1).
ecx: the generator: owner (Message(0xc) answers 0 or 1), target object + point-sprite geometry (vftable:
UpdateDrawList), material table, 0..3 bitmap descriptions with every flag both ways (Blending 0/1/2,
DepthTest, LocalMovement, UseShipWakeColor, Material null or not), ring indices that take each upload /
draw arm, and key tables either `LifeTime[0] >= 1` (constant) or increasing (with equal neighbours: d == 0).
Use with --code for Transform3D::Inverse / ColorToVector (see the P4 runs) so that the constants depend on
real inputs, and --deref-at LoadVParameters:4:704 (the 44 constant registers)."""
import random

import emucheck as E

CLS_GEO, CLS_OWNER, CLS_LIGHT = 1, 2, 3
M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(CLS_GEO, 12): 12, M(CLS_OWNER, 3): 12}
for _l in range(4):
    POPS[M(CLS_LIGHT + _l, 1)] = 0


def keys(rng, mem, at, n, stride, constant):
    """n keys of `stride` bytes at `at`, LifeTime first: constant (>= 1) or increasing in [0, 1]."""
    if constant:
        ts = [rng.uniform(1.0, 2.0)] + [rng.uniform(0, 1) for _ in range(n - 1)]
    else:
        ts = sorted(rng.uniform(0, 1) for _ in range(n))
        if rng.random() < 0.3:
            k = rng.randint(0, n - 2)
            ts[k + 1] = ts[k]                   # a zero-length segment (d == 0: r stays 0)
        if rng.random() < 0.2:
            ts[0] = 0.0
    for k, t in enumerate(ts):
        mem.f(at + k * stride, t)


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 4241 + case)
    cam = mem.alloc(0x200)
    top = rng.randint(0, 100)
    mem.i(cam + 0xc8, top, 0, top + rng.randint(1, 900))
    mem.f(cam + 0xf0, *[rng.uniform(-4, 4) for _ in range(4)])
    nl = rng.choice([0, 0, 1, 2, 3])
    lights = []
    for l in range(nl):
        lo = mem.alloc(0xd0)
        mem.vt(lo, CLS_LIGHT + l)
        mem.f(lo + 0xc0, *[rng.uniform(0, 2) for _ in range(3)])
        lights.append(lo)
        E.RET_OF['indirect:0x%08x' % M(CLS_LIGHT + l, 1)] = rng.choice([0xd, 0xe, 0xd, 0xe, 5, 8])
    mem.i(cam + 0x10c, *(lights or [0]))
    mem.i(cam + 0x15c, nl)
    args[0] = cam
    args[2] = 0 if rng.random() < 0.08 else rng.choice([1, 0x101, 0xff])
    this = mem.alloc(0x100)
    regs['ecx'] = this
    owner = mem.alloc(0x40)
    mem.vt(owner, CLS_OWNER)
    mem.i(this + 0xa4, owner)
    E.RET_OF['indirect:0x%08x' % M(CLS_OWNER, 3)] = 1 if rng.random() < 0.08 else 0
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    mem.f(obj + 0x6c, *[rng.uniform(-2, 2) for _ in range(12)])
    geo = mem.alloc(0xb0)
    mem.vt(geo, CLS_GEO)
    mem.i(obj + 0x28, geo)
    mats = mem.alloc(8)
    mem.i(mats, mem.alloc(0x40))
    mem.i(geo + 0x5c, mats)
    mem.b(this + 0xf8, rng.randint(0, 1))
    mem.f(this + 0xfc, rng.uniform(0, 1000))
    mem.f(this + 0x64, *[rng.uniform(-3, 3) for _ in range(6)])
    n = rng.choice([0, 1, 1, 2, 3])
    arr = mem.alloc(0x190 * max(n, 1))
    mem.i(this + 0x98, arr, n)
    for k in range(n):
        b = arr + 0x190 * k
        mem.i(b, rng.choice([0, 1, 2]))
        mx = rng.randint(1, 10)
        mem.i(b + 0x14, mx)
        mem.f(b + 0xc4, rng.uniform(0, 2))                  # WindCoef
        mem.f(b + 0xcc, rng.uniform(0, 1))                  # GlobalColorScale
        mem.i(b + 0xd0, 0 if rng.random() < 0.2 else rng.randint(1, mx))
        mem.i(b + 0xd8, rng.randint(-1, mx + 2))            # m_nUsed
        first = rng.randint(0, mx + 1)
        last = rng.randint(0, mx - 1)
        if rng.random() < 0.2:
            last = 0
        mem.i(b + 0xe0, first, last, rng.randint(0, 30))
        mem.b(b + 0xec, rng.randint(0, 1), rng.randint(0, 1))
        mem.i(b + 0xf0, 0 if rng.random() < 0.5 else mem.alloc(0x40))
        keys(rng, mem, b + 0x154, 5, 12, rng.random() < 0.3)   # colour keys
        for j in range(5):
            mem.i(b + 0x154 + 12 * j + 4, rng.getrandbits(32))
            mem.f(b + 0x154 + 12 * j + 8, rng.uniform(0, 1))
        for base in (0xf4, 0x58, 0x88):                     # Size, Velocity, Weight OverLife keys
            keys(rng, mem, b + base + 8, 5, 8, rng.random() < 0.3)
            for j in range(5):
                mem.f(b + base + 8 + 8 * j + 4, rng.uniform(-3, 3))
