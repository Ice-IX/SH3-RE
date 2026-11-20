"""Annotated disassembly of an address range (functions Ghidra did not create), for the EnvSim /
SH3Collisions from-source work (docs/envsim.md "Sixth pass").

    python re/tools/res_dis.py IMAGE START END [--analysis DIR]

IMAGE: a path or a name under E:\\SH3\\vanilla\\steam (EnvSim, SH3Collisions).  Each absolute
operand is annotated: import name (undecorated), Ghidra symbol (analysis/<name>/symbols.tsv:
not used, functions.jsonl names), a string, or float/double values.
"""
import json
import os
import re
import struct
import subprocess
import sys

import capstone
import pefile

UND = r'E:\tools\psdk2003\bin\win64\undname.exe'


def und(n):
    if not n.startswith('?'):
        return n
    r = subprocess.run([UND, n], capture_output=True, text=True).stdout
    m = re.search(r'is :- "(.*?)"', r)
    return m.group(1) if m else n


def main(argv):
    arg0 = argv[0]
    path = arg0 if os.path.exists(arg0) else os.path.join(r'E:\SH3\vanilla\steam', arg0 + '.act')
    name = os.path.splitext(os.path.basename(path))[0]
    start, end = int(argv[1], 16), int(argv[2], 16)
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            iat[i.address] = i.name.decode() if i.name else '#%d' % i.ordinal
    funcs = {}
    fj = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'analysis', name, 'functions.jsonl')
    if os.path.exists(fj):
        for line in open(fj):
            f = json.loads(line)
            funcs[int(f['entry'], 16)] = f['name']
    cache = {}

    def note(v, size_hint):
        if v in iat:
            n = iat[v]
            if n not in cache:
                cache[n] = und(n)
            return 'IAT ' + cache[n]
        if v in funcs:
            return funcs[v]
        rva = v - base
        if not (0 < rva < pe.OPTIONAL_HEADER.SizeOfImage):
            return ''
        try:
            b = pe.get_data(rva, 16)
        except Exception:
            return ''
        out = []
        s = b.split(b'\0')[0]
        if len(s) >= 3 and all(32 <= c < 127 for c in s):
            out.append('"%s"' % pe.get_data(rva, 64).split(b'\0')[0].decode('latin1'))
        else:
            out.append('f=%.7g' % struct.unpack_from('<f', b)[0])
            if size_hint == 8:
                out.append('d=%.15g' % struct.unpack_from('<d', b)[0])
            out.append('dw=%08x' % struct.unpack_from('<I', b)[0])
        return ' '.join(out)

    code = pe.get_data(start - base, end - start)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for ins in md.disasm(code, start):
        notes = []
        for op in ins.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.disp:
                notes.append(note(op.mem.disp & 0xffffffff, op.size))
            elif op.type == capstone.x86.X86_OP_MEM and op.mem.disp > 0x10000000:
                notes.append(note(op.mem.disp & 0xffffffff, op.size))
            elif op.type == capstone.x86.X86_OP_IMM and op.imm > 0x10000000:
                notes.append(note(op.imm & 0xffffffff, 4))
        n = '; '.join(x for x in notes if x)
        print('%08x  %-8s %-36s%s' % (ins.address, ins.mnemonic, ins.op_str, ('  ; ' + n) if n else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
