r"""Side-by-side disassembly of one compiled function against an address (FM-B helper).

Usage: fm_cmp.py <TU.cpp | X.obj> <symbol-substring> <addr-hex> [--all]

Compiles the TU with its build.json (as sh3match does), takes the first code symbol whose
name contains <symbol-substring>, and prints our instructions next to the original's
(relocated operands are not masked; '!=' marks differing lines).  Useful when sh3match
binds an annotation to the wrong compiled function.  --all prints equal lines too.
"""
import os
import sys
import tempfile

import capstone

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as sm  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def dis(code, base=0):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [(i.address - base, i.bytes.hex(), '%s %s' % (i.mnemonic, i.op_str)) for i in md.disasm(bytes(code), base)]


def main(argv):
    cpp, sub, addr = argv[0], argv[1], int(argv[2], 16)
    if cpp.lower().endswith('.obj'):        # an already compiled object (experiments)
        cfg = {'image': 'filemanager'}
        obj = CoffObject.load(cpp)
    else:
        proj, cfg = sm.find_build_json(cpp)
        out = os.path.join(tempfile.gettempdir(), 'fm_cmp_%d.obj' % os.getpid())
        sm.compile_tu(cpp, proj, cfg, out)
        obj = CoffObject.load(out)
        os.remove(out)
    funcs = [(n, s) for n, s in sm.compiled_functions(obj) if sub in n]
    if not funcs:
        sys.exit('no compiled function matches %r' % sub)
    name, sec = funcs[0]
    img = Image(sm.IMAGES[cfg.get('image', 'sh3exe')])
    ours = dis(sec.data)
    orig = dis(img.read(addr, len(sec.data) + 32))
    print(name, len(sec.data), 'bytes')
    n = max(len(ours), len(orig))
    for k in range(n):
        a = ours[k] if k < len(ours) else (0, '', '')
        b = orig[k] if k < len(orig) else (0, '', '')
        same = a[1] == b[1]
        if same and '--all' not in argv:
            continue
        print('%04x %-22s %-34s %s %04x %-22s %s' % (a[0], a[1], a[2][:34], '  ' if same else '!=', b[0], b[1], b[2]))


if __name__ == '__main__':
    main(sys.argv[1:])
