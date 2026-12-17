r"""v3_compare.py BEFORE AFTER [--maps-before DIR] [--maps-after DIR] [--no-time] [--max N]:
the cleanup's V3 check (docs/cleanup/CLEANUP_WORKPLAN.md, section 1): the same new mission played by the build
before and the build after a group of changes; did anything observable move?

BEFORE and AFTER are folders holding what each run wrote next to sh3.exe with communitypatches.ini [Debug]
StateDump=1, MessageLog=1 and RandomLog=N (docs/modernization/WP8_STATEDUMP.md, WP8_MESSAGELOG.md):
statedump_ini.txt, statedump_<n>.txt, MessageNet.log, SimDataIDs.log, RandomLog.log.  Each kind present in both is
compared with zero tolerance:

* state dumps: re/tools/statedump_compare.py with every float rule REL 0, ABS 0 (the bits equal); it reads the keys
  an older build wrote under their current names (statedump_rules.RENAMES), so a BEFORE build from before a key
  rename still compares;
* MessageNet.log: re/tools/msglog_compare.py --bits 0 (no float difference at all); --no-time passes on its
  --no-time (a live run, where t= follows the frames);
* SimDataIDs.log: every line equal apart from ret= and obj= (a caller and an object address, which move when the
  code moves);
* RandomLog.log: re/tools/randlog_compare.py (the same draws by the same functions; callers symbolised through
  --maps-before / --maps-after, the folders of each build's .map files).

Exit status 0 when every compared kind is identical; 1 otherwise; 2 when no kind was found in both folders.
"""
import argparse
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
SIMID_DROP = re.compile(r' (ret|obj)=\S+')


def tool(name, *args):
    r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, name)] + list(args), capture_output=True,
                       text=True, errors='replace')
    return r.returncode, (r.stdout + r.stderr).rstrip()


def simids(a, b, maxn):
    def load(p):
        with open(p, errors='replace') as f:
            return [SIMID_DROP.sub('', l.rstrip('\n')) for l in f]
    la, lb = load(a), load(b)
    bad = [(i, x, y) for i, (x, y) in enumerate(zip(la, lb)) if x != y]
    text = ['%d lines / %d lines, %d differ over the common length' % (len(la), len(lb), len(bad))]
    for i, x, y in bad[:maxn]:
        text.append('  line %d:\n    - %s\n    + %s' % (i + 1, x, y))
    return (0 if not bad and len(la) == len(lb) else 1), '\n'.join(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('before')
    ap.add_argument('after')
    ap.add_argument('--maps-before')
    ap.add_argument('--maps-after')
    ap.add_argument('--no-time', action='store_true')
    ap.add_argument('--max', type=int, default=20, help='difference lines shown per kind')
    args = ap.parse_args()
    A, B = args.before, args.after

    checks = []
    for pa in sorted(glob.glob(os.path.join(A, 'statedump_*.txt'))):
        pb = os.path.join(B, os.path.basename(pa))
        if os.path.exists(pb):
            checks.append((os.path.basename(pa), lambda pa=pa, pb=pb: tool(
                'statedump_compare.py', pa, pb, '--tol', '*=0,0', '--max', str(args.max))))
    pairs = {n: (os.path.join(A, n), os.path.join(B, n)) for n in ('MessageNet.log', 'SimDataIDs.log', 'RandomLog.log')}
    have = {n: p for n, p in pairs.items() if os.path.exists(p[0]) and os.path.exists(p[1])}
    if 'MessageNet.log' in have:
        a, b = have['MessageNet.log']
        checks.append(('MessageNet.log', lambda: tool('msglog_compare.py', a, b, '--bits', '0', '--max',
                                                      str(args.max), *(['--no-time'] if args.no_time else []))))
    if 'SimDataIDs.log' in have:
        a2, b2 = have['SimDataIDs.log']
        checks.append(('SimDataIDs.log', lambda: simids(a2, b2, args.max)))
    if 'RandomLog.log' in have:
        a3, b3 = have['RandomLog.log']
        extra = []
        if args.maps_before:
            extra += ['--maps-a', args.maps_before]
        if args.maps_after:
            extra += ['--maps-b', args.maps_after]
        checks.append(('RandomLog.log', lambda: tool('randlog_compare.py', a3, b3, *extra)))
    if not checks:
        print('V3: nothing to compare (no dump or log in both folders)')
        return 2

    bad = []
    for name, fn in checks:
        rc, text = fn()
        print('== %s: %s' % (name, 'identical' if rc == 0 else 'DIFFERS'))
        if rc:
            bad.append(name)
            print(text)
    missing = [n for n, (a, b) in pairs.items() if os.path.exists(a) != os.path.exists(b)]
    for n in missing:
        print('== %s: only in %s' % (n, 'BEFORE' if os.path.exists(pairs[n][0]) else 'AFTER'))
    print('V3: %s' % ('PASS (%d kinds identical)' % len(checks) if not bad and not missing
                      else 'DIFFERS: %s' % ', '.join(bad + missing)))
    return 1 if bad or missing else 0


if __name__ == '__main__':
    sys.exit(main())
