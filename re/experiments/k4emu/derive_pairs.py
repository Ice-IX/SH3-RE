r"""derive_pairs.py --new OUT\Kernel.dll [--write]: re-derive pairs.txt (the OTLENG_dx TU statics, original
address -> ours) for the current build.

Every OTLENG_dx / TEXMGR_dx function of the reports is disassembled on both sides (the original from a temporary
copy, ours from the link map), the two instruction lists are aligned (difflib over the mnemonic and the
operands with numbers masked), and the .data/.bss addresses of aligned instructions (displacements and
immediates) are paired.  Each original address of pairs.txt gets the our-side address with the most votes
(no majority: the old pair is kept when it has votes) and the vote table is printed.  The votes are a guide
only: neighbouring statics swapped in the alignment give ties (the stencil ref/mask pair did), which must be
settled by reading the users side by side.  --write rewrites pairs.txt with the same comments and order.
(kfinal, 2026-11-20: K4's own late StencilRef/StencilMaskR declaration swap had moved two of the pairs.)
"""
import argparse
import collections
import difflib
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import build_kernel  # noqa: E402
import emucheck as E  # noqa: E402

LO, HI = 0x10056000, 0x10080000
NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')


def norm(ins):
    return ins.mnemonic + ' ' + NUM.sub('#', ins.op_str)


def addrs(ins):
    out = []
    for op in ins.operands:
        if op.type == 3 and op.mem.base == 0 and op.mem.index == 0:   # [disp]
            out.append(op.mem.disp & 0xffffffff)
        elif op.type == 3:
            out.append(op.mem.disp & 0xffffffff)
        elif op.type == 2:
            out.append(op.imm & 0xffffffff)
    return [a for a in out if LO <= a < HI]


def dis(side, va, end):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    return list(md.disasm(side.pe.read(va, end - va) or b'', va))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--new', required=True)
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--addr', default=None, help='only print the votes for these original addresses (comma list)')
    a = ap.parse_args(argv)
    import check_dll
    tmp = tempfile.mkdtemp(prefix='k4pairs_')
    try:
        copy = os.path.join(tmp, 'Kernel.dll')
        shutil.copyfile(build_kernel.RECIPES['kernel']['original'], copy)
        orig = E.Side('original', copy, image='kernel')
        new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
        votes = collections.defaultdict(collections.Counter)
        for p, rep in check_dll.select_reports('kernel'):
            if 'OTLENG' not in p and 'TEXMGR' not in p:
                continue
            for f in rep['functions']:
                ova = int(f['address'], 16)
                names = [f.get('symbol')] + list(f.get('aliases') or [])
                nva = next((new.by_name[n] for n in names if n and n in new.by_name), None)
                if nva is None:
                    continue
                A, B = dis(orig, ova, orig.extent(ova)), dis(new, nva, new.extent(nva))
                sm = difflib.SequenceMatcher(None, [norm(x) for x in A], [norm(x) for x in B], autojunk=False)
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    if tag != 'equal':
                        continue
                    for x, y in zip(A[i1:i2], B[j1:j2]):
                        for u, v in zip(addrs(x), addrs(y)):
                            votes[u][v] += 1
        if a.addr:
            for o in (int(x, 16) for x in a.addr.split(',')):
                c = votes.get(o) or {}
                print('%08x: %s' % (o, ' '.join('%08x:%d' % kv for kv in collections.Counter(c).most_common(4))
                                    or 'no votes'))
            return
        path = os.path.join(HERE, 'pairs.txt')
        lines = open(path, newline='').read().splitlines(keepends=True)
        out = []
        for ln in lines:
            m = re.match(r'([0-9a-fA-F]{8})=([0-9a-fA-F]{8})(\s*)$', ln)
            if not m:
                out.append(ln)
                continue
            o, old = int(m.group(1), 16), int(m.group(2), 16)
            c = votes.get(o)
            if c:
                best, n = c.most_common(1)[0]
                tot = sum(c.values())
                if n * 2 <= tot and old in c:      # no majority: keep the old pair if it has votes
                    best, n = old, c[old]
                print('%08x: old %08x -> %08x (%d of %d votes)%s  %s' % (o, old, best, n, tot,
                      '' if best == old else '  CHANGED',
                      ' '.join('%08x:%d' % kv for kv in c.most_common(4))))
                out.append('%08x=%08x%s' % (o, best, m.group(3)))
            else:
                print('%08x: old %08x, no votes (kept)' % (o, old))
                out.append(ln)
        if a.write:
            with open(path, 'w', newline='') as f:
                f.write(''.join(out))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
