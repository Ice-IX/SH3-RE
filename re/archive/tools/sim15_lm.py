r"""SH3Sim.act: one ltcgmatch run over sim8_lm's TU list with --order, reporting the MATCH counts
and, for the given addresses, our generated size against the original's (next function start in
the original from sim7_fns's evidence is not used: the original size is the gap to the next
annotated address in the order listing).

Usage: python re/tools/sim15_lm.py X.cpp [addr ...]      (X.cpp: the TU whose report is shown)
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402


def main(argv):
    tu, addrs = argv[0], [a.lower().replace('0x', '') for a in argv[1:]]
    args = [sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + sim8_lm.tus([]) + \
        ['--order', '--report-only', tu]
    r = subprocess.run(args, cwd=sim8_lm.SRC, capture_output=True, text=True)
    out = r.stdout + r.stderr
    with open(r'E:\SH3\build\sim15_order.txt', 'w') as f:
        f.write(out)
    for line in out.splitlines():
        if re.match(r'\d+/\d+ MATCH', line) or 'error' in line.lower() and ('C2' in line or 'LNK' in line):
            print(line[:200])
        m = re.match(r'^(DIFF|STUB|MATCH|MISSING)\s+([0-9a-f]{8})', line)
        if m and m.group(2) in addrs:
            print(line[:170])
    # order listing: "  <our va> <size dec> <orig addr> <name> [obj]"
    rows = []
    for line in out.splitlines():
        m = re.match(r'^\s+([0-9a-f]{8})\s+([0-9a-f]+)\s+([0-9a-f-]{8}) (\S+)', line)
        if m:
            rows.append((m.group(3), int(m.group(2)), m.group(4)))
    origs = sorted(int(o, 16) for o, _, _ in rows if o != '--------')
    for o, size, name in rows:
        if o in addrs:
            v = int(o, 16)
            nxt = [x for x in origs if x > v]
            osz = (nxt[0] - v) if nxt else 0
            print('%s ours 0x%x  orig<=0x%x  %s' % (o, size, osz, name[:70]))


if __name__ == '__main__':
    main(sys.argv[1:])
