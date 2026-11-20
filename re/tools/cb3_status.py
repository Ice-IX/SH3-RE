"""CameraBehavior status: sh3match totals of every written TU and the function-splice count of a
fresh hybrid relink (byte identity included).

Usage: cb3_status.py [--no-relink]
"""
import io
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\camera\CameraBehavior'
ORIGINAL = r'E:\SH3\vanilla\steam\CameraBehavior.act'


def main(argv):
    tot = [0, 0]
    for t in sorted(os.listdir(SRC)):
        if not t.endswith('.cpp') or t.startswith('Placeholder'):
            continue
        out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SRC, t)],
                             capture_output=True, text=True).stdout
        m = re.search(r': (\d+)/(\d+) annotated functions match', out)
        if m:
            tot[0] += int(m.group(1))
            tot[1] += int(m.group(2))
            print('%-24s %s/%s' % (t, m.group(1), m.group(2)))
        else:
            print('%-24s FAILED: %s' % (t, out.strip().splitlines()[-1:] if out.strip() else '?'))
    print('total %d/%d' % tuple(tot))
    return 0


if __name__ == '__main__':
    if '--no-relink' not in sys.argv:
        out = os.path.join(r'E:\SH3\build', 'tmp_cb3', 'relink')
        shutil.rmtree(out, ignore_errors=True)
        main(['--no-relink'])
        import relink
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            rc = relink.main([os.path.join(RE, 'layouts', 'camerabehavior.py'), '--out', out])
        finally:
            sys.stdout = old
        a = open(ORIGINAL, 'rb').read()
        p = os.path.join(out, 'CameraBehavior.act')
        b = open(p, 'rb').read() if os.path.exists(p) else b''
        nd = sum(1 for i in range(min(len(a), len(b))) if a[i] != b[i]) + abs(len(a) - len(b))
        print('relink rc=%s differing bytes=%d' % (rc, nd))
        sj = os.path.join(out, 'CameraBehavior_blob_splice.json')
        if os.path.exists(sj):
            s = json.load(open(sj))
            print('splice: ' + ', '.join('%s=%s' % (k, v) for k, v in s.items() if not isinstance(v, (list, dict))))
        shutil.rmtree(out, ignore_errors=True)
    else:
        sys.exit(main(sys.argv[1:]))
