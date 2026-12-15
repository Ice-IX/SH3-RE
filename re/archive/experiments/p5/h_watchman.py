"""p4emu harness (P5): WatchMan::Turn (0x10012880) and ::Action (0x10012a20).  ecx = a WatchMan: m_bActive 0/1,
left == right or not, a target angle > 0 / <= 0 / NaN, angle inside / left / right of the sector, the reference
object (+0xa8) null (first Action: the parent chain is walked to the first object whose IsKindOf(9), fake class
16 slot 2 -> --ret-of, is true: CHAIN objects of class 17 return false) or set; random rest transform."""
import random
import struct

POPS = {0x06800000 + 16 * 0x1000 + 2 * 16: 4, 0x06800000 + 17 * 0x1000 + 2 * 16: 4}


def f(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 424242 + case)
    this = mem.alloc(0xb0)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.vt(obj, 17)
    mem.f(obj + 0x38, *[rng.uniform(-2, 2) for _ in range(26)])
    mem.i(this + 0x2c, obj)
    o = obj
    for _ in range(rng.randint(0, 3)):          # parents that are not the unit (IsKindOf(9) false)
        p = mem.alloc(0xb4)
        mem.vt(p, 17)
        mem.f(p + 0x38, *[rng.uniform(-2, 2) for _ in range(26)])
        mem.i(o + 0x2c, p)
        o = p
    top = mem.alloc(0xb4)
    mem.vt(top, 16)
    mem.f(top + 0x38, *[rng.uniform(-2, 2) for _ in range(26)])
    mem.i(o + 0x2c, top)
    left = rng.uniform(-90, 0)
    right = left if rng.random() < 0.1 else rng.uniform(0, 90)
    mem.f(this + 0x44, rng.uniform(0, 30), left, right, rng.uniform(-120, 120))
    mem.b(this + 0x54, 0 if rng.random() < 0.2 else 1)
    mem.i(this + 0x58, rng.choice([1, -1, 0]))
    tgt = rng.choice([rng.uniform(0.01, 3), 0.0, -1.0, float('nan') if rng.random() < 0.1 else 2.0])
    ang = rng.choice([rng.uniform(-2, 2), left * 0.0174533 - 0.1, right * 0.0174533 + 0.1, rng.uniform(-2, 2)])
    mem.i(this + 0x5c, f(ang), f(tgt))
    mem.f(this + 0x64, rng.uniform(-3, 3))
    mem.f(this + 0x68, *[rng.uniform(-1, 1) for _ in range(13)])
    mem.f(this + 0x9c, *[rng.uniform(-3, 3) for _ in range(3)])
    mem.i(this + 0xa8, 0 if rng.random() < 0.4 else top)
    args[0] = f(rng.choice([0.0, rng.uniform(0.001, 0.1), rng.uniform(0.1, 1)]))
