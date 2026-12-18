r"""x87_sites.py [--dir DIR] [--all] [--tsv F] [IMAGE ...]: the x87 arithmetic left in the x86 VS2022 images, by
function (stage 3c X4; STAGE3C_WORKPLAN section 9).

The x86 build is /arch:SSE2, but cl still computes on the x87 stack where a float / double return value arrives in
st0 and the expression goes on there (fmul dword ptr [..], fadd ...).  The game runs the x87 at 53 bits
(Modernization/FloatState.h, _PC_53).  One x87 operation on float operands, stored to a float, rounds as SSE does
(53 >= 2*24 + 2: the double rounding is innocuous); a CHAIN of them (an operation on the unrounded result of the one
before) keeps 53 bits between the steps where SSE / x64 rounds each step to 24, so x86 and x64 can differ in the
last bit.  A chain of double operations (operands qword) rounds as SSE2 double does at every step: no difference.

Per function with x87 arithmetic (our code; --all: library objects too): the number of x87 arithmetic instructions,
the chained ones, and the chained ones with a float (dword) memory operand: the sites where x64 may differ from x86
unless the source computes that expression in double on x64 (SEnvMgr.cpp SphericalToCartesian, X4).  Reads the
images and maps as data only.  Exit status 0.
"""
import argparse
import bisect
import glob
import os
import sys

import capstone
import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))
sys.path.insert(0, HERE)
from ftol_sites import read_map  # noqa: E402

ARITH = {'fadd', 'faddp', 'fiadd', 'fsub', 'fsubp', 'fsubr', 'fsubrp', 'fisub', 'fisubr', 'fmul', 'fmulp', 'fimul',
         'fdiv', 'fdivp', 'fdivr', 'fdivrp', 'fidiv', 'fidivr', 'fsqrt', 'fsin', 'fcos', 'fsincos', 'fptan', 'fpatan',
         'f2xm1', 'fyl2x', 'fyl2xp1', 'fscale', 'frndint', 'fprem', 'fprem1'}
NEUTRAL = {'fxch', 'fnstsw', 'fstsw', 'fwait', 'wait', 'fnclex', 'fldcw', 'fnstcw', 'fstcw'}


def sites(image, lib=False):
    """[(function, obj, arith, chained, float_chained)]"""
    base, funcs, _ = read_map(os.path.splitext(image)[0] + '.map')
    pe = pefile.PE(image, fast_load=True)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    starts = [f[0] for f in funcs]
    out = []
    for sec in pe.sections:
        if not sec.Characteristics & 0x20000000:
            continue
        lo = base + sec.VirtualAddress
        hi = lo + sec.Misc_VirtualSize
        data = sec.get_data()[:sec.Misc_VirtualSize]
        i = bisect.bisect_left(starts, lo)
        while i < len(funcs) and funcs[i][0] < hi:
            start, name, obj = funcs[i]
            end = funcs[i + 1][0] if i + 1 < len(funcs) and funcs[i + 1][0] < hi else hi
            i += 1
            if ':' in obj and not lib:
                continue
            arith = chained = fchained = 0
            prev = None         # None: st0 not an arithmetic result; else 'dword' / 'other' of the operation
            for ins in md.disasm(data[start - lo:end - lo], start):
                mn = ins.mnemonic
                if mn in ARITH:
                    arith += 1
                    kind = 'dword' if 'dword ptr' in ins.op_str else 'other'
                    if prev is not None and mn != 'fsqrt':
                        chained += 1
                        if 'dword' in (kind, prev):
                            fchained += 1
                    prev = kind
                elif mn.startswith('f') and mn not in NEUTRAL or mn in ('call', 'ret', 'jmp'):
                    prev = None
            if arith:
                out.append((name, obj, arith, chained, fchained))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('images', nargs='*')
    ap.add_argument('--dir', default=os.path.join(REPO, r'build\vs2022\Release'))
    ap.add_argument('--all', action='store_true', help='library objects too')
    ap.add_argument('--tsv', help='write the table here')
    a = ap.parse_args(argv)
    names = a.images or sorted(os.path.basename(p) for e in ('dll', 'act', 'exe')
                               for p in glob.glob(os.path.join(a.dir, '*.' + e)))
    rows = []
    for n in names:
        s = sites(os.path.join(a.dir, n), a.all)
        rows += [(n,) + r for r in s]
        print('%s: %d function(s) with x87 arithmetic, %d with chains, %d with float chains'
              % (n, len(s), sum(1 for r in s if r[3]), sum(1 for r in s if r[4])))
        for fn, obj, ar, ch, fch in s:
            if fch:
                print('  float chain %2d/%2d  %s (%s)' % (fch, ar, fn, obj))
    if a.tsv:
        with open(a.tsv, 'w', newline='\n') as f:
            f.write('image\tfunction\tobj\tx87_arith\tchained\tfloat_chained\n')
            for r in rows:
                f.write('\t'.join(map(str, r)) + '\n')
    print('total: %d function(s), %d with chains, %d with float chains'
          % (len(rows), sum(1 for r in rows if r[4]), sum(1 for r in rows if r[5])))
    return 0


if __name__ == '__main__':
    sys.exit(main())
