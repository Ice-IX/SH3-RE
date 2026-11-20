"""Whole-file rebuild of MissionEngine.dll from source (see docs/missionengine.md).

Unlike layouts/sh3exe.py there are no blobs: the only object is MissionEngine.obj,
compiled from silenthunter3/src/MissionEngine/MissionEngine.cpp (plus StdAfx.obj, the
precompiled header's object) with the project's build.json, and everything else comes from libraries:
  * Kernel.lib, SimData.lib  (build/implib: import libraries with the original hints)
  * kernel32.lib             (VC7.1)
  * msvcrt.lib, oldnames.lib (VC7.1 CRT: DLL startup, _ftol2, _allmul, SEH prolog,
                              load config / security cookie, MSVCR71.dll imports)
The exports come from __declspec(dllexport) in the object (no .def file).

Usage: python re/tools/relink.py re/layouts/missionengine.py
Environment: RELINK_BUILD (build directory; default E:\\SH3\\build\\relink\\missionengine,
tools/header_guard.py sets a private one).
Tested by re/tests/test_relink_missionengine.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\GWX\MissionEngine.dll'      # identical to the Steam copy
BUILD = os.environ.get('RELINK_BUILD') or r'E:\SH3\build\relink\missionengine'   # header_guard sets a private dir
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\MissionEngine'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
IMPLIB = r'E:\SH3\build\implib'


class CompiledObj(Obj):
    """A translation unit compiled from source at link time, with the project's build.json
    (the same compiler call as sh3match) plus the precompiled-header switch `pch`
    ('/YcStdAfx.h' or '/YuStdAfx.h'; the .pch goes to the output directory)."""

    def __init__(self, cpp, pch=None):
        self.cpp, self.pch = cpp, pch
        Obj.__init__(self, None)

    def build(self, img, outdir):
        proj = os.path.dirname(self.cpp)
        cfg = dict(json.load(open(os.path.join(proj, 'build.json'))))
        if self.pch:
            cfg['flags'] = cfg['flags'] + ' %s /Fp%s' % (self.pch, os.path.join(outdir, 'MissionEngine.pch'))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, proj, cfg, out)
        return out


# StdAfx.cpp must be compiled first (it creates the .pch); it is linked after
# MissionEngine.obj and contributes the compiler-generated copy constructor and
# operator= (the last two functions of the DLL's own code).
_STDAFX = CompiledObj(os.path.join(PROJECT, 'StdAfx.cpp'), '/YcStdAfx.h')
_MAIN = CompiledObj(os.path.join(PROJECT, 'MissionEngine.cpp'), '/YuStdAfx.h')


class _Ordered(Obj):
    """Link `piece`, but build `after` first (StdAfx.cpp creates the .pch piece needs)."""

    def __init__(self, piece, after):
        self.piece, self.after = piece, after
        Obj.__init__(self, None)

    def build(self, img, outdir):
        self.after.build(img, outdir)
        return self.piece.build(img, outdir)


class _Built(Obj):
    """The object another piece already compiled (StdAfx.obj), linked at this position."""

    def __init__(self, piece):
        self.piece = piece
        Obj.__init__(self, None)

    def build(self, img, outdir):
        return os.path.join(outdir, os.path.splitext(os.path.basename(self.piece.cpp))[0] + '.obj')


PIECES = [
    _Ordered(_MAIN, _STDAFX),          # builds StdAfx.obj (+ .pch), then MissionEngine.obj
    _Built(_STDAFX),
    CompiledObj(os.path.join(PROJECT, 'Placeholder.cpp')),   # Rich header only, see the file
    # import directory = load order: Kernel.dll, KERNEL32.dll, SimData.dll, MSVCR71.dll
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(IMPLIB, 'SimData.lib')),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# ---------------------------------------------------------------- post-link
# link.exe always writes the current time into the file header and the export
# directory; the original link ran on 2005-06-14.
TIMESTAMP = 0x42AE9A1A


def POST(data):
    """Write the original timestamp into the PE file header and the export directory."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    opt = lfanew + 24
    nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
    exp_rva = struct.unpack_from('<I', data, opt + 96)[0]
    secs = lfanew + 24 + struct.unpack_from('<H', data, lfanew + 20)[0]
    for i in range(nsec):
        va, vs, raw = struct.unpack_from('<III', data, secs + 40 * i + 12)[0:1] + \
            struct.unpack_from('<I', data, secs + 40 * i + 8) + struct.unpack_from('<I', data, secs + 40 * i + 20)
        if va <= exp_rva < va + vs:
            struct.pack_into('<I', data, raw + exp_rva - va + 4, TIMESTAMP)
    return bytes(data)
