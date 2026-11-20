r"""Standing guard for edits to shared engine headers (Kernel.h, SimData.h, IMessageNet.h, ...).

Run it before and after any change to a header that more than one image includes:

    python re/tools/header_guard.py --save     # before: record the current state
    ... edit the header ...
    python re/tools/header_guard.py            # after: compare with the saved state

It measures:
  * every DLL relink test: re/tests/test_relink_*.py (except sh3exe unless --slow), each
    run on its own, with its pass/fail status;
  * the byte residue of every whole-file layout in re/layouts (relink.py; sh3exe only with
    --slow); for kernel the all-blob configuration (KERNEL_COMPILED=none) is guarded and the
    compiled residue is printed for information only;
  * check_imports.py (TOTAL n/m, vtable slot tests);
  * sh3match on a fixed set of header-sensitive sh3.exe TUs.

Any status change from OK, any residue increase, any lower match count or import total is
reported as a REGRESSION, and the exit status is 1.  The state is saved to
re/progress/header_guard.json (or --state FILE).  docs/decomp-guide.md: this is mandatory for
shared-header edits.  --save refuses to record a baseline with failing tests unless --force.
Relinks go to private directories below E:\SH3\build\relink\tmp; the tests and sh3match runs use the
caller's environment (set RELINK_TMP / SH3MATCH_* there to keep them private).  Slow: it runs every
relink test.  Verification tool of the matching/relinking pipeline.
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
STATE = os.path.join(RE, 'progress', 'header_guard.json')
SENSITIVE_TUS = [
    r'menubase\menucontrols.cpp',
    r'SH3\Game.cpp',
    r'game\gameinfo.cpp',
    r'game\Env.cpp',
    r'game\scene.cpp',
]
PY = sys.executable
GUARD_TMP = r'E:\SH3\build\relink\tmp'


def run(args, cwd=RE, timeout=1800, env=None):
    r = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout,
                       env=dict(os.environ, **(env or {})))
    return r.returncode, r.stdout + r.stderr


def relink_residue(lay, name, env=None, symdiff=None):
    """Relink into a private output dir: the default build\\relink\\<name> is shared with
    agents' manual runs, and concurrent links there fail with C1083/permission errors."""
    os.makedirs(GUARD_TMP, exist_ok=True)
    outdir = tempfile.mkdtemp(prefix='guard_%s_' % name, dir=GUARD_TMP)
    try:
        rc, out = run([PY, os.path.join(HERE, 'relink.py'), lay, '--out', outdir],
                      env=dict(env or {}, RELINK_BUILD=os.path.join(outdir, 'build')))
        if symdiff is not None:
            # kernel_symdiff.py: shift-insensitive code/data numbers of this relink
            rc2, out2 = run([PY, os.path.join(HERE, 'kernel_symdiff.py'), os.path.join(outdir, 'Kernel.dll')])
            m2 = re.search(r'symdiff code (\d+) bytes .*data (\d+) bytes', out2)
            if m2:
                symdiff['code'], symdiff['data'] = int(m2.group(1)), int(m2.group(2))
    finally:
        shutil.rmtree(outdir, True)
    m = re.search(r'(\d+) differing bytes', out)
    return int(m.group(1)) if m else None


def measure(slow=False, log=print):
    """Current state: relink test status, layout residues, check_imports totals, sh3match counts of SENSITIVE_TUS."""
    st = {'tests': {}, 'layouts': {}, 'tus': {}, 'imports': {}}
    for t in sorted(glob.glob(os.path.join(RE, 'tests', 'test_relink_*.py'))):
        name = os.path.splitext(os.path.basename(t))[0]
        if name == 'test_relink_sh3exe' and not slow:
            continue
        rc, out = run([PY, '-m', 'unittest', 'tests.' + name])
        st['tests'][name] = 'OK' if rc == 0 else 'FAIL'
        log('%-34s %s' % (name, st['tests'][name]))
    for lay in sorted(glob.glob(os.path.join(RE, 'layouts', '*.py'))):
        name = os.path.splitext(os.path.basename(lay))[0]
        if name.endswith('_partition') or (name == 'sh3exe' and not slow):
            continue
        src = open(lay, encoding='utf-8', errors='replace').read()
        if 'PIECES' not in src:
            continue
        # Kernel.dll: the guarded number is the all-blob configuration (it only moves when a
        # shared header changes the link); the compiled residue moves with the Kernel sources
        # and is recorded for information only (st['info'], never a regression)
        env = {'KERNEL_COMPILED': 'none'} if name == 'kernel' else None
        st['layouts'][name] = relink_residue(lay, name, env)
        log('%-34s %s' % ('layout ' + name, st['layouts'][name]))
        if name == 'kernel':
            st.setdefault('info', {})['kernel compiled'] = relink_residue(lay, name)
            log('%-34s %s (info only)' % ('layout kernel compiled', st['info']['kernel compiled']))
            # the model of the final link: every game TU /GL, D3DX from the real d3dx9.lib
            sd = {}
            st['info']['kernel compiled lib'] = relink_residue(lay, name, {'KERNEL_D3DX': 'lib'}, sd)
            log('%-34s %s (info only; measurement build: per-TU fillers + end pin)' % ('layout kernel compiled lib', st['info']['kernel compiled lib']))
            # shift-insensitive: byte differences per symbol at its own original address
            st['info']['kernel symdiff code'] = sd.get('code')
            st['info']['kernel symdiff data'] = sd.get('data')
            log('%-34s code %s, data %s (info only)' % ('layout kernel symdiff', sd.get('code'), sd.get('data')))
    rc, out = run([PY, os.path.join(HERE, 'check_imports.py')])
    m = re.search(r'TOTAL (\d+)/(\d+)', out)
    v = re.search(r'vtable slot tests: (\d+)/(\d+)', out)
    st['imports'] = {'total': int(m.group(1)) if m else None, 'of': int(m.group(2)) if m else None,
                     'vtables': int(v.group(1)) if v else None, 'status': 'OK' if rc == 0 else 'FAIL'}
    log('check_imports %s' % st['imports'])
    for tu in SENSITIVE_TUS:
        rc, out = run([PY, os.path.join(HERE, 'sh3match.py'), os.path.join(SRC, tu)])
        m = re.search(r'(\d+)/(\d+) annotated functions match', out)
        st['tus'][tu] = int(m.group(1)) if m else None
        log('%-34s %s' % (tu, st['tus'][tu]))
    return st


def compare(old, new):
    """Regression texts of state `new` against the saved `old` (info-only entries are not compared)."""
    reg = []
    for k, v in new['tests'].items():
        if old['tests'].get(k) == 'OK' and v != 'OK':
            reg.append('test %s: OK -> %s' % (k, v))
    for k, v in new['layouts'].items():
        o = old['layouts'].get(k)
        if o is not None and (v is None or v > o):
            reg.append('layout %s: %s -> %s differing bytes' % (k, o, v))
    oi, ni = old.get('imports', {}), new['imports']
    for f in ('total', 'vtables'):
        if oi.get(f) is not None and (ni.get(f) is None or ni[f] < oi[f]):
            reg.append('check_imports %s: %s -> %s' % (f, oi.get(f), ni.get(f)))
    if oi.get('status') == 'OK' and ni.get('status') != 'OK':
        reg.append('check_imports status: OK -> %s' % ni.get('status'))
    for k, v in new['tus'].items():
        o = old['tus'].get(k)
        if o is not None and (v is None or v < o):
            reg.append('sh3match %s: %s -> %s' % (k, o, v))
    return reg


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--save', action='store_true', help='record the current state as the baseline')
    ap.add_argument('--slow', action='store_true', help='include the sh3.exe relink')
    ap.add_argument('--force', action='store_true', help='--save even with failing tests')
    ap.add_argument('--state', default=STATE)
    a = ap.parse_args(argv)
    new = measure(a.slow)
    if a.save or not os.path.exists(a.state):
        failed = sorted(k for k, v in new['tests'].items() if v != 'OK')
        if failed and not a.force:
            # a baseline holding a FAIL stops guarding that test (a transient FAIL in the save
            # run itself was recorded twice on 2026-11-04)
            print('NOT saved: failing tests %s (re-run when clean, or --force)' % ', '.join(failed))
            return 1
        os.makedirs(os.path.dirname(a.state), exist_ok=True)
        json.dump(new, open(a.state, 'w'), indent=1)
        print('baseline saved to %s' % a.state)
        return 0
    old = json.load(open(a.state))
    reg = compare(old, new)
    for r in reg:
        print('REGRESSION', r)
    improved = [k for k, v in new['layouts'].items() if old['layouts'].get(k) and v is not None and v < old['layouts'][k]]
    if improved:
        print('improved layouts: %s' % ', '.join(improved))
    for k, v in new.get('info', {}).items():
        print('info: %s %s (was %s)' % (k, v, old.get('info', {}).get(k)))
    print('no regressions' if not reg else '%d regressions' % len(reg))
    return 1 if reg else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
