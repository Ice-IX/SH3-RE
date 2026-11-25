"""sbs9.py (P9 copy of p8sim/sbs.py; also ORIGVA=OURSYMBOL pairs) FUNC [FUNC...] --new OUR\\SH3Sim.act [--image sh3sim] [--diff]: side-by-side
disassembly of one function of the original (a COPY, read as data) and of our build, for the P8 functional
review (docs/dll-rebuild/P8.md; copied from p7col).  Relocated operands and call / jump targets outside the function are named
(our map; the original's reports), branch targets inside the function are shown as +offset, so the two
listings compare as text.  --diff prints a unified diff of the two normalised listings instead.
"""
import argparse
import difflib
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import capstone  # noqa: E402

RAW = False


def name_of(side, va):
    ids = side.pe.names.get(va)
    if ids:
        return sorted(ids)[0]
    # containing name + offset
    best = None
    for a, ns in side.pe.names.items():
        if a <= va and (best is None or a > best[0]):
            best = (a, ns)
    if best and va - best[0] < 0x4000:
        return '%s+0x%x' % (sorted(best[1])[0], va - best[0])
    return '0x%08x' % va


def listing(side, va, end):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = side.pe.read(va, end - va) or b''
    out = []
    for ins in md.disasm(code, va):
        txt = ins.op_str
        # relocated dwords
        for off in range(ins.size - 3):
            a = ins.address + off
            if a in side.pe.relocs:
                v = struct.unpack_from('<I', code, a - va)[0]
                n = name_of(side, v)
                if RAW:
                    n = '%s{%08x}' % (n, v)
                txt = re.sub(r'0x0*%x\b' % v, n, txt)
        if ins.mnemonic in ('call', 'jmp') or ins.mnemonic.startswith('j') or ins.mnemonic == 'loop':
            m = re.fullmatch(r'0x([0-9a-f]+)', ins.op_str)
            if m:
                t = int(m.group(1), 16)
                if va <= t < end:
                    txt = '+0x%x' % (t - va)
                elif t in side.imp_at:
                    txt = side.imp_at[t]
                else:
                    txt = name_of(side, t)
        if '[0x' in txt or 'dword ptr [' in txt:
            pass
        out.append(('+0x%03x' % (ins.address - va), ins.mnemonic, txt))
        if ins.mnemonic == 'int3':
            break
    # strip trailing padding
    while out and out[-1][1] in ('int3', 'nop'):
        out.pop()
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('funcs', nargs='+')
    ap.add_argument('--new', required=True)
    ap.add_argument('--image', default='sh3sim')
    ap.add_argument('--diff', action='store_true')
    ap.add_argument('--raw', action='store_true', help='also show the raw address of relocated operands')
    a = ap.parse_args(argv)
    global RAW
    RAW = a.raw
    import dll_recipes
    src = dll_recipes.RECIPES[a.image]['original']
    tmp = tempfile.mkdtemp(prefix='sbs_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image=a.image)
        mp = os.path.splitext(a.new)[0] + '.map'
        new = E.Side('new', a.new, map_path=mp)
        for f in a.funcs:
            if '=' in f:   # P9: ORIGVA=OURSYMBOL (an unannotated pair)
                o, s = f.split('=', 1)
                ova, nva, sym, st = int(o, 16), new.by_name[s], s, 'pair'
            else:
                ova, nva, sym, st = E.find_function(f, orig, new, a.image)
            print('=== %s  original 0x%08x  new %s  (%s)' % (sym, ova, ('0x%08x' % nva) if nva else '-', st))
            lo = listing(orig, ova, orig.extent(ova))
            ln = listing(new, nva, new.extent(nva)) if nva else []
            if a.diff:
                A = ['%-6s %s' % (m, t) for _, m, t in lo]
                B = ['%-6s %s' % (m, t) for _, m, t in ln]
                for l in difflib.unified_diff(A, B, 'original', 'new', n=2, lineterm=''):
                    print(l)
            elif RAW:
                for tag, L in (('original', lo), ('new', ln)):
                    print('--- ' + tag)
                    for x in L:
                        print('%s %-6s %s' % x)
            else:
                w = 60
                for i in range(max(len(lo), len(ln))):
                    x = '%s %-6s %s' % lo[i] if i < len(lo) else ''
                    y = '%s %-6s %s' % ln[i] if i < len(ln) else ''
                    print('%-*s | %s' % (w, x[:w], y))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
