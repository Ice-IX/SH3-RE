r"""implibdata.py: the import libraries of the sh3.exe build as committed text data (docs/BUILDING.md).

The engine DLLs' import libraries (Kernel.lib, SimData.lib, ..) were generated from the game's DLLs
(mkimplib.py) and three system ones are Platform SDK libraries with a few hints / @comp.id values changed
(the layout's comp_id_implib, mkimplib.patch_hints).  The public build has no game DLL, so each library is
described by a JSON file of names and numbers only (re/tools/data/sh3exe_build/implib/<name>.json):

  {"kind": "def", "dll": "Kernel.dll", "exports": [[name, is_data, name_type], ..], "hints": {symbol: hint}}
      link /lib /def from the export list (in the archive's member order), then the hints patched
  {"kind": "base", "base": "psdk2003/common/Lib/User32.Lib", "hints": {..}, "comp_id": [25, 9210]}
      a library of the tooling folder (path relative to SH3_TOOLS), hints / @comp.id changed

  implibdata.py dump LIB OUT.json [--base TOOLS_RELATIVE_PATH] [--comp-id PROD BUILD]
  implibdata.py make JSON OUT.lib
  implibdata.py check LIB JSON      make into a temporary file and compare with LIB (members, hints, comp.ids;
                                    the archive / import timestamps excepted)

Pipeline role: from-source build (build_sh3exe.py calls make); dump/check are maintainer commands
(build_sh3exe_record.py).  Reads SH3_TOOLS / SH3_VC71 through toolpaths.py.
"""
import json
import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import toolpaths  # noqa: E402
from arlib import members  # noqa: E402


def short_imports(lib):
    """[(dll, symbol, type, name_type, hint)] in member order."""
    return [m.short_import() for m in members(lib) if m.is_short_import]


def _export_name(sym, name_type):
    # IMPORT_OBJECT_NAME (1): the symbol itself; NAME_NOPREFIX (2) / NAME_UNDECORATE (3): link /def adds
    # the leading underscore of a C name to the symbol, so the .def line has it without
    if name_type in (2, 3) and sym[:1] in '_?@':
        return sym[1:]
    return sym


def run_def(dll, exports, out_lib):
    """link /lib /def: exports = [[name, is_data, name_type], ..]."""
    vc = toolpaths.VC71
    with tempfile.TemporaryDirectory() as tmp:
        deff = os.path.join(tmp, 'x.def')
        with open(deff, 'w', encoding='latin1') as f:
            f.write('LIBRARY "%s"\nEXPORTS\n' % dll)
            for name, is_data, name_type in exports:
                f.write('    %s%s\n' % (name, ' DATA' if is_data else ''))
        cmd = [os.path.join(vc, 'bin', 'link.exe'), '/lib', '/nologo', '/machine:ix86', '/def:' + deff,
               '/out:' + out_lib]
        env = dict(os.environ, PATH=os.path.join(vc, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=tmp)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
    exp = os.path.splitext(out_lib)[0] + '.exp'
    if os.path.exists(exp):
        os.remove(exp)


def patch(lib, hints=None, comp_id=None, name_types=None):
    """In place: the hint of each named short import (by symbol), its name type (name_types), and the
    @comp.id of the non-short members (descriptor / null thunk / null descriptor)."""
    from coff import CoffObject
    data = bytearray(open(lib, 'rb').read())
    hints = hints or {}
    name_types = name_types or {}
    done = set()
    for m in members(lib):
        if m.is_short_import:
            dll, sym, typ, nt, hint = m.short_import()
            if sym in hints:
                struct.pack_into('<H', data, m.offset + 60 + 16, hints[sym])
                done.add(sym)
            if sym in name_types:
                flags = struct.unpack_from('<H', data, m.offset + 60 + 18)[0]
                struct.pack_into('<H', data, m.offset + 60 + 18, (flags & ~0x1c) | (name_types[sym] << 2))
            continue
        if comp_id is None or m.name in ('/', '//'):
            continue
        try:
            obj = CoffObject.parse(m.data)
        except Exception:
            continue
        for s in obj.symbols:
            if s.name == '@comp.id':
                symptr = struct.unpack_from('<I', m.data, 8)[0]
                struct.pack_into('<I', data, m.offset + 60 + symptr + s.index * 18 + 8,
                                 (comp_id[0] << 16) | comp_id[1])
    missing = set(hints) - done
    if missing:
        raise SystemExit('%s: no short import for %s' % (lib, ', '.join(sorted(missing)[:5])))
    with open(lib, 'wb') as f:
        f.write(data)


def make(spec, out_lib):
    """Build out_lib from one JSON spec (kind 'def' or 'base', module doc) and patch it."""
    os.makedirs(os.path.dirname(os.path.abspath(out_lib)), exist_ok=True)
    if spec['kind'] == 'base':
        src = os.path.join(toolpaths.TOOLS, *spec['base'].split('/'))
        with open(src, 'rb') as f:
            data = f.read()
        with open(out_lib, 'wb') as f:
            f.write(data)
    else:
        run_def(spec['dll'], spec['exports'], out_lib)
    nt = {}
    if spec['kind'] == 'def':
        made = {s: n for d, s, t, n, h in short_imports(out_lib)}
        nt = {_sym: n for _sym, n in spec.get('name_types', {}).items() if made.get(_sym) != n}
    patch(out_lib, spec.get('hints'), spec.get('comp_id'), nt)
    return out_lib


def comp_ids(lib):
    from arlib import comp_ids as c
    return dict(c(lib))


def dump(lib, base=None, comp_id=None):
    """The JSON spec of an existing library: regenerate it (link /def, or copy `base`) and keep only
    the hints / name types that differ from the regenerated one.  Fails if members or order differ."""
    imps = short_imports(lib)
    with tempfile.TemporaryDirectory() as tmp:
        trial = os.path.join(tmp, 'trial.lib')
        if base:
            spec = {'kind': 'base', 'base': base}
            with open(os.path.join(toolpaths.TOOLS, *base.split('/')), 'rb') as f:
                open(trial, 'wb').write(f.read())
        else:
            dll = imps[0][0]
            spec = {'kind': 'def', 'dll': dll,
                    'exports': [[_export_name(s, n), t == 1, n] for d, s, t, n, h in imps]}
            run_def(dll, spec['exports'], trial)
        got = short_imports(trial)
    if [x[1:3] for x in got] != [x[1:3] for x in imps]:
        raise SystemExit('%s: the regenerated library has other members / order (%d vs %d)' % (lib, len(got), len(imps)))
    spec['hints'] = {x[1]: x[4] for x, y in zip(imps, got) if x[4] != y[4]}
    nts = {x[1]: x[3] for x, y in zip(imps, got) if x[3] != y[3]}
    if nts:
        spec['name_types'] = nts
    if comp_id:
        spec['comp_id'] = list(comp_id)
    return spec


def compare(lib_a, lib_b):
    """[] when the libraries agree in everything a link reads (short imports with hints and name types,
    the other members' bytes but timestamps, @comp.ids)."""
    bad = []
    if short_imports(lib_a) != short_imports(lib_b):
        bad.append('short imports differ')
    if comp_ids(lib_a) != comp_ids(lib_b):
        bad.append('comp.ids differ: %s vs %s' % (comp_ids(lib_a), comp_ids(lib_b)))
    la = [m for m in members(lib_a) if not m.is_short_import and m.name not in ('/', '//')]
    lb = [m for m in members(lib_b) if not m.is_short_import and m.name not in ('/', '//')]
    if len(la) != len(lb):
        bad.append('member count differs')
    for a, b in zip(la, lb):
        da, db = bytearray(a.data), bytearray(b.data)
        da[4:8] = db[4:8] = b'\0' * 4                    # the COFF header's TimeDateStamp
        if a.name != b.name or da != db:
            bad.append('member %s differs' % a.name)
    return bad


def dumps(spec):
    """JSON with one export / hint per line (diff-friendly)."""
    lines = ['{']
    keys = sorted(spec)
    for i, k in enumerate(keys):
        v = spec[k]
        end = ',' if i < len(keys) - 1 else ''
        if k == 'exports':
            lines.append('"exports": [')
            lines += ['  %s%s' % (json.dumps(e), ',' if j < len(v) - 1 else '') for j, e in enumerate(v)]
            lines.append(']' + end)
        elif isinstance(v, dict) and v:
            lines.append('%s: {' % json.dumps(k))
            items = sorted(v.items())
            lines += ['  %s: %s%s' % (json.dumps(a), json.dumps(b), ',' if j < len(items) - 1 else '')
                      for j, (a, b) in enumerate(items)]
            lines.append('}' + end)
        else:
            lines.append('%s: %s%s' % (json.dumps(k), json.dumps(v), end))
    lines.append('}')
    return '\n'.join(lines) + '\n'


def main(argv):
    if not argv:
        print(__doc__)
        return 1
    if argv[0] == 'dump':
        base = argv[argv.index('--base') + 1] if '--base' in argv else None
        cid = None
        if '--comp-id' in argv:
            i = argv.index('--comp-id')
            cid = (int(argv[i + 1]), int(argv[i + 2]))
        spec = dump(argv[1], base, cid)
        with open(argv[2], 'w', newline='\n') as f:
            f.write(dumps(spec))
        print('%s: %s, %d hints' % (argv[2], spec['kind'], len(spec['hints'])))
        return 0
    if argv[0] == 'make':
        make(json.load(open(argv[1])), argv[2])
        return 0
    if argv[0] == 'check':
        with tempfile.TemporaryDirectory() as tmp:
            out = make(json.load(open(argv[2])), os.path.join(tmp, 'x.lib'))
            bad = compare(argv[1], out)
        print('%s: %s' % (argv[1], 'OK' if not bad else '; '.join(bad)))
        return 1 if bad else 0
    print(__doc__)
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
