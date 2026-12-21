"""Shift-insensitive residue of a Kernel.dll relink: byte differences per symbol, each compared
at its own original address (docs/kernel.md "Checkpoint, end of 2026-11-03").

Usage: kernel_symdiff.py [<relinked dll>] [--json out.json] [--top N]

The whole-image residue (kernel_residue.py) is dominated by how far the D3DX block and the data
shift; this one is not:
  code  sum over every game function with a known original address (the ltcgmatch reports'
        MATCH/DIFF bindings and their aliases) of the bytes that differ between our copy (located
        by name in the relink map) and the original, over the original's own extent (orig_extent:
        to its int3 padding; the reports' `size` is our copy's, which undercounted until
        2026-11-04);
  data  the same per named game data item (.rdata/.data) of the reports' inferred names, over the
        distance to the next named item.
Relocation fields are masked on both sides: every base-relocated dword (.reloc) and the rel32
operand of each call/jmp/jcc.  A function missing from the relink counts all its bytes.
"""
import argparse
import bisect
import glob
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pefile  # noqa: E402
import capstone  # noqa: E402

import toolpaths  # noqa: E402
ORIG = os.path.join(toolpaths.GWX, 'Kernel.dll')
REPORTS = os.path.join(os.path.dirname(HERE), 'progress', 'kernel', 'silenthunter3', 'src', 'Kernel')
GAME_TEXT = (0x10001000, 0x1001c3b4)
GAME_DATA = [(0x10055b34, 0x10056a68), (0x100680a0, 0x10069640)]   # G_RDATA, G_DATA (kernel.py)
MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})')


class Img:
    """A PE image addressed by VA, with its set of base-relocated addresses."""

    def __init__(self, path):
        data = open(path, 'rb').read()
        self.pe = pefile.PE(data=data)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.mem = self.pe.get_memory_mapped_image()
        self.relocs = set()
        for blk in getattr(self.pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(e.rva + self.base)

    def read(self, va, n):
        o = va - self.base
        return bytes(self.mem[o:o + n])

    def mask(self, va, n, code):
        """bytearray(n) with 1 on base-relocated dwords and (code=True) rel32 branch operands."""
        m = bytearray(n)
        for k in range(n):
            if va + k in self.relocs:
                for j in range(k, min(k + 4, n)):
                    m[j] = 1
        if code:
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            md.skipdata = True
            for ins in md.disasm(self.read(va, n), va):
                b = ins.bytes
                off = ins.address - va
                rel = (b[0] in (0xe8, 0xe9) and len(b) == 5) or (len(b) == 6 and b[0] == 0x0f and 0x80 <= b[1] <= 0x8f)
                if rel:
                    for j in range(off + len(b) - 4, min(off + len(b), n)):
                        m[j] = 1
        return m


def orig_extent(img, va, limit):
    """Length of the original function at va: up to the int3 padding that follows its body.

    The reports' `size` is our compiled copy's, not the original's.  The original is walked
    linearly; its end is the first int3 (on an instruction boundary, at or past every branch
    target seen so far) whose run of int3 reaches a 16-byte boundary.  `limit` is the next
    known function start.
    """
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.skipdata = True
    raw = img.read(va, limit - va)
    maxt = va
    for ins in md.disasm(raw, va):
        b = ins.bytes
        if b[0] == 0xcc and ins.address >= maxt:
            q = ins.address
            while q < limit and raw[q - va] == 0xcc and q % 16:
                q += 1
            if q % 16 == 0 or q == limit:
                return ins.address - va
        rel = None
        if b[0] in (0xe8, 0xe9) and len(b) == 5:
            rel = struct.unpack('<i', b[1:5])[0]
        elif b[0] == 0xeb or 0x70 <= b[0] <= 0x7f:
            rel = struct.unpack('<b', b[1:2])[0]
        elif len(b) == 6 and b[0] == 0x0f and 0x80 <= b[1] <= 0x8f:
            rel = struct.unpack('<i', b[2:6])[0]
        if rel is not None and b[0] != 0xe8:
            t = ins.address + len(b) + rel
            if va <= t < limit:
                maxt = max(maxt, t)
    return limit - va


def known_names():
    """{name: (orig va, size or None, kind)} from the ltcgmatch reports."""
    out = {}
    for path in glob.glob(os.path.join(REPORTS, '*.ltcg.json')):
        rep = json.load(open(path))
        for f in rep.get('functions', []):
            if f.get('status') in ('MATCH', 'DIFF') and f.get('address') and f.get('symbol'):
                va = int(f['address'], 16)
                for n in [f['symbol']] + list(f.get('aliases') or []):
                    out.setdefault(n, (va, f.get('size'), 'code'))
            for n, v in (f.get('inferred') or {}).items():
                if not n.startswith('<'):
                    out.setdefault(n, (int(v, 16), None, 'data'))
    return out


def map_names(mapf):
    out = {}
    for line in open(mapf):
        m = MAPLINE.match(line)
        if m:
            out.setdefault(m.group(3), int(m.group(4), 16))
    return out


def measure(new_dll):
    """The per-symbol residue of a relinked DLL (its .map next to it): a dict with the code and
    data byte totals, item counts and the worst items."""
    a, b = Img(ORIG), Img(new_dll)
    ours = map_names(os.path.splitext(new_dll)[0] + '.map')
    our_addrs = sorted(set(ours.values()))
    names = known_names()
    res = {'code': 0, 'code_funcs': 0, 'code_missing': 0, 'data': 0, 'data_items': 0, 'worst': []}
    seen = set()
    # functions: once per original address, through any name the relink has
    by_va = {}
    for n, (va, size, kind) in names.items():
        if kind == 'code' and GAME_TEXT[0] <= va < GAME_TEXT[1] and size:
            by_va.setdefault(va, (size, []))[1].append(n)
    starts = sorted(set(by_va) | {GAME_TEXT[1]})
    for va, (size, ns) in sorted(by_va.items()):
        # the original's own extent (the reports' size is our copy's)
        size = orig_extent(a, va, starts[bisect.bisect_right(starts, va)])
        mine = next((ours[n] for n in ns if n in ours), None)
        if mine is None:
            res['code'] += size
            res['code_missing'] += 1
            res['worst'].append((size, '%08x %s (missing)' % (va, ns[0])))
            continue
        x, y = a.read(va, size), b.read(mine, size)
        ma, mb = a.mask(va, size, True), b.mask(mine, size, True)
        d = sum(1 for k in range(size) if not ma[k] and not mb[k] and x[k] != y[k])
        res['code'] += d
        res['code_funcs'] += 1
        if d:
            res['worst'].append((d, '%08x %s' % (va, ns[0])))
        seen.add(va)
    # data: named items in the game data blocks, extent = next named original item
    data = sorted({(va, n) for n, (va, size, kind) in names.items()
                   if kind == 'data' and any(lo <= va < hi for lo, hi in GAME_DATA)})
    starts = sorted({va for va, n in data})
    for va, n in data:
        if va in seen or n not in ours:
            continue
        seen.add(va)
        k = starts.index(va)
        hi = next(h for lo, h in GAME_DATA if lo <= va < h)
        size = min((starts[k + 1] if k + 1 < len(starts) else hi) - va, hi - va, 0x400)
        # and no further than our own copy's extent (next symbol in our map): otherwise the
        # neighbours that follow it in our data order are counted as its bytes
        j = bisect.bisect_right(our_addrs, ours[n])
        if j < len(our_addrs):
            size = min(size, our_addrs[j] - ours[n])
        x, y = a.read(va, size), b.read(ours[n], size)
        ma, mb = a.mask(va, size, False), b.mask(ours[n], size, False)
        d = sum(1 for j in range(size) if not ma[j] and not mb[j] and x[j] != y[j])
        res['data'] += d
        res['data_items'] += 1
        if d:
            res['worst'].append((d, '%08x %s (data)' % (va, n)))
    res['worst'].sort(reverse=True)
    return res


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('new', nargs='?', default=os.path.join(toolpaths.BUILD, 'relink', 'kernel', 'Kernel.dll'))
    ap.add_argument('--json')
    ap.add_argument('--top', type=int, default=0)
    a = ap.parse_args(argv)
    r = measure(a.new)
    print('symdiff code %d bytes (%d functions, %d missing), data %d bytes (%d items)' % (
        r['code'], r['code_funcs'], r['code_missing'], r['data'], r['data_items']))
    for d, what in r['worst'][:a.top]:
        print('  %6d  %s' % (d, what))
    if a.json:
        json.dump(r, open(a.json, 'w'), indent=1)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
