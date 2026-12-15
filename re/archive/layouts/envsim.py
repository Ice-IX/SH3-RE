"""EnvSim.act relink, first pass (docs/envsim.md): all game objects as verbatim blobs
(tools/es_actblob.py), the CRT, thunks, IAT, import directory and .reloc made by link 7.10.

Link model:
  * game code 0x10001000-0x10013ea0, then link's import thunks (load order) and the CRT members
    (ftol2, atonexit, crtdll, dllmain, sehprolg), then the dynamic initializers and atexit
    thunks (.text$yc/$yd) 0x10014430-0x100149ab;
  * .rdata: IAT, game .rdata 0x10015368-, loadcfg (+ safe SEH table, .rtc), import directory;
  * .data: .CRT$XCA, the game's 23 .CRT$XCU slots, .CRT$XCZ, game .data, CRT .data (security
    cookie 0x10020070), game .bss, CRT .bss.
Library order = import directory order: Kernel, property, MessageNet, FileManager, Utils,
MSVCR71 (msvcrt.lib), KERNEL32.

HYBRID relink (original bytes + spliced MATCH functions); the from-source link is envsim_src.py.

Usage: python re/tools/relink.py re/layouts/envsim.py
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib  # noqa: E402
import cameramanager as cm  # noqa: E402
import es_actblob  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\EnvSim.act'      # the GWX copy is patched (H.sie + Stiebler)
EXPORT = r'E:\SH3\re\analysis\EnvSim'
STEAM = r'E:\SH3\vanilla\steam'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\EnvSim'
# reconstructed TUs whose MATCH functions replace the blob bytes (tools/es_splice.py)
SPLICE_TUS = ['Clouds.cpp', 'DisableTransparentSorting.cpp', 'EnvColors.cpp', 'Flash.cpp', 'Float.cpp', 'Fog.cpp', 'FogDistance.cpp', 'GeneratorControl.cpp', 'GlobalWind.cpp', 'Moon.cpp', 'Rain.cpp', 'RangeFog.cpp',
              'SEnvMgr.cpp', 'ShipWake.cpp', 'ShipWakeRender.cpp', 'Sky.cpp', 'Sun.cpp', 'VisualDamage.cpp', 'VisualDamageManager.cpp']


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


LIBS = [
    Lib(os.path.join(cm.IMPLIB, 'Kernel.lib')),
    ImpLib(cm.PROPERTY_DLL, 'property.dll'),
    ImpLib(os.path.join(STEAM, 'MessageNet.dll'), 'MessageNet.dll'),
    Lib(os.path.join(cm.IMPLIB, 'SimData.lib')),      # all-phantom DLL (Rich 93/3077 x15), see below
    ImpLib(os.path.join(STEAM, 'FileManager.dll'), 'FileManager.dll'),
    ImpLib(cm.UTILS_DLL, 'Utils.dll'),
    Lib(os.path.join(cm.VC7LIB, 'msvcrt.lib')),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(cm.VC7LIB, 'oldnames.lib')),
]

CFG = {
    'image': IMAGE,
    'export_dir': EXPORT,
    'text': [('.text', 0x10001000, 0x10013ea0, 16)],
    'text_tail': [('.text$yc', 0x10014430, 0x100149ab, 16)],
    'rdata': [('.rdata', 0x10015368, 0x10019aa8, 4)],
    'xcu': [('.CRT$XCU', 0x1001d004, 0x1001d064, 4)],
    'data': [('.data', 0x1001d070, 0x10020070, 8)],
    'bss': [('.bss', 0x10020078, 0x10020458, 8)],
    'extra_objects': 22,          # Rich: 24 C++ objects (the empty objects stand for the game TUs)
    # load order: the game's MSVCR71 imports start at hint/name index 197 (floor); ftol2 and
    # atexit come before _CIasin's thunk (.text 0x100140c0, 0x10014135, 0x1001416e)
    'crt_refs': [(197, '__fltused'), (197, '__ftol2'), (197, '_atexit')],   # __fltused: dllsupp.obj (empty .text, align 16)
    # imports of the CRT members themselves (atonexit, crtdll, dllmain, sehprolg): not game refs
    'crt_imports': ['__dllonexit', '_onexit', 'free', '_initterm', 'malloc', '_adjust_fdiv',
                    '__CppXcptFilter', '_except_handler3', 'DisableThreadLibraryCalls'],
    # Rich Import0 274 = 211 imports + 63 phantoms.  Placement: tools/es_iatfit.py fit 63
    # --dll SimData.dll@197 (34 IAT slots still differ; the DLL of the all-phantom import library
    # is not attested: any import library between MessageNet and FileManager gives the two
    # extra 93/3077 records)
    'phantom_gaps': json.load(open(os.path.join(HERE, 'envsim_phantoms.json'))),
    'phantom_dll': ('SimData.dll', 197),
    # .reloc reserve: 613 DIR32 relocations of discarded COMDATs (measured; with the phantom stubs
    # in the link the ballast needs 487: link reserves two entries per stub)
    'reloc_ballast': 487,
    'match_image': 'envsim',
    'splice': [os.path.join(PROJECT, f) for f in SPLICE_TUS],
}

PIECES = es_actblob.pieces(CFG, LIBS)

LINK_FLAGS = cm.LINK_FLAGS

TIMESTAMP = 0x42AE9A52


def POST(data):
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    return bytes(data)
