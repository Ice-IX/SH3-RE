"""Multiplayer.act (eleventh pass): try source variants of one function in the mp11_work scratch copy.

Usage: python re/tools/mp11_var.py TU VARIANTS.py ADDR [ADDR..]

TU is relative to the scratch project (E:\\SH3\\build\\mp11s\\Multiplayer, made by `mp11_work.py init`).
VARIANTS.py defines OLD (exact text in the scratch TU) and VARIANTS (replacement texts).  Each variant is
applied to the scratch TU, sh3match runs (reports under E:\\SH3\\build\\tmp_mp11\\rep), the status line of
every ADDR is printed, and the scratch TU is restored afterwards.  The live tree is never touched.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SCRATCH = r'E:\SH3\build\mp11s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp11'


def main(argv):
    tu, var, addrs = argv[0], argv[1], [a.lower().replace('0x', '') for a in argv[2:]]
    ns = {}
    exec(open(var).read(), ns)
    path = os.path.join(SCRATCH, tu)
    orig = open(path, 'rb').read()
    nl = b'\r\n' if b'\r\n' in orig else b'\n'
    old = ns['OLD'].replace('\r\n', '\n').encode('latin1').replace(b'\n', nl)
    if orig.count(old) != 1:
        sys.exit('OLD occurs %d times' % orig.count(old))
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    try:
        for k, v in enumerate(ns['VARIANTS']):
            new = v.replace('\r\n', '\n').encode('latin1').replace(b'\n', nl)
            open(path, 'wb').write(orig.replace(old, new))
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), path], capture_output=True,
                               text=True, env=env)
            out = r.stdout + r.stderr
            m = re.search(r'(\d+)/(\d+) annotated', out)
            lines = [ln[:110] for ln in out.splitlines() if ln[6:14] in addrs]
            print('variant %d: %s' % (k, m.group(0) if m else 'COMPILE FAILED'))
            for ln in lines:
                print('    ' + ln)
            if not m:
                print(out[-800:])
    finally:
        open(path, 'wb').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
