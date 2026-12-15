"""Relink harness of Sound.act (layouts/sound.py, docs/sound.md).

State (2026-10-28, first pass): three blobs (tools/cb_actblob.py): the game objects (command
line), the VC6-built Ogg Vorbis/EAX library code and libogg's bitwise.c (library members, loaded
where the original loaded them).  The third-party code stays a blob for good.  Same size and
section table; the residue (RESIDUE_MAX bytes) is the IAT order (MSVCR71 and the members the
Vorbis library pulls; the 7 phantom imports are FITTED, not solved), the msvcrt member order at
the start of the CRT (the memmove thunk comes first in the original; .text is 0x60 bytes short),
and what these shift.  test_byte_identical is an expected
failure.  Reconstructed game TUs (TUS) are checked by sh3match (MATCH_MIN) and their MATCH
functions are spliced into the relink (SPLICED_MIN).

Run: python -m pytest re/tests/test_relink_sound.py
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

LAYOUT = os.path.join(RE, 'layouts', 'sound.py')
ORIGINAL = r'E:\SH3\vanilla\steam\Sound.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Sound'
TUS = [os.path.join(PROJECT, f) for f in ('Mp3Stream.cpp', 'Playlist.cpp', 'SdPlaylist.cpp', 'SMicrophone.cpp',
                                          'Sound.cpp', 'SoundFile.cpp', 'SoundList.cpp', 'SoundMgr.cpp',
                                          'SSource.cpp', 'SysMain.cpp')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 188                         # 2026-11-10 (psw3 pass: ~SSourceData is the implicit destructor); 187 2026-11-10 (cps pass: CSSource::Play, InitBufferDesc and SafeRelease no longer static, SoundSystemInit); 183 2026-11-10 (rb pass: CSSource::SetRange, the compares written as the original's early return); 182 2026-11-10 (scs3 pass: Mp3Stream NextFrame/constructor, SdPlaylist Select/Message/Enable/RandInt, Playlist Message/WaitLoaded/Update/Setup/PrepareThread, SMicrophone TransformPoint/MulTransform); 170 2026-11-09 (scs2 pass: CSSource SetVolume/SetPitch/GetPlaySize, SMicrophone TransformPoint); 167 2026-11-04 (gap2 annotations: Playlist members, $E/atexit thunks, sHolderList; residue 3,733); 152 (scs pass): SoundFile readers, CSSource; 137: Playlist RandRange (literal_scan pass); 2026-11-03, fourth pass: every game TU exists
SPLICED_MIN = 188                       # 188 (psw3 pass); 187 (cps pass); 183 (rb pass); 182 (scs3 pass); 170 (scs2 pass); 167 (gap2 annotations); MATCH functions spliced into the relink (cb_actblob splice_tus)
RESIDUE_MAX = 3734                      # differing bytes (relink.py, 2026-10-28, blob harness)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Sound.act missing')
class TestSoundRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sound_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'Sound.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._diffs()[0], [], self.log)

    def test_residue_bounded(self):
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), RESIDUE_MAX, self.log)

    def test_headers_imports_exports(self):
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        # virtual sizes differ (CRT member order, see the module docstring)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)
        exp = lambda pe: [(e.name, e.address) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))

    def test_spliced(self):
        import json
        p = os.path.join(self.out, 'SND_GAME_splice.json')
        self.assertTrue(os.path.exists(p), self.log)
        s = json.load(open(p))
        self.assertGreaterEqual(s['functions'], SPLICED_MIN, s)
        self.assertEqual(s['not_bound'], 0, s)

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
