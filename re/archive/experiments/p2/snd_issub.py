"""IsSubmerged (SH3Sound 0x10006c80): hand-made sObject trees.  obj: world m[1][0..2] +0x78/+0x7c/+0x80, t[1]
+0x94, visible +0xaf, geometry +0x28 (g+0x40 count, box x +0x70/+0x7c, y +0x78/+0x84, z +0x80), child +0x30,
sibling +0x34.  Box corners above / below the surface, invisible, no geometry, count 0, sibling / child
trees, flags 0..3; both x87 precisions."""
import random, struct, sys
from p2lib import run_set, f32
rng = random.Random(5)


def obj(base, ty, visible=1, geo=1, cnt=1, child=0, sib=0, box=None):
    o = bytearray(0xb0)
    m = [rng.uniform(-1, 1) for _ in range(3)]
    for k, off in enumerate((0x78, 0x7c, 0x80)):
        struct.pack_into('<f', o, off, m[k])
    struct.pack_into('<f', o, 0x94, ty)
    o[0xaf] = visible
    g = base + 0x100
    struct.pack_into('<III', o, 0x28, g if geo else 0, 0, 0)
    struct.pack_into('<II', o, 0x30, child, sib)
    gb = bytearray(0x90)
    struct.pack_into('<I', gb, 0x40, cnt)
    box = box or [rng.uniform(-3, 3) for _ in range(6)]
    for k, off in enumerate((0x70, 0x78, 0x80, 0x7c, 0x84, 0x88)):
        struct.pack_into('<f', gb, off, box[k])
    return ['--mem', '%08x=%s' % (base, o.hex()), '--mem', '%08x=%s' % (g, gb.hex())]


variants = []
A, B, C = 0x20000000, 0x20001000, 0x20002000
for trial in range(12):
    for ty in (-10.0, -1.0, 0.0, 1.0, 10.0):
        for flags in (0, 1, 2, 3):
            vis, geo, cnt = (trial % 3 != 2), (trial % 4 != 3), (0 if trial == 5 else 1)
            m = obj(A, ty, vis, geo, cnt, child=B if trial % 2 else 0, sib=C if trial % 3 else 0)
            m += obj(B, rng.choice((-10.0, 10.0)))
            m += obj(C, rng.choice((-10.0, 10.0)))
            variants.append(m + ['--args', 'k:0x%08x,k:%d' % (A, flags)])
run_set('sh3sound', sys.argv[1], '10006c80', variants, cases=1)
