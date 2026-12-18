r"""ftol_sites.py [--dir DIR] [IMAGE ...]: the x86 call sites of the x87 float-to-int helpers, by function (D13).

STAGE3C_WORKPLAN.md D13: an x86 image converts a value that arrives on the x87 stack ((int)floor(x), the (int) of a call
that returns a float or double) through vs\shared\ftol_compat.cpp's helpers (_ftol2, _ftol2_sse, _ftol2_sse_excpt,
_ftoui2, _ftoul2, _ftoul2_legacy), whose out-of-range results are VC7.1's; x64 converts inline (cvttss2si /
cvttsd2si), with other out-of-range results.  These are the casts that need SH3_FTOL & co. (Modernization/Ftol.h) for
x64 to give x86's results.  For every image (default: all *.dll / *.act / *.exe in DIR, default
build\vs2022\Release) with its .map: each call or jump to one of the helpers, with the function (and object) it is in
and the helper.  Reads the files as data only.
"""
import argparse
import bisect
import glob
import os
import re
import sys

import capstone
import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))
HELPERS = ('__ftol2', '__ftol2_sse', '__ftol2_sse_excpt', '__ftoui2', '__ftoul2', '__ftoul2_legacy')


def read_map(path):
    base, funcs, helpers = 0, [], {}
    pat = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8,16})\s+(.*)$')
    for line in open(path, encoding='latin-1'):
        m = re.match(r'\s*Preferred load address is ([0-9a-fA-F]+)', line)
        if m:
            base = int(m.group(1), 16)
            continue
        m = pat.match(line)
        if not m or m.group(1) == '0000':
            continue
        va, name, rest = int(m.group(4), 16), m.group(3), m.group(5).split()
        if name in HELPERS:
            helpers[va] = name[1:]
        if 'f' in rest[:-1]:
            funcs.append((va, name, rest[-1] if rest else ''))
    funcs.sort()
    return base, funcs, helpers


def sites(image):
    mp = os.path.splitext(image)[0] + '.map'
    base, funcs, helpers = read_map(mp)
    if not helpers:
        return []
    pe = pefile.PE(image, fast_load=True)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    starts = [f[0] for f in funcs]
    out = []
    for sec in pe.sections:
        if not sec.Characteristics & 0x20000000:      # executable
            continue
        lo = base + sec.VirtualAddress
        hi = lo + sec.Misc_VirtualSize
        data = sec.get_data()[:sec.Misc_VirtualSize]
        i = bisect.bisect_left(starts, lo)
        while i < len(funcs) and funcs[i][0] < hi:
            start = funcs[i][0]
            end = funcs[i + 1][0] if i + 1 < len(funcs) and funcs[i + 1][0] < hi else hi
            if funcs[i][1] not in HELPERS and start not in helpers:
                code = data[start - lo:end - lo]
                for ins in md.disasm(code, start):
                    if ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
                        t = int(ins.op_str, 16)
                        if t in helpers:
                            out.append((funcs[i][1], funcs[i][2], ins.address, ins.mnemonic, helpers[t]))
            i += 1
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('images', nargs='*')
    ap.add_argument('--dir', default=os.path.join(REPO, r'build\vs2022\Release'))
    a = ap.parse_args(argv)
    names = a.images or sorted(os.path.basename(p) for e in ('dll', 'act', 'exe')
                               for p in glob.glob(os.path.join(a.dir, '*.' + e)))
    for n in names:
        s = sites(os.path.join(a.dir, n))
        print('%s: %d site(s)' % (n, len(s)))
        for fn, obj, va, kind, h in s:
            print('  %08x %-4s %-16s %s (%s)' % (va, kind, h, fn, obj))
    return 0


if __name__ == '__main__':
    sys.exit(main())
