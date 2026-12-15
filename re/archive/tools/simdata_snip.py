"""Compile small C++ snippets and compare one function with SimData.dll (codegen experiments).

  simdata_snip.py <snippets.py> [-v]

snippets.py defines PRELUDE (common source text), SYMBOL (substring of the compiled symbol),
ADDR (int) and SNIPS = [(label, source), ...]; each snippet is compiled as PRELUDE + source with
SimData's flags (/O2 /MD /W3, no /GS) and the function whose decorated name contains SYMBOL is
compared with the image at ADDR (non-reloc byte diffs, plus a size check).  -v prints the
side-by-side disassembly of every variant.
"""
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
import capstone  # noqa: E402
import cc  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\GWX\SimData.dll'
FLAGS = '/nologo /c /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL'


def main(argv):
    ns = {}
    exec(open(argv[0]).read(), ns)
    verbose = '-v' in argv
    img = Image(IMG)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    d = tempfile.mkdtemp()
    for label, src in ns['SNIPS']:
        path = os.path.join(d, 'snip.cpp')
        open(path, 'w').write(ns.get('PRELUDE', '') + src)
        try:
            obj = cc.compile_tu(path, os.path.join(d, 'snip.obj'), ns.get('FLAGS', FLAGS))
        except SystemExit:
            print('%-20s COMPILE ERROR' % label)
            continue
        o = CoffObject.load(obj)
        cands = [(n, s) for n, s in sh3match.compiled_functions(o) if ns['SYMBOL'] in n]
        if not cands:
            print('%-20s symbol not found' % label)
            continue
        name, sec = cands[0]
        data = bytes(sec.data)
        cov = set()
        for r in sec.relocs:
            cov.update(range(r.offset, r.offset + 4))
        orig = img.read(ns['ADDR'], len(data) + 1)
        nd = sum(1 for i in range(len(data)) if i not in cov and data[i] != orig[i])
        print('%-20s %3d diffs, %d bytes%s' % (label, nd, len(data), '' if orig[len(data)] == 0xcc else ' (original longer)'))
        if verbose:
            a = list(md.disasm(data, 0))
            b = list(md.disasm(img.read(ns['ADDR'], len(data)), 0))
            for k in range(max(len(a), len(b))):
                x = a[k] if k < len(a) else None
                y = b[k] if k < len(b) else None
                print('   %s %-40s | %s' % (' ' if x and y and x.bytes == y.bytes else '*',
                                           '%s %s' % (x.mnemonic, x.op_str) if x else '',
                                           '%s %s' % (y.mnemonic, y.op_str) if y else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
