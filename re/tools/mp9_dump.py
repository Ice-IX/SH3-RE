"""Compile a TU as sh3match does and print the disassembly of its code COMDATs whose name contains FILTER
(ninth pass; mp4_order.py lists the COMDATs, this shows them, e.g. for an unbound ??_G).

Usage: python re/tools/mp9_dump.py TU.cpp FILTER
"""
import os
import shutil
import sys
import tempfile

import capstone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    cpp = os.path.abspath(argv[0])
    flt = argv[1]
    proj, cfg = sh3match.find_build_json(cpp)
    root = r'E:\SH3\build\tmp_mp9'
    os.makedirs(root, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='mp9d.', dir=root)
    try:
        out = os.path.join(tmp, 'o.obj')
        sh3match.compile_tu(cpp, proj, cfg, out)
        obj = CoffObject.load(out)
        names = {}
        for s in obj.symbols:
            if s.secnum > 0 and s.value == 0 and s.sclass == 2 and s.secnum not in names:
                names[s.secnum] = s.name
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for sec in obj.sections:
            if sec.name.startswith('.text') and sec.index in names and flt in names[sec.index]:
                print(names[sec.index])
                for ins in md.disasm(bytes(sec.data), 0):
                    print('  %04x  %-22s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
