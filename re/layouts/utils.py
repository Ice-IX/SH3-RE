"""Whole-file rebuild of Utils.dll from source (see docs/utils.md).

Every input is compiled source (TUS below in link order, plus Utils.rc through rc.exe and
cvtres) or a library.

Usage: python re/tools/relink.py re/layouts/utils.py
Tested by re/tests/test_relink_utils.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib, Obj  # noqa: E402
import sh3match  # noqa: E402

IMAGE = r'E:\SH3\GWX\Utils.dll'          # identical in GWX and the Steam install
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Utils'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
IMPLIB = r'E:\SH3\build\implib'
PSDK = r'E:\tools\psdk2003\common\Lib'

# Translation units in address (= link) order.  Names are not attested: Utils.dll
# contains no __FILE__ strings.
TUS = ['Placeholder3.cpp',                   # no code in the image; FITTED dead COMDAT for the ICF sort
                                             # (first object: ut_icfplace.py, docs/utils.md)
       'DatStream.cpp',
       'RuntimeCtl.cpp',                      # no code in the image: all of it discarded by /OPT:REF
       'Utils.cpp', 'GameplaySettings.cpp',
       'InitManager.cpp',                     # 0x10001a50-0x10002799 IInit/IManagerInit (std::multimap)
       'ObjectUtils.cpp',                     # 0x100027a0-0x10002c37 utl object helpers
       'Language.cpp',                        # 0x10002c40-0x10002f63 languages, IEngLoader, local variables
       'MiniDumper.cpp',                      # 0x10002fe0-0x10003892 MiniDumper (dialog: Utils.rc)
       'CString.cpp',
       'Geometry.cpp',                        # 0x10003e40-0x100055b0 collision/geometry (utl::Intersect*)
       'ObjectLibrary.cpp',                   # 0x100055b0-0x100063c0 object libraries (std::map)
       'TimeCompr.cpp',                       # 0x100063d0-0x10006c30 time compression
       'Log.cpp',
       'VarSet.cpp',                          # 0x10006c70-0x100079c4 variable sets (std::map<std::string, float>)
       # Rich header: 19 C++ objects, 13 TUs with code + 3 CRT objects -> 3 code-less TUs:
       # RuntimeCtl.cpp (above: its position and contents follow from the import load order,
       # the Rich import count and the ICF survivors, docs/utils.md "The discarded early
       # object"), the PCH object and one unknown one (Placeholder3.cpp, first above: its
       # position and contents are a fit to the ICF survivors, not evidence).
       'StdAfx.cpp',
       ]
MISSING = []


# Precompiled header: StdAfx.cpp is compiled with /YcStdAfx.h (it creates the .pch and is one
# of the Rich header's code-less objects); the TUs listed here use it with /YuStdAfx.h.
PCH_USERS = {'InitManager.cpp', 'TimeCompr.cpp'}
STDAFX = 'StdAfx.cpp'
_PCH_BUILT = set()      # output directories whose StdAfx.obj/Utils.pch were built by this run


class CompiledObj(Obj):
    """A TU compiled at link time with the project's build.json; StdAfx.cpp is compiled /Yc
    once per outdir (the first PCH user triggers it), the PCH_USERS with /Yu."""

    def __init__(self, cpp):
        self.cpp = cpp
        Obj.__init__(self, None)

    def build(self, img, outdir):
        proj = os.path.dirname(self.cpp)
        cfg = dict(json.load(open(os.path.join(proj, 'build.json'))))
        name = os.path.basename(self.cpp)
        pch = os.path.join(outdir, 'Utils.pch')
        if name == STDAFX:
            cfg['flags'] += ' /YcStdAfx.h /Fp' + pch
        elif name in PCH_USERS:
            if outdir not in _PCH_BUILT:
                CompiledObj(os.path.join(proj, STDAFX)).build(img, outdir)
            cfg['flags'] += ' /YuStdAfx.h /Fp' + pch
        out = os.path.join(outdir, os.path.splitext(name)[0] + '.obj')
        if name == STDAFX and outdir in _PCH_BUILT:
            return out
        sh3match.compile_tu(self.cpp, proj, cfg, out)
        if name == STDAFX:
            _PCH_BUILT.add(outdir)      # rebuilt every run: a stale .pch hides StdAfx.h edits
        return out


RC = r'E:\tools\psdk2003\x86\Bin\RC.Exe'
# The only cvtres at hand is 7.10.2240; the original's is 7.10.3052 (Rich header 94/3052), so
# the object's @comp.id is patched (the resource bytes do not depend on the build).
CVTRES = r'E:\tools\psdk2003\bin\win64\cvtres.exe'
CVTRES_COMP_ID = (94 << 16) | 3052


class ResObj(Obj):
    """Utils.rc -> rc.exe -> .res -> cvtres -> .obj"""
    def __init__(self, rc):
        self.rc = rc
        Obj.__init__(self, None)

    def build(self, img, outdir):
        import subprocess
        from coff import CoffObject
        proj = os.path.dirname(self.rc)
        base = os.path.join(outdir, os.path.splitext(os.path.basename(self.rc))[0])
        env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES))
        for cmd in ([RC, '/l', '0x409', '/d', 'NDEBUG', '/fo', base + '.res', os.path.basename(self.rc)],
                    [CVTRES, '/nologo', '/machine:ix86', '/out:' + base + '_res.obj', base + '.res']):
            r = subprocess.run(cmd, cwd=proj, env=env, capture_output=True, text=True)
            if r.returncode:
                raise SystemExit(r.stdout + r.stderr)
        data = bytearray(open(base + '_res.obj', 'rb').read())
        obj = CoffObject.load(base + '_res.obj')
        symtab = struct.unpack_from('<I', data, 8)[0]
        for i, sym in obj.symbol_by_index.items():
            if sym.name == '@comp.id':
                struct.pack_into('<I', data, symtab + 18 * i + 8, CVTRES_COMP_ID)
        open(base + '_res.obj', 'wb').write(data)
        return base + '_res.obj'


# Import directory order of the original: Kernel, KERNEL32, USER32, MessageNet,
# FileManager, MSVCP71, MSVCR71 (load order; see docs/link710-search-order.md).
PIECES = [CompiledObj(os.path.join(PROJECT, f)) for f in TUS] + [ResObj(os.path.join(PROJECT, 'Utils.rc'))] + [
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(IMPLIB, 'user32.lib')),
    Lib(os.path.join(IMPLIB, 'MessageNet.lib')),
    Lib(os.path.join(IMPLIB, 'FileManager.lib')),
    Lib(os.path.join(IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
              '/OPT:REF', '/BASE:0x10000000']

TIMESTAMP = 0x42AE9933


# Rich header: the original's kernel32 import library was built by 7.10.2067 (93/2067 x2, as
# for sh3.exe, docs/sh3exe-link.md); every kernel32.lib at hand is 7.10.2179.  The two
# kernel32 records are re-labelled and link's checksum is recomputed (layouts/sh3exe.py).
RICH_RELABEL = [((93, 2179), (93, 2067), 2)]
RICH_RESERVED = 13          # PE header at 0x100 (11 entries written, 13 slots)


def _rol(v, n):
    n &= 31
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF


def rich_entries(data):
    """Decode the linked image's Rich header into [(prod, build, count)]."""
    end = bytes(data).find(b'Rich', 0x80)
    key = struct.unpack_from('<I', data, end + 4)[0]
    out = []
    for o in range(0x90, end, 8):
        a, n = struct.unpack_from('<II', data, o)
        out.append(((a ^ key) >> 16, (a ^ key) & 0xFFFF, n ^ key))
    return out


def rich_header(dos, entries, reserved):
    """Encode a Rich header for the DOS stub `dos` and the entries, padded to `reserved` slots."""
    key = 0x80
    for i in range(0x80):
        if not 0x3c <= i < 0x40:
            key = (key + _rol(dos[i], i)) & 0xFFFFFFFF
    for prod, build, count in entries:
        key = (key + _rol((prod << 16) | build, count)) & 0xFFFFFFFF
    out = struct.pack('<4I', 0x536E6144 ^ key, key, key, key)
    for prod, build, count in entries:
        out += struct.pack('<II', ((prod << 16) | build) ^ key, count ^ key)
    out += b'Rich' + struct.pack('<I', key)
    return out + b'\0' * (8 * (reserved - len(entries)))


def fix_rich(data):
    """Rewrite link's Rich header as the original's: RICH_RELABEL applied, cvtres's record moved
    after link's export record, the PE header moved to follow the new header."""
    entries = rich_entries(data)
    for (old, new, n) in RICH_RELABEL:
        for i, (p, b, c) in enumerate(entries):
            if (p, b) == old and c >= n:
                entries[i] = (p, b, c - n)
                entries.insert(i, (new[0], new[1], n))
                break
    entries = [e for e in entries if e[2]]
    # The original lists cvtres (94) after link's own export record (92): link ran cvtres
    # itself on a .res input, which adds the resource object after the .exp object.
    cv = [e for e in entries if e[0] == 94]
    entries = [e for e in entries if e[0] != 94] + cv
    if entries[-2:-1] and entries[-2][0] == 90:
        entries[-2], entries[-1] = entries[-1], entries[-2]
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, lfanew + 6)
    pe_hdr = bytes(data[lfanew:lfanew + 24 + opt + 40 * nsec])
    size_of_headers = struct.unpack_from('<I', data, lfanew + 24 + 60)[0]
    stub = bytes(data[:0x80]) + rich_header(data[:0x80], entries, max(RICH_RESERVED, len(entries)))
    hdr = bytearray(stub + pe_hdr)
    struct.pack_into('<I', hdr, 0x3c, len(stub))
    data[:size_of_headers] = bytes(hdr) + b'\0' * (size_of_headers - len(hdr))
    return data


def POST(data):
    """fix_rich, then the original timestamp in the file header and the export directory."""
    data = fix_rich(bytearray(data))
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
