"""Whole-file rebuild of StateMachine.dll from source (see docs/statemachine.md).

One object, StateMachine.obj (silenthunter3/src/StateMachine, its build.json: /MT /Ob1
/EHsc), linked with the static CRT: libcmt.lib, libcpmt.lib (std::string/exceptions)
and kernel32.lib.  The DLL has no DllMain of its own and imports nothing but KERNEL32.

Usage: python re/tools/relink.py re/layouts/statemachine.py
Tested by re/tests/test_relink_statemachine.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\GWX\StateMachine.dll'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\StateMachine'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
VC71LIB = r'E:\tools\vc71\lib'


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


class Copy(Obj):
    """Another link input that is a copy of an already built object (Rich header count)."""

    def __init__(self, piece, n):
        self.piece, self.n = piece, n
        Obj.__init__(self, None)

    def build(self, img, outdir):
        import shutil
        src = os.path.join(outdir, os.path.splitext(os.path.basename(self.piece.cpp))[0] + '.obj')
        dst = os.path.join(outdir, 'Placeholder%d.obj' % self.n)
        shutil.copy(src, dst)
        return dst


_PLACEHOLDER = CompiledObj(os.path.join(PROJECT, 'Placeholder.cpp'))
PIECES = [
    CompiledObj(os.path.join(PROJECT, 'StateMachine.cpp')),
    _PLACEHOLDER, Copy(_PLACEHOLDER, 2),
    # kernel32.lib first (the project's additional dependencies come before the default
    # libraries); that reproduces the Rich header's entry order (masm, C before imports)
    Lib(os.path.join(VC7LIB, 'kernel32.lib')),
    Lib(os.path.join(VC7LIB, 'libcmt.lib')),
    Lib(os.path.join(VC71LIB, 'libcpmt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

TIMESTAMP = 0x40D160C4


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
