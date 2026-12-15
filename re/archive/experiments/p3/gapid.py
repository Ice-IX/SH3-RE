r"""gapid.py IMAGE ORIGCOPY NEWDLL STARTSFILE: for each original function start in an unannotated gap (the
sm_dis --funcs list, filtered to the gaps), find our build's function(s) with the same instructions (targets by
name; see sbs.py).  Prints start, size, verdict (SAME / best ratio) and our name."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import difflib
import os
import re
import subprocess
import sys

sys.path.insert(0, _HERE)
sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import sbs  # noqa: E402

img, op, npth = sys.argv[1:4]
gaps = []
for line in subprocess.run([sys.executable, _os.path.join(_HERE, 'gaps.py'), img, op], capture_output=True,
                           text=True).stdout.splitlines():
    m = re.match(r'([0-9a-f]{8})\s+(\d+)', line)
    if m:
        gaps.append((int(m.group(1), 16), int(m.group(2))))
starts = []
for line in open(sys.argv[4]):
    m = re.match(r'([0-9a-f]{8})\s+([0-9a-f]+)', line)
    if m:
        starts.append((int(m.group(1), 16), int(m.group(2), 16)))
orig = E.Side('original', op, image=img)
new = E.Side('new', npth, map_path=os.path.splitext(npth)[0] + '.map')


def norm(side, va, end):
    return [s for _, s in sbs.dis(side, va, end, va)]


ours = {}
for va in new.code_starts:
    if new.pe.is_code(va):
        ours[va] = norm(new, va, new.extent(va))
total = 0
for a, n in starts:
    if not any(g <= a < g + gl for g, gl in gaps):
        continue
    o = norm(orig, a, a + n)
    best = (0, None)
    for va, s in ours.items():
        if abs(len(s) - len(o)) > max(3, len(o) // 4):
            continue
        r = 1.0 if s == o else difflib.SequenceMatcher(None, o, s, autojunk=False).ratio()
        if r > best[0]:
            best = (r, va)
        if r == 1.0:
            break
    nm = ','.join(sorted(new.pe.names.get(best[1], ())))[:150] if best[1] else ''
    total += n
    print('%08x %4x %s %08x %s' % (a, n, 'SAME ' if best[0] == 1.0 else '%.3f' % best[0], best[1] or 0, nm))
print('total', total)
