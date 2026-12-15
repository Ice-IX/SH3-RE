"""EffectManagers.act helper: compare the function slot sizes (16-byte padded) of one object range
in the original (sm_dis --funcs starts) with the relink's (map file symbols), to see which functions
make an object longer or shorter.

Usage: python em_slotcmp.py <lo> <hi> <lo_new> <hi_new> [--image NAME]
"""
import collections
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    name = 'EffectManagers'
    if '--image' in argv:
        i = argv.index('--image'); name = argv[i + 1]; argv = argv[:i] + argv[i + 2:]
    lo, hi, lo2, hi2 = (int(x, 16) for x in argv[:4])
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sm_dis.py'), '--image', name, '--funcs'],
                         capture_output=True, text=True).stdout
    orig = [(int(l.split()[0], 16), int(l.split()[1], 16)) for l in out.splitlines() if l.strip()]
    A = [(a, s) for a, s in orig if lo <= a < hi]
    syms = {}
    mp = os.path.join(r'E:\SH3\build\relink', name.lower(), name + '.map')
    for l in open(mp, encoding='latin1'):
        p = l.split()
        if len(p) >= 4 and p[0].startswith('0001:'):
            try:
                a = int(p[2], 16)
            except ValueError:
                continue
            syms.setdefault(a, []).append(p[1])
    addrs = sorted(a for a in syms if not all(n.startswith('$L') for n in syms[a]))
    ours = []
    for i, a in enumerate(addrs):
        if lo2 <= a < hi2 and i + 1 < len(addrs):
            ours.append((a, addrs[i + 1] - a, syms[a][0][:70]))
    ca = collections.Counter(s for _, s in A)
    cb = collections.Counter(s for _, s, _ in ours)
    print('orig total %x (%d) ; ours total %x (%d)' % (sum(s for _, s in A), len(A), sum(s for _, s, _ in ours), len(ours)))
    print('orig-only', sorted('%x x%d' % kv for kv in (ca - cb).items()))
    print('ours-only', sorted('%x x%d' % kv for kv in (cb - ca).items()))
    for a, s, n in ours:
        if (cb - ca)[s]:
            print('  ours %x %4x %s' % (a, s, n))
    for a, s in A:
        if (ca - cb)[s]:
            print('  orig %x %4x' % (a, s))


if __name__ == '__main__':
    main(sys.argv[1:])
