"""LipsSync.act helper: search statement orders of a block for a byte match.

Usage: python ls_perm.py <TU.cpp> <addr-hex> <symbol-substring> <block.txt> [--pairs]
block.txt holds the exact lines of the block in the TU (one statement per line).  Tries every
single-statement move (and with --pairs, every pair of moves) and prints the orders with the
fewest differing bytes (ls_try.direct).  The TU is restored afterwards.
"""
import itertools
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ls_try  # noqa: E402


def score(tu, src, old, lines, addr, sub):
    open(tu, 'w', encoding='latin1').write(src.replace(old, '\n'.join(lines), 1))
    r = ls_try.direct(tu, addr, sub)
    try:
        return int(r.split(':')[-1].split()[0]), r
    except ValueError:
        return 10 ** 6, r


def main(argv):
    tu, addr, sub, blk = argv[:4]
    pairs = '--pairs' in argv
    old = open(blk, encoding='latin1').read().rstrip('\n')
    lines = old.split('\n')
    src = open(tu, encoding='latin1').read()
    if old not in src:
        raise SystemExit('block not found')
    seen = {}
    best = []
    try:
        def variants(base):
            n = len(base)
            for i in range(n):
                for j in range(n):
                    if i != j:
                        l = list(base)
                        x = l.pop(i)
                        l.insert(j, x)
                        yield tuple(l)
        cands = list(variants(tuple(lines)))
        if pairs:
            more = []
            for c in cands:
                more.extend(variants(c))
            cands = cands + more
        for c in cands:
            if c in seen:
                continue
            s, r = score(tu, src, old, list(c), addr, sub)
            seen[c] = s
            best.append((s, c))
            if s == 0:
                print('MATCH:')
                print('\n'.join(c))
                break
        best.sort()
        for s, c in best[:3]:
            print('---', s)
            print('\n'.join(c))
    finally:
        open(tu, 'w', encoding='latin1').write(src)


if __name__ == '__main__':
    main(sys.argv[1:])
