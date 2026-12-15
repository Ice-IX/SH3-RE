"""Apply variant N (1-based, as numbered by ss_try/cb_try) of a variants.py to a file, keeping its line endings.

Usage: cps_apply.py <file> <variants.py> <N>
"""
import sys

path, vf, n = sys.argv[1], sys.argv[2], int(sys.argv[3])
ns = {}
exec(open(vf).read(), ns)
raw = open(path, encoding='latin1', newline='').read()
crlf = '\r\n' in raw
s = raw.replace('\r\n', '\n')
old = ns['OLD'].replace('\r\n', '\n')
new = ns['VARIANTS'][n - 1].replace('\r\n', '\n')
if old not in s:
    raise SystemExit('OLD not found')
s = s.replace(old, new, 1)
if crlf:
    s = s.replace('\n', '\r\n')
open(path, 'w', encoding='latin1', newline='').write(s)
print('applied variant', n)
