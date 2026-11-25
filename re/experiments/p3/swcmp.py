r"""swcmp.py IMAGE NEWDLL FUNC [N]: for a function with one jump table (switch), compare each case's code on both
sides: from the case target, linear disassembly up to N instructions or the first ret, normalised as in sbs.dis with
the in-function labels dropped (label positions differ between the layouts).  Prints per case the similarity and the
differing instructions.  P3 scratch helper."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import difflib
import os
import re
import struct
import sys

sys.path.insert(0, _HERE)
sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import sbs  # noqa: E402

img, newp, func = sys.argv[1:4]
N = int(sys.argv[4]) if len(sys.argv) > 4 else 400
orig = E.Side('o', sbs.ORIG[img], image=img)
new = E.Side('n', newp, map_path=os.path.splitext(newp)[0] + '.map')
ova, nva, sym, st = E.find_function(func, orig, new, img)


def table(side, va):
    end = side.extent(va)
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for x in md.disasm(side.pe.read(va, end - va), va):
        m = re.match(r'jmp dword ptr \[(\w+)\*4 \+ (0x[0-9a-f]+)\]', '%s %s' % (x.mnemonic, x.op_str))
        if m:
            t = int(m.group(2), 16)
            out = []
            while True:
                v = side.pe.u32(t + 4 * len(out))
                if v is None or not (va <= v < end):
                    break
                out.append(v)
            return out
    return []


def body(side, va, fstart):
    s = [x for _, x in sbs.dis(side, va, va + 0x1000, fstart)]
    out = []
    for x in s[:N]:
        out.append(re.sub(r' L[0-9a-f]+', ' L', x))
        if x.startswith('ret'):
            break
    return out


to, tn = table(orig, ova), table(new, nva)
print(sym, 'cases', len(to), len(tn))
for i, (a, b) in enumerate(zip(to, tn)):
    x, y = body(orig, a, ova), body(new, b, nva)
    sm = difflib.SequenceMatcher(None, x, y, autojunk=False)
    print('case %d: %d / %d insns, ratio %.3f' % (i, len(x), len(y), sm.ratio()))
    for t, i1, i2, j1, j2 in sm.get_opcodes():
        if t != 'equal':
            print('   %s  %s  ||  %s' % (t, ' ; '.join(x[i1:i2])[:150], ' ; '.join(y[j1:j2])[:150]))
