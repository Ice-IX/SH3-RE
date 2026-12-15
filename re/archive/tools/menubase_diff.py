r"""Side-by-side diff of one compiled function (by symbol substring) against an
original address, using the object sh3match.py last produced for the TU.

Usage: menubase_diff.py <tu.cpp> <symbol-substring> <addr>
"""
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402
from match import match_object, show_diff  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main(argv):
    cpp, sub, addr = argv[0], argv[1], int(argv[2], 16)
    # compile the TU into a private object (sh3match deletes its per-process object)
    import sh3match
    import tempfile
    proj, cfg = sh3match.find_build_json(cpp)
    obj = os.path.join(tempfile.gettempdir(), 'menubase_diff_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj, cfg, obj)
    o = CoffObject.load(obj)
    names = [s.name for s in o.symbols if s.is_function and s.value == 0 and sub in s.name and s.secnum > 0]
    if not names:
        print('no symbol matching', sub)
        return 1
    name = names[0]
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(IMG))
    db.bind(name, addr)
    img = Image(IMG)
    for r in match_object(obj, img, db, only={name}):
        print(r.summary())
        show_diff(obj, img, r)
        for off, s, e, f in r.reloc_errors:
            print('      reloc @+%#x %s expected %s found %s' % (off, s, e, f))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
