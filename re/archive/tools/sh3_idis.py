"""sh3_idis.py <hexstart> <hexend>: raw disassembly of sh3.exe.vanilla with IAT slots annotated
by import name (works for any range, not only Ghidra-known function starts)."""
import sys, pefile, capstone, re
pe = pefile.PE(r'E:\SH3\vanilla\sh3.exe.vanilla')
iat = {}
for d in pe.DIRECTORY_ENTRY_IMPORT:
    for imp in d.imports:
        iat[imp.address] = '%s!%s' % (d.dll.decode(), (imp.name or b'#%d' % imp.ordinal).decode())
a = int(sys.argv[1], 16); b = int(sys.argv[2], 16)
data = pe.get_data(a - 0x400000, b - a)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for i in md.disasm(data, a):
    s = "  %08x  %-24s %s %s" % (i.address, i.bytes.hex(), i.mnemonic, i.op_str)
    for m in re.finditer(r'0x([0-9a-f]{6,8})', i.op_str):
        v = int(m.group(1), 16)
        if v in iat:
            s += '    ; ' + iat[v]
    print(s)
