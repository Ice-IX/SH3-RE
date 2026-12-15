"""triage.py NEW [--cases N] [--jobs J] [FUNC...]: plain emucheck (generated inputs, reads compared) of every
DIFF function of the P7 TUs (SH3ColManager, SH3CollisionEffects, SH3ZonesCtrl, SH3ZonesProps,
DamageMessages) against NEW; prints one summary line per function.  First triage only: the evidence runs
are in cases.txt (run by runcases.py)."""
import concurrent.futures as cf
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
TUS = ['AIAirplane', 'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'SimMessages', 'SimNet',
       'SimNetEx']


def diff_funcs():
    out = []
    d = os.path.join(ROOT, 'progress', 'sh3sim', 'silenthunter3', 'src', 'SH3Sim')
    for t in TUS:
        for f in json.load(open(os.path.join(d, t + '.ltcg.json')))['functions']:
            if f['status'] == 'DIFF':
                out.append((t, f['address'], f['symbol']))
    return out


def one(new, sym, cases, extra):
    cmd = [sys.executable, os.path.join(HERE, 'ec.py'), sym, '--new', new, '--cases', str(cases)] + extra
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
    except subprocess.TimeoutExpired:
        return -2, 'triage timeout (900 s)'
    lines = [l for l in p.stdout.splitlines() if 'cases:' in l or 'DIFFERENT' in l or 'error' in l.lower()]
    return p.returncode, (lines[-1].strip() if lines else (p.stdout + p.stderr).strip()[-300:])


def main(argv):
    new = argv[0]
    cases, jobs, want, extra = 40, 3, [], []
    i = 1
    while i < len(argv):
        if argv[i] == '--cases':
            cases = int(argv[i + 1]); i += 2
        elif argv[i] == '--jobs':
            jobs = int(argv[i + 1]); i += 2
        elif argv[i] == '--x':          # (P10) an extra ec.py argument for every run, e.g. --x --follow-tree --x 3
            extra.append(argv[i + 1]); i += 2
        else:
            want.append(argv[i]); i += 1
    fs = [f for f in diff_funcs() if not want or f[2] in want or f[1] in want]
    with cf.ThreadPoolExecutor(jobs) as ex:
        futs = {ex.submit(one, new, a, cases, extra): (t, a, s) for t, a, s in fs}
        for fu in cf.as_completed(futs):
            t, a, s = futs[fu]
            try:
                rc, line = fu.result()
            except Exception as e:  # noqa: BLE001
                rc, line = -1, repr(e)
            print('%s %s %-60s rc=%d %s' % (t, a, s[:60], rc, line), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
