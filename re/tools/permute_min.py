r"""permute_min.py ADDR [--jobs N] [--slack S] [--best FILE]: minimise a permute.py result to the hunks that matter.

(--best: body file to minimise instead of the result's best.cpp.txt.  The result directory is
PERMUTE_SCRATCH\results\<addr>, PERMUTE_SCRATCH defaulting to E:\SH3\build\permute as in permute.py.)

The pretty-printed original body and the best body (E:\SH3\build\permute\results\<addr>\best.cpp.txt) are diffed
line-wise; each hunk is a unit.  A candidate body is the original with a subset of hunks applied, compiled in place of
the function (lines after the body resynchronised with `#line`).  Greedy delta debugging: pass 1 drops every hunk whose
removal alone keeps the score within --slack of the best, re-verifying the combined set; pass 2 tries pairs of the
remaining hunks (a temporary's declaration and its use).  Prints the minimal diff and writes min.txt next to the
result.  Uses at most --jobs (<= 4) parallel compiles: pause a running permuter first (create
E:\SH3\build\permute\PAUSE; permute.py finishes its in-flight compiles and waits)."""
import argparse
import concurrent.futures as cf
import difflib
import itertools
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import permute as P  # noqa: E402
import permute_ast as pa  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('addr')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--slack', type=float, default=0.0)
    ap.add_argument('--best', help='body file (default: the result best.cpp.txt)')
    a = ap.parse_args()
    d = os.path.join(P.SCRATCH, 'results', '%08x' % int(a.addr, 16))
    s = json.load(open(os.path.join(d, 'summary.json')))
    t = P.Target(os.path.join(P.SRC, s['tu']), int(a.addr, 16))
    o, c, params = pa.find_function(t.src, t.line)
    f = pa.Func(t.src, o, c, pa.type_names([t.src]), set())
    nl = '\r\n' if '\r\n' in t.src else '\n'
    A = pa.pretty(f.body).splitlines()
    B = open(a.best or os.path.join(d, 'best.cpp.txt')).read().splitlines()
    hunks = [op for op in difflib.SequenceMatcher(None, A, B, autojunk=False).get_opcodes() if op[0] != 'equal']
    comp = P.Compiler(t, 'min_%08x' % t.addr)
    jobs = max(1, min(a.jobs, 4))

    def body(keep):
        out = []
        i = 0
        for k, (op, i1, i2, j1, j2) in enumerate(hunks):
            out += A[i:i1]
            out += B[j1:j2] if k in keep else A[i1:i2]
            i = i2
        out += A[i:]
        return out

    def text(keep):
        lines = body(keep)
        return (t.src[:o + 1] + nl + nl.join(lines) + nl + '#line %d' % f.line_close + nl + t.src[c:])

    def score(keep, slot):
        obj, msg = comp.compile(text(keep), slot)
        if obj is None:
            return None
        fns, order = P.functions(obj)
        if t.symbol not in fns:
            return None
        return P.score_code(*fns[t.symbol], t.orig)[0]

    full = set(range(len(hunks)))
    s_best = score(full, 0)
    s_orig = score(set(), 1)
    print('%d hunks; original (pretty) %.2f, best (pretty) %.2f, permute best %s' % (len(hunks), s_orig, s_best, s['best']))
    if s_best is None:
        raise SystemExit('best body does not compile as pretty text')
    keep = set(full)
    goal = s_best + a.slack
    # pass 1: single removals in parallel rounds
    changed = True
    while changed:
        changed = False
        cand = sorted(keep)
        import queue
        slots = queue.Queue()
        for k in range(jobs):
            slots.put(k)

        def one(k):
            sl = slots.get()
            try:
                return k, score(keep - {k}, sl)
            finally:
                slots.put(sl)
        with cf.ThreadPoolExecutor(jobs) as ex:
            res = list(ex.map(one, cand))
        drop = [k for k, sc in res if sc is not None and sc <= goal + 1e-9]
        if drop:
            trial = keep - set(drop)
            sc = score(trial, 0)
            if sc is not None and sc <= goal + 1e-9:
                keep = trial
                changed = True
            else:
                for k in drop:     # sequential fallback
                    sc = score(keep - {k}, 0)
                    if sc is not None and sc <= goal + 1e-9:
                        keep = keep - {k}
                        changed = True
    # pass 2: pairs
    pairs = list(itertools.combinations(sorted(keep), 2))
    if len(pairs) <= 120:
        for x, y in pairs:
            if x in keep and y in keep:
                sc = score(keep - {x, y}, 0)
                if sc is not None and sc <= goal + 1e-9:
                    keep -= {x, y}
    final = score(keep, 0)
    out = ['%s %s: %d of %d hunks needed; score %.2f (original %.2f)' % (s['address'], s['symbol'], len(keep), len(hunks),
                                                                      final, s_orig)]
    mb = body(keep)
    for l in difflib.unified_diff(A, mb, 'original', 'minimal', lineterm='', n=2):
        out.append(l)
    open(os.path.join(d, 'min.txt'), 'w').write('\n'.join(out) + '\n')
    open(os.path.join(d, 'min_body.txt'), 'w').write('\n'.join(mb) + '\n')
    print('\n'.join(out))


if __name__ == '__main__':
    main()
