"""Disassemble the code COMDATs of a compiled object (names + relocations).
(Merged Mission .obj disassembler; replaces mission_mfdis.py / mission_tailobj.py.  For a
side-by-side view against the original use mission_cmp.py.)

Usage: mission_objdis.py <obj> [name-substring ...]
"""
import os
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject, SYM_CLASS_STATIC  # noqa: E402


def main(argv):
    obj = CoffObject.load(argv[0])
    filt = argv[1:]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for sec in obj.sections:
        if not sec.chars & 0x20 or not sec.data:
            continue
        names = [s.name for s in obj.symbols if s.secnum == sec.index and s.value == 0 and
                 not (s.sclass == SYM_CLASS_STATIC and s.name == sec.name)]
        if not names:
            continue
        if filt and not any(f in n for f in filt for n in names):
            continue
        rel = {r.offset: obj.symbol_by_index[r.symidx].name for r in sec.relocs}
        print('== %s (%d)' % (names[0], len(sec.data)))
        if filt:
            for ins in md.disasm(bytes(sec.data), 0):
                note = [rel[o] for o in range(ins.address, ins.address + ins.size) if o in rel]
                print(' %04x %s %s%s' % (ins.address, ins.mnemonic, ins.op_str, ('  ; ' + note[0]) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
