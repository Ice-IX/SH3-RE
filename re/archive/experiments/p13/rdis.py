"""rdis.py DLL LO HI: disassemble [LO, HI) with capstone (skipdata), naming IAT slots."""
import sys, pefile, capstone
pe = pefile.PE(sys.argv[1])
base = pe.OPTIONAL_HEADER.ImageBase
img = pe.get_memory_mapped_image()
imps = {}
for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
    for i in d.imports:
        imps[i.address] = d.dll.decode() + '!' + (i.name.decode() if i.name else str(i.ordinal))
lo, hi = int(sys.argv[2], 16), int(sys.argv[3], 16)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.skipdata = True
for ins in md.disasm(img[lo - base:hi - base], lo):
    s = '%08x  %-20s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str)
    for tok in ins.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
        if tok.startswith('0x'):
            v = int(tok, 16)
            if v in imps:
                s += '   ; ' + imps[v]
    print(s)
