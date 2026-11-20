"""Dump sections, relocation counts and symbols of a COFF object (debug aid).

Usage: python re/tools/objdump.py OBJ [OBJ ...]

Per section: index, name, size, relocation count, characteristics, alignment and the
COMDAT selection/associated section; then every symbol (index, section, value, storage
class, type, name).  Uses coff.py; no toolchain needed.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject, flag_align  # noqa: E402


def main(argv):
    for path in argv:
        obj = CoffObject.load(path)
        print('==', path)
        for sec in obj.sections:
            print('  [%2d] %-14s size=%-6d relocs=%-3d chars=%08x align=%-3d %s' % (
                sec.index, sec.name, sec.size, len(sec.relocs), sec.chars, flag_align(sec.chars),
                ('comdat sel=%d assoc=%d' % (sec.comdat_sel, sec.comdat_assoc)) if sec.is_comdat else ''))
        for s in obj.symbols:
            print('  sym %-4d sec=%-3d val=%-6x cls=%-3d type=%-3x %s' % (s.index, s.secnum, s.value & 0xFFFFFFFF,
                                                                     s.sclass, s.type, s.name))


if __name__ == '__main__':
    main(sys.argv[1:])
