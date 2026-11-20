"""Multiplayer.act (twenty-sixth pass): multi-edit variants on the mp26 scratch copy.

Matching experiment (copy of mp24_var.py with the mp26 scratch E:\\SH3\\build\\mp26s\\... and
temp E:\\SH3\\build\\tmp_mp26; sh3match reports go to the temp dir, re/progress is untouched).

Usage: python re/tools/mp26_var.py TU VARIANTS.py ADDR [ADDR..] [--order|--oshow] [--src] [--show]

TU is relative to the scratch project (e.g. Replay.cpp or GameService\\Source\\GSLink.cpp).  VARIANTS.py
defines VARIANTS = [[(old, new), ...], ...] (each old must occur exactly once; [] is the baseline) and
optionally FILES = {variant index: {relative path: [(old, new), ...]}} for edits in other files.
Per variant: the sh3match totals and the status line of each ADDR; --order adds the object's cbp_order
line (functions out of place; --oshow with its listing), --src the from-source link's residue and
.text size (scratch copy, via mp26_tools.py src), --show the differing listing lines of the first ADDR.
Every file is restored afterwards.

Environment: MP24_SIG="SUBSTR[,ORIGADDR[,N]]" also runs mp24_sig.py per variant (size/listing of
our function; needs --show).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SCRATCH = r'E:\SH3\build\mp26s\pad_silent_hunter3_src_mp26\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp26'


def _apply(path, edits):
    data = open(path, 'rb').read()
    nl = b'\r\n' if b'\r\n' in data else b'\n'
    for old, new in edits:
        o = old.replace('\r\n', '\n').encode('latin1').replace(b'\n', nl)
        n = new.replace('\r\n', '\n').encode('latin1').replace(b'\n', nl)
        if data.count(o) != 1:
            raise SystemExit('%s: OLD occurs %d times: %r' % (path, data.count(o), old[:80]))
        data = data.replace(o, n)
    open(path, 'wb').write(data)


def main(argv):
    flags = {a for a in argv if a.startswith('--')}
    argv = [a for a in argv if not a.startswith('--')]
    tu, var, addrs = argv[0], argv[1], [a.lower().replace('0x', '') for a in argv[2:]]
    ns = {}
    exec(open(var).read(), ns)
    files = ns.get('FILES', {})
    path = os.path.join(SCRATCH, tu)
    touched = {path} | {os.path.join(SCRATCH, f) for d in files.values() for f in d}
    saved = {p: open(p, 'rb').read() for p in touched}
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    try:
        for k, edits in enumerate(ns['VARIANTS']):
            for p, d in saved.items():
                open(p, 'wb').write(d)
            _apply(path, edits)
            for f, e in files.get(k, {}).items():
                _apply(os.path.join(SCRATCH, f), e)
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), path] +
                               (['--show'] if '--show' in flags else []), capture_output=True, text=True, env=env)
            out = r.stdout + r.stderr
            m = re.search(r'(\d+)/(\d+) annotated', out)
            print('variant %d: %s' % (k, m.group(0) if m else 'COMPILE FAILED'))
            if not m:
                print(out[-1500:])
                continue
            on = False
            for ln in out.splitlines():
                if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
                    on = ln[6:14] == addrs[0] if addrs else False
                    if ln[6:14] in addrs:
                        print('    ' + re.sub(r'line \d+\s+\S+ ', '', ln)[:130])
                elif '--show' in flags and on and '!=' in ln:
                    print('        ' + ln[:150])
            if os.environ.get('MP24_SIG'):   # "SUBSTR[,ORIGADDR[,N]]": size/listing of our function (needs --show)
                sig = os.environ['MP24_SIG'].split(',')
                r = subprocess.run([sys.executable, os.path.join(HERE, 'mp24_sig.py'),
                                    os.path.splitext(os.path.basename(tu))[0]] + sig, capture_output=True, text=True)
                print((r.stdout + r.stderr).rstrip())
            if '--order' in flags or '--oshow' in flags:
                sub = os.path.dirname(tu)
                root = SCRATCH if not sub else os.path.join(SCRATCH, sub.split(os.sep)[0])
                r = subprocess.run([sys.executable, os.path.join(HERE, 'mp20_order.py'), SCRATCH, '--tus',
                                    os.path.splitext(os.path.basename(tu))[0]] + (['--show'] if '--oshow' in flags else []),
                                   capture_output=True, text=True, env=env)
                for ln in (r.stdout + r.stderr).splitlines():
                    if ln.strip() and not ln.startswith('ALL'):
                        print('    order: ' + ln.strip()[:120])
            if '--src' in flags:
                r = subprocess.run([sys.executable, os.path.join(HERE, 'mp26_tools.py'), 'src', '--scratch'],
                                   capture_output=True, text=True, env=env)
                o = r.stdout + r.stderr
                res = re.search(r'(\d+) differing bytes', o)
                txt = re.search(r'\.text\s+orig (\S+) new (\S+)', o)
                print('    src: residue %s, .text %s' % (res.group(1) if res else '?', txt.group(2) if txt else '?'))
    finally:
        for p, d in saved.items():
            open(p, 'wb').write(d)


if __name__ == '__main__':
    main(sys.argv[1:])
