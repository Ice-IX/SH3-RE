"""Compare a Kernel.dll relink map with the original addresses: for every public symbol whose
original address is known (f_/d_XXXXXXXX blob labels, exports, CRT/thunk names given on the
command line as a JSON {name: va} file), print the first misplaced symbols per section and
the shift histogram.

Usage: kernel_mapcheck.py [<map>] [--all]
"""
import argparse
import collections
import os
import re
import sys

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)
EXPORTS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'analysis', 'Kernel', 'exports.tsv')


def known():
    out = {}
    with open(EXPORTS, encoding='latin1') as f:
        for line in f:
            p = line.rstrip('\n').split('\t')
            if len(p) > 2:
                out[p[2]] = int(p[1], 16)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('map', nargs='?', default=r'E:\SH3\build\relink\kernel\Kernel.map')
    ap.add_argument('--all', action='store_true')
    a = ap.parse_args(argv)
    exp = known()
    by_sec = collections.defaultdict(list)
    for line in open(a.map):
        m = MAPLINE.match(line)
        if not m or m.group(1) == '0000':
            continue
        name, va = m.group(3), int(m.group(4), 16)
        want = None
        mm = re.match(r'^[fd]_([0-9a-f]{8})$', name)
        if mm:
            want = int(mm.group(1), 16)
        elif name in exp:
            want = exp[name]
        if want is not None:
            by_sec[m.group(1)].append((want, va, name, m.group(7)))
    for sec in sorted(by_sec):
        rows = sorted(by_sec[sec])
        bad = [r for r in rows if r[0] != r[1]]
        hist = collections.Counter(r[1] - r[0] for r in rows)
        print('section %s: %d known, %d misplaced; shifts %s' % (
            sec, len(rows), len(bad), ', '.join('%+#x x%d' % kv for kv in hist.most_common(6))))
        prev = None
        for want, va, name, obj in rows:
            d = va - want
            if d != prev and (d != 0 or a.all):
                print('   from %#x %+#x  %s (%s)' % (want, d, name[:60], obj))
            prev = d


if __name__ == '__main__':
    main(sys.argv[1:])
