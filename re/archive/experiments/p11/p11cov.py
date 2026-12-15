"""p2cov.py LOG IMAGE NEWDLL FUNC... [--all]: branchcov.py (re/experiments/kbool) for any image; FUNC may be
ORIGVA=NEWVA."""
import os, re, shutil, sys, tempfile
sys.path.insert(0, 'E:/SH3/re/experiments/kbool')
sys.path.insert(0, 'E:/SH3/re/tools')
import branchcov as B
import emucheck as E
import dll_recipes

args = [a for a in sys.argv[1:] if not a.startswith('--')]
show_all = '--all' in sys.argv
log, image, newdll = args[:3]
src = dll_recipes.RECIPES[image]['original']
tmp = tempfile.mkdtemp(prefix='p11cov_')
try:
    copy = os.path.join(tmp, os.path.basename(src))
    shutil.copyfile(src, copy)
    orig = E.Side('original', copy, image=image)
    new = E.Side('new', newdll, map_path=os.path.splitext(newdll)[0] + '.map')
    edges = B.load_edges(log)
    for f in args[3:]:
        m = re.fullmatch(r'([0-9a-fA-F]{8})=([0-9a-fA-F]{8})', f)
        if m:
            ova, nva, sym, status = int(m.group(1), 16), int(m.group(2), 16), f, None
        else:
            ova, nva, sym, status = E.find_function(f, orig, new, image)
        out = ['%s (%s)' % (sym, status)]
        B.report(orig, 'original', ova, orig.extent(ova), edges['orig'], 2, show_all, out)
        B.report(new, 'ours    ', nva, new.extent(nva), edges['new'], 2, show_all, out)
        print('\n'.join(out))
finally:
    shutil.rmtree(tmp, ignore_errors=True)
