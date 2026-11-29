r"""randlog_compare.py A.log B.log [--maps-a DIR] [--maps-b DIR] [--context N]

Compares two RandomLog.log files (communitypatches.ini [Debug] RandomLog=N, Kernel/RandLog.cpp): the sequence of
RandomSeed ("S") and Random32 ("D") calls of two builds of the game.  Prints how many lines agree in operation and
value, then the first divergence with N lines of context on each side, the callers symbolized through each build's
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


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--maps-a')
    ap.add_argument('--maps-b')
    ap.add_argument('--context', type=int, default=8)
    o = ap.parse_args(argv)
    A, B = load(o.a), load(o.b)
    ma, mb = Maps(o.maps_a), Maps(o.maps_b)
    n = min(len(A), len(B))
    k = 0
    while k < n and A[k][:2] == B[k][:2]:
        k += 1
    print('A: %d lines, B: %d lines; equal (operation, value) for the first %d' % (len(A), len(B), k))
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
