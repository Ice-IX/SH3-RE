"""Sound.act FROM-SOURCE link (re/layouts/sound_src.py; docs/sound.md, "Fourth pass"): the 10 game
TUs of src/Sound compiled as written (DIFF and STUB functions included) plus the FITTED
Placeholder.cpp (dead callers of the 7 phantom imports), linked with the import libraries and the
VC7.1 CRT.  The third-party code stays original bytes for good, as FITTED blobs: the code after the
game TUs (the DirectX SDK wave reader and mpglib, SND_TAIL), the floating-point constant pool
(SND_POOL), the VC6-built Ogg Vorbis/EAX library (SND_VORBIS) and libogg's bitwise.c (SND_OGG).
The hybrid relink (original bytes + spliced MATCH functions) is test_relink_sound.py.

State (2026-11-04, scs pass): 217,088 bytes, the original's size (2026-11-03: 208,896); .data has
the original's size, .text is 0xc0 short; same section names; the import directory has the same DLL
order and every import name with its hint (MSVCR71 `_purecall` came with the abstract CSoundFile
vftable); Rich Import0 is 141 as in the original (the placeholder
reproduces the 7 phantoms); the export names (in order) and the module name are the original's.
The Rich header's object counts differ (blobs stand for several objects).  The residue (differing
bytes, RESIDUE_MAX) measures the DIFF/STUB functions and everything they shift.
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_sound_src.py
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

LAYOUT = os.path.join(RE, 'layouts', 'sound_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\Sound.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 146000                    # 145,205 (2026-11-10, psw3 pass: implicit ~SSourceData, ??_G/??_ESSourceData shorter; positional); 146,913 (2026-11-10, cps pass: InitBufferDesc/SafeRelease with the standard convention, Play, SMicrophone::Action); 147,879 (2026-11-10, rb pass: LoadDirectory at its original size, Playlist +16 instead of +32; positional +1,217: the later TUs now sit at -0x20, the error cancellation of the Playlist excess is gone); 146,662 (2026-11-10, scs3 pass: Mp3Stream and SdPlaylist at their original sizes, Playlist +32 (LoadDirectory, PrepareSound); positional, +85 against 146,577); 146,577 (2026-11-09, scs2 pass: .text 0x1cfcb of 0x1cffb; positional: an intermediate state measured 67,109); 148,997 (2026-11-04: CSSource, the file readers and SoundSourceCtl::Action written; the file has the original size); 179,852 + 8,192 size difference before
IMPORTS_MISSING = set()                 # _purecall came with the abstract CSoundFile vftable (2026-11-04)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or Sound.act missing')
class TestSoundSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sound_src_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'Sound.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def _pe(self):
        import pefile
        return pefile.PE(ORIGINAL), pefile.PE(self.rebuilt)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log[-3000:])

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        n = min(len(a), len(b))
        diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log[-3000:])

    def test_same_size(self):
        """Since 2026-11-04 the from-source file has the original's size (no STUB-sized gap left)."""
        self.assertEqual(len(self._read(ORIGINAL)), len(self._read(self.rebuilt)))

    def test_section_names(self):
        a, b = self._pe()
        self.assertEqual([s.Name for s in a.sections], [s.Name for s in b.sections])

    def test_imports(self):
        """DLL order; every import name with its hint, except IMPORTS_MISSING."""
        a, b = self._pe()
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        missing = set()
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            sa = set((i.name, i.hint) for i in da.imports)
            sb = set((i.name, i.hint) for i in db.imports)
            self.assertEqual(sb - sa, set(), da.dll)
            missing |= set((da.dll, n) for n, h in sa - sb)
        self.assertEqual(missing, IMPORTS_MISSING)

    def test_rich_import0(self):
        """Import0 141 = 134 imports + 7 phantoms (Placeholder.cpp)."""
        a, b = self._pe()
        imp0 = lambda pe: dict(zip(pe.parse_rich_header()['values'][0::2],
                                   pe.parse_rich_header()['values'][1::2])).get(0x10000)
        self.assertEqual(imp0(a), imp0(b))

    def test_exports(self):
        """Module name and every export name (in order)."""
        a, b = self._pe()
        self.assertEqual(a.DIRECTORY_ENTRY_EXPORT.name, b.DIRECTORY_ENTRY_EXPORT.name)
        self.assertEqual([e.name for e in a.DIRECTORY_ENTRY_EXPORT.symbols],
                         [e.name for e in b.DIRECTORY_ENTRY_EXPORT.symbols])


if __name__ == '__main__':
    unittest.main()
