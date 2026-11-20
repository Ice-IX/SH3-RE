"""Annotated linear disassembly of the functions starting in [lo, hi) using mission_funcs
starts (covers functions Ghidra missed).  Usage: mission_raw.py <lo> <hi>
"""
import os
import re
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from disasm import iat_names, cstring  # noqa: E402
from image import Image  # noqa: E402
from mission_funcs import starts  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    img = Image(IMG)
    iat = iat_names(IMG)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for a, n, g in starts(lo, hi):
        print('\n; ===== %08x size %d %s' % (a, n, '' if g else '(not in ghidra)'))
        for ins in md.disasm(img.read(a, n), a):
            note = []
            for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in iat:
                    note.append(iat[v])
                else:
                    s = cstring(img, v)
                    if s:
                        note.append(repr(s[:60]))
            print('  %08x  %-24s %-8s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                               ('    ; ' + ', '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
