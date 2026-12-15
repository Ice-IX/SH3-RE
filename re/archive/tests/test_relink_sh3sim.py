"""SH3Sim.act, first pass (docs/sh3sim.md): the all-blob relink of the LTCG plugin
(re/layouts/sh3sim.py, tools/es_actblob.py).  No TU is reconstructed yet (38 /GL objects: see
docs/ltcg.md; function matching needs ltcgmatch.py).

State (2026-10-28): the LTCG code blob comes first, the game data blob is a library searched
after msvcrt.lib (the pass-1 CRT data precede it, as in an LTCG link), ftol2, dllsupp and the
_CIpow/_CIasin thunks are pulled late through weak aliases.  The relinked file has the original
size, PE header offset, section table and virtual sizes, the whole Rich record set (Import0 275
with 116 phantom imports and an all-phantom import library; 100/3077 x38) and every import with
its hint.  The residue (RESIDUE_MAX bytes) is the IAT and hint/name order.
test_byte_identical is an expected failure.
(The "no TU reconstructed" note above is the first-pass state: the layout now splices the
ltcgmatch MATCH functions by default; their checks live in test_relink_sh3sim_ltcg.py.)

Run: python -m pytest re/tests/test_relink_sh3sim.py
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

LAYOUT = os.path.join(RE, 'layouts', 'sh3sim.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 2500                      # differing bytes (2,434, 2026-10-28, first pass)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Sim.act missing')
class TestSH3SimRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3sim_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Sim.act')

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
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)


if __name__ == '__main__':
    unittest.main()
