"""EffectManagers.act helper: compare the multiset of function sizes (int3-delimited starts, as in
sm_fnorder.py) of the original and the relink inside an address range, to find which functions of a
TU are longer or shorter than the original's.

Usage: python em_slots.py [--image NAME] <lo> <hi> [<lo2> <hi2>]   (second range: the relink's, if it differs)
"""
import os
import sys
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sm_fnorder  # noqa: E402


def main(argv):
    name = 'EffectManagers'
    if '--image' in argv:
        i = argv.index('--image'); name = argv[i + 1]; argv = argv[:i] + argv[i + 2:]
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    lo2, hi2 = (int(argv[2], 16), int(argv[3], 16)) if len(argv) > 3 else (lo, hi)
    orig = r'E:\SH3\vanilla\steam\%s.act' % name
    new = os.path.join(r'E:\SH3\build\relink', name.lower(), '%s.act' % name)
    a = [(s, b) for s, b in sm_fnorder.starts(orig) if lo <= s < hi]
    b = [(s, b) for s, b in sm_fnorder.starts(new) if lo2 <= s < hi2]
    ca = Counter(len(x) for _, x in a)
    cb = Counter(len(x) for _, x in b)
    print('orig total %x (%d fns), new total %x (%d fns)' % (sum(len(x) for _, x in a), len(a), sum(len(x) for _, x in b), len(b)))
    print('only in orig:', ['%x@%x' % (len(x), s) for s, x in a if ca[len(x)] > cb[len(x)]])
    print('only in new: ', ['%x@%x' % (len(x), s) for s, x in b if cb[len(x)] > ca[len(x)]])


if __name__ == '__main__':
    main(sys.argv[1:])
