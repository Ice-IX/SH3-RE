"""Differential emulation harness re/tools/emucheck.py (docs/dll-rebuild/KERNEL_ASSESSMENT.md
"Differential emulation").

Builds Kernel.dll from source (build_kernel.py, private scratch directory), then:
  * sanity: MATCH functions (identical code) must compare equal in every case: pure vector / matrix /
    quaternion code, a float return, an int return with a global write (Random32), a function with
    calls (EngFree -> free through the IAT) and one with CRT x87 helpers (ToRadAngles);
  * negative: in a modified copy of OUR build (never of the original) one fmul of VectorialProduct is
    turned into fadd; emucheck must report a difference.
The original DLL is only read by emucheck, which copies it and emulates single functions of the copy.

Takes under a minute.  Skipped when the toolchain, unicorn/capstone or the original DLL are missing.
Run: python -m pytest re/tests/test_emucheck.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py).
"""
import os
import shutil
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402

try:
    import unicorn  # noqa: F401
    import capstone  # noqa: F401
    HAVE_EMU = True
except ImportError:
    HAVE_EMU = False

TOOL = os.path.join(RE, 'tools', 'build_kernel.py')
LINK = os.path.join(toolpaths.VC71, 'bin', 'link.exe')
MATCH_FUNCS = [
    ('?VectorialProduct@@YAXAAY02M00@Z', ''),
    ('?MatrixProduct@@YAXAAY122M00@Z', ''),
    ('?QuatProduct@@YAXAAUQuat@@00@Z', ''),
    ('?VectorRotate@@YAXAAY02MAAY122M0@Z', ''),
    ('?Normalize@@YAMAAY02M0@Z', ''),
    ('?Random32@@YAIXZ', ''),
    ('?EngFree@@YAXPAX@Z', ''),
    ('?ToRadAngles@Transform3D@@QAEXAAY02MW4AxisMode@@@Z', ''),
    ('?copyoverlap@@YAXPAX0H@Z', 'p,p,i:0:64'),
]


def _original():
    import build_kernel
    return build_kernel.RECIPES['kernel']['original']


@unittest.skipUnless(HAVE_EMU and os.path.exists(LINK) and os.path.exists(_original()),
                     'unicorn/capstone, toolchain or original missing')
class EmuCheck(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # unicorn's code cache raises and handles access violations internally; pytest's faulthandler
        # would print each first-chance exception as "Windows fatal exception" (harmless noise)
        import faulthandler
        cls.fh = faulthandler.is_enabled()
        faulthandler.disable()
        cls.out = relinktmp.mkdtemp('emucheck_')
        env = dict(os.environ, SH3MATCH_TMP=os.path.join(cls.out, 'tmp'))
        cls.proc = subprocess.run([sys.executable, TOOL, cls.out, '--no-check'], capture_output=True, text=True,
                                  env=env)
        cls.dll = os.path.join(cls.out, 'Kernel.dll')

    @classmethod
    def tearDownClass(cls):
        if cls.fh:
            import faulthandler
            faulthandler.enable()

    def run_one(self, func, dll, args='', cases=40):
        import emucheck
        self.assertTrue(os.path.exists(dll), self.proc.stdout + self.proc.stderr)
        return emucheck.run(func, dll, _original(), cases=cases, args_spec=args, log=lambda s: None)

    def test_match_functions_equal(self):
        for func, args in MATCH_FUNCS:
            with self.subTest(func=func):
                r = self.run_one(func, self.dll, args)
                self.assertEqual(r['status'], 'MATCH')
                self.assertTrue(r['ok'], r['examples'])
                self.assertEqual(r['equal'], r['cases'], r)

    def test_modified_copy_differs(self):
        import capstone
        import check_dll
        import emucheck
        bad = os.path.join(self.out, 'bad', 'Kernel.dll')
        os.makedirs(os.path.dirname(bad), exist_ok=True)
        shutil.copyfile(self.dll, bad)
        shutil.copyfile(os.path.splitext(self.dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
        func = '?VectorialProduct@@YAXAAY02M00@Z'
        side = emucheck.Side('new', self.dll, map_path=os.path.splitext(self.dll)[0] + '.map')
        va = side.by_name[func]
        img = check_dll.PE(self.dll)
        sec = img.section_of(va)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        data = bytearray(open(bad, 'rb').read())
        for ins in md.disasm(img.read(va, side.extent(va) - va), va):
            b = ins.bytes
            if ins.mnemonic == 'fmul' and b[0] in (0xd8, 0xdc) and (b[1] >> 3) & 7 == 1:
                data[sec[4] + ins.address - sec[1] + 1] = b[1] & ~0x38       # fmul -> fadd
                break
        else:
            self.fail('no fmul m32/m64 in %s' % func)
        with open(bad, 'wb') as f:
            f.write(data)
        r = self.run_one(func, bad, cases=20)
        self.assertFalse(r['ok'])
        self.assertGreater(r['different'], 0)
        self.assertTrue(any('memory' in d for e in r['examples'] for d in e['diffs']), r['examples'])


if __name__ == '__main__':
    unittest.main()
