"""(MisNet fork) Compact disassembly of original functions.  Usage: mission_tailasm.py <addr|lo-hi> ...
Function starts come from mission_funcs.starts().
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
    img = Image(IMG)
    iat = iat_names(IMG)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for arg in argv:
        if '-' in arg:
            lo, hi = (int(x, 16) for x in arg.split('-'))
        else:
            lo = int(arg, 16)
            hi = lo + 1
        for a, n, g in starts(lo - 0x200, hi + 0x2000):
            if not (lo <= a < hi):
                continue
            print('== %06x (%d)' % (a, n))
            for ins in md.disasm(img.read(a, n), a):
                note = []
                for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                    v = int(m.group(1), 16)
                    if v in iat:
                        note.append(iat[v].split('!')[1])
                    else:
                        s = cstring(img, v)
                        if s and len(s) > 3:
                            note.append(repr(s[:40]))
                print(' %04x %s %s%s' % (ins.address & 0xffff, ins.mnemonic, ins.op_str,
                                         ('  ; ' + ', '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
