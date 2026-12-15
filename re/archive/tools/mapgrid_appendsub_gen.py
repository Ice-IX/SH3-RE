"""Draft CMapGrid::AppendSub_<addr> bodies (local count-prefixed tables + switch) from sh3.exe.

Source-generation aid for Menu/MapGrid.cpp (sh3.exe matching).  Reads the original
(E:\\SH3\\vanilla\\sh3.exe.vanilla) and the global table names declared in MapGrid.cpp, and
prints a C++ draft of each function to stdout.

Usage: mapgrid_appendsub_gen.py [+|-]ADDR ...   (hex addresses; a leading '+' forces the
`int v = 0;` declaration before the local tables, '-' after them, none = as the original's
first stores suggest)
"""
import re, struct, sys
import capstone

EXE = r'E:\SH3\vanilla\sh3.exe.vanilla'
MAPGRID = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Menu\MapGrid.cpp'
data = open(EXE, 'rb').read()
pe = struct.unpack_from('<I', data, 0x3c)[0]
nsec = struct.unpack_from('<H', data, pe + 6)[0]
optsz = struct.unpack_from('<H', data, pe + 20)[0]
base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
secs = []
off = pe + 24 + optsz
for i in range(nsec):
    vsz, va, rsz, raw = struct.unpack_from('<IIII', data, off + 8)
    secs.append((va + base, rsz, raw))
    off += 40


def rd(va, n):
    for sva, rsz, raw in secs:
        if sva <= va < sva + rsz:
            return data[raw + va - sva: raw + va - sva + n]
    raise ValueError(hex(va))


md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True

# global table names from MapGrid.cpp
gnames = {}
for line in open(MAPGRID, encoding='latin-1'):
    m = re.match(r'\s*extern const int (\w+)\[[^\]]*\];\s*(?://\s*0x([0-9a-fA-F]+))?', line)
    if m:
        if m.group(2):
            gnames[int(m.group(2), 16)] = m.group(1)
        mm = re.match(r'g_t([0-9a-f]{6})$', m.group(1))
        if mm:
            gnames[int(mm.group(1), 16)] = m.group(1)


def insns(va, n=0x800):
    return list(md.disasm(rd(va, n), va))


def divisor(c):
    """Spell the fmul constant c (= 1 / -f) as the float literal '-f' when f is a two-decimal float."""
    for k in range(1, 2000):
        f = k / 100.0
        fs = struct.unpack('<f', struct.pack('<f', f))[0]
        if 1.0 / -fs == c:
            return '-%sf' % ('%g' % f)
    return '1/%r' % c


def gen(addr, force=None):
    """C++ draft of the AppendSub function at addr: replay the prologue's constant stores to
    recover the local tables, then read every switch case (jump table) for its divisor and table.
    force: None = infer, True/False = declare `v` before/after the tables."""
    code = insns(addr)
    regs = {}
    delta = 0
    stores = []      # (slot, value) in order
    vfirst = None
    jt = None
    swbase = None
    cnt = None
    for ins in code:
        s = ins.mnemonic + ' ' + ins.op_str
        if ins.mnemonic == 'push':
            delta += 4
            continue
        if ins.mnemonic == 'mov' and re.match(r'^(e[a-ds][xi]|e[sd]i), (0x[0-9a-f]+|\d+)$', ins.op_str):
            r, v = ins.op_str.split(', ')
            regs[r] = int(v, 0)
            if vfirst is None and stores == []:
                vfirst = delta > 0
            continue
        if ins.mnemonic == 'mov' and ins.op_str.startswith('e') and ', ecx' in ins.op_str and vfirst is None:
            continue
        m = re.match(r'dword ptr \[esp(?: \+ (0x[0-9a-f]+|\d+))?\], (.*)$', ins.op_str)
        dst = ins.op_str.split(',')[0].strip()
        if ins.mnemonic == 'xor' and re.match(r'(e..), \1$', ins.op_str):
            regs[dst] = 0
            continue
        if not m and dst in regs and ins.mnemonic not in ('cmp', 'test', 'push'):
            del regs[dst]
        if ins.mnemonic == 'mov' and m:
            slot = int(m.group(1) or '0', 0) - delta
            src = m.group(2)
            if src in regs:
                val = regs[src]
            elif re.match(r'^(0x[0-9a-f]+|\d+)$', src):
                val = int(src, 0)
            else:
                continue
            stores.append((slot, val, src in regs))
            continue
        m = re.match(r'(e..), (-0x[0-9a-f]+|0x[0-9a-f]+)$', ins.op_str)
        if ins.mnemonic == 'add' and m:
            v = int(m.group(2), 0)
            if v < 0:
                swbase = -v
        if ins.mnemonic == 'cmp' and re.match(r'e.., (0x[0-9a-f]+|\d+)$', ins.op_str):
            cnt = int(ins.op_str.split(', ')[1], 0)
        if ins.mnemonic == 'cmp' and re.match(r'e.., e..$', ins.op_str) and ins.op_str.split(', ')[1] in regs:
            cnt = regs[ins.op_str.split(', ')[1]]
        m = re.match(r'dword ptr \[e..\s*\*\s*4\s*\+\s*(0x[0-9a-f]+)\]', ins.op_str)
        if ins.mnemonic == 'jmp' and m:
            jt = int(m.group(1), 16)
            break
    # stores are relative to esp after the pushes (delta at the end of the prologue)
    pro = delta
    vals = {}
    order = []
    for slot, val, _ in stores:
        vals[slot] = val
    targets = struct.unpack('<%dI' % (cnt + 1), rd(jt, 4 * (cnt + 1)))
    cases = []
    for k, t in enumerate(targets):
        div = None
        tab = None
        for ins in insns(t, 0x40):
            m = re.match(r'qword ptr \[(0x[0-9a-f]+)\]', ins.op_str)
            if ins.mnemonic == 'fmul' and m:
                div = divisor(struct.unpack('<d', rd(int(m.group(1), 16), 8))[0])
            m = re.match(r'e.., \[esp(?: \+ (0x[0-9a-f]+|\d+))?\]', ins.op_str)
            if ins.mnemonic == 'lea' and m and tab is None:
                tab = ('L', int(m.group(1) or '0', 0) - pro)
            m = re.match(r'e.., (0x[0-9a-f]{6})$', ins.op_str)
            if ins.mnemonic == 'mov' and m and tab is None:
                tab = ('G', int(m.group(1), 16))
            if ins.mnemonic in ('jmp', 'ret') or (ins.mnemonic == 'mov' and 'eax, dword ptr' in ins.op_str):
                break
        cases.append((swbase + k, div, tab))
    # local tables: start = base - 4
    starts = sorted({tab[1] - 4 for _, _, tab in cases if tab and tab[0] == 'L'})
    slots = sorted(vals)
    tables = []
    for i, st in enumerate(starts):
        end = starts[i + 1] if i + 1 < len(starts) else max(slots) + 4
        tables.append((st, [vals[s] for s in range(st, end, 4) if s in vals]))
    name = {st: 't' + chr(ord('A') + i) for i, (st, _) in enumerate(tables)}
    # declaration order = order of the first non-count store of each table
    firsts = {}
    for idx, (slot, val, fromreg) in enumerate(stores):
        for st, vs in tables:
            if not fromreg and st <= slot < st + 4 * len(vs) and st not in firsts:
                firsts[st] = idx
    decl = sorted(tables, key=lambda t: firsts.get(t[0], 1 << 30))
    out = []
    out.append('// FUNCTION: SH3 0x%08x' % addr)
    out.append('void CMapGrid::AppendSub_%x(int square, double y)' % addr)
    out.append('{')
    out.append('    char buf[8];')
    if force is not None:
        vfirst = force
    if vfirst:
        out.append('    int v = 0;')
    for st, vs in decl:
        out.append('    int %s[%d] = { %s };' % (name[st], len(vs), ', '.join('0x%x' % v for v in vs)))
    if not vfirst:
        out.append('    int v = 0;')
    out.append('    switch (square) {')
    for sq, div, tab in cases:
        if tab is None:
            continue
        if tab[0] == 'L':
            expr = '(%s + 1)' % name[tab[1] - 4]
        else:
            expr = gnames.get(tab[1], 'g_t%06x' % tab[1])
        out.append('    case 0x%x: v = %s[-(int)(y / %s)]; break;' % (sq, expr, div))
    out.append('    }')
    out.append('    if (v >= 0)')
    out.append('        strcat(m_name, _itoa(v, buf, 10));')
    out.append('}')
    return '\n'.join(out)


for a in sys.argv[1:]:
    print(gen(int(a.lstrip("+-"), 16), True if a[0] == "+" else (False if a[0] == "-" else None)))
    print()
