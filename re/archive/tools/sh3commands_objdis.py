"""Disassemble functions of a COFF object (sh3commands agent helper).

Usage: sh3commands_objdis.py <obj> [substring ...]
"""
import os
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402


def main(argv):
    obj = CoffObject.load(argv[0])
    subs = argv[1:]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for sec in obj.sections:
        if not sec.chars & 0x20 or not sec.data:
            continue
        names = [s.name for s in obj.symbols if s.secnum == sec.index and s.value == 0 and s.name != sec.name]
        if subs and not any(x in n for n in names for x in subs):
            continue
        relocs = {r.offset: obj.symbol_by_index[r.symidx].name for r in sec.relocs}
        print('==== %s (%d)' % (', '.join(names), len(sec.data)))
        for ins in md.disasm(bytes(sec.data), 0):
            note = ''
            for o in range(ins.address, ins.address + ins.size):
                if o in relocs:
                    note = '   ; ' + relocs[o]
            print('  %04x  %-20s %-6s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str, note))


if __name__ == '__main__':
    main(sys.argv[1:])
