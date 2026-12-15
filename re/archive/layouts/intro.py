"""Whole-file rebuild of Intro.dll from source (see re/docs/intro.md).

Three objects in the original's order: Intro.obj (DllMain, PlayIntro), Windowless_pch.obj (the object of
the precompiled header: atlconv.h's code-page helpers and atlcore.h's CComCriticalSection members) and
Windowless.obj (the movie player, the DirectX 9 SDK sample VMR9\\Windowless cut down).  Both TUs are /Yu
users of Windowless_pch.h; build.json: /O2 /MT /GS /EHsc, _MBCS.  Libraries: the DirectX SDK's
strmiids.lib (the DirectShow GUIDs), atls.lib (ATL 7.1's CAtlBaseModule and its initializer), the static
CRT (libcmt.lib), kernel32 / user32 / gdi32 / ole32 and oldnames.lib.  No blob: every byte is compiled
source or library code.

Residue (relink.py prints the count): the libcmt members come in another order than in the original from
0x10002a71 on (_mbslwr / _vsnprintf, then fpinit / crt0dat / mlock in front of __chkstk there), which
moves every later CRT function and the .rdata / .data / .reloc behind them; AtlW2AHelper and OnPaint are
swapped (0x100015b0 / 0x100015f0: the release point of the PCH inlines); the original's never-referenced
.data dword 1 at 0x1000f044 is not reproduced; link's TimeDateStamp and the Rich header (POST writes the
timestamp only).  The code of every function of Intro.obj / Windowless.obj / Windowless_pch.obj is the
original's (sh3match MATCH; re/docs/intro.md "Checks").

Usage: python re/tools/relink.py re/layouts/intro.py
The functional build is build_dll.py intro (dll_recipes.py: the same objects and libraries).
"""
import json
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402
import toolpaths  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\Intro.dll'
PROJECT = os.path.join(toolpaths.SRC, 'silenthunter_root', 'silenthunter3', 'src', 'Intro')
VC7LIB = toolpaths.VC7LIB
PSDK_LIB = os.path.join(toolpaths.PSDK, 'Lib')
DXSDK_LIB = os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Lib')


class CompiledObj(Obj):
    """A translation unit compiled from source at link time (same compiler call as sh3match; a /Yu user
    gets its precompiled header built by sh3match's compile)."""

    def __init__(self, cpp):
        self.cpp = cpp
        Obj.__init__(self, None)

    def build(self, img, outdir):
        cfg = json.load(open(os.path.join(PROJECT, 'build.json')))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, PROJECT, cfg, out)
        return out


class PchObj(Obj):
    """The /Yc object of Windowless_pch.h (Windowless_pch.cpp compiled /YcWindowless_pch.h, as build_dll.py
    does), not sh3match's plain compile of the same source."""

    def build(self, img, outdir):
        cfg = dict(json.load(open(os.path.join(PROJECT, 'build.json'))))
        work = sh3match.make_workdir('intro_pch')
        try:
            cfg['flags'] = cfg.get('flags', '') + ' /YcWindowless_pch.h /Fp' + os.path.join(work, 'yc.pch')
            cfg.pop('pch', None)
            out = os.path.join(outdir, 'Windowless_pch.obj')
            sh3match.compile_tu(os.path.join(PROJECT, 'Windowless_pch.cpp'), PROJECT, cfg, out, work)
        finally:
            shutil.rmtree(work, ignore_errors=True)
        return out


PIECES = [
    CompiledObj(os.path.join(PROJECT, 'Intro.cpp')),
    PchObj(None),
    CompiledObj(os.path.join(PROJECT, 'Windowless.cpp')),
    Lib(os.path.join(DXSDK_LIB, 'strmiids.lib')),
    Lib(toolpaths.ATLS_LIB),
    Lib(os.path.join(VC7LIB, 'libcmt.lib')),
    Lib(os.path.join(VC7LIB, 'kernel32.lib')),
    Lib(os.path.join(PSDK_LIB, 'User32.Lib')),
    Lib(os.path.join(PSDK_LIB, 'Gdi32.Lib')),
    Lib(os.path.join(PSDK_LIB, 'Ole32.Lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

TIMESTAMP = 0x41F8E704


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
