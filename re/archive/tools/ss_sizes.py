"""Function sizes of a compiled TU against the original (SH3Sound.act / LipsSync.act helper).

Usage: ss_sizes.py <sh3sound|lipssync> <TU.cpp> [...]
Runs sh3match on each TU, takes its bindings (address -> symbol) and prints the original size
(ss_funcs inventory, int3 padding stripped), our COMDAT size and the difference; then the total.
"""
import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
import ss_dis  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    target = argv[0]
    path, starts, hi = ss_dis.inventory(target)
    img = Image(path)
    ends = starts + [hi]
    total = 0
    for cpp in argv[1:]:
        out = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), 'sh3match.py'), cpp],
                             capture_output=True, text=True).stdout
        proj, cfg = sh3match.find_build_json(cpp)
        obj = os.path.join(tempfile.mkdtemp(prefix='ss_sizes_'), 'x.obj')
        sh3match.compile_tu(os.path.abspath(cpp), proj, cfg, obj)
        o = CoffObject(open(obj, 'rb').read()) if not hasattr(CoffObject, 'load') else CoffObject.load(obj)
        sizes = {n: len(sec.data) for n, sec in sh3match.compiled_functions(o)}
        for m in re.finditer(r'^(MATCH|DIFF)\s+([0-9a-f]{8}) line \d+\s+(\S+)', out, re.M):
            a = int(m.group(2), 16)
            if a not in starts:
                continue
            e = ends[ends.index(a) + 1]
            code = img.read(a, e - a)
            n = len(code)
            while n and code[n - 1] == 0xCC:
                n -= 1
            ours = sizes.get(m.group(3))
            if ours is None:
                continue
            d = ours - n
            total += d
            if d:
                print('%s %08x orig %5d ours %5d %+5d %s' % (os.path.basename(cpp), a, n, ours, d, m.group(3)[:60]))
    print('total %+d' % total)


if __name__ == '__main__':
    main(sys.argv[1:])
