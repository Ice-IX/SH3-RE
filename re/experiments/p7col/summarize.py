"""summarize.py RUNLOG [--entries OUT.json]: per function of a runcases.py log, the runs that PASS / PASS-SPILL /
expected-fault / FAIL by precision; with --entries the FUNC-EQ entries (record.py input) of the functions whose
every run passes, and of those reviewed in REVIEWED below (with their stated reason)."""
import collections
import datetime
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
TUS = ['SH3ColManager', 'SH3CollisionEffects', 'SH3ZonesCtrl', 'SH3ZonesProps', 'DamageMessages']
ALIAS = {'p7_SerializeShort': '?GetID@?$TColMessage@$0EK@@@UAEAAUSIDNet@MsgNet@@XZ'}     # the misbound 0x10015e20

# Functions that are FUNC-EQ although some runs FAIL, with the reason (docs/dll-rebuild/P7.md).
REVIEWED = {
    '?SweptSphere@@YAMPAM0000@Z': 'precision exception at 53-bit (the original spills c[2] - s1[2]); every 24-bit '
                                  'run equal except the original\'s extra spill store (fpx count only)',
    '?ImpulseBetween@@YAXPAUCRigidBody@@0MPAM1PAUSColPair@@@Z': 'precision exception at 53-bit (1 ulp of the '
                                  'impulse in some cases); every 24-bit run equal',
    '?ImpulseOnSurface@@YAXPAUCRigidBody@@MPAM1@Z': 'precision exception at 53-bit (the friction limit\'s '
                                  'register / memory choice, 1 ulp in one run); every 24-bit run equal',
    '?RayCollide@SH3ColManager@@UAEPAUSRayHit@@PAM0MPAX@Z': 'precision exception at 53-bit (two runs of the '
                                  'swept-sphere hit path); every 24-bit run equal',
    '?CollidePair@@YA_NPAVColisionableObject@@0PAUSColPair@@@Z': 'precision exception at 53-bit (the contact '
                                  'normal from the x87 copy of hit->m_vPointB); every 24-bit run equal',
    '?CreateObject@?$TColCreator@VCAmmoDamageMessage@@$0FA@@@UAEPAVIBaseObject@MsgNet@@XZ':
        'review: the call-trace difference is a naming artefact; the original calls 0x10016d50, which the '
        'reports name CObjectDestroyedMessage\'s ctor, but its vftable has GetType<0x50> (the ammo message): '
        'the same 0x44-byte allocation and constructor',
    '??_E?$TColMessage@$0EO@@@W3AEPAXI@Z': 'review: the adjustor thunk (sub ecx, 4; jmp) jumps to an ICF-folded '
        'deleting destructor in both images (the original\'s fold is named ??_GCAmmoDamageMessage, ours '
        '??_E TColMessage<0x4E>); the folded bodies are the same code (dtor, `flags & 1`, EngFree), their dtors '
        'differ only in the vftable values stored into the object being freed',
    '?Serialize@CSaveDamageMessage@@UAEXPAUCMsgStream@MsgNet@@@Z': 'P7 fix (SZonesV view offset: m_pStates is '
        '+0x38, ours read +0x34); the failing runs fault / time out alike on both sides (continuation indices '
        'beyond the generated zone arrays: they test nothing)',
}


_NAMES = None


def full_name(short):
    """the log prints the first 55 characters of a symbol: the full name from cases.py"""
    global _NAMES
    if _NAMES is None:
        sys.path.insert(0, HERE)
        import cases
        _NAMES = sorted(cases.CASES)
    if short in _NAMES:
        return short
    hits = [n for n in _NAMES if n.startswith(short)]
    return hits[0] if len(hits) == 1 else short


def parse(path):
    res = collections.defaultdict(lambda: collections.Counter())
    for line in open(path, encoding='utf-8', errors='replace'):
        m = re.match(r'(PASS|FAIL) (\S+)\s+run (\d+) fpcw (0x0[27]7f): (.*)', line)
        if not m:
            continue
        st, func, k, fp, rest = m.groups()
        func = full_name(func)
        kind = st
        if st == 'PASS' and 'PASS-SPILL' in rest:
            kind = 'SPILL'
        elif st == 'PASS' and 'expected fault' in rest:
            kind = 'FAULT'
        res[func][(kind, fp)] += 1
    return res


def reports():
    out = {}
    d = os.path.join(ROOT, 'progress', 'sh3collisions', 'silenthunter3', 'src', 'SH3Collisions')
    for t in TUS:
        for f in json.load(open(os.path.join(d, t + '.json')))['functions']:
            out[f['symbol']] = (f['address'], f['status'], t)
    return out


def main(argv):
    res = parse(argv[0])
    rep = reports()
    entries = {}
    today = datetime.date.today().isoformat()
    for func in sorted(res, key=lambda f: rep.get(ALIAS.get(f, f), ('', '', ''))[0]):
        c = res[func]
        sym = ALIAS.get(func, func)
        addr, status, tu = rep.get(sym, ('?', '?', '?'))
        n = sum(c.values())
        fails = sum(v for (k, fp), v in c.items() if k == 'FAIL')
        f24 = sum(v for (k, fp), v in c.items() if k == 'FAIL' and fp == '0x007f')
        spill = sum(v for (k, fp), v in c.items() if k == 'SPILL')
        flt = sum(v for (k, fp), v in c.items() if k == 'FAULT')
        print('%-9s %-6s %-14s %-70s runs %3d  fail %2d (24-bit %2d)  spill %2d  fault-alike %d' % (
            addr, status, tu, sym[:70], n, fails, f24, spill, flt))
        if status == 'MATCH':
            continue
        ok = fails == 0 or sym in REVIEWED or func in REVIEWED
        if ok:
            fp_runs = sum(v for (k, fp), v in c.items() if fp == '0x007f')
            ev = ['P7 emucheck %s: %d runs of re/experiments/p7col/cases.py (hand-made objects / generated inputs, '
                  'reads compared, call args sized, x87 value multiset (fpx), NULL page faulting; %d at 24-bit '
                  'precision 0x007f besides 0x027f), %d pass, %d pass after an fpx-only extra-store difference '
                  '(PASS-SPILL, reviewed), %d fault alike as expected (original bugs), %d fail%s; build '
                  'build_dll.py sh3collisions; docs/dll-rebuild/P7.md' % (
                      today, n, fp_runs, n - fails - spill - flt, spill, flt, fails,
                      (' (%s)' % (REVIEWED.get(sym) or REVIEWED.get(func))) if fails else '')]
            if func in ALIAS:
                ev.append('P7 binding: the reports bind GetID<0x4A> to 0x10015e20 (an sh3match misbind of the '
                          'annotation list); 0x10015e20 is CColMsgStream::SerializeShort, compared with ours '
                          '(emucheck name p7_SerializeShort)')
            entries[addr] = {'symbol': sym, 'evidence': ev}
    if '--entries' in argv:
        out = argv[argv.index('--entries') + 1]
        with open(out, 'w', newline='\n') as f:
            json.dump(entries, f, indent=1, sort_keys=True)
        print('%d entries -> %s' % (len(entries), out))


if __name__ == '__main__':
    main(sys.argv[1:])
