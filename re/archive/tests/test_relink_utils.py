"""Utils.dll whole-file rebuild (re/layouts/utils.py, docs/utils.md).

Every translation unit exists (layouts/utils.py MISSING is empty) and the whole file links
from source (13 TUs + StdAfx.cpp + the discarded RuntimeCtl.cpp + Utils.rc; InitManager.cpp
uses the PCH).  The image is not byte-identical yet: the remaining residue comes from the IAT
order, function order inside some objects, register allocation in a few functions and the sizes
of MergeDatFiles (Language.cpp) and IntersectBBwithBB (Geometry.cpp).
test_function_matches guards the per-TU match counts, test_residue_bound the size of the
residue, test_rich_and_load_order the Rich header's import count and the hint/name (load) order
of the imports that RuntimeCtl.cpp decides, and test_byte_identical stays an expected failure.

Run: python -m pytest re/tests/test_relink_utils.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py).
"""
import os
import re
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Utils'
ORIGINAL = r'E:\SH3\GWX\Utils.dll'
SH3MATCH = os.path.join(RE, 'tools', 'sh3match.py')
RELINK = os.path.join(RE, 'tools', 'relink.py')
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
# private output dir per test process (a shared build\relink\utils collides with
# concurrent manual relinks: C1083/LNK1104 permission errors)
BUILD = relinktmp.mkdtemp('utils_relink_')
EXPECTED = {'DatStream.cpp': 12, 'Utils.cpp': 1, 'GameplaySettings.cpp': 15, 'InitManager.cpp': 30,
            'ObjectUtils.cpp': 10, 'Language.cpp': 8, 'MiniDumper.cpp': 1, 'CString.cpp': 13,
            'Geometry.cpp': 9, 'ObjectLibrary.cpp': 26, 'TimeCompr.cpp': 33, 'Log.cpp': 2,
            'VarSet.cpp': 24}
RESIDUE_MAX = 7410              # differing bytes reported by relink.py: 7,404 on 2026-11-25 (stage 1 FUNC-EQ fixes, functionally verified; docs/dll-rebuild); 7,338 on 2026-11-03 (7378 before CString(int)'s swapped memset arguments; docs/utils.md; 8829 before the Placeholder3 refit to the image-derived ICF want, 9962 before the head-node _Buynode PCH fit, 25945 before the second pass)


def relink():
    out = subprocess.run([sys.executable, RELINK, os.path.join(RE, 'layouts', 'utils.py'),
                          '--out', BUILD], capture_output=True, text=True)
    m = re.search(r'(\d+) differing bytes', out.stdout + out.stderr)
    return (int(m.group(1)) if m else (0 if 'identical' in (out.stdout + out.stderr).lower() else None)), out


@unittest.skipUnless(os.path.exists(ORIGINAL), 'Utils.dll missing')
class TestUtilsRebuild(unittest.TestCase):
    def test_function_matches(self):
        for tu, want in EXPECTED.items():
            out = subprocess.run([sys.executable, SH3MATCH, os.path.join(PROJECT, tu)],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            self.assertGreaterEqual(int(m.group(1)), want, '%s: %s' % (tu, m.group(0)))

    def test_source_complete(self):
        import importlib.util
        spec = importlib.util.spec_from_file_location('layout', os.path.join(RE, 'layouts', 'utils.py'))
        lay = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(lay)
        self.assertEqual(lay.MISSING, [])

    def test_residue_bound(self):
        n, out = relink()
        self.assertIsNotNone(n, out.stdout + out.stderr)
        self.assertLessEqual(n, RESIDUE_MAX, out.stdout[-2000:])

    def test_rich_and_load_order(self):
        """The discarded RuntimeCtl.obj: 241 import members (Rich 1/0) and the original's
        hint/name order of Kernel's sRuntimeInstance virtuals, MSVCP71 and MSVCR71's head."""
        import importlib.util
        import pefile
        n, out = relink()
        self.assertIsNotNone(n, out.stdout + out.stderr)
        spec = importlib.util.spec_from_file_location('layout', os.path.join(RE, 'layouts', 'utils.py'))
        lay = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(lay)
        built = os.path.join(BUILD, 'Utils.dll')
        rich = {}
        for path in (ORIGINAL, built):
            rich[path] = [e for e in lay.rich_entries(open(path, 'rb').read()) if e[0] == 1]
        self.assertEqual(rich[built], rich[ORIGINAL])

        def load_order(path):
            pe = pefile.PE(path)
            hn = sorted((i.hint_name_table_rva, d.dll.decode(), i.name.decode())
                        for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.name)
            pe.close()
            res = {}
            for _, dll, name in hn:
                res.setdefault(dll, []).append(name)
            return res
        a, b = load_order(ORIGINAL), load_order(built)
        self.assertEqual(b['MSVCP71.dll'], a['MSVCP71.dll'])
        self.assertEqual(b['Kernel.dll'][:6], a['Kernel.dll'][:6])
        self.assertEqual(b['Kernel.dll'][11:], a['Kernel.dll'][11:])     # FadeObject's imports
        self.assertEqual(b['MSVCR71.dll'][:8], a['MSVCR71.dll'][:8])

    def test_icf_layout(self):
        """Every /OPT:ICF fold group keeps the original's copy (tools/ut_icf.py against
        ut_icf_want.json, derived from the original image by icf_want_from_image.py; the
        Placeholder3.obj fit: re-fit with ut_icfplace.py after any code COMDAT change)."""
        n, out = relink()
        self.assertIsNotNone(n, out.stdout + out.stderr)
        import json
        import ut_icf
        secs, owner, aux = ut_icf.model(BUILD)
        # Stage 1 (2026-11-25): the one _Tree _Rrotate / _Min order pair moved by the functionally verified
        # FUNC-EQ fixes is accepted; any other wrong fold still fails.
        known = lambda w: w.startswith('order: ?_Rrotate@?$_Tree@V?$_Tmap_traits@HPAUsRefTarget@@') and \
            ' before ?_Min@?$_Tree@V?$_Tmap_traits@HPAVCObjectLibrary@@' in w
        self.assertEqual([w for w in ut_icf.wrong(secs, aux, json.load(open(ut_icf.WANT))) if not known(w)], [])

    @unittest.expectedFailure   # residue: see the module docstring and docs/utils.md
    def test_byte_identical(self):
        n, out = relink()
        self.assertEqual(n, 0)


if __name__ == '__main__':
    unittest.main()
