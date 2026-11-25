r"""branchcov.py LOG --image IMAGE --new OUR.dll FUNC... [--all] [--ctx N] [--json F]: per-jcc coverage of
emulation runs recorded by re/experiments/kbool/sitecustomize.py into LOG (comma list / globs), for any image
(re/experiments/kbool/branchcov.py is the Kernel-only original of this; same output).  The original is read
only from a copy (dll_recipes' `original`), as data.
"""
import argparse
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, os.path.join(HERE, '..', 'kbool'))
import emucheck as E  # noqa: E402
import branchcov as K  # noqa: E402  (kbool's: load_edges, report)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('funcs', nargs='+')
    ap.add_argument('--image', required=True)
    ap.add_argument('--new', required=True)
    ap.add_argument('--orig', default=None)
    ap.add_argument('--ctx', type=int, default=3)
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--json', default=None)
    a = ap.parse_args(argv)
    import dll_recipes
    src = a.orig or dll_recipes.RECIPES[a.image]['original']
    tmp = tempfile.mkdtemp(prefix='branchcov_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image=a.image)
        new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
        orig.sig_names = E.signature_names(new)
        edges = K.load_edges(a.log)
        res = {}
        for f in a.funcs:
            ova, nva, sym, status = E.find_function(f, orig, new, a.image)
            out = ['%s (%s)' % (sym, status)]
            co = K.report(orig, 'original', ova, orig.extent(ova), edges['orig'], a.ctx, a.all, out)
            cn = K.report(new, 'ours    ', nva, new.extent(nva), edges['new'], a.ctx, a.all, out)
            res['%08x' % ova] = {'symbol': sym, 'original': co, 'ours': cn}
            print('\n'.join(out))
        if a.json:
            json.dump(res, open(a.json, 'w'), indent=1)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
