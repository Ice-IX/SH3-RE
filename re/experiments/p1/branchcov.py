r"""branchcov.py IMAGE LOG --new OUR\X.dll FUNC... [--all] [--ctx N] [--json F]: per-jcc coverage of emucheck runs
recorded by re/experiments/kbool/sitecustomize.py (BRANCHCOV_LOG / BRANCHCOV_ORIG / BRANCHCOV_NEW), for any image of
dll_recipes.py (package P1, docs/dll-rebuild/P1.md).  The same report as kbool/branchcov.py (which is Kernel-only):
every conditional jump of the original and of ours, classified by the edges the runs executed.  The original is
read only from a copy, as data.
"""
import argparse
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, os.path.join(HERE, '..', 'kbool'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import branchcov as K  # noqa: E402  (kbool's: load_edges, report)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('log')
    ap.add_argument('funcs', nargs='+')
    ap.add_argument('--new', required=True)
    ap.add_argument('--ctx', type=int, default=3)
    ap.add_argument('--all', action='store_true')
    a = ap.parse_args(argv)
    r = dll_recipes.RECIPES[a.image]
    tmp = tempfile.mkdtemp(prefix='branchcov_')
    try:
        copy = os.path.join(tmp, os.path.basename(r['original']))
        shutil.copyfile(r['original'], copy)
        orig = E.Side('original', copy, image=r['image'])
        new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
        edges = K.load_edges(a.log)
        for f in a.funcs:
            ova, nva, sym, status = E.find_function(f, orig, new, r['image'])
            out = ['%s (%s)' % (sym, status)]
            K.report(orig, 'original', ova, orig.extent(ova), edges['orig'], a.ctx, a.all, out)
            K.report(new, 'ours    ', nva, new.extent(nva), edges['new'], a.ctx, a.all, out)
            print('\n'.join(out))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
