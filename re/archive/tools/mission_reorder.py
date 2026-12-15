"""Reorder annotated function blocks of a TU and pad so that __LINE__ uses land on given lines.

Usage: mission_reorder.py <tu.cpp> <spec>
spec: comma list of addresses (hex, no 0x) giving the new order of the blocks; blocks not
listed keep their relative order after the listed ones.  Optional '=LINE' after an address
pads (with '//' lines before the block) so that the block's first __LINE__ line lands on LINE.
A block starts at its '// FUNCTION|STUB' line (plus directly preceding comment lines that
are not padding) and runs to the next block.  The prologue (before the first block) is kept.
Existing pure '//' padding lines are dropped.  Addresses after a '|' go last (in that
order), e.g. to keep STUB annotations from stealing functions in sh3match's greedy binding.
"""
import re
import sys

ANN = re.compile(r'^// (FUNCTION|STUB): SH3 0x([0-9a-fA-F]+)')


def main(argv):
    path, spec = argv[0], argv[1]
    lines = open(path, encoding='latin1').read().split('\n')
    lines = [l for l in lines if l.strip() != '//']
    idx = [i for i, l in enumerate(lines) if ANN.match(l)]
    pro = lines[:idx[0]]
    blocks = {}
    order = []
    for k, i in enumerate(idx):
        j = idx[k + 1] if k + 1 < len(idx) else len(lines)
        a = int(ANN.match(lines[i]).group(2), 16)
        blocks[a] = lines[i:j]
        order.append(a)
    want = []
    targets = {}
    tail = []
    if '|' in spec:
        spec, tailspec = spec.split('|')
        tail = [int(x, 16) for x in tailspec.split(',') if x]
    for item in spec.split(','):
        if not item:
            continue
        if '=' in item:
            a, ln = item.split('=')
            targets[int(a, 16)] = int(ln)
        else:
            a = item
        want.append(int(a, 16))
    rest = [a for a in order if a not in want and a not in tail]
    out = list(pro)
    for a in want + rest + tail:
        b = blocks[a]
        if a in targets:
            off = next(i for i, l in enumerate(b) if '__LINE__' in l)
            cur = len(out) + 1 + off
            pad = targets[a] - cur
            if pad < 0:
                raise SystemExit('block %x cannot reach line %d (would be %d)' % (a, targets[a], cur))
            out += ['//'] * pad
        out += b
    open(path, 'w', encoding='latin1').write('\n'.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
