"""List the vftables of an .act's own .rdata: runs of pointers into .text, each slot named
(own function address, or the import a `jmp [IAT]` thunk forwards to), with the code that
references the table (vptr stores).

Usage: cb_vt.py <ss_funcs target> [<from> <to>]   (hex .rdata range filter)
"""
import os
import re
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
from disasm import iat_names  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    target = argv[0]
    path, starts, hi = ss_dis.inventory(target)
    img = Image(path)
    iat = iat_names(path)
    und = ss_dis.undname([n.split('!', 1)[1] for n in iat.values()])
    text = img.section('.text')
    tlo, thi = text[1], text[1] + text[2]
    rd = img.section('.rdata')
    lo, hi2 = rd[1], rd[1] + rd[2]
    if len(argv) > 2:
        lo, hi2 = int(argv[1], 16), int(argv[2], 16)

    def name(v):
        if v in starts:
            return 'f_%08x' % v
        b = img.read(v, 6)
        if b[0] == 0xFF and b[1] == 0x25:
            slot = struct.unpack_from('<I', b, 2)[0]
            n = iat.get(slot)
            if n:
                return und.get(n.split('!', 1)[1], n)
        return 'code_%08x' % v
    # code references to .rdata addresses (vptr stores)
    refs = {}
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    ends = starts + [hi]
    for i, s in enumerate(starts):
        for ins in md.disasm(img.read(s, ends[i + 1] - s), s):
            for m in re.finditer(r'0x([0-9a-f]{7,8})', ins.op_str):
                refs.setdefault(int(m.group(1), 16), set()).add(s)
    a = lo & ~3
    while a < hi2:
        v = img.u32(a)
        if tlo <= v < thi and (a in refs or a - 4 not in refs or True):
            run = []
            b = a
            while b < hi2 and tlo <= img.u32(b) < thi:
                run.append(img.u32(b))
                b += 4
            if len(run) >= 2 or a in refs:
                users = ' '.join('%x' % u for u in sorted(refs.get(a, ())))
                print('vtbl %08x (%d)  used by %s' % (a, len(run), users))
                for k, f in enumerate(run):
                    print('   [%2d] %s' % (k, name(f)))
            a = b
        else:
            a += 4


if __name__ == '__main__':
    main(sys.argv[1:])
