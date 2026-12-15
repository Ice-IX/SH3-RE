"""Search the phantom imports of an .act relink: how many discarded imports each DLL had and
where they sat in the load sequence, such that link.exe's IAT qsort (tools/linkorder.py) gives the
original IAT.  Base sequence: the module sequence of a trial relink without phantoms (/VERBOSE
log; the second search when a .def makes link search twice), real imports in the original's
hint/name (= load) order.  A phantom block (DLL, count, position) is inserted per DLL; DLLs with
no real import (e.g. MSVCP71 under STL) also get their null thunk.  Coordinate descent with
restarts on the number of mismatching IAT slots.

Usage: cb_phsearch.py <verbose.log> <original image> <total phantoms> <dll[:after-dll]> ...
       e.g. cb_phsearch.py link.log SH3Controllers.act 65 Kernel.dll MSVCP71.dll:MSVCR71.dll
Environment: RESTARTS (number of random restarts, default 20).
"""
import os
import random
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iatfit  # noqa: E402
from linkorder import sort_idata  # noqa: E402


def load(log, image):
    text = open(log, encoding='latin1').read()
    k = text.rfind('Starting pass 1\n', 0, text.find('Finished pass 1'))
    seq = iatfit.load_sequence(text[k:] if k > 0 else text)
    pe = pefile.PE(image)
    iat = {d.dll.decode(): ['#%d' % i.ordinal if i.import_by_ordinal else i.name.decode() for i in d.imports]
           for d in pe.DIRECTORY_ENTRY_IMPORT}
    lo = {}
    for d, n in iatfit.hint_name_order(image):
        lo.setdefault(d, []).append(n)
    return seq, iat, lo


def build(base, blocks):
    """blocks: [(dll, count, position in base, with_null)] -> sequence"""
    cand = list(base)
    for dll, n, pos, null in sorted(blocks, key=lambda b: -b[2]):
        ins = [(dll, 'P')] * n + ([(dll, None)] if null else [])
        cand[pos:pos] = ins
    return cand


def score(cand, iat, lo):
    cur, c = {}, []
    for m, x in cand:
        if x is None or x == 'P':
            c.append((m, None if x is None else 'P'))
        else:
            j = cur.get(m, 0)
            cur[m] = j + 1
            c.append((m, lo[m][j]))
    got = sort_idata(c)[0]
    return sum(1 for m in iat for a, b in zip(iat[m], [x for x in got.get(m, []) if x != 'P']) if a != b)


def main(argv):
    log, image, total = argv[0], argv[1], int(argv[2])
    specs = [a.split(':') for a in argv[3:]]
    seq, iat, lo = load(log, image)
    # entries of DLLs without surviving imports (a trial's own phantoms) leave the base
    base = [(m, None if null else 'R') for m, null in seq if m in iat]
    runs = {}
    for i, (m, x) in enumerate(base):
        runs.setdefault(m, []).append(i)
    span = {}
    for sp in specs:
        d = sp[0]
        if d in runs:
            span[d] = (runs[d][0], runs[d][-1] + 1, False)
        else:   # phantom-only DLL: after the run of the given DLL, with its null thunk
            a = runs[sp[1]]
            span[d] = (a[0], a[-1] + 2, True)
    dlls = [sp[0] for sp in specs]
    rnd = random.Random(1)
    best = (10 ** 9, None)
    for restart in range(int(os.environ.get('RESTARTS', '20'))):
        cnt = {d: 0 for d in dlls}
        for k in range(total):
            cnt[rnd.choice(dlls)] += 1
        pos = {d: rnd.randrange(span[d][0], span[d][1]) for d in dlls}

        def cost():
            blocks = [(d, cnt[d], pos[d], span[d][2]) for d in dlls]
            return score(build(base, blocks), iat, lo)
        cur = cost()
        improved = True
        while improved and cur:
            improved = False
            for d in dlls:
                for p in range(span[d][0], span[d][1]):
                    old = pos[d]
                    pos[d] = p
                    c = cost()
                    if c < cur:
                        cur, improved = c, True
                    else:
                        pos[d] = old
                for e in dlls:
                    if e == d or cnt[d] == 0:
                        continue
                    for step in (1, 2, 4, 8):
                        if cnt[d] < step:
                            break
                        cnt[d] -= step
                        cnt[e] += step
                        c = cost()
                        if c < cur:
                            cur, improved = c, True
                        else:
                            cnt[d] += step
                            cnt[e] -= step
        if cur < best[0]:
            best = (cur, dict(cnt), dict(pos))
            print('restart %d: %d mismatches, counts %s, positions %s' % (restart, cur, cnt, pos), flush=True)
        if cur == 0:
            break
    print('best', best)
    if best[1]:
        # show anchors: the real import just before each block
        for d in dlls:
            p = best[2][d]
            prev = [i for i in range(p) if base[i][0] == d and base[i][1] == 'R']
            print(d, best[1][d], 'after real import #%d of %s' % (len(prev), d))


if __name__ == '__main__':
    main(sys.argv[1:])
