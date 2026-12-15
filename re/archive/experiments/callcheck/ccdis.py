r"""dis.py FILE VA [N] [--map MAP]: disassemble N bytes (default 64) of an image at VA (names from MAP if given).
Read only; callcheck triage helper."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import capstone  # noqa: E402
import check_dll  # noqa: E402

pe = check_dll.PE(sys.argv[1])
va = int(sys.argv[2], 16)
n = int(sys.argv[3], 16) if len(sys.argv) > 3 and not sys.argv[3].startswith('-') else 0x40
names = {}
if '--map' in sys.argv:
    for a, nm in check_dll.read_map(sys.argv[sys.argv.index('--map') + 1]):
        names.setdefault(a, nm)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.skipdata = True
for ins in md.disasm(pe.read(va, n) or b'', va):
    if ins.address in names:
        print('%s:' % names[ins.address])
    r = '*' if any(ins.address + i in pe.relocs for i in range(ins.size)) else ' '
    note = ''
    for i in range(ins.size - 3):
        if ins.address + i in pe.relocs:
            v = pe.u32(ins.address + i)
            note = pe.iat.get(v) or names.get(v) or ''
    if not note and ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
        note = names.get(int(ins.op_str, 16), '')
    print('%08x %s %-20s %s %s%s' % (ins.address, r, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                     ('    ; ' + note) if note else ''))
