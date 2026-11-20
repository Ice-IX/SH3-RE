"""Compile a TU as sh3match does and list its code sections in emission order: section number,
size, function symbol (to see which functions/COMDATs a TU emits and in what order).

Usage: sc_syms.py <TU.cpp> [substring]
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402


def main(argv):
    cpp = os.path.abspath(argv[0])
    flt = argv[1] if len(argv) > 1 else None
    proj, cfg = sh3match.find_build_json(cpp)
    work = sh3match.make_workdir('sc_syms')
    try:
        obj_path = os.path.join(work, 'tu.obj')
        sh3match.compile_tu(cpp, proj, cfg, obj_path, work)
        obj = sh3match.CoffObject.load(obj_path)
        for name, sec in sh3match.compiled_functions(obj):
            if flt and flt not in name:
                continue
            print('%4d %6d  %s' % (sec.index, len(sec.data), name))
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
