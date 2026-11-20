"""Generate an import library for a DLL with link.exe 7.10 (/lib /def), then
patch the hint of every short-import member to the value an existing image
recorded for that symbol, so a relink reproduces the original hint/name table.

Usage: mkimplib.py <dll> <out.lib> [--hints-from <image.exe>]... [--name <DLLNAME>]
       mkimplib.py <in.lib> <out.lib> --patch --hints-from <image.exe>... --name <DLLNAME>
           (only patch the hints of an existing import library)

Pipeline role: relinking setup (import libraries of the game DLLs for the relink layouts; the
public build replays them from data with implibdata.py).  Needs pefile; link.exe from
toolpaths.VC71 (SH3_VC71 / SH3_TOOLS).  Exits non-zero when an imported symbol has no member.
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile

import pefile

sys.path.insert(0, os.path.dirname(__file__))
from arlib import import_name, members  # noqa: E402

import toolpaths  # noqa: E402

VC = toolpaths.VC71          # SH3_VC71, else SH3_TOOLS\vc71 (default E:\tools\vc71)


def dll_exports(dll_path):
    """[(name, ordinal, is_data)] of a DLL's named exports."""
    pe = pefile.PE(dll_path)
    out = []
    code = [(s.VirtualAddress, s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
            for s in pe.sections if s.Characteristics & 0x20000000]
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        if not e.name:
            continue
        is_code = any(a <= e.address < b for a, b in code)
        out.append((e.name.decode('latin1'), e.ordinal, not is_code))
    return out


def import_hints(image_path, dll_name):
    """{symbol name: hint} recorded in an image's import table for dll_name."""
    pe = pefile.PE(image_path)
    out = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        if d.dll.decode('latin1').lower() != dll_name.lower():
            continue
        for i in d.imports:
            if i.name:
                out[i.name.decode('latin1')] = i.hint
    return out


def build(dll_path, out_lib, hint_images=(), dll_name=None):
    """Write out_lib from the DLL's export table via a .def file and patch its hints.
    Returns (exports, hints patched, hints wanted)."""
    dll_name = dll_name or os.path.basename(dll_path)
    exports = dll_exports(dll_path)
    with tempfile.TemporaryDirectory() as tmp:
        deff = os.path.join(tmp, 'x.def')
        with open(deff, 'w', encoding='latin1') as f:
            f.write('LIBRARY "%s"\nEXPORTS\n' % dll_name)
            for name, ordinal, is_data in exports:
                f.write('    %s%s\n' % (name, ' DATA' if is_data else ''))
        cmd = [os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/machine:ix86', '/def:' + deff,
               '/out:' + out_lib]
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=tmp)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
    # the .exp file is written next to the .lib; it is not needed
    exp = os.path.splitext(out_lib)[0] + '.exp'
    if os.path.exists(exp):
        os.remove(exp)
    patched, wanted = patch_hints(out_lib, out_lib, collect_hints(hint_images, dll_name))
    return len(exports), patched, wanted


def collect_hints(images, dll_name):
    """{symbol: hint} merged over the images (they must agree)."""
    hints = {}
    for img in images:
        for k, v in import_hints(img, dll_name).items():
            if hints.setdefault(k, v) != v:
                raise SystemExit('conflicting hints for %s' % k)
    return hints


def patch_hints(lib_in, lib_out, hints):
    """Copy lib_in to lib_out with the hint of each named short import set from hints."""
    with open(lib_in, 'rb') as f:
        data = bytearray(f.read())
    patched = 0
    for m in members(lib_in):
        if not m.is_short_import:
            continue
        _, sym, _, name_type, _ = m.short_import()
        name = import_name(sym, name_type)
        if name in hints:
            struct.pack_into('<H', data, m.offset + 60 + 16, hints[name])
            patched += 1
    with open(lib_out, 'wb') as f:
        f.write(data)
    return patched, len(hints)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('dll', help='DLL to describe, or an existing .lib with --patch')
    ap.add_argument('out')
    ap.add_argument('--hints-from', action='append', default=[])
    ap.add_argument('--name')
    ap.add_argument('--patch', action='store_true',
                    help='treat the first argument as an existing import lib and only patch hints')
    a = ap.parse_args(argv)
    if a.patch:
        patched, wanted = patch_hints(a.dll, a.out, collect_hints(a.hints_from, a.name))
        print('%s: %d/%d hints patched' % (a.out, patched, wanted))
        if patched != wanted:
            sys.exit('not every imported symbol was found in the import library')
        return
    n, patched, wanted = build(a.dll, a.out, a.hints_from, a.name)
    print('%s: %d exports, %d/%d hints patched' % (a.out, n, patched, wanted))
    if patched != wanted:
        sys.exit('not every imported symbol was found in the import library')


if __name__ == '__main__':
    main(sys.argv[1:])
