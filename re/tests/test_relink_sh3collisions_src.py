"""SH3Collisions.act FROM-SOURCE link (re/layouts/sh3collisions_src.py; docs/sh3collisions.md,
"Fifth pass"): the 18 game TUs of silenthunter3/src/SH3Collisions compiled as written (DIFF and STUB
functions included, unwritten functions missing) plus the four FITTED placeholder objects (dead
callers of the 81 phantom imports), linked with the import libraries and the VC7.1 CRT.  No blobs.
The hybrid relink (original bytes + spliced MATCH functions) is test_relink_sh3collisions.py.

State (2026-11-03, fifth pass, first from-source link): 73,728 bytes against 147,456 (most of
ColisionableObject, DamageEffects, SH3ColManager and the large functions are not written).  Holds:
the section names, every Rich record but Import0 (259 against 313: the imports of the unwritten
code), the import DLL order, every import name with its hint is one of the original's (a subset:
the unwritten code's imports are missing), the export names in order and the module name.  The
residue (differing bytes over the longer file) measures the unreconstructed code.
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_sh3collisions_src.py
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

LAYOUT = os.path.join(RE, 'layouts', 'sh3collisions_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Collisions.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 136050                    # 135,920 (2026-11-09, open list: DamageEffects::Sink -34 -> -1, SinkingEffects::Action -36 -> -20; .text 0x16db0); 136,077 (2026-11-09, view sweep: FindLinkObject reads the LinkTo object (+0x14, behaviour fix, MATCH), SetDamage -22 -> -13; .text +16 toward the original, the rise is positional; symdiff 25,571); 135,815 (symdiff 25,594 with ColisionableObject::Sink); 135,812 (2026-11-09, second size pass: view offset fixes (CStaticObject grid +0x4C, CZonesCtrl +0x2C..), Explode/TerrainCollider logic fixes, ZonesProps/TerrainCollider loops to the original size; .text 0x16d70, symdiff 25,769); 136,142 (2026-11-09, retscan: DamageEffects::StartEffect is void in the original (its early exits leave eax unset); .text 0x16dd0, the rise is positional); 135,563 (2026-11-09, size pass: TerrainCollide rewritten to the original's size (hit point fix), whole-vector copies, OnCollision/OnImpact/TerrainCollider::Collide return fixes; .text 0x16de0; symdiff 26,736); 135,997 (2026-11-04, gap2 pass: in-class CHitListeners virtuals, _Insert_n 736 bytes; .text 0x16cc0); 136,213 differing bytes (2026-11-03, .text gap pass: .text 0x16c20; 136,249 eighth pass: 143,360 bytes, .text 0x16bb0; 141,089 seventh pass)
IMPORT0_MIN = 259                       # Rich Import0 (original 313 = 232 imports + 81 phantoms)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Collisions.act missing')
class TestSH3CollisionsSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3collisions_src_')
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

    def test_section_names(self):
        a, b = self._pe()
        self.assertEqual([s.Name for s in a.sections], [s.Name for s in b.sections])

    def test_rich_header(self):
        """Every Rich record but Import0 (the unwritten code's imports); Import0 bounded below."""
        a, b = self._pe()
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        pa = dict(zip(ra[0::2], ra[1::2]))
        pb = dict(zip(rb[0::2], rb[1::2]))
        self.assertGreaterEqual(pb.pop(0x10000), IMPORT0_MIN)
        pa.pop(0x10000)
        self.assertEqual(pa, pb)

    def test_imports(self):
        """DLL order; every import (name, hint) is one of the original's."""
        a, b = self._pe()
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            ia = set((i.name, i.hint) for i in da.imports)
            ib = set((i.name, i.hint) for i in db.imports)
            self.assertEqual(ib - ia, set(), da.dll)

    def test_exports(self):
        """Module name and every export name (in order)."""
        a, b = self._pe()
        self.assertEqual(a.DIRECTORY_ENTRY_EXPORT.name, b.DIRECTORY_ENTRY_EXPORT.name)
        self.assertEqual([e.name for e in a.DIRECTORY_ENTRY_EXPORT.symbols],
                         [e.name for e in b.DIRECTORY_ENTRY_EXPORT.symbols])


if __name__ == '__main__':
    unittest.main()
