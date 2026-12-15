"""Side-by-side: a compiled function (by symbol substring) vs the original at an address.

Usage: python fm_show.py TU.cpp SYMBOL_SUBSTRING ADDR
Compiles TU.cpp with its build.json (like sh3match) and prints both disassemblies.
"""
import os
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as sm  # noqa: E402
from coff import CoffObject  # noqa: E402
from fm_dis import FM  # noqa: E402


def main(argv):
    cpp, sub, addr = argv[0], argv[1], int(argv[2], 16)
    proj, cfg = sm.find_build_json(cpp)
    obj = os.path.join(os.environ.get('TEMP', '.'), 'fm_show.obj')
    sm.compile_tu(cpp, proj, cfg, obj)
    o = CoffObject.load(obj)
    data = None
    for sec in o.sections:
        for s in o.symbols:
            if s.secnum == sec.index and sub in s.name and s.value == 0 and (sec.chars & 0x20):
                data = bytes(sec.data)
                print('compiled:', s.name)
                break
        if data:
            break
    fm = FM()
    st = fm.starts()
    hi = min(x for x in st + [fm.thi] if x > addr)
    orig = fm.rd(addr, hi - addr).rstrip(b'\xcc')
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    L = ['%04x %-18s %s %s' % (i.address, i.bytes.hex()[:18], i.mnemonic, i.op_str) for i in md.disasm(data, 0)]
    R = ['%04x %-18s %s %s' % (i.address, i.bytes.hex()[:18], i.mnemonic, i.op_str) for i in md.disasm(orig, 0)]
    for k in range(max(len(L), len(R))):
        l = L[k] if k < len(L) else ''
        r = R[k] if k < len(R) else ''
        mark = '  ' if l[5:].split(' ')[0:1] == r[5:].split(' ')[0:1] else '!='
        print('%-62s %s %s' % (l[:62], mark, r[:62]))
    print('sizes: compiled %d, original %d' % (len(data), len(orig)))


if __name__ == '__main__':
    main(sys.argv[1:])
