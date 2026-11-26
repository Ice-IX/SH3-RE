r"""f_notes.py COV.json UT.txt OUT.json: fork F's notes.json for SH3Collisions (EOS1_eosB.md, audit 4): for every
WEAK record of COV.json (cov.py --json), the untaken.py block summary from UT.txt (ut_batch.py output) plus the
per-record notes below; the extra logs of the records that got added runs."""
import json
import re
import sys

LOGS = ['E:/SH3/build/eosB/cov/extra_sh3collisions*.jsonl']
SPECIAL = {
    '10013b00': 'eosB f_cases6.py (scollide_in): the sphere inside the grid with VectorInverseTransform as copying '
                'code and IntersectSphereWithBB returning points in populated / empty cells (P6\'s stubs left the '
                'local point undefined, the cell always empty), 80 runs x 2 precisions equal: 3/2/7 -> 8/4/0; '
                'remaining: the 0x30 candidate cap and the run walk\'s NULL entry, the same tests on both sides',
    '10013cd0': 'eosB f_cases6.py (scollide2_in): the ray in grid space (VectorInverseTransform / -Rotate as '
                'copying code) across several cells: 4/16/0 -> 12/8/0, and A REAL DIFFERENCE: the original does not '
                'reset the z index of its cell loop for the next x column (only the first column is walked; an '
                'original bug); ours walks every column (EOS1_eosB.md, fork F)',
    '10006b30': 'eosB: P6\'s runs re-run with the generic recorder (eosB/site, flushing every 500 starts; the kbool '
                'log of the full sample was lost to the run timeout), --max-runs 44 of the 616 combos x 2 precisions, '
                '88 runs / 1408 cases: 1406 equal, 2 timed out alike: 0/0/38 -> 19/9/10 (P6 states every jcc reached '
                'over its full sample)',
    '10008290': 'eosB: P6\'s runs with the generic recorder (kbool\'s missed the function: equal first bytes): every '
                'jcc both ways; the run FAILs only by the --fpx spill set (P6: spill set only)',
    '10013f60': 'eosB: the debug draw; P6\'s runs re-run with the generic recorder timed out (5400 s; the guard=0 runs '
                'return on neither side) and left no edges; P6\'s 9 runs / 144 cases evidence and its side-by-side '
                'review stand (no coverage figure from this audit)',
    '1000f2a0':'eosB runs_F.txt (@p7ec): EngAlloc failing at its 1st..5th call and always: 12 runs equal at both '
                'precisions, but the NULL arms were not reached in the emulation (the harness\'s allocation stub '
                'wins); the 10 one-way jccs are `new` NULL tests (EngAlloc result) whose untaken arms are identical '
                'normalised code on both sides (untaken.py)',
}


def main(argv):
    cov = json.load(open(argv[0]))
    ut = {}
    cur = None
    for line in open(argv[1], errors='replace'):
        m = re.match(r'######## ([0-9a-f]{8})', line)
        if m:
            cur = m.group(1)
            ut[cur] = {'IDENTICAL': 0, 'DIFFERS': 0, 'UNPAIRED': 0}
            continue
        m = re.match(r'\s+(IDENTICAL|DIFFERS|UNPAIRED)\s', line)
        if m and cur:
            ut[cur][m.group(1)] += 1
    out = {}
    for a, r in cov.items():
        c = r['original']
        weak = c['jcc'] and (c['never'] or c['one'] > 0.2 * c['jcc'])
        if not weak and a not in SPECIAL:
            continue
        u = ut.get(a)
        parts = []
        if a in SPECIAL:
            parts.append(SPECIAL[a])
        if u:
            parts.append('untaken.py: the blocks of the untaken directions %d identical normalised code on both sides, '
                         '%d differ, %d unpaired (the differing / unpaired ones read side by side on a sample: register '
                         'and stack-slot choice, store order, epilogues, the aligner pairing neighbouring sites; class '
                         'level for the rest, EOS1_eosB.md fork F)' % (u['IDENTICAL'], u['DIFFERS'], u['UNPAIRED']))
        out[a] = {'note': '; '.join(parts) if parts else 'reviewed at class level (EOS1_eosB.md fork F)',
                  'logs': LOGS}
    json.dump({'sh3collisions': out}, open(argv[2], 'w'), indent=1)
    print(len(out), 'notes')


if __name__ == '__main__':
    main(sys.argv[1:])
