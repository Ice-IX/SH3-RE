"""Multiplayer.act (eighteenth pass): the differing listing lines of scratch TU functions without the relocation
noise (calls, pushed/loaded addresses that only differ by the unrelocated field).

Usage: python re/tools/mp18_diff.py TU ADDR [ADDR..]     (TU relative to the scratch project, as mp18_tools.py work)
Environment: MP18_LINES (maximum differing lines printed per function, default 40).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SCRATCH = r'E:\SH3\build\mp18s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp18'


def norm(s):
    s = re.sub(r'^\s*[0-9a-f]{4}\s+[0-9a-f]+\s+', '', s)
    return re.sub(r'0x[0-9a-f]+|\b0\b', 'N', s).strip()


def main(argv):
    tu, addrs = argv[0], [a.lower().replace('0x', '') for a in argv[1:]]
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SCRATCH, tu), '--show'],
                       capture_output=True, text=True, env=env)
    on = False
    lim = int(os.environ.get('MP18_LINES', '40'))
    n = 0
    for ln in (r.stdout + r.stderr).splitlines():
        if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
            on = ln[6:14] in addrs and not ln.startswith('MATCH')
            if ln[6:14] in addrs:
                print(ln[:150])
                n = 0
        elif on and '!=' in ln:
            a, b = ln.split('!=', 1)
            if norm(a) != norm(b) and n < lim:
                print('   ', ln[:170])
                n += 1


if __name__ == '__main__':
    main(sys.argv[1:])
