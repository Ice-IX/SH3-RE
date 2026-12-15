"""TU boundary candidates in a code range: for every function boundary, count call/jump
edges and rdata-vtable groupings that cross it, and check rdata/bss monotonicity.

Usage: sh3_tucut.py START END [RDATA_LO RDATA_HI]
Edges: code refs (call/jump) between functions of the range; functions whose address is
stored in the same rdata block (vtable: consecutive code pointers) are linked to the
functions that reference that block.  A boundary with 0 crossing edges whose left side's
"own" rdata (first referenced there, inside RDATA range) is all below the right side's is a
TU boundary candidate.  Output: one line per function, '==' marks candidates.
"""
import bisect
import json
import struct
import sys
from collections import defaultdict

sys.path.insert(0, r'E:\SH3\re\tools')
from image import Image

AN = r'E:\SH3\re\analysis\sh3exe'
IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def main():
    lo = int(sys.argv[1], 16)
    hi = int(sys.argv[2], 16)
    rlo = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x51da78
    rhi = int(sys.argv[4], 16) if len(sys.argv) > 4 else 0x53a100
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

    def fof(a):
        i = bisect.bisect_right(starts, a) - 1
        if i < 0:
            return None
        return starts[i]

    funcs = [e for e in starts if lo <= e < hi]
    edges = []
    rref = defaultdict(set)   # rdata addr -> functions
    for l in open(AN + r'\refs.tsv'):
        p = l.rstrip('\n').split('\t')
        try:
            src = int(p[0], 16)
            dst = int(p[1], 16)
        except ValueError:
            continue
        if not (lo <= src < hi):
            continue
        fs = fof(src)
        if lo <= dst < hi:
            fd = fof(dst)
            if fd is not None and fd != fs:
                edges.append((fs, fd))
        elif rlo <= dst < rhi:
            rref[dst].add(fs)
    # vtables: scan rdata for runs of code pointers into the range
    sec = img.section('.rdata')
    a = rlo & ~3
    data = img.read(a, rhi - a)
    run = []
    runstart = None
    vt = []
    for off in range(0, len(data) - 3, 4):
        v = struct.unpack_from('<I', data, off)[0]
        if 0x401000 <= v < 0x51d000:
            if runstart is None:
                runstart = a + off
            if lo <= v < hi:
                run.append(fof(v))
        else:
            if runstart is not None:
                vt.append((runstart, run))
            run = []
            runstart = None
    for vs, members in vt:
        refs = set()
        for k in range(vs - 8, vs + 8):
            refs |= rref.get(k, set())
        for m in members:
            for r in refs:
                if m != r:
                    edges.append((r, m))
            if members:
                edges.append((members[0], m))
    first_r = {}
    for addr, fs in rref.items():
        f = min(fs)
        first_r.setdefault(f, []).append(addr)
    idx = {f: i for i, f in enumerate(funcs)}
    cross = [0] * (len(funcs) + 1)
    for s, d in edges:
        if s in idx and d in idx:
            i, j = sorted((idx[s], idx[d]))
            for k in range(i + 1, j + 1):
                cross[k] += 1
    # prefix max / suffix min of own rdata
    own = [sorted(first_r.get(f, [])) for f in funcs]
    pmax = []
    m = 0
    for o in own:
        if o:
            m = max(m, o[-1])
        pmax.append(m)
    smin = [0] * len(funcs)
    m = 1 << 40
    for i in range(len(funcs) - 1, -1, -1):
        if own[i]:
            m = min(m, own[i][0])
        smin[i] = m
    for i, f in enumerate(funcs):
        end = max(t for s, t in bodies[f])
        ok = cross[i] == 0 and (i == 0 or pmax[i - 1] < smin[i])
        o = own[i]
        print('%s %x-%x cross=%d own=%s' % ('==' if ok else '  ', f, end, cross[i],
              ('%x..%x(%d)' % (o[0], o[-1], len(o))) if o else '-'))


if __name__ == '__main__':
    main()
