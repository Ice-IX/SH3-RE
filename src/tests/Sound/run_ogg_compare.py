r"""run_ogg_compare.py: Sound.act's Ogg Vorbis decoding, libvorbis 1.3.7 / libogg 1.3.6 (ours since 2026-12-17, the
user's decision) against libvorbis 1.0 / libogg 1.0 (1.4b's versions), on every distinct OGG the game installations
hold.

Usage: python run_ogg_compare.py [--vs2022] [--jobs N] [--limit N] [--no-cache] [--list]

  * the files: every *.ogg below the Steam installation, GWX (E:\SH3\GWX) and OneAlex Extended
    (E:\SH3\OneAlex Extended 1.5.2), each distinct content (SHA-256) once; read in place.  A missing folder is left
    out (all missing: SKIP).
  * the decoders: ogg_dec.c (COggFile's way: ov_open_callbacks on the file in memory with COggFile's callbacks,
    ov_read(0x1000, 0, 2, 1) until n <= 0 or a stream change, then ov_raw_seek(0) and the first 1 MB again) built
    into one DLL a library version: the reference with libvorbis 1.0 / libogg 1.0 by VC7.1 (the pinned xiph 1.0
    releases, re/tools/third_party.py's test-only ref_vorbis10 / ref_ogg10), ours with sound_vorbis / sound_ogg by
    VC7.1 or, with --vs2022, by VS2022 (vs/thirdparty/build_third_party.py: the shipped VS2022 libraries, SSE2).
    ogg_compare.c loads both and compares in memory, a file at a time, N processes (default 3).
  * per file: open result, channels, rate, ov_pcm_total, PCM bytes, why decoding stopped, the rewind check; then on
    the common length the number of differing samples, the maximum and the sum of squared differences.
  * results are cached under <repo>\build\sound_ogg (by the SHA-256s of the DLLs and the driver): a rerun decodes
    only files not decoded before.
  * FAIL: a file one version opens and the other rejects; different channels, rate or sample count; ours stopping
    with an error where 1.0 did not; a failed rewind where 1.0's worked; a crash or a hang (no progress in
    HANG seconds); a PCM difference above MAX_LSB.  --list prints every such file with its numbers.
  * accepted (the user's decision, 2026-12-17): 1.0 returning samples past ov_pcm_total, all of them 0, where 1.3.7
    stops exactly at ov_pcm_total (37 speech files: at most 917 samples a channel of trailing silence).  Counted and
    listed with --list, not a finding; extra samples that are not silence, or 1.3.7 not ending at ov_pcm_total,
    still fail.
Exit status 0 = PASS (or SKIP).
"""
import hashlib
import json
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
import toolpaths  # noqa: E402
import third_party  # noqa: E402

_SRC = HERE.rsplit(os.sep + 'tests' + os.sep, 1)[0]
REPO = os.path.dirname(_SRC)
WORK = os.path.join(REPO, 'build', 'sound_ogg')
ROOTS = [('Steam', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3'),
         ('GWX', r'E:\SH3\GWX'),
         ('OneAlex', r'E:\SH3\OneAlex Extended 1.5.2')]
HANG = 300
# PCM: measured 2026-12-17 on the 20833 distinct files (VC7.1 and VS2022): at most 1 LSB (rounding of the float
# output: 0.008 % of the samples with VC7.1, 0.033 % with VS2022 SSE2).  A difference above this is a finding.
MAX_LSB = 2


# ------------------------------------------------------------------------------------------------ build
def _run(cmd, env=None, cwd=None):
    r = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, errors='replace')
    if r.returncode:
        raise SystemExit('failed: %s\n%s' % (' '.join(cmd[:3]), (r.stdout + r.stderr)[-4000:]))
    return r


def _lib_includes(name):
    lib = third_party.manifest()['libs'][name]
    src = third_party.package_dir(lib['package'])
    out = []
    for i in lib.get('includes', []):
        if i.startswith('@'):
            pkg, _, rel = i[1:].partition('/')
            out.append(os.path.join(third_party.package_dir(pkg), rel))
        else:
            out.append(os.path.join(src, i))
    return out


def _vc71_env():
    import cc
    return dict(os.environ, INCLUDE=os.pathsep.join(cc.SYSTEM_INCLUDES),
                LIB=os.pathsep.join([toolpaths.VC7LIB] + cc.SYSTEM_LIBS),
                PATH=os.path.join(toolpaths.VC71, 'bin') + os.pathsep + os.environ.get('PATH', ''))


def build_vc71_dll(out, vorbis, ogg, name):
    """ogg_dec.c + manifest libraries `vorbis` / `ogg` by VC7.1 -> out\\name.dll"""
    os.makedirs(out, exist_ok=True)
    libs = []
    for lib in (vorbis, ogg):
        path = os.path.join(out, lib + '.lib')
        if not os.path.isfile(path):
            third_party.build_lib(lib, os.path.join(out, 'obj_' + lib), path, log=lambda s: None)
        libs.append(path)
    env = _vc71_env()
    cl = os.path.join(toolpaths.VC71, 'bin', 'cl.exe')
    obj = os.path.join(out, name + '.obj')
    inc = []
    for i in _lib_includes(vorbis):
        inc += ['/I', i]
    _run([cl, '/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG'] + inc +
         ['/Fo' + obj, os.path.join(HERE, 'ogg_dec.c')], env=env, cwd=out)
    dll = os.path.join(out, name + '.dll')
    _run([os.path.join(toolpaths.VC71, 'bin', 'link.exe'), '/nologo', '/DLL', '/out:' + dll, obj] + libs +
         ['msvcrt.lib', 'kernel32.lib'], env=env, cwd=out)
    return dll


def build_vs2022_dll(out):
    """ogg_dec.c + the shipped VS2022 sound_vorbis / sound_ogg (build_third_party.py, SSE2, sh3libm) -> out\\ours_vs.dll"""
    sys.path.insert(0, os.path.join(REPO, 'vs', 'thirdparty'))
    sys.path.insert(0, os.path.join(HERE, '..'))
    import build_third_party
    import vs2022
    libdir = os.path.join(out, 'libs')
    if not build_third_party.up_to_date(libdir):
        build_third_party.build(libdir, log=lambda s: None)
    obj = os.path.join(out, 'ours_vs.obj')
    inc = []
    for i in _lib_includes('sound_vorbis'):
        inc += ['/I', i]
    r = vs2022.run([vs2022.cl(), '/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG'] +
                   vs2022.compile_flags() + inc + ['/Fo' + obj, os.path.join(HERE, 'ogg_dec.c')], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    dll = os.path.join(out, 'ours_vs.dll')
    r = vs2022.run([vs2022.link(), '/nologo', '/DLL', '/out:' + dll, obj, os.path.join(libdir, 'sound_vorbis.lib'),
                    os.path.join(libdir, 'sound_ogg.lib'), vs2022.ftol_obj(out), 'kernel32.lib'], out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    return dll


def build_driver(out):
    env = _vc71_env()
    exe = os.path.join(out, 'ogg_compare.exe')
    _run([os.path.join(toolpaths.VC71, 'bin', 'cl.exe'), '/nologo', '/O2', '/MD', '/W3', '/Fe' + exe,
          '/Fo' + os.path.join(out, 'ogg_compare.obj'), os.path.join(HERE, 'ogg_compare.c'), 'kernel32.lib'],
         env=env, cwd=out)
    return exe


# ------------------------------------------------------------------------------------------------ files
def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def distinct_files():
    """({sha256: first path}, {root label: (files, bytes)}, {sha256: [root labels]}); hashes cached by path, size,
    mtime."""
    cache_p = os.path.join(WORK, 'hashes.json')
    cache = json.load(open(cache_p)) if os.path.isfile(cache_p) else {}
    out, stats, where = {}, {}, {}
    for label, root in ROOTS:
        if not os.path.isdir(root):
            continue
        n = size = 0
        for d, _, files in os.walk(root):
            for f in files:
                if not f.lower().endswith('.ogg'):
                    continue
                p = os.path.join(d, f)
                st = os.stat(p)
                key = '%s|%d|%d' % (p, st.st_size, int(st.st_mtime))
                h = cache.get(key) or sha256(p)
                cache[key] = h
                out.setdefault(h, p)
                where.setdefault(h, set()).add(label)
                n += 1
                size += st.st_size
        stats[label] = (n, size)
    with open(cache_p, 'w') as f:
        json.dump(cache, f)
    return out, stats, where


# ------------------------------------------------------------------------------------------------ run
def run_shard(exe, dlls, items, results, lock, log):
    """Decode `items` [(sha, path)] in one driver process at a time; a crash or hang marks the file and goes on with
    the rest."""
    from cc import VC
    env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    todo = list(items)
    while todo:
        jobs = os.path.join(WORK, 'jobs_%d_%d.txt' % (os.getpid(), threading.get_ident()))
        with open(jobs, 'w', encoding='mbcs', errors='replace') as f:
            for h, p in todo:
                f.write('%s\t%s\n' % (h, p))
        proc = subprocess.Popen([exe, jobs] + dlls, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env,
                                text=True, errors='replace')
        state = {'cur': None, 'last': time.time()}
        done = set()

        def watch():
            while proc.poll() is None:
                if time.time() - state['last'] > HANG:
                    proc.kill()
                    state['hang'] = True
                    return
                time.sleep(1)
        w = threading.Thread(target=watch, daemon=True)
        w.start()
        for line in proc.stdout:
            state['last'] = time.time()
            f = line.rstrip('\n').split('\t')
            if f[0] == 'S':
                state['cur'] = f[1]
            elif f[0] in ('R', 'E'):
                with lock:
                    results[f[1]] = line.rstrip('\n')
                    log.write(line)
                    log.flush()
                done.add(f[1])
                state['cur'] = None
        proc.wait()
        w.join()
        if state['cur']:
            kind = 'hang' if state.get('hang') else 'crash 0x%08x' % (proc.returncode & 0xffffffff)
            with lock:
                results[state['cur']] = 'X\t%s\t%s' % (state['cur'], kind)
                log.write(results[state['cur']] + '\n')
                log.flush()
            done.add(state['cur'])
        elif proc.returncode:
            raise SystemExit('ogg_compare.exe exit 0x%08x with no file pending' % (proc.returncode & 0xffffffff))
        todo = [(h, p) for h, p in todo if h not in done]
        os.remove(jobs)


def parse(line):
    f = line.split('\t')
    if f[0] != 'R':
        return {'kind': f[0], 'why': f[2] if len(f) > 2 else ''}
    dec = []
    for x in f[3:5]:
        o, ch, rate, tot, nb, stop, last, rw = x.split(',')
        dec.append({'open': int(o), 'ch': int(ch), 'rate': int(rate), 'total': int(tot), 'bytes': int(nb),
                    'stop': int(stop), 'last': int(last), 'rewind': int(rw)})
    n, nd, mx, sq, tail = f[5].split(',')
    return {'kind': 'R', 'size': int(f[2]), 'ref': dec[0], 'ours': dec[1], 'n': int(n), 'ndiff': int(nd),
            'max': int(mx), 'sq': float(sq), 'tail': int(tail)}


def silent_tail(r):
    """The accepted difference: the same ov_pcm_total, 1.3.7 ends exactly at it, 1.0 returns more and all of the
    extra samples are 0 (their peak r['tail'] 0)."""
    if r['kind'] != 'R':
        return False
    a, b = r['ref'], r['ours']
    exp = a['total'] * a['ch'] * 2
    return (a['open'] >= 0 and b['open'] >= 0 and a['total'] == b['total'] and a['ch'] == b['ch']
            and b['bytes'] == exp and a['bytes'] > exp and r['tail'] == 0)


def findings(r):
    """[text] of what fails for one parsed result."""
    if r['kind'] == 'X':
        return ['ours or 1.0: %s' % r['why']]
    if r['kind'] == 'E':
        return ['unreadable: %s' % r['why']]
    a, b = r['ref'], r['ours']
    out = []
    if (a['open'] < 0) != (b['open'] < 0):
        out.append('1.0 %s (%d), 1.3.7 %s (%d)' % ('rejects' if a['open'] < 0 else 'opens', a['open'],
                                                   'rejects' if b['open'] < 0 else 'opens', b['open']))
        return out
    if a['open'] < 0:
        return out                      # both reject: the same behaviour
    if a['ch'] != b['ch'] or a['rate'] != b['rate']:
        out.append('format 1.0 %d ch %d Hz, 1.3.7 %d ch %d Hz' % (a['ch'], a['rate'], b['ch'], b['rate']))
    if a['bytes'] != b['bytes'] and not silent_tail(r):
        exp = a['total'] * a['ch'] * 2
        out.append('PCM bytes 1.0 %d, 1.3.7 %d; ov_pcm_total %d / %d (x %d ch x 2 = %d bytes): %s %+d samples a channel, '
                   'their peak %d' % (a['bytes'], b['bytes'], a['total'], b['total'], a['ch'], exp,
                                      '1.0 past it' if b['bytes'] == exp else '1.3.7 past it' if a['bytes'] == exp
                                      else 'neither matches', (a['bytes'] - b['bytes']) // 2 // max(a['ch'], 1),
                                      r['tail']))
    elif a['total'] != b['total']:
        out.append('ov_pcm_total 1.0 %d, 1.3.7 %d' % (a['total'], b['total']))
    if b['stop'] == 1 and a['stop'] != 1:
        out.append('1.3.7 stopped with ov_read %d (1.0: %d)' % (b['last'], a['last']))
    if a['stop'] != b['stop'] and not (b['stop'] == 1 and a['stop'] != 1):
        out.append('end of decoding 1.0 %d (%d), 1.3.7 %d (%d)' % (a['stop'], a['last'], b['stop'], b['last']))
    if b['rewind'] != 1 and a['rewind'] == 1:
        out.append('rewind (ov_raw_seek 0) %s with 1.3.7' % ('fails' if b['rewind'] < 0 else 'decodes other PCM'))
    if r['max'] > MAX_LSB:
        out.append('PCM max difference %d LSB > %d' % (r['max'], MAX_LSB))
    return out


def main():
    vs = '--vs2022' in sys.argv
    jobs = 3
    limit = None
    if '--jobs' in sys.argv:
        jobs = int(sys.argv[sys.argv.index('--jobs') + 1])
    if '--limit' in sys.argv:
        limit = int(sys.argv[sys.argv.index('--limit') + 1])
    tc = 'VS2022' if vs else 'VC7.1'
    present = [r for r in ROOTS if os.path.isdir(r[1])]
    if not present:
        print('SKIP: none of the installations found (%s)' % ', '.join(r[1] for r in ROOTS))
        return 0
    bad = third_party.verify(['libogg-1.0', 'libvorbis-1.0', 'libogg-1.3.6', 'libvorbis-1.3.7'])
    if bad:
        print('FAIL: third-party sources do not verify (run re\\tools\\third_party.py extract): %s' % bad[:3])
        return 1
    os.makedirs(WORK, exist_ok=True)
    vc = os.path.join(WORK, 'vc71')
    ref = build_vc71_dll(vc, 'ref_vorbis10', 'ref_ogg10', 'ref10')
    ours = build_vs2022_dll(os.path.join(WORK, 'vs2022')) if vs else build_vc71_dll(vc, 'sound_vorbis', 'sound_ogg',
                                                                                      'ours')
    exe = build_driver(vc)
    key = hashlib.sha256(b''.join(open(p, 'rb').read() for p in (ref, ours, exe)) +
                         open(os.path.join(HERE, 'ogg_dec.c'), 'rb').read()).hexdigest()[:16]
    print('reference: libvorbis 1.0 / libogg 1.0 (VC7.1) %s' % ref)
    print('ours:      libvorbis 1.3.7 / libogg 1.3.6 (%s) %s' % (tc, ours))

    t = time.time()
    files, stats, where = distinct_files()
    for label, (n, size) in stats.items():
        print('%-8s %6d OGG files, %5.0f MB' % (label, n, size / 1e6))
    print('distinct by SHA-256: %d (%.1f s)' % (len(files), time.time() - t))
    items = sorted(files.items())
    if limit:
        items = items[:limit]

    res_p = os.path.join(WORK, 'results_%s_%s.tsv' % ('vs2022' if vs else 'vc71', key))
    results = {}
    if '--no-cache' not in sys.argv and os.path.isfile(res_p):
        for line in open(res_p, encoding='utf-8'):
            f = line.rstrip('\n').split('\t')
            if len(f) > 1 and f[0] in ('R', 'E', 'X'):
                results[f[1]] = line.rstrip('\n')
    todo = [(h, p) for h, p in items if h not in results]
    print('cached results: %d, to decode: %d' % (len(items) - len(todo), len(todo)))
    t = time.time()
    if todo:
        lock = threading.Lock()
        todo.sort(key=lambda x: -os.path.getsize(x[1]))
        shards = [todo[i::jobs] for i in range(jobs)]
        with open(res_p, 'a', encoding='utf-8') as log:
            th = [threading.Thread(target=run_shard, args=(exe, [ref, ours], s, results, lock, log)) for s in shards]
            for x in th:
                x.start()
            for x in th:
                x.join()
        print('decoded %d files in %.0f s (%d processes)' % (len(todo), time.time() - t, jobs))

    # ---- summary
    parsed = {h: parse(results[h]) for h, _ in items if h in results}
    missing = [h for h, _ in items if h not in results]
    both_reject = [h for h, r in parsed.items() if r['kind'] == 'R' and r['ref']['open'] < 0 and r['ours']['open'] < 0]
    ok = [r for r in parsed.values() if r['kind'] == 'R' and r['ref']['open'] >= 0 and r['ours']['open'] >= 0]
    differ = [r for r in ok if r['ndiff']]
    n_samples = sum(r['n'] for r in ok)
    n_diff = sum(r['ndiff'] for r in ok)
    sq = sum(r['sq'] for r in ok)
    mx = max([r['max'] for r in ok] or [0])
    hist = {}
    for r in ok:
        b = 0 if r['max'] == 0 else 1 if r['max'] == 1 else 2 if r['max'] == 2 else 4 if r['max'] <= 4 else \
            16 if r['max'] <= 16 else 64 if r['max'] <= 64 else 99999
        hist[b] = hist.get(b, 0) + 1
    print('both decode: %d files, %d samples compared (%.1f hours of audio at 44.1 kHz stereo)'
          % (len(ok), n_samples, n_samples / 88200 / 3600))
    print('  files with any PCM difference: %d; differing samples %d (%.4f %%); max difference %d LSB; RMS over '
          'all samples %.4f LSB' % (len(differ), n_diff, 100.0 * n_diff / max(n_samples, 1), mx,
                                    (sq / max(n_samples, 1)) ** 0.5))
    print('  files by their max difference: %s' % ', '.join(
        '%s: %d' % ({0: '0', 1: '1', 2: '2', 4: '3-4', 16: '5-16', 64: '17-64', 99999: '>64'}[k], v)
        for k, v in sorted(hist.items())))
    print('both reject: %d' % len(both_reject))
    for h in both_reject[:10]:
        r = parsed[h]
        print('    %s (%d / %d) %s' % (files[h], r['ref']['open'], r['ours']['open'], ', '.join(sorted(where[h]))))
    accepted = [h for h, r in parsed.items() if silent_tail(r)]
    print('accepted: %d file(s) where 1.0 adds trailing silence past ov_pcm_total and 1.3.7 ends at it (up to %d '
          'samples a channel)' % (len(accepted), max([(parsed[h]['ref']['bytes'] - parsed[h]['ours']['bytes']) // 2 //
                                                      max(parsed[h]['ref']['ch'], 1) for h in accepted] or [0])))
    if '--list' in sys.argv:
        for h in accepted:
            print('    %s [%s] sha256 %s' % (files[h], ', '.join(sorted(where[h])), h))
    bad = {h: findings(r) for h, r in parsed.items()}
    bad = {h: f for h, f in bad.items() if f}
    kinds = {}
    for f in bad.values():
        for x in f:
            k = x.split(' 1.0 ')[0].split(' (')[0].split(':')[0][:40]
            kinds[k] = kinds.get(k, 0) + 1
    print('findings: %d file(s)%s' % (len(bad), (' (%s)' % ', '.join('%s: %d' % kv for kv in sorted(kinds.items())))
                                      if kinds else ''))
    show = bad.items() if '--list' in sys.argv else list(bad.items())[:40]
    for h, f in show:
        print('  %s [%s] sha256 %s: %s' % (files[h], ', '.join(sorted(where[h])), h, '; '.join(f)))
    if len(bad) > 40 and '--list' not in sys.argv:
        print('  ... (--list for all)')
    if missing:
        print('FAIL: %d file(s) without a result' % len(missing))
        return 1
    print('%s: %d distinct OGG files, %d finding(s)' % ('FAIL' if bad else 'PASS', len(items), len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
