"""Compile one TU with its project's build.json (as sh3match does) and list the code sections
of the object in emission order: index, size, symbol.  Optional --out keeps the object.

Usage: cb_cc.py <TU.cpp> [--out file.obj]
"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    cpp = argv[0]
    out = argv[argv.index('--out') + 1] if '--out' in argv else os.path.join(
        tempfile.gettempdir(), 'cb_cc_%d.obj' % os.getpid())
    proj, cfg = sh3match.find_build_json(cpp)
    sh3match.compile_tu(cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    for name, sec in sh3match.compiled_functions(obj):
        print('%3d %5d  %s' % (sec.index, len(sec.data), name))
    if '--out' not in argv:
        os.remove(out)


if __name__ == '__main__':
    main(sys.argv[1:])
