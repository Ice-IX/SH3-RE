"""Import load order (hint/name table order, = order in which link loaded the import members)
of one DLL's imports in the original vs a rebuilt image, side by side.

Usage: cm_loadorder.py <original> <rebuilt> [DLL name, default Kernel.dll]
"""
import sys

import pefile


def load_order(path, dll):
    pe = pefile.PE(path)
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        if d.dll.decode().lower() != dll.lower():
            continue
        for i in d.imports:
            rva = pe.get_dword_at_rva(i.address - pe.OPTIONAL_HEADER.ImageBase) if False else None
            out.append((i.hint_name_table_rva, i.name.decode()))
    return [n for r, n in sorted(out)]


def main(argv):
    dll = argv[2] if len(argv) > 2 else 'Kernel.dll'
    a, b = load_order(argv[0], dll), load_order(argv[1], dll)
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else ''
        y = b[i] if i < len(b) else ''
        print('%2d %s %-55s %s' % (i, '  ' if x == y else '!!', x[:55], y[:55]))


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
