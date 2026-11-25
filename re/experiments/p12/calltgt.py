"""calltgt.py OUR.act: for every MATCH function of re/progress/multiplayer, compare the call / jmp rel32 targets
of the original with ours by name (package P12; the coordinator's p13 lesson: sh3match binds unknown externals
to the original's targets, so a MATCH can hide a call to another function).  The original's target is named by
the reports (every name at that address, ICF aliases included), ours by our link map (every name at that address:
our link folds identical bodies too).  A pair agrees when the two name sets share a name, or both are the same
import thunk.  Prints the disagreements and the counts."""
import glob
import json
import re
import struct
import sys
from collections import defaultdict

import capstone
import pefile

OUR = sys.argv[1]
MAP = OUR[:-4] + '.map'
ORIG = 'E:/SH3/vanilla/steam/Multiplayer.act'
MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', re.I)


def load(p):
    pe = pefile.PE(p)
    img = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            iat[i.address] = d.dll.decode().lower() + '!' + (i.name.decode() if i.name else '#%d' % i.ordinal)
    return img, base, iat


oimg, obase, oiat = load(ORIG)
nimg, nbase, niat = load(OUR)
onames = defaultdict(set)
funcs = []
for p in glob.glob('E:/SH3/re/progress/multiplayer/**/*.json', recursive=True):
    for f in json.load(open(p))['functions']:
        a = int(f['address'], 16)
        onames[a].add(f['symbol'])
        for v in (f.get('inferred') or {}).values():
            if isinstance(v, str):
                pass
        if f.get('status') == 'MATCH' and f.get('size'):
            funcs.append((a, f['symbol'], f['size']))
nnames = defaultdict(set)
nby = {}
for line in open(MAP, encoding='latin1'):
    m = MAPLINE.match(line)
    if m and int(m.group(1), 16) > 0:
        va = int(m.group(4), 16)
        nnames[va].add(m.group(3))
        nby.setdefault(m.group(3), va)


def thunk(img, base, iat, va):
    o = va - base
    if 0 <= o < len(img) - 6 and img[o] == 0xff and img[o + 1] == 0x25:
        return iat.get(struct.unpack_from('<I', img, o + 2)[0])
    return None


md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
bad = ok = unnamed = 0
for a, sym, size in sorted(funcs):
    if sym not in nby:
        continue
    na = nby[sym]
    oc = bytes(oimg[a - obase:a - obase + size])
    nc = bytes(nimg[na - nbase:na - nbase + size])
    oi = list(md.disasm(oc, a))
    ni = list(md.disasm(nc, na))
    for x, y in zip(oi, ni):
        if x.mnemonic not in ('call', 'jmp') or x.size != 5 or x.bytes[0] not in (0xe8, 0xe9):
            continue
        if y.size != 5 or y.bytes[0] != x.bytes[0]:
            bad += 1
            print('SHAPE %08x %s: %s %s / %s %s' % (x.address, sym, x.mnemonic, x.op_str, y.mnemonic, y.op_str))
            continue
        ot = struct.unpack_from('<i', x.bytes, 1)[0] + x.address + 5
        nt = struct.unpack_from('<i', y.bytes, 1)[0] + y.address + 5
        if a <= ot < a + size:
            continue            # a jump inside the function
        oth, nth = thunk(oimg, obase, oiat, ot), thunk(nimg, nbase, niat, nt)
        if oth or nth:
            if oth == nth:
                ok += 1
            else:
                bad += 1
                print('THUNK %08x %s: %s / %s' % (x.address, sym, oth, nth))
            continue
        on, nn = onames.get(ot, set()), nnames.get(nt, set())
        if on & nn:
            ok += 1
        elif not on:
            unnamed += 1
            print('UNNAMED %08x %s -> orig %08x / ours %s' % (x.address, sym, ot, sorted(nn)[:2]))
        else:
            bad += 1
            print('DIFF %08x %s -> orig %08x %s / ours %s' % (x.address, sym, ot, sorted(on)[:2], sorted(nn)[:3]))
print('%d targets agree, %d differ, %d original targets unnamed' % (ok, bad, unnamed))
