"""Function-level matcher: compares functions compiled by cl 13.10.3077 against
the shipped binary.

A function matches when
  * every byte not covered by a relocation is identical, and
  * every relocation resolves to the address the original instruction encodes
    (DIR32: absolute address, REL32: pc-relative target).
Relocation targets are resolved through the symbol database (symbols.py).  A
target that is not yet in the database is *inferred* from the original bytes
and reported, so callers can record new bindings; conflicting bindings fail.

Core matching library: sh3match.py and ltcgmatch.py call match_object()/show_diff().
Standalone (older symbol-database workflow):
  match.py IMAGE SYMDB OBJ... [--learn] [--at NAME=ADDR ...] [--show]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject, IMAGE_REL_I386_DIR32, IMAGE_REL_I386_REL32, SYM_CLASS_STATIC  # noqa: E402
from image import Image  # noqa: E402


class MatchResult:
    def __init__(self, name, address, size):
        self.name, self.address, self.size = name, address, size
        self.byte_diffs = []          # offsets of differing non-reloc bytes
        self.reloc_errors = []        # (offset, symbol, expected, found)
        self.inferred = {}            # symbol -> address learned from original bytes
        self.size_mismatch = None     # (compiled, original) when known

    @property
    def ok(self):
        return not self.byte_diffs and not self.reloc_errors and self.size_mismatch is None

    def summary(self):
        status = 'MATCH' if self.ok else 'DIFF'
        extra = ''
        if self.size_mismatch:
            extra += ' size %d vs orig %d' % self.size_mismatch
        if self.byte_diffs:
            extra += ' %d byte diffs (first @+%#x)' % (len(self.byte_diffs), self.byte_diffs[0])
        if self.reloc_errors:
            extra += ' %d reloc errors' % len(self.reloc_errors)
        return '%-5s %08x %5d %s%s' % (status, self.address, self.size, self.name, extra)


def _section_symbol_offsets(obj, sec):
    """Symbols defined in a section, sorted by offset."""
    return sorted((s for s in obj.symbols if s.secnum == sec.index), key=lambda s: s.value)


def _target_address(obj, sym, symdb, sym_section_addr):
    """Address a relocation symbol refers to, or None if unknown."""
    if sym.secnum > 0:
        sec = obj.section(sym.secnum)
        if sym.sclass == SYM_CLASS_STATIC and sym.name == sec.name:
            # section-relative (e.g. switch tables inside the same COMDAT, static data)
            base = sym_section_addr.get(sym.secnum)
            return None if base is None else base + sym.value
        a = symdb.address_of(sym.name)
        if a is not None:
            return a
        base = sym_section_addr.get(sym.secnum)
        return None if base is None else base + sym.value
    return symdb.address_of(sym.name)


def match_object(obj_path, image, symdb, only=None):
    """Match every COMDAT function in obj_path whose symbol has a database address."""
    obj = CoffObject.load(obj_path)
    results = []
    # Map section index -> original address for sections we can place.
    sec_addr = {}
    func_secs = []
    for sec in obj.sections:
        if not sec.chars & 0x20:  # code
            continue
        syms = [s for s in _section_symbol_offsets(obj, sec) if s.sclass != SYM_CLASS_STATIC or s.name != sec.name]
        funcs = [s for s in syms if s.value == 0 and s.is_function]
        if not funcs:
            continue
        head = funcs[0]
        addr = symdb.address_of(head.name)
        if addr is None:
            continue
        sec_addr[sec.index] = addr
        func_secs.append((sec, head, addr))
    # Static data sections referenced by placed functions can only be placed by
    # inference.  Seed those placements by majority vote among functions whose
    # non-relocated bytes match exactly: a mismatching (STUB) function bound to the
    # wrong address would otherwise place shared literals/vtables at garbage
    # addresses and make every correct function using them fail.
    votes = {}
    for sec, head, addr in func_secs:
        orig = image.read(addr, len(sec.data))
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
        if any(i not in covered and a != b for i, (a, b) in enumerate(zip(sec.data, orig))):
            continue
        for r in sec.relocs:
            sym = obj.symbol_by_index[r.symidx]
            if sym.secnum <= 0 or sym.secnum in sec_addr or symdb.address_of(sym.name) is not None:
                continue
            field = struct.unpack_from('<i', sec.data, r.offset)[0]
            o_field = struct.unpack_from('<i', orig, r.offset)[0]
            if r.type == IMAGE_REL_I386_DIR32:
                found = (o_field - field) & 0xFFFFFFFF
            elif r.type == IMAGE_REL_I386_REL32:
                found = (addr + r.offset + 4 + o_field - field) & 0xFFFFFFFF
            else:
                continue
            base = (found - sym.value) & 0xFFFFFFFF
            votes.setdefault(sym.secnum, {}).setdefault(base, 0)
            votes[sym.secnum][base] += 1
    for secnum, cands in votes.items():
        sec_addr[secnum] = max(cands.items(), key=lambda kv: kv[1])[0]
    users = {}  # data section index -> ids of results whose relocations placed it
    for sec, head, addr in func_secs:
        if only and head.name not in only:
            continue
        res = MatchResult(head.name, addr, len(sec.data))
        orig = image.read(addr, len(sec.data))
        orig_size = symdb.size_of(head.name)
        if orig_size is not None and orig_size != len(sec.data):
            res.size_mismatch = (len(sec.data), orig_size)
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
            sym = obj.symbol_by_index[r.symidx]
            field = struct.unpack_from('<i', sec.data, r.offset)[0]
            o_field = struct.unpack_from('<i', orig, r.offset)[0]
            if r.type == IMAGE_REL_I386_DIR32:
                found = (o_field - field) & 0xFFFFFFFF
            elif r.type == IMAGE_REL_I386_REL32:
                found = (addr + r.offset + 4 + o_field - field) & 0xFFFFFFFF
            else:
                res.reloc_errors.append((r.offset, sym.name, 'type %#x' % r.type, None))
                continue
            expect = _target_address(obj, sym, symdb, sec_addr)
            if sym.secnum > 0 and not obj.section(sym.secnum).chars & 0x20:
                # TU-defined data (literal, constant, vtable): its contents are checked below
                users.setdefault(sym.secnum, set()).add(id(res))
            if expect is None:
                if sym.secnum > 0:
                    # data defined by this TU (string literal, float constant, static):
                    # place its section so its contents get compared below
                    base = (found - sym.value) & 0xFFFFFFFF
                    if sec_addr.setdefault(sym.secnum, base) != base:
                        res.reloc_errors.append((r.offset, sym.name, sec_addr[sym.secnum] + sym.value, found))
                    users.setdefault(sym.secnum, set()).add(id(res))
                if sym.secnum > 0 and sym.name == obj.section(sym.secnum).name:
                    res.inferred['<%s#%d>' % (sym.name, sym.secnum)] = found
                else:
                    prev = res.inferred.get(sym.name)
                    if prev is not None and prev != found:
                        res.reloc_errors.append((r.offset, sym.name, prev, found))
                    res.inferred[sym.name] = found
            elif expect != found:
                res.reloc_errors.append((r.offset, sym.name, expect, found))
        for i, (a, b) in enumerate(zip(sec.data, orig)):
            if i not in covered and a != b:
                res.byte_diffs.append(i)
        results.append(res)
    # Data placed by inference (string literals, float constants, switch tables in
    # .rdata) must also have the original contents, otherwise a function that
    # references the wrong literal at the right address would pass.
    for idx, va in sec_addr.items():
        sec = obj.section(idx)
        if sec.chars & 0x20 or not sec.data or sec.chars & 0x80:
            continue
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
        try:
            orig = image.read(va, len(sec.data))
            bad = [i for i, (a, b) in enumerate(zip(sec.data, orig)) if i not in covered and a != b]
        except ValueError:
            bad = [0]   # inferred address is outside the image: certainly wrong
        if bad:
            for res in results:
                if id(res) in users.get(idx, ()):
                    res.reloc_errors.append((bad[0], '%s#%d contents' % (sec.name, idx), va, None))
    return results


def show_diff(obj_path, image, res, out=sys.stdout):
    """Side-by-side disassembly of compiled vs original bytes."""
    import capstone
    obj = CoffObject.load(obj_path)
    data = None
    for sec in obj.sections:
        for s in obj.symbols:
            if s.secnum == sec.index and s.name == res.name and s.value == 0:
                data = bytes(sec.data)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig = image.read(res.address, max(len(data), (res.size_mismatch or (0, 0))[1]))
    left = ['%04x %-22s %s %s' % (i.address, i.bytes.hex(), i.mnemonic, i.op_str) for i in md.disasm(data, 0)]
    right = ['%04x %-22s %s %s' % (i.address, i.bytes.hex(), i.mnemonic, i.op_str) for i in md.disasm(orig, 0)]
    for k in range(max(len(left), len(right))):
        l = left[k] if k < len(left) else ''
        r = right[k] if k < len(right) else ''
        mark = '  ' if l.split(' ')[1:2] == r.split(' ')[1:2] else '!='
        out.write('%-60s %s %s\n' % (l[:60], mark, r[:60]))


def main(argv):
    import argparse
    from symbols import SymbolDB
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image')
    ap.add_argument('symdb')
    ap.add_argument('objs', nargs='+')
    ap.add_argument('--learn', action='store_true', help='record inferred symbol addresses in the database')
    ap.add_argument('--at', action='append', default=[], metavar='NAME=ADDR',
                    help='bind a symbol for this run only (not saved)')
    ap.add_argument('--show', action='store_true', help='print side-by-side disassembly for mismatches')
    a = ap.parse_args(argv)
    image = Image(a.image)
    db = SymbolDB(a.symdb)
    from symbols import imports_of
    db.attach_imports(imports_of(a.image))
    for spec in a.at:
        name, addr = spec.rsplit('=', 1)
        db.bind(name, int(addr, 16), source='cli')
    bad = 0
    for o in a.objs:
        for r in match_object(o, image, db):
            print(r.summary())
            for off, name, exp, found in r.reloc_errors:
                print('      reloc @+%#x %s expected %s found %s' % (off, name, exp if isinstance(exp, str) else '%#x' % exp,
                                                                  'n/a' if found is None else '%#x' % found))
            if a.show and not r.ok:
                show_diff(o, image, r)
            if a.learn and r.ok:
                for name, addr in r.inferred.items():
                    if not name.startswith('<'):
                        db.bind(name, addr, source='match:' + r.name)
            bad += not r.ok
    if a.learn:
        db.save()
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
