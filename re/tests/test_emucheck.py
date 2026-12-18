"""Differential emulation harness re/tools/emucheck.py (docs/dll-rebuild/KERNEL_ASSESSMENT.md
"Differential emulation").

Builds Kernel.dll from source (build_kernel.py --no-stability: the original code paths, private scratch directory), then:
  * sanity: MATCH functions (identical code) must compare equal in every case: pure vector / matrix /
    quaternion code, a float return, an int return with a global write (Random32), a function with
    calls (EngFree -> free through the IAT); ToRadAngles left the list on 2026-12-17: since 0d669401 it calls
    SafeAsin (double intermediates, SSE2 float policy), no longer the original's code; K7 compares it
    (src/tests/Kernel/run_tests.py: exact, recorded inputs included);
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


PIEP = '?PointInsideEqPolyhedron@@YA_NPAUQuat@@HAAY02MM@Z'
PIEP_ARGS = 'p,i:1:4,p,f:0:0.5'


def make_fmul_fadd_copy(dll, bad, func):
    """Copy OUR build `dll` (and its map) to `bad` with the first fmul m32/m64 of `func` turned into fadd.
    Returns the patched address."""
    import capstone
    import check_dll
    os.makedirs(os.path.dirname(bad), exist_ok=True)
    shutil.copyfile(dll, bad)
    shutil.copyfile(os.path.splitext(dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
    img = check_dll.PE(dll)
    names = dict((n, va) for va, n in check_dll.read_map(os.path.splitext(dll)[0] + '.map'))
    va = names[func]
    sec = img.section_of(va)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    data = bytearray(open(bad, 'rb').read())
    for ins in md.disasm(img.read(va, 0x200), va):
        b = ins.bytes
        if ins.mnemonic == 'fmul' and b[0] in (0xd8, 0xdc) and (b[1] >> 3) & 7 == 1:
            data[sec[4] + ins.address - sec[1] + 1] = b[1] & ~0x38       # fmul -> fadd
            break
    else:
        raise AssertionError('no fmul m32/m64 in %s' % func)
    with open(bad, 'wb') as f:
        f.write(data)
    return ins.address


CVFLOAT = '?ComputeValue@sFloatController@@UAE_NHM@Z'
TANGENTS = '?GetDefBezierTangents@@YAMPAMHHH0@Z'


def make_deferred_arg_copy(dll, bad):
    """Copy OUR build `dll` (and its map) to `bad` with one argument of a deferred-cleanup cdecl call changed
    (emufix, 2026-11-21): in sFloatController::ComputeValue the call
        push 1 ; push eax ; push esi ; fstp [esp+0x28] ; call GetDefBezierTangents ; fld ... ; add esp, 0x14
    (the stride argument 1; cl cleans the five arguments up three instructions later) gets `push 2`.
    emucheck used to record such a call with no arguments (no `add esp` right after it).  Returns the
    patched address."""
    import struct
    import check_dll
    os.makedirs(os.path.dirname(bad), exist_ok=True)
    shutil.copyfile(dll, bad)
    shutil.copyfile(os.path.splitext(dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
    img = check_dll.PE(dll)
    names = dict((n, va) for va, n in check_dll.read_map(os.path.splitext(dll)[0] + '.map'))
    fva, tgt = names[CVFLOAT], names[TANGENTS]
    sec = img.section_of(fva)
    code = img.read(fva, 0x400)
    for i in range(len(code) - 5):
        if code[i] == 0xe8 and fva + i + 5 + struct.unpack_from('<i', code, i + 1)[0] == tgt:
            break
    else:
        raise AssertionError('ComputeValue: no call to GetDefBezierTangents (code changed?)')
    if code[i + 5:i + 7] in (b'\x83\xc4', b'\x59\x59'):
        raise AssertionError('ComputeValue: the call is cleaned up right after it (no longer deferred)')
    j = code.rfind(b'\x6a\x01', max(0, i - 16), i)
    if j < 0:
        raise AssertionError('ComputeValue: no `push 1` (the stride) before the call')
    data = bytearray(open(bad, 'rb').read())
    data[sec[4] + fva + j - sec[1] + 1] = 2
    with open(bad, 'wb') as f:
        f.write(data)
    return fva + j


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
        cls.proc = subprocess.run([sys.executable, TOOL, cls.out, '--no-check', '--no-stability'], capture_output=True, text=True,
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
        # (the NEW address is the K4 layout's; emuk4 moves it to this build's: layout_shift)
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

    def test_fpx_sees_intermediates(self):
        """--fpx (p3): PointInsideEqPolyhedron (a bool of plane distances) with one fmul turned into fadd only
        flips the result in some cases; the x87 value multiset sees the changed distance in every case.  On
        the unchanged build (a MATCH function) both checks pass."""
        import emucheck
        bad = os.path.join(self.out, 'bad_fpx', 'Kernel.dll')
        make_fmul_fadd_copy(self.dll, bad, PIEP)
        old = emucheck.FPX
        try:
            got = {}
            for fpx in (False, True):
                emucheck.FPX = fpx
                good = self.run_one(PIEP, self.dll, PIEP_ARGS, cases=30)
                self.assertTrue(good['ok'], good['examples'])
                got[fpx] = self.run_one(PIEP, bad, PIEP_ARGS, cases=30)
            self.assertEqual(got[True]['different'], 30, got[True]['examples'])
            self.assertLess(got[False]['different'], 30)
            self.assertTrue(any('fp multiset' in d for e in got[True]['examples'] for d in e['diffs']))
        finally:
            emucheck.FPX = old

    def k1(self, dll, argc):
        """K1's sFloatController::ComputeValue run (re/experiments/k1emu: hand-made controller and keys;
        GetDefBezierTangents stubbed, as in the plain K1 runs) -> its output."""
        k1emu = os.path.join(RE, 'experiments', 'k1emu', 'k1emu.py')
        env = dict(os.environ, EMUCHECK_ARGC='1' if argc else '0')
        p = subprocess.run([sys.executable, '-I', k1emu, '10004950', '--new', dll, '--cases', '20'],
                           capture_output=True, text=True, env=env)
        return p.stdout + p.stderr

    def test_deferred_cleanup_args_differ(self):
        """emufix: a cdecl call whose caller defers the stack cleanup used to be recorded with no arguments,
        so a changed argument passed; the arguments are now sized from the callee's decorated name."""
        bad = os.path.join(self.out, 'bad_argc', 'Kernel.dll')
        make_deferred_arg_copy(self.dll, bad)
        good = self.k1(self.dll, True)
        self.assertIn('-> PASS', good, good[-2000:])
        self.assertNotIn('UNKNOWN', good.splitlines()[-1])
        blind = self.k1(bad, False)
        self.assertIn('-> PASS', blind, blind[-2000:])        # the gap: the old counting passes
        out = self.k1(bad, True)
        self.assertIn('-> FAIL', out, out[-2000:])
        self.assertIn(TANGENTS + ' arg 2', out)


class _FakeUc:
    """mem_read of a fixed byte string at every address (the bytes after a call)."""
    def __init__(self, after):
        self.after = after

    def mem_read(self, a, n):
        return self.after[:n].ljust(n, b'\x90')


class _FakeSide:
    def __init__(self, sites=None, reads=(0, True), exported=False):
        self._s, self._r, self._e = sites, reads, exported

    def in_image(self, va):
        return True

    def site_argc(self, va):
        return self._s

    def stack_args_read(self, va):
        return self._r

    def exported(self, va):
        return self._e


class _FakePE:
    """One read-only data section at `va` with `data`, names {va: {name}}."""
    def __init__(self, va, data, names):
        self.va, self.raw, self.names = va, data, names
        self.sections = [('.rdata', va, len(data), 0x40000040, 0, len(data))]

    def section_of(self, a):
        return self.sections[0] if self.va <= a < self.va + len(self.raw) else None

    def read(self, a, n):
        return self.raw[a - self.va:a - self.va + n] if self.section_of(a) else None

    def containing(self, a):
        below = [v for v in self.names if v <= a]
        if not below:
            return set(), 0
        v = max(below)
        return set(self.names[v]), a - v


class _FakeImage:
    def __init__(self, pe):
        self.pe = pe
        self.by_name = {n: v for v, ns in pe.names.items() for n in ns}

    def in_image(self, a):
        return self.pe.section_of(a) is not None


class Literals(unittest.TestCase):
    """p3 (2026-11-21): pointers to the original's unnamed string literals are translated by content."""

    def test_literal_by_content(self):
        import emucheck
        # the original: "%s\\%s.cfg" at +0x10, named only by an unrelated neighbour at +0; ours: the same
        # literal at +0x24 after another string, the neighbour's name at +0 (name + offset: +0x10, wrong)
        o = _FakePE(0x10050000, b'\x01\x02\x03\x04' * 4 + b'%s\\%s.cfg\0\0\0' + b'\0' * 16,
                    {0x10050000: {'__imp__chdir'}})
        n = _FakePE(0x10060000, b'\x01\x02\x03\x04' * 4 + b'other text\0\0' + b'\0' * 8 + b'%s\\%s.cfg\0\0\0',
                    {0x10060000: {'__imp__chdir'}})
        t = emucheck.Translator(_FakeImage(o), _FakeImage(n))
        self.assertEqual(t.orig_to_new(0x10050010), 0x10060024)
        self.assertEqual(t.orig_to_new(0x10050004), 0x10060004)       # not a string: name + offset
        old = emucheck.LITERALS
        emucheck.LITERALS = False
        try:
            self.assertEqual(emucheck.Translator(_FakeImage(o), _FakeImage(n)).orig_to_new(0x10050010),
                             0x10060010)
        finally:
            emucheck.LITERALS = old

    def test_after_printable_binary(self):
        """p3 / p5 (2026-11-23): a literal right after binary data whose last byte is printable (SimData's
        "EditorParams" after the double 100.0, last byte '@'; SH3Controllers' "Caustics" / "Pescarus") is
        found at its 4-aligned occurrence."""
        import struct
        import emucheck
        o = _FakePE(0x10050000, b'\0' * 8 + b'EditorParams\0\0\0\0', {0x10050000: {'__imp__chdir'}})
        n = _FakePE(0x10060000, b'\0' * 4 + struct.pack('<d', 100.0) + b'EditorParams\0\0\0\0',
                    {0x10060000: {'__imp__chdir'}})
        t = emucheck.Translator(_FakeImage(o), _FakeImage(n))
        self.assertEqual(t.orig_to_new(0x10050008), 0x1006000c)

    def test_one_character_literals(self):
        """p4b (2026-11-23, EnvSim::BeforeRender's WriteText "N" / "E" / "S" / "W"): a 1-character literal in
        its own NUL-padded 4-aligned slot translates by content; a lone printable byte inside binary data
        (the last byte '@' of the double 2.0, an unaligned 'N') does not."""
        import struct
        import emucheck
        o = _FakePE(0x10050000, b'N\0\0\0E\0\0\0' + struct.pack('<d', 2.0) + b'\0\0\0N\0\0\0\0',
                    {0x10050000: {'__imp__chdir'}})
        n = _FakePE(0x10060000, b'\0\0\0\0' + struct.pack('<d', 2.0) + b'E\0\0\0N\0\0\0',
                    {0x10060000: {'__imp__chdir'}})
        t = emucheck.Translator(_FakeImage(o), _FakeImage(n))
        self.assertEqual(t.orig_to_new(0x10050000), 0x10060010)          # "N"
        self.assertEqual(t.orig_to_new(0x10050004), 0x1006000c)          # "E"
        self.assertIsNone(emucheck._c_string(_FakeImage(o), 0x1005000f))  # the double's '@'
        self.assertIsNone(emucheck._c_string(_FakeImage(o), 0x10050013))  # an unaligned 'N'
        self.assertEqual(t.orig_to_new(0x1005000f), 0x1006000f)          # name + offset as before

    def test_not_a_suffix(self):
        import emucheck
        # ours has "xcfg" (a longer literal ending in the original's "cfg") before the real "cfg"
        o = _FakePE(0x10050000, b'\0\0\0\0cfg\0', {})
        n = _FakePE(0x10060000, b'\0\0\0\0xcfg\0\0\0cfg\0', {})
        t = emucheck.Translator(_FakeImage(o), _FakeImage(n))
        self.assertEqual(t.orig_to_new(0x10050004), 0x1006000b)


class _CodeSide:
    """A side whose code is everything in [0x10001000, 0x10002000), with call-trace identities by address."""
    def __init__(self, ids):
        self.ids = ids
        self.by_name = {n: va for va, ns in ids.items() for n in ns if not n.startswith(('~', 'imp:'))}

        class _PE:
            @staticmethod
            def is_code(va):
                return 0x10001000 <= va < 0x10002000
        self.pe = _PE()

    def identity(self, va):
        return frozenset(self.ids.get(va) or ['code:0x%08x' % va])


class CodePointers(unittest.TestCase):
    """p5 (2026-11-21): code pointers read from read-only image data (vftable slots) compare by target."""

    def test_vftable_slot_by_target(self):
        import emucheck

        class T:
            pass
        t = T()
        t.orig = _CodeSide({0x10001100: ['~?CreateDrawList@LocalGeometry@@QAEXXZ'],
                            0x10001200: ['imp:kernel.dll!?Render@sObject@@QAEXXZ'], 0x10001300: []})
        t.new = _CodeSide({0x10001800: ['?CreateDrawList@LocalGeometry@@QAEXXZ'],
                           0x10001900: ['imp:kernel.dll!?Render@sObject@@QAEXXZ'],
                           0x10001a00: ['?Other@@YAXXZ']})
        k = emucheck.code_value_key
        self.assertEqual(k(t, t.orig, 0x10001100), k(t, t.new, 0x10001800))      # the same function
        self.assertEqual(k(t, t.orig, 0x10001200), k(t, t.new, 0x10001900))      # the same import thunk
        self.assertNotEqual(k(t, t.orig, 0x10001100), k(t, t.new, 0x10001a00))   # another function: FAIL
        self.assertNotEqual(k(t, t.orig, 0x10001300), k(t, t.new, 0x10001800))   # unnamed vs a function
        self.assertEqual(k(t, t.orig, 0x10001304), k(t, t.new, 0x10001804 + 0x200))  # mid-code (switch tables)


class _PairPE:
    def __init__(self, names, relocs, words, code_lo, code_hi):
        self.names = {va: set(ns) for va, ns in names.items()}
        self.relocs, self.words, self.code = set(relocs), words, (code_lo, code_hi)

    def is_code(self, va):
        return self.code[0] <= va < self.code[1]

    def u32(self, va):
        return self.words.get(va)

    def add_name(self, va, n):
        self.names.setdefault(va, set()).add(n)

    def next_named(self, va):
        later = [v for v in self.names if v > va]
        return min(later) if later else None


class _PairSide:
    def __init__(self, pe):
        self.pe = pe
        self.by_name = {}
        for va, ns in pe.names.items():
            for n in ns:
                self.by_name.setdefault(n, va)


class PairStatics(unittest.TestCase):
    """p5 (2026-11-23, SH3Controllers Caustics::Action): --pair-statics must not pair a static with an interior
    offset of another symbol, nor bind a MATCH function by a name our map has more than once (_$E2)."""

    def run_pairs(self, reports, orig, new):
        import types
        import emucheck
        fake = types.ModuleType('progress')
        fake.select_reports = lambda image: [('x', {'functions': reports})]
        old = sys.modules.get('progress')
        sys.modules['progress'] = fake
        try:
            return emucheck.pair_statics(orig, new, 'x')
        finally:
            if old is not None:
                sys.modules['progress'] = old
            else:
                del sys.modules['progress']

    def test_interior_and_duplicate_names(self):
        # ours: two TU-local initialisers named _$E2 (Caustics' at 0x10001000, AimCannon's at 0x10001100)
        # and the statics g_AimCannon 0x1001f158, g_Caustics 0x1001f264 (0x30 bytes); the original's
        # g_Caustics is known (0x1001f274) and its function at 0x10002000 refers to g_Caustics+0x1c.
        new = _PairSide(_PairPE({0x10001000: ['_$E2'], 0x10001100: ['_$E2'], 0x10001200: ['?f@@YAXXZ'],
                                 0x1001f158: ['g_AimCannon'], 0x1001f264: ['g_Caustics'], 0x1001f294: ['g_Next']},
                                [0x10001102, 0x10001202],
                                {0x10001102: 0x1001f158, 0x10001202: 0x1001f158}, 0x10000000, 0x10010000))
        orig = _PairSide(_PairPE({0x1001f274: ['g_Caustics']}, [0x10002002, 0x10003002],
                                 {0x10002002: 0x1001f290, 0x10003002: 0x1001f290}, 0x10000000, 0x10010000))
        reports = [{'status': 'MATCH', 'size': 8, 'address': '10002000', 'symbol': '_$E2'},
                   {'status': 'MATCH', 'size': 8, 'address': '10003000', 'symbol': '?f@@YAXXZ'}]
        self.run_pairs(reports, orig, new)
        # the _$E2 binding is ignored; ?f's operand pair (orig g_Caustics+0x1c, ours g_AimCannon) lies inside
        # the original's known g_Caustics: not paired, so name + offset translates it
        self.assertNotIn(0x1001f290, orig.pe.names)


@unittest.skipUnless(HAVE_EMU, 'unicorn/capstone missing')
class FpxUnreadable(unittest.TestCase):
    """p6 (2026-11-23): a memory fcom operand on a generated page that the compare itself touches first was
    recorded as 'unreadable' (the hook runs before the access); it is mapped on demand now."""

    def setUp(self):
        import faulthandler     # (unicorn's handled first-chance exceptions; see EmuCheck.setUpClass)
        self.fh = faulthandler.is_enabled()
        faulthandler.disable()

    def tearDown(self):
        if self.fh:
            import faulthandler
            faulthandler.enable()

    def test_operand_on_untouched_page(self):
        import struct
        import unicorn as U
        from unicorn import x86_const as X
        import emucheck
        code = bytes.fromhex('D9E8' 'D81D' + struct.pack('<I', 0x00800000).hex() + 'F4')   # fld1; fcomp [0x800000]

        class PE:
            @staticmethod
            def read(va, n):
                return code[va - 0x10001000:va - 0x10001000 + n]

        class Side:
            label = 'fpxtest'
            pe = PE()
        for mapped in (True, False):
            uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
            uc.mem_map(0x10001000, 0x1000)
            uc.mem_write(0x10001000, code)
            state = {}

            def map_page(uc_, a, n):
                uc_.mem_map(a & ~0xfff, 0x1000)
                uc_.mem_write(a & ~0xfff, struct.pack('<f', 1.0))
            emucheck._FPX_SITES.clear()
            emucheck.install_fpx_hooks(uc, Side(), [(0x10001000, 0x10001000 + len(code))], state,
                                       map_page=map_page if mapped else None)
            uc.hook_add(U.UC_HOOK_MEM_READ_UNMAPPED, lambda *a: (map_page(a[0], a[2], a[3]), True)[1])
            uc.reg_write(X.UC_X86_REG_FPCW, 0x027f)
            uc.emu_start(0x10001000, 0x10001000 + len(code) - 1)
            one = emucheck.fpx_value(struct.pack('<f', 1.0))
            if mapped:
                self.assertEqual(state['fpx'], [('c', one, one)])
            else:
                self.assertIn('unreadable', state['fpx'][0])


@unittest.skipUnless(HAVE_EMU, 'unicorn/capstone missing')
class ArgCount(unittest.TestCase):
    """emufix: the call-argument sizing (emucheck.arg_count / argdwords), no build needed."""

    def count(self, side, after, names, conv='cdecl', pop=0, known=False):
        import emucheck
        return emucheck.arg_count(side, _FakeUc(after), 0x10001000, names, conv, pop, known, 0x10002000)

    def test_decorated_names(self):
        import emucheck
        for name, want in [('?VectorialProduct@@YAXAAY02M00@Z', (3, True)), ('??2@YAPAXI@Z', (1, True)),
                           ('?GetDefBezierTangents@@YAMPAMHHH0@Z', (5, True)), ('?f@@YAXNH@Z', (3, True)),
                           ('?g@@YIXHMHH@Z', (2, True)), ('?h@@YAXPBDZZ', (1, False)), ('_GetTickCount@0', (0, True)),
                           ('?k@@YAXP6AXH@ZH@Z', (2, True)), ('??_EsObject@@UAEPAXI@Z', (1, True)),
                           ('?RandomRange@@YAMMM@Z', (2, True)), ('?Tex@@3UsTextureManager@@A', None)]:
            self.assertEqual(emucheck.argdwords(name), want, name)

    def test_winsock_imports_are_stdcall(self):
        """p12 (Multiplayer.act): the PSDK's WS2_32.Lib / WSOCK32.Lib have no decorated members, so the
        undecorated socket imports were taken for cdecl (pop 0) and every call left esp low; Kernel.dll's
        WSOCK32 imports too.  They are WSAAPI (__stdcall)."""
        import emucheck
        for key, want in [('WS2_32.dll!gethostname', 8), ('ws2_32.dll!recvfrom', 24), ('WSOCK32.dll!send', 16),
                          ('WSOCK32.dll!closesocket', 4), ('WS2_32.dll!WSAGetLastError', 0),
                          ('WS2_32.dll!__WSAFDIsSet', 8)]:
            emucheck._IMPORT_POP_CACHE.pop(key, None)
            self.assertEqual(emucheck.import_pop(key), want, key)

    def test_deferred_cleanup_by_name(self):
        r = self.count(_FakeSide(reads=(5, True)), b'\xd9\x04\x9e', ['?GetDefBezierTangents@@YAMPAMHHH0@Z'])
        self.assertEqual(r, (5, True, 'name'))

    def test_partial_cleanup_not_trusted(self):
        """p6 (SH3Collisions DamageEffects::StartEffect): RandomRange(float, float) is cleaned up partly at
        other sites (`call RandomRange; add esp, 4; fstp [esp]`: one slot reused for the next call), so the
        site consensus says 1; the decorated name (2, the callee reads both slots) must win, and this call's
        own deferred cleanup (4 instructions later) must not matter."""
        side = _FakeSide(sites=1, reads=(2, True))
        self.assertEqual(self.count(side, b'\x8b\x54\x24\x44', ['?RandomRange@@YAMMM@Z']), (2, True, 'name'))
        self.assertEqual(self.count(side, b'\x83\xc4\x04', ['?RandomRange@@YAMMM@Z']), (2, True, 'name'))

    def test_ltcg_register_arguments(self):
        """An LTCG-static callee with register arguments (ComposeTransform's out-of-line copy: eax / ecx /
        edx) reads no stack slot: the name's 3 is capped to 0; an exported one keeps its name."""
        name = ['?ComposeTransform@@YAXAAUTransform3D@@00@Z']
        self.assertEqual(self.count(_FakeSide(reads=(0, True)), b'\x90', name), (0, True, 'reads'))
        self.assertEqual(self.count(_FakeSide(reads=(0, True), exported=True), b'\x90', name), (3, True, 'name'))
        # a scan that stopped early (an indirect call): a cleanup between the reads and the name is used
        self.assertEqual(self.count(_FakeSide(reads=(1, False)), b'\x83\xc4\x08', name), (2, True, 'cleanup'))
        self.assertEqual(self.count(_FakeSide(reads=(1, False)), b'\x90', name), (1, False, 'partial'))

    def test_import_kinds(self):
        """p4 (2026-11-21): an import's convention / return type come from the decorated part after
        'imp:DLL!' (before, every import was an undecorated cdecl name: a float-returning import's stub left
        no st0 for the caller's fstp, a thiscall import's ecx was not recorded); undecorated CRT imports that
        return double (atof) return st0; --ret-of / --code match the DLL part in any case."""
        import emucheck
        self.assertEqual(emucheck.callee_kinds(['imp:kernel.dll!?fastcos@@YAMM@Z']), ('cdecl', 'float'))
        self.assertEqual(emucheck.callee_kinds(['imp:kernel.dll!?Load@sObject@@QAEHPADH@Z']), ('thiscall', 'int'))
        self.assertEqual(emucheck.callee_kinds(['imp:msvcr71.dll!atof']), ('cdecl', 'float'))
        self.assertEqual(emucheck.callee_kinds(['imp:msvcr71.dll!atoi']), ('cdecl', None))
        self.assertEqual(emucheck.callee_kinds(['code:0x10001000', '?Normalize@@YAMAAY02M0@Z']), ('cdecl', 'float'))
        self.assertEqual(emucheck.norm_callee('imp:Kernel.dll!?fastcos@@YAMM@Z'), 'imp:kernel.dll!?fastcos@@YAMM@Z')

    def test_fpx_compare_operands_by_value(self):
        """p6 (2026-11-21): --fpx compare pairs are keyed by value, register or memory alike (1.0 in st(1)
        vs a float32 1.0 in memory), and sorted by value (`fld 0.5; fcomp [0.1f]` vs `fld 0.1; fcomp [0.5f]`)."""
        import struct
        import emucheck
        one80 = (1 << 63, 0x3fff)                       # 1.0 as an 80-bit register
        self.assertEqual(emucheck.fpx_value(one80), emucheck.fpx_value(struct.pack('<f', 1.0)))
        self.assertEqual(emucheck.fpx_value(one80), emucheck.fpx_value(struct.pack('<d', 1.0)))
        self.assertEqual(emucheck.fpx_value(struct.pack('<i', 3), integer=True), emucheck.fpx_value(3))
        a, b = emucheck.fpx_value(struct.pack('<f', 0.5)), emucheck.fpx_value(struct.pack('<f', 0.1))
        k = emucheck._fpx_order
        self.assertEqual(tuple(sorted((a, b), key=k)), tuple(sorted((b, a), key=k)))
        self.assertEqual(emucheck.fpx_value((0xc000000000000000, 0x7fff)), 'nan')
        self.assertEqual(emucheck.fpx_value((1 << 63, 0xffff)), '-inf')

    def test_unknown_and_opt_out(self):
        import emucheck
        self.assertEqual(self.count(_FakeSide(), b'\x90', ['code:0x10001000']), (0, False, 'unknown'))
        self.assertEqual(self.count(_FakeSide(), b'\x90', ['imp:msvcr71.dll!memcpy']), (3, True, 'name'))
        self.assertEqual(self.count(_FakeSide(), b'\x90', ['imp:msvcr71.dll!sprintf']), (2, False, 'varargs'))
        old = emucheck.ARGC
        emucheck.ARGC = False
        try:
            self.assertEqual(self.count(_FakeSide(reads=(5, True)), b'\x90', ['?GetDefBezierTangents@@YAMPAMHHH0@Z']),
                             (0, False, 'unknown'))
        finally:
            emucheck.ARGC = old


if __name__ == '__main__':
    unittest.main()
