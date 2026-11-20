"""Annotated disassembly of an arbitrary address range of an image (imports undecorated, strings
shown), e.g. the .text$yc dynamic initializers that the ss_funcs inventory does not cover.

Usage: cb_raw.py <ss_funcs target | image path> <from> <to>
"""
import os
import re
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
from disasm import iat_names, cstring  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    path = argv[0]
    if not os.path.exists(path):
        import ss_funcs
        path = ss_funcs.TARGETS[path][0]
    lo, hi = int(argv[1], 16), int(argv[2], 16)
    img = Image(path)
    iat = iat_names(path)
    und = ss_dis.undname([n.split('!', 1)[1] for n in iat.values()])
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for ins in md.disasm(img.read(lo, hi - lo), lo):
        if ins.mnemonic == 'int3':
            continue
        note = []
        for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
            v = int(m.group(1), 16)
            if v in iat:
                n = iat[v].split('!', 1)
                note.append(n[0].replace('.dll', '') + '!' + und.get(n[1], n[1]))
            else:
                st = cstring(img, v)
                if st:
                    note.append(repr(st[:70]))
        print('  %08x  %-36s %s' % (ins.address, ins.mnemonic + ' ' + ins.op_str, ('; ' + ', '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
