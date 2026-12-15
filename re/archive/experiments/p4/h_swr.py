"""p4emu harness (P4b): ShipWakeRender::BeforeRender 0x10011370 (sCamera *cam, Transform3D *tr, bool render).
ecx = a ShipWakeRender (generated floats: scales, offsets) with m_bSkip (+0xA4) both ways, m_pRoot (+0xA0) NULL
in 1 case of 4, else a fake object (class 3: Message(10) answers 0 / 1); m_pTexture[4] (+0x90) generated
pointers; the target (+0x2C) an object whose geometry (+0x28) has a material list (+0x5C) -> a material with
textures (+0x50, +0x54) equal to the m_pTexture values or not; the camera's world position placed so that the
distance fade (100..150) and the grazing-angle fade both take every branch (and a fade of 0)."""
import random
import struct

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(3, 3): 12}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 3203 + case)
    this = mem.alloc(0xb0)
    regs['ecx'] = this
    mem.b(this + 0xa4, rng.randint(0, 1))
    texs = [mem.alloc(0x40) for _ in range(4)]
    mem.i(this + 0x90, *texs)
    if rng.random() < 0.25:
        mem.i(this + 0xa0, 0)
    else:
        root = mem.alloc(0x40)
        mem.vt(root, 3)
        mem.i(this + 0xa0, root)
        E.RET_OF['indirect:0x%08x' % M(3, 3)] = rng.randint(0, 1)
    obj = mem.alloc(0x100)
    geo = mem.alloc(0x100)
    mat = mem.alloc(0x100)
    mats = mem.alloc(8)
    mem.i(mats, mat)
    mem.i(obj + 0x28, geo)
    mem.i(geo + 0x5c, mats)
    mem.i(mat + 0x50, texs[rng.choice([0, 2])] if rng.random() < 0.5 else 0, texs[rng.choice([1, 3])] if rng.random() < 0.5 else 0)
    mem.i(this + 0x2c, obj)
    # positions: obj at the origin with its geometry centre 0, the camera at distance d, height y
    mem.f(obj + 0x90, 0, 0, 0)
    mem.f(geo + 0x88, 0, 0, 0)          # centre (sGeometry +0x88)
    radius = rng.uniform(0, 160)
    mem.f(geo + 0x94, radius)           # radius (sGeometry +0x94)
    d = rng.choice([rng.uniform(0, 100), rng.uniform(100, 150), rng.uniform(150, 300)])
    y = rng.uniform(-1, 1) * d * rng.choice([0.01, 0.05, 0.5])
    x = (max(d * d - y * y, 0)) ** 0.5
    cam = mem.alloc(0x200)
    mem.f(cam + 0x90, x, y, 0)
    args[0] = cam
    args[1] = mem.alloc(0x40)           # tr: generated floats
