"""Whole-file rebuild of CameraManager.act from source: compile CameraManager.cpp,
GameCameras.cpp and Placeholder.cpp (silenthunter3/src/camera), link them with Kernel.lib,
generated property.lib/Utils.lib and the VC7.1 CRT (re/layouts/cameramanager.py), and compare
with the Steam CameraManager.act (docs/cameramanager.md).

State (2026-10-28): CameraManager.cpp 30/30, GameCameras.cpp 25/32 annotated functions match.
The image has the original file size, Rich header, import directory (DLL order, names, hints),
.rdata/.data/.reloc sizes and export names; the residue (RESIDUE_MAX bytes) comes from
GameCameras.obj (.text longer: ~CCamUserData/the configurator ??_G, the CRuntimeCamUserData
in-class run, see the doc), the ICF survivors that this shifts (GetClassID, the sweeper ??_G) and
the Kernel/property IAT order.  test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_cameramanager.py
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

LAYOUT = os.path.join(RE, 'layouts', 'cameramanager.py')
ORIGINAL = r'E:\SH3\vanilla\steam\CameraManager.act'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 4803                    # differing bytes (relink.py, 2026-11-21 P2: TConfiguratorCtl::Accept, ??_GsPtrList, ??_GCCamUserData now MATCH (TRUNTIME_ACCEPT_EXPR, implicit ~sPtrList), +290 by placement; 4513 on 2026-11-04: runtime-class name at the definition; 4923 before, 6302 before the FITTED ICF node)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or CameraManager.act missing')
class TestCameraManagerRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('cameramanager_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'CameraManager.act')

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
        """Rich header, PE header offset, section sizes except .text, import directory (DLL order,
        imported names and hints, IAT order of Utils/MSVCR71/KERNEL32), export names."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        # .reloc VirtualSize is excepted (2026-11-04): ours has 8 more fixups than the original (the
        # GameCameras emission order, docs/cameramanager.md), so its size follows the per-page padding
        # parity, 1142 against 1144 since the runtime-class name moved to the definition
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) +
                          ((s.Misc_VirtualSize,) if not s.Name.startswith((b'.text', b'.reloc')) else ()) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)
            if da.dll not in (b'Kernel.dll', b'property.dll'):
                self.assertEqual([(i.address, i.name) for i in da.imports],
                                 [(i.address, i.name) for i in db.imports], da.dll)
        exp = lambda pe: sorted(s.name for s in pe.DIRECTORY_ENTRY_EXPORT.symbols)
        self.assertEqual(exp(a), exp(b))


if __name__ == '__main__':
    unittest.main()
