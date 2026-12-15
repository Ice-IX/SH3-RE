"""Whole-file rebuild of SH3Collisions.act from source (docs/sh3collisions.md, "Fifth pass"): no blobs.

The FROM-SOURCE link.  re/layouts/sh3collisions.py is the HYBRID relink (original bytes + the
sh3match MATCH functions spliced in); this layout compiles every TU of
silenthunter3/src/SH3Collisions and links the objects with import libraries and the VC7.1 CRT, as
layouts/envsim_src.py and camerabehavior_src.py do.  DIFF and STUB functions are compiled as written
(and the functions not written at all are missing), so the residue measures how much is not
reconstructed.

Objects (link order): the 17 game TUs in alphabetical order (the order of the runtime-class
initializers, docs/sh3collisions.md "Fourth pass"), DamageMessages.cpp last (its creators'
initializers follow TerrainCollider's; FITTED name and place), then the FITTED placeholders
(Placeholder*.cpp: dead callers of the phantom imports, see their headers; /O2 implies /Gy, so
/OPT:REF discards their functions).  They replace the hybrid's phantom fit
(sh3collisions_phantoms.json).
Libraries in import directory order: Kernel, property, KERNEL32, MessageNet, FileManager, Utils,
MSVCP71 (msvcprt.lib), MSVCR71 (msvcrt.lib), OLDNAMES (_stricmp).
The exports are the dllexport rtClass members of the TRuntime instances; a .def names the module
("SH3Collisions.act").

Usage: python re/tools/relink.py re/layouts/sh3collisions_src.py
Environment: SH3COLLISIONS_PROJECT (source directory; default layouts/sh3collisions.py's PROJECT).
Tested by re/tests/test_relink_sh3collisions_src.py.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import cameramanager as cm  # noqa: E402  (CompiledObj, LINK_FLAGS)
import sh3collisions as col  # noqa: E402  (SPLICE_TUS, LIBS, TIMESTAMP)

IMAGE = col.IMAGE
PROJECT = os.environ.get('SH3COLLISIONS_PROJECT') or col.PROJECT

PLACEHOLDERS = ['Placeholder1.cpp', 'Placeholder2.cpp', 'Placeholder3.cpp', 'Placeholder4.cpp']
GAME_TUS = sorted([t for t in col.SPLICE_TUS if t != 'DamageMessages.cpp'], key=str.lower) + ['DamageMessages.cpp']
TUS = GAME_TUS + PLACEHOLDERS


class DefFile(object):
    """Writes the .def (module name only) into the output directory; not a link input."""
    path = None

    def build(self, img, outdir):
        DefFile.path = os.path.join(outdir, 'SH3Collisions_src.def')
        with open(DefFile.path, 'w') as f:
            f.write('LIBRARY "SH3Collisions.act"\n')
        return None


_DEF = DefFile()
PIECES = [cm.CompiledObj(os.path.join(PROJECT, f)) for f in TUS] + list(col.LIBS)


class _Flags(list):
    def __iter__(self):
        if DefFile.path is None:
            raise RuntimeError('DefFile not built')
        return iter(list(cm.LINK_FLAGS) + ['/DEF:' + DefFile.path])


LINK_FLAGS = _Flags()

# the .def must exist before the link: build it with the first object
_first = PIECES[0]
_first_build = _first.build


def _build_first(img, outdir, _b=_first_build):
    _DEF.build(img, outdir)
    return _b(img, outdir)


_first.build = _build_first

TIMESTAMP = col.TIMESTAMP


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
