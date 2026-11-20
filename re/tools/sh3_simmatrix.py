"""Print sh3match's binding similarity of compiled functions against addresses.

Usage: sh3_simmatrix.py <TU.cpp> <symbol-substring>[,<substr>...] <addr>[,<addr>...]
Shows similarity(sec, image@addr) (the score sh3match's global binder sorts by) for each
pair, to see why an annotation binds to the wrong function.  (worker R)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    cpp = argv[0]
    subs = argv[1].split(',')
    addrs = [int(a, 16) for a in argv[2].split(',')]
    proj_dir, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3_simmatrix_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    funcs = sh3match.compiled_functions(obj)
    print('%-50s ' % '' + ' '.join('%8x' % a for a in addrs))
    for name, sec in funcs:
        if not any(s in name for s in subs):
            continue
        row = [sh3match.similarity(sec, img.read(a, len(sec.data))) for a in addrs]
        print('%-50s ' % name[:50] + ' '.join('%8.3f' % r for r in row))
    os.remove(out_obj)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
