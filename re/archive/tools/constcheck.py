"""Referenced-constant check for the function matchers (sh3match, ltcgmatch).

The matchers compare code bytes with relocation fields masked, so a function that loads the WRONG
constant (a __real@ float/double, a string literal, an entry of a const table) still MATCHes:
Kernel's sFloatArrayController::Reset used 1/65535 where the original has 1/65534.  This module
follows every DIR32 relocation of a compiled function into a read-only, relocation-free data
object of the same .obj and compares that object's bytes with the bytes at the address the
ORIGINAL's relocated dword points to.

Objects checked (target symbol defined in a non-code, non-bss, non-writable section without
relocations of its own):
  * __real@<hex> / __xmm@<hex>: the constant's full width (from the name: 8 hex digits = 4 bytes,
    16 = 8, 32 = 16; otherwise the section/object size);
  * ??_C@ string literals: the string up to and including its NUL (wide literals ??_C@_1: up to
    the 16-bit NUL);
  * other const data: from the symbol to the next symbol of the section (or its end).
Static (unnamed) .rdata contents are checked the same way (to the next symbol or a NUL for text).

    const_mismatches(obj, sec, addr, img) -> [(reloc offset, symbol, want bytes, got bytes)]

`img` is anything with read(va, n) (sh3match's Image; ltcgmatch's image class).
Core matching library (sh3match's CONST status); no command line."""
import struct

SCN_CNT_CODE = 0x20
SCN_CNT_UNINIT = 0x80
SCN_MEM_WRITE = 0x80000000
REL_DIR32 = 0x06


def _is_const_section(sec):
    return not (sec.chars & SCN_CNT_CODE) and not (sec.chars & SCN_CNT_UNINIT) and \
        not (sec.chars & SCN_MEM_WRITE) and not sec.relocs and len(sec.data) > 0


def _object_extent(obj, sym, tsec):
    """(start, length) of the data object a symbol names inside its section."""
    start = sym.value
    data = bytes(tsec.data)
    name = sym.name or ''
    for pre in ('__real@', '__xmm@'):
        if name.startswith(pre):
            h = name[len(pre):]
            if len(h) in (8, 16, 32) and all(c in '0123456789abcdefABCDEF' for c in h):
                return start, len(h) // 2
    if name.startswith('??_C@_1'):          # wide string literal: up to the 16-bit NUL
        i = start
        while i + 1 < len(data) and data[i:i + 2] != b'\x00\x00':
            i += 2
        return start, min(i + 2, len(data)) - start
    if name.startswith('??_C@'):            # narrow string literal: up to the NUL
        i = data.find(b'\x00', start)
        return start, (i + 1 if i >= 0 else len(data)) - start
    # other objects: up to the next symbol of the same section
    nxt = len(data)
    for s in obj.symbols:
        if s.secnum == sym.secnum and start < s.value < nxt:
            nxt = s.value
    return start, nxt - start


def const_mismatches(obj, sec, addr, img, orig=None):
    """[(offset, symbol name, want, got)] for every DIR32 relocation of `sec` (compiled at original
    address `addr`) into one of this object's constant objects whose bytes differ from the bytes the
    original's relocated dword points to.  `orig`: the original function bytes (read if None)."""
    if orig is None:
        try:
            orig = bytes(img.read(addr, len(sec.data)))
        except Exception:
            return []
    out = []
    for r in sec.relocs:
        if r.type != REL_DIR32 or r.offset + 4 > len(orig) or r.offset + 4 > len(sec.data):
            continue
        sym = obj.symbol_by_index.get(r.symidx) if isinstance(obj.symbol_by_index, dict) else obj.symbol_by_index[r.symidx]
        if sym is None or sym.secnum <= 0:
            continue
        tsec = obj.section(sym.secnum)
        if not _is_const_section(tsec):
            continue
        field = struct.unpack_from('<i', sec.data, r.offset)[0]        # addend in our object
        target = struct.unpack_from('<I', orig, r.offset)[0]            # absolute address in the original
        ours = sym.value + field                                         # referenced offset in tsec
        # the object containing it: the named symbol of the section at or below `ours` (a section
        # symbol, value 0 and named like the section, stands for the section start only)
        owner = None
        for s in obj.symbols:
            if s.secnum == sym.secnum and s.value <= ours and not (s.name or '').startswith('.') and \
                    (owner is None or s.value > owner.value):
                owner = s
        if owner is None and not (sym.name or '').startswith('.') and not 0 <= ours < len(tsec.data):
            # a biased base (`table[i - k]` folded into the displacement): the reference points in front of the
            # section (or behind it), so the object is the referenced symbol's own (fableL3: MapGrid 0x49ca80
            # reads g_gridBandsA[r - 6], whose base lies below the table)
            owner = sym
        if owner is not None:
            start, n = _object_extent(obj, owner, tsec)
        else:                                   # anonymous data: to the next symbol, a text NUL, 256 B
            start = ours
            data = bytes(tsec.data)
            nxt = min([s.value for s in obj.symbols if s.secnum == sym.secnum and s.value > ours] + [len(data)])
            nul = data.find(b'\x00', ours, nxt)
            n = min((nul + 1 if nul >= 0 else nxt), start + 256) - start
        if n <= 0 or start + n > len(tsec.data):
            continue
        # compare the whole object, aligned on its start (the reference may point inside it)
        want = bytes(tsec.data[start:start + n])
        try:
            got = bytes(img.read((target - (ours - start)) & 0xFFFFFFFF, n))
        except Exception:
            got = b''
        if got != want:
            out.append((r.offset, sym.name, want, got))
    return out


def describe(m):
    """One-line text of a mismatch tuple (floats/doubles and printable strings decoded, else hex)."""
    off, name, want, got = m
    def fmt(b):
        if len(b) in (4, 8):
            try:
                return '%r' % (struct.unpack('<f' if len(b) == 4 else '<d', b)[0],)
            except struct.error:
                pass
        t = b.rstrip(b'\x00')
        if t and all(32 <= c < 127 for c in t):
            return repr(t.decode('latin1'))
        return b.hex()
    return '+%#x %s: ours %s, original %s' % (off, name, fmt(want), fmt(got))
