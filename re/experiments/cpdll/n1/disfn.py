r"""disfn.py OUT SYMBOL [N]: disassemble N bytes (default 0x80) of a map symbol of a build_cp.py output (N1's
side-by-side review of the new calls: InterfaceStartup, CP_GetInterface, the U-tanker torpedo lookup)."""
import os
import sys

import capstone

sys.path.insert(0, r'E:\SH3\re\tools')
import build_cp  # noqa: E402
import check_cp_compat  # noqa: E402


def main(out, sym, n=0x80):
    m = build_cp.read_map(os.path.join(out, 'sh3.map'))
    names = {}
    for k, (v, _) in m.items():
        names.setdefault(v, k)
    img = check_cp_compat.Image(os.path.join(out, 'sh3.exe'))
    va = m[sym][0]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for i in md.disasm(img.read(va, n), va):
        t = ''
        for tok in i.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
            if tok.startswith('0x') and int(tok, 16) in names:
                t = '  ; ' + names[int(tok, 16)]
        print('%08x  %-8s %s%s' % (i.address, i.mnemonic, i.op_str, t))
        if i.mnemonic == 'ret' and stop:
            break


if __name__ == '__main__':
    stop = len(sys.argv) <= 3                          # with N: the whole range (functions with early returns)
    main(sys.argv[1], sys.argv[2], int(sys.argv[3], 0) if len(sys.argv) > 3 else 0x80)
