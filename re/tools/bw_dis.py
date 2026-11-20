"""BezierWaypoint.act helper: annotated linear disassembly.

Usage:
  python bw_dis.py [lo [hi]]       linear disassembly of [lo, hi) (default: the DLL's own code)

Image: E:\\SH3\\vanilla\\steam\\BezierWaypoint.act (== the GWX copy).  Function starts come
from re/analysis/BezierWaypoint/functions.jsonl plus int3-padded starts; operands are annotated
with import/export/function names, C strings and float/double constants.
"""
import json
import os
import re
import struct
import sys

import capstone
import pefile

IMG = r'E:\SH3\vanilla\steam\BezierWaypoint.act'
EXPORT = r'E:\SH3\re\analysis\BezierWaypoint'
BASE = 0x10000000


def main(argv):
    pe = pefile.PE(IMG)
    mm = pe.get_memory_mapped_image()
    names = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            names[i.address] = '%s!%s' % (d.dll.decode(), i.name.decode())
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        names[BASE + e.address] = e.name.decode()
    for line in open(os.path.join(EXPORT, 'functions.jsonl')):
        f = json.loads(line)
        names.setdefault(int(f['entry'], 16), f['name'])
    lo = int(argv[0], 16) if argv else 0x10001000
    hi = int(argv[1], 16) if len(argv) > 1 else 0x100021c6
    code = mm[lo - BASE:hi - BASE]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    rd = pe.sections[1]
    rlo, rhi = BASE + rd.VirtualAddress, BASE + rd.VirtualAddress + rd.Misc_VirtualSize
    off = 0
    while off < len(code):
        got = False
        for ins in md.disasm(code[off:], lo + off):
            got = True
            if ins.address in names:
                print('\n%08x <%s>:' % (ins.address, names[ins.address]))
            note = []
            for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in names:
                    note.append(names[v])
                elif rlo <= v < rhi or BASE + 0x5000 <= v < BASE + 0x6000:
                    b = mm[v - BASE:v - BASE + 64]
                    end = b.find(b'\0')
                    if end >= 2 and all(32 <= c < 127 or c in (9, 10, 13) for c in b[:end]):
                        note.append(repr(b[:end].decode('latin1')))
                    else:
                        fl = struct.unpack_from('<f', b)[0]
                        db = struct.unpack_from('<d', b)[0]
                        note.append('f=%g d=%g' % (fl, db))
            print('  %08x  %-22s %-7s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                               ('   ; ' + ', '.join(note)) if note else ''))
            off = ins.address + ins.size - lo
            if off >= len(code):
                break
        if not got or off < len(code) and not got:
            print('  %08x  db %02x' % (lo + off, code[off]))
            off += 1
        elif off < len(code):
            # disasm stopped on an undecodable byte
            try:
                next(md.disasm(code[off:], lo + off))
            except StopIteration:
                print('  %08x  db %02x' % (lo + off, code[off]))
                off += 1


if __name__ == '__main__':
    main(sys.argv[1:])
