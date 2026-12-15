r"""SH3Sim.act: disassemble from an address until int3 padding (or a byte count), naming IAT
slots and strings.  Usage: python re/tools/sim2_dis.py <addr> [<addr2> ...] [--n BYTES]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
from symbols import imports_of  # noqa: E402
import sim2_funcs  # noqa: E402

IMAGE = sim2_funcs.IMAGE


def main(argv):
    n = None
    if '--n' in argv:
        i = argv.index('--n')
        n = int(argv[i + 1], 0)
        argv = argv[:i] + argv[i + 2:]
    img = Image(IMAGE)
    iat = {v: k for k, v in imports_of(IMAGE).items()}
    strs = sim2_funcs.load_strings()
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for a in argv:
        va = int(a, 16)
        code = img.read(va, n or 0x1000)
        print('== %08x' % va)
        for ins in md.disasm(code, va):
            if n is None and ins.bytes[0] == 0xCC:
                break
            note = []
            for tok in ins.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
                if tok.startswith('0x'):
                    v = int(tok, 16)
                    if v in iat:
                        note.append(iat[v])
                    elif v in strs:
                        note.append(strs[v][2:-9])
            print('  %08x %-22s %s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                            ('   ; ' + ' '.join(note)) if note else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
