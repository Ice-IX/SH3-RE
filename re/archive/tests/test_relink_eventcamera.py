"""Whole-file rebuild of EventCamera.act from source: compile EventCamera.cpp, EvLaunch.cpp and
Placeholder.cpp (silenthunter3/src/EventCamera), link them with Kernel.lib, generated
property.lib/FileManager.lib/Utils.lib and the VC7.1 CRT (re/layouts/eventcamera.py), and compare
with the Steam EventCamera.act (docs/eventcamera.md).

State (2026-10-28, second pass): MATCH_MIN of the annotated functions of the two TUs match
(sh3match).  The relinked file has the original size, Rich header, section table (RVAs, raw
sizes, .text/.data virtual sizes), import directory (DLL order, every imported name with its
hint), export names, .CRT$XCU table and .data/.bss layout.  The residue (RESIDUE_MAX bytes) is
mostly two ICF survivor positions (the IEventListener and CRuntimeProps-derived scalar deleting
destructor groups) that shift the code between them by 0x10-0x20, and the functions that do not
match yet (Message, GetEventSetup, the constructor's register choice, two EvLaunch Actions).
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_eventcamera.py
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
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'eventcamera.py')
ORIGINAL = r'E:\SH3\vanilla\steam\EventCamera.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\EventCamera'
TUS = [os.path.join(PROJECT, 'EventCamera.cpp'), os.path.join(PROJECT, 'EvLaunch.cpp')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 84                          # of 88 (2026-11-04: sCameraShake::Apply, literal_scan pass) (EventCamera.cpp 37/40, EvLaunch.cpp 46/48)
RESIDUE_MAX = 11495                     # differing bytes (relink.py, 2026-11-04: the Random helpers static inline at the top; 12,289 before, 12,559 before GetEventSetup matched)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or EventCamera.act missing')
class TestEventCameraRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('eventcamera_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'EventCamera.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(open(ORIGINAL, 'rb').read(), open(self.rebuilt, 'rb').read())

    def test_residue_bounded(self):
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), RESIDUE_MAX, self.log)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)

    def test_headers_imports_exports(self):
        """Rich header, PE header offset, section table (RVAs, raw sizes, .data virtual size),
        .CRT$XCU slots, import directory (DLL order, imported names with hints), export names."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        data = lambda pe: [s.Misc_VirtualSize for s in pe.sections if s.Name.startswith(b'.data')]
        self.assertEqual(data(a), data(b))
        # .CRT$XCA..XCZ: seven initializer slots, no gaps (two TUs, see docs/eventcamera.md)
        xcu = lambda pe: [pe.get_dword_at_rva(0x6004 + 4 * i) != 0 for i in range(8)]
        self.assertEqual(xcu(a), xcu(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)
        exp = lambda pe: sorted(s.name for s in pe.DIRECTORY_ENTRY_EXPORT.symbols)
        self.assertEqual(exp(a), exp(b))


if __name__ == '__main__':
    unittest.main()
