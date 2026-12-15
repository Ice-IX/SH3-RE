"""Multiplayer.act: which function starts in a range are claimed by a reconstructed TU.

Usage: python re/tools/mp5_gaps.py LO HI [--open]

Lists every function start in [LO, HI) (sm_dis.py --funcs: the Ghidra export plus int3-padded
starts) with its size and the status/TU from the sh3match reports under
re/progress/multiplayer (MATCH, DIFF, STUB, or '-' when no TU annotates it).  --open prints only
the starts that are not MATCH.
"""
import glob
import json
import os
import subprocess
import sys

RE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def claims():
    """{original address: (status, TU)} from the Multiplayer sh3match reports (a MATCH wins)."""
    out = {}
    for p in glob.glob(os.path.join(RE, 'progress', 'multiplayer', '**', '*.json'), recursive=True):
        d = json.load(open(p))
        tu = os.path.basename(p)[:-5]
        for f in d.get('functions', []):
            a = int(f['address'], 16)
            st = f['status']
            if f.get('kind') == 'STUB' and st != 'MATCH':
                st = 'STUB'
            if a not in out or out[a][0] != 'MATCH':
                out[a] = (st, tu)
    return out


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    only_open = '--open' in argv
    r = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sm_dis.py'), '--image',
                        'Multiplayer', '--funcs'], capture_output=True, text=True).stdout
    cl = claims()
    for line in r.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        try:
            a, n = int(parts[0], 16), int(parts[1], 16)
        except ValueError:
            continue
        if not lo <= a < hi:
            continue
        st, tu = cl.get(a, ('-', ''))
        if only_open and st == 'MATCH':
            continue
        print('%08x %5x  %-5s %s %s' % (a, n, st, tu, ' '.join(parts[2:])))


if __name__ == '__main__':
    main(sys.argv[1:])
