"""permsec.py IN.obj OUT.obj NAME1,NAME2,..   |   permsec.py IN.obj        (docs/sh3exe-link.md, fableL17)

The layout-level device for MisNet.obj's adjustor-thunk batch (FITTED link device).  Wired since fableL18
(the user's decision): layouts/sh3exe.py FULL_SECTION_ORDER / section_ordered() applies it to the copy of
the object a link takes as a whole member (never to BUILDTUS_OUT), tools/fullarray.py likewise;
tests/test_section_order.py checks it with check() below (docs/sh3exe-link.md, fableL17 item 5, fableL18).

cl emits MisNet.obj's fourteen `??_E?$TMisNetMsg@$0..@@@W3AEPAXI@Z` thunks in the order of a hash of
c1xx heap addresses (docs/cl-emission-order.md, fableL16: 399 neutral paddings, 399 different orders), so
no source form gives sh3.exe's order.  link lays an object's COMDAT contributions out in section-table
order (measured here: permuting the section headers alone moves the thunks; the symbol table and the raw
data need not move).  This tool rewrites an object so that the listed COMDAT sections (each named by its
COMDAT symbol) stand in the given order, using only the section-table slots those sections already
occupy.  Nothing else changes:
  * the 40-byte section headers of the listed sections are permuted among their own slots (raw data and
    relocations are reached through the header, so each section keeps its bytes and relocations);
  * every symbol record whose section number is one of the slots, and every section-definition aux record
    of an associative COMDAT (selection 5, e.g. .debug$F) whose Number is one of them, is renumbered.
The symbol table keeps its order (the import load order is read from it); the string table and all raw
data are untouched; the file has the same length.  A check for a user of the device: the multiset of
(COMDAT symbol, section bytes, relocation targets) is the compiled object's, and the listed names are
exactly adjustor thunks (`sub ecx, n / jmp`).

Without NAMEs: prints the adjustor-thunk COMDATs of the object in section order.
Pipeline role: relinking / from-source build (FITTED link device; build_sh3exe.py applies it too).
"""
import struct
import sys


def parse(data):
    """(section count, optional header size, [(record offset, name, value, secnum, sclass, naux)])
    of a COFF object's bytes."""
    machine, nsec, ts, symptr, nsym, optsz, flags = struct.unpack_from('<HHIIIHH', data, 0)
    strtab = symptr + nsym * 18

    def nm(raw):
        if raw[:4] == b'\0\0\0\0':
            off = struct.unpack_from('<I', raw, 4)[0]
            end = data.index(b'\0', strtab + off)
            return data[strtab + off:end].decode('latin1')
        return raw.rstrip(b'\0').decode('latin1')

    syms = []
    i = 0
    while i < nsym:
        o = symptr + i * 18
        value, secnum, type_, sclass, naux = struct.unpack_from('<IhHBB', data, o + 8)
        syms.append((o, nm(data[o:o + 8]), value, secnum, sclass, naux))
        i += 1 + naux
    return nsec, optsz, syms


def comdat_symbols(data):
    """{section number: its first external symbol at value 0}."""
    nsec, optsz, syms = parse(data)
    out = {}
    for o, name, value, secnum, sclass, naux in syms:
        if secnum > 0 and sclass == 2 and value == 0 and secnum not in out:
            out[secnum] = name
    return out


def thunks(data):
    """[(section number, COMDAT symbol)] of the adjustor thunks (`sub ecx, n / jmp rel32`), in section order."""
    nsec, optsz, syms = parse(data)
    of = comdat_symbols(data)
    out = []
    for s in sorted(of):
        o = 20 + optsz + (s - 1) * 40
        size, rawptr = struct.unpack_from('<II', data, o + 16)
        body = data[rawptr:rawptr + size]
        if size <= 16 and body[:2] in (b'\x83\xe9', b'\x81\xe9') and body[-5:-4] == b'\xe9':
            out.append((s, of[s]))
    return out


def permute(data, names):
    """The object bytes with the COMDAT sections of `names` in that order, within their own
    section-table slots (header permutation + section-number renumbering, module doc)."""
    data = bytearray(data)
    nsec, optsz, syms = parse(data)
    of = comdat_symbols(data)
    slot = {n: s for s, n in of.items()}
    missing = [n for n in names if n not in slot]
    if missing or len(set(names)) != len(names):
        raise SystemExit('permsec: not a COMDAT symbol of the object (or listed twice): %s' % missing)
    slots = sorted(slot[n] for n in names)
    newnum = {slot[n]: slots[k] for k, n in enumerate(names)}       # old section number -> new
    hdr = {s: bytes(data[20 + optsz + (s - 1) * 40:20 + optsz + s * 40]) for s in slots}
    for old, new in newnum.items():
        data[20 + optsz + (new - 1) * 40:20 + optsz + new * 40] = hdr[old]
    for o, name, value, secnum, sclass, naux in syms:
        if secnum in newnum:
            struct.pack_into('<h', data, o + 12, newnum[secnum])
        if sclass == 3 and naux == 1 and value == 0 and secnum > 0:
            number, sel = struct.unpack_from('<HB', data, o + 18 + 12)
            if sel == 5 and number in newnum:
                struct.pack_into('<H', data, o + 18 + 12, newnum[number])
    return bytes(data)


def _sections(data):
    """[(COMDAT symbol or section name, header fields without the pointers, bytes, relocations as (offset, type,
    target symbol name))] in section-table order, and the symbol names in symbol-table order."""
    nsec, optsz, syms = parse(data)
    of = comdat_symbols(data)
    symptr = struct.unpack_from('<I', data, 8)[0]
    by_index = {(o - symptr) // 18: name for o, name, value, secnum, sclass, naux in syms}
    out = []
    for s in range(1, nsec + 1):
        o = 20 + optsz + (s - 1) * 40
        vsize, vaddr, size, rawptr, relptr, lnptr, nrel, nln, chars = struct.unpack_from('<IIIIIIHHI', data, o + 8)
        body = bytes(data[rawptr:rawptr + size]) if rawptr else b''
        rel = tuple((struct.unpack_from('<I', data, relptr + 10 * k)[0], struct.unpack_from('<H', data, relptr + 10 * k + 8)[0],
                     by_index[struct.unpack_from('<I', data, relptr + 10 * k + 4)[0]]) for k in range(nrel))
        out.append((of.get(s, bytes(data[o:o + 8])), (vsize, vaddr, size, nrel, nln, chars), body, rel))
    return out, [name for o, name, value, secnum, sclass, naux in syms]


def check(orig, perm, names):
    """What a user of the device must be able to say about `perm` = permute(orig, names): [] or the problems.
      (a) same file length, same symbol table (names in order), and the multiset of sections (COMDAT symbol,
          header fields, bytes, relocation offsets / types / target names) is the compiled object's;
      (b) every listed name is an adjustor thunk of the object (`sub ecx, n / jmp`), each listed once;
      (c) outside the listed sections' slots the section table is unchanged, slot for slot;
      (d) in `perm` the listed sections stand in the listed order."""
    bad = []
    so, no = _sections(orig)
    sp, np_ = _sections(perm)
    if len(orig) != len(perm):
        bad.append('file length %d -> %d' % (len(orig), len(perm)))
    if no != np_:
        bad.append('the symbol table changed')
    if sorted(so, key=repr) != sorted(sp, key=repr):
        bad.append('the multiset of sections changed')
    th = {n for s, n in thunks(orig)}
    if len(set(names)) != len(names):
        bad.append('a name is listed twice')
    for n in names:
        if n not in th:
            bad.append('%s is not an adjustor thunk of the object' % n)
    listed = set(names)
    for k, (a, b) in enumerate(zip(so, sp)):
        if a[0] not in listed and a != b:
            bad.append('section %d (%r) changed' % (k + 1, a[0]))
    if [x[0] for x in sp if x[0] in listed] != list(names):
        bad.append('the listed sections are not in the listed order')
    return bad


if __name__ == '__main__':
    d = open(sys.argv[1], 'rb').read()
    if len(sys.argv) < 4:
        for s, n in thunks(d):
            print(s, n)
    else:
        open(sys.argv[2], 'wb').write(permute(d, sys.argv[3].split(',')))
