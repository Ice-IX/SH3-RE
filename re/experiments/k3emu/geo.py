# Structured sGeometry inputs for k3emu.py --gen (K3).  this = 0x30000000.
# Layout per Kernel.h: +0x28 numVertices, +0x2c numFaces, +0x30 numTexCoords, +0x34 numMaterials,
# +0x38 vertices, +0x3c normals, +0x40 faceIndices (int[3]), +0x44 faces (Quat planes), +0x48/+0x4c UV
# index sets (ushort per corner), +0x58 faceFlags, +0x5c materials, +0x60 texCoords, +0x70 bbox,
# +0x88 center, +0x94 radius, +0x98 source, +0xa4/+0xa5/+0xa6 bytes.
import math
import os
import random
import struct

G = 0x30000000
SRC = 0x30001000
VERT, NORM, FIDX, FACES, UV0, UV1, FFLAGS, MATS, MAT0, TEXC = (0x31000000 + 0x10000 * i for i in range(10))
ENV = os.environ.get


def pages(seed, case):
    rng = random.Random(seed * 99991 + case * 7 + 5)
    nv = rng.randint(int(ENV('GEO_NVMIN', '3')), int(ENV('GEO_NVMAX', '8')))
    nf = rng.randint(int(ENV('GEO_NFMIN', '1')), int(ENV('GEO_NFMAX', '10')))
    if rng.random() < 0.05:
        nv = 0
    if rng.random() < 0.05:
        nf = 0
    nt = rng.randint(1, 6)
    nm = rng.randint(1, 3)
    mem = {}

    def put(addr, data):
        for i, b in enumerate(data):
            a = addr + i
            pg = a & ~0xfff
            if pg not in mem:
                mem[pg] = bytearray(0x1000)
            mem[pg][a & 0xfff] = b

    def f32(*v):
        return b''.join(struct.pack('<f', x) for x in v)

    def i32(*v):
        return b''.join(struct.pack('<i', x) for x in v)

    g = bytearray(0xac)
    struct.pack_into('<I', g, 0, 0x30000800)              # vftable pointer (unused)
    struct.pack_into('<iiii', g, 0x28, nv, nf, nt, nm)
    ptrs = [VERT, NORM, FIDX, FACES, UV0 if rng.random() < 0.7 else 0, UV1 if rng.random() < 0.5 else 0]
    struct.pack_into('<6I', g, 0x38, *ptrs)
    struct.pack_into('<II', g, 0x58, FFLAGS, MATS)
    struct.pack_into('<I', g, 0x60, TEXC)
    g[0x70:0x88] = f32(*[rng.uniform(-3, 3) for _ in range(6)])
    g[0x88:0x98] = f32(rng.uniform(-0.5, 0.5), rng.uniform(-0.5, 0.5), rng.uniform(-0.5, 0.5), rng.uniform(2, 6))
    struct.pack_into('<I', g, 0x98, SRC if rng.random() < 0.5 else 0)
    g[0xa4] = rng.randint(0, 255)
    g[0xa5] = rng.randint(0, 255)
    g[0xa6] = rng.randint(0, 255)
    put(G, g)
    s = bytearray(0xac)                                    # the source geometry: no further source
    s[0xa6] = rng.randint(0, 255)
    put(SRC, s)
    put(VERT, f32(*[rng.uniform(-2, 2) for _ in range(3 * max(nv, 1))]))
    put(NORM, f32(*[rng.uniform(-1, 1) for _ in range(3 * max(nv, 1))]))
    deg = float(ENV('GEO_DEG', '0.1'))
    fidx = []
    for _ in range(max(nf, 1)):
        if nv >= 3 and rng.random() >= deg:
            fidx += rng.sample(range(nv), 3)
        else:
            fidx += [rng.randrange(max(nv, 1)) for _ in range(3)]
    put(FIDX, i32(*fidx))
    planes = []
    for _ in range(max(nf, 1)):
        n = [rng.uniform(-1, 1) for _ in range(3)]
        planes += n + [rng.uniform(-1, 1)]
    put(FACES, f32(*planes))
    put(UV0, b''.join(struct.pack('<H', rng.randrange(nt)) for _ in range(3 * max(nf, 1))))
    put(UV1, b''.join(struct.pack('<H', rng.randrange(nt)) for _ in range(3 * max(nf, 1))))
    runs = int(ENV('GEO_RUNS', '1'))
    flags = sorted(rng.randrange(nm) for _ in range(max(nf, 1))) if runs else [rng.randrange(nm) for _ in range(max(nf, 1))]
    put(FFLAGS, bytes(flags))
    put(MATS, b''.join(struct.pack('<I', MAT0 + 0x100 * i) for i in range(nm)))
    for i in range(nm):
        m = bytearray(0x100)
        m[0xa5] = rng.randint(0, 1)
        put(MAT0 + 0x100 * i, m)
    put(TEXC, f32(*[rng.choice((0.0, 0.5, 1.0, rng.uniform(0, 1))) for _ in range(2 * nt)]))
    return {k: bytes(v) for k, v in mem.items()}
