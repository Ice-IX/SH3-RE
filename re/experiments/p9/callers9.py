"""callers9.py VA...: the direct call sites (E8 rel32) of VA in the original SH3Sim.act (read as data). (P9 aid)"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import dll_recipes  # noqa: E402
import pefile  # noqa: E402


def main(argv):
    path = argv[1] if len(argv) > 1 and argv[0] == '--image' else dll_recipes.RECIPES['sh3sim']['original']
    want = {int(a, 16) for a in argv if not a.startswith('--') and a != path}
    d = open(path, 'rb').read()
    pe = pefile.PE(data=d)
    base = pe.OPTIONAL_HEADER.ImageBase
    for s in pe.sections:
        if not s.Name.startswith(b'.text'):
            continue
        raw = s.get_data()
        va = base + s.VirtualAddress
        for i in range(len(raw) - 5):
            if raw[i] == 0xe8:
                t = va + i + 5 + struct.unpack_from('<i', raw, i + 1)[0]
                if t in want:
                    print('%08x -> %08x' % (va + i, t))


if __name__ == '__main__':
    main(sys.argv[1:])
