"""Print a splice layout's TU ranges (tools/cb_splice.py tu_ranges) and, after a relink into
--out, the failed TUs and per-TU symbol counts.

Usage: cb_splicedbg.py <layout.py> [--tus N]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import relink  # noqa: E402


def main(argv):
    lay = relink.load_layout(argv[0])
    sp = getattr(lay, 'SPLICE', None)
    if sp is None:
        print('no splice (CB_COMPILED=none?)')
        return
    n = int(argv[argv.index('--tus') + 1]) if '--tus' in argv else len(sp.tus)
    for w in sp.warnings[:20]:
        print('warning:', w)
    for t, lo, hi in sp.tus[:n]:
        r = sp.ranges[t]
        print('%-20s ' % t + '  '.join('%s %x-%x' % (k.replace('.text$', ''), a, b) for k, (a, b) in sorted(r.items())))


if __name__ == '__main__':
    main(sys.argv[1:])
