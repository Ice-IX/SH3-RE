"""p4emu harness (P5): MeshAnimation::ComputeNormals (0x1000b2e0, hopt fn=cn: arg = the geometry) and ::Action
(0x1000b480).  A small consistent geometry (1..6 vertices, 0..5 faces with in-range indices, face planes,
normals), sharedFlags bit 0 set or not, a source with arrays, an animation controller (+0x24 chain, +0x2c
vertex pointer equal to the new vertices or not), +0xa0 draw list null or not, +0x64 null or not; the object's
render controllers (+0xa0) searched by FindByID (stub: --ret-of per run), visible flag +0xb0 and the geometry's
changed flag +0xa4 0/1."""
import random

GEO = 1
POPS = {0x06800000 + GEO * 0x1000 + 11 * 16: 16, 0x06800000 + GEO * 0x1000 + 12 * 16: 12}


def geometry(mem, rng):
    g = mem.alloc(0xb0)
    mem.vt(g, GEO)
    nv, nf = rng.randint(1, 6), rng.randint(0, 5)
    mem.i(g + 0x28, nv, nf)
    for off, n in ((0x38, 12 * nv), (0x3c, 12 * nv)):
        a = mem.alloc(n)
        mem.f(a, *[rng.uniform(-4, 4) for _ in range(n // 4)])
        mem.i(g + off, a)
    fi = mem.alloc(12 * max(nf, 1))
    mem.i(fi, *[rng.randint(0, nv - 1) for _ in range(3 * max(nf, 1))])
    mem.i(g + 0x40, fi)
    pl = mem.alloc(16 * max(nf, 1))
    mem.f(pl, *[rng.uniform(-1, 1) for _ in range(4 * max(nf, 1))])
    mem.i(g + 0x44, pl)
    return g, nv, nf


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 1234567 + case)
    g, nv, nf = geometry(mem, rng)
    if opts.get('fn') == 'cn':
        args[0] = g
        return
    this = mem.alloc(0x50)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    mem.i(obj + 0x28, g if rng.random() < 0.9 else 0)
    mem.i(obj + 0xa0, mem.alloc(0x40))
    mem.b(obj + 0xb0, rng.randint(0, 1))
    src, _, _ = geometry(mem, rng)
    mem.i(g + 0x98, src)
    mem.b(g + 0xa6, rng.getrandbits(8))
    mem.b(g + 0xa4, rng.randint(0, 1))
    mem.i(g + 0xa0, 0 if rng.random() < 0.6 else mem.alloc(0x10))
    mem.i(g + 0x64, 0 if rng.random() < 0.5 else mem.alloc(4 * nf + 4))
    ctl = 0
    if rng.random() < 0.7:
        ctl = mem.alloc(0x40)
        mem.i(ctl + 0x2c, rng.choice([0, mem.alloc(16)]))
        nxt = 0 if rng.random() < 0.5 else mem.alloc(0x40)
        mem.i(ctl + 4, nxt)
    mem.i(g + 0x24, ctl)
