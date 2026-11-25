"""summarize10.py RUNLOG... [--entries OUT.json] [--build NAME]: per function of runcases.py logs (P10), the runs
that PASS / PASS-SPILL / FPXO (outputs equal, the x87 value multiset differs) / FAIL and the cases they ran; with
--entries the FUNC-EQ entries (record.py input) of the functions whose every run passes, plus the review
verdicts of REVIEWED (docs/dll-rebuild/P10.md states each)."""
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import progress  # noqa: E402

# verdicts by review (P10.md "Review verdicts"); value: the evidence line
REVIEWED = {
    '1001d110': 'P10 review 2026-11-24: the FPXO runs (4 of 12, all at 53-bit precision 0x027f only; every 24-bit '
                'run and every output equal) are x87 intermediates of the terrain probe and the leader distance '
                'kept in the register by one side and stored by the other; the original\'s rounding steps were '
                'rewritten where found (probe point stored as float, world position double), the rest is a '
                'documented 53-bit-only precision exception (P10.md)',
    '10025a70': 'P10 review 2026-11-24: sAirplaneCmdMsg\'s ctor, out of line in the original (only CreateObject '
                '0x10026610 jumps to it), inlined by LTCG in ours (forcing it out of line made the MATCH '
                'unit_Airplane::CreateNet 0x100035d0 DIFF); the annotation binds our never-called _$E13. '
                'Executed on the original\'s side by every CreateObject 0x10026610 run (--followmap): the '
                'object\'s fields and vptrs equal to our inline copy (P10.md)',
}


def symbols():
    out = {}
    for p, rep in progress.select_reports('sh3sim'):
        for f in rep['functions']:
            out[f['address']] = f.get('symbol')
    return out


def main(argv):
    # LOG.txt[=BUILD]: a later log replaces an earlier one's results for every function it ran
    logs = [a.split('=', 1) if '=' in a else (a, '?') for a in argv if not a.startswith('--') and '.txt' in a]
    stat = collections.defaultdict(lambda: collections.Counter())
    cases = collections.Counter()
    build = {}
    for lg, bname in logs:
        here = collections.defaultdict(lambda: collections.Counter())
        hcases = collections.Counter()
        for line in open(lg, encoding='utf-8', errors='replace'):
            m = re.match(r'(PASS|FAIL|FPXO) (\w+)\s+run (\d+) fpcw (0x\w+): (.*)', line)
            if not m:
                continue
            st, fn, run, fp, rest = m.groups()
            if st == 'PASS' and 'PASS-SPILL' in rest:
                st = 'SPILL'
            here[fn][st] += 1
            c = re.search(r'(\d+) cases:', rest)
            if c and st != 'FAIL':
                hcases[fn] += int(c.group(1))
        for fn in here:
            stat[fn] = here[fn]
            cases[fn] = hcases[fn]
            build[fn] = bname
    syms = symbols()
    entries = {}
    for fn in sorted(stat):
        s = stat[fn]
        print('%s %-60s PASS %3d SPILL %3d FPXO %3d FAIL %3d  cases %d' % (
            fn, (syms.get(fn) or '')[:60], s['PASS'], s['SPILL'], s['FPXO'], s['FAIL'], cases[fn]))
        if s['FAIL'] == 0 and (s['PASS'] or s['SPILL']) and (s['FPXO'] == 0 or fn in REVIEWED):
            ev = ('P10 emucheck 2026-11-25 (build %s; s30 and s31, the fresh build of the final tree, have the same '
                  'code by fncmp): %d runs (53-bit 0x027f and 24-bit 0x007f precision unless the function has '
                  'no x87 code), %d cases, every run equal%s; memory reads compared, x87 values compared '
                  '(EMUCHECK_FPX), NaN-filled memory in the NaN runs (re/experiments/p10sim/cases.py, runcases.py) '
                  '(P10)') % (build.get(fn, '?'), sum(s.values()), cases[fn],
                              (' (%d runs: only the x87 intermediate multiset differs, all outputs equal; '
                               'P10.md)' % s['FPXO']) if s['FPXO'] else
                              (' (%d PASS-SPILL)' % s['SPILL'] if s['SPILL'] else ''))
            entries[fn] = {'symbol': syms.get(fn), 'evidence': [ev]}
    for fn, ev in REVIEWED.items():
        entries.setdefault(fn, {'symbol': syms.get(fn), 'evidence': []})['evidence'].append(ev)
    if '--cov' in argv:         # covtab.py output: per function the original's jccs in the evidence runs
        import re as re_
        for line in open(argv[argv.index('--cov') + 1]):
            m = re_.match(r'(\w{8})\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)', line)
            if m and m.group(1) in entries:
                t, b, o, n = (int(x) for x in m.groups()[1:])
                if t:
                    entries[m.group(1)]['evidence'].append(
                        'P10 coverage 2026-11-25: %d of the original\'s %d conditional jumps taken both ways in '
                        'these runs, %d one way only, %d not reached%s' % (
                            b, t, o, n, '' if not (o or n) else
                            ' (partial coverage: the rest by the side-by-side review classes of P10.md "Branch '
                            'coverage")'))
    if '1001bfa0' in entries:   # (the K-gun Fire fix: the evidence of the 3-argument view is void)
        entries['1001bfa0']['evidence'].append(
            'P10 note 2026-11-25: the FUNC-EQ evidence recorded before this date is superseded: it passed only '
            'because the harness stub popped the 3 arguments of our view, while the original calls wpn_KGun::Fire '
            'with 4 (rec, n, depth, lat); fixed in AIShip.cpp, the runs above are on the fixed build')
    if '10015a00' in entries:
        entries['10015a00']['evidence'].append(
            'P10 note 2026-11-25: the evidence recorded before this date is superseded (our dive-bomb release '
            'tested fwd where the original tests dist; fixed in AIAirplane.cpp)')
    if '1001aae0' in entries:
        entries['1001aae0']['evidence'].append(
            'P10 note 2026-11-25: the evidence recorded before this date is superseded (the role-4 go order '
            'speed constant was one ulp off; fixed)')
    if '10025a70' in entries:   # (the annotation's name: the report binds our _$E13 to it)
        entries['10025a70']['symbol'] = '??0sAirplaneCmdMsg@@QAE@_N@Z'
    if '--need' in argv:        # only these addresses (the DIFF functions of the final ltcgmatch)
        need = set(open(argv[argv.index('--need') + 1]).read().split())
        entries = {fn: e for fn, e in entries.items() if fn in need}
    if '--entries' in argv:
        with open(argv[argv.index('--entries') + 1], 'w', newline='\n') as fh:
            json.dump(entries, fh, indent=1, sort_keys=True)
            fh.write('\n')
        print('%d entries' % len(entries))


if __name__ == '__main__':
    main(sys.argv[1:])
