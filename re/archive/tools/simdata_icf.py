r"""SimData.dll relink: /OPT:ICF survivors, ours vs the original (docs/simdata.md, link710-icf.md).

  simdata_icf.py [--refresh] [--all] [--set NAME=SIZE[:N]] [--add OBJ:NAME=SIZE[:N]] [--drop NAME]

Builds the linkicf model input from the relinked objects in build\relink\simdata, or in
$SIMDATA_BUILD (a private relink --out dir) when set (code COMDATs
in link order, first definition of each external COMDAT; static functions such as `Ini()` are
per object), marks the /OPT:REF discards from link.log, appends the CRT members' (size,
relocation count) keys of the real link (dumped once with icfcheck.real_icf_array, cached in
simdata_icf_lib.json next to the objects; --refresh re-dumps), runs linkicf.fold and prints
every fold group with the object of its survivor and the object the original keeps (WANT: the
object whose original code range holds the group's address, taken from the original export
table or the sh3match bindings).  Only groups whose survivor object differs are printed unless
--all is given.  The model is first checked against the real link's ICF array and map.

Model edits (what-if; names may be given as a unique substring):
  --set NAME=SIZE[:N]       change a node's size (and relocation count)
  --orig-keys               --set every DIFF function (ORIG_DIFF) to the original's size and
                            relocation count (measured in both images, see func_key)
  --add OBJ:NAME=SIZE[:N]   insert an extra (dead) node at the end of OBJ's COMDATs
  --drop NAME               remove a node
  --void OBJ                the TVector<T *> members OBJ emits are TVector<void *>'s
  --dead NAME               mark a node as discarded by /OPT:REF (e.g. a function the original
                            inlines everywhere)
"""
import argparse
import json
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icfcheck  # noqa: E402
import linkicf  # noqa: E402
import simdata_objsize  # noqa: E402
import simdata_relink  # noqa: E402

BUILD = os.environ.get('SIMDATA_BUILD', r'E:\SH3\build\relink\simdata')   # a private relink --out dir
NAMES = [n for n, _, _ in simdata_objsize.ORIG]
OBJS = [n + '.obj' for n in NAMES]


def obj_of_addr(a):
    for n, lo, hi in simdata_objsize.ORIG:
        if lo <= a < hi:
            return n
    return '?'


def link_objs():
    """The command-line objects in link order (link.rsp; includes the Placeholder objects)."""
    rsp = os.path.join(BUILD, 'link.rsp')
    if not os.path.exists(rsp):
        return OBJS
    return [os.path.basename(l.strip()) for l in open(rsp) if l.strip().lower().endswith('.obj')]


def model_input():
    """icfcheck.model_input, except that static COMDAT functions are not merged across objects."""
    log = open(os.path.join(BUILD, 'link.log'), errors='replace').read()
    secs, owner, seen = [], {}, set()
    for obj in link_objs():
        disc = set(re.findall(r'Discarded .*?\((\S+)\) from %s' % re.escape(obj), log))
        from coff import CoffObject
        c = CoffObject.load(os.path.join(BUILD, obj))
        statics = {x.name for x in c.symbols if x.sclass == 3 and x.secnum > 0}
        for s in icfcheck.code_comdats(os.path.join(BUILD, obj)):
            if s['name'] in statics:
                s['name'] = '%s@%s' % (s['name'], obj[:-4])
            if s['name'] in seen:
                continue
            seen.add(s['name'])
            if s['name'] in disc:
                s['removed'] = True
            if s.get('sec', '.text') not in icfcheck.BUCKETS:
                continue
            s['bucket'] = s.get('sec', '.text')
            owner[s['name']] = obj[:-4]
            secs.append(s)
    return secs, owner


def lib_array(refresh=False):
    """Per ICF bucket ('.text', '.text$x'): the library members' (size, relocs) keys."""
    path = os.path.join(BUILD, 'simdata_icf_lib.json')
    secs, _ = model_input()
    if refresh or not os.path.exists(path):
        real = icfcheck.real_icf_array(BUILD)
        real = real + [[]] * (len(icfcheck.BUCKETS) - len(real))
        extra = []
        for b, arr in zip(icfcheck.BUCKETS, real):
            arr = [tuple(x) for x in arr]
            bs = [s for s in secs if s['bucket'] == b]
            mine = [(len(s['data']), len(s['relocs'])) for s in bs]
            if arr[:len(mine)] != mine:
                bad = next((i for i, (x, y) in enumerate(zip(arr, mine)) if x != y), min(len(arr), len(mine)))
                raise SystemExit('model input differs from the link array (%s) at %d' % (b, bad))
            extra.append(arr[len(mine):])
        json.dump(extra, open(path, 'w'))
    return [[tuple(x) for x in ex] for ex in json.load(open(path))]


def find(secs, pat):
    hits = [s for s in secs if s['name'] == pat] or [s for s in secs if pat in s['name']]
    if len(hits) != 1:
        raise SystemExit('%r matches %d nodes' % (pat, len(hits)))
    return hits[0]


def voidname(n):
    """TVector<T *> member name -> the TVector<void *> member's name (copy ctor/operator= excepted)."""
    if not re.match(r'^\?\??[\w$]*@?\?\$TVector@P', n) or 'ABV0' in n:
        return n
    n = re.sub(r'([PQ]A)[VU]\w+@@', r'\1X', n)
    return re.sub(r'([PQ]A)D', r'\1X', n)


def devoid(secs, owner, objs):
    """What-if: the TVector<T *> members of these objects are TVector<void *> members (one COMDAT
    per name: later copies are dropped, the first one stays live if any copy was)."""
    out, seen = [], {s['name']: s for s in secs}
    for s in secs:
        n = s['name']
        nn = voidname(n) if owner.get(n) in objs else n
        if nn != n:
            if nn in seen and seen[nn] is not s:
                if not s.get('removed'):
                    seen[nn].pop('removed', None)
                continue
            s['name'] = nn
            owner[nn] = owner[n]
            seen[nn] = s
        out.append(s)
    return out


def model(sets=(), adds=(), drops=(), refresh=False, deads=(), voids=()):
    """The linkicf model input of the relink with the what-if edits (--set/--add/--drop/--dead/
    --void) applied, plus the CRT keys of the real link."""
    extra = lib_array(refresh)
    secs, owner = model_input()
    if voids:
        secs = devoid(secs, owner, set(voids))
    for pat in drops:
        secs.remove(find(secs, pat))
    for pat in deads:
        find(secs, pat)['removed'] = True
    for spec in sets:
        pat, val = spec.rsplit('=', 1)
        s = find(secs, pat)
        size, _, n = val.partition(':')
        size = int(size, 0)
        s['data'] = (s['data'] + b'\xcc' * size)[:size]
        if n:
            s['relocs'] = [(4 * j, 6, '<set %s %d>' % (s['name'], j)) for j in range(int(n))]
    for spec in adds:
        where, val = spec.split(':', 1)
        name, val = val.rsplit('=', 1)
        size, _, n = val.partition(':')
        size = int(size, 0)
        node = {'name': name, 'data': (name.encode() * size)[:size], 'removed': True, 'bucket': '.text',
                'relocs': [(4 * j, 6, '<add %s %d>' % (name, j)) for j in range(int(n or 0))]}
        idx = max(i for i, s in enumerate(secs) if owner.get(s['name']) == where) + 1
        secs.insert(idx, node)
        owner[name] = where
    k = 0
    for b, ex in zip(icfcheck.BUCKETS, extra):
        for size, nrel in ex:
            k += 1
            secs.append({'name': '<lib %d>' % k, 'data': (k.to_bytes(4, 'little') * size)[:size], 'bucket': b,
                         'relocs': [(4 * j, 6, '<x%d_%d>' % (k, j)) for j in range(nrel)]})
    return secs, owner, linkicf.fold(secs)


def original_addrs():
    """{symbol: original address}: the original export table, then the sh3match bindings."""
    pe = pefile.PE(simdata_relink.ORIG, fast_load=True)
    pe.parse_data_directories(directories=[0])
    out = {}
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        if e.name:
            out[e.name.decode()] = 0x10000000 + e.address
    for a, (sym, st, size, tu) in simdata_relink.annotations().items():
        if sym:
            out.setdefault(sym, a)
    return out


# DIFF functions (sh3match bindings of DIFF functions are unreliable): our decorated name ->
# original address (the annotation in the source)
ORIG_DIFF = {
    '??0CObjDestroyClass@@QAE@XZ': 0x10003770, '??0CObjReach@@QAE@XZ': 0x10003950,
    '??0CObjTonnage@@QAE@XZ': 0x10003b00, '?Load@CWaypointList@@UAEXPAXPAD@Z': 0x10004360,
    '?AddWaypoint@CWaypointList@@QAEPAVCWaypoint@@NNMHPAVCTypeID@@@Z': 0x10004490,
    '??_ECEvent@@UAEPAXI@Z': 0x10004b50, '?Load@CDefaultSideList@@UAEXXZ': 0x10005130,
    '?FilterMissionByDates@CMission@@QAEXJJ@Z': 0x10008280, '?UpdateUnitsConfiguration@CMission@@QAEXXZ': 0x100083c0,
    '??0CMission@@QAE@PAV0@@Z': 0x10008730, '?AddUnitsToGroupFromRandomEntry@CMission@@': 0x1000a1b0,
    '?SaveDestroyedNames@CMission@@QAEXPAVCIniFile@@@Z': 0x1000ac90,
    '?SaveLayer@CMission@@UAEXPAXPADW4EEditedLayer@@@Z': 0x1000b000, '?ComparePlatforms@@YAHPBX0@Z': 0x1000e350,
    '?Load@CPlatform@@UAEXPAXPAD@Z': 0x1000efb0,
    '?LoadPlatforms@CPlatformsLibrary@@AAEXPADPAV?$TVector@PAX@@H@Z': 0x1000f830,
    '??0CRandomUnitGroup@@QAE@PAV0@@Z': 0x10010980, '?Load@CRandomUnitGroup@@UAEXPAXPAD@Z': 0x10010d40,
    '?CompareRosters@@YAHPBX0@Z': 0x10013610, '?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z': 0x10013d80,
    '?MinutesBetweenDates@@YAJJJJJ@Z': 0x10013e90, '?SubstractMinutesFromDateAndTime@@YAXJJJPAJ0@Z': 0x10014000,
    '?MinutesFromStartToSystemTime@@YAXPAU_SYSTEMTIME@@JJJ@Z': 0x10014110, '??0CSimData@@QAE@XZ': 0x10014350,
    '??4CCountry@@QAEAAV0@ABV0@@Z': 0x10015bf0, '??4CMission@@QAEAAV0@ABV0@@Z': 0x100162a0,
    '??0CCountry@@QAE@ABV0@@Z': 0x10016b50, '?ComputeCenterPoint@CUnitGroup@@QAEXAAVCEarthCoords@@AAN@Z': 0x100188e0,
}


def _image_keys(path):
    """{function start: (size, relocation count)} of an image: the extent up to the next annotated
    function minus the int3 padding; relocations = base relocations inside it plus rel32
    call/jmp (e8/e9) to another function start."""
    import capstone
    from image import Image
    img = Image(path)
    pe = pefile.PE(path)
    rel = sorted(img.base + e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3)
    return img, rel, capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def func_key(ctx, start, end, starts):
    """ICF key (size without int3 padding, relocation count) of an image function [start, end)."""
    import bisect
    img, rel, md = ctx
    data = img.read(start, end - start)
    n = len(data)
    while n and data[n - 1] == 0xcc:
        n -= 1
    nrel = bisect.bisect_left(rel, start + n) - bisect.bisect_left(rel, start)
    for i in md.disasm(bytes(data[:n]), start):
        if i.bytes[0] in (0xe8, 0xe9) and len(i.bytes) == 5:
            t = int(i.op_str, 16)
            if t in starts and t != start:
                nrel += 1
    return n, nrel


def orig_keys(secs, owner):
    """Set every DIFF function's model key to the original's (size, relocations), corrected by
    the metric's error on our own copy of the function."""
    starts_o = set(simdata_relink.annotations())
    ann = sorted(starts_o)
    ctx_o = _image_keys(simdata_relink.ORIG)
    ctx_n = _image_keys(simdata_relink.NEW)
    a = icfcheck.mapaddr(os.path.join(BUILD, 'SimData.map'))
    starts_n = sorted(set(a.values()))
    out = []
    for pat, oa in ORIG_DIFF.items():
        hits = [x for x in secs if x['name'].startswith(pat)]
        if len(hits) != 1 or hits[0]['name'] not in a:
            continue
        s = hits[0]
        na = a[s['name']]
        osz, orl = func_key(ctx_o, oa, ann[ann.index(oa) + 1], starts_o)
        nxt = [x for x in starts_n if x > na]
        nsz, nrl = func_key(ctx_n, na, nxt[0] if nxt else na + len(s['data']), set(starts_n))
        size = len(s['data']) + osz - nsz
        nrel = len(s['relocs']) + orl - nrl
        if (size, nrel) != (len(s['data']), len(s['relocs'])):
            out.append('%s=%d:%d' % (s['name'], size, nrel))
    return out


def groups_of(m):
    g = {}
    for k, v in m.items():
        if k != v and not k.startswith('<'):
            g.setdefault(v, []).append(k)
    return g


def report(owner, m, show_all=False):
    """Print each fold group's survivor object against the object the original keeps (WANT)."""
    orig = original_addrs()
    bad = 0
    for v, ks in sorted(groups_of(m).items(), key=lambda kv: (NAMES.index(owner[kv[0]]) if kv[0] in owner else 99)):
        members = [v] + ks
        addrs = sorted({orig[x] for x in members if x in orig})
        want = sorted({obj_of_addr(a) for a in addrs})
        got = owner.get(v, '?')
        ok = got in want if want else None
        bad += ok is False
        if show_all or ok is False:
            print('%-4s survivor %-14s want %-22s %s %s' % ({True: 'ok', False: 'BAD', None: '?'}[ok], got,
                                                         ','.join(want) or '-', v[:70],
                                                         ' '.join('%08x' % a for a in addrs)))
            for k in ks:
                print('        <- %-14s %s' % (owner.get(k, '?'), k[:80]))
    return bad


def check():
    """Does the unedited model reproduce our link (survivor address of every folded name)?"""
    secs, owner, m = model()
    a = icfcheck.mapaddr(os.path.join(BUILD, 'SimData.map'))
    wrong = [n for n, v in m.items() if not n.startswith('<') and n in a and v in a and a[n] != a[v]]
    return wrong


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--refresh', action='store_true')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--set', action='append', default=[])
    ap.add_argument('--add', action='append', default=[])
    ap.add_argument('--drop', action='append', default=[])
    ap.add_argument('--dead', action='append', default=[])
    ap.add_argument('--void', action='append', default=[])
    ap.add_argument('--orig-keys', action='store_true')
    a = ap.parse_args(argv)
    if a.orig_keys:
        secs, owner = model_input()
        ks = orig_keys(secs, owner)
        print('original keys of the DIFF functions:', ' '.join(k.split('@')[0] + k[k.rindex('='):] for k in ks))
        a.set += ks
    if a.refresh or not (a.set or a.add or a.drop or a.dead or a.void or a.orig_keys):
        lib_array(a.refresh)
        wrong = check()
        print('model vs our link: %s' % ('reproduced' if not wrong else '%d names differ: %s' % (len(wrong), wrong[:5])))
    secs, owner, m = model(a.set, a.add, a.drop, deads=a.dead, voids=a.void)
    bad = report(owner, m, a.all)
    print('%d groups with the wrong survivor object' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
