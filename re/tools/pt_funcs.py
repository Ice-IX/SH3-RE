"""Function inventory of Particles.act's own code (0x10001000-0x10009a16): starts from int3
padding boundaries, direct call targets and code pointers in .rdata/.data; prints start, end
(next start), size and how each start was found.

Usage: pt_funcs.py [--image path]
"""
import argparse
import struct
import sys

import capstone
import pefile

DEFAULT = r'E:\SH3\vanilla\steam\Particles.act'
LO, HI = 0x10001000, 0x10009a16


def starts(path):
    """{function start: evidence tags} for [LO, HI): 'pad' (after int3 padding), 'call'/'push'
    (immediate operand target), 'ptr' (a dword in .rdata/.data)."""
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
    tva = base + text.VirtualAddress
    code = text.get_data()
    found = {}
    found.setdefault(LO, set()).add('pad')
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    prev = None
    for ins in md.disasm(code[:HI - tva], tva):
        # padding boundary: an aligned instruction after int3 padding (linear disassembly)
        if prev == 'int3' and ins.mnemonic != 'int3' and ins.address % 16 == 0:
            found.setdefault(ins.address, set()).add('pad')
        prev = ins.mnemonic
        if ins.mnemonic in ('call', 'push') and ins.op_str.startswith('0x'):
            t = int(ins.op_str, 16)
            if LO <= t < HI:
                found.setdefault(t, set()).add(ins.mnemonic)
    for s in pe.sections:
        if s.Name.startswith(b'.rdata') or s.Name.startswith(b'.data'):
            d = s.get_data()
            for o in range(0, len(d) - 3, 4):
                v = struct.unpack_from('<I', d, o)[0]
                if LO <= v < HI:
                    found.setdefault(v, set()).add('ptr')
    return found


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--image', default=DEFAULT)
    a = ap.parse_args(argv)
    f = starts(a.image)
    ks = sorted(f) + [HI]
    for i, k in enumerate(ks[:-1]):
        print('%08x %08x %5d  %s' % (k, ks[i + 1], ks[i + 1] - k, ','.join(sorted(f[k]))))


if __name__ == '__main__':
    main(sys.argv[1:])
