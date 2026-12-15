"""Per-function size deltas of a relinked image against its original.

Usage: fnsizes.py <original> <relinked> [--progress DIR] [--all] [--obj NAME]

For every function with a known original address (shiftprof.py's names), its original extent (to
the next known original start, int3 padding excluded) against our extent (to our next map symbol,
int3 padding excluded). Prints the functions whose sizes differ (or all with --all), and a total
per object: these are the size sources of a whole-image shift (docs/decomp-guide.md "Finding
shift sources").
"""
import argparse
import bisect
import collections
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pefile  # noqa: E402
import shiftprof  # noqa: E402


def trim(pe, va, n):
    """n without the trailing int3 (0xcc) padding of the n bytes at va."""
    if n <= 0:
        return 0
    d = pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, n)
    n = len(d)
    while n and d[n - 1] == 0xcc:
        n -= 1
    return n


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('relinked')
    ap.add_argument('--progress', nargs='*')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--obj')
    a = ap.parse_args(argv)
    stem = os.path.splitext(os.path.basename(a.relinked))[0].lower()
    dirs = a.progress or [os.path.join(os.path.dirname(HERE), 'progress', stem)]
    orig = shiftprof.original_names(a.original, dirs)
    pa, pb = pefile.PE(a.original, fast_load=True), pefile.PE(a.relinked, fast_load=True)
    ours, objof, allv = {}, {}, set()
    for line in open(os.path.splitext(a.relinked)[0] + '.map'):
        m = shiftprof.MAPLINE.match(line)
        if m and m.group(1) == '0001':
            va = int(m.group(4), 16)
            ours.setdefault(m.group(3), va)
            objof.setdefault(m.group(3), m.group(5).split()[-1])
            allv.add(va)
    allv = sorted(allv)
    t0 = pa.OPTIONAL_HEADER.ImageBase + pa.sections[0].VirtualAddress
    t1 = t0 + pa.sections[0].Misc_VirtualSize
    orig = {n: v for n, v in orig.items() if t0 <= v < t1}
    ostarts = sorted({v for n, v in orig.items() if n in ours})
    import kernel_symdiff as K
    A, B = K.Img(a.original), K.Img(a.relinked)
    ext = lambda img, v, lim: K.orig_extent(img, v, lim)
    tot = collections.Counter()
    seen = set()
    for n in sorted((n for n in orig if n in ours), key=lambda n: orig[n]):
        va = orig[n]
        if va in seen:
            continue
        seen.add(va)
        k = bisect.bisect_right(ostarts, va)
        if k >= len(ostarts):
            continue
        osz = ext(A, va, ostarts[k])
        b = ours[n]
        j = bisect.bisect_right(allv, b)
        if j >= len(allv):
            continue
        bsz = ext(B, b, allv[j])
        o = objof[n]
        if a.obj and a.obj.lower() not in o.lower():
            continue
        if osz > 0x2000 or bsz > 0x2000:
            continue
        tot[o] += bsz - osz
        if a.all or bsz != osz:
            print('%08x %5x %5x %+5d  %-24s %s' % (va, osz, bsz, bsz - osz, o[:24], n[:70]))
    print('per object (ours - original, bytes):')
    for o, d in tot.items():
        if d:
            print('  %-30s %+d' % (o, d))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
