"""Compile one TU exactly like sh3match.py and keep the object (worker AV).

Usage: sh3_compileobj.py <TU.cpp> <out.obj>
Then e.g. sh3_objimports.py / phantoms.py on <out.obj>.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402


def main(argv):
    cpp, out_obj = argv
    proj_dir, cfg = sh3match.find_build_json(cpp)
    sh3match.compile_tu(cpp, proj_dir, cfg, os.path.abspath(out_obj))
    print('wrote', out_obj)


if __name__ == '__main__':
    main(sys.argv[1:])
