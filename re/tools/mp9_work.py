"""Multiplayer.act scratch work copy (ninth pass): mp8_work.py extended to the nested library projects.

Usage:
  python re/tools/mp9_work.py init                  copy src/.../Multiplayer (whole tree) to the scratch
  python re/tools/mp9_work.py run TU.cpp [ADDR..]   sh3match the scratch TU (path relative to the project,
                                                    e.g. GameService\\Source\\GameServer.cpp); DIFF/STUB
                                                    lines (or the differing listing lines of each ADDR)
  python re/tools/mp9_work.py push FILE..           copy scratch files back to the live project
  python re/tools/mp9_work.py clean                 delete the scratch copy and the reports

The scratch copy is E:\\SH3\\build\\mp9s\\Multiplayer (outside src).  Every build.json in it has its
relative includes re-rooted to absolute paths and its live directory appended, so "../Kernel/Kernel.h"
and the project headers still resolve; `__FILE__` (.\\Source\\X.cpp) does not depend on the location.
Reports go to E:\\SH3\\build\\tmp_mp9\\rep.  MP9_LINES sets the listing length.
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Multiplayer'
SCRATCH = r'E:\SH3\build\mp9s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp9'


def init():
    shutil.rmtree(SCRATCH, ignore_errors=True)
    shutil.copytree(PROJ, SCRATCH)
    reroot()


def reroot():
    """Rewrite every scratch build.json: includes made absolute against the live tree, plus the
    live directory and its subdirectories appended."""
    for root, _, files in os.walk(SCRATCH):
        if 'build.json' not in files:
            continue
        live = os.path.join(PROJ, os.path.relpath(root, SCRATCH))
        p = os.path.join(root, 'build.json')
        cfg = json.load(open(os.path.join(live, 'build.json')))
        # the live directory and its subdirectories come last: a scratch header still wins (quoted
        # includes search the includer's directory first), and "../../../Kernel/Kernel.h" written
        # relative to a nested header resolves against the live tree
        subs = [os.path.normpath(r) for r, _, _ in os.walk(live)]
        cfg['includes'] = [os.path.normpath(os.path.join(live, i)) + '\\' for i in cfg.get('includes', [])] + subs
        json.dump(cfg, open(p, 'w'), indent=1)


def run(tu, addrs):
    """sh3match the scratch TU (private TEMP and report dir); print totals and DIFF/STUB lines,
    or the differing listing lines of each address in addrs."""
    os.makedirs(TMP, exist_ok=True)
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SCRATCH, tu)]
                       + (['--show'] if addrs else []), capture_output=True, text=True, env=env)
    out = r.stdout + r.stderr
    m = re.search(r'(\d+)/(\d+) annotated', out)
    if not m:
        print(out[-3000:])
        return
    lim = int(os.environ.get('MP9_LINES', '60'))
    for a in addrs:
        a = a.lower().replace('0x', '')
        blk, on = [], False
        for ln in out.splitlines():
            if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
                on = ln[6:14] == a and not ln.startswith('MATCH')
            elif on and ('!=' in ln or ln.startswith('      ')):
                blk.append(ln[:150])
        print('\n'.join(blk[:lim]))
    for ln in out.splitlines():
        if ln[:4] in ('DIFF', 'STUB', 'CONS', 'MISS') or (addrs and ln[6:14] in [x.lower().replace('0x', '') for x in addrs]):
            print('   ', ln[:160])
    print('%s: %s' % (tu, m.group(0)))


def push(files):
    for f in files:
        d = os.path.join(PROJ, f)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy(os.path.join(SCRATCH, f), d)
        print('pushed', f)


def main(argv):
    if argv[0] == 'init':
        init()
    elif argv[0] == 'reroot':
        reroot()
    elif argv[0] == 'run':
        run(argv[1], argv[2:])
    elif argv[0] == 'push':
        push(argv[1:])
    elif argv[0] == 'clean':
        shutil.rmtree(os.path.dirname(SCRATCH), ignore_errors=True)
        shutil.rmtree(os.path.join(TMP, 'rep'), ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
