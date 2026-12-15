"""sh3_mapgridgen.py <hexaddr> [name]: generate the C++ of one of MapGrid.cpp's
"append sub-square number" functions (switch on the square, v = table[-(int)(y / k)], then
strcat(m_name, _itoa(v))) from the original's disassembly.  Prints the code or the reason it
does not fit the pattern.  (Menu project helper, worker AH.)"""
import sys, struct, re, pefile, capstone

pe = pefile.PE(r'E:\SH3\vanilla\sh3.exe.vanilla')
def rd(a, n): return pe.get_data(a - 0x400000, n)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

NEW = set()
LOCAL = {}
REGSLOTS = set()
TABLES = {0x528878 - 0x28 * k: 'g_sub%d' % k for k in range(9)}

def ins_at(a, n=12):
    return list(md.disasm(rd(a, 0x700), a))[:n]

def groups():
    sl = LOCAL['slots']; offs = sorted(sl)
    gs = []
    for o in offs:
        if not gs or o in REGSLOTS or o != gs[-1][-1] + 4:
            gs.append([o])
        else:
            gs[-1].append(o)
    return gs

def local_ref(o):
    for k, g in enumerate(groups()):
        if g[0] <= o <= g[-1] + 4:
            return '(t%d + %d)' % (k, (o - g[0]) // 4)
    return '?%x' % o

def gen(addr, name):
    """C++ text of the function at addr (prologue stores -> local tables, jump table -> cases)."""
    ins = ins_at(addr, 400)
    base = None; cnt = None; jt = None
    delta = 0; regs = {}; slots = {}; jdelta = 0
    for i in ins:
        mn, op = i.mnemonic, i.op_str
        if mn == 'push':
            delta += 4
        if mn == 'sub' and op.startswith('esp, '):
            pass
        if mn == 'mov' and re.match(r'e[a-d]x, (0x)?[0-9a-f]+$', op):
            regs[op.split(', ')[0]] = int(op.split(', ')[1], 0)
        if mn == 'xor':
            r = op.split(', ')
            if r[0] == r[1]: regs[r[0]] = 0
        m = re.match(r'dword ptr \[esp(?: \+ ((?:0x)?[0-9a-f]+))?\], (.+)$', op)
        if mn == 'mov' and m:
            off = int(m.group(1) or '0', 0) - delta
            v = m.group(2)
            if re.match(r'(0x)?[0-9a-f]+$', v): slots[off] = int(v, 0)
            elif v in regs:
                slots[off] = regs[v]; REGSLOTS.add(off)
        if mn == 'mov' and op.startswith('ecx, dword ptr [esp'):
            regs.pop('ecx', None)
        if mn == 'add' and op.startswith('ecx, -'):
            base = -int(op.split(', ')[1], 0)
        if mn == 'sub' and op.startswith('ecx, ') and not op.startswith('ecx, e'):
            base = int(op.split(', ')[1], 0)
        if mn == 'cmp' and re.match(r'ecx, (0x)?[0-9a-f]+$', op) and cnt is None:
            cnt = int(op.split(', ')[1], 0) + 1
        if mn == 'jmp' and 'ecx*4' in op:
            jt = int(re.search(r'0x([0-9a-f]+)\]', op).group(1), 16)
            jdelta = delta
            break
    LOCAL['slots'] = slots
    LOCAL['delta'] = jdelta
    if jt is None or cnt is None:
        return None, 'no switch'
    if base is None:
        base = 0
    targets = struct.unpack('<%dI' % cnt, rd(jt, 4 * cnt))
    cases = []
    for k, t in enumerate(targets):
        body = ins_at(t, 8)
        kc = None; tab = None
        for i in body:
            if i.mnemonic in ('fmul', 'fdiv') and 'qword ptr [0x' in i.op_str:
                ka = int(re.search(r'0x([0-9a-f]+)', i.op_str).group(1), 16)
                kc = struct.unpack('<d', rd(ka, 8))[0]
            if i.mnemonic == 'mov' and re.match(r'e[cd]x, 0x52[89][0-9a-f]{3}$', i.op_str):
                tab = int(i.op_str.split(', ')[1], 16)
                break
            if i.mnemonic == 'lea' and re.match(r'e[cd]x, \[esp \+ (0x)?[0-9a-f]+\]$', i.op_str):
                tab = 'LOCAL' + i.op_str.split('+ ')[1].rstrip(']')
                break
            if i.mnemonic in ('push', 'ret'):
                break
        if kc is None or tab is None:
            continue    # default
        if isinstance(tab, str):
            sl = LOCAL['slots']; lo = min(sl)
            o = int(tab[5:], 0) - LOCAL['delta']
            TABLES[tab] = local_ref(o)
        if tab not in TABLES:
            TABLES[tab] = 'g_t%x' % tab
            NEW.add(tab)
        div = 1.0 / kc
        f = struct.unpack('<f', struct.pack('<f', div))[0]
        lit = repr(round(f, 6)).rstrip('0').rstrip('.') + 'f'
        if lit.startswith('-') is False:
            pass
        cases.append((base + k, TABLES[tab], lit))
    if not cases:
        return None, 'no cases'
    out = ['// FUNCTION: SH3 0x%08x' % addr,
           'void CMapGrid::%s(int square, double y)' % name, '{', '    char buf[8];'] + ['    int t%d[%d] = { %s };' % (k, len(g), ', '.join('0x%x' % LOCAL['slots'][o] for o in g))
               for k, g in reversed(list(enumerate(groups()))) if any(c[1].startswith('(t%d ' % k) for c in cases)] + ['    int v = 0;',
           '    switch (square) {']
    for c, t, lit in cases:
        out.append('    case 0x%x: v = %s[-(int)(y / %s)]; break;' % (c, t, lit))
    out += ['    }', '    if (v >= 0)', '        strcat(m_name, _itoa(v, buf, 10));', '}']
    return '\n'.join(out) + '\n', None

if __name__ == '__main__':
    a = int(sys.argv[1], 16)
    name = sys.argv[2] if len(sys.argv) > 2 else 'AppendSub_%x' % a
    code, err = gen(a, name)
    if err:
        sys.exit('%x: %s' % (a, err))
    sys.stdout.write(code)
    for t in sorted(NEW):
        sys.stderr.write('extern const int g_t%x[];' % t + chr(10))
