"""p4emu harness (P5): Flag::Action (0x10007a60).  ecx = a Flag whose list links are those of the only controller
of its object (pprev == &obj->controllers, next null, obj+0xa0 null) in most cases, else broken (the error
message); the object's geometry (fake class 1) has a draw list (+0xa0) or not, a source chain or not; the sea
(+0x40) null or an object with a viewer (+0xc4 -> +0x2240 object), wind vector and speed; m_f44 above 9.9e7 (first
frame) or not; g_nFlagFrame / g_pFlagGeom set per run in cases.sh."""
import random
import struct

GEO = 1
POPS = {0x06800000 + GEO * 0x1000 + 10 * 16: 0, 0x06800000 + GEO * 0x1000 + 11 * 16: 16,
        0x06800000 + GEO * 0x1000 + 9 * 16: 4, 0x06800000 + GEO * 0x1000 + 12 * 16: 12}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7777777 + case)
    this = mem.alloc(0x60)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.vt(obj, 5)
    mem.i(this + 0x2c, obj)
    # the error arm calls through the data import WriteMessage (a function pointer variable): not emulable
    # (the fake import area holds stub code), compared by reading in P5.md; hopt err=1 forces the error arm
    ok = opts.get('err') != '1'
    mem.i(this + 4, 0 if ok or rng.random() < 0.5 else mem.alloc(0x10))
    mem.i(this + 8, obj + 0x24 if ok else mem.alloc(0x10))
    mem.i(obj + 0xa0, 0 if ok or rng.random() < 0.5 else mem.alloc(0x40))
    mem.f(obj + 0x38, *[rng.uniform(-3, 3) for _ in range(26)])
    par = mem.alloc(0xb4)
    mem.f(par + 0x6c, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.i(obj + 0x2c, par)
    g = mem.alloc(0xb0)
    mem.vt(g, GEO)
    mem.i(obj + 0x28, g)
    mem.i(g + 0x2c, rng.randint(1, 50), 0, rng.randint(0, 4))
    mem.f(g + 0x88, *[rng.uniform(-3, 3) for _ in range(4)])
    src = 0
    for _ in range(rng.choice([0, 0, 1, 2])):
        s = mem.alloc(0xb0)
        mem.vt(s, GEO)
        mem.i(s + 0x98, src)
        src = s
    mem.i(g + 0x98, src)
    mem.i(g + 0xa0, 0 if rng.random() < 0.5 else mem.alloc(0x10))
    sea = 0
    if rng.random() < 0.8:
        sea = mem.alloc(0x400)
        vw = mem.alloc(0x2300)
        view = mem.alloc(0xb4)
        mem.f(view + 0x90, *[rng.uniform(-50, 50) for _ in range(3)])
        mem.i(vw + 0x2240, view)
        mem.i(sea + 0xc4, vw)
        mem.f(sea + 0x3d0, rng.uniform(0, 15))
        mem.f(sea + 0x3e8, *[rng.uniform(-1, 1) for _ in range(3)])
    mem.i(this + 0x40, sea)
    mem.f(this + 0x44, *([1e8] if rng.random() < 0.3 else [rng.uniform(-50, 50)]), *[rng.uniform(-5, 5) for _ in range(5)])
    dt = rng.choice([0.0, rng.uniform(0.001, 0.9), rng.uniform(1, 3)])
    args[0] = struct.unpack('<I', struct.pack('<f', dt))[0]
