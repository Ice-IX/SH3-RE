"""EnvSim.act, first pass (docs/envsim.md): the all-blob relink (re/layouts/envsim.py,
tools/es_actblob.py) and the reconstructed TUs (sh3match).

State (2026-10-28): the game objects are verbatim blobs; link 7.10 makes the thunks, the CRT
(dllsupp, ftol2, atonexit, crtdll, dllmain, sehprolg, loadcfg, seccook), the import directory
and .reloc.  The relinked file has the original size, section table and virtual sizes, the
whole Rich header record set (Import0 274 with 63 phantom imports and the all-phantom import
library), and every import with its hint.  The residue (RESIDUE_MAX bytes) is the IAT order
(34 slots of the phantom placement, es_iatfit.py) and the Rich record order.
test_byte_identical is an expected failure.
This is the HYBRID relink; the from-source link (no blobs) is test_relink_envsim_src.py.

Run: python -m pytest re/tests/test_relink_envsim.py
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

LAYOUT = os.path.join(RE, 'layouts', 'envsim.py')
ORIGINAL = r'E:\SH3\vanilla\steam\EnvSim.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\EnvSim'
sys.path.insert(0, os.path.join(RE, 'layouts'))
from envsim import SPLICE_TUS  # noqa: E402
TUS = [os.path.join(PROJECT, f) for f in SPLICE_TUS]     # also spliced into the relink
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 264                         # 264 (2026-11-09, recount: earlier passes were above the bound); 262 (2026-11-04, gap2 pass: EnvShipMap::find, floorf, initializers annotated); 255 (literal_scan pass); sh3match MATCH total over TUS (254/311 annotated, 2026-11-03, .text gap pass; 252 seventh pass)
SPLICE_MIN = 264                        # 264 (2026-11-09); 262 (2026-11-04, gap2 pass); 255 (literal_scan pass); compiled functions spliced into the relink (es_splice.py; 34,548 bytes, .text gap pass)
RESIDUE_MAX = 600                       # differing bytes (563, 2026-10-28, first pass)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or EnvSim.act missing')
class TestEnvSimRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('envsim_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'EnvSim.act')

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
