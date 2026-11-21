r"""check_dll.py ORIGINAL NEW [--map NEW.map] [--image IMAGE] [--json OUT] [--verbose]:
interface check of a functional from-source DLL against the original (docs/dll-rebuild/KERNEL_ASSESSMENT.md
section 4.2 step 4).  Functional identity at the module boundary, not byte identity:

  header     ImageBase, Machine, the DLL flag, Subsystem; section names, order and characteristics
             (sizes are listed, not compared)
  exports    the same names with the same ordinals, each code or data as in the original; an export the
             original lacks fails unless the image's allow-list (ALLOWED_NEW_EXPORTS, below) names it, and
             an allowed one must be code with an ordinal above every original ordinal (so it moves none)
  imports    the same DLLs (case-insensitive) importing the same names / ordinals
  vftables   every exported ??_7 vftable: the same slot count, and slot by slot the same function.
             A function's identity is its name: ours from NEW's link map, the original's from its
             exports and the re/progress/<IMAGE> reports (annotation symbol + aliases, and the names
             MATCH functions inferred); an import thunk (jmp [IAT]) on either side is named by its
             import.  The slot count runs to the first non-code pointer or the next named address.
  data       every other exported data item: the same initial contents over its extent (the shorter
             of our map extent and the original's next named address, capped at 64 KB); a pointer
             field (a .reloc entry on either side) must point to the same name + offset
Exit status 1 on any failure, 0 otherwise.  The original is read as data only (pefile), nothing of it is
executed or copied.  Generic: any of the game DLLs once its build writes a map (--image selects the
reports that name the original's functions; without it the original is named by its exports only).
Library use: check(original, new, map, image) -> {'failures': [...], 'info': [...], 'counts': {...}}.

Pipeline role: core, called by build_kernel.py after the link; usable alone.
"""
import argparse
import bisect
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$',
                     re.I)
SCN_EXEC = 0x20000000
DATA_CAP = 0x10000

# Deliberate interface additions of a functional build, per image (--image): export name -> why.  Every
# other difference of the export table still fails.  The additions are extern "C" functions whose plain
# names sort after the original's decorated ones, so link numbers them after the original's ordinals.
ALLOWED_NEW_EXPORTS = {
    'kernel': {
        # Kernel/MultiSample.cpp (build_kernel.py defines KERNEL_MSAA): in-game multisample antialiasing,
        # resolved by sh3.exe's modernization build with GetProcAddress (docs/dll-rebuild/KERNEL_ASSESSMENT.md
        # section 11, docs/modernization/RESOLUTION_DESIGN.md "Antialiasing")
        'SetMultiSampling': 'MSAA request (Kernel/MultiSample.cpp)',
        'GetMultiSampling': 'MSAA state (Kernel/MultiSample.cpp)',
    },
}


class PE:
    """Read-only view of one image: sections, exports, imports, relocations, a name table."""

    def __init__(self, path):
        import pefile
        self.path = path
        pe = pefile.PE(path)
        self.pe = pe
        self.base = pe.OPTIONAL_HEADER.ImageBase
        self.sections = [(s.Name.rstrip(b'\0').decode('latin1'), self.base + s.VirtualAddress,
                          max(s.Misc_VirtualSize, s.SizeOfRawData), s.Characteristics,
                          s.PointerToRawData, s.SizeOfRawData) for s in pe.sections]
        self.raw = open(path, 'rb').read()
        self.exports = {}                       # name -> (ordinal, va)
        exp = getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None)
        for e in (exp.symbols if exp else []):
            name = e.name.decode('latin1') if e.name else '#%d' % e.ordinal
            self.exports[name] = (e.ordinal, self.base + e.address)
        self.imports = {}                       # dll (lower) -> set of names / '#ord'
        self.iat = {}                           # IAT slot va -> 'dll!name'
        for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
            dll = d.dll.decode('latin1').lower()
            s = self.imports.setdefault(dll, set())
            for imp in d.imports:
                n = imp.name.decode('latin1') if imp.name else '#%d' % imp.ordinal
                s.add(n)
                self.iat[imp.address] = '%s!%s' % (dll, n)
        self.relocs = set()
        for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)
        self.names = {}                          # va -> set of names
        for n, (o, va) in self.exports.items():
            self.names.setdefault(va, set()).add(n)
        self._sorted = None
        pe.close()

    def add_name(self, va, name):
        self.names.setdefault(va, set()).add(name)
        self._sorted = None

    def section_of(self, va):
        for s in self.sections:
            if s[1] <= va < s[1] + s[2]:
                return s
        return None

    def is_code(self, va):
        s = self.section_of(va)
        return bool(s and s[3] & SCN_EXEC)

    def read(self, va, n):
        """n bytes at va; zeros past a section's raw data (.bss); None outside every section."""
        s = self.section_of(va)
        if s is None:
            return None
        out = bytearray()
        for a in range(va, va + n):
            s = self.section_of(a)
            off = a - s[1] if s else None
            out.append(self.raw[s[4] + off] if s and off < s[5] else 0)
        return bytes(out)

    def u32(self, va):
        b = self.read(va, 4)
        return struct.unpack('<I', b)[0] if b and len(b) == 4 else None

    def thunk_import(self, va):
        """'imp:dll!name' when va is an import thunk (jmp dword ptr [IAT slot]), else None."""
        b = self.read(va, 6)
        if b and b[:2] == b'\xff\x25':
            slot = struct.unpack('<I', b[2:])[0]
            if slot in self.iat:
                return 'imp:' + self.iat[slot]
        return None

    def identity(self, va):
        """The set of names of the function at va (an import thunk counts as its import)."""
        t = self.thunk_import(va)
        if t:
            return {t}
        return set(self.names.get(va, ()))

    def sorted_named(self):
        if self._sorted is None:
            self._sorted = sorted(self.names)
        return self._sorted

    def next_named(self, va):
        s = self.sorted_named()
        i = bisect.bisect_right(s, va)
        return s[i] if i < len(s) else None

    def containing(self, va):
        """(names, delta) of the nearest named address at or below va."""
        s = self.sorted_named()
        i = bisect.bisect_right(s, va) - 1
        if i < 0:
            return set(), 0
        return self.names[s[i]], va - s[i]


def read_map(path):
    """[(va, name)] of a link map's public and static symbols (section > 0)."""
    out = []
    for line in open(path, encoding='latin1'):
        m = MAPLINE.match(line)
        if m and int(m.group(1), 16) > 0:
            out.append((int(m.group(4), 16), m.group(3)))
    return out


def name_original(img, image):
    """Add the names the re/progress/<image> reports give the original's addresses."""
    if not image:
        return 0
    import progress
    n = 0
    for p, rep in progress.select_reports(image):
        for f in rep['functions']:
            try:
                va = int(f.get('address') or '', 16)
            except ValueError:
                continue
            for name in [f.get('symbol')] + list(f.get('aliases') or []):
                if name:
                    img.add_name(va, name)
                    n += 1
            if f.get('status') == 'MATCH':      # inferred targets of non-matching code are not trusted
                for name, a in (f.get('inferred') or {}).items():
                    if name.startswith(('_$', '$', '<')):
                        continue
                    try:
                        img.add_name(int(a, 16), name)
                        n += 1
                    except (TypeError, ValueError):
                        pass
    return n


def vft_slots(img, va):
    """[slot target va] of the vftable at va: code pointers up to the next named address."""
    stop = img.next_named(va)
    out = []
    a = va
    while stop is None or a < stop:
        t = img.u32(a)
        if t is None or a not in img.relocs or not img.is_code(t):
            break
        out.append(t)
        a += 4
    return out


def check(original, new, new_map=None, image=None, verbose=False):
    A, B = PE(original), PE(new)
    new_map = new_map or os.path.splitext(new)[0] + '.map'
    fails, info = [], []
    counts = {}
    for va, name in read_map(new_map):
        B.add_name(va, name)
    counts['original_names'] = name_original(A, image)

    # header
    ha, hb = A.pe, B.pe
    for what, x, y in [('ImageBase', A.base, B.base),
                       ('Machine', ha.FILE_HEADER.Machine, hb.FILE_HEADER.Machine),
                       ('DLL flag', ha.FILE_HEADER.Characteristics & 0x2000, hb.FILE_HEADER.Characteristics & 0x2000),
                       ('Subsystem', ha.OPTIONAL_HEADER.Subsystem, hb.OPTIONAL_HEADER.Subsystem)]:
        if x != y:
            fails.append('header %s: original 0x%x, new 0x%x' % (what, x, y))
    sa = [(s[0], s[3]) for s in A.sections]
    sb = [(s[0], s[3]) for s in B.sections]
    if [s[0] for s in sa] != [s[0] for s in sb]:
        fails.append('sections: original %s, new %s' % ([s[0] for s in sa], [s[0] for s in sb]))
    else:
        for (n, ca), (_, cb) in zip(sa, sb):
            if ca != cb:
                fails.append('section %s characteristics: original 0x%08x, new 0x%08x' % (n, ca, cb))
    for s, t in zip(A.sections, B.sections):
        info.append('section %-8s original 0x%06x bytes, new 0x%06x' % (s[0], s[2], t[2]))

    # exports
    ea, eb = A.exports, B.exports
    counts['exports'] = (len(ea), len(eb))
    for n in sorted(set(ea) - set(eb)):
        fails.append('export missing: %s (ordinal %d)' % (n, ea[n][0]))
    allowed = ALLOWED_NEW_EXPORTS.get(image or '', {})
    max_ord = max([o for o, _ in ea.values()] or [0])
    nallowed = 0
    for n in sorted(set(eb) - set(ea)):
        if n not in allowed:
            fails.append('export extra: %s (ordinal %d)' % (n, eb[n][0]))
        elif not B.is_code(eb[n][1]):
            fails.append('export %s (allowed addition): not code' % n)
        elif eb[n][0] <= max_ord:
            fails.append('export %s (allowed addition): ordinal %d is not above the original\'s %d' % (
                n, eb[n][0], max_ord))
        else:
            nallowed += 1
            info.append('export %s (ordinal %d): allowed addition: %s' % (n, eb[n][0], allowed[n]))
    counts['allowed_new_exports'] = nallowed
    for n in sorted(set(ea) & set(eb)):
        if ea[n][0] != eb[n][0]:
            fails.append('export %s: ordinal %d, new %d' % (n, ea[n][0], eb[n][0]))
        if A.is_code(ea[n][1]) != B.is_code(eb[n][1]):
            fails.append('export %s: code/data kind differs' % n)

    # imports
    counts['imports'] = (sum(len(v) for v in A.imports.values()), sum(len(v) for v in B.imports.values()))
    for dll in sorted(set(A.imports) | set(B.imports)):
        x, y = A.imports.get(dll, set()), B.imports.get(dll, set())
        for n in sorted(x - y):
            fails.append('import missing: %s!%s' % (dll, n))
        for n in sorted(y - x):
            fails.append('import extra: %s!%s' % (dll, n))

    # vftables and exported data
    nvft = nslots = ndata = ndbytes = 0
    for n in sorted(set(ea) & set(eb)):
        va, vb = ea[n][1], eb[n][1]
        if A.is_code(va):
            continue
        if n.startswith('??_7'):
            nvft += 1
            xa, xb = vft_slots(A, va), vft_slots(B, vb)
            if len(xa) != len(xb):
                fails.append('vftable %s: %d slots, new %d' % (n, len(xa), len(xb)))
            for i, (ta, tb) in enumerate(zip(xa, xb)):
                nslots += 1
                ia, ib = A.identity(ta), B.identity(tb)
                if not ia:
                    fails.append('vftable %s slot %d: original target 0x%08x has no known name (new: %s)' % (
                        n, i, ta, ', '.join(sorted(ib)) or '?'))
                elif not ia & ib:
                    fails.append('vftable %s slot %d: original %s, new %s' % (
                        n, i, ', '.join(sorted(ia)), ', '.join(sorted(ib)) or '0x%08x' % tb))
            continue
        ndata += 1
        stops = [x for x in (A.next_named(va), ) if x] or [va + DATA_CAP]
        size_a = min(stops[0] - va, DATA_CAP)
        nb = B.next_named(vb)
        size_b = min((nb - vb) if nb else DATA_CAP, DATA_CAP)
        size = min(size_a, size_b)
        sa_, sb_ = A.section_of(va), B.section_of(vb)
        if not sa_ or not sb_ or sa_[0] != sb_[0]:
            fails.append('data %s: section %s, new %s' % (n, sa_ and sa_[0], sb_ and sb_[0]))
            continue
        if size_a != size_b:
            info.append('data %s: extent original %d, new %d (compared %d)' % (n, size_a, size_b, size))
        ndbytes += size
        da, db = A.read(va, size), B.read(vb, size)
        off = 0
        bad = []
        while off < size:
            ra = (va + off) in A.relocs
            rb = (vb + off) in B.relocs
            if (ra or rb) and off + 4 <= size:
                if ra != rb:
                    bad.append('+%d pointer only in %s' % (off, 'original' if ra else 'new'))
                else:
                    ta, tb = struct.unpack_from('<I', da, off)[0], struct.unpack_from('<I', db, off)[0]
                    (na, da_), (nb_, db_) = A.containing(ta), B.containing(tb)
                    ia = A.identity(ta) or na
                    ib = B.identity(tb) or nb_
                    same = (A.identity(ta) and A.identity(ta) & B.identity(tb)) or (na & nb_ and da_ == db_)
                    if not same:
                        bad.append('+%d pointer: original 0x%08x (%s+%d), new 0x%08x (%s+%d)' % (
                            off, ta, ','.join(sorted(ia)) or '?', da_, tb, ','.join(sorted(ib)) or '?', db_))
                off += 4
                continue
            if da[off] != db[off]:
                bad.append('+%d: 0x%02x vs 0x%02x' % (off, da[off], db[off]))
            off += 1
        if bad:
            fails.append('data %s (%d bytes): %s%s' % (n, size, '; '.join(bad[:4]),
                                                        ' (+%d more)' % (len(bad) - 4) if len(bad) > 4 else ''))
    counts['vftables'] = nvft
    counts['vftable_slots'] = nslots
    counts['data_items'] = ndata
    counts['data_bytes'] = ndbytes
    return {'original': original, 'new': new, 'failures': fails, 'info': info if verbose else
            [i for i in info if i.startswith(('section', 'export '))], 'counts': counts}


def print_result(res, out=sys.stdout):
    c = res['counts']
    out.write('check %s against %s\n' % (res['new'], res['original']))
    out.write('  exports %d / %d, imports %d / %d, %d exported vftables (%d slots), %d exported data items '
              '(%d bytes); %d names for the original\n' % (
                  c['exports'][0], c['exports'][1], c['imports'][0], c['imports'][1], c['vftables'],
                  c['vftable_slots'], c['data_items'], c['data_bytes'], c['original_names']))
    if c.get('allowed_new_exports'):
        out.write('  %d allowed new export(s) (ALLOWED_NEW_EXPORTS)\n' % c['allowed_new_exports'])
    for line in res['info']:
        out.write('  ' + line + '\n')
    for line in res['failures']:
        out.write('FAIL ' + line + '\n')
    out.write('%s: %d failure(s)\n' % ('PASS' if not res['failures'] else 'FAILED', len(res['failures'])))
    out.flush()


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('original')
    ap.add_argument('new')
    ap.add_argument('--map', help='NEW\'s link map (default: next to NEW)')
    ap.add_argument('--image', help='re/progress image whose reports name the original (e.g. kernel)')
    ap.add_argument('--json', help='write the result here')
    ap.add_argument('--verbose', action='store_true')
    a = ap.parse_args(argv)
    res = check(a.original, a.new, a.map, a.image, a.verbose)
    print_result(res)
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(res, f, indent=1)
    return 1 if res['failures'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
