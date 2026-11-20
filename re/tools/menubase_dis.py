r"""Annotated linear disassembly for the menubase range (owned by the menubase agent).

Usage:
  menubase_dis.py list [lo hi]          list function boundaries (lo/hi hex)
  menubase_dis.py dis <addr> [<addr>..]  disassemble whole functions
  menubase_dis.py vt <addr> [n]          dump a vtable (n entries)
  menubase_dis.py xref <addr>            callers / data refs of an address

Boundaries come from: Ghidra entries, every rel32 call target in .text, every
.rdata dword pointing into .text, and 16-aligned addresses preceded by int3 padding.
Annotations: IAT names (demangled), thunk targets (jmp [IAT]), strings, floats.

Inputs: E:\SH3\vanilla\sh3.exe.vanilla, re/analysis/sh3exe_imports.tsv and
re/analysis/sh3exe/functions.jsonl.  The boundary set is cached in
re/tools/__pycache__/menubase_bounds.json (delete it to recompute).
"""
import json
import os
import re
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
ANA = r'E:\SH3\re\analysis'
CACHE = os.path.join(os.path.dirname(__file__), '__pycache__', 'menubase_bounds.json')

img = Image(IMG)
_, TEXT_VA, TEXT_VS, _, _ = img.section('.text')
_, RD_VA, RD_VS, _, _ = img.section('.rdata')
_, DA_VA, DA_VS, _, _ = img.section('.data')
TEXT = img.read(TEXT_VA, TEXT_VS)


def load_imports():
    iat = {}
    with open(os.path.join(ANA, 'sh3exe_imports.tsv'), encoding='latin1') as f:
        for line in f:
            p = line.rstrip('\r\n').split('\t')
            if len(p) >= 3:
                dem = p[3] if len(p) > 3 and p[3] else p[2]
                iat[int(p[1], 16)] = (p[0], p[2], dem)
    return iat


IAT = load_imports()


def thunks():
    """Import thunks (`jmp [IAT]`, FF 25) from 0x4d6640 to the end of .text: {address: IAT slot}."""
    out = {}
    a = 0x4d6640
    end = TEXT_VA + TEXT_VS
    while a < end:
        o = a - TEXT_VA
        if TEXT[o:o + 2] == b'\xff\x25':
            slot = struct.unpack_from('<I', TEXT, o + 2)[0]
            out[a] = slot
            a += 6
        else:
            a += 1
    return out


def sweep(lo, hi, md):
    """Linear sweep: a function ends at a ret/jmp past every internal branch target,
    followed by int3 padding up to a 16-byte boundary (or directly at one)."""
    out = {lo}
    pos = lo
    far = lo
    while pos < hi:
        o = pos - TEXT_VA
        ins = next(md.disasm(TEXT[o:o + 16], pos), None)
        if ins is None:
            pos += 1
            continue
        nxt = pos + ins.size
        if ins.mnemonic.startswith('j') and ins.op_str.startswith('0x'):
            t = int(ins.op_str, 16)
            if pos < t < pos + 0x4000:
                far = max(far, t)
        end = ins.mnemonic in ('ret', 'retn') or (ins.mnemonic == 'jmp')
        pos = nxt
        if end and nxt > far:
            p = nxt
            while p < hi and TEXT[p - TEXT_VA] == 0xCC:
                p += 1
            if (p & 0xF) == 0 and (p > nxt or (nxt & 0xF) == 0):
                out.add(p)
                pos = p
                far = p
    return out


def bounds():
    """Function starts of .text (see the module docstring for the evidence used), cached in CACHE."""
    if os.path.exists(CACHE):
        return set(json.load(open(CACHE)))
    s = set()
    with open(os.path.join(ANA, 'sh3exe', 'functions.jsonl')) as f:
        for l in f:
            j = json.loads(l)
            s.add(int(j['entry'], 16))
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    # call rel32 targets (byte scan, filtered)
    for i in range(len(TEXT) - 5):
        if TEXT[i] == 0xE8:
            t = TEXT_VA + i + 5 + struct.unpack_from('<i', TEXT, i + 1)[0]
            if TEXT_VA <= t < TEXT_VA + TEXT_VS and (t & 0xF) == 0:
                s.add(t)
    rd = img.read(RD_VA, RD_VS)
    def tp(i):
        v = struct.unpack_from('<I', rd, i)[0] if 0 <= i <= len(rd) - 4 else 0
        return v if TEXT_VA <= v < TEXT_VA + TEXT_VS else 0
    for i in range(0, len(rd) - 3, 4):
        v = tp(i)
        if v and v < 0x4d6640 and (tp(i - 4) or tp(i + 4)):
            s.add(v)
    s.update(sweep(0x4c9000, 0x4d6640, md))
    s = sorted(x for x in s if TEXT_VA <= x < TEXT_VA + TEXT_VS and (x & 0xF) == 0)
    os.makedirs(os.path.dirname(CACHE), exist_ok=True)
    json.dump(s, open(CACHE, 'w'))
    return set(s)


B = sorted(bounds())
TH = thunks()


def fend(a):
    """End of function at a: the start of the next boundary, minus trailing int3 padding."""
    import bisect
    i = bisect.bisect_right(B, a)
    e = B[i] if i < len(B) else TEXT_VA + TEXT_VS
    while e > a and TEXT[e - 1 - TEXT_VA] == 0xCC:
        e -= 1
    return e


def cstring(va):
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


def note_for(v):
    """Annotation for an operand value: import, thunk, known function, string or .rdata float/double."""
    if v in IAT:
        return 'IMP %s!%s' % (IAT[v][0], IAT[v][2])
    if v in TH:
        sl = TH[v]
        if sl in IAT:
            return 'THUNK %s!%s' % (IAT[sl][0], IAT[sl][2])
        return 'THUNK ?%x' % sl
    if TEXT_VA <= v < TEXT_VA + TEXT_VS:
        return 'fn_%x' % v if v in set(B) else None
    s = cstring(v)
    if s:
        return repr(s[:70])
    if RD_VA <= v < RD_VA + RD_VS:
        try:
            raw = img.read(v, 8)
            f = struct.unpack('<f', raw[:4])[0]
            d = struct.unpack('<d', raw)[0]
            return 'rdata[%s] f=%g d=%g' % (raw[:4].hex(), f, d)
        except ValueError:
            pass
    return None


def dis(a, out=sys.stdout):
    """Write the annotated disassembly of the function starting at a."""
    e = fend(a)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out.write('; ---- fn_%x  size %#x (%d)\n' % (a, e - a, e - a))
    code = img.read(a, e - a)
    for ins in md.disasm(code, a):
        note = []
        for m in re.finditer(r'0x([0-9a-f]{5,8})', ins.op_str):
            n = note_for(int(m.group(1), 16))
            if n:
                note.append(n)
        out.write('  %08x  %-22s %-6s %s%s\n' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                               ('   ; ' + ', '.join(note)) if note else ''))


def xref(t):
    """References to t: rel32 call/jmp sites in .text and raw dwords equal to t in .text/.rdata/.data."""
    out = []
    for i in range(len(TEXT) - 5):
        if TEXT[i] in (0xE8, 0xE9):
            if TEXT_VA + i + 5 + struct.unpack_from('<i', TEXT, i + 1)[0] == t:
                out.append(('call' if TEXT[i] == 0xE8 else 'jmp', TEXT_VA + i))
    pat = struct.pack('<I', t)
    for name, base, size in (('.text', TEXT_VA, TEXT_VS), ('.rdata', RD_VA, RD_VS), ('.data', DA_VA, DA_VS)):
        data = img.read(base, size)
        j = data.find(pat)
        while j >= 0:
            out.append((name, base + j))
            j = data.find(pat, j + 1)
    return out


def main(argv):
    cmd = argv[0]
    if cmd == 'list':
        lo = int(argv[1], 16) if len(argv) > 1 else 0x4ca000
        hi = int(argv[2], 16) if len(argv) > 2 else 0x4d6640
        for a in B:
            if lo <= a < hi:
                print('%x %d' % (a, fend(a) - a))
    elif cmd == 'dis':
        for x in argv[1:]:
            dis(int(x, 16))
    elif cmd == 'vt':
        a = int(argv[1], 16)
        n = int(argv[2]) if len(argv) > 2 else 40
        for k in range(n):
            v = img.u32(a + 4 * k)
            print('  [%2d] +%#04x %08x %s' % (k, 4 * k, v, note_for(v) or ''))
    elif cmd == 'xref':
        for k, w in xref(int(argv[1], 16)):
            print(k, '%x' % w)


if __name__ == '__main__':
    main(sys.argv[1:])
