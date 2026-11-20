"""IAT order with phantom imports for the es_actblob plugins (EnvSim, SH3Collisions, SH3Sim).

link 7.10 sorts the .idata$5 contributions (every loaded import member, phantoms included, and
each DLL's null thunk) with the CRT qsort on the DLL name (docs/utils.md "IAT order",
tools/phantomfit.py for sh3.exe).  The load order of the survivors is the original's hint/name
order; a null thunk follows its DLL's name string in .idata$6.  This tool predicts the IAT for
phantom placements and searches placements that reproduce the original:

  python re/tools/es_iatfit.py <image> validate <relinked image>   model == relink (no phantoms)
  python re/tools/es_iatfit.py <image> fit N [--dll X.dll@k] [--seed s] [--iters n] [--cap X.dll=c ...]
      anneal N phantoms over the DLL runs (each phantom inside its DLL's run, before the null
      thunk); --dll adds an all-phantom DLL whose run (its imports and null thunk) starts before
      survivor index k; --cap limits the phantoms of one DLL.  Prints the best placement as
      [(gap, dll)] and its mismatch count.
"""
import json
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from iatfit import hint_name_order  # noqa: E402
from linkorder import crt_qsort, _mbscmp  # noqa: E402


def image_iat(path):
    import pefile
    pe = pefile.PE(path)
    out = {d.dll.decode(): ['#%d' % i.ordinal if i.import_by_ordinal else i.name.decode() for i in d.imports]
           for d in pe.DIRECTORY_ENTRY_IMPORT}
    pe.close()
    return out


def load_sequence(image):
    """[(dll, name or None)]: survivors in load order, each DLL's null thunk after the last
    import loaded before its name string."""
    import pefile
    order = hint_name_order(image)
    pe = pefile.PE(image)
    names = sorted((d.struct.Name, d.dll.decode()) for d in pe.DIRECTORY_ENTRY_IMPORT)
    rva = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for k, imp in enumerate(d.imports):
            v = pe.get_dword_at_rva(d.struct.OriginalFirstThunk + 4 * k)
            rva[(d.dll.decode(), '#%d' % imp.ordinal if imp.import_by_ordinal else imp.name.decode())] = v
    pe.close()
    name_rva = {d: r for r, d in names}
    seq, pending = [], list(names)
    for dll, name in order:
        v = rva[(dll, name)]
        if v & 0x80000000:
            v = name_rva[dll] - 0.5
        while pending and pending[0][0] < v:
            seq.append((pending.pop(0)[1], None))
        seq.append((dll, name))
    for _, nd in pending:
        seq.append((nd, None))
    return seq


def predict(seq, phantoms):
    """Predicted IAT {dll: [import names]} for the load sequence with phantoms [(gap, dll)]
    inserted, sorted by link's CRT qsort on the DLL name."""
    ins = {}
    for g, d in phantoms:
        ins.setdefault(g, []).append((d, '<phantom>'))
    arr = []
    for i, x in enumerate(seq):
        arr += ins.get(i, [])
        arr.append(x)
    arr += ins.get(len(seq), [])
    idx = list(range(len(arr)))
    crt_qsort(idx, lambda p, q: _mbscmp(arr[p][0], arr[q][0]))
    out = {}
    for i in idx:
        d, n = arr[i]
        if n is not None and n != '<phantom>':
            out.setdefault(d, []).append(n)
    return out


def cost(pred, ref):
    return sum(sum(a != b for a, b in zip(ref[d], pred.get(d, []))) for d in ref)


def runs(seq):
    """{dll: (first gap, null-thunk index)}: where a phantom of that DLL may go."""
    out = {}
    for i, (d, n) in enumerate(seq):
        lo, hi = out.get(d, (i, i))
        out[d] = (min(lo, i), i if n is None else hi)
    return out


def fit(image, n, extra=None, seed=1, iters=20000, dlls=None, caps=None):
    """Greedy start plus simulated annealing over n phantom positions; returns
    (sorted best placement, its mismatch count, the load sequence)."""
    caps = caps or {}
    seq = load_sequence(image)
    ref = image_iat(image)
    if extra:
        name, k = extra
        seq = seq[:k] + [(name, None)] + seq[k:]
    r = runs(seq)
    cand = [d for d in r if (dlls is None or d in dlls)]
    rnd = random.Random(seed)

    def rand_ph():
        d = rnd.choice(cand)
        lo, hi = r[d]
        return (rnd.randint(lo, hi), d)
    # greedy start: add the phantoms one by one at the best (gap, dll)
    cur = []
    allpos = [(g, d) for d in cand for g in range(r[d][0], r[d][1] + 1)]
    for _ in range(n):
        best_c, best_p = None, None
        used = {}
        for g, d in cur:
            used[d] = used.get(d, 0) + 1
        for p in allpos:
            if used.get(p[1], 0) >= caps.get(p[1], 1 << 30):
                continue
            c = cost(predict(seq, cur + [p]), ref)
            if best_c is None or c < best_c:
                best_c, best_p = c, p
        cur.append(best_p)
    cc = cost(predict(seq, cur), ref)
    best, bc = list(cur), cc
    t0 = 0.5
    for it in range(iters):
        if bc == 0:
            break
        t = t0 * (1 - it / iters) + 0.01
        new = list(cur)
        new[rnd.randrange(n)] = rand_ph()
        cnt = {}
        for g, d in new:
            cnt[d] = cnt.get(d, 0) + 1
        if any(cnt[d] > caps.get(d, 1 << 30) for d in cnt):
            continue
        c = cost(predict(seq, new), ref)
        if c <= cc or rnd.random() < pow(2.718, (cc - c) / t):
            cur, cc = new, c
            if c < bc:
                best, bc = list(new), c
    return sorted(best), bc, seq


def main(argv):
    image, cmd = argv[0], argv[1]
    if cmd == 'validate':
        seq = load_sequence(image)
        # the relink's own load order: its hint/name order (the same survivors)
        rseq = load_sequence(argv[2])
        pred = predict(rseq, [])
        print('model vs relink mismatches:', cost(pred, image_iat(argv[2])))
        print('relink vs original mismatches:', cost(image_iat(argv[2]), image_iat(image)))
        return
    if cmd == 'fit':
        n = int(argv[2])
        extra = None
        seed, iters = 1, 20000
        if '--dll' in argv:
            v = argv[argv.index('--dll') + 1]
            extra = (v.split('@')[0], int(v.split('@')[1]))
        if '--seed' in argv:
            seed = int(argv[argv.index('--seed') + 1])
        if '--iters' in argv:
            iters = int(argv[argv.index('--iters') + 1])
        caps = {}
        for k, v in enumerate(argv):
            if v == '--cap':
                d, c = argv[k + 1].split('=')
                caps[d] = int(c)
        best, bc, seq = fit(image, n, extra, seed, iters, caps=caps)
        print('mismatches %d' % bc)
        print(json.dumps(best))


if __name__ == '__main__':
    main(sys.argv[1:])
