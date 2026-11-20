"""Diff one compiled symbol against an address, marking differing lines.
(Merged Mission compare tool; replaces mission_mfcmp.py / mission_mgcmp.py / mission_diff.py.)
Usage: mission_cmp.py <obj> <symbol-substring> <addr> [-d]
  -d  print only differing lines (relocation fields ignored)
"""
import os
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402
from sh3match import compiled_functions  # noqa: E402

IMG = r'E:\SH3\GWX\SimData.dll'   # SimData.dll variant of mission_cmp.py


def main(argv):
    only_diff = '-d' in argv
    argv = [a for a in argv if a != '-d']
    obj = CoffObject.load(argv[0])
    addr = int(argv[2], 16)
    img = Image(IMG)
    cands = [(n, s) for n, s in compiled_functions(obj) if argv[1] in n]
    if not cands:
        raise SystemExit('no symbol matching %s' % argv[1])
    name, sec = cands[0]
    data = bytes(sec.data)
    covered = set()
    for r in sec.relocs:
        covered.update(range(r.offset, r.offset + 4))
    orig = img.read(addr, len(data) + 32)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    li = list(md.disasm(data, 0))
    ri = list(md.disasm(orig, 0))
    diffs = sum(1 for i in range(len(data)) if i not in covered and data[i] != orig[i])
    print('%s  %d bytes, %d non-reloc byte diffs' % (name, len(data), diffs))
    for k in range(min(max(len(li), len(ri)), len(li) + 4)):
        a = li[k] if k < len(li) else None
        b = ri[k] if k < len(ri) else None
        same = a is not None and b is not None and a.size == b.size and all(
            a.bytes[j] == b.bytes[j] or (a.address + j) in covered for j in range(a.size)) and a.address == b.address
        if only_diff and same:
            continue
        l = '%04x %-18s %s %s' % (a.address, a.bytes.hex(), a.mnemonic, a.op_str) if a else ''
        r = '%04x %-18s %s %s' % (b.address, b.bytes.hex(), b.mnemonic, b.op_str) if b else ''
        print('%-56s %s %s' % (l[:56], '  ' if same else '!=', r[:56]))


if __name__ == '__main__':
    main(sys.argv[1:])
