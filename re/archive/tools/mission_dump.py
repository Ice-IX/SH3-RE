"""Dump annotated disassembly of every function in an address range.

Usage: mission_dump.py <lo> <hi> [out.txt]
Adds xref callers for each function (from refs.tsv) so TU boundaries are easier to see.
"""
import io
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from disasm import disasm, iat_names, load_funcs  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
EXP = r'E:\SH3\re\analysis\sh3exe'


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    out = open(argv[2], 'w') if len(argv) > 2 else sys.stdout
    img = Image(IMG)
    iat = iat_names(IMG)
    funcs = load_funcs(EXP)
    callers = {}
    with open(os.path.join(EXP, 'refs.tsv')) as f:
        for line in f:
            p = line.split('\t')
            try:
                frm, to = int(p[0], 16), int(p[1], 16)
            except ValueError:
                continue
            if lo <= to < hi:
                callers.setdefault(to, []).append((frm, p[2]))
    for e in sorted(a for a in funcs if lo <= a < hi):
        cs = callers.get(e, [])
        out.write('\n; ===== %08x  xrefs: %s\n' % (e, ' '.join('%x/%s' % c for c in cs[:12])))
        try:
            disasm(img, iat, funcs, e, out)
        except ValueError as ex:
            out.write('; <%s>\n' % ex)


if __name__ == '__main__':
    main(sys.argv[1:])
