r"""Annealing over the phantoms that have no object evidence (docs/sh3exe-link.md "IAT: three
fitted phantoms").

The layout's object-evidenced phantoms (members PageNetSession and PageComMain in
layouts/sh3exe_phantoms.json) and atls' realloc stay fixed; K free phantoms (gap, DLL allowed at that
gap) are placed by simulated annealing in phantomfit's model, scored by mismatched IAT slots.

    python iat_free_search.py BUILD [K=3] [SEED=2] [SECONDS=300]   # BUILD 3 2 600 finds the fit set

BUILD is a default relink directory (its link.log gives each phantom's DLL).  `BUILD 3 2 600` finds
the zero-cost set of layouts/sh3exe_phantoms_fit.json after about 2 minutes (the schedule depends on SECONDS); other seeds stop
at a 30-slot local optimum (an early Kernel, the same StateMachine, a round-3 KERNEL32).
"""
import math
import os
import random
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iat_phantom_search as S  # noqa: E402
import phantomfit as PF  # noqa: E402

EVIDENCED = ('PageNetSession', 'PageComMain')


def main(argv):
    build = argv[0]
    k = int(argv[1]) if len(argv) > 1 else 3
    seed = int(argv[2]) if len(argv) > 2 else 2
    secs = float(argv[3]) if len(argv) > 3 else 300.0
    layout = S.current(build)
    fixed = [(g, d) for g, d, w in layout if any(e in w for e in EVIDENCED)]
    free = [(g, d) for g, d, w in layout if not any(e in w for e in EVIDENCED)]
    ref = PF.image_iat(PF.IMAGE)
    n = len(PF.sequence()) + 1
    labels = [PF.allowed_labels(g) for g in range(n)]

    def cost(p):
        return sum(PF.mismatches(PF.predict(fixed + p), ref).values())
    rnd = random.Random(seed)
    cur = (free + [(rnd.randrange(n), None) for _ in range(k)])[:k]
    cur = [(g, d if d else rnd.choice(labels[g])) for g, d in cur]
    c = cost(cur)
    best = (c, sorted(cur))
    print('fixed %d, start %s: %d slots' % (len(fixed), sorted(cur), c), flush=True)
    t0 = time.time()
    while time.time() - t0 < secs and best[0] > 0:
        temp = 4.0 * (1 - (time.time() - t0) / secs) + 0.1
        new = list(cur)
        i = rnd.randrange(k)
        g = rnd.randrange(n) if rnd.random() < 0.6 else min(n - 1, max(0, new[i][0] + rnd.randint(-5, 5)))
        new[i] = (g, rnd.choice(labels[g]))
        c2 = cost(new)
        if c2 <= c or rnd.random() < math.exp((c - c2) / temp):
            cur, c = new, c2
            if c < best[0]:
                best = (c, sorted(cur))
                print('%.0fs: %d slots %s' % (time.time() - t0, c, best[1]), flush=True)
    print('best: %d slots %s' % best)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
