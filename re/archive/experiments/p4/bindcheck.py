r"""bindcheck.py [IMAGE ...]: re/experiments/p6col/bindcheck6.py for the P4 images (particles, envsim): every report
binding whose symbol's member name does not appear in the source within 12 lines below its annotation (a likely
sh3match misbind: an annotation followed by a comment block bound to an unrelated function)."""
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRCROOT = os.path.join(ROOT, '..', 'src', 'silenthunter_root')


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
    bad = 0
    for image in argv or ['particles', 'envsim']:
        for rp in glob.glob(os.path.join(ROOT, 'progress', image, '**', '*.json'), recursive=True):
            rep = json.load(open(rp))
            src = os.path.join(SRCROOT, rep['tu']) if not os.path.isabs(rep['tu']) else rep['tu']
            if not os.path.exists(src):
                rel = os.path.relpath(rp, os.path.join(ROOT, 'progress', image))[:-5] + '.cpp'
                src = os.path.join(SRCROOT, rel)
            lines = open(src, encoding='latin1').read().splitlines()
            for f in rep['functions']:
                nm = member(f['symbol'])
                ln = f['line']
                win = ' '.join(lines[ln:ln + 12])
                if nm and nm not in win:
                    bad += 1
                    print('%s %s %s line %d %s %s: "%s" not below the annotation' % (
                        image, os.path.basename(src), f['address'], ln, f['status'], f['symbol'][:60], nm))
    print('%d suspect binding(s)' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
