# k3emu --gen for sObject::RecCloneSubHierarchy (K3): this = 0x37400000, src = 0x37000000 with a
# list of 0..3 children (child +0x30, sibling +0x34, parent +0x2c, local +0x38, flag +0x68, world +0x6c).
import random
import struct

THIS, SRC, KIDS, VT = 0x37400000, 0x37000000, 0x37100000, 0x37800000


def obj(rng, parent, child, sibling):
    b = bytearray(struct.pack('<f', 0) * 64)
    for o in range(0x38, 0xa0, 4):
        struct.pack_into('<f', b, o, rng.uniform(-2, 2))
    struct.pack_into('<I', b, 0, VT)
    struct.pack_into('<III', b, 0x2c, parent, child, sibling)
    b[0x68] = rng.randint(0, 1)
    return bytes(b)


def pages(seed, case):
    rng = random.Random(seed * 7717 + case)
    n = rng.randint(0, 3)
    kids = [KIDS + 0x1000 * i for i in range(n)]
    out = {}
    vt = b''.join(struct.pack('<I', 0x00a00000 + 16 * i) for i in range(32))
    out[VT] = vt + bytes(0x1000 - len(vt))
    par = rng.choice((SRC, THIS, 0))
    for i, k in enumerate(kids):
        out[k] = obj(rng, par if i == 0 else SRC, 0, kids[i + 1] if i + 1 < n else 0) + bytes(0x1000 - 256)
    out[SRC] = obj(rng, 0, kids[0] if kids else 0, 0) + bytes(0x1000 - 256)
    out[THIS] = obj(rng, 0, 0, 0) + bytes(0x1000 - 256)
    return out
