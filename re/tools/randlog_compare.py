r"""randlog_compare.py A.log B.log [--maps-a DIR] [--maps-b DIR] [--context N]

Compares two RandomLog.log files (communitypatches.ini [Debug] RandomLog=N, Kernel/RandLog.cpp): the sequence of
RandomSeed ("S") and Random32 ("D") calls of two builds of the game.  Prints how many lines agree in operation, value
and drawing module (the values after one seed are the same whoever draws them, so the module shows a divergence;
--by-value compares values only), the draws per module, then the first divergence with N lines of context on each side, the callers symbolized through each build's
.map files when --maps-a / --maps-b name the folders that hold them (sh3.map, SimData.map, ...: preferred base
0x400000 for sh3.exe, 0x10000000 for the DLLs and .act files).  Callers are compared by function, not by address:
the two builds' code differs.  Exit 0 if the logs agree over their common length, 1 otherwise.
(docs/modernization/WP8_STATEDUMP.md, STAGE3A_WORKPLAN.md section 6.)
"""
import argparse
import bisect
import os
import re
import sys

LINE = re.compile(r'([SD]) (\d+) ([sv])=([0-9a-f]+) ret=(\S+)')


def load(path):
    out = []
    with open(path, errors='replace') as f:
        for l in f:
            m = LINE.match(l)
            if m:
                out.append((m.group(1), m.group(4), m.group(5)))
    return out


class Maps:
    def __init__(self, folder):
        self.tab = {}
        if not folder:
            return
        for f in os.listdir(folder):
            if not f.lower().endswith('.map'):
                continue
            syms = []
            with open(os.path.join(folder, f), errors='replace') as fh:
                for l in fh:
                    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s', l)
                    if m:
                        syms.append((int(m.group(2), 16), m.group(1)))
            syms.sort()
            self.tab[f[:-4].lower()] = (syms, [s[0] for s in syms])

    def name(self, where):
        m = re.match(r'([^+]+)\+([0-9a-f]+)$', where)
        if not m:
            return where
        mod = m.group(1).lower().rsplit('.', 1)[0]
        if mod not in self.tab:
            return where
        syms, keys = self.tab[mod]
        va = int(m.group(2), 16) + (0x400000 if mod == 'sh3' else 0x10000000)
        i = bisect.bisect_right(keys, va) - 1
        return '%s!%s+%x' % (mod, syms[i][1], va - syms[i][0]) if i >= 0 else where


def _mod(ret):
    return ret.split('+')[0].lower()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--maps-a')
    ap.add_argument('--maps-b')
    ap.add_argument('--context', type=int, default=8)
    ap.add_argument('--from-seed', help='start both logs at the reseed to this hex value (e.g. 53483344, the StateDump seed)')
    ap.add_argument('--occurrence', type=int, default=1, help='which reseed to that value (default the first)')
    ap.add_argument('--by-value', action='store_true', help='compare the drawn values, not the drawing modules (the values of one seed are the same whoever draws them: this only finds reseeds that differ)')
    o = ap.parse_args(argv)
    A, B = load(o.a), load(o.b)
    if o.from_seed:
        want = '%08x' % int(o.from_seed, 16)
        for name, L in (('A', A), ('B', B)):
            hits = [i for i, x in enumerate(L) if x[0] == 'S' and x[1] == want]
            if len(hits) < o.occurrence:
                raise SystemExit('%s: reseed to %s #%d not found' % (name, want, o.occurrence))
            print('%s: starting at line %d' % (name, hits[o.occurrence - 1] + 1))
            L[:] = L[hits[o.occurrence - 1]:]
    # a reseed to the value just drawn (EnvSim: RandomSeed(Random32())) leaves the sequence where it was: skipped
    for L in (A, B):
        L[:] = [x for i, x in enumerate(L) if not (x[0] == 'S' and i and L[i - 1][0] == 'D' and L[i - 1][1] == x[1])]
    ma, mb = Maps(o.maps_a), Maps(o.maps_b)
    n = min(len(A), len(B))
    k = 0
    if o.by_value:
        while k < n and A[k][:2] == B[k][:2]:
            k += 1
        what = 'operation, value'
    else:   # the module that draws each value: inlining cannot move a draw between modules
        while k < n and A[k][0] == B[k][0] and A[k][1] == B[k][1] and _mod(A[k][2]) == _mod(B[k][2]):
            k += 1
        what = 'operation, value, drawing module'
    print('A: %d lines, B: %d lines; equal (%s) for the first %d' % (len(A), len(B), what, k))
    ca, cb = {}, {}
    for L, c in ((A, ca), (B, cb)):
        for x in L:
            if x[0] == 'D':
                c[_mod(x[2])] = c.get(_mod(x[2]), 0) + 1
    print('draws per module (A / B):')
    for m in sorted(set(ca) | set(cb)):
        print('  %-22s %9d %9d %+d' % (m, ca.get(m, 0), cb.get(m, 0), cb.get(m, 0) - ca.get(m, 0)))
    if k == n:
        print('no divergence over the common length' + ('' if len(A) == len(B) else ' (the logs differ in length)'))
        return 0
    print('first divergence at line %d:' % (k + 1))
    for i in range(max(0, k - o.context), min(max(len(A), len(B)), k + o.context + 1)):
        a = A[i] if i < len(A) else None
        b = B[i] if i < len(B) else None
        mark = '>>' if i == k else '  '
        print('%s %7d A %s' % (mark, i + 1, '%s %s %s' % (a[0], a[1], ma.name(a[2])) if a else '-'))
        print('   %7s B %s' % ('', '%s %s %s' % (b[0], b[1], mb.name(b[2])) if b else '-'))
    return 1


if __name__ == '__main__':
    sys.exit(main())
