"""EnvSim.act from-source link statistics (docs/envsim.md "Seventh pass"): links
re/layouts/envsim_src.py into a scratch dir and prints file size, .text virtual size and the
residue (differing bytes at the same file position, plus the length difference).

    python re/tools/env7_stat.py
"""
import io
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))

ORIGINAL = r'E:\SH3\vanilla\steam\EnvSim.act'


def main():
    import relink
    import relinktmp
    import pefile
    out = relinktmp.mkdtemp('env7_stat_')
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        rc = relink.main([os.path.join(RE, 'layouts', 'envsim_src.py'), '--out', out])
    finally:
        sys.stdout = old
    path = os.path.join(out, 'EnvSim.act')
    if not os.path.exists(path):
        print(buf.getvalue()[-3000:])
        print('link failed rc=%s' % rc)
        return 1
    a = open(ORIGINAL, 'rb').read()
    b = open(path, 'rb').read()
    n = min(len(a), len(b))
    diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
    pa, pb = pefile.PE(data=a), pefile.PE(data=b)
    for sa in pa.sections:
        name = sa.Name.rstrip(b'\0').decode()
        sb = [s for s in pb.sections if s.Name == sa.Name]
        vb = hex(sb[0].Misc_VirtualSize) if sb else '-'
        print('%-8s orig %-8s src %s' % (name, hex(sa.Misc_VirtualSize), vb))
    print('size %d (orig %d)  residue %d' % (len(b), len(a), diffs))
    shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
