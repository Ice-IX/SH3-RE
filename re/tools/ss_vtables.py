"""vftables and call graph of an .act (SH3Sound.act / LipsSync.act helper).

Usage: ss_vtables.py [sh3sound|lipssync] [--calls]
Lists every run of >= 2 consecutive code pointers in .rdata (a vftable candidate) with the
slot targets (own functions as f_xxxxxxxx, import thunks as the imported name) and, with
--calls, every own function with its direct callers.
"""
import os
import re
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
from disasm import iat_names  # noqa: E402
from image import Image  # noqa: E402
import pefile  # noqa: E402


def thunks(img, lo, hi, iat):
    """jmp [IAT] thunks in .text after the own code."""
    out = {}
    pe = pefile.PE(img)
    d = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
    for o in range(text.VirtualAddress, text.VirtualAddress + text.Misc_VirtualSize - 6):
        if d[o] == 0xFF and d[o + 1] == 0x25:
            t = struct.unpack_from('<I', d, o + 2)[0]
            if t in iat:
                out[base + o] = iat[t]
    return out


def main(argv):
    target = argv[0]
    path, starts, hi = ss_dis.inventory(target)
    iat = iat_names(path)
    und = ss_dis.undname([n.split('!', 1)[1] for n in iat.values()])
    iat = {k: und.get(v.split('!', 1)[1], v) for k, v in iat.items()}
    th = thunks(path, starts[0], hi, iat)
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    sset = set(starts)
    for s in pe.sections:
        if not (s.Name.startswith(b'.rdata') or s.Name.startswith(b'.data')):
            continue
        d = s.get_data()
        run = []
        for o in range(0, len(d) - 3, 4):
            v = struct.unpack_from('<I', d, o)[0]
            if v in sset or v in th:
                run.append((base + s.VirtualAddress + o, v))
            else:
                if len(run) >= 2:
                    print('vftable %08x (%d slots)' % (run[0][0], len(run)))
                    for i, (a, v) in enumerate(run):
                        print('   [%2d] %s' % (i, 'f_%08x' % v if v in sset else th[v]))
                run = []
    if '--calls' in argv:
        img = Image(path)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        callers = {}
        ends = starts + [hi]
        for i, s in enumerate(starts):
            code = img.read(s, ends[i + 1] - s)
            for ins in md.disasm(code, s):
                if ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
                    t = int(ins.op_str, 16)
                    if t in sset and t != s:
                        callers.setdefault(t, set()).add(s)
        for s in starts:
            print('f_%08x <- %s' % (s, ' '.join('%08x' % c for c in sorted(callers.get(s, ())))))


if __name__ == '__main__':
    main(sys.argv[1:])
