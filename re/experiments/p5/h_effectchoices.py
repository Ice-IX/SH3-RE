"""p4emu harness (P5): EffectChoices::Action (0x10006360).  ecx = an EffectChoices (fake class 11: Stop, DeleteMe)
whose condition base (+0x40, fake class 12) has Choose (slot 0) returning, per run (--ret-of in cases.sh), the
object itself (OBJ), another object (CHOICE) or null; target = OBJ (or null in some cases) with a random parent
(fake class 5: RemoveChild), random local / parent world transforms, +8 null or not (the Trace warning), 0..3
controllers after this one (+4) and 0..3 render controllers (+0xa0); CHOICE's Clone (fake class 10, slot 5)
returns CLONE (--ret-of) or null when hopt noclone=1."""
import random

OBJ, CHOICE, CLONE = 0x05900000, 0x05910000, 0x05920000
POPS = {0x06800000 + 12 * 0x1000 + 0 * 16: 8,     # Choose(obj, pos)
        0x06800000 + 5 * 0x1000 + 12 * 16: 12,     # RemoveChild(obj, bool, bool)
        0x06800000 + 11 * 0x1000 + 12 * 16: 0,     # Stop()
        0x06800000 + 11 * 0x1000 + 10 * 16: 0,     # DeleteMe()
        0x06800000 + 10 * 0x1000 + 5 * 16: 0}      # Clone()


def chain(mem, rng, n):
    head = 0
    for _ in range(n):
        c = mem.alloc(0x40)
        mem.vt(c, 11)
        mem.i(c + 4, head)
        head = c
    return head


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 99991 + case)
    this = mem.alloc(0x50)
    mem.vt(this, 11)
    mem.vt(this + 0x40, 12)
    regs['ecx'] = this
    mem.i(this + 4, chain(mem, rng, rng.randint(0, 3)))
    obj = OBJ if rng.random() < 0.9 else 0
    mem.i(this + 0x2c, obj)
    mem.vt(OBJ, 5)
    mem.i(OBJ + 8, 0 if rng.random() < 0.7 else mem.alloc(0x10))
    mem.i(OBJ + 0x1c, mem.alloc(0x10))
    par = mem.alloc(0xb4)
    mem.vt(par, 5)
    mem.f(par + 0x6c, *[rng.uniform(-3, 3) for _ in range(12)])
    mem.i(OBJ + 0x2c, par)
    mem.f(OBJ + 0x38, *[rng.uniform(-3, 3) for _ in range(26)])
    mem.i(OBJ + 0xa0, chain(mem, rng, rng.randint(0, 3)))
    mem.vt(CHOICE, 10)
    mem.vt(CLONE, 5)
    mem.f(CLONE + 0x38, *[rng.uniform(-3, 3) for _ in range(26)])
