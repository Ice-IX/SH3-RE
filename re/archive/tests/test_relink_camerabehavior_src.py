"""CameraBehavior.act FROM-SOURCE link (re/layouts/camerabehavior_src.py; docs/camerabehavior.md,
"Fifth pass"): the 20 game TUs of src/camera/CameraBehavior compiled as written (DIFF functions
included) plus the two FITTED placeholder objects (dead callers of the 6 phantom imports), linked
with the import libraries and the VC7.1 CRT.  No blobs.  The hybrid relink (original bytes +
spliced MATCH functions) is test_relink_camerabehavior.py.

State (2026-11-03, fifth pass, first from-source link): same file size (86,016 bytes) and section
layout (names, addresses, raw sizes; the virtual sizes differ), the Rich header is identical
(Import0 178 included: the placeholders reproduce the phantoms), the import directory is identical
(DLL order, names, hints) and so are the export names (build.json BeforeRender=Render: the export
?Render@CFollowPath attests the name of sRenderController slot 14).
The residue (differing bytes) measures the DIFF functions and the emission order.
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_camerabehavior_src.py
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

LAYOUT = os.path.join(RE, 'layouts', 'camerabehavior_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\CameraBehavior.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 62400                     # 62,364 (2026-11-21 P2: x87 rounding fixes of CFreeMove::Action and CMechShocksPendulum::OnExplosion, 4 bytes longer: positional shift of the rest of .text); 58,916 (2026-11-10, sw2 pass: 4 more MATCH, ShocksCollision OnCollision/OnExplosion at the original frame/size); 58,927 (2026-11-10, rsw pass: 27 more MATCH, CameraParams/CameraEffects/SubFolow at their original sizes); 62,052 (2026-11-10, cbo pass: KERNEL_DEFER_OPERATORS + operator delete at each TU end, the property ??_G head the end phase; ShocksCollision runtime-class globals before their ctors; order 109 -> 104 out of place); 63,654 (2026-11-10, cps pass: FreeMove::Action at its original size 1,117 (-3.5 KB), then positional +2.4 KB from the three ??_E and SetFromTarget at their original sizes); 63,364 (x87 pass); 63,123 differing bytes (2026-11-10, cbr pass); 65,070 (2026-11-04); 64,851 (2026-11-03, first from-source link)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or CameraBehavior.act missing')
class TestCameraBehaviorSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('camerabehavior_src_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'CameraBehavior.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def _pe(self):
        import pefile
        return pefile.PE(ORIGINAL), pefile.PE(self.rebuilt)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        n = min(len(a), len(b))
        diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log)

    def test_size_and_sections(self):
        """File size; section names, addresses and raw sizes (not the virtual sizes)."""
        a, b = self._pe()
        self.assertEqual(len(a.__data__), len(b.__data__))
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))

    def test_rich_header(self):
        """Every Rich record, Import0 (178 = 172 imports + 6 phantoms) included."""
        a, b = self._pe()
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        self.assertEqual(sorted(zip(ra[0::2], ra[1::2])), sorted(zip(rb[0::2], rb[1::2])))

    def test_imports(self):
        """DLL order and every import name with its hint."""
        a, b = self._pe()
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)

    def test_exports(self):
        """Module name and every export name (in order)."""
        a, b = self._pe()
        self.assertEqual(a.DIRECTORY_ENTRY_EXPORT.name, b.DIRECTORY_ENTRY_EXPORT.name)
        self.assertEqual([e.name for e in a.DIRECTORY_ENTRY_EXPORT.symbols],
                         [e.name for e in b.DIRECTORY_ENTRY_EXPORT.symbols])


if __name__ == '__main__':
    unittest.main()
