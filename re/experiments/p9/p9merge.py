r"""p9merge.py EV.jsonl... [--extra EXTRA.json] [--write]: the P9 FUNC-EQ entries from cases9.py --save evidence
(only functions whose every run passed; the latest line per address wins) plus EXTRA ({original va: {"symbol",
"evidence"}}: functions proven through a caller's runs), printed; with --write merged into
re/tools/data/func_eq/sh3sim.json (fresh read, only these addresses, one write, re-read and check that every
other entry is unchanged) - only in a write window the coordinator granted.  Existing evidence lines of an
address that start with "P9 " are replaced, others kept.  (docs/dll-rebuild/P9.md)"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.normpath(os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3sim.json'))
DAY = os.environ.get('P9MERGE_DAY', '2026-11-24')      # (p9c: 2026-11-25)
NOTES = {
    '10015070': 'run with EMUCHECK_READS=0: the original loads the upper pitch limit eagerly (an extra read of its '
                'own member +0xC8), the only read-set difference',
    '100151e0': 'run with EMUCHECK_READS=0: the original loads the sector record\'s upper pitch limit (+0xC) '
                'eagerly, the only read-set difference',
    '100236b0': '53-bit exception: the propellers\' height d[1] stays unrounded in a register in ours, the original '
                'stores it as a float (exact at the game\'s 24-bit precision; 4 source forms tried, P9.md)',
    '1000df30': 'Shoot (0x1000dd10) run for real inside these runs (--follow); jcc coverage 29 of 46 both ways, '
                '3 not reached, the rest one way (reviewed side by side, P9.md)',
    '10021fc0': 'Dud / Explode / Detonate run for real inside these runs (--follow); jcc coverage 46 of 75 both '
                'ways, 3 not reached, the rest one way (reviewed side by side, P9.md)',
    '1001f970': 'jcc coverage 23 of 34 both ways (the original has 6 more jccs: its non-folded null tests of '
                'SimSpawn), the rest one way (P9.md)',
    '100206f0': 'jcc coverage 18 of 24 both ways, 6 one way (P9.md)',
    '10013000': 'SimTdcSolve (0x10013180) and SimTdcIntercept (0x10013050) run for real inside these runs',
}
# p9c (2026-11-25): the last ten; every one also had its call sites' pushed argument bytes compared with the
# original's and the callees' ret n (callpush9.py)
_CP = 'call argument bytes equal at every call site, in-tree callees\' ret n checked (callpush9.py); P9.md "p9c"'
NOTES.update({
    '1000d100': 'jcc 33 of 33 both ways; SimFindByName / SimFindCtl run for real; ' + _CP,
    '1000ee20': 'jcc 12 of 12 both ways; SimMulM3 (LTCG: eax/edx kept across it), SimFindByName, Bind run '
                'for real; ' + _CP,
    '100120e0': 'jcc 61 of 62 both ways (the null test of an address computed from a pointer: never 0); '
                'LoadTube, the CSimAttached ctor, Bind, SimFindByName / SimFindCtl run for real; ' + _CP,
    '100144b0': 'jcc 95 of 97 both ways (two repeated tests of values already known non-null / non-empty); '
                'the timeouts are the 0x10000000-sector runs (both builds loop over the NULL block); '
                'SimFindByName, Bind, TurnYaw / TurnPitch, SimWrap, SimClampAngle run for real; ' + _CP,
    '10029e40': 'jcc 1 of 2 (the original\'s null test of this+0xcc, never 0, folded in ours); ' + _CP,
    '10029f00': 'jcc 7 of 7; Shoot run for real with shell prototypes, stubbed (real result 0) without them '
                '(a one-sided speculative read inside Shoot, itself FUNC-EQ); ' + _CP,
    '1002ae40': 'jcc 7 of 8 (if (proto) right after if (r->m_n0) on the same pointer); SimRandom, CSimLink::Set '
                'run for real; ' + _CP,
    '1002b770': 'jcc 6 of 6; the message ctors run for real; ' + _CP,
    '1002b8f0': 'jcc 11 of 11; CSimLink::Set run for real; ' + _CP,
    '1002bae0': 'jcc 158 of 158 (original); the stream ending at every byte in both directions; the stream '
                'helpers and SimWriteInt (0x100255b0) run for real; truncated reads use the original\'s '
                'stale-variable values (FITTED u / i in SubTorpedoSys.cpp, an original bug reproduced); ' + _CP,
})


def entries(paths):
    last = {}
    for p in paths:
        for line in open(p):
            line = line.strip()
            if line:
                d = json.loads(line)
                last[d['original']] = d
    out = {}
    for va, d in last.items():
        if not d['ok'] or not d['function']:
            continue
        t = d['tot']
        ev = ('P9 emucheck %s: %d cases (%d hand-made runs x %s, re/experiments/p9 cases9.py), %d equal, %d within '
              'ftol, %d timeout, %d fault, 0 different; memory reads %s; branch coverage checked (p10sim/cov.py)%s'
              % (DAY, t['cases'], d['runs'], '/'.join('53-bit' if c == '0x27f' else '24-bit' for c in d['fpcw']),
                 t['equal'], t['close'], t['timeout'], t['fault'],
                 'compared' if d.get('reads', True) and not d.get('noreads') else 'NOT compared (see note)',
                 ('; ' + (d.get('note') or NOTES.get(va))) if (d.get('note') or NOTES.get(va)) else ''))
        out[va] = {'symbol': d['function'], 'evidence': [ev, 'P9 review %s: side by side with the original '
                                                          '(re/experiments/p9/sbs9.py) (docs/dll-rebuild/P9.md)'
                                                          % DAY]}
    return out


def main(argv):
    paths = [a for a in argv if a.endswith('.jsonl')]
    new = entries(paths)
    if '--exclude' in argv:     # (addresses that became MATCH: no entry needed)
        for va in argv[argv.index('--exclude') + 1].split(','):
            new.pop(va, None)
    if '--extra' in argv:
        for va, e in json.load(open(argv[argv.index('--extra') + 1])).items():
            new[va] = e
    if '--write' not in argv:
        print(json.dumps(new, indent=1, sort_keys=True))
        print('%d entries (dry run)' % len(new))
        return 0
    data = json.load(open(PATH)) if os.path.exists(PATH) else {}
    before = {k: v for k, v in data.items() if k not in new}
    for va, e in new.items():
        cur = data.setdefault(va, {'symbol': e['symbol'], 'evidence': []})
        cur['symbol'] = e['symbol']
        cur['evidence'] = [x for x in cur.get('evidence', []) if not x.startswith('P9 ')] + e['evidence']
    with open(PATH, 'w', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')
    again = json.load(open(PATH))
    bad = [k for k, v in before.items() if again.get(k) != v]
    print('%d P9 entries merged into %s (%d entries); other entries changed: %d' % (len(new), PATH, len(again),
                                                                                    len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
