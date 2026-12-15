r"""bwworld.py [ctor]: prints p1ec.py arguments for BezierWP::Load (package P1, docs/dll-rebuild/P1.md): `this`
(0x50000000) with a hand-made vftable (GetRuntimeClass returns the runtime class RC, whose Load(inst, data, size)
pops 12; generated vftables would leave the pop count unknown, p1lib.py).  With `ctor`: EngAlloc as the bump
allocator instead (the BezierWP constructor's sBezier allocation size is then compared).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, RUNTIMECLASS_POPS, vtable, vstub, memargs, d, engalloc  # noqa: E402

O, VT, VTS, RC, RCV, RCS = 0x50000000, 0x50010000, 0x50011000, 0x50020000, 0x50030000, 0x50031000

if __name__ == '__main__':
    if sys.argv[1:] == ['ctor']:
        code, mem = engalloc()
        print(' '.join(code + memargs(mem)))
    else:
        m1, p1 = vtable(VT, VTS, ENGINE_POPS)
        m2, p2 = vtable(RCV, RCS, RUNTIMECLASS_POPS)
        mem = m1 + m2 + [('%08x' % O, d(VT)), ('%08x' % RC, d(RCV))]
        print(' '.join(['--ecx', 'k:0x%08x' % O] + memargs(mem) + p1 + p2 +
                       ['--ret-of', 'indirect:0x%08x=%d' % (vstub(VTS, 6), RC)]))
