"""A/B the compiler flags of SH3Controllers on a SCRATCH project copy (never the live build.json):
for each flag string, rewrite the copy's build.json, run sh3match on every TU of the copy (reports
to a scratch directory via SH3MATCH_REPORT_DIR) and print the MATCH count per TU and in total.

Usage: sc4_flags.py <scratch project dir> "<flags A>" ["<flags B>" ...]
(make the copy with: python re/tools/ss_scratch.py make SH3Controllers <name>)
"""
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def run(proj, flags, report):
    """Set the scratch project's build.json flags, sh3match every TU (reports into `report`);
    returns {TU: (MATCH, annotated) or None, TU + ':match': sorted MATCH names}."""
    bj = os.path.join(proj, 'build.json')
    cfg = json.load(open(bj))
    cfg['flags'] = flags
    json.dump(cfg, open(bj, 'w'), indent=1)
    env = dict(os.environ, SH3MATCH_REPORT_DIR=report)
    res = {}
    for f in sorted(os.listdir(proj)):
        if not f.endswith('.cpp'):
            continue
        out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(proj, f)],
                             capture_output=True, text=True, env=env).stdout
        m = re.search(r': (\d+)/(\d+) annotated functions match', out)
        res[f] = (int(m.group(1)), int(m.group(2))) if m else None
        res[f + ':match'] = sorted(re.findall(r'^MATCH (\w+)', out, re.M))
    return res


def main(argv):
    proj = argv[0]
    report = tempfile.mkdtemp(prefix='sc4flags_', dir=os.environ.get('TEMP'))
    results = [(fl, run(proj, fl, report)) for fl in argv[1:]]
    base = results[0][1]
    for fl, r in results:
        print('%-40s total %d' % (fl, sum(v[0] for k, v in r.items() if not k.endswith(':match') and v)))
    for fl, r in results[1:]:
        for k in base:
            if k.endswith(':match') and base[k] != r[k]:
                print('  %s: %s vs %s: only A %s only B %s' % (k[:-6], results[0][0], fl,
                      sorted(set(base[k]) - set(r[k])), sorted(set(r[k]) - set(base[k]))))


if __name__ == '__main__':
    main(sys.argv[1:])
