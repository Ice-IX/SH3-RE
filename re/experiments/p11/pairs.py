"""pairs.py [NEWDLL]: --name arguments for emucheck naming the mpglib statics (unnamed data: link maps list no
static data) on both sides, so that reads of pointer tables (huffman ht / htc, map / mapend) and the pointers
read from them compare by name + offset:
  * every relocated dword of the byte-identical mpglib functions (sh3match byte_diffs 0): the original's operand
    and ours at the same offset (one-to-one: relocmap2.py);
  * the huffman tables tab* (found in our image by their contents, the original's addresses from its ht[] /
    htc[] arrays) and ht / htc themselves (found in our image by their bytes rebuilt with our tab addresses).
Library use: name_args(newdll) -> [args]."""
import glob
import json
import os
import struct
import sys

import pefile


def load(p):
    pe = pefile.PE(p)
    return pe, pe.OPTIONAL_HEADER.ImageBase, pe.get_memory_mapped_image()


def relocs(pe, base):
    s = set()
    for b in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
        for e in b.entries:
            if e.type == 3:
                s.add(e.rva + base)
    return s


def map_syms(mp):
    import re
    out = {}
    for line in open(mp, encoding='latin1'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s', line)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


def name_args(newdll):
    ope, ob, om = load(r'E:\SH3\vanilla\steam\Sound.act')
    npe, nb, nm = load(newdll)
    orel, nrel = relocs(ope, ob), relocs(npe, nb)
    syms = map_syms(os.path.splitext(newdll)[0] + '.map')
    pairs = {}
    for p in glob.glob(r'E:\SH3\re\progress\sound\silenthunter3\src\Sound\mpglib\**\*.json', recursive=True):
        for f in json.load(open(p))['functions']:
            if f['symbol'] not in syms:
                continue
            oa, na = int(f['address'], 16), syms[f['symbol']]
            if f.get('byte_diffs') != 0:
                # a DIFF of the original's length whose relocated dwords sit at the same offsets (e.g. a
                # scheduling-only difference): its operands pair up the same way
                n = f['size']
                if {i for i in range(n) if oa + i in orel} != {i for i in range(n) if na + i in nrel}:
                    continue
            for i in range(f['size']):
                if oa + i in orel and na + i in nrel:
                    ov = struct.unpack_from('<I', om, oa + i - ob)[0]
                    nv = struct.unpack_from('<I', nm, na + i - nb)[0]
                    if 0x1001e000 <= ov < 0x10047000 and not (0x1001e000 <= ov < 0x1001e300):   # data, not IAT
                        pairs.setdefault(ov, nv)
    # huffman tables: ht (0x1002b5d0, 32 entries), htc (0x10023760, 2)
    tabs = {}
    for va, n in ((0x1002b5d0, 32), (0x10023760, 2)):
        for i in range(n):
            tabs[struct.unpack_from('<I', om, va - ob + 8 * i + 4)[0]] = None
    starts = sorted(tabs)
    ends = starts[1:] + [0x10023760]
    for s, e in zip(starts, ends):
        pat = bytes(om[s - ob:min(e, s + 64) - ob])
        k = nm.find(pat)
        if k >= 0 and nm.find(pat, k + 1) < 0:
            tabs[s] = nb + k
    # tab0 (4 bytes, not unique): just before tab1 as in the original
    t0, t1 = starts[0], starts[1]
    if tabs[t1] is not None and tabs[t0] is None:
        tabs[t0] = tabs[t1] - (t1 - t0)
    for s, v in tabs.items():
        if v is not None:
            pairs.setdefault(s, v)
    for va, n in ((0x1002b5d0, 32), (0x10023760, 2)):
        pat = b''.join(struct.pack('<II', struct.unpack_from('<I', om, va - ob + 8 * i)[0],
                                   tabs[struct.unpack_from('<I', om, va - ob + 8 * i + 4)[0]] or 0)
                       for i in range(n))
        k = nm.find(pat)
        if k >= 0:
            pairs.setdefault(va, nb + k)
    # pointer tables in the file (relocated dwords on both sides, e.g. pnts[], the layer 2 table[] / tables[]
    # lists, ht): the pointers they hold name their targets too
    for ov, nv in list(pairs.items()):
        for k in range(64):
            oa, na = ov + 4 * k, nv + 4 * k
            if oa not in orel or na not in nrel:
                if k and (oa in orel) != (na in nrel):
                    break
                continue
            ot = struct.unpack_from('<I', om, oa - ob)[0]
            nt = struct.unpack_from('<I', nm, na - nb)[0]
            if 0x1001f000 <= ot < 0x10047000:
                pairs.setdefault(ot, nt)
    # vftables (unnamed on the original side): each of our map's ??_7 tables paired with the original table
    # whose slots name the same functions (reports' names / import names), slot by slot
    onames = {}
    for p in glob.glob(r'E:\SH3\re\progress\sound\**\*.json', recursive=True):
        for f in json.load(open(p))['functions']:
            onames.setdefault(int(f['address'], 16), set()).add(f['symbol'])
    nnames = {}
    for n, a in syms.items():
        nnames.setdefault(a, set()).add(n)
    oiat = {i.address: i.name for d in ope.DIRECTORY_ENTRY_IMPORT for i in d.imports}
    niat = {i.address: i.name for d in npe.DIRECTORY_ENTRY_IMPORT for i in d.imports}

    def norm(n):            # scalar / vector deleting destructors of one class count as the same slot
        return 'DTOR:' + n[4:] if n.startswith(('??_G', '??_E')) else n

    def slot_id(m, b, iat, names, t):
        o = t - b
        if 0 <= o < len(m) - 6 and m[o:o + 2] == b'\xff\x25':
            return ('imp', iat.get(struct.unpack_from('<I', m, o + 2)[0]))
        return ('fn', frozenset(norm(x) for x in names.get(t, ())))
    import vtpops  # noqa: E402  (vtfind's scan of the original)
    ovts = []
    for va in range(0x1001e000, 0x10027000, 4):
        k = 0
        while 0x10001000 <= struct.unpack_from('<I', om, va - ob + 4 * k)[0] < 0x1001e000:
            k += 1
        if k >= 3:
            ovts.append((va, k))
    exported = {e.address + ob for e in ope.DIRECTORY_ENTRY_EXPORT.symbols if e.name and e.name.startswith(b'??_7')}
    exported_names = {e.name.decode() for e in ope.DIRECTORY_ENTRY_EXPORT.symbols
                      if e.name and e.name.startswith(b'??_7')}
    for n, nva in syms.items():
        if not n.startswith('??_7') or n in exported_names:
            continue
        kn = 0
        while 0x10001000 <= struct.unpack_from('<I', nm, nva - nb + 4 * kn)[0] < 0x10020000:
            kn += 1
        best = None
        for ova, k in ovts:
            if ova in exported:
                continue
            # slot 0 (the destructor) must name the same function: tables of one shape differ there
            a0 = slot_id(om, ob, oiat, onames, struct.unpack_from('<I', om, ova - ob)[0])
            c0 = slot_id(nm, nb, niat, nnames, struct.unpack_from('<I', nm, nva - nb)[0])
            if a0[0] != c0[0] or (a0[1] != c0[1] if a0[0] == 'imp' else not (a0[1] & c0[1])):
                continue
            score = 0
            for j in range(min(k, kn)):
                ot = struct.unpack_from('<I', om, ova - ob + 4 * j)[0]
                nt = struct.unpack_from('<I', nm, nva - nb + 4 * j)[0]
                a = slot_id(om, ob, oiat, onames, ot)
                c = slot_id(nm, nb, niat, nnames, nt)
                if a[0] == c[0] and (a[1] == c[1] if a[0] == 'imp' else bool(a[1] & c[1])):
                    score += 1
            if score and (best is None or score > best[0]):
                best = (score, ova)
        if best and best[0] >= 2:
            pairs.setdefault(best[1], nva)
    # tables of one shape the slots cannot tell apart, paired by the code that stores them (vtfind.py: the
    # original's constructors / initialisers that store each table)
    for ova, n in ((0x1001e848, '??_7sHolderList@@6B@'), (0x1001e6d8, '??_7CPlaylistClass@@6B@'),
                   (0x1001e934, '??_7SdPlaylistClass@@6B@'), (0x1001ef64, '??_7SoundSourceClass@@6B@')):
        if n in syms:
            pairs.setdefault(ova, syms[n])
    out = []
    for ov, nv in sorted(pairs.items()):
        out += ['--name', 'D_%08x=%08x,%08x' % (ov, ov, nv)]
    return out


if __name__ == '__main__':
    a = name_args(sys.argv[1] if len(sys.argv) > 1 else r'E:\SH3\build\p11\out\Sound.act')
    print(len(a) // 2, 'pairs')
    print(' '.join(a[:20]))
