"""p4emu harness (P5): a generic `this` for small members-and-flags functions.  ecx keeps its generated object
(random content, pointers chase into generated memory) and the listed members get both values per case:
--hopt bytes=OFF,OFF..  a byte 0 or 1 each;  --hopt nulls=OFF,..  a pointer member null in ~30% of the cases;
--hopt floats=OFF:LO:HI,..  a float in [LO, HI) (or 0 in 15% of the cases);  --hopt ints=OFF:LO:HI,..;
--hopt args=floatI:LO:HI  an argument float (index I).  Offsets are relative to ecx; a 't' prefix
(t0x28) means relative to the target object (ecx+0x2c), 'g' to the target's geometry (target+0x28)."""
import random
import struct


def _base(spec, regs, mem, rng, cache):
    if spec.startswith('a'):            # the object passed as the first argument (copy constructors)
        if 'arg' not in cache:
            cache['arg'] = mem.alloc(0x400)
        return cache['arg'], int(spec[1:], 16)
    if spec.startswith('t') or spec.startswith('g'):
        if 'tgt' not in cache:
            t = mem.alloc(0xd0)
            g = mem.alloc(0xb0)
            mem.i(t + 0x28, g)
            mem.i(regs['ecx'] + 0x2c, t)
            cache['tgt'], cache['geo'] = t, g
        return (cache['tgt'] if spec[0] == 't' else cache['geo']), int(spec[1:], 16)
    return regs['ecx'], int(spec, 16)


def case(seed, case, regs, args, opts, mem):
    rng = random.Random(seed * 7349 + case)
    regs['ecx'] = mem.alloc(0x400)
    if opts.get('vt'):                  # --hopt vt=CLS: a fake vftable (methods at 0x06800000 + CLS*0x1000 + 16*slot)
        mem.vt(regs['ecx'], int(opts['vt']))
    cache = {}
    for s in filter(None, opts.get('bytes', '').split(',')):
        b, o = _base(s, regs, mem, rng, cache)
        mem.b(b + o, rng.randint(0, 1))
    for s in filter(None, opts.get('nulls', '').split(',')):
        b, o = _base(s, regs, mem, rng, cache)
        mem.i(b + o, 0 if rng.random() < 0.3 else mem.alloc(0x100))
    for s in filter(None, opts.get('floats', '').split(',')):
        o, lo, hi = s.split(':')
        b, o = _base(o, regs, mem, rng, cache)
        mem.f(b + o, 0.0 if rng.random() < 0.15 else rng.uniform(float(lo), float(hi)))
    for s in filter(None, opts.get('ints', '').split(',')):
        o, lo, hi = s.split(':')
        b, o = _base(o, regs, mem, rng, cache)
        mem.i(b + o, rng.randint(int(lo, 0), int(hi, 0)))
    for s in filter(None, opts.get('vtptrs', '').split(',')):     # --hopt vtptrs=OFF:CLS,..: a member object
        o, cls = s.split(':')                                       # with a fake vftable of class CLS
        b, o = _base(o, regs, mem, rng, cache)
        obj = mem.alloc(0x100)
        mem.vt(obj, int(cls))
        mem.i(b + o, obj)
    if 'arg' in cache:
        args[0] = cache['arg']
    for s in filter(None, opts.get('args', '').split(',')):
        i, lo, hi = s.split(':')
        args[int(i)] = struct.unpack('<I', struct.pack('<f', rng.uniform(float(lo), float(hi))))[0]
