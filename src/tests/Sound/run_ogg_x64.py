r"""run_ogg_x64.py [--jobs N] [--limit N] [--no-cache]: Sound.act's Ogg Vorbis decoding on x64 against x86 (stage 3c,
X3 round 3 / X4; D13 in Sound).

D13 (STAGE3C_WORKPLAN.md): of Sound.act's float-to-int conversions, six go through an x87 helper on x86
(vs\ftol_sites.py: `_ftol2_sse`, VC7.1's semantics through vs\shared\ftol_compat.cpp), all of them in libvorbis 1.3.7.
x64 converts them inline (cvttsd2si), which differs from the x86 helper only for a value outside the int range (x86:
the low dword of the 64-bit truncation; x64: 0x80000000) or NaN / infinity (x86 0, x64 0x80000000).  This runner
proves that Sound's decoding cannot reach such a value:

 1. The sites (static): ogg_dec.c (COggFile's decoding, ../Sound/ogg_dec.c) is linked as an x86 DLL with the shipped
    VS2022 x86 libraries (vs\thirdparty\build_third_party.py) and vs\ftol_sites.py lists its helper call sites; with
    a VS2022 x86 Sound.act (build\vs2022\Release, when it exists) its sites too.  Every site must be in SITES below,
    each with the reason its value stays in the int range or the function is not reached by a decoder; a new site
    fails.  (rint() is libvorbis's own `floor((x) + 0.5f)` for _WIN32, lib/os.h: the double of floor arrives on the
    x87 stack, hence the helper.  vorbis_ftoi, the PCM sample conversion, is SSE2 cvtsd2si on both architectures:
    vs\thirdparty\vorbis\vorbis_ftoi_sse2.h.)
 2. The decoding (dynamic): ogg_dec.c is built for x86 and for x64 (VS2022, the shipped libraries of each
    architecture) and ogg_hash.c decodes every distinct OGG of the installations (run_ogg_compare.py's file set:
    Steam, GWX, OneAlex, read in place) with each: open result, channels, rate, ov_pcm_total, PCM bytes, the end of
    decoding, the rewind check and an FNV-1a 64 hash of all PCM bytes must be equal on both architectures, file by
    file.  No installation found: that part SKIPs.

Results are cached under <repo>\build\sound_ogg_x64 by the SHA-256 of the DLL and the driver of each architecture.
Exit status 0 = PASS (or the decoding part SKIPped).
"""
import hashlib
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
sys.path.insert(0, HERE)
import thistree  # noqa: E402,F401
import run_ogg_compare as roc  # noqa: E402
REPO = roc.REPO
sys.path.insert(0, os.path.join(REPO, 'vs'))
sys.path.insert(0, os.path.join(REPO, 'vs', 'thirdparty'))
import vs2022  # noqa: E402
import ftol_sites  # noqa: E402
import build_third_party  # noqa: E402

WORK = os.path.join(REPO, 'build', 'sound_ogg_x64')
# function (decorated, as the map names it) -> why its x87-helper conversion gives x64's result
SITES = {
    '_mdct_init': 'log2n = rint(log((float)n) / log(2.f)) of a blocksize; vorbis_info_unpack accepts only blocksizes '
                  '64 .. 8192 (powers of two), so the value is 6 .. 13 (blocksizes >> hs: hs only with ov_halfrate, which '
                  'Sound never calls): in range, the same on both',
    '_vorbis_book_init_encode': 'minval / delta = (int)rint(...) of an encoder codebook: encoder only (called by '
                                '_vds_shared_init with encp != 0, i.e. vorbis_analysis_init; the decoder calls it '
                                'with 0); Sound.act decodes only',
    '_noise_normalize': 'rint(sqrt(ve)) of the encoder\'s coupling / quantisation (psy.c, from mapping0_forward: '
                        'vorbis_analysis only); Sound.act decodes only',
    '_fit_line': 'rint(a + b * x) of the encoder\'s floor1 fit (floor1_fit, from mapping0_forward: vorbis_analysis '
                 'only); Sound.act decodes only',
}
# Sound's own sources may call only these libvorbis / vorbisfile entry points (all decoder API)
DECODER_API = {'ov_callbacks', 'ov_clear', 'ov_info', 'ov_open_callbacks', 'ov_pcm_total', 'ov_raw_seek', 'ov_read',
               'vorbis_info'}
SOUND_SRC = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'Sound')


def build_arch(arch):
    """(ogg_dec DLL, ogg_hash.exe, map of the DLL) of one architecture"""
    vs2022.set_arch(arch)
    out = os.path.join(WORK, arch)
    libdir = os.path.join(out, 'libs')
    os.makedirs(out, exist_ok=True)
    if not build_third_party.up_to_date(libdir, arch=arch):
        build_third_party.build(libdir, log=lambda s: None, arch=arch)
    inc = []
    for i in roc._lib_includes('sound_vorbis'):
        inc += ['/I', i]
    obj = os.path.join(out, 'ogg_dec.obj')
    r = vs2022.run([vs2022.cl(), '/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG'] +
                   vs2022.compile_flags() + inc + ['/Fo' + obj, os.path.join(HERE, 'ogg_dec.c')], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    dll = os.path.join(out, 'ogg_dec.dll')
    mp = os.path.join(out, 'ogg_dec.map')
    ftol = vs2022.ftol_obj(out)
    r = vs2022.run([vs2022.link(), '/nologo', '/DLL', '/OPT:REF', '/out:' + dll, '/MAP:' + mp, obj,
                    os.path.join(libdir, 'sound_vorbis.lib'), os.path.join(libdir, 'sound_ogg.lib')] +
                   ([ftol] if ftol else []) + ['kernel32.lib'], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    exe = os.path.join(out, 'ogg_hash.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD', '/W3'] + vs2022.compile_flags() +
                   ['/Fo' + os.path.join(out, 'ogg_hash.obj'), '/Fe' + exe, os.path.join(HERE, 'ogg_hash.c')], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    return dll, exe


def check_sites(dll):
    """[problem text] of the x86 helper sites of the DLL and, when built, of build\\vs2022\\Release\\Sound.act"""
    bad = []
    images = [dll]
    act = os.path.join(REPO, 'build', 'vs2022', 'Release', 'Sound.act')
    if os.path.isfile(act) and os.path.isfile(os.path.splitext(act)[0] + '.map'):
        images.append(act)
    for img in images:
        s = ftol_sites.sites(img)
        funcs = sorted({x[0] for x in s})
        print('%s: %d x87 helper site(s) in %s' % (os.path.basename(img), len(s), ', '.join(funcs) or '-'))
        for fn, objname, va, kind, h in s:
            if fn not in SITES:
                bad.append('%s: a new x87 helper site %08x %s in %s (%s): D13 needs a decision' %
                           (os.path.basename(img), va, h, fn, objname))
            elif 'vorbis' not in objname:
                bad.append('%s: %s is not libvorbis (%s)' % (os.path.basename(img), fn, objname))
    for fn in sorted(SITES):
        print('  %-26s %s' % (fn, SITES[fn]))
    return bad


def check_sound_api():
    """[problem text]: Sound's own sources call libvorbis only through the decoder API"""
    import re
    used = set()
    for f in os.listdir(SOUND_SRC):
        if f.lower().endswith(('.cpp', '.h', '.c')):
            text = open(os.path.join(SOUND_SRC, f), encoding='latin-1').read()
            used |= set(re.findall(r'\b((?:vorbis|ov)_[a-z_0-9]+)', text))
    print('Sound\'s libvorbis / vorbisfile names: %s' % ', '.join(sorted(used)))
    return ['Sound uses %s: not in the decoder API list (D13 sites may become reachable)' % n
            for n in sorted(used - DECODER_API)]


def run_decoder(exe, dll, items, jobs):
    """{sha: result line} of one architecture's decoder over items [(sha, path)]; a crash or hang marks the file"""
    results = {}
    lock = threading.Lock()

    def shard(part):
        todo = list(part)
        while todo:
            jf = os.path.join(WORK, 'jobs_%d_%d.txt' % (os.getpid(), threading.get_ident()))
            with open(jf, 'w', encoding='mbcs', errors='replace') as f:
                for h, p in todo:
                    f.write('%s\t%s\n' % (h, p))
            proc = subprocess.Popen([exe, jf, dll], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                    errors='replace')
            cur, done = None, set()
            try:
                out, _ = proc.communicate(timeout=roc.HANG * max(1, len(todo)))
            except subprocess.TimeoutExpired:
                proc.kill()
                out, _ = proc.communicate()
            for line in out.splitlines():
                f = line.split('\t')
                if f[0] == 'S':
                    cur = f[1]
                elif f[0] in ('R', 'E') and len(f) > 1:
                    with lock:
                        results[f[1]] = line
                    done.add(f[1])
                    cur = None
            if cur:
                with lock:
                    results[cur] = 'X\t%s\tcrash 0x%08x' % (cur, proc.returncode & 0xffffffff)
                done.add(cur)
            elif proc.returncode:
                raise SystemExit('%s exit 0x%08x with no file pending' % (exe, proc.returncode & 0xffffffff))
            todo = [(h, p) for h, p in todo if h not in done]
            os.remove(jf)

    items = sorted(items, key=lambda x: -os.path.getsize(x[1]))
    th = [threading.Thread(target=shard, args=(items[i::jobs],)) for i in range(jobs)]
    for x in th:
        x.start()
    for x in th:
        x.join()
    return results


def cached(arch, exe, dll, items, jobs, use_cache):
    key = hashlib.sha256(open(dll, 'rb').read() + open(exe, 'rb').read()).hexdigest()[:16]
    p = os.path.join(WORK, 'results_%s_%s.tsv' % (arch, key))
    res = {}
    if use_cache and os.path.isfile(p):
        for line in open(p, encoding='utf-8'):
            f = line.rstrip('\n').split('\t')
            if len(f) > 1:
                res[f[1]] = line.rstrip('\n')
    todo = [(h, q) for h, q in items if h not in res]
    t = time.time()
    if todo:
        new = run_decoder(exe, dll, todo, jobs)
        res.update(new)
        with open(p, 'a', encoding='utf-8') as f:
            for h in new:
                f.write(new[h] + '\n')
    print('%s: %d cached, %d decoded (%.0f s)' % (arch, len(items) - len(todo), len(todo), time.time() - t))
    return res


def main():
    jobs = int(sys.argv[sys.argv.index('--jobs') + 1]) if '--jobs' in sys.argv else 3
    limit = int(sys.argv[sys.argv.index('--limit') + 1]) if '--limit' in sys.argv else None
    third_party_bad = roc.third_party.verify(['libogg-1.3.6', 'libvorbis-1.3.7'])
    if third_party_bad:
        print('FAIL: third-party sources do not verify: %s' % third_party_bad[:3])
        return 1
    os.makedirs(WORK, exist_ok=True)
    built = {a: build_arch(a) for a in ('x86', 'x64')}
    bad = check_sites(built['x86'][0]) + check_sound_api()
    present = [r for r in roc.ROOTS if os.path.isdir(r[1])]
    if not present:
        print('decoding: SKIP (none of the installations found)')
    else:
        roc.WORK = os.path.join(REPO, 'build', 'sound_ogg')      # the shared SHA-256 cache of the file set
        os.makedirs(roc.WORK, exist_ok=True)
        files, stats, _ = roc.distinct_files()
        items = sorted(files.items())[:limit] if limit else sorted(files.items())
        print('distinct OGG files: %d' % len(items))
        res = {a: cached(a, built[a][1], built[a][0], items, jobs, '--no-cache' not in sys.argv)
               for a in ('x86', 'x64')}
        same = differ = 0
        opened = 0
        for h, p in items:
            a, b = res['x86'].get(h), res['x64'].get(h)
            if a is None or b is None or a.startswith('X') or b.startswith('X'):
                bad.append('%s: no result or a crash (x86 %r, x64 %r)' % (p, a, b))
            elif a != b:
                differ += 1
                bad.append('%s: x86 %s / x64 %s' % (p, a.split('\t', 2)[2], b.split('\t', 2)[2]))
            else:
                same += 1
                opened += a.split('\t')[2].split(',')[0][:1] != '-'
        print('x86 = x64: %d file(s) (%d opened and decoded), %d differ' % (same, opened, differ))
    for b in bad[:40]:
        print('  ' + b)
    print('%s: %d finding(s)' % ('FAIL' if bad else 'PASS', len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
