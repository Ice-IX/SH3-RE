r"""Small comparison helpers for a relinked image against its original (any PE: DLL, .act, EXE).

Usage:
  imgcmp.py residue <orig> <new>                     total differing bytes, per section
  imgcmp.py buckets <orig> <new> <lo> <hi> [step]    differing bytes per VA bucket (hex; step 0x100)
  imgcmp.py split   <img> <lo> <hi> [map]            split code into functions at 16-aligned starts
                                                     after padding / ret (sizes, first bytes, map names)
  imgcmp.py sbs     <imgA> <vaA> <nA> <imgB> <vaB> <nB>
                                                     aligned side-by-side disassembly (difflib), image
                                                     addresses shown as ADDR
  imgcmp.py rdseq   <orig> <new> <lo> <hi>           .rdata item-kind sequences (vftable runs vtN,
                                                     strings, other dwords), original vs ours, diffed

All VAs are hex.  These were scratch helpers of the plugin/MessageNet residue passes (2026-11-04),
kept here so that they survive scratch cleanups.
"""
import difflib
import re
import struct
import sys

import pefile
import capstone


def _pe(path):
    return pefile.PE(path)


def residue(orig, new):
    a = open(orig, 'rb').read()
    b = open(new, 'rb').read()
    pe = pefile.PE(data=a)
    tot = sum(1 for x, y in zip(a, b) if x != y) + abs(len(a) - len(b))
    secs = ' '.join('%s:%d' % (s.Name.rstrip(b'\0').decode(),
                               sum(1 for i in range(s.PointerToRawData, s.PointerToRawData + s.SizeOfRawData)
                                   if i < len(b) and a[i] != b[i])) for s in pe.sections)
    print('residue %d (len %d vs %d)  %s' % (tot, len(b), len(a), secs))


def buckets(orig, new, lo, hi, step=0x100):
    pa, pb = _pe(orig), _pe(new)
    base = pa.OPTIONAL_HEADER.ImageBase
    tot = 0
    for v in range(lo, hi, step):
        x = pa.get_data(v - base, step)
        y = pb.get_data(v - base, step)
        d = sum(1 for i in range(min(len(x), len(y))) if x[i] != y[i])
        tot += d
        if d:
            print('%08x %d' % (v, d))
    print('total', tot)


def split(img, lo, hi, mapfile=None):
    """Print the presumed functions of [lo, hi): a new one at every 16-aligned address after
    int3/nop/ret padding (size without int3 tail, first bytes, map name if given)."""
    names = {}
    if mapfile:
        for line in open(mapfile):
            m = re.match(r'^\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
            if m:
                names.setdefault(int(m.group(2), 16), m.group(1))
    pe = _pe(img)
    base = pe.OPTIONAL_HEADER.ImageBase
    d = pe.get_data(lo - base, hi - lo)
    starts = [lo]
    for v in range(lo + 16, hi, 16):
        o = v - lo
        if d[o - 1] in (0xcc, 0x90, 0xc3) or (o >= 3 and d[o - 3] == 0xc2):
            starts.append(v)
    starts.append(hi)
    for a, b in zip(starts, starts[1:]):
        seg = d[a - lo:b - lo]
        n = len(seg)
        while n and seg[n - 1] == 0xcc:
            n -= 1
        print('%08x %4x  %s  %s' % (a, n, seg[:12].hex(), names.get(a, '')[:60]))


def _dis(path, va, n):
    pe = _pe(path)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for i in md.disasm(pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, n), va):
        t = re.sub(r'0x[0-9a-f]{7,8}', 'ADDR', i.mnemonic + ' ' + i.op_str)
        out.append(('%4x' % (i.address - va), t))
    return out


def sbs(ia, va, na, ib, vb, nb):
    a, b = _dis(ia, va, na), _dis(ib, vb, nb)
    sm = difflib.SequenceMatcher(a=[t for _, t in a], b=[t for _, t in b], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        for k in range(max(i2 - i1, j2 - j1)):
            l = a[i1 + k] if i1 + k < i2 else None
            r = b[j1 + k] if j1 + k < j2 else None
            print('%s %-50s| %s' % (' ' if tag == 'equal' else '*', ('%s %s' % l)[:50] if l else '',
                                    ('%s %s' % r)[:50] if r else ''))


def _walk(path, lo, hi):
    """[(va, kind)] over [lo, hi): runs of .text pointers ('vtN'), C strings ('s:...'), other dwords ('d:hex')."""
    pe = _pe(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    rd = lambda v, n: pe.get_data(v - base, n)
    tlo = base + pe.sections[0].VirtualAddress
    thi = tlo + pe.sections[0].Misc_VirtualSize
    out = []
    va = lo
    while va < hi:
        v = struct.unpack('<I', rd(va, 4))[0]
        if tlo <= v < thi:
            st, n = va, 0
            while va < hi and tlo <= struct.unpack('<I', rd(va, 4))[0] < thi:
                va += 4
                n += 1
            out.append((st, 'vt%d' % n))
            continue
        raw = rd(va, 0x100)
        z = raw.find(b'\0')
        if z >= 2 and all(32 <= c < 127 or c in (9, 10) for c in raw[:z]):
            out.append((va, 's:' + raw[:z].decode('latin-1')[:36]))
            va = (va + z + 1 + 3) & ~3
            continue
        out.append((va, 'd:' + raw[:4].hex()))
        va += 4
    return out


def rdseq(orig, new, lo, hi):
    a, b = _walk(orig, lo, hi), _walk(new, lo, hi)
    sm = difflib.SequenceMatcher(a=[k for _, k in a], b=[k for _, k in b], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            print('   = %3d items  orig %08x  ours %08x  (%s)' % (i2 - i1, a[i1][0], b[j1][0], a[i1][1][:30]))
        else:
            for va, k in a[i1:i2]:
                print(' O %08x %s' % (va, k))
            for va, k in b[j1:j2]:
                print(' U %08x %s' % (va, k))


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd, args = argv[0], argv[1:]
    h = lambda x: int(x, 16)
    if cmd == 'residue':
        residue(*args[:2])
    elif cmd == 'buckets':
        buckets(args[0], args[1], h(args[2]), h(args[3]), h(args[4]) if len(args) > 4 else 0x100)
    elif cmd == 'split':
        split(args[0], h(args[1]), h(args[2]), args[3] if len(args) > 3 else None)
    elif cmd == 'sbs':
        sbs(args[0], h(args[1]), h(args[2]), args[3], h(args[4]), h(args[5]))
    elif cmd == 'rdseq':
        rdseq(args[0], args[1], h(args[2]), h(args[3]))
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
