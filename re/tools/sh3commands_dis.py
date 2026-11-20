"""Linear-sweep disassembly of the sh3commands piece (or any range) with annotations.

Usage: sh3commands_dis.py [start end] [--funcs]   (hex addresses; default 0x50ed50 0x517590)
  --funcs : only list detected function starts with sizes.
Calls/jumps to import thunks and IAT operands are named (demangled), strings shown.

Function boundaries come from one capstone linear sweep over the whole range (sweep()):
  * the range start;
  * the end of an int3 (0xCC) padding run that is 16-aligned (and a 16-aligned address right
    after a switch table);
  * targets of `call rel32` instructions decoded on the instruction stream (never raw 0xE8
    bytes inside other instructions), from the range and from a sweep of the whole .text,
    plus `jmp rel32` targets whose jump lies outside the range (tail jumps);
  * pointers from .rdata/.data into the range, only when they land on an instruction boundary
    that follows padding / an unconditional end of flow (int3, ret, jmp, a table).
Switch tables (`jmp [reg*4+tbl]`, `movzx r, byte ptr [r+tbl]`) found on the stream are emitted
as `dd` / `db` lines instead of being decoded as code; undecodable bytes become `db` lines.
"""
import os
import re
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
IMPORTS = r'E:\SH3\re\analysis\sh3exe_imports.tsv'

JMP_TBL = re.compile(r'^dword ptr \[(?:e[a-z]{2}\*4 \+ )0x([0-9a-f]+)\]$')
BYTE_TBL = re.compile(r'^e[a-z]{2}, byte ptr \[e[a-z]{2} \+ 0x([0-9a-f]+)\]$')
CMP_IMM = re.compile(r'^e[a-z]{2}, (0x[0-9a-f]+|\d+)$')
FLOW_END = ('int3', 'ret', 'retf', 'jmp', 'dd', 'db')


def load_imports():
    out = {}
    for line in open(IMPORTS, encoding='latin1'):
        p = line.rstrip('\n').split('\t')
        if len(p) >= 3:
            out[int(p[1], 16)] = (p[0], p[2], p[3] if len(p) > 3 else p[2])
    return out


def cstring(img, va):
    """The printable NUL-terminated string at va (2..99 chars), else None."""
    try:
        b = img.read(va, 100)
    except ValueError:
        return None
    end = b.find(b'\0')
    if end < 2:
        return None
    s = b[:end]
    if all(32 <= c < 127 or c in (9, 10, 13) for c in s):
        return s.decode('latin1')
    return None


class Item:
    """One sweep item: a decoded instruction or a data unit (dd/db)."""
    __slots__ = ('address', 'size', 'mnemonic', 'op_str', 'bytes')

    def __init__(self, address, raw, mnemonic, op_str):
        self.address = address
        self.size = len(raw)
        self.bytes = raw
        self.mnemonic = mnemonic
        self.op_str = op_str


def _sweep_once(code, start, end, forced):
    """One linear-sweep pass over code at start: instructions plus inline switch tables (dword
    jump tables, byte index tables) found on the way; returns the Item list."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    items = []
    dword_tbl = set()
    byte_tbl = {}            # address -> length (None = until 0xCC)
    n = len(code)
    off = 0
    last_cmp = None
    while off < n:
        a = start + off
        if a in dword_tbl:
            k = 0
            while off + 4 <= n:
                v = struct.unpack_from('<I', code, off)[0]
                if k and (start + off in byte_tbl or start + off in dword_tbl):
                    break
                if not (start <= v < end):
                    break
                items.append(Item(start + off, code[off:off + 4], 'dd', '0x%x' % v))
                off += 4
                k += 1
            if k:
                continue
        if a in byte_tbl:
            ln = byte_tbl[a]
            k = 0
            while off < n and (k < ln if ln is not None else code[off] != 0xCC):
                if k and (start + off in dword_tbl or start + off in byte_tbl):
                    break
                items.append(Item(start + off, code[off:off + 1], 'db', '0x%x' % code[off]))
                off += 1
                k += 1
            if k:
                continue
        resync = False
        for ins in md.disasm(code[off:], a):
            ia = ins.address
            if ia in dword_tbl or ia in byte_tbl:
                resync = True
                break
            if any(ia < f < ia + ins.size for f in forced):
                for b in range(ia, min(f for f in forced if ia < f < ia + ins.size)):
                    items.append(Item(b, code[b - start:b - start + 1], 'db', '0x%x' % code[b - start]))
                off = min(f for f in forced if ia < f < ia + ins.size) - start
                resync = True
                break
            items.append(Item(ia, bytes(ins.bytes), ins.mnemonic, ins.op_str))
            off = ia + ins.size - start
            if ins.mnemonic == 'cmp':
                m = CMP_IMM.match(ins.op_str)
                last_cmp = int(m.group(1), 0) if m else last_cmp
            elif ins.mnemonic == 'jmp':
                m = JMP_TBL.match(ins.op_str)
                if m:
                    t = int(m.group(1), 16)
                    if ia < t < end:
                        dword_tbl.add(t)
            elif ins.mnemonic == 'movzx':
                m = BYTE_TBL.match(ins.op_str)
                if m:
                    t = int(m.group(1), 16)
                    if ia < t < end:
                        byte_tbl[t] = (last_cmp + 1) if last_cmp is not None and last_cmp < 0x1000 else None
        else:
            if off < n and not resync and start + off not in dword_tbl and start + off not in byte_tbl:
                # capstone stopped on an undecodable byte
                items.append(Item(start + off, code[off:off + 1], 'db', '0x%x' % code[off]))
                off += 1
    return items


def call_targets(items, start, end):
    out = set()
    for it in items:
        if it.mnemonic == 'call' and it.size == 5 and it.bytes[0] == 0xE8:
            t = int(it.op_str, 16)
            if start <= t < end:
                out.add(t)
    return out


_TEXT_REFS = {}


def text_refs(img):
    """(call targets, jmp rel targets by site) of a linear sweep of the whole .text (cached)."""
    if img.path not in _TEXT_REFS:
        nm, va, vsz, rp, rs = img.section('.text')
        n = min(vsz, rs)
        items = _sweep_once(img.read(va, n), va, va + n, set())
        calls, jmps = set(), []
        for it in items:
            if it.bytes[0] == 0xE8 and it.size == 5 and it.mnemonic == 'call':
                calls.add(int(it.op_str, 16))
            elif it.mnemonic == 'jmp' and it.bytes[0] == 0xE9 and it.size == 5:
                jmps.append((it.address, int(it.op_str, 16)))
        _TEXT_REFS[img.path] = (calls, jmps)
    return _TEXT_REFS[img.path]


def sweep(img, start, end, whole_text=True):
    """Linear sweep of [start, end). Returns (items, function starts).

    whole_text: also take `call rel32` targets decoded anywhere in .text and `jmp rel32`
    targets from outside the range (tail jumps from .text$yc initializers etc.)."""
    code = img.read(start, end - start)
    forced = set()
    ext = set()
    if whole_text:
        calls, jmps = text_refs(img)
        ext |= {t for t in calls if start <= t < end}
        ext |= {t for a, t in jmps if start <= t < end and not (start <= a < end)}
    items = _sweep_once(code, start, end, forced)
    # A real call target that the sweep stepped over (misaligned stream) forces a resync.
    for _ in range(3):
        bound = {it.address for it in items}
        miss = {t for t in call_targets(items, start, end) | ext if t not in bound}
        if not miss:
            break
        forced |= miss
        items = _sweep_once(code, start, end, forced)
    bound = {}
    for k, it in enumerate(items):
        bound[it.address] = k
    starts = {start}
    # padding splits
    for k, it in enumerate(items):
        if k and items[k - 1].mnemonic == 'int3' and it.mnemonic != 'int3' and it.address % 16 == 0:
            starts.add(it.address)
        if k and items[k - 1].mnemonic in ('dd', 'db') and it.mnemonic not in ('dd', 'db', 'int3') \
                and it.address % 16 == 0:
            starts.add(it.address)
    # real call targets
    for t in call_targets(items, start, end) | ext:
        if t in bound and items[bound[t]].mnemonic not in ('dd', 'db', 'int3'):
            starts.add(t)
    # .rdata/.data pointers: instruction boundary after padding / end of flow
    for sec in ('.rdata', '.data'):
        nm, va, vsz, rp, rs = img.section(sec)
        d = img.read(va, rs)
        for o in range(0, len(d) - 3, 4):
            t = struct.unpack_from('<I', d, o)[0]
            if start <= t < end and t in bound:
                k = bound[t]
                if items[k].mnemonic in ('dd', 'db', 'int3'):
                    continue
                if k == 0 or items[k - 1].mnemonic in FLOW_END:
                    starts.add(t)
    return items, sorted(starts)


def split_funcs(img, start, end):
    return sweep(img, start, end)[1]


def main(argv):
    funcs_only = '--funcs' in argv
    argv = [a for a in argv if not a.startswith('--')]
    start, end = (int(argv[0], 16), int(argv[1], 16)) if len(argv) >= 2 else (0x50ed50, 0x517590)
    img = Image(IMG)
    imps = load_imports()
    # thunks: jmp [iat] in .text
    thunks = {}
    text = img.section('.text')
    raw = img.read(text[1], text[2])
    for m in re.finditer(rb'\xff\x25', raw):
        va = text[1] + m.start()
        iat = struct.unpack_from('<I', raw, m.start() + 2)[0]
        if iat in imps:
            thunks[va] = imps[iat]
    items, starts = sweep(img, start, end)
    if funcs_only:
        for k, s in enumerate(starts):
            e = starts[k + 1] if k + 1 < len(starts) else end
            print('%08x %5d' % (s, e - s))
        return
    sset = set(starts)
    k = 0
    for fi, s in enumerate(starts):
        e = starts[fi + 1] if fi + 1 < len(starts) else end
        print('\n==== %08x (%d)' % (s, e - s))
        while k < len(items) and items[k].address < e:
            ins = items[k]
            k += 1
            if ins.mnemonic == 'int3':
                continue
            note = []
            for m in re.finditer(r'0x([0-9a-f]{5,8})', ins.op_str):
                v = int(m.group(1), 16)
                if v in imps:
                    note.append('[IAT %s] %s' % (imps[v][0], imps[v][2]))
                elif v in thunks:
                    note.append('[thunk %s] %s' % (thunks[v][0], thunks[v][2]))
                elif v in sset:
                    note.append('fn_%08x' % v)
                elif ins.mnemonic not in ('dd', 'db') and not (start <= v < end):
                    st = cstring(img, v)
                    if st:
                        note.append(repr(st[:70]))
            print('  %08x  %-22s %-6s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                ('   ; ' + ' | '.join(note)) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
