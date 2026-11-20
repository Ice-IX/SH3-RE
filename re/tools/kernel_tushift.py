"""Where each TU of a Kernel.dll relink starts compared with the original, from the map:
the first ordered unit of every TU (blob TU COMDAT, or the first function of a compiled object
in the map), the d3d9 thunk, and the data group sizes.

Usage: kernel_tushift.py <relink dir> [<relink dir> ...]
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from kernel_mapcheck import MAPLINE  # noqa: E402

TUS = [('Kernel', 0x10001000), ('UserInput', 0x10005cd0), ('Lights', 0x10005e40), ('Load', 0x10007060),
       ('Math', 0x1000a250), ('Object', 0x1000c5b0), ('OTLENG_dx', 0x10010a70), ('Runtime', 0x10018110),
       ('TEXMGR_dx', 0x100194f0), ('tga', 0x1001b6f0), ('<d3d9 thunk>', 0x1001c3b4)]
GROUP = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+([0-9a-f]{8})H\s+(\S+)\s+(?:CODE|DATA)', re.I)
WANT = {'.rdata': 0xe8e4, '.data': 0xa604, '.bss': 0xe66c}


def main(argv):
    for d in argv:
        first, groups = {}, {}
        for line in open(os.path.join(d, 'Kernel.map')):
            g = GROUP.match(line)
            if g and g.group(4) not in groups:
                groups[g.group(4)] = int(g.group(3), 16)
            m = MAPLINE.match(line)
            if not m or m.group(1) != '0001':
                continue
            va, name, obj = int(m.group(4), 16), m.group(3), os.path.splitext(m.group(7))[0]
            tu = None
            if name == '_Direct3DCreate9@4':
                tu = '<d3d9 thunk>'
            elif name.startswith('__kmark_'):
                tu, va = name[8:], (va + 1 + 15) & ~15
                first[tu] = va
                continue
            elif name.startswith('__ktu_'):
                tu = name[6:].split('_1')[0]
            elif obj in dict(TUS):
                tu = obj
            if tu and tu not in first:
                first[tu] = va
        print(os.path.basename(d.rstrip('/\\')))
        print('  ' + '  '.join('%s %+#x' % (t, first[t] - lo) for t, lo in TUS if t in first))
        print('  data groups: ' + '  '.join('%s %+#x' % (s, groups.get(s, 0) - w) for s, w in WANT.items()))


if __name__ == '__main__':
    main(sys.argv[1:])
