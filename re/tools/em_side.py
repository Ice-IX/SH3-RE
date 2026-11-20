"""EffectManagers.act helper: original function starts (sm_dis --funcs) next to a relink map's
symbols, both in address order, for one range.  Ours: every distinct address in the map's public
symbol list (first name and object shown; ICF-shared addresses list the object count).

Usage: python em_side.py <map file> <lo> <hi> [--image NAME]
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def ours(mapfile, lo, hi):
    at = {}
    for line in open(mapfile, encoding='latin1'):
        if 'Static symbols' in line:
            break
        m = re.match(r'\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s.*?(\S+)\s*$', line)
        if m:
            a = int(m.group(2), 16)
            if lo <= a < hi:
                at.setdefault(a, []).append((m.group(1), m.group(3)))
    return at


def main(argv):
    name = 'EffectManagers'
    if '--image' in argv:
        i = argv.index('--image'); name = argv[i + 1]; argv = argv[:i] + argv[i + 2:]
    lo, hi = int(argv[1], 16), int(argv[2], 16)
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sm_dis.py'), '--image', name, '--funcs'],
                         capture_output=True, text=True).stdout
    orig = [(int(l.split()[0], 16), int(l.split()[1], 16)) for l in out.splitlines() if l.strip()]
    orig = [x for x in orig if lo <= x[0] < hi]
    o = ours(argv[0], lo, hi)
    oa = sorted(o)
    n = max(len(orig), len(oa))
    for i in range(n):
        left = '%08x %4x' % orig[i] if i < len(orig) else ' ' * 13
        if i < len(oa):
            a = oa[i]
            nxt = oa[i + 1] if i + 1 < len(oa) else hi
            objs = sorted({x[1] for x in o[a]})
            right = '%08x %4x %-22s %s' % (a, nxt - a, ','.join(x.replace('.obj', '') for x in objs)[:22],
                                           o[a][0][0][:70])
        else:
            right = ''
        print(left, '|', right)


if __name__ == '__main__':
    main(sys.argv[1:])
