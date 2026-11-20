"""Whole-file rebuild of CameraBehavior.act from source (docs/camerabehavior.md, "Fifth pass"): no blobs.

The FROM-SOURCE link.  re/layouts/camerabehavior.py is the HYBRID relink (original bytes + the
sh3match MATCH functions spliced in); this layout compiles every TU of
src/camera/CameraBehavior and links the objects with import libraries and the VC7.1 CRT, as
layouts/envsim_src.py does.  DIFF functions are compiled as written, so the residue measures how
much is not reconstructed (code and emission order).

Objects (link order = alphabetical): the 20 game TUs, then Placeholder1.cpp and Placeholder2.cpp
(FITTED: the dead callers of the 5 Kernel.dll and the 1 CameraManager.act phantom imports, and the
two Rich C++ object slots the 20 TUs and the CRT's dllmain leave).  They replace the hybrid's
PHANTOMS fit (cb_actblob reference order).  /O2 implies /Gy, so /OPT:REF discards their functions.
Libraries in import descriptor order: StateMachine, Kernel, kernel32, property, CameraManager.act
(phantom only), Utils, msvcrt, oldnames (layouts/camerabehavior.py LIBS).
The export directory's module name ("CameraBehavior.act") comes from a .def with no EXPORTS (the
exports are the dllexport directives of the objects).

Usage: python re/tools/relink.py re/layouts/camerabehavior_src.py
Environment: CB_PROJECT (source directory; default the live src/camera/CameraBehavior, the
cbp/cps scratch tools point it at a copy).  Note that importing this module also imports
layouts/camerabehavior.py, so CB_COMPILED / CB_SPLICE are read too.
Tested by re/tests/test_relink_camerabehavior_src.py.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import cameramanager as cm  # noqa: E402  (CompiledObj)
import camerabehavior as cb  # noqa: E402  (TUS, EXTRA_TUS, LIBS, SRC, TIMESTAMP)

IMAGE = cb.IMAGE
SRC = os.environ.get('CB_PROJECT') or cb.SRC

TUS = sorted([t for t, lo, hi in cb.TUS] + cb.EXTRA_TUS, key=str.lower)
# Optional precompiled header (build.json "pch", cbp pass, docs/camerabehavior.md): StdAfx.cpp is
# compiled /Yc into StdAfx.obj and linked in alphabetical order among the TUs; it takes a
# Placeholder's Rich slot (only the Placeholders present in the project are linked).
_PCH = json.load(open(os.path.join(SRC, 'build.json'))).get('pch')
OBJS = sorted([t + '.cpp' for t in TUS] + ([_PCH.get('source', 'StdAfx.cpp')] if _PCH else []), key=str.lower) + \
    [f for f in ('Placeholder1.cpp', 'Placeholder2.cpp') if os.path.exists(os.path.join(SRC, f))]


class _PchObj(cm.CompiledObj):
    """The PCH's /Yc object (sh3match compiles each /Yu user after its own /Yc run)."""

    def build(self, img, outdir):
        import sh3match
        proj = os.path.dirname(self.cpp)
        cfg = dict(json.load(open(os.path.join(proj, 'build.json'))))
        cfg['flags'] += ' /Yc%s /Fp%s' % (_PCH.get('header', 'StdAfx.h'),
                                          os.path.join(outdir, 'CameraBehavior_src.pch'))
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.cpp))[0] + '.obj')
        sh3match.compile_tu(self.cpp, proj, cfg, out)
        return out


class DefFile(object):
    """Writes the .def (module name only) into the output directory; not a link input."""
    path = None

    def build(self, img, outdir):
        DefFile.path = os.path.join(outdir, 'CameraBehavior_src.def')
        with open(DefFile.path, 'w') as f:
            f.write('LIBRARY "CameraBehavior.act"\n')
        return None


_DEF = DefFile()
PIECES = [(_PchObj if _PCH and f == _PCH.get('source', 'StdAfx.cpp') else cm.CompiledObj)(os.path.join(SRC, f))
          for f in OBJS] + list(cb.LIBS)


class _Flags(list):
    def __iter__(self):
        base = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
                '/OPT:REF', '/BASE:0x10000000']
        if _PCH:
            base.append('/OPT:WIN98')   # link 7.10 drops the 4K file alignment when a /Yc object is linked (lipssync.py)
        if DefFile.path is None:
            raise RuntimeError('DefFile not built')
        return iter(base + ['/DEF:' + DefFile.path])


LINK_FLAGS = _Flags()

# the .def must exist before the link: build it with the first object
_first = PIECES[0]
_first_build = _first.build


def _build_first(img, outdir, _b=_first_build):
    _DEF.build(img, outdir)
    return _b(img, outdir)


_first.build = _build_first

TIMESTAMP = cb.TIMESTAMP


def POST(data):
    """Timestamps (file header, export directory) as in the hybrid; the Rich header is the link's own."""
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
