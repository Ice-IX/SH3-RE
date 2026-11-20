"""Whole-file rebuild of Sound.act from source (docs/sound.md, "Fourth pass"): the FROM-SOURCE link.

re/layouts/sound.py is the HYBRID relink (the original bytes + the sh3match MATCH functions spliced
in).  This layout compiles every game TU of silenthunter3/src/Sound as written (DIFF and STUB
functions included) and links the objects with the import libraries and the VC7.1 CRT, as
layouts/camerabehavior_src.py does.  The residue measures how much is not reconstructed.

Objects (link order = alphabetical, the game TUs of docs/sound.md):
  * the 10 game TUs, Mp3Stream.cpp ... SysMain.cpp;
  * Placeholder.cpp (FITTED): dead callers of the 7 phantom imports (Rich Import0 141 = 134 + 7);
  * SND_TAIL (blob, FITTED library code of original bytes): the code linked after the game TUs,
    0x10008ef0-0x1000e804 with its .rdata 0x1001f1a0-0x10024848, .data 0x1002b460-0x1002b734 and
    .bss 0x10033018-0x100462ac: the DirectX SDK sample's wave reader (WaveOpenFile ..., mmio) and
    mpglib (decode_header, InitMP3, ExitMP3, the layer 3 decoder).  Third-party code, never to be
    reconstructed; the game TUs call it by the names `defines` gives (FITTED, C linkage);
  * SND_POOL (blob, FITTED): the merged floating-point constant pool 0x100248f8-0x10024a38 the
    library blobs refer to (the game objects bring their own __real constants).
Libraries in import descriptor order (layouts/sound.py IMPORT_LIBS): Kernel, dsound, WinMM,
property, kernel32, User32, Ole32, [SND_VORBIS], Utils, msvcrt, [SND_OGG], oldnames.  SND_VORBIS
(the VC6-built Ogg Vorbis/EAX code) and SND_OGG (libogg's bitwise.c) are the hybrid's library
blobs of original bytes (third-party, never reconstructed); here SND_VORBIS also defines the
vorbisfile entry points SoundFile.cpp calls (ov_open_callbacks, ov_info and ov_pcm_total are
attested by sound.md's analysis; ov_clear, ov_raw_seek and ov_read are FITTED names).
The export directory's module name ("Sound.act") comes from a .def with no EXPORTS.

Usage: python re/tools/relink.py re/layouts/sound_src.py
Environment: SOUND_PROJECT (source directory; default layouts/sound.py's SRC, the live tree).
Importing this module imports layouts/sound.py, so its CB_SPLICE is read too.
Tested by re/tests/test_relink_sound_src.py.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
from relink import Lib  # noqa: E402
import cameramanager as cm  # noqa: E402  (CompiledObj)
import sound  # noqa: E402  (IMAGE, IMPORT_LIBS, CRT_NAMES, PULL)
from cb_actblob import ActBlob, BlobLib  # noqa: E402

IMAGE = sound.IMAGE
SRC = os.environ.get('SOUND_PROJECT') or sound.SRC

TUS = ['Mp3Stream.cpp', 'Playlist.cpp', 'SdPlaylist.cpp', 'SMicrophone.cpp', 'Sound.cpp', 'SoundFile.cpp',
       'SoundList.cpp', 'SoundMgr.cpp', 'SSource.cpp', 'SysMain.cpp', 'Placeholder.cpp']

IMPORT_LIBS = sound.IMPORT_LIBS
CRT = dict(sound.CRT_NAMES)

# FITTED library blobs of original bytes (see the module docstring)
TAIL = ActBlob(IMAGE, 'SND_TAIL', [
    ('.text', 0x10008ef0, 0x1000e804, 16),
    ('.rdata', 0x1001f1a0, 0x10024848, 8),
    ('.data', 0x1002b460, 0x1002b734, 8),
    ('.bss', 0x10033018, 0x100462ac, 8),
], [(0x10008ef0, 0x1000e804)], IMPORT_LIBS, CRT, exports=False,
    defines={0x10008ef0: '_WaveOpenFile', 0x100090a0: '_WaveStartDataRead', 0x100090e0: '_WaveReadFile',
             0x100091b0: '_WaveCloseReadFile', 0x100091f0: '_decode_header', 0x1000a0b0: '?InitMP3@mpstr@@QAEXXZ',
             0x1000a140: '?ExitMP3@mpstr@@QAEXXZ', 0x1000a150: '?DecodeMP3@mpstr@@QAEHPAEHPAMHPAH@Z'})
POOL = ActBlob(IMAGE, 'SND_POOL', [('.rdata', 0x100248f8, 0x10024a38, 8)], [], IMPORT_LIBS, CRT, exports=False,
               defines={0x10024a24: '_GUID_NULL'})     # dxguid/uuid GUID_NULL, merged into the pool
VORBIS = ActBlob(IMAGE, 'SND_VORBIS', [
    ('.text', 0x1000e910, 0x1001d560, 16),
    ('.data', 0x1002b734, 0x10032450, 4),
    ('.bss', 0x100462ac, 0x100462b0, 4),
], [(0x1000e910, 0x1001d560)], IMPORT_LIBS, CRT, exports=False, comp_id=(10, 8966), feat=None,
    defines={0x1000e910: '_ov_clear', 0x1000ea10: '_ov_open_callbacks', 0x1000f5b0: '_ov_pcm_total',
             0x1000f620: '_ov_raw_seek', 0x1000fc40: '_ov_info', 0x1000fc80: '_ov_read'})
OGG = ActBlob(IMAGE, 'SND_OGG', [
    ('.text', 0x1001da90, 0x1001de20, 16),
    ('.data', 0x10032450, 0x100324d8, 4),
], [(0x1001da90, 0x1001de20)], IMPORT_LIBS, CRT, exports=False, comp_id=(10, 8966), feat=None)
TAIL.peers = [POOL, VORBIS, OGG]
POOL.peers = [TAIL, VORBIS, OGG]
VORBIS.peers = [POOL, OGG, TAIL]
OGG.peers = [POOL, VORBIS, TAIL]


class DefFile(object):
    """Writes the .def (module name only) into the output directory; not a link input."""
    path = None

    def build(self, img, outdir):
        DefFile.path = os.path.join(outdir, 'Sound_src.def')
        with open(DefFile.path, 'w') as f:
            f.write('LIBRARY "Sound.act"\n')
        return None


_DEF = DefFile()
OBJS = [cm.CompiledObj(os.path.join(SRC, f)) for f in TUS]
PIECES = OBJS + [TAIL, POOL] + IMPORT_LIBS[:7] + [BlobLib(VORBIS)] + IMPORT_LIBS[7:] + [
    BlobLib(OGG), Lib(os.path.join(sound.VC7LIB, 'oldnames.lib'))]

_first = PIECES[0]
_first_build = _first.build


def _build_first(img, outdir, _b=_first_build):
    _DEF.build(img, outdir)
    return _b(img, outdir)


_first.build = _build_first


class _Flags(list):
    def __iter__(self):
        base = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
                '/OPT:REF', '/BASE:0x10000000']
        if DefFile.path is None:
            raise RuntimeError('DefFile not built')
        return iter(base + ['/DEF:' + DefFile.path])


LINK_FLAGS = _Flags()

_orig = open(IMAGE, 'rb').read()
_lf = struct.unpack_from('<I', _orig, 0x3c)[0]
TIMESTAMP = struct.unpack_from('<I', _orig, _lf + 8)[0]


def POST(data):
    """Timestamps (file header, export directory) as in the original; the Rich header is the link's own."""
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
