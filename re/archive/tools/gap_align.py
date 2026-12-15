"""Sequence alignment of one compiled function against the original (EnvSim / SH3Collisions
.text gap work): unlike sh3match --show (positional), this aligns normalized instructions with
difflib, so an inserted or missing block shows up as one hunk.

    python re/tools/gap_align.py TU.cpp SYMBOL_SUBSTRING ORIG_ADDR [ORIG_LEN] [--all] [--noreg] [--calls]

ORIG_LEN defaults to the distance to the next known function start (sh3match's known starts),
minus int3 padding.  Prints the hunks (ours on the left, the original on the right); --all
prints the equal runs too; --calls lists only the calls (ours with their relocation targets).  GAP_EXTRA_FLAGS (environment) appends cl flags for a scratch compile.  Numbers are folded to N; --noreg folds the general registers (not esp) to R too.
"""
import difflib
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import capstone  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')
REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i|ebp|bp)\b')
FOLD_REGS = False


def dis(data, base=0):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [(i.address, i.mnemonic, i.op_str) for i in md.disasm(bytes(data), base)]


def norm(ins):
    ops = NUM.sub('N', ins[2])
    if FOLD_REGS:
        ops = REG.sub('R', ops)
    return ins[1] + ' ' + ops


def main(argv):
    global FOLD_REGS
    show_all = '--all' in argv
    FOLD_REGS = '--noreg' in argv
    calls_only = '--calls' in argv
    argv = [a for a in argv if a not in ('--all', '--noreg', '--calls')]
    cpp, sym, addr = argv[0], argv[1], int(argv[2], 16)
    proj_dir, cfg = sh3match.find_build_json(cpp)
    if os.environ.get('GAP_EXTRA_FLAGS'):      # scratch experiments only (the live build.json is untouched)
        cfg = dict(cfg, flags=cfg.get('flags', '') + ' ' + os.environ['GAP_EXTRA_FLAGS'])
    img = Image(sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    if len(argv) > 3:
        olen = int(argv[3], 0)
    else:
        starts = sorted(sh3match.known_function_starts(cfg.get('image', 'sh3exe'), img))
        nxt = min(s for s in starts if s > addr)
        olen = nxt - addr
    orig = img.read(addr, olen)
    while orig and orig[-1] == 0xCC:
        orig = orig[:-1]
    work = sh3match.make_workdir('gapal')
    try:
        out = os.path.join(work, 'x.obj')
        sh3match.compile_tu(cpp, proj_dir, cfg, out, workdir=work)
        obj = CoffObject.load(out)
        funcs = [(n, s) for n, s in sh3match.compiled_functions(obj) if sym in n]
    finally:
        shutil.rmtree(work, ignore_errors=True)
    if len(funcs) != 1:
        print('symbol matches: %s' % [n for n, s in funcs])
        if not funcs:
            return 1
    name, sec = funcs[0]
    a = dis(sec.data)
    b = dis(orig)
    byidx = {sy.index: sy.name for sy in obj.symbols}
    rel = {r.offset: byidx.get(r.symidx, '?') for r in sec.relocs}
    sizes = {x[0]: (y[0] if y else len(sec.data)) - x[0] for x, y in zip(a, a[1:] + [None])}

    def tag(ins):
        names = [rel[o] for o in range(ins[0], ins[0] + sizes[ins[0]]) if o in rel]
        return ins[2] + ('  ; ' + ' '.join(names) if names else '')
    if calls_only:
        print('ours:')
        for x in a:
            if x[1] == 'call':
                print('  %04x %s' % (x[0], tag(x)))
        print('original:')
        for x in b:
            if x[1] == 'call':
                print('  %04x %s' % (x[0], x[2]))
        return 0
    print('%s: ours %d bytes, original %d bytes (%+d)' % (name, len(sec.data), len(orig), len(sec.data) - len(orig)))
    sm = difflib.SequenceMatcher(None, [norm(x) for x in a], [norm(x) for x in b], autojunk=False)
    eq = 0
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op == 'equal':
            eq += i2 - i1
            if not show_all:
                continue
        print('--- %s ours %d..%d  orig %d..%d' % (op, i1, i2, j1, j2))
        n = max(i2 - i1, j2 - j1)
        for k in range(n):
            l = a[i1 + k] if i1 + k < i2 else None
            r = b[j1 + k] if j1 + k < j2 else None
            ls = '%04x %-6s %s' % (l[0], l[1], tag(l)) if l else ''
            rs = '%04x %-6s %s' % (r[0], r[1], r[2]) if r else ''
            print('  %-50.50s | %s' % (ls, rs))
    print('equal instructions: %d of %d / %d' % (eq, len(a), len(b)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
