"""Minimal i386 COFF object reader/writer used by the SH3 reconstruction pipeline.

Reader: parses sections, relocations and the symbol table of objects produced by
cl 13.10 (VC7.1) so that individual functions can be compared with the shipped
binaries.  Writer: emits objects (raw-byte "delinked" units, crafted import
descriptors) that link.exe 7.10 accepts.

Library (no command line); used by nearly every matching and relinking tool.
Symbol.aux keeps the raw aux records; Reloc.symidx is a symbol-table index after
parsing, and may be set to a Symbol object before serialize() (resolved there).
"""
import struct

IMAGE_REL_I386_DIR32 = 0x0006
IMAGE_REL_I386_DIR32NB = 0x0007
IMAGE_REL_I386_SECREL = 0x000B
IMAGE_REL_I386_REL32 = 0x0014

SCN_CNT_CODE = 0x00000020
SCN_CNT_INITIALIZED_DATA = 0x00000040
SCN_CNT_UNINITIALIZED_DATA = 0x00000080
SCN_LNK_INFO = 0x00000200
SCN_LNK_REMOVE = 0x00000800
SCN_LNK_COMDAT = 0x00001000
SCN_MEM_EXECUTE = 0x20000000
SCN_MEM_READ = 0x40000000
SCN_MEM_WRITE = 0x80000000

SYM_CLASS_EXTERNAL = 2
SYM_CLASS_STATIC = 3
SYM_CLASS_LABEL = 6
SYM_CLASS_FUNCTION = 101
SYM_CLASS_FILE = 103


def align_flag(n):
    """IMAGE_SCN_ALIGN_xBYTES flag for a power-of-two alignment."""
    return (n.bit_length()) << 20


def flag_align(chars):
    """Alignment of a section from its characteristics (16 when none is given)."""
    v = (chars >> 20) & 0xF
    return 1 << (v - 1) if v else 16


class Reloc:
    __slots__ = ('offset', 'symidx', 'type')

    def __init__(self, offset, symidx, type_):
        self.offset, self.symidx, self.type = offset, symidx, type_

    def __repr__(self):
        return 'Reloc(%#x, sym=%d, type=%#x)' % (self.offset, self.symidx, self.type)


class Section:
    def __init__(self, name, chars, data=b'', size=None):
        self.name = name
        self.chars = chars
        self.data = bytearray(data)
        self.size = len(data) if size is None else size   # for .bss
        self.relocs = []
        self.comdat_sel = 0
        self.comdat_assoc = 0
        self.index = 0  # 1-based, set by reader/writer

    @property
    def is_comdat(self):
        return bool(self.chars & SCN_LNK_COMDAT)

    def __repr__(self):
        return 'Section(%s, %d bytes, %#x)' % (self.name, self.size, self.chars)


class Symbol:
    def __init__(self, name, value, secnum, type_, sclass, aux=b'', index=0):
        self.name, self.value, self.secnum, self.type, self.sclass = name, value, secnum, type_, sclass
        self.aux = aux        # raw aux record bytes (multiple of 18)
        self.index = index    # index in the symbol table

    @property
    def is_function(self):
        return (self.type >> 4) == 2

    def __repr__(self):
        return 'Symbol(%r, sec=%d, val=%#x, cls=%d)' % (self.name, self.secnum, self.value, self.sclass)


class CoffObject:
    def __init__(self, machine=0x14C, timestamp=0):
        self.machine = machine
        self.timestamp = timestamp
        self.sections = []
        self.symbols = []      # primary symbols only; aux kept in Symbol.aux
        self.symbol_by_index = {}

    # ------------------------------------------------------------------ read
    @classmethod
    def parse(cls, data):
        data = bytes(data)
        obj = cls()
        mach, nsec, ts, symptr, nsym, optsz, _ = struct.unpack_from('<HHIIIHH', data, 0)
        obj.machine, obj.timestamp = mach, ts
        strtab_off = symptr + nsym * 18
        strtab = data[strtab_off:]

        def strname(raw):
            if raw[:4] == b'\0\0\0\0':
                off = struct.unpack_from('<I', raw, 4)[0]
                end = strtab.index(b'\0', off)
                return strtab[off:end].decode('latin1')
            return raw.rstrip(b'\0').decode('latin1')

        for i in range(nsec):
            o = 20 + optsz + i * 40
            raw_name = data[o:o + 8]
            vsize, vaddr, size, rawptr, relptr, lnptr, nrel, nln, chars = struct.unpack_from('<IIIIIIHHI', data, o + 8)
            if raw_name[0:1] == b'/':
                name = strtab[int(raw_name[1:].rstrip(b'\0')):].split(b'\0', 1)[0].decode('latin1')
            else:
                name = raw_name.rstrip(b'\0').decode('latin1')
            sec = Section(name, chars, data[rawptr:rawptr + size] if rawptr else b'', size)
            sec.index = i + 1
            for r in range(nrel):
                va, si, ty = struct.unpack_from('<IIH', data, relptr + r * 10)
                sec.relocs.append(Reloc(va, si, ty))
            obj.sections.append(sec)

        i = 0
        while i < nsym:
            o = symptr + i * 18
            name = strname(data[o:o + 8])
            value, secnum, type_, sclass, naux = struct.unpack_from('<IhHBB', data, o + 8)
            aux = data[o + 18:o + 18 + naux * 18]
            sym = Symbol(name, value, secnum, type_, sclass, aux, i)
            obj.symbols.append(sym)
            obj.symbol_by_index[i] = sym
            if sclass == SYM_CLASS_STATIC and naux == 1 and 0 < secnum <= nsec and value == 0:
                sec = obj.sections[secnum - 1]
                if sec.name == name and sec.is_comdat:
                    _, _, _, _, number, sel = struct.unpack_from('<IHHIHB', aux, 0)
                    sec.comdat_sel, sec.comdat_assoc = sel, number
            i += 1 + naux
        return obj

    @classmethod
    def load(cls, path):
        with open(path, 'rb') as f:
            return cls.parse(f.read())

    def section(self, idx):
        return self.sections[idx - 1]

    def symbols_in(self, secnum):
        return [s for s in self.symbols if s.secnum == secnum]

    def find_symbol(self, name):
        for s in self.symbols:
            if s.name == name and s.secnum > 0:
                return s
        return None

    # ----------------------------------------------------------------- write
    def add_section(self, sec):
        self.sections.append(sec)
        sec.index = len(self.sections)
        return sec

    def add_symbol(self, name, value, secnum, sclass=SYM_CLASS_EXTERNAL, type_=0, aux=b''):
        sym = Symbol(name, value, secnum, type_, sclass, aux)
        self.symbols.append(sym)
        return sym

    def add_section_symbol(self, sec, comdat_sel=0, assoc=0):
        aux = struct.pack('<IHHIHB3x', sec.size, len(sec.relocs), 0, 0, assoc, comdat_sel)
        sym = self.add_symbol(sec.name, 0, sec.index, SYM_CLASS_STATIC, 0, aux)
        sym.section_def = sec   # aux is refreshed at serialization (size/reloc count may change)
        return sym

    def assign_indices(self):
        """Give every symbol its final symbol-table index (aux records count)."""
        idx = 0
        for s in self.symbols:
            s.index = idx
            idx += 1 + len(s.aux) // 18
        return idx

    def serialize(self):
        """The object file bytes: header, section headers, raw data + relocations per
        section, symbol table, string table (section aux records refreshed first)."""
        # .sxdata holds symbol-table indices of SafeSEH handlers; resolve them now
        self.assign_indices()
        for sec in self.sections:
            handlers = getattr(sec, 'sxdata_symbols', None)
            if handlers is not None:
                sec.data = bytearray(b''.join(struct.pack('<I', h.index) for h in handlers))
                sec.size = len(sec.data)
        for s in self.symbols:
            sec = getattr(s, 'section_def', None)
            if sec is not None:
                _, _, _, _, assoc, sel = struct.unpack_from('<IHHIHB', s.aux, 0)
                s.aux = struct.pack('<IHHIHB3x', sec.size, len(sec.relocs), 0, 0, assoc, sel)
        # assign symbol indices
        idx = 0
        for s in self.symbols:
            s.index = idx
            idx += 1 + len(s.aux) // 18
        nsym = idx
        strtab = bytearray(b'\0\0\0\0')

        def enc_name(name):
            b = name.encode('latin1')
            if len(b) <= 8:
                return b.ljust(8, b'\0')
            off = len(strtab)
            strtab.extend(b + b'\0')
            return b'\0\0\0\0' + struct.pack('<I', off)

        nsec = len(self.sections)
        hdr_end = 20 + 40 * nsec
        body = bytearray()
        sec_hdrs = []
        pos = hdr_end
        for sec in self.sections:
            rawptr = 0
            if not (sec.chars & SCN_CNT_UNINITIALIZED_DATA) and sec.data:
                rawptr = pos
                body += sec.data
                pos += len(sec.data)
            relptr = 0
            if sec.relocs:
                relptr = pos
                for r in sec.relocs:
                    idx = r.symidx.index if isinstance(r.symidx, Symbol) else r.symidx
                    body += struct.pack('<IIH', r.offset, idx, r.type)
                    pos += 10
            bname = sec.name.encode('latin1')
            if len(bname) > 8:
                off = len(strtab)
                strtab.extend(bname + b'\0')
                bname = ('/%d' % off).encode()
            size = sec.size if (sec.chars & SCN_CNT_UNINITIALIZED_DATA) else len(sec.data)
            sec_hdrs.append(bname.ljust(8, b'\0') + struct.pack('<IIIIIIHHI', 0, 0, size, rawptr, relptr, 0,
                                                                 len(sec.relocs), 0, sec.chars))
        symptr = pos
        symtab = bytearray()
        for s in self.symbols:
            symtab += enc_name(s.name) + struct.pack('<IhHBB', s.value & 0xFFFFFFFF, s.secnum, s.type, s.sclass,
                                                      len(s.aux) // 18) + s.aux
        out = bytearray(struct.pack('<HHIIIHH', self.machine, nsec, self.timestamp, symptr, nsym, 0, 0))
        for h in sec_hdrs:
            out += h
        out += body + symtab
        struct.pack_into('<I', strtab, 0, len(strtab))
        out += strtab
        return bytes(out)

    def save(self, path):
        with open(path, 'wb') as f:
            f.write(self.serialize())


def comp_id_symbol(obj, prod_id, build):
    """Add the @comp.id absolute symbol that link.exe folds into the Rich header."""
    return obj.add_symbol('@comp.id', (prod_id << 16) | build, -1, SYM_CLASS_STATIC)


def feat_symbol(obj, value=1):
    """@feat.00 (bit 0 = object is SAFESEH-compatible)."""
    return obj.add_symbol('@feat.00', value, -1, SYM_CLASS_STATIC)
