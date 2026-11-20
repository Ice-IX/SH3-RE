"""StateMachineCtl.act / EffectManagers.act helper: print the C strings (as C literals) and
float/dword values at the given virtual addresses.

Usage: python sm_str.py [--image NAME] addr [addr ...]
"""
import struct
import sys

import pefile


def main(argv):
    name = 'StateMachineCtl'
    if argv[:1] == ['--image']:
        name, argv = argv[1], argv[2:]
    pe = pefile.PE(r'E:\SH3\vanilla\steam\%s.act' % name)
    mm = pe.get_memory_mapped_image()
    for a in argv:
        v = int(a, 16)
        b = mm[v - 0x10000000:v - 0x10000000 + 512]
        s = b[:b.find(b'\0')]
        lit = '"' + ''.join(c if 32 <= ord(c) < 127 and c not in '"\\' else ('\\' + c if c in '"\\' else '\\x%02x' % ord(c))
                             for c in s.decode('latin1')) + '"'
        print('%08x %s   f=%g d=%g dw=%08x' % (v, lit, struct.unpack_from('<f', b)[0], struct.unpack_from('<d', b)[0],
                                              struct.unpack_from('<I', b)[0]))


if __name__ == '__main__':
    main(sys.argv[1:])
