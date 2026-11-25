"""p4emu harness (package P5): BumpMap::Action (SH3Controllers 0x10003930).  ecx = a BumpMap whose target is an
sObject with a small consistent geometry: 1..6 vertices (some used by no face), 0..4 faces with in-range
indices, texture-index shorts, texture coordinates, face planes, 0..3 materials; flags varied: m_b70 (already
initialised), the LightDirection marker m_f08 == 10 or not, m_bInverse, m_bUTangent, geometry+0x64 null or
not, +0xa0 null or not, a source chain of 0..2 geometries."""
import random

GEO_CLS = 1
# sGeometry vftable: [11] CreateDrawList (4 bools), [12] UpdateDrawList (3 args), thiscall callee-pop
POPS = {0x06800000 + GEO_CLS * 0x1000 + 11 * 16: 16, 0x06800000 + GEO_CLS * 0x1000 + 12 * 16: 12}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7919 + case)
    this = mem.alloc(0x80)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    geo = mem.alloc(0xb0)
    mem.vt(geo, GEO_CLS)
    mem.i(obj + 0x28, geo)
    nv = rng.randint(1, 6)
    nf = rng.randint(0, 4)
    nm = rng.randint(0, 3)
    mem.i(geo + 0x28, nv, nf, nv, nm)
    verts = mem.alloc(12 * nv)
    mem.f(verts, *[rng.uniform(-8, 8) for _ in range(3 * nv)])
    fi = mem.alloc(12 * max(nf, 1))
    mem.i(fi, *[rng.randint(0, nv - 1) for _ in range(3 * max(nf, 1))])
    planes = mem.alloc(16 * max(nf, 1))
    mem.f(planes, *[rng.uniform(-1, 1) for _ in range(4 * max(nf, 1))])
    ti = mem.alloc(6 * max(nf, 1) + 2)
    mem.h(ti, *[rng.randint(0, 5) for _ in range(3 * max(nf, 1))])
    tc = mem.alloc(8 * 6)
    mem.f(tc, *[rng.uniform(-2, 2) for _ in range(12)])
    mem.i(geo + 0x38, verts, mem.alloc(12 * nv), fi, planes, ti)
    mats = mem.alloc(4 * max(nm, 1))
    mem.i(mats, *[mem.alloc(0xb0) for _ in range(max(nm, 1))])
    mem.i(geo + 0x5c, mats, tc)
    mem.i(geo + 0x64, 0 if rng.random() < 0.4 else mem.alloc(4 * nv))
    src = 0
    for _ in range(rng.randint(0, 2)):
        s = mem.alloc(0xb0)
        mem.i(s + 0x98, src)
        mem.i(s + 0x64, rng.getrandbits(32))
        src = s
    mem.i(geo + 0x98, src)
    mem.i(geo + 0xa0, 0 if rng.random() < 0.5 else rng.getrandbits(32))
    mem.b(geo + 0xa5, rng.getrandbits(8))
    # BumpParams at +0x40
    mem.f(this + 0x40, rng.uniform(-180, 180), rng.uniform(-90, 90), 10.0 if rng.random() < 0.6 else rng.uniform(-2, 2))
    mem.b(this + 0x6c, rng.randint(0, 1), rng.randint(0, 1), 1)
    mem.b(this + 0x70, 1 if rng.random() < 0.2 else 0)
