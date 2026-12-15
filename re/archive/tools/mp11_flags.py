"""Multiplayer.act (eleventh pass): compare the controller TUs' sh3match results under two flag sets.

Usage: python re/tools/mp11_flags.py "FLAGS_A" "FLAGS_B" [TU..]

Runs in the mp11_work scratch copy (E:\\SH3\\build\\mp11s\\Multiplayer; `mp11_work.py init` first): sets the
top-level scratch build.json's "flags" to each value in turn, runs sh3match on every controller TU of
layouts/multiplayer.py SPLICE_TUS (or the TUs given) and prints the MATCH count per TU and every function whose
status differs between the two runs.  The live build.json is never touched; the scratch build.json is restored.
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'layouts'))
from multiplayer import SPLICE_TUS  # noqa: E402

SCRATCH = r'E:\SH3\build\mp11s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp11'


def run(tu):
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SCRATCH, tu)],
                       capture_output=True, text=True, env=env)
    st = {}
    for ln in (r.stdout + r.stderr).splitlines():
        if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
            st[ln[6:14]] = ln[:5].strip()
    m = re.search(r'(\d+)/(\d+) annotated', r.stdout)
    return (m.group(0) if m else 'FAILED'), st


def main(argv):
    fa, fb = argv[0], argv[1]
    tus = argv[2:] or [t for t in SPLICE_TUS if '\\' not in t]
    bj = os.path.join(SCRATCH, 'build.json')
    orig = open(bj, 'rb').read()
    res = {}
    try:
        for flags in (fa, fb):
            cfg = json.loads(orig)
            cfg['flags'] = flags
            open(bj, 'w').write(json.dumps(cfg, indent=1))
            res[flags] = {t: run(t) for t in tus}
    finally:
        open(bj, 'wb').write(orig)
    for t in tus:
        (ca, sa), (cb, sb) = res[fa][t], res[fb][t]
        diff = ['%s %s->%s' % (a, sa.get(a), sb.get(a)) for a in sorted(set(sa) | set(sb)) if sa.get(a) != sb.get(a)]
        print('%-22s %-22s %-22s %s' % (t, ca, cb, ' '.join(diff)))


if __name__ == '__main__':
    main(sys.argv[1:])
