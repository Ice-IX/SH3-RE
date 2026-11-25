"""p4emu harness (P4b): VisualDamageManager::OnEvent 0x10013c70 (void *ev): ev = SHitEvent with m_pSource
(+0x44) -> object whose parent (+0x2C) is NULL in 1 case of 6; m_pTarget (+0x3C) -> object whose child (+0x30)
is NULL or not.  HFindByID (three calls) is real code here (--code, see runs_envb2.sh): it returns the next
entry of a per-case table at 0x05F00004 (counter at 0x05F00000): 0 or a fake emitter / VisualDamage object
whose +0x2C level is 0.0 in some cases.  (The stub run without --code compares HFindByID's arguments.)"""
import random
import struct

CNT, TBL = 0x05F00000, 0x05F00004


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 8053 + case)
    ev = mem.alloc(0x50)
    src = mem.alloc(0x40)
    tgt = mem.alloc(0x40)
    mem.i(ev + 0x44, src)
    mem.i(ev + 0x3c, tgt)
    mem.i(src + 0x2c, 0 if rng.random() < 0.17 else mem.alloc(0x40))
    mem.i(tgt + 0x30, 0 if rng.random() < 0.4 else mem.alloc(0x40))
    args[0] = ev
    objs = []
    for _ in range(3):
        if rng.random() < 0.25:
            objs.append(0)
        else:
            o = mem.alloc(0x40)
            mem.f(o + 0x2c, 0.0 if rng.random() < 0.2 else rng.uniform(0.1, 2))
            objs.append(o)
    mem.i(CNT, 0)
    mem.i(TBL, *objs)
