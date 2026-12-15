"""p4emu harness (P4b): ShipWake::Message 0x10010eb0 (int msg, unsigned p1, unsigned p2): msg MSG_SHIFTORIGIN
(0x4a342cbd) in 4 cases of 5, else another; m_bInit (+0x74) and m_bHasPos (+0xD8) both ways; the vertex ring:
m_nQuads (+0x40) -1..12, m_nFirst (+0x44) 0..40, m_nMaxWakeQuads (+0x170) 1..20, m_pVertices (+0x4C) a block
of (2 * max + 2) 0x20-byte vertices; p2 the shift vector (generated floats)."""
import random


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 2909 + case)
    this = regs['ecx']
    args[0] = 0x4a342cbd if rng.random() < 0.8 else rng.choice([0, 1000, 0x4a342cbc])
    mem.b(this + 0x74, rng.randint(0, 1))
    mem.b(this + 0xd8, rng.randint(0, 1))
    mx = rng.randint(1, 20)
    mem.i(this + 0x40, rng.randint(-1, 12))
    mem.i(this + 0x44, rng.randint(0, 40))
    mem.i(this + 0x170, mx)
    mem.i(this + 0x4c, mem.alloc((2 * mx + 2) * 0x20))
