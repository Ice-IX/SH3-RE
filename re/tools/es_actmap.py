"""Map the link structure of an .act/.dll image: which address ranges are linker generated
(IAT, import/export directories), import thunks, VC7.1 CRT members (located by pattern with
layoututil.place_member_symbols), and what is left (the game objects).

Used by es_actblob.py (the all-blob relink of EnvSim / SH3Collisions / SH3Sim, docs/envsim.md).

Usage: python re/tools/es_actmap.py <image>      prints the map
"""
import os
import struct
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arlib import members  # noqa: E402

VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
MSVCRT = os.path.join(VC7LIB, 'msvcrt.lib')


def crt_member_names(lib=MSVCRT):
    out = []
    for m in members(lib):
        if not m.is_short_import:
            base = m.name.replace('/', '\\').split('\\')[-1]
            if base.lower().endswith('.obj'):
                out.append(base)
    return sorted(set(out))


class ActMap:
    """Sections, imports, thunks and CRT members of one image (see the module docstring)."""

    def __init__(self, path):
        self.path = path
        self.pe = pe = pefile.PE(path)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        self.sections = []
        for s in pe.sections:
            self.sections.append((s.Name.rstrip(b'\0').decode(), self.base + s.VirtualAddress,
                                  self.base + s.VirtualAddress + s.Misc_VirtualSize, s))
        dd = pe.OPTIONAL_HEADER.DATA_DIRECTORY
        self.dirs = {}
        for i, name in enumerate(('export', 'import', 'resource', 'exception', 'security', 'reloc', 'debug',
                                  'arch', 'gp', 'tls', 'loadcfg', 'bound', 'iat', 'delay', 'clr')):
            if dd[i].VirtualAddress:
                self.dirs[name] = (self.base + dd[i].VirtualAddress, self.base + dd[i].VirtualAddress + dd[i].Size)
        # imports in descriptor order
        self.imports = []          # (dll, name or '#ord', iat_va)
        for d in pe.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                nm = '#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
                self.imports.append((d.dll.decode('latin1'), nm, i.address))
        self.iat = {va: (dll, nm) for dll, nm, va in self.imports}
        # base relocations: DIR32 sites
        self.dir32 = []
        for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.dir32.append(self.base + e.rva)
        self.dir32.sort()

    def section(self, name):
        for n, a, b, s in self.sections:
            if n == name:
                return a, b
        raise KeyError(name)

    def read(self, va, n):
        return self.pe.get_data(va - self.base, n)

    def u32(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]

    def thunks(self):
        """{va: (dll, name)} of `jmp [IAT]` in .text."""
        a, b = self.section('.text')
        data = self.read(a, b - a)
        out = {}
        i = data.find(b'\xff\x25')
        while i >= 0:
            if i + 6 <= len(data):
                t = struct.unpack_from('<I', data, i + 2)[0]
                if t in self.iat:
                    out[a + i] = self.iat[t]
            i = data.find(b'\xff\x25', i + 1)
        return out

    def crt(self, windows=None):
        """{va: symbol} of CRT member publics found by pattern in the windows (default: every
        section except .reloc), and the unplaced list."""
        from layoututil import place_member_symbols
        from image import Image
        if windows is None:
            windows = [(a, b) for n, a, b, s in self.sections if n not in ('.reloc', '.rsrc')]
        return place_member_symbols(Image(self.path), MSVCRT, crt_member_names(), windows)


def main(argv):
    m = ActMap(argv[0])
    for n, a, b, s in m.sections:
        print('%-8s %#x-%#x' % (n, a, b))
    for k, (a, b) in m.dirs.items():
        print('dir %-8s %#x-%#x' % (k, a, b))
    th = m.thunks()
    print('thunks: %d, %#x-%#x' % (len(th), min(th) if th else 0, max(th) if th else 0))
    found, unplaced = m.crt()
    for va in sorted(found):
        print('crt %#x %s' % (va, found[va]))
    print('dir32 sites: %d' % len(m.dir32))


if __name__ == '__main__':
    main(sys.argv[1:])
