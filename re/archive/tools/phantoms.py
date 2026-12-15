"""Harvest phantom imports from compiled translation units.

A phantom import is one referenced only by code that /OPT:REF later discards
(typically unused inline functions from engine headers, emitted as COMDATs).
link.exe 7.10 still loads its import member: it counts in the Rich header and
takes part in the IAT qsort, but it is dropped from the IAT
(tests/test_comdat_imports.py, docs/sh3exe-link.md).

Any import that a reconstructed object references and that is absent from the
image's import table is therefore a phantom of the original link.  This tool
lists them per object, in symbol-table order (the order link inserts them).

Usage: phantoms.py [--json out.json] <obj or dir> ...

Relinking analysis (sh3.exe IAT, docs/sh3exe-link.md); also imported by iat_offline.py.
Reads sh3.exe.vanilla and the import libraries at fixed paths (IMPORT_LIBS, E:\\tools).
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arlib import members  # noqa: E402
from coff import CoffObject  # noqa: E402

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'
IMPORT_LIBS = [os.path.join(r'E:\SH3\build\implib', f) for f in
               ('Kernel.lib', 'Intro.lib', 'user32.lib', 'MessageNet.lib', 'MissionEngine.lib', 'SimData.lib',
                'FileManager.lib', 'movietex.lib', 'Utils.lib', 'DrawLib.lib', 'msvcprt.lib', 'StateMachine.lib',
                'shell32.lib')] + [
    r'E:\tools\psdk2003\common\Lib\WSock32.Lib', r'E:\tools\vc71\lib\kernel32.lib',
    r'E:\tools\psdk2003\common\Lib\Version.Lib', r'E:\tools\psdk2003\common\Lib\AdvAPI32.Lib',
    r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib\msvcrt.lib']


def import_symbols():
    """{symbol (plain or __imp_): (dll, decorated plain symbol)} for every short import."""
    out = {}
    for lib in IMPORT_LIBS:
        for m in members(lib):
            if m.is_short_import:
                dll, sym, typ, name_type, hint = m.short_import()
                out.setdefault('__imp_' + sym, (dll, sym))
                if typ == 0:
                    out.setdefault(sym, (dll, sym))
    return out


def image_imports():
    """The import symbols (decorated, as the import libraries spell them) sh3.exe's IAT holds."""
    import pefile
    from layoututil import lib_import_symbols
    pe = pefile.PE(IMAGE)
    syms = lib_import_symbols(IMPORT_LIBS)
    out = set()
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        dll = d.dll.decode('latin1')
        for i in d.imports:
            name = '#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
            hit = syms.get((dll.upper(), name))
            if hit:
                out.add(hit[0])
    pe.close()
    return out


def defined_symbols(obj_path):
    """External symbols an object defines (secnum > 0)."""
    o = CoffObject.parse(open(obj_path, 'rb').read())
    return {s.name for s in o.symbols if s.secnum > 0 and s.sclass == 2}


def phantoms(obj_path, imps, used, local=frozenset()):
    """Imports referenced by obj_path that the image does not import.  A plain
    (non-__imp_) reference that some scanned object defines is not an import: the
    original resolved it to sh3.exe's own copy before the import library was searched
    (e.g. CEarthCoords::DistanceTo 0x440c70 in CareerUtils.cpp)."""
    o = CoffObject.parse(open(obj_path, 'rb').read())
    out = []
    for s in o.symbols:
        if s.secnum == 0 and s.sclass == 2 and s.name in imps and s.name not in local:
            dll, plain = imps[s.name]
            if plain not in used and (dll, plain) not in out:
                out.append((dll, plain))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('paths', nargs='+')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    objs = []
    for p in a.paths:
        if os.path.isdir(p):
            for root, dirs, files in os.walk(p):
                objs += [os.path.join(root, f) for f in files if f.endswith('.obj')]
        else:
            objs.append(p)
    imps, used = import_symbols(), image_imports()
    local = set()
    for obj in objs:
        local |= defined_symbols(obj)
    result = {}
    for obj in sorted(objs):
        ph = phantoms(obj, imps, used, local)
        if ph:
            result[obj] = ph
            print('%s: %d' % (obj, len(ph)))
            for dll, sym in ph:
                print('    %-14s %s' % (dll, sym))
    allp = sorted({tuple(x) for v in result.values() for x in v})
    print('%d distinct phantom imports in %d objects' % (len(allp), len(result)))
    if a.json:
        json.dump(result, open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
