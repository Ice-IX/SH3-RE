"""comdat_dis.py OBJ NAME: disassemble the COMDAT function NAME of OBJ, relocations by symbol name."""
import sys, struct, capstone
p, want = sys.argv[1], sys.argv[2]
b = open(p, 'rb').read()
mach, nsec, _, symptr, nsym, opt, _ = struct.unpack_from('<HHIIIHH', b, 0)
secs = [struct.unpack_from('<8sIIIIIIHHI', b, 20 + opt + 40 * i) for i in range(nsec)]
strtab = symptr + 18 * nsym
def sname(o):
    raw = b[o:o + 8]
    if raw[:4] == b'\0\0\0\0':
        off = struct.unpack_from('<I', raw, 4)[0]; e = b.index(b'\0', strtab + off); return b[strtab + off:e].decode('latin-1')
    return raw.rstrip(b'\0').decode('latin-1')
syms = {}; i = 0; target = None
while i < nsym:
    o = symptr + 18 * i; val, secn, typ, cls, naux = struct.unpack_from('<IhHBB', b, o + 8); nm = sname(o); syms[i] = nm
    if nm == want and secn > 0: target = secn
    i += 1 + naux
name, vs, va, rs, rp, relp, lnp, nrel, nln, ch = secs[target - 1]
rel = {}
for r in range(nrel):
    a, si, ty = struct.unpack_from('<IIH', b, relp + 10 * r); rel[a] = syms.get(si, '?')
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for ins in md.disasm(b[rp:rp + rs], 0):
    r = [rel[k] for k in rel if ins.address <= k < ins.address + ins.size]
    print('%4x %-8s %s %s' % (ins.address, ins.mnemonic, ins.op_str, ('  <' + ','.join(r) + '>') if r else ''))
