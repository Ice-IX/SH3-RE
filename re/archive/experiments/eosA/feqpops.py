r"""feqpops.py [--out OUT] [--cc CCDIR] [--json F]: the FUNC-EQ records whose emucheck evidence had to stub a
callee with an INFERRED pop count, and what re-checks them.

emucheck's stubs pop (re/tools/emucheck.py stub_for): an in-image callee its own side's `ret n` (real, each side its
own); an import of another game DLL the `ret n` of OUR build of that DLL on BOTH sides (--dlls); an SDK import the
decorated name / SDK import library; an INDIRECT call (vtable, function pointer, register) 0 unless the harness
named it (--pop, --vtmem / real vftables, --com).  So the inferred pops are (a) every indirect call and (b) every
call into another game DLL.  For each FUNC-EQ record this lists its indirect call sites (ours / original) and its
game-DLL import calls, and whether its evidence line says the harness supplied real pops for indirect calls
(hand-made / real vftables, --vtmem, --com, --pop, "pops").  The re-checks are callargs.py's: (a) the argument
bytes of every indirect site compared with the original's paired site (FUNC-EQ), (b) every export's `ret n`,
original against ours (EXPORTS line)."""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402
from eoscommon import C  # noqa: E402
import progress  # noqa: E402

GAME_DLLS = {EC.dll_recipes.RECIPES[k]['dll'].lower() for k in EC.KEYS}
REAL_POPS = re.compile(r'vftable|vtmem|--com|--pop|pops|COM object|fake table|kobj|real vft', re.I)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=EC.OUT_DEFAULT)
    ap.add_argument('--cc', default=EC.CC_DEFAULT)
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    rows = []
    tot = collections.Counter()
    for key in EC.KEYS:
        feq = progress.func_eq_entries(EC.dll_recipes.RECIPES[key]['image'])
        if not feq:
            continue
        tmp = EC.Tmp()
        try:
            ck = EC.open_checker(key, a.out, tmp)
            pairs = {ova: (nva, st) for ova, nva, sym, st, mode in EC.cc_pairs(key, a.cc)}
            for addr, e in sorted(feq.items()):
                ova = int(addr, 16)
                if ova not in pairs:
                    continue
                nva, st = pairs[ova]
                if st != 'FUNC-EQ':
                    continue
                so, sn = EC.orig_extent(ck, ova, st), C.code_extent(ck.N, nva)
                cnt = {}
                for label, side, va, n in (('o', ck.O, ova, so), ('n', ck.N, nva, sn)):
                    sites = EC.call_sites(side, EC.disasm(side, va, n), va, n, lambda i: None)
                    ind = sum(1 for s in sites if s['kind'] in ('vt', 'mem', 'reg'))
                    gimp = sum(1 for s in sites if s['kind'] == 'imp' and s['tgt'].split('!')[0].lower() in GAME_DLLS)
                    cnt[label] = (ind, gimp)
                ev = ' '.join(e.get('evidence') or [])
                real = bool(REAL_POPS.search(ev))
                tot['records'] += 1
                if cnt['o'][0] or cnt['n'][0]:
                    tot['with indirect'] += 1
                    tot['with indirect, evidence names real pops' if real else
                        'with indirect, evidence names no pop source'] += 1
                if cnt['o'][1] or cnt['n'][1]:
                    tot['with game-DLL imports'] += 1
                rows.append({'image': key, 'address': addr, 'symbol': e.get('symbol'), 'indirect_o': cnt['o'][0],
                             'indirect_n': cnt['n'][0], 'gameimp_o': cnt['o'][1], 'gameimp_n': cnt['n'][1],
                             'evidence_real_pops': real})
        finally:
            tmp.close()
    for r in rows:
        if r['indirect_o'] or r['indirect_n']:
            print('%-15s %s indirect %2d/%2d game-DLL imports %2d/%2d %s %s' % (
                r['image'], r['address'], r['indirect_o'], r['indirect_n'], r['gameimp_o'], r['gameimp_n'],
                'real-pops' if r['evidence_real_pops'] else 'INFERRED', (r['symbol'] or '')[:70]))
    for k, v in sorted(tot.items()):
        print('TOTAL %s: %d' % (k, v))
    if a.json:
        json.dump({'rows': rows, 'totals': tot}, open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
