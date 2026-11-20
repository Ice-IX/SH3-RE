"""Whole-file rebuild of MissionEngine.dll from source: compile StdAfx.cpp, MissionEngine.cpp
and Placeholder.cpp (silenthunter3/src/MissionEngine), link them with the import
libraries and the VC7.1 CRT (re/layouts/missionengine.py), and require the result to
be byte-identical to the shipped DLL (docs/missionengine.md).

Takes a few seconds (three cl runs and one link).  Skipped when the toolchain or the
original DLL is missing.

State (2026-10-27): 20 of the 21 functions match and everything else (headers, Rich
header, imports, exports, CRT, .rdata, .data, .reloc layout) is identical.  The residue
is 137 bytes, all due to CMissionEngine::GetInGameTime (0x10001320, a register-allocation
difference: startDate/m_nTime in edi/ebp swapped and the order of two fild conversions)
plus its .reloc block and the .reloc VirtualSize.  test_byte_identical is therefore an
expected failure; test_residue_only_GetInGameTime guards everything else.

Run: python -m pytest re/tests/test_relink_missionengine.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71).
"""
import io
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'missionengine.py')
ORIGINAL = r'E:\SH3\GWX\MissionEngine.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or MissionEngine.dll missing')
class TestMissionEngineRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = os.path.join(r'E:\SH3\build\relink', 'test_me_relink')   # fixed dir, reused: no %TEMP% growth
        os.makedirs(cls.out, exist_ok=True)
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'MissionEngine.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # GetInGameTime does not match yet (see the module docstring)
    def test_byte_identical(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        diffs = sum(1 for x, y in zip(a, b) if x != y)
        self.assertEqual(diffs, 0, self.log)
        self.assertEqual(self.rc, 0, self.log)

    def test_residue_only_GetInGameTime(self):
        """Every differing byte lies in GetInGameTime, in .reloc, or in .reloc's VirtualSize."""
        import pefile
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        pe = pefile.PE(data=a, fast_load=True)
        allowed = []
        for sec in pe.sections:
            name = sec.Name.rstrip(bytes(1))
            if name == b'.text':
                lo = sec.PointerToRawData + 0x1320 - sec.VirtualAddress
                allowed.append((lo, lo + 0x135))                  # GetInGameTime 0x10001320-0x10001455
            elif name == b'.reloc':
                allowed.append((sec.PointerToRawData, sec.PointerToRawData + sec.SizeOfRawData))
                hdr = sec.get_file_offset()
                allowed.append((hdr + 8, hdr + 12))               # VirtualSize
        diffs = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
        stray = [hex(i) for i in diffs if not any(lo <= i < hi for lo, hi in allowed)]
        self.assertEqual(stray, [], self.log)
        self.assertLessEqual(len(diffs), 137, self.log)


if __name__ == '__main__':
    unittest.main()
