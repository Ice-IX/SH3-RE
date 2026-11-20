"""Symbolic x87 evaluator: turns a straight-line x87 sequence into C-like expressions (EnvSim
astronomy, docs/envsim.md "Sixth pass").  A reading aid, not a decompiler: branches are not
followed (each one is printed as a marker), calls flush the stack.

    python re/tools/res_x87.py IMAGE START END [--frame N]

Stack slots [esp+X] are named by their offset from the entry esp (a0, a8, ... for arguments
above the return address, l<off> for locals); constants are printed with their value.
"""
import os
import re
import struct
import sys

import capstone
import pefile


def main(argv):
    arg0 = argv[0]
    path = arg0 if os.path.exists(arg0) else os.path.join(r'E:\SH3\vanilla\steam', arg0 + '.act')
    start, end = int(argv[1], 16), int(argv[2], 16)
    pe = pefile.PE(path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    code = pe.get_data(start - base, end - start)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    st = []          # expression strings, st[0] = top
    esp = 0          # entry esp - current esp (bytes pushed/allocated)
    regs = {}

    def slot(disp):
        off = disp - esp     # relative to entry esp
        if off >= 4:
            return 'a%x' % (off - 4)
        return 'l%x' % (-off)

    def mem(op, size):
        m = op.mem
        if m.base == 0 and m.index == 0:
            a = m.disp & 0xffffffff
            try:
                b = pe.get_data(a - base, 8)
            except Exception:
                return '[%#x]' % a
            if size == 8:
                v = struct.unpack('<d', b)[0]
            elif size == 4:
                v = struct.unpack('<f', b[:4])[0]
            else:
                return '[%#x]' % a
            return repr(v)
        bn = md.reg_name(m.base) if m.base else ''
        if bn == 'esp' and not m.index:
            n = slot(m.disp)
            return versions.get(n, n)
        s = bn
        if m.index:
            s += '+%s*%d' % (md.reg_name(m.index), m.scale)
        if m.disp:
            s += '%+#x' % m.disp
        return '%s[%s]' % ({8: 'D', 4: 'F', 10: 'T', 2: 'W'}.get(size, 'M'), s)

    def P(e):
        return e if re.match(r'^[\w.\[\]+*#-]+$', e) else '(' + e + ')'

    out = []
    versions = {}
    counter = [0]
    for ins in md.disasm(code, start):
        mn = ins.mnemonic
        ops = ins.operands
        txt = None
        if mn == 'sub' and ins.op_str.startswith('esp,'):
            esp += ops[1].imm
            continue
        if mn == 'add' and ins.op_str.startswith('esp,'):
            esp -= ops[1].imm
            continue
        if mn == 'push':
            esp += 4
            out.append('%08x push %s' % (ins.address, ins.op_str))
            continue
        if mn == 'pop':
            esp -= 4
            continue
        if not mn.startswith('f'):
            if mn.startswith('j') or mn in ('call', 'ret'):
                if mn == 'call':
                    out.append('%08x call %s   ; stack %s' % (ins.address, ins.op_str, st[:3]))
                else:
                    out.append('%08x %s %s   ; st0=%s' % (ins.address, mn, ins.op_str, st[0] if st else '-'))
            else:
                out.append('%08x   %s %s' % (ins.address, mn, ins.op_str))
            continue
        def src(i):
            op = ops[i]
            if op.type == capstone.x86.X86_OP_MEM:
                return mem(op, op.size)
            r = md.reg_name(op.reg)
            k = int(r[3]) if r.startswith('st(') else 0
            return st[k] if k < len(st) else '?st%d' % k

        def sti(i):
            r = md.reg_name(ops[i].reg)
            return int(r[3]) if r.startswith('st(') else 0
        try:
            if mn in ('fld', 'fild'):
                st.insert(0, src(0) if mn == 'fld' else '(float)' + src(0))
            elif mn == 'fldz':
                st.insert(0, '0')
            elif mn == 'fld1':
                st.insert(0, '1')
            elif mn in ('fst', 'fstp', 'fistp', 'fist'):
                op = ops[0]
                if op.type == capstone.x86.X86_OP_MEM:
                    if op.mem.base and md.reg_name(op.mem.base) == 'esp' and not op.mem.index:
                        n = slot(op.mem.disp)
                        counter[0] += 1
                        v = '%s_%d' % (n, counter[0])
                        versions[n] = v
                        out.append('%08x %s = %s' % (ins.address, v, st[0]))
                    else:
                        out.append('%08x %s = %s' % (ins.address, mem(op, op.size), st[0]))
                else:
                    k = sti(0)
                    if k:
                        st[k] = st[0]
                if mn.endswith('p'):
                    st.pop(0)
            elif mn in ('fadd', 'fsub', 'fsubr', 'fmul', 'fdiv', 'fdivr', 'faddp', 'fsubp', 'fsubrp',
                        'fmulp', 'fdivp', 'fdivrp', 'fiadd', 'fimul', 'fisub', 'fidiv'):
                base_op = mn.rstrip('p') if mn not in ('fsubrp', 'fdivrp') else mn[:-1]
                base_op = base_op.replace('fi', 'f')
                sym = {'fadd': '+', 'fsub': '-', 'fsubr': '-', 'fmul': '*', 'fdiv': '/', 'fdivr': '/'}[base_op]
                rev = base_op in ('fsubr', 'fdivr')
                if len(ops) == 1 and ops[0].type == capstone.x86.X86_OP_MEM:
                    a, b = st[0], src(0)
                    st[0] = '%s %s %s' % (P(b), sym, P(a)) if rev else '%s %s %s' % (P(a), sym, P(b))
                elif len(ops) == 2:
                    d, s_ = sti(0), sti(1)
                    a, b = st[d], st[s_]
                    st[d] = '%s %s %s' % (P(b), sym, P(a)) if rev else '%s %s %s' % (P(a), sym, P(b))
                    if mn.endswith('p'):
                        st.pop(s_)
                elif len(ops) == 1:
                    k = sti(0)
                    if mn.endswith('p'):     # fXXXp st(k): st(k) = st(k) op st0; pop
                        a, b = st[k], st[0]
                        st[k] = '%s %s %s' % (P(b), sym, P(a)) if rev else '%s %s %s' % (P(a), sym, P(b))
                        st.pop(0)
                    else:                   # fXXX st(k): st0 = st0 op st(k)
                        a, b = st[0], st[k]
                        st[0] = '%s %s %s' % (P(b), sym, P(a)) if rev else '%s %s %s' % (P(a), sym, P(b))
                else:
                    a, b = st[1], st[0]
                    st[1] = '%s %s %s' % (P(b), sym, P(a)) if rev else '%s %s %s' % (P(a), sym, P(b))
                    st.pop(0)
            elif mn in ('fsin', 'fcos', 'fsqrt', 'fabs', 'frndint'):
                st[0] = '%s(%s)' % (mn[1:], st[0])
            elif mn == 'fchs':
                st[0] = '-' + P(st[0])
            elif mn == 'fxch':
                k = max(sti(i) for i in range(len(ops))) if ops else 1
                st[0], st[k] = st[k], st[0]
            elif mn in ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp'):
                b = src(0) if ops else (st[1] if len(st) > 1 else '?')
                out.append('%08x cmp %s ? %s' % (ins.address, st[0], b))
                n = {'fcomp': 1, 'fucomp': 1, 'fcompp': 2, 'fucompp': 2}.get(mn, 0)
                del st[:n]
            elif mn == 'fpatan':
                st[1] = 'atan2(%s, %s)' % (st[1], st[0])
                st.pop(0)
            elif mn == 'fptan':
                st[0] = 'tan(%s)' % st[0]
                st.insert(0, '1')
            elif mn == 'fnstsw':
                pass
            else:
                out.append('%08x ?? %s %s' % (ins.address, mn, ins.op_str))
        except IndexError:
            out.append('%08x !! stack underflow at %s %s' % (ins.address, mn, ins.op_str))
            st = []
    if '--c' in argv:
        # C-ish: every slot store becomes a local, the final st0 the return value
        for o in out:
            m = re.match(r'^[0-9a-f]{8} (\w+_\d+) = (.*)$', o)
            if m:
                print('    double %s = %s;' % (m.group(1), m.group(2)))
            else:
                print('    // ' + o)
        if st:
            print('    return %s;' % st[0])
        return
    for o in out:
        print(o)
    print('final stack:', st)


if __name__ == '__main__':
    main(sys.argv[1:])
