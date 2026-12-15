"""Whole-file rebuild of DrawLib.dll from source (see docs/drawlib.md).

Objects (compiled from silenthunter3/src/DrawLib with its build.json, in this order):
DrawingBase.obj, DrawingLayer.obj, DrawingObjects.obj, Placeholder.obj; then
Kernel.lib (build/implib), kernel32.lib and the VC7.1 CRT.  The DLL has no DllMain
of its own: the CRT's default one (msvcrt.lib dllmain.obj) calls
DisableThreadLibraryCalls.  Exports come from __declspec(dllexport).

Usage: python re/tools/relink.py re/layouts/drawlib.py
Tested by re/tests/test_relink_drawlib.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\GWX\DrawLib.dll'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\DrawLib'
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


PIECES = [CompiledObj(os.path.join(PROJECT, f)) for f in
          ('DrawingBase.cpp', 'DrawingLayer.cpp', 'DrawingObjects.cpp', 'Placeholder.cpp')] + [
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x42AE9A03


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
