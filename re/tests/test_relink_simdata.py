"""Whole-file rebuild of SimData.dll from source: compile the twelve TUs of
silenthunter3/src/SimData (StdAfx.cpp with /Yc, the others with /Yu), link them with the import
libraries and the VC7.1 CRT (re/layouts/simdata.py) and compare with the shipped DLL
(docs/simdata.md).

State (2026-11-03): the link succeeds and exports exactly the original 744 names; the import
directory has the original DLL order.  The image is NOT byte-identical: the code layout inside
the objects (cl's /Yu inline-function emission order) differs from the original from the first
function on, so almost every later byte is shifted.  86990 differing bytes (same file size;
125269 before the fourth pass: <map> outside the PCH, the three Placeholder objects with their
fitted ICF nodes, the structural toggles; 103104 before the fifth pass: Sides'/Platforms' inlined
TVector::resize; 101093 before the sixth pass: date helpers, loader loops, comparators; 100391 before the
seventh: MissionObjects' ??_E/adjustor-thunk slots (volume pins) and the ICF refit; 97266 before the
eighth: SimData.h class order (??_E walk), pin refit, ICF refit; 87268 before the ninth: implicit ~CObjTonnage in the DLL view, pin refit;
docs/simdata.md).  What remains is mostly the code drift behind Mission.obj's +0x40 (register
allocation in CMission(CMission *) and SaveLayer) and the in-object order.  test_residue_bound guards the current figure: lower
RESIDUE whenever the rebuild gets closer.

Fully private (tenth pass): the build compiles from a per-process snapshot of the sources
(relinktmp.src_tree, E:\\SH3\\build\\z?) into a per-process output dir, with cl's TMP of fixed
length (sh3match.make_workdir: TMP length changes c1xx's heap layout and with it the adjustor-thunk
order; a 3-digit pid made the test flaky).

Takes a few seconds (twelve cl runs and one link).  Skipped when the toolchain or the DLL is missing.

Run: python -m pytest re/tests/test_relink_simdata.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).  The test sets SIMDATA_SRC_ROOT to its private snapshot.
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

LAYOUT = os.path.join(RE, 'layouts', 'simdata.py')
ORIGINAL = r'E:\SH3\GWX\SimData.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')

RESIDUE = 86990             # differing bytes reported by relink.compare (2026-11-03; 146695 -> 134703 -> 125269 -> 103104 -> 101093 -> 100391 -> 97266 -> 87268 -> 86990)
MO_INVERSIONS = 435         # MissionObjects.obj order inversions vs the original (sd_volpins.score; target corrected in the ninth pass)
MO_RANGE = (0x10001000, 0x10004c30)   # MissionObjects.obj's code in the original
MO_RANGE_RESIDUE = 5887     # differing bytes in MO_RANGE
# what the build reads below E:\SH3\src (copied into the per-process snapshot)
SRC_LIB = os.path.join('silenthunter_root', 'lib', 'include')
SRC_KERNEL, SRC_FM, SRC_MN, SRC_SD = (os.path.join('silenthunter_root', 'silenthunter3', 'src', d)
                                      for d in ('Kernel', 'FileManager', 'MessageNet', 'SimData'))
SRC_STAB = os.path.join('silenthunter_root', 'silenthunter3', 'src', 'Stability')   # stage-2 fixes (Stability.h)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SimData.dll missing')
class TestSimDataRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.relink = relink
        cls.out = relinktmp.mkdtemp('simdata_relink_')
        # fully private: compile from a per-process snapshot of the sources (the live tree is
        # edited by other work, e.g. a header changed before its pins are regenerated: simdata.md
        # "Tenth pass"); the .pch, objects, cl's TEMP and the link all live in private dirs too
        cls.src = relinktmp.src_tree([SRC_LIB, SRC_KERNEL, SRC_FM, SRC_MN, SRC_SD, SRC_STAB])
        buf = io.StringIO()
        old = sys.stdout
        old_env = os.environ.get('SIMDATA_SRC_ROOT')
        sys.stdout = buf
        os.environ['SIMDATA_SRC_ROOT'] = cls.src
        # guard (test_cl_tmp): record the TMP every cl run of this build really gets, plus the
        # process state a leak from an earlier test in the same process would show in
        import cltmp
        cls.cl_tmps = []
        orig_env = cltmp._env

        def rec_env(tmp, base=None):
            e = orig_env(tmp, base)
            cls.cl_tmps.append(e['TMP'])
            return e
        cls.state = dict(cwd=os.getcwd(), cltmp_root=cltmp.ROOT, cltmp_len=cltmp.TMP_LEN,
                         make=getattr(cltmp.make, '__module__', None), environ_tmp=os.environ.get('TMP'))
        cltmp._env = rec_env
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            cltmp._env = orig_env
            sys.stdout = old
            if old_env is None:
                del os.environ['SIMDATA_SRC_ROOT']
            else:
                os.environ['SIMDATA_SRC_ROOT'] = old_env
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SimData.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    def test_exports(self):
        """Same 744 export names (dllexport, no .def), ordinals in name order."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ea = [(s.ordinal, s.name) for s in a.DIRECTORY_ENTRY_EXPORT.symbols]
        eb = [(s.ordinal, s.name) for s in b.DIRECTORY_ENTRY_EXPORT.symbols]
        self.assertEqual(ea, eb)

    def test_import_dll_order(self):
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual([e.dll for e in a.DIRECTORY_ENTRY_IMPORT], [e.dll for e in b.DIRECTORY_ENTRY_IMPORT])

    def test_cl_tmp(self):
        """Every cl run of the build got a TMP of exactly cltmp.TMP_LEN characters (the length moves
        c1xx's heap and the adjustor-thunk order: 99487 instead of 86990), from the real cltmp.make."""
        import cltmp
        self.assertTrue(self.cl_tmps, 'no cl run went through cltmp')
        self.assertEqual({len(t) for t in self.cl_tmps}, {cltmp.TMP_LEN}, (self.cl_tmps[:5], self.state))
        self.assertEqual(self.state['make'], 'cltmp', self.state)   # not left monkeypatched by another test
        self.assertEqual(self.state['cltmp_len'], 34, self.state)

    def test_residue_bound(self):
        out = io.StringIO()
        n = self.relink.compare(ORIGINAL, self.rebuilt, out)
        self.assertLessEqual(n, RESIDUE, out.getvalue())

    # FITTED volume pins of MissionObjects.cpp (re/tools/sd_volpins.py, decomp-guide.md "Volume pins"):
    # fail loudly when an upstream edit makes them drift (refit with sd_volpins.py fit, then gen)
    def test_volume_pins_generated(self):
        import sd_volpins
        self.assertEqual(sd_volpins.main(['check', '--root', os.path.join(self.src, 'silenthunter_root')]), 0,
                         'MissionObjects_pins.inc differs from sd_volpins.py PINS')

    def test_volume_pins_order(self):
        """MissionObjects.obj's emission order: inversions against the original addresses."""
        import sd_volpins
        lnds, mapped, inv = sd_volpins.score(os.path.join(self.out, 'MissionObjects.obj'))
        self.assertLessEqual(inv, MO_INVERSIONS, 'MissionObjects order drifted (%d > %d inversions): the volume '
                             'pins need a refit (re/tools/sd_volpins.py)' % (inv, MO_INVERSIONS))

    def test_volume_pins_range(self):
        """Differing bytes in MissionObjects.obj's code range."""
        from image import Image
        a, b = Image(ORIGINAL), Image(self.rebuilt)
        lo, hi = MO_RANGE
        x, y = a.read(lo, hi - lo), b.read(lo, hi - lo)
        n = sum(1 for i in range(len(x)) if x[i] != y[i])
        self.assertLessEqual(n, MO_RANGE_RESIDUE, 'MissionObjects range residue %d > %d: the volume pins need a refit '
                             '(re/tools/sd_volpins.py)' % (n, MO_RANGE_RESIDUE))

    @unittest.expectedFailure   # code layout differs (see the module docstring and docs/simdata.md)
    def test_byte_identical(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(a, b)


if __name__ == '__main__':
    unittest.main()
