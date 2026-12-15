r"""sweep.py IMAGE NEW_DLL OUTDIR [--cases N] [--only ADDR,...] [--extra "ARGS"]: triage run of p4emu.py over every
DIFF function of IMAGE (re/progress reports), one subprocess each, a JSON per function in OUTDIR, one line each."""
import argparse
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.join(HERE, '..', '..')


def diffs(image):
    out = []
    for f in glob.glob(os.path.join(RE, 'progress', image, '**', '*.json'), recursive=True):
        for x in json.load(open(f))['functions']:
            if x.get('status') != 'MATCH':
                out.append((x['address'], x['symbol'], os.path.basename(f)))
    return sorted(set(out))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('new')
    ap.add_argument('outdir')
    ap.add_argument('--cases', type=int, default=40)
    ap.add_argument('--only', default='')
    ap.add_argument('--extra', default='')
    a = ap.parse_args(argv)
    os.makedirs(a.outdir, exist_ok=True)
    only = set(x.lower() for x in a.only.split(',') if x)
    for addr, sym, tu in diffs(a.image):
        if only and addr not in only:
            continue
        js = os.path.join(a.outdir, addr + '.json')
        cmd = [sys.executable, os.path.join(HERE, 'p4emu.py'), addr, '--image', a.image, '--new', a.new,
               '--cases', str(a.cases), '--json', js, '--show', '1'] + a.extra.split()
        try:
            p = subprocess.run(cmd, capture_output=True, text=True, timeout=1800)
            lines = (p.stdout + p.stderr).strip().splitlines()
        except subprocess.TimeoutExpired:
            lines = ['TIMEOUT (sweep)']
        last = lines[-1] if lines else ''
        ex = ''
        if os.path.exists(js):
            d = json.load(open(js))
            if d.get('examples'):
                ex = ' | '.join(d['examples'][0]['diffs'])[:300]
        print('%s %-12s %-50s %s %s' % (addr, tu[:-5], sym[:50], last.strip()[:150], ex), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
