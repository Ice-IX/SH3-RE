"""icf_steer.py BUILD - --nodes K --hosts BLOB1,BLOB2,.. [--maxsize 120] [--evals N] [--seed S] [--seeds K]
   icf_steer.py BUILD - --targeted MAXNODES --hosts BLOB1,BLOB2,.. [--evals N] [--seed S] [--start NODES.json]
                (fableL24: the search for member sets with many fold groups; see search_targeted)
   icf_steer.py BUILD --fingerprint
   icf_steer.py BUILD MEMBER[,MEMBER..] [--ranges ORIG.json] [--evals N] [--seed S] [--seeds K] [--explain]
                [--apply TUS_DIR]

link 7.10's ICF survivors of a sh3.exe hybrid relink, steered (docs/icf-rule.md; fableL23).

Form 1 generates the layout's FITTED link device FITTED_ICF_NODES (layouts/sh3exe.py): K dead nodes (host blob,
size, relocation count) in front of the hosts' own COMDATs, searched in the model until every fold group has
sh3.exe's survivor.  BUILD: `run_members_frozen.py BUILD <extra members or -> SH3_FITTED_ICF=0` (the member set
to fit, linked WITHOUT nodes).  The printed list goes into the layout; relink; then form 2 on the relink's
directory gives the array fingerprint the layout records (FITTED_ICF_ARRAY; tests/test_relink_sh3exe.py
test_fitted_icf_nodes_match_the_array compares).  Re-search whenever that test fails and the survivors test
(test_icf_survivors_with_fitted_nodes) fails with it.

Form 3 steers by the order of DISCARDED code COMDATs inside the listed members' objects instead (a study mode:
wired into no layout).

The rule it rests on (docs/link710-icf.md, docs/icf-rule.md): the survivor of a fold group is its live member
that stands first after link's qsort of the node array by key = (relocation count, size).  The sort sees keys
only, so the order of the discarded nodes of ONE object (sections /OPT:REF drops: they are sorted with the rest
and leave nothing in the image) redraws the survivor of every group of the link.

BUILD is a tools/run_members.py output directory in which MEMBER is linked whole (link.rsp, link.log,
summary.json, the objects).  The tool
  1. rebuilds the link's ICF array in the model (icf_promote.check) and judges the fold groups the way
     run_members.py does (its 13 pinned groups; a new group by its survivor's report address: --ranges gives the
     members' original `.text` ranges, fullarray.py's OUT/orig.json; without it the report's TU span is used);
     the model's verdict is printed beside the link's own (summary.json): they must agree;
  2. --explain: every fold group with its key, survivor, owner and folded copies;
  3. searches: one step takes a discarded node of a listed member out of the member's node list and puts it back
     elsewhere; the step is kept when the number of wrong groups does not rise (--evals steps per seed, --seeds
     seeds starting at --seed).  The nodes the image shows keep their relative order, so no byte of the member's
     code can move.  A function travels with its `.debug$F` record; an order link would refuse (LNK1243: an
     associative section in front of the section it belongs to) is never entered;
  4. --apply TUS_DIR: rewrites the members' compiled objects below TUS_DIR (a COPY of a BUILDTUS_OUT tree) with
     the section headers permuted among their own slots (what tools/permsec.py does for MisNet's thunks), for a
     real relink of the same member set on those objects (run_members_frozen.py).
Writes BUILD/steer.json ({member: node names in the found order}).

Form 3 needs BUILDTUS_OUT (or --apply, which sets it to TUS_DIR).  Relinking stage, generator of a FITTED
link device of layouts/sh3exe.py.
"""
import glob
import json
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icf_promote as I  # noqa: E402
import linkicf  # noqa: E402
from coff import CoffObject  # noqa: E402

# run_members.py's WANT list as (survivor name, owner prefix, tag); keep in step with it
WANT = [('?OnClose@MenuGroup@@UAEXXZ', 'G.Mission_MisNet', 'OnClose'),
        ('$icf_516bd0', '', 'SetFont'), ('$icf_4af2b0', '', 'GetFont'),
        ('$icf_47fab0', '', 'Draw'), ('$icf_476980', '', 'Action'),
        ('$icf_48f060', 'G.SH3_Pages_PageNetClassament', 'Refresh48f'),
        ('$icf_478a60', 'G.SH3_Pages_Page37mmGun', 'Refresh478'),
        ('?Action@CPageNetLogin@@UAEXM@Z', 'G.SH3_Pages_PageNetLogin', 'ActionNL'),
        ('?Refresh@CPageSettingsMenu@@UAEXXZ', 'G.SH3_Pages_PageSettingsMenu', 'RefreshSM'),
        ('$icf_4b7940', 'G.Mission_Logging', 'GetClassID'), ('$icf_456ee0', 'G.SH3_Pages_PageUboat', 'IsKindOf'),
        ('??1CReplayList@@QAE@XZ', 'G.SH3_Pages_PageReplay', 'MUList')]
PROGRESS = os.path.join(os.path.dirname(HERE), 'progress', 'sh3exe')


class Judge:
    """run_members.py's verdict on a set of fold groups, from the model's groups."""

    def __init__(self, ranges_json=None):
        self.rep, self.rep_tu, self.span = {}, {}, {}
        for p in glob.glob(os.path.join(PROGRESS, '**', '*.json'), recursive=True):
            try:
                with open(p) as f:
                    fs = json.load(f).get('functions', [])
            except (ValueError, OSError):
                continue
            tu = os.path.splitext(os.path.basename(p))[0]
            for r in fs:
                if r.get('symbol') and r.get('address'):
                    a = int(r['address'], 16)
                    self.rep.setdefault(r['symbol'], a)
                    self.rep_tu.setdefault(r['symbol'], tu)
                    lo, hi = self.span.get(tu, (a, a))
                    self.span[tu] = (min(lo, a), max(hi, a))
        self.text = None
        if ranges_json:
            with open(ranges_json) as f:
                self.text = {m: v.get('.text', []) for m, v in json.load(f)['ranges'].items()}

    def placed_in_owner(self, name, owner):
        va = self.rep.get(name)
        if va is None and name[:4] in ('??_E', '??_G'):
            va = self.rep.get(('??_G' if name[3] == 'E' else '??_E') + name[4:])
        if va is None:
            return False
        if self.text is not None:
            return any(a <= va < b for a, b in self.text.get(owner, []))
        tu = self.rep_tu.get(name)
        return bool(tu) and owner.endswith('_' + tu) and self.span[tu][0] <= va <= self.span[tu][1]

    def judge(self, groups, owner):
        """groups: {survivor: members incl. the survivor}.  The wrong tags (run_members' `flipped`)."""
        bad = []
        for name, lib, tag in WANT:
            ok = any(r == name and owner.get(r, '').startswith(lib) for r in groups)
            if not ok and name.startswith('$icf_'):
                va = int(name[5:], 16)
                for r in groups:
                    if self.rep.get(r) != va:
                        continue
                    ow, tu = owner.get(r, ''), self.rep_tu.get(r, '?')
                    if (lib and ow.startswith(lib)) or (not lib and ow.endswith('_' + tu)
                                                        and self.span[tu][0] <= va <= self.span[tu][1]):
                        ok = True
                        break
            if not ok:
                bad.append(tag)
        if not any({'__setargv', '__matherr'} <= set(mem) for mem in groups.values()):
            bad.append('merr')
        wn = {n for n, lib, tag in WANT} | {'__setargv', '__matherr'}
        for r, mem in groups.items():
            if r.startswith('$icf_') or any(x in wn for x in mem):
                continue
            if not self.placed_in_owner(r, owner.get(r, '')):
                bad.append('new:' + r)
        return bad


def permute_obj(data, newnum):
    """tools/permsec.permute by section number: {old section number: new}, a permutation of its keys.  Section
    headers move; every symbol's section number and every associative COMDAT's Number follow."""
    data = bytearray(data)
    machine, nsec, ts, symptr, nsym, optsz, flags = struct.unpack_from('<HHIIIHH', data, 0)
    if sorted(newnum) != sorted(newnum.values()):
        raise ValueError('not a permutation')
    hdr = {s: bytes(data[20 + optsz + (s - 1) * 40:20 + optsz + s * 40]) for s in newnum}
    for old, new in newnum.items():
        data[20 + optsz + (new - 1) * 40:20 + optsz + new * 40] = hdr[old]
    i = 0
    while i < nsym:
        o = symptr + i * 18
        value, secnum, type_, sclass, naux = struct.unpack_from('<IhHBB', data, o + 8)
        if secnum in newnum:
            struct.pack_into('<h', data, o + 12, newnum[secnum])
        if sclass == 3 and naux == 1 and value == 0 and secnum > 0:
            number, sel = struct.unpack_from('<HB', data, o + 18 + 12)
            if sel == 5 and number in newnum:
                struct.pack_into('<H', data, o + 18 + 12, newnum[number])
        i += 1 + naux
    return bytes(data)


class Slots:
    """The section slots of one member's code COMDAT nodes in its compiled object, and link's LNK1243 rule."""

    def __init__(self, obj, names):
        self.obj = obj
        c = CoffObject.load(obj)
        num = {}
        for sec in c.sections:
            ext = [x.name for x in c.symbols if x.secnum == sec.index and x.sclass == 2]
            if ext and sec.is_comdat and sec.name == '.text':
                num.setdefault(ext[0], sec.index)
        missing = [n for n in names if n not in num]
        if missing:
            raise SystemExit('icf_steer: %s has no `.text` COMDAT for %s' % (obj, missing[:5]))
        dbg, oth = {}, {}
        for sec in c.sections:
            if sec.is_comdat and sec.comdat_sel == 5:
                if sec.name == '.debug$F' and sec.comdat_assoc not in dbg:
                    dbg[sec.comdat_assoc] = sec.index
                else:
                    oth[sec.comdat_assoc] = min(oth.get(sec.comdat_assoc, 1 << 30), sec.index)
        self.num = {n: num[n] for n in names}
        self.slots = sorted(self.num.values())
        self.dbg = {n: dbg[k] for n, k in self.num.items() if k in dbg}
        self.dslots = sorted(self.dbg.values())
        self.other = {n: oth.get(k, 1 << 30) for n, k in self.num.items()}

    def mapping(self, names):
        """{old section number: new} for the node order `names`, or None when link would refuse the object."""
        newnum = {}
        di = 0
        for k, n in enumerate(names):
            slot = self.slots[k]
            if slot >= self.other[n]:
                return None
            if self.num[n] != slot:
                newnum[self.num[n]] = slot
            if n in self.dbg:
                d = self.dslots[di]
                di += 1
                if d <= slot:
                    return None
                if self.dbg[n] != d:
                    newnum[self.dbg[n]] = d
        return newnum


def member_obj(member):
    """The BUILDTUS_OUT object path of a layout member name (e.g. G.Mission_MisNet)."""
    import buildtus
    root = os.path.join(buildtus.SRC, 'silenthunter3', 'src')
    want = member.split('.', 1)[1]
    for cpp in buildtus.all_tus('sh3exe'):
        if os.path.splitext(os.path.relpath(cpp, root))[0].replace(os.sep, '_').replace('/', '_') == want:
            return buildtus.obj_path(cpp)
    raise SystemExit('icf_steer: no TU for member %s' % member)


def _opt(argv, name, default, conv=int):
    """The value after option `name` in argv, converted, or default."""
    return conv(argv[argv.index(name) + 1]) if name in argv else default


def fingerprint(build):
    """sha256 over the link's `.text` ICF array as the model reads it from BUILD: (owner, relocation count,
    size) of every node in order.  The layout's FITTED_ICF_NODES are valid for exactly one array: the layout
    records this value (FITTED_ICF_ARRAY) and tests/test_relink_sh3exe.py compares."""
    import hashlib
    order, secs, owner, aux, fm, gone, msg = I.check(build)
    h = hashlib.sha256()
    for s in secs:
        h.update(('%s|%d|%d\n' % (owner[s['name']], len(s['relocs']), len(s['data']))).encode('latin1'))
    return h.hexdigest()


def search_nodes(build, hosts, count, evals, seed, seeds, maxsize, ranges=None):
    """The layout's FITTED_ICF_NODES device: `count` dead nodes (host blob, size, relocation count), each
    emitted in front of its host's own COMDATs.  BUILD must be linked WITHOUT fitted nodes
    (SH3_FITTED_ICF=0).  A step redraws one node; it is kept when the number of wrong groups does not rise.
    Returns the node list (hosts in the given order) or None."""
    order, secs, owner, aux, fm, gone, msg = I.check(build)
    J = Judge(ranges)
    bad0 = J.judge(I.groups(fm), owner)
    print('%d nodes in the `.text` array; wrong groups in the model: %s' % (len(secs), bad0))
    tpos = {t: k for k, (_, t) in enumerate(order)}
    first = {}
    for i, s in enumerate(secs):
        first.setdefault(owner[s['name']], i)
    at = {}
    for h in hosts:
        if h not in tpos:
            raise SystemExit('icf_steer: %s is not an object of the link' % h)
        at[h] = first[h] if h in first else next(
            (i for i, s in enumerate(secs) if tpos.get(owner[s['name']], 1 << 30) > tpos[h]), len(secs))

    def node(i, size, nrel):
        return {'name': '$fitted%d' % i, 'data': b'\xfe' * size, 'bucket': '.text', 'removed': True,
                'relocs': [(4 * j, 6, '$fitted%d_t%d' % (i, j)) for j in range(nrel)]}

    def score(keys):
        lst = list(secs)
        ins = {}
        for i, (h, s, r) in enumerate(keys):
            ins.setdefault(at[h], []).append(node(i, s, r))
        for a in sorted(ins, reverse=True):
            lst[a:a] = ins[a]
        return J.judge(I.groups(linkicf.fold(lst, aux=aux)), owner)

    def draw(rnd):
        nrel = rnd.choice([0, 0, 1, 1, 2])
        return (rnd.choice(hosts), rnd.randrange(max(1, 4 * nrel), maxsize + 1), nrel)
    for sd in range(seed, seed + seeds):
        rnd = random.Random(sd)
        keys = [draw(rnd) for _ in range(count)]
        best = score(keys)
        n = 0
        while best and n < evals:
            n += 1
            t = list(keys)
            t[rnd.randrange(count)] = draw(rnd)
            b = score(t)
            if len(b) <= len(best):
                keys, best = t, b
        print('seed %d: after %d evaluations: wrong %s' % (sd, n, best))
        if not best:
            keys.sort(key=lambda k: hosts.index(k[0]))      # the layout emits a host's nodes in list order
            assert not score(keys)
            return keys
    return None


def search_targeted(build, hosts, maxn, evals, seed, ranges=None, start=None):
    """FITTED_ICF_NODES by targeted moves (fableL24; docs/icf-rule.md 5.7).  A dead node whose key changes in
    place leaves every partition of the sort alone whose pivot does not separate its old key from its new one,
    so it redraws the survivors around those two keys only; a node added, removed or moved to another host
    shifts every later index and redraws everything.  A step takes one wrong group (key K) and, mostly, sets a
    node's key to K or a size next to it, or adds such a node; now and then it moves a node to another host,
    removes one or redraws one.  Kept when the number of wrong groups does not rise.  Up to `maxn` nodes.
    Returns (node list in host order, wrong tags)."""
    import time
    order, secs, owner, aux, fm, gone, msg = I.check(build)
    J = Judge(ranges)
    bykey = {s['name']: (len(s['relocs']), len(s['data'])) for s in secs}
    tpos = {t: k for k, (_, t) in enumerate(order)}
    first = {}
    for i, s in enumerate(secs):
        first.setdefault(owner[s['name']], i)
    at = {}
    for h in hosts:
        if h not in tpos:
            raise SystemExit('icf_steer: %s is not an object of the link' % h)
        at[h] = first[h] if h in first else next(
            (i for i, s in enumerate(secs) if tpos.get(owner[s['name']], 1 << 30) > tpos[h]), len(secs))
    want_name = {tag: name for name, lib, tag in WANT}

    def node(i, size, nrel):
        return {'name': '$fitted%d' % i, 'data': b'\xfe' * size, 'bucket': '.text', 'removed': True,
                'relocs': [(4 * j, 6, '$fitted%d_t%d' % (i, j)) for j in range(nrel)]}

    def score(keys):
        lst = list(secs)
        ins = {}
        for i, (h, s, r) in enumerate(keys):
            ins.setdefault(at[h], []).append(node(i, s, r))
        for a in sorted(ins, reverse=True):
            lst[a:a] = ins[a]
        g = I.groups(linkicf.fold(lst, aux=aux))
        return J.judge(g, owner), g

    def key_of(tag, g):
        # (relocation count, size) key of the fold group a wrong-group tag names, None if unknown
        if tag == 'merr':
            return bykey.get('__matherr') or bykey.get('__setargv')
        if tag.startswith('new:'):
            return bykey.get(tag[4:])
        n = want_name.get(tag)
        if n in bykey:
            return bykey[n]
        for r in g:      # the carve's name is gone (its blob is a member now): the group at the carve's address
            if n and n.startswith('$icf_') and J.rep.get(r) == int(n[5:], 16):
                return bykey.get(r)
        return None

    rnd = random.Random(seed)
    keys = [tuple(x) for x in (start or []) if x[0] in at]
    bad, g = score(keys)
    print('%d nodes in the `.text` array, %d fold groups; wrong in the model: %d %s' % (len(secs), len(g), len(bad), bad),
          flush=True)
    t0, n, low = time.time(), 0, len(bad)
    while bad and n < evals:
        n += 1
        k = key_of(rnd.choice(bad), g)
        p = rnd.random()
        t = list(keys)
        if k is None:
            p = 0.95

        def near():
            d = rnd.choice([0, 0, 0, 1, -1, 1, -1, 2, -2, 3, -3])
            return (max(k[1] + d, 4 * k[0], 1), k[0])
        if p < 0.45 and t:                       # local: an existing node to the wrong group's key region
            i = rnd.randrange(len(t))
            t[i] = (t[i][0],) + near()
        elif p < 0.70 and len(t) < maxn:         # a new node at that key
            t.append((rnd.choice(hosts),) + near())
        elif p < 0.80 and t:                     # a node of that region to another host
            c = [i for i, x in enumerate(t) if k and x[2] == k[0] and abs(x[1] - k[1]) <= 3] or list(range(len(t)))
            i = rnd.choice(c)
            t[i] = (rnd.choice(hosts),) + t[i][1:]
        elif p < 0.90 and t:                     # one node less
            del t[rnd.randrange(len(t))]
        else:                                    # global redraw of one node (or a first node)
            nrel = rnd.choice([0, 0, 1, 1, 2])
            x = (rnd.choice(hosts), rnd.randrange(max(1, 4 * nrel), 121), nrel)
            if t:
                t[rnd.randrange(len(t))] = x
            else:
                t.append(x)
        b, g2 = score(t)
        if len(b) <= len(bad):
            keys, bad, g = t, b, g2
            if len(bad) < low:
                low = len(bad)
                print('  evaluation %d (%.0f s): %d wrong, %d nodes  %s' % (n, time.time() - t0, low, len(keys), bad[:8]),
                      flush=True)
    keys.sort(key=lambda x: hosts.index(x[0]))       # the layout emits a host's nodes in list order
    bad, g = score(keys)
    print('after %d evaluations (%.0f s): %d nodes, wrong %s' % (n, time.time() - t0, len(keys), bad))
    return keys, bad


def main(argv):
    """Dispatch the four forms of the module doc."""
    build = os.path.abspath(argv[0])
    if '--fingerprint' in argv:
        print(fingerprint(build))
        return 0
    evals, seed, seeds = _opt(argv, '--evals', 2500), _opt(argv, '--seed', 1), _opt(argv, '--seeds', 1)
    if '--targeted' in argv:
        start = None
        if '--start' in argv:
            with open(_opt(argv, '--start', None, str)) as f:
                start = json.load(f)
        keys, bad = search_targeted(build, _opt(argv, '--hosts', '', str).split(','), _opt(argv, '--targeted', 40),
                                    evals, seed, _opt(argv, '--ranges', None, str), start)
        with open(os.path.join(build, 'steer_partial.json' if bad else 'steer_nodes.json'), 'w') as f:
            json.dump([list(k) for k in keys], f)
        if bad:
            return 1
        print('FITTED_ICF_NODES value: [%s]' % ', '.join('(%r, %d, %d)' % k for k in keys))
        return 0
    if '--nodes' in argv:
        keys = search_nodes(build, _opt(argv, '--hosts', '', str).split(','), _opt(argv, '--nodes', 8), evals, seed,
                            seeds, _opt(argv, '--maxsize', 120), _opt(argv, '--ranges', None, str))
        if keys is None:
            return 1
        print('FITTED_ICF_NODES value: [%s]' % ', '.join('(%r, %d, %d)' % k for k in keys))
        with open(os.path.join(build, 'steer_nodes.json'), 'w') as f:
            json.dump([list(k) for k in keys], f)
        return 0
    members = argv[1].split(',')
    if '--apply' in argv:
        os.environ['BUILDTUS_OUT'] = os.path.abspath(argv[argv.index('--apply') + 1])
    elif not os.environ.get('BUILDTUS_OUT'):
        raise SystemExit('icf_steer: set BUILDTUS_OUT to the object tree BUILD was linked from (or use --apply)')
    order, secs, owner, aux, fm, gone, msg = I.check(build)
    J = Judge(_opt(argv, '--ranges', None, str))
    g0 = I.groups(fm)
    bad0 = J.judge(g0, owner)
    print('%d nodes in the `.text` array; fold groups: model %d, link %d' % (len(secs), len(g0), len(I.real_groups(build))))
    print('wrong groups in the model: %s' % bad0)
    sp = os.path.join(build, 'summary.json')
    if os.path.exists(sp):
        with open(sp) as f:
            print('wrong groups in the link (run_members): %s' % json.load(f)['flipped'])
    if '--explain' in argv:
        by = {s['name']: s for s in secs}
        for r, mem in sorted(g0.items()):
            print('  key (%d relocs, %d bytes): survivor %s [%s]; folded: %s'
                  % (len(by[r]['relocs']), len(by[r]['data']), r, owner.get(r),
                     ', '.join('%s [%s]' % (m, owner.get(m, '?').split('_')[-1]) for m in sorted(mem - {r}))))
    orig = {m: [s for s in secs if owner[s['name']] == m] for m in members}
    print('nodes of the listed members: %d, discarded (movable): %d'
          % (sum(len(v) for v in orig.values()), sum(1 for v in orig.values() for s in v if s.get('removed'))))
    if not bad0:
        return 0
    slots = {m: Slots(member_obj(m), [s['name'] for s in orig[m]]) for m in members}

    def flat(state):
        it = {m: iter(v) for m, v in state.items()}
        return [next(it[owner[s['name']]]) if owner[s['name']] in it else s for s in secs]

    def score(state):
        return J.judge(I.groups(linkicf.fold(flat(state), aux=aux)), owner)
    cur, best = None, bad0
    for sd in range(seed, seed + seeds):
        rnd = random.Random(sd)
        cur, best = {m: list(v) for m, v in orig.items()}, bad0
        n = 0
        while best and n < evals:
            m = rnd.choice(members)
            lst = list(cur[m])
            dd = [k for k, s in enumerate(lst) if s.get('removed')]
            if not dd:
                n += 1
                continue
            k = rnd.choice(dd)
            node = lst.pop(k)
            lst.insert(rnd.randrange(len(lst) + 1), node)
            if slots[m].mapping([s['name'] for s in lst]) is None:
                continue
            n += 1
            trial = dict(cur)
            trial[m] = lst
            b = score(trial)
            if len(b) <= len(best):
                cur, best = trial, b
        print('seed %d: after %d evaluations: wrong %s' % (sd, n, best))
        if not best:
            break
    if best:
        return 1
    for m in members:
        o_names, n_names = [s['name'] for s in orig[m]], [s['name'] for s in cur[m]]
        mp = slots[m].mapping(n_names)
        print('%s: %d of %d node slots hold another node (%d section headers move)'
              % (m, sum(1 for a, b in zip(o_names, n_names) if a != b), len(o_names), len(mp)))
    with open(os.path.join(build, 'steer.json'), 'w') as f:
        json.dump({m: [s['name'] for s in cur[m]] for m in members}, f, indent=0)
    if '--apply' in argv:
        for m in members:
            mp = slots[m].mapping([s['name'] for s in cur[m]])
            with open(slots[m].obj, 'rb') as f:
                data = f.read()
            with open(slots[m].obj, 'wb') as f:
                f.write(permute_obj(data, mp))
            print('wrote %s' % slots[m].obj)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
