"""ltcgdiff.py A_DIR B_DIR: compare two ltcgmatch report trees of SH3Sim (*.ltcg.json): per function address the
status (MATCH / DIFF / ...), similarity and byte-difference count; prints every function that changed.  (N2:
the hooks under SH3SIM_CP must leave the byte-level reports as they are.)"""
import glob
import json
import os
import sys


def load(d):
    out = {}
    for p in glob.glob(os.path.join(d, '**', '*.ltcg.json'), recursive=True):
        rep = json.load(open(p))
        for f in rep.get('functions', []):
            out[(os.path.basename(p), f.get('address'))] = (f.get('status'), f.get('similarity'),
                                                             f.get('byte_diffs'), f.get('symbol'))
    return out


a, b = load(sys.argv[1]), load(sys.argv[2])
ch = [(k, a.get(k), b.get(k)) for k in sorted(set(a) | set(b), key=str) if a.get(k) != b.get(k)]
print('%d functions in A, %d in B, %d changed' % (len(a), len(b), len(ch)))
for k, x, y in ch[:50]:
    print('  %s %s: %s -> %s' % (k[0], k[1], x, y))
