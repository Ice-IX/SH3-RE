"""Multiplayer.act (fifteenth pass): sh3match every Multiplayer TU of the mp15_work scratch copy (or the TUs named)
in parallel and compare the MATCH counts with the live tree's progress reports.

Usage: python re/tools/mp15_all.py [TU.cpp ..]     (paths relative to the project, e.g. GameService\\Source\\GSLink.cpp)
"""
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
SCRATCH = r'E:\SH3\build\mp15s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp15'
PROGRESS = os.path.join(RE, 'progress', 'multiplayer', 'silenthunter3', 'src', 'Multiplayer')


def tus():
    out = []
    for root, _, files in os.walk(SCRATCH):
        for f in files:
            if f.endswith('.cpp') and f != 'StdAfx.cpp':
                out.append(os.path.relpath(os.path.join(root, f), SCRATCH))
    return sorted(out)


def live(tu):
    p = os.path.join(PROGRESS, os.path.splitext(tu)[0] + '.json')
    if not os.path.exists(p):
        return None
    fs = json.load(open(p))['functions']
    return sum(1 for r in fs if r['status'] == 'MATCH'), len(fs)


def run(tu):
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SCRATCH, tu)],
                       capture_output=True, text=True, env=env)
    m = re.search(r'(\d+)/(\d+) annotated', r.stdout + r.stderr)
    return (int(m.group(1)), int(m.group(2))) if m else None


def main(argv):
    names = argv or tus()
    with ThreadPoolExecutor(max_workers=6) as ex:
        res = list(ex.map(run, names))
    tot_new = tot_old = 0
    for tu, r in zip(names, res):
        old = live(tu)
        tot_new += r[0] if r else 0
        tot_old += old[0] if old else 0
        flag = '' if (r and old and r[0] == old[0] and r[1] == old[1]) else '   <--'
        print('%-45s %-9s live %s%s' % (tu, '%d/%d' % r if r else 'FAILED', '%d/%d' % old if old else '-', flag))
    print('MATCH total: scratch %d, live %d' % (tot_new, tot_old))


if __name__ == '__main__':
    main(sys.argv[1:])
