"""p4emu harness: ParticleGenerator::Action (Particles 0x10008960) and FastParticleGenerator::Action (0x10003eb0,
--hopt kind=fast).  ecx: the generator with a target object (visible 0/1, matrix-valid flag 0xb1 bit 4 both ways,
the sector walk up a parent chain of 0..3 objects whose IsKindOf(9) answers 0/1, geometry null or not, the
bounding-box flag 0xae bit 0x80 both ways, children for NoDeleteChildren), an owner whose Message(0xc) answers
0/1, m_bDead / m_bInit / m_bShipWake / m_Transparent / m_NoDeleteChildren both ways, RunMode 0..2, an age near 1
and a life time that is sometimes below 1e-5; dt 0 or not."""
import random

import emucheck as E

CLS_OWNER, CLS_PARENT, CLS_OBJ, CLS_GEO = 2, 10, 9, 1
M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(CLS_OWNER, 3): 12, M(CLS_OBJ, 2): 4, M(CLS_OBJ, 12): 12, M(CLS_GEO, 10): 0, M(CLS_GEO, 11): 16}
for _k in range(4):
    POPS[M(CLS_PARENT + _k, 2)] = 4          # IsKindOf(id)
    POPS[M(CLS_PARENT + _k, 12)] = 12        # RemoveChild(o, bool, bool)


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 5501 + case)
    fast = opts.get('kind') == 'fast'
    this = mem.alloc(0x110)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.vt(obj, CLS_OBJ)
    E.RET_OF['indirect:0x%08x' % M(CLS_OBJ, 2)] = rng.choice([0, 0, 1])
    mem.i(this + 0x2c, obj)
    mem.f(obj + 0x6c, *[rng.uniform(-1, 1) for _ in range(9)] + [rng.uniform(-50, 50) for _ in range(3)])
    mem.b(obj + 0xae, rng.getrandbits(8), 0 if rng.random() < 0.08 else 1, rng.getrandbits(8), rng.getrandbits(8))
    # parent chain (sector walk) of 0..3 objects; IsKindOf answers per object
    depth = rng.randint(0, 3)
    cur = obj
    for k in range(depth):
        par = mem.alloc(0xb4)
        mem.vt(par, CLS_PARENT + k)
        E.RET_OF['indirect:0x%08x' % M(CLS_PARENT + k, 2)] = rng.choice([0, 0, 1])
        mem.i(cur + 0x2c, par)
        cur = par
    mem.i(cur + 0x2c, 0)
    if depth == 0 and rng.random() < 0.3:
        mem.i(obj + 0x2c, 0)             # no parent at all (the sector walk stops at once)
    elif depth == 0:
        # Action's end may call obj->parent->RemoveChild: give it a parent even without a walk
        par = mem.alloc(0xb4)
        mem.vt(par, CLS_PARENT)
        E.RET_OF['indirect:0x%08x' % M(CLS_PARENT, 2)] = 1
        mem.i(obj + 0x2c, par)
        mem.i(par + 0x2c, 0)
    # children (NoDeleteChildren)
    prev = None
    for k in range(rng.randint(0, 2)):
        ch = mem.alloc(0xb4)
        mem.i(ch + 0x34, 0)
        if prev is None:
            mem.i(obj + 0x30, ch)
        else:
            mem.i(prev + 0x34, ch)
        prev = ch
    if prev is None:
        mem.i(obj + 0x30, 0)
    if rng.random() < 0.2:
        mem.i(obj + 0x28, 0)
    else:
        geo = mem.alloc(0xb0)
        mem.vt(geo, CLS_GEO)              # DeleteMe (+0x28), CreateDrawList (+0x2c)
        mem.i(obj + 0x28, geo)
        mem.f(geo + 0x70, *([rng.uniform(-5, 0) for _ in range(3)] + [rng.uniform(0, 5) for _ in range(3)]))
    owner = mem.alloc(0x40)
    mem.vt(owner, CLS_OWNER)
    mem.i(this + (0xa4 if fast else 0xc0), owner)
    E.RET_OF['indirect:0x%08x' % M(CLS_OWNER, 3)] = rng.choice([0, 0, 0, 1])
    if fast:
        # FastParticleGenerator asks Message(0xc) and Message(0xe): real code answering each one
        # (mov eax,[esp+4]; cmp eax,0xc; je +6; mov eax,VE; ret 12; mov eax,VC; ret 12)
        import struct
        vc, ve = rng.choice([0, 0, 1]), rng.choice([0, 1])
        code = (b'\x8b\x44\x24\x04\x83\xf8\x0c\x74\x08' + b'\xb8' + struct.pack('<I', ve) + b'\xc2\x0c\x00' +
                b'\xb8' + struct.pack('<I', vc) + b'\xc2\x0c\x00')
        E.INTRINSICS['indirect:0x%08x' % M(CLS_OWNER, 3)] = code
    mem.i(this + 0x40, rng.choice([0, 1, 2, 3]))                               # RunMode (3: no case)
    mem.f(this + 0x44, *[rng.uniform(0.2, 2) for _ in range(7)])
    mem.f(this + 0x60, rng.choice([rng.uniform(0.5, 20), 0.0, 1e-6]))          # LifeTime
    mem.f(this + 0x64, *[rng.uniform(-3, 3) for _ in range(6)])
    mem.f(this + 0x80, rng.uniform(0.9, 1.05))                                 # age
    mem.b(this + 0x8c, rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1))
    mem.b(this + 0x94, rng.randint(0, 1))
    if fast:
        n = rng.randint(0, 2)
        arr = mem.alloc(0x190 * 2)
        mem.i(this + 0x98, arr, n)
        for k in range(2):
            b = arr + 0x190 * k
            mx = rng.randint(1, 6)
            mem.i(b + 0x14, mx if rng.random() < 0.8 else rng.choice([0, -2]))   # <= 0: counted as 1
            mem.i(b + 0xd0, 0 if rng.random() < 0.25 else rng.randint(1, mx))
            mem.i(b + 0xe0, rng.randint(0, mx + 1), rng.choice([0, rng.randint(0, mx - 1)]), rng.randint(0, 6))
        mem.f(this + 0xfc, rng.choice([rng.uniform(0, 100), rng.uniform(9999.9, 10000.1)]))
        if mem.ovl.get(obj + 0x28) is not None:
            g_ = int.from_bytes(mem.ovl[obj + 0x28][:4], 'little')
            if g_:
                tc = mem.alloc(16 * 32)
                mem.f(tc, *[rng.uniform(0, 100) for _ in range(4 * 32)])
                mem.i(g_ + 0x60, tc)
        mem.b(this + 0xf0, 0 if rng.random() < 0.5 else 1)                    # m_bInit
        mem.f(this + 0xf4, rng.choice([0.0, rng.uniform(1, 400)]))             # MaxParticleSize
        mem.b(this + 0xf9, rng.randint(0, 1))                                  # m_bShipWake
    else:
        mem.i(this + 0x98, mem.alloc(0x264), rng.randint(0, 2), mem.alloc(0x190), rng.randint(0, 2))
        mem.b(this + 0x10c, 0 if rng.random() < 0.5 else 1, rng.randint(0, 1))
    mem.f(this + 0xc4 if not fast else this + 0xa8, *[rng.uniform(-3, 3) for _ in range(15)])
    args[0] = 0 if rng.random() < 0.1 else E.gen_value(rng, 'f:-0.1:0.5')
