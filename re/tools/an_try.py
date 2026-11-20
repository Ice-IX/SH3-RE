"""Try source/header variants of an anim.act / Particles.act TU in a scratch copy of the tree
(shared headers untouched), then run sh3match (or mt_cmp, or print the emission order) on the copy.
Generalised mt_try.py.

Usage: an_try.py [--tu anim/Anim.cpp] [--show] [--only ADDR,...] [--sub REL::OLD::NEW ...]
                 [--cmp SYM ADDR] [--order]
  REL is a path below silenthunter3/src (e.g. anim/anim.h); OLD/NEW use \\n for newlines
  (or REL|||OLD|||NEW).  __FILE__ of the headers differs in the copy (absolute scratch path),
  so functions using a header __FILE__ show a string-contents reloc error there; ignore it.
"""
import argparse
import io
import os
import shutil
import sys
import tempfile
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
DIRS = ['Kernel', 'property', 'Utils', 'anim', 'particles']


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--tu', default='anim/Anim.cpp')
    ap.add_argument('--show', action='store_true')
    ap.add_argument('--only', default='')
    ap.add_argument('--sub', action='append', default=[])
    ap.add_argument('--cmp', nargs=2, metavar=('SYM', 'ADDR'), help='run mt_cmp on the copy instead')
    ap.add_argument('--head', type=int, default=0, help='with --cmp: print only N lines')
    ap.add_argument('--order', action='store_true', help='print the function emission order of the copy')
    a = ap.parse_args(argv)
    tmp = tempfile.mkdtemp(prefix='an_try_')
    try:
        root = os.path.join(tmp, 'silenthunter_root', 'silenthunter3', 'src')
        for d in DIRS:
            if os.path.isdir(os.path.join(SRC, d)):
                shutil.copytree(os.path.join(SRC, d), os.path.join(root, d))
        for s in a.sub:
            rel, old, new = s.split('|||', 2) if '|||' in s else s.split('::', 2)
            old = old.replace('\\n', '\n')
            new = new.replace('\\n', '\n')
            p = os.path.join(root, rel)
            txt = open(p, encoding='latin1').read()
            if txt.count(old) != 1:
                raise SystemExit('%s: %d occurrences of %r' % (rel, txt.count(old), old))
            open(p, 'w', encoding='latin1').write(txt.replace(old, new))
        sh3match.PROGRESS = os.path.join(tmp, '_progress')
        sh3match.SRC_ROOT = tmp
        sh3match.to_build_path = lambda p: os.path.abspath(p)
        cpp = os.path.join(root, a.tu.replace('/', os.sep))
        if a.order:
            from coff import CoffObject
            proj, cfg = sh3match.find_build_json(cpp)
            obj = os.path.join(tmp, 'o.obj')
            sh3match.compile_tu(cpp, proj, cfg, obj)
            co = CoffObject.load(obj)
            for n, sec in sh3match.compiled_functions(co):
                print('%5d %s' % (len(sec.data), n))
            ext = [x.name for x in co.symbols if x.secnum == 0 and x.sclass == 2]
            print('IMPORTS ' + ' '.join(ext))
            return
        if a.cmp:
            import mt_cmp
            buf = io.StringIO()
            with redirect_stdout(buf):
                mt_cmp.main([cpp, a.cmp[0], a.cmp[1]])
            lines = buf.getvalue().splitlines()
            print(chr(10).join(lines[:a.head] if a.head else lines))
            return
        buf = io.StringIO()
        with redirect_stdout(buf):
            sh3match.main([cpp] + (['--show'] if a.show else []))
        out = buf.getvalue().splitlines()
        only = [x.lower().replace('0x', '') for x in a.only.split(',') if x]
        keep = True
        for line in out:
            if line.startswith(('MATCH', 'DIFF', 'STUB', 'MISSING')):
                keep = not only or any(line.split()[1].lower().endswith(o) for o in only)
            if keep or not line.startswith(' ') and not line[:4].isalnum():
                print(line)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
