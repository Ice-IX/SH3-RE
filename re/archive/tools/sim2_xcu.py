r"""SH3Sim.act: list the .CRT$XCU dynamic initializers with the strings and vftables they
reference (TU-identity evidence for the LTCG image, docs/sh3sim.md "TU map").

Usage: python re/tools/sim2_xcu.py [--asm]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\SH3Sim.act'
XCU = (0x1003c004, 0x1003c0e8)


def cstr(img, va):
    try:
        raw = img.read(va, 80)
    except ValueError:
        return None
    if b'\0' not in raw:
        return None
    s = raw[:raw.index(b'\0')]
    if len(s) < 2 or any(c < 0x20 or c > 0x7e for c in s):
        return None
    return s.decode('latin1')


def initializer(img, va, asm=False):
    """Strings and vftables referenced by the dynamic initializer at va (its listing with asm)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = img.read(va, 0x200)
    out = []
    for ins in md.disasm(code, va):
        if asm:
            print('    %08x %s %s' % (ins.address, ins.mnemonic, ins.op_str))
        for tok in ins.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
            if tok.startswith('0x'):
                v = int(tok, 16)
                if 0x10033000 <= v < 0x10046000:
                    s = cstr(img, v)
                    out.append((ins.mnemonic, v, s))
                elif 0x10001000 <= v < 0x10033000 and ins.mnemonic in ('call', 'jmp', 'push'):
                    out.append((ins.mnemonic, v, None))
        if ins.mnemonic in ('ret', 'jmp'):
            break
    return out


def main(argv):
    img = Image(IMAGE)
    asm = '--asm' in argv
    for k, slot in enumerate(range(XCU[0], XCU[1], 4)):
        fn = img.u32(slot)
        if not fn:
            continue
        refs = initializer(img, fn, asm)
        for m, v, s in list(refs):
            if m == 'call' and v < 0x10031bd0:      # a game ctor: one level deeper
                refs += [('>' + m2, v2, s2) for m2, v2, s2 in initializer(img, v) if s2 or m2 == 'mov']
        txt = ' '.join('%s:%08x%s' % (m, v, '"%s"' % s if s else '') for m, v, s in refs)
        print('%2d %08x %08x %s' % (k, slot, fn, txt))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
