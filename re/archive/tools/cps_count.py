"""sh3match every TU of a project directory and print MATCH counts and the MATCH set (cps pass helper).

Usage: cps_count.py PROJECT_DIR [--save FILE] [--cmp FILE]
--save writes {tu: [matched addresses]}; --cmp prints functions that lost or gained MATCH against a saved file.
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def run(d):
    """sh3match each .cpp of d (Placeholder*/StdAfx skipped); {file: [MATCH addresses]}."""
    res = {}
    for f in sorted(os.listdir(d)):
        if not f.lower().endswith('.cpp') or f.lower().startswith(('placeholder', 'stdafx')):
            continue
        p = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(d, f)],
                           capture_output=True, text=True)
        out = p.stdout + p.stderr
        res[f] = sorted(m.group(1) for m in re.finditer(r'^MATCH ([0-9a-f]+) ', out, re.M))
        print('%-28s %d' % (f, len(res[f])))
        sys.stdout.flush()
    print('total', sum(len(v) for v in res.values()))
    return res


def main(argv):
    d = argv[0]
    res = run(d)
    if '--save' in argv:
        json.dump(res, open(argv[argv.index('--save') + 1], 'w'), indent=0)
    if '--cmp' in argv:
        old = json.load(open(argv[argv.index('--cmp') + 1]))
        for f in sorted(set(old) | set(res)):
            a, b = set(old.get(f, [])), set(res.get(f, []))
            for x in sorted(a - b):
                print('LOST', f, x)
            for x in sorted(b - a):
                print('GAINED', f, x)


if __name__ == '__main__':
    main(sys.argv[1:])
