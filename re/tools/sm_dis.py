"""StateMachineCtl.act / EffectManagers.act helper: annotated linear disassembly of an .act image.

Usage:
  python sm_dis.py [--image NAME] [lo [hi]]     linear disassembly of [lo, hi)
  python sm_dis.py [--image NAME] --funcs       function list (Ghidra export + int3-padded starts)

NAME: StateMachineCtl (default) or EffectManagers (any E:\\SH3\\vanilla\\steam\\NAME.act works).
Function starts come from re/analysis/NAME/functions.jsonl (if present) plus int3-padded starts;
operands are annotated with (undecorated) import names, function names, C strings and
float/double constants.
"""
import json
import os
import re
import struct
import subprocess
import sys

import capstone
import pefile

BASE = 0x10000000
UNDNAME = r'E:\tools\psdk2003\bin\win64\undname.exe'


def undecorate(names):
    out = {}
    names = [n for n in names if n.startswith('?')]
    for i in range(0, len(names), 40):
        r = subprocess.run([UNDNAME] + names[i:i + 40], capture_output=True, text=True).stdout
        for a, b in re.findall(r'Undecoration of :- "(.*?)"\s*is :- "(.*?)"', r):
            b = re.sub(r'class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >', 'std::string', b)
            b = re.sub(r'(public|private|protected): ', '', b).replace('__thiscall ', '').replace('virtual ', 'v ')
            out[a] = b
    return out


def load(name):
    """Load E:\\SH3\\vanilla\\steam\\<name>.act with import, export and thunk names."""
    img = r'E:\SH3\vanilla\steam\%s.act' % name
    pe = pefile.PE(img)
    mm = pe.get_memory_mapped_image()
    names = {}
    raw = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            raw[i.address] = (d.dll.decode().split('.')[0], i.name.decode())
    und = undecorate([n for _, n in raw.values()])
    for a, (dll, n) in raw.items():
        names[a] = '%s!%s' % (dll, und.get(n, n))
    if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
        for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            names[BASE + e.address] = und.get(e.name.decode(), e.name.decode())
    fn = os.path.join(r'E:\SH3\re\analysis', name, 'functions.jsonl')
    starts = set()
    if os.path.exists(fn):
        for line in open(fn):
            f = json.loads(line)
            a = int(f['entry'], 16)
            if f.get('external') or f.get('thunk'):
                continue
            starts.add(a)
            if not f['name'].startswith('FUN_'):
                names.setdefault(a, f['name'])
    text = pe.sections[0]
    lo = BASE + text.VirtualAddress
    hi = lo + text.Misc_VirtualSize
    code = mm[lo - BASE:hi - BASE]
    for i in range(1, len(code)):
        if code[i - 1] == 0xCC and code[i] != 0xCC:
            starts.add(lo + i)
    starts.add(lo)
    # code pointers in .rdata/.data (vftables, initializer tables)
    for sec in pe.sections[1:]:
        if sec.Name.rstrip(b'\x00') in (b'.rdata', b'.data'):
            d = sec.get_data()
            for o in range(0, len(d) - 3, 4):
                v = struct.unpack_from('<I', d, o)[0]
                if lo <= v < hi:
                    starts.add(v)
    return pe, mm, names, sorted(s for s in starts if lo <= s < hi), lo, hi


def main(argv):
    name = 'StateMachineCtl'
    if argv[:1] == ['--image']:
        name = argv[1]
        argv = argv[2:]
    pe, mm, names, starts, tlo, thi = load(name)
    if argv[:1] == ['--funcs']:
        for i, s in enumerate(starts):
            e = starts[i + 1] if i + 1 < len(starts) else thi
            print('%08x %5x %s' % (s, e - s, names.get(s, '')))
        return
    for s in starts:
        names.setdefault(s, 'FUN_%08x' % s)
    lo = int(argv[0], 16) if argv else tlo
    hi = int(argv[1], 16) if len(argv) > 1 else thi
    code = mm[lo - BASE:hi - BASE]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    off = 0
    while off < len(code):
        got = False
        for ins in md.disasm(code[off:], lo + off):
            got = True
            if ins.mnemonic == 'int3':
                off = ins.address + ins.size - lo
                if off >= len(code):
                    break
                continue
            if ins.address in names:
                print('\n%08x <%s>:' % (ins.address, names[ins.address]))
            note = []
            for m in re.finditer(r'0x([0-9a-f]{6,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in names:
                    note.append(names[v])
                elif thi <= v < BASE + pe.OPTIONAL_HEADER.SizeOfImage:
                    b = mm[v - BASE:v - BASE + 80]
                    end = b.find(b'\0')
                    if end >= 2 and all(32 <= c < 127 or c in (9, 10, 13) for c in b[:end]):
                        note.append(repr(b[:end].decode('latin1')))
                    else:
                        fl = struct.unpack_from('<f', b)[0]
                        db = struct.unpack_from('<d', b)[0]
                        dw = struct.unpack_from('<I', b)[0]
                        t = 'f=%g d=%g' % (fl, db)
                        if dw in names:
                            t = '[%s]' % names[dw]
                        note.append(t)
            print('  %08x  %-22s %-7s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                               ('   ; ' + ', '.join(note)) if note else ''))
            off = ins.address + ins.size - lo
            if off >= len(code):
                break
        if not got:
            print('  %08x  db %02x' % (lo + off, code[off]))
            off += 1


if __name__ == '__main__':
    main(sys.argv[1:])
