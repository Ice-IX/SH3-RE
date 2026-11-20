"""icf_compose.py (docs/sh3exe-link.md "Set promotion"): icf_promote-style ICF model of a SET of promotions, composed from single-candidate links.

model_set(S): base link's array; each m in S replaces its blob by the full object of link r_m, and every
other object gets the COMDAT nodes that link r_m added there (the ICF carves m's promotion makes).
evaluate(S) -> (bad groups, extra code) under the rule: every base group keeps its survivor, every new
group's survivor is the copy at the original address (a `$icf_` carve or a name reported inside its
owner's range), and no live COMDAT of a promoted member survives outside its own range.

Usage: icf_compose.py BASE M1,M2.. [PREFIX]   (BASE and the singles <PREFIX>_<member>, default s1, are
run_members.py directories under ICF_COMPOSE_ROOT); prints the bad groups / extra code and the model groups.
Environment: ICF_COMPOSE_ROOT (default E:\\SH3\\build\\icf_compose); ICF_COMPOSE_OWNER=0 ignores groups that keep
their survivor name but change its owner; sets SH3_FULL_MEMBERS='' and BUILDTUS_OUT=<root>\\tus_layout if unset.
Relinking experiment (set promotion search; also a library for icf_compose_diff.py / icf_compose_search.py)."""
import os, sys, json, re
sys.path.insert(0, r'E:\SH3\re\tools'); sys.path.insert(0, r'E:\SH3\re\layouts')
os.environ.setdefault('SH3_FULL_MEMBERS', '')
# the layout import compiles the full members (_full_data_sizes): keep those objects out of build\tus
os.environ.setdefault('BUILDTUS_OUT', os.path.join(os.environ.get('ICF_COMPOSE_ROOT', r'E:\SH3\build\icf_compose'),
                                                   'tus_layout'))
import icf_promote as I, icfcheck, linkicf
from coff import CoffObject

# directory holding the run directories (run_members.py OUT dirs: <prefix>_<member>, the bases)
ROOT = os.environ.get('ICF_COMPOSE_ROOT', r'E:\SH3\build\icf_compose')
_obj = {}


def vobj(path):
    """(defined external names, sections, .text code COMDATs) of an object, cached; None if missing."""
    if path not in _obj:
        if not path or not os.path.exists(path):
            _obj[path] = None
        else:
            syms = {s.name for s in CoffObject.load(path).symbols if s.sclass == 2 and s.secnum > 0}
            secs = icfcheck.object_sections(path)
            cds = [s for s in secs if s['comdat'] and s['code'] and not s['name'].startswith(path)
                   and s.get('sec', '.text') == '.text']
            _obj[path] = (syms, secs, cds)
    return _obj[path]


_link = {}


def link(build):
    """({tag: object path}, [tags in load order], discarded names) of a relink, cached."""
    if build not in _link:
        order = I.load_order(build)
        _link[build] = ({tag: p for p, tag in order}, [t for _, t in order], I.discarded(build))
    return _link[build]


def single(m, prefix='s1'):
    return os.path.join(ROOT, '%s_%s' % (prefix, m))


def model_set(base, S, singles):
    """singles: {m: build dir of the link default+m}."""
    bpath, border, bgone = link(base)
    tags = list(border)
    # compose in load order: the merge below depends on the order of S (pb35: PageMuseum + MisEvTrigObj + MisContacts
    # + UboatUpgr + SH3Commands scored 13 in the given order and 2 sorted by name); the real link has one order
    S = sorted(S, key=lambda m: (border.index(m) if m in border else len(border), m))
    for m in S:
        p, o, g = link(singles[m])
        for k, t in enumerate(o):
            if t not in tags:
                prev = next((o[j] for j in range(k - 1, -1, -1) if o[j] in tags), None)
                tags.insert(tags.index(prev) + 1 if prev else 0, t)
    objs = {}
    for t in tags:
        if t in S:
            p, o, g = link(singles[t])
            v = vobj(p.get(t))
            if v:
                objs[t] = (set(v[0]), list(v[1]), [dict(c, removed=c['name'] in g) for c in v[2]])
            continue
        v = vobj(bpath.get(t)) if t in bpath else None
        if v is None:
            src = next((singles[m] for m in S if t in link(singles[m])[0]), None)
            if src is None:
                continue
            p, o, g = link(src)
            v0 = vobj(p[t])
            if v0 is None:
                continue
            objs[t] = (set(v0[0]), list(v0[1]), [dict(c, removed=c['name'] in g) for c in v0[2]])
            continue
        syms, secs, cds = set(v[0]), list(v[1]), [dict(c, removed=c['name'] in bgone) for c in v[2]]
        names = {c['name'] for c in cds}
        for m in S:
            p, o, g = link(singles[m])
            vm = vobj(p.get(t))
            if vm is None or vm is v:
                continue
            for k, c in enumerate(vm[2]):
                if c['name'] in names:
                    continue
                prev = next((vm[2][j]['name'] for j in range(k - 1, -1, -1) if vm[2][j]['name'] in names), None)
                at = next((i for i, x in enumerate(cds) if x['name'] == prev), -1) + 1 if prev else 0
                cds.insert(at, dict(c, removed=c['name'] in g))
                names.add(c['name'])
            syms |= vm[0]
            have = {s['name'] for s in secs}
            secs += [s for s in vm[1] if s['name'] not in have]
        objs[t] = (syms, secs, cds)
    # icf_promote.model's ordering
    secs, owner, aux, seen, firstdef, pos = [], {}, {}, set(), {}, {}
    for k, t in enumerate(tags):
        if t not in objs:
            continue
        syms, osecs, cds = objs[t]
        pos[t] = k
        for n in syms:
            firstdef.setdefault(n, k)
        for s in osecs:
            aux.setdefault(s['name'], s)
        for s in cds:
            if s['name'] in seen:
                continue
            seen.add(s['name'])
            s = dict(s, bucket='.text')
            owner[s['name']] = t
            secs.append(s)
    idx = {id(s): i for i, s in enumerate(secs)}
    secs.sort(key=lambda s: (min(firstdef.get(s['name'], 1 << 30), pos[owner[s['name']]]), idx[id(s)]))
    return secs, owner, aux


_L = None


def layout():
    global _L
    if _L is None:
        import sh3exe as L
        _L = L
    return _L


def placed_in(name, tag):
    """True when some report binds `name` inside member `tag`'s original .text ranges."""
    L = layout()
    va = L._all_report_addr().get(name)
    return va is not None and any(a <= va < b for a, b in L.TEXT.get(tag, []))


# Fold groups whose survivor name does not matter: 2026-11-12, the 37-member link names __matherr as
# selected (the 33-member link __setargv) and the two images are byte-identical (both at 0x517af6).
EQUIV_SURVIVORS = {'__setargv', '__matherr'}


def same_address(old, new, owner):
    """A base group's survivor `$icf_<va>` (a blob carve) replaced by a name its report puts at <va>, inside the
    member that defines it: the same bytes at the same address, only the selected name differs (2026-11-12,
    later: with Logging full `CLogEntry::GetClassID` 0x4b7940 is selected instead of the carve `$icf_4b7940`;
    real link of CampaignUtils + Logging + AttackPeriscope: GetClassID's group at the original address)."""
    if not old.startswith('$icf_'):
        return False
    try:
        va = int(old[5:], 16)
    except ValueError:
        return False
    return layout()._all_report_addr().get(new) == va and placed_in(new, owner.get(new))


OWNER_FLIPS = os.environ.get('ICF_COMPOSE_OWNER') != '0'

# Fold groups that exist only when PageMuseum and a type-helper caller are full together (2026-11-13, pb35; the pb34
# sources): Museum's out-of-line helpers (selection NODUPLICATES, the original survivors, all 0 relocations) and the
# byte-identical if-form inlines (selection ANY) of MisEvTrigObj (MisEvTrigObj.h) and MisContacts (MisContacts.cpp).
# {survivor: (original address, size, [inline names])}; the node key is (0, size).  With the layout's
# FULL_OWN_NAMES the blob callers bind Museum's names, so Museum's copies stay live and the inlines fold into them.
TYPE_HELPER_GROUPS = {
    '?IsSubmarineType@@YA_NH@Z': (0x4672e0, 20, ['?IsSubmarineClass@@YA_NH@Z']),
    '?IsSurfaceType@@YA_NH@Z': (0x467300, 19, ['?IsWarshipClass@@YA_NH@Z', '?IsWarshipType@@YA_NH@Z']),
    '?IsAirType@@YA_NH@Z': (0x467320, 24, ['?IsMerchantClass@@YA_NH@Z', '?IsMerchantType@@YA_NH@Z']),
}


def evaluate(base, S, singles, base_fm=None, base_owner=None):
    """(bad groups, extra code, fold map, owner) of set S under the rule in the module doc."""
    if base_fm is None:
        bs, base_owner, baux = model_set(base, [], singles)
        base_fm = linkicf.fold(bs, aux=baux)
    secs, owner, aux = model_set(base, S, singles)
    fm = linkicf.fold(secs, aux=aux)
    bad = []
    bg, ng = I.groups(base_fm), I.groups(fm)
    for r, m in bg.items():
        nr = {fm.get(x, x) for x in m if x in fm}
        if nr | {r} <= EQUIV_SURVIVORS and len(nr) == 1:
            continue    # either name as survivor gives the same image (measured, below)
        if len(nr) == 1 and same_address(r, next(iter(nr)), owner):
            continue    # the promoted member's own copy at the carve's address (Logging's CLogEntry::GetClassID)
        if nr != {r}:
            bad.append(('flip', r, sorted(nr)))
        elif OWNER_FLIPS and base_owner is not None and owner.get(r) != base_owner.get(r) \
                and not placed_in(r, owner.get(r)):
            # the same name, another object's copy: link selects the first definer in load order, so a
            # first-definer carve of an earlier blob takes the group (2026-11-13: with LoadInMission full,
            # the PageLoadCareer blob's `??1CReplayList` carve is selected instead of PageReplay's copy;
            # real link of CampaignUtils + NetSettings + CareerHist + LoadInMission + RadioMessages +
            # SelMission: 97,817 bytes, MUList; the name-only rule scored it 1)
            bad.append(('owner', r, base_owner.get(r), owner.get(r)))
    for r, m in ng.items():
        if r in bg or any(m & bm for bm in bg.values()):
            continue
        ok = (r.startswith('$icf_') or placed_in(r, owner.get(r))) and not any(
            owner.get(x) in S and placed_in(x, owner.get(x)) for x in m - {r})
        if not ok:
            bad.append(('new', r, owner.get(r), sorted(m - {r})))
    # a 'new' group's misplaced survivor is that group's flip, not extra code as well (pb35: the type-helper
    # groups of PageMuseum + MisEvTrigObj counted twice)
    new_bad = {b[1] for b in bad if b[0] == 'new'}
    extra = [('extra', s['name'], owner[s['name']], len(s['data'])) for s in secs
             if owner[s['name']] in S and not s.get('removed') and fm.get(s['name'], s['name']) == s['name']
             and not placed_in(s['name'], owner[s['name']]) and s['name'] not in new_bad]
    return bad, extra, fm, owner


if __name__ == '__main__':   # icf_compose.py BASE_DIR M1,M2.. [PREFIX]
    base = os.path.join(ROOT, sys.argv[1])
    S = sys.argv[2].split(',')
    pref = sys.argv[3] if len(sys.argv) > 3 else 's1'
    singles = {m: single(m, pref) for m in S}
    bad, extra, fm, owner = evaluate(base, S, singles)
    for x in bad + extra:
        print(' ', x)
    print('model groups:')
    for r, m in sorted(I.groups(fm).items()):
        print('   ', r[:60], owner.get(r), [y[:50] for y in sorted(m - {r})])
