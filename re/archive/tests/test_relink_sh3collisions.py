"""SH3Collisions.act, first pass (docs/sh3collisions.md): the all-blob relink (re/layouts/sh3collisions.py,
tools/es_actblob.py) and the reconstructed TUs (sh3match).

State (2026-11-03): the game objects are verbatim blobs (308 compiled functions of all 18 TUs spliced in); link 7.10 makes the thunks, the CRT
(dllsupp, atonexit, ftol2, ti_inst, crtdll, ehvecdtr, dllmain, sehprolg, loadcfg, seccook),
the import and export directories and .reloc.  The relinked file has the original size, PE
header, section table and virtual sizes, the whole Rich header (Import0 313 with 81 phantom
imports, the OLDNAMES record), the exports and every import with its hint.  The residue
(RESIDUE_MAX bytes) is the IAT order (84 slots of the phantom placement, es_iatfit.py).
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_sh3collisions.py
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

LAYOUT = os.path.join(RE, 'layouts', 'sh3collisions.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Collisions.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Collisions'
sys.path.insert(0, os.path.join(RE, 'layouts'))
from sh3collisions import SPLICE_TUS  # noqa: E402
TUS = [os.path.join(PROJECT, f) for f in SPLICE_TUS]     # also spliced into the relink
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 424                         # 424 (2026-11-10, psw3 pass: CMoveConstraint ctor/Reset, TerrainLocate); 421 (FindLinkObject); 420 (2026-11-09, second size pass: ColisionableObject::Sink, LinkZones, LinkTo, Report, SetExtents, SetHalfSize, both Grow); 412 (2026-11-09, size pass: SplitSphere; earlier passes' matches were above the bound); 401 (2026-11-04, gap2 pass: vector<IExplosive*> members, compiler-generated members annotated); 365 (literal_scan pass); sh3match MATCH total over TUS (360/509, 2026-11-03, .text gap pass; 359 eighth pass)
SPLICE_MIN = 424                        # 424 (2026-11-10, psw3 pass); 421; 420 (2026-11-09, second size pass); 412 (2026-11-09, size pass); 401 (2026-11-04, gap2 pass; reloc_ballast 722); 365 (literal_scan pass); compiled functions spliced into the relink (es_splice.py)
RESIDUE_MAX = 700                       # differing bytes (674, 2026-10-28, first pass)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Collisions.act missing')
class TestSH3CollisionsRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3collisions_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Collisions.act')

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
        """Rich records (as a set, with counts), section table with virtual sizes, import
        directory (DLL order, IAT positions, names with hints)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        self.assertEqual(sorted(zip(ra[0::2], ra[1::2])), sorted(zip(rb[0::2], rb[1::2])))
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        exp = lambda pe: [(e.name, e.ordinal, e.address) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)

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
