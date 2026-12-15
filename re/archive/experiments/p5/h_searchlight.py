"""p4emu harness (P5): SearchLightEffect::Action (0x1000dd40) and ::AfterRender (0x1000e510).  ecx = a
SearchLightEffect with random corners / spot / angle / range / colour, m_bInit and m_bSpot 0/1, m_fA <= 0 or
not, a sea pointer null or not (with or without its waves object), a light sObject whose parent is null or not;
target -> an sObject (visible 0/1, random world transform, the world row y small in some cases so the
|wy| < 1e-5 clamp runs); arg1 (AfterRender) = a camera with a random world transform and viewport."""
import random

OBJ_CLS = 5
# sObject vftable [11] AddChild (1 arg), [12] RemoveChild (3 args), thiscall callee-pop
POPS = {0x06800000 + OBJ_CLS * 0x1000 + 11 * 16: 4, 0x06800000 + OBJ_CLS * 0x1000 + 12 * 16: 12}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 15485863 + case)
    this = mem.alloc(0x190)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.vt(obj, OBJ_CLS)
    mem.i(this + 0x2c, obj)
    w = [rng.uniform(-1, 1) for _ in range(12)]
    if rng.random() < 0.2:
        w[3] = w[4] = w[5] = 0.0
        w[4] = rng.choice([0.0, 1e-7, -1e-7])
    mem.f(obj + 0x6c, *w)
    mem.b(obj + 0x9c, 1)
    mem.b(obj + 0xaf, rng.randint(0, 1))
    mem.f(this + 0x40, rng.uniform(5, 120))
    mem.f(this + 0x44, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.f(this + 0x74, *[rng.uniform(-4, 4) for _ in range(60)])
    mem.i(this + 0x164, rng.getrandbits(32))
    sea = 0
    if rng.random() < 0.6:
        sea = mem.alloc(0x40)
        mem.i(sea, rng.choice([0, rng.getrandbits(32)]))
    mem.i(this + 0x168, sea, 0)
    mem.f(this + 0x170, rng.choice([rng.uniform(0.05, 0.5), rng.uniform(10, 500)]), rng.choice([0.0, -1.0, rng.uniform(0.1, 3)]),
          rng.choice([rng.uniform(0, 3), rng.uniform(-3, -0.01)]), rng.uniform(0.01, 1))
    light = mem.alloc(0xb4)
    mem.vt(light, OBJ_CLS)
    par = 0 if rng.random() < 0.5 else mem.alloc(0xb4)
    if par:
        mem.vt(par, OBJ_CLS)
    mem.i(light + 0x2c, par)
    mem.i(this + 0x180, light)
    mem.b(this + 0x184, 0 if rng.random() < 0.3 else 1, rng.randint(0, 1))
    cam = mem.alloc(0x180)
    mem.f(cam + 0x6c, *[rng.uniform(-3, 3) for _ in range(12)])
    mem.i(cam + 0xc4, rng.randint(0, 100), 0, rng.randint(200, 1000))
    args[0] = cam
    args[1] = mem.alloc(0x34)
    args[2] = rng.randint(0, 1)
