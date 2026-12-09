"""literal_sizes.py [--probe] [--apply] [--only SUBSTR]: memset / memcpy / memmove / memcmp / strncpy / strncat
calls with a literal size whose destination is an object (`&x`) or an array (`m_name`, `p->ID`): the literal
becomes `sizeof(x)` (cleanup C4).

* `&x`: x is an object, sizeof(x) is its size.
* a plain name or member path: only if it is an array, which --probe proves per TU with a compile in which the
  literal is `sizeof(EngLitArr_(x))` (a template taking only arrays); sites in headers are listed, not probed.
* anything else (a cast, pointer arithmetic, a call, a macro) stays.

Whether sizeof(x) equals the literal is NOT checked here: build and run v1_compare.py; a site whose function
changed (a range clear across members, `strncpy(d, s, sizeof - 1)`) is put back by hand or with --revert FILE:LINE.
The probe result is kept in build/cleanup_sizes.json; --apply uses it.  Line endings are kept.

--verify: the sites done (literal_sizes_sites.json, per file in file order: destination, old literal) are compiled
with each `sizeof(x)` as `sizeof(char[sizeof(x) == LIT ? 1 : -1]) * sizeof(x)`: a size that is no longer the
literal fails to compile (run it again before the x64 build; a header through the first TU that includes it).
"""
import argparse
import glob
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prop_offsets as po  # noqa: E402

sys.path.insert(0, os.path.join(po.WT, 'vs'))
import vs_toolset  # noqa: E402

SRC = os.path.join(po.WT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
STATE = os.path.join(po.WT, 'build', 'cleanup_sizes.json')
SITES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'literal_sizes_sites.json')
CALL = re.compile(r'\b(memset|memcpy|memmove|memcmp|strncpy|strncat)\(')
PATH = r'[A-Za-z_]\w*(?:\[\w+\]|\.\w+|->\w+)*'
PROBE = 'template <class T, unsigned N> char (&EngLitArr_(T (&)[N]))[N * sizeof(T)];'


def args_of(s, i):
    """the argument texts of the call whose '(' is at i, and the index after ')'; None if unbalanced on the line."""
    depth, cur, out, j = 0, '', [], i + 1
    while j < len(s):
        ch = s[j]
        if ch in '\n;':
            return None
        if ch in '([':
            depth += 1
        elif ch in ')]':
            if depth == 0 and ch == ')':
                out.append(cur)
                return out, j + 1
            depth -= 1
        elif ch == '"':
            k = j + 1
            while k < len(s) and s[k] != '"':
                k += 2 if s[k] == '\\' else 1
            cur += s[j:k + 1]
            j = k + 1
            continue
        if ch == ',' and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
        j += 1
    return None


def sites(text):
    """[(start of the size argument, its end, kind, x)]"""
    out = []
    for m in CALL.finditer(text):
        line_start = text.rfind('\n', 0, m.start()) + 1
        line = text[line_start:m.start()].lstrip()
        if line.startswith(('#define', '//', '*')):
            continue
        r = args_of(text, m.end() - 1)
        if not r or len(r[0]) != 3:
            continue
        a, end = r
        size = a[2].strip()
        if not re.fullmatch(r'0x[0-9a-fA-F]+|\d+', size):
            continue
        d = a[0].strip()
        if m.group(1) == 'memcmp' and a[1].strip().startswith('"'):
            continue                    # a prefix compare with a string literal
        mo = re.fullmatch(r'&\s*(%s)' % PATH, d)
        mp = re.fullmatch(PATH, d)
        if mo:
            kind, x = 'obj', mo.group(1)
        elif mp and d != 'this':
            kind, x = 'arr', d
        else:
            continue
        s_start = text.rindex(size, 0, end - 1)
        out.append((s_start, s_start + len(size), kind, x, size))
    return out


def line_of(text, pos):
    return text.count('\n', 0, pos) + 1


def files(only):
    fs = []
    for ext in ('cpp', 'CPP', 'h'):
        fs += glob.glob(os.path.join(SRC, '**', '*.' + ext), recursive=True)
    fs = sorted(set(os.path.normcase(f) for f in fs))
    return [f for f in fs if not only or only.lower() in f.lower()]


def verify(tool):
    sites_by_file = json.load(open(SITES))
    cmds = po.commands()
    fails = 0
    for rel, items in sorted(sites_by_file.items()):
        p = os.path.join(SRC, rel)
        orig = open(p, 'rb').read()
        t = orig.decode('latin-1')
        found = []
        for m in CALL.finditer(t):
            r = args_of(t, m.end() - 1)
            if r and len(r[0]) == 3:
                ms = re.fullmatch(r'\s*sizeof\((%s)\)\s*' % PATH, r[0][2])
                if ms and ms.group(1) in {x for x, _ in items}:
                    st = t.index('sizeof(', t.rindex(r[0][2], 0, r[1]))
                    found.append((st, st + len('sizeof(%s)' % ms.group(1)), ms.group(1)))
        if [f[2] for f in found] != [x for x, _ in items]:
            print('STALE %s: the list has %s, the file %s' % (rel, [x for x, _ in items], [f[2] for f in found]))
            fails += 1
            continue
        for (st, en, x), (_, lit) in sorted(zip(found, items), reverse=True):
            t = t[:st] + '(sizeof(char[(sizeof(%s) == (%s)) ? 1 : -1]) * sizeof(%s))' % (x, lit, x) + t[en:]
        tu = os.path.normcase(os.path.abspath(p))
        if tu not in cmds:
            name = os.path.basename(p).lower().encode()
            tus = sorted(c for c in cmds if name in open(c, 'rb').read().lower())
            if not tus:
                print('NO TU %s' % rel)
                fails += 1
                continue
            tu = tus[0]
        open(p, 'wb').write(t.encode('latin-1'))
        try:
            rc, out = po.cl(tu, ['/Zs'], tool)
        finally:
            open(p, 'wb').write(orig)
        print('%s %s (%d sites, via %s)' % ('OK  ' if rc == 0 else 'FAIL', rel, len(items), os.path.basename(tu)))
        if rc:
            fails += 1
            print('\n'.join(l for l in out.splitlines() if 'error' in l)[:1500])
    print('verify: %d failure(s)' % fails)
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--probe', action='store_true')
    ap.add_argument('--apply', action='store_true')
    ap.add_argument('--only')
    ap.add_argument('--include', action='append', default=[], help='a folder appended to INCLUDE (D3D TUs)')
    ap.add_argument('--verify', action='store_true', help='compile-check the sites done (literal_sizes_sites.json)')
    ap.add_argument('--revert', action='append', default=[], help='FILE:LINE (relative to src), after --apply')
    a = ap.parse_args()

    if a.revert:
        for r in a.revert:
            f, ln = r.rsplit(':', 1)
            p = os.path.join(SRC, f)
            b = open(p, 'rb').read().decode('latin-1')
            L = b.split('\n')
            k = int(ln) - 1
            m = list(re.finditer(r'sizeof\((%s)\)' % PATH, L[k]))
            st = json.load(open(STATE))
            lit = [s for s in st['applied'] if s[0] == f and s[1] == int(ln)]
            if len(m) != 1 or len(lit) != 1:
                sys.exit('%s: %d sizeof on the line, %d applied sites' % (r, len(m), len(lit)))
            L[k] = L[k][:m[0].start()] + lit[0][3] + L[k][m[0].end():]
            open(p, 'wb').write('\n'.join(L).encode('latin-1'))
            print('reverted', r)
        return 0

    if a.verify:
        tool = vs_toolset.toolset()
        for d in a.include:
            tool['env']['INCLUDE'] = tool['env'].get('INCLUDE', '') + ';' + d
        return verify(tool)

    state = json.load(open(STATE)) if os.path.exists(STATE) else {'arrays': {}, 'applied': []}
    tool = vs_toolset.toolset()
    for d in a.include:
        tool['env']['INCLUDE'] = tool['env'].get('INCLUDE', '') + ';' + d
    cmds = po.commands()
    plan = []
    for f in files(a.only):
        text = open(f, 'rb').read().decode('latin-1')
        ss = sites(text)
        if not ss:
            continue
        rel = os.path.relpath(f, os.path.normcase(SRC))
        for st, en, kind, x, size in ss:
            key = '%s:%d:%s' % (rel, line_of(text, st), x)
            plan.append((f, rel, st, en, kind, x, size, key))
        if a.probe:
            arr = [p for p in ss if p[2] == 'arr']
            if not arr:
                continue
            if os.path.normcase(os.path.abspath(f)) not in cmds:
                for p in arr:
                    print('  not probed (no TU command line: a header): %s:%d %s' % (rel, line_of(text, p[0]), p[3]))
                continue

            def probe(group):
                t = text
                for st, en, kind, x, size in sorted(group, reverse=True):
                    t = t[:st] + 'sizeof(EngLitArr_(%s))' % x + t[en:]
                tmp = os.path.splitext(f)[0] + '__lit_probe' + os.path.splitext(f)[1]
                open(tmp, 'wb').write((PROBE + '\n' + t).encode('latin-1'))
                cmds[os.path.normcase(os.path.abspath(tmp))] = cmds[os.path.normcase(os.path.abspath(f))]
                try:
                    rc, out = po.cl(tmp, ['/Zs'], tool)
                finally:
                    os.remove(tmp)
                return rc == 0

            ok = probe(arr)
            for p in arr:
                key = '%s:%d:%s' % (rel, line_of(text, p[0]), p[3])
                state['arrays'][key] = ok or probe([p])
            print('%s: %d array sites probed, %d arrays' % (rel, len(arr), sum(
                state['arrays']['%s:%d:%s' % (rel, line_of(text, p[0]), p[3])] for p in arr)))
    if a.probe:
        json.dump(state, open(STATE, 'w'), indent=1, sort_keys=True)

    todo = [p for p in plan if p[4] == 'obj' or state['arrays'].get(p[7])]
    print('%d sites, %d to change (%d objects, %d arrays)' % (len(plan), len(todo), sum(p[4] == 'obj' for p in todo),
                                                              sum(p[4] == 'arr' for p in todo)))
    if not a.apply:
        for p in plan:
            print('  %-6s %-5s %s  -> sizeof(%s) (was %s)' % (
                'change' if p in todo else 'leave', p[4], p[7].rsplit(':', 1)[0], p[5], p[6]))
        return 0
    by_file = {}
    for p in todo:
        by_file.setdefault(p[0], []).append(p)
    for f, ps in by_file.items():
        t = open(f, 'rb').read().decode('latin-1')
        for _, rel, st, en, kind, x, size, key in sorted(ps, key=lambda p: -p[2]):
            assert t[st:en] == size
            t = t[:st] + 'sizeof(%s)' % x + t[en:]
            state['applied'].append([rel, line_of(t, st), x, size])
        open(f, 'wb').write(t.encode('latin-1'))
    json.dump(state, open(STATE, 'w'), indent=1, sort_keys=True)
    print('applied in %d files' % len(by_file))
    return 0


if __name__ == '__main__':
    sys.exit(main())
