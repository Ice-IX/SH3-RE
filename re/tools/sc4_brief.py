"""Compact TU dump for SH3Controllers-style .act reconstruction (cb_dump.py, shortened): small
functions as annotated disassembly, runtime-class constructors as cb_dump's property lines, and
large functions (> --max bytes, default 160) only as a summary line: size, the imports and own
functions they call, the strings they use.  Then the range's vftables.

Usage: sc4_brief.py <ss_funcs target> <from> <to> [--max N] [--full addr,addr]
"""
import io
import os
import re
import sys
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
import ss_funcs  # noqa: E402
import cb_dump  # noqa: E402


def main(argv):
    mx = 160
    full = set()
    if '--max' in argv:
        i = argv.index('--max')
        mx = int(argv[i + 1])
        del argv[i:i + 2]
    if '--full' in argv:
        i = argv.index('--full')
        full = {int(a, 16) for a in argv[i + 1].split(',')}
        del argv[i:i + 2]
    target, lo, hi = argv[0], int(argv[1], 16), int(argv[2], 16)
    gh = ss_funcs.TARGETS[target][3]
    ddir = os.path.join(r'E:\SH3\re\analysis', gh, 'decomp')
    path, starts, end = ss_dis.inventory(target)
    ends = starts[1:] + [end]
    for s, e in zip(starts, ends):
        if not (lo <= s < hi):
            continue
        buf = io.StringIO()
        with redirect_stdout(buf):
            ss_dis.main([target, '%x' % s])
        asm = buf.getvalue().rstrip()
        f = os.path.join(ddir, '%08x.c' % s)
        text = None
        if os.path.exists(f):
            body = [ln.rstrip() for ln in open(f, encoding='latin1') if ln.strip()]
            body = [ln for ln in body if not ln.lstrip().startswith('/* WARNING')]
            text = '\n'.join(body)
            if 'ExportClass' in text and 'EngAlloc' in text:
                print('; ---- %08x (%d bytes) class ctor' % (s, e - s))
                print(cb_dump.compact_props(body))
                continue
        if e - s <= mx or s in full:
            print(asm)
            continue
        calls, strs = [], []
        for ln in asm.splitlines():
            m = re.search(r'call\s+(\S.*?)\s*(?:;\s*(.*))?$', ln)
            if m:
                c = m.group(2) or m.group(1)
                c = re.sub(r'^\w+!', '', c)
                c = re.sub(r'(public|private|protected): |virtual |__thiscall |__cdecl |static ', '', c)
                if c not in calls:
                    calls.append(c)
            m = re.search(r"; '(.*)'", ln)
            if m and m.group(1) not in strs:
                strs.append(m.group(1))
        print('; ---- %08x (%d bytes) LARGE  calls: %s' % (s, e - s, ' | '.join(calls)[:900]))
        if strs:
            print(';      strings: %s' % ' | '.join(strs)[:500])
    buf = io.StringIO()
    with redirect_stdout(buf):
        import cb_vt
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
