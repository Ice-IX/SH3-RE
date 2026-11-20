"""Helpers shared by relink layouts: import symbol bookkeeping and thunk runs.

Library module for re/layouts/*.py (relinking): maps the original image's imports to
the symbols of the import libraries (arlib.py), locates static-library members inside the
image (libscan.py patterns) and finds the `jmp dword ptr [IAT]` import thunks, so a layout
can name those addresses and let link.exe regenerate them instead of copying blob bytes.
No command line, no environment variables.
"""
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(__file__))
from arlib import import_name, members  # noqa: E402


def lib_import_symbols(lib_paths):
    """{(DLL upper, stored import name): (symbol, is_code)} for the short imports of the libs."""
    out = {}
    for lib in lib_paths:
        for m in members(lib):
            if m.is_short_import:
                dll, sym, typ, name_type, ord_hint = m.short_import()
                key = '#%d' % ord_hint if name_type == 0 else import_name(sym, name_type)
                out.setdefault((dll.upper(), key), (sym, typ == 0))
    return out


def ordered_imports(image_path, lib_paths):
    """Imports of the image in descriptor order, then INT order:
    [(dll, name, iat_va, symbol, is_code)].  Raises if a symbol is not in the libs."""
    pe = pefile.PE(image_path)
    syms = lib_import_symbols(lib_paths)
    out = []
    missing = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        dll = d.dll.decode('latin1')
        for i in d.imports:
            # pefile resolves well-known ordinals to names; key by ordinal instead
            name = '#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
            hit = syms.get((dll.upper(), name))
            if hit is None:
                missing.append('%s!%s' % (dll, name))
                continue
            out.append((dll, name, i.address, hit[0], hit[1]))
    if missing:
        raise KeyError('imports not found in libraries: %s' % ', '.join(missing[:10]))
    return out


def place_member_symbols(img, lib_path, member_names, windows):
    """Locate sections of the named library members inside the given address
    windows and return {va: public symbol} for their external definitions.

    windows: [(start, end)] where these members' contributions may lie.
    A section is placed only when its pattern (relocation fields wildcarded)
    occurs exactly once across the windows; others are reported in `unplaced`.
    """
    from coff import CoffObject
    from libscan import pattern
    wanted = {n.lower() for n in member_names}
    found, unplaced = {}, []
    blobs = [(a, img.read(a, b - a)) for a, b in windows]
    for m in members(lib_path):
        base = m.name.replace('/', '\\').split('\\')[-1].lower()
        if base not in wanted or m.is_short_import:
            continue
        obj = CoffObject.parse(m.data)
        for sec in obj.sections:
            pubs = [s for s in obj.symbols if s.secnum == sec.index and s.sclass == 2]
            if not pubs or not sec.data:
                continue
            pat = pattern(sec)
            hits = [a + x.start() for a, blob in blobs for x in pat.finditer(blob)]
            if len(hits) != 1:
                unplaced.append((base, sec.name, len(hits), [s.name for s in pubs]))
                continue
            for s in pubs:
                found[hits[0] + s.value] = s.name
    return found, unplaced


def thunk_sites(image_path, imports, text_name='.text'):
    """{va: thunk symbol} for every 'jmp dword ptr [IAT]' in the code section."""
    pe = pefile.PE(image_path)
    by_iat = {iat: sym for dll, name, iat, sym, is_code in imports}
    base = pe.OPTIONAL_HEADER.ImageBase
    for s in pe.sections:
        if s.Name.rstrip(b'\0').decode() == text_name:
            data = s.get_data()[:s.Misc_VirtualSize]
            va = base + s.VirtualAddress
            break
    out = {}
    for m in re.finditer(rb'\xff\x25(....)', data, re.S):
        tgt = int.from_bytes(m.group(1), 'little')
        if tgt in by_iat:
            out[va + m.start()] = by_iat[tgt]
    return out
