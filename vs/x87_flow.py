r"""x87_flow.py DIR [--lib] [--ruse] [IMAGE ...]: x87 stack-tag analysis of the x86 VS2022 images (X3 round 4,
STAGE3C_WORKPLAN section 10; the per-function counts are vs/x87_sites.py's).

Tags: F float value (fld dword), D double value (fld qword / tbyte / fldpi..), I exact int (fild), K exact const
(fldz / fld1), f unrounded result of float-typed arithmetic, d result of double arithmetic, R the result of a call
whose callee is not known here (a call through a register or a vtable), ? unknown.  A 'use' of an f value other
than a float store is reported: a chain (an operation on it), a compare, a store as a double (fstp qword), an int
conversion, or a return of it (an unrounded float return).  The unrounded returners found are fed back (three
passes), so a caller that goes on with such a result is reported as a chain too: the cross-function chains that
x87_sites.py, which follows one function at a time, does not see.  --ruse: also the single operations on R results
(the callers of virtual functions; whether they matter depends on the callee).  --lib: library objects too.
Reads the images and maps as data only.
"""
import bisect, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone, pefile
from ftol_sites import read_map

ARITH2 = ('fadd', 'fsub', 'fsubr', 'fmul', 'fdiv', 'fdivr')
UNARY_EXACT = ('fchs', 'fabs')
UNARY = ('fsqrt', 'fsin', 'fcos', 'frndint', 'f2xm1')
CMP = ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp', 'fcomi', 'fcomip', 'fucomi', 'fucomip', 'ftst')
NEUTRAL = ('fxch', 'fnstsw', 'fstsw', 'fwait', 'wait', 'fnclex', 'fldcw', 'fnstcw', 'fstcw', 'fnop')


def rettype(name):
    if not name or not name.startswith('?'):
        return None
    k = name.find('@@')
    if k < 0:
        return None
    s = name[k + 2:]
    if not s:
        return None
    c = s[0]
    if c in 'YZ':
        n = 2
    elif c in 'CDKLST':
        n = 2
    elif c in 'ABEFIJMNQRUV':
        n = 3
    else:
        return None
    return s[n:n + 1] or None


def comb(a, b):
    if 'd' in (a, b) or 'D' in (a, b):
        return 'd'
    return 'f'


class Fn:
    def __init__(self, name, obj, va):
        self.name, self.obj, self.va = name, obj, va
        self.uses = []          # (address, kind, text)
        self.ret_unrounded = False
        self.ret = rettype(name)


def analyse(image, unrounded, lib=False):
    base, funcs, _ = read_map(os.path.splitext(image)[0] + '.map')
    names = {}
    for va, n, o in funcs:
        names.setdefault(va, n)
    pat = re.compile(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(__imp_\S+)\s+([0-9a-f]{8})\b')
    for line in open(os.path.splitext(image)[0] + '.map', encoding='latin-1'):
        m = pat.match(line)
        if m:
            names.setdefault(int(m.group(2), 16), m.group(1)[6:])
    pe =pefile.PE(image, fast_load=True)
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
            j = i + 1
            while j < len(funcs) and funcs[j][0] == start:
                j += 1
            end = funcs[j][0] if j < len(funcs) and funcs[j][0] < hi else hi
            i = j
            if ':' in obj and not lib:
                continue
            fn = Fn(name, obj, start)
            st = []

            def pop():
                return st.pop() if st else '?'

            def get(k):
                return st[-1 - k] if k < len(st) else '?'

            def put(k, v):
                while len(st) <= k:
                    st.insert(0, '?')
                st[-1 - k] = v

            def use(ins, why, *tags):
                if 'f' in tags:
                    fn.uses.append((ins.address, why, '%s %s' % (ins.mnemonic, ins.op_str)))
                elif 'R' in tags and RUSE:
                    fn.uses.append((ins.address, 'R-' + why, '%s %s' % (ins.mnemonic, ins.op_str)))

            def regs(op):
                return [int(x) for x in re.findall(r'st\((\d)\)', op)]

            any87 = False
            for ins in md.disasm(data[start - lo:end - lo], start):
                mn, op = ins.mnemonic, ins.op_str
                if mn.startswith('f'):
                    any87 = True
                if mn == 'fld':
                    if 'dword' in op:
                        st.append('F')
                    elif 'ptr' in op:
                        st.append('D')
                    else:
                        st.append(get(regs(op)[0]))
                elif mn in ('fild',):
                    st.append('I')
                elif mn in ('fldz', 'fld1'):
                    st.append('K')
                elif mn in ('fldpi', 'fldl2e', 'fldl2t', 'fldlg2', 'fldln2'):
                    st.append('D')
                elif mn in ('fst', 'fstp'):
                    if 'dword' in op:
                        pass
                    elif 'ptr' in op:
                        use(ins, 'float expr stored as double', get(0))
                    else:
                        put(regs(op)[0], get(0))
                    if mn == 'fstp':
                        pop()
                elif mn in ('fist', 'fistp', 'fisttp'):
                    use(ins, 'int conversion', get(0))
                    if mn != 'fist':
                        pop()
                elif mn in ('fbstp',):
                    pop()
                elif mn.rstrip('p') in ARITH2 or mn in ('fiadd', 'fisub', 'fisubr', 'fimul', 'fidiv', 'fidivr'):
                    base_mn = mn
                    popping = mn.endswith('p') and mn.rstrip('p') in ARITH2
                    if 'ptr' in op:
                        t = 'I' if mn.startswith('fi') else ('F' if 'dword' in op else 'D')
                        a = get(0)
                        use(ins, 'chain', a)
                        put(0, comb(a, t))
                    else:
                        r = regs(op)
                        if popping:
                            dst = r[0] if r else 1
                            a, b = get(dst), get(0)
                            use(ins, 'chain', a, b)
                            put(dst, comb(a, b))
                            pop()
                        elif len(r) == 2:
                            dst = r[0]
                            a, b = get(r[0]), get(r[1])
                            use(ins, 'chain', a, b)
                            put(dst, comb(a, b))
                        else:
                            k = r[0] if r else 1
                            a, b = get(0), get(k)
                            use(ins, 'chain', a, b)
                            put(0, comb(a, b))
                elif mn in UNARY_EXACT:
                    pass
                elif mn in UNARY:
                    a = get(0)
                    use(ins, mn, a)
                    put(0, 'd' if a in 'Dd' else ('f' if a != '?' else '?'))
                elif mn in CMP:
                    r = regs(op)
                    if mn == 'ftst':
                        use(ins, 'compare', get(0))
                    elif 'ptr' in op:
                        use(ins, 'compare', get(0))
                    else:
                        use(ins, 'compare', get(0), get(r[0] if r else 1))
                    npop = 2 if mn.endswith('pp') else (1 if mn.endswith('p') else 0)
                    for _ in range(npop):
                        pop()
                elif mn in NEUTRAL:
                    if mn == 'fxch':
                        r = regs(op)
                        k = r[0] if r else 1
                        a, b = get(0), get(k)
                        put(0, b)
                        put(k, a)
                elif mn == 'ffree' or mn == 'ffreep':
                    pass
                elif mn.startswith('f') and mn not in ('fxsave', 'fxrstor'):
                    use(ins, 'other x87 ' + mn, get(0))
                elif mn == 'call':
                    if st:
                        use(ins, 'st0 live at call', get(0))
                    st = []
                    tgt = int(op, 16) if op.startswith('0x') else None
                    m = re.match(r'dword ptr \[(0x[0-9a-f]+)\]$', op)
                    if m:
                        tgt = int(m.group(1), 16)
                    tn = names.get(tgt) if tgt else None
                    rt = rettype(tn) if tn else None
                    if tn in unrounded:
                        st = ['f']
                    elif rt == 'M':
                        st = ['F']
                    elif rt in ('N', 'O'):
                        st = ['D']
                    elif tn and not tn.startswith('?'):
                        st = ['?c:' + tn]      # C function: maybe a st0 return
                    else:
                        st = ['R']
                    # leave an unknown return as an empty stack (an underflow reads '?')
                    st = [s if not s.startswith('?c') else '?' for s in st]
                elif mn == 'ret':
                    if fn.ret == 'M' and st and st[-1] == 'f':
                        fn.ret_unrounded = True
                        fn.uses.append((ins.address, 'unrounded float return', 'ret'))
                    elif fn.ret in ('N', 'O') and st and st[-1] == 'f':
                        fn.uses.append((ins.address, 'float expr returned as double', 'ret'))
                    st = []
                elif mn == 'jmp':
                    if st and op.startswith('0x') and names.get(int(op, 16)):
                        pass
                    st = []
            if any87:
                out.append(fn)
    return out


LIB = "--lib" in sys.argv
if LIB: sys.argv.remove("--lib")
RUSE = "--ruse" in sys.argv
if RUSE: sys.argv.remove("--ruse")
def main():
    d = sys.argv[1]
    imgs = sys.argv[2:] or sorted(f for f in os.listdir(d) if f.lower().endswith(('.dll', '.act', '.exe')))
    unrounded = set()
    for it in range(3):
        res = {}
        new = set()
        for im in imgs:
            res[im] = analyse(os.path.join(d, im), unrounded, LIB)
            new |= {f.name for f in res[im] if f.ret_unrounded}
        if new == unrounded:
            break
        unrounded = new
    for im in imgs:
        for f in res[im]:
            if f.uses:
                print('%s\t%s\t%s\t%d' % (im, f.name, f.obj, len(f.uses)))
                for a, why, t in f.uses:
                    print('\t\t%x\t%s\t%s' % (a, why, t))
    print('unrounded float returners:', sorted(unrounded))


if __name__ == '__main__':
    main()
