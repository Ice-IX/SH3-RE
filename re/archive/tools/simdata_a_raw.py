"""SimData.dll variants of the Mission range tools (SIMDATA-A fork).

Usage:
  simdata_a_raw.py funcs <lo> <hi>      function starts (Ghidra + aligned starts after int3 padding)
  simdata_a_raw.py raw <lo> <hi>        annotated disassembly of every function in the range
  simdata_a_raw.py tu <lo> <hi>         per-function .rdata/.data references (TU boundaries)
  simdata_a_raw.py vtbl <addr> [n]      vtable dump with import thunks resolved
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import mission_funcs  # noqa: E402

IMG = r'E:\SH3\GWX\SimData.dll'
EXP = r'E:\SH3\re\analysis\SimData'
mission_funcs.IMG = IMG
mission_funcs.EXP = EXP

# The first function sits at the very start of .text: pad reads before it with int3.
from image import Image  # noqa: E402
_read = Image.read


def _padded_read(self, va, n):
    if va < 0x10001000 <= va + n:
        return b'\xcc' * (0x10001000 - va) + _read(self, 0x10001000, n - (0x10001000 - va))
    return _read(self, va, n)


Image.read = _padded_read


def main(argv):
    cmd = argv[0]
    if cmd == 'funcs':
        mission_funcs.main(argv[1:])
    elif cmd == 'raw':
        import mission_raw
        mission_raw.IMG = IMG
        mission_raw.main(argv[1:])
    elif cmd == 'tu':
        import mission_tu
        mission_tu.IMG = IMG
        mission_tu.EXP = EXP
        mission_tu.main(argv[1:])
    elif cmd == 'cmp':       # cmp <obj> <symbol-substring> <addr> [-d]
        import mission_cmp
        mission_cmp.IMG = IMG
        mission_cmp.main(argv[1:])
    elif cmd == 'build':     # build <tu.cpp> <out.obj>  (keeps the .obj, unlike sh3match)
        import mission_rad_build
        mission_rad_build.main(argv[1:])
    elif cmd == 'vtbl':
        import mission_vtbl
        mission_vtbl.IMG = IMG
        mission_vtbl.main(argv[1:])


if __name__ == '__main__':
    main(sys.argv[1:])
