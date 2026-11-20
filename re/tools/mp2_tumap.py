"""Multiplayer.act TU survey (docs/multiplayer.md "TU map").

Lists the game functions in address order with what ties them to an object: the .rdata /
.data / .bss addresses they reference (per-object contributions are contiguous and in link
order), the vftables that contain them, and the __FILE__ strings.  A boundary candidate is
printed where the referenced .rdata/.data ranges jump backwards (a new object's data starts
below the previous one's only when the data order differs from the code order).

Usage: python re/tools/mp2_tumap.py [lo hi] [--vft] [--bounds]
"""
import bisect
import json
import os
import struct
import sys

import pefile

IMAGE = r'E:\SH3\vanilla\steam\Multiplayer.act'
EXPORT = r'E:\SH3\re\analysis\Multiplayer'
TEXT_END = 0x1004d6e0
RDATA = (0x1004e358, 0x10055bf8)
DATA = (0x10058000, 0x1006e000)
THUNKS = set()


def load():
    """Load the image and Ghidra's function export (thunks collected into THUNKS)."""
    pe = pefile.PE(IMAGE)
    ib = pe.OPTIONAL_HEADER.ImageBase
    funcs = []
    for line in open(os.path.join(EXPORT, 'functions.jsonl')):
        f = json.loads(line)
        if f.get('external'):
            continue
        e = int(f['entry'], 16)
        if f.get('thunk'):
            THUNKS.add(e)
            continue
        if e >= TEXT_END:
            continue
        hi = max(int(b[1], 16) for b in f['body']) + 1
        funcs.append((e, hi, f['name']))
    funcs.sort()
    refs = {}
    starts = [f[0] for f in funcs]
    for line in open(os.path.join(EXPORT, 'refs.tsv')):
        p = line.split('\t')
        try:
            a, t = int(p[0], 16), int(p[1], 16)
        except ValueError:
            continue
        if not (0x10001000 <= a < TEXT_END):
            continue
        i = bisect.bisect_right(starts, a) - 1
        if i < 0 or a >= funcs[i][1]:
            continue
        refs.setdefault(funcs[i][0], set()).add(t)
    return pe, ib, funcs, refs


def vftables(pe, ib, starts):
    """Runs of >= 2 dwords in .rdata pointing at function starts (or text)."""
    s = set(starts) | THUNKS
    data = pe.get_memory_mapped_image()
    out = []
    a = RDATA[0]
    while a < RDATA[1]:
        n = 0
        while a + 4 * n < RDATA[1]:
            v = struct.unpack_from('<I', data, a + 4 * n - ib)[0]
            if v in s or 0x10001000 <= v < TEXT_END:
                n += 1
            else:
                break
        if n >= 2:
            out.append((a, [struct.unpack_from('<I', data, a + 4 * k - ib)[0] for k in range(n)]))
            a += 4 * n
        else:
            a += 4
    return out


def main(argv):
    lo, hi = 0x10001000, TEXT_END
    nums = [int(x, 16) for x in argv if not x.startswith('--')]
    if len(nums) == 2:
        lo, hi = nums
    pe, ib, funcs, refs = load()
    starts = [f[0] for f in funcs]
    vft = vftables(pe, ib, starts)
    inv = {}
    for a, ents in vft:
        for k, e in enumerate(ents):
            inv.setdefault(e, []).append('%x[%d]' % (a, k))
    if '--vft' in argv:
        for a, ents in vft:
            print('%x %d: %s' % (a, len(ents), ' '.join('%x' % e for e in ents)))
        return
    for e, h, name in funcs:
        if not (lo <= e < hi):
            continue
        r = sorted(refs.get(e, ()))
        rd = ['%x' % t for t in r if RDATA[0] <= t < RDATA[1]]
        dd = ['%x' % t for t in r if DATA[0] <= t < DATA[1]]
        v = inv.get(e, [])
        print('%x %5d %s%s%s' % (e, h - e, ('rd=' + ','.join(rd[:6]) + ' ') if rd else '',
                                 ('d=' + ','.join(dd[:4]) + ' ') if dd else '',
                                 ('vft=' + ','.join(v[:3])) if v else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
