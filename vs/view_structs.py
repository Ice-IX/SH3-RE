r"""view_structs.py [--tsv F] [--check] [--update]: structs that describe memory another module or type owns (stage 3c,
STAGE3C_WORKPLAN section 13, check 2).

A "view" is a local declaration of someone else's object: sh3.exe's *_decls.h / *_ext.h / _pending_*.h headers, a
struct whose comment calls it a view or names the real type, the same class name declared with a body in two
modules, a struct read through a cast of an owned void * / integer member or a message parameter.  On x86 a view's
offsets match the owner's by construction (the reconstruction checked them against the binary); on x64 they match
only if both sides are laid out alike, which a pad or an int standing for a pointer breaks (GameInfoSensor's STorpA0,
fd417819; scene.cpp's SFogUserData, section 13).

This script finds the candidates (comments removed, every #if branch seen):
  * decls     - every class / struct with a body in a *_decls.h, *_ext.h, _pending_*.h or *Stub*.h header;
  * comment   - a class / struct whose head line or the comment lines just above it say "view" or name another
                module's file or image (Foo.act, Foo.dll, Module/File.h) or "x86 +0x..";
  * duplicate - a class name declared with a body in files of two different modules;
  * cast      - a struct declared in a .cpp file that is the target of a cast of a member / message parameter
                ((S *)m_x, (S *)p1, (S *)this->m_x, (S *)obj->m_x).
and reports them against the inventory docs/modernization/X64_VIEW_STRUCTS.tsv (view, file, reasons, owner, check,
note).  `check` says how the view is tied to its owner on x86 and x64: FOREIGN / FOREIGN_VIRTUAL (layout/run_views.py
compiles both and compares the members' offsets or vftable slots), real-header (the owner's header is included, no
view left), assert (a compile-time check in the source), neutral (no pointer-sized or padded member: the same layout on
both architectures, and the owner's members up to the ones read are not pointer-sized either), not-a-view (the
module's own type, an interface it defines, a plain data record), x86-only (the code does not build for x64).
--check: exit 1 if a candidate has no inventory row with a check.  --update rewrites the inventory, keeping the
columns after `reasons`.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import classid_casts as cc  # noqa: E402

REPO = cc.REPO
GAME = cc.GAME
TSV = os.path.join(REPO, r'docs\modernization\X64_VIEW_STRUCTS.tsv')
COLS = ['view', 'file', 'reasons', 'owner', 'check', 'note']
DECLS = re.compile(r'(_decls\.h|_ext\.h|^_pending_\w*\.h|Stub\w*\.h)$', re.I)


def module(rel):
    return rel.split(os.sep)[0]


def candidates(t):
    mods = {d for d in os.listdir(GAME) if os.path.isdir(os.path.join(GAME, d))}
    found = {}      # (name, rel) -> set(reasons)
    bodies = {}     # name -> {module: rel}

    def add(name, rel, why):
        found.setdefault((name, rel.replace('\\', '/')), set()).add(why)

    for rel, s in t.files.items():
        raw_lines = t.raw[rel].split('\n')
        for m in t.HEAD.finditer(s):
            name = m.group(2)
            if name in ('public', 'private', 'protected'):
                continue
            bodies.setdefault(name, {}).setdefault(module(rel), rel)
            if DECLS.search(os.path.basename(rel)):
                add(name, rel, 'decls')
            ln = cc.lineno(s, m.start())
            ctx = raw_lines[ln - 1:ln]
            k = ln - 2
            while k >= 0 and k >= ln - 4 and raw_lines[k].lstrip().startswith('//'):
                ctx.insert(0, raw_lines[k])
                k -= 1
            text = ' '.join(ctx)
            words = re.findall(r'\b(\w+)(?:\.act|\.dll|/\w+\.h)\b', text)
            if re.search(r'\bviews?\b', text, re.I) and not re.search(r'\b(DLL|client) view\b', text) \
                    or any(w in mods and w != module(rel) or w.lower() in ('kernel', 'sh3sim', 'sound') and w.lower() != module(rel).lower() for w in words) \
                    or re.search(r'\bx86 \+0x', text):
                add(name, rel, 'comment')
    for name, where in bodies.items():
        if len(where) > 1:
            for mod, rel in where.items():
                add(name, rel, 'duplicate')
    # casts of members / message parameters to a struct declared in a .cpp
    local = {}
    for rel, s in t.files.items():
        if rel.lower().endswith('.cpp'):
            for m in t.HEAD.finditer(s):
                local.setdefault(m.group(2), rel)
    rx = re.compile(r'\(\s*(?:const\s+)?(\w+)\s*\*\s*\)\s*(?!this\b|new\b)[\w(&*]')
    for rel, s in t.files.items():
        for m in rx.finditer(s):
            name = m.group(1)
            if name in local and local[name] == rel:
                add(name, rel, 'cast')
    # a struct whose first member is a pad array: a view that skips to the members it reads
    for rel, s in t.files.items():
        for m in t.HEAD.finditer(s):
            if re.match(r'\s*(?:unsigned\s+)?(?:char|BYTE)\s+_\w*\s*\[', s[m.end():m.end() + 80]):
                add(m.group(2), rel, 'pad-first')
    return found


def run_views_entries(t, found):
    """{(view, file): 'FOREIGN' / 'FOREIGN_VIRTUAL'} for the views layout/run_views.py checks; they are added to found
    (reason run_views).  The view's file: where its class is declared in the module of the view's TU."""
    sys.path.insert(0, os.path.join(REPO, r'src\tests\layout'))
    sys.path.insert(0, os.path.join(REPO, r'src\tests'))
    import run_views as rv
    out = {}
    for kind, entries, vi, ci in (('FOREIGN', rv.FOREIGN, 1, 2), ('FOREIGN_VIRTUAL', rv.FOREIGN_VIRTUAL, 1, 2)):
        for e in entries:
            name = e[ci]
            mods = {h.split('\\')[0] for h in e[vi] if not h.startswith(('<', '#'))} - {'Kernel'} or {'Kernel'}
            for rel in sorted(t.where.get(name, ())):
                if module(rel) in mods:
                    k = (name, rel.replace('\\', '/'))
                    found.setdefault(k, set()).add('run_views')
                    if out.get(k) != 'FOREIGN':
                        out[k] = kind
    return out


def read_tsv(path):
    rows = {}
    if os.path.exists(path):
        with open(path, encoding='utf-8', newline='') as f:
            lines = [l.rstrip('\r\n') for l in f if l.strip()]
        head = lines[0].split('\t') if lines else COLS
        for l in lines[1:]:
            v = l.split('\t')
            r = dict(zip(head, v + [''] * (len(head) - len(v))))
            rows[(r['view'], r['file'])] = r
    return rows


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--tsv', default=TSV)
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--update', action='store_true')
    a = ap.parse_args(argv)
    t = cc.Tree([GAME])
    found = candidates(t)
    auto = run_views_entries(t, found)
    inv = read_tsv(a.tsv)
    for k, how in auto.items():       # layout/run_views.py checks it: that is its check unless the inventory says more
        if not inv.get(k, {}).get('check'):
            inv.setdefault(k, {'view': k[0], 'file': k[1]})['check'] = how
    new = [k for k in sorted(found) if not inv.get(k, {}).get('check')]
    checks = {}
    for k in found:
        c = inv.get(k, {}).get('check', '') or '(none)'
        checks[c.split(' ')[0]] = checks.get(c.split(' ')[0], 0) + 1
    print('view_structs: %d candidate view(s); by check: %s; %d without one'
          % (len(found), ', '.join('%s %d' % kv for kv in sorted(checks.items())), len(new)))
    for k in new:
        print('NEW %s (%s): %s' % (k[0], k[1], ', '.join(sorted(found[k]))))
    stale = [k for k in inv if k not in found]
    for k in stale:
        if inv[k].get('check', '').startswith('real-header'):
            continue        # a view removed (the owner's header used instead), kept on record
        print('inventory row no longer a candidate: %s (%s) %s' % (k[0], k[1], inv[k].get('check', '')))
    if a.update:
        with open(a.tsv, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\t'.join(COLS) + '\n')
            keys = sorted(set(found) | {k for k in stale if inv[k].get('check', '').startswith(('real-header', 'removed'))},
                          key=lambda k: (k[1], k[0]))
            for k in keys:
                r = dict(inv.get(k, {}))
                r['view'], r['file'] = k
                r['reasons'] = ','.join(sorted(found.get(k, ['(gone)'])))
                f.write('\t'.join(r.get(c, '').replace('\t', ' ') for c in COLS) + '\n')
    if a.check and new:
        print('FAIL: %d candidate view(s) without a check in %s' % (len(new), os.path.relpath(a.tsv, REPO)))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
