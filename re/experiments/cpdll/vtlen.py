r"""vtlen.py BUILD [image...]: every vftable of our images against the original's: slot count and slots.

A vftable shorter in our build than in the original means a class declared with fewer virtual functions than
the original's: a caller in another image (or through a view) that dispatches to a slot past our end runs
whatever follows our table (the 2026-11-26 crash: EnvSim's CGameEventListener had 3 slots, the original 4, and
SH3Collisions' slot-3 dispatch ran the next vftable's deleting destructor).

For each `??_7` symbol of our map: our slots = the run of code pointers from it (stopping at the next symbol,
non-code or zero).  Each slot is named by our map and translated to the original's address through the
progress reports' annotations (the same names our sources carry).  The original table is the place in the
original's read-only data holding the translated first slots in order (2 or more matching, or the only
candidate); its length is its own run of code pointers up to the next relocated non-code value or table start.
Prints SHORTER / LONGER / SLOT tables; tables it cannot place are counted, not guessed."""
import bisect
import os
import re
import struct
import sys

import pefile

sys.path.insert(0, r'E:\SH3\re\tools')
import dll_recipes  # noqa: E402
import progress  # noqa: E402

MAPLINE = re.compile(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(f?)', re.I)


class Img:
    def __init__(self, path):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.img = self.pe.get_memory_mapped_image()
        self.code = [(self.base + s.VirtualAddress, self.base + s.VirtualAddress + s.Misc_VirtualSize)
                     for s in self.pe.sections if s.Characteristics & 0x20000000]
        self.relocs = set()
        for blk in getattr(self.pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)

    def is_code(self, va):
        return any(a <= va < b for a, b in self.code)

    def u32(self, va):
        off = va - self.base
        if off < 0 or off + 4 > len(self.img):
            return None
        return struct.unpack_from('<I', self.img, off)[0]

    def run(self, va, stop=None, cap=200):
        out = []
        while len(out) < cap and (stop is None or va < stop):
            if va not in self.relocs:
                break
            v = self.u32(va)
            if v is None or not self.is_code(v):
                break
            out.append(v)
            va += 4
        return out


def main(argv):
    build, want = argv[0], argv[1:]
    tot = {'tables': 0, 'placed': 0, 'shorter': 0, 'longer': 0, 'slot': 0}
    for key, rec in sorted(dll_recipes.RECIPES.items()):
        if want and key not in want:
            continue
        new = os.path.join(build, key, os.path.basename(rec['original']))
        mp = os.path.splitext(new)[0] + '.map'
        if not os.path.exists(mp):
            continue
        syms, byva = {}, {}
        for line in open(mp, encoding='latin1'):
            m = MAPLINE.match(line)
            if m:
                va = int(m.group(2), 16)
                syms.setdefault(m.group(1), va)
                byva.setdefault(va, []).append(m.group(1))
        starts = sorted(byva)
        names2orig = {}
        for p, rep in progress.select_reports(rec['image']):
            for f in rep['functions']:
                try:
                    a = int(f.get('address') or '', 16)
                except ValueError:
                    continue
                for n in [f.get('symbol')] + list(f.get('aliases') or []):
                    if n:
                        names2orig.setdefault(n, a)
        for k, e in progress.func_eq_entries(rec['image']).items():
            if e.get('symbol'):
                names2orig[e['symbol']] = int(k, 16)
        N, O = Img(new), Img(rec['original'])
        lines = []
        placed = []                                     # (our name, our va, our slots, trans, original va)
        for name, va in sorted(syms.items(), key=lambda x: x[1]):
            if not name.startswith('??_7'):
                continue
            i = bisect.bisect_right(starts, va)
            stop = starts[i] if i < len(starts) else None
            ours = N.run(va, stop)
            if not ours:
                continue
            tot['tables'] += 1
            trans = []
            for s in ours:
                o = next((names2orig[n] for n in byva.get(s, []) if n in names2orig), None)
                trans.append(o)
            # place the original table: positions in O's image where the translated slots appear in order
            known = [(j, t) for j, t in enumerate(trans) if t is not None]
            if len(known) < 1:
                continue
            j0, t0 = known[0]
            pat = struct.pack('<I', t0)
            cands = []
            off = O.img.find(pat)
            while off >= 0:
                tva = O.base + off - 4 * j0
                score = sum(1 for j, t in known if O.u32(tva + 4 * j) == t)
                cands.append((score, tva))
                off = O.img.find(pat, off + 1)
            if not cands:
                continue
            cands.sort(reverse=True)
            best, tva = cands[0]
            if best < min(2, len(known)) or (len(cands) > 1 and cands[1][0] == best):
                continue
            tot['placed'] += 1
            placed.append((name, va, ours, trans, tva))
        # each original table ends where the next table starts (tables abut: no RTTI). Table starts: every
        # address original CODE refers to (a relocated dword in a code section) that holds a code pointer, plus
        # the placed tables
        refs = set()
        for r in O.relocs:
            if O.is_code(r):
                t = O.u32(r)
                if t is not None and not O.is_code(t) and O.u32(t) is not None and O.is_code(O.u32(t)):
                    refs.add(t)
        ostarts = sorted(refs | {p[4] for p in placed})
        for name, va, ours, trans, tva in placed:
            k = bisect.bisect_right(ostarts, tva)
            orig = O.run(tva, ostarts[k] if k < len(ostarts) else None)
            if len(orig) > len(ours):
                tot['shorter'] += 1
                lines.append('  SHORTER %s: ours %d slots (%08x), original %d (%08x)' % (name, len(ours), va,
                                                                                    len(orig), tva))
            elif len(orig) < len(ours):
                tot['longer'] += 1
                lines.append('  longer  %s: ours %d, original %d (%08x / %08x)' % (name, len(ours), len(orig),
                                                                                va, tva))
            for j, t in enumerate(trans[:len(orig)]):
                if t is not None and orig[j] != t:
                    tot['slot'] += 1
                    lines.append('  SLOT    %s[%d]: ours -> original %08x, original table has %08x' % (
                        name, j, t, orig[j]))
        print('%-16s %s' % (key, 'ok' if not lines else ''))
        for x in lines:
            print(x)
    print('tables %(tables)d, placed %(placed)d, SHORTER %(shorter)d, longer %(longer)d, slot mismatches %(slot)d'
          % tot)


if __name__ == '__main__':
    main(sys.argv[1:])
