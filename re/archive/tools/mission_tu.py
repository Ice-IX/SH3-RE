"""TU-boundary helper: for each function in a range print the .rdata/.data addresses it
references (non-IAT), so jumps in data ordering reveal object-file boundaries.

Usage: mission_tu.py <lo> <hi>
"""
import os
import re
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from disasm import iat_names, load_funcs, cstring  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
EXP = r'E:\SH3\re\analysis\sh3exe'


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    img = Image(IMG)
    iat = iat_names(IMG)
    funcs = load_funcs(EXP)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for e in sorted(a for a in funcs if lo <= a < hi):
        f = funcs[e]
        rd, dt, strs, calls = set(), set(), [], set()
        for a, b in f['body']:
            a, b = int(a, 16), int(b, 16)
            try:
                code = img.read(a, b - a + 1)
            except ValueError:
                continue
            for ins in md.disasm(code, a):
                if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
                    calls.add(int(ins.op_str, 16))
                for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                    v = int(m.group(1), 16)
                    if v in iat or ins.mnemonic.startswith('j') or ins.mnemonic == 'call':
                        continue
                    if 0x51d000 <= v < 0x53b000:
                        rd.add(v)
                        s = cstring(img, v)
                        if s:
                            strs.append(s[:30])
                    elif 0x53b000 <= v < 0x632000:
                        dt.add(v)
        print('%06x %5d rd[%s] dt[%s] %s' % (
            e, sum(int(y, 16) - int(x, 16) + 1 for x, y in f['body']),
            ' '.join('%x' % x for x in sorted(rd)), ' '.join('%x' % x for x in sorted(dt)),
            ' | '.join(repr(s) for s in strs[:3])))


if __name__ == '__main__':
    main(sys.argv[1:])
