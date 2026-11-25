r"""bindcheck_p3.py: re/experiments/p6col/bindcheck6.py for the P3 images (Utils, EffectManagers, SimData): every
report binding whose symbol's member name does not appear within 12 lines below its annotation (also the
annotation line itself, for the one-line `// FUNCTION: X 0x.. ??_G...` lists)."""
import glob
import json
import os
import re

ROOT = r'E:\SH3'


def member(sym):
    m = re.match(r'\?\?([0-9A-Z_]+)\?\$?([A-Za-z_0-9]+)|\?\?([01])([A-Za-z_0-9]+)@|\?([A-Za-z_0-9]+)@', sym)
    if not m:
        return None
    if m.group(3):
        return m.group(4)
    if m.group(5):
        return m.group(5)
    return None


bad = 0
for img in ('utils', 'effectmanagers', 'simdata'):
    rroot = os.environ.get('P3_REP', os.path.join(ROOT, 're', 'progress'))
    for rp in sorted(glob.glob(os.path.join(rroot, img, '**', '*.json'), recursive=True)):
        rel = os.path.relpath(rp, os.path.join(rroot, img))
        src = os.path.join(ROOT, 'src', 'silenthunter_root', os.path.splitext(rel)[0] + '.cpp')
        if not os.path.exists(src):
            continue
        lines = open(src, encoding='latin1').read().splitlines()
        for f in json.load(open(rp))['functions']:
            nm, ln = member(f['symbol']), f['line']
            win = ' '.join(lines[ln - 1:ln + 12])
            if nm and nm not in win:
                bad += 1
                print('%s %s %s line %d %s %s: "%s" not below' % (img, os.path.basename(src), f['address'], ln,
                                                                 f['status'], f['symbol'][:70], nm))
print('%d suspect binding(s)' % bad)
