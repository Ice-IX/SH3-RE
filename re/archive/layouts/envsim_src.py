"""Whole-file rebuild of EnvSim.act from source (docs/envsim.md, "Fifth pass"): no blobs.

The FROM-SOURCE link.  re/layouts/envsim.py is the HYBRID relink (original bytes + the MATCH
functions spliced in); this layout compiles every TU of silenthunter3/src/EnvSim and links the
objects with import libraries and the VC7.1 CRT, as layouts/sh3sound.py and effectmanagers.py do.
STUB functions are compiled as written, so the residue measures how much is not reconstructed.

Objects (link order = alphabetical, the TU map of docs/envsim.md): the 19 game TUs, then
Placeholder1.cpp and Placeholder2.cpp (FITTED: the dead callers of the 63 phantom imports and the
two remaining Rich object slots; they replace the hybrid's envsim_phantoms.json fit and its
all-phantom SimData.dll stand-in).
Libraries in import directory order: Kernel, property, MessageNet, SimData (phantoms only),
FileManager, Utils, MSVCR71 (msvcrt.lib), KERNEL32.

Usage: python re/tools/relink.py re/layouts/envsim_src.py
Environment: ENVSIM_PROJECT (source directory; default layouts/envsim.py's PROJECT, the live tree).
Tested by re/tests/test_relink_envsim_src.py.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib  # noqa: E402
import cameramanager as cm  # noqa: E402  (CompiledObj, ImpLib)
import envsim  # noqa: E402  (SPLICE_TUS: every game TU)

IMAGE = envsim.IMAGE
STEAM = envsim.STEAM
PROJECT = os.environ.get('ENVSIM_PROJECT') or envsim.PROJECT

TUS = sorted(envsim.SPLICE_TUS, key=str.lower) + ['Placeholder1.cpp', 'Placeholder2.cpp', 'Placeholder3.cpp', 'Placeholder4.cpp']


class ImpLib(cm.ImpLib):
    """mkimplib import library with this image's hints."""

    def build(self, img, outdir):
        import mkimplib
        out = os.path.join(outdir, os.path.splitext(self.name)[0] + '.lib')
        if not os.path.exists(out):
            _, patched, wanted = mkimplib.build(self.dll, out, (IMAGE,), self.name)
            if patched != wanted:
                raise SystemExit('%s: %d/%d hints' % (out, patched, wanted))
        return out


PIECES = [cm.CompiledObj(os.path.join(PROJECT, f)) for f in TUS] + [
    Lib(os.path.join(cm.IMPLIB, 'Kernel.lib')),
    ImpLib(cm.PROPERTY_DLL, 'property.dll'),
    ImpLib(os.path.join(STEAM, 'MessageNet.dll'), 'MessageNet.dll'),
    Lib(os.path.join(cm.IMPLIB, 'SimData.lib')),      # phantoms only (Placeholder2.cpp)
    ImpLib(os.path.join(STEAM, 'FileManager.dll'), 'FileManager.dll'),
    ImpLib(cm.UTILS_DLL, 'Utils.dll'),
    Lib(os.path.join(cm.VC7LIB, 'msvcrt.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(cm.VC7LIB, 'oldnames.lib')),
]

LINK_FLAGS = cm.LINK_FLAGS

TIMESTAMP = envsim.TIMESTAMP


def POST(data):
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    return bytes(data)
