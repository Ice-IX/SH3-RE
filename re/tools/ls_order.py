"""LipsSync.act helper: a TU's emission order (compiled as layouts/lipssync.py does, with the PCH
for LipsSync.cpp) next to the original address of each symbol (sh3match's binding in
progress/lipssync) and the original's order; '!' marks a function emitted before a lower-
addressed one.

Usage: python ls_order.py <TU.cpp>
"""
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ls_fnorder  # noqa: E402
import ls_try  # noqa: E402


def compiled(tu):
    """[(symbol, size)] of the TU's code functions in emission order (.text$x/$y excluded)."""
    import sh3match
    from coff import CoffObject
    proj = os.path.dirname(os.path.abspath(tu))
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    tmp = tempfile.mkdtemp(prefix='lsorder_', dir=os.environ.get('TEMP'))
    out = os.path.join(tmp, 'tu.obj')
    if os.path.basename(tu) in ls_try.PCH_USERS:
        pch = os.path.join(tmp, 'p.pch')
        c2 = dict(cfg)
        c2['flags'] += ' /YcStdAfx.h /Fp' + pch
        sh3match.compile_tu(os.path.join(proj, 'StdAfx.cpp'), proj, c2, os.path.join(tmp, 'StdAfx.obj'))
        cfg = dict(cfg)
        cfg['flags'] += ' /YuStdAfx.h /Fp' + pch
    sh3match.compile_tu(os.path.abspath(tu), proj, cfg, out)
    obj = CoffObject.load(out)
    return [(n, len(s.data)) for n, s in sh3match.compiled_functions(obj)
            if not s.name.startswith(('.text$x', '.text$y'))]


def lis(seq):
    """Length of the longest increasing subsequence."""
    import bisect
    t = []
    for x in seq:
        i = bisect.bisect_left(t, x)
        if i == len(t):
            t.append(x)
        else:
            t[i] = x
    return len(t)


def main(argv):
    bd = ls_fnorder.bound()
    last = 0
    quiet = '-q' in argv
    seq = []
    for n, size in compiled(argv[0]):
        o = bd.get(n)
        mark = ' '
        if o:
            mark = '!' if o < last else ' '
            last = max(last, o)
            seq.append(o)
        if not quiet:
            print('%s %08s %4x %s' % (mark, '%08x' % o if o else '-', size, n[:100]))
    print('in order (LIS): %d of %d bound functions' % (lis(seq), len(seq)))


if __name__ == '__main__':
    main(sys.argv[1:])
