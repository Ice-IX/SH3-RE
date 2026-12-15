"""sh3_symdiff with extra compiler flags (build.json untouched, no progress report written).

Usage: sh3_flagdiff.py "<extra flags>" <TU.cpp> <symbol-substring> <addr> [--brief]
The extra flags are appended after build.json's flags (so /O1 etc. override /O2).
(worker W)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402
from match import match_object, show_diff  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402


def main(argv):
    brief = '--brief' in argv
    argv = [a for a in argv if a != '--brief']
    extra, cpp, want, addr = argv[0], argv[1], argv[2], int(argv[3], 16)
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg)
    cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' ' + extra
    image_key = cfg.get('image', 'sh3exe')
    img = Image(sh3match.IMAGES[image_key])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3_flagdiff_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    funcs = sh3match.compiled_functions(CoffObject.load(out_obj))
    cands = [n for n, s in funcs if want in n]
    if len(cands) != 1:
        print('ambiguous/none:', cands)
        return 1
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(sh3match.IMAGES[image_key]))
    db.bind(cands[0], addr, source='cli')
    for r in match_object(out_obj, img, db, only={cands[0]}):
        print(r.summary())
        if not r.ok and not brief:
            show_diff(out_obj, img, r)
    os.remove(out_obj)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
