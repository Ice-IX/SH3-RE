"""List rel32 call/jmp sites (E8/E9) in sh3.exe.vanilla's .text that target given addresses
(worker AA).  A raw byte scan: some hits may be inside other instructions.

Usage: sh3_callers.py ADDR [ADDR...]   (hex)
"""
import struct
import sys

import pefile

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main(argv):
    targets = {int(a, 16) for a in argv}
    pe = pefile.PE(IMAGE, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    for s in pe.sections:
        if not s.Name.startswith(b'.text'):
            continue
        data = s.get_data()
        va = base + s.VirtualAddress
        for i in range(len(data) - 5):
            op = data[i]
            if op not in (0xE8, 0xE9):
                continue
            rel = struct.unpack_from('<i', data, i + 1)[0]
            tgt = (va + i + 5 + rel) & 0xFFFFFFFF
            if tgt in targets:
                print('%08x %s -> %08x' % (va + i, 'call' if op == 0xE8 else 'jmp ', tgt))


if __name__ == '__main__':
    main(sys.argv[1:])
