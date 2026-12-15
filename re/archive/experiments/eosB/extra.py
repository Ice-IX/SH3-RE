r"""extra.py OUT RUNS.txt [--only SUBSTR] [--timeout S]: the eosB coverage runs added to the packages' evidence
(EOS1_eosB.md, audit 4).  RUNS.txt: one run per line, `IMAGE FUNC emucheck-or-harness-args...` (`#` comments;
a line may start with `@p5emu` / `@p4emu` / `@p2emu` / `@p3emu` to run that package's emucheck wrapper instead of
re/tools/emucheck.py).  Each run is made at x87 53-bit (0x027f) and 24-bit (0x007f) precision with --fpx on
(EMUCHECK_FPX=1), memory reads compared (emucheck's default), the generic edge recorder eosB/site on (edges to
E:/SH3/build/eosB/cov/extra_<image>.jsonl), our build OUT\<image>\<dll> with OUT as --dlls.  Prints one line per
run and precision; exit 1 if any run does not PASS."""
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(RE, 'tools'))
import dll_recipes  # noqa: E402

WRAP = {'@p5emu': os.path.join(RE, 'experiments', 'p5', 'p5emu.py'),
        '@p4emu': os.path.join(RE, 'experiments', 'p4', 'p4emu.py'),
        '@p2emu': os.path.join(RE, 'experiments', 'p2', 'p2emu.py'),
        '@p3emu': os.path.join(RE, 'experiments', 'p3', 'p3emu.py'),
        '@p7ec': os.path.join(RE, 'experiments', 'p7col', 'ec.py')}       # (fork F: P7's static pairs)


def main(argv):
    out, runs = argv[0], argv[1]
    only = argv[argv.index('--only') + 1] if '--only' in argv else None
    tmo = int(argv[argv.index('--timeout') + 1]) if '--timeout' in argv else 1800
    covdir = 'E:/SH3/build/eosB/cov'
    os.makedirs(covdir, exist_ok=True)
    bad = n = 0
    for line in open(runs):
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        if only and only not in line:
            continue
        w = shlex.split(line)
        tool = os.path.join(RE, 'tools', 'emucheck.py')
        if w[0] in WRAP:
            tool = WRAP[w.pop(0)]
        image, func, rest = w[0], w[1], w[2:]
        dll = os.path.basename(dll_recipes.RECIPES[image]['original'])
        new = os.path.join(out, image, dll)
        env = dict(os.environ, PYTHONPATH=os.path.join(HERE, 'site'), EOSB_COV_OUT=out,
                   EOSB_COV_LOG='%s/extra_%s.jsonl' % (covdir, image), EMUCHECK_FPX='1')
        if '#nofpx' in rest:            # the package compared this function without the x87 multiset (spills)
            env.pop('EMUCHECK_FPX')
        for x in rest:                  # `#env:NAME=VALUE`: an environment variable of this run (P3_GEN, ...)
            if x.startswith('#env:'):
                k, v = x[5:].split('=', 1)
                env[k] = v
        rest = [x for x in rest if not x.startswith('#')]     # other `#word` tokens are labels for --only
        for cw in ('0x037f', '0x027f', '0x007f'):
            cmd = [sys.executable, tool, func, '--image', image, '--new', new, '--dlls', out, '--fpcw', cw] + rest
            try:
                p = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=tmo)
                last = [x for x in p.stdout.splitlines() if ' cases: ' in x]
                s = last[-1].strip() if last else (p.stdout + p.stderr).strip().splitlines()[-1:]
            except subprocess.TimeoutExpired:
                s = 'TIMEOUT'
            n += 1
            ok = isinstance(s, str) and '-> PASS' in s
            bad += not ok
            print('%s %s %s %s: %s' % ('PASS' if ok else 'FAIL', image, func, cw, str(s)[:160]), flush=True)
    print('%d runs, %d not PASS' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
