r"""run_diff_x64.py [--quick] [--samples N] [--cases N] [--no-exe] [--no-images] [--out DIR] [--json F]: the x64 column of the differential-function
harness (stage 3c X4; STAGE3C_WORKPLAN section 3 and 9).

run_diff.py compares VC7.1 against VS2022 x86 under the budgets of STAGE3A 6.3.  This runner compares VS2022 x64
against VS2022 x86, with zero tolerance (every float bit and every discrete value equal): the x86 build is
/arch:SSE2, so a float result may differ only where x86 still goes through the x87 stack (a CRT call that returns
in ST0, a cast through an x87 helper); every such difference is a finding and is listed in KNOWN below with its
explanation, or the run fails.

Exe side: diffexe.exe (exe_main.cpp, t_cp.cpp, t_crt.cpp and the CommunityPatches calculators of run_diff.CP_TUS,
compiled with the sh3.exe TU settings and the 3a flags as run_diff.py does) built by the pinned VS2022 toolset for
x86 (with vs\shared\ftol_compat.cpp, as the images) and for x64, run with the same seed, samples and atof tokens
and the VS2022 build's float state (SH3DIFF_GAME_FPU=vs2022) on both.  The x87-only tables of t_crt.cpp (the ftol
helpers called on ST0, the CRT with SSE2 off) exist on x86 only and are listed as such.  This runner adds t_x87.cpp
(X3 round 4, STAGE3C_WORKPLAN section 10): the expression forms of the x87 float chains of x86, x87float on x64.

Image side: the cases of img_cases.py (Kernel.dll's exported math, EnvSim.act's time / sun / moon / star functions,
GlobalWind::SetWind; SH3Collisions.act's SphereOverlap and the x87 virtual returners of SH3Collisions / SH3Sim /
SH3Controllers, this runner only, laid out per architecture) generated once per architecture from its
.map (same seed: the same inputs), run by imgdrv.cpp built for x86 (run_diff.build_imgdrv) on the VS2022 x86 images and built for x64 with imgcall64.asm on the x64
images (build\vs2022\Release and build\vs2022\x64\Release, or --x86-images / --x64-images; missing: SKIP).
x86-only: SEnvMgr::UpdateTime and wpn_SubTorpedoSys::SolveTDC (their buffers are x86 struct layouts).  The 6.3b
targets (typed drivers with x86 offsets) stay x86-only; STAGE3C_WORKPLAN section 9.

Exit status 0 = every table equal, or different only as KNOWN explains.
"""
import argparse
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_diff as rd  # noqa: E402
vs2022 = rd.vs2022

# table -> why x64 differs from x86 (each one a finding of X4; STAGE3C_WORKPLAN section 9)
_R_HYP = ('the UCRT\'s x86 and x64 builds of %s are different implementations (x86: no SSE2 variant, unlike sin / exp '
          '/ pow ...): up to 1 ulp apart.  No game or plugin source calls it (NO_SITE, checked below), so no game '
          'result depends on it')
KNOWN = {t: _R_HYP % f for f in ('sinh', 'cosh', 'tanh') for t in ('crt.' + f, 'crt.%s@pc53' % f)}
# the CRT functions of KNOWN that no source of ours may call (a call would make the difference a game difference)
NO_SITE = ('sinh', 'cosh', 'tanh', 'sinhf', 'coshf', 'tanhf')


def no_site_calls():
    """[(file, line, text)] of calls of NO_SITE in our sources (src/silenthunter_root, third_party excluded)"""
    import re
    pat = re.compile(r'\b(%s)\s*\(' % '|'.join(NO_SITE))
    hits = []
    for root, dirs, files in os.walk(os.path.join(rd.REPO, 'src', 'silenthunter_root')):
        dirs[:] = [d for d in dirs if d.lower() not in ('third_party', 'thirdparty')]
        for f in files:
            if f.lower().endswith(('.c', '.cpp', '.h', '.hpp', '.inl')):
                p = os.path.join(root, f)
                for i, line in enumerate(open(p, errors='replace'), 1):
                    if pat.search(line.split('//')[0]):
                        hits.append((p, i, line.strip()))
    return hits


# exe-side TUs of this runner only: t_x87.cpp, the x87 float chains of x86 (X3 round 4, STAGE3C_WORKPLAN section 10)
X64_TEST_TUS = ['t_x87.cpp']


def build_exe(out, arch):
    """diffexe.exe of one architecture (VS2022, run_diff's flags) into OUT\\exe_<arch>"""
    vs2022.set_arch(arch)
    sets = rd.exe_tu_settings()
    test_st = sets['CPHsieCoreCalc.cpp']
    d = os.path.join(out, 'exe_' + arch)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    objs = [vs2022.ftol_obj(d)]
    for name in rd.CP_TUS + rd.TEST_TUS + X64_TEST_TUS:
        cpp = os.path.join(rd.CP, name) if name in rd.CP_TUS else os.path.join(HERE, name)
        st = sets[name] if name in rd.CP_TUS else test_st
        obj = os.path.join(d, os.path.splitext(name)[0] + '.obj')
        r = vs2022.run([vs2022.cl(), '/c', '/I' + rd.CP, '/I' + HERE, '/DSH3DIFF_X87'] + rd.vs_tu_flags(st)
                       + ['/Fo' + obj, cpp], d)
        if r.returncode:
            raise SystemExit('VS2022 %s cl %s failed:\n%s' % (arch, name, (r.stdout + r.stderr)[-4000:]))
        objs.append(obj)
    exe = os.path.join(d, 'diffexe.exe')
    r = vs2022.run([vs2022.link(), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE'] + objs, d)
    if r.returncode:
        raise SystemExit('VS2022 %s link failed:\n%s' % (arch, (r.stdout + r.stderr)[-4000:]))
    return exe


# image-side cases that stay x86-only: their buffers are x86 struct layouts (pointer fixups; SEnvMgr at raw offsets)
IMG_X86_ONLY = ('SEnvMgr::UpdateTime', 'wpn_SubTorpedoSys::SolveTDC')
# images of this runner only (run_diff.py's VC7.1 / VS2022 pair has no cases in them): SH3Collisions.act for
# SphereOverlap (X3 round 4, STAGE3C_WORKPLAN section 10); StateMachine.dll and SH3Controllers.act (its import) for
# Focusable3DObj::HitTest, one of the x87 virtual returners (X3 round 5, section 11: img_cases.x87_virtual_cases)
X64_IMAGES = [('sh3collisions', 'SH3Collisions.act'), ('statemachine', 'StateMachine.dll'),
              ('sh3controllers', 'SH3Controllers.act')]


def build_imgdrv64(out):
    """imgdrv.cpp + imgcall64.asm for x64 (VS2022 x64, as run_diff.build_imgdrv) into OUT\\imgdrv64"""
    vs2022.set_arch('x64')
    d = os.path.join(out, 'imgdrv64')
    os.makedirs(d, exist_ok=True)
    obj = os.path.join(d, 'imgcall64.obj')
    r = vs2022.run([os.path.join(vs2022.tools()['bin'], 'ml64.exe'), '/nologo', '/c', '/Fo' + obj,
                    os.path.join(HERE, 'imgcall64.asm')], d)
    if r.returncode:
        raise SystemExit('ml64 imgcall64.asm failed:\n%s' % (r.stdout + r.stderr)[-4000:])
    exe = os.path.join(d, 'imgdrv.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O1', '/MD', '/EHsc', '/W3', '/D_CRT_SECURE_NO_WARNINGS', '/I' + HERE,
                    '/Fo' + d + '\\', '/Fe' + exe, os.path.join(HERE, 'imgdrv.cpp'), obj], d)
    vs2022.set_arch('x86')
    if r.returncode:
        raise SystemExit('imgdrv x64 build failed:\n%s' % (r.stdout + r.stderr)[-4000:])
    return exe


def image_side(out, a):
    """the image cases of img_cases.py on the VS2022 x86 and x64 images: [Result], [x86-only case names] or None
    (no images)"""
    dirs = {'x86': a.x86_images or os.path.join(rd.REPO, 'build', 'vs2022', 'Release'),
            'x64': a.x64_images or os.path.join(rd.REPO, 'build', 'vs2022', 'x64', 'Release')}
    for arch, d in dirs.items():
        miss = [f for _, f in rd.IMAGES + X64_IMAGES for x in (f, os.path.splitext(f)[0] + '.map')
                if not os.path.exists(os.path.join(d, x))]
        if miss:
            print('image side: SKIP (no %s build in %s: %s; build_vs.cmd -Arch %s)' % (arch, d, miss[:3], arch))
            return None, None
    runs, names = {}, {}
    for arch, d in dirs.items():
        rdir = os.path.join(out, 'img_' + arch)
        os.makedirs(rdir, exist_ok=True)
        maps = {}
        for _, f in rd.IMAGES + X64_IMAGES:
            src, dst = os.path.join(d, f), os.path.join(rdir, f)
            if not (os.path.exists(dst) and rd.filecmp.cmp(src, dst, shallow=False)):
                shutil.copyfile(src, dst)
            maps[os.path.splitext(f)[0]] = os.path.splitext(src)[0] + '.map'
        runs[arch] = rdir
        names[arch] = {img: rd.img_cases.read_map(m) for img, m in maps.items()}
    ncase = a.cases or (200 if a.quick else 2000)
    steps = 20000 if a.quick else 200000
    cases = {}
    for arch in ('x86', 'x64'):
        nm = names[arch]
        cs = rd.img_cases.kernel_cases(nm['Kernel'], ncase, a.seed)
        cs += rd.img_cases.envsim_cases(nm['EnvSim'], ncase, a.seed, steps)
        cs += rd.img_cases.sh3sim_cases(nm['SH3Sim'], ncase * 5, a.seed)
        cs += rd.img_cases.sh3col_cases(nm['SH3Collisions'], ncase * 5, a.seed)
        cs += rd.img_cases.x87_virtual_cases(nm, ncase, a.seed, arch == 'x64')
        cases[arch] = cs
    # a case with pointer fixups has x86 struct layouts, except the ones laid out per architecture (arch_layout)
    keep = [i for i, c in enumerate(cases['x86'])
            if (not c.fixes or getattr(c, 'arch_layout', False)) and not c.func.startswith(IMG_X86_ONLY)]
    x86_only = sorted(set(c.func for c in cases['x86']) - set(cases['x86'][i].func for i in keep))
    for arch in cases:
        cases[arch] = [cases[arch][i] for i in keep]
        for i, c in enumerate(cases[arch]):
            c.index = i
    drivers = {'x86': rd.build_imgdrv(out), 'x64': build_imgdrv64(out)}
    recs = {}
    for arch in ('x86', 'x64'):
        rdir, nm, cs = runs[arch], names[arch], cases[arch]
        cpath = os.path.join(rdir, 'img_cases.bin')
        with open(cpath, 'wb') as f:
            f.write(rd.img_cases.encode_all(cs, x64=arch == 'x64'))
        sp = os.path.join(rdir, 'syms.txt')
        with open(sp, 'w') as f:
            for _, fn in rd.IMAGES + X64_IMAGES:
                f.write('image %s\n' % fn)
            for sym in sorted(set(x for c in cs for x in c.symbols())):
                img, dec = sym.split('!', 1)
                if dec not in nm[img]:
                    raise SystemExit('%s build: %s has no %s' % (arch, img, dec))
                f.write('%s %x\n' % (sym, nm[img][dec]))
        op = os.path.join(rdir, 'img_out.bin')
        r = rd.subprocess.run([drivers[arch], rdir, sp, cpath, op], cwd=rdir, capture_output=True, text=True,
                              timeout=7200, env=rd.game_env('vs'))
        if r.returncode:
            raise SystemExit('imgdrv (%s): rc %d\n%s' % (arch, r.returncode, r.stdout + r.stderr))
        print('  %s images: %s' % (arch, r.stdout.strip()), flush=True)
        recs[arch] = rd.img_cases.decode(cs, open(op, 'rb').read())
    for (c86, _), (c64, _) in zip(recs['x86'], recs['x64']):
        if c86.func != c64.func or c86.sym.split('!')[0] != c64.sym.split('!')[0]:
            raise SystemExit('image cases out of step: %s / %s' % (c86.func, c64.func))
    return rd.compare_img(cases['x86'], recs['x86'], recs['x64']), x86_only


def report(results, title):
    bad, known, equal = [], [], 0
    print('\n%-58s %9s %10s %10s %9s  %s' % (title, 'samples', 'max ulp', 'max abs', 'discrete', 'verdict'))
    for res in results:
        same = res.verdict != 'FAIL' and res.max_ulp == 0 and res.discrete == 0 and res.input_mismatch == 0
        v = 'EQUAL' if same else ('KNOWN' if res.name in KNOWN else 'DIFF')
        res.verdict = v
        print('%-58s %9d %10g %10.3g %9d  %s' % (res.name[:58], res.samples, res.max_ulp, res.max_abs, res.discrete, v))
        if v == 'EQUAL':
            equal += 1
            continue
        (known if v == 'KNOWN' else bad).append(res)
        if res.note:
            print('    note: %s' % res.note)
        if res.worst:
            print('    worst float: %s inputs %s: x86 %s, x64 %s (%g ulp)' % res.worst)
        for ex in res.discrete_ex[:4]:
            print('    discrete: %s inputs %s: x86 %s, x64 %s' % ex)
        if v == 'KNOWN':
            print('    known: %s' % KNOWN[res.name])
    return bad, known, equal


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--quick', action='store_true', help='fewer samples / cases, every 25th data token')
    ap.add_argument('--samples', type=int, help='samples per exe-side function (default 200000, quick 5000)')
    ap.add_argument('--cases', type=int, help='cases per image-side function (default 2000, quick 200)')
    ap.add_argument('--seed', type=int, default=1943)
    ap.add_argument('--out', default=os.path.join(rd.REPO, 'build', 'wp8_diff_x64'))
    ap.add_argument('--json', help='results file (default OUT\\results_x64.json)')
    ap.add_argument('--no-exe', action='store_true', help='the image side only')
    ap.add_argument('--no-images', action='store_true', help='the exe side only')
    ap.add_argument('--x86-images', help='VS2022 x86 images with .maps (default build\\vs2022\\Release)')
    ap.add_argument('--x64-images', help='VS2022 x64 images with .maps (default build\\vs2022\\x64\\Release)')
    a = ap.parse_args(argv)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    samples = a.samples or (5000 if a.quick else 200000)
    results, x86_only, bad, known, equal = [], [], [], [], 0
    if not a.no_exe:
        tok_path, toks, dirs, nfiles = rd.data_tokens(out, a.quick)
        print('atof tokens: %d (from %d files in %s)' % (len(toks), nfiles, ', '.join(dirs) or 'no data folder'))
        tables = {}
        for arch in ('x86', 'x64'):
            exe = build_exe(out, arch)
            td = os.path.join(out, 'tables_' + arch)
            shutil.rmtree(td, ignore_errors=True)
            os.makedirs(td)
            rd.run([exe, td, str(samples), tok_path], os.path.dirname(exe), rd.game_env('vs'), 'diffexe %s' % arch)
            tables[arch] = td
        vs2022.set_arch('x86')
        # the x87-only tables (x86 has them, x64 does not): set aside, listed
        x86_only = sorted(f[:-5] for f in os.listdir(tables['x86'])
                          if f.endswith('.cols') and not os.path.exists(os.path.join(tables['x64'], f)))
        aside = os.path.join(out, 'tables_x86_only')
        shutil.rmtree(aside, ignore_errors=True)
        os.makedirs(aside)
        for name in x86_only:
            for ext in ('.cols', '.bin'):
                shutil.move(os.path.join(tables['x86'], name + ext), os.path.join(aside, name + ext))
        res = rd.compare_exe({'v71': tables['x86'], 'vs': tables['x64']}, toks, 'exe x64')
        b, k, e = report(res, 'exe side (VS2022 x86 = x64?)')
        results += res
        bad += b
        known += k
        equal += e
        for name in x86_only:
            print('%-58s %9s %10s %10s %9s  %s' % (name[:58], '', '', '', '', 'x86 only (x87)'))
    img_only = []
    if not a.no_images:
        res, img_only = image_side(out, a)
        if res is not None:
            b, k, e = report(res, 'image side (VS2022 x86 = x64 images?)')
            results += res
            bad += b
            known += k
            equal += e
            for name in img_only:
                print('%-58s %9s %10s %10s %9s  %s' % (name[:58], '', '', '', '', 'x86 only (x86 struct buffers)'))
    print('\n%d table(s) / function(s) equal, %d known difference(s), %d unexplained; x86-only: %d exe-side table(s), '
          '%d image case(s)' % (equal, len(known), len(bad), len(x86_only), len(img_only or [])))
    with open(a.json or os.path.join(out, 'results_x64.json'), 'w') as f:
        json.dump({'samples': samples, 'x86_only': x86_only, 'img_x86_only': img_only,
                   'results': [r.as_dict() for r in results]}, f, indent=1, default=str)
    sites = no_site_calls()
    for p, i, t in sites:
        print('FAIL: %s:%d calls a function of NO_SITE (its x86 / x64 results differ): %s' % (p, i, t))
    if sites:
        return 1
    if bad:
        print('FAIL: %d table(s) differ between x86 and x64 without an explanation' % len(bad))
        return 1
    print('PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main())
