r"""pcs.py DLL SYMBOL TEXT...: the addresses (hex, space-separated) of the instructions of our function SYMBOL (its
.map next to DLL) whose operand text contains one of TEXT (e.g. "+ 0xec]"), for p4emu's --dead-read-new.  The
function ends at its first ret."""
import re
import sys

import capstone
import pefile


def main(dll, sym, texts):
    mp = dll[:dll.rfind('.')] + '.map'
    va = None
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m and m.group(1) == sym:
            va = int(m.group(2), 16)
            break
    if va is None:
        raise SystemExit('pcs: %s not in %s' % (sym, mp))
    pe = pefile.PE(dll, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for i in md.disasm(pe.get_data(va - base, 0x400), va):
        if any(t in i.op_str for t in texts):
            out.append('%x' % i.address)
        if i.mnemonic == 'int3':
            break
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
