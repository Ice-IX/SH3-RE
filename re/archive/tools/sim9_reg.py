r"""SH3Sim.act: register reconstructed TUs.  Runs ltcgmatch over layouts/sh3sim.py's LTCG_TUS plus
the TUs given (inserted in TU-map order, sim8_lm.ORDER), then writes the new list into
layouts/sh3sim.py LTCG_TUS and tests/test_relink_sh3sim_ltcg.py TUS, the current MATCH counts
into MIN_MATCH (never lowered), and with --relink runs the relink and writes the splice count into
MIN_SPLICED (never lowered) and prints the residue.  No other change.

Usage: python re/tools/sim9_reg.py [A.cpp,B.cpp] [--relink] [--dry]
"""
import io
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402

LAYOUT = os.path.join(RE, 'layouts', 'sh3sim.py')
TEST = os.path.join(RE, 'tests', 'test_relink_sh3sim_ltcg.py')


def counts(names):
    r = subprocess.run([sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + names, cwd=sim8_lm.SRC,
                       capture_output=True, text=True)
    out, cur = {}, None
    for line in r.stdout.splitlines():
        if line.startswith('== '):
            cur = line.split('\\')[-1].strip()
        m = re.match(r'(\d+)/\d+ MATCH', line)
        if m and cur:
            out[cur] = int(m.group(1))
    return out


def rw(path, fn):
    with open(path, newline='') as f:
        s = f.read()
    t = fn(s)
    with open(path, 'w', newline='') as f:
        f.write(t)


def main(argv):
    extra = [a for a in argv if not a.startswith('--')]
    extra = extra[0].split(',') if extra else []
    names = sim8_lm.tus(extra)
    c = counts(names)
    old = {}
    src = open(TEST).read()
    m = re.search(r'^MIN_MATCH = (\{.*\})$', src, re.M)
    old = eval(m.group(1))
    new = {}
    for n in names:
        if n == 'SimRefs.cpp':
            continue
        new[n] = max(c.get(n, 0), old.get(n, 0))
        if c.get(n, 0) < old.get(n, 0):
            print('REGRESSION %s %d < %d' % (n, c.get(n, 0), old.get(n, 0)))
    print(' '.join('%s %d' % (k[:-4], v) for k, v in new.items()), '| total', sum(c.values()))
    if '--dry' in argv:
        return 0
    tup = '(' + ', '.join("'%s'" % n for n in names) + ')'
    rw(LAYOUT, lambda s: re.sub(r"(LTCG_TUS = \[os.path.join\(SRC, t\) for t in )\([^)]*\)", lambda k: k.group(1) + tup, s))
    lst = '[' + ', '.join("'%s'" % n for n in names) + ']'
    mm = '{' + ', '.join("'%s': %d" % kv for kv in new.items()) + '}'
    rw(TEST, lambda s: re.sub(r'^TUS = \[.*\]$', lambda k: 'TUS = ' + lst, re.sub(r'^MIN_MATCH = \{.*\}$', lambda k: 'MIN_MATCH = ' + mm, s, flags=re.M), flags=re.M))
    if '--relink' in argv:
        import relink
        out = os.path.join(r'E:\SH3\build', 'sim9_relink')
        buf, old_out = io.StringIO(), sys.stdout
        sys.stdout = buf
        try:
            relink.main([LAYOUT, '--out', out])
        finally:
            sys.stdout = old_out
        log = buf.getvalue()
        k = re.search(r'splice_fn: (\d+) functions spliced', log)
        d = re.findall(r'(\d[\d,]*) differing bytes', log)
        print('spliced', k and k.group(1), '| residue', d[-1] if d else log[-400:])
        if k:
            n = int(k.group(1))
            rw(TEST, lambda s: re.sub(r'^MIN_SPLICED = (\d+)$', lambda q: 'MIN_SPLICED = %d' % max(n, int(q.group(1))), s, flags=re.M))
        import shutil
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
