"""p4emu harness (P5): BirdCtrl (SH3Controllers): UpdateFlock 0x10001680, FindBirdGroup 0x10002020, Action
0x10002960.  ecx = a BirdCtrl with ten birds placed close together (so the neighbour weights are > 0, some
above the repulsion threshold), random headings / speeds / angles (some beyond +-2 pi, for the wraps), some birds
low over the sea (y <= 2.1, y < 0.1); g_pBirdRoot (--set in cases.sh) -> a root whose +0x7f8 is the player
object; the player's unit list (FindBypID -> L, L->First() -> E0, both fixed addresses given by --ret-of in
cases.sh) is a chain of 0..4 entries whose controllers' IsKindOf (fake classes 7: true, 8: false) and units
(null or an object with a position and a geometry radius) vary per case."""
import random

L, E0, ROOT = 0x05800000, 0x05810000, 0x05820000
BIRD, CLONE, SOUND = 0x05830000, 0x05840000, 0x05850000     # FindByName / Clone / FindByID results (--ret-of)
CLS_L, CLS_T, CLS_F = 6, 7, 8


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 2654435761 + case)
    this = mem.alloc(0x5b0)
    mem.vt(this, 9)
    regs['ecx'] = this
    c = [rng.uniform(-3, 3), rng.uniform(0, 6), rng.uniform(-3, 3)]
    for i in range(10):
        b = this + 0x40 + 0x70 * i
        p = [c[0] + rng.uniform(-0.6, 0.6), max(-0.5, c[1] + rng.uniform(-0.6, 0.6)), c[2] + rng.uniform(-0.6, 0.6)]
        if rng.random() < 0.15:
            p[1] = rng.choice([0.05, -0.2, 1.0, 2.0])
        mem.f(b, *p)
        mem.f(b + 0x0c, *[rng.uniform(-1, 1) for _ in range(3)])
        mem.f(b + 0x34, rng.uniform(0.05, 1.2), rng.uniform(-9, 9), rng.uniform(-1, 1), rng.uniform(-9, 9),
              rng.uniform(-0.1, 0.1))
    objs = []
    for i in range(10):
        o = mem.alloc(0xb4)
        mem.vt(o, 5)
        mem.f(o + 0x38, *[rng.uniform(-3, 3) for _ in range(26)])
        objs.append(o)
    mem.i(this + 0x4a0, *objs)
    mem.f(this + 0x4c8, *[rng.uniform(-20, 20) for _ in range(3)])
    mem.i(this + 0x4f0, rng.choice([0, 1, 2, 3]), 0 if rng.random() < 0.3 else objs[0])
    mem.f(this + 0x524, rng.choice([rng.uniform(-5, 50), rng.uniform(150.5, 300)]))   # the mode timer, past 150 too
    mem.b(this + 0x528, rng.randint(0, 1))
    mem.f(this + 0x52c, *[rng.uniform(-20, 20) for _ in range(3)])
    mem.b(this + 0x584, rng.randint(0, 1))
    mem.f(this + 0x588, *[rng.uniform(-1, 1) for _ in range(3)])
    mem.f(this + 0x594, rng.uniform(-5, 30))
    mem.b(this + 0x598, rng.randint(0, 1))
    mem.i(this + 0x59c, 0 if rng.random() < 0.5 else mem.alloc(0x40))
    mem.f(this + 0x5a0, rng.uniform(-5, 30))
    mem.b(this + 0x5a4, rng.randint(0, 1))
    # the controller's object (Action): geometry null or not, a parent, a controller list
    tgt = mem.alloc(0xb4)
    mem.vt(tgt, 5)
    mem.i(tgt + 0x28, 0 if rng.random() < 0.3 else mem.alloc(0xb0))
    mem.i(tgt + 0x2c, mem.alloc(0xb4))
    mem.i(tgt + 0x24, mem.alloc(0x40))
    mem.f(tgt + 0x38, *[rng.uniform(-3, 3) for _ in range(13)])
    mem.i(this + 0x2c, tgt)
    mem.f(this + 0x550, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.vt(BIRD, 10)
    mem.vt(CLONE, 5)
    mem.vt(SOUND, 15)
    if rng.random() < 0.2:
        mem.i(this + 0x4a0, 0)          # no bird objects (Action returns early)
    # the world root and the player
    root = ROOT
    player = mem.alloc(0xb4)
    mem.vt(player, 5)
    mem.f(player + 0x38, *[rng.uniform(-30, 30) for _ in range(26)])
    if opts.get('pfar'):        # eosB: the player (+0x5c position) beyond 100 / 160 m of every bird and target
        mem.f(player + 0x5c, *[float(opts['pfar']) + rng.uniform(-5, 5) for _ in range(3)])
    mem.i(root + 0x7f8, player)
    mem.i(root + 0xb8, mem.alloc(0x40))
    # the unit grid (+0x79c): 0..6 units with cells near the player's cell and a speed (+0xb8) of either sign
    grid = mem.alloc(0x70)
    nu = rng.randint(0, 6)
    items = mem.alloc(4 * max(nu, 1))
    us = []
    cx, cz = rng.randint(-5, 5), rng.randint(-5, 5)
    for _ in range(nu):
        u = mem.alloc(0xd0)
        mem.f(u + 0x38, *[rng.uniform(-50, 50) for _ in range(13)])
        mem.f(u + 0xb8, rng.choice([0.0, rng.uniform(-3, 3)]))
        mem.i(u + 0xc4, cx + rng.randint(-3, 3), cz + rng.randint(-3, 3))
        us.append(u)
    if us:
        mem.i(items, *us)
    mem.i(grid, items, nu)
    mem.i(grid + 0x60, cx, cz)
    mem.i(root + 0x79c, grid)
    mem.i(player + 0x24, mem.alloc(0x40))
    mem.i(root, 0x0, 0x0)
    # the unit list
    mem.vt(L, CLS_L)
    n = rng.randint(0, 4)
    if opts.get('units') is not None:
        n = int(opts['units'])
    e = E0
    for k in range(n):
        ctl = mem.alloc(0x40)
        cls = rng.choice([CLS_T, CLS_T, CLS_F])
        mem.vt(ctl, CLS_T if opts.get('allT') else cls)
        u = 0
        if rng.random() < 0.8 or opts.get('allT'):
            u = mem.alloc(0xb4)
            g = mem.alloc(0xb0)
            mem.f(g + 0x94, rng.uniform(0.1, 3))
            mem.i(u + 0x28, g)
            far = 1000.0 if (opts.get('far') and k > 0) else 0.0
            mem.f(u + 0x5c, *[c[j] + far + rng.uniform(-4, 4) for j in range(3)])
            mem.f(u + 0x90, *[c[j] + rng.uniform(-4, 4) for j in range(3)])
        mem.i(ctl + 0x2c, u)
        nxt = 0 if k == n - 1 else mem.alloc(0x10)
        mem.i(e, 0, nxt, 0, ctl)
        e = nxt
    if n == 0:
        ctl = mem.alloc(0x40)
        mem.vt(ctl, CLS_F)
        mem.i(E0, 0, 0, 0, ctl)
    import struct
    dt = rng.choice([0.0, rng.uniform(0.001, 0.2), rng.uniform(0.2, 3)])
    args[0] = struct.unpack('<I', struct.pack('<f', dt))[0]
