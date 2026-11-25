"""constcmp.py NEW [ADDR...]: the float / double constants of each P10 function on both sides compared as
multisets: immediates stored to memory that look like floats, and the 4 / 8 bytes behind every x87 memory
operand that lies in read-only data (the __real@ constants).  A constant one ulp off (15.44998f for the
original's 0x4177331f) changes results only in the last bits, which the emulation can miss (P10).
Default ADDRs: every non-MATCH function of the P10 TUs in the private reports (P10_PROGRESS)."""
import collections
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402
import capstone  # noqa: E402

TUS = ('AIAirplane', 'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'SimMessages', 'SimNet',
       'SimNetEx')


def consts(side, va, md):
    end = side.extent(va)
    code = side.pe.read(va, end - va)
    out = collections.Counter()
    for ins in md.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        ops = ins.op_str
        if ins.mnemonic.startswith('f') and 'ptr [0x' in ops:
            a = int(ops.split('ptr [0x', 1)[1].split(']', 1)[0], 16)
            n = 8 if 'qword' in ops else 4 if 'dword' in ops else 0
            if n and side.pe.is_readonly(a) if hasattr(side.pe, 'is_readonly') else n:
                try:
                    b = side.pe.read(a, n)
                except Exception:
                    continue
                out[('d' if n == 8 else 'f', b.hex())] += 1
        elif ins.mnemonic == 'mov' and ops.startswith('dword ptr [') and ', 0x' in ops:
            v = int(ops.rsplit(', 0x', 1)[1], 16)
            if 0x30000000 <= v < 0x50000000 or 0xb0000000 <= v < 0xd0000000:
                f = struct.unpack('<f', struct.pack('<I', v))[0]
                if f != 0 and 1e-6 < abs(f) < 1e9 and not (0x10000000 <= v < 0x10100000):
                    out[('i', '%08x' % v)] += 1
    return out


def main(argv):
    new = argv[0]
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10cc_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        funcs = {}
        for p, rep in progress.select_reports('sh3sim'):
            if not any(p.endswith(t + '.ltcg.json') or ('\\' + t + '.' in p) or ('/' + t + '.' in p) for t in TUS):
                continue
            for f in rep['functions']:
                if f['status'] != 'MATCH' and f.get('symbol'):
                    funcs[f['address']] = f['symbol']
        want = argv[1:] or sorted(funcs)
        bad = 0
        for a in want:
            sym = funcs.get(a)
            if not sym or sym not in n.by_name:
                continue
            co = consts(o, int(a, 16), md)
            cn = consts(n, n.by_name[sym], md)
            ko, kn = set(co), set(cn)
            if ko - kn or kn - ko:
                bad += 1
                print('%s %s\n   original only %s\n   ours only     %s' % (a, sym[:70], sorted(ko - kn), sorted(kn - ko)))
        print('%d functions, %d with differing constant sets' % (len(want), bad))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
