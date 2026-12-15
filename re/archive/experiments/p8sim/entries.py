"""entries.py RUNLOG... --out ENTRIES.json [--date D]: the P8 FUNC-EQ entries ({original va: {"symbol", "evidence"}})
for record.py from runcases.py logs of the FINAL build: a function gets an entry when every one of its runs
passed (PASS or PASS-SPILL); its evidence lines are the review verdict of REVIEW below and the emucheck summary
(runs at fpcw 0x027f / 0x007f, cases, spill passes).  Prints the functions left out (a failing run, or no run).
(P8, docs/dll-rebuild/P8.md)"""
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import difflist  # noqa: E402

# accepted 53-bit-only differences (exact at the game's 24-bit precision; attempts documented in P8.md)
EXCEPTION = {'10003990': 'the autopilot direction vector passed to FastNormalize in its last bits'}

# the written review verdict of each function (side by side, docs/dll-rebuild/P8.md)
REVIEW = {
    '10002c70': 'LTCG convention only (this in esi in the original, ecx in ours); same stores and calls',
    '10001730': 'calls ~_SimMan with `this` on the stack (original) / in ecx (ours); otherwise the same',
    '10001230': 'the same instructions; the custom convention swaps ecx / edx (out / pos)',
    '100012c0': 'the same instructions; the custom convention swaps ecx / edx (out / pos)',
    '10001350': 'register allocation; the original reloads the scene pointer chain after no intervening store',
    '100013e0': 'scheduling and register choice only',
    '10001440': 'register choice only',
    '10001580': 'loop alignment padding only (obj in eax, this on the stack on both sides)',
    '100017b0': '`this` on the stack (original) / ecx (ours); the base dtor called or tail-jumped',
    '10001a10': 'the sea loop unrolled by 4 in the original; fix: 1/dt kept as a float in dt\'s slot (53-bit)',
    '10001db0': 'register / scheduling only; the "SunLight" literal compared by content',
    '10002ae0': 'block layout of the recursion (tail call as a loop) only',
    '10002e30': 'run as itself with the dtor chain followed: CSimObjMsg dtor convention (esi / ecx) only',
    '10002ea0': 'via unit_Airplane::CreateNet with the ctor chain followed: LTCG conventions (this edi) only',
    '10002f70': 'the dtor chain followed; register choice only',
    '10002f90': 'via ??_GCSimAirplaneNet: this in edi (original) / esi (ours); the same stores and calls',
    '10003170': 'Clone with the copy-ctor chain followed (obj_Hydro / unit_Ship records copied or none)',
    '100034b0': 'via Clone: this in eax / ebx (LTCG convention), the same copies',
    '10003420': 'via CreateInstance: scheduling only',
    '100031e0': 'class ctor: the property tree walk after ExportClass; literals by content',
    '10003600': 'fresh Init environment (value sources, parts, wings); Attach / SShip300::Init followed',
    '10003990': 'fixes: s / lim float memory variables, the y product order, h2 copy for the bit trick; 53-bit '
                'precision exception (d[1] / h2 kept as 80-bit x87 values in the original): docs/dll-rebuild/P8.md',
    '100040a0': 'debug text: sprintf / WriteText arguments by value, literals by content',
    '10004dd0': 'via CreateInstance: scheduling only',
    '10004fb0': 'via Clone: convention; the record buffer copied with the source pointer read before / after '
                'EngAlloc (EngAlloc cannot change it)',
    '10004750': 'Clone: register choice',
    '100047c0': 'class ctor (this on the stack in both links); literals by content',
    '100051e0': 'scheduling only (40 runs: points 1..10, flooding parts, game record found or not)',
    '10005b00': 'fixes: HydroToWorldPt with the original\'s row groupings, the drag product chains in the '
                'original\'s order, F[2]\'s m a float memory variable',
    '100061a0': 'the break-up with the new obj_Hydro\'s ctor followed and its virtuals named',
    '10006710': 'the dtor chain followed', '10006730': 'via ??_GCSimShipNet: this in edi / esi',
    '10006d00': 'via Clone: convention', '10006790': 'Clone: register choice',
    '10006800': 'class ctor (this on the stack): the inherited tree trimmed ("Surfaced" / "Submerged" drag)',
    '10006f40': 'inside unit_Ship::Init / unit_Airplane::Init (custom convention this edi)',
    '100070b0': 'inside unit_Ship::Init (this esi, ship edi)',
    '100071d0': 'CSimUnit::GetWetArea followed; the same clamps',
    '10007450': 'fresh Init environment; the propellers\' bubble clones (game effects) reviewed side by side',
    '10007a00': 'inside unit_Ship::vf35 (MATCH host); the forces compared as vectors',
    '10007d80': 'propellers in every state (engine on / off, damage, declutched, the sea test)',
    '100080e0': 'QUERYKIND ids, the rudder order clamp (NaN), forwarding',
    '100081a0': 'fix: w a float in memory, divided twice (cl had made one reciprocal), sqrt as double',
    '10008620': 'the dtor chain followed', '100086a0': 'Clone: register choice', '10008f80': 'via Clone',
    '10008710': 'class ctor (this on the stack)',
    '10009230': 'fix: the trim tanks\' share reloaded as a float (as the original)',
    '10009b20': 'fix: the hull / mast area products in the original\'s order (cl had factored the x 10)',
    '10009f20': 'propellers in every state (battery / diesel, charging)',
    '1000a690': 'the same instructions; the custom convention swaps ecx / edx',
    '1000ad20': 'the tanks / compressor / planes / alarms in every relation; helpers followed',
    '1000b370': 'fix: the diveplane limit 0x3F060A91 (ours was 0x3F060A92); the bool argument of vf43 pushed '
                'from another register (only its low byte is read)',
    '1000b450': 'debug text',
    '100305b0': 'fix: the six products summed in the original\'s order',
    '10030920': 'fix: the rotated arm\'s rows grouped as the original',
    '10030f50': 'fix: the centre offset rows grouped as the original',
    '10031060': 'fix: the centre offset rows grouped as the original',
    '10030b50': 'fix: the inverse inertia multiply grouped as the original',
    '1002eb50': 'clamps incl. NaN and an empty travel (C4 == C8)',
    '1002ef10': 'the depth max (NaN -> g) on both sides',
    '1002f2f0': 'fixes: the entry test form (a NaN dt goes on), l2\'s bit trick on a copy, a[2] from memory',
    '1002e730': 'class ctor', '1002f670': 'class ctor', '1002fab0': 'class ctor', '1002e460': 'class ctor',
    '1002e650': 'inside obj_Extensible::Init / obj_Funnel::Init (this ebx)',
}


def main(argv):
    out = argv[argv.index('--out') + 1]
    date = argv[argv.index('--date') + 1] if '--date' in argv else '2026-11-25'
    logs = [a for a in argv if a.endswith('.txt')]
    st = collections.defaultdict(lambda: collections.Counter())
    for path in logs:
        for line in open(path, encoding='utf-8', errors='replace'):
            m = re.match(r'(PASS|FAIL) (\S+)\s+run (\d+) fpcw (0x[0-9a-f]+): (.*)', line)
            if not m:
                continue
            ok, fn, run, fp, rest = m.groups()
            s = st[fn]
            s['runs'] += 1
            s['fp' + fp] += 1
            n = re.search(r'(\d+) cases:', rest)
            s['cases'] += int(n.group(1)) if n else 0
            if ok == 'PASS':
                s['spill' if 'PASS-SPILL' in rest else 'pass'] += 1
            else:
                s['fail'] += 1
                s['fail53'] += fp == '0x027f'
    entries = {}
    for tu, f in difflist.p8_functions():
        va = f['address']
        s = st.get(va)
        if s and s['fail'] and va in EXCEPTION and s['fail'] == s['fail53']:
            ev = ['P8 review %s: %s' % (date, REVIEW.get(va, ''))]
            ev.append('P8 emucheck %s: %d runs (%d at fpcw 0x027f, %d at 0x007f), %d cases; at 24-bit (the game) all '
                      'equal; at 53-bit %d runs differ: %s (precision exception, docs/dll-rebuild/P8.md); memory '
                      'reads and call arguments compared, x87 value multiset not (nofpx: temporaries differ)' % (
                          date, s['runs'], s['fp0x027f'], s['fp0x007f'], s['cases'], s['fail53'], EXCEPTION[va]))
            entries[va] = {'symbol': f['symbol'], 'evidence': ev}
            continue
        if not s or s['fail']:
            print('left out: %s %s (%s)' % (va, f['symbol'], 'no run' if not s else '%d failing runs' % s['fail']))
            continue
        ev = ['P8 review %s: %s' % (date, REVIEW.get(va, 'side by side in docs/dll-rebuild/P8.md'))]
        ev.append('P8 emucheck %s: %d runs (%d at fpcw 0x027f, %d at 0x007f), %d cases, all equal (%d PASS-SPILL '
                  'reviewed); memory reads, call arguments and the x87 value multiset compared; harness '
                  're/experiments/p8sim/cases.py (hand-made objects, real vftable pops, LTCG callee chains '
                  'followed)' % (date, s['runs'], s['fp0x027f'], s['fp0x007f'], s['cases'], s['spill']))
        entries[va] = {'symbol': f['symbol'], 'evidence': ev}
    with open(out, 'w', newline='\n') as fh:
        json.dump(entries, fh, indent=1, sort_keys=True)
        fh.write('\n')
    print('%d entries written to %s' % (len(entries), out))


if __name__ == '__main__':
    main(sys.argv[1:])
