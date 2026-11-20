"""Whole-file rebuild of Particles.act from source: compile FastParticleGenerator.cpp,
ParticleGenerator.cpp and Placeholder.cpp (silenthunter3/src/Particles, /O2 /Ob1), link them with
Kernel.lib, a generated property.lib and the VC7.1 CRT (re/layouts/particles.py), and compare with
the Steam Particles.act (docs/particles.md).

State: see KNOWN_RESIDUE and docs/particles.md (Residue).  test_byte_identical is an expected
failure.

Run: python -m pytest re/tests/test_relink_particles.py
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

LAYOUT = os.path.join(RE, 'layouts', 'particles.py')
ORIGINAL = r'E:\SH3\vanilla\steam\Particles.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
KNOWN_RESIDUE = 41966                 # differing bytes (2026-11-10, sw2 pass: both copy ctors and ~ParticleGenerator MATCH (array new, the "?" name fallback), FPG Action 784 -> 298 byte diffs (reference to fMaxPointSize, array new); 42,025 rsw pass: the three generator ctors MATCH with descending zero loops, item 40; FPG Message as one else-if chain; 42,028 cps pass: PG BeforeRender's first VecScaleAdd takes the original block shape with a double scale, the function grows 9 bytes toward its original size: positional +126; 41,902 rb pass: `double r`/`double sn` in UpdateBitmapParticle/UpdateObjectParticle, item 32; 42,056 on 2026-11-10: InitParticle MATCH via codegen-recipes item 32; 42,059 on 2026-11-04: InitParticle's original 2pi constant, a positional shift from 41,252; docs/particles.md)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Particles.act missing')
class TestParticlesRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('particles_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'Particles.act')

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

    def test_residue_bounded(self):
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), KNOWN_RESIDUE, self.log)

    def test_headers_and_imports(self):
        """Rich header (entries and order), PE header offset, section table (names, addresses, raw
        sizes; .text/.rdata/.reloc VirtualSize differ), import directory (DLL order, every imported
        name with its hint; the IAT order of Kernel/property/MSVCR71 differs: open item), no exports."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        imp = lambda pe: [(d.dll, sorted((i.hint, i.name) for i in d.imports)) for d in pe.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual(imp(a), imp(b))
        iat = lambda pe: [(d.dll, [i.name for i in d.imports]) for d in pe.DIRECTORY_ENTRY_IMPORT if d.dll == b'KERNEL32.dll']
        self.assertEqual(iat(a), iat(b))
        self.assertFalse(hasattr(b, 'DIRECTORY_ENTRY_EXPORT'))
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual(a.sections[2].Misc_VirtualSize, b.sections[2].Misc_VirtualSize)   # .data + .bss

    def test_data_section(self):
        """.data is identical except the three .CRT$XCU initializer pointers (code addresses)."""
        import pefile
        a = pefile.PE(ORIGINAL).sections[2].get_data()
        b = pefile.PE(self.rebuilt).sections[2].get_data()
        diff = sorted(set(i // 4 * 4 for i in range(len(a)) if a[i] != b[i]))
        self.assertTrue(set(diff) <= {4, 8, 12}, [hex(0x1000e000 + i) for i in diff])


if __name__ == '__main__':
    unittest.main()
