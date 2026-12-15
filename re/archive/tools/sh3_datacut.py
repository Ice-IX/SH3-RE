"""TU cut candidates from data monotonicity.

Usage: sh3_datacut.py START END RLO RHI BLO BHI
Uses real function starts (sh3_funcstarts).  For every data item in [RLO,RHI) (.rdata) and
[BLO,BHI) (.bss/.data) the referencing functions inside the code range are collected (all
of them, not only the first).  A cut before function F is consistent when every item
referenced on both sides of the cut ... is absent (no item is shared across the cut) and
max(item addr referenced only left) < min(item addr referenced only right), for rdata and
bss separately.  Shared pooled constants outside [RLO,RHI) are ignored.  Also counts direct
calls crossing the cut.
"""
import bisect
import sys
from collections import defaultdict

sys.path.insert(0, r'E:\SH3\re\tools')
from sh3_funcstarts import starts as fstarts

AN = r'E:\SH3\re\analysis\sh3exe'


def main():
    lo, hi, rlo, rhi, blo, bhi = [int(x, 16) for x in sys.argv[1:7]]
    fs = [a for a, _ in fstarts(lo, hi)]

    def fof(a):
        i = bisect.bisect_right(fs, a) - 1
        return i
    items = defaultdict(set)
    calls = []
    for l in open(AN + r'\refs.tsv'):
        p = l.split('\t')
        try:
            s = int(p[0], 16)
            d = int(p[1], 16)
        except ValueError:
            continue
        if not (lo <= s < hi):
            continue
        i = fof(s)
        if (rlo <= d < rhi) or (blo <= d < bhi):
            items[d].add(i)
        elif lo <= d < hi and ('CALL' in p[2] or 'JUMP' in p[2]):
            j = fof(d)
            if j != i:
                calls.append((i, j))
    n = len(fs)
    for k in range(1, n):
        shared_r = shared_b = 0
        lmax_r = lmax_b = 0
        rmin_r = rmin_b = 1 << 40
        for d, ss in items.items():
            left = any(i < k for i in ss)
            right = any(i >= k for i in ss)
            isr = rlo <= d < rhi
            if left and right:
                if isr:
                    shared_r += 1
                else:
                    shared_b += 1
            elif left:
                if isr:
                    lmax_r = max(lmax_r, d)
                else:
                    lmax_b = max(lmax_b, d)
            else:
                if isr:
                    rmin_r = min(rmin_r, d)
                else:
                    rmin_b = min(rmin_b, d)
        cross = sum(1 for i, j in calls if min(i, j) < k <= max(i, j))
        okr = lmax_r < rmin_r
        okb = lmax_b < rmin_b
        flag = '==' if (okr and okb and shared_r == 0 and shared_b == 0) else '  '
        print('%s %x  shared r%d b%d  order r:%s b:%s  calls %d' % (
            flag, fs[k], shared_r, shared_b, 'ok' if okr else 'X', 'ok' if okb else 'X', cross))


if __name__ == '__main__':
    main()
