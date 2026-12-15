"""SimData.dll: relink with a variant StdAfx.h (the PCH) and report the residue, then restore.

  simdata_pchtry.py VARIANT.h [...]   for each variant: install it as SimData/StdAfx.h, relink
                                      (re/layouts/simdata.py into a scratch dir), print the
                                      differing bytes and the `place` counts; the original
                                      StdAfx.h is always put back.

Used for the /Yu emission-order experiments of docs/simdata.md.
"""
import io
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import relink  # noqa: E402
import simdata_relink as R  # noqa: E402

LAYOUT = os.path.join(os.path.dirname(HERE), 'layouts', 'simdata.py')
HDR = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SimData\StdAfx.h'


def run_one(out):
    """Relink layouts/simdata.py into `out` in-process, stdout captured (compile errors caught)."""
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        relink.main([LAYOUT, '--out', out])
    except BaseException as e:  # compile errors exit through SystemExit
        sys.stdout = old
        return 'build failed: %r' % (e,), '?'
    finally:
        sys.stdout = old
    log = buf.getvalue()
    m = re.search(r'(\d+) differing bytes', log)
    R.MAP = os.path.join(out, 'SimData.map')
    R.NEW = os.path.join(out, 'SimData.dll')
    sys.stdout = io.StringIO()
    try:
        R.place(0)
        pl = sys.stdout.getvalue()
    finally:
        sys.stdout = old
    rel = re.search(r'(\d+) annotated functions at the original distance', pl)
    return (m.group(1) if m else 'link failed: ' + log[-400:]), (rel.group(1) if rel else '?')


def main(argv):
    orig = open(HDR, 'rb').read()
    try:
        for v in argv:
            shutil.copyfile(v, HDR)
            out = tempfile.mkdtemp(prefix='simdata_pch_')
            res, rel = run_one(out)
            print('%-40s residue %s  rel-placed %s  (%s)' % (os.path.basename(v), res, rel, out))
    finally:
        open(HDR, 'wb').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
