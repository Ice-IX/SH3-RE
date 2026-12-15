"""Symbol database: decorated name <-> original virtual address (and size).

Stored as TSV (address, size, name, source) so it diffs cleanly.  A name may be
bound to exactly one address; rebinding to a different address is an error,
which catches mis-named functions early.

Core matching library (sh3match/match: SymbolDB with an attached import table; imports_of,
undecorate_import); no command line.
"""
import os


class SymbolConflict(Exception):
    pass


def undecorate_import(sym):
    """Map an import symbol (minus __imp_) to the name stored in the PE import table.

    C++ names are stored decorated; C names lose the leading underscore and, for
    __stdcall, the @N suffix ('_GetModuleFileNameA@12' -> 'GetModuleFileNameA').
    """
    if sym.startswith('?'):
        return sym
    if sym.startswith('_'):
        sym = sym[1:]
    at = sym.rfind('@')
    if at > 0 and sym[at + 1:].isdigit():
        sym = sym[:at]
    return sym


def imports_of(path):
    """{import name: IAT slot VA} for a PE file."""
    import pefile
    pe = pefile.PE(path)
    out = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            if i.name:
                out[i.name.decode('latin1')] = i.address
    return out


class SymbolDB:
    def __init__(self, path):
        self.path = path
        self.by_name = {}
        self.by_addr = {}
        self.size = {}
        self.source = {}
        if os.path.exists(path):
            with open(path, encoding='utf-8') as f:
                for line in f:
                    if not line.strip() or line.startswith('#'):
                        continue
                    addr, size, name, source = (line.rstrip('\n').split('\t') + ['', '', '', ''])[:4]
                    self._set(name, int(addr, 16), int(size) if size else None, source)

    def _set(self, name, addr, size, source):
        self.by_name[name] = addr
        self.by_addr.setdefault(addr, []).append(name)
        if size is not None:
            self.size[name] = size
        self.source[name] = source

    def attach_imports(self, iat):
        """iat: {undecorated-or-C++ import name: IAT slot address} (from imports_of)."""
        self.iat = iat

    def address_of(self, name):
        a = self.by_name.get(name)
        if a is None and name.startswith('__imp_') and getattr(self, 'iat', None):
            a = self.iat.get(undecorate_import(name[6:]))
        return a

    def size_of(self, name):
        return self.size.get(name)

    def names_at(self, addr):
        return self.by_addr.get(addr, [])

    def bind(self, name, addr, size=None, source=''):
        old = self.by_name.get(name)
        if old is not None and old != addr:
            raise SymbolConflict('%s already bound to %#x, not %#x' % (name, old, addr))
        if old is None:
            self._set(name, addr, size, source)
        elif size is not None:
            self.size[name] = size

    def save(self):
        with open(self.path, 'w', encoding='utf-8', newline='\n') as f:
            f.write('# address\tsize\tname\tsource\n')
            for name, addr in sorted(self.by_name.items(), key=lambda kv: (kv[1], kv[0])):
                size = self.size.get(name)
                f.write('%08x\t%s\t%s\t%s\n' % (addr, '' if size is None else size, name, self.source.get(name, '')))
