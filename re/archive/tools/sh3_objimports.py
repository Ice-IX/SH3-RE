"""sh3_objimports.py <obj> [substr]
List the undefined __imp_ symbols of a COFF object in symbol-table order (the order cl
emitted them, i.e. link's insertion order).  Optional filter substring.  (worker AH)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from coff import CoffObject  # noqa: E402

o = CoffObject.load(sys.argv[1])
flt = sys.argv[2] if len(sys.argv) > 2 else ''
for s in o.symbols:
    if s.name.startswith('__imp_') and s.secnum == 0 and flt in s.name:
        print(s.index, s.name)
