"""Whole-file rebuild of movietex.act from source: compile movietex.cpp and Placeholder.cpp
(silenthunter3/src/movietex), link them with Kernel.lib, the PSDK Vfw32.Lib, a generated
binkw32.lib (comp.id 25/9466) and property.lib and the VC7.1 CRT (re/layouts/movietex.py), and
compare with the Steam movietex.act (docs/movietex.md).

State (2026-10-28): 30 of 31 annotated functions match; the image differs in 50 bytes, all inside
movietex::Action (0x10001c30-0x100028ac): its stack slot assignment (which locals share a
4-byte frame slot) and the operand order of two imul instructions.  The function has the original
size, so every other byte of the file (headers, Rich header, imports/IAT order, exports, .rdata,
.data, .reloc, every other function and the CRT) is identical.
test_byte_identical is therefore an expected failure; test_residue_only_in_action guards the rest.

Run: python -m pytest re/tests/test_relink_movietex.py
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

LAYOUT = os.path.join(RE, 'layouts', 'movietex.py')
ORIGINAL = r'E:\SH3\vanilla\steam\movietex.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
ACTION = (0x10001c30, 0x100028ac)     # movietex::Action incl. its switch jump table
KNOWN_RESIDUE = 50                    # differing bytes, all inside ACTION


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or movietex.act missing')
class TestMovietexRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('movietex_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'movietex.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._diffs()[0], [], self.log)

    def test_residue_only_in_action(self):
        from image import Image
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), KNOWN_RESIDUE, self.log)
        name, va, vs, raw, rs = Image(ORIGINAL).section('.text')
        outside = [i for i in diffs if not (raw <= i < raw + rs and ACTION[0] <= va + i - raw < ACTION[1])]
        self.assertEqual(outside, [], 'differences outside movietex::Action: %s' % [hex(i) for i in outside[:16]])

    def test_headers_imports_exports(self):
        """Rich header and PE header offset, import directory, every DLL's IAT order with hints,
        export names/ordinals/addresses."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        imp = lambda pe: [(d.dll, [(i.address, i.hint, i.name) for i in d.imports]) for d in pe.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual(imp(a), imp(b))
        exp = lambda pe: [(s.name, s.ordinal, s.address) for s in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))


if __name__ == '__main__':
    unittest.main()
