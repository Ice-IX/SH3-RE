r"""Offline promotion check for sh3.exe full members (docs/sh3exe-link.md "ICF survivors from the
real array", option (c)): does linking member M as its genuine compiled object leave link's
/OPT:ICF outcome unchanged?

The .text candidate array of a relink is rebuilt by name: the command-line objects, then every
library member in /VERBOSE load order (our member .obj files from the build directory; system
library members such as msvcrt's merr.obj extracted with lib /EXTRACT), each code COMDAT once at
its first definition.  `check(build)` verifies the keys against the real array (icfarr.py dump,
icfcheck.real_icf_array) and the folds of linkicf.fold against link.log's "Selected symbol"
groups.  `promote(build, member, obj)` then replaces the member's own entries by the compiled
object's code COMDATs, refolds, and reports
  * every fold group of the base link whose survivor changes (e.g. MenuGroup::OnClose / Main's
    static .text, merr / dllargv),
  * new folds that involve the member's COMDATs, and whether each is consistent with the image
    (a COMDAT that some report places inside the member must survive; one placed elsewhere or
    nowhere must not be the survivor of a group whose other members survive in the image).
No link is run.  Usage:
    python icf_promote.py BUILD [MEMBER ...]      # BUILD: a default relink dir (link.rsp, link.log)

BUILD/icf_arrays.json (a dumped real array), if present, is compared key by key.  Member objects come
from buildtus (BUILDTUS_OUT); system library members are extracted into BUILD/_libx with `link /lib`
from SH3_VC71 (default E:\tools\vc71).  The fit / fit_targets / fit_pairs searches (FITTED dead nodes)
are library functions defined below the __main__ block; nothing in the tree calls them today (the
FITTED_ICF_NODES search in use is icf_steer.py's).
Relinking analysis (sh3.exe full members).
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icfcheck  # noqa: E402
from coff import CoffObject  # noqa: E402
import linkicf  # noqa: E402

LIB_EXE = [os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe'), '/lib']   # lib.exe = link /lib


def _lib_paths(build):
    """{library base name (lower): path} of the libraries on a relink's link.rsp."""
    out = {}
    for line in open(os.path.join(build, 'link.rsp')).read().splitlines():
        p = line.strip().strip('"')
        if p.lower().endswith('.lib'):
            out[os.path.basename(p).lower()] = p if os.path.isabs(p) else os.path.join(build, p)
    return out


def _extract(lib, member, dest):
    """Extract `member` (base name as /VERBOSE prints it) of a system library into dest."""
    os.makedirs(dest, exist_ok=True)
    out = os.path.join(dest, os.path.basename(lib) + '.' + member)
    if os.path.exists(out):
        return out
    names = subprocess.run(LIB_EXE + ['/nologo', '/LIST', lib], capture_output=True, text=True).stdout.split()
    full = [n for n in names if os.path.basename(n.replace('/', '\\')).lower() == member.lower()]
    if not full:
        return None
    subprocess.run(LIB_EXE + ['/nologo', '/EXTRACT:' + full[0], '/OUT:' + out, lib], capture_output=True)
    return out if os.path.exists(out) else None


def load_order(build):
    """[(object path, tag)] in contribution order: command-line objects, then library members."""
    order = [(p, b[:-4]) for p, b in icfcheck.__dict__.get('rsp_objs', _rsp_objs)(build)]
    libs = _lib_paths(build)
    seen = set()
    log = open(os.path.join(build, 'link.log'), errors='replace').read()
    for lib, mem in re.findall(r'^\s+Loaded (\S+?)\((\S+?)\)\s*$', log, re.M):
        if mem.lower().endswith(('.dll', '.act')) or (lib, mem) in seen:
            continue
        seen.add((lib, mem))
        local = os.path.join(build, mem)
        if os.path.exists(local):
            order.append((local, mem[:-4]))
            continue
        lp = libs.get(lib.lower())
        p = _extract(lp, mem, os.path.join(build, '_libx')) if lp else None
        order.append((p, '%s(%s)' % (lib, mem)))
    return order


def _rsp_objs(build):
    """[(object path, base name)] of the command-line objects on link.rsp."""
    out = []
    for line in open(os.path.join(build, 'link.rsp')).read().splitlines():
        p = line.strip().strip('"')
        if p.lower().endswith('.obj') and not p.startswith('/'):
            out.append((p if os.path.isabs(p) else os.path.join(build, p), os.path.basename(p)))
    return out


def discarded(build):
    """Names link's /OPT:REF discarded (/VERBOSE "Discarded <name> from ..."; decorated name in
    parentheses when link prints the undecorated one)."""
    log = open(os.path.join(build, 'link.log'), errors='replace').read()
    out = set()
    for line in re.findall(r'^\s+Discarded (.*) from \S+\s*$', log, re.M):
        m = re.search(r'\((\S+)\)$', line)
        out.add(m.group(1) if m else line.strip())
    return out


def model(order, replace=None, removed=frozenset()):
    """(sections, owner, aux) for linkicf.fold: .text code COMDATs once at first definition.
    replace: {tag: object path} substitutes an object (a full member) for that position;
    removed: names /OPT:REF discards (the base link's); a substituted object's COMDATs count as
    removed when no section of the model references them."""
    secs, owner, aux, seen = [], {}, {}, set()
    refd = set()
    firstdef, pos = {}, {}     # name -> load index of its first definition (any section kind)
    for k, (path, tag) in enumerate(order):
        path = (replace or {}).get(tag, path)
        if not path or not os.path.exists(path):
            continue
        pos[tag] = k
        for sym in CoffObject.load(path).symbols:
            if sym.sclass == 2 and sym.secnum > 0:
                firstdef.setdefault(sym.name, k)
        for s in icfcheck.object_sections(path):
            aux.setdefault(s['name'], s)
            refd.update(t for _, _, t in s['relocs'] if t != s['name'])
        for s in icfcheck.code_comdats(path):
            if s.get('sec', '.text') != '.text':
                continue
            if s['name'] in seen:
                continue
            seen.add(s['name'])
            s['bucket'] = '.text'
            s['_new'] = tag in (replace or {})
            owner[s['name']] = tag
            secs.append(s)
    for s in secs:
        s['removed'] = (s['name'] not in refd) if s.pop('_new') else (s['name'] in removed)
    # a COMDAT whose name an earlier object already defines in a plain section (a blob's
    # ??2@YAPAXI@Z in G.SH3_Game) joins the array at that object's position (verified against
    # the real arrays: 171/171 default, 180/180 with MisUnitsDestroyed as a full object)
    idx = {id(s): i for i, s in enumerate(secs)}
    secs.sort(key=lambda s: (min(firstdef.get(s['name'], 1 << 30), pos[owner[s['name']]]), idx[id(s)]))
    return secs, owner, aux


def groups(fmap):
    """{survivor: frozenset of the group's names} of a linkicf.fold result (folded groups only)."""
    g = {}
    for n, r in fmap.items():
        if n != r:
            g.setdefault(r, set()).add(n)
    return {r: frozenset(m | {r}) for r, m in g.items()}


def real_groups(build):
    """[(selected symbol, [replaced symbols])] from link.log's ICF report."""
    log = open(os.path.join(build, 'link.log'), errors='replace').read()
    out = []
    for sel, rep in re.findall(r'Selected symbol:\s*\n\s*(.*?)\n\s*Replaced symbol\(s\):\s*\n((?:\s{8}.*\n)+)', log):
        out.append((sel.strip(), [x.strip() for x in rep.strip().splitlines()]))
    return out


def check(build, arr_json=None):
    """Model the base link's .text ICF array and fold it.  Returns (order, secs, owner, aux,
    fold map, discarded names, summary text: key agreement with arr_json, model vs link groups)."""
    order = load_order(build)
    gone = discarded(build)
    secs, owner, aux = model(order, removed=gone)
    msg = ['%d .text code COMDATs from %d objects' % (len(secs), len(order))]
    if arr_json and os.path.exists(arr_json):
        real = [tuple(x) if x else None for x in json.load(open(arr_json))[1]]
        mine = [(len(s['data']), len(s['relocs'])) for s in secs]
        same = sum(1 for a, b in zip(real, mine) if a == b)
        msg.append('keys vs real array: %d/%d equal (real %d, model %d)' % (same, min(len(real), len(mine)),
                                                                           len(real), len(mine)))
    fm = linkicf.fold(secs, aux=aux)
    msg.append('model fold groups: %s' % [(r, owner.get(r), sorted(m - {r})[:3]) for r, m in groups(fm).items()])
    msg.append('link fold groups:  %s' % real_groups(build))
    return order, secs, owner, aux, fm, gone, '\n'.join(msg)


def promote(order, base_fm, base_owner, member, obj, gone=frozenset(), placed=None):
    """Refold with `member` replaced by the compiled object `obj`.  Returns (survivor changes of
    the base groups [+ extras], new groups that involve the member).

    placed: names some report binds inside the member's range; with it, a live member COMDAT
    that survives ICF but is not one of them (code the original folded elsewhere or kept in
    another member) is reported as ('extra', name) in the survivor changes."""
    secs, owner, aux = model(order, {member: obj}, gone)
    fm = linkicf.fold(secs, aux=aux)
    extra = []
    if placed is not None:
        extra = [('extra code', s['name'], len(s['data'])) for s in secs
                 if owner[s['name']] == member and not s.get('removed') and fm.get(s['name'], s['name']) == s['name']
                 and s['name'] not in placed]
    bg, ng = groups(base_fm), groups(fm)
    changed = []
    for r, m in bg.items():
        nr = {fm.get(x, x) for x in m if x in fm}
        if nr != {r}:
            changed.append((r, base_owner.get(r), sorted(nr)))
    new = [(r, owner.get(r), sorted(m - {r})) for r, m in ng.items()
           if r not in bg and any(owner.get(x) == member for x in m)]
    return changed + extra, new


def main(argv):
    """check() the base link, then promote() each MEMBER and print PASS/FAIL."""
    build = argv[0]
    order, secs, owner, aux, fm, gone, msg = check(build, os.path.join(build, 'icf_arrays.json'))
    print(msg)
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'layouts'))
    for member in argv[1:]:
        import buildtus
        os.environ.setdefault('SH3_FULL_MEMBERS', '')
        import sh3exe as L
        cpp = L.member_cpp(member)
        obj = buildtus.compiled_now(cpp) or buildtus.compile_one(cpp)
        lo_hi = L.TEXT.get(member, [])
        placed = {n for n, va in L._all_report_addr().items() if any(a <= va < b for a, b in lo_hi)}
        changed, new = promote(order, fm, owner, member, obj, gone, placed)
        ok = not changed
        print('%-4s %s  survivor changes: %s  new groups with the member: %s'
              % ('PASS' if ok else 'FAIL', member, changed or '-', new or '-'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))


def fit(order, base_fm, base_owner, member, obj, gone=frozenset(), sizes=range(1, 49), nrels=(0, 1, 2),
        hosts=None):
    """Fit-rule search (decomp-guide.md: one added node; every base group keeps its survivor):
    one FITTED dead node (unique bytes, `nrel` self relocations: it only takes part in the sort)
    appended to a host object's array entries.  hosts: the tags that may carry it (default: every
    G/A/B/C library member).  Returns [(host, size, nrel)] that restore every base survivor and
    add no new group with the member."""
    secs, owner, aux = model(order, {member: obj}, gone)
    tags = [t for _, t in order]
    hosts = [t for t in tags if t[:2] in ('G.', 'A.', 'B.', 'C.') and t != member] if hosts is None else hosts
    first = {}
    for i, s in enumerate(secs):
        first.setdefault(owner[s['name']], i)
    bg = groups(base_fm)
    out = []
    tpos = {t: k for k, t in enumerate(tags)}
    for h in hosts:
        # insertion index: the layout emits the node right after the host blob's first section
        # (dead_after at its first .text address), i.e. before the host's own COMDAT entries
        # (carves); a host without entries: before the first entry of a later object
        if h in first:
            at = first[h]
        else:
            at = next((i for i, s in enumerate(secs) if tpos.get(owner[s['name']], 1 << 30) > tpos[h]), len(secs))
        for nrel in nrels:
            for size in sizes:
                if size < 4 * nrel:
                    continue
                node = {'name': '$fitted', 'data': b'\xfe' * size, 'bucket': '.text', 'removed': True,
                        'relocs': [(4 * j, 6, '$fitted_t%d' % j) for j in range(nrel)]}
                fm = linkicf.fold(secs[:at] + [node] + secs[at:], aux=aux)
                if any({fm.get(x, x) for x in m if x in fm} != {r} for r, m in bg.items()):
                    continue
                ng = groups(fm)
                if any(r not in bg and any(owner.get(x) == member for x in m) for r, m in ng.items()):
                    continue
                out.append((h, size, nrel))
    return out


def fit_targets(build, want, hosts, sizes=range(1, 49), nrels=(0, 1, 2), max_nodes=1):
    """Fit-rule search on a relink that already contains the promoted member (and its ICF carves):
    one FITTED dead node at a host's position such that every group named in `want`
    ({member name: required survivor}) gets that survivor and no other group of the link changes
    its survivor.  Returns [(host, size, nrel)]."""
    order, secs, owner, aux, fm, gone, msg = check(build)
    base = groups(fm)
    first = {}
    for i, s in enumerate(secs):
        first.setdefault(owner[s['name']], i)
    tags = [t for _, t in order]
    tpos = {t: k for k, t in enumerate(tags)}

    def ok(f):
        for m, w in want.items():
            if f.get(m, m) != w:
                return False
        for r, ms in base.items():
            if any(m in want or r in want.values() for m in ms):
                continue
            if {f.get(x, x) for x in ms} != {r}:
                return False
        return True
    out = []
    for h in hosts:
        at = first[h] if h in first else next(
            (i for i, s in enumerate(secs) if tpos.get(owner[s['name']], 1 << 30) > tpos[h]), len(secs))
        for nrel in nrels:
            for size in sizes:
                if size < 4 * nrel:
                    continue
                node = {'name': '$fitted', 'data': b'\xfe' * size, 'bucket': '.text', 'removed': True,
                        'relocs': [(4 * j, 6, '$fitted_t%d' % j) for j in range(nrel)]}
                f = linkicf.fold(secs[:at] + [node] + secs[at:], aux=aux)
                if ok(f):
                    out.append((h, size, nrel))
    return out


def fit_pairs(build, want, hosts, sizes=range(1, 49), nrels=(0, 1, 2), top=60):
    """Two FITTED nodes: every single node is scored by how many `want` entries it satisfies while
    every other group keeps its survivor; pairs among the best `top` singles (plus every single
    that satisfies a want no other top single does) are then tested together."""
    order, secs, owner, aux, fm, gone, msg = check(build)
    base = groups(fm)
    first = {}
    for i, s in enumerate(secs):
        first.setdefault(owner[s['name']], i)
    tpos = {t: k for k, (_, t) in enumerate(order)}

    def holds(f):
        for r, ms in base.items():
            if any(m in want or r in want.values() for m in ms):
                continue
            if {f.get(x, x) for x in ms} != {r}:
                return False
        return True

    def node(size, nrel, tag):
        return {'name': '$fitted%s' % tag, 'data': b'\xfe' * size, 'bucket': '.text', 'removed': True,
                'relocs': [(4 * j, 6, '$fitted%s_t%d' % (tag, j)) for j in range(nrel)]}

    def at_of(h):
        return first[h] if h in first else next(
            (i for i, s in enumerate(secs) if tpos.get(owner[s['name']], 1 << 30) > tpos[h]), len(secs))
    singles = []
    for h in hosts:
        at = at_of(h)
        for nrel in nrels:
            for size in sizes:
                if size < 4 * nrel:
                    continue
                f = linkicf.fold(secs[:at] + [node(size, nrel, 'a')] + secs[at:], aux=aux)
                if not holds(f):
                    continue
                sat = frozenset(m for m, w in want.items() if f.get(m, m) == w)
                singles.append((len(sat), sat, h, size, nrel, at))
    singles.sort(key=lambda x: -x[0])
    cover = {m: sum(1 for x in singles if m in x[1]) for m in want}
    print('singles satisfying each want:', cover)
    # up to `top`//4 representatives (evenly spread over the list) of every distinct satisfied set
    bysat = {}
    for x in singles:
        bysat.setdefault(x[1], []).append(x)
    pool = []
    per = max(1, top // 4)
    for sat, xs in bysat.items():
        step = max(1, len(xs) // per)
        pool += xs[::step][:per]
    print('distinct satisfied sets:', len(bysat))
    out = []
    for i in range(len(pool)):
        for j in range(i, len(pool)):
            a, b = pool[i], pool[j]
            if len(a[1] | b[1]) < len(want):
                continue
            (h1, s1, r1, at1), (h2, s2, r2, at2) = a[2:], b[2:]
            n1, n2 = node(s1, r1, 'a'), node(s2, r2, 'b')
            lst = list(secs)
            for at, n in sorted([(at1, n1), (at2, n2)], key=lambda x: -x[0]):
                lst.insert(at, n)
            f = linkicf.fold(lst, aux=aux)
            if holds(f) and all(f.get(m, m) == w for m, w in want.items()):
                out.append(((h1, s1, r1), (h2, s2, r2)))
    return out, len(singles), len(pool)
