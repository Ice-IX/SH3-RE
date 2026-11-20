"""sh3_mapgridparts.py <hexaddr> <name>: generate the C++ of a MapGrid.cpp "draw part" function
(DrawGridLine / GridLineTo / DrawSubGrid / DrawSquare calls with constant coordinates) from the
Ghidra C in re/analysis/sh3exe/decomp.  Exits non-zero when a line does not fit the pattern.
(Menu project helper, worker AH.)"""
import sys, re, struct

def flit(v):
    """shortest float literal that round-trips through float32"""
    f = struct.unpack('<f', struct.pack('<f', v))[0]
    for d in range(1, 10):
        s = '%.*g' % (d, f)
        if struct.unpack('<f', struct.pack('<f', float(s)))[0] == f:
            break
    if '.' not in s and 'e' not in s:
        s += '.0'
    return s + 'f'

def hexf(tok):
    tok = tok.strip()
    if tok.startswith('0x'):
        return flit(struct.unpack('<f', struct.pack('<I', int(tok, 16)))[0])
    return tok

def coord(expr, scale, off):
    """Ghidra's `_DAT_scale * k + _DAT_off` style coordinate as a float literal k, or None."""
    e = expr.replace(' ', '')
    S, O = '_DAT_%s' % scale, '_DAT_%s' % off
    m = re.fullmatch(r'%s\*([\d.]+)\+%s' % (S, O), e)
    if m: return flit(float(m.group(1)))
    m = re.fullmatch(r'%s-%s\*([\d.]+)' % (O, S), e)
    if m: return flit(-float(m.group(1)))
    if e == '%s-%s' % (O, S): return '-1.0f'
    if e == '%s+%s' % (S, O): return '1.0f'
    if e == '%s+%s+%s' % (S, S, O): return '2.0f'
    return None

def gen(addr, name):
    """C++ text of CMapGrid::<name> from Ghidra's decomp/<addr>.c, one call per statement."""
    src = open(r'E:\SH3\re\analysis\sh3exe\decomp\%x.c' % addr).read()
    body = src[src.index('{', src.index('(')) + 1: src.rindex('}')]
    body = re.sub(r'\s+', ' ', body)
    stmts = [s.strip() for s in re.split(r';', body) if s.strip()]
    out = ['// FUNCTION: SH3 0x%08x' % addr, 'void CMapGrid::%s()' % name, '{']
    ind = '    '
    for s in stmts:
        s = s.strip()
        if s in ('int in_ECX', 'return', '}', '} return'):
            continue
        s2 = s
        if s2.startswith('}'):
            ind = '    '; out.append('    }'); s2 = s2[1:].strip()
            if not s2 or s2 == 'return': continue
        m = re.fullmatch(r"if \(\*\(char \*\)\(in_ECX \+ 0x24\) != '\\0'\) \{ (.*)", s2)
        if m:
            out.append('    if (m_24) {'); ind = '        '; s2 = m.group(1)
        m = re.fullmatch(r'\*\(undefined4 \*\)\(in_ECX \+ 0x28\) = \*\(undefined4 \*\)\(in_ECX \+ 0x(1[48c])\)', s2)
        if m:
            out.append(ind + 'm_color = m_colors[%d];' % ((int(m.group(1), 16) - 0x14) // 4)); continue
        m = re.fullmatch(r'FUN_004975a0\((.*)\)', s2)
        if m:
            a = [hexf(t) for t in m.group(1).split(',')]
            out.append(ind + 'DrawGridLine(%s);' % ', '.join(a)); continue
        m = re.fullmatch(r'FUN_0049b9a0\((.*)\)', s2)
        if m:
            a = [hexf(t) for t in m.group(1).split(',')]
            out.append(ind + 'DrawSquare(%s);' % ', '.join(a)); continue
        m = re.fullmatch(r'FUN_0049b860\((.*)\)', s2)
        if m:
            a = [t.strip() for t in m.group(1).split(',')]
            a = a[:6] + [hexf(t) for t in a[6:10]] + a[10:]
            out.append(ind + 'DrawSubGrid(%s);' % ', '.join(a)); continue
        m = re.fullmatch(r'\(\*\(code \*\)PTR_FUN_0053cd34\) \((.*),(.*), \*\(undefined4 \*\)\(PTR_PTR_0053cfa8 \+ 0x28\)\)', s2)
        if m:
            x = coord(m.group(1), '0053cd28', '005543c4'); y = coord(m.group(2), '0053cd2c', '005543c8')
            if x is None or y is None:
                return None, 'coord: ' + s2
            out.append(ind + 'GridLineTo(%s, %s);' % (x, y)); continue
        return None, 'unknown: ' + s2
    if ind != '    ':
        out.append('    }')
    out.append('}')
    return '\n'.join(out) + '\n', None

if __name__ == '__main__':
    code, err = gen(int(sys.argv[1], 16), sys.argv[2])
    if err:
        sys.exit(err)
    sys.stdout.write(code)
