r"""run_replay.py: TEST_PLAN.md T2 (record and replay), the whole pipeline without the game.

Usage: python run_replay.py [--dll KERNEL_DLL] [--out DIR] [--vs2022] [--arglog-img DIR] [--img DIR]

 1. Builds the INSTRUMENTED images (the define SH3_ARGLOG): VC7.1 with re/tools/build_all_dlls.py --arglog, or with
    --vs2022 VS2022 with build_vs.cmd -ArgLog (src/tests/vs2022.py); --arglog-img: a finished build instead.
 2. Runs test_arglog_record.exe (built by VS2022, as src/tests/diff's imgdrv) next to Kernel.dll, EnvSim.act and
    SH3Sim.act of that build: it calls recorded functions of the three images with realistic values (camera planes,
    world positions, astronomical angles; both calling conventions of SH3Sim's float helpers).
      a. communitypatches.ini [Debug] ArgLog=0: the recorder stays off (SH3ArgLogOn 0) and writes no ArgLog.bin;
      b. ArgLog=100000: ArgLog.bin holds a record of every call with the values the program printed (EXPECT lines),
         one record for the repeated input (the hash), only known function ids.
 3. Imports it with re/tools/arglog_import.py --out into OUT\rec (the repository's recordings are not touched).
 4. Replays it: the Kernel harnesses K7 (run_tests.py) and CAM (run_cam_tests.py --diff-only) with --dll (OUR normal
    Kernel.dll of the toolchain: natively, VC7.1 or VS2022, against the emulated 1.4b), and run_fn_dll.py /
    run_fn_sim.py (OUR normal VC7.1 EnvSim / SH3Sim emulated against the emulated 1.4b; with --vs2022 too: the
    recording then comes from the VS2022 build, the comparison is the VC7.1 one, as those harnesses only have that);
    each must PASS and run the recorded inputs ("replay: ...", none differing).
 5. Teeth: test_kernel_calls.cpp built with /DARGLOG_TEETH (a deliberately broken Transform3D::Inverse: translations
    clamped to +-1000) runs K7's Inverse cases: every generated case must still pass, a recorded one must fail.
Exit status 0 = every step passed.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
REPO = os.path.abspath(os.path.join(TESTS, '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
sys.path[:0] = [TOOLS, TESTS, os.path.join(TESTS, 'Kernel')]
import vs2022  # noqa: E402
import toolpaths  # noqa: E402
import arglog  # noqa: E402

# the instrumented build: (build_all_dlls key, file); the recorder is in Kernel.dll, the others import it
ARGLOG_IMAGES = [('kernel', 'Kernel.dll'), ('property', 'property.dll'), ('messagenet', 'MessageNet.dll'),
                 ('filemanager', 'FileManager.dll'), ('utils', 'Utils.dll'), ('simdata', 'SimData.dll'),
                 ('envsim', 'EnvSim.act'), ('sh3sim', 'SH3Sim.act')]
# the normal VC7.1 images run_fn_dll / run_fn_sim compare (their --img)
EMU_IMAGES = ['kernel', 'property', 'messagenet', 'filemanager', 'utils', 'simdata', 'drawlib', 'statemachine',
              'envsim', 'sh3sim']
# the functions test_arglog_record.cpp calls (by address: the .map RVAs)
CALLED = [('Kernel.dll', '?SetParameters@sCamera@@QAEXMMMMMMMMMM@Z'),
          ('Kernel.dll', '?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z'),
          ('Kernel.dll', '?ViewportTo3D@sCamera@@QAEXAAY02M0@Z'), ('Kernel.dll', '?Projection@sCamera@@QAEXPAM0AAM@Z'),
          ('Kernel.dll', '?Inverse@Transform3D@@QAEXAAU1@@Z'),
          ('Kernel.dll', '?SetRotation@Transform3D@@QAEXMMMW4AxisMode@@@Z'),
          ('Kernel.dll', '?MatrixProduct@@YAXAAY122M00@Z'), ('Kernel.dll', '?Normalize@@YAMAAY02M0@Z'),
          ('Kernel.dll', '?QuatToMatrix@@YAXAAUQuat@@AAY122M@Z'), ('EnvSim.act', '?LerpColor@@YAIIIM@Z'),
          ('EnvSim.act', '?VectorLerp@@YAXAAY02M00M@Z'), ('EnvSim.act', '?MoonLongitudeTerms@@YANNNNNNN@Z'),
          ('EnvSim.act', '?GetG@FogTable@@QAEMXZ'), ('SH3Sim.act', '?SimClampAngle@@YAMMMM@Z'),
          ('SH3Sim.act', '?SimRound@@YAMM@Z')]
MAPLINE = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s')
FAILS = []


def log(msg):
    print(msg)
    sys.stdout.flush()


def check(ok, what):
    log('  %s %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        FAILS.append(what)
    return ok


def env_build():
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    if 'SH3_THIRD_PARTY' not in env and not os.path.isdir(os.path.join(REPO, 'third_party')):
        main = os.path.join(os.path.dirname(os.path.dirname(REPO)), 'third_party')
        if os.path.basename(os.path.dirname(REPO)).lower() == 'build' and os.path.isdir(main):
            env['SH3_THIRD_PARTY'] = main
    return env


def build_all_dlls(out, keys, arglog_on):
    r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'build_all_dlls.py'), out, '--only', ','.join(keys),
                        '--jobs', '2', '--no-check'] + (['--arglog'] if arglog_on else []), capture_output=True,
                       text=True, errors='replace', env=env_build())
    if r.returncode:
        raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])


def image_base(path):
    with open(path, 'rb') as f:
        d = f.read(0x400)
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    return struct.unpack_from('<I', d, pe + 0x34)[0]


def instrumented(a, out):
    """{file: (image path, map path)} of the instrumented build."""
    if a.vs2022:
        d = os.path.abspath(a.arglog_img) if a.arglog_img else os.path.join(out, 'arglog_vs')
        if not a.arglog_img:
            log('build_vs.cmd -ArgLog -Project ... -Out %s' % d)
            vs2022.build_images([os.path.splitext(f)[0] for _, f in ARGLOG_IMAGES], d, arglog=True)
        return {f: (os.path.join(d, f), os.path.join(d, os.path.splitext(f)[0] + '.map')) for _, f in ARGLOG_IMAGES}
    d = os.path.abspath(a.arglog_img) if a.arglog_img else os.path.join(out, 'arglog_v71')
    if not a.arglog_img:
        log('build_all_dlls.py %s --arglog' % d)
        build_all_dlls(d, [k for k, _ in ARGLOG_IMAGES], True)
    return {f: (os.path.join(d, k, f), os.path.join(d, k, os.path.splitext(f)[0] + '.map')) for k, f in ARGLOG_IMAGES}


def build_driver(out):
    d = os.path.join(out, 'drv')
    os.makedirs(d, exist_ok=True)
    exe = os.path.join(d, 'test_arglog_record.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O1', '/MD', '/EHsc', '/W3', '/D_CRT_SECURE_NO_WARNINGS', '/Fo' + d + '\\',
                    '/Fe' + exe, os.path.join(HERE, 'test_arglog_record.cpp')], d)
    if r.returncode:
        raise SystemExit('test_arglog_record.cpp build failed:\n%s' % (r.stdout + r.stderr)[-4000:])
    return exe


def run_dir(a, out, images, drv):
    rd = os.path.join(out, 'run')
    shutil.rmtree(rd, ignore_errors=True)
    os.makedirs(rd)
    for f, (img, _) in images.items():
        shutil.copyfile(img, os.path.join(rd, f))
    if not a.vs2022:
        import run_tests
        for crt in ('msvcr71.dll', 'msvcp71.dll'):
            shutil.copyfile(os.path.join(os.path.dirname(run_tests.MSVCR71), crt), os.path.join(rd, crt))
    shutil.copyfile(drv, os.path.join(rd, os.path.basename(drv)))
    syms = {}
    for f, (img, mp) in images.items():
        base = image_base(img)
        for line in open(mp, encoding='latin1'):
            m = MAPLINE.match(line)
            if m:
                syms.setdefault((f, m.group(1)), int(m.group(2), 16) - base)
    with open(os.path.join(rd, 'syms.txt'), 'w', newline='\n') as fo:
        for f, n in CALLED:
            if (f, n) in syms:
                fo.write('%s %s %x\n' % (f, n, syms[(f, n)]))
    return rd


def record(rd, n):
    """test_arglog_record.exe with [Debug] ArgLog=n: (stdout, ArgLog.bin path or None)"""
    with open(os.path.join(rd, 'communitypatches.ini'), 'w', newline='\r\n') as f:
        f.write('[Debug]\nArgLog=%d\n' % n)
    binp = os.path.join(rd, 'ArgLog.bin')
    if os.path.exists(binp):
        os.remove(binp)
    r = subprocess.run([os.path.join(rd, 'test_arglog_record.exe'), 'syms.txt'], cwd=rd, capture_output=True,
                       text=True, errors='replace', timeout=120)
    check(r.returncode == 0, 'test_arglog_record (ArgLog=%d) exit status %d %s' % (
        n, r.returncode, ' '.join(l for l in r.stdout.splitlines() if l.startswith('FAIL'))[:400]))
    return r.stdout, binp if os.path.exists(binp) else None


def matches(rec, items):
    for kind, key, data in items:
        if kind == 'V':
            ok = rec.value(key) == data if len(data) == 4 else any(
                it.kind == 'V' and it.slot == key and it.data == data for it in rec.items)
        elif kind == 'P':
            ok = any(it.kind == 'P' and it.slot == key and it.off == 0 and it.data == data for it in rec.items)
        else:
            ok = any(it.kind == 'T' and it.off == key and it.data == data for it in rec.items)
        if not ok:
            return False
    return True


def check_recording(stdout, binp):
    recs, probs = arglog.read(binp, strict=True)
    check(not probs, 'ArgLog.bin reads whole (%d records)' % len(recs))
    unknown = sorted({r.fn for r in recs if r.fn not in arglog.FUNCTIONS})
    check(not unknown, 'every record is of a known function id %s' % (unknown or ''))
    expects = []
    for line in stdout.splitlines():
        p = line.split()
        if p[:1] == ['EXPECT']:
            items = [(t[0], int(t[1:t.index('=')]), bytes.fromhex(t[t.index('=') + 1:]))
                     for t in p[2:]]
            expects.append((p[1], items))
    check(len(expects) >= 15, '%d calls expected in the recording' % len(expects))
    for fn, items in expects:
        check(any(r.fn == fn and matches(r, items) for r in recs), 'recorded: %s %s' % (
            fn, ' '.join('%s%x' % (k, s) for k, s, _ in items)))
    n = lambda f: sum(r.fn == f for r in recs)  # noqa: E731
    check(n('EnvSim!LerpColor') == 1, 'the repeated LerpColor input recorded once (%d)' % n('EnvSim!LerpColor'))
    check(n('SH3Sim!SimClampAngle') == 2, 'two different SimClampAngle inputs, two records (%d)'
          % n('SH3Sim!SimClampAngle'))
    return recs


def replay_run(what, script, args, need):
    """one harness with the imported recording; need: the regular expression of its replay line"""
    t0 = time.time()
    r = subprocess.run([sys.executable, '-I', script] + args, capture_output=True, text=True, errors='replace',
                       cwd=os.path.dirname(script), timeout=3600)
    out = r.stdout + r.stderr
    lines = [l for l in out.splitlines() if re.search(need, l)]
    check(r.returncode == 0 and bool(lines), '%s: exit status %d, %s (%.0f s)' % (
        what, r.returncode, lines[0].strip() if lines else 'no replay line', time.time() - t0))
    if r.returncode or not lines:
        log('\n'.join('      ' + l for l in out.splitlines()[-30:]))


def teeth(a, dll, out, rec_dir):
    """K7's Transform3D::Inverse cases against the deliberately broken copy (ARGLOG_TEETH)"""
    import run_tests
    import build_kernel
    run_tests.use_vs2022(a.vs2022)
    os.environ['SH3_ARGLOG_REPLAY'] = rec_dir
    d = os.path.join(out, 'teeth')
    os.makedirs(os.path.join(d, 'obj'), exist_ok=True)
    orig = os.path.join(d, 'Kernel_orig.dll')
    shutil.copyfile(build_kernel.RECIPES['kernel']['original'], orig)
    ddir = os.path.dirname(dll)
    if not a.vs2022:
        shutil.copyfile(run_tests.MSVCR71, os.path.join(ddir, 'msvcr71.dll'))
    specs = {'Transform3D::Inverse': run_tests.SPECS['Transform3D::Inverse']}
    lines, expect, info = run_tests.build_cases(dll, orig, 40, 1, specs=specs)
    cases = os.path.join(d, 'cases.txt')
    with open(cases, 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    res = {}
    for label, flags in (('normal', []), ('broken', ['/DARGLOG_TEETH'])):
        exe = os.path.join(ddir, 'test_kernel_calls_%s.exe' % label)
        run_tests.compile_exe(os.path.join(TESTS, 'Kernel', 'test_kernel_calls.cpp'), exe, os.path.join(d, 'obj'),
                              [run_tests.kernel_lib(dll), 'user32.lib'], flags)
        rp = os.path.join(d, 'results_%s.txt' % label)
        subprocess.run([exe, cases, rp], capture_output=True, text=True, cwd=ddir, timeout=600)
        os.remove(exe)
        st = run_tests.compare_cases(rp, expect, info)['Transform3D::Inverse']
        res[label] = (st['diff'] - st['replay_diff'], st['replay_diff'], info['Transform3D::Inverse']['replay'])
    nrep = res['normal'][2]
    check(nrep > 0, 'teeth: %d recorded Transform3D::Inverse input(s) among the cases' % nrep)
    check(res['normal'][:2] == (0, 0), 'teeth: our Inverse passes the generated and the recorded cases %s'
          % (res['normal'][:2],))
    check(res['broken'][0] == 0, 'teeth: the broken Inverse passes every generated case (%d differ)' % res['broken'][0])
    check(res['broken'][1] > 0, 'teeth: the broken Inverse fails %d of %d recorded case(s)' % (res['broken'][1], nrep))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--dll', help='OUR normal Kernel.dll of the toolchain (K7 / CAM / teeth); default: build one')
    ap.add_argument('--out', default=os.path.join(HERE, 'build'))
    ap.add_argument('--vs2022', action='store_true', help='the instrumented images and Kernel.dll built with VS2022')
    ap.add_argument('--arglog-img', help='a finished instrumented build (build_all_dlls.py --arglog OUT, or with '
                                         '--vs2022 build_vs.cmd -ArgLog -Out)')
    ap.add_argument('--img', help='build_all_dlls.py OUT of the normal VC7.1 images for run_fn_dll / run_fn_sim')
    a = ap.parse_args(argv)
    import build_kernel
    toolpaths.skip_unless('Replay T2 (it replays into K7 and CAM, differentials of the original Kernel.dll)',
                          build_kernel.RECIPES['kernel']['original'])
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    t0 = time.time()

    log('1. the instrumented images (%s)' % ('VS2022' if a.vs2022 else 'VC7.1'))
    images = instrumented(a, out)
    missing = [p for p, _ in images.values() if not os.path.exists(p)]
    if missing:
        raise SystemExit('missing instrumented images: %s' % missing)
    drv = build_driver(out)
    rd = run_dir(a, out, images, drv)

    log('2. recording (%s)' % rd)
    so, binp = record(rd, 0)
    check('ArgLogOn 0' in so and binp is None, 'ArgLog=0: recorder off, no ArgLog.bin')
    so, binp = record(rd, 100000)
    check('ArgLogOn 1' in so and binp is not None, 'ArgLog=100000: recorder on, ArgLog.bin written')
    if binp is None:
        log(so)
        log('RESULT: FAIL')
        return 1
    check_recording(so, binp)

    log('3. import')
    rec_dir = os.path.join(out, 'rec')
    shutil.rmtree(rec_dir, ignore_errors=True)
    r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'arglog_import.py'), binp, '--out',
                        os.path.join(rec_dir, 'ArgLog.bin')], capture_output=True, text=True, errors='replace')
    log('\n'.join('    ' + l for l in r.stdout.strip().splitlines()[-6:]))
    imported = arglog.read(os.path.join(rec_dir, 'ArgLog.bin'), strict=True)[0] if r.returncode == 0 else []
    check(r.returncode == 0 and len(imported) > 0, 'arglog_import.py: %d records in %s' % (len(imported), rec_dir))

    log('4. replay')
    dll = os.path.abspath(a.dll) if a.dll else None
    if dll is None:
        if a.vs2022:
            dll = os.path.join(out, 'kernel_vs', 'Kernel.dll')
            vs2022.build_images(['Kernel'], os.path.dirname(dll))
        else:
            build_all_dlls(os.path.join(out, 'kernel_v71'), ['kernel'], False)
            dll = os.path.join(out, 'kernel_v71', 'kernel', 'Kernel.dll')
    vs = ['--vs2022'] if a.vs2022 else []
    need = r'^replay: [1-9]\d* recorded inputs .*: 0 differ'
    replay_run('K7', os.path.join(TESTS, 'Kernel', 'run_tests.py'),
               ['--dll', dll, '--out', os.path.join(out, 'k7'), '--cases', '8', '--arglog', rec_dir] + vs, need)
    replay_run('CAM', os.path.join(TESTS, 'Kernel', 'run_cam_tests.py'),
               ['--dll', dll, '--out', os.path.join(out, 'cam'), '--cases', '20', '--diff-only', '--arglog', rec_dir]
               + vs, need)
    img = os.path.abspath(a.img) if a.img else os.path.join(out, 'img_v71')
    if not a.img:
        log('   build_all_dlls.py %s (the normal VC7.1 images of run_fn_dll / run_fn_sim)' % img)
        build_all_dlls(img, EMU_IMAGES, False)
    replay_run('fn_dll (EnvSim)', os.path.join(TESTS, 'invariants', 'run_fn_dll.py'),
               ['--img', img, '--only', 'EnvSim!LerpColor,EnvSim!VectorLerp,EnvSim!MoonLongitudeTerms,'
                'EnvSim!FogTable::GetG', '--arglog', rec_dir], r'^replay: [1-9]\d* recorded input')
    replay_run('fn_sim (SH3Sim)', os.path.join(TESTS, 'invariants', 'run_fn_sim.py'),
               ['--img', img, '--only', 'SimClampAngle,SimRound', '--arglog', rec_dir],
               r'^replay: [1-9]\d* function\(s\) with recorded inputs')

    log('5. teeth')
    teeth(a, dll, out, rec_dir)

    log('run_replay: %d failure(s) (%.0f s)' % (len(FAILS), time.time() - t0))
    log('RESULT: %s' % ('FAIL' if FAILS else 'PASS'))
    return 1 if FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
