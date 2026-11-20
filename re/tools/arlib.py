"""Reader for MS COFF archive (.lib) files: members, short-import records and
@comp.id values (to compare import libraries against Rich header entries).

Library used by mkimplib.py, implibdata.py and the relink layouts (relinking support).
Usage: arlib.py LIB...   prints the @comp.id counts of each library's object members.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject  # noqa: E402


class Member:
    """One archive member: name (long names resolved), body bytes, offset of its header."""

    def __init__(self, name, data, offset):
        self.name, self.data, self.offset = name, data, offset

    @property
    def is_short_import(self):
        return self.data[:4] == b'\0\0\xff\xff'

    def short_import(self):
        """(dll, symbol, type, name_type, ordinal_or_hint) of a short import record."""
        sig1, sig2, ver, mach, ts, size, ordhint, flags = struct.unpack_from('<HHHHIIHH', self.data, 0)
        sym, dll = self.data[20:20 + size].split(b'\0')[:2]
        return dll.decode('latin1'), sym.decode('latin1'), flags & 3, (flags >> 2) & 7, ordhint


def import_name(sym, name_type):
    """Name stored in the image's hint/name table for a short import record.

    IMPORT_OBJECT_NAME (1): the symbol as is; NAME_NO_PREFIX (2): drop the
    leading ?/@/_ ; NAME_UNDECORATE (3): drop the prefix and the @N suffix.
    """
    if name_type in (2, 3) and sym[:1] in '?@_':
        sym = sym[1:]
    if name_type == 3:
        at = sym.find('@')
        if at > 0:
            sym = sym[:at]
    return sym


def members(path):
    """[Member] of an archive in file order (the '/' and '//' linker members included)."""
    with open(path, 'rb') as f:
        data = f.read()
    if data[:8] != b'!<arch>\n':
        raise ValueError('not an archive: %s' % path)
    pos = 8
    longnames = b''
    out = []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        name = hdr[:16].decode('latin1').rstrip()
        size = int(hdr[48:58].decode().strip())
        body = data[pos + 60:pos + 60 + size]
        if name == '//':
            longnames = body
        elif name.startswith('/') and name[1:].isdigit():
            off = int(name[1:])
            name = longnames[off:longnames.index(b'\0', off)].decode('latin1')
        out.append(Member(name, body, pos))
        pos += 60 + size + (size & 1)
    return out


def comp_ids(path):
    """Counter of (prod, build) over non-short-import object members."""
    from collections import Counter
    c = Counter()
    for m in members(path):
        if m.name in ('/', '//') or m.is_short_import:
            continue
        try:
            obj = CoffObject.parse(m.data)
        except Exception:
            continue
        for s in obj.symbols:
            if s.name == '@comp.id':
                c[(s.value >> 16, s.value & 0xFFFF)] += 1
    return c


def extract(lib_path, member_basename, out_path):
    """Write the (unique) member whose path ends in member_basename to out_path."""
    hits = [m for m in members(lib_path)
            if m.name not in ('/', '//') and m.name.replace('/', '\\').split('\\')[-1].lower() == member_basename.lower()]
    if len(hits) != 1:
        raise KeyError('%s: %d members named %s' % (lib_path, len(hits), member_basename))
    with open(out_path, 'wb') as f:
        f.write(hits[0].data)
    return out_path


if __name__ == '__main__':
    for p in sys.argv[1:]:
        print(p, dict(comp_ids(p)))
