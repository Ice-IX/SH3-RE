"""statedump_emu.py BEFORE_DIR AFTER_DIR [--dump]: runs StateDump's world dump of both sh3.exe builds in unicorn on the same
synthetic world and compares what it writes, key by key (the before keys through the rename map).

The world: every dword of the heap holds its own address, so the value a Put* call receives tells which address
(which field, at which width) was read; the pointers that lead to the mission's units, groups, the player unit, the
dials, the submarine, the hull and EnvSim are set to separate objects, the vector sizes to small counts.  Put*, K, KI
and _snprintf are replaced by recorders; HFindByID returns the hull / EnvSim object by class id; Random32 a constant;
GetTimeCompr 1.0.  First ForEachUnit<KeepAll> (the positions one second before), then a unit's position is moved and
WorldDumpBody runs.  --dump prints AFTER's records.  Exit status 0 when every record is the same.

Written for C12 phase 2 (StateDump's offset views replaced by the classes' members, CLEANUP_WORKPLAN.md section
8): the proof that the dump reads the same fields at the same widths, in the same order, where V1 shows its code
changed.  The synthetic world sets a few pointers and vector sizes at the classes' offsets (world()); a layout
change there needs the same change here.
"""
import os
import re
import struct
import sys

import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UcError
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ESP, UC_X86_REG_EIP, UC_X86_REG_ECX

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', '..', '..', 're', 'tools'))
import v1_compare as v  # noqa: E402

NS_RE = re.compile(r'^\?PutS@(\?A0x[0-9a-f]+)@@')        # StateDump.cpp's anonymous namespace
HEAP, HEAP_SIZE = 0x20000000, 0x01000000
STACK, STACK_SIZE = 0x70000000, 0x00100000
STUB = 0x60000000
KEYBUF = 0x60100000
EXIT = 0x60200000
S, M, MU, P, D, SUB, H, E = (0x20000000, 0x20100000, 0x20700000, 0x20800000, 0x20900000, 0x20a00000, 0x20b00000,
                             0x20c00000)
UL, GL, GU, U1, U2, U3, G, O1 = 0x20200000, 0x20210000, 0x20220000, 0x20300000, 0x20500000, 0x20540000, 0x20400000, \
    0x20600000
COLOBJECT_CLASSID, ENVSIM_CLASSID = 0x3420F55B, 0x31E14CEE


class Run:
    def __init__(self, folder):
        path = os.path.join(folder, 'sh3.exe')
        self.img = v.Image(path)
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.names = {}
        for rva, n, _ in self.img.funcs:
            self.names.setdefault(n, rva + self.base)
        for rva, n in self.img.syms:
            self.names.setdefault(n, rva + self.base)
        self.out = []
        NS = self.ns = next(NS_RE.match(k).group(1) for k in self.names if NS_RE.match(k))
        uc = self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        size = (self.pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
        uc.mem_map(self.base, size)
        uc.mem_write(self.base, self.pe.header)
        for s in self.pe.sections:
            data = s.get_data()
            uc.mem_write(self.base + s.VirtualAddress, data[:max(s.Misc_VirtualSize, 0) or len(data)])
        uc.mem_map(HEAP, HEAP_SIZE)
        uc.mem_write(HEAP, b''.join(struct.pack('<I', HEAP + i) for i in range(0, HEAP_SIZE, 4)))
        uc.mem_map(STACK, STACK_SIZE)
        uc.mem_map(STUB, 0x00300000)
        self.hooks = {}
        # imports: each IAT slot -> a stub address with a Python handler (default: return 0, cdecl)
        n = 0
        for entry in self.pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                a = STUB + n * 16
                n += 1
                uc.mem_write(imp.address, struct.pack('<I', a))
                name = imp.name.decode() if imp.name else 'ord%d' % imp.ordinal
                self.hooks[a] = self.import_handler(name)
        uc.mem_write(STUB, b'\xc3' * (n * 16))
        self.fld1 = STUB + 0x00080000
        uc.mem_write(self.fld1, b'\xd9\xe8\xc3')          # fld1; ret
        for name, fn in (('PutS', self.put('s')), ('PutI', self.put('i')), ('PutU', self.put('u')),
                         ('PutB', self.put('b')), ('PutF', self.put('f')), ('PutD', self.put('d')),
                         ('K', self.k(False)), ('KI', self.k(True))):
            addr = next(a for k, a in self.names.items() if k.startswith('?%s@%s@@' % (name, NS)))
            self.hooks[addr] = fn
        self.hooks[self.names['__snprintf']] = self.snprintf
        self.hooks[self.names['?GetTimeCompr@@YAMW4E_TimeCompr@@@Z']] = lambda: self.jump(self.fld1)
        uc.hook_add(UC_HOOK_CODE, self.on_code)
        self.world()

    # ---------------------------------------------------------------- helpers
    def r32(self, a):
        return struct.unpack('<I', self.uc.mem_read(a, 4))[0]

    def w32(self, a, x):
        self.uc.mem_write(a, struct.pack('<I', x & 0xffffffff))

    def cstr(self, a):
        out = b''
        while len(out) < 300:
            c = bytes(self.uc.mem_read(a + len(out), 1))
            if c == b'\0':
                break
            out += c
        return out.decode('latin-1')

    def arg(self, i):
        return self.r32(self.uc.reg_read(UC_X86_REG_ESP) + 4 + 4 * i)

    def ret(self, value=None, pop=0):
        uc = self.uc
        esp = uc.reg_read(UC_X86_REG_ESP)
        ra = self.r32(esp)
        if value is not None:
            uc.reg_write(UC_X86_REG_EAX, value & 0xffffffff)
        uc.reg_write(UC_X86_REG_ESP, esp + 4 + pop)
        uc.reg_write(UC_X86_REG_EIP, ra)

    def jump(self, addr):
        self.uc.reg_write(UC_X86_REG_EIP, addr)

    def on_code(self, uc, address, size, user):
        h = self.hooks.get(address)
        if h:
            h()

    # ---------------------------------------------------------------- replaced functions
    def put(self, typ):
        def h():
            key = self.cstr(self.arg(0))
            if typ == 'd':
                val = '%08x%08x' % (self.arg(2), self.arg(1))
            elif typ == 'b':
                val = '%d' % (self.arg(1) & 0xff)
            elif typ == 's':
                p = self.arg(1)
                inside = self.base <= p < self.base + self.pe.OPTIONAL_HEADER.SizeOfImage
                val = '%s max %d' % ('str %r' % self.cstr(p) if inside else 'ptr %08x' % p, self.arg(2))
            else:
                val = '%08x' % self.arg(1)
            self.out.append((key, typ, val))
            self.ret()
        return h

    def k(self, indexed):
        def h():
            s = '%s.%s' % (self.cstr(self.arg(0)), self.cstr(self.arg(1)))
            if indexed:
                s += '[%d]' % struct.unpack('<i', struct.pack('<I', self.arg(2)))[0]
            self.uc.mem_write(KEYBUF, s.encode('latin-1') + b'\0')
            self.ret(KEYBUF)
        return h

    def snprintf(self):
        buf, n, fmt = self.arg(0), self.arg(1), self.cstr(self.arg(2))
        out, i, a = '', 0, 3
        while i < len(fmt):
            if fmt[i] == '%' and i + 1 < len(fmt):
                c = fmt[i + 1]
                if c == 's':
                    out += self.cstr(self.arg(a))
                elif c == 'd':
                    out += '%d' % struct.unpack('<i', struct.pack('<I', self.arg(a)))[0]
                else:
                    raise SystemExit('format %r' % fmt)
                a += 1
                i += 2
                continue
            out += fmt[i]
            i += 1
        self.uc.mem_write(buf, out.encode('latin-1')[:n] + b'\0')
        self.ret(len(out))

    def import_handler(self, name):
        if name.startswith('?HFindByID@sObject@@'):
            def h():                            # thiscall, 4 arguments
                cls = self.arg(1)
                self.out.append(('HFindByID', 'this', '%08x id %08x' % (self.uc.reg_read(UC_X86_REG_ECX), cls)))
                self.ret({COLOBJECT_CLASSID: H, ENVSIM_CLASSID: E}.get(cls, 0), 16)
            return h
        if name.startswith('?Random32@@'):
            return lambda: self.ret(0x12345678)
        if name.startswith('?RandomSeed@@'):
            def h():
                self.out.append(('RandomSeed', 'u', '%08x' % self.arg(0)))
                self.ret()
            return h

        def other():
            raise SystemExit('import called: %s' % name)
        return other

    # ---------------------------------------------------------------- the world
    def world(self):
        w = self.w32
        w(S + 0x7e4, M)
        w(M + 0x27ac + 4, UL); w(M + 0x27ac + 8, 3)                    # the loose units: U1, NULL, U3
        w(UL, U1); w(UL + 4, 0); w(UL + 8, U3)
        w(M + 0x279c + 4, GL); w(M + 0x279c + 8, 2)                    # groups: G, NULL
        w(GL, G); w(GL + 4, 0)
        w(G + 0x24 + 4, GU); w(G + 0x24 + 8, 1); w(GU, U2)
        w(U1 + 0xbc, O1); w(U2 + 0xbc, 0)                               # U3 keeps its own address as object
        w(S + 0x7ec, MU); w(MU + 0x88, U1)
        w(S + 0x7f8, P)
        w(self.names['?g_pGuiDials@@3PAUCGuiDials@@A'], D)
        w(D + 4, SUB)
        w(SUB + 0x3b0, 0)                                               # the second battery damage pointer unset

    def call(self, fn, *args):
        esp = STACK + STACK_SIZE - 0x1000
        for x in reversed(args):
            esp -= 4
            self.w32(esp, x)
        esp -= 4
        self.w32(esp, EXIT)
        self.uc.reg_write(UC_X86_REG_ESP, esp)
        self.uc.emu_start(fn, EXIT, count=5000000)

    def run(self):
        f = lambda pfx: next(a for k, a in self.names.items() if k.startswith(pfx))  # noqa: E731
        self.call(f('??$ForEachUnit@UKeepAll@%s@@' % self.ns), S, STACK + 0x100)
        self.w32(O1 + 0x90, 0x41200000)                                 # world.t: moved by 10 / 20 / 30
        self.w32(O1 + 0x94, 0x41a00000)
        self.w32(O1 + 0x98, 0x41f00000)
        self.call(f('?WorldDumpBody@%s@@' % self.ns), S)
        return self.out


def main():
    import statedump_rules
    a = Run(sys.argv[1]).run()
    b = Run(sys.argv[2]).run()
    am = [(statedump_rules.rename_key(k), t, x) for k, t, x in a]
    if '--dump' in sys.argv:
        for x in b:
            print(' '.join(x))
    diffs = [(i, x, y) for i, (x, y) in enumerate(zip(am, b)) if x != y]
    for i, x, y in diffs[:40]:
        print('DIFF %d: %s / %s' % (i, x, y))
    renamed = sum(1 for (k, _, _), (k2, _, _) in zip(a, am) if k != k2)
    print('before %d records (%d keys renamed by the map), after %d; %d differ' % (len(a), renamed, len(b), len(diffs)))
    print('RESULT: %s' % ('SAME' if not diffs and len(am) == len(b) else 'DIFF'))
    return 0 if not diffs and len(am) == len(b) else 1


if __name__ == '__main__':
    sys.exit(main())
