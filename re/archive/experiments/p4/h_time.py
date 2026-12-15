"""p4emu harness (P4b): SEnvMgr::UpdateTime 0x10008920 (float dt).  ecx = an SEnvMgr with whole-second times (so
the sums are exact and the `last + interval <= time` test meets equality): m_fTime (+0x08) 0..86400 (near the
day wrap too), dt 0..120, m_fUpdateTime (+0x78) 1..600, m_fLastUpdate (+0x7C) so that last + interval is below,
equal to or above the new time; m_pCamera (+0x64) / m_pRoot (+0x394) NULL or set: the root's camera (+0x7F8) and
player (+0xC4 -> +0x2240) positions in metres, m_fLongitude / m_fLatitude (+0x70 / +0x74) far from or within
1e-4 rad of the values the positions give; sun altitude (+0x80) of both signs, the scale (+0xD0) and the
underwater angle (+0xD8) generated in range."""
import random
import struct


def _r(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 2843 + case)
    this = mem.alloc(0x500)
    regs['ecx'] = this
    t = float(rng.choice([rng.randint(0, 86400), 86400 - rng.randint(0, 60), 0]))
    dt = float(rng.randint(0, 120))
    upd = float(rng.randint(1, 600))
    tn = t + dt
    last = tn - upd + rng.choice([-1.0, 0.0, 0.0, 1.0, float(rng.randint(-3000, 3000))])
    mem.f(this + 0x08, t)
    args[0] = struct.unpack('<I', struct.pack('<f', dt))[0]
    mem.f(this + 0x78, upd, last)
    mem.f(this + 0x80, rng.uniform(-1.5, 1.5))
    mem.f(this + 0xd0, rng.uniform(0.5, 1.5))
    mem.f(this + 0xd8, rng.uniform(0, 20))
    cam = 0 if rng.random() < 0.15 else mem.alloc(0x10)
    root = 0 if rng.random() < 0.15 else mem.alloc(0x800)
    mem.i(this + 0x64, cam)
    mem.i(this + 0x394, root)
    if root:
        c = mem.alloc(0x80)
        p = mem.alloc(0x80)
        q = mem.alloc(0x2300)
        mem.i(root + 0x7f8, c)
        mem.i(root + 0xc4, q)
        mem.i(q + 0x2240, p)
        x = [rng.uniform(-5e5, 5e5) for _ in range(4)]
        mem.f(c + 0x5c, x[0], 0.0, x[1])
        mem.f(p + 0x5c, x[2], 0.0, x[3])
        lon = 0.017453292 * (0.0083333 * ((x[0] + x[2]) * 0.01))
        lat = 0.017453292 * (0.0083333 * ((x[1] + x[3]) * 0.01))
        if rng.random() < 0.5:
            lon += rng.uniform(-5e-5, 5e-5)
            lat += rng.uniform(-5e-5, 5e-5)
        else:
            lon += rng.choice([-1, 1]) * rng.uniform(2e-4, 1)
            lat += rng.uniform(-1, 1) * rng.choice([0, 1])
        mem.f(this + 0x70, _r(lon), _r(lat))
