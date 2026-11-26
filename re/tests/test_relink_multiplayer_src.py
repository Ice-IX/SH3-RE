"""Multiplayer.act FROM-SOURCE link (re/layouts/multiplayer_src.py; docs/multiplayer.md, "Fourteenth pass"):
the 13 controller TUs (/O2 /Ob1, the StdAfx.h PCH for LobbyRemote.cpp and FileTransfer.cpp) and the 32
`.\\Source` TUs of the game-service library (/O2) compiled as written (DIFF and STUB functions included,
unwritten functions missing), the ubi.com SDK as a FITTED blob of original bytes at its original link
position (es_sdk.obj between the controllers and the `.\\Source` objects; its late object es_late.obj a
library member after msvcrt.lib), the FITTED es_order.obj (import load order, the phantom-import stubs, the
.reloc ballast), the FITTED placeholders and aliases of mpsrc_fill*.obj/mpsrc_alias.obj, the hybrid's
import libraries and the VC7.1 CRT.  The hybrid relink (original bytes + spliced MATCH functions) is
test_relink_multiplayer.py.

State (2026-11-04, fourteenth pass, first from-source link): 360,448 bytes against 393,216 (.text 0x46a0a
against 0x4ce9a: the STUBs, ~14 KB of unwritten `.\\Source` code in two gaps (0x1003b9f0-0x1003eab0,
0x10044b10-0x10045450) and the server-side objects /OPT:REF drops because their constructor is unwritten).
Holds: the section names; every Rich record but Import0 (105/2067 x3, 95/3077 x9, 15/3077 x7, 93/2179 x6,
93/3077 x15, 96/3077 x145, 90/3077 x1); the import DLL order; every import (name, hint) is one of the
original's (sixteenth pass: the runtime classes' IsKindOf calls sAutoList::IsKindOf as the original's does;
IMPORTS_EXTRA is empty).  Bounded: Rich Import0
(IMPORT0_MAX, the original's 296: nineteenth pass, the compiled <string> COMDATs' 86 imports stand for
fitted phantoms of any DLL), the `.CRT$XCU` slot count (XCU_MIN, all 16 of the original's
since the twenty-eighth pass: slots 3/4 are the static ping streams).  The residue (differing bytes over
the longer file) measures the unreconstructed code.  test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_multiplayer_src.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'multiplayer_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\Multiplayer.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 336670                    # 336,656 on 2026-11-25 (stage 1 fixes, functionally verified: replay reader/writer views, CSessionDesc strings, net Serialize bodies; they shift the layout; docs/dll-rebuild/P12.md); 185,216 (twenty-eighth pass: XCU 3/4 are the static ping streams of LobbyRemote.cpp/LobbyLan.cpp, a CMPStream with an inline default constructor (folded into .data) and an empty destructor; .text 0x4ceca, ballast 2734, .reloc the original's); 189,863 (twenty-seventh pass: the compiled ranges hold no link thunks (the SDK no longer calls a link-made ?EngFree thunk for operator delete, -14), the blobs define the 48 import thunks they carry and those members are DATA imports, so link makes no second copy (.text -0x120, .reloc now the original 0x5386; 193,047 -> 189,922), GameClient PollTests, SendToPlayer, ProcessPeerMessage MATCH (-59); .text 0x4ce8a: -0x40 for the unidentified XCU 3/4 globals, +0x20 `.Source` ICF survivors); 193,061 (twenty-sixth pass: 15 `.\Source`/Client functions MATCH, most at the original's size (GameServer -144 -> -0, GSSocket, GSLinkMsg AddString, GSRegistry Receive, SimpleCrypt Unscramble, GameClient PollUdpAddress/PollTests, Client OnReceive_PlayerLeft); the SDK blob now sits at the original addresses (it was 16 bytes early), which removes most of its 143 KB; .text 0x4cfaa); 339,874 (twenty-fourth pass: ReadChunk, CReplayMux::Write and CNTMessage::Serialize MATCH at the original sizes, ??_GSReplayChunk kept alive as in the original (-1,125, -1,850 with Serialize, -3,589 with Write); the controllers now differ from the original length only by ICF survivors, the SDK blob is still 16 bytes early); 345,313 (twenty-third pass: Replay.cpp reader members in address order 343,663 -> 341,280; GameClient Poll_ReadTCPMessages MATCH makes GameClient.obj 0x20 shorter, .text now exactly the original 0x4ce9a, +4,287 positional: the controllers stay 96 bytes short so the code after GameClient.obj shifts; structural, kept); 343,663 (twenty-second pass: explicit inline CGSSettings/IGSService constructors (GSLink.h, GSLobby.h, GSService.h) put the CGSLinkSettings/CGSLinkService constructors in place, -731; CLobbyLan vf08/vf14/vf12/vf13/vf18 out of line after OnLeave, +22); 344,372 (GSAddress.cpp 18/19 (Format through in_addr, the &m_Addr pointer locals, SetBroadcast written out with Set inlined as the original has it: .text +0xb0), GSLink KeepAlive, GSRegistry Purge/MakeName; +1,263 positional, structural forms kept, coordinator policy); 343,109 (twenty-first pass: Client.cpp, Lobby.cpp, NetworkTester.cpp and Master.cpp in address order with out-of-line members (Master.cpp alone +5,254 positional: its reordered COMDATs move the ICF survivor of `return m_nB` from Lobby.obj to GSAddress.obj, the original's, and the code after Lobby.obj 16 bytes back; kept as the structural form, coordinator policy), CLobbyLan::Process matched and the CGSLobbyLan::CreateSession placeholder gone; 337,855 without Master.cpp); 342,555 (twentieth pass: +462 positional for CGSSocket::Recv/RecvFrom returning -1 through n, the original's structure (coordinator policy); 342,093: six placeholders written (Convert, SetOffset, GetInterface, GetB, the bit stream view), SendFile, CFileMessage::Serialize and CReplayMux::Write written: .text 0x60 short of the original instead of 0xc00); 354,431 (nineteenth pass: the <string> COMDATs stand for phantoms of any DLL, Import0 295, ballast 2738; 20 view aliases unified; six data placeholders defined (354,016); CClient's eight empty callbacks written: their ICF survivors move, +415 positional); 354,077; 354,111; 354,179 (eighteenth pass: GameServer.cpp in address order, its last seven members written, the constructor/destructor and the list destructors; ballast 2575; 371,436 in the seventeenth pass: 27 more GameServer.cpp members, the message dispatch and its handlers; ballast 2635; sixteenth pass 373,123: the server side is linked again, CGameServer's vftable slots and the code under Process; ballast 2744; fifteenth pass 375,608: +2.8 KB of real code in place of 54 placeholders moves the positional comparison; 374,780 in the fourteenth pass)
IMPORT0_MAX = 296                       # Rich Import0 (original 296 = 203 imports + 93 phantoms; 380 until the nineteenth pass)
XCU_MIN = 16                            # .CRT$XCU slots (original 16; fifteenth pass: + slot 15, g_GSRegistry; twenty-eighth pass: + slots 3/4, the ping streams)
IMPORTS_EXTRA = set()                   # sixteenth pass: the runtime classes call sAutoList::IsKindOf (was sRuntimeClass's)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Multiplayer.act missing')
class TestMultiplayerSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('multiplayer_src_')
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

    def _pe(self):
        import pefile
        return pefile.PE(ORIGINAL), pefile.PE(self.rebuilt)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log[-3000:])

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        n = min(len(a), len(b))
        diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log[-3000:])

    def test_section_names(self):
        a, b = self._pe()
        self.assertEqual([s.Name for s in a.sections], [s.Name for s in b.sections])

    def test_rich_header(self):
        """Every Rich record but Import0 (with its count); Import0 bounded."""
        a, b = self._pe()
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        pa = dict(zip(ra[0::2], ra[1::2]))
        pb = dict(zip(rb[0::2], rb[1::2]))
        self.assertLessEqual(pb.pop(0x10000), IMPORT0_MAX)
        pa.pop(0x10000)
        self.assertEqual(pa, pb)

    def test_imports(self):
        """DLL order; every import (name, hint) is one of the original's, except IMPORTS_EXTRA."""
        a, b = self._pe()
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        extra = set()
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            ia = set((i.name, i.hint, i.ordinal if i.import_by_ordinal else None) for i in da.imports)
            ib = set((i.name, i.hint, i.ordinal if i.import_by_ordinal else None) for i in db.imports)
            extra |= set((da.dll, x[0]) for x in ib - ia)
        self.assertEqual(extra, IMPORTS_EXTRA)

    def test_crt_xcu(self):
        """.CRT$XCU slot count (the map's __xc_a .. __xc_z less .CRT$XCA/XCAA)."""
        text = open(os.path.join(self.out, 'Multiplayer.map'), encoding='latin1').read()
        va = {n: int(v, 16) for n, v in re.findall(r'\s(___xc_[az])\s+([0-9a-f]{8})', text)}
        self.assertGreaterEqual((va['___xc_z'] - va['___xc_a']) // 4 - 2, XCU_MIN)


if __name__ == '__main__':
    unittest.main()
