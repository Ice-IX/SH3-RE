r"""build_all_dlls.py OUT [--jobs N] [--only IMAGE,...] [--keep-objs] [--json F]:
build every game DLL / plugin that can be built from source (build_dll.py, one process per image, in
dependency order: each image links the import libraries of the images built before it, OUT\<image>\*.lib),
run check_dll.py on each, and print a table:

  image, dll, built?, check (PASS / FAIL n), annotated functions by address: MATCH / FUNC-EQ / DIFF
  (progress.py image_counts), and what blocks an image that is not buildable (the recipe's `missing`).

Output per image in OUT\<image> (build_dll.py's files, build.json the summary, build.log its output);
OUT\summary.json (or --json) the whole table.  Exit status 0 when every buildable image built and passed
its check, 1 otherwise (images that are not buildable from source yet do not count as failures; they are
listed).  Not part of build.ps1 yet (docs/dll-rebuild/DLL_OVERVIEW.md "Build tooling").
Environment: SH3MATCH_TMP (default OUT\tmp); the toolchain through toolpaths.py.
"""
import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dll_recipes  # noqa: E402
import progress  # noqa: E402


def run_one(key, out, jobs, keep):
    d = os.path.join(out, key)
    os.makedirs(d, exist_ok=True)
    cmd = [sys.executable, os.path.join(HERE, 'build_dll.py'), key, d, '--jobs', str(jobs), '--implib-dir', out]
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
    ap.add_argument('--keep-objs', action='store_true')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    keys = dll_recipes.build_order([k for k in a.only.split(',') if k] or None)
    rows = []
    for k in keys:
        r = dll_recipes.RECIPES[k]
        print('== %s (%s)' % (k, r['dll']), flush=True)
        s = run_one(k, out, a.jobs, a.keep_objs)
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
            note = ''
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
    print('%d image(s), %d built, %d not buildable yet, %d failed' % (
        len(rows), sum(1 for s in rows if s.get('built')), sum(1 for s in rows if s['rc'] == 3), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
