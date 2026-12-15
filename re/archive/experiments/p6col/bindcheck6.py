r"""bindcheck6.py [TU...]: for the P6 TUs, every report binding whose symbol's member name does not appear in the
source within 12 lines below its annotation (a likely similarity misbind of sh3match: an annotation followed by a
comment block can be bound to an unrelated function).  Annotations of the in-class / compiler-generated lists
(an annotation followed by a one-line comment naming the member) are checked against that comment."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, '..', 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Collisions')
sys.path.insert(0, HERE)
import runcases  # noqa: E402


def member(sym):
    m = re.match(r'\?\?([0-9A-Z_]+)\?\$?([A-Za-z_0-9]+)|\?\?([01])([A-Za-z_0-9]+)@|\?([A-Za-z_0-9]+)@', sym)
    if not m:
        return None
    if m.group(3):
        return m.group(4)
    if m.group(5):
        return m.group(5)
    return None


def main(argv):
    tus = argv or runcases.TUS
    bad = 0
    for tu in tus:
        rep = json.load(open(os.path.join(ROOT, 'progress', 'sh3collisions', 'silenthunter3', 'src', 'SH3Collisions',
                                          tu + '.json')))
        lines = open(os.path.join(SRC, tu + '.cpp'), encoding='latin1').read().splitlines()
        for f in rep['functions']:
            nm = member(f['symbol'])
            ln = f['line']
            win = ' '.join(lines[ln:ln + 12])
            if nm and nm not in win:
                bad += 1
                print('%s %s line %d %s %s: "%s" not below the annotation' % (tu, f['address'], ln, f['status'],
                                                                             f['symbol'][:60], nm))
    print('%d suspect binding(s)' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
