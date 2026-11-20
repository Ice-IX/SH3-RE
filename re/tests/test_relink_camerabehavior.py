"""Relink harness of CameraBehavior.act (layouts/camerabehavior.py, docs/camerabehavior.md).

State (2026-10-28, first pass): the plugin's own bytes are one blob (tools/cb_actblob.py); the
libraries, the CRT, the import directory, the thunks and the exports come from link.exe, and the
relink is byte-identical.  Modelled: the import pull order (hint/name table), 1 CameraManager.act
+ 5 Kernel.dll phantom imports (IAT qsort; names FITTED), __fltused (aligns _ftol2), the .reloc
VirtualSize (329 relocations of discarded COMDATs, FITTED count), the export module name.
The 20 TUs (2026-11-03, fifth pass: all written) are checked by sh3match (MATCH_MIN); their MATCH functions are spliced into
the relink (bytes verified, relocations from the compiled objects: SPLICED_MIN), which keeps the
image byte-identical.  The TU-level splice (tools/cb_splice.py, CB_COMPILED) is opt-in.

Run: python -m pytest re/tests/test_relink_camerabehavior.py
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

LAYOUT = os.path.join(RE, 'layouts', 'camerabehavior.py')
ORIGINAL = r'E:\SH3\vanilla\steam\CameraBehavior.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\camera\CameraBehavior'
TUS = [os.path.join(PROJECT, t + '.cpp') for t in ('AxisRender', 'AxisRotation', 'CameraEffects', 'CameraParams',
                                                        'CameraPositioner', 'CommandForward', 'EditObjPos',
                                                        'ElasticPendulum', 'FollowPath', 'FollowPathMonitor',
                                                        'FollowPathMsgMonitor', 'FreeMove', 'HideObj', 'Optical',
                                                        'ReportCamera', 'RestrictedRotation', 'ShocksCollision',
                                                        'Spherical', 'Springs', 'SubFolow')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 373                         # 373 (2026-11-10, sw2 pass: SubFolow CreateInstance (extra_starts: the thunk run at 0x1000b1fa), AxisRender Render, ShocksCollision OnCollision x2); 369 (2026-11-10, rsw pass: constructor store order, TRUNTIME_CFG_ALL_FIRST, switch/loop forms, .bss names, NaN fixes in Optical/ElasticPendulum); 342 (2026-11-10, cps pass: FreeMove Initialize, RestrictedRotation SetFromTarget, the ??_E of FreeMove/FollowPath/Optical via KERNEL_CTL_DTOR_SPEC, the AxisRotation TConfiguratorCtl dtor annotated); 336 (2026-11-10, x87 pass, codegen-recipes item 32: AxisRotation::Action, CMechPendulum::Action); 334 (cbr pass: AxisRotation Reset, ReportCamera ??_G, RestrictedRotation Action, CMechPendulum::Init, two initializers); 328 (2026-11-04, gap2 pass: exact compiler-generated matches annotated); 325 (CCameraParams::Apply, literal_scan pass) of 373 annotated (20 TUs, 2026-11-03, fifth pass)
SPLICED_MIN = 373                       # 373 (2026-11-10, sw2 pass); 369 (2026-11-10, rsw pass); 342 (2026-11-10, cps pass); 336 (2026-11-10, x87 pass); 334 (cbr pass); 328 (2026-11-04, gap2 pass); MATCH functions spliced into the relink (cb_actblob splice_tus)
RESIDUE_MAX = 0                         # differing bytes (relink.py, 2026-10-28, blob harness)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or CameraBehavior.act missing')
class TestCameraBehaviorRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('camerabehavior_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'CameraBehavior.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    def test_byte_identical(self):   # holds for the blob harness; expected to fail once TUs replace blob ranges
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
        p = os.path.join(self.out, 'CameraBehavior_blob_splice.json')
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
