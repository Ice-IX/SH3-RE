"""Whole-file rebuild of FileManager.dll from source (see docs/filemanager.md).

Objects (compiled from silenthunter3/src/FileManager with its build.json, no PCH: first
Placeholder.cpp for the Rich header's 14th C++ object (dead code only, fitted to the ICF
survivors), then the ten TUs in the address order of TU_MAP.md), then the import libraries and the VC7.1 CRT in the order that reproduces the import
directory Kernel, KERNEL32, USER32, MSVCP71, MSVCR71 (USER32 from the PSDK 2003 lib, its
descriptor members restamped 93/2067 as in the original's Rich header, the wsprintfA hint set
to the original's 0x2d6).  Exports come from
__declspec(dllexport) (no .def file).  Not byte-identical yet: see docs/filemanager.md.

Usage: python re/tools/relink.py re/layouts/filemanager.py
Tested by re/tests/test_relink_filemanager.py.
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
from arlib import members  # noqa: E402
from mkimplib import patch_hints  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\FileManager.dll'   # Steam original (the GWX copy is patched)
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\FileManager'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
IMPLIB = r'E:\SH3\build\implib'
PSDKLIB = r'E:\tools\psdk2003\common\Lib'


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


class User32Lib(Lib):
    """PSDK 2003 User32.Lib with its import-descriptor members stamped 93/2067 (Implib of an
    older SDK).  The original's Rich header has 93/2067 x2 (one import library's descriptor and
    null thunk) next to 93/2179 x2 (kernel32.lib, 2179 in every other SH3 DLL)."""

    COMP_ID = (93 << 16) | 2067

    def __init__(self):
        Lib.__init__(self, os.path.join(PSDKLIB, 'User32.Lib'))

    def build(self, img, outdir):
        lib = os.path.join(outdir, 'USER32.lib')
        shutil.copyfile(self.path, lib)
        # the original's (older) import library has hint 0x2d6 for wsprintfA, the PSDK one 0x2d5
        assert patch_hints(lib, lib, {'wsprintfA': 0x2d6}) == (1, 1)
        data = bytearray(open(lib, 'rb').read())
        for m in members(lib):
            if m.name in ('/', '//') or m.is_short_import:
                continue
            base = m.offset + 60
            i = data.find(b'@comp.id', base, base + len(m.data))
            if i >= 0:
                struct.pack_into('<I', data, i + 8, self.COMP_ID)
        open(lib, 'wb').write(data)
        return lib


# Placeholder.cpp first: the Rich header's 14th C++ object; its dead COMDATs are fitted to the
# original's /OPT:ICF survivors and .reloc VirtualSize (see the file, docs/filemanager.md)
TUS = ['Placeholder.cpp',
       'BigFile.cpp', 'CfgCrypt.cpp', 'FileManager.cpp', 'fmutil.cpp', 'FolderManager.cpp',
       'IniFile.cpp', 'Archive.cpp', 'LocalProto.cpp', 'StdFile.cpp', 'UserPath.cpp']

PIECES = [CompiledObj(os.path.join(PROJECT, f)) for f in TUS] + [
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    User32Lib(),
    Lib(os.path.join(IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x42AE9924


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
