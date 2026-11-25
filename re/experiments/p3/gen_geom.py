"""Hand-made inputs for Utils' Geometry functions (p3emu.py P3_GEN).  Objects at fixed addresses in generated
memory (0x50000000..)."""
import math
import struct

BASE = 0x50000000


def f32(*v):
    return struct.pack('<%df' % len(v), *v)


def rot(rng, parallel):
    if parallel:            # a rotation about one coordinate axis: one column pair stays parallel
        a = rng.uniform(-math.pi, math.pi)
        c, s = math.cos(a), math.sin(a)
        k = rng.randrange(3)
        m = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
        i, j = [x for x in range(3) if x != k]
        m[i][i], m[i][j], m[j][i], m[j][j] = c, -s, s, c
        return m
    # random rotation from a unit quaternion
    q = [rng.gauss(0, 1) for _ in range(4)]
    n = math.sqrt(sum(x * x for x in q))
    w, x, y, z = (v / n for v in q)
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def transform(rng, parallel, spread):
    m = rot(rng, parallel)
    t = [rng.uniform(-spread, spread) for _ in range(3)]
    return f32(*(m[0] + m[1] + m[2] + t))


def box(rng):
    lo = [rng.uniform(-3, 0) for _ in range(3)]
    hi = [lo[i] + rng.uniform(0.1, 4) for i in range(3)]
    return f32(*(lo + hi))


def vec(rng, s=4.0):
    return [rng.uniform(-s, s) for _ in range(3)]


def gen_seg(rng, case, regs, args, ov):
    """GetDistance(a, b, p, out, dir): a quarter of the cases a degenerate segment (|b-a|^2 <= 1e-4)."""
    a = vec(rng)
    b = [x + rng.uniform(-0.004, 0.004) for x in a] if rng.random() < 0.25 else vec(rng)
    ov[BASE] = f32(*a)
    ov[BASE + 0x10] = f32(*b)
    ov[BASE + 0x20] = f32(*vec(rng))
    args[0:4] = [BASE, BASE + 0x10, BASE + 0x20, BASE + 0x30]
    args[4] = BASE + 0x40 if rng.random() < 0.5 else 0


def gen_tri(rng, case, regs, args, ov):
    """GetDistance(a, b, c, p, out, n, plane): a real triangle, its plane (or null: ComputeFaceNormal's
    stand-in), p anywhere around it (every Voronoi region)."""
    a, b, c = vec(rng), vec(rng), vec(rng)
    p = vec(rng, 8.0)
    u = [b[i] - a[i] for i in range(3)]
    v = [c[i] - a[i] for i in range(3)]
    nrm = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    ln = math.sqrt(sum(x * x for x in nrm)) or 1.0
    nrm = [x / ln for x in nrm]
    w = -sum(nrm[i] * a[i] for i in range(3))
    for i, x in enumerate((a, b, c, p)):
        ov[BASE + 0x10 * i] = f32(*x)
    ov[BASE + 0x60] = f32(*(nrm + [w]))
    args[0:7] = [BASE, BASE + 0x10, BASE + 0x20, BASE + 0x30, BASE + 0x40, BASE + 0x50,
                 BASE + 0x60 if rng.random() < 0.8 else 0]


def gen_sph(rng, case, regs, args, ov):
    """IntersectSphereWithBB(c, r, bb, out): the centre below / inside / above the box on each axis."""
    ov[BASE] = f32(*vec(rng, 5.0))
    ov[BASE + 0x10] = box(rng)
    args[0:4] = [BASE, struct.unpack('<I', f32(rng.uniform(0, 4)))[0], BASE + 0x10, BASE + 0x30]


def gen_mesh(rng, case, regs, args, ov):
    """IntersectSphereMesh(geom, sphere, pt, n, dist): a small mesh (5 % with more than 1024 vertices), the
    sphere near it, dist large or small."""
    nv = rng.randint(3, 40) if rng.random() > 0.05 else rng.randint(1025, 1100)
    nf = rng.randint(1, 30)
    if rng.random() < 0.05:
        nv, nf = 0, 0
    g = bytearray(0x50)
    struct.pack_into('<ii', g, 0x28, nv, nf)
    struct.pack_into('<I', g, 0x38, BASE + 0x1000)
    struct.pack_into('<I', g, 0x40, BASE + 0x8000)
    struct.pack_into('<I', g, 0x44, BASE + 0x9000)
    ov[BASE] = bytes(g)
    if nv <= 1024:
        ov[BASE + 0x1000] = b''.join(f32(*vec(rng, 3.0)) for _ in range(nv))
    ov[BASE + 0x8000] = b''.join(struct.pack('<3i', *[rng.randrange(nv) for _ in range(3)]) for _ in range(nf))
    ov[BASE + 0x9000] = b''.join(f32(*vec(rng, 1.0) + [rng.uniform(-2, 2)]) for _ in range(nf))
    ov[BASE + 0x100] = f32(*(vec(rng, 3.0) + [rng.uniform(0.2, 3.0)]))
    ov[BASE + 0x200] = f32(rng.choice((1e30, rng.uniform(0, 8))))
    args[0:5] = [BASE, BASE + 0x100, BASE + 0x120, BASE + 0x140, BASE + 0x200]


def gen_bb(rng, case, regs, args, ov):
    """IntersectBBwithBB(trA, bbA, trB, bbB): rotations (a third with a parallel axis pair), boxes, offsets
    around the touching distance."""
    spread = rng.choice((1.0, 3.0, 6.0))
    ov[BASE] = transform(rng, rng.random() < 0.3, spread)
    ov[BASE + 0x100] = box(rng)
    ov[BASE + 0x200] = transform(rng, rng.random() < 0.3, spread)
    ov[BASE + 0x300] = box(rng)
    args[0:4] = [BASE, BASE + 0x100, BASE + 0x200, BASE + 0x300]
