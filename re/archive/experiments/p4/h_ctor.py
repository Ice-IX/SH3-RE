"""p4emu harness (P4b): EnvSim constructors X(sRuntimeInstance **list, sRuntimeInstance *owner) (Rain 0x10005310,
ShipWake 0x1000f310): ecx = a fresh zeroed object (--hopt size=N); the owner (--hopt arg=K, default 1) NULL in
1 case of 5, else an object with a fake vftable whose GetClassID (slot 1) returns the game root's class id
0x775abc28 or another one (both ways), its +0xC4 a block with +0x2240 a generated value (ShipWake)."""
import random

import emucheck as E

M = lambda cls, slot: 0x06800000 + cls * 0x1000 + slot * 16     # p4emu.method


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 3571 + case)
    regs['ecx'] = mem.alloc(int(opts.get('size', '0x10000'), 0), fill=0)
    k = int(opts.get('arg', 1))
    r = rng.random()
    if r < 0.2:
        args[k] = 0
        return
    own = mem.alloc(0x100)
    mem.vt(own, 1)
    blk = mem.alloc(0x2250)
    mem.i(own + 0xc4, blk)
    mem.i(blk + 0x2240, rng.getrandbits(32))
    args[k] = own
    E.RET_OF['indirect:0x%08x' % M(1, 1)] =0x775abc28 if r < 0.6 else 0x12345678
