"""Shift profile of a Kernel.dll relink against the original (docs/kernel.md "Shift sweep").

Usage: kernel_shiftprof.py <relink output dir>   (needs Kernel.map there)

Every symbol of our map with a known original address (ltcgmatch reports, the d3dx9.lib names
cached by layouts/kernel.py, the original's exports), sorted by our address; prints each point
where (ours - original) changes, with the symbol before it.  A step that persists over a long
range is a shift source: fixing it (an extra import thunk, a missing pad, the game code ending
early) is a cheap, large residue win.  Names bound to several addresses give isolated outliers.
"""
import glob
import json
import os
import re
import sys
sys.path.insert(0, r'E:\SH3\re\tools')
import kernel_symdiff as k
import pefile

d = sys.argv[1]
orig = {}
for n, (va, size, kind) in k.known_names().items():
    orig.setdefault(n, va)
for f in glob.glob(os.path.join(d, 'd3dx_names_*.json')):
    for va, n in json.load(open(f)).items():
        orig.setdefault(n, int(va, 16))
pe = pefile.PE(k.ORIG)
for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
    if e.name:
        orig.setdefault(e.name.decode(), pe.OPTIONAL_HEADER.ImageBase + e.address)
rows = []
for line in open(os.path.join(d, 'Kernel.map')):
    m = re.match(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(.*)$', line)
    if m and m.group(3) in orig:
        rows.append((int(m.group(4), 16), m.group(3), m.group(5).split()[-1]))
rows.sort()
prev = None
lastn = None
for va, n, o in rows:
    dl = va - orig[n]
    if abs(dl) > 0x100000:
        continue
    if dl != prev:
        print('%08x %+7x  %-45s %-22s (after %s)' % (va, dl, n[:45], o[:22], (lastn or '')[:40]))
        prev = dl
    lastn = n
