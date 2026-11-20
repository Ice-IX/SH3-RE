"""icf_compose_search.py [BEAM] [DEPTH] [SEED..] (env SEARCH_PREFIX, SEARCH_BASE, ICF_COMPOSE_ROOT): beam search over sets of promotions in compose's model.
Candidates: single links (<SEARCH_PREFIX>_*) that linked at the original image size.  Score = model flips of the
base groups + bad new groups + extra code.  Sets of score 0 are printed (verify with a real link).
SEARCH_BASE names the base run (default b6), SEARCH_PREFIX the singles (default s1); SEARCH_EXTRA (comma list)
keeps candidates whose single link is not at the original size.  Writes <root>/zero_sets_<prefix>.json.
Relinking experiment (sh3.exe set promotion)."""
import os, sys, json, glob, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icf_compose as C
import linkicf, icf_promote as I

ROOT = C.ROOT
beam = int(sys.argv[1]) if len(sys.argv) > 1 else 20
depth = int(sys.argv[2]) if len(sys.argv) > 2 else 6
seed = [s for s in sys.argv[3:]]
singles, ok = {}, []
PRE = os.environ.get('SEARCH_PREFIX', 's1')
for p in glob.glob(os.path.join(ROOT, PRE + '_*', 'summary.json')):
    d = json.load(open(p))
    m = d['extra'][0]
    # SEARCH_EXTRA (comma list): candidates kept although their single link is not at the original size (pb35:
    # MisContacts/MisUnits are +0x1000 alone, while PageMuseum + MisEvTrigObj + MisContacts links at the original size)
    if (d.get('diff') is not None and d.get('size_delta') == 0) or m in os.environ.get('SEARCH_EXTRA', '').split(','):
        singles[m] = os.path.dirname(p)
        ok.append(m)
ok.sort()
base = os.path.join(ROOT, os.environ.get('SEARCH_BASE', 'b6'))
bs, bo, ba = C.model_set(base, [], singles)
bfm = linkicf.fold(bs, aux=ba)
cache = {}


def score(S):
    """(bad + extra count, bad groups, extra code) of set S, cached."""
    k = frozenset(S)
    if k not in cache:
        bad, extra, fm, owner = C.evaluate(base, sorted(k), singles, bfm, bo)
        cache[k] = (len(bad) + len(extra), bad, extra)
    return cache[k]


t0 = time.time()
for m in ok:
    s = score([m])
    print('single %-40s %d %s' % (m, s[0], [x[:2] for x in s[1]] + [x[:2] for x in s[2]]))
sys.stdout.flush()
frontier = [frozenset(seed)] if seed else [frozenset()]
best = []
for d in range(depth):
    nxt = {}
    for S in frontier:
        for m in ok:
            if m in S:
                continue
            T = S | {m}
            if T in nxt:
                continue
            nxt[T] = score(T)[0]
    frontier = sorted(nxt, key=lambda T: (nxt[T], len(T)))[:beam]
    zero = [T for T in nxt if nxt[T] == 0]
    print('depth %d: %d sets, best %s, zero %d (%.0fs)' % (d + 1, len(nxt), [(nxt[T], sorted(x.split('_')[-1] for x in T)) for T in frontier[:5]], len(zero), time.time() - t0))
    for T in zero:
        print('  ZERO', ','.join(sorted(T)))
        best.append(T)
    sys.stdout.flush()
json.dump([sorted(T) for T in best], open(os.path.join(ROOT, 'zero_sets_%s.json' % PRE), 'w'), indent=1)
