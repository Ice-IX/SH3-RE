r"""gaps.py IMAGE ORIGCOPY: original .text ranges no report annotation covers (int3/nop/zero padding excluded)."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import glob
import json
import sys

sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import check_dll  # noqa: E402

img, path = sys.argv[1], sys.argv[2]
pe = check_dll.PE(path)
cov = []
for f in glob.glob(r'E:/SH3/re/progress/%s/**/*.json' % img, recursive=True):
    for fn in json.load(open(f))['functions']:
        a = int(fn['address'], 16)
        cov.append((a, a + fn['size']))
text = [s for s in pe.sections if s[0] == '.text'][0]
t0, t1 = text[1], text[1] + text[2]
covered = bytearray(t1 - t0)
for a, b in cov:
    for x in range(max(a, t0), min(b, t1)):
        covered[x - t0] = 1
data = pe.read(t0, t1 - t0)
gaps = []
i = 0
while i < len(data):
    if covered[i] or data[i] in (0xcc, 0x90):
        i += 1
        continue
    j = i
    while j < len(data) and not covered[j]:
        j += 1
    # trim trailing padding
    k = j
    while k > i and data[k - 1] in (0xcc, 0x90, 0):
        k -= 1
    if k > i:
        gaps.append((t0 + i, k - i))
    i = j
tot = 0
for a, n in gaps:
    names = pe.names.get(a)
    print('%08x %5d %s' % (a, n, ','.join(sorted(names)) if names else ''))
    tot += n
print('total', tot, 'bytes in', len(gaps), 'gaps')
