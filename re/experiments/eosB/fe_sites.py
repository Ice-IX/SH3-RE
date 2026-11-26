r"""fe_sites.py UT.txt [--pkg P10] [--cls none|one|all] [--show]: fork E's summary of ut_batch.py / untaken.py output
per FUNC-EQ record of SH3Sim: the untaken blocks' verdicts (IDENTICAL / DIFFERS / UNPAIRED) by record, limited to
the records whose evidence lines start with PKG (P8 / P9 / P10) and to never-reached ('none') or one-way jccs.
--show prints the DIFFERS / UNPAIRED blocks (orig / ours) for reading by hand."""
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FE = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3sim.json')


def main(argv):
    path = argv[0]
    pkg = argv[argv.index('--pkg') + 1] if '--pkg' in argv else None
    cls = argv[argv.index('--cls') + 1] if '--cls' in argv else 'all'
    show = '--show' in argv
    recs = json.load(open(FE))
    want = {k for k, v in recs.items() if not pkg or any(e.startswith(pkg + ' ') for e in v['evidence'])}
    cur, tot, per = None, collections.Counter(), collections.defaultdict(collections.Counter)
    lines = open(path).read().splitlines()
    for i, ln in enumerate(lines):
        m = re.match(r'######## (\w+)', ln)
        if m:
            cur = m.group(1).lower()
            continue
        m = re.match(r'\s+(IDENTICAL|DIFFERS|UNPAIRED)\s+(\w+)\s+(\w+)', ln)
        if not m or cur not in want:
            continue
        st, c = m.group(1), m.group(2)
        if cls == 'none' and c != 'none':
            continue
        if cls == 'one' and c == 'none':
            continue
        tot[st] += 1
        per[cur][st] += 1
        if show and st != 'IDENTICAL':
            print('%s %s' % (cur, ln.strip()))
            for x in lines[i + 1:i + 3]:
                if x.strip().startswith(('orig:', 'ours:')):
                    print('      ' + x.strip()[:260])
    print('== %s %s: %s' % (pkg or 'all', cls, dict(tot)))
    for a, c in sorted(per.items(), key=lambda t: -sum(t[1].values())):
        print('  %s %-50s %s' % (a, recs[a]['symbol'][:50], dict(c)))


if __name__ == '__main__':
    main(sys.argv[1:])
