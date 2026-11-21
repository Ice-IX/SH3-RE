"""SH3Controllers.act FROM-SOURCE link (re/layouts/sh3controllers_src.py; docs/sh3controllers.md,
"From-source link"): every TU of src/SH3Controllers compiled as written (STUB, DIFF and the
placeholder TUs included) plus SC_Phantoms (FITTED, generated: the discardable dead callers of the
65 phantom imports, all modelled as MSVCP71 imports as in the hybrid), linked with the import
libraries and the VC7.1 CRT.  No blobs.  The hybrid relink (original bytes + spliced MATCH
functions) is test_relink_sh3controllers.py.

State (2026-11-04, scs pass): 135,168 bytes of 147,456 (.text 0x11bdb of 0x13b0b); 11 imports still
missing (STUB code: BumpMap, Focusable3DObj::HitTest, UnitMark::BeforeRender, RayTracedHalo, Flag,
WaterInteraction).  RadarView, SensorData and the ShellCounter TU are written.
State (2026-11-03, fourth helper pass, first from-source link): the link succeeds; import DLL
order, the export module name and the five exported rtClass names (in order) are identical; every
import of the rebuilt file is an import of the original with the same hint (STUB code still lacks
51 imports).  Not yet equal: file size (106,496 against 147,456 bytes: STUB functions, the
missing ShellCounter TU and the placeholder RadarView/SensorData TUs), section sizes, Rich header
(Import0 288 against 339).  The residue (differing bytes plus the size difference) measures all
of that; test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_sh3controllers_src.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'sh3controllers_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Controllers.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 117500                    # 116,624 (2026-11-21, P5 functional review: behaviour / x87-order fixes in 14 TUs change code sizes and shift later functions; positional residue only); 112,697 (2026-11-10, sw2 pass: 3 more MATCH; the EnvData copy ctor now has the original's 360 bytes (was 352), which takes .text over a 16-byte boundary (0x13b1b of 0x13b0b) and shifts every later function: a correct fix that raises the positional residue; the other sw2 fixes alone gave 108,190); 108,210 (2026-11-10, rsw pass: 31 more MATCH functions, ballast refit 402 -> 403); 112,524 (2026-11-10, rb pass: the FITTED .reloc ballast of 402 in SC_Phantoms gives .reloc 0x3184 and the original's 147,456 bytes); 116,625 (2026-11-10, scs3 pass: BirdCtrl's flock with the inline vector helpers, .text 0x13b1b of 0x13b0b; the file is 4,096 bytes short only by .reloc); 124,597 (2026-11-09, scs2 pass: 143,360 bytes, .text 0x1391b of 0x13b0b, no import missing); 138,820 (2026-11-04, scs pass: 135,168 bytes, .text 0x11bdb of 0x13b0b); 139,817 first from-source link


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Controllers.act missing')
class TestSH3ControllersSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3controllers_src_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Controllers.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def _pe(self):
        import pefile
        return pefile.PE(ORIGINAL), pefile.PE(self.rebuilt)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        n = min(len(a), len(b))
        diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log)

    def test_file_and_reloc_size(self):
        """File size and .reloc VirtualSize equal the original's (the FITTED ballast of SC_Phantoms)."""
        a, b = self._pe()
        self.assertEqual(len(self._read(ORIGINAL)), len(self._read(self.rebuilt)))
        ra = [s.Misc_VirtualSize for s in a.sections if s.Name.startswith(b'.reloc')]
        rb = [s.Misc_VirtualSize for s in b.sections if s.Name.startswith(b'.reloc')]
        self.assertEqual(ra, rb)

    def test_import_dlls_and_hints(self):
        """DLL order; every rebuilt import is an import of the original, with the same hint."""
        a, b = self._pe()
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            sa = set((i.name, i.hint) for i in da.imports)
            sb = set((i.name, i.hint) for i in db.imports)
            self.assertEqual(sb - sa, set(), da.dll)

    def test_exports(self):
        """Module name and every export name (in order): the five TRuntime rtClass members."""
        a, b = self._pe()
        self.assertEqual(a.DIRECTORY_ENTRY_EXPORT.name, b.DIRECTORY_ENTRY_EXPORT.name)
        self.assertEqual([e.name for e in a.DIRECTORY_ENTRY_EXPORT.symbols],
                         [e.name for e in b.DIRECTORY_ENTRY_EXPORT.symbols])


if __name__ == '__main__':
    unittest.main()
