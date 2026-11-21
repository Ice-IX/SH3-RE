# k3emu --gen for sObject::Action (kcompose, docs/dll-rebuild/KERNEL_ASSESSMENT.md section 13): one object
# (ecx = 0x20000000) without controllers, render controllers or children, with a parent (0x20001000) in 7 of
# 8 cases; random local / world transforms (matrix entries in [-1, 1], translations in [-5000, 5000]), the
# local / parent-world flags random (the parent's set in every third case), flag bytes +0xae / +0xb1 clear.
# Layout from the original's code: +0x24 controllers, +0x28 object, +0x2c parent, +0x30 child, +0x38 local
# (flag +0x68), +0x6c world (flag +0x9c), +0xa0 render list.  So UpdateMatrix's ComposeTransform (out of
# line, followed by cases.sh on both sides together with MatrixProduct) runs in most cases.
import random
import struct

THIS, PARENT = 0x20000000, 0x20001000


def obj(r, parent):
    b = bytearray(0x1000)
    for base in (0x38, 0x6c):
        for k in range(9):
            struct.pack_into('<f', b, base + 4 * k, r.uniform(-1, 1))
        for k in range(3):
            struct.pack_into('<f', b, base + 0x24 + 4 * k, r.uniform(-5000, 5000))
    b[0x68] = r.randrange(2)
    b[0x9c] = r.randrange(2)
    struct.pack_into('<I', b, 0x2c, parent)
    return b


def pages(seed, case):
    r = random.Random(seed * 100003 + case)
    o = obj(r, PARENT if case % 8 else 0)
    p = obj(r, 0)
    if case % 3 == 0:
        p[0x9c] = 1
    return {THIS: bytes(o), PARENT: bytes(p)}
