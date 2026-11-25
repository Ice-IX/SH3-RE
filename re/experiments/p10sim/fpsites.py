"""fpsites.py FUNC --new OUR.act: every x87 compare of FUNC on both sides, in address order, with the compare
instruction, its operand (a constant BY ITS BYTES: the float / double at the address, never a report name), the
last fld before it, the status-word test and the jump: the aid for locating the NaN-path differences that
fpforms.py flags (P10)."""
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import capstone  # noqa: E402


def operand(side, ins):
    m = re.search(r'(dword|qword) ptr \[0x([0-9a-f]+)\]', ins.op_str)
    if m:
        a = int(m.group(2), 16)
        b = side.pe.read(a, 8) or b''
        if m.group(1) == 'dword' and len(b) >= 4:
            return 'const %r' % struct.unpack('<f', b[:4])[0]
        if len(b) == 8:
            return 'const %r (double)' % struct.unpack('<d', b)[0]
    return ins.op_str


def sites(side, va):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    end = side.extent(va)
    ins = list(md.disasm(side.pe.read(va, end - va) or b'', va))
    out = []
    for i, x in enumerate(ins):
        if x.mnemonic != 'fnstsw':
            continue
        c = next((y for y in reversed(ins[max(0, i - 4):i]) if y.mnemonic.startswith(('fcom', 'fucom'))), None)
        ld = next((y for y in reversed(ins[max(0, i - 8):i]) if y.mnemonic.startswith('fld')), None)
        t = next((y for y in ins[i + 1:i + 4] if y.mnemonic in ('test', 'sahf', 'and')), None)
        j = next((y for y in ins[i + 1:i + 6] if y.mnemonic.startswith('j')), None)
        out.append('+0x%03x %-7s %-30s | last fld %-26s | %s %s' % (
            x.address - va, c.mnemonic if c else '?', operand(side, c) if c else '',
            operand(side, ld) if ld else '-', t.op_str if t else '?', j.mnemonic if j else '?'))
    return out


def main(argv):
    i = argv.index('--new')
    new = argv[i + 1]
    funcs = argv[:i] + argv[i + 2:]
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        for f in funcs:
            ova, nva, sym, st = E.find_function(f, o, n, 'sh3sim')
            print('=== %s' % sym)
            for tag, s, va in (('original', o, ova), ('ours', n, nva)):
                print('--- ' + tag)
                for line in sites(s, va):
                    print('  ' + line)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
