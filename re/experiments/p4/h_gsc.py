"""p4emu harness (P4b): FastGenSpeedControl::Action 0x10004670 (float dt).  ecx = the controller (0x90 bytes,
generated floats) with m_bInit (+0x40) both ways, Min (+0x44) / Max (+0x48) in [0, 3] (Max <= Min in some
cases), m_nSaved (+0x4C) 0..4, m_pSaved (+0x50) a block of 4 saved parameter sets, m_f84 (+0x84) around Min
(and NaN in 1 case of 15: the original treats a NaN speed as above Min); the target (+0x2C) NULL in 1 case of
10, else an object whose controller list (+0xA0, linked by +4) holds 0..4 objects (fake classes 4..7:
IsKindOf(FASTPARTICLEGENERATOR) answers 0 / 1, stopped (+0x8D) both ways); dt 0 or not."""
import random
import struct

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(k, 2): 4 for k in range(4, 8)}


def _f(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 4463 + case)
    this = mem.alloc(0x90)
    regs['ecx'] = this
    mem.b(this + 0x40, rng.randint(0, 1))
    mn = rng.uniform(0, 3)
    mem.f(this + 0x44, mn, rng.uniform(0, 3) if rng.random() < 0.3 else mn + rng.uniform(0.1, 3))
    mem.i(this + 0x4c, rng.randint(0, 4))
    mem.i(this + 0x50, mem.alloc(4 * 0x24))
    if rng.random() < 1 / 15.0:
        mem.i(this + 0x84, 0x7fc00000)
    else:
        mem.f(this + 0x84, mn + rng.uniform(-1, 1) if rng.random() < 0.8 else rng.uniform(-1, 8))
    if rng.random() < 0.1:
        mem.i(this + 0x2c, 0)
    else:
        obj = mem.alloc(0x100)
        mem.i(this + 0x2c, obj)
        prev = obj + 0xa0 - 4          # obj->_unk_0xa0 is the head; each node's next is +4
        for k in range(rng.randint(0, 4)):
            g = mem.alloc(0xd0)
            mem.vt(g, 4 + k)
            mem.b(g + 0x8d, 1 if rng.random() < 0.25 else 0)
            E.RET_OF['indirect:0x%08x' % M(4 + k, 2)] = 1 if rng.random() < 0.75 else 0
            mem.i(prev + 4, g)
            prev = g
        mem.i(prev + 4, 0)
    args[0] = _f(0.0 if rng.random() < 0.15 else rng.uniform(0.01, 0.1))
