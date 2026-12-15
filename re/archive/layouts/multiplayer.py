"""Multiplayer.act relink, first pass (docs/multiplayer.md): all game objects as verbatim blobs
(tools/es_actblob.py); the CRT, the IAT, the import directory and .reloc made by link 7.10.

Link model (tools/es_actmap.py, docs/multiplayer.md):
  * .text: game code 0x10001000-0x100461e6 (the import thunks referenced by the game's
    vtables sit inside it, 0x10010060 Kernel/property and 0x100355b8 MessageNet: the game was
    linked from libraries, the thunks were loaded between them; the blob carries them as code),
    then the Utils/MSVCR71 thunks and the CRT members (atonexit, ti_inst, ftol2, chkstk, crtdll,
    secchk, alldiv, allmul, aullshr, ehvecdtr, dllmain, sehprolg, seccinit), then a group of game
    code loaded after the CRT (0x10046884-0x1004d6e0, with the WS2_32 __WSAFDIsSet thunk; the
    "late" object, a library searched after msvcrt.lib), then the game's .text$x EH handlers and
    .text$yc/$yd 0x1004d6e0-0x1004de9a;
  * .rdata: IAT, game .rdata 0x1004e358-0x10055400, type_info's vftable (ti_inst), the CRT scope
    tables, the late object's .rdata 0x10055464-, loadcfg, type_info's RTTI, the safe SEH table
    (the game's 10 handlers + _except_handler3), .rtc, the game's .xdata$x, import directory;
  * .data: .CRT$XCA/XCAA (seccinit), the game's 16 .CRT$XCU slots, .CRT$XCZ, game .data,
    type_info's descriptor, the security cookie, game .bss, the late object's .bss (4 bytes),
    CRT commons.
Library order = import directory order: Kernel, WS2_32, property, WININET, KERNEL32, MessageNet,
FileManager, Utils, MSVCP71, MSVCR71.  Pass-2 imports (hint/name order after the CRT's
?terminate: WSAIoctl, ExitProcess, _cprintf, gmtime, rename, remove) are referenced through
weak aliases (es_actblob.LateLib), as the original's late game library referenced them.

Usage: python re/tools/relink.py re/layouts/multiplayer.py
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

IMAGE = r'E:\SH3\vanilla\steam\Multiplayer.act'   # identical to the GWX copy
EXPORT = r'E:\SH3\re\analysis\Multiplayer'
STEAM = r'E:\SH3\vanilla\steam'
PSDK = r'E:\tools\psdk2003\common\Lib'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Multiplayer'
# reconstructed TUs whose MATCH functions replace the blob bytes (tools/es_splice.py)
SPLICE_TUS = ['Client.cpp', 'FileTransfer.cpp', 'Replay.cpp', 'Pages.cpp', 'PageNetSession.cpp', 'PageModes.cpp', 'LobbyLan.cpp', 'LobbyRemote.cpp', 'Lobby.cpp', 'Master.cpp', 'SessionInfo.cpp', 'NetworkMonitor.cpp', 'NetworkTester.cpp',
              # the game-service library's .\Source objects (no /GS, its own build.json)
              r'GameService\Source\GameClient.cpp', r'GameService\Source\GameLobbyLan.cpp',
              r'GameService\Source\GameLobbyRemote.cpp', r'GameService\Source\GameServer.cpp',
              r'GameService\Source\ClientPlayerList.cpp', r'GameService\Source\ServerPlayer.cpp',
              r'GameService\Source\GSSelect.cpp', r'GameService\Source\GSNames.cpp',
              r'GameService\Source\GSService.cpp', r'GameService\Source\GSBitStream.cpp',
              r'GameService\Source\GSMessage.cpp', r'GameService\Source\GSPacker.cpp',
              r'GameService\Source\GSTrace.cpp', r'GameService\Source\GSTimer.cpp',
              r'GameService\Source\GSPlayerList.cpp', r'GameService\Source\SimpleCrypt.cpp',
              r'GameService\Source\GSByteOrder.cpp', r'GameService\Source\ClientPlayer.cpp',
              r'GameService\Source\GSItem.cpp', r'GameService\Source\GSString.cpp', r'GameService\Source\GSTimerBase.cpp',
              r'GameService\Source\GSLobbySettings.cpp', r'GameService\Source\GSResult.cpp', r'GameService\Source\GSLink.cpp', r'GameService\Source\GSLobby.cpp', r'GameService\Source\GSSession.cpp', r'GameService\Source\GSSessionList.cpp', r'GameService\Source\GSConnect.cpp', r'GameService\Source\GSLinkMsg.cpp', r'GameService\Source\GSLinkPack.cpp',
              r'GameService\Source\GSLobbyMsgs.cpp', r'GameService\Source\GSLobbyInfo.cpp',
              r'GameService\Source\GSSocket.cpp', r'GameService\Source\GSAddress.cpp', r'GameService\Source\GSRegistry.cpp',
              # the ubi.com SDK (/GS, its own build.json; ninth pass)
              r'GameServiceSDK\GSConfig.cpp', r'GameServiceSDK\GSIniFile.cpp']


class ImpLib(_EnvImpLib):
    def build(self, img, outdir):
        import mkimplib
        out = os.path.join(outdir, os.path.splitext(self.name)[0] + '.lib')
        if not os.path.exists(out):
            _, patched, wanted = mkimplib.build(self.dll, out, (IMAGE,), self.name)
            if patched != wanted:
                raise SystemExit('%s: %d/%d hints' % (out, patched, wanted))
        return out


class HintLib(Lib):
    """A system import library (PSDK) with the hints patched to this image's (WS2_32's WSAIoctl:
    the PSDK Feb 2003 library says 40, the original 39)."""

    def __init__(self, path, dll):
        Lib.__init__(self, path)
        self.src, self.dll = path, dll

    def build(self, img, outdir):
        import mkimplib
        out = os.path.join(outdir, os.path.splitext(os.path.basename(self.src))[0] + '_hints.lib')
        hints = {k: v for k, v in mkimplib.collect_hints([IMAGE], self.dll).items()
                 if v is not None}          # ordinal imports have no hint
        patched, wanted = mkimplib.patch_hints(self.src, out, hints)
        if patched != wanted:
            raise SystemExit('%s: %d/%d hints' % (out, patched, wanted))
        return out


# imports loaded in link pass 2 (after the CRT): the original's late library referenced them
LATE = ['__imp__WSAIoctl@36', '__imp__ExitProcess@4', '__imp__cprintf', '__imp__gmtime',
        '__imp__rename', '__imp__remove']

_LATE_OBJ = 1          # index of the late game object (see CFG['objects'])

LIBS = [
    Lib(os.path.join(cm.IMPLIB, 'Kernel.lib')),
    HintLib(os.path.join(PSDK, 'WS2_32.Lib'), 'WS2_32.dll'),
    ImpLib(cm.PROPERTY_DLL, 'property.dll'),
    HintLib(os.path.join(PSDK, 'WinInet.Lib'), 'WININET.dll'),
    Lib(r'E:\tools\vc71\lib\kernel32.lib'),
    ImpLib(os.path.join(STEAM, 'MessageNet.dll'), 'MessageNet.dll'),
    ImpLib(os.path.join(STEAM, 'FileManager.dll'), 'FileManager.dll'),
    ImpLib(cm.UTILS_DLL, 'Utils.dll'),
    Lib(os.path.join(cm.IMPLIB, 'msvcprt.lib')),
    Lib(os.path.join(cm.VC7LIB, 'msvcrt.lib')),
    es_actblob.LateLib(LATE, 'mplate'),
    Lib(os.path.join(cm.VC7LIB, 'oldnames.lib')),
]

LATE_TEXT = (0x10046884, 0x1004d6e0)
LATE_RDATA = (0x10055464, 0x100556bc)
LATE_BSS = (0x1006d070, 0x1006d074)

CFG = {
    'image': IMAGE,
    'export_dir': EXPORT,
    'text': [('.text', 0x10001000, 0x100461e6, 16),
             ('.text', LATE_TEXT[0], LATE_TEXT[1], 4)],
    'text_tail': [('.text$x', 0x1004d6e0, 0x1004d780, 16),
                  ('.text$yc', 0x1004d780, 0x1004de9a, 16)],
    'rdata': [('.rdata', 0x1004e358, 0x10055400, 4),
              ('.rdata', LATE_RDATA[0], LATE_RDATA[1], 4),
              ('.xdata$x', 0x1005578c, 0x10055bf8, 4)],
    'xcu': [('.CRT$XCU', 0x10058008, 0x10058048, 4)],
    'data': [('.data', 0x10058060, 0x100591e0, 8)],
    'bss': [('.bss', 0x10059208, 0x1006d068, 8), ('.bss', LATE_BSS[0], LATE_BSS[1], 8)],
    'objects': [('game', [(0x10001000, LATE_TEXT[0]), (LATE_TEXT[1], LATE_RDATA[0]),
                          (LATE_RDATA[1], LATE_BSS[0]), (LATE_BSS[1], 0x10080000)]),
                ('late', [LATE_TEXT, LATE_RDATA, LATE_BSS])],
    'lib_objects': {_LATE_OBJ: 10},      # the late object: a library searched after msvcrt.lib
    # the game's operator delete (jmp [EngFree]) also serves the CRT's type_info ??_E
    'symbols': {'??3@YAXPAX@Z': 0x100014d0},
    'sxdata': [0x1004d6e0 + 0x10 * k for k in range(10)],
    'extra_objects': 140,
    # CRT statics in the original's .text order: dllsupp (align 16) and atonexit after the
    # _purecall thunk; ti_inst between the ??0exception(const&) and _CxxThrowException thunks;
    # then ftol2, chkstk, crtdll, secchk, alldiv, allmul, aullshr
    'crt_refs': [(150, '__fltused'), (150, '_atexit'), (156, '??_7type_info@@6B@'),
                 (158, '__ftol2'), (158, '__chkstk'), (158, '__DllMainCRTStartup@12'),
                 (158, '@__security_check_cookie@4'), (158, '__alldiv'), (158, '__allmul'),
                 (158, '__aullshr')],
    'crt_symbols': {0x10055404: '??_7type_info@@6B@', 0x10059200: '___security_cookie'},
    'crt_imports': ['__dllonexit', '_onexit', '??1type_info@@UAE@XZ', '_initterm', '_adjust_fdiv',
                    '__CppXcptFilter', '_except_handler3', '__security_error_handler',
                    '?terminate@@YAXXZ', 'DisableThreadLibraryCalls', 'GetCurrentThreadId',
                    'GetCurrentProcessId', 'GetSystemTimeAsFileTime'],
    'aliases': {'_cprintf': '__imp__cprintf'},
    'late': LATE,
    # Rich Import0 296 = 203 imports + 93 phantoms.  Placement: tools/es_iatfit.py fit 93 --seed 3
    # (135 model mismatches; seeds 1-7 give 131-135).  The two MSVCR71 phantoms are OLDNAMES
    # aliases (the two extra 105/2067 Rich records; which names is not attested)
    'phantom_gaps': json.load(open(os.path.join(HERE, 'multiplayer_phantoms.json'))),
    'phantom_names': {'MSVCR71.dll': ['__imp__strdup', '__imp__stricmp']},
    # .reloc reserve: DIR32 relocations of discarded COMDATs (measured: 3352 without phantoms,
    # 3173 with the 93 phantom stubs; 3143 since the fourth pass: the spliced EH-framed functions
    # of LobbyLan.cpp, Client.cpp and LobbyRemote.cpp (std::vector/std::map try/catch(...) members)
    # bring the compiled .xdata$x/.text$x of their objects, 11 + 8 + 11 more DIR32 relocations of
    # discarded COMDATs).  Retune when an EH-framed function is spliced or dropped: the value
    # assumes the sh3match reports of those TUs exist (es_splice reads them).
    # Fifth pass: 3137 (3143 - 6): FileTransfer.cpp takes the client TU's STL (the EH-framed
    # _Buynode/_Insert_n and the new _Buynode()/_Construct_n) into an object of its own.
    'reloc_ballast': 3137,
    'match_image': 'multiplayer',
    'splice': [os.path.join(PROJECT, f) for f in SPLICE_TUS],
}

PIECES = es_actblob.pieces(CFG, LIBS)

LINK_FLAGS = cm.LINK_FLAGS

TIMESTAMP = 0x42AE99FF


def POST(data):
    data = bytearray(data)
    lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    struct.pack_into('<I', data, lfanew + 8, TIMESTAMP)
    return es_actblob.drop_late_rich(bytes(data), 0xF0)
