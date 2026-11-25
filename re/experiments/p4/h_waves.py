"""p4emu harness (P4b): SEnvMgr::UpdateWaves 0x10009150 (float dt).  ecx = an SEnvMgr: m_pRoot (+0x394) NULL or a
game root whose wave surface (+0x35C, an EMBEDDED object) has a fake vftable (Rebuild = slot 0); the four
"WavesProperties" (+0x1A4, 0x3C each) with ascending wind speeds (0, 4, 8, 15 or random), integer bump scales
and harmonics; m_fStartWindSpeed (+0x3CC) below, inside and beyond the table and on an entry; the root's
current bump scales (+0x37C / +0x380) at, near and far from the targets and its harmonics value (+0x3D8)
within or beyond 0.1; dt 0..2; m_pClouds (+0x388) an object (its getters are stubs)."""
import random
import struct

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16
POPS = {M(31, 0): 0}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 4447 + case)
    this = mem.alloc(0x500)
    regs['ecx'] = this
    root = 0 if rng.random() < 0.1 else mem.alloc(0x400)
    mem.i(this + 0x394, root)
    mem.i(this + 0x388, mem.alloc(0x100))
    ws = [0.0, 4.0, 8.0, 15.0] if rng.random() < 0.6 else sorted(rng.uniform(0, 20) for _ in range(4))
    for k in range(4):
        w = this + 0x1a4 + 0x3c * k
        mem.f(w, ws[k], rng.uniform(5, 30), rng.uniform(0.1, 1), rng.uniform(5, 30), rng.uniform(1, 4),
              float(rng.randint(4, 30)), float(rng.randint(4, 30)) + rng.choice([0, 0.5, 0.25]), rng.uniform(0, 1),
              rng.uniform(5, 20))
        mem.i(w + 0x24, rng.randint(1, 6))
        mem.f(w + 0x28, rng.uniform(0, 1), rng.uniform(0.5, 2), rng.uniform(0.5, 1.5), rng.uniform(-1, 1),
              rng.uniform(1, 9))
    sw = rng.choice([rng.uniform(-2, 25), rng.choice(ws), 0.0])
    mem.f(this + 0x3cc, sw)
    mem.f(this + 0x3c8, rng.uniform(0, 360))
    dt = rng.choice([rng.uniform(0, 2), 0.0, 1.0])
    args[0] = struct.unpack('<I', struct.pack('<f', dt))[0]
    if root:
        mem.vt(root + 0x35c, 31)
        mem.f(root + 0x37c, float(rng.randint(4, 30)) + rng.choice([0, 0.05, -0.05, 3]),
              float(rng.randint(4, 30)) + rng.choice([0, 0.05, -0.05, 3]))
        mem.f(root + 0x3d8, float(rng.randint(1, 6)) + rng.choice([0, 0.05, 0.5]))
