r"""bindcheck5.py [TU...]: P5 adaptation of re/experiments/p6col/bindcheck6.py for SH3Controllers: every report
binding whose symbol's member name does not appear in the source within 12 lines below its annotation (a likely
sh3match similarity misbind: an annotation followed by a comment block bound to an unrelated function)."""
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, '..', 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Controllers')
REP = os.path.join(ROOT, 'progress', 'sh3controllers', 'silenthunter3', 'src', 'SH3Controllers')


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
    tus = argv or sorted(os.path.basename(p)[:-5] for p in glob.glob(os.path.join(REP, '*.json')))
    bad = 0
    for tu in tus:
        rep = json.load(open(os.path.join(REP, tu + '.json')))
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
