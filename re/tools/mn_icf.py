r"""MessageNet.dll relink: /OPT:ICF fold groups of our link, with the object whose copy the
original keeps (docs/messagenet.md, "ICF").

  mn_icf.py [build dir] [--refresh] [--all]
  mn_icf.py [build dir] --check      model vs the real link's map (fold groups and positions)

Without a build dir a fresh private relink is made (freshbuild; $MN_ICF_BUILD names an
existing one instead).  The original is E:\SH3\GWX\MessageNet.dll (read only).

Model: icfcheck.model_input of the relinked objects (link order from link.rsp, /OPT:REF
discards from link.log) plus the CRT keys of the real link (icfcheck.real_icf_array, cached as
mn_icf_lib.json in the build dir; --refresh re-dumps).  For every fold group with a live
member, the survivor's object is compared with WANT: where the original image holds that code
(the survivor's bytes searched in the original .text with relocated fields masked, restricted
to the objects of the group's members).  API: model(build), groups(...), bad(build).
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icfcheck  # noqa: E402
import linkicf  # noqa: E402

import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('messagenet', 'MN_ICF_BUILD')   # a fresh private relink unless $MN_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\messagenet)
ORIG = r'E:\SH3\GWX\MessageNet.dll'
RANGES = [('MessageNet', 0x10001000, 0x100016b0), ('IDManager', 0x100016b0, 0x10002cc0),
          ('Message', 0x10002cc0, 0x10005940), ('DefaultIDManager', 0x10005940, 0x10005ac0),
          ('StdAfx', 0x10005ac0, 0x10005d10)]


def objs(build):
    rsp = open(os.path.join(build, 'link.rsp')).read().splitlines()
    return [os.path.basename(l) for l in rsp if l.lower().endswith('.obj')]


def lib_array(build, refresh=False):
    """The CRT/library part of the real link's ICF arrays (the keys after our own COMDATs, per
    bucket), dumped once with icfcheck.real_icf_array and cached in <build>/mn_icf_lib.json."""
    path = os.path.join(build, 'mn_icf_lib.json')
    if refresh or not os.path.exists(path):
        real = icfcheck.real_icf_array(build)
        secs = icfcheck.model_input(build, objs(build), [])
        extra = []
        for b in icfcheck.BUCKETS:
            mine = [(len(x['data']), len(x['relocs'])) for x in secs if x['bucket'] == b]
            # with /OPT:ICF link also sorts read-only data arrays: pick the code array by its prefix
            arr = [a for a in real if a[:len(mine)] == mine]
            if not arr:
                raise SystemExit('no link ICF array matches our %s COMDATs' % b)
            extra.append(arr[0][len(mine):])
        json.dump(extra, open(path, 'w'))
    return [[tuple(x) for x in ex] for ex in json.load(open(path))]


def model(build=BUILD, refresh=False, extra=None):
    ob = objs(build)
    secs = icfcheck.model_input(build, ob, extra if extra is not None else lib_array(build, refresh))
    aux = icfcheck.aux_sections(build, ob)
    owner = {}
    for o in ob:
        for s in icfcheck.code_comdats(os.path.join(build, o)):
            owner.setdefault(s['name'], o[:-4])
    return secs, owner, aux


_text = None


def orig_text():
    global _text
    if _text is None:
        import pefile
        pe = pefile.PE(ORIG)
        m = pe.get_memory_mapped_image()
        _text = bytes(m[0x1000:0x7000])
    return _text


def where_in_orig(sec):
    """Original addresses (16-aligned) where the COMDAT's bytes occur, relocated fields masked."""
    data = bytearray(sec['data'])
    mask = [True] * len(data)
    for off, typ, _ in sec['relocs']:
        for k in range(off, min(off + 4, len(data))):
            mask[k] = False
    t = orig_text()
    # anchor: longest unmasked run
    best, cur, start = (0, 0), 0, 0
    for i, ok in enumerate(mask + [False]):
        if ok:
            if cur == 0:
                start = i
            cur += 1
            if cur > best[1]:
                best = (start, cur)
        else:
            cur = 0
    s0, ln = best
    if ln < 2:
        return []
    out = []
    pat = bytes(data[s0:s0 + ln])
    i = t.find(pat)
    while i >= 0:
        base = i - s0
        if base >= 0 and base % 16 == 0 and all(not mask[k] or t[base + k] == data[k] for k in range(len(data))):
            out.append(0x10001000 + base)
        i = t.find(pat, i + 1)
    return out


def obj_of(a):
    for n, lo, hi in RANGES:
        if lo <= a < hi:
            return n
    return '?'


def groups(secs, owner, aux):
    """Fold groups of the model with a live member: [(survivor, its object, wanted objects, members)]."""
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    byname = {s['name']: s for s in secs}
    g = {}
    for k, v in m.items():
        if not k.startswith('<'):
            g.setdefault(v, []).append(k)
    out = []
    for v, ks in g.items():
        mem = [x for x in ks]
        if len(mem) < 2 or v.startswith('<'):
            continue
        live = [x for x in mem if not byname.get(x, {}).get('removed')]
        if not live:
            continue
        objsof = {owner.get(x, '?') for x in mem}
        hits = [obj_of(a) for a in where_in_orig(byname[v])]
        want = sorted({h for h in hits if h in objsof}) or sorted(set(hits))
        out.append((v, owner.get(v, '?'), want, mem))
    return out


_wcache = {}


def _where(sec):
    k = (sec['name'], sec['data'], tuple(sec['relocs']))
    if k not in _wcache:
        _wcache[k] = where_in_orig(sec)
    return _wcache[k]


def placed(secs, m, rep):
    """Layout check of the survivor `rep`: its code's original address lies between the
    original addresses of the nearest kept neighbours (in link order) that are found in the
    original.  True/False, or None when it cannot be decided."""
    kept = [s for s in secs if s.get('bucket') == '.text' and not s['name'].startswith('<')
            and not s.get('removed') and m.get(s['name'], s['name']) == s['name']]
    idx = [i for i, s in enumerate(kept) if s['name'] == rep]
    if not idx:
        return None
    i = idx[0]
    xs = _where(kept[i])
    if not xs:
        return None
    lo = hi = None
    for j in range(i - 1, -1, -1):
        w = _where(kept[j])
        if w:
            lo = w
            break
    for j in range(i + 1, len(kept)):
        w = _where(kept[j])
        if w:
            hi = w
            break
    return any((lo is None or any(p < x for p in lo)) and (hi is None or any(x < q for q in hi)) for x in xs)


def bad(build=BUILD, quiet=True, show_all=False, secs=None, owner=None, aux=None):
    """Number of fold groups whose survivor fails the placed() layout check (printed unless quiet)."""
    if secs is None:
        secs, owner, aux = model(build)
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    n = 0
    for v, got, want, mem in groups(secs, owner, aux):
        ok = placed(secs, m, v)
        n += ok is False
        if not quiet and (show_all or ok is not True):
            print('%-4s survivor %-16s want %-24s %s' % ({True: 'ok', False: 'BAD', None: '?'}[ok], got,
                                                       ','.join(want), v[:70]))
            for k in mem:
                if k != v:
                    print('        <- %-16s %s' % (owner.get(k, '?'), k[:80]))
    return n


def check(build=BUILD):
    """Model vs the real link's map (icfcheck.check with the bucket-matched library keys)."""
    secs, owner, aux = model(build)
    m = linkicf.fold(secs, aux=aux)
    a = icfcheck.mapaddr(os.path.join(build, 'MessageNet.map'))
    names = [s['name'] for s in secs if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    removed = {s['name'] for s in secs if s.get('removed')}
    live = [n for n in names if n in a and m[n] == n and n not in removed]
    bad = []
    for n in names:
        if n not in a:
            continue
        sv = m[n]
        if a[n] != a.get(sv):
            bad.append((n, 'group', sv))
            continue
        i = names.index(sv)
        prev = [x for x in names[:i] if x in live and a[x] != a[sv]]
        nxt = [x for x in names[i + 1:] if x in live and a[x] != a[sv]]
        if (prev and a[prev[-1]] > a[sv]) or (nxt and a[nxt[0]] < a[sv]):
            bad.append((n, 'position', sv))
    return bad


if __name__ == '__main__':
    a = sys.argv[1:]
    if '--check' in a:
        b = check(a[0] if a and not a[0].startswith('--') else BUILD)
        for x in b:
            print('MISMATCH', x[1], x[0][:80], '->', x[2][:60])
        print('%d mismatches' % len(b))
        sys.exit(0)
    build = a[0] if a and not a[0].startswith('--') else BUILD
    if '--refresh' in a:
        lib_array(build, True)
    print('%d groups with the wrong survivor' % bad(build, quiet=False, show_all='--all' in a))


def real_report(build=BUILD, quiet=False):
    """The real link's fold groups (map symbols sharing an address) with the same layout check
    as placed(): True when the group's code lies, in the original, between the original
    addresses of its kept neighbours."""
    a = icfcheck.mapaddr(os.path.join(build, 'MessageNet.map'))
    secs = {}
    owner = {}
    for o in objs(build):
        for s in icfcheck.code_comdats(os.path.join(build, o)):
            secs.setdefault(s['name'], s)
            owner.setdefault(s['name'], o[:-4])
    byaddr = {}
    for n, v in a.items():
        if n in secs:
            byaddr.setdefault(v, []).append(n)
    addrs = sorted(byaddr)
    nbad = 0
    for i, v in enumerate(addrs):
        names = byaddr[v]
        if len(names) < 2:
            continue
        xs = _where(secs[names[0]])
        lo = hi = None
        for j in range(i - 1, -1, -1):
            w = _where(secs[byaddr[addrs[j]][0]])
            if w:
                lo = w
                break
        for j in range(i + 1, len(addrs)):
            w = _where(secs[byaddr[addrs[j]][0]])
            if w:
                hi = w
                break
        ok = any((lo is None or any(p < x for p in lo)) and (hi is None or any(x < q for q in hi)) for x in xs) if xs else None
        nbad += ok is False
        if not quiet:
            print('%-4s %08x orig %-24s %s' % ({True: 'ok', False: 'BAD', None: '?'}[ok], v,
                                              ','.join('%x' % x for x in xs[:3]), ' '.join('%s:%s' % (owner[n][:4], n[:40]) for n in names[:4])))
    return nbad
