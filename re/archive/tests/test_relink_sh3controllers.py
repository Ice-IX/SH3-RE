"""Relink harness of SH3Controllers.act (layouts/sh3controllers.py, docs/sh3controllers.md).

State (2026-10-28, first pass): the plugin's own bytes are one blob (tools/cb_actblob.py); the
libraries, CRT, thunks, import directory and exports come from link.exe.  Same size, section
table, import DLL order, imported names with hints and export names as the original.  The residue
(RESIDUE_MAX bytes) is the IAT order inside property/StateMachine/FileManager/Utils/MSVCR71
(70 slots and the code operands that address them): the 65 phantom imports of the Rich header are
modelled as MSVCP71 imports only (FITTED), their real split over the DLLs is open
(tools/cb_phsearch.py).  test_byte_identical is an expected failure.  Reconstructed TUs (TUS) are
checked by sh3match (MATCH_MIN) and their MATCH functions are spliced into the relink (SPLICED_MIN).
2026-11-03 fourth pass: 16 TUs, 161 MATCH functions spliced, residue unchanged (docs/sh3controllers.md).
2026-11-03 fifth pass: 41 TUs (every .cpp of the project), 436 MATCH functions spliced, residue
unchanged.  The from-source link is test_relink_sh3controllers_src.py.

Run: python -m pytest re/tests/test_relink_sh3controllers.py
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
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'sh3controllers.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Controllers.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Controllers'
TUS = [os.path.join(PROJECT, f) for f in sorted(f for f in os.listdir(PROJECT) if f.endswith('.cpp'))] if os.path.isdir(PROJECT) else []
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 535                         # 2026-11-10 (sw2 pass: EnvData copy ctor, CSensorData list ctor, CRadarView::AddContact); 532 2026-11-10 (rsw pass: TRuntime/Kernel opt-ins for ShellManager, SensorData, RadarView, ShiftTexture, Flag, ctors; docs/sh3controllers.md "rsw pass"); 501 2026-11-10 (scs3 pass: BirdCtrl's constructors, Scatter, SyncPositions, GetCenter, FindBirdUnit, BirdAhead; Focusable3DObj CreateInstance/RayPlane; Flag); 492 2026-11-09 (scs2 pass: WaterInteraction/SynchroMesh Actions, UnitMark::BeforeRender, Focusable3DObj::HitTest, ...); 485 2026-11-04 (gap2 annotations: SensorData TRuntime members, $E initializers, ??_H, asin; residue 813); 469 (scs pass: RadarView, SensorData, ShellCounter, the Actions); 436 fifth pass
SPLICED_MIN = 535                       # 535 (sw2 pass); 532 (rsw pass); 501 (scs3 pass); 492 (scs2 pass); 485 (gap2 annotations); MATCH functions spliced into the relink (cb_actblob splice_tus)
RESIDUE_MAX = 813                     # differing bytes (relink.py, 2026-10-28, blob harness)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Controllers.act missing')
class TestSH3ControllersRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3controllers_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Controllers.act')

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
        self.assertLessEqual(len(diffs), RESIDUE_MAX, self.log)

    def test_headers_imports_exports(self):
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) +
                          ((s.Misc_VirtualSize,) if not s.Name.startswith(b'.reloc') else ()) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)
        exp = lambda pe: [(e.name, e.address) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(exp(a), exp(b))

    def test_spliced(self):
        import json
        p = os.path.join(self.out, 'SH3Controllers_blob_splice.json')
        self.assertTrue(os.path.exists(p), self.log)
        s = json.load(open(p))
        self.assertGreaterEqual(s['functions'], SPLICED_MIN, s)
        self.assertEqual(s['not_bound'], 0, s)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)


if __name__ == '__main__':
    unittest.main()
