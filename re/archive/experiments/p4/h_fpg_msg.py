"""p4emu harness: FastParticleGenerator::Message (Particles 0x100033d0).  ecx = a FastParticleGenerator with
0..3 bitmap descriptions (small counts, ring indices first < last and first >= last, m_LocalMovement 0/1,
m_nParticles 0/n), target -> sObject whose geometry is null or a geometry with a vertex array; msg one of
1000 / 1001 / 0x4a342cbd / 0xb858fe17 / other; p1 0 or not; p2 -> a float vector."""
import random

POPS = {0x06800000 + 1 * 0x1000 + 12 * 16: 12}     # sGeometry::UpdateDrawList (vftable +0x30), thiscall, 3 args


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 31337 + case)
    this = mem.alloc(0x100)
    regs['ecx'] = this
    n = rng.randint(0, 3)
    arr = mem.alloc(0x190 * max(n, 1))
    mem.i(this + 0x98, arr, n)
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    if rng.random() < 0.15:
        mem.i(obj + 0x28, 0)
    else:
        geo = mem.alloc(0xb0)
        mem.vt(geo, 1)
        mem.i(obj + 0x28, geo)
        verts = mem.alloc(12 * 64)
        mem.f(verts, *[rng.uniform(-8, 8) for _ in range(3 * 64)])
        mem.i(geo + 0x38, verts)
    for k in range(n):
        b = arr + 0x190 * k
        mx = rng.randint(1, 8)
        mem.i(b + 0x14, mx)
        mem.i(b + 0xd0, 0 if rng.random() < 0.25 else rng.randint(1, mx))
        first, last = rng.randint(0, mx + 1), rng.randint(0, mx - 1)
        if rng.random() < 0.2:
            first = 0
        if rng.random() < 0.2:
            last = 0
        mem.i(b + 0xe0, first, last, rng.randint(0, 40))
        mem.b(b + 0xed, rng.randint(0, 1))
    mem.f(this + 0xd8, *[rng.uniform(-8, 8) for _ in range(3)])
    msg = rng.choice([1000, 1001, 0x4a342cbd, 0x4a342cbd, 0x4a342cbd, 0xb858fe17, 7, 999, 1002])
    vec = mem.alloc(12)
    mem.f(vec, *[rng.uniform(-8, 8) for _ in range(3)])
    args[0] = msg
    args[1] = 0 if rng.random() < 0.5 else rng.getrandbits(32)
    args[2] = vec
