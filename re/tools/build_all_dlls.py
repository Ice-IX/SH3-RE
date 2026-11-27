r"""build_all_dlls.py OUT [--jobs N] [--only IMAGE,...] [--exclude IMAGE,...] [--implib-dir DIR ...]
                  [--original-dir DIR] [--no-gwx-collision] [--keep-objs] [--json F]:
build every game DLL / plugin that can be built from source (build_dll.py, one process per image, in
dependency order: each image links the import libraries of the images built before it, OUT\<image>\*.lib),
run check_dll.py on each, and print a table:

  image, dll, built?, check (PASS / FAIL n), annotated functions by address: MATCH / FUNC-EQ / DIFF
  (progress.py image_counts), and what blocks an image that is not buildable (the recipe's `missing`).

Output per image in OUT\<image> (build_dll.py's files, build.json the summary, build.log its output);
OUT\summary.json (or --json) the whole table.  Exit status 0 when every buildable image built and passed
its check, 1 otherwise (images that are not buildable from source yet do not count as failures; they are
listed).  build.ps1 runs it after sh3.exe and Kernel.dll (docs/BUILDING.md).

  --exclude          recipe keys not built here (e.g. kernel, which build.ps1 builds first): their import
                     libraries must be in an --implib-dir
  --implib-dir DIR   more folders with our builds' import libraries (DIR\X.lib or DIR\<image>\X.lib)
  --original-dir DIR the game folder whose original images the checks compare with (DIR\<dll>, read as
                     data; also RAD's binkw32.dll for movietex.act); repeatable: per image the first copy
                     that is the 1.4b original of the committed check data (data/dll_check) is used; when
                     only another copy exists (GWX's patched CameraBehavior / EnvSim / SH3Collisions /
                     SH3Sim / SH3Sound / FileManager) the image is built, its check is SKIPPED with the
                     reason (check column SKIPPED; not a failure).  Default: each recipe's `original`
                     (this machine's vanilla\steam\ copy).  A missing original fails that image.
  --no-gwx-collision Kernel.dll without the TEMPORARY GWX collision layout (build_dll.py)
  --no-check         build only: no image is compared with an original (no game folder needed; every check
                     SKIPPED; movietex.act's binkw32.lib then comes from data/binkw32_exports.json)
Environment: SH3MATCH_TMP (default OUT\tmp); the toolchain through toolpaths.py.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dll_recipes  # noqa: E402
import progress  # noqa: E402


def file_sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for blk in iter(lambda: f.read(1 << 16), b''):
            h.update(blk)
    return h.hexdigest()


def pick_original(recipe, dirs):
    """(path, skip reason) of the original the check of `recipe` compares with, from the folders `dirs`:
    the first DIR\\<dll> whose SHA-256 is the one the committed check data was made from (the 1.4b
    original, data/dll_check/<image>.json); else, when copies exist but none is that file (e.g. only GWX's
    patched copy), the first copy with a reason to skip the check (a patched image differs from the
    original in its sections, so the check would fail on the patch, not on our build); (None, None) when
    no folder has the file."""
    import check_dll
    ref = check_dll.reference_data(recipe['image'])
    want = ref and ref.get('original', {}).get('sha256')
    found = [p for p in (os.path.join(os.path.abspath(d), recipe['dll']) for d in dirs) if os.path.isfile(p)]
    if not found:
        return None, None
    if not want:
        return found[0], None
    for p in found:
        if file_sha256(p) == want:
            return p, None
    return found[0], ('%s is not the 1.4b original the check is made for (SHA-256 %s..., expected %s...; '
                      'a patched copy, e.g. GWX\'s); give a folder with the 1.4b %s to check it'
                      % (found[0], file_sha256(found[0])[:12], want[:12], recipe['dll']))


def run_one(key, out, jobs, keep, implib_dirs=(), original=None, no_gwx_collision=False, no_check=False,
            stability=False):
    d = os.path.join(out, key)
    os.makedirs(d, exist_ok=True)
    cmd = [sys.executable, os.path.join(HERE, 'build_dll.py'), key, d, '--jobs', str(jobs), '--implib-dir', out]
    for x in implib_dirs:
        cmd += ['--implib-dir', x]
    if original:
        cmd += ['--original', original]     # also where build_dll finds RAD's binkw32.dll (movietex)
    if no_check:
        cmd.append('--no-check')
    if not no_gwx_collision:
        cmd.append('--gwx-collision')
    if not stability:
        cmd.append('--no-stability')
    if keep:
        cmd.append('--keep-objs')
    t0 = time.time()
    env = dict(os.environ)
    env.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    p = subprocess.run(cmd, capture_output=True, text=True, env=env)
    with open(os.path.join(d, 'build.log'), 'w', encoding='utf-8', errors='replace') as f:
        f.write(p.stdout + p.stderr)
    try:
        s = json.load(open(os.path.join(d, 'build.json')))
    except (OSError, ValueError):
        s = {'image': key, 'built': False, 'error': (p.stdout + p.stderr)[-2000:]}
    s['rc'] = p.returncode
    s['seconds'] = round(time.time() - t0, 1)
    return s


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('out')
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--only', default='', help='comma list of recipe keys (their dependencies are built too)')
    ap.add_argument('--exclude', default='', help='comma list of recipe keys not to build (their import '
                    'libraries must be in an --implib-dir)')
    ap.add_argument('--implib-dir', action='append', default=[])
    ap.add_argument('--original-dir', action='append', default=[],
                    help='game folder with the originals the checks compare with (repeatable)')
    ap.add_argument('--no-gwx-collision', action='store_true')
    ap.add_argument('--no-check', action='store_true', help='build only, no comparison with the originals')
    ap.add_argument('--stability', action='store_true', help='stage 2: the category A fixes (build_dll.py)')
    ap.add_argument('--keep-objs', action='store_true')
    ap.add_argument('--json')
    # since 2026-11-27 (native only, docs/stability/WRITING_FIXES.md): the free layout and the stage-2 fixes are
    # the defaults; --gwx-collision / --no-stability give the v1.3 behaviour
    ap.add_argument('--gwx-collision', action='store_true', help='v1.3: the TEMPORARY GWX collision layout')
    ap.add_argument('--no-stability', action='store_true', help='without STAB_ENABLED (the original code)')
    a = ap.parse_args(argv)
    a.no_gwx_collision = not a.gwx_collision
    a.stability = not a.no_stability
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    for k in [k for k in (a.only + ',' + a.exclude).split(',') if k]:
        if k not in dll_recipes.RECIPES:
            ap.error('unknown image %s (one of %s)' % (k, ', '.join(sorted(dll_recipes.RECIPES))))
    exclude = {k for k in a.exclude.split(',') if k}
    keys = [k for k in dll_recipes.build_order([k for k in a.only.split(',') if k] or None) if k not in exclude]
    implib_dirs = [os.path.abspath(x) for x in a.implib_dir]
    rows = []
    for k in keys:
        r = dll_recipes.RECIPES[k]
        print('== %s (%s)' % (k, r['dll']), flush=True)
        orig, skip_why = None, None
        if a.no_check:
            skip_why = 'no original given (--no-check: build only)'
        elif a.original_dir:
            orig, skip_why = pick_original(r, a.original_dir)
            if not orig:
                s = {'image': k, 'dll': r['dll'], 'built': False, 'rc': 2, 'seconds': 0,
                     'error': 'the original %s is in none of %s (the check compares with it)' % (
                         r['dll'], ', '.join(a.original_dir))}
                s['counts_reports'] = progress.image_counts(r['image'])
                rows.append(s)
                print('   FAILED: ' + s['error'], flush=True)
                continue
            if skip_why:
                print('   check skipped: ' + skip_why, flush=True)
        s = run_one(k, out, a.jobs, a.keep_objs, implib_dirs, orig, a.no_gwx_collision, bool(skip_why),
                    a.stability)
        if skip_why and s.get('built'):
            s['check'], s['check_skipped'] = 'SKIPPED', skip_why
        s['counts_reports'] = progress.image_counts(r['image'])
        rows.append(s)
        state = ('built, check %s' % s.get('check') if s.get('built') else
                 'NOT BUILDABLE (%d missing item(s))' % len(s.get('missing') or []) if s['rc'] == 3 else
                 'FAILED (rc %d)' % s['rc'])
        print('   %s  [%.0f s]' % (state, s['seconds']), flush=True)
    print()
    print('%-16s %-20s %-6s %-10s %6s %6s %8s %6s  %s' % ('image', 'dll', 'built', 'check', 'funcs', 'MATCH',
                                                          'FUNC-EQ', 'DIFF', 'notes'))
    bad = 0
    for s in rows:
        c = s['counts_reports']
        if s.get('built'):
            chk = s.get('check') or '-'
            if chk == 'FAIL':
                chk = 'FAIL %d' % len(s.get('failures') or [])
                bad += 1
            note = ('check skipped: ' + ('build only' if s['check_skipped'].startswith('no original given') else 'not the 1.4b original')) if s.get('check_skipped') else ''
        elif s['rc'] == 3:
            chk = '-'
            note = 'not buildable: ' + '; '.join(m.split(' (')[0].split(':')[0] for m in s.get('missing') or [])[:90]
        else:
            chk = '-'
            bad += 1
            note = (s.get('error') or 'link rc %s, %s unresolved' % (s.get('link_rc'), s.get('unresolved')))[:90]
        print('%-16s %-20s %-6s %-10s %6d %6d %8d %6d  %s' % (
            s['image'], s.get('dll', ''), 'yes' if s.get('built') else 'no', chk, c['functions'], c['match'],
            c['func_eq'], c['diff'] - c['func_eq'], note))
    with open(a.json or os.path.join(out, 'summary.json'), 'w') as f:
        json.dump(rows, f, indent=1)
    print('%d image(s), %d built, %d not buildable yet, %d failed, %d check(s) skipped' % (
        len(rows), sum(1 for s in rows if s.get('built')), sum(1 for s in rows if s['rc'] == 3), bad,
        sum(1 for s in rows if s.get('check_skipped'))))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
