r"""fncmp5.py A.act B.act: compare every function of two of OUR SH3Controllers builds by their instruction stream
(image addresses, i.e. relocated operands and branch targets, masked): lists the functions whose code differs, so
that evidence recorded on build A carries over to B for every other function.  (P5; like kmsaa/fncmp.py.)"""
import re
import sys

import capstone
import pefile


def funcs(path):
    m = path[:-4] + '.map'
    out = []
    for line in open(m):
        p = line.split()
        if len(p) >= 4 and p[0].startswith('0001:') and re.match(r'^[0-9a-f]{8}$', p[2]) and p[3] == 'f':
            out.append((int(p[2], 16), p[1]))
    out.sort()
    return out


def stream(pe, base, va, end):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    img = pe.get_memory_mapped_image()
    s = []
    for ins in md.disasm(img[va - base:end - base], va):
        s.append(re.sub(r'0x1[0-9a-f]{7}', 'A', ins.mnemonic + ' ' + ins.op_str))
    return s


def table(path):
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    fs = funcs(path)
    out = {}
    for i, (va, name) in enumerate(fs):
        end = fs[i + 1][0] if i + 1 < len(fs) else va + 0x100
        if end == va:
            continue
        out[name] = stream(pe, base, va, min(end, va + 0x4000))
    return out


def main(a, b):
    ta, tb = table(a), table(b)
    common = sorted(set(ta) & set(tb))
    diff = [n for n in common if ta[n] != tb[n]]
    print('%d common functions, %d differ' % (len(common), len(diff)))
    for n in diff:
        print('  ' + n)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
