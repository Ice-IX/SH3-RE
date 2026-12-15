"""Whole-file rebuild of SimData.dll from source (see docs/simdata.md).

No blobs: every object is compiled from silenthunter3/src/SimData with the project's
build.json (StdAfx.cpp with /YcStdAfx.h, the others with /YuStdAfx.h), and everything else
comes from libraries.  Exports come from __declspec(dllexport) (no .def file).

Usage: python re/tools/relink.py re/layouts/simdata.py
Environment:
  SIMDATA_SRC_ROOT  compile from a private source snapshot (re/tests/relinktmp.src_tree; its root
                    must be exactly as long as E:\\ubi_projects, POST rewrites the __FILE__ string)
  SIMDATA_PCH=0     compile every TU without the precompiled header (diagnostics only)
Tested by re/tests/test_relink_simdata.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\GWX\SimData.dll'      # identical to the Steam copy
# SIMDATA_SRC_ROOT: compile from a private snapshot instead of the live E:\SH3\src (the test's
# tests/relinktmp.src_tree: a root exactly as long as E:\ubi_projects; POST rewrites the one
# __FILE__ string back to the original build path)
SRC_ROOT = os.environ.get('SIMDATA_SRC_ROOT') or r'E:\SH3\src'
BUILD_PATH = r'e:\ubi_projects'
PROJECT = os.path.join(SRC_ROOT, r'silenthunter_root\silenthunter3\src\SimData')
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
PSDKLIB = r'E:\tools\psdk2003\common\Lib'
IMPLIB = r'E:\SH3\build\implib'


class CompiledObj(Obj):
    """A TU compiled at link time with the project's build.json plus the PCH switch."""

    def __init__(self, name, pch=None):
        self.cpp, self.pch = os.path.join(PROJECT, name), pch
        Obj.__init__(self, None)

    def build(self, img, outdir):
        cfg = dict(json.load(open(os.path.join(PROJECT, 'build.json'))))
        if self.pch:
            cfg['flags'] = cfg['flags'] + ' %s /Fp%s' % (self.pch, os.path.join(outdir, 'SimData.pch'))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, PROJECT, cfg, out)
        return out


class FirstBuilt(CompiledObj):
    """Compiles `first` (StdAfx.cpp: creates the .pch) before its own TU."""

    def __init__(self, name, pch, first):
        CompiledObj.__init__(self, name, pch)
        self.first = first

    def build(self, img, outdir):
        self.first.build(img, outdir)
        return CompiledObj.build(self, img, outdir)


class Placeholder(CompiledObj):
    """Placeholder.cpp compiled without the PCH into its own object name (Rich header only)."""

    def __init__(self, n):
        CompiledObj.__init__(self, 'Placeholder.cpp')
        self.n = n

    def build(self, img, outdir):
        cfg = dict(json.load(open(os.path.join(PROJECT, 'build.json'))))
        cfg['defines'] = cfg['defines'] + ['SIMDATA_PLACEHOLDER=%d' % self.n]
        out = os.path.join(outdir, 'Placeholder%d.obj' % self.n)
        sh3match.compile_tu(self.cpp, PROJECT, cfg, out)
        return out


class Built(Obj):
    """An object built earlier by another piece (StdAfx.obj), placed at its link position."""

    def __init__(self, piece):
        self.piece = piece
        Obj.__init__(self, None)

    def build(self, img, outdir):
        return os.path.join(outdir, os.path.splitext(os.path.basename(self.piece.cpp))[0] + '.obj')


# SIMDATA_PCH=0 compiles every TU without the precompiled header (diagnostics only).
_PCH = os.environ.get('SIMDATA_PCH', '1') != '0'
_STDAFX = CompiledObj('StdAfx.cpp', '/YcStdAfx.h' if _PCH else None)
_YU = '/YuStdAfx.h' if _PCH else None

# Object order = address order of the TUs' code (TU_MAP.md).  StdAfx.obj (the compiler-
# generated members of the dllexport classes) sits between SimData.obj and Units.obj.
PIECES = [
    # Placeholder1..3: the Rich header's three unknown C++ objects; their FITTED dead code steers
    # the /OPT:ICF survivors (Placeholder.cpp, sd_icfplace.py), hence these link positions
    FirstBuilt('MissionObjects.cpp', _YU, _STDAFX),
    CompiledObj('Sides.cpp', _YU),
    Placeholder(1),   # before Equipment since the eighth pass (simdata.md)
    CompiledObj('Equipment.cpp', _YU),
    CompiledObj('Mission.cpp', _YU),
    CompiledObj('UnitNames.cpp', _YU),
    CompiledObj('OrdnanceUnit.cpp', _YU),
    Placeholder(2),
    CompiledObj('Platforms.cpp', _YU),
    CompiledObj('RandomUnits.cpp', _YU),
    CompiledObj('UnitsRoster.cpp', _YU),
    CompiledObj('SimData.cpp', _YU),
    Built(_STDAFX),
    CompiledObj('Units.cpp', _YU),
    Placeholder(3),
    # import directory = load order: Kernel, KERNEL32, ADVAPI32, MessageNet, FileManager,
    # MSVCP71, MSVCR71
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(PSDKLIB, 'AdvAPI32.Lib')),
    Lib(os.path.join(IMPLIB, 'MessageNet.lib')),
    Lib(os.path.join(IMPLIB, 'FileManager.lib')),
    Lib(os.path.join(IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# ---------------------------------------------------------------- post-link
# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x42AE9944


def POST(data):
    """Write the original timestamp (file header, export directory); for a private snapshot,
    rewrite its root in the one __FILE__ string back to the original build path."""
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
    if os.path.normcase(SRC_ROOT) != os.path.normcase(r'E:\SH3\src'):
        # private snapshot: cl wrote its root (lowercased) into SimExternalData.h's __FILE__
        assert len(SRC_ROOT) == len(BUILD_PATH), SRC_ROOT
        tail = b'\\silenthunter_root\\'
        old = SRC_ROOT.lower().encode() + tail
        assert data.count(old) == 1, 'expected one __FILE__ string under %s' % SRC_ROOT
        i = data.find(old)
        data[i:i + len(old)] = BUILD_PATH.encode() + tail
    return bytes(data)
