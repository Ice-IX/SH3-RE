"""Compile a TU as sh3match does and dump its .bss/.data layout and the $S numbers of its
dynamically initialised objects (clorder.py obj), to pick global names that reproduce the
original .bss order (docs/cl-data-order.md).

Usage: sc2_bss.py <TU.cpp> [name ...]   (names: also print their global-table buckets)
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import clorder  # noqa: E402
import sh3match  # noqa: E402


def main(argv):
    cpp = os.path.abspath(argv[0])
    proj, cfg = sh3match.find_build_json(cpp)
    work = sh3match.make_workdir('sc2_bss')
    try:
        obj_path = os.path.join(work, 'tu.obj')
        sh3match.compile_tu(cpp, proj, cfg, obj_path, work)
        info = clorder.objinfo(obj_path)
        for k, v in info.items():
            print(k, v)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    for n in argv[1:]:
        print('%-40s bucket %4d' % (n, clorder.bucket(n, clorder.GLOBAL_MASK)))


if __name__ == '__main__':
    main(sys.argv[1:])
