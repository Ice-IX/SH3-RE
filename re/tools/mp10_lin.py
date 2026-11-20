"""Linear disassembly of a Multiplayer.act code range, split into functions at int3 padding (tenth pass).

Ghidra's function list (analysis/Multiplayer/functions.jsonl) misses functions that are reached only
through vftables (deleting destructors, thunks); this prints every function in [START, END) with the
call targets annotated from the import table and the known function names.

Usage: python re/tools/mp10_lin.py START END [--bytes]
"""
import json
import os
import struct
import sys

import capstone
import pefile

IMAGE = r'E:\SH3\vanilla\steam\Multiplayer.act'
FUNCS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'analysis', 'Multiplayer',
                     'functions.jsonl')


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    show_bytes = '--bytes' in argv
    pe = pefile.PE(IMAGE)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            iat[i.address] = '%s!%s' % (d.dll.decode(), (i.name or b'#%d' % i.ordinal).decode())
    names = {}
    if os.path.exists(FUNCS):
        for ln in open(FUNCS):
            d = json.loads(ln)
            names[int(d['entry'], 16)] = d['name']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    a = lo
    new = True
    while a < hi:
        if img[a - base] == 0xcc:
            a += 1
            new = True
            continue
        if new:
            print('; %08x %s' % (a, names.get(a, '')))
            new = False
        ins = next(md.disasm(bytes(img[a - base:a - base + 16]), a), None)
        if ins is None:
            print('  %08x db %02x' % (a, img[a - base]))
            a += 1
            continue
        note = ''
        for tok in ins.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
            try:
                v = int(tok, 16)
            except ValueError:
                continue
            if v in iat:
                note = ' ; ' + iat[v]
            elif v in names and ins.mnemonic in ('call', 'jmp'):
                note = ' ; ' + names[v]
        print('  %04x %s%s %s%s' % (a & 0xffff, (ins.bytes.hex() + ' ') if show_bytes else '', ins.mnemonic,
                                   ins.op_str, note))
        a += ins.size


if __name__ == '__main__':
    main(sys.argv[1:])
