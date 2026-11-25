"""c9lib.py: the case registry of cases9.py (P9) and the helpers the generators share."""
import itertools

CASES = {}
NOTES = {}


def case(*addrs, note=None):
    def deco(fn):
        for a in addrs:
            CASES[a] = fn
            if note:
                NOTES[a] = note
        return fn
    return deco


def product(**kw):
    keys = list(kw)
    for vals in itertools.product(*(kw[k] for k in keys)):
        yield dict(zip(keys, vals))


def ofat(bases, **values):
    """One factor at a time: every base dict, then each base with one key set to each of its other values
    (deduplicated, in order).  Covers every value of every factor without the full product."""
    seen = set()
    for b in bases:
        cands = [dict(b)]
        for k, vs in values.items():
            for v in vs:
                d = dict(b)
                d[k] = v
                cands.append(d)
        for d in cands:
            key = tuple(sorted(d.items()))
            if key not in seen:
                seen.add(key)
                yield d


def generic(n=3, **kw):
    def g():
        for i in range(n):
            d = dict(kw)
            d['seed'] = i + 1
            yield ('generic seed %d' % (i + 1), d)
    return g
