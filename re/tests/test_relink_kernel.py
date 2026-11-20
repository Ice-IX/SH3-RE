"""Whole-file relink of Kernel.dll (re/layouts/kernel.py, docs/kernel.md "Whole-file relink").

Two configurations are linked, each in its own process (the layout reads KERNEL_COMPILED at
import):
  * KERNEL_COMPILED=none: every game TU is a blob piece.  This checks the harness itself (blob
    relocations from .reloc and refs.tsv, d3dx9/cServer pieces, the msvcrt members and import
    libraries pulled in the original order, POST, the .reloc reserve).  The residue (410
    bytes) is the IAT order only: the original loaded 117 import members, 24 of them discarded
    "phantoms" that change link's qsort, and their placement is not known yet (docs/kernel.md).
  * the default configuration (layout DEFAULT_COMPILED): the written TUs compiled with /GL and
    linked /LTCG, blob pieces for the rest.  Its residue is large while the TUs are partial;
    the bound only guards against regressions.

Takes about a minute.  Skipped when the toolchain or the original DLL is missing.

Run: python -m pytest re/tests/test_relink_kernel.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).  The test sets KERNEL_COMPILED, KERNEL_D3DX and KERNEL_OUT for
its relink.py child processes.
"""
import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402

LAYOUT = os.path.join(RE, 'layouts', 'kernel.py')
ORIGINAL = r'E:\SH3\GWX\Kernel.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')

BLOB_RESIDUE = 450           # measured 410 (2026-10-28): the IAT order only
LIB_RESIDUE = 150000         # measured 136,715 (2026-10-28): all-blob game, the real d3dx9.lib (KERNEL_D3DX=lib); the compiled lib number (header_guard info) is a filler + end-pin measurement build
DEFAULT_RESIDUE = 130000     # measured 109,348 (2026-11-05, all ten TUs /GL, d3dx blob; measurement build: fillers + end pin)


def relink(compiled, d3dx=None):
    # a private scratch directory under the build tree (relinktmp): concurrent runs (header_guard,
    # other agents) must not share one
    out = relinktmp.mkdtemp('kernel_%s%s_' % (compiled or 'default', '_d3dx' + d3dx if d3dx else ''))
    env = dict(os.environ, KERNEL_OUT=out)
    env.pop('KERNEL_D3DX', None)
    if d3dx:
        env['KERNEL_D3DX'] = d3dx
    if compiled is None:
        env.pop('KERNEL_COMPILED', None)
    else:
        env['KERNEL_COMPILED'] = compiled
    p = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'relink.py'), LAYOUT, '--out', out],
                       capture_output=True, text=True, env=env)
    return p.returncode, p.stdout + p.stderr, os.path.join(out, 'Kernel.dll')


def residue(path):
    with open(ORIGINAL, 'rb') as f:
        a = f.read()
    with open(path, 'rb') as f:
        b = f.read()
    return sum(1 for x, y in zip(a, b) if x != y) + abs(len(a) - len(b))


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Kernel.dll missing')
class TestKernelRelinkBlobs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rc, cls.log, cls.dll = relink('none')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.dll), self.log)

    def test_residue_bound(self):
        self.assertLessEqual(residue(self.dll), BLOB_RESIDUE, self.log)

    def test_relocations_and_layout(self):
        """Every base relocation of the original is reproduced and every section starts and
        ends where the original's does."""
        import pefile
        a, b = pefile.PE(ORIGINAL), pefile.PE(self.dll)

        def rel(pe):
            return {e.rva for blk in pe.DIRECTORY_ENTRY_BASERELOC for e in blk.entries if e.type == 3}

        self.assertEqual(rel(a), rel(b))
        sa = [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData) for s in a.sections]
        sb = [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData) for s in b.sections]
        self.assertEqual(sa, sb)


D3DX_LIB = r'E:\tools\dxsdk_2003\Lib\d3dx9.lib'


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK) and os.path.exists(D3DX_LIB),
                     'toolchain, Kernel.dll or the DirectX 9.0a SDK missing')
class TestKernelRelinkD3DXLib(unittest.TestCase):
    """All game TUs as blobs, D3DX from the real DirectX 9.0a d3dx9.lib (docs/kernel.md, "The
    real d3dx9.lib").  Sections, .reloc reserve and the imported names are the original's; the
    residue is link's COMDAT/ICF choices that need the game's /GL objects (D3DX's sse/sse2 twins,
    the game's __real@ constants) and the IAT order."""
    @classmethod
    def setUpClass(cls):
        cls.rc, cls.log, cls.dll = relink('none', 'lib')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.dll), self.log)

    def test_residue_bound(self):
        self.assertLessEqual(residue(self.dll), LIB_RESIDUE, self.log)

    def test_text_reloc_and_imports(self):
        import pefile
        a, b = pefile.PE(ORIGINAL), pefile.PE(self.dll)
        for name in (b'.text', b'.reloc'):
            sa = [s.Misc_VirtualSize for s in a.sections if s.Name.rstrip(b'\0') == name]
            sb = [s.Misc_VirtualSize for s in b.sections if s.Name.rstrip(b'\0') == name]
            self.assertEqual(sa, sb, name)

        def imports(pe):
            return {(i.dll.lower(), s.name) for i in pe.DIRECTORY_ENTRY_IMPORT for s in i.imports}

        self.assertEqual(imports(a), imports(b))


SYMDIFF_CODE_MAX = 17100      # measured 16,838 (2026-11-05); an LTCG inline-budget flip adds ~2,500


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK) and os.path.exists(D3DX_LIB),
                     'toolchain, Kernel.dll or the DirectX 9.0a SDK missing')
class TestKernelInlineBudget(unittest.TestCase):
    """All ten TUs /GL, real d3dx9.lib: the shift-free code residue (kernel_symdiff) guards the
    LTCG whole-link inline budget (docs/kernel.md "LTCG inline budget": margin 1 after the last
    first-object functions).  One more live function trips it: sKeyController's ctor, Sweep,
    Rotate/FindByID stop being inlined as in the original and symdiff code jumps by ~2,500.
    Remove invented helpers (or new code) before adding functions."""
    @classmethod
    def setUpClass(cls):
        cls.rc, cls.log, cls.dll = relink('all', 'lib')

    def test_symdiff_code(self):
        import kernel_symdiff
        r = kernel_symdiff.measure(self.dll)
        self.assertLessEqual(r['code'], SYMDIFF_CODE_MAX,
                             'symdiff code %d: LTCG inline-budget flip? (docs/kernel.md)' % r['code'])
        self.assertEqual(r['code_missing'], 0)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Kernel.dll missing')
class TestKernelRelinkDefault(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rc, cls.log, cls.dll = relink(None)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.dll), self.log)

    def test_residue_bound(self):
        self.assertLessEqual(residue(self.dll), DEFAULT_RESIDUE, self.log)

    @unittest.expectedFailure   # partial TUs, blob/LTCG mixing, IAT order (see the module docstring)
    def test_byte_identical(self):
        self.assertEqual(residue(self.dll), 0, self.log)
        self.assertEqual(self.rc, 0, self.log)


if __name__ == '__main__':
    unittest.main()
