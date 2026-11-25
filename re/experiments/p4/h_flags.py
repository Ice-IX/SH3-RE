"""p4emu harness (P4b): flag / small-int members of the generated `this` (ecx) both ways.
--hopt b=OFF[/OFF...]        bytes at ecx+OFF: 0 or 1 (independently per case)
--hopt i=OFF:LO:HI[/...]     dwords at ecx+OFF: an int in [LO, HI]
--hopt f=OFF:LO:HI[/...]     floats at ecx+OFF in [LO, HI]
--hopt p=OFF:SIZE[/...]      ecx+OFF -> a fresh zeroed block of SIZE bytes (or NULL in 1 case of 8)
--hopt vt=OFF[/...]          ecx+OFF -> a fake vftable (methods at p4emu.method(20 + k, slot), stubs)
The rest of the object keeps the generated memory (pointers / floats), the same on both sides."""
import random


def _items(opts, k):
    return [x for x in opts.get(k, '').split('/') if x]


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 9001 + case)
    this = regs['ecx']
    for x in _items(opts, 'b'):
        mem.b(this + int(x, 0), rng.randint(0, 1))
    for x in _items(opts, 'i'):
        o, lo, hi = x.split(':')
        mem.i(this + int(o, 0), rng.randint(int(lo, 0), int(hi, 0)))
    for x in _items(opts, 'f'):
        o, lo, hi = x.split(':')
        mem.f(this + int(o, 0), rng.uniform(float(lo), float(hi)))
    for k, x in enumerate(_items(opts, 'vt')):     # ecx+OFF holds a fake vftable (class 20+k, p4emu Mem.vt)
        mem.vt(this + int(x, 0), 20 + k)
    for x in _items(opts, 'p'):
        o, n = x.split(':')
        mem.i(this + int(o, 0), 0 if rng.random() < 0.125 else mem.alloc(int(n, 0), fill=0))
