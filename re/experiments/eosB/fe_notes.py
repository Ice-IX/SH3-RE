r"""fe_notes.py UT.txt COV_BEFORE.json COV_AFTER.json OUT.json: fork E's notes.json for SH3Sim (forkA's format):
one coverage note per WEAK record (before or after) with the untaken-block verdicts of untaken.py (UT.txt, a
ut_batch.py output), the added runs where they changed the counts, and the package whose review classes cover
the rest.  Logs: the fork's extra edge logs."""
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FE = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3sim.json')
ADDED = {
    '10007450': 'eosB e8cases: controllers in the game\'s / target\'s / child / sibling lists (found and walked past)',
    '10009230': 'eosB e8cases: controllers in the game\'s / target\'s / child / sibling lists (found and walked past)',
    '10003600': 'eosB e8cases: controllers in the game\'s / target\'s / child / sibling lists (found and walked past)',
}
CLASSES = ('10008710', '100047c0', '10006800', '1002fab0', '100031e0', '1002e730', '1002f670', '10015900',
           '1002e460')
DOC = {'P8': 'P8.md', 'P9': 'P9.md', 'P10': 'P10.md "Branch coverage"'}


def weak(c):
    return c['jcc'] and (c['never'] or c['one'] > 0.2 * c['jcc'])


def main(argv):
    ut, before, after, out = argv
    b, a = json.load(open(before)), json.load(open(after))
    recs = json.load(open(FE))
    per = collections.defaultdict(collections.Counter)
    cur = None
    for ln in open(ut):
        m = re.match(r'######## (\w+)', ln)
        if m:
            cur = m.group(1).lower()
            continue
        m = re.match(r'\s+(IDENTICAL|DIFFERS|UNPAIRED)\s', ln)
        if m and cur:
            per[cur][m.group(1)] += 1
    notes = {}
    logs = ['E:/SH3/build/eosB/cov/extra_sh3sim_e8*']
    for addr in sorted(a):
        cb, ca = b[addr]['original'], a[addr]['original']
        if not (weak(cb) or weak(ca)):
            continue
        pkg = next((p for p in ('P10', 'P9', 'P8') if any(e.startswith(p + ' ') for e in recs[addr]['evidence'])),
                   'P8')
        parts = []
        if (cb['both'], cb['one'], cb['never']) != (ca['both'], ca['one'], ca['never']):
            what = ADDED.get(addr) or ('eosB e8cases: EngAlloc failing at its n-th call (each `new` NULL test the '
                                       'other way), the base-class chain followed' if addr in CLASSES else
                                       'eosB added runs')
            parts.append('%s: %d/%d/%d -> %d/%d/%d' % (what, cb['both'], cb['one'], cb['never'], ca['both'],
                                                       ca['one'], ca['never']))
        u = per.get(addr)
        if ca['one'] or ca['never']:
            if u:
                n = sum(u.values())
                how = ('the never-reached sites read by hand, the one-way ones by class' if pkg == 'P10' else
                       'read by class on a sample (class-level review)')
                parts.append('remaining one-way / unreached, eosB untaken.py: %d of %d untaken blocks the same '
                             'normalised code on both sides, %d differing and %d unpaired (%s: register / '
                             'zero-register / stack-slot / scheduling / branch-layout differences, the same tests, '
                             'stores and calls; EOS1_eosB.md fork E)' % (
                                 u['IDENTICAL'], n, u['DIFFERS'], u['UNPAIRED'], how))
            parts.append('%s review classes' % DOC[pkg])
        notes[addr] = {'note': '; '.join(parts), 'logs': logs}
    json.dump({'sh3sim': notes}, open(out, 'w'), indent=1)
    print(len(notes), 'notes')


if __name__ == '__main__':
    main(sys.argv[1:])
