"""fconsts.py <image> <va> <size>: the float/double constants a function loads, in order (x87 memory
operands with an absolute address), with the instruction offset.  Compare two copies by eye or diff.

va and size are hexadecimal.  Analysis aid for any PE image."""
import struct
import sys

import capstone
import pefile


def consts(path, va, size):
    """[(offset, mnemonic, operand size, value)] for x87 loads from absolute addresses."""
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(pe.get_data(va - base, size), va):
        if not i.mnemonic.startswith('f'):
            continue
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0 and op.mem.disp > base:
                a = op.mem.disp
                try:
                    if op.size == 8:
                        v = struct.unpack('<d', pe.get_data(a - base, 8))[0]
                    elif op.size == 4:
                        v = struct.unpack('<f', pe.get_data(a - base, 4))[0]
                    else:
                        continue
                except Exception:
                    continue
                out.append((i.address - va, i.mnemonic, op.size, v))
    return out


if __name__ == '__main__':
    for off, mn, sz, v in consts(sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16)):
        print('%5x %-6s %s %r' % (off, mn, 'd' if sz == 8 else 'f', v))
