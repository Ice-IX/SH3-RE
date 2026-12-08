r"""ftollog_report.py LOG [--maps DIR]: the call sites in FtolLog.log (communitypatches.ini [Debug] FtolLog=1,
vs\shared\ftol_compat.cpp) by function, most hits first.  DIR: where the images' .map files are (default
<repo>\build\vs2022\Release).

Each site is an (int) or (short) cast whose value was outside the int range, NaN or infinite at least once: the casts
whose result changes when the images move to /arch:SSE2 (and in the x64 build).  Per site: the hits (when the image
unloaded normally; '?' if it did not), image+rva, the function (and object) from the map, the first value, the 64-bit
result VC7.1's conversion gave (an (int) cast keeps its low dword, a (short) cast its low word) and what SSE2 gives
((int): -2147483648; (short): 0).
"""
import argparse
import bisect
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))


def read_map(path):
    """(sorted VAs, [(va, name, object)]) of the code symbols (publics and statics) of a link map."""
    syms = []
    base = None
    for line in open(path, errors='replace'):
        m = re.match(r'\s*Preferred load address is ([0-9a-fA-F]+)', line)
        if m:
            base = int(m.group(1), 16)
            continue
        m = re.match(r'\s*([0-9a-fA-F]{4}):[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s+(f\s+)?(?:i\s+)?(\S.*)?$', line)
        if m and m.group(1) != '0000':
            syms.append((int(m.group(3), 16), m.group(2), (m.group(5) or '').strip()))
    syms.sort()
    return base or 0, [s[0] for s in syms], syms


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('log')
    ap.add_argument('--maps', default=os.path.join(REPO, 'build', 'vs2022', 'Release'))
    a = ap.parse_args(argv)
    sites, counts, order = {}, {}, []
    for line in open(a.log, errors='replace'):
        p = line.split()
        if len(p) >= 4 and p[0] == 'S':
            if p[1] not in sites:
                order.append(p[1])
            sites[p[1]] = (int(p[2][2:], 16), int(p[3][2:], 16))
        elif len(p) == 3 and p[0] == 'C':
            counts[p[1]] = counts.get(p[1], 0) + int(p[2])
    maps = {}
    rows = []
    for key in order:
        image, rva = key.rsplit('+', 1)
        rva = int(rva, 16)
        if image not in maps:
            mp = os.path.join(a.maps, os.path.splitext(image)[0] + '.map')
            maps[image] = read_map(mp) if os.path.isfile(mp) else None
        func = '(no map)'
        if maps[image]:
            base, vas, syms = maps[image]
            i = bisect.bisect_right(vas, base + rva - 1) - 1        # the return address follows the call
            if i >= 0:
                func = '%s  (%s)' % (syms[i][1], syms[i][2]) if syms[i][2] else syms[i][1]
        vbits, r = sites[key]
        v = struct.unpack('<d', struct.pack('<Q', vbits))[0]
        lo = r & 0xFFFFFFFF
        rows.append((counts.get(key), key, func, v, r, lo - (1 << 32) if lo & 0x80000000 else lo))
    rows.sort(key=lambda x: (-(x[0] or 0), x[1]))
    print('%d call site(s) in %s' % (len(rows), a.log))
    print('%8s  %-24s  %-12s  %-26s  %s' % ('hits', 'image+rva', 'first value', 'VC7.1 (64-bit; int)', 'function'))
    for count, key, func, v, r, lo in rows:
        print('%8s  %-24s  %-12r  %016x %-10d  %s' % ('?' if count is None else count, key, v, r, lo, func))
    print('under /arch:SSE2 and x64 an (int) cast of these values gives -2147483648, a (short) cast 0')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
