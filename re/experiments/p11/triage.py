"""triage.py [FILTER]: a first generic emucheck pass over every DIFF / STUB function of Sound.act (20 cases,
generated inputs, `this` a generated object): which ones differ already with generic inputs.  Not evidence on
its own (generic inputs make flags true); the per-function harnesses are.  Prints one line per function."""
import glob
import json
import subprocess
import sys

OUT = 'E:/SH3/build/p11/out'
flt = sys.argv[1] if len(sys.argv) > 1 else ''
rows = []
for p in glob.glob('E:/SH3/re/progress/sound/**/*.json', recursive=True):
    for f in json.load(open(p))['functions']:
        if f['status'] != 'MATCH' and flt in f['symbol']:
            rows.append((f['address'], f['symbol']))
for a, sym in sorted(rows):
    import os
    dll = os.environ.get('P11_DLL', OUT + '/Sound.act')
    cmd = ['sh', 'E:/SH3/re/experiments/p11/cov.sh', OUT + '/log/triage.log', 'sound', dll, sym,
           '--cases', '20', '--ecx', 'p']
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
    out = (r.stdout + r.stderr).strip().splitlines()
    summ = [o for o in out if ' cases: ' in o]
    diff = [o for o in out if 'DIFFERENT:' in o][:1]
    print('%s %-60s %s' % (a, sym[:60], (summ[-1][:150] if summ else (out[-1][:200] if out else '?'))), flush=True)
    for d in diff:
        print('      ' + d[:400], flush=True)
