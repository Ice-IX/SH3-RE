"""Float faithfulness of the functional build (docs/stability/FLOAT_RESTORE.md): the restored functions compute the
original 1.4b's float results, with the stage-2 switches off, at the game's 64-bit x87 precision as well as at 53
and 24-bit.  A later change that brings back a spill (a call or a branch inside a float value's live range, a lost
inline, a re-association) fails here.

  * every image's [Stability] initializers (Stability.h STAB_CRT_INIT, ?StabInit*) are in its C++ initializer
    table __xc_a..__xc_z, so the switches are read before any game code;
  * EQUAL: the function's x87 stream (re/tools/x87cmp.py) is the original's;
  * KEPT: the original's stream is kept in order and only the fix's own lines are added (their number is fixed
    here: a change of the code around the fix shows);
  * EMULATED: re/tools/emucheck.py --stab-off --fpcw std (0x037f, 0x027f, 0x007f) of the original against ours,
    generated inputs; P9: the stage-1 P9 harness (re/experiments/p9/cases9.py, hand-made objects, x87 value
    multiset) at the three precisions with EMUCHECK_STAB_OFF=1;
  * MEASURED: the float measurement harness re/experiments/fpmeasure (realistic inputs, every float written and
    every call argument compared, the branch paths paired) at the three precisions: 0 differing cases.

The images: SH3_FP_BUILD = a build.cmd -Out folder (sh3.exe / sh3.map and dlls\\<image>\\), else they are built
here (build_exe.py --mode cp+mod, build_all_dlls.py --stability --only the five DLLs; about 10 minutes).  Skipped
without the toolchain, unicorn / capstone / pefile or the original images (read only, through emucheck's copies).
Run: python -m pytest re/tests/test_float_restore.py
"""
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
TOOLS = os.path.join(RE, 'tools')
sys.path.insert(0, TOOLS)
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402

try:
    import unicorn  # noqa: F401
    import capstone  # noqa: F401
    import pefile  # noqa: F401
    HAVE_EMU = True
except ImportError:
    HAVE_EMU = False

DLLS = ['sh3sim', 'missionengine', 'effectmanagers', 'envsim', 'sh3sound', 'sh3collisions']
EXE_ORIG = os.path.join(toolpaths.ROOT, 'vanilla', 'sh3.exe.vanilla')

# (image, original address, original length, symbol)
EQUAL = [
    ('sh3sim', 0x1000d9b0, 0x190, '?RangeAt@wpn_Cannon@@UAEMM@Z'),
    ('sh3sim', 0x1002ae40, 0x2c0, '?OnNetMessage@CSimKGunNet@@UAEHPAVCSimMsg@@@Z'),
    ('sh3exe', 0x004c1480, 0x1c0, '?CanAttack@CAttackTask@@QAE_NXZ'),
    ('sh3exe', 0x004e1f00, 0x170, '?CheckShipsInRange@CGameInfo@@QAE_NPAUCGameSimView@@HPAH111@Z'),
    ('sh3collisions', 0x100157b0, 0x160, '?SweptSphere@@YAMPAM0000@Z'),
    ('effectmanagers', 0x10003c50, 0x60, '?Execute@HullIntegrity@@UAE_NPAXPAD@Z'),     # COL-79: no fix line since kind3a (the m_fMax test went)
]
# (image, address, length, symbol, the number of the fix's own x87 lines)
KEPT = [
    ('missionengine', 0x10001810, 0x260,
     '?EvolveRandomGroupInstance@CMissionEngine@@AAEXPAVCRandomUnitGroupInst@@PAVCRandomUnitGroup@@N@Z', 4),
    ('sh3exe', 0x0041df60, 0x80, '?Decay@CPageBarracks@@QAEXMPAM@Z', 2),
    ('sh3exe', 0x004bee70, 0x660, '?CreateAirStrike@CMisUnitsConfig@@QAEXPAVCTypeID@@HH0HVCEarthCoords@@1@Z', 19),
    ('sh3exe', 0x004bb850, 0x270, '?UpdateUnits@CMisUnitsConfig@@QAEXXZ', 4),
    ('sh3exe', 0x004e86a0, 0x7f0, '?PlayerAwardMedals@CGameInfo@@QAEXXZ', 16),
    ('sh3exe', 0x004e25f0, 0x620, '?UpdateRenownInPatrol@CGameInfo@@QAEXPAUCGameSimView@@@Z', 3),
]
# (image, original address, cases, extra emucheck arguments, environment)
EMULATED = [
    ('sh3sim', '1000d9b0', 200, [], {}),
    ('missionengine', '10001810', 300, [], {}),
    ('envsim', '100099e0', 400, [], {}),
    ('sh3exe', '0041df60', 100, [], {}),
    ('sh3exe', '004e1f00', 40, ['--max-insns', '4000'], {'EMUCHECK_NULL_FAULT': '1'}),
    ('sh3exe', '004e86a0', 40, ['--max-insns', '4000'], {'EMUCHECK_NULL_FAULT': '1'}),
    ('sh3exe', '0041bea0', 60, ['--max-insns', '4000', '--args', 'i:0:20'], {'EMUCHECK_NULL_FAULT': '1'}),
    ('sh3exe', '004bee70', 40, ['--max-insns', '10000'], {}),
]
P9 = ['1000d100', '1002ae40']       # wpn_Cannon::Init, CSimKGunNet::OnNetMessage
# the measurement harness re/experiments/fpmeasure (realistic inputs, every float written compared, branch paths
# paired): (image, script, arguments); each run must show 0 differing cases and 0 odd path pairs at the three
# precisions.  (CollidePair runs SweptSphere for real; the x87 streams of CollidePair, ImpulseBetween,
# ImpulseOnSurface and vf35 differ from the original's in instruction order only, FLOAT_RESTORE.md section 2)
MEASURED = [
    ('sh3collisions', 'col.py', ['swept', '400']),
    ('sh3collisions', 'col2.py', ['pair', '200']),
    ('sh3collisions', 'col.py', ['ib', '300']),
    ('sh3collisions', 'col.py', ['ios', '300']),
    ('sh3sim', 'air.py', ['300']),
    ('sh3sim', 'air.py', ['300', '--tie']),
]
FPMEASURE = os.path.join(RE, 'experiments', 'fpmeasure')


def _env():
    return dict(os.environ, SH3_CLTMP_ANYLEN='1', PYTHONIOENCODING='utf-8')


def _originals_exist():
    import dll_recipes
    return os.path.exists(EXE_ORIG) and all(os.path.exists(dll_recipes.RECIPES[i]['original']) for i in DLLS)


# Skipped on SH3-Modernization and the branches made from it (the user, 2026-12-18; STAGE3C_WORKPLAN D16): this
# suite proves the VC7.1 build's x87 code equal to the original, a guarantee of SH3-Premodernization, where it
# keeps running. Here the shipped builds are VS2022 SSE2 (last-bit drift accepted) and the cleanup renamed and
# moved functions, routed Random32 through [Debug] RandomLog and changed some VC7.1 x87 code (13 subtests failed).
@unittest.skip('SH3-Premodernization only (VC7.1 x87 equality); see the comment above')
@unittest.skipUnless(HAVE_EMU and os.path.exists(os.path.join(toolpaths.VC71, 'bin', 'link.exe')) and
                     _originals_exist(), 'needs the toolchain, unicorn / capstone / pefile and the original images')
class FloatRestore(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build = os.environ.get('SH3_FP_BUILD')
        cls.log = ''
        if cls.build:
            return
        cls.build = relinktmp.mkdtemp('fprestore_')
        env = _env()
        env['BUILDTUS_OUT'] = os.path.join(cls.build, 'tus')
        env['SH3MATCH_TMP'] = os.path.join(cls.build, 'tmp')
        p = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_exe.py'), cls.build, '--mode', 'cp+mod',
                            '--no-icon'], capture_output=True, text=True, env=env)
        cls.log += p.stdout[-3000:] + p.stderr[-3000:]
        env['SH3MATCH_TMP'] = os.path.join(cls.build, 'dlls', 'tmp')
        p = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_all_dlls.py'), os.path.join(cls.build, 'dlls'),
                            '--only', ','.join(DLLS), '--stability', '--no-check'], capture_output=True, text=True,
                           env=env)
        cls.log += p.stdout[-3000:] + p.stderr[-3000:]

    def path(self, image):
        import x87cmp
        return x87cmp.build_paths(self.build, image)

    def streams(self, image, va, n, sym):
        import x87cmp
        new, mp = self.path(image)
        self.assertTrue(os.path.exists(new), 'no build of %s: %s' % (image, self.log[-2000:]))
        o = x87cmp.PE(x87cmp.original_path(image))
        pe, nva, nend = x87cmp.ours_range(new, mp, sym)
        return x87cmp.stream(o, va, va + n)[1], x87cmp.stream(pe, nva, nend)[1]

    def test_initializers_in_crt_table(self):
        maps = [os.path.join(self.build, 'sh3.map'), os.path.join(self.build, 'Kernel.map')] + \
            glob.glob(os.path.join(self.build, 'dlls', '*', '*.map'))
        seen = 0
        for m in maps:
            img = next((os.path.splitext(m)[0] + e for e in ('.exe', '.dll', '.act')
                        if os.path.exists(os.path.splitext(m)[0] + e)), None)
            if not img:
                continue
            syms, inits = {}, set()
            for line in open(m, encoding='latin1'):
                p = line.split()
                if len(p) >= 3 and re.fullmatch(r'[0-9a-f]{4}:[0-9a-f]{8}', p[0]) and re.fullmatch(r'[0-9a-f]{8}', p[2]):
                    syms.setdefault(p[1], int(p[2], 16))
                    if p[1].startswith('?StabInit'):
                        inits.add(int(p[2], 16))
            if not inits:
                continue
            import pefile
            pe = pefile.PE(img, fast_load=True)
            mm = pe.get_memory_mapped_image()
            a, z = syms['___xc_a'], syms['___xc_z']
            tab = set(struct.unpack_from('<%dI' % ((z - a) // 4), mm, a - pe.OPTIONAL_HEADER.ImageBase))
            with self.subTest(image=os.path.basename(img)):
                self.assertEqual(inits - tab, set(), 'initializers outside the C++ initializer table')
            seen += 1
        self.assertGreaterEqual(seen, len(DLLS) + 1)

    def test_x87_equal(self):
        for image, va, n, sym in EQUAL:
            with self.subTest(sym):
                a, b = self.streams(image, va, n, sym)
                self.assertTrue(a, 'empty stream')
                self.assertEqual(a, b)

    def test_x87_original_kept(self):
        import x87cmp
        for image, va, n, sym, extra in KEPT:
            with self.subTest(sym):
                a, b = self.streams(image, va, n, sym)
                ins = x87cmp.only_inserted(a, b)
                self.assertIsNotNone(ins, 'the original stream is not kept in order')
                self.assertEqual(len(ins), extra, 'other fix lines than recorded: %s' % ins)

    def emucheck(self, image, addr, cases, extra, env):
        new, mp = self.path(image)
        cmd = [sys.executable, os.path.join(TOOLS, 'emucheck.py'), addr, '--image', image, '--new', new,
               '--cases', str(cases), '--fpcw', 'std', '--stab-off', '--dlls', os.path.join(self.build, 'dlls')]
        if image == 'sh3exe':
            cmd += ['--original', EXE_ORIG]
        e = _env()
        e.update(env)
        p = subprocess.run(cmd + list(extra), capture_output=True, text=True, env=e, cwd=RE)
        return p.returncode, p.stdout + p.stderr

    def test_emulated(self):
        for image, addr, cases, extra, env in EMULATED:
            with self.subTest(image=image, addr=addr):
                rc, out = self.emucheck(image, addr, cases, extra, env)
                self.assertIn('all precisions (0x037f, 0x027f, 0x007f)', out, out[-2000:])
                self.assertEqual(rc, 0, out[-2000:])

    def sh3sim_deps(self):
        new, _ = self.path('sh3sim')
        deps = os.path.join(os.path.dirname(new), 'deps')       # h9.py: the dependency builds next to SH3Sim.act
        for d in glob.glob(os.path.join(self.build, 'dlls', '*')):
            if os.path.isdir(d) and os.path.basename(d) not in ('sh3sim', 'tmp'):
                t = os.path.join(deps, os.path.basename(d))
                if not os.path.exists(t):
                    os.makedirs(t)
                    for f in glob.glob(os.path.join(d, '*.dll')) + glob.glob(os.path.join(d, '*.act')) + \
                            glob.glob(os.path.join(d, '*.map')) + glob.glob(os.path.join(d, '*.lib')):
                        shutil.copy(f, t)
        return new

    def test_measured(self):
        sim = self.sh3sim_deps()
        e = _env()
        e.update(FPM_BUILD=self.build, FPM_DLLS=os.path.join(self.build, 'dlls'), FPM_SIM_NEW=sim, H9_NEW=sim,
                 FPM_COL_NEW=self.path('sh3collisions')[0])
        for image, script, args in MEASURED:
            with self.subTest(script=script, args=' '.join(args)):
                p = subprocess.run([sys.executable, os.path.join(FPMEASURE, script)] + args, capture_output=True,
                                   text=True, env=e, cwd=FPMEASURE)
                out = p.stdout + p.stderr
                rows = [ln for ln in out.splitlines() if re.search(r' (64|53|24)-bit: \d+ cases', ln)]
                self.assertEqual(len(rows), 3, out[-2000:])
                for ln in rows:
                    self.assertIn('float-diff 0 (0.00%), state-diff 0,', ln, out[-2000:])
                    self.assertIn('odd-pair cases 0 ', ln, out[-2000:])

    def test_p9_harness(self):
        new = self.sh3sim_deps()
        e = _env()
        e.update(H9_NEW=new, EMUCHECK_STAB_OFF='1', EMUCHECK_FPX='1')
        p = subprocess.run([sys.executable, os.path.join(RE, 'experiments', 'p9', 'cases9.py'), '--fpcw', 'both'] + P9,
                           capture_output=True, text=True, env=e, cwd=os.path.join(RE, 'experiments', 'p9'))
        out = p.stdout + p.stderr
        for f in P9:
            with self.subTest(f):
                line = next((ln for ln in out.splitlines() if ln.startswith(f + ' ') and 'runs,' in ln), '')
                self.assertTrue(line.endswith('-> PASS') and ' 0 DIFFERENT' in line, out[-2000:])


if __name__ == '__main__':
    unittest.main()
