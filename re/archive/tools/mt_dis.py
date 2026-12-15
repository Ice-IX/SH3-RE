"""Linear disassembly of a VA range of movietex.act (or any small DLL) with IAT names,
C strings, export names and function starts (int3/nop-padded boundaries) marked.

Usage: mt_dis.py <lo> <hi> [--image path]
"""
import argparse
import os
import struct
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

DEFAULT = r'E:\SH3\vanilla\steam\movietex.act'


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('lo')
    ap.add_argument('hi')
    ap.add_argument('--image', default=DEFAULT)
    a = ap.parse_args(argv)
    lo, hi = int(a.lo, 16), int(a.hi, 16)
    pe = pefile.PE(a.image)
    base = pe.OPTIONAL_HEADER.ImageBase
    iat = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            iat[i.address] = '%s!%s' % (d.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal)
    exp = {}
    if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
        for s in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            if s.name:
                exp[base + s.address] = s.name.decode()
    img = Image(a.image)

    def cstr(va):
        try:
            b = img.read(va, 100)
        except Exception:
            return None
        e = b.find(b'\0')
        if e < 2:
            return None
        s = b[:e]
        if all(32 <= c < 127 or c in (9, 10, 13) for c in s):
            return repr(s.decode())
        return None

    code = img.read(lo, hi - lo)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    prev_pad = True
    for ins in md.disasm(code, lo):
        if ins.mnemonic == 'int3':
            prev_pad = True
            continue
        if prev_pad or ins.address in exp:
            print('\n---- %08x %s' % (ins.address, exp.get(ins.address, '')))
        prev_pad = ins.mnemonic == 'ret' and False
        notes = []
        for k in range(len(ins.bytes) - 3):
            v = struct.unpack_from('<I', ins.bytes, k)[0]
            if v in iat:
                notes.append(iat[v])
            elif base <= v < base + 0x10000:
                s = cstr(v)
                if s:
                    notes.append(s)
                elif v in exp:
                    notes.append(exp[v])
        print('%08x  %-24s %s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                       ('   ; ' + ', '.join(notes)) if notes else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
