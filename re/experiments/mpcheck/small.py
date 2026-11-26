"""small.py REPORT_DIR: sh3match over every Multiplayer TU into REPORT_DIR (SH3MATCH_REPORT_DIR), then print
{address: status} per TU as JSON to REPORT_DIR/summary.json.  mpcheck before/after helper."""
import glob
import json
import os
import subprocess
import sys

ROOT = r'E:\SH3'
MP = os.path.join(ROOT, r'src\silenthunter_root\silenthunter3\src\Multiplayer')
out = sys.argv[1]
env = dict(os.environ, SH3MATCH_REPORT_DIR=out)
tus = sorted(glob.glob(os.path.join(MP, '**', '*.cpp'), recursive=True))
for tu in tus:
    try:
        r = subprocess.run([sys.executable, '-I', os.path.join(ROOT, r're\tools\sh3match.py'), tu], env=env,
                           capture_output=True, text=True, timeout=300)
        last = (r.stdout.strip().splitlines() or ['?'])[-1]
    except subprocess.TimeoutExpired:
        last = 'TIMEOUT'
    print(os.path.relpath(tu, MP), '|', last)
summ = {}
for f in glob.glob(os.path.join(out, '**', '*.json'), recursive=True):
    if f.endswith('summary.json'):
        continue
    try:
        d = json.load(open(f))
    except Exception:
        continue
    fns = d.get('functions') if isinstance(d, dict) else None
    if isinstance(fns, list):
        summ[os.path.relpath(f, out)] = {str(x.get('address')): x.get('status') for x in fns if isinstance(x, dict)}
json.dump(summ, open(os.path.join(out, 'summary.json'), 'w'), indent=1, sort_keys=True)
n = sum(1 for t in summ.values() for s in t.values() if s == 'MATCH')
print('TUs', len(tus), 'reports', len(summ), 'MATCH', n)
