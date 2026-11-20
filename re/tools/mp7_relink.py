"""Multiplayer.act relink summary (seventh pass): relink re/layouts/multiplayer.py into a scratch
directory and print the splice count, the byte residue and the .reloc virtual size (the original's
is 21,382; retune cfg['reloc_ballast'] when an EH-framed function is spliced or dropped).

Usage: python re/tools/mp7_relink.py [--keep]
"""
import io
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
ORIGINAL = r'E:\SH3\vanilla\steam\Multiplayer.act'


def main(argv):
    import pefile
    import relink
    out = os.path.join(r'E:\SH3\build', 'mp7_relink')
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    buf, old = io.StringIO(), sys.stdout
    sys.stdout = buf
    try:
        rc = relink.main([os.path.join(RE, 'layouts', 'multiplayer.py'), '--out', out])
    finally:
        sys.stdout = old
    log = buf.getvalue()
    m = re.search(r'es_splice: (\d+) functions spliced[^\n]*', log)
    print('rc', rc, '|', m.group(0) if m else 'no splice line')
    for ln in log.splitlines():
        if 'splice_fresh' in ln or 'error' in ln.lower():
            print(ln[:200])
    p = os.path.join(out, 'Multiplayer.act')
    if os.path.exists(p):
        a, b = open(ORIGINAL, 'rb').read(), open(p, 'rb').read()
        print('residue', sum(1 for x, y in zip(a, b) if x != y) + abs(len(a) - len(b)), 'size', len(b), len(a))
        for s in pefile.PE(p).sections:
            if s.Name.startswith(b'.reloc'):
                print('.reloc virtual size', s.Misc_VirtualSize)
    if '--keep' not in argv:
        shutil.rmtree(out, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
