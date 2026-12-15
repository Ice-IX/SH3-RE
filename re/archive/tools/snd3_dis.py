"""Disassemble a range of Sound.act with names (exports, imports, thunks, strings).

Usage: python re/tools/snd3_dis.py LO [HI]   (hex; HI defaults to the next function in ss_funcs order)
"""
import re
import struct
import sys

import capstone
import pefile

IMAGE = r'E:\SH3\vanilla\steam\Sound.act'


def load():
    """Load Sound.act with its export, import and thunk names."""
    pe = pefile.PE(IMAGE)
    base = pe.OPTIONAL_HEADER.ImageBase
    mem = pe.get_memory_mapped_image()
    names = {}
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        names[base + e.address] = e.name.decode()
    imp = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            imp[i.address] = (i.name or b'#%d' % i.ordinal).decode()
    names.update(imp)
    # thunks jmp [iat]
    for off in range(0xd800, 0x1d000):
        pass
    return pe, base, mem, names, imp


def main(argv):
    pe, base, mem, names, imp = load()
    lo = int(argv[0], 16)
    hi = int(argv[1], 16) if len(argv) > 1 else lo + 0x100
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = bytes(mem[lo - base:hi - base])

    def nm(t):
        if t in names:
            return names[t]
        b = bytes(mem[t - base:t - base + 6]) if 0x10000000 <= t < 0x10047000 else b''
        if b[:2] == b'\xff\x25':
            s = struct.unpack_from('<I', b, 2)[0]
            return 'thunk:' + imp.get(s, '?')
        if 0x1001e000 <= t < 0x10027000:
            s = bytes(mem[t - base:t - base + 80]).split(b'\0')[0]
            if len(s) >= 3 and all(32 <= c < 127 for c in s):
                return repr(s.decode())
            if 0x100248f8 <= t < 0x10024a38:
                v = struct.unpack_from('<f', mem, t - base)[0]
                d = struct.unpack_from('<d', mem, t - base)[0]
                return 'f=%g d=%g' % (v, d)
        return None
    for ins in md.disasm(code, lo):
        if ins.mnemonic == "int3":
            continue
        txt = '%s %s' % (ins.mnemonic, ins.op_str)
        notes = []
        for m in re.finditer(r'0x([0-9a-f]{8})', ins.op_str):
            n = nm(int(m.group(1), 16))
            if n:
                notes.append(n)
        print('%08x  %-50s %s' % (ins.address, txt, ' ; ' + ', '.join(notes) if notes else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
