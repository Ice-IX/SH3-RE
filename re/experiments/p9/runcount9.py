r"""runcount9.py [LIMIT]: the number of runs each cases9 generator yields, and the functions above LIMIT
(default 200, cases9.py's --max-runs default, which subsamples them by a stride).  (P9c, docs/dll-rebuild/P9.md)
Environment: H9_NEW as h9.py."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9  # noqa: E402,F401
from c9lib import CASES  # noqa: E402
import cases9_defs  # noqa: E402,F401


def main(argv):
    limit = int(argv[0]) if argv else 200
    for f, g in sorted(CASES.items()):
        try:
            n = sum(1 for _ in g())
        except Exception as e:  # noqa: BLE001
            print('%s ERROR %s' % (f, e))
            continue
        if n > limit:
            print('%s %d runs > %d' % (f, n, limit))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
