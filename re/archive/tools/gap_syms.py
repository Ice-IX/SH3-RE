"""List the compiled functions of a TU with their sizes, in object (emission) order (gap work).

    python re/tools/gap_syms.py TU.cpp [substring]

Environment: GAP_EXTRA_FLAGS (cl flags appended to the TU's build.json flags for this run only).
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    cpp = argv[0]
    sub = argv[1] if len(argv) > 1 else ''
    proj_dir, cfg = sh3match.find_build_json(cpp)
    if os.environ.get('GAP_EXTRA_FLAGS'):      # scratch experiments only (the live build.json is untouched)
        cfg = dict(cfg, flags=cfg.get('flags', '') + ' ' + os.environ['GAP_EXTRA_FLAGS'])
    work = sh3match.make_workdir('gapsy')
    try:
        out = os.path.join(work, 'x.obj')
        sh3match.compile_tu(cpp, proj_dir, cfg, out, workdir=work)
        obj = CoffObject.load(out)
        tot = 0
        for n, s in sh3match.compiled_functions(obj):
            tot += len(s.data)
            if sub in n:
                print('%6d  %s' % (len(s.data), n))
        print('total %d' % tot)
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
