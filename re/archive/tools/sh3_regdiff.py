"""Structural diff of one compiled function against the original (worker J).

Registers, relocated fields (literal/global/import addresses) and branch targets are
normalized, then the two instruction streams are aligned with difflib, so that
register-allocation differences are separated from real code-shape differences.

Usage: sh3_regdiff.py <TU.cpp> <symbol-substring> <addr> [--regs] [--nostack] [--ctx N]
  --regs     keep register names (only addresses are normalized)
  --nostack  also normalize [esp + N] offsets
"""
import difflib
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p)\b')
HEX = re.compile(r'0x[0-9a-f]+')
NUMTOK = re.compile(r'(?<![\w*])(0x[0-9a-f]+|\d+)\b(?!\s*\*)')
ESP = re.compile(r'\[esp \+ 0x[0-9a-f]+\]')


def norm(ins, keep_regs, nostack, relocs=None):
    """Normalised text of one instruction: direct branch targets -> 'T'; numbers in relocated
    fields (ours, relocs given) or addresses >= 0x400000 (original) -> 'A'; [esp + N] -> S with
    nostack; registers -> 'R' unless keep_regs."""
    m, op = ins.mnemonic, ins.op_str
    if m.startswith('j') or m == 'call':
        if 'ptr' not in op and not REG.fullmatch(op):
            op = 'T'
    if relocs is not None:
        if any(o in relocs for o in range(ins.address, ins.address + ins.size)):
            # an obj field with a relocation reads 0: make "[eax*4]" look like "[eax*4 + A]"
            if '[' in op:
                inner = op[op.index('[') + 1:op.index(']')]
                if not NUMTOK.search(inner):
                    op = op.replace(']', ' + 0]')
            op = NUMTOK.sub('A', op)
    else:
        op = HEX.sub(lambda h: h.group(0) if int(h.group(0), 16) < 0x400000 else 'A', op)
    if nostack:
        op = ESP.sub('[esp + S]', op)
    if not keep_regs:
        op = REG.sub('R', op)
    return '%s %s' % (m, op)


def main(argv):
    keep = '--regs' in argv
    nostack = '--nostack' in argv
    argv = [a for a in argv if a not in ('--regs', '--nostack')]
    ctx = 3
    if '--ctx' in argv:
        k = argv.index('--ctx')
        ctx = int(argv[k + 1])
        del argv[k:k + 2]
    cpp, sym, addr = argv[0], argv[1], int(argv[2], 16)
    import capstone
    proj_dir, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3_regdiff_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    cands = [(n, s) for n, s in sh3match.compiled_functions(obj) if sym in n]
    if not cands:
        print('no function matching', sym)
        return 1
    name, sec = cands[0]
    data = bytes(sec.data)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig = img.read(addr, len(data) + 0x400)
    L = list(md.disasm(data, 0))
    R = []
    for i in md.disasm(orig, 0):
        R.append(i)
        if i.mnemonic == 'ret' and i.address + i.size >= len(data) - 0x60:
            break
    rel = set()
    for r in sec.relocs:
        rel.update(range(r.offset, r.offset + 4))
    ln = [norm(i, keep, nostack, rel) for i in L]
    rn = [norm(i, keep, nostack) for i in R]
    sm = difflib.SequenceMatcher(None, ln, rn, autojunk=False)
    same = sum(b.size for b in sm.get_matching_blocks())
    print('%s: %d vs %d instructions, %d aligned (%.1f%%)' % (name, len(L), len(R), same,
                                                            100.0 * same / max(len(L), len(R))))
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        print('---- %s mine %04x..  orig %04x..' % (tag, L[i1].address if i1 < len(L) else 0,
                                                    R[j1].address if j1 < len(R) else 0))
        for k in range(max(0, i1 - ctx), i1):
            print('   = %04x %s %s' % (L[k].address, L[k].mnemonic, L[k].op_str))
        for k in range(i1, i2):
            print('   < %04x %s %s' % (L[k].address, L[k].mnemonic, L[k].op_str))
        for k in range(j1, j2):
            print('   > %04x %s %s' % (R[k].address, R[k].mnemonic, R[k].op_str))
    try:
        os.remove(out_obj)
    except OSError:
        pass
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
