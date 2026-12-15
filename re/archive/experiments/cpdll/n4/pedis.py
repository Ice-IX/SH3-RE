r"""dis.py FILE VA [N]: disassemble N instructions (default 40) of a mapped PE image at VA (analysis aid, N4).
FILE is read as data (pefile mapping); nothing is executed."""
import sys

import capstone
import pefile


def main():
    path, va = sys.argv[1], int(sys.argv[2], 16)
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    pe = pefile.PE(path)
    img = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    off = va - base
    for i, ins in enumerate(md.disasm(bytes(img[off:off + 16 * n]), va)):
        if i >= n:
            break
        print('%08x  %-24s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))


if __name__ == '__main__':
    main()
