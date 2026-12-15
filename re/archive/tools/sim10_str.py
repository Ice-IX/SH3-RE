r"""SH3Sim.act: print the full C strings at the given addresses, or (--fn ADDR) every string
pushed by the function at ADDR (sim2_dis.py truncates them), and floats with --f.

Usage: python re/tools/sim10_str.py <addr> [...] | --fn <addr> | --f <addr> [...]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
import sim2_funcs  # noqa: E402


def cstr(img, a):
    try:
        b = img.read(a, 256)
    except ValueError:
        return None
    return b.split(b'\0')[0]


def main(argv):
    img = Image(sim2_funcs.IMAGE)
    if argv and argv[0] == '--f':
        for x in argv[1:]:
            a = int(x, 16)
            print('%08x %r' % (a, struct.unpack('<f', img.read(a, 4))[0]))
        return
    if argv and argv[0] == '--fn':
        import capstone
        a = int(argv[1], 16)
        code = img.read(a, 0x2000)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for i in md.disasm(code, a):
            if i.bytes[0] == 0xcc:
                break
            for op in i.op_str.replace(',', ' ').split():
                if op.startswith('0x1003') and len(op) == 10:
                    s = cstr(img, int(op, 16))
                    if s and all(32 <= c < 127 for c in s) and len(s) > 1:
                        print('%08x %s %r' % (i.address, op, s.decode()))
        return
    for x in argv:
        print('%s %r' % (x, cstr(img, int(x, 16))))


if __name__ == '__main__':
    main(sys.argv[1:])
