"""Whole-file rebuild of FileManager.dll from source: compile the ten TUs of
silenthunter3/src/FileManager (no PCH) plus Placeholder.cpp, link them with the import
libraries and the VC7.1 CRT (re/layouts/filemanager.py) and compare with the Steam original
E:\\SH3\\vanilla\\steam\\FileManager.dll (docs/filemanager.md).

State (2026-10-28): the link succeeds; the file size, the Rich header, the 200 export names and
ordinals, the import directory (DLL order, every import name, and the IAT order of KERNEL32,
USER32, MSVCP71 and MSVCR71) are identical; every /OPT:ICF survivor and the .reloc VirtualSize
are the original's (Placeholder.cpp, linked first, holds fitted dead code).  The image is NOT
byte-identical: three functions do not match yet (OpenBigFile, CreateIniData,
CLocalProto::FileRead; register allocation), plus the .reloc block entries of CreateIniData's
relocation sites.  617 differing bytes.
test_residue_bound guards that figure: lower RESIDUE whenever the rebuild gets closer.

Takes ~15 s (eleven cl runs and one link).  Skipped when the toolchain or the DLL is missing.

Run: python -m pytest re/tests/test_relink_filemanager.py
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

LAYOUT = os.path.join(RE, 'layouts', 'filemanager.py')
ORIGINAL = r'E:\SH3\vanilla\steam\FileManager.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')

RESIDUE = 595               # differing bytes reported by relink.compare (2026-11-03; 37573 -> 28818 -> 21541 -> 21153 -> 6067 -> 4908 -> 949 -> 617 -> 595: FileRead, codegen-recipes #20)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or FileManager.dll missing')
class TestFileManagerRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.relink = relink
        cls.out = relinktmp.mkdtemp('filemanager_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'FileManager.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    def test_size(self):
        self.assertEqual(os.path.getsize(ORIGINAL), os.path.getsize(self.rebuilt))

    def test_rich_header(self):
        """14 C++ objects (Placeholder.cpp), 4 oldnames aliases, USER32 import lib 93/2067."""
        import pefile
        a = pefile.PE(ORIGINAL, fast_load=True)
        b = pefile.PE(self.rebuilt, fast_load=True)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)

    def test_exports(self):
        """Same 200 export names (dllexport, no .def), ordinals in name order."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ea = [(s.ordinal, s.name) for s in a.DIRECTORY_ENTRY_EXPORT.symbols]
        eb = [(s.ordinal, s.name) for s in b.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(ea, eb)

    def test_imports(self):
        """DLL order and import names; IAT order for all DLLs but Kernel.dll (FindByName and
        ~sRefTarget are pulled in the other order: IniFile.obj emits ??_GCIniFileRef early)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ia = [(e.dll, [i.name for i in e.imports]) for e in a.DIRECTORY_ENTRY_IMPORT]
        ib = [(e.dll, [i.name for i in e.imports]) for e in b.DIRECTORY_ENTRY_IMPORT]
        self.assertEqual([d for d, _ in ia], [d for d, _ in ib])
        for (da, na), (db, nb) in zip(ia, ib):
            self.assertEqual(sorted(na), sorted(nb), da)
            if da != b'Kernel.dll':
                self.assertEqual(na, nb, da)

    def test_residue_bound(self):
        out = io.StringIO()
        n = self.relink.compare(ORIGINAL, self.rebuilt, out)
        self.assertLessEqual(n, RESIDUE, out.getvalue())

    @unittest.expectedFailure   # 3 DIFF functions (OpenBigFile, CreateIniData, FileRead) (module docstring, docs/filemanager.md)
    def test_byte_identical(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(a, b)


if __name__ == '__main__':
    unittest.main()
