r"""Wanted /OPT:ICF survivors, derived from the ORIGINAL image (docs/link710-icf.md,
"Wanted survivors from the original image").

  icf_want_from_image.py <image> [--build DIR] [--model] [--generic] [--write] [--all]

<image>: utils|messagenet|filemanager (CONFIG: their ICF tool's model, want file) or any
layouts/<name>.py (drawlib, property, simdata, anim, ...: generic_model, IMAGE from the layout).
Without --build the layout is relinked into a private scratch dir (tests/relinktmp.py).
By default the fold groups and our survivors are read from OUR map (sections at one address;
the survivor is the member whose anchor window in our image holds that address), so a linkicf
model gap (MessageNet's EH-table folds, GetRuntimeClass over-folds) does not hide a group;
--model takes both from the linkicf model instead.  Exit 1 when a group keeps a copy the
original does not, or survivors are out of the original's order.  API: audit(), report().

Model: the DLL's ICF tool (ut_icf / mn_icf / fm_icf) gives our link's code COMDATs in
contribution order, the /OPT:REF discards and linkicf's fold groups.  For each fold group with
two or more live members the original's kept copy is found by position:

  * locate(): every code COMDAT is searched in the original .text with our relocation fields
    masked, at the section's alignment, and the original's .reloc HIGHLOW entries inside the
    hit must be exactly our DIR32 relocation offsets (as libsyms.py, plus the .reloc test).
  * anchors: the kept sections that fold with nothing and are found exactly once.  They do
    not depend on any ICF choice.
  * a group member at contribution index i is the original's copy when one of the group's hits
    (not an anchor's address) lies between the original addresses of the nearest anchors
    before and after i.  When the nearest anchors are out of order (an emission-order
    difference) the window widens to the next anchors until it is ordered.  Several members
    in one window are layout-equivalent (no kept section between them): all are accepted.

--write saves tools/<dll>_icf_want.json: {"image", "groups": [{"members", "keep", "orig",
"note"}]}; ut_icf.wrong() checks against it.  Without --write: our survivors vs that want.

Relinking analysis (any DLL / .act layout); relink_private() is also used by freshbuild.py.
Original images: E:\SH3\GWX (Utils, MessageNet), E:\SH3\vanilla\steam (FileManager), else the layout's IMAGE.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import linkicf  # noqa: E402

REL_FIELD = {6: 4, 7: 4, 0x14: 4, 0xb: 4, 0xa: 2}       # DIR32, DIR32NB, REL32, SECREL, SECTION


def _ut(build):
    import ut_icf
    return ut_icf.model(build or ut_icf.BUILD)


def _mn(build):
    import mn_icf
    return mn_icf.model(build or mn_icf.BUILD)


def _fm(build):
    import fm_icf
    if build:
        fm_icf.BUILD = build
    secs, owner, _, aux = fm_icf.model(fold=False)
    return secs, owner, aux


CONFIG = {
    'utils': {'model': _ut, 'image': r'E:\SH3\GWX\Utils.dll', 'want': 'ut_icf_want.json'},
    'messagenet': {'model': _mn, 'image': r'E:\SH3\GWX\MessageNet.dll', 'want': 'mn_icf_want.json'},
    'filemanager': {'model': _fm, 'image': r'E:\SH3\vanilla\steam\FileManager.dll', 'want': 'fm_icf_want.json'},
}
LAYOUTS = os.path.join(os.path.dirname(HERE), 'layouts')


def layout_names():
    return sorted(os.path.splitext(f)[0] for f in os.listdir(LAYOUTS)
                  if f.endswith('.py') and not f.startswith('_'))


def layout_image(name):
    import relink
    return relink.load_layout(os.path.join(LAYOUTS, name + '.py')).IMAGE


def relink_private(name):
    """Relink layouts/<name>.py into a private scratch directory (tests/relinktmp.py: under
    E:\\SH3\\build\\relink\\tmp, removed at exit) and return it."""
    import subprocess
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tests'))
    import relinktmp
    out = relinktmp.mkdtemp('icfwant_%s_' % name)
    env = dict(os.environ, RELINK_BUILD=out)
    p = subprocess.run([sys.executable, os.path.join(HERE, 'relink.py'), os.path.join(LAYOUTS, name + '.py'),
                        '--out', out], capture_output=True, text=True, env=env)
    if not os.path.exists(os.path.join(out, 'link.log')):
        raise SystemExit('relink of %s failed:\n%s' % (name, (p.stdout + p.stderr)[-3000:]))
    return out


def rsp_objs(build):
    """The link's objects in command-line order, as (path, basename)."""
    out = []
    for line in open(os.path.join(build, 'link.rsp')).read().splitlines():
        p = line.strip().strip('"')
        if p.lower().endswith('.obj') and not p.startswith('/'):
            out.append((p if os.path.isabs(p) else os.path.join(build, p), os.path.basename(p)))
    return out


def generic_model(build, refresh=False):
    """(sections, owner, aux) of any relink build directory (link.rsp + /VERBOSE link.log):
    icfcheck.model_input with static COMDAT functions kept per object (simdata_icf) and the
    library members' keys taken from the real link's ICF array (cached as icf_lib.json in the
    build directory; the array is picked by our COMDATs' key prefix, as mn_icf does)."""
    import re
    import icfcheck
    from coff import CoffObject
    log = open(os.path.join(build, 'link.log'), errors='replace').read()
    secs, owner, seen = [], {}, set()
    aux = {}
    for path, base in rsp_objs(build):
        disc = set(re.findall(r'Discarded .*?\((\S+)\) from %s' % re.escape(base), log))
        c = CoffObject.load(path)
        statics = {x.name for x in c.symbols if x.sclass == 3 and x.secnum > 0}
        for s in icfcheck.object_sections(path):
            aux.setdefault(s['name'], s)
        for s in icfcheck.code_comdats(path):
            dead = s['name'] in disc        # (link.log names a discarded static by its plain name)
            if s['name'] in statics:
                s['name'] = '%s@%s' % (s['name'], base[:-4])
            if s['name'] in seen:
                continue
            seen.add(s['name'])
            if dead:
                s['removed'] = True
            if s.get('sec', '.text') not in icfcheck.BUCKETS:
                continue
            s['bucket'] = s.get('sec', '.text')
            owner[s['name']] = base[:-4]
            secs.append(s)
    cache = os.path.join(build, 'icf_lib.json')
    if refresh or not os.path.exists(cache):
        real = [[tuple(x) if x else None for x in a] for a in icfcheck.real_icf_array(build)]
        extra, start = [], 0
        for b in icfcheck.BUCKETS:
            mine = [(len(x['data']), len(x['relocs'])) for x in secs if x['bucket'] == b]
            if not mine and b != '.text':
                extra.append([])
                continue
            k = next((i for i in range(start, len(real)) if real[i][:len(mine)] == mine), None)
            if k is None and b != '.text':
                # funclets: the library's only matter if identical to ours (they never are)
                sys.stderr.write('%s: no link ICF array matches our %s keys; library funclets left out\n' % (build, b))
                extra.append([])
                continue
            if k is None:
                raise SystemExit('%s: no link ICF array matches our %s COMDAT keys' % (build, b))
            extra.append([x for x in real[k][len(mine):] if x])
            start = k + 1
        json.dump(extra, open(cache, 'w'))
    extra = [[tuple(x) for x in ex] for ex in json.load(open(cache))]
    k = 0
    for b, ex in zip(icfcheck.BUCKETS, extra):
        for size, nrel in ex:
            k += 1
            secs.append({'name': '<lib %d>' % k, 'data': (k.to_bytes(4, 'little') * size)[:size], 'bucket': b,
                         'relocs': [(4 * j, 6, '<x%d_%d>' % (k, j)) for j in range(nrel)]})
    return secs, owner, aux


def map_check(build, secs, m):
    """Fold groups of the model that our own map contradicts (members at different addresses,
    or a non-member at the survivor's address): the model must reproduce our link first."""
    import glob
    import icfcheck
    maps = glob.glob(os.path.join(build, '*.map'))
    if not maps:
        return ['no map']
    a = icfcheck.mapaddr(maps[0])
    bad, at = [], {}
    for s in secs:
        n = s['name']
        if s.get('bucket', '.text') != '.text' or n.startswith('<') or s.get('removed') or n not in a:
            continue        # (renamed statics, name@obj, are not in the map)
        sv = m.get(n, n)
        at.setdefault(a[n], set()).add(sv)
        if sv in a and a[n] != a[sv]:
            bad.append('%s at %08x, survivor %s at %08x' % (n, a[n], sv, a[sv]))
    bad += ['map folds %s' % ' + '.join(sorted(v)) for v in at.values() if len(v) > 1]
    return bad


class Image:
    """The original image's .text bytes, HIGHLOW base-relocation sites and IAT names (for locate())."""

    def __init__(self, path):
        import pefile
        pe = pefile.PE(path)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        sec = [s for s in pe.sections if s.Name.rstrip(b'\0') == b'.text'][0]
        self.lo = self.base + sec.VirtualAddress
        self.text = bytes(pe.get_memory_mapped_image()[sec.VirtualAddress:sec.VirtualAddress + sec.Misc_VirtualSize])
        self.relocs = set()
        for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)
        # IAT slot VA -> imported name: a DIR32 to __imp_X must hold X's slot in the original
        # (masking it matched e.g. ??_GCCopyProp for LipsSync's ??_G*Class trio)
        self.iat = {}
        for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for imp in d.imports:
                if imp.name:
                    self.iat[imp.address] = imp.name.decode('latin-1')
        pe.close()
        self._cache = {}

    def locate(self, sec):
        """VAs where the section's code is in the original .text."""
        data = sec['data']
        key = (data, tuple((o, t, x if str(x).startswith('__imp_') else '') for o, t, x in sec['relocs']))
        if key in self._cache:
            return self._cache[key]
        n = len(data)
        mask = bytearray(n)
        for off, typ, _ in sec['relocs']:
            for k in range(off, min(off + REL_FIELD.get(typ, 4), n)):
                mask[k] = 1
        dir32 = sorted(off for off, typ, _ in sec['relocs'] if typ == 6)
        imps = [(off, x[6:]) for off, typ, x in sec['relocs'] if typ == 6 and str(x).startswith('__imp_')]
        al = (sec.get('chars', 0) >> 20) & 0xf
        align = 1 << (al - 1) if al else 1
        best, i = (0, 0), 0
        while i < n:
            if mask[i]:
                i += 1
                continue
            j = i
            while j < n and not mask[j]:
                j += 1
            if j - i > best[1] - best[0]:
                best = (i, j)
            i = j
        out = []
        if n and best[1] > best[0]:
            pat = data[best[0]:best[1]]
            t = self.text
            p = t.find(pat)
            while p >= 0:
                st = p - best[0]
                va = self.lo + st
                if st >= 0 and st + n <= len(t) and va % align == 0 and \
                        all(mask[k] or t[st + k] == data[k] for k in range(n)) and \
                        sorted(r - va for r in self.relocs if va <= r < va + n) == dir32 and \
                        all(self.iat.get(int.from_bytes(t[st + o:st + o + 4], 'little'), x) == x for o, x in imps):
                    out.append(va)
                p = t.find(pat, p + 1)
        self._cache[key] = out
        return out


def derive(secs, owner, aux, img, ours=None):
    """[{members, keep, orig, note, owners, ours}] for every fold group with >= 2 live members.
    ours: None (fold groups and our survivors from the linkicf model) or our link's map
    addresses {name: va}: then the groups are the live sections at one map address (what our link
    really folded, whatever the model says) and our survivor is the member whose anchor window
    (anchors at their addresses in OUR map) holds that address."""
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    text = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    idx = {s['name']: i for i, s in enumerate(text)}
    groups = {}
    for s in text:
        n = s['name']
        key = m.get(n, n)
        if ours is not None and not s.get('removed'):
            key = ours.get(n, ours.get(key, key))
        groups.setdefault(key, []).append(n)
    byname = {s['name']: s for s in text}
    if ours is not None:        # key the groups by a member again (removed ones last)
        groups = {sorted(mem, key=lambda x: (bool(byname[x].get('removed')), idx[x]))[0]: mem
                  for mem in groups.values()}
    anchors = []        # (contribution index, va)
    claimed = set()
    for rep, mem in groups.items():
        if len(mem) == 1 and not byname[rep].get('removed'):
            hits = img.locate(byname[rep])
            if len(hits) == 1:
                anchors.append((idx[rep], hits[0]))
                claimed.add(hits[0])
    anchors.sort()
    our_anchors = [(i, ours[text[i]['name']]) for i, _ in anchors if text[i]['name'] in ours] if ours else []

    def window(i, anchors=anchors):
        before = [a for a in anchors if a[0] < i][::-1]
        after = [a for a in anchors if a[0] > i]
        for k in range(1, max(len(before), len(after)) + 1):
            lo = min((a[1] for a in before[:k]), default=None)
            hi = max((a[1] for a in after[:k]), default=None)
            if lo is None or hi is None or lo < hi:
                return lo, hi, k
        return None, None, 0

    out = []
    for rep, mem in groups.items():
        live = [x for x in mem if not byname[x].get('removed')]
        if len(live) < 2:
            continue
        hits = [h for h in img.locate(byname[rep]) if h not in claimed]
        mine = [rep]
        if ours is not None:
            va = ours.get(rep)
            mine = []
            for x in live:
                lo, hi, _ = window(idx[x], our_anchors)
                if va is not None and (lo is None or lo < va) and (hi is None or va < hi):
                    mine.append(x)
            mine = mine or [x for x in live if m.get(x, x) == x][:1] or [rep]
        keep, at, widened = [], {}, 0
        for x in live:
            lo, hi, k = window(idx[x])
            inside = [h for h in hits if (lo is None or lo < h) and (hi is None or h < hi)]
            if inside:
                keep.append(x)
                at[x] = '%08x' % inside[0]
                widened = max(widened, k)
        note = []
        if not hits:
            note.append('code not found in the original')
        if len(keep) > 1:
            note.append('layout-equivalent copies')
        if widened > 1:
            note.append('anchor window widened to %d (emission order differs)' % widened)
        if len(keep) == len(live) > 1 and len(set(at.values())) == len(live):
            note.append('every copy is in the original: not folded there (model artefact?)')
        out.append({'members': sorted(live), 'keep': sorted(keep), 'at': at, 'orig': ['%08x' % h for h in hits],
                    'note': '; '.join(note), 'owners': {x: owner.get(x, '?') for x in live},
                    'ours': mine[0], 'ours_all': mine})
    out.sort(key=lambda g: min(idx[x] for x in g['members']))
    return out, [text[i]['name'] for i, _ in anchors]


def order_errors(secs, m, groups, anchors):
    """Survivors of different fold groups that fall between the same two anchors must be in the
    original's address order (what the old kept-section layout check also caught).
    groups: [{'keep', 'at'}], anchors: names.  Returns [(survivor, survivor)] out of order."""
    anc = set(anchors)
    at = {}
    for g in groups:
        at.update({k: int(v, 16) for k, v in g.get('at', {}).items()})
    slot, seq = None, {}
    for s in secs:
        n = s['name']
        if s.get('bucket', '.text') != '.text' or n.startswith('<') or s.get('removed') or m.get(n, n) != n:
            continue
        if n in anc:
            slot = n
        elif n in at:
            seq.setdefault(slot, []).append(n)
    bad = []
    for ns in seq.values():
        bad += [(a, b) for a, b in zip(ns, ns[1:]) if at[a] > at[b]]
    return bad


def audit(name, build=None, generic=None, use_map=True):
    """Derive the original's survivors for image `name` (a CONFIG key or any layouts/<name>.py)
    and compare our link's.  build: a relink directory (default: a private relink of the layout).
    generic: use generic_model (default for names without a CONFIG entry).  Returns a dict:
    groups, anchors, bad (groups whose survivor is not an original copy), undecided, order,
    map (linkicf model vs our own map; with use_map the groups and our survivors come from our map,
    so a model gap only costs the anchors), image, build."""
    cfg = CONFIG.get(name)
    if build is None:
        build = relink_private(name)
    if generic is None:
        generic = cfg is None
    if generic:
        secs, owner, aux = generic_model(build)
    else:
        secs, owner, aux = cfg['model'](build)
    image = cfg['image'] if cfg else layout_image(name)
    m = linkicf.fold([dict(s) for s in secs], aux=aux)
    ours = None
    if use_map:
        import glob
        import icfcheck
        ours = icfcheck.mapaddr(glob.glob(os.path.join(build, '*.map'))[0])
    gs, anchors = derive(secs, owner, aux, Image(image), ours)
    kept = dict(m)
    for g in gs:
        g['ok'] = None if not g['keep'] else bool(set(g['ours_all']) & set(g['keep']))
        if g['ok']:
            g['ours'] = sorted(set(g['ours_all']) & set(g['keep']))[0]
        kept.update({x: g['ours'] for x in g['members']})
    return {'name': name, 'image': image, 'build': build, 'groups': gs, 'anchors': anchors,
            'bad': [g for g in gs if g['ok'] is False], 'undecided': [g for g in gs if g['ok'] is None],
            'order': order_errors(secs, kept, [g for g in gs if g['ok']], anchors),
            'map': map_check(build, secs, m), 'artefacts': [g for g in gs if 'model artefact' in g['note']]}


def report(r, show_all=False, out=sys.stdout):
    """Write an audit() result: wrong / undecided groups (all with show_all), order errors,
    model-vs-map differences and the summary line."""
    for g in r['groups']:
        ok = g['ok']
        if show_all or ok is not True or g['note']:
            out.write('%-4s ours %-14s keep %-28s orig %-18s %s  %s\n' % (
                {True: 'ok', False: 'BAD', None: '?'}[ok], g['owners'][g['ours']],
                ','.join(sorted({g['owners'][k] for k in g['keep']})) or '-',
                ','.join(g['orig'][:2]), g['ours'][:60], g['note']))
            if ok is not True:
                for x in g['members']:
                    out.write('        %s %-14s %s %s\n' % ('*' if x in g['keep'] else ' ', g['owners'][x],
                                                          g['at'].get(x, '        '), x[:90]))
    for x, y in r['order']:
        out.write('ORDER %s before %s (original: after)\n' % (x[:60], y[:60]))
    for x in r['map'][:20]:
        out.write('MODEL %s\n' % x[:160])
    out.write('%s: %d groups: %d with our survivor wrong, %d undecided, %d out of order; %d anchors; '
              'model vs our map: %d differences\n' % (r['name'], len(r['groups']), len(r['bad']),
                                                     len(r['undecided']), len(r['order']), len(r['anchors']),
                                                     len(r['map'])))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('dll', help='utils|messagenet|filemanager or any layouts/<name>.py (e.g. drawlib, anim)')
    ap.add_argument('--build', help='relink directory to read (default: a private relink of the layout)')
    ap.add_argument('--generic', action='store_true', help='generic model even for utils/messagenet/filemanager')
    ap.add_argument('--model', action='store_true',
                    help='fold groups and our survivors from the linkicf model, not from our map')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--all', action='store_true', help='also print the groups that are right')
    a = ap.parse_args(argv)
    if a.dll not in CONFIG and a.dll not in layout_names():
        raise SystemExit('unknown image %s (layouts: %s)' % (a.dll, ', '.join(layout_names())))
    if a.write and a.dll not in CONFIG:
        raise SystemExit('--write: add a CONFIG entry (want file and checker) first')
    r = audit(a.dll, a.build, a.generic or None, not a.model)
    report(r, a.all)
    if a.write:
        cfg = CONFIG[a.dll]
        path = os.path.join(HERE, cfg['want'])
        json.dump({'image': cfg['image'], 'generator': 'icf_want_from_image.py',
                   'groups': [{k: g[k] for k in ('members', 'keep', 'at', 'orig', 'note')} for g in r['groups']],
                   'anchors': r['anchors']}, open(path, 'w'), indent=1)
        print('wrote', path)
    return 1 if r['bad'] or r['order'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
