"""fullarray_icf.py OUT [--trials N]: link's /OPT:ICF on a fullarray.py link, in the linkicf model.

  1. builds the model's node array from the link's objects in contribution order (icf_promote.model) and
     checks it against the real link's fold groups (link.log);
  2. scores every group: does the survivor lie where sh3.exe keeps that code ('ok'), is the original's copy
     another one of the same object ('twin') or of another object ('race'), and what a blind choice among
     the group's live copies would score ('chance');
     --real-array dumps the array link itself sorts (tools/dbghook.py on link.exe) and compares the keys;
  3. what-if runs in the model:
       --orig-keys   every non-MATCH function at its original place gets the original's size (report.json
                     size_diff: the key of its node changes, nothing else)
       --trials N    N runs with one random discarded node removed: how many groups change their survivor
                     (how much one dead COMDAT of any object moves)
docs/sh3exe-link.md (fableL1), docs/link710-icf.md.
"""
import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icf_promote as I  # noqa: E402
import linkicf  # noqa: E402
import fullarray_report as R  # noqa: E402


def load_order(out):
    """[(object path, tag)] in contribution order: the command-line objects, then every library member in
    the order link loaded it (link.log; piece C's objects come behind the CRT and ATL members of round 1)."""
    members = json.load(open(os.path.join(out, 'members.json')))
    objdir = os.path.join(out, 'obj')
    path = {}
    for m in members:
        p = os.path.join(objdir, m['member'] + '.obj')
        if not os.path.exists(p):
            p2 = os.path.join(objdir, m['member'] + '.renamed.obj')
            p = p2 if os.path.exists(p2) else m['obj']
        path[m['member']] = p
    order = [(path[m['member']], m['member']) for m in members if m['member'].startswith('E.')]
    libs = I._lib_paths(out)
    seen = set()
    log = open(os.path.join(out, 'link.log'), errors='replace').read()
    for lib, mem in re.findall(r'^\s+Loaded (\S+?)\((\S+?)\)\s*$', log, re.M):
        if mem.lower().endswith(('.dll', '.act')) or (lib, mem) in seen:
            continue
        seen.add((lib, mem))
        if lib[:-4] in path:
            order.append((path[lib[:-4]], lib[:-4]))
            continue
        lp = libs.get(lib.lower())
        p = I._extract(lp, mem, os.path.join(out, '_libx')) if lp else None
        order.append((p, '%s(%s)' % (lib, mem)))
    return order


def model(order, removed):
    """icf_promote.model for whole objects: (sections, owner, aux).  A COMDAT named by an external symbol
    enters once, at its first definition; one named by a static symbol (a `static` function, every TU's
    own) enters per object.  removed: (name, tag) pairs and plain names /OPT:REF discarded."""
    from coff import CoffObject
    import icfcheck
    secs, owner, aux, seen = [], {}, {}, set()
    for k, (path, tag) in enumerate(order):
        if not path or not os.path.exists(path) or not os.path.getsize(path):
            continue
        c = CoffObject.load(path)
        byidx = {x.index: x for x in c.symbols}
        names = {}
        for sec in c.sections:
            ext = [x.name for x in c.symbols if x.secnum == sec.index and x.sclass == 2]
            oth = [x.name for x in c.symbols if x.secnum == sec.index and x.name != sec.name and x.sclass != 2]
            # a section named by a static symbol is the object's own: the name carries the object
            names[sec.index] = ext[0] if ext else ('%s@%s' % (oth[0], tag) if oth else '%s#%d' % (path, sec.index))
        all_secs = []
        for sec in c.sections:
            rel = []
            for r in sec.relocs:
                t = byidx[r.symidx]
                if t.secnum <= 0:
                    tn = t.name
                elif c.sections[t.secnum - 1].is_comdat:
                    tn = names[t.secnum]
                elif t.sclass == 2:
                    tn = t.name                       # an external in a plain section: the symbol itself
                else:
                    tn = '%s#%d+%x' % (tag, t.secnum, t.value)   # a static item of a plain section
                rel.append((r.offset, r.type, tn))
            all_secs.append({'name': names[sec.index], 'data': bytes(sec.data), 'relocs': rel, 'kind': 'code',
                             'sec': sec.name, 'chars': sec.chars, 'comdat': sec.is_comdat,
                             'code': bool(sec.chars & 0x20), 'associative': sec.is_comdat and sec.comdat_sel == 5})
        for s_ in all_secs:
            aux.setdefault(s_['name'], s_)
        for s_ in all_secs:
            if not (s_['comdat'] and s_['code']) or s_['sec'] not in ('.text', '.text$x') or s_['name'].startswith(path):
                continue
            if s_['name'] in seen:
                continue
            seen.add(s_['name'])
            s_['bucket'] = s_['sec']
            base = s_['name'][:-len('@' + tag)] if s_['name'].endswith('@' + tag) else s_['name']
            s_['removed'] = (base, tag) in removed
            owner[s_['name']] = tag
            secs.append(s_)
    return secs, owner, aux


def discarded(out):
    """{(name, member tag)} of the sections /OPT:REF discarded (link.log)."""
    log = open(os.path.join(out, 'link.log'), errors='replace').read()
    res = set()
    for line, src in re.findall(r'^\s+Discarded (.*) from (\S+)\s*$', log, re.M):
        m = re.search(r'\((\S+)\)$', line)
        nm = m.group(1) if m else line.strip()
        lib = re.match(r'^(\S+?)\.lib\((\S+)\)$', src)
        if lib and lib.group(1)[:1] in 'GABC' and lib.group(1)[1:2] == '.':
            tag = lib.group(1)
        elif lib:
            tag = '%s.lib(%s)' % (lib.group(1), lib.group(2))
        else:
            tag = 'E.' + os.path.splitext(os.path.basename(src))[0]
        res.add((nm, tag))
    return res


class Scorer:
    def __init__(self, out):
        self.orig = json.load(open(os.path.join(out, 'orig.json')))
        self.rng = self.orig['ranges']
        self.order = list(self.rng)
        self.by_tu, self.glob_sym, self.by_addr = R.load_reports()
        self.own = {}
        for m in self.order:
            key = os.path.splitext(self.orig['cpp'][m].replace('\\', '/').split('silenthunter_root/')[-1])[0].lower()
            self.own[m] = self.by_tu.get(key, {})
        self._spans = sorted((lo, hi, m) for m in self.order for lo, hi in self.rng[m].get('.text', []))

    def owner(self, a):
        for lo, hi, m in self._spans:
            if lo <= a < hi:
                return m
        return None

    def home(self, name, m):
        for a in (self.own.get(m, {}).get(name, (None,))[0], self.glob_sym.get(name)):
            if a is not None and self.owner(a) == m:
                return a
        if name.startswith('??_E'):
            return self.home('??_G' + name[4:], m)
        return None

    def verdict(self, survivor, group, owner_of):
        """group: every name of the fold group (survivor included); owner_of: name -> member."""
        sm = owner_of.get(survivor)
        if sm not in self.rng:
            return 'library', 0.0
        homes = {n for n in group if owner_of.get(n) in self.rng and self.home(n, owner_of[n]) is not None}
        if not homes:
            return 'unknown', 0.0
        chance = len(homes) / float(len(group))
        if survivor in homes:
            return 'ok', chance
        if any(owner_of[n] == sm for n in homes):
            return 'twin', chance
        return 'race', chance


def score(fm, owner, sc):
    cnt, chance, per = {}, 0.0, {}
    for r, mem in I.groups(fm).items():
        v, c = sc.verdict(r, mem, owner)
        cnt[v] = cnt.get(v, 0) + 1
        chance += c
        per[r] = v
    return cnt, chance, per


def main(argv):
    out = os.path.abspath(argv[0])
    trials = int(argv[argv.index('--trials') + 1]) if '--trials' in argv else 0
    order = load_order(out)
    gone = discarded(out)
    secs, owner, aux = model(order, gone)
    print('%d code COMDATs (%d .text) from %d objects (%d discarded by /OPT:REF)' % (
        len(secs), sum(1 for s in secs if s['bucket'] == '.text'), len(order), sum(1 for s in secs if s.get('removed'))))
    # the node keys against the array the real link sorts (dbghook on link.exe's ICF qsort; --real-array runs it)
    arrp = os.path.join(out, 'icf_arrays.json')
    if '--real-array' in argv and not os.path.exists(arrp):
        import icfcheck
        json.dump(icfcheck.real_icf_array(out), open(arrp, 'w'))
    if os.path.exists(arrp):
        for bucket, real_keys in zip(('.text', '.text$x'), json.load(open(arrp))):
            real_keys = [tuple(x) if x else None for x in real_keys]
            mine = [(len(s['data']), len(s['relocs'])) for s in secs if s['bucket'] == bucket]
            print('%s: %d nodes in the link\'s array, %d in the model, keys equal in order: %s'
                  % (bucket, len(real_keys), len(mine), real_keys == mine))
    fm = linkicf.fold(secs, aux=aux)
    mg = I.groups(fm)
    # the real link's groups by survivor name
    real = {}
    for sel, rep in I.real_groups(out):
        m = re.search(r'\((\S+)\) from', sel)
        nm = m.group(1) if m else sel.split(' from')[0].strip("' ")
        names = set()
        for x in rep:
            m2 = re.search(r'\((\S+)\) from', x)
            names.add(m2.group(1) if m2 else x.split(' from')[0].strip("' "))
        real[nm] = names
    same = sum(1 for r in mg if r in real)
    # link.log names a deleting destructor by its ??_E alias; the model by the section's first symbol
    alias = sum(1 for r in mg if r not in real and ('??_E' + r[4:] in real or '??_G' + r[4:] in real))
    print('model: %d groups, real link: %d groups; %d model survivors are the link\'s (+%d under the ??_E / ??_G alias)'
          % (len(mg), len(real), same, alias))
    sc = Scorer(out)
    cnt, chance, per = score(fm, owner, sc)
    print('model survivors against sh3.exe: %s; a blind choice among the live copies would give %.1f ok'
          % (json.dumps(cnt, sort_keys=True), chance))
    res = {'nodes': len(secs), 'model_groups': len(mg), 'real_groups': len(real), 'same_survivor': same + alias,
           'verdicts': cnt, 'chance_ok': chance}
    by = {s['name']: s for s in secs}
    if '--orig-keys' in argv:
        rep = json.load(open(os.path.join(out, 'report.json')))
        n = 0
        saved = {}
        for m, Rm in rep['members'].items():
            for x in Rm['text'].get('size_diff', []):
                s = by.get(x['name'])
                if s is None:
                    continue
                saved[x['name']] = s['data']
                d = bytes(s['data'])
                s['data'] = (d + bytes([n & 255, n >> 8 & 255]) * x['orig'])[:x['orig']] if x['orig'] > len(d) else d[:x['orig']]
                n += 1
        fm2 = linkicf.fold(secs, aux=aux)
        cnt2, ch2, per2 = score(fm2, owner, sc)
        moved = sum(1 for r in set(per) | set(per2) if per.get(r) != per2.get(r))
        print('--orig-keys: %d non-MATCH functions at the original\'s size: %s; %d groups changed their survivor or verdict'
              % (n, json.dumps(cnt2, sort_keys=True), moved))
        res['orig_keys'] = {'functions': n, 'verdicts': cnt2, 'changed': moved}
        for nm, d in saved.items():
            by[nm]['data'] = d
    if trials:
        rnd = random.Random(1)
        dead = [k for k, s in enumerate(secs) if s.get('removed')]
        base = {r: frozenset(m) for r, m in mg.items()}
        ch, oks = [], []
        for t in range(trials):
            k = rnd.choice(dead)
            s2 = secs[:k] + secs[k + 1:]
            fm2 = linkicf.fold(s2, aux=aux)
            g2 = I.groups(fm2)
            ch.append(sum(1 for r, m in base.items() if g2.get(r) != m))
            oks.append(score(fm2, owner, sc)[0].get('ok', 0))
        ch.sort()
        print('--trials %d (one discarded node removed): groups whose survivor changes: min %d, median %d, max %d; '
              'ok count min %d, median %d, max %d' % (trials, ch[0], ch[len(ch) // 2], ch[-1], min(oks),
                                                      sorted(oks)[len(oks) // 2], max(oks)))
        res['trials'] = {'n': trials, 'changed': ch, 'ok': oks}
    json.dump(res, open(os.path.join(out, 'icf_model.json'), 'w'), indent=0)


if __name__ == '__main__':
    main(sys.argv[1:])
