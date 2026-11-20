r"""SH3Sim.act: our generated size against the original's for every function of one TU, in
original address order (one ltcgmatch --order run over sim8_lm's TU list).

The original size is the gap to the next annotated original address (any TU), minus trailing
int3 padding; ours is the /LTCG map size of the generated function.  Rows whose sizes differ
are marked '*'.  Functions of the TU that bind no original address are listed at the end.

Usage: python re/tools/sim17_sz.py X.cpp [--all]     (--all: list equal rows too)
       python re/tools/sim17_sz.py X.cpp --summary   per object: mismatched rows, the first one
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402
from image import Image  # noqa: E402

ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'


def main(argv):
    tu = argv[0]
    show_all = '--all' in argv
    args = [sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + sim8_lm.tus([]) + \
        ['--order', '--report-only', tu]
    r = subprocess.run(args, cwd=sim8_lm.SRC, capture_output=True, text=True)
    out = r.stdout + r.stderr
    status = {}
    for line in out.splitlines():
        m = re.match(r'^(DIFF|STUB|MATCH|MISSING)\s+([0-9a-f]{8})', line)
        if m:
            status[m.group(2)] = m.group(1)
        if 'error' in line.lower() and ('C2' in line or 'LNK' in line):
            print(line[:200])
    rows = []
    for line in out.splitlines():
        m = re.match(r'^\s+([0-9a-f]{8})\s+([0-9a-f]+)\s+([0-9a-f-]{8}) (\S+).*\[(\S+)\]', line)
        if m:
            rows.append((m.group(3), int(m.group(2)), m.group(4), m.group(5)))
    stem = os.path.splitext(os.path.basename(tu))[0].lower() + '.obj'
    origs = sorted(set(int(o, 16) for o, _, _, _ in rows if o != '--------'))
    img = Image(ORIGINAL)
    if '--summary' in argv:
        per = {}
        for o, size, name, obj in rows:
            if o == '--------':
                continue
            v = int(o, 16)
            nxt = [x for x in origs if x > v]
            gap = (nxt[0] - v) if nxt else 0
            osz = len(img.read(v, gap).rstrip(b'\xcc')) if gap else 0
            per.setdefault(obj, []).append((v, size, osz))
        for obj, lst in sorted(per.items(), key=lambda kv: min(x[0] for x in kv[1])):
            lst.sort()
            bad = [x for x in lst if x[1] != x[2]]
            first = '%08x %+d' % (bad[0][0], bad[0][1] - bad[0][2]) if bad else '-'
            print('%-22s %3d/%3d differ  first %s' % (obj, len(bad), len(lst), first))
        return
    tot_o = tot_g = 0
    mine = sorted((r for r in rows if r[3].lower() == stem and r[0] != '--------'), key=lambda r: r[0])
    for o, size, name, _ in mine:
        v = int(o, 16)
        nxt = [x for x in origs if x > v]
        gap = (nxt[0] - v) if nxt else 0
        b = img.read(v, gap) if gap else b''
        osz = len(b.rstrip(b'\xcc'))
        tot_o += osz
        tot_g += size
        if show_all or osz != size:
            print('%s %-5s ours 0x%-4x orig 0x%-4x %s %s' % (o, status.get(o, '?'), size, osz,
                                                         '*' if osz != size else ' ', name[:60]))
    print('total ours 0x%x orig 0x%x' % (tot_g, tot_o))
    for o, size, name, obj in rows:
        if obj.lower() == stem and o == '--------':
            print('unbound    ours 0x%-4x %s' % (size, name[:70]))
    m = re.search(r'(\d+)/(\d+) MATCH', out)
    if m:
        print(m.group(0))


if __name__ == '__main__':
    main(sys.argv[1:])
