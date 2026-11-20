r"""Side-by-side diff of one compiled symbol against an original address
(uses the .obj left by the last sh3match.py run; no binding heuristics).

Usage: menubase_ctl_diff.py <obj> <addr> <symbol-substring> [--all]
"""
import os
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main(argv):
    obj = CoffObject.load(argv[0])
    addr = int(argv[1], 16)
    sub = argv[2]
    showall = '--all' in argv
    data = name = None
    relocs = set()
    for sec in obj.sections:
        for s in obj.symbols:
            if s.secnum == sec.index and s.value == 0 and s.is_function and sub in s.name and sec.chars & 0x20:
                data, name = bytes(sec.data), s.name
                for r in sec.relocs:
                    relocs.update(range(r.offset, r.offset + 4))
                break
        if data:
            break
    if not data:
        print('symbol not found')
        return 1
    img = Image(IMG)
    orig = img.read(addr, len(data))
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    left = list(md.disasm(data, 0))
    right = list(md.disasm(orig, 0))
    diffs = sum(1 for i in range(len(data)) if i not in relocs and data[i] != orig[i])
    print('%s  %d bytes, %d non-reloc byte diffs' % (name, len(data), diffs))
    for k in range(max(len(left), len(right))):
        l = left[k] if k < len(left) else None
        r = right[k] if k < len(right) else None
        ls = '%04x %-20s %s %s' % (l.address, l.bytes.hex(), l.mnemonic, l.op_str) if l else ''
        rs = '%04x %-20s %s %s' % (r.address, r.bytes.hex(), r.mnemonic, r.op_str) if r else ''
        same = l and r and l.mnemonic == r.mnemonic and l.op_str.split('0x')[0] == r.op_str.split('0x')[0]
        if showall or not same:
            print('%-62s %s %s' % (ls[:62], '  ' if same else '!=', rs[:62]))
        if l is None and r is not None and r.address >= len(data) + 16:
            break
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
