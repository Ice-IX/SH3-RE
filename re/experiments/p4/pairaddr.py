r"""pairaddr.py ORIG NEW_DLL ORIGFUNC NEWSYM ORIGADDR: our address of an unnamed static that the original's function
ORIGFUNC refers to as ORIGADDR (hex): the k-th instruction of the original whose operand is ORIGADDR is paired with
the k-th instruction of ours with the same mnemonic and the same operand text up to the address (P4b: TU statics
that neither build's map names, e.g. SEnvMgr's s_fDateTimeTimer).  Prints the address, or nothing."""
import re
import sys

import capstone
import pefile


def mapsyms(mp):
    out = {}
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def insns(path, va, n=0x2000):
    pe = pefile.PE(path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for i in md.disasm(pe.get_data(va - base, n), va):
        out.append((i.mnemonic, i.op_str))
        if i.mnemonic in ('int3',):
            break
    return out


def main(a):
    orig, new, ofunc, nsym, oaddr = a[0], a[1], int(a[2], 16), a[3], int(a[4], 16)
    nva = mapsyms(new[:-4] + '.map')[nsym]
    A, B = insns(orig, ofunc), insns(new, nva)
    pat = '0x%x' % oaddr
    hits = [(m, o) for m, o in A if pat in o]
    if not hits:
        return
    m, o = hits[0]
    shape = re.escape(o).replace(re.escape(pat), '(0x[0-9a-f]+)')
    for m2, o2 in B:
        if m2 == m:
            r = re.fullmatch(shape, o2)
            if r:
                print(r.group(1)[2:])
                return


if __name__ == '__main__':
    main(sys.argv[1:])
