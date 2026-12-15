"""StateMachineCtl.act / EffectManagers.act helper: compile a TU and compare one function (by
symbol substring) with the original at an address, side by side (relocated fields masked).

Usage: python sm_cmp.py <TU.cpp> <symbol-substring> <addr> [--image NAME]
"""
import os
import sys

import capstone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sm_order  # noqa: E402
import sh3match  # noqa: E402
import sm_dis  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    image = 'StateMachineCtl'
    if '--image' in argv:
        i = argv.index('--image')
        image = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    cpp, sub, addr = argv[0], argv[1], int(argv[2], 16)
    import json
    import tempfile
    proj = os.path.dirname(os.path.abspath(cpp))
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    out = os.path.join(tempfile.mkdtemp(prefix='smcmp_'), 'tu.obj')
    sh3match.compile_tu(os.path.abspath(cpp), proj, cfg, out)
    obj = CoffObject.load(out)
    cands = [(n, s) for n, s in sh3match.compiled_functions(obj) if sub in n]
    if not cands:
        raise SystemExit('no symbol matching ' + sub)
    name, sec = cands[0]
    ours = bytearray(sec.data)
    for r in getattr(sec, 'relocs', []) or []:
        off = r.offset if hasattr(r, 'offset') else r[0]
        ours[off:off + 4] = b'\0\0\0\0'
    pe, mm, names, starts, lo, hi = sm_dis.load(image)
    theirs = mm[addr - 0x10000000:addr - 0x10000000 + len(ours) + 64]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    a = [(i.address, i.bytes.hex(), i.mnemonic + ' ' + i.op_str) for i in md.disasm(bytes(ours), 0)]
    b = [(i.address, i.bytes.hex(), i.mnemonic + ' ' + i.op_str) for i in md.disasm(bytes(theirs), 0)][:len(a) + 4]
    print(name, 'ours %x bytes' % len(ours))
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else (0, '', '')
        y = b[i] if i < len(b) else (0, '', '')
        mark = '  ' if x[2].split(' ')[0] == y[2].split(' ')[0] and len(x[1]) == len(y[1]) else '!='
        print('%04x %-30s %s %04x %s' % (x[0], x[2][:30], mark, y[0], y[2][:40]))


if __name__ == '__main__':
    main(sys.argv[1:])
