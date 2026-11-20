"""LipsSync.act whole-file rebuild: compile the four TUs, StdAfx.cpp (PCH) and Placeholder.cpp
(silenthunter3/src/LipsSync, /O1), link them with Kernel.lib, a generated property.lib,
msvcprt.lib and the VC7.1 CRT (re/layouts/lipssync.py), and compare with the Steam
LipsSync.act (docs/lipssync.md).

State (2026-10-28, first pass): MATCH_MIN annotated functions match (sh3match).  The relinked
file has the original size, section table (RVAs, raw sizes, .data virtual size), import
directory (DLL order, IAT positions, every imported name with its hint), the four .CRT$XCU
initializers and the Rich header including the Import0 count (all 81 phantom imports).  .text
is TEXT_SHORT bytes short (three functions differ in register allocation and size, and the
16-aligned asin piece of msvcrt.lib then loses its padding), so everything after the first of
them is shifted: the residue (RESIDUE_MAX bytes) is those shifts plus the emission order inside
LipsSync.obj and EyeBall.obj.  test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_lipssync.py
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

LAYOUT = os.path.join(RE, 'layouts', 'lipssync.py')
ORIGINAL = r'E:\SH3\vanilla\steam\LipsSync.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\LipsSync'
TUS = [os.path.join(PROJECT, f) for f in ('EyeBall.cpp', 'FacialExpression.cpp', 'LipsSync.cpp', 'Morph.cpp')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 129                         # of 132 (EyeBall 21/21 since FindMorphCtl's `len` local, FacialExpression 25/26, LipsSync 75/77,
                                        # Morph 8/8; logic_error::what matches only with the PCH)
RESIDUE_MAX = 10665                     # differing bytes (relink.py, 2026-11-03: FindMorphCtl matches;
                                        # 13,264 before, 13,963 before the fitted StdAfx.h put the
                                        # head-node _Buynode()s one sweep late)
TEXT_SHORT = 16                         # .text virtual size: 0x3304 vs 0x3314: the code before the CRT
                                        # is 2 bytes short, so the 16-aligned asin piece of msvcrt.lib
                                        # loses the 14 bytes of padding it has in the original


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or LipsSync.act missing')
class TestLipsSyncRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('lipssync_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'LipsSync.act')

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

    def test_headers_imports(self):
        """Rich header (with the Import0 count), PE header offset, section table, .rdata/.data
        virtual sizes (.reloc's depends on how the shifted code falls on pages), .CRT$XCU slots, import directory (DLL order, IAT positions, names with hints)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        vs = lambda pe: [s.Misc_VirtualSize for s in pe.sections if s.Name.startswith((b'.rdata', b'.data'))]
        self.assertEqual(vs(a), vs(b))
        self.assertEqual(a.sections[0].Misc_VirtualSize - b.sections[0].Misc_VirtualSize, TEXT_SHORT)
        xcu = lambda pe: [pe.get_dword_at_rva(0x7004 + 4 * i) != 0 for i in range(5)]   # .CRT$XCU in .data
        self.assertEqual(xcu(a), xcu(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)


if __name__ == '__main__':
    unittest.main()
