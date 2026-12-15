"""Hybrid (blob + spliced TUs) relink status for the .text gap work: links LAYOUT into a scratch
directory and prints the es_splice line and the residue against the original.

    python re/tools/gap_hybrid.py LAYOUT.py ORIGINAL

e.g. `gap_hybrid.py envsim.py E:\\SH3\\vanilla\\steam\\EnvSim.act`.
"""
import io
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))


def main(argv):
    import relink
    import relinktmp
    layout, original = argv[0], argv[1]
    out = relinktmp.mkdtemp('gap_hybrid_')
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        relink.main([os.path.join(RE, 'layouts', layout), '--out', out])
    finally:
        sys.stdout = old
    log = buf.getvalue()
    m = re.search(r'es_splice: .*', log)
    print(m.group(0) if m else 'no es_splice line')
    built = os.path.join(out, os.path.basename(original))
    if os.path.exists(built):
        a = open(original, 'rb').read()
        b = open(built, 'rb').read()
        n = min(len(a), len(b))
        print('residue %d (sizes %d / %d)' % (sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b)),
                                             len(b), len(a)))
    else:
        print(log[-2000:])
    shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
