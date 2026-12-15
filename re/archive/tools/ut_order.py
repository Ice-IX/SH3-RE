r"""Utils.dll relink: our .text symbols (Utils.map) next to the original address of their
sh3match annotation (re/progress/utils/.../*.json).

  ut_order.py [--all]

'=' at the original address, '!' displaced (shift printed), ' ' not annotated.  Without --all
only the first displaced symbol of each run of equal shifts is printed.
"""
import glob
import json
import os
import re
import sys

MAP = r'E:\SH3\build\relink\utils\Utils.map'
PROG = r'E:\SH3\re\progress\utils\silenthunter3\src\Utils'


def original():
    out = {}
    for p in glob.glob(os.path.join(PROG, '*.json')):
        for f in json.load(open(p))['functions']:
            out.setdefault(f['symbol'], int(f['address'], 16))
    return out


def ours():
    rows = []
    for line in open(MAP):
        m = re.match(r'\s*0001:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8})\s+f?\s*i?\s*(\S+)\s*$', line)
        if m:
            rows.append((int(m.group(3), 16), m.group(2), m.group(4)))
    return sorted(rows)


def main(argv):
    orig = original()
    last = None
    for a, name, obj in ours():
        o = orig.get(name)
        d = None if o is None else a - o
        if '--all' in argv or (d is not None and d != last):
            print('%08x %s %-18s %s' % (a, ' ' if o is None else ('=' if d == 0 else '!%+#x' % d),
                                        obj, name[:90]))
        if d is not None:
            last = d


if __name__ == '__main__':
    main(sys.argv[1:])
