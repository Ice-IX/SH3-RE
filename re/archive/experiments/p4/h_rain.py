"""p4emu harness (P4b): Rain (EnvSim).  ecx = a Rain (0xFAD0 bytes, generated floats) with:
  m_nDrops (+0x58) 0..12 (the drop loops short), m_n80 (+0x80) 0..3, m_pRoot (+0xFAC8) NULL in 1 case of 4,
  else a fake object (class 3: Message(10) answers 0 / 1), m_bInit (+0xFAB0) both ways (--hopt init=0/1 fixes it),
  m_fWindTimer (+0xFAC4) around 0 (both branches), m_fIntensity (+0x74) / m_fTargetIntensity (+0x78) in
  [-0.2, 1.2] and equal in some cases;
  Action's first frame: the target (+0x2C) an object whose parent chain (+0x2C) is 0..3 fake objects
  (classes 4..7: IsKindOf(9) answers 0 / 1), its geometry (+0x28) NULL or not;
  dt (arg 0) 0, small, or 0.5."""
import random
import struct

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(3, 3): 12}
for _k in range(4, 9):
    POPS[M(_k, 2)] = 4


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 6421 + case)
    this = mem.alloc(0xfad0)
    regs['ecx'] = this
    mem.i(this + 0x58, rng.randint(0, 12))
    mem.i(this + 0x80, rng.randint(0, 3))
    init = opts.get('init')
    mem.b(this + 0xfab0, int(init) if init is not None else rng.randint(0, 1))
    a = rng.uniform(-0.2, 1.2)
    mem.f(this + 0x74, a, a if rng.random() < 0.2 else rng.uniform(-0.2, 1.2))
    mem.f(this + 0xfac4, rng.uniform(-0.3, 0.3))
    if rng.random() < 0.25:
        mem.i(this + 0xfac8, 0)
    else:
        root = mem.alloc(0x840)
        mem.vt(root, 3)
        mem.i(this + 0xfac8, root)
        E.RET_OF['indirect:0x%08x' % M(3, 3)] = rng.randint(0, 1)
    # the target and its parent chain
    obj = mem.alloc(0x100)
    mem.i(this + 0x2c, obj)
    mem.vt(obj, 8)
    E.RET_OF['indirect:0x%08x' % M(8, 2)] = rng.randint(0, 1)
    mem.i(obj + 0x28, 0 if rng.random() < 0.5 else mem.alloc(0x100))
    cur = obj
    for k in range(rng.randint(0, 3)):
        p = mem.alloc(0x100)
        mem.vt(p, 4 + k)
        E.RET_OF['indirect:0x%08x' % M(4 + k, 2)] = 1 if rng.random() < 0.3 else 0
        mem.i(cur + 0x2c, p)
        cur = p
    mem.i(cur + 0x2c, 0)
    args[0] = _f(rng.choice([0.0, rng.uniform(0.001, 0.1), 0.5]))
