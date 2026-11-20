r"""SH3Sim.act: align our listing of one function against the original's (from a saved
tools/sim17_show.py output) with difflib and print only the blocks that differ, so inserted or
missing code stands out from register renames.  Instructions are compared by mnemonic and operand
shape: stack offsets, absolute addresses and call/jump targets are masked; with --regs registers
are masked too.

Usage: python re/tools/sim18_align.py SHOW.txt ADDR [--regs] [--ctx N] [--drift]
(--drift: only the block headers with our offset minus the original's)
"""
import difflib
import re
import sys


def parse(path, addr):
    """Our and the original's listing lines of the function at addr from a saved --show output."""
    left, right, on = [], [], False
    for line in open(path, encoding='utf-8', errors='replace'):
        m = re.match(r'^(DIFF|STUB|MATCH|MISSING|CONST)\s+([0-9a-f]{8})', line)
        if m:
            on = m.group(2) == addr.lower().replace('0x', '')
            continue
        if not on or not line.startswith('    '):
            continue
        body = line.rstrip('\n')
        a, b = body[4:62], body[66:]
        if re.match(r'[0-9a-f]{4} ', a):
            left.append(a)
        if re.match(r'[0-9a-f]{4} ', b):
            right.append(b)
    return left, right


REG = r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?bp|st\(\d\))\b'


def norm(ins, regs):
    t = ins[26:].strip() if len(ins) > 26 else ''
    t = re.sub(r'\[esp \+ 0x[0-9a-f]+\]', '[esp+N]', t)
    t = re.sub(r'0x1[0-9a-f]{7}', 'ADDR', t)
    t = re.sub(r'^(call|j\w+) 0x[0-9a-f]+', r'\1 T', t)
    if regs:
        t = re.sub(REG, 'R', t)
    return t


def main(argv):
    path, addr = argv[0], argv[1]
    regs = '--regs' in argv
    ctx = int(argv[argv.index('--ctx') + 1]) if '--ctx' in argv else 1
    left, right = parse(path, addr)
    a = [norm(x, regs) for x in left]
    b = [norm(x, regs) for x in right]
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    print('ours %d instructions, original %d, ratio %.2f' % (len(a), len(b), sm.ratio()))
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        lo_i, lo_j = max(0, i1 - ctx), max(0, j1 - ctx)
        drift = (int(left[i1][:4], 16) - int(right[j1][:4], 16)) if i1 < len(left) and j1 < len(right) else 0
        print('--- %s ours %d..%d orig %d..%d  drift %+d' % (tag, i1, i2, j1, j2, drift))
        if '--drift' in argv:
            continue
        for k in range(lo_i, min(len(left), i2 + ctx)):
            print('  < ' + left[k])
        for k in range(lo_j, min(len(right), j2 + ctx)):
            print('  > ' + right[k])


if __name__ == '__main__':
    main(sys.argv[1:])
