"""vtpops.py: the callee-pop counts of the original Sound.act's vftables (each slot target's first `ret n`; import
thunks resolved through our builds is not needed: the game's vftables point at Sound.act code or Kernel imports).
Library use: pops(va, n) -> [int]; VTABLES {name: (va, slots)}."""
import struct

import capstone
import pefile

PE = pefile.PE(r'E:\SH3\vanilla\steam\Sound.act')
BASE = PE.OPTIONAL_HEADER.ImageBase
MEM = PE.get_memory_mapped_image()
MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
IAT = {i.address: (d.dll.decode(), i.name.decode() if i.name else None)
       for d in PE.DIRECTORY_ENTRY_IMPORT for i in d.imports}


def ret_pop(va):
    o = va - BASE
    if MEM[o:o + 2] == b'\xff\x25':
        imp = IAT.get(struct.unpack_from('<I', MEM, o + 2)[0])
        return ('import', imp)
    for ins in MD.disasm(bytes(MEM[o:o + 0x4000]), va):
        if ins.mnemonic == 'ret':
            return int(ins.op_str, 0) if ins.op_str else 0
        if ins.mnemonic == 'jmp' and ins.op_str.startswith('0x') and int(ins.op_str, 16) < va:
            continue
    return None


def pops(va, n):
    out = []
    for i in range(n):
        t = struct.unpack_from('<I', MEM, va - BASE + 4 * i)[0]
        out.append((t, ret_pop(t)))
    return out


if __name__ == '__main__':
    import sys
    va, n = int(sys.argv[1], 16), int(sys.argv[2])
    for i, (t, p) in enumerate(pops(va, n)):
        print('[%2d] %08x %s' % (i, t, p))
