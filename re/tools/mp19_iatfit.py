"""Multiplayer.act (nineteenth pass): es_iatfit with a fixed number of phantoms per DLL.

Tests whether the original IAT order is as consistent with the <string> locale COMDATs (52 MSVCP71 + 4 MSVCR71
phantoms: what StdAfx.obj's <string> instantiations import) as with the hybrid's fitted phantom model.

Usage: python re/tools/mp19_iatfit.py IMAGE N DLL=k [DLL=k ..] [--seed s] [--iters n]
  N phantoms in all; each DLL=k fixes k of them in that DLL's run, the others are free (annealed over every DLL).
"""
import json
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from es_iatfit import load_sequence, image_iat, predict, cost, runs  # noqa: E402


def main(argv):
    image, n = argv[0], int(argv[1])
    fixed = {}
    seed, iters = 1, 20000
    k = 2
    while k < len(argv):
        a = argv[k]
        if a == '--seed':
            seed = int(argv[k + 1]); k += 2; continue
        if a == '--iters':
            iters = int(argv[k + 1]); k += 2; continue
        d, c = a.split('=')
        fixed[d] = int(c)
        k += 1
    seq = load_sequence(image)
    ref = image_iat(image)
    r = runs(seq)
    rnd = random.Random(seed)
    dlls = list(r)
    kinds = []
    for d, c in fixed.items():
        kinds += [d] * c
    kinds += [None] * (n - len(kinds))

    def place(kind):
        d = kind or rnd.choice(dlls)
        lo, hi = r[d]
        return (rnd.randint(lo, hi), d)
    cur = [place(x) for x in kinds]
    cc = cost(predict(seq, cur), ref)
    best, bc = list(cur), cc
    for it in range(iters):
        t = 0.5 * (1 - it / iters) + 0.01
        i = rnd.randrange(n)
        new = list(cur)
        new[i] = place(kinds[i])
        c = cost(predict(seq, new), ref)
        if c <= cc or rnd.random() < pow(2.718, (cc - c) / t):
            cur, cc = new, c
            if c < bc:
                best, bc = list(new), c
    cnt = {}
    for g, d in best:
        cnt[d] = cnt.get(d, 0) + 1
    print('mismatches %d' % bc, cnt)
    print(json.dumps(sorted(best)))


if __name__ == '__main__':
    main(sys.argv[1:])
