"""datacmp.py OBJDIR: compare the constant tables of our mpglib objects (the bytes cl emitted for each named data
symbol, read from the .obj) with the original Sound.act at the address the original's code uses for that table
(addresses from the original's code: the sh3match relocation targets of the byte-identical functions and the
decompilation, docs/dll-rebuild/P11.md).  Pointer tables (ht/htc, the alloc table list) are compared through
their pointers.  Exit 1 on a difference."""
import os
import struct
import sys

import pefile

sys.path.insert(0, 'E:/SH3/re/tools')
import coff  # noqa: E402

ORIG = pefile.PE(r'E:\SH3\vanilla\steam\Sound.act')
BASE = ORIG.OPTIONAL_HEADER.ImageBase
MEM = ORIG.get_memory_mapped_image()
objdir = sys.argv[1]


def orig(va, n):
    return bytes(MEM[va - BASE:va - BASE + n])


def symbols(objname):
    o = coff.CoffObject.parse(open(os.path.join(objdir, objname), 'rb').read())
    out = {}
    for s in o.symbols:
        if s.secnum > 0 and not s.is_function:
            sec = o.sections[s.secnum - 1]
            if sec.data and not sec.chars & 0x20:
                out.setdefault(s.name, (sec, s.value))
    return o, out


def sym_bytes(syms, name, n):
    bare = name.lstrip('_')
    for k, (sec, off) in syms.items():
        if k in (name, '_' + bare) or k.startswith('?' + bare + '@'):
            return bytes(sec.data[off:off + n]), (sec, off)
    raise KeyError(name)


fails = 0


def check(obj, name, va, n):
    global fails
    o, syms = symbols(obj)
    ours, _ = sym_bytes(syms, name, n)
    ok = ours == orig(va, n)
    fails += not ok
    print('%-4s %-12s %-20s %08x %5d bytes' % ('OK' if ok else 'DIFF', obj, name, va, n))


check('common.obj', '_tabsel_123', 0x100207b0, 0x180)
check('common.obj', '_freqs', 0x10020930, 0x24)
check('layer2.obj', 'mulmul', 0x100218a8, 27 * 8)
check('layer2.obj', 'base', 0x10021990, 27 * 4)
check('layer2.obj', 'tablen', 0x10021980, 12)
check('layer2.obj', 'translate', 0x10021a10, 3 * 2 * 16 * 4)
check('layer2.obj', 'sblims', 0x100219fc, 20)
for i, va, n in ((0, 0x10020958, 0x480), (1, 0x10020dd8, 0x4b0), (2, 0x10021288, 0x140), (3, 0x100213c8, 0x1c0),
                 (4, 0x10021588, 0x310)):
    check('layer2.obj', '_alloc_%d' % i, va, n)
check('layer3.obj', '_bandInfo', 0x10021b90, 9 * 0x90)
check('layer3.obj', 'slen', 0x100237d0, 32)
check('layer3.obj', 'stab', 0x100237f0, 72)
check('layer3.obj', '_pretab1', 0x100220a0, 88)
check('layer3.obj', '_pretab2', 0x100220f8, 88)
check('layer3.obj', 'Ci', 0x1002b6e0, 64)
check('layer3.obj', 'len', 0x1002b6d0, 16)
check('tabinit.obj', '_intwinbase', 0x10023840, 257 * 8)

# huffman: ht at 0x1002b5d0 (layer3's copy), htc at 0x10023760: linbits equal, the tables equal
o, syms = symbols('layer3.obj')


def table_ptrs(name, n):
    data, (sec, off) = sym_bytes(syms, name, n * 8)
    out = []
    for i in range(n):
        lin = struct.unpack_from('<I', data, i * 8)[0]
        r = [r for r in sec.relocs if r.offset == off + i * 8 + 4]
        tsym = o.symbol_by_index[r[0].symidx] if r else None
        out.append((lin, tsym))
    return out


for name, va, n in (('_ht', 0x1002b5d0, 32), ('_htc', 0x10023760, 2)):
    for i, (lin, tsym) in enumerate(table_ptrs(name, n)):
        olin, optr = struct.unpack('<II', orig(va + i * 8, 8))
        tsec = o.sections[tsym.secnum - 1]
        tv = tsym.value
        # the table's length: up to the next symbol in its section
        nxt = min([s.value for s in o.symbols if s.secnum == tsym.secnum and s.value > tv] + [len(tsec.data)])
        tb = bytes(tsec.data[tv:nxt])
        ok = lin == olin and tb == orig(optr, len(tb))
        fails += not ok
        print('%-4s %s[%d] linbits %d table %s (%d bytes) -> original %08x' % ('OK' if ok else 'DIFF', name, i, lin,
                                                                          tsym.name, len(tb), optr))
print('tables differing:', fails)
sys.exit(1 if fails else 0)
