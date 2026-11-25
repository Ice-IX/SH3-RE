r"""repcmp.py NEWROOT [OLDROOT]: compare the per-function status (and bytes / size) of every sh3match / ltcgmatch
report below NEWROOT (a private SH3MATCH_REPORT_DIR) with the same report below OLDROOT (default
re/progress).  Prints every function whose status or size changed and a summary.  Read only."""
import glob
import json
import os
import sys

ADDR = '--addr' in sys.argv
sys.argv = [x for x in sys.argv if x != '--addr']
new_root = sys.argv[1]
old_root = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..',
                                                              'progress')
changed = same = 0
if ADDR:                                # compare the status per ADDRESS (best of its annotations)
    rank = {'MATCH': 3}
    for p in glob.glob(os.path.join(new_root, '**', '*.json'), recursive=True):
        rel = os.path.relpath(p, new_root)
        q = os.path.join(old_root, rel)
        if not os.path.exists(q):
            continue

        def best(rep):
            out = {}
            for f in rep.get('functions', []):
                a, s = f['address'], f.get('status')
                if a not in out or rank.get(s, 0) > rank.get(out[a], 0):
                    out[a] = s
            return out
        o, n = best(json.load(open(q))), best(json.load(open(p)))
        for a in sorted(set(o) | set(n)):
            if o.get(a) != n.get(a):
                changed += 1
                print('%s %s: %s -> %s' % (rel, a, o.get(a), n.get(a)))
            else:
                same += 1
    print('%d addresses unchanged, %d changed' % (same, changed))
    sys.exit(0)
for p in glob.glob(os.path.join(new_root, '**', '*.json'), recursive=True):
    rel = os.path.relpath(p, new_root)
    q = os.path.join(old_root, rel)
    if not os.path.exists(q):
        print('NEW REPORT', rel)
        continue
    a, b = json.load(open(q)), json.load(open(p))
    old = {(f['address'], f.get('symbol')): f for f in a.get('functions', [])}
    for f in b.get('functions', []):
        k = (f['address'], f.get('symbol'))
        o = old.get(k)
        if o is None or o.get('status') != f.get('status') or o.get('size') != f.get('size'):
            changed += 1
            print('%s %s %s: %s -> %s (size %s -> %s)' % (rel, f['address'], (f.get('symbol') or '')[:70],
                                                          o and o.get('status'), f.get('status'),
                                                          o and o.get('size'), f.get('size')))
        else:
            same += 1
print('%d functions unchanged, %d changed' % (same, changed))
