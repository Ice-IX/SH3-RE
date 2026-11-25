"""cov.py LOG --new OUR\\SH3Collisions.act FUNC... [--all] [--ctx N]: kbool/branchcov.py for SH3Collisions
(the branch-edge log of kbool/sitecustomize.py, written by runcases.py --cov): per-jcc coverage of the
original's and our copy of each function; prints the one-sided / unreached jccs with context."""
import argparse
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, os.path.join(HERE, '..', 'kbool'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import branchcov as B  # noqa: E402
import dll_recipes  # noqa: E402


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('funcs', nargs='+')
    ap.add_argument('--new', required=True)
    ap.add_argument('--ctx', type=int, default=3)
    ap.add_argument('--all', action='store_true')
    a = ap.parse_args(argv)
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p7cov_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
        edges = B.load_edges(a.log)
        for f in a.funcs:
            ova, nva, sym, status = E.find_function(f, orig, new, 'sh3sim')
            out = ['%s (%s)' % (sym, status)]
            B.report(orig, 'original', ova, orig.extent(ova), edges['orig'], a.ctx, a.all, out)
            B.report(new, 'ours    ', nva, new.extent(nva), edges['new'], a.ctx, a.all, out)
            print('\n'.join(out))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
