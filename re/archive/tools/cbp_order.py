"""CameraBehavior / plugin /Yu probe (cbp pass): per-object emission order against the original.

Compiles every TU of a project directory (the real one or a scratch copy, with its build.json and its
optional "pch" block, exactly as sh3match does) and compares each object's function order with the
original addresses of the TU's sh3match annotations (re/progress/<image>/.../<TU>.json).

    python re/tools/cbp_order.py IMAGE PROJECT_DIR [--tus A,B] [--show] [-j N]

Per TU: `n` = annotated functions the object emits, `lis` = the longest run of them in original address
order (longest increasing subsequence), `out` = n - lis (functions out of place), `miss` = annotated
functions the object does not emit.  --show lists each object's order with the original address and a
`<` mark on functions outside the LIS.  Read-only for the tree (objects go to a private temp dir).
"""
import glob
import json
import os
import shutil
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)

import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def annotations(image, tu):
    out = {}
    for p in glob.glob(os.path.join(RE, 'progress', image, '**', tu + '.json'), recursive=True):
        for f in json.load(open(p)).get('functions', []):
            if f.get('symbol'):
                out[f['symbol']] = int(f['address'], 16)
    return out


def lis_mask(seq):
    """Indices of one longest strictly increasing subsequence of seq."""
    import bisect
    tails, tidx, prev = [], [], [-1] * len(seq)
    for i, v in enumerate(seq):
        k = bisect.bisect_left(tails, v)
        if k == len(tails):
            tails.append(v)
            tidx.append(i)
        else:
            tails[k] = v
            tidx[k] = i
        prev[i] = tidx[k - 1] if k else -1
    keep = set()
    i = tidx[-1] if tidx else -1
    while i >= 0:
        keep.add(i)
        i = prev[i]
    return keep


def compile_all(proj, tus, jobs):
    """{tu: [(function symbol, (bytes, relocation names))] in emission order}, compiled in parallel
    into a temporary directory that is removed afterwards."""
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    out = tempfile.mkdtemp(prefix='cbpo_', dir=os.environ.get('TEMP'))

    def one(t):
        o = os.path.join(out, t + '.obj')
        sh3match.compile_tu(os.path.join(proj, t + '.cpp'), proj, cfg, o)
        co = CoffObject.load(o)
        res = []
        for n, sec in sh3match.compiled_functions(co):
            key = (bytes(sec.data), tuple((r.offset, co.symbol_by_index[r.symidx].name) for r in sec.relocs))
            res.append((n, key))
        return t, res
    try:
        with ThreadPoolExecutor(max_workers=jobs) as ex:
            return dict(ex.map(one, tus))
    finally:
        shutil.rmtree(out, ignore_errors=True)


def score(image, proj, tus, jobs=4, show=False, outf=sys.stdout):
    """Write the per-TU n/lis/out/miss lines and return the totals [out, n, miss]."""
    orders = compile_all(proj, tus, jobs)
    tot = [0, 0, 0]
    for t in tus:
        ann = annotations(image, t)
        # ICF: an unannotated function with the same bytes and relocation names as an annotated one
        # of this object stands for the same original address (any copy may be the survivor)
        bykey = {}
        for nm, key in orders[t]:
            if nm in ann:
                bykey.setdefault(key, ann[nm])
        seq = [(nm, ann.get(nm, bykey.get(key))) for nm, key in orders[t]]
        seq = [(nm, a) for nm, a in seq if a is not None]
        keep = lis_mask([a for _, a in seq])
        names = {nm for nm, _ in orders[t]}
        miss = len(set(ann) - names)
        n, lis = len({a for _, a in seq}), len(keep)
        tot[0] += n - lis
        tot[1] += n
        tot[2] += miss
        outf.write('%-22s n %3d lis %3d out %3d miss %2d\n' % (t, n, lis, n - lis, miss))
        if show:
            for i, (nm, a) in enumerate(seq):
                outf.write('    %08x %s %s\n' % (a, ' ' if i in keep else '<', nm[:100]))
    outf.write('TOTAL out %d of %d, miss %d\n' % tuple(tot))
    return tot


def main(argv):
    show = '--show' in argv
    argv = [a for a in argv if a != '--show']
    jobs = 4
    if '-j' in argv:
        i = argv.index('-j'); jobs = int(argv[i + 1]); del argv[i:i + 2]
    image, proj = argv[0], argv[1]
    if '--tus' in argv:
        tus = argv[argv.index('--tus') + 1].split(',')
    else:
        tus = sorted(os.path.splitext(os.path.basename(p))[0] for p in glob.glob(os.path.join(proj, '*.cpp'))
                     if not os.path.basename(p).lower().startswith(('placeholder', 'stdafx')))
    score(image, proj, tus, jobs, show)


if __name__ == '__main__':
    main(sys.argv[1:])
