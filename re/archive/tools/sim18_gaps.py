r"""SH3Sim.act: every size mismatch of the bound functions (one ltcgmatch --order run over sim8_lm's TU
list, as tools/sim17_sz.py), with the running offset inside its TU and the bytes of the TU that follow
it (what a shift there moves out of place in the from-source link), in original address order.

Usage: python re/tools/sim18_gaps.py [--tu NAME] [--top N]
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402
from image import Image  # noqa: E402

ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'


def rows():
    tus = sim8_lm.tus([])
    args = [sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + tus + ['--order', '--report-only', tus[0]]
    r = subprocess.run(args, cwd=sim8_lm.SRC, capture_output=True, text=True)
    out = []
    for line in (r.stdout + r.stderr).splitlines():
        m = re.match(r'^\s+([0-9a-f]{8})\s+([0-9a-f]+)\s+([0-9a-f-]{8}) (\S+).*\[(\S+)\]', line)
        if m and m.group(3) != '--------':
            out.append((int(m.group(3), 16), int(m.group(2)), m.group(4), m.group(5)))
    return out


def main(argv):
    import relink
    lay = relink.load_layout(os.path.join(RE, 'layouts', 'sh3sim_src.py'))
    bounds = sorted(lay._bounds())
    img = Image(ORIGINAL)
    rs = sorted(set(rows()))
    origs = sorted(set(r[0] for r in rs))

    def tu_of(v):
        k = max(i for i, (b, _) in enumerate(bounds) if b <= v)
        end = bounds[k + 1][0] if k + 1 < len(bounds) else 0x10032000
        return bounds[k][1], end
    want = argv[argv.index('--tu') + 1] if '--tu' in argv else None
    top = int(argv[argv.index('--top') + 1]) if '--top' in argv else 0
    run, cur, res = 0, None, []
    seen = set()
    for v, size, name, obj in rs:
        if v in seen:
            continue
        tu, end = tu_of(v)
        if obj[:-4] != tu:          # an inline copy of another object
            continue
        seen.add(v)
        if tu != cur:
            cur, run = tu, 0
        nxt = [x for x in origs if x > v]
        gap = (nxt[0] - v) if nxt else 0
        osz = len(img.read(v, gap).rstrip(b'\xcc')) if gap else 0
        if size != osz:
            run += size - osz
            res.append((tu, v, size - osz, run, end - v, name))
    if top:
        res.sort(key=lambda r: -abs(r[2]) * r[4])
        res = res[:top]
    for tu, v, d, run, after, name in res:
        if want and tu != want:
            continue
        print('%-15s %08x %+6d run %+6d after %6x  %s' % (tu, v, d, run, after, name[:60]))


if __name__ == '__main__':
    main(sys.argv[1:])
