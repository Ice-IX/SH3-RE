"""List the undefined external symbols of a COFF object in symbol-table order (worker AV).

Usage: sh3_objundef.py <obj> [substring]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402


def main(argv):
    obj = CoffObject.load(argv[0])
    sub = argv[1] if len(argv) > 1 else ''
    for s in obj.symbols:
        if s.secnum == 0 and s.sclass == 2 and sub in s.name:
            print(s.index, s.name)


if __name__ == '__main__':
    main(sys.argv[1:])
