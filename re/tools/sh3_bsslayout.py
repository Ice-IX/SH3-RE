"""Compile a TU like sh3match.py and print the layout of its .bss/.data variables.

Usage: sh3_bsslayout.py <TU.cpp> [section ...]      (default sections: .bss .data)
Prints `section offset name` sorted by offset (non-COMDAT sections only).  The object is
compiled to %TEMP%\\sh3_bsslayout_<pid>.obj and deleted.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def layout(cpp, sections=('.bss', '.data')):
    """{section: sorted [(offset, symbol)]} of the TU's non-COMDAT data sections."""
    proj_dir, cfg = sh3match.find_build_json(cpp)
    out = os.path.join(os.environ.get('TEMP', '.'), 'sh3_bsslayout_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out)
    o = CoffObject.load(out)
    os.remove(out)
    res = {}
    for sec in o.sections:
        if sec.name in sections and not sec.is_comdat:
            syms = sorted((s.value, s.name) for s in o.symbols
                          if s.secnum == sec.index and s.name != sec.name)
            res.setdefault(sec.name, []).extend(syms)
    return res


def main(argv):
    secs = tuple(argv[1:]) or ('.bss', '.data')
    for name, syms in layout(argv[0], secs).items():
        for v, n in syms:
            print('%-6s %6x %s' % (name, v, n))


if __name__ == '__main__':
    main(sys.argv[1:])
