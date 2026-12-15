"""Annotated disassembly of a range of an .act's own functions, using the ss_funcs.py inventory
(also covers the vtable-only functions Ghidra did not find).  Imported names are undecorated,
strings shown, vftables (pointer tables into .text) labelled, int3 padding skipped.

Usage: ss_dis.py [sh3sound|lipssync] <from> [<to>]     (hex addresses; one function if <to> omitted)
"""
import os
import re
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_funcs  # noqa: E402
import pt_funcs  # noqa: E402
from disasm import iat_names, cstring  # noqa: E402
from image import Image  # noqa: E402

def undname(names):
    """Undecorate with dbghelp (act_survey.undname), flags 0x1000|0x800|... kept simple."""
    import act_survey
    return {n: (act_survey.undname(n) if n.startswith('?') else n) for n in names}


def inventory(target):
    """{function start: evidence tags} of a plugin's own code (pt_funcs, padding, Ghidra)."""
    img, lo, hi, gh = ss_funcs.TARGETS[target]
    pt_funcs.LO, pt_funcs.HI = lo, hi
    f = pt_funcs.starts(img)
    for k in ss_funcs.pad_starts(img, lo, hi):
        f.setdefault(k, set()).add('pad')
    import json
    fj = os.path.join(r'E:\SH3\re\analysis', gh, 'functions.jsonl')
    if os.path.exists(fj):
        for line in open(fj):
            e = json.loads(line)
            v = int(e['entry'], 16)
            if lo <= v < hi and not e['thunk']:
                f.setdefault(v, set()).add('gh')
    return img, sorted(f), hi


def main(argv):
    target = argv[0]
    path, starts, hi = inventory(target)
    a = int(argv[1], 16)
    b = int(argv[2], 16) if len(argv) > 2 else None
    img = Image(path)
    iat = iat_names(path)
    und = undname([n.split('!', 1)[1] for n in iat.values()])
    iat = {k: v.split('!', 1)[0].replace('.dll', '') + '!' + und.get(v.split('!', 1)[1], v.split('!', 1)[1])
           for k, v in iat.items()}
    ends = starts + [hi]
    sel = [s for s in starts if (s == a if b is None else a <= s < b)]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for s in sel:
        e = ends[ends.index(s) + 1]
        code = img.read(s, e - s)
        n = len(code)
        while n and code[n - 1] == 0xCC:
            n -= 1
        print('; ---- %08x (%d bytes)' % (s, n))
        for ins in md.disasm(code[:n], s):
            note = []
            for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in iat:
                    note.append(iat[v])
                elif v in starts and v != s:
                    note.append('f_%08x' % v)
                else:
                    st = cstring(img, v)
                    if st:
                        note.append(repr(st[:70]))
                    else:
                        try:
                            dv = int.from_bytes(img.read(v, 4), 'little')
                            if dv in starts or dv in iat:
                                note.append('vtbl?')
                            elif 0x3a000000 < dv < 0x4a000000 or 0xba000000 < dv < 0xca000000:
                                import struct
                                note.append('%gf' % struct.unpack('<f', img.read(v, 4))[0])
                        except Exception:
                            pass
            print('  %08x  %-20s %-6s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                ('   ; ' + ', '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
