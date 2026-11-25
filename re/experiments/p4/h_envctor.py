"""p4emu harness (P4b): SEnvMgr::SEnvMgr(sCamera *cam, sRuntimeInstance *root) 0x100084a0.  ecx = a fresh 0x600-byte
block (0xCC filled: every byte the constructor writes shows), root NULL or an object with a fake vftable whose
GetClassID (slot 1) returns GAMEROOT_CLASSID or another id; cam generated."""
import random

import emucheck as E
M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method
POPS = {M(30, 1): 0}


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 1931 + case)
    regs['ecx'] = mem.alloc(0x600, fill=0xcc)
    r = rng.random()
    if r < 0.2:
        args[1] = 0
    else:
        root = mem.alloc(0x40)
        mem.vt(root, 30)
        args[1] = root
    E.RET_OF['indirect:0x%08x' % M(30, 1)] = 0x775abc28 if rng.random() < 0.6 else 0x12345678
