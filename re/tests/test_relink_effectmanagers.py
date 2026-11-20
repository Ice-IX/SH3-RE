"""EffectManagers.act whole-file rebuild: compile the seven TUs and StdAfx.cpp (PCH)
(silenthunter3/src/EffectManagers), link them with Kernel.lib, generated
property.lib/StateMachine.lib/Utils.lib, msvcprt.lib, the VC7.1 CRT and kernel32.lib
(re/layouts/effectmanagers.py), and compare with the Steam EffectManagers.act
(docs/effectmanagers.md).

State (2026-10-28, second pass): MATCH_MIN annotated functions match (sh3match).  The relinked
file has the original size, section table (RVAs, raw sizes), .text and .rdata virtual sizes,
export table (the three TRuntime<...>::rtClass), import directory (DLL order, IAT positions,
every imported name with its hint) and the whole Rich header (Import0 200 with LightEffect.cpp's
phantom rand() caller).  The map<string, float> copies of the original (_Buynode calls operator new out of line)
come from CTimers::Start/IsElapsed being in-class inline virtuals.  The residue (RESIDUE_MAX bytes)
is .text only: emission order inside the objects, ICF survivor positions and non-matching
function sizes.  LightEffect.cpp as its own object (third pass) fixed the .CRT$XCU slots, .data/.bss
and the PE header offset.
test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_effectmanagers.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'effectmanagers.py')
ORIGINAL = r'E:\SH3\vanilla\steam\EffectManagers.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\EffectManagers'
TUS = [os.path.join(PROJECT, f) for f in ('EffectLauncher.cpp', 'InteriorEffectsManager.cpp', 'InteriorActions.cpp',
                                          'InteriorSMProxy.cpp', 'LightEffect.cpp', 'Timers.cpp',
                                          'TextureChanger.cpp')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 88                          # of 105 (EffectLauncher 11/14, InteriorEffectsManager 25/30,
                                        # InteriorActions 6/7, InteriorSMProxy 14/20, LightEffect 18/19,
                                        # Timers 5/5, TextureChanger 9/10)
RESIDUE_MAX = 14772                     # differing bytes (2026-11-04: 14,772, CInteriorTimers with its implicit destructor (vftable emission, effectmanagers.md); 16,033 HullIntegrity float atof; 16,436 third pass)
IMPORT0_MISSING = 0                     # Rich Import0: 200 (LightEffect.cpp's MSVCR71 phantom)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or EffectManagers.act missing')
class TestEffectManagersRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('effectmanagers_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'EffectManagers.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        self.assertEqual(len(a), len(b), self.log)
        diffs = sum(1 for i in range(len(a)) if a[i] != b[i])
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)

    def test_headers_exports_imports(self):
        """Rich header (Import0 count aside), section table (names, RVAs, raw sizes), export table,
        import directory (DLL order, IAT positions, names with hints)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        self.assertEqual(ra[0::2], rb[0::2])
        for i in range(0, len(ra), 2):
            if ra[i] == 0x10000:            # 1/0: Import0
                self.assertEqual(ra[i + 1] - rb[i + 1], IMPORT0_MISSING)
            else:
                self.assertEqual(ra[i + 1], rb[i + 1])
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        exp = lambda pe: [(e.name, e.ordinal) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)


if __name__ == '__main__':
    unittest.main()
