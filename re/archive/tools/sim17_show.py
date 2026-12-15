r"""SH3Sim.act: the side-by-side listing of chosen functions from one ltcgmatch --show run over
sim8_lm's TU list (only the given TU verified).  Columns trimmed to 150 characters.

Usage: python re/tools/sim17_show.py X.cpp addr [addr ...]
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402


def main(argv):
    tu, addrs = argv[0], set(a.lower().replace('0x', '') for a in argv[1:])
    args = [sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + sim8_lm.tus([]) + \
        ['--show', '--report-only', tu]
    r = subprocess.run(args, cwd=sim8_lm.SRC, capture_output=True, text=True)
    on = False
    for line in (r.stdout + r.stderr).splitlines():
        m = re.match(r'^(DIFF|STUB|MATCH|MISSING|CONST)\s+([0-9a-f]{8})', line)
        if m:
            on = m.group(2) in addrs
        elif line.startswith(('==', 'Sim ')) or re.match(r'\d+/\d+ MATCH', line):
            on = False
        if on:
            print(line[:150])


if __name__ == '__main__':
    main(sys.argv[1:])
