"""Dump one TU range of an .act for reconstruction: every function of the ss_funcs inventory in
[from, to) as Ghidra's decompilation when there is one (blank lines dropped), else as annotated
disassembly (ss_dis); then the vftables the range references (cb_vt).

Usage: cb_dump.py <ss_funcs target> <from> <to> [--asm]   (--asm: disassembly for every function)
"""
import io
import os
import sys
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
import ss_funcs  # noqa: E402
import cb_vt  # noqa: E402


def compact_props(body):
    """A runtime-class constructor in Ghidra's form (nested EngAlloc / if / property ctor calls)
    as one line per property: allocation line, class, arguments (the variable of each child)."""
    import re
    joined = ' '.join(ln.strip() for ln in body)
    alloc = {}
    for m in re.finditer(r'(\w+) = (?:\([^)]*\))?EngAlloc\((\w+),"[^"]*",(\w+)\)', joined):
        alloc[m.group(1)] = int(m.group(3), 0)
    out = [body[0], body[1]]
    for m in re.finditer(r'(C\w+Prop)::C\w+Prop\s*\(\s*(?:\([^)]*\))?(\w+),(.*?)\);', joined):
        var, args = m.group(2), m.group(3)
        args = re.sub(r'\((?:CProperty|CCopyProp|CGroupProp|void|char) \*\)', '', args)
        for v, ln in alloc.items():
            args = re.sub(r'\b%s\b' % v, '@L%d' % ln, args)
        out.append('  L%-4s %s(%s)' % (alloc.get(var, '?'), m.group(1), args))
    for m in re.finditer(r'ExportClass\s*\((.*?)\);', joined):
        args = m.group(1)
        for v, ln in alloc.items():
            args = re.sub(r'\b%s\b' % v, '@L%d' % ln, args)
        out.append('  ExportClass(%s)' % args)
    tail = [ln for ln in body if 'EngAlloc' not in ln and 'Prop' not in ln and 'ExportClass' not in ln
            and not re.match(r'\s*(if|else|\{|\}|this\w* = |\*\(undefined \*\*\*\)this)', ln)
            and not re.match(r'\s*(CCopyProp|CProperty|CGroupProp|CRuntimeProps) \*', ln)]
    out += tail[2:]
    return '\n'.join(out)


def main(argv):
    target, lo, hi = argv[0], int(argv[1], 16), int(argv[2], 16)
    asm = '--asm' in argv
    gh = ss_funcs.TARGETS[target][3]
    ddir = os.path.join(r'E:\SH3\re\analysis', gh, 'decomp')
    path, starts, end = ss_dis.inventory(target)
    sel = [s for s in starts if lo <= s < hi]
    for s in sel:
        f = os.path.join(ddir, '%08x.c' % s)
        if os.path.exists(f) and not asm:
            body = [ln.rstrip() for ln in open(f, encoding='latin1') if ln.strip()]
            body = [ln for ln in body if not ln.lstrip().startswith('/* WARNING')]
            text = '\n'.join(body)
            if 'ExportClass' in text and 'EngAlloc' in text:
                text = compact_props(body)
            print(text)
        else:
            buf = io.StringIO()
            with redirect_stdout(buf):
                ss_dis.main([target, '%x' % s])
            print(buf.getvalue().rstrip())
    # vftables referenced from the range
    buf = io.StringIO()
    with redirect_stdout(buf):
        cb_vt.main([target])
    out, keep = [], False
    for ln in buf.getvalue().splitlines():
        if ln.startswith('vtbl'):
            users = [int(u, 16) for u in ln.split('used by')[1].split()] if 'used by' in ln else []
            keep = any(lo <= u < hi for u in users) and len(users) < 6
        if keep:
            out.append(ln)
    print('\n'.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
