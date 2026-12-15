"""sh3_rawdis.py <hexstart> <hexend>: raw capstone disassembly of sh3.exe.vanilla (no function table needed)."""
import sys, pefile, capstone
pe = pefile.PE(r'E:\SH3\vanilla\sh3.exe.vanilla')
a = int(sys.argv[1], 16); b = int(sys.argv[2], 16)
data = pe.get_data(a - 0x400000, b - a)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for i in md.disasm(data, a):
    print("  %08x  %-24s %s %s" % (i.address, i.bytes.hex(), i.mnemonic, i.op_str))
