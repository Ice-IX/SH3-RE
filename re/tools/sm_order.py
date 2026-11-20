"""StateMachineCtl.act / EffectManagers.act helper: emission order and sizes of a TU's functions
next to the original's functions of an address range.

Usage: python sm_order.py <TU.cpp> <lo> <hi> [--image NAME]
Left column: the compiled object's code sections in emission order (size padded to 16, as
placed by link), undecorated; right column: the original's functions in [lo, hi) with sizes.
"""
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402
import sm_dis  # noqa: E402
from coff import CoffObject  # noqa: E402


def compiled(cpp):
    """Compile the TU as sh3match does; [(symbol, size)] in emission order."""
    proj = os.path.dirname(os.path.abspath(cpp))
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    out = os.path.join(tempfile.mkdtemp(prefix='smorder_'), 'tu.obj')
    sh3match.compile_tu(os.path.abspath(cpp), proj, cfg, out)
    obj = CoffObject.load(out)
    res = []
    for name, sec in sh3match.compiled_functions(obj):
        if sec.name.startswith('.text$x') or sec.name.startswith('.text$y'):
            continue
        res.append((name, len(sec.data)))
    return res


def main(argv):
    image = 'StateMachineCtl'
    if '--image' in argv:
        i = argv.index('--image')
        image = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    cpp, lo, hi = argv[0], int(argv[1], 16), int(argv[2], 16)
    pe, mm, names, starts, tlo, thi = sm_dis.load(image)
    orig = []
    for i, s in enumerate(starts):
        if lo <= s < hi:
            e = starts[i + 1] if i + 1 < len(starts) else thi
            # trim int3 padding
            b = mm[s - 0x10000000:e - 0x10000000]
            n = len(b.rstrip(b'\xcc'))
            orig.append((s, n))
    comp = compiled(cpp)
    und = sm_dis.undecorate([n for n, _ in comp])
    for i in range(max(len(orig), len(comp))):
        left = ''
        if i < len(comp):
            n, sz = comp[i]
            left = '%4x %s' % (sz, und.get(n, n)[:70])
        right = ''
        if i < len(orig):
            right = '%08x %4x' % orig[i]
        print('%-78s | %s' % (left, right))


if __name__ == '__main__':
    main(sys.argv[1:])
