r"""bindcheck7.py [--reports ROOT] [TU...]: p6's bindcheck6.py for the P7 TUs, on a report root of choice (a fresh
SH3MATCH_REPORT_DIR run, so the line numbers are the current source's): every report binding whose symbol's member
name does not appear in the source within 12 lines below its annotation is printed (a likely misbind: an
annotation followed by a comment block can be bound to an unrelated function)."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, '..', 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Collisions')
TUS = ['SH3ColManager', 'SH3CollisionEffects', 'SH3ZonesCtrl', 'SH3ZonesProps', 'DamageMessages']


def member(sym):
    m = re.match(r'\?\?([01])([A-Za-z_0-9]+)@|\?\?_[0-9A-Z]|\?([A-Za-z_0-9]+)@', sym)
    if not m:
        return None
    return m.group(2) or m.group(3)


def main(argv):
    root = os.path.join(ROOT, 'progress')
    if argv[:1] == ['--reports']:
        root, argv = argv[1], argv[2:]
    bad = 0
    for tu in argv or TUS:
        rep = json.load(open(os.path.join(root, 'sh3collisions', 'silenthunter3', 'src', 'SH3Collisions', tu + '.json')))
        lines = open(os.path.join(SRC, tu + '.cpp'), encoding='latin1').read().splitlines()
        for f in rep['functions']:
            nm = member(f['symbol'])
            ln = f['line']
            win = ' '.join(lines[ln:ln + 12])
            if nm and nm not in win:
                bad += 1
                print('%s %s line %d %s %s: "%s" not below the annotation' % (tu, f['address'], ln, f['status'],
                                                                             f['symbol'][:70], nm))
    print('%d suspect binding(s)' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
