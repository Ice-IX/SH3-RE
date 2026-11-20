"""Multiplayer.act (sixth pass): sh3match MATCH count per SPLICE_TUS entry and the total.

Usage: python re/tools/mp6_total.py
"""
import os
import re
import subprocess
import sys

RE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RE, 'layouts'))
from multiplayer import SPLICE_TUS, PROJECT  # noqa: E402


def main():
    total = 0
    for f in SPLICE_TUS:
        out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), os.path.join(PROJECT, f)],
                             capture_output=True, text=True).stdout
        m = re.search(r': (\d+)/(\d+) annotated functions match', out)
        print('%-40s %s' % (f, '%s/%s' % m.groups() if m else 'FAILED'))
        total += int(m.group(1)) if m else 0
    print('total', total)


if __name__ == '__main__':
    main()
