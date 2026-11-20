"""Whole-file rebuild of BezierWaypoint.act from source (see docs/bezierwaypoint.md).

Like layouts/property.py: no blobs.  BezierWaypoint.obj is compiled from
silenthunter3/src/BezierWaypoint/BezierWaypoint.cpp with the project's build.json
(Placeholder.cpp is the third C++ object of the Rich header); everything else comes from
libraries:
  * Kernel.lib, property.lib  (build/implib: import libraries with the original hints;
                               property.lib made by re/tools/mkimplib.py from property.dll)
  * kernel32.lib              (VC7.1)
  * msvcrt.lib, oldnames.lib  (VC7.1 CRT: DLL startup incl. the default DllMain that calls
                               DisableThreadLibraryCalls, _purecall, atexit/_onexit, SEH
                               prolog, load config / security cookie, MSVCR71.dll imports)
The exports come from __declspec(dllexport) on sBezier (no .def file).

Usage: python re/tools/relink.py re/layouts/bezierwaypoint.py
Environment: RELINK_BUILD (directory for the compiled objects; default
E:\\SH3\\build\\relink\\bezierwaypoint, tools/header_guard.py sets a private one).
Tested by re/tests/test_relink_bezierwaypoint.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\BezierWaypoint.act'   # identical to the GWX copy
BUILD = os.environ.get('RELINK_BUILD') or r'E:\SH3\build\relink\bezierwaypoint'   # header_guard sets a private dir
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\BezierWaypoint'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
IMPLIB = r'E:\SH3\build\implib'


class CompiledObj(Obj):
    """A translation unit compiled from source at link time (same compiler call as sh3match)."""

    def __init__(self, cpp):
        self.cpp = cpp
        Obj.__init__(self, None)

    def build(self, img, outdir):
        proj = os.path.dirname(self.cpp)
        cfg = json.load(open(os.path.join(proj, 'build.json')))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, proj, cfg, out)
        return out


PIECES = [
    CompiledObj(os.path.join(PROJECT, 'BezierWaypoint.cpp')),
    CompiledObj(os.path.join(PROJECT, 'Placeholder.cpp')),   # Rich header only, see the file
    # kernel32.lib first: the Rich header lists the import-library comp.ids 93/3077 before 93/2179
    # (MissionEngine.dll, with Kernel.lib before kernel32.lib, has them the other way round).  The
    # import directory is still load order - Kernel.dll, property.dll, MSVCR71.dll, KERNEL32.dll -
    # because nothing needs kernel32 until msvcrt's DllMain member is loaded.
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(os.path.join(IMPLIB, 'property.lib')),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# ---------------------------------------------------------------- post-link
# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x42AE99EB


def POST(data):
    """Write the original timestamp into the PE file header and the export directory."""
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    nsec = struct.unpack_from('<H', data, lfanew + 6)[0]
    opt = lfanew + 24
    exp_rva = struct.unpack_from('<I', data, opt + 96)[0]
    secs = opt + struct.unpack_from('<H', data, lfanew + 20)[0]
    for i in range(nsec):
        vs, va, _, raw = struct.unpack_from('<IIII', data, secs + 40 * i + 8)
        if va <= exp_rva < va + vs:
            struct.pack_into('<I', data, raw + exp_rva - va + 4, TIMESTAMP)
    return bytes(data)
