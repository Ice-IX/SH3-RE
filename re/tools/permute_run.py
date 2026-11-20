r"""permute_run.py: run permute.py over the sh3.exe DIFFs in rank order (re/progress/sh3exe_diff_rank.md).

    permute_run.py [--check] [--from N] [--to N] [--only ADDR,..] [--minutes M] [--big-minutes M] [--big-size B]
                   [--parallel P] [--jobs J] [--guide] [--devices] [--skip-done]
--check runs the parse/print/scratch round trip only (P at once, one compile each).  A search run gives each function
--minutes (default 20), functions whose original extent is at least --big-size bytes (default 2000) --big-minutes
(default 35); searches run one after another with permute.py's 4 compile jobs (cl's parallelism stays <= 4).
Writes E:\SH3\build\permute\results\<addr>\ (see permute.py) and appends one line per function to
E:\SH3\build\permute\results\runs.jsonl (--check: checks.jsonl).  --jobs J is passed to permute.py
(default 4); --skip-done skips functions whose summary.json says "searched"; --from/--to select rank rows,
--only a comma-separated address list.  While E:\SH3\build\permute\PAUSE exists no new search starts.
Environment: PERMUTE_RESULTS overrides the results directory (a second pass can write elsewhere).
"""
import argparse
import concurrent.futures as cf
import json
import os
import re
import subprocess
import sys
import time

RANK = r'E:\SH3\re\progress\sh3exe_diff_rank.md'
SRC = r'E:\SH3\src\silenthunter_root'
OUT = os.environ.get('PERMUTE_RESULTS') or r'E:\SH3\build\permute\results'   # a second pass can write elsewhere
HERE = os.path.dirname(os.path.abspath(__file__))


def rank_rows():
    rows = []
    for l in open(RANK, encoding='utf-8'):
        m = re.match(r'\|\s*(\d+)\s*\|\s*0x([0-9a-f]+)\s*\|\s*([^|]+?)\s*\|\s*`([^`]+)`\s*\|\s*(\d+)\s*\|\s*(\d+)\s*\|', l)
        if m:
            rows.append({'rank': int(m.group(1)), 'addr': m.group(2), 'tu': m.group(3), 'symbol': m.group(4),
                         'ours': int(m.group(5)), 'orig': int(m.group(6))})
    return rows


def tu_path(name):
    for root, dirs, files in os.walk(os.path.join(SRC, 'silenthunter3', 'src')):
        for f in files:
            if f.lower() == name.lower():
                return os.path.join(root, f)
    return None


def find_paths(rows):
    import glob
    prog = {}
    for p in glob.glob(r'E:\SH3\re\progress\sh3exe\**\*.json', recursive=True):
        d = json.load(open(p))
        for f in d['functions']:
            prog[f['address'].lower().lstrip('0')] = d['tu']
    for r in rows:
        tu = prog.get(r['addr'].lstrip('0'))
        r['cpp'] = os.path.join(SRC, tu) if tu else tu_path(r['tu'])
    return rows


PAUSE = r'E:\SH3\build\permute\PAUSE'


def run_one(r, a, check):
    """Run permute.py on one rank row (search or --check) and return its log record (with the printed summary)."""
    while os.path.exists(PAUSE) and not check:
        time.sleep(5)
    out = os.path.join(OUT, '%08x' % int(r['addr'], 16))
    cmd = [sys.executable, os.path.join(HERE, 'permute.py'), r['cpp'], r['addr'], '--out', out]
    if check:
        cmd += ['--check', '--tag', 'chk_%s' % r['addr']]
    else:
        mins = a.big_minutes if r['orig'] >= a.big_size else a.minutes
        cmd += ['--minutes', str(mins), '--seed', str(int(r['addr'], 16)), '--jobs', str(a.jobs)]
        if a.guide:
            cmd.append('--guide')
        if a.devices:
            cmd.append('--devices')
    t0 = time.time()
    if not check:
        with open(os.path.join(OUT, 'CURRENT'), 'w') as f:
            f.write('%s %s %s\n' % (r['addr'], r['cpp'], time.strftime('%Y-%m-%d %H:%M:%S')))
    p = subprocess.run(cmd, capture_output=True, text=True)
    summ = None
    for l in reversed(p.stdout.splitlines()):
        if l.startswith('{'):
            try:
                summ = json.loads(l)
            except ValueError:
                pass
            break
    rec = {'rank': r['rank'], 'addr': r['addr'], 'tu': r['tu'], 'check': check, 'rc': p.returncode,
           'secs': round(time.time() - t0), 'summary': summ}
    if summ is None:
        rec['err'] = (p.stdout[-1500:] + p.stderr[-1500:])
    return rec


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--from', dest='frm', type=int, default=1)
    ap.add_argument('--to', type=int, default=999)
    ap.add_argument('--only')
    ap.add_argument('--minutes', type=float, default=20)
    ap.add_argument('--big-minutes', type=float, default=35)
    ap.add_argument('--big-size', type=int, default=2000)
    ap.add_argument('--parallel', type=int, default=4)
    ap.add_argument('--jobs', type=int, default=4, help='permute.py compile jobs per search (<= 4)')
    ap.add_argument('--guide', action='store_true')
    ap.add_argument('--devices', action='store_true')
    ap.add_argument('--skip-done', action='store_true')
    a = ap.parse_args()
    rows = find_paths(rank_rows())
    rows = [r for r in rows if a.frm <= r['rank'] <= a.to]
    if a.only:
        want = {x.lower().replace('0x', '').lstrip('0') for x in a.only.split(',')}
        rows = [r for r in rows if r['addr'].lstrip('0') in want]
    if a.skip_done and not a.check:
        def done(r):
            p = os.path.join(OUT, '%08x' % int(r['addr'], 16), 'summary.json')
            try:
                return json.load(open(p)).get('status') == 'searched'
            except (OSError, ValueError):
                return False
        rows = [r for r in rows if not done(r)]
    os.makedirs(OUT, exist_ok=True)
    log = open(os.path.join(OUT, 'checks.jsonl' if a.check else 'runs.jsonl'), 'a')
    par = min(a.parallel, 4) if a.check else 1
    with cf.ThreadPoolExecutor(par) as ex:
        for rec in ex.map(lambda r: run_one(r, a, a.check), rows):
            log.write(json.dumps(rec) + '\n')
            log.flush()
            s = rec['summary'] or {}
            print('#%-3d %s %-28s %-32s base %s best %s rec %s %ss' % (rec['rank'], rec['addr'], rec['tu'][:28],
                  str(s.get('status'))[:32], s.get('baseline'), s.get('best'), s.get('recorded'), rec['secs']), flush=True)


if __name__ == '__main__':
    main()
