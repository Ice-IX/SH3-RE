"""Side-by-side disassembly of one source variant (fm_variant.py variant file) against the original.

Usage: python fm_vshow.py TU.cpp SYMBOL_SUBSTRING ADDR variants.py LABEL [--diff]
Applies the replacements of variant LABEL to a temporary copy of TU.cpp (same directory, so
build.json/includes apply), compiles it and prints fm_show's side-by-side listing.  --diff
prints only the differing lines.  The real TU is never modified.
"""
import io
import os
import sys
import contextlib

sys.path.insert(0, os.path.dirname(__file__))
import fm_show  # noqa: E402


def main(argv):
    only = '--diff' in argv
    argv = [a for a in argv if a != '--diff']
    cpp, sym, addr, vfile, label = argv
    ns = {}
    exec(open(vfile).read(), ns)
    reps = dict(ns['VARIANTS'])[label]
    src = open(cpp, encoding='latin1').read()
    for old, new in reps:
        if old not in src:
            sys.exit('replacement not found: %r' % old[:60])
        src = src.replace(old, new, 1)
    tmp = os.path.join(os.path.dirname(os.path.abspath(cpp)), '_fmvshow_%d.cpp' % os.getpid())
    with open(tmp, 'w', encoding='latin1') as f:
        f.write(src)
    buf = io.StringIO()
    try:
        with contextlib.redirect_stdout(buf):
            fm_show.main([tmp, sym, addr])
    finally:
        os.remove(tmp)
    for ln in buf.getvalue().splitlines():
        if not only or '!=' in ln or ln.startswith(('compiled', 'sizes')):
            print(ln)


if __name__ == '__main__':
    main(sys.argv[1:])
