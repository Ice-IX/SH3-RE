"""Fast ICF survivor evaluator for a dumped ICF array (kernel_icfdump.py output).

Groups and the sort in which each folds come from a full linkicf-style fold of the base array.
A variant is the base array with extra dead nodes inserted; the survivors are then the first live
member of each group in the order of its fold sort (sorts 0 and 1 of outer pass 0, sort 0 of
outer pass 1).  Used to test whether added COMDATs could steer Kernel.dll's D3DX survivors
(docs/kernel.md "D3DX ICF survivors": no stable lever).  The model object it takes (`M`) is kernel_icfexp.Model
(built from a kernel_icfdump.py dump, the relink map and kernel_icfmodel.py's real d3dx9.lib
section contents).  Library module (no command line).
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, r'E:\SH3\re\tools')
import linkicf
from linkorder import CUTOFF


def qsort_keys(idx, K):
    """msvcr71 qsort replica on a list of ids, keys K[id] (ints)."""
    a = idx
    n = len(a)
    if n < 2:
        return a
    stack = []
    lo, hi = 0, n - 1
    while True:
        size = hi - lo + 1
        if size <= CUTOFF:
            # shortsort: selection of max, swap to end
            h = hi
            while h > lo:
                mx = lo
                km = K[a[lo]]
                for p in range(lo + 1, h + 1):
                    kp = K[a[p]]
                    if kp > km:
                        mx, km = p, kp
                a[mx], a[h] = a[h], a[mx]
                h -= 1
        else:
            mid = lo + size // 2
            if K[a[lo]] > K[a[mid]]: a[lo], a[mid] = a[mid], a[lo]
            if K[a[lo]] > K[a[hi]]: a[lo], a[hi] = a[hi], a[lo]
            if K[a[mid]] > K[a[hi]]: a[mid], a[hi] = a[hi], a[mid]
            loguy, higuy = lo, hi
            while True:
                km = K[a[mid]]
                if mid > loguy:
                    loguy += 1
                    while loguy < mid and K[a[loguy]] <= km:
                        loguy += 1
                if mid <= loguy:
                    loguy += 1
                    while loguy <= hi and K[a[loguy]] <= km:
                        loguy += 1
                higuy -= 1
                while higuy > mid and K[a[higuy]] > km:
                    higuy -= 1
                if higuy < loguy:
                    break
                a[loguy], a[higuy] = a[higuy], a[loguy]
                if mid == higuy:
                    mid = loguy
            km = K[a[mid]]
            higuy += 1
            if mid < higuy:
                higuy -= 1
                while higuy > mid and K[a[higuy]] == km:
                    higuy -= 1
            if mid >= higuy:
                higuy -= 1
                while higuy > lo and K[a[higuy]] == km:
                    higuy -= 1
            if higuy - lo >= hi - loguy:
                if lo < higuy:
                    stack.append((lo, higuy))
                if loguy < hi:
                    lo = loguy
                    continue
            else:
                if loguy < hi:
                    stack.append((loguy, hi))
                if lo < higuy:
                    hi = higuy
                    continue
        if not stack:
            return a
        lo, hi = stack.pop()


def fold_record(secs, aux, passes=2):
    """linkicf.fold, also returning {folded node: (outer, inner)} of each fold."""
    when = {}
    orig_fold = linkicf.crt_qsort
    state = {'n': 0}

    # replay linkicf.fold but record the sort counter of each fold via the rep map diff
    import copy
    calls = []

    def spy(arr, cmp):
        orig_fold(arr, cmp)
        calls.append(list(arr))
    linkicf.crt_qsort = spy
    try:
        res = linkicf.fold(secs, aux=aux, passes=passes)
    finally:
        linkicf.crt_qsort = orig_fold
    return res, calls


class Fast:
    def __init__(self, M):
        """M: kernel_icfexp.Model"""
        self.M = M
        secs = M.secs
        self.ids = [s['name'] for s in secs if s.get('bucket', '.text') == '.text']
        self.K = {s['name']: len(s['relocs']) * 65536 + len(s['data']) for s in secs}
        self.live = {s['name'] for s in secs if not s.get('removed')}
        fold = M.base
        groups = {}
        for n in self.ids:
            if n in self.live:
                groups.setdefault(fold[n], []).append(n)
        self.groups = {r: m for r, m in groups.items() if len(m) > 1}
        # which sort decides each group: the first of orders o0, o1, o2 whose first live member is the survivor
        o0 = qsort_keys(list(self.ids), self.K)
        o1 = qsort_keys(list(o0), self.K)
        o2 = qsort_keys(list(o1), self.K)
        self.which = {}
        for r, mem in self.groups.items():
            ms = set(mem)
            fs = []
            for o in (o0, o1, o2):
                fs.append(next(x for x in o if x in ms))
            self.which[r] = [k for k in range(3) if fs[k] == r]
        amb = {r: w for r, w in self.which.items() if len(w) != 3}
        self.amb = amb

    def survivors(self, ids, K, sort_for):
        """{group: survivor} for the id order ids with keys K: the first member of each group
        in the result of the sort sort_for[group] (0, 1 or 2 successive qsorts)."""
        o0 = qsort_keys(list(ids), K)
        o1 = qsort_keys(list(o0), K)
        o2 = qsort_keys(list(o1), K)
        os_ = (o0, o1, o2)
        pos = [None, None, None]
        out = {}
        for r, mem in self.groups.items():
            s = sort_for[r]
            if pos[s] is None:
                pos[s] = {x: k for k, x in enumerate(os_[s])}
            out[r] = min(mem, key=lambda x: pos[s][x])
        return out
