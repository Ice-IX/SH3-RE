"""Differential emulation harness re/tools/emucheck.py (docs/dll-rebuild/KERNEL_ASSESSMENT.md
"Differential emulation").

Builds Kernel.dll from source (build_kernel.py, private scratch directory), then:
  * sanity: MATCH functions (identical code) must compare equal in every case: pure vector / matrix /
    quaternion code, a float return, an int return with a global write (Random32), a function with
    calls (EngFree -> free through the IAT) and one with CRT x87 helpers (ToRadAngles);
  * negative: in a modified copy of OUR build (never of the original) one fmul of VectorialProduct is
    turned into fadd; emucheck must report a difference;
  * negative (reads, 2026-11-21): a copy of OUR build with the InitRenderStates crash put back (Tex's
    stage-slot array read through the pointer in its first slot, make_array_as_pointer_copy) passes K4's
    harness with the read comparison off and must fail with it on (re/experiments/k4emu/emuk4.py).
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


INITRS = '?InitRenderStates@@YAX_N@Z'
TEX = '?Tex@@3UsTextureManager@@A'


def make_array_as_pointer_copy(dll, bad):
    """Copy OUR build `dll` (and its map) to `bad` with the InitRenderStates crash of 2026-11-21 put back
    (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 10): the stage loop's
        cmp [esi*4 + Tex+4], ebx ; je L ; cmp [Tex], ebx ; je L          (Tex.active[i] && Tex.enabled)
    becomes, in the same 17 bytes,
        mov eax, offset Tex ; mov edx, [eax+4] ; cmp [edx+esi*4], ebx ; je L ; cmp [eax], ebx ; je L
    i.e. the array at Tex+4 read through the pointer in its first slot (FLDP(&Tex, sTexture **, 4)[i]).
    eax / edx are dead there (the loop calls MakeActive)."""
    import struct
    import check_dll
    os.makedirs(os.path.dirname(bad), exist_ok=True)
    shutil.copyfile(dll, bad)
    shutil.copyfile(os.path.splitext(dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
    img = check_dll.PE(dll)
    names = dict((n, va) for va, n in check_dll.read_map(os.path.splitext(dll)[0] + '.map'))
    fva, tex = names[INITRS], names[TEX]
    sec = img.section_of(fva)
    code = img.read(fva, 0x1000)
    pat = (b'\x39\x1c\xb5' + struct.pack('<I', tex + 4) + b'\x74', b'\x39\x1d' + struct.pack('<I', tex) + b'\x74')
    i = code.find(pat[0])
    if i < 0 or code[i + 9:i + 16] != pat[1]:
        raise AssertionError('InitRenderStates stage-loop pattern not found (code changed?)')
    j1 = i + 9 + code[i + 8]            # the je targets (rel8), both the same label
    j2 = i + 17 + code[i + 16]
    if j1 != j2:
        raise AssertionError('InitRenderStates stage-loop: the two tests jump to different labels')
    new = (b'\xb8' + struct.pack('<I', tex) + b'\x8b\x50\x04' + b'\x39\x1c\xb2' +
           b'\x74' + bytes([j1 - (i + 13)]) + b'\x39\x18' + b'\x74' + bytes([j1 - (i + 17)]))
    assert len(new) == 17
    data = bytearray(open(bad, 'rb').read())
    off = sec[4] + fva + i - sec[1]
    data[off:off + 17] = new
    with open(bad, 'wb') as f:
        f.write(data)
    return fva + i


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

    def k4(self, dll, reads):
        """K4's InitRenderStates run (re/experiments/k4emu/cases.sh: reset 0, NumTMU 4) -> its output."""
        emuk4 = os.path.join(RE, 'experiments', 'k4emu', 'emuk4.py')
        env = dict(os.environ, EMUCHECK_READS='1' if reads else '0')
        p = subprocess.run([sys.executable, '-I', emuk4, '--new', dll, '100177f0', '--cases', '6', '--reg', 'eax=k:0',
                            '--poke', '100686c0:100686c0=4', '--deref', '64'], capture_output=True, text=True, env=env)
        return p.stdout + p.stderr

    def test_array_read_as_pointer_differs(self):
        """The InitRenderStates crash (KERNEL_ASSESSMENT.md section 10): Tex's stage-slot array read through
        a pointer.  Same writes and calls on generated memory, so only the read comparison finds it."""
        bad = os.path.join(self.out, 'bad_reads', 'Kernel.dll')
        make_array_as_pointer_copy(self.dll, bad)
        good = self.k4(self.dll, True)
        self.assertIn('-> PASS', good, good[-2000:])
        blind = self.k4(bad, False)
        self.assertIn('-> PASS', blind, blind[-2000:])        # the gap: without reads it passes
        out = self.k4(bad, True)
        self.assertIn('-> FAIL', out, out[-2000:])
        self.assertIn('reads (', out)
        self.assertIn('by the new only', out)


if __name__ == '__main__':
    unittest.main()
