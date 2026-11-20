"""Per-object start shift and span of a relinked image against its original (shiftprof's names).

Usage: objshift.py <original> <relinked> [--progress DIR]

For every object of our map that has symbols with a known original address (shiftprof.py's
sources: progress reports + exports), in our address order:
  ours first/last known symbol, the original addresses of the same two symbols, and the shift of
  the object's first function (ours - original) and of its span (ours - original), i.e. how much
  the object grows or shrinks between its first and last known function.
A shift that persists from one object to the next is a size mismatch upstream; a span delta is
the object's own size error (plus in-object order effects at its ends).
"""
import argparse
import collections
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import shiftprof  # noqa: E402


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('relinked')
    ap.add_argument('--progress', nargs='*')
    a = ap.parse_args(argv)
    stem = os.path.splitext(os.path.basename(a.relinked))[0].lower()
    dirs = a.progress or [os.path.join(os.path.dirname(HERE), 'progress', stem)]
    orig = shiftprof.original_names(a.original, dirs)
    per = collections.OrderedDict()
    rows = []
    for line in open(os.path.splitext(a.relinked)[0] + '.map'):
        m = shiftprof.MAPLINE.match(line)
        if m and m.group(1) == '0001' and m.group(3) in orig:
            rows.append((int(m.group(4), 16), m.group(3), m.group(5).split()[-1]))
    rows.sort()
    for va, n, o in rows:
        if abs(va - orig[n]) > 0x100000:
            continue
        per.setdefault(o, []).append((va, orig[n], n))
    print('%-28s %9s %9s %9s %9s %7s %7s' % ('object', 'ours.lo', 'orig.lo', 'ours.hi', 'orig.hi', 'shift', 'span'))
    for o, xs in per.items():
        lo = min(xs)
        hi = max(xs)
        olo = min(x[1] for x in xs)
        ohi = max(x[1] for x in xs)
        print('%-28s %08x  %08x  %08x  %08x  %+6x %+6x' % (o[:28], lo[0], olo, hi[0], ohi,
                                                          lo[0] - olo, (hi[0] - lo[0]) - (ohi - olo)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
