"""p4emu harness: ParticleGenerator's updaters, UpdateBitmapParticle (Particles 0x10006cb0) and
UpdateObjectParticle (0x100079a0): args (particle data, description, generator, dt).

The particle is new (age 0: the creation path, sometimes dying at once), alive (0 < age < 1) or dead;
the description has every flag both ways (LocalMovement, Blending, Alignement 0..3 and 4, fRefMax 0 or set,
Renormalize, bRotate, Forward, Run 0..2, Frames 0..5) and OverLife / colour key tables either constant
(LifeTime[0] >= 1) or increasing; the generator has a target object (world matrix, geometry bounding box).
Use with --follow of MatVec / Random / OverLife / ColorOverLife (image helpers, MATCH).
--hopt kind=object for UpdateObjectParticle."""
import random

import emucheck as E

CLS_PARENT, CLS_TEMPLATE = 7, 8
M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(CLS_PARENT, 12): 12, M(CLS_TEMPLATE, 5): 0}     # sObject::RemoveChild(o, bool, bool); Clone()
PARAMS_BMP =(0x34, 0x6c, 0xa4, 0xdc, 0x1bc, 0x1f4)
PARAMS_OBJ = (0x34, 0x6c, 0xa4, 0xdc)


def keys(rng, mem, at, n, stride):
    if rng.random() < 0.25:
        ts = [rng.uniform(1.0, 2.0)] + [rng.uniform(0, 1) for _ in range(n - 1)]
    else:
        ts = sorted(rng.uniform(0, 1) for _ in range(n))
        if rng.random() < 0.2:
            ts[-1] = 1.0
    for k, t in enumerate(ts):
        mem.f(at + k * stride, t)


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7121 + case)
    obj = opts.get('kind') == 'object'
    p = mem.alloc(0xe0)
    d = mem.alloc(0x270)
    g = mem.alloc(0x110)
    r = rng.random()
    age = 0.0 if r < 0.45 else (rng.uniform(0, 1) if r < 0.9 else rng.uniform(1, 2))
    mem.f(p + 4, age, rng.uniform(0.05, 3) if rng.random() < 0.85 else rng.uniform(20, 200))
    mem.f(p + 0x0c, *[rng.uniform(-3, 3) for _ in range(0x54 // 4)])         # size .. xf
    mem.f(p + 0x60, rng.uniform(-2, 2))
    if not obj:
        mem.f(p + 0x94, rng.uniform(0, 2), rng.uniform(0, 2))                 # randTime, timer
        mem.i(p + 0xcc, rng.randint(0, 5), rng.choice([-1, 0, 1, 1]))
        mem.f(p + 0xd4, rng.uniform(0, 3))
    else:
        # the live clone (null sometimes), its parent (null or an object with RemoveChild), the template
        # object (null sometimes) whose Clone returns a fresh object
        o = 0 if rng.random() < 0.1 else mem.alloc(0xb4)
        if o:
            par = 0 if rng.random() < 0.3 else mem.alloc(0xb4)
            if par:
                mem.vt(par, CLS_PARENT)
            mem.i(o + 0x2c, par)
            mem.f(o + 0x38, *[rng.uniform(-2, 2) for _ in range(12)])
        mem.i(p + 0x64, o)
        tmpl = 0 if rng.random() < 0.1 else mem.alloc(0xb4)
        if tmpl:
            mem.vt(tmpl, CLS_TEMPLATE)
            clone = mem.alloc(0xb4)
            mem.f(clone + 0x38, *[rng.uniform(-2, 2) for _ in range(12)])
            E.RET_OF['indirect:0x%08x' % M(CLS_TEMPLATE, 5)] = clone
        mem.i(d + 0x18c, tmpl)
    for base in (PARAMS_OBJ if obj else PARAMS_BMP):
        mem.f(d + base, rng.uniform(-2, 2), rng.uniform(0, 1))
        keys(rng, mem, d + base + 8, 6, 8)
        for j in range(6):
            mem.f(d + base + 8 + 8 * j + 4, rng.uniform(-3, 3))
    mem.i(d, rng.choice([0, 1, 2]))                                         # Blending
    mem.f(d + 0x114, *[rng.uniform(-1, 1) for _ in range(3 + 9)])           # SpinAxis, InitialRot
    mem.i(d + 0x144, rng.choice([0, 1, 2, 3, 0, 1, 4]))                     # Alignement
    mem.f(d + 0x148, *[rng.uniform(-1, 1) for _ in range(6)])               # Direction, SpeedDirection
    a, b = sorted((rng.uniform(0, 1), rng.uniform(0, 1)))
    mem.f(d + 0x160, a, b, rng.uniform(0, 1), rng.uniform(1, 2), rng.uniform(0, 2), rng.uniform(0, 1))
    mem.b(d + 0x188, rng.randint(0, 1), rng.randint(0, 1))                 # Renormalize, bRotate
    if not obj:
        mem.i(d + 0x18c, rng.choice([0, 1, 2, 3]))                          # Run
        mem.f(d + 0x190, rng.uniform(0, 1), rng.uniform(0, 1), 0.0 if rng.random() < 0.5 else rng.uniform(0, 1))
        mem.i(d + 0x19c, rng.randint(0, 3), rng.choice([0, 1, 2, 4, 5]), rng.randint(1, 3), rng.randint(1, 3))
        mem.f(d + 0x1ac, rng.uniform(0, 60))
        mem.b(d + 0x1b0, rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1), rng.randint(0, 1))
        mem.f(d + 0x1b8, rng.uniform(0.5, 2))
        keys(rng, mem, d + 0x22c, 6, 8)
        for j in range(6):
            mem.i(d + 0x22c + 8 * j + 4, rng.getrandbits(32))
        mem.f(d + 0x25c, rng.uniform(0.1, 1), rng.uniform(0.1, 1))
    # generator: target object with a world transform and a geometry bounding box
    to = mem.alloc(0xb4)
    mem.i(g + 0x2c, to)
    mem.f(to + 0x6c, *[rng.uniform(-1, 1) for _ in range(9)] + [rng.uniform(-50, 50) for _ in range(3)])
    geo = mem.alloc(0xb0)
    mem.i(to + 0x28, geo)
    mem.f(geo + 0x70, *([rng.uniform(-5, 0) for _ in range(3)] + [rng.uniform(0, 5) for _ in range(3)]))
    mem.f(g + 0x44, *[rng.uniform(0.2, 2) for _ in range(7)])               # the global scales
    mem.f(g + 0x84, rng.uniform(0, 3), rng.uniform(0, 90))                  # EmissionArea
    mem.f(g + 0xc4, *[rng.uniform(-3, 3) for _ in range(15)])               # winds, velocities, LastPos
    mem.f(g + 0x100, *[rng.uniform(-50, 50) for _ in range(3)])             # m_Pos
    if rng.random() < 0.08:            # a particle at rest: v . v below 1e-5 (MOTIONALIGNED keeps its matrix)
        mem.f(p + 0x14, 0.0, 0.0, 0.0, 0.0, 0.0)
        mem.f(p + 0x60, 0.0)
        mem.f(g + 0xc4, *([0.0] * 12))
    args[0], args[1], args[2] = p, d, g
    args[3] = E.gen_value(rng, 'f:0:0.5') if rng.random() < 0.9 else 0
