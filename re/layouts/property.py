"""Whole-file rebuild of property.dll from source (see docs/property.md).

Like layouts/missionengine.py: no blobs.  property.obj is compiled from
silenthunter3/src/property/property.cpp with the project's build.json; everything
else comes from libraries:
  * Kernel.lib               (build/implib: import library with the original hints)
  * msvcrt.lib, oldnames.lib (VC7.1 CRT: DLL startup incl. the default DllMain that calls
                              DisableThreadLibraryCalls, _purecall, MSVCR71.dll imports)
  * kernel32.lib             (VC7.1)
The exports come from __declspec(dllexport) in the object (no .def file).  The
original link folded identical functions (/OPT:ICF: the 13 destructors, several
operator= and vector deleting destructors).

Usage: python re/tools/relink.py re/layouts/property.py
Environment: RELINK_BUILD (build directory; default E:\\SH3\\build\\relink\\property,
tools/header_guard.py sets a private one).
Tested by re/tests/test_relink_property.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402
import mkimplib  # noqa: E402

IMAGE = r'E:\SH3\GWX\property.dll'           # identical in GWX, Steam and the patch kit
BUILD = os.environ.get('RELINK_BUILD') or r'E:\SH3\build\relink\property'   # header_guard sets a private dir
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\property'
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


class KernelLib(Lib):
    """build/implib/Kernel.lib with the hints property.dll itself recorded.  property.dll (2004-08)
    was linked against an older Kernel.lib: Kernel.dll (2005-02) has one more export name sorting
    between ?Message@sVirtual (hint 460 in both) and ?SweepSubObjects@sAutoList, so the shared
    import library gives ?SweepSubObjects@sAutoList and ?bindlist@sRuntimeInstance hints one too
    high (557/598 for the original's 556/597; docs/property.md).  Short-import members carry no
    comp.id, so the Rich header is unchanged (as messagenet.py's SHLWAPI hint)."""

    def __init__(self):
        Lib.__init__(self, None)

    def build(self, img, outdir):
        out = os.path.join(outdir, 'Kernel.lib')
        hints = mkimplib.collect_hints((IMAGE,), 'Kernel.dll')
        patched, wanted = mkimplib.patch_hints(os.path.join(IMPLIB, 'Kernel.lib'), out, hints)
        if patched != wanted:
            raise SystemExit('Kernel.lib: %d/%d hints' % (patched, wanted))
        return out


PIECES = [
    CompiledObj(os.path.join(PROJECT, 'property.cpp')),
    CompiledObj(os.path.join(PROJECT, 'Placeholder.cpp')),   # Rich header only, see the file
    # import directory = load order: Kernel.dll, MSVCR71.dll, KERNEL32.dll
    KernelLib(),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

# ---------------------------------------------------------------- post-link
# link.exe writes the current time into the file header and the export directory.
TIMESTAMP = 0x4120C3BC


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
