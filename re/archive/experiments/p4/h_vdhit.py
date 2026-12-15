"""p4emu harness (P4b): VisualDamage::OnHit 0x10012a20 (SHitEvent *ev, float level).
ecx = a VisualDamage: Min/MaxDamage (+0x44 / +0x40) 1 / 10, MinDamageAlpha (+0x48), Max/MinDamageRange (+0x4C /
+0x50); the target (+0x2C) a ship whose geometry (+0x28) has 3..10 vertices near the origin (NULL vertices in 1
case of 12), 1..6 faces with valid indices, planes, face uv / texcoord-index blocks, normals, texcoords;
m_pDecal (+0xA0) -> a geometry with or without vertices / normals / texcoords / faces / ... (each NULL or a block),
1..2 materials (the last one's Clone() a fake method, class 5 slot 5); ev: hit point (+0) near the ship, direction
(+0x24) normal, or (1 case in 10) shorter than sqrt(0.001); level below Min, in range, above Max."""
import random
import struct

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(5, 5): 0}                 # sRuntimeInstance::Clone(): no arguments


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 9137 + case)
    this = mem.alloc(0xb0)
    regs['ecx'] = this
    mem.f(this + 0x40, 10.0, 1.0, rng.uniform(0, 1), rng.uniform(1, 5), rng.uniform(0.1, 1))
    nv = rng.randint(3, 10)
    nf = rng.randint(1, 6)
    ntc = rng.randint(0, 6)
    src = mem.alloc(0xb0, fill=0)
    mem.i(src + 0x28, nv, nf, ntc, 1)
    verts = mem.alloc(nv * 12)
    mem.f(verts, *[rng.uniform(-2, 2) for _ in range(nv * 3)])
    mem.i(src + 0x38, 0 if rng.random() < 1 / 12.0 else verts, mem.alloc(nv * 12))
    fi = mem.alloc(nf * 12)
    mem.i(fi, *[rng.randrange(nv) for _ in range(nf * 3)])
    mem.i(src + 0x40, fi)
    planes = mem.alloc(nf * 16)
    mem.f(planes, *[rng.uniform(-1, 1) for _ in range(nf * 4)])
    mem.i(src + 0x44, planes, mem.alloc(nf * 6 + 8), mem.alloc(nf * 6 + 8))
    mem.i(src + 0x60, mem.alloc(ntc * 8 + 8))
    ship = mem.alloc(0x100)
    mem.i(ship + 0x28, src)
    mem.i(this + 0x2c, ship)
    # the decal geometry
    dst = mem.alloc(0xb0, fill=0)
    dv = rng.randint(0, 6)
    df = rng.randint(0, 4)
    nm = rng.randint(1, 2)
    mem.i(dst + 0x28, dv, df, rng.randint(0, 6), nm)
    blk = lambda n: 0 if rng.random() < 0.4 else mem.alloc(n)
    mem.i(dst + 0x38, blk(dv * 12 + 4), blk(dv * 12 + 4), blk(df * 12 + 4), blk(df * 16 + 4), blk(df * 6 + 4), blk(df * 6 + 4))
    mem.i(dst + 0x58, blk(df + 4))
    mats = mem.alloc(16)
    ml = []
    for _ in range(nm):
        m = mem.alloc(0x100)
        mem.vt(m, 5)
        ml.append(m)
    mem.i(mats, *ml)
    mem.i(dst + 0x5c, mats, blk(64))
    E.RET_OF['indirect:0x%08x' % M(5, 5)] = mem.alloc(0x100)
    decal = mem.alloc(0x100)
    mem.i(decal + 0x28, dst)
    mem.i(this + 0xa0, decal)
    ev = mem.alloc(0x50)
    mem.f(ev, rng.uniform(-2, 2), rng.uniform(-2, 2), rng.uniform(-2, 2))
    if rng.random() < 0.1:
        mem.f(ev + 0x24, 0.01, 0.01, 0.01)
    else:
        mem.f(ev + 0x24, rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))
    args[0] = ev
    args[1] = _f(rng.choice([rng.uniform(0, 1), rng.uniform(1, 10), rng.uniform(1, 10), rng.uniform(10, 20)]))
