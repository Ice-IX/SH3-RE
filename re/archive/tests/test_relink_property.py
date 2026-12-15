"""Whole-file rebuild of property.dll from source: compile property.cpp and Placeholder.cpp
(silenthunter3/src/property), link them with Kernel.lib and the VC7.1 CRT
(re/layouts/property.py), and compare with the shipped DLL (docs/property.md).

State (2026-10-27): 83 of 86 annotated functions match.  The image is not identical yet:
  * ??_ECRuntimeProps is 16 bytes longer (it register-caches __imp_??1sRuntimeClass; the
    original calls it directly, i.e. Kernel.h should declare ~sRuntimeClass as a noinline
    in-class body for clients, codegen-recipes.md item 1), which shifts everything after
    0x100028f0;
  * the original link did not fold the identical vftables of CAllocListProp and CListProp,
    the relink does (.rdata 0x24 bytes shorter, file 0x200 bytes shorter);
  * CArrayProp::StoreValue (register allocation) and CRuntimeProp::LoadValue (push order).
test_byte_identical is therefore an expected failure; test_residue_bounded guards the rest.

Run: python -m pytest re/tests/test_relink_property.py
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

LAYOUT = os.path.join(RE, 'layouts', 'property.py')
ORIGINAL = r'E:\SH3\GWX\property.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
KNOWN_RESIDUE = 1            # differing bytes: .reloc VirtualSize only (StoreValue fixed 2026-11-03, codegen-recipes #20; Kernel import hints from the image; ICF survivors FITTED, docs/property.md)
KNOWN_SIZE_DELTA = 0          # full size since the layout links with /OPT:REF only


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or property.dll missing')
class TestPropertyRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = os.path.join(r'E:\SH3\build\relink', 'test_prop_relink')   # fixed dir, reused: no %TEMP% growth
        os.makedirs(cls.out, exist_ok=True)
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'property.dll')

    def _diff(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        n = min(len(a), len(b))
        return sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b)), len(a) - len(b)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._diff()[0], 0, self.log)

    def test_residue_bounded(self):
        diff, delta = self._diff()
        self.assertLessEqual(abs(delta), KNOWN_SIZE_DELTA, self.log)
        self.assertLessEqual(diff, KNOWN_RESIDUE, self.log)

    def test_headers_and_imports(self):
        """Rich header, exports, import DLL order and imported names are exact (the order of the
        Kernel.dll imports is not: Kernel.h's inline operator new/delete make EngAlloc/EngFree the
        first externals of the object, see docs/property.md)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        imp = lambda pe: [(d.dll, sorted(i.name for i in d.imports)) for d in pe.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual(imp(a), imp(b))
        exp = lambda pe: [s.name for s in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))
        hints = lambda pe: [(d.dll, sorted((i.name, i.hint) for i in d.imports)) for d in pe.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual(hints(a), hints(b))


if __name__ == '__main__':
    unittest.main()
