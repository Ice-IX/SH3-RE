"""Read-only view of a PE image addressed by virtual address.

Library module (no command line), used by the analysis and relink-diagnostic tools:

    img = Image(path)
    img.read(va, n)      # n bytes at va; may span sections; zero-fills the part of a
                         # section beyond its raw data (e.g. .bss); ValueError if unmapped
    img.u32(va)          # little-endian dword
    img.section(name)    # (name, va, virtual size, raw offset, raw size); KeyError if absent
    img.section_of(va)   # the same tuple for the section containing va, or None

Addresses are absolute VAs (image base included).  Needs the third-party `pefile` module.
"""
import pefile


class Image:
    def __init__(self, path):
        self.path = path
        self.pe = pefile.PE(path, fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        with open(path, 'rb') as f:
            self.raw = f.read()
        self.sections = []
        for s in self.pe.sections:
            name = s.Name.rstrip(b'\0').decode('latin1')
            va = self.base + s.VirtualAddress
            self.sections.append((name, va, s.Misc_VirtualSize, s.PointerToRawData, s.SizeOfRawData))

    def section_of(self, va):
        for sec in self.sections:
            if sec[1] <= va < sec[1] + max(sec[2], sec[4]):
                return sec
        return None

    def section(self, name):
        for sec in self.sections:
            if sec[0] == name:
                return sec
        raise KeyError(name)

    def read(self, va, n):
        out = bytearray()
        while n > 0:
            sec = self.section_of(va)
            if sec is None:
                raise ValueError('address %#x not mapped' % va)
            name, sva, vsz, raw, rsz = sec
            off = va - sva
            span = min(n, max(vsz, rsz) - off)
            file_part = max(0, min(span, rsz - off))
            out += self.raw[raw + off:raw + off + file_part]
            out += b'\0' * (span - file_part)
            va += span
            n -= span
        return bytes(out)

    def u32(self, va):
        return int.from_bytes(self.read(va, 4), 'little')
