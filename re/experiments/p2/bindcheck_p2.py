"""bindcheck_p2.py IMAGE... : re/experiments/p6col/bindcheck6.py's check for package p2's images: every report
binding whose member name does not appear within 12 source lines below its annotation (and, per --diff-only,
only DIFF rows)."""
import glob, json, os, sys
sys.path.insert(0, 'E:/SH3/re/experiments/p6col')
from bindcheck6 import member
SRC = 'E:/SH3/src/silenthunter_root'
only_diff = '--diff-only' in sys.argv
bad = 0
for img in [a for a in sys.argv[1:] if not a.startswith('--')]:
    for p in sorted(glob.glob('E:/SH3/re/progress/%s/**/*.json' % img, recursive=True)):
        rep = json.load(open(p))
        cpp = os.path.join(SRC, rep['tu'].replace('\\', '/'))
        if not os.path.exists(cpp):
            continue
        lines = open(cpp, encoding='latin1').read().splitlines()
        for f in rep['functions']:
            if only_diff and f['status'] == 'MATCH':
                continue
            nm = member(f.get('symbol') or '')
            ln = f['line']
            win = ' '.join(lines[ln:ln + 12])
            if nm and nm not in win:
                bad += 1
                print('%s %s %s line %d %s %s: "%s"' % (img, os.path.basename(cpp), f['address'], ln, f['status'],
                                                       f['symbol'][:70], nm))
print('%d suspect binding(s)' % bad)
