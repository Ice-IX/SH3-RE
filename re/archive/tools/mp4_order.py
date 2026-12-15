"""Multiplayer.act helper (fourth pass): compile a TU as sh3match does and list its code COMDATs in
emission order (section index), with sizes, so that the order can be compared with the original's
addresses.

Usage: python re/tools/mp4_order.py TU.cpp [FILTER]
"""
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    cpp = os.path.abspath(argv[0])
    flt = argv[1] if len(argv) > 1 else ''
    proj, cfg = sh3match.find_build_json(cpp)
    tmp = tempfile.mkdtemp(prefix='mp4o.', dir=r'E:\SH3\build\tmp_mp4')
    try:
        out = os.path.join(tmp, 'o.obj')
        sh3match.compile_tu(cpp, proj, cfg, out)
        obj = CoffObject.load(out)
        names = {}
        for s in obj.symbols:
            if s.secnum > 0 and s.value == 0 and s.sclass == 2 and s.secnum not in names:
                names[s.secnum] = s.name
        for sec in obj.sections:
            if sec.name.startswith('.text') and sec.index in names and flt in names[sec.index]:
                print('%4d %5d %s' % (sec.index, sec.size, names[sec.index]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
