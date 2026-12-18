"""Load harness of OUR rebuilt Kernel.dll (package K7; src/tests/Kernel/run_tests.py, docs/dll-rebuild/K7.md).

One run of the harness in a private scratch directory (RELINK_TMP, see relinktmp.py):
  * build_kernel.py builds Kernel.dll from source; the toolchain's msvcr71.dll is copied next to it;
  * the export table of a COPY of the original (read as data, never loaded) has the same 637 names and
    ordinals as ours, and kernel_probe.exe resolves all of them in our DLL by name and by ordinal
    (LoadLibrary, GetProcAddress, FreeLibrary);
  * test_kernel_calls.exe passes every hand test of the side-effect-free exports;
  * the differential cases (the original emulated from the copy, ours run natively) show no difference;
  * negative check: a copy of OUR build with dwrev patched into the identity fails both the hand test and the
    differential comparison of dwrev (and only of dwrev among the byte-swap functions).

Takes about a minute (most of it the emulation).  Skipped when the toolchain, the SDK libraries, msvcr71.dll
or the original DLL are missing.
Run: python -m pytest re/tests/test_kernel_load.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py); SH3_TOOLS etc. via toolpaths.py.
"""
import json
import os
import shutil
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
ROOT = os.path.dirname(RE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402

RUNNER = os.path.join(ROOT, 'src', 'tests', 'Kernel', 'run_tests.py')
CASES = 20


MSVCR71 = os.path.normpath(os.path.join(toolpaths.VC7LIB, '..', '..', 'SDK', 'v1.1', 'Bin', 'msvcr71.dll'))


def _available():
    import build_kernel
    rec = build_kernel.RECIPES['kernel']
    need = [os.path.join(toolpaths.VC71, 'bin', 'link.exe'), rec['original'], MSVCR71] + rec['libs']
    return all(os.path.exists(p) for p in need)


def _run(out, *args):
    js = os.path.join(out, 'summary.json')
    env = dict(os.environ, SH3MATCH_TMP=os.path.join(out, 'tmp'))
    proc = subprocess.run([sys.executable, RUNNER, '--out', out, '--json', js] + list(args), capture_output=True,
                          text=True, env=env)
    return proc, (json.load(open(js)) if os.path.exists(js) else {})


@unittest.skipUnless(_available(), 'toolchain, SDK, msvcr71.dll or original missing')
class KernelLoad(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out = relinktmp.mkdtemp('kernel_load_')
        cls.proc, cls.res = _run(cls.out, '--cases', str(CASES))

    def _out(self):
        return (self.proc.stdout + self.proc.stderr)[-4000:]

    def test_passes(self):
        self.assertEqual(self.proc.returncode, 0, self._out())
        self.assertTrue(self.res.get('ok'), self._out())

    def test_exports(self):
        import check_dll    # the original's 637 + the deliberate additions (ALLOWED_NEW_EXPORTS: MSAA)
        self.assertEqual(self.res.get('exports'), [637, 637 + len(check_dll.ALLOWED_NEW_EXPORTS['kernel'])],
                         self._out())
        self.assertEqual(self.res.get('probed'), 637, self._out())
        self.assertEqual(self.res.get('export_failures'), [], self._out())

    def test_hand_tests(self):
        self.assertTrue(self.res.get('hand', '').endswith(' 0 failed'), self._out())
        self.assertEqual(self.res.get('hand_failures'), [], self._out())

    def test_differential(self):
        diff = self.res.get('differential') or {}
        compared = [f for f, st in diff.items() if not st.get('skipped')]
        self.assertGreaterEqual(len(compared), 30, self._out())
        for f in compared:
            st = diff[f]
            self.assertEqual(st['diff'], 0, '%s: %s' % (f, st['examples']))
            self.assertEqual(st['exact'] + st['close'] + st['known'], CASES + st.get('replay', 0), f)   # + recorded inputs (T2)

    def test_broken_copy_fails(self):
        """Negative check on a modified copy of OUR build (never of the original): dwrev made the identity
        function must fail the hand test and the differential comparison."""
        import check_dll
        dll = os.path.join(self.out, 'dll', 'Kernel.dll')
        self.assertTrue(os.path.exists(dll), self._out())
        bad = relinktmp.mkdtemp('kernel_load_bad_')
        bdll = os.path.join(bad, 'dll', 'Kernel.dll')
        os.makedirs(os.path.dirname(bdll))
        for ext in ('.dll', '.map', '.lib'):
            shutil.copyfile(os.path.splitext(dll)[0] + ext, os.path.splitext(bdll)[0] + ext)
        img = check_dll.PE(dll)
        va = img.exports['?dwrev@@YAII@Z'][1]
        s = img.section_of(va)
        data = bytearray(open(bdll, 'rb').read())
        data[s[4] + va - s[1]:s[4] + va - s[1] + 5] = bytes.fromhex('8B442404C3')   # mov eax, [esp+4]; ret
        with open(bdll, 'wb') as f:
            f.write(data)
        proc, res = _run(bad, '--dll', bdll, '--cases', '3')
        out = (proc.stdout + proc.stderr)[-4000:]
        self.assertNotEqual(proc.returncode, 0, out)
        self.assertFalse(res.get('ok'), out)
        self.assertTrue(any('dwrev' in f for f in res.get('hand_failures', [])), out)
        self.assertEqual(res['differential']['dwrev']['diff'], 3, out)
        self.assertEqual(res['differential']['wrev']['diff'], 0, out)


if __name__ == '__main__':
    unittest.main()
