"""Multiplayer.act (fourteenth pass): mp11_var.py on the mp14_work scratch copy (E:\\SH3\\build\\mp14s), with
the whole status line of each ADDR (similarity and byte diffs) and an optional listing.

Usage: python re/tools/mp14_var.py TU VARIANTS.py ADDR [ADDR..]   (as mp11_var.py; MP14_SHOW=1 adds the
differing listing lines of the first ADDR for each variant)
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SCRATCH = r'E:\SH3\build\mp14s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp14'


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
    show = os.environ.get('MP14_SHOW') == '1'
    try:
        for k, v in enumerate(ns['VARIANTS']):
            new = v.replace('\r\n', '\n').encode('latin1').replace(b'\n', nl)
            open(path, 'wb').write(orig.replace(old, new))
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), path] + (['--show'] if show else []),
                               capture_output=True, text=True, env=env)
            out = r.stdout + r.stderr
            m = re.search(r'(\d+)/(\d+) annotated', out)
            print('variant %d: %s' % (k, m.group(0) if m else 'COMPILE FAILED'))
            on = False
            for ln in out.splitlines():
                if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
                    on = ln[6:14] == addrs[0]
                    if ln[6:14] in addrs:
                        print('    ' + re.sub(r'line \d+\s+\S+ ', '', ln)[:120])
                elif show and on and '!=' in ln:
                    print('        ' + ln[:150])
            if not m:
                print(out[-800:])
    finally:
        open(path, 'wb').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
