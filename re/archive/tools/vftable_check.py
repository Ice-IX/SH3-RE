r"""Full-member prerequisite (docs/sh3exe-link.md, "Promotion check (d): vftable slots"): every
vftable a compiled TU object emits must name the functions the original vftable points to.

A blob member keeps the original vftable bytes, so a wrong slot in source is invisible until the
member is linked as its genuine object.  The original vftable address is read from the original
code: a MATCH function of the object (its report address) that stores `??_7X` (DIR32) holds the
vftable address at the same offset.  Each slot's relocation target is then resolved through every
sh3exe report's MATCH bindings and compared with the original slot.

    python vftable_check.py OBJ ...        # e.g. a private BUILDTUS_OUT tree of fresh objects

Typical finding: a slot that names the base implementation (MenuPage::Action) where the original
points to an identical function in another page (CPageNetLogin::Action, 0x486a30): the original class
overrides the virtual with a body that /OPT:ICF folded into that copy.
A slot naming an imported function (an inherited Kernel.dll virtual) has no report binding; it is
checked against the image's `jmp [__imp_X]` thunks (CLogEntry 0x529ef8 slot 2: ours sAutoList::IsKindOf,
the thunk 0x517f70; the original 0x456ee0, CLogEntry's own folded override).  Before 2026-11-13 such
slots were skipped.

Prints one line per mismatched slot; exit status 1 when there is any.  Reads sh3.exe.vanilla (IMAGE) and
re/progress/sh3exe.  Relinking check (sh3.exe full members).
"""
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from coff import CoffObject  # noqa: E402

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'
BASE = 0x400000
DIR32 = 6


def report_addresses():
    """{symbol: address} of every MATCH function any sh3exe report binds."""
    import sh3match
    out = {}
    for p in glob.glob(os.path.join(sh3match.PROGRESS, 'sh3exe', '**', '*.json'), recursive=True):
        try:
            with open(p) as f:
                rep = json.load(f)
        except (ValueError, OSError):
            continue
        for r in rep.get('functions', []):
            if r.get('symbol') and r.get('status') == 'MATCH':
                out.setdefault(r['symbol'], int(r['address'], 16))
    return out


def check(objs, addr=None, image=IMAGE):
    """[(object, vftable, vftable va, slot, our symbol, our va, original va)] for every slot whose
    target differs from the original's."""
    import pefile
    pe = pefile.PE(image)
    addr = addr if addr is not None else report_addresses()
    dword = lambda va: pe.get_dword_at_rva(va - BASE)
    imports = set(image_imports(pe).values())
    out = []
    for obj in objs:
        o = CoffObject.load(obj)
        by = {s.index: s for s in o.symbols}
        where = {}
        for sec in o.sections:
            if not sec.chars & 0x20:        # code
                continue
            fn = next((s.name for s in o.symbols if s.secnum == sec.index and s.sclass == 2 and s.value == 0), None)
            if fn not in addr:
                continue
            for r in sec.relocs:
                t = by[r.symidx]
                if t.name.startswith('??_7') and r.type == DIR32:
                    addend = struct.unpack_from('<I', bytes(sec.data), r.offset)[0]
                    where.setdefault(t.name, dword(addr[fn] + r.offset) - addend)
        for s in o.symbols:
            if s.name not in where or s.secnum <= 0 or s.sclass != 2:
                continue
            va = where[s.name]
            for r in o.sections[s.secnum - 1].relocs:
                name = by[r.symidx].name
                want, got = addr.get(name), dword(va + r.offset)
                if want is None and name in imports:
                    # A slot naming an imported function (an inherited Kernel virtual such as
                    # sAutoList::IsKindOf) has no report binding: the original slot must be a
                    # `jmp [__imp_<name>]` thunk, else the original class overrides the virtual.
                    if got in import_thunks(pe).get(name, ()):
                        continue
                    want = min(import_thunks(pe).get(name, (0,)))
                    IMPORT_SLOTS.add((os.path.basename(obj), s.name, r.offset // 4))
                if want is not None and want != got:
                    out.append((os.path.basename(obj), s.name, va, r.offset // 4, name, want, got))
    pe.close()
    return out


_THUNKS = {}
IMPORT_SLOTS = set()    # (object, vftable, slot) of the mismatches found through an import thunk


def image_imports(pe):
    """{IAT slot va: imported name} of the image (C++ exports keep their decorated names)."""
    out = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            if i.name:
                out[i.address] = i.name.decode('latin1')
    return out


def import_thunks(pe):
    """{imported name: [va of every `jmp dword ptr [iat]` (ff 25) thunk in .text]}."""
    if id(pe) not in _THUNKS:
        iat = image_imports(pe)
        out = {}
        for sec in pe.sections:
            if not sec.Characteristics & 0x20:
                continue
            data, va0 = sec.get_data(), BASE + sec.VirtualAddress
            i = data.find(b'\xff\x25')
            while i >= 0:
                if i + 6 <= len(data):
                    name = iat.get(struct.unpack_from('<I', data, i + 2)[0])
                    if name:
                        out.setdefault(name, []).append(va0 + i)
                i = data.find(b'\xff\x25', i + 1)
        _THUNKS.clear()
        _THUNKS[id(pe)] = out
    return _THUNKS[id(pe)]


def main(argv):
    """Check every object given on the command line (see module doc)."""
    addr = report_addresses()
    name_of = {}
    for k, v in addr.items():
        name_of.setdefault(v, k)
    bad = check(argv, addr)
    for obj, vt, va, slot, name, want, got in bad:
        print('%s %s @%#x slot %d: ours %s (%#x), original %#x %s%s'
              % (obj, vt, va, slot, name, want, got, name_of.get(got, ''),
                 '  [import slot]' if (obj, vt, slot) in IMPORT_SLOTS else ''))
    print('%d mismatched vftable slots in %d objects' % (len(bad), len({b[0] for b in bad})))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
