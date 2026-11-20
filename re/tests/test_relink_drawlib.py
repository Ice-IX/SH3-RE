"""Whole-file rebuild of DrawLib.dll from source: compile DrawingBase.cpp, DrawingLayer.cpp,
DrawingObjects.cpp and Placeholder.cpp (silenthunter3/src/DrawLib), link them with the
import libraries and the VC7.1 CRT (re/layouts/drawlib.py) and compare with the shipped
DLL (docs/drawlib.md).

State (2026-10-27): byte-identical (all 81 annotated functions match).

Run: python -m pytest re/tests/test_relink_drawlib.py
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

LAYOUT = os.path.join(RE, 'layouts', 'drawlib.py')
ORIGINAL = r'E:\SH3\GWX\DrawLib.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or DrawLib.dll missing')
class TestDrawLibRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = os.path.join(r'E:\SH3\build\relink', 'test_drawlib_relink')   # fixed dir, reused: no %TEMP% growth
        os.makedirs(cls.out, exist_ok=True)
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'DrawLib.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    def test_byte_identical(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        self.assertEqual(sum(1 for x, y in zip(a, b) if x != y), 0, self.log)
        self.assertEqual(self.rc, 0, self.log)


if __name__ == '__main__':
    unittest.main()
