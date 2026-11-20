"""CameraBehavior.act (and other .act) TU partition helper: for every function of the ss_funcs
inventory, list the .rdata/.data addresses it references (absolute operands) and the __FILE__
string it uses, so that object boundaries show up as monotonic runs of data addresses (each
object's .rdata/.data contributions are contiguous in link order).

Usage: cb_tus.py <ss_funcs target> [--strings]
"""
import os
import re
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
from disasm import cstring  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    target = argv[0]
    path, starts, hi = ss_dis.inventory(target)
    img = Image(path)
    ends = starts + [hi]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    rlo = img.base + 0x1000 + ((hi - img.base - 0x1000) // 0x1000 + 1) * 0x1000
    for i, s in enumerate(starts):
        code = img.read(s, ends[i + 1] - s)
        refs = []
        for ins in md.disasm(code, s):
            for m in re.finditer(r'0x([0-9a-f]{7,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v >= rlo and v < img.base + 0x100000:
                    refs.append(v)
        notes = []
        for v in sorted(set(refs)):
            st = cstring(img, v)
            if st and ('.cpp' in st or '.h' in st or '.H' in st):
                notes.append('FILE ' + st.split('\\')[-1])
        data = sorted(set(r for r in refs if not (img.base + 0xc000 <= r < img.base + 0xc300)))
        print('%08x %5d  %s  %s' % (s, ends[i + 1] - s, ' '.join('%x' % d for d in data[:8]), ' '.join(notes)))


if __name__ == '__main__':
    main(sys.argv[1:])
