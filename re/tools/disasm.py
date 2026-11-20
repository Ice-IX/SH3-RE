"""Annotated disassembly of original functions.

Usage: disasm.py <image> <ghidra-export-dir> <addr> [<addr> ...]
Operands that hit an IAT slot are shown as the imported name; operands that hit
a printable C string are shown with the string.  <ghidra-export-dir> holds the
functions.jsonl of a Ghidra export (entry, name, sig, body ranges).  Analysis aid.
"""
import json
import os
import re
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402


def iat_names(path):
    pe = pefile.PE(path)
    out = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            out[i.address] = '%s!%s' % (d.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal)
    return out


def load_funcs(export_dir):
    with open(os.path.join(export_dir, 'functions.jsonl')) as f:
        return {int(j['entry'], 16): j for j in map(json.loads, f)}


def cstring(img, va):
    """The printable C string (>= 3 chars) at va, else None."""
    try:
        b = img.read(va, 80)
    except ValueError:
        return None
    end = b.find(b'\0')
    if end < 3:
        return None
    s = b[:end]
    if all(32 <= c < 127 or c in (9, 10, 13) for c in s):
        return s.decode('latin1')
    return None


def disasm(img, iat, funcs, entry, out=sys.stdout):
    """Write the annotated disassembly of the Ghidra function at `entry` (all its body ranges)."""
    f = funcs[entry]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = False
    out.write('; %s  %s\n' % (f['name'], f['sig']))
    for a, b in f['body']:
        a, b = int(a, 16), int(b, 16)
        code = img.read(a, b - a + 1)
        for ins in md.disasm(code, a):
            note = []
            for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in iat:
                    note.append(iat[v])
                elif v in funcs and v != entry:
                    note.append(funcs[v]['name'])
                else:
                    s = cstring(img, v)
                    if s:
                        note.append(repr(s[:60]))
            out.write('  %08x  %-24s %-8s %s%s\n' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                    ('    ; ' + ', '.join(note)) if note else ''))


def main(argv):
    img = Image(argv[0])
    iat = iat_names(argv[0])
    funcs = load_funcs(argv[1])
    for a in argv[2:]:
        disasm(img, iat, funcs, int(a, 16))


if __name__ == '__main__':
    main(sys.argv[1:])
