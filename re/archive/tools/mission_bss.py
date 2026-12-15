"""SUPERSEDED by re/tools/clorder.py (predict/solve/obj; see re/docs/cl-data-order.md), which also
models dynamic-init objects ($S numbering).  Kept for reference.

Print the .bss/.data layout (symbol offsets) that cl 13.10 gives the globals of a
source file or object.  MSVC does not lay globals out in declaration order, so this is
used to pick declarations that reproduce the original addresses.

Usage: mission_bss.py <file.cpp|file.obj> [cl flags...]
"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    src = argv[0]
    if src.lower().endswith('.cpp'):
        out = os.path.join(tempfile.gettempdir(), 'mission_bss.obj')
        env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
                   PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe'), '/nologo', '/c', '/O2'] + argv[1:] +
                      ['/Fo' + out, os.path.abspath(src)], env=env, capture_output=True, text=True,
                      cwd=os.path.dirname(os.path.abspath(src)))
        if r.returncode:
            print(r.stdout + r.stderr)
            return 1
        src = out
    o = CoffObject.load(src)
    rows = []
    for s in o.symbols:
        if s.secnum > 0:
            sec = o.section(s.secnum)
            if sec.name in ('.bss', '.data') and s.name != sec.name:
                rows.append((sec.name, s.secnum, s.value, s.name))
    for r in sorted(rows):
        print('%-6s #%-3d +%04x %s' % r)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
