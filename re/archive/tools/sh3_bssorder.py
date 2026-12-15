"""Rank candidate global-variable names by the position cl 13.10 gives them in .bss.

cl lays out a TU's .bss/.data in its symbol-table (hash) order, not in definition
order; the relative order of two names is stable whatever else the TU contains
(and, as far as tested, independent of the variable's type).  To reproduce an
original data layout, pick names whose ranks increase in the original order.

Usage: sh3_bssorder.py name1 name2 ...      (or @file with one name per line)
Prints the names in layout order (first = lowest address).
"""
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from cc import compile_tu  # noqa: E402
from coff import CoffObject  # noqa: E402


def rank(names):
    """Compile `int NAME;` for every name and return the names in .bss offset order."""
    d = tempfile.mkdtemp(prefix='sh3_bss')
    src = os.path.join(d, 'r.cpp')
    with open(src, 'w') as f:
        for n in names:
            f.write('int %s;\n' % n)
    obj = compile_tu(src, os.path.join(d, 'r.obj'), flags='/nologo /c /O2 /MD')
    o = CoffObject.load(obj)
    bss = [s for s in o.sections if s.name == '.bss']
    out = []
    for s in o.symbols:
        if bss and s.secnum == bss[0].index and s.name.startswith('?'):
            out.append((s.value, s.name[1:s.name.index('@@')]))
    out.sort()
    return [n for _, n in out]


def main(argv):
    names = []
    for a in argv:
        if a.startswith('@'):
            names += [l.strip() for l in open(a[1:]) if l.strip()]
        else:
            names.append(a)
    for n in rank(list(dict.fromkeys(names))):
        print(n)


if __name__ == '__main__':
    main(sys.argv[1:])
