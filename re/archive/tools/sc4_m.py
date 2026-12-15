"""sh3match summary for SH3Controllers TUs by short name: prints only the non-MATCH lines and the
total per TU.  Usage: sc4_m.py <TU> [TU ...]   (TU = file stem, e.g. Flag)
"""
import os
import subprocess
import sys

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Controllers'
HERE = os.path.dirname(os.path.abspath(__file__))

for t in sys.argv[1:]:
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(SRC, t + '.cpp')],
                         capture_output=True, text=True)
    for ln in (out.stdout + out.stderr).splitlines():
        if not ln.startswith('MATCH') and 'note:' not in ln:
            print(ln)
