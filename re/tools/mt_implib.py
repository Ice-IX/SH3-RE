"""Import library for binkw32.dll as movietex.act's link saw it (re/archive/docs/movietex.md).

binkw32.dll exports __stdcall names with their decoration (`_BinkOpen@8`), and movietex.act
imports exactly those names (IMPORT_OBJECT_NAME).  link /lib /def turns a def entry
`BinkOpen@8` into the public symbol `_BinkOpen@8` (what cl references for
`__declspec(dllimport) BinkOpen`) with name type NAME_UNDECORATE, so this tool
  1. writes such a def for every `_Name@N` export of the DLL,
  2. patches every short import's name type to IMPORT_OBJECT_NAME (the hint/name table then
     holds `_BinkOpen@8`) and its hint to the value movietex.act recorded,
  3. stamps the descriptor / null-thunk members with comp.id 25/9466, the import library
     version in movietex.act's Rich header (RAD's binkw32.lib came from an older linker).

Usage: mt_implib.py <out.lib> [--dll binkw32.dll] [--hints-from movietex.act]
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arlib import import_name, members  # noqa: E402
from mkimplib import VC, collect_hints, dll_exports  # noqa: E402

import toolpaths  # noqa: E402
BINK_DLL = os.path.join(toolpaths.VANILLA, 'steam', 'binkw32.dll')
MOVIETEX = os.path.join(toolpaths.VANILLA, 'steam', 'movietex.act')
COMP_ID = (25 << 16) | 9466


def build(out_lib, dll=BINK_DLL, hint_images=(MOVIETEX,), comp_id=COMP_ID, exports=None):
    """Write out_lib: link /lib /def over the DLL's exports, then the short-import hints taken
    from hint_images and the @comp.id comp_id patched in.  exports: [(name, ordinal, is_data)] instead of
    reading `dll` (then `dll` only names the library, e.g. 'binkw32.dll'; data/binkw32_exports.json)."""
    dll_name = os.path.basename(dll)
    with tempfile.TemporaryDirectory() as tmp:
        deff = os.path.join(tmp, 'x.def')
        with open(deff, 'w', encoding='latin1') as f:
            f.write('LIBRARY "%s"\nEXPORTS\n' % dll_name)
            for name, ordinal, is_data in (exports if exports is not None else dll_exports(dll)):
                # `_Name@N` -> `Name@N`: link adds the leading underscore back to the symbol
                f.write('    %s%s\n' % (name[1:] if name.startswith('_') else name, ' DATA' if is_data else ''))
        cmd = [os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/machine:ix86', '/def:' + deff,
               '/out:' + out_lib]
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=tmp)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
    exp = os.path.splitext(out_lib)[0] + '.exp'
    if os.path.exists(exp):
        os.remove(exp)
    hints = collect_hints(hint_images, dll_name)
    data = bytearray(open(out_lib, 'rb').read())
    patched = stamped = 0
    for m in members(out_lib):
        if m.name in ('/', '//'):
            continue
        base = m.offset + 60
        if m.is_short_import:
            flags = struct.unpack_from('<H', data, base + 18)[0]
            flags = (flags & ~(7 << 2)) | (1 << 2)          # IMPORT_OBJECT_NAME
            struct.pack_into('<H', data, base + 18, flags)
            _, sym, _, _, _ = m.short_import()
            name = import_name(sym, 1)
            if name in hints:
                struct.pack_into('<H', data, base + 16, hints[name])
                patched += 1
            continue
        i = data.find(b'@comp.id', base, base + len(m.data))
        if i >= 0:
            struct.pack_into('<I', data, i + 8, comp_id)
            stamped += 1
    open(out_lib, 'wb').write(data)
    return patched, len(hints), stamped


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--dll', default=BINK_DLL)
    ap.add_argument('--hints-from', action='append', default=None)
    a = ap.parse_args(argv)
    patched, wanted, stamped = build(a.out, a.dll, a.hints_from or (MOVIETEX,))
    print('%s: %d/%d hints patched, %d members stamped 25/9466' % (a.out, patched, wanted, stamped))
    if patched != wanted:
        sys.exit('not every imported symbol was found in the import library')


if __name__ == '__main__':
    main(sys.argv[1:])
