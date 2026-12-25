r"""run_all.py: every native test suite on VC7.1, on VS2022 or on both (stage 3a WP8 item 1,
docs/modernization/STAGE3A_WORKPLAN.md section 6 step 1).

Usage: python run_all.py [--toolchain vc71|vs2022|both|none] [--x64 [--guard-heap]] [--jobs N] [--only NAME[,NAME...]] [--out DIR]

Each suite's own runner is started once per toolchain (`<runner> [--vs2022]`) in a fresh process; its output goes
to OUT\<toolchain>\<suite>.log (default OUT = src\tests\build\all, ignored by git) and its exit status decides PASS / FAIL.  At the
end a table: suite, VC7.1 result, VS2022 result.  Rows marked "both" are differentials that build and run both
toolchains themselves (VC7.1 + msvcr71 against VS2022 + UCRT): they run once and their result is shown in both
columns.  Kernel.dll is built once per toolchain (build_kernel.py for VC7.1, build_vs.cmd -Project Kernel for VS2022,
into OUT\<toolchain>\kernel_dll) and handed to the Kernel runners with --dll (K7, K1, K3, MSAA and the two parts of
run_cam_tests.py: the sCamera differential and invariants); their outputs go to OUT\<toolchain>\kernel_<x>.
--x64 (stage 3c, docs/modernization/STAGE3C_WORKPLAN.md X2 / X4) adds a third column, VS2022 x64, for the suites in
X64_SUITES: those whose runner can build and run its tests as x64 programs.  Most cannot yet (the game's TUs compile
for x64 only after the port, X3); a suite joins with an entry there.  Its x64 run is `<runner> --vs2022 <the entry's
arguments>`; an entry of [] means the suite's --vs2022 run already covers x64 (layout: its x64 probes and
test_x64_blockers.cpp), so when the VS2022 column runs too, the x64 column shows that run's result.  The Kernel suites
in X64_SUITES (@kernel, X3) get an x64 Kernel.dll of their own (build_vs.cmd -Arch x64 -Project Kernel, into
OUT\x64\kernel_dll) and their runner's --x64.
--guard-heap (stage 3c, STAGE3C_WORKPLAN section 12) runs the x64 column with SH3_GUARD_HEAP=1: its test programs,
the TUs they compile and its Kernel.dll (OUT\x64\kernel_dll_guard) are built with Modernization\GuardHeap.h, the
guarded, poisoning heap (src/tests/vs2022.py guard_heap).  The VC7.1 / VS2022 x86 columns and the 'both'
differentials are not affected; an x64 entry of [] shows the (unguarded) VS2022 run as before.  --toolchain none
(with --x64): only the x64 column, without the 'both' differentials.
Exit status 0 = every suite run passed.
"""
import argparse
import os
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
sys.path.insert(0, HERE)
import thistree  # noqa: E402,F401  SH3_UBI -> this checkout's src (inherited by build_kernel.py and every runner)
import toolpaths  # noqa: E402  (the VC7.1 tools: absent on a machine without them -> that column SKIPs)

# name, runner (relative to src\tests), extra arguments, mode: 'tc' = once per toolchain (--vs2022 for VS2022),
# 'both' = a differential of both toolchains, run once
SUITES = [
    ('CommunityPatches', r'CommunityPatches\run_tests.py', [], 'tc'),
    ('CP ini fallback', r'CommunityPatches\run_ini_fallback.py', [], 'tc'),
    ('CP data', r'CommunityPatches\run_cp_data.py', [], 'tc'),
    ('FileManager', r'FileManager\run_tests.py', [], 'tc'),
    ('invariants T7 lists', r'invariants\t7_lists.py', [], 'both'),
    ('FileManager --stability', r'FileManager\run_tests.py', ['--stability'], 'tc'),
    ('formats', r'formats\run_tests.py', [], 'tc'),
    ('layout', r'layout\run_tests.py', [], 'tc'),
    ('layout views', r'layout\run_views.py', [], 'tc'),     # X3: client and DLL views of a module's classes agree
    ('game/font', r'game\font\run_tests.py', [], 'tc'),
    ('game/gameinfo', r'game\gameinfo\run_tests.py', [], 'tc'),
    ('game/GameInfoSensor', r'game\GameInfoSensor\run_tests.py', [], 'tc'),
    ('game/Sea', r'game\Sea\run_tests.py', [], 'tc'),
    ('game/TerUtils', r'game\TerUtils\run_tests.py', [], 'tc'),
    ('invariants/EnvSim', r'invariants\run_env_inv.py', [], 'tc'),
    ('invariants/coverage', r'invariants\run_coverage.py', [], 'both'),
    ('invariants/fields', r'invariants\run_fields.py', [], 'both'),
    ('invariants/fn_sh3a', r'invariants\run_fn_sh3a.py', [], 'both'),     # sh3.exe float functions vs the emulated 1.4b
    ('invariants/fn_sh3b', r'invariants\run_fn_sh3b.py', [], 'both'),   # sh3.exe functions vs the emulated 1.4b (T3 slice sh3b)
    ('invariants/fn_sim', r'invariants\run_fn_sim.py', [], 'both'),
    ('invariants/fn_dll', r'invariants\run_fn_dll.py', [], 'tc'),
    ('Kernel K7', r'Kernel\run_tests.py', ['@kernel', 'k7'], 'tc'),
    ('Kernel K1', r'Kernel\run_k1_tests.py', ['@kernel', 'k1'], 'tc'),
    ('Kernel K3', r'Kernel\run_k3_tests.py', ['@kernel', 'k3'], 'tc'),
    ('Kernel MSAA', r'Kernel\run_ms_tests.py', ['@kernel', 'ms'], 'tc'),
    ('Kernel late binding', r'Kernel\run_lb_tests.py', ['@kernel', 'lb'], 'tc'),     # KRN-71 FixLateBindingIndex
    ('Kernel scene load', r'Kernel\run_scene_load.py', ['@kernel', 'scene', '--build-plugins'], 'tc'),     # 3c section 12: every game scene file, with every plugin of an x64 build (x64; x86: SKIP)
    ('guard heap', r'guardheap\run_guardheap.py', [], 'tc'),     # 3c section 12: GuardHeap.h catches what it should (x64; x86: SKIP)
    ('Kernel CAM', r'Kernel\run_cam_tests.py', ['@kernel', 'cam', '--diff-only'], 'tc'),
    ('Kernel CAM inv', r'Kernel\run_cam_tests.py', ['@kernel', 'caminv', '--inv-only'], 'tc'),
    ('Kernel MATH inv', r'Kernel\run_math_inv.py', ['@kernel', 'mathinv'], 'tc'),
    ('Replay T2', r'replay\run_replay.py', ['@kernel', 'replay'], 'tc'),
    ('menubase', r'menubase\run_tests.py', [], 'tc'),
    ('Mission', r'Mission\run_tests.py', [], 'tc'),
    ('ModApi', r'ModApi\run_tests.py', [], 'tc'),     # the mod API host (VS2022 only; the VC7.1 run passes with a note)
    ('ModApi passthrough', r'ModApi\run_passthrough.py', [], 'tc'),     # hooks with pass-through handlers = no host (emulated, VS2022 x86)
    ('ModApi passthrough teeth', r'ModApi\run_passthrough.py', ['--teeth'], 'tc'),     # value-changing handlers: seen
    ('ModApi filter effects', r'ModApi\run_passthrough.py', ['--effects'], 'tc'),     # each filter's value applied
    ('ModApi passthrough provider', r'ModApi\run_passthrough.py', ['--provider'], 'tc'),     # 5B: a weather provider giving the game's targets back (fog in rain, intensity)
    ('Modernization', r'Modernization\run_tests.py', [], 'tc'),
    ('Modernization layout', r'Modernization\run_layout.py', [], 'tc'),
    ('movietex FFmpeg', r'movietex\run_ffmpeg.py', [], 'tc'),     # X3: x64 Bink on FFmpeg 9.x (x86 runs: SKIP)
    ('SH3', r'SH3\run_tests.py', ['--no-diff'], 'tc'),
    ('SH3 com_rules', r'SH3\run_com_rules.py', [], 'both'),
    ('SH3 crt_parse --print', r'SH3\run_crt_parse.py', ['--print'], 'both'),
    ('sh3commands', r'sh3commands\run_tests.py', ['--no-diff'], 'tc'),
    ('sh3commands stabfmt', r'sh3commands\run_stabfmt.py', [], 'both'),
    ('SimData', r'SimData\run_tests.py', [], 'tc'),
    ('Sound MP3 vs 1.4b', r'Sound\run_mp3_compare.py', [], 'tc'),     # dr_mp3 (ours) against the emulated 1.4b mpglib port
    ('Sound OGG 1.0 vs 1.3.7', r'Sound\run_ogg_compare.py', [], 'tc'),     # libvorbis 1.3.7 against 1.0 on every distinct game OGG
    ('Stability', r'Stability\run_tests.py', [], 'tc'),
    ('Stability T7', r'Stability\run_t7.py', [], 'both'),     # VC7.1 build vs the emulated 1.4b (TEST_PLAN T7)
    ('Stability T7 fix_a', r'Stability\run_t7_fixa.py', [], 'both'),     # round 2: category A fixes (COL, SIM, MP, KRN, G*)
    ('Stability fix_a native', r'Stability\run_fixa_native.py', [], 'tc'),     # round 2: native tests of fix_a's slice
    ('Stability T7 fixb', r'Stability\run_t7_fixb.py', [], 'both'),     # round 2 slice fix_b: as Stability T7
    ('Stability fixb native', r'Stability\native_fixb\run_native_fixb.py', [], 'tc'),     # round 2 slice fix_b: the file-reading switches
    # --- X3 round 2b (stage 3c: SimData, EnvSim, SH3Collisions, MissionEngine, SH3Sim, sh3.exe) ---
    ('Modernization ftol D13', r'Modernization\run_ftol.py', [], 'both'),     # SH3_FTOL on x64 = x86's x87 casts
    ('game SeaFFT x64 kernels', r'game\SeaFFT\run_seafft.py', [], 'both'),     # x64's intrinsics = x86's SSE asm
    # --- end X3 round 2b ---
    # --- X3 round 3 / X4 ---
    ('Sound OGG x86 vs x64', r'Sound\run_ogg_x64.py', [], 'both'),     # D13 in Sound: libvorbis's x87-helper sites; x86 = x64 decoding
    ('Diff x64', r'diff\run_diff_x64.py', ['--quick'], 'both'),     # X4: the function differential, VS2022 x64 = x86 bit for bit
    # --- end X3 round 3 / X4 ---
    ('Modernization view checks', r'Modernization\run_view_checks.py', [], 'both'),     # X3 round 6: class-ID casts, view structs (sources only), union views (VS2022 x86 / x64 layouts)
]
TC_NAMES = {'vc71': 'VC7.1', 'vs2022': 'VS2022', 'x64': 'VS2022 x64'}
# --x64: the suites that run as x64 programs (the VS2022 x64 compiler), with the arguments added to --vs2022 for that
# run; [] = the suite's --vs2022 run builds and checks its x64 part itself (no second run when that column runs too)
X64_SUITES = {
    'layout': [],     # src/tests/layout: LAYOUT_TABLE.tsv's x64 column and test_x64_blockers.cpp on x64
    'layout views': [],     # its --vs2022 run checks the x64 views too
    'Kernel K1': ['--x64'],     # X3: the controllers on the x64 Kernel.dll
    'Kernel K3': ['--x64'],     # X3: the K3 fixes on the x64 Kernel.dll
    'Kernel late binding': ['--x64'],     # X3: the late-binding solver (bindhash, EngIdPtr) on the x64 Kernel.dll
    'Kernel scene load': ['--x64'],     # section 12: Kernel's scene loader over the Steam and GWX scene files
    'guard heap': ['--x64'],     # section 12: the guarded heap's own cases
}
# X3 round 2a (anim, DrawLib, Particles, EffectManagers, camera, EventCamera, BezierWaypoint, LipsSync, Intro,
# StateMachineCtl, SH3Controllers, Sound, SH3Sound, Multiplayer, movietex): their native suites with an x64 run.  (The
# Sound MP3 / OGG comparisons load a VC7.1 x86 reference DLL into the same process: no x64 run.)
X64_SUITES.update({
    'movietex FFmpeg': ['--x64'],     # FFmpeg 9.x from SH3_FFMPEG_DIR (absent: that part SKIPs; the missing-DLL part runs)
})
# X4 (STAGE3C_WORKPLAN section 9): every native suite whose tests build as x64 programs.  The runners take --x64
# (vs2022.py: the x64 toolset, build folders of their own, x86-mangled /ALTERNATENAME fakes bound to their x64 names).
# x86-only, with the reasons in section 9: the emulator suites (invariants/*, Stability T7*, Replay T2, Kernel CAM /
# MATH inv, SH3 com_rules / crt_parse, sh3commands stabfmt: the original 1.4b binaries), the Sound MP3 / OGG
# comparisons (an x86 reference in the same process), Stability fix_a native (x86 calling-convention fakes), Kernel K7
# / MSAA (x86 D3D9 test doubles); the 'both' differentials compare x86 and x64 themselves (Modernization ftol D13,
# game SeaFFT x64 kernels, Sound OGG x86 vs x64, Diff x64).
X64_SUITES.update({name: ['--x64'] for name in (
    'CommunityPatches', 'CP ini fallback', 'CP data', 'FileManager', 'formats', 'game/font', 'game/gameinfo',
    'game/GameInfoSensor', 'game/Sea', 'game/TerUtils', 'menubase', 'Mission', 'ModApi', 'Modernization',
    'Modernization layout', 'SimData', 'Stability', 'Stability fixb native', 'FileManager --stability', 'SH3',
    'sh3commands')})


GUARD = False     # --guard-heap: the x64 column with SH3_GUARD_HEAP=1


def tc_dir(tc):
    """the output folder name of a column: x64_guard for the x64 column with --guard-heap"""
    return 'x64_guard' if GUARD and tc == 'x64' else tc


def tc_env(tc):
    """the environment of a column's runs: SH3_GUARD_HEAP=1 only for the x64 column with --guard-heap"""
    env = dict(os.environ)
    env.pop('SH3_GUARD_HEAP', None)
    if GUARD and tc == 'x64':
        env['SH3_GUARD_HEAP'] = '1'
    return env


def build_kernel(tc, out):
    """Kernel.dll of one toolchain into OUT\\<tc>\\kernel_dll (guard heap: kernel_dll_guard); returns (dll path,
    None) or (None, error text)."""
    bdir = os.path.join(out, tc, 'kernel_dll')
    log = os.path.join(out, tc_dir(tc), 'kernel_dll.log')
    os.makedirs(os.path.dirname(log), exist_ok=True)
    if tc in ('vs2022', 'x64'):
        sys.path.insert(0, HERE)
        import vs2022
        saved = os.environ.get('SH3_GUARD_HEAP')
        os.environ.pop('SH3_GUARD_HEAP', None)
        if GUARD and tc == 'x64':
            os.environ['SH3_GUARD_HEAP'] = '1'      # build_images: the guarded heap, into kernel_dll_guard
        try:
            bdir = vs2022.build_images(['Kernel'], bdir, arch='x64' if tc == 'x64' else 'x86')
            text, ok = 'build_vs.cmd -Project Kernel -Out %s: ok\n' % bdir, True
        except SystemExit as e:
            text, ok = str(e), False
        finally:
            os.environ.pop('SH3_GUARD_HEAP', None)
            if saved is not None:
                os.environ['SH3_GUARD_HEAP'] = saved
    else:
        env = dict(os.environ)
        env.setdefault('SH3MATCH_TMP', os.path.join(out, tc, 'kernel_tmp'))
        r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_kernel.py'), bdir, '--jobs', '2'],
                           capture_output=True, text=True, errors='replace', env=env)
        text, ok = r.stdout + r.stderr, r.returncode == 0
    with open(log, 'w', newline='\n') as f:
        f.write(text)
    dll = os.path.join(bdir, 'Kernel.dll')
    return (dll, None) if ok and os.path.exists(dll) else (None, 'Kernel.dll build failed: see %s' % log)


def run_suite(name, runner, extra, tc, out, kernel):
    args = []
    if extra[:1] == ['@kernel']:
        if kernel.get(tc) is None:
            return name, tc, 'FAIL', 0.0, 'no Kernel.dll'
        args = ['--dll', kernel[tc], '--out', os.path.join(out, tc_dir(tc), 'kernel_' + extra[1])] + list(extra[2:])
    else:
        args = list(extra)
    if tc == 'vs2022':
        args.append('--vs2022')
    elif tc == 'x64':
        args += ['--vs2022'] + list(X64_SUITES[name])
    script = os.path.join(HERE, runner)
    log = os.path.join(out, tc_dir(tc), name.replace('/', '_').replace(' ', '_').replace('-', '') + '.log')
    os.makedirs(os.path.dirname(log), exist_ok=True)
    t0 = time.time()
    try:
        r = subprocess.run([sys.executable, script] + args, cwd=os.path.dirname(script), capture_output=True,
                           text=True, errors='replace', timeout=3 * 3600, env=tc_env(tc))
        text, rc = r.stdout + r.stderr, r.returncode
    except subprocess.TimeoutExpired as e:
        text, rc = '%s\nTIMEOUT' % (e.stdout or ''), -1
    dt = time.time() - t0
    with open(log, 'w', newline='\n') as f:
        f.write('> %s %s\n' % (runner, ' '.join(args)))
        f.write(text)
        f.write('\nexit status %d, %.0f s\n' % (rc, dt))
    return name, tc, 'PASS' if rc == 0 else 'FAIL', dt, log


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--toolchain', choices=('vc71', 'vs2022', 'both', 'none'), default='both',
                    help='none: with --x64, only the x64 column (no differentials)')
    ap.add_argument('--x64', action='store_true', help='also the VS2022 x64 runs of the suites in X64_SUITES')
    ap.add_argument('--guard-heap', action='store_true',
                    help='with --x64: the x64 column on the guarded heap (STAGE3C_WORKPLAN section 12)')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--only', help='comma-separated suite names (or name prefixes, e.g. Kernel,game/)')
    ap.add_argument('--out', default=os.path.join(HERE, 'build', 'all'))
    a = ap.parse_args(argv)
    global GUARD
    GUARD = a.guard_heap
    if GUARD and not a.x64:
        ap.error('--guard-heap needs --x64')
    out = os.path.abspath(a.out)
    if a.toolchain == 'none' and not a.x64:
        ap.error('--toolchain none needs --x64')
    tcs = ['vc71', 'vs2022'] if a.toolchain == 'both' else [] if a.toolchain == 'none' else [a.toolchain]
    # no VC7.1 tools on this machine (sh3paths.ini tools / SH3_TOOLS): its runs and the differentials SKIP
    no_vc71 = '' if os.path.exists(os.path.join(toolpaths.VC71, 'bin', 'cl.exe')) else \
        'no VC7.1 compiler at %s (sh3paths.ini tools / SH3_TOOLS; build.cmd -SetupOnly lays it out)' % toolpaths.VC71
    skipped = set()
    if no_vc71 and 'vc71' in tcs:
        print('VC7.1: SKIP (%s)' % no_vc71)
        tcs.remove('vc71')
        skipped.add('vc71')
    suites = SUITES
    if a.only:
        keys = [k.strip().lower() for k in a.only.split(',') if k.strip()]
        suites = [s for s in SUITES if any(s[0].lower() == k or s[0].lower().startswith(k) for k in keys)]
    kernel = {}
    if any(s[2][:1] == ['@kernel'] for s in suites):
        x64k = a.x64 and any(s[2][:1] == ['@kernel'] and s[0] in X64_SUITES for s in suites)
        for tc in tcs + (['x64'] if x64k else []):
            dll, err = build_kernel(tc, out)
            kernel[tc] = dll
            print('Kernel.dll (%s%s): %s' % (TC_NAMES[tc], ', guard heap' if tc_dir(tc) != tc else '', dll or err))
            sys.stdout.flush()
    jobs = []
    for name, runner, extra, mode in suites:
        if mode == 'both':
            if tcs and 'vc71' not in skipped:
                jobs.append((name, runner, extra, 'both'))
        else:
            jobs += [(name, runner, extra, tc) for tc in tcs]
        # the x64 column: a run of its own, unless the suite's VS2022 run (in this call) already covers x64
        if a.x64 and name in X64_SUITES and (X64_SUITES[name] or 'vs2022' not in tcs or mode == 'both'):
            jobs.append((name, runner, extra, 'x64'))
    # the runs of one suite folder share its build folders (FileManager and FileManager --stability both write
    # build\test_*.exe; SH3's differentials sit next to its runner): one worker runs them one after the other
    groups = {}
    for job in jobs:
        groups.setdefault(os.path.dirname(job[1]).lower(), []).append(job)
    results = {}
    lock = threading.Lock()

    def run_group(group):
        for n, r, e, tc in group:
            name, tc, res, dt, log = run_suite(n, r, e, tc, out, kernel)
            with lock:
                results[(name, tc)] = (res, dt, log)
                print('%-26s %-7s %s  (%.0f s)  %s' % (name, TC_NAMES.get(tc, tc), res, dt, log))
                sys.stdout.flush()

    with ThreadPoolExecutor(max_workers=max(1, a.jobs)) as pool:
        for f in [pool.submit(run_group, g) for g in groups.values()]:
            f.result()
    print()
    cols_tc = ('vc71', 'vs2022') + (('x64',) if a.x64 else ())
    row = '%-26s' + ' %-14s' * len(cols_tc)
    print(row % (('suite',) + tuple(TC_NAMES[tc] for tc in cols_tc)))
    print('-' * (26 + 15 * len(cols_tc)))
    for name, runner, extra, mode in suites:
        cols = []
        for tc in cols_tc:
            both = mode == 'both' and tc != 'x64'
            key, note = ((name, 'both'), ' (both)') if both else ((name, tc), '')
            if tc == 'x64' and key not in results and name in X64_SUITES and (name, 'vs2022') in results:
                key, note = (name, 'vs2022'), ' (VS2022 run)'
            if key not in results:
                cols.append('n/a' if tc == 'x64' and name not in X64_SUITES else
                            'SKIP' if tc in skipped or (both and 'vc71' in skipped) else '-')
                continue
            cols.append(results[key][0] + note)
        print(row % ((name,) + tuple(cols)))
    bad = sum(1 for v in results.values() if v[0] != 'PASS')
    print('-' * (26 + 15 * len(cols_tc)))
    print('%d run(s), %d failed; logs in %s%s' % (len(results), bad, out,
                                                 ('\nVC7.1 runs skipped: %s' % no_vc71) if skipped else ''))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
