"""FileManager.dll helper: function starts and annotated linear disassembly.

Usage:
  python fm_dis.py funcs [lo hi]          list function starts (exports, vtables, calls, padding)
  python fm_dis.py dis lo [hi]            linear disassembly of [lo, hi) (hi default: next start)
  python fm_dis.py fn addr ...            disassemble whole functions (start .. next start)

Image: E:\\SH3\\vanilla\\steam\\FileManager.dll (the Steam original; the GWX copy is patched).
Operands are annotated with import names, export names and C strings (any length >= 1).
"""
import os
import re
import struct
import sys

import capstone
import pefile

IMG = r'E:\SH3\vanilla\steam\FileManager.dll'
BASE = 0x10000000


class FM:
    """FileManager.dll image with its import/export names (memory-mapped)."""

    def __init__(self, path=IMG):
        self.pe = pefile.PE(path)
        self.mm = self.pe.get_memory_mapped_image()
        t = self.pe.sections[0]
        self.tlo = BASE + t.VirtualAddress
        self.thi = self.tlo + t.Misc_VirtualSize
        self.iat = {}
        for d in self.pe.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                self.iat[i.address] = '%s!%s' % (d.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal)
        self.exp = {}
        for e in self.pe.DIRECTORY_ENTRY_EXPORT.symbols:
            self.exp.setdefault(BASE + e.address, []).append(e.name.decode())
        try:
            from symbols import demangle  # noqa
        except Exception:
            pass

    def rd(self, va, n):
        o = va - BASE
        return bytes(self.mm[o:o + n])

    def u32(self, va):
        return struct.unpack('<I', self.rd(va, 4))[0]

    def cstr(self, va):
        if not (BASE + 0x9000 <= va < BASE + 0x19000):
            return None
        b = self.rd(va, 80)
        end = b.find(b'\0')
        if end < 1:
            return None
        s = b[:end]
        if all(32 <= c < 127 or c in (9, 10, 13) for c in s):
            return s.decode('latin1')
        return None

    def starts(self):
        """Sorted function starts: exports, .rdata/.data pointers into .text, call targets and
        16-aligned starts after int3 padding."""
        s = set()
        for a in self.exp:
            if self.tlo <= a < self.thi:
                s.add(a)
        # vtable-ish pointers in .rdata/.data
        for va in range(BASE + 0x9000, BASE + 0xd000, 4):
            v = self.u32(va)
            if self.tlo <= v < self.thi:
                s.add(v)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        code = self.rd(self.tlo, self.thi - self.tlo)
        for ins in md.disasm(code, self.tlo):
            if ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
                v = int(ins.op_str, 16)
                if ins.mnemonic == 'call' and self.tlo <= v < self.thi:
                    s.add(v)
        # starts after int3 padding at 16-byte alignment
        a = self.tlo
        while a < self.thi:
            if a % 16 == 0 and a > self.tlo and self.rd(a - 1, 1) == b'\xcc' and self.rd(a, 1) != b'\xcc':
                s.add(a)
            a += 1
        s.add(self.tlo)
        return sorted(s)

    def dis(self, lo, hi, out=sys.stdout):
        """Write the annotated disassembly of [lo, hi)."""
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        code = self.rd(lo, hi - lo)
        for ins in md.disasm(code, lo):
            note = []
            for m in re.finditer(r'0x([0-9a-f]{5,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in self.iat:
                    note.append(self.iat[v].split('!')[1])
                elif v in self.exp:
                    note.append(self.exp[v][0])
                else:
                    st = self.cstr(v)
                    if st is not None:
                        note.append(repr(st[:60]))
            out.write('  %08x  %-22s %-6s %s%s\n' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                    ('   ; ' + ', '.join(note)) if note else ''))


def main(argv):
    fm = FM()
    st = fm.starts()
    if argv[0] == 'funcs':
        lo = int(argv[1], 16) if len(argv) > 1 else 0
        hi = int(argv[2], 16) if len(argv) > 2 else 1 << 32
        for i, a in enumerate(st):
            if lo <= a < hi:
                nxt = st[i + 1] if i + 1 < len(st) else fm.thi
                print('%08x %5d %s' % (a, nxt - a, ' '.join(fm.exp.get(a, []))))
    elif argv[0] == 'dis':
        lo = int(argv[1], 16)
        hi = int(argv[2], 16) if len(argv) > 2 else min(x for x in st + [fm.thi] if x > lo)
        fm.dis(lo, hi)
    elif argv[0] == 'fn':
        for x in argv[1:]:
            lo = int(x, 16)
            hi = min(y for y in st + [fm.thi] if y > lo)
            print('; %08x %s' % (lo, ' '.join(fm.exp.get(lo, []))))
            fm.dis(lo, hi)


if __name__ == '__main__':
    main(sys.argv[1:])
