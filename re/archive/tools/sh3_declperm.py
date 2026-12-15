"""Try permutations of a block of local declarations and print the resulting frame order
(worker AA).

Usage: sh3_declperm.py <TU.cpp> <symbol-substring> <decls.txt> [max] [target]
decls.txt: the exact declaration lines (one per line) as they appear, contiguous, in the TU.
Each permutation (all, or `max` random ones) is written into the TU, compiled with
sh3_frame.py, and the order of the declared names by frame offset is printed.  With
target (comma-separated names in ascending offset order), stops at the first match.
The TU is restored afterwards.
"""
import itertools
import os
import random
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = re.compile(r'(\w+)\s*(\[[^\]]*\])*\s*;')


def frame(cpp, sym):
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_frame.py'), cpp, sym, 'this=0'],
                       capture_output=True, text=True)
    out = {}
    for ln in r.stdout.splitlines():
        p = ln.split()
        if len(p) == 2:
            out[p[1]] = int(p[0], 16)
    return out


def main(argv):
    cpp, sym, dfile = argv[:3]
    mx = int(argv[3]) if len(argv) > 3 else 0
    target = argv[4].split(',') if len(argv) > 4 else None
    lines = [l for l in open(dfile).read().split('\n') if l.strip()]
    block = '\n'.join(lines) + '\n'
    names = [NAME.search(l).group(1) for l in lines]
    orig = open(cpp, encoding='latin1').read()
    assert orig.count(block) == 1, 'decl block must occur exactly once'
    perms = list(itertools.permutations(range(len(lines)))) if not mx else \
        [tuple(random.sample(range(len(lines)), len(lines))) for _ in range(mx)]
    try:
        for perm in perms:
            text = '\n'.join(lines[i] for i in perm) + '\n'
            with open(cpp, 'w', encoding='latin1') as f:
                f.write(orig.replace(block, text))
            fr = frame(cpp, sym)
            order = sorted((n for n in names if n in fr), key=lambda n: fr[n])
            print(' '.join(names[i] for i in perm), '->', ' '.join(order))
            sys.stdout.flush()
            if target and order == target:
                print('FOUND')
                break
    finally:
        with open(cpp, 'w', encoding='latin1') as f:
            f.write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
