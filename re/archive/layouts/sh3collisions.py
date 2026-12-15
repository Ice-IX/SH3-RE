"""SH3Collisions.act relink, first pass (docs/sh3collisions.md): all game objects as verbatim
blobs (tools/es_actblob.py), the CRT, thunks, IAT, import/export directories and .reloc made by
link 7.10.

Link model (from the original's thunks and CRT members, tools/es_actmap.py):
  * game code 0x10001000-0x10017208, then link's import thunks and the CRT members (atonexit,
    ftol2, ti_inst, crtdll, ehvecdtr, dllmain, sehprolg), then the game's .text$x EH funclets
    and dynamic initializers / atexit thunks (.text$yc/$yd) 0x100178e0-0x10018040;
  * .rdata: IAT, game .rdata 0x100193c0-, the CRT scope tables, loadcfg, type_info's RTTI
    (.rdata$r), the safe SEH table (the game's 9 funclets + _except_handler3), .rtc, the game's
    .xdata$x, import directory, hint/name table, export directory;
  * .data: .CRT$XCA, 28 .CRT$XCU slots, .CRT$XCZ/XIA/XIZ, game .data, type_info's descriptor and
    the security cookie, game .bss (the five exported rtClass objects), CRT commons.
Library order = import directory order: Kernel, property, KERNEL32, MessageNet, FileManager,
Utils, MSVCP71, MSVCR71; `_stricmp` is loaded through its OLDNAMES alias after KERNEL32's
DisableThreadLibraryCalls (the 105/2067 Rich record).

Usage: python re/tools/relink.py re/layouts/sh3collisions.py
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
from envsim import ImpLib as _EnvImpLib  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\SH3Collisions.act'   # the GWX copy is patched (H.sie V16B1)
EXPORT = r'E:\SH3\re\analysis\SH3Collisions'
STEAM = r'E:\SH3\vanilla\steam'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Collisions'
# reconstructed TUs whose MATCH functions replace the blob bytes (tools/es_splice.py)
SPLICE_TUS = ['AmmoDamageInfo.cpp', 'ColisionableObject.cpp', 'DamageEffects.cpp', 'Debris.cpp', 'Explossive.cpp',
              'ObjectRemains.cpp', 'RestrictMovement.cpp', 'ScalableParticleEffect.cpp', 'SH3CollisionEffects.cpp',
              'SH3CollisionsCommands.cpp', 'SH3ColManager.cpp', 'SH3ZonesCtrl.cpp', 'SH3ZonesProps.cpp',
              'ShipDamageState.cpp', 'SinkingEffects.cpp', 'StaticObject.cpp', 'TerrainCollider.cpp',
              'DamageMessages.cpp']     # link order: alphabetical, DamageMessages.obj last (docs/sh3collisions.md)


class ImpLib(_EnvImpLib):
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
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    ImpLib(os.path.join(STEAM, 'MessageNet.dll'), 'MessageNet.dll'),
    ImpLib(os.path.join(STEAM, 'FileManager.dll'), 'FileManager.dll'),
    ImpLib(cm.UTILS_DLL, 'Utils.dll'),
    Lib(os.path.join(cm.IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(cm.VC7LIB, 'msvcrt.lib')),
    Lib(os.path.join(cm.VC7LIB, 'oldnames.lib')),
]


def _exports():
    import pefile
    pe = pefile.PE(IMAGE)
    out = [(e.name.decode(), pe.OPTIONAL_HEADER.ImageBase + e.address) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
    pe.close()
    return out


EXPORTS = _exports()

CFG = {
    'image': IMAGE,
    'export_dir': EXPORT,
    'text': [('.text', 0x10001000, 0x10017208, 16)],
    'text_tail': [('.text$x', 0x100178e0, 0x10018040, 16)],
    'rdata': [('.rdata', 0x100193c0, 0x1001c750, 4),
              ('.xdata$x', 0x1001c878, 0x1001ccb0, 4)],
    'xcu': [('.CRT$XCU', 0x10020004, 0x10020074, 4)],
    'data': [('.data', 0x10020080, 0x10020290, 8)],
    'bss': [('.bss', 0x100202b0, 0x10020884, 8)],
    # the game's operator delete (jmp [EngFree]) also serves the CRT's type_info ??_E
    'symbols': dict([(name, va) for name, va in EXPORTS] + [('??3@YAXPAX@Z', 0x10001150)]),
    'sxdata': [0x100178e0 + 0x10 * k for k in range(9)],
    'extra_objects': 21,          # Rich: 25 C++ objects (the empty objects stand for the game TUs)
    # CRT statics in the original's .text order: dllsupp (align 16), atonexit, ftol2 before the
    # ??0exception(const&) thunk; ti_inst (type_info's vftable, referenced by the game's RTTI
    # descriptors) before _CxxThrowException's thunk
    'crt_refs': [(211, '__fltused'), (211, '_atexit'), (211, '__ftol2'), (212, '??_7type_info@@6B@')],
    'crt_symbols': {0x1001c754: '??_7type_info@@6B@'},
    'crt_imports': ['__dllonexit', '_onexit', '??1type_info@@UAE@XZ', 'free', '_initterm', 'malloc',
                    '_adjust_fdiv', '__CppXcptFilter', '_except_handler3', '?terminate@@YAXXZ',
                    'DisableThreadLibraryCalls'],
    'aliases': {'_stricmp': '__imp__stricmp'},
    # Rich Import0 313 = 232 imports + 81 phantoms.  Placement: tools/es_iatfit.py fit 81 (greedy
    # start + annealing; 84 IAT slots still differ, against 108 without phantoms).  The phantom
    # names are arbitrary unused exports of their DLL.
    'phantom_gaps': json.load(open(os.path.join(HERE, 'sh3collisions_phantoms.json'))),
    # .reloc reserve: 915 DIR32 relocations of discarded COMDATs (measured); the phantom stubs
    # count twice each (as in layouts/envsim.py).  753 with the first 11 spliced TUs; 736 since the
    # 18-TU splice (fifth pass: the spliced objects bring 17 more DIR32 relocations of their own); 722 since the gap2 pass (14 more: the vector<IExplosive*> members and compiler-generated functions now annotated)
    'reloc_ballast': 722,
    'match_image': 'sh3collisions',
    'splice': [os.path.join(PROJECT, f) for f in SPLICE_TUS],
}

PIECES = es_actblob.pieces(CFG, LIBS)

LINK_FLAGS = cm.LINK_FLAGS + ['/EXPORT:%s,DATA' % name for name, va in EXPORTS]

TIMESTAMP = 0x42AE9A2A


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
