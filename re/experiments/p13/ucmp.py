"""ucmp.py ORIG NEW MAP LO HI: instruction-by-instruction comparison of [LO, HI) of two images whose code
layout is the same there.  Operands that differ are resolved: imports by DLL!name, addresses in NEW by
its map's symbol, the ORIGINAL's address is accepted when the target's code (or data bytes) are equal
to NEW's target over 24 bytes after masking relocated dwords.  Prints every unresolved difference."""
import re, sys, pefile, capstone

def load(p):
    pe = pefile.PE(p)
    img = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    imps = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            imps[i.address] = d.dll.decode().lower() + '!' + (i.name.decode() if i.name else str(i.ordinal))
    rel = set()
    for b in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
        for e in b.entries:
            if e.type == 3:
                rel.add(e.rva + base)
    return img, base, imps, rel

O = load(sys.argv[1]); N = load(sys.argv[2])
syms = {}
for line in open(sys.argv[3]):
    m = re.match(r'\s*\d{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s', line)
    if m:
        syms.setdefault(int(m.group(2), 16), m.group(1))
lo, hi = int(sys.argv[4], 16), int(sys.argv[5], 16)
nlo = int(sys.argv[6], 16) if len(sys.argv) > 6 and not sys.argv[6].startswith('-') else lo

def masked(I, va, n=24):
    img, base, imps, rel = I
    b = bytearray(img[va - base:va - base + n])
    for i in range(n):
        if va + i in rel:
            b[i:i + 4] = b'\0\0\0\0'
    return bytes(b[:n])

TEXT_HI = 0x1000c000

def shape(I, va, n=6):
    img, base = I[0], I[1]
    out = []
    for ins in capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32).disasm(img[va - base:va - base + 64], va):
        out.append(ins.mnemonic + ' ' + re.sub(r'0x[0-9a-f]+', 'X', ins.op_str))
        if len(out) == n:
            break
    return out

def same_target(vo, vn):
    if vo in O[2] or vn in N[2]:
        return O[2].get(vo) == N[2].get(vn)
    if vo < TEXT_HI and vn < TEXT_HI:
        return shape(O, vo) == shape(N, vn)
    return masked(O, vo, 16) == masked(N, vn, 16)

md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.skipdata = True
io = list(md.disasm(O[0][lo - O[1]:hi - O[1]], lo))
inn = list(md.disasm(N[0][nlo - N[1]:nlo + hi - lo - N[1]], nlo))
bad = 0
for a, b in zip(io, inn):
    if a.address - lo != b.address - nlo or a.mnemonic != b.mnemonic:
        print('SHAPE %08x %s %s | %08x %s %s' % (a.address, a.mnemonic, a.op_str, b.address, b.mnemonic, b.op_str))
        bad += 1
        break
    if a.op_str == b.op_str:
        continue
    ta = [int(x, 16) for x in re.findall(r'0x[0-9a-f]+', a.op_str)]
    tb = [int(x, 16) for x in re.findall(r'0x[0-9a-f]+', b.op_str)]
    sa = re.sub(r'0x[0-9a-f]+', 'X', a.op_str); sb = re.sub(r'0x[0-9a-f]+', 'X', b.op_str)
    ok = sa == sb and len(ta) == len(tb)
    names = []
    if ok:
        for x, y in zip(ta, tb):
            if x == y:
                continue
            if not same_target(x, y):
                ok = False
            names.append(N[2].get(y) or syms.get(y) or hex(y))
    if not ok:
        bad += 1
        print('DIFF  %08x %s %s | %s %s' % (a.address, a.mnemonic, a.op_str, b.mnemonic, b.op_str))
    elif '-v' in sys.argv:
        print('ok    %08x %s %s | %s  (%s)' % (a.address, a.mnemonic, a.op_str, b.op_str, ', '.join(names)))
print('%d instructions, %d unresolved differences' % (len(io), bad))
