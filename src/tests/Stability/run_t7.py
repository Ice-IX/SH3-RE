r"""run_t7.py: T7 tests of the category B switches and the stability fixes in the emulator
(docs/modernization/TEST_PLAN.md section 8; the cases: t7cases.py, the method: t7emu.py).

Usage: python run_t7.py [--img DIR] [--exe SH3EXE] [--only NAME,...] [--vs2022]

 1. Builds OUR images with the original toolchain (VC7.1, the one closest to 1.4b): the DLLs the cases need
    (re/tools/build_all_dlls.py --only ...) into build\t7\img and sh3.exe (re/tools/build_exe.py --no-icon) into
    build\t7\exe, unless --img / --exe name existing builds (build_all_dlls.py OUT, build_exe.py's sh3.exe).
 2. Per case: off = 1.4b: our function with every [Stability] variable 0 (Enabled=0) against the emulated
    original (copies of the Steam DLLs, sh3.exe.vanilla) on the case's inputs: every case equal, and the switch's
    test reached by at least one; on = the spec: our function with the switch (and Enabled) at 1, checked
    against GAMEPLAY_FIXES.md.
--vs2022: the emulator compares x87 code of the VC7.1 build with the original's; the VS2022 images (SSE2, other
inlining) are not comparable call by call, so this mode only says so and passes; VS2022 against VC7.1 is
run_diff's job (src/tests/diff).  run_all.py runs this runner as a "both" row (once).
Exit status 0 = every case passed.
"""
import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import t7emu  # noqa: E402  (thistree first)
import t7cases  # noqa: E402
import emucheck  # noqa: E402
import dll_recipes  # noqa: E402
import toolpaths  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
OUT = os.path.join(HERE, 'build', 't7')
VANILLA_EXE = os.path.join(toolpaths.VANILLA, 'sh3.exe.vanilla')


def log(msg):
    print(msg)
    sys.stdout.flush()


def build(images, img_dir, exe_path):
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')     # functional builds: any TMP length (cltmp.py)
    dlls = sorted(i for i in images if i != 'sh3exe')
    if dlls and not img_dir:
        img_dir = os.path.join(OUT, 'img')
        r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_all_dlls.py'), img_dir, '--only',
                            ','.join(dlls), '--jobs', '2', '--no-check'], capture_output=True, text=True,
                           errors='replace', env=env)
        if r.returncode:
            raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    if 'sh3exe' in images and not exe_path:
        d = os.path.join(OUT, 'exe')
        r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_exe.py'), d, '--no-icon', '--jobs', '2'],
                           capture_output=True, text=True, errors='replace', env=env)
        if r.returncode:
            raise SystemExit('build_exe.py failed:\n' + (r.stdout + r.stderr)[-3000:])
        exe_path = os.path.join(d, 'sh3.exe')
    return img_dir, exe_path


def paths(image, img_dir, exe_path):
    if image == 'sh3exe':
        return VANILLA_EXE, exe_path
    r = dll_recipes.RECIPES[image]
    return r['original'], os.path.join(img_dir, image, r['dll'])


def own_writes(pair, c):
    """c['own_statics']: [our static's symbol or (function, k): the k-th absolute operand of our function] whose
    writes by our side only are not compared (bookkeeping that only the fixes read)."""
    out = []
    for x in c.get('own_statics', ()):
        a = pair.mem_operands(x[0])[x[1]] if isinstance(x, tuple) else pair.new.by_name[x]
        out.append((a, a + (x[2] if isinstance(x, tuple) and len(x) > 2 else 1)))     # (size: 1 byte, or x[2])
    return out


def run_case(pair, c):
    """[(check, ok, detail)] of one case."""
    res = []
    f = pair.func(c['ova'], c['sym'])
    pair.follow(c.get('follow', []))
    pair.opts['pops'] = dict(c.get('pops', {}))
    off = c['off']
    cases = off(pair) if off.__code__.co_argcount else off()
    r = pair.off_check(f, c['ret'], cases, c['switches'], own_zero_reads=bool(c.get('own_zero_reads')), own_reads=c.get('own_reads', ()), own_writes=own_writes(pair, c))
    # (an input that times out on both sides compared only a prefix: a failure unless the case records why some
    # realistic input cannot complete, c['timeout_ok'] (emucheck.timeouts_fail))
    ok = r['different'] == 0 and r['equal'] > 0 and not emucheck.timeouts_fail(r['timeout'], c.get('timeout_ok'))
    res.append(('off = 1.4b: %d cases, %d equal, %d both faulted, %d both timed out, %d different%s' % (
        len(cases), r['equal'], r['fault'], r['timeout'], r['different'],
        ' (timeouts accepted: %s)' % c['timeout_ok'] if r['timeout'] and c.get('timeout_ok') else ''), ok,
        '\n'.join(r['examples'])))
    if c['switches']:
        tc = c.get('teeth_cases')       # (inputs where the switch matters, when the off inputs avoid them)
        t = pair.off_check(f, c['ret'], (tc(pair) if tc.__code__.co_argcount else tc()) if tc else cases, c['switches'], own_zero_reads=bool(c.get('own_zero_reads')), own_reads=c.get('own_reads', ()), own_writes=own_writes(pair, c),
                           teeth=True)
        res.append(('teeth: with the switch on, %d of the off cases differ from 1.4b' % t['different'],
                    t['different'] > 0, ''))
    for s, n in r['reached'].items():
        res.append(('off: %s reached in %d case(s)' % (s, n), n > 0, ''))
    if c.get('fixes'):
        # category A: with Enabled=1 (the fixes on, the switches off) normal inputs still give 1.4b's results
        normal = c.get('normal') or off
        ncases = normal(pair) if normal.__code__.co_argcount else normal()
        e = pair.off_check(f, c['ret'], ncases, c['switches'], own_zero_reads=bool(c.get('own_zero_reads')), own_reads=c.get('own_reads', ()), own_writes=own_writes(pair, c),
                           enabled=True)
        res.append(('Enabled=1, normal inputs = 1.4b (%s): %d cases, %d equal, %d different' % (
            ', '.join(c['fixes']), len(ncases), e['equal'], e['different']),
            e['different'] == 0 and e['equal'] > 0, chr(10).join(e['examples'])))
    if c.get('finding'):
        # inputs where off != 1.4b is a known finding (FINDINGS in t7cases.py): reported, not a failure
        fc = c['finding']
        fcases = fc(pair) if fc.__code__.co_argcount else fc()
        d = pair.off_check(f, c['ret'], fcases, c['switches'], own_zero_reads=bool(c.get('own_zero_reads')),
                           own_reads=c.get('own_reads', ()), own_writes=own_writes(pair, c))
        res.append(('finding %s: off differs from 1.4b on %d of %d inputs (recorded, not fixed)' % (
            c.get('finding_id', c['entry']), d['different'], len(fcases)), None, chr(10).join(d['examples'])))
    if c.get('on'):
        for desc, good in c['on'](pair, f):
            res.append(('on (%s): %s' % (c['entry'], desc), bool(good), ''))
    if c.get('trigger'):
        emucheck.NULL_FAULT = True          # as on Windows: the first 64 KB are not mapped
        try:
            for desc, good in c['trigger'](pair, f):
                res.append(('trigger (%s): %s' % (', '.join(c['fixes']), desc), bool(good), ''))
        finally:
            emucheck.NULL_FAULT = False
    return res


# Worker processes by default.  1 here: run_t7_fixb's cases carry state from case to case (a contiguous split
# changes 899 of its emulated inputs, not its verdicts); run_t7_fixa restores emucheck's state after every case and
# sets 3.
JOBS = 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--img', help='build_all_dlls.py OUT of our VC7.1 DLLs')
    ap.add_argument('--exe', help='our VC7.1 sh3.exe (build_exe.py)')
    ap.add_argument('--only', help='comma list of case names (prefixes)')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--jobs', type=int, default=JOBS,
                    help='worker processes, each a contiguous part of the cases in order (default JOBS: 1; only '
                         'for case lists whose cases do not depend on the cases before them)')
    ap.add_argument('--chunk', help=argparse.SUPPRESS)     # K/N: a worker, the K-th of N parts
    a = ap.parse_args(argv)
    if a.vs2022:
        log('run_t7 --vs2022: the emulator differential compares the VC7.1 build with the original; nothing to run '
            'for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    cases = t7cases.CASES
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        cases = [c for c in cases if any(c['name'].startswith(k) for k in keys)]
    t0 = time.time()
    img_dir, exe_path = build({c['image'] for c in cases}, a.img, a.exe)
    if a.chunk:
        k, n = (int(x) for x in a.chunk.split('/'))
        cases = cases[len(cases) * k // n:len(cases) * (k + 1) // n]
    else:
        log('images: %s, sh3.exe: %s (%.0f s)' % (img_dir, exe_path, time.time() - t0))
        if a.jobs > 1 and len(cases) > 1:
            return parallel(a, argv, img_dir, exe_path, cases, t0)
    pairs, failed, checks = {}, 0, 0
    for c in cases:
        if c['image'] not in pairs:
            pairs[c['image']] = t7emu.Pair(c['image'], *paths(c['image'], img_dir, exe_path), dll_dirs=[img_dir])
        log('%s (%s: %s)' % (c['name'], c['entry'], ', '.join(c['switches'])))
        import emucheck as _e
        _e.DLL_DIRS[:] = [img_dir]
        try:
            res = run_case(pairs[c['image']], c)
        except (SystemExit, Exception) as e:    # a broken case fails, the others still run
            res = [('setup / run: %s: %s' % (type(e).__name__, e), False, '')]
        for desc, ok, detail in res:
            if ok is None:                      # a recorded finding: shown, not counted
                log('  note ' + desc)
                if detail:
                    log('       ' + detail.replace('\n', '\n       '))
                continue
            checks += 1
            log('  %s %s' % ('ok  ' if ok else 'FAIL', desc))
            if not ok:
                failed += 1
                if detail:
                    log('       ' + detail.replace('\n', '\n       '))
    for p in pairs.values():
        p.close()
    if a.chunk:
        # (the worker's counts, and its stack-check count for the parent's one exit line)
        log('T7CHUNK ' + json.dumps({'checks': checks, 'failed': failed, 'astray': [
            emucheck.ASTRAY['inputs'], emucheck.ASTRAY['fixed'], sorted(emucheck.ASTRAY['functions'])]}))
        import atexit
        atexit.unregister(emucheck._report_astray)      # (the parent reports the stack check, for all workers)
        return 1 if failed else 0
    log('run_t7: %d cases, %d checks, %d failed (%.0f s)' % (len(cases), checks, failed, time.time() - t0))
    return 1 if failed else 0


def parallel(a, argv, img_dir, exe_path, cases, t0):
    """The cases in a.jobs worker processes (this script again with --chunk K/N: a contiguous part each, in order),
    their output printed in the cases' order: the same lines as one process gives, the same counts.  (Each worker
    sets up its own images' pairs; every case is run as in one process: run_case after the cases before it in its
    part.)"""
    import subprocess
    from concurrent.futures import ThreadPoolExecutor
    n = min(a.jobs, len(cases))
    base = [sys.executable, os.path.abspath(sys.argv[0])]
    if img_dir is not None:
        base += ['--img', img_dir]
    if exe_path is not None:
        base += ['--exe', exe_path]
    if a.only:
        base += ['--only', a.only]

    def work(k):
        return subprocess.run(base + ['--chunk', '%d/%d' % (k, n)], capture_output=True, text=True,
                              errors='replace')
    checks = failed = 0
    with ThreadPoolExecutor(max_workers=n) as ex:
        for r in ex.map(work, range(n)):
            done = None
            for line in r.stdout.splitlines():
                if line.startswith('T7CHUNK '):
                    done = json.loads(line[8:])
                else:
                    log(line)
            if r.stderr:
                sys.stderr.write(r.stderr)
            if done is None:
                log('worker %s failed (exit status %d)' % (r.args[-1], r.returncode))
                failed += 1
                continue
            checks += done['checks']
            failed += done['failed']
            ins, fixed, funcs = done['astray']
            if ins:
                if not emucheck.ASTRAY['inputs']:
                    import atexit
                    atexit.register(emucheck._report_astray)
                emucheck.ASTRAY['inputs'] += ins
                emucheck.ASTRAY['fixed'] += fixed
                emucheck.ASTRAY['functions'].update(tuple(f) for f in funcs)
    log('run_t7: %d cases, %d checks, %d failed (%.0f s)' % (len(cases), checks, failed, time.time() - t0))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
