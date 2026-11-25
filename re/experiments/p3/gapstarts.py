r"""gapstarts.py IMAGE ORIGCOPY: function starts inside the unannotated gaps (gaps.py), split after int3 padding;
prints 'start size' lines (hex) for gapid.py."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import re
import subprocess
import sys

sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import check_dll  # noqa: E402

img, path = sys.argv[1:3]
pe = check_dll.PE(path)
out = subprocess.run([sys.executable, _os.path.join(_HERE, 'gaps.py'), img, path], capture_output=True, text=True).stdout
for line in out.splitlines():
    m = re.match(r'([0-9a-f]{8})\s+(\d+)', line)
    if not m:
        continue
    a, n = int(m.group(1), 16), int(m.group(2))
    data = pe.read(a, n)
    starts = [0]
    for i in range(1, n):
        if data[i] != 0xcc and data[i - 1] == 0xcc:
            starts.append(i)
    for j, s in enumerate(starts):
        e = starts[j + 1] if j + 1 < len(starts) else n
        print('%08x %x' % (a + s, e - s))
