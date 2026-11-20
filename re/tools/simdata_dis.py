"""SimData.dll helpers (SIMDATA-B fork).

  simdata_dis.py list <lo> <hi>        functions (Ghidra entries) with size, export name, .rdata/.data refs
  simdata_dis.py dis <addr> [...]      annotated disassembly of functions (IAT + export + string names)
"""
import json
import os
import re
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from disasm import iat_names, cstring  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\GWX\SimData.dll'
EXP = r'E:\SH3\re\analysis\SimData'


def load():
    """Load SimData.dll with its IAT names, Ghidra functions and exports."""
    img = Image(IMG)
    iat = iat_names(IMG)
    funcs = {}
    for line in open(os.path.join(EXP, 'functions.jsonl')):
        j = json.loads(line)
        funcs[int(j['entry'], 16)] = j
    exports = {}
    for line in open(os.path.join(EXP, 'exports.tsv')):
        p = line.rstrip('\n').split('\t')
        exports[int(p[1], 16)] = p[2]
    return img, iat, funcs, exports


def body(funcs, e):
    return [(int(a, 16), int(b, 16)) for a, b in funcs[e]['body']]


def main(argv):
    img, iat, funcs, exports = load()
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    if argv[0] == 'list':
        lo, hi = int(argv[1], 16), int(argv[2], 16)
        for e in sorted(a for a in funcs if lo <= a < hi):
            refs = set()
            size = 0
            for a, b in body(funcs, e):
                size += b - a + 1
                for ins in md.disasm(img.read(a, b - a + 1), a):
                    for m in re.finditer(r'0x(1002[0-9a-f]{4}|1001[a-f][0-9a-f]{3})\b', ins.op_str):
                        v = int(m.group(1), 16)
                        if v not in iat:
                            refs.add(v)
            print('%08x %5d %-60s %s' % (e, size, exports.get(e, funcs[e]['name'])[:60],
                                        ' '.join('%x' % r for r in sorted(refs))))
    else:
        for x in argv[1:]:
            e = int(x, 16)
            print('; ==== %08x %s' % (e, exports.get(e, funcs.get(e, {}).get('name', '?'))))
            for a, b in body(funcs, e):
                for ins in md.disasm(img.read(a, b - a + 1), a):
                    note = []
                    for m in re.finditer(r'0x([0-9a-f]{7,8})', ins.op_str):
                        v = int(m.group(1), 16)
                        if v in iat:
                            note.append(iat[v])
                        elif v in exports:
                            note.append(exports[v])
                        else:
                            s = cstring(img, v)
                            if s:
                                note.append(repr(s[:50]))
                    print('  %08x %-20s %-6s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                    ('   ; ' + ', '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
