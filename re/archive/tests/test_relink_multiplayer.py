"""Multiplayer.act, first pass (docs/multiplayer.md): the all-blob relink (re/layouts/multiplayer.py,
tools/es_actblob.py) and the reconstructed TUs (sh3match).

State (2026-11-03, second pass): NetworkMonitor.cpp and NetworkTester.cpp are spliced (41
functions).  The game objects are verbatim blobs (the main object and the "late" object,
a library searched after msvcrt.lib); link 7.10 makes the Utils/MSVCR71 thunks, the CRT
(dllsupp, atonexit, ti_inst, ftol2, chkstk, crtdll, secchk, alldiv, allmul, aullshr, ehvecdtr,
dllmain, sehprolg, seccinit, loadcfg, seccook), the import directory and .reloc.  The relinked
file has the original size, section table and virtual sizes, the Rich record set (Import0 296
with 93 phantom imports, three OLDNAMES records) and every import with its hint.  The residue
(RESIDUE_MAX bytes) is the IAT order (phantom placement, es_iatfit.py) and the Rich record order.
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_multiplayer.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import re
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'multiplayer.py')
ORIGINAL = r'E:\SH3\vanilla\steam\Multiplayer.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Multiplayer'
sys.path.insert(0, os.path.join(RE, 'layouts'))
from multiplayer import SPLICE_TUS  # noqa: E402
TUS = [os.path.join(PROJECT, f) for f in SPLICE_TUS]     # also spliced into the relink
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 1119                        # sh3match MATCH total over TUS (twenty-seventh pass: + Client Receive (flag logic fix), GameClient PollTests, SendToPlayer, ProcessPeerMessage, GSSocket Send; twenty-sixth pass: + GameServer CheckTimeout, CheckPlayers, OnSessionInfo, ReadUdpMessages, ChooseMaster, GSSocket Recv/RecvFrom, GameClient PollUdpAddress, Client OnReceive_PlayerLeft, GSLinkMsg Clear/AddString, GSLinkPack WriteMsg, GSRegistry Receive, SimpleCrypt Scramble/Unscramble; twenty-fourth pass: + Replay ReadChunk, CReplayMux::Write, NetworkTester CNTMessage::Serialize; twenty-third pass: + GameClient OnServerTime, ProcessUdpMessage, Poll_ReadTCPMessages, ProcessMessage_UDPAddress, GSSocket GetLocal; twenty-second pass: + GSAddress 6 (Format, Set, SetFrom, SetBroadcast, GetLocalIpString, Lookup), GSLink KeepAlive, GSRegistry Purge, MakeName; twenty-first pass: + LobbyLan Process (CLobbyLan::Process 0x10006e40); twentieth pass: + FileTransfer SendFile/Send, Replay Convert, SessionInfo Pack/Unpack; eighteenth pass: + GameServer 11 (RegisterPlayer 0x1003a730, Create, OnUdpAddress, CheckResults, OnRegister, SetGameResult, the constructor and destructor, both list destructors, ??_GCGSItemBig; the file in address order); seventeenth pass: + GameServer 27 (the message dispatch, 18 handlers and actions, the TCP reader, Disconnect, TGSList::Add), FileTransfer 1 (the s_creator atexit thunk); sixteenth pass: + GameServer 16 (Process, Init, Stop, SetInfo, Open, the senders, SetMaster, ...); fifteenth pass: + GSSocket 15/20, GSAddress 12/19, GSRegistry 25/28 (new objects), GameServer +6 (ctor/dtor STUB), GameClient +1 (Connect); fourteenth pass: + Master's page globals (4 $E, 4 atexit thunks), GSLinkPack.cpp's ReadMsg (the packers split off GSLinkMsg.cpp), GSSession FindPlayer, GSSessionList Find, CGSLobbyInfo's ??_E in GSService.cpp; thirteenth pass: + GameClient 66/76 (was 1/1), GameLobbyRemote 29/29 (was 1/1), GSLobbyMsgs +2 (GetSessionNew, ??_G), GSLinkMsg +2 (the parameter packers); twelfth pass: + GSLink 24/26, GSLobby 20/20, GSSession 9/10, GSSessionList 8/9, GSConnect 12/12, GSLinkMsg 13/15, GSLobbyMsgs 15/15, GSLobbyInfo 3/3, GameLobbyLan +18 (19/19), GSResult +2 (the global timer); eleventh pass: + SimpleCrypt 17/19, GSByteOrder 8/8, ClientPlayer 5/5, GSItem 7/7, GSString 10/10, GSTimerBase 10/10, GSLobbySettings 7/7, GSResult 7/7, GSService +4 (vtordisp thunks), SessionInfo +1 (Clear); tenth pass: + GSService 12/12, GSSelect 7/7, GSBitStream 16/16, GSMessage 16/16, GSPacker 48/48, ClientPlayerList 13/13, GSTrace 6/6, GSTimer 6/6, GSPlayerList 12/12; ninth pass: Client 76/78, FileTransfer 76/80, Replay 53/57, Pages 16/17, PageNetSession 38/40, PageModes 25/25, LobbyLan 24/25, LobbyRemote 53/55, Lobby 18/19, Master 50/50, SessionInfo 7/10, NetworkMonitor 12/12, NetworkTester 33/34, GameService 37/38, GameServiceSDK 6/7)
SPLICE_MIN = 1119                       # compiled functions spliced into the relink (es_splice.py)
RESIDUE_MAX = 1165                      # differing bytes (1165, 2026-11-03, second pass: IAT order)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Multiplayer.act missing')
class TestMultiplayerRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('multiplayer_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'Multiplayer.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        self.assertEqual(len(a), len(b), self.log)
        diffs = sum(1 for i in range(len(a)) if a[i] != b[i])
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log)

    def test_structure(self):
        """Rich records (as a set, with counts), section table with virtual sizes, e_lfanew,
        import directory (DLL order, IAT positions, names with hints)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        self.assertEqual(sorted(zip(ra[0::2], ra[1::2])), sorted(zip(rb[0::2], rb[1::2])))
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.ordinal if i.import_by_ordinal else None, i.hint) for i in da.imports),
                             sorted((i.name, i.ordinal if i.import_by_ordinal else None, i.hint) for i in db.imports),
                             da.dll)

    def test_splice(self):
        m = re.search(r'es_splice: (\d+) functions spliced', self.log)
        self.assertTrue(m, self.log)
        self.assertGreaterEqual(int(m.group(1)), SPLICE_MIN, self.log)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)


if __name__ == '__main__':
    unittest.main()
