"""p4emu harness (P4b): ShipWake::Action 0x1000f860 (float dt).  ecx = a ShipWake (0x190 bytes, generated floats)
with every flag both ways (m_bInit +0x74 unless --hopt init=0/1, m_bEmitting +0x9C, m_bEmit +0xAC, m_bHasPos +0xD8,
m_bStopped +0x110, m_bDisplayLayer[4] +0x160, m_bUseDummyForwardDirection +0x168, m_bRemove +0x180);
the ring buffer consistent: MaxWakeQuads (+0x170) 2..8, m_pVertices (+0x4C) (max + 1) * 0x40 bytes with ages in
[0, 1.2 * TotalWakeTime], m_nFirst (+0x44) and m_nQuads (+0x40) in range, m_nFollow (+0x17C) 0..m_nQuads;
TotalWakeTime (+0x16C) 0.5..5, MinHeight / MaxHeight (+0xA0 / +0xA4) around the ship's height (both tests),
Min / FullOpacitySpeed (+0x114 / +0x118), the speed table (+0x11C, +0x120: 0..4 rows, ascending speeds);
the layer animation: m_nKeys (+0x138) 1..4, m_pKeyTextures (+0x13C), frames (+0x150) near an integer and
speeds (+0x140) so that floor() steps (and wraps past m_nKeys);
m_pRoot (+0xB0): a fake object (class 3: Message(12) answers 0 / 1) with the wave grid (cell sizes +0x36C /
+0x374, height scale +0x370, +0x2D0 -> +0x38 -> a 66 x 65 vertex grid); m_pObject (+0x50): an object whose
geometry (+0x28) has vertex / texcoord / colour blocks and whose controller list head (+0xA0) is a
ShipWakeRender with 4 texture objects (fake class 6: DeleteMe slot 10) or NULL; the target (+0x2C) an object
with a parent; dt 0, small or 0.5."""
import random
import struct

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(3, 3): 12, M(6, 10): 0, M(7, 12): 12, M(8, 12): 12}     # M(8, 12): sGeometry::UpdateDrawList (P4b)


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 8863 + case)
    b = lambda: rng.randint(0, 1)
    this = mem.alloc(0x190)
    regs['ecx'] = this
    init = opts.get('init')
    mem.b(this + 0x74, int(init) if init is not None else b())
    for off in (0x9c, 0xac, 0xd8, 0x110, 0x160, 0x161, 0x162, 0x163, 0x168, 0x180):
        mem.b(this + off, b())
    mx = rng.randint(2, 8)
    n = 2 * mx + 2
    tw = rng.uniform(0.5, 5)
    mem.i(this + 0x170, mx)
    mem.f(this + 0x16c, tw)
    verts = mem.alloc((mx + 1) * 0x40)
    for k in range(n):
        mem.f(verts + 0x20 * k + 0x10, rng.uniform(0, 1.2 * tw))
    mem.i(this + 0x4c, verts)
    nq = rng.randint(0, n)
    mem.i(this + 0x40, nq, rng.randint(0, n - 1))
    mem.i(this + 0x17c, rng.randint(0, nq))
    mem.f(this + 0x48, rng.uniform(0, tw / mx * 1.5))
    # the ship and its height window
    obj = mem.alloc(0x100)
    par = mem.alloc(0x100)
    mem.i(obj + 0x2c, par)
    mem.vt(par, 7)                  # RemoveChild (virtual slot 12)
    y = rng.uniform(-5, 5)
    mem.f(obj + 0x94, y)
    mem.i(this + 0x2c, obj)
    mem.f(this + 0xa0, rng.uniform(-10, 10), rng.uniform(-10, 10))
    mn = rng.uniform(0, 2)
    mem.f(this + 0x114, mn, mn + rng.uniform(0.1, 5))
    ns = rng.randint(0, 4)
    sp = mem.alloc(max(ns, 1) * 0x34)
    s = 0.0
    for k in range(ns):
        s += rng.uniform(0, 4)
        mem.f(sp + 0x34 * k, s)
    mem.i(this + 0x11c, sp, ns)
    # the layer animation
    nk = rng.randint(1, 4)
    mem.i(this + 0x138, nk)
    kt = mem.alloc(16)
    mem.i(kt, *[0 if rng.random() < 0.2 else mem.alloc(0x40) for _ in range(nk)])
    mem.i(this + 0x13c, kt)
    for l in range(4):
        mem.f(this + 0x150 + 4 * l, rng.randint(0, 2 * nk) + rng.uniform(0.8, 0.999))
        mem.f(this + 0x140 + 4 * l, rng.uniform(0, 4))
    mem.i(this + 0x164, 0 if rng.random() < 0.3 else mem.alloc(0x40))
    # the root and its wave grid
    root = mem.alloc(0x380)
    mem.vt(root, 3)
    E.RET_OF['indirect:0x%08x' % M(3, 3)] = b()
    mem.f(root + 0x36c, rng.uniform(1, 300), rng.uniform(0.1, 3), rng.uniform(1, 300))
    gp = mem.alloc(0x40)
    mem.i(root + 0x2d0, gp)
    mem.i(gp + 0x38, mem.alloc(67 * 65 * 12))
    mem.i(this + 0xb0, root)
    # the wake mesh and its render controller
    wobj = mem.alloc(0x100)
    geo = mem.alloc(0x100)
    mem.vt(geo, 8)                  # P4b: UpdateDrawList (slot 12, thiscall, 3 args): without it the generated
                                    # vftable gave an unknown pop and both sides read shifted stack slots
    mem.i(wobj + 0x28, geo)
    mem.i(geo + 0x38, mem.alloc(n * 12))
    mem.i(geo + 0x60, mem.alloc(n * 8), mem.alloc(n * 4))
    if True:                        # (the first frame always creates it)
        rend = mem.alloc(0xb0)
        texs = []
        for _ in range(4):
            if rng.random() < 0.25:
                texs.append(0)
            else:
                t = mem.alloc(0x40)
                mem.vt(t, 6)
                texs.append(t)
        mem.i(rend + 0x90, *texs)
        mem.i(wobj + 0xa0, rend)
    else:
        mem.i(wobj + 0xa0, 0)
    mem.i(this + 0x50, wobj)
    args[0] = _f(rng.choice([0.0, rng.uniform(0.01, 0.1), 0.5]))
