"""SimData.dll: original .rdata/.data items in address order, with the object that owns the same
item in our relink (docs/simdata.md, TU split study).

  simdata_rdata.py [lo hi]      every relinked .rdata/.data symbol (strings by content, __real@ by
                                value, vftables by the original's vtables.txt) located in the
                                original image; printed in ORIGINAL address order with our object
                                and its index in that object's .rdata order; '|' marks a break
                                (not the successor of the previous item in our order)

Reads build/relink/simdata/SimData.map and SimData.dll (SIMDATA_MAP as simdata_relink.py).
"""
import os
import re
import struct
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import simdata_relink as R  # noqa: E402

VT = r'E:\SH3\re\analysis\SimData\vtables.txt'


def map_data(path=R.MAP):
    out = []
    pat = re.compile(r'^\s*000([23]):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(\S+)\s*$')
    for line in open(path, encoding='latin1'):
        m = pat.match(line)
        if m:
            out.append((int(m.group(4), 16), m.group(3), m.group(5)))
    return sorted(out)


def image(path):
    pe = pefile.PE(path, fast_load=True)
    data = pe.get_memory_mapped_image()
    return data, pe.OPTIONAL_HEADER.ImageBase


def main(argv):
    lo = int(argv[0], 16) if argv else 0x1001a118
    hi = int(argv[1], 16) if len(argv) > 1 else 0x10030000
    od, base = image(R.ORIG)
    nd, _ = image(R.NEW)
    vt = {}
    for line in open(VT, encoding='latin1'):
        m = re.match(r'== (\S+) .*@([0-9a-f]+)', line)
        if m:
            vt[m.group(1)] = int(m.group(2), 16)
    syms = map_data()
    per = {}
    for va, name, obj in syms:
        per.setdefault(obj, []).append(name)
    idx = {}
    for obj, lst in per.items():
        for i, n in enumerate(lst):
            idx[(obj, n)] = i
    found = []
    used = set()
    for k, (va, name, obj) in enumerate(syms):
        if not obj.endswith('.obj') or ':' in obj:
            continue
        oa = None
        if name.startswith('??_7'):
            key = name
            oa = vt.get(key)
            if oa is None and '@@6B' in name:
                oa = None
        else:
            nxt = syms[k + 1][0] if k + 1 < len(syms) else va + 16
            if name.startswith('??_C@'):
                end = nd.index(b'\0', va - base)
                blob = nd[va - base:end + 1]
            elif name.startswith('__real@'):
                blob = bytes.fromhex(name[7:])[::-1]
            else:
                blob = nd[va - base:va - base + min(nxt - va, 64)]
            start = 0x1a000
            hits = []
            p = od.find(blob, start)
            while p >= 0 and len(hits) < 50:
                if (p & 3) == 0 and p + base not in used:
                    hits.append(p + base)
                p = od.find(blob, p + 1)
            if len(hits) >= 1:
                # prefer the hit nearest the same relative position
                oa = min(hits, key=lambda h: abs(h - va))
        if oa is not None:
            used.add(oa)
            found.append((oa, name, obj, idx[(obj, name)], va))
    prev = None
    for oa, name, obj, i, va in sorted(found):
        if not lo <= oa < hi:
            prev = (obj, i)
            continue
        brk = not (prev and prev[0] == obj and prev[1] + 1 == i)
        print('%s %08x %-18s %4d  new %08x  %s' % ('|' if brk else ' ', oa, obj, i, va, name[:70]))
        prev = (obj, i)


if __name__ == '__main__':
    main(sys.argv[1:])
