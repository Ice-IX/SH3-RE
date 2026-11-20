"""Infer, for sh3.exe, which piece owns each part of every secondary section.

Pieces (global link order) and their primary .text ranges are fixed below;
CRT pieces are claimed by msvcrt.lib members.  Output: JSON written next to
this file (sh3exe_partition.json), consumed by layouts/sh3exe.py.

Evidence: references from re/analysis/sh3exe/refs.tsv (Ghidra export) plus a linear
disassembly of the secondary code sections and the pointers in the data sections; each
item is labelled with a monotone (isotonic) piece assignment (tools/partition.py), since
the pieces contribute to every section in link order.  The module also serves as a
library: layouts/sh3exe.py imports PIECES, SECTIONS and sweep_refs.

Usage: python re/layouts/sh3exe_partition.py    (prints the boundaries per section)
Environment:
  SH3_E_END          end of the command-line objects (piece E; default 0x4028a0)
  SH3_PARTITION_OUT  output path (default layouts/sh3exe_partition.json)
"""
import json
import os
import struct
import sys

import capstone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from image import Image  # noqa: E402
from partition import isotonic_labels, boundaries  # noqa: E402

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'
EXPORT = os.path.join(os.path.dirname(HERE), 'analysis', 'sh3exe')
LO, HI = 0x400000, 0x632000

# End of the command-line objects (input.cpp, Main.cpp, Timer.cpp, Window.cpp);
# the rest of the game code up to 0x4d6640 is static-library members (G).
E_END = int(os.environ.get('SH3_E_END', '0x4028a0'), 16)

# piece name, primary .text ranges
PIECES = [
    ('E', [(0x401000, E_END)]),
    ('G', [(E_END, 0x4d6640)]),
    ('A', [(0x4d68f0, 0x50ecb4)]),
    ('B', [(0x50ed50, 0x517590)]),
    ('CRT1', [(0x5175d2, 0x517c18)]),
    ('ATL', [(0x517c18, 0x517f64)]),
    ('C', [(0x518100, 0x519ff2)]),
    ('CRT2', [(0x51a00a, 0x51a0c0)]),
]
NAMES = [p[0] for p in PIECES]

# secondary sections of the vanilla image: name -> (start, end)
SECTIONS = {
    '.text$x': (0x51a0c0, 0x51a250),
    '.text$yc': (0x51a250, 0x51bd90),
    '.text$yd': (0x51bd90, 0x51cf8a),
    '.rdata': (0x51da74, 0x5330a0),
    '.rdata$r': (0x5330a0, 0x5330f0),
    '.xdata$x': (0x533168, 0x533bf4),
    '.CRT$XCU': (0x53b008, 0x53b2a0),
    '.data': (0x53b2b0, 0x543b08),
    '.bss': (0x543b10, 0x631128),   # 0x543b04-0x543b10 is the group's alignment (16: SeaFFT.obj's .bss), fableL17
}
CODE_SECTIONS = ('.text$x', '.text$yc', '.text$yd')
COMDAT_SECTIONS = ('.rdata',)


def primary_owner(va):
    for i, (name, ranges) in enumerate(PIECES):
        for a, b in ranges:
            if a <= va < b:
                return i
    return None


def sweep_refs(img, start, end):
    """(from, to, 'rel'|'abs') for a linear disassembly of start..end."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = img.read(start, end - start)
    out = []
    pos = 0
    while pos < len(code):
        if code[pos] == 0xCC:
            pos += 1
            continue
        ins = next(md.disasm(code[pos:pos + 16], start + pos), None)
        if ins is None:
            pos += 1
            continue
        b = bytes(ins.bytes)
        if b[0] in (0xE8, 0xE9) and len(b) == 5:
            out.append((ins.address, (ins.address + 5 + struct.unpack_from('<i', b, 1)[0]) & 0xFFFFFFFF, 'rel'))
        else:
            for k in range(1, len(b) - 3):
                v = struct.unpack_from('<I', b, k)[0]
                if LO <= v < HI:
                    out.append((ins.address, v, 'abs'))
        pos += ins.size
    return out


def pointer_refs(img, start, end):
    out = []
    data = img.read(start, end - start)
    for k in range(0, len(data) - 3, 4):
        v = struct.unpack_from('<I', data, k)[0]
        if 0x401000 <= v < HI:
            out.append((start + k, v, 'ptr'))
    return out


def main():
    """Collect the references, split each secondary section into items (referenced addresses
    and data.tsv entries), label the items in two rounds (code-side sections first, then the
    data they reference) and write the boundaries JSON."""
    img = Image(IMAGE)
    refs = []
    with open(os.path.join(EXPORT, 'refs.tsv')) as f:
        for line in f:
            p = line.split('\t')
            try:
                refs.append((int(p[0], 16), int(p[1], 16), p[2]))
            except ValueError:
                pass
    for s in CODE_SECTIONS:
        refs += sweep_refs(img, *SECTIONS[s])
    for s in ('.rdata', '.rdata$r', '.xdata$x', '.CRT$XCU', '.data'):
        refs += pointer_refs(img, *SECTIONS[s])
    refs = sorted(set(refs))

    # item starts per section: every referenced address and every data item
    starts = {s: set([a]) for s, (a, b) in SECTIONS.items()}

    def sec_of(va):
        for s, (a, b) in SECTIONS.items():
            if a <= va < b:
                return s
        return None

    for frm, to, _ in refs:
        s = sec_of(to)
        if s:
            starts[s].add(to)
    with open(os.path.join(EXPORT, 'data.tsv')) as f:
        for line in f:
            va = int(line.split('\t')[0], 16)
            s = sec_of(va)
            if s:
                starts[s].add(va)

    items = {s: sorted(v) for s, v in starts.items()}

    def item_of(va):
        s = sec_of(va)
        if not s:
            return None
        lst = items[s]
        import bisect
        i = bisect.bisect_right(lst, va) - 1
        return (s, lst[i])

    owner = {}  # (section, item_start) -> piece index, filled iteratively

    def piece_of(va):
        p = primary_owner(va)
        if p is not None:
            return p
        it = item_of(va)
        return owner.get(it) if it else None

    result = {}
    # Labelling order: code-side sections first, then data that they reference.
    order = ['.text$x', '.text$yc', '.text$yd', '.CRT$XCU', '.xdata$x', '.rdata', '.rdata$r', '.data', '.bss']
    for rnd in range(2):
        for s in order:
            ev = {it: {} for it in items[s]}
            incoming = {}
            for frm, to, kind in refs:
                if sec_of(to) == s:
                    p = piece_of(frm)
                    if p is not None:
                        d = incoming.setdefault(item_of(to)[1], {})
                        d[p] = d.get(p, 0) + 2
            for it, d in incoming.items():
                if s in COMDAT_SECTIONS:
                    # constants, strings and vtables are COMDATs: the first object
                    # (in link order) that references one is the one that contributes it
                    p = min(d)
                    ev[it][p] = ev[it].get(p, 0) + sum(d.values())
                else:
                    for p, w in d.items():
                        ev[it][p] = ev[it].get(p, 0) + w
            for frm, to, kind in refs:
                if sec_of(frm) == s:
                    p = piece_of(to)
                    # calling into library code (atexit, CRT helpers) says nothing about ownership
                    if p is not None and not NAMES[p].startswith('CRT'):
                        d = ev[item_of(frm)[1]]
                        d[p] = d.get(p, 0) + 1
            evl = [ev[it] for it in items[s]]
            labels = isotonic_labels(evl, len(PIECES))
            for it, lab in zip(items[s], labels):
                owner[(s, it)] = lab
            result[s] = boundaries(items[s], labels, NAMES, SECTIONS[s][1])
    out = {'sections': SECTIONS, 'pieces': PIECES, 'ranges': result}
    with open(os.environ.get('SH3_PARTITION_OUT', os.path.join(HERE, 'sh3exe_partition.json')), 'w') as f:
        json.dump(out, f, indent=1)
    for s in order:
        print(s, ' '.join('%s=%06x-%06x' % (k, v[0], v[1]) for k, v in sorted(result[s].items(), key=lambda kv: kv[1][0])))


if __name__ == '__main__':
    main()
