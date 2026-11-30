"""Member / global variation driver for package p2 (this = 0x20000000, other bytes generated): each variant picks
one value per listed member offset and global, run through p2lib.run_set (both x87 precisions)."""
import random, struct
from p2lib import run_set

THIS = 0x20000000


def enc(kind, v):
    if kind == 'f':
        return struct.pack('<f', v).hex()
    if kind == 'b':
        return struct.pack('<B', v).hex()
    return struct.pack('<I', v & 0xffffffff).hex()


def fuzz(image, log, func, members, sets=(), n=40, seed=1, extra=(), cases=2, args=None, fpcws=('0x037f', '0x027f', '0x007f'),
         fixed=(), objs=()):
    """members: [(offset, kind 'f'|'i'|'b'|'p', [values])]; sets: [(global name, size, [values])];
    fixed: extra --mem specs used in every variant; objs: addresses of objects given the hand-made vftable
    (p2lib.vt_args: real callee pops)."""
    from p2lib import vt_args, obj_mem
    common = vt_args() + ['--pair-statics']     # --pair-statics: the globals of --set get their original names
    for a in objs:
        common += obj_mem(a)
    rng = random.Random(seed)
    variants = []
    for k in range(n):
        v = ['--reg', 'ecx=0x%08x' % THIS] + common
        for off, kind, vals in members:
            x = rng.choice(vals)
            if x is None:
                continue          # leave the generated value
            v += ['--mem', '%08x=%s' % (THIS + off, enc(kind, x))]
        for name, size, vals in sets:
            x = rng.choice(vals)
            if x is not None:
                v += ['--set', '%s=%d:%d' % (name, x, size)]
        for f in fixed:
            v += ['--mem', f]
        if args:
            v += ['--args', args(rng) if callable(args) else args]
        variants.append(v + list(extra))
    return run_set(image, log, func, variants, cases=cases, fpcws=fpcws)
