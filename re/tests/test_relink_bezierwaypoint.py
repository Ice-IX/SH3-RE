"""Whole-file rebuild of BezierWaypoint.act from source: compile BezierWaypoint.cpp and
Placeholder.cpp (silenthunter3/src/BezierWaypoint), link them with Kernel.lib, property.lib and
the VC7.1 CRT (re/layouts/bezierwaypoint.py), and compare with the shipped plugin
(docs/bezierwaypoint.md).

State (2026-10-28): 46 of 48 annotated functions match; the image has the original size and
section layout, Rich header, exports, import directory and the Kernel/MSVCR71/KERNEL32 IAT order.
It is not identical yet:
  * the four property-class scalar deleting destructors (??_GCGroupProp .. ??_GCAllocStrProp) come
    out in the end phase in another order instead of right after Sub; that moves them and
    sBezier::sBezier .. GetLength, and puts the four ??1 imports of property.dll in another order;
  * BezierWP::BezierWP (instruction scheduling) and BezierWP::Load (register allocation; 6 bytes
    shorter, absorbed by the function alignment).
test_byte_identical is therefore an expected failure; test_residue_bounded and the structural
tests guard the rest.

Run: python -m pytest re/tests/test_relink_bezierwaypoint.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'bezierwaypoint.py')
ORIGINAL = r'E:\SH3\vanilla\steam\BezierWaypoint.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
KNOWN_RESIDUE = 857         # differing bytes (see the module docstring)
TEXT_RESIDUE = (0x100017a0, 0x10001c8d)   # Load .. BezierWP::BezierWP: every differing .text byte


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or BezierWaypoint.act missing')
class TestBezierWaypointRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('bw_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'BezierWaypoint.act')

    def _bytes(self):
        return open(ORIGINAL, 'rb').read(), open(self.rebuilt, 'rb').read()

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        a, b = self._bytes()
        self.assertEqual(a, b)

    def test_residue_bounded(self):
        a, b = self._bytes()
        self.assertEqual(len(a), len(b))
        diff = sum(1 for x, y in zip(a, b) if x != y)
        self.assertLessEqual(diff, KNOWN_RESIDUE, self.log)

    def test_text_residue_confined(self):
        """Every differing .text byte lies between Load and the end of the BezierWP constructor."""
        import pefile
        a, b = self._bytes()
        pe = pefile.PE(data=a)
        t = pe.sections[0]
        base = pe.OPTIONAL_HEADER.ImageBase + t.VirtualAddress
        for i in range(t.PointerToRawData, t.PointerToRawData + t.SizeOfRawData):
            if a[i] != b[i]:
                va = base + i - t.PointerToRawData
                self.assertTrue(TEXT_RESIDUE[0] <= va < TEXT_RESIDUE[1], hex(va))

    def test_headers_and_imports(self):
        """Rich header, PE header offset, section layout, exports, import DLL order, imported names,
        and the IAT order of every DLL but property.dll are exact."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual(a.sections[0].Misc_VirtualSize, b.sections[0].Misc_VirtualSize)
        exp = lambda pe: [(s.name, s.ordinal) for s in pe.DIRECTORY_ENTRY_EXPORT.symbols]   # addresses: see residue
        self.assertEqual(exp(a), exp(b))
        imp = lambda pe: [(d.dll, sorted(i.name for i in d.imports)) for d in pe.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual(imp(a), imp(b))
        iat = lambda pe: dict((d.dll, [i.name for i in d.imports]) for d in pe.DIRECTORY_ENTRY_IMPORT)
        ia, ib = iat(a), iat(b)
        for dll in (b'Kernel.dll', b'MSVCR71.dll', b'KERNEL32.dll'):
            self.assertEqual(ia[dll], ib[dll], dll)


if __name__ == '__main__':
    unittest.main()
