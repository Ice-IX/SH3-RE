"""p4emu harness (P5): MoveCannon::Action (0x1000bb20) and ::Message (0x1000be10, hopt fn=msg).  ecx = a MoveCannon
(m_bFound 0/1, m_b7D / m_bLookAtHorizon 0/1, traverse rate m_f74 of both signs, small or large, NaN in a few
cases, ranges); its m_Gun's Get() (stub) returns GUN (fixed, fake class 13: SetBearing +0x7c, SetElevation
+0x80, Action +0x24, ElevationFor +0x84, RangeFor +0x88) or null per run (--ret-of in cases.sh); GUN's flags
+0x130 bit 0 varied, its +0x84 sight object with a random transform at +0x8c, +0x2c object, +0x158 object.
The sight controller m_pSight (+0x70, fake class 11: Reset/Stop/Action) null or not.  Message: msg one of the
handled ids / other, a = a float (both signs, NaN in a few cases)."""
import random
import struct

GUN = 0x05a00000
POPS = {0x06800000 + 13 * 0x1000 + 31 * 16: 4, 0x06800000 + 13 * 0x1000 + 32 * 16: 4,
        0x06800000 + 13 * 0x1000 + 9 * 16: 4, 0x06800000 + 13 * 0x1000 + 33 * 16: 8,
        0x06800000 + 13 * 0x1000 + 34 * 16: 4,
        0x06800000 + 11 * 0x1000 + 11 * 16: 0, 0x06800000 + 11 * 0x1000 + 12 * 16: 0,
        0x06800000 + 11 * 0x1000 + 9 * 16: 4,
        0x06800000 + 14 * 0x1000 + 11 * 16: 0, 0x06800000 + 14 * 0x1000 + 12 * 16: 0}


def f2i(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 3333331 + case)
    this = mem.alloc(0xa0)
    mem.vt(this, 14)
    regs['ecx'] = this
    obj = mem.alloc(0xb4)
    mem.i(this + 0x2c, obj)
    par = mem.alloc(0xb4)
    mem.f(par + 0x6c, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.i(obj + 0x2c, par)
    mem.i(par + 0x2c, 0)
    mem.f(obj + 0x38, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.b(this + 0x40, 1 if rng.random() < 0.85 else 0)
    sight = 0
    if rng.random() < 0.7:
        sight = mem.alloc(0x40)
        mem.vt(sight, 11)
    v74 = rng.choice([rng.uniform(-0.05, 0.05), rng.uniform(-30, 30), 0.0, float('nan')] if rng.random() < 0.1
                     else [rng.uniform(-0.05, 0.05), rng.uniform(-30, 30), 0.0])
    mem.i(this + 0x70, sight, f2i(v74))
    mem.f(this + 0x78, rng.uniform(-1, 1))
    mem.b(this + 0x7c, rng.randint(0, 1), rng.randint(0, 1))
    lo = rng.uniform(100, 1000)
    mem.f(this + 0x80, rng.uniform(0, 3000), lo, lo + rng.choice([0, rng.uniform(1, 3000)]), rng.uniform(1, 200),
          rng.uniform(0.001, 0.1))
    mem.vt(GUN, 13)
    mem.f(GUN + 0xe0, rng.uniform(-4, 4))
    sobj = mem.alloc(0xb4)
    mem.f(sobj + 0x8c, *[rng.uniform(-1, 1) for _ in range(9)])
    mem.i(GUN + 0x84, sobj)
    mem.i(GUN + 0x2c, mem.alloc(0xb4))
    o158 = mem.alloc(0xb4)
    mem.f(o158 + 0x6c, *[rng.uniform(-1, 1) for _ in range(12)])
    mem.i(GUN + 0x158, o158)
    mem.b(GUN + 0x130, rng.getrandbits(8))
    if opts.get('fn') == 'msg':
        args[0] = rng.choice([0xce48e00f, 0xce48e010, 0xce48e004, 0xce48e005, 0xce48e011, 0xce48e012,
                              0x790e9087, 0xce48e00e, 0x12345678])
        a = rng.choice([rng.uniform(-3, 3), rng.uniform(-500, 500), float('nan') if rng.random() < 0.1 else 0.5])
        args[1] = f2i(a)
        args[2] = rng.getrandbits(32)
    else:
        args[0] = f2i(rng.choice([0.0, rng.uniform(0.001, 0.1), rng.uniform(0.1, 2)]))
