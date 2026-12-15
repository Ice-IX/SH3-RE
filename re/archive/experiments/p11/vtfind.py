"""vtfind.py: vftable candidates of the original Sound.act (.rdata runs of >= 4 code pointers that a
`mov dword ptr [reg(+off)], imm32` in the game code stores), with their slot pops (vtpops.ret_pop) and the
functions storing them."""
import struct

import capstone

import vtpops as V

M, B = V.MEM, V.BASE


def is_code(x):
    return 0x10001000 <= x < 0x1001e000


stores = {}
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
code = bytes(M[0x1000:0xe810])
for ins in md.disasm(code, B + 0x1000):
    if ins.mnemonic == 'mov' and ins.op_str.startswith('dword ptr [') and ', 0x1001' in ins.op_str:
        imm = int(ins.op_str.split(', ')[-1], 16)
        if 0x1001e000 <= imm < 0x10027000:
            stores.setdefault(imm, []).append(ins.address)
for va in sorted(stores):
    n = 0
    while is_code(struct.unpack_from('<I', M, va - B + 4 * n)[0]):
        n += 1
    if n >= 3:
        pops = [p for _, p in V.pops(va, n)]
        print('%08x %2d slots  stored at %s' % (va, n, ' '.join('%08x' % a for a in stores[va][:3])))
        print('      pops %s' % pops)
