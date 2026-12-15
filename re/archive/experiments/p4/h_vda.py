"""p4emu harness (P4b): VisualDamage::Action 0x10013820 (float dt).  ecx = a VisualDamage (generated floats) with
m_bLoaded (+0x9C) both ways (--hopt loaded=0/1 fixes it), the two texture names (+0x5C, +0x7C) short NUL-terminated
strings (the path buffer is 0x80 bytes), m_pDecal (+0xA0) an object whose geometry (+0x28) has numMaterials (+0x34)
0..3 and materials (+0x5C) -> sMaterial blocks (alpha +0x94 in [0, 1], colour +0x?? generated); the target
(+0x2C) a ship with a geometry (generated bounding box); dt 0 or small."""
import random
import struct


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7349 + case)
    this = mem.alloc(0xb0)
    regs['ecx'] = this
    ld = opts.get('loaded')
    mem.b(this + 0x9c, int(ld) if ld is not None else rng.randint(0, 1))
    for off in (0x5c, 0x7c):
        name = ''.join(rng.choice('abcdefgh_') for _ in range(rng.randint(0, 12))) + '.tga'
        mem.raw(this + off, name.encode() + b'\0')
    decal = mem.alloc(0x100)
    geo = mem.alloc(0x100)
    n = rng.randint(0, 3)
    mats = mem.alloc(16)
    ptrs = []
    for _ in range(n):
        m = mem.alloc(0x100)
        ptrs.append(m)
    if ptrs:
        mem.i(mats, *ptrs)
    mem.i(decal + 0x28, geo)
    mem.i(geo + 0x34, n)
    mem.i(geo + 0x5c, mats)
    mem.i(this + 0xa0, decal)
    ship = mem.alloc(0x100)
    mem.i(ship + 0x28, mem.alloc(0x100))
    mem.i(this + 0x2c, ship)
    args[0] = _f(0.0 if rng.random() < 0.2 else rng.uniform(0.001, 0.2))
