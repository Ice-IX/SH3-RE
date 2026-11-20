"""Compile a TU like sh3match.py, but bind one compiled function explicitly by
(a substring of) its symbol name and show its diff against an address.

Usage: sh3_symdiff.py <TU.cpp> <symbol-substring> <addr>
       sh3_symdiff.py <TU.cpp> --list        (list compiled functions + sizes)
Useful while sh3match.py's greedy similarity binding picks the wrong function
for a badly matching annotation.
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
    cpp = argv[0]
    proj_dir, cfg = sh3match.find_build_json(cpp)
    image_key = cfg.get('image', 'sh3exe')
    img = Image(sh3match.IMAGES[image_key])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3_symdiff_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    funcs = sh3match.compiled_functions(obj)
    if argv[1] == '--list':
        for name, sec in funcs:
            print('%6d %s' % (len(sec.data), name))
        return 0
    want, addr = argv[1], int(argv[2], 16)
    cands = [n for n, s in funcs if want in n]
    if len(cands) != 1:
        print('ambiguous/none:', cands)
        return 1
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(sh3match.IMAGES[image_key]))
    db.bind(cands[0], addr, source='cli')
    for r in match_object(out_obj, img, db, only={cands[0]}):
        print(r.summary())
        if not r.ok:
            show_diff(out_obj, img, r)
            for o, s, e, f in r.reloc_errors:
                print('      reloc @+%#x %s expected %s found %s' % (o, s, e, f))
    os.remove(out_obj)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
