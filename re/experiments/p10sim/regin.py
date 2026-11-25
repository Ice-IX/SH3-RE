"""regin.py NEW FUNC... : the register inputs of a function on both sides (registers read before they are
written, linear scan from the entry over the first 60 instructions, callee-saved pushes ignored) and the `ret n`
pop counts, to spot LTCG custom conventions that differ between the original and our link (P10, ec.py
--regmap).  A rough aid: the evidence runs decide."""
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import capstone  # noqa: E402
from capstone import x86_const as X  # noqa: E402

REGS = {'eax': 'eax', 'ax': 'eax', 'al': 'eax', 'ah': 'eax', 'ecx': 'ecx', 'cx': 'ecx', 'cl': 'ecx', 'ch': 'ecx',
        'edx': 'edx', 'dx': 'edx', 'dl': 'edx', 'dh': 'edx', 'ebx': 'ebx', 'bx': 'ebx', 'bl': 'ebx', 'bh': 'ebx',
        'esi': 'esi', 'si': 'esi', 'edi': 'edi', 'di': 'edi', 'ebp': 'ebp', 'bp': 'ebp'}


def inputs(side, va):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    end = side.extent(va)
    code = side.pe.read(va, end - va) or b''
    written, read, rets = set(), [], set()
    n = 0
    for ins in md.disasm(code, va):
        if ins.mnemonic == 'ret':
            rets.add(int(ins.op_str, 0) if ins.op_str else 0)
            continue
        n += 1
        if n > 60:
            continue
        if ins.mnemonic == 'push' and ins.op_str in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp'):
            continue        # (callee-saved pushes, and `push ecx` as a stack slot)
        r, w = ins.regs_access()
        if ins.mnemonic == 'xor' and len(ins.operands) == 2 and ins.op_str.split(', ')[0] == ins.op_str.split(', ')[-1]:
            r = []
        for x in r:
            nm = REGS.get(ins.reg_name(x))
            if nm and nm not in written and nm not in read:
                read.append(nm)
        for x in w:
            nm = REGS.get(ins.reg_name(x))
            if nm:
                written.add(nm)
        if ins.mnemonic == 'call':
            written.update(('eax', 'ecx', 'edx'))
    return read, sorted(rets)


def main(argv):
    new_path = argv[0]
    import dll_recipes
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10ri_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        for f in argv[1:]:
            ova, nva, sym, st = E.find_function(f, orig, new, 'sh3sim')
            if ova is None:
                print('%s: not found (original None, new %s)' % (f, nva))
                continue
            a = inputs(orig, ova)
            b = inputs(new, nva) if nva else ([], [])
            flag = '' if a == b else '   <-- differs'
            print('%s %s\n    original %s ret %s | new %s ret %s%s' % (
                '%08x' % ova, sym, ','.join(a[0]), a[1], ','.join(b[0]), b[1], flag))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
