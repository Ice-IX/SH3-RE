"""Shift-free code residue of any relinked image (kernel_symdiff.py generalised).

Usage: symdiff.py <original> <relinked> [--progress DIR] [--top N]

For every function with a known original address (shiftprof.py's names, .text only), the bytes
that differ between our copy (by name in the relink map) and the original, each at its own
address, over the original's extent (kernel_symdiff.orig_extent), relocation fields masked on
both sides.  A function missing from the relink counts all its bytes.  This is the progress number
for whole-file relinks whose positional residue is dominated by shifts.
"""
import argparse
import bisect
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kernel_symdiff as K  # noqa: E402
import shiftprof  # noqa: E402


def measure(original, relinked, dirs):
    """(differing bytes in total, functions measured, functions missing from the relink,
    [(bytes, original va, name)] worst first) -- see the module doc."""
    A, B = K.Img(original), K.Img(relinked)
    names = shiftprof.original_names(original, dirs)
    t0 = A.base + A.pe.sections[0].VirtualAddress
    t1 = t0 + A.pe.sections[0].Misc_VirtualSize
    names = {n: v for n, v in names.items() if t0 <= v < t1}
    ours = {}
    for line in open(os.path.splitext(relinked)[0] + '.map'):
        m = shiftprof.MAPLINE.match(line)
        if m:
            ours.setdefault(m.group(3), int(m.group(4), 16))
    starts = sorted(set(names.values()) | {t1})
    by_va = {}
    for n, v in names.items():
        by_va.setdefault(v, []).append(n)
    tot, worst, missing = 0, [], 0
    for v, ns in sorted(by_va.items()):
        size = K.orig_extent(A, v, starts[bisect.bisect_right(starts, v)])
        mine = next((ours[n] for n in ns if n in ours), None)
        if mine is None:
            tot += size
            missing += 1
            continue
        x, y = A.read(v, size), B.read(mine, size)
        ma, mb = A.mask(v, size, True), B.mask(mine, size, True)
        d = sum(1 for i in range(size) if not ma[i] and not mb[i] and x[i] != y[i])
        tot += d
        if d:
            worst.append((d, v, ns[0]))
    worst.sort(reverse=True)
    return tot, len(by_va), missing, worst


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('relinked')
    ap.add_argument('--progress', nargs='*')
    ap.add_argument('--top', type=int, default=0)
    a = ap.parse_args(argv)
    stem = os.path.splitext(os.path.basename(a.relinked))[0].lower()
    dirs = a.progress or [os.path.join(os.path.dirname(HERE), 'progress', stem)]
    tot, n, missing, worst = measure(a.original, a.relinked, dirs)
    print('symdiff code %d bytes (%d functions, %d missing)' % (tot, n, missing))
    for d, v, nm in worst[:a.top]:
        print('  %6d  %08x %s' % (d, v, nm[:80]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
