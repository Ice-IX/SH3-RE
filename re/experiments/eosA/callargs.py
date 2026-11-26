r"""callargs.py [--out OUT] [--cc CCDIR] [--only K1,K2] [--json F] [-v]: the call-argument audit of every image
(end of stage 1, eosA; generalises p10sim/callargs.py, which compared one package's indirect calls).

OUT is a build_all_dlls.py output (default E:\SH3\build\eosA\out); CCDIR holds callcheck.py --json results of
that build per image (<key>.json: the function pairs callcheck decided, by annotation / FUNC-EQ record / export).

Checks, per image:
 1. CONTRACT of every pair (MATCH, FUNC-EQ, unannotated exports): the callee side of the call ABI. The set of
    `ret n` immediates (callee-popped argument bytes; 0 = cdecl) and the registers read before written (an
    LTCG / fastcall / thiscall register argument) must be the same on both sides.  A FUNC-EQ function whose
    `ret n` differs from the original's pops a different number of bytes for every caller (direct, vtable,
    other images).
 2. EXPORTS of the game images (every export of every image, original against ours by name): their `ret n`.
    These are the callee pops another image's call through its import sees; emucheck takes them from OUR builds
    for both sides (--dlls), so a difference here was invisible to every emucheck record.
 3. CALL SITES of every FUNC-EQ function (and MATCH ones as a self-test: identical by construction): each call
    (direct, import, vtable `call [reg+disp]`, other indirect) with its argument bytes: the callee's `ret n`
    when it pops (exact), else the caller's cleanup right after (`add esp, n` / `pop ecx`), else the bytes
    pushed since the previous call (nested calls: a callee-pop call consumes only its own pops of the pending
    pushes).  The sites are grouped by target - direct targets paired by the annotation pins or by callcheck's
    whole-function walk, imports by name, vtable calls by slot displacement - and the argument multisets
    compared; also whether ecx / edx were loaded before an indirect call (thiscall / fastcall `this`).
    Import pops on each side come from that side's DLL (check 2) or the SDK import libraries (emucheck).
Prints FLAG lines (a difference to triage), NOTE lines with -v (one-sided calls: inlining) and a summary per
image.  A static aid: the triage reads both sides' code at each flagged site.
"""
import argparse
import collections
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402
from eoscommon import C, check_dll, dll_recipes  # noqa: E402
import emucheck as E  # noqa: E402

DLL_KEY = {dll_recipes.RECIPES[k]['dll'].lower(): k for k in EC.KEYS}


def raw_rets(pe, va, limit=0x3000):
    """`ret n` immediates from va up to the first int3 padding run (an export without our map's extent)"""
    code = pe.read(va, limit) or b''
    out = set()
    for ins in EC.MDD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        if ins.mnemonic == 'ret':
            out.add(int(ins.op_str, 0) if ins.op_str else 0)
    return sorted(out)


class Exports:
    """the `ret n` sets of every export of every image, original and ours"""

    def __init__(self, out, tmp):
        self.t = {}             # (dll lower, export name lower) -> (orig rets, our rets, orig va, our va)
        self.flags = []
        for k in EC.KEYS:
            rec = dll_recipes.RECIPES[k]
            ck = EC.open_checker(k, out, tmp)
            po, pn = ck.O.pe, ck.N.pe
            xo, xn = EC.extent_fn(ck, ck.O), EC.extent_fn(ck, ck.N)
            for name, (o, va) in po.exports.items():
                if not po.is_code(va):
                    continue
                ro = EC.callee_rets(ck.O, va, xo)
                e = pn.exports.get(name)
                rn = EC.callee_rets(ck.N, e[1], xn) if e and pn.is_code(e[1]) else None
                self.t[(rec['dll'].lower(), name.lower())] = (ro, rn, va, e[1] if e else None)
                if rn is not None and ro != rn:
                    self.flags.append((k, name, ro, rn, va, e[1]))

    def pop(self, side_is_orig, imp):
        dll, _, name = imp.partition('!')
        e = self.t.get((dll.lower(), name.lower()))
        if e is not None:
            r = e[0] if side_is_orig else e[1]
            return max(r) if r else None
        if dll.lower() in DLL_KEY:
            return None
        p = E.import_pop(imp)
        return p


def target_key(ck, side, t, other_targets, ova, nva, so, sn):
    if side == 'o':
        return ('fn', t)
    for nm in ck.N.pe.names.get(t, ()):
        if nm in ck.pin and ck.N.by_name.get(nm) == t:
            return ('fn', ck.pin[nm])
    rv = [vo for vo, r in ck.reviewed.items() if r.get('ours') in ck.N.pe.names.get(t, ())]
    if rv:
        return ('fn', rv[0])
    for vo in other_targets:
        try:
            r = ck.resolve(vo, t, ova, nva, so, sn)
        except Exception:       # noqa: BLE001 (a decoding corner of the walk: unpaired)
            continue
        if r[0] == 'OK':
            return ('fn', vo)
    return ('ours', t)


def group(ck, sites, side, ova, nva, so, sn, orig_direct):
    g = collections.defaultdict(list)
    for s in sites:
        if s['kind'] == 'direct':
            key = target_key(ck, side, s['tgt'], orig_direct, ova, nva, so, sn)
            if side == 'o':
                im = ck.O.imp(s['tgt'])
            else:
                im = ck.N.imp(s['tgt'])
            if im:
                key = ('imp', im)
        elif s['kind'] == 'imp':
            key = ('imp', s['tgt'].lower())
        elif s['kind'] == 'vt':
            key = ('vt', s['tgt'])
        else:
            key = (s['kind'],)
        v = EC.args_of(s)
        if s['kind'] == 'vt':
            g[key + ('ecx',)].append((s['this'], s['off']))
        if v is not None:
            g[key].append((v, s['off']))
        if s['kind'] == 'direct' and side == 'n':
            g.setdefault(('_ours',) + key, set()).add(s['tgt'])
    return g


def taken(side):
    """code addresses a relocated dword points to (vftable slots, function pointers) and exports: the
    functions whose calling convention LTCG must keep standard"""
    s = side.__dict__.get('_taken')
    if s is None:
        s = {side.pe.u32(r) for r in side.pe.relocs}
        s |= {va for o, va in side.pe.exports.values()}
        side._taken = s
    return s


def ltcg_internal(ck, vo, vns):
    """a direct callee pair both of whose sides LTCG may give a custom convention (an /LTCG image, the
    function's address never taken on either side)"""
    if not dll_recipes.RECIPES[ck.key].get('gl_tus'):
        return False
    return vo not in taken(ck.O) and all(v not in taken(ck.N) for v in vns)


def kname(ck, key):
    if key[0] == 'fn':
        return ck.oname(key[1])
    if key[0] == 'ours':
        return 'ours-only %s' % ck.nname(key[1])
    if key[0] == 'vt':
        return 'vtable slot +%#x' % key[1]
    return ' '.join(str(x) for x in key)


def check_image(key, out, ccdir, exps, verbose):
    tmp = EC.Tmp()
    res = {'image': key, 'pairs': 0, 'contract': [], 'sites': [], 'site_counts': collections.Counter(),
           'notes': 0, 'match_selftest': 0}
    try:
        ck = EC.open_checker(key, out, tmp)
        xo, xn = EC.extent_fn(ck, ck.O), EC.extent_fn(ck, ck.N)
        for ova, nva, sym, st, mode in EC.cc_pairs(key, ccdir):
            res['pairs'] += 1
            so = EC.orig_extent(ck, ova, st)
            sn = C.code_extent(ck.N, nva)
            io, inn = EC.disasm(ck.O, ova, so), EC.disasm(ck.N, nva, sn)
            if st == 'MATCH':
                inn = EC.disasm(ck.N, nva, so)
            # the rets inside the extents (a function ending in a tail jmp has none: its callee's ret counts,
            # and that callee is a pair of its own or an import)
            ro, rn = EC.rets(io), EC.rets(inn)
            for lst, ins, side, ex in ((ro, io, ck.O, xo), (rn, inn, ck.N, xn)):
                if not lst and ins and ins[-1].mnemonic == 'jmp' and ins[-1].op_str.startswith('0x'):
                    lst += EC.callee_rets(side, int(ins[-1].op_str, 16), ex)     # a tail call
            go, gn = EC.reg_inputs(io), EC.reg_inputs(inn)
            internal = ltcg_internal(ck, ova, [nva])
            if ro != rn:
                res['contract'].append(('LTCG-INTERNAL RET' if internal else 'RET', '%08x' % ova, '%08x' % nva,
                                        sym, st, ro, rn))
            if go != gn:
                res['contract'].append(('LTCG-INTERNAL REGIN' if internal else 'REGIN', '%08x' % ova,
                                        '%08x' % nva, sym, st, go, gn))
            sto = EC.call_sites(ck.O, io, ova, so, lambda i: exps.pop(True, i), xo)
            stn = EC.call_sites(ck.N, inn, nva, sn, lambda i: exps.pop(False, i), xn)
            for s in sto:
                res['site_counts'][('o', s['kind'])] += 1
            for s in stn:
                res['site_counts'][('n', s['kind'])] += 1
            if st == 'MATCH':
                a = [(s['kind'], s['off'], EC.args_of(s)) for s in sto]
                b = [(s['kind'], s['off'], EC.args_of(s)) for s in stn]
                if a != b:
                    res['match_selftest'] += 1
                    res['sites'].append(('MATCH-SELFTEST', '%08x' % ova, '%08x' % nva, sym, st, str(a[:6]),
                                         str(b[:6])))
                continue
            od = sorted({s['tgt'] for s in sto if s['kind'] == 'direct'})
            gro = group(ck, sto, 'o', ova, nva, so, sn, od)
            grn = group(ck, stn, 'n', ova, nva, so, sn, od)
            for k in sorted(set(gro) | set(grn), key=str):
                if k[0] == '_ours':
                    continue
                a, b = gro.get(k, []), grn.get(k, [])
                va, vb = sorted(x[0] for x in a), sorted(x[0] for x in b)
                if va == vb:
                    continue
                if not a or not b:
                    res['notes'] += 1
                    if verbose:
                        res['sites'].append(('NOTE-ONESIDED', '%08x' % ova, '%08x' % nva, sym, st, kname(ck, k),
                                             'orig %s / ours %s' % (a, b)))
                    continue
                kind = 'FLAG' if (len(a) == len(b) or set(va) != set(vb)) else 'NOTE-COUNT'
                if kind == 'FLAG' and k[-1] == 'ecx':
                    kind = 'ECX'
                if kind == 'FLAG' and k[0] == 'fn' and ltcg_internal(ck, k[1], grn.get(('_ours',) + k, ())):
                    kind = 'LTCG-INTERNAL'
                if kind == 'NOTE-COUNT':
                    res['notes'] += 1
                    if not verbose:
                        continue
                res['sites'].append((kind, '%08x' % ova, '%08x' % nva, sym, st, kname(ck, k),
                                     'orig %s / ours %s' % (
                                         ['%s@+%#x' % (v, o) for v, o in sorted(a, key=lambda x: x[1])],
                                         ['%s@+%#x' % (v, o) for v, o in sorted(b, key=lambda x: x[1])])))
    finally:
        tmp.close()
    return res


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=EC.OUT_DEFAULT)
    ap.add_argument('--cc', default=EC.CC_DEFAULT)
    ap.add_argument('--only', default='')
    ap.add_argument('--json')
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args(argv)
    E.DLL_DIRS[:] = [a.out]
    tmp = EC.Tmp()
    try:
        exps = Exports(a.out, tmp)
    finally:
        tmp.close()
    print('EXPORTS: %d code exports compared, %d with a different ret n' % (len(exps.t), len(exps.flags)))
    for k, name, ro, rn, vo, vn in exps.flags:
        print('FLAG EXPORT-RET %s %s orig %08x ret %s / ours %08x ret %s' % (k, name, vo, ro, vn, rn))
    keys = [k for k in a.only.split(',') if k] or EC.KEYS
    allres = []
    for k in keys:
        r = check_image(k, a.out, a.cc, exps, a.v)
        allres.append(r)
        for c in r['contract']:
            print('FLAG %s %s %s/%s %s [%s] orig %s / ours %s' % (c[0], k, c[1], c[2], c[3][:90], c[4], c[5], c[6]))
        for s in r['sites']:
            print('%s %s %s/%s %s [%s] %s: %s' % (s[0], k, s[1], s[2], s[3][:80], s[4], s[5], s[6]))
        sc = r['site_counts']
        print('SUMMARY %s: %d pairs; contract flags %d; call sites orig %d / ours %d (vtable %d / %d); site flags '
              '%d; notes %d; MATCH self-test mismatches %d' % (
                  k, r['pairs'], len(r['contract']), sum(v for (s, _), v in sc.items() if s == 'o'),
                  sum(v for (s, _), v in sc.items() if s == 'n'), sc[('o', 'vt')], sc[('n', 'vt')],
                  sum(1 for s in r['sites'] if s[0] == 'FLAG'), r['notes'], r['match_selftest']))
        sys.stdout.flush()
    if a.json:
        for r in allres:
            r['site_counts'] = {'%s:%s' % k: v for k, v in r['site_counts'].items()}
        json.dump({'exports': exps.flags, 'images': allres}, open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
