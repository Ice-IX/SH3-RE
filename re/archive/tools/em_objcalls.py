"""EffectManagers.act helper: list the code COMDATs of a compiled object in emission order, with
size, relocation count and the (undecorated, shortened) symbols each one references.

Usage: python em_objcalls.py <obj> [name-substring] [--dis]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def short(name, n=90):
    return name if len(name) <= n else name[:n] + '...'


def main(argv):
    dis = '--dis' in argv
    argv = [a for a in argv if a != '--dis']
    obj = CoffObject.load(argv[0])
    flt = argv[1] if len(argv) > 1 else None
    for name, sec in sh3match.compiled_functions(obj):
        if flt and flt not in name:
            continue
        targets = []
        for r in sec.relocs:
            s = obj.symbol_by_index.get(r.symidx)
            targets.append(s.name if s is not None else str(r.symidx))
        print('%-6s %4x r%-3d %s' % (sec.name, len(sec.data), len(sec.relocs), short(name, 140)))
        for t in targets:
            print('            -> %s' % short(t, 140))
        if dis:
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            rel = {r.offset: obj.symbol_by_index.get(r.symidx) for r in sec.relocs}
            for ins in md.disasm(bytes(sec.data), 0):
                tag = ''
                for o in range(ins.address, ins.address + ins.size):
                    if o in rel and rel[o] is not None:
                        tag = '   ; ' + short(rel[o].name, 60)
                print('      %04x  %-24s %s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str, tag))


if __name__ == '__main__':
    main(sys.argv[1:])
