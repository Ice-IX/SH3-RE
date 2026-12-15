"""Relink harness for Sound.act (docs/sound.md).

First pass, as layouts/camerabehavior.py, but with three blobs (tools/cb_actblob.py):
  * SND_GAME   the game objects (Sound.cpp, SSource.cpp, SoundFile.cpp, SoundList.cpp,
               SMicrophone.cpp, Playlist.cpp, SdPlaylist.cpp, ...): command-line object;
  * SND_VORBIS the VC6-built Ogg Vorbis / EAX library code (Rich 10/8966 x21): a library member,
               loaded after the first search round (its code follows the import thunk run);
  * SND_OGG    libogg's bitwise.c (oggpack_*), loaded after the CRT startup members.
The third-party code is never reconstructed: it stays a blob (docs/kernel.md recipe).
Libraries: Kernel.lib (build/implib), dsound.lib (DirectX SDK 2003), WinMM/User32/Ole32 (PSDK
2003), property.lib/Utils.lib (tools/mkimplib.py, hints from the image), msvcrt.lib, kernel32.lib.

The sh3match MATCH functions of the reconstructed game TUs are spliced into SND_GAME (see the
end of the file); layouts/sound_src.py is the from-source link.

Usage: python re/tools/relink.py re/layouts/sound.py
Environment: CB_SPLICE=0 disables the function splice (game blob only).
Tested by re/tests/test_relink_sound.py.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib  # noqa: E402
from cb_actblob import ActBlob, BlobLib, HintImpLib, BlobFlags, make_post  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\Sound.act'          # == the GWX copy
IMPLIB = r'E:\SH3\build\implib'
VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
PSDK = r'E:\tools\psdk2003\common\Lib'

IMPORT_LIBS = [
    Lib(os.path.join(IMPLIB, 'Kernel.lib')),
    Lib(r'E:\tools\dxsdk_2003\Lib\dsound.lib'),
    Lib(os.path.join(PSDK, 'WinMM.Lib')),
    HintImpLib(r'E:\SH3\vanilla\steam\property.dll', 'property.dll', IMAGE),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    Lib(os.path.join(PSDK, 'User32.Lib')),
    Lib(os.path.join(PSDK, 'Ole32.Lib')),
    HintImpLib(r'E:\SH3\GWX\Utils.dll', 'Utils.dll', IMAGE),
    Lib(os.path.join(VC7LIB, 'msvcrt.lib')),
]

CRT_NAMES = {
    0x1001d5a6: '_atexit',
    0x1001d5b8: '__ftol2',
    0x1001d640: '__chkstk',
    0x1001d840: '__alldiv',
    0x1001d940: '__allshl',
}

PULL = json.load(open(os.path.join(HERE, 'sound_pull.json')))   # tools/iatfit.py --hint-name
# Rich Import0 141 = 134 imports + 7 phantoms.  tools/cb_phsearch.py's best split (17 model
# mismatches, not exact): 3 KERNEL32 (after GlobalFree), 2 MSVCR71 (after qsort), 2 WINMM (after
# mmioGetInfo).  Names FITTED.
PHANTOMS = [('__imp__GetModuleHandleA@4', ('KERNEL32.dll', 'GlobalFree')),
            ('__imp__GetProcAddress@8', ('KERNEL32.dll', 'GlobalFree')),
            ('__imp__LoadLibraryA@4', ('KERNEL32.dll', 'GlobalFree')),
            '__imp__strlen', '__imp__strcmp',     # (qsort is the Vorbis member's: appended instead)
            ('__imp__mmioClose@8', ('WINMM.dll', 'mmioGetInfo')), ('__imp__mmioOpenA@12', ('WINMM.dll', 'mmioGetInfo'))]

GAME = ActBlob(IMAGE, 'SND_GAME', [
    ('.text', 0x10001000, 0x1000e804, 16),
    ('.text$yc', 0x1001de20, 0x1001df60, 16),
    ('.text$yd', 0x1001df60, 0x1001dffb, 16),
    ('.rdata', 0x1001e240, 0x10024a38, 8),       # after the IAT; incl. the shared constant pool
    ('.CRT$XCU', 0x10027004, 0x10027028, 4),
    ('.data', 0x10027040, 0x1002b734, 8),
    ('.bss', 0x100324d8, 0x100462ac, 8),
], [(0x10001000, 0x1000e804), (0x1001de20, 0x1001dffb)], IMPORT_LIBS, CRT_NAMES,
    ref_order=PULL, extra_refs=['__fltused'], crt_order='address', crt_start=0x1001d56c,
    defines={0x10008ed0: '_DllMain@12'}, phantoms=PHANTOMS,
    discarded_relocs=211)                      # .reloc VirtualSize (FITTED count, see camerabehavior.py)       # Sound.cpp's own DllMain (no DisableThreadLibraryCalls)
VORBIS = ActBlob(IMAGE, 'SND_VORBIS', [
    ('.text', 0x1000e910, 0x1001d560, 16),
    ('.data', 0x1002b734, 0x10032450, 4),
    ('.bss', 0x100462ac, 0x100462b0, 4),
], [(0x1000e910, 0x1001d560)], IMPORT_LIBS, CRT_NAMES, exports=False, comp_id=(10, 8966), feat=None,
    ref_order=PULL, crt_order='address', crt_start=0x1001d56c)
OGG = ActBlob(IMAGE, 'SND_OGG', [
    ('.text', 0x1001da90, 0x1001de20, 16),
    ('.data', 0x10032450, 0x100324d8, 4),
], [(0x1001da90, 0x1001de20)], IMPORT_LIBS, CRT_NAMES, exports=False, comp_id=(10, 8966), feat=None,
    ref_order=PULL, crt_order='address', crt_start=0x1001d56c)
GAME.peers = [VORBIS, OGG]
VORBIS.peers = [GAME, OGG]
OGG.peers = [GAME, VORBIS]

PIECES = [GAME] + IMPORT_LIBS[:7] + [BlobLib(VORBIS)] + IMPORT_LIBS[7:] + [BlobLib(OGG),
                                                                          Lib(os.path.join(VC7LIB, 'oldnames.lib'))]
# function splice (CB_SPLICE=0 disables): the sh3match MATCH functions of reconstructed game TUs
# replace their blob bytes, with the compiled objects' relocations (tools/cb_actblob.py)
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Sound'
if os.environ.get('CB_SPLICE', '1') != '0':
    GAME.splice_tus('sound', sorted(os.path.join(SRC, f) for f in os.listdir(SRC) if f.endswith('.cpp')))
LINK_FLAGS = BlobFlags(GAME)
POST = make_post(IMAGE)
