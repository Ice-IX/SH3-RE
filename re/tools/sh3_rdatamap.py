"""Annotated dump of an .rdata/.data range: strings, code pointers (vtables), floats, and
which functions reference each item (from Ghidra refs.tsv).

Usage: sh3_rdatamap.py START END
"""
import struct
import sys
from collections import defaultdict
import json
import bisect

sys.path.insert(0, r'E:\SH3\re\tools')
from image import Image

AN = r'E:\SH3\re\analysis\sh3exe'
IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main():
    lo = int(sys.argv[1], 16)
    hi = int(sys.argv[2], 16)
    img = Image(IMG)
    starts = []
    bodies = {}
    for l in open(AN + r'\functions.jsonl'):
        f = json.loads(l)
        if f['external'] or not f['body']:
            continue
        e = int(f['entry'], 16)
        starts.append(e)
        bodies[e] = [(int(a, 16), int(b, 16)) for a, b in f['body']]
    starts.sort()
    sset = set(starts)

    def fof(a):
        i = bisect.bisect_right(starts, a) - 1
        if i < 0:
            return None
        e = starts[i]
        for s, t in bodies[e]:
            if s <= a <= t:
                return e
        return None

    who = defaultdict(set)
    for l in open(AN + r'\refs.tsv'):
        p = l.rstrip('\n').split('\t')
        try:
            src = int(p[0], 16)
            dst = int(p[1], 16)
        except ValueError:
            continue
        if lo <= dst < hi:
            f = fof(src)
            who[dst].add('%x' % f if f else 'd%x' % src)
    data = img.read(lo, hi - lo)
    a = lo
    while a < hi:
        off = a - lo
        w = who.get(a)
        tag = ' <- ' + ','.join(sorted(w)) if w else ''
        # string?
        s = data[off:].split(b'\0')[0]
        if len(s) >= 2 and all(32 <= c < 127 or c in (9, 10, 13) for c in s) and (a % 4 == 0 or w):
            print('%x  str %r%s' % (a, s.decode('latin1'), tag))
            n = len(s) + 1
            a += n
            while a % 4 and a < hi and data[a - lo] == 0:
                a += 1
            continue
        if a % 4:
            a += 1
            continue
        v = struct.unpack_from('<I', data, off)[0] if off + 4 <= len(data) else 0
        if 0x401000 <= v < 0x51d000:
            nm = 'fn' if v in sset else 'code'
            print('%x  %s %x%s' % (a, nm, v, tag))
        elif 0x51d000 <= v < 0x632000:
            print('%x  ptr %x%s' % (a, v, tag))
        else:
            fv = struct.unpack_from('<f', data, off)[0]
            print('%x  %08x f=%g%s' % (a, v, fv, tag))
        a += 4


if __name__ == '__main__':
    main()
