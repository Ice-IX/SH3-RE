r"""BezierWaypoint.act helper: compile a (scratch) TU with BezierWaypoint's build.json flags and
compare one function with the original, or list all functions with their match status.

Usage:
  bw_cmp.py <TU.cpp | X.obj> <symbol-substring> <addr-hex> [--all]   side-by-side disassembly
  bw_cmp.py <TU.cpp> --order                                         emission order of code COMDATs

The TU may live anywhere (e.g. a scratch copy of BezierWaypoint.cpp next to a scratch copy
of BezierWaypoint.h); it is compiled in its own directory with the flags/defines of
src/.../BezierWaypoint/build.json plus include paths to the original project, so header
includes such as "../Kernel/Kernel.h" must be adjusted (use -I via BW_EXTRA_FLAGS).
"""
import json
import os
import subprocess
import sys
import tempfile

import capstone

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as sm  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\BezierWaypoint'


def dis(code, base=0):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [(i.address - base, i.bytes.hex(), '%s %s' % (i.mnemonic, i.op_str)) for i in md.disasm(bytes(code), base)]


def compile_any(cpp):
    """Load an .obj as is, or compile a .cpp with BezierWaypoint's build.json (plus
    $BW_EXTRA_FLAGS when the TU lives outside the project) into a temporary object."""
    if cpp.lower().endswith('.obj'):
        return CoffObject.load(cpp)
    cfg = json.load(open(os.path.join(PROJECT, 'build.json')))
    proj = os.path.dirname(os.path.abspath(cpp))
    if os.path.normcase(proj) != os.path.normcase(PROJECT):
        cfg = dict(cfg)
        cfg['flags'] = cfg['flags'] + ' ' + os.environ.get('BW_EXTRA_FLAGS', '')
    out = os.path.join(tempfile.gettempdir(), 'bw_cmp_%d.obj' % os.getpid())
    sm.compile_tu(cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    return obj


def main(argv):
    obj = compile_any(argv[0])
    if argv[1] == '--order':
        for n, s in sm.compiled_functions(obj):
            print('%5d  %s' % (len(s.data), n))
        return
    sub, addr = argv[1], int(argv[2], 16)
    funcs = [(n, s) for n, s in sm.compiled_functions(obj) if sub in n]
    if not funcs:
        sys.exit('no compiled function matches %r' % sub)
    name, sec = funcs[0]
    img = Image(sm.IMAGES['bezierwaypoint'])
    ours = dis(sec.data)
    orig = dis(img.read(addr, len(sec.data)))
    print(name, len(sec.data), 'bytes')
    n = max(len(ours), len(orig))
    bad = 0
    for i in range(n):
        a = ours[i] if i < len(ours) else (0, '', '')
        b = orig[i] if i < len(orig) else (0, '', '')
        same = a[1] == b[1] or (a[2].split(' ')[0] == b[2].split(' ')[0] and ('0x1000' in b[2] or '[0]' in a[2] or ', 0' in a[2]))
        bad += not same
        if '--all' in argv or not same:
            print('%04x %-24s %-34s %s %04x %-24s %s' % (a[0], a[1], a[2][:34], '  ' if same else '!=', b[0], b[1], b[2]))
    print('differing lines:', bad)


if __name__ == '__main__':
    main(sys.argv[1:])
