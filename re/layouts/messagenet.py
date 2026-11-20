"""Whole-file rebuild of MessageNet.dll from source (see docs/messagenet.md).

No blobs: every object is compiled from silenthunter3/src/MessageNet with the project's
build.json (StdAfx.cpp with /Yc, the others with /Yu), and everything else comes from
libraries:
  * SHLWAPI.lib  generated here (PathStripPathA only, hint 117, members stamped with the
                 Rich comp.id of the original's import library: Implib 7.00 build 9210)
  * msvcrt.lib, oldnames.lib (VC7.1 CRT: DLL startup, _ftol2, EH helpers, MSVCR71 imports)
  * msvcprt.lib  (build/implib: MSVCP71 imports with the original hints)
The exports come from __declspec(dllexport) in the objects (no .def file).

Usage: python re/tools/relink.py re/layouts/messagenet.py
Environment: SH3_VC71 (toolchain directory, default E:\\tools\\vc71; link /lib for SHLWAPI.lib).
Tested by re/tests/test_relink_messagenet.py.
"""
import json
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402
from arlib import members  # noqa: E402
from mkimplib import patch_hints  # noqa: E402

IMAGE = r'E:\SH3\GWX\MessageNet.dll'      # identical to the Steam/vanilla copy
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\MessageNet'
VC = os.environ.get('SH3_VC71', r'E:\tools\vc71')
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
IMPLIB = r'E:\SH3\build\implib'


class CompiledObj(Obj):
    """A TU compiled at link time with the project's build.json plus the PCH switch."""

    def __init__(self, name, pch):
        self.cpp, self.pch = os.path.join(PROJECT, name), pch
        Obj.__init__(self, None)

    def build(self, img, outdir):
        cfg = dict(json.load(open(os.path.join(PROJECT, 'build.json'))))
        if self.pch:
            cfg['flags'] = cfg['flags'] + ' %s /Fp%s' % (self.pch, os.path.join(outdir, 'MessageNet.pch'))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, PROJECT, cfg, out)
        return out


class FirstBuilt(CompiledObj):
    """Compiles StdAfx.cpp (creates the .pch) before its own TU; StdAfx.obj is linked last."""

    def __init__(self, name, pch, first):
        CompiledObj.__init__(self, name, pch)
        self.first = first

    def build(self, img, outdir):
        self.first.build(img, outdir)
        return CompiledObj.build(self, img, outdir)


class Built(Obj):
    """The object of a piece another piece already compiled (StdAfx.obj): link it here without
    compiling again."""

    def __init__(self, piece):
        self.piece = piece
        Obj.__init__(self, None)

    def build(self, img, outdir):
        return os.path.join(outdir, os.path.splitext(os.path.basename(self.piece.cpp))[0] + '.obj')


COMP_ID_9210 = (25 << 16) | 9210      # Implib700 build 9210 (the original's SHLWAPI import lib)


class ShlwapiLib(Lib):
    """SHLWAPI.lib generated with link /lib /def (PathStripPathA only), then patched to the
    original's import library: undecorated name type, hint 117, comp.id 25/9210."""

    def __init__(self):
        Lib.__init__(self, None)

    def build(self, img, outdir):
        deff = os.path.join(outdir, 'shlwapi.def')
        lib = os.path.join(outdir, 'SHLWAPI.lib')
        with open(deff, 'w') as f:
            f.write('LIBRARY "SHLWAPI.dll"\nEXPORTS\n    PathStripPathA@4\n')
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/machine:ix86',
                            '/def:' + deff, '/out:' + lib], capture_output=True, text=True, env=env, cwd=outdir)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
        # A /def entry 'PathStripPathA@4' gives the short import name type NAME, i.e. the
        # hint/name entry 'PathStripPathA@4'; the original's (SDK) import library has
        # NAME_UNDECORATE: 'PathStripPathA', hint 117.  Set the name type, then the hint.
        data = bytearray(open(lib, 'rb').read())
        for m in members(lib):
            if m.is_short_import:
                t = struct.unpack_from('<H', data, m.offset + 60 + 18)[0]
                struct.pack_into('<H', data, m.offset + 60 + 18, (t & ~0x1c) | (3 << 2))
        open(lib, 'wb').write(data)
        if patch_hints(lib, lib, {'PathStripPathA': 117})[0] != 1:
            raise SystemExit('SHLWAPI.lib: PathStripPathA hint not patched')
        data = bytearray(open(lib, 'rb').read())
        for m in members(lib):
            if m.name in ('/', '//') or m.is_short_import:
                continue
            base = m.offset + 60
            i = data.find(b'@comp.id', base, base + len(m.data))
            if i >= 0:
                struct.pack_into('<I', data, i + 8, COMP_ID_9210)
        open(lib, 'wb').write(data)
        return lib


_STDAFX = CompiledObj('StdAfx.cpp', '/YcStdAfx.h')

PIECES = [
    FirstBuilt('MessageNet.cpp', '/YuStdAfx.h', _STDAFX),
    CompiledObj('IDManager.cpp', '/YuStdAfx.h'),
    CompiledObj('Message.cpp', '/YuStdAfx.h'),
    CompiledObj('DefaultIDManager.cpp', '/YuStdAfx.h'),
    Built(_STDAFX),
    CompiledObj('Placeholder2.cpp', None),
    ShlwapiLib(),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

# An explicit /OPT:ICF (not just the ICF that /OPT:REF implies): read-only data COMDATs fold
# too, among them the .xdata$x EH tables of folded template functions.  The original has 13
# FuncInfo records, one per surviving EH function; /OPT:REF alone keeps the 5 duplicates of
# folded copies (0x1b0 more .rdata, every later RVA shifted).  messagenet.md, third pass.
LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/OPT:ICF', '/OPT:WIN98', '/BASE:0x10000000']

# ---------------------------------------------------------------- post-link
# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x42AE991C


def POST(data):
    """Write the original timestamp into the PE file header and the export directory."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
    exp_rva = struct.unpack_from('<I', data, lfanew + 24 + 96)[0]
    secs = lfanew + 24 + struct.unpack_from('<H', data, lfanew + 20)[0]
    for i in range(nsec):
        vs, va, _, raw = struct.unpack_from('<IIII', data, secs + 40 * i + 8)
        if va <= exp_rva < va + vs:
            struct.pack_into('<I', data, raw + exp_rva - va + 4, TIMESTAMP)
    return bytes(data)
