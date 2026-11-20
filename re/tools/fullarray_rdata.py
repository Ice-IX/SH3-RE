"""fullarray_rdata.py OUT [--events]: the `.rdata` group of an exact-array link (fullarray.py OUT) against sh3.exe's,
word by word (docs/sh3exe-link.md, fableL7).

fullarray_report.py gives per-member span deltas from symbols, which are approximate and say nothing about the
order inside an object.  This tool aligns the two `.rdata` groups as sequences of dwords (every pointer into the
image is one token, so shifted vftables and tables compare equal) and reports each place where they part: bytes
only the original has, bytes only the link has, with the original address, the member whose range (OUT/orig.json)
holds it and the linked symbol at that point (OUT/sh3.exe.map).  A reordering shows as a deletion and an insertion
of the same words; a missing constant as a deletion alone.

Prints one line per member with the net bytes (linked - original) and the number of events, and the total, which
is the `.rdata` delta of fullarray_report.py (the first event, -4 at the group's start, is the group's alignment).
With --events every event is printed with its words (hex, ASCII, float).  Reading it: an object's plain `.rdata`
(namespace-scope consts) heads its contribution, so words only the original has at the start of a member's range
are constants its source lacks, and at the end of a range they are usually the next object's.
"""
import bisect
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def tokens(img, lo, hi):
    d = bytes(img.read(lo, hi - lo))
    out = []
    for i in range(0, len(d) - 3, 4):
        w = struct.unpack_from('<I', d, i)[0]
        out.append('P' if 0x401000 <= w < 0x640000 else w)
    return out


def fmt(t):
    if t == 'P':
        return 'PTR'
    b = struct.pack('<I', t)
    s = ''.join(chr(c) if 32 <= c < 127 else '.' for c in b)
    return '%08x(%s,%g)' % (t, s, struct.unpack('<f', b)[0])


def align(A, B, window=12, reach=400):
    """Greedy resynchronisation: [(i, j, di, dj)] = at A[i] / B[j], di words only in A, dj only in B."""
    ev = []
    i = j = 0
    while i < len(A) and j < len(B):
        if A[i] == B[j]:
            i += 1
            j += 1
            continue
        best = None
        for tot in range(1, reach):
            for di in range(0, tot + 1):
                dj = tot - di
                a = A[i + di:i + di + window]
                if len(a) == window and a == B[j + dj:j + dj + window]:
                    best = (di, dj)
                    break
            if best:
                break
        if not best:
            ev.append((i, j, len(A) - i, len(B) - j))
            return ev
        ev.append((i, j, best[0], best[1]))
        i += best[0]
        j += best[1]
    return ev


def main(argv):
    from image import Image
    fa = os.path.abspath(argv[0])
    show = '--events' in argv
    o = json.load(open(os.path.join(fa, 'orig.json')))
    oimg = Image(o['image'])
    limg = Image(os.path.join(fa, 'sh3.exe.vanilla'))
    olo, ohi = o['sections']['.rdata']
    mp = open(os.path.join(fa, 'sh3.exe.map'), encoding='latin1').read()
    m = re.search(r'0002:([0-9a-f]{8}) ([0-9a-f]{8})H \.rdata +DATA', mp)
    pub = re.search(r'^ 0002:([0-9a-f]{8}) +\S+ +([0-9a-f]{8}) ', mp, re.M)
    llo = int(pub.group(2), 16) - int(pub.group(1), 16) + int(m.group(1), 16)
    lhi = llo + int(m.group(2), 16)
    print('original .rdata %#x-%#x (%d bytes), linked %#x-%#x (%d bytes)' % (olo, ohi, ohi - olo, llo, lhi, lhi - llo))
    syms = sorted((int(x.group(2), 16), x.group(1), x.group(3))
                  for x in re.finditer(r'^ 0002:[0-9a-f]{8} +(\S+) +([0-9a-f]{8}) (?:f )?(?:i )?\s*(\S+)', mp, re.M))
    sa = [s[0] for s in syms]

    def lsym(va):
        k = bisect.bisect_right(sa, va) - 1
        return '%s+%#x [%s]' % (syms[k][1][:50], va - syms[k][0], syms[k][2][:40]) if k >= 0 else '?'

    def owner(va):
        for mem, r in o['ranges'].items():
            for a, b in r.get('.rdata', []):
                if a <= va < b:
                    return mem
        return '?'

    A = tokens(oimg, olo, ohi)
    B = tokens(limg, llo, lhi)
    net, cnt, order = {}, {}, []
    for i, j, di, dj in align(A, B):
        k = owner(olo + 4 * i)
        if k not in net:
            order.append(k)
        net[k] = net.get(k, 0) + 4 * (dj - di)
        cnt[k] = cnt.get(k, 0) + 1
        if show:
            print('orig %#x %-36s -%d words / linked %#x +%d words  %s' % (olo + 4 * i, k, di, llo + 4 * j, dj, lsym(llo + 4 * j)))
            if di:
                print('      original only: ' + ' '.join(fmt(t) for t in A[i:i + di][:16]))
            if dj:
                print('      linked only:   ' + ' '.join(fmt(t) for t in B[j:j + dj][:16]))
    tot = 0
    for k in order:
        tot += net[k]
        print('%-40s %+5d  (%d events)%s' % (k, net[k], cnt[k], '' if net[k] else '   order only'))
    print('total %+d' % tot)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
