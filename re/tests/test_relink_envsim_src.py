"""EnvSim.act FROM-SOURCE link (re/layouts/envsim_src.py; docs/envsim.md, "Fifth pass"): every
game TU of silenthunter3/src/EnvSim compiled as written (STUBs included) plus the four FITTED
placeholder objects (dead callers of the phantom imports), linked with the import libraries and
the VC7.1 CRT.  No blobs.  The hybrid relink (original bytes + spliced MATCH functions) is
test_relink_envsim.py.

State (2026-11-02, fifth pass): the file is 81,920 bytes against 147,456 (the STUB functions and
the unrecovered .data tables are missing), so the residue (RESIDUE_MAX, differing bytes counted
over the longer file) mostly measures what is not reconstructed.  What holds: the section names
and order, the Rich record set apart from Import0 (24 C++ objects with the placeholders), the
import DLL order as a subsequence of the original's (FileManager.dll's only import is called by a
STUB) and every import name/hint (since the seventh pass also ??1IBaseObject's absence: the
MSGNET_INLINE_IBASEOBJECT_DTOR opt-in of IMessageNet.h).  test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_envsim_src.py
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

LAYOUT = os.path.join(RE, 'layouts', 'envsim_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\EnvSim.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 107320                    # 107,306 on 2026-11-26 (CGameEventListener's 4th slot OnEvent3, the original's: the crash fix shifts .rdata by one slot); 106,959 on 2026-11-25 (stage 1 fixes, functionally verified: sky entry, sun/moon equality, DisableTransparentSorting AfterRender; docs/dll-rebuild); 105,870 (2026-11-09, second size pass: ShipWakeRender::BeforeRender at the original size (clamp macro, the view vector in two steps); .text 0x1389b, symdiff 21,399); 105,904 (2026-11-04: DayFraction = the lunation phase (behaviour fix), SplitDate, SetZone/MoveToLongitude at the original size; shift-free tools/symdiff.py code 22,279 -> 22,179, the rise is positional); 105,874 (2026-11-04, literal_scan constant fixes: .text 0x1383b, closer to 0x139ab; positional shift only); 105,501 differing bytes (2026-11-03, .text gap pass: .text 0x1380b; 105,859 seventh pass; 138,258 sixth pass; 139,843 first from-source link)
IMPORT0 = 0x10000                       # Rich comp.id 1/0: imports (not compared: STUBs call fewer)
KNOWN_EXTRA_IMPORTS = set()                 # ??1IBaseObject gone (MSGNET_INLINE_IBASEOBJECT_DTOR, seventh pass)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or EnvSim.act missing')
class TestEnvSimSourceLink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('envsim_src_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'EnvSim.act')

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

    def test_sections(self):
        a, b = self._pe()
        self.assertEqual([s.Name for s in a.sections], [s.Name for s in b.sections])

    def test_rich_records(self):
        """The Rich record set without Import0: compilers, CRT objects, the 24 C++ objects."""
        a, b = self._pe()
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        ra = sorted(r for r in zip(ra[0::2], ra[1::2]) if r[0] != IMPORT0)
        rb = sorted(r for r in zip(rb[0::2], rb[1::2]) if r[0] != IMPORT0)
        self.assertEqual(ra, rb)

    def test_imports(self):
        """DLL order (a subsequence of the original's) and every import name with its hint."""
        a, b = self._pe()
        order = [d.dll for d in a.DIRECTORY_ENTRY_IMPORT]
        got = [d.dll for d in b.DIRECTORY_ENTRY_IMPORT]
        it = iter(order)
        self.assertTrue(all(d in it for d in got), (order, got))
        orig = set((d.dll.decode(), i.name, i.hint) for d in a.DIRECTORY_ENTRY_IMPORT for i in d.imports)
        extra = set((d.dll.decode(), i.name) for d in b.DIRECTORY_ENTRY_IMPORT for i in d.imports
                    if (d.dll.decode(), i.name, i.hint) not in orig)
        self.assertTrue(extra <= KNOWN_EXTRA_IMPORTS, extra)


if __name__ == '__main__':
    unittest.main()
