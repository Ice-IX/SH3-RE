r"""p6review.py [--apply]: adds the P6 review verdict lines (docs/dll-rebuild/P6.md) to
re/tools/data/func_eq/sh3collisions.json.  Every P6 DIFF function that has an emucheck evidence line gets a
"review" line; the functions proven by review (emulation differs only by a documented, behaviour-neutral
artefact) get their entry here with the verdict.  Without --apply it prints what it would write.
"""
import datetime
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import runcases  # noqa: E402

PATH = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3collisions.json')
DAY = datetime.date.today().isoformat()
GENERIC = ('review %s P6: side by side with the original (re/experiments/p6col/static.py: same calls in order, '
           'same virtual slots, constants and strings by value, data by name; control flow and NaN compare '
           'forms checked), evidence re/experiments/p6col/cases6.py (hand-made objects, flag products, 53- and '
           '24-bit, memory reads and x87 values compared) (docs/dll-rebuild/P6.md)' % DAY)

# functions whose evidence has a documented, behaviour-neutral remainder: {original address: verdict}
SPECIAL = {}


def load_special():
    p = os.path.join(HERE, 'p6review_special.json')
    if os.path.exists(p):
        SPECIAL.update(json.load(open(p)))


def main(argv):
    load_special()
    data = json.load(open(PATH)) if os.path.exists(PATH) else {}
    mine = {a: s for t, a, s in runcases.diff_funcs()}
    out = []
    for a, sym in mine.items():
        e = data.get(a)
        has_emu = e and any(x.startswith('emucheck') for x in e.get('evidence', []))
        if a in SPECIAL:
            e = data.setdefault(a, {'symbol': sym, 'evidence': []})
            e['evidence'] = [x for x in e['evidence'] if not x.startswith('review') or 'P6' not in x]
            e['evidence'].append('review %s P6: %s' % (DAY, SPECIAL[a]))
            out.append((a, 'special'))
        elif has_emu:
            e['evidence'] = [x for x in e['evidence'] if not (x.startswith('review') and 'P6' in x)]
            e['evidence'].append(GENERIC)
            out.append((a, 'generic'))
    for a, k in out:
        print(a, mine[a][:60], k)
    print('%d entries' % len(out))
    if '--apply' in argv:
        with open(PATH, 'w', newline='\n') as f:
            json.dump(data, f, indent=1, sort_keys=True)
            f.write('\n')


if __name__ == '__main__':
    main(sys.argv[1:])
