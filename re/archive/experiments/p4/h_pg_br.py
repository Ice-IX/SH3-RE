"""p4emu harness: ParticleGenerator::BeforeRender (Particles 0x10008f40): args (cam, tr, render).

cam: an sCamera with a world transform, zNear and 0..3 lights (GetClassID 0xd / 0xe / other); the generator:
m_bDead 0/1, a target object (world, geometry radius), 0..3 bitmap descriptions (pool null or a chain of 0..4
particles linked by byte offsets; Blending 0/1/2, DepthWrite / DepthTest / LocalMovement 0/1, Material null or
not, Alignement 0 (spin tiny or not) / other), particles in front of / behind the near plane.
Use with --snap "?DrawPrimitive@sCamera:0:36:4" (each quad's 4 points x,y,z,r,g,b,a,u,v at the call)."""
import random

import emucheck as E

CLS_LIGHT = 3
M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(CLS_LIGHT + l, 1): 0 for l in range(4)}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 9241 + case)
    cam = mem.alloc(0x200)
    mem.f(cam + 0x6c, *[rng.uniform(-1, 1) for _ in range(9)] + [rng.uniform(-5, 5) for _ in range(3)])
    mem.f(cam + 0xe0, rng.uniform(-2, 2))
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
    tr = mem.alloc(0x40)
    mem.f(tr, *[rng.uniform(-1, 1) for _ in range(12)])
    args[0], args[1] = cam, tr
    args[2] = 0 if rng.random() < 0.08 else rng.choice([1, 0x101])
    this = mem.alloc(0x110)
    regs['ecx'] = this
    mem.b(this + 0x8c, 0 if rng.random() < 0.08 else 1)
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    mem.f(obj + 0x6c, *[rng.uniform(-1, 1) for _ in range(9)] + [rng.uniform(-5, 5) for _ in range(3)])
    mem.b(obj + 0xae, rng.getrandbits(8))
    geo = mem.alloc(0xb0)
    mem.i(obj + 0x28, geo)
    mem.f(geo + 0x94, rng.uniform(0, 3))
    n = rng.choice([0, 1, 1, 2, 3])
    arr = mem.alloc(0x264 * max(n, 1))
    mem.i(this + 0x98, arr, n)
    for k in range(n):
        b = arr + 0x264 * k
        mem.i(b, rng.choice([0, 1, 2]))
        mem.i(b + 0x144, int(opts['align']) if 'align' in opts else rng.choice([0, 0, 1, 2]))
        mem.f(b + 0x178, rng.uniform(-1, 1), rng.uniform(-1, 1))
        mem.f(b + 0x190, rng.uniform(0, 1), rng.uniform(0, 1))
        mem.b(b + 0x1b1, rng.randint(0, 1), rng.randint(0, 1),
              int(opts['local']) if 'local' in opts else rng.randint(0, 1))
        mem.i(b + 0x1b4, 0 if rng.random() < 0.5 else mem.alloc(0x40))
        if rng.random() < 0.15:
            mem.i(b + 0x18, 0)
            continue
        np_ = rng.randint(0, 4)
        pool = mem.alloc(0xd8 * max(np_, 1))
        mem.i(b + 0x18, pool)
        order = list(range(np_))
        rng.shuffle(order)
        mem.i(b + 0x20, order[0] * 0xd8 if order else -1)
        for idx, slot in enumerate(order):
            p = pool + slot * 0xd8
            mem.i(p, order[idx + 1] * 0xd8 if idx + 1 < len(order) else -1)
            mem.f(p + 0x2c, *[rng.uniform(-1, 1) for _ in range(9)] + [rng.uniform(-5, 5) for _ in range(3)])
            mem.f(p + 0x64, *[rng.uniform(0, 1) for _ in range(4 + 8)])           # colour, alpha, uv
            mem.f(p + 0x9c, *[rng.uniform(-2, 2) for _ in range(12)])             # corners
            if rng.random() < (1.0 if opts.get('spin') == 'tiny' else 0.4):
                mem.f(p + 0xa4, rng.uniform(-5e-5, 5e-5))                        # spin below 1e-4
