"""Print the esp-frame offsets cl gave the locals of one function (worker J).

Usage: sh3_frame.py <TU.cpp> <symbol-substring> [anchor=offset]
Compiles with /FAsc (sh3_listing.py) and decodes `_name$NNN[esp+K]` operands: the symbol
value is disp-K.  With anchor=offset (e.g. path=0x4c8) the values are shifted so that the
named local sits at the given offset (e.g. the offset seen in the original's main body).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OPER = re.compile(r'(?:\b_|\b(?=tv\d))(\w+?)\$?(\d*)\[esp\+(\d+)\]')


def main(argv):
    cpp, pat = argv[0], argv[1]
    anchor = argv[2] if len(argv) > 2 else None
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_listing.py'), cpp, pat],
                         capture_output=True, text=True).stdout
    lines = out.splitlines()
    insns = []      # (bytes, text)
    cur = None
    for ln in lines:
        m = re.match(r'^  ([0-9a-f]{5})\t((?:[0-9a-f]{2} ?)+)(.*)$', ln)
        if m:
            if cur:
                insns.append(cur)
            cur = [m.group(2).split(), m.group(3)]
            continue
        m = re.match(r'^\t((?:[0-9a-f]{2} ?)+)\t(.*)$', ln)
        if m and cur:
            cur[0] += m.group(1).split()
            cur[1] += ' ' + m.group(2)
    if cur:
        insns.append(cur)
    vals = {}
    for bs, text in insns:
        m = OPER.search(text)
        if not m:
            continue
        b = [int(x, 16) for x in bs]
        k = 1
        if b[0] == 0x0f:
            k = 2
        if k + 1 >= len(b) or b[k + 1] != 0x24:
            continue
        mod = b[k] >> 6
        if mod == 1:
            disp = b[k + 2] - (256 if b[k + 2] > 127 else 0)
        elif mod == 2:
            disp = int.from_bytes(bytes(b[k + 2:k + 6]), 'little', signed=True)
        else:
            continue
        name = m.group(1) + ('$' + m.group(2) if m.group(2) else '')
        vals.setdefault(name, set()).add(disp - int(m.group(3)))
    shift = 0
    if anchor:
        an, ao = anchor.split('=')
        for n, v in vals.items():
            if n.split('$')[0] == an:
                shift = int(ao, 0) - min(v)
    for n, v in sorted(vals.items(), key=lambda kv: min(kv[1])):
        print('%#6x  %s%s' % (min(v) + shift, n, '' if len(v) == 1 else '  (several: %s)' % sorted(v)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
