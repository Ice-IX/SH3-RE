r"""union_views.py [--tsv F] [--check] [--update] [--keep]: unions whose integer / float view covers part of a pointer
on x64 (stage 3c, STAGE3C_WORKPLAN section 14).

The reconstruction keeps 1.4b's dword views of members as anonymous unions: union { int m_nXBits; float m_fX; } for
the float a function stores or compares as an int, and also int views of pointers and of structs that hold pointers
(wpn_Cannon's int m_nAmmoStore[8] over SCannonAmmoStore m_AmmoStore[4], read as m_nAmmoStore[2k + 1]: the rounds on
x86, the high half of m_pShell on x64; cmdr_AIFight's int m_nUnitsAddr over m_pUnits, 8261ec05).  On x86 such a view
hits a non-pointer or a whole pointer; on x64 it can hit half a pointer, and a store through it truncates the pointer.

The check, from the sources and two compilers:
  1. the scanner finds every union in src\silenthunter_root (comments removed, every #if branch seen; brace scopes
     give its class and namespace) and splits it into its alternatives: each declarator of the union, an anonymous
     struct (all its members together), a member of an unnamed struct type;
  2. a TU of the build that includes the union's file (the file itself for a .cpp; for a header a .cpp of a project
     that includes it, directly or through other headers, the same folder and stem first) is compiled by the VS2022
     x86 and x64 compilers with the project's build.json flags (vs2022.compile_tu, /Zs, the image build's
     STAB_ENABLED) and /d1reportAllClassLayout: the class layout gives each alternative's member offsets;
  3. the same TU is compiled again with probes appended: for each member an explicit instantiation of
     sh3u_probe<tag, decltype(&Class::member)> (names in an explicit instantiation are not access-checked), whose
     type gives the member's kind (pointer, member pointer, scalar, class, union), size and element size, written as
     the sizes of a nested struct's arrays (the layout report prints them); a class element is expanded through a
     nested struct derived from it (its layout lists the element's members, bases and vfptr included), and those
     members get probes in the next round, until no class is left;
  4. every alternative becomes a list of atoms (offset, size, pointer or not; array elements apart) on each
     architecture, and an atom of one alternative that overlaps a pointer atom of another alternative without
     covering exactly that pointer (same offset and size) on x64 while on x86 it hits no pointer or hits one
     exactly is a hit.  A pointer-sized integer (intptr_t) over a pointer is not a hit; a view that already covers
     part of a pointer on x86 (a char view of a pointer's low byte) reads the same bytes on x64 and is not a hit.
A header's unions are analysed in the TU that pass 1 found (one TU covers every union it includes) and, when that is
another module, again in the header's own folder's TU (the module's configuration, e.g. <MODULE>_EXPORTS); a union
that configuration leaves out (a client-only branch) is a note.  A union whose members no tried TU has fails.
The hits, one row per (class, view member, pointer member), are compared with the inventory
docs/modernization/X64_UNION_VIEWS.tsv (file, class, member, overlaps, x64, x86, status, users, note; rows match on
file / class / member / overlaps).  status: bug (the code uses the view on x64: users name them), safe (why), fixed
(kept on record after the fix; no longer a hit).  --check: exit 1 if a hit has no bug / safe row (a hit on a fixed
row is the bug back), or a union could not be analysed (a named union type, a union with a declarator, a local
union, a union no TU's layout has).  --update rewrites the inventory with the current hits, keeping the triage
columns and the fixed rows.  --dump prints every union's atoms.  Work files: build\union_views (removed unless
--keep).
Limits: unions only (a pointer read through a cast, `*(int *)&m_p`, or an int member that stores a pointer outside a
union is not seen: classid_casts.py / view_structs.py and the C4311 / C4302 warnings cover those); the member of a
union element that is itself a union, a bit-field and a base member hidden by a derived one of the same name are not
expanded (not met); one configuration per TU (the x64 / x86 #if branches are each compiled by their compiler).
"""
import argparse
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import classid_casts as cc  # noqa: E402

REPO = cc.REPO
GAME = cc.GAME
ROOT = os.path.join(REPO, r'src\silenthunter_root')
TESTS = os.path.join(REPO, r'src\tests')
TSV = os.path.join(REPO, r'docs\modernization\X64_UNION_VIEWS.tsv')
OUT = os.path.join(REPO, r'build\union_views')
COLS = ['file', 'class', 'member', 'overlaps', 'x64', 'x86', 'status', 'users', 'note']
KEY = ('file', 'class', 'member', 'overlaps')
ROUNDS = 6

# ---------------------------------------------------------------------------------------------------------------
# 1. the scanner


def rel_of(path):
    return os.path.relpath(path, GAME).replace('\\', '/')


def blank_pp(s):
    """preprocessor lines blanked (continuations too): every #if branch stays, the directives go"""
    out, cont = [], False
    for line in s.split('\n'):
        if cont or re.match(r'\s*#', line):
            cont = line.rstrip().endswith('\\')
            out.append(' ' * len(line))
        else:
            out.append(line)
    return '\n'.join(out)


ACCESS = re.compile(r'\b(public|private|protected)\s*:(?!:)')


def head_kind(head):
    """what a '{' opens, from the text before it: ('ns', name), ('class', name), ('anon', 'struct'|'union'),
    ('typedef', 'struct'|'union'), ('extern', ''), ('other', '')"""
    h = ACCESS.sub(' ', head).strip()
    m = re.search(r'\bnamespace\s+(\w+)\s*$', h)
    if m:
        return ('ns', m.group(1))
    if re.search(r'\bnamespace\s*$', h) or re.search(r'\bextern\s*"\s*"\s*$', h):
        return ('extern', '')
    m = re.search(r'(\btypedef\s+)?\b(class|struct|union)\b([^{;()=]*)$', h)
    if m and not re.search(r'\benum\b', h):
        rest = re.split(r'(?<!:):(?!:)', m.group(3))[0]
        rest = re.sub(r'__declspec\s*\([^)]*\)', ' ', rest)
        names = [t for t in re.findall(r'[\w:]+', rest) if t not in ('final', 'alignas')]
        if names:
            return ('class', names[-1])
        return ('typedef' if m.group(1) else 'anon', m.group(2))
    return ('other', '')


def decl_names(decl):
    """the declarator names of one member declaration (no ';'), [] for a function, typedef, static, using"""
    d = ACCESS.sub(' ', decl).strip()
    if not d or re.match(r'(typedef|static|using|friend|enum|template)\b', d) or d.startswith('~'):
        return []
    parts, depth, cur = [], 0, ''
    for ch in d:
        if ch in '(<[':
            depth += 1
        elif ch in ')>]':
            depth -= 1
        if ch == ',' and depth == 0:
            parts.append(cur)
            cur = ''
        else:
            cur += ch
    parts.append(cur)
    names = []
    for p in parts:
        p = re.sub(r'\[[^\]]*\]', '', p.split('=')[0])
        p = re.sub(r'(?<!:):(?!:)\s*\w+\s*$', '', p)        # a bit-field width
        if '(' in p:
            m = re.search(r'\(\s*(?:[\w:]+\s*::\s*)?\*+\s*(?:const\s+)?(\w+)\s*\)', p)
            if not m:
                return []        # a member function
            names.append(m.group(1))
            continue
        m = re.search(r'(\w+)\s*$', p)
        if m and m.group(1) not in ('const', 'volatile'):
            names.append(m.group(1))
    return names


def parse_members(body):
    """[(kind, names, text)] of a class / union body: kind 'decl' (one entry per declarator, names = [name]),
    'anon' (an anonymous struct: names = every member in it, nested anonymous aggregates included), 'unsupported'"""
    items, pos, n = [], 0, len(body)
    while pos < n:
        semi = body.find(';', pos)
        brace = body.find('{', pos)
        if semi < 0 and brace < 0:
            break
        if brace >= 0 and (semi < 0 or brace < semi):
            close = cc.match_close(body, brace, '{', '}')
            end = body.find(';', close)
            end = n if end < 0 else end
            head, decl = body[pos:brace], body[close:end].strip()
            k = head_kind(head)
            text = re.sub(r'\s+', ' ', body[pos:end]).strip()
            if k[0] in ('anon', 'class') and re.search(r'\b(struct|union|class)\b', ACCESS.sub(' ', head)):
                inner = parse_members(body[brace + 1:close - 1])
                if decl:
                    for name in decl_names('T ' + decl):
                        items.append(('decl', [name], text))
                elif k[0] == 'anon':
                    items.append(('anon', [x for it in inner for x in it[1]], text))
                # (a named nested type without a declarator declares no member)
            elif re.search(r'\)\s*(const\s*)?$', head.strip()) or k[0] == 'other':
                pass        # an inline member function body
            else:
                items.append(('unsupported', [], text))
            pos = end + 1
            continue
        decl = body[pos:semi]
        for name in decl_names(decl):
            items.append(('decl', [name], re.sub(r'\s+', ' ', decl).strip()))
        pos = semi + 1
    return items


def scan(roots=(ROOT,)):
    """every union of the tree: dicts file, line, scope (the enclosing names: namespaces and classes), alts
    [(label, [member names])], error (why it cannot be analysed, or '')"""
    found = []
    for root in roots:
        for dp, dn, fn in os.walk(root):
            for f in sorted(fn):
                if not f.lower().endswith(cc.EXTS):
                    continue
                p = os.path.join(dp, f)
                with open(p, encoding='latin-1') as fh:
                    raw = fh.read().replace('\r\n', '\n')
                if not re.search(r'\bunion\b', raw):
                    continue
                s = blank_pp(cc.strip_comments(raw))
                found += scan_file(rel_of(p), s)
    return found


def scan_file(rel, s):
    res, stack, last = [], [], 0      # stack: (kind, name, open index)
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        if c in ';':
            last = i + 1
        elif c == '{':
            k = head_kind(s[last:i])
            stack.append((k[0], k[1], i))
            if k == ('anon', 'union') or (k[0] == 'class' and re.search(r'\bunion\s+[\w:]+\s*$', ACCESS.sub(' ', s[last:i]))) \
                    or k == ('typedef', 'union'):
                close = cc.match_close(s, i, '{', '}')
                end = s.find(';', close)
                decl = s[close:end].strip() if end >= 0 else ''
                outer = [x for x in stack[:-1] if x[0] != 'extern']
                scope = [x[1] for x in outer if x[0] in ('ns', 'class')]
                named = [x for x in outer if x[0] != 'anon']      # an anonymous aggregate's members are its scope's
                err = ''
                if any(x[0] == 'other' for x in outer):
                    err = 'a union inside a function'
                elif any(x[0] == 'typedef' for x in outer):
                    err = 'a union inside a typedef\'d unnamed struct'
                elif k[0] != 'anon' or decl:
                    err = 'a named union type or a union with a declarator'
                elif not named or named[-1][0] != 'class':
                    err = 'an anonymous union outside a class'
                alts = []
                for kind, names, text in parse_members(s[i + 1:close - 1]):
                    if kind == 'unsupported':
                        err = err or 'an alternative the scanner cannot read: %s' % text[:60]
                    elif names:
                        alts.append((names[0] if kind == 'decl' else '{%s}' % ', '.join(names), names))
                res.append({'file': rel, 'line': s.count('\n', 0, i) + 1, 'scope': scope, 'alts': alts, 'error': err})
            last = i + 1
        elif c == '}':
            if stack:
                stack.pop()
            last = i + 1
        i += 1
    return res


# ---------------------------------------------------------------------------------------------------------------
# 2. the TUs


def tu_candidates(unions):
    """{file: [cpp paths that include it, preferred first]}"""
    files = {}
    for dp, dn, fn in os.walk(GAME):
        if os.path.basename(dp).lower() in ('build', 'x64'):
            continue
        for f in fn:
            if f.lower().endswith(cc.EXTS):
                files[os.path.join(dp, f)] = None
    by_base = {}
    for p in files:
        by_base.setdefault(os.path.basename(p).lower(), []).append(p)
    users = {}      # included path -> set(includers)
    for p in files:
        with open(p, encoding='latin-1') as fh:
            text = fh.read()
        for m in re.finditer(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', text, re.M):
            inc = m.group(1).replace('/', '\\')
            local = os.path.normpath(os.path.join(os.path.dirname(p), inc))
            targets = [local] if local in files else \
                [q for q in by_base.get(os.path.basename(inc).lower(), []) if q.lower().endswith(inc.lower().lstrip('.\\'))]
            for t in targets:
                users.setdefault(t, set()).add(p)
    out = {}
    for u in unions:
        if u['file'] in out:
            continue
        path = os.path.normpath(os.path.join(GAME, u['file']))
        if path.lower().endswith('.cpp'):
            out[u['file']] = [path]
            continue
        seen, todo, cpps = {path}, [path], set()
        while todo:
            nxt = []
            for q in todo:
                for w in users.get(q, ()):
                    if w not in seen:
                        seen.add(w)
                        (cpps.add(w) if w.lower().endswith('.cpp') else nxt.append(w))
            todo = nxt
        stem = os.path.splitext(os.path.basename(path))[0].lower()
        hdir = os.path.dirname(path)

        def pref(c):
            cs = os.path.splitext(os.path.basename(c))[0].lower()
            return (0 if cs == stem else 1, 0 if os.path.dirname(c) == hdir else 1, len(c), c)
        out[u['file']] = sorted((c for c in cpps if has_project(c)), key=pref)
    return out


def has_project(cpp):
    d = os.path.dirname(cpp)
    while len(d) > len(GAME):
        if os.path.exists(os.path.join(d, 'build.json')):
            return True
        d = os.path.dirname(d)
    return False


# ---------------------------------------------------------------------------------------------------------------
# 3. the compiles

# sh3u_probe<Tag, decltype(&Class::member)>: the member's type T (its element type E); r's arrays have the sizes kind,
# sizeof(T), sizeof(E); d derives from a class E (its layout lists E's members).  Instantiated explicitly: the names
# in an explicit instantiation are not access-checked (private members), decltype included.
PRELUDE = r'''
#include <type_traits>
template <class M> struct sh3u_mt;
template <class K, class T> struct sh3u_mt<T K::*> { typedef T type; };
struct sh3u_empty {};
template <class Tag, class MT> struct sh3u_probe {
    typedef typename sh3u_mt<MT>::type T;
    typedef std::remove_cv_t<std::remove_all_extents_t<T>> E;
    enum { kind = std::is_pointer<E>::value || std::is_member_pointer<E>::value ? 2 : std::is_class<E>::value ? 3 :
                  std::is_union<E>::value ? 4 : 1 };
    struct r { char kind[kind]; char size[sizeof(T)]; char esize[sizeof(E)]; };
    struct d : std::conditional_t<std::is_class<E>::value, E, sh3u_empty> {};
    r m_r;
    d m_d;
};
'''
KINDS = {1: 'S', 2: 'P', 3: 'C', 4: 'U'}


def probe_text(tag, scope, member):
    """the probe of scope::member (scope: a class name or a probe's element type) and the probe's own name"""
    mt = 'decltype(&%s::%s)' % (scope, member)
    return 'struct %s;\ntemplate struct sh3u_probe<%s, %s>;\n' % (tag, tag, mt), 'sh3u_probe<%s, %s>::E' % (tag, mt)


def probe_layout(rep, tag, part):
    """the layout of sh3u_probe<tag, ..>::part in a report"""
    pre, suf = 'sh3u_probe<struct %s,' % tag, '>::' + part
    for k, v in rep.items():
        if k.startswith(pre) and k.endswith(suf):
            return v[0]
    return None


def parse_report(text):
    """{class: [(offset, depth, name, owner)]} of a /d1reportAllClassLayout output; owner is the base class a member
    was listed under ('' for the class itself); {vfptr} / {vbptr} are members named so; bit-fields are left out"""
    res, cur, bases = {}, None, []
    for line in text.splitlines():
        m = re.match(r'class (.+?)\tsize\((\d+)\):', line)
        if m:
            cur = m.group(1)
            res.setdefault(cur, []).append([('(size)', int(m.group(2)))])
            bases = []
            continue
        if cur is None:
            continue
        if not line.strip():
            cur = None
            continue
        m = re.match(r'\s*(\d+)?(\.)?\t\|((?: \|)*) (.*)$', line)
        if not m:
            continue
        depth, what = len(m.group(3)) // 2, m.group(4).strip()
        bases = [b for b in bases if b[0] < depth]
        mb = re.match(r'\+--- \((?:base class|virtual base) (.+)\)$', what)
        if mb:
            bases.append((depth, mb.group(1)))
            continue
        if m.group(1) is None or m.group(2) or what.startswith('+---') or what.startswith('<alignment member>'):
            continue
        name = what.split()[-1]
        owner = bases[-1][1] if bases else ''
        res[cur][-1].append((int(m.group(1)), depth, name, owner))
    return res


class Arch:
    """the layouts of one architecture: compiles TUs with probes and turns members into atoms"""

    def __init__(self, arch, out):
        sys.path.insert(0, TESTS)
        import vs2022
        sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
        import buildlib
        self.vs, self.bl = vs2022, buildlib
        self.arch, self.out = arch, out
        self.ptr = 8 if arch == 'x64' else 4

    def compile(self, cpp, probes, name):
        """(report dict, None) or (None, error text)"""
        self.vs.set_arch(self.arch)
        src = os.path.join(self.out, '%s_%s.cpp' % (name, self.arch))
        with open(src, 'w', newline='\n') as f:
            f.write('#include "%s"\n' % cpp)
            if probes:
                f.write(PRELUDE)
                f.write(''.join(probes))
        proj_dir, cfg = self.bl.find_build_json(cpp)
        try:
            text = self.vs.compile_tu(src, proj_dir, cfg, os.path.join(self.out, 'x.obj'),
                                      ['/Zs', '/DSTAB_ENABLED', '/d1reportAllClassLayout'])
        except SystemExit as e:
            return None, '\n'.join(l for l in str(e).splitlines() if ' error ' in l)[:2000]
        return parse_report(text), None


def first(rep, cls):
    v = rep.get(cls)
    return v[0] if v else None


def analyse_tu(arch, cpp, unions, tuname):
    """atoms per union of one TU on one architecture: {union index: {alt label: [(off, size, kind, label)]}}, and
    {union index: error}"""
    rep, err = arch.compile(cpp, [], tuname)
    if err:
        return {}, {i: 'the TU does not compile (%s): %s' % (arch.arch, err.splitlines()[0] if err else '?')
                    for i in unions}
    errors, leaves = {}, {}        # leaves: (union index, alt label) -> [(tag, base offset, label)]
    probes, pinfo = [], {}         # pinfo: tag -> its element type (the scope of its members' probes)
    for i, u in unions.items():
        qual = '::'.join(u['scope'])
        lay = first(rep, qual)
        if lay is None:
            errors[i] = 'no layout of %s in %s' % (qual, rel_of(cpp))
            continue
        offs = {}
        for e in lay[1:]:
            if e[1] == 0:
                offs.setdefault(e[2], e[0])
        for label, names in u['alts']:
            lst = []
            for nm in names:
                if nm not in offs:
                    errors[i] = 'member %s of %s not in the layout of %s' % (nm, label, qual)
                    break
                tag = 'sh3u_p%d' % len(pinfo)
                text, pinfo[tag] = probe_text(tag, qual, nm)
                probes.append(text)
                lst.append((tag, offs[nm], nm))
            leaves[(i, label)] = lst
    # rounds: probe, expand class elements through tag_d, probe their members
    expand = {}        # tag -> [(child tag, offset in the element, name)] for class elements
    info = {}
    todo = list(pinfo)
    for rnd in range(ROUNDS):
        if not todo:
            break
        rep, err = arch.compile(cpp, probes, tuname)
        if err:
            return {}, {i: 'the probes do not compile (%s): %s' % (arch.arch, err) for i in unions}
        new = []
        for tag in list(pinfo):
            lay = probe_layout(rep, tag, 'r')
            if lay is None:
                raise SystemExit('union_views: no probe %s_r in the report' % tag)
            ents = sorted(e[0] for e in lay[1:])      # kind at 0, size at K, esize at K + S; the struct K + S + E
            if len(ents) != 3:
                raise SystemExit('union_views: probe %s_r has %d members' % (tag, len(ents)))
            info[tag] = (KINDS[ents[1]], ents[2] - ents[1], lay[0][1] - ents[2])
        for tag in todo:
            kind = info[tag][0]
            if kind != 'C':
                continue
            dl = probe_layout(rep, tag, 'd')
            kids, seen = [], {}
            for off, depth, name, owner in dl[1:]:
                if depth < 1:
                    continue
                if name in ('{vfptr}', '{vbptr}'):
                    kids.append(('P', off, name))
                    continue
                if name in seen:
                    kids.append(('?', off, name))      # a member hidden by a derived one of the same name
                    continue
                seen[name] = 1
                ct = 'sh3u_p%d' % len(pinfo)
                text, pinfo[ct] = probe_text(ct, pinfo[tag], name)
                probes.append(text)
                kids.append((ct, off, name))
                new.append(ct)
            expand[tag] = kids
        todo = new
    else:
        if todo:
            raise SystemExit('union_views: classes nested deeper than %d rounds in %s' % (ROUNDS, cpp))

    def atoms(tag, base, label, depth=0):
        kind, tsize, esize = info[tag]
        count = tsize // esize if esize else 1
        out = []
        for k in range(count):
            lab = label + ('[%d]' % k if count > 1 or tsize != esize else '')
            off = base + k * esize
            if kind == 'C':
                for ct, coff, cname in expand[tag]:
                    if ct == 'P':
                        out.append((off + coff, arch.ptr, 'P', lab + '.' + cname))
                    elif ct == '?':
                        out.append((off + coff, 0, '?', lab + '.' + cname))
                    else:
                        out += atoms(ct, off + coff, lab + '.' + cname, depth + 1)
            else:
                out.append((off, esize, 'P' if kind == 'P' else 'S' if kind == 'S' else '?', lab))
        return out

    res = {}
    for (i, label), lst in leaves.items():
        if i in errors:
            continue
        res.setdefault(i, {})[label] = [a for tag, off, nm in lst for a in atoms(tag, off, nm)]
    return res, errors


def partial(a, b):
    """atom a overlaps pointer atom b without being exactly it"""
    return a[0] < b[0] + b[1] and b[0] < a[0] + a[1] and not (a[0] == b[0] and a[1] == b[1])


def hits_of(alts64, alts86):
    """[(view alt, view atom label, pointer alt, pointer atom label)] of one union"""
    out = []
    for la, atoms in alts64.items():
        a86 = {x[3]: x for x in alts86.get(la, [])}
        p86 = [(lb, x) for lb, xs in alts86.items() if lb != la for x in xs if x[2] == 'P']
        for a in atoms:
            if a[2] == '?':
                continue
            for lb, bs in alts64.items():
                if lb == la:
                    continue
                for b in bs:
                    if b[2] != 'P' or not partial(a, b):
                        continue
                    x = a86.get(a[3])
                    if x is not None and any(partial(x, y) for _, y in p86):
                        continue        # already part of a pointer on x86: the same bytes on x64
                    out.append((la, a[3], lb, b[3]))
    return out


def top(label):
    return re.split(r'[\[.]', label, maxsplit=1)[0]


def squeeze(labels):
    """m_n[0], m_n[1], m_n[4] -> m_n[0,1,4]"""
    groups, order = {}, []
    for lab in labels:
        m = re.match(r'(\w+)\[(\d+)\](.*)$', lab)
        k = (m.group(1), m.group(3)) if m else (lab, None)
        if k not in groups:
            groups[k] = []
            order.append(k)
        if m:
            groups[k].append(int(m.group(2)))
    out = []
    for k in order:
        if k[1] is None:
            out.append(k[0])
        else:
            out.append('%s[%s]%s' % (k[0], ','.join(str(x) for x in sorted(set(groups[k]))), k[1]))
    return ' '.join(out)


def x86_desc(alts86, view_labels):
    """what the view atoms hit on x86"""
    atoms = {x[3]: x for xs in alts86.values() for x in xs}
    ptrs = [x for xs in alts86.values() for x in xs if x[2] == 'P']
    exact, other = [], []
    for lab in view_labels:
        a = atoms.get(lab)
        if a is None:
            continue
        p = [y for y in ptrs if y[3] != lab and y[0] == a[0] and y[1] == a[1]]
        (exact if p else other).append(lab)
    out = []
    if exact:
        out.append('%s: a whole pointer' % squeeze(exact))
    if other:
        out.append('%s: no pointer' % squeeze(other))
    return '; '.join(out)


def analyse(unions, out, log=print, dump=False):
    """(rows {key: row}, errors [text]) for the scanned unions"""
    cands = tu_candidates(unions)
    archs = {a: Arch(a, out) for a in ('x86', 'x64')}
    idx = {i: u for i, u in enumerate(unions) if not u['error']}
    errors = ['%s:%d (%s): %s' % (u['file'], u['line'], '::'.join(u['scope']) or '-', u['error'])
              for u in unions if u['error']]
    results = {}       # i -> [{arch: alts}] (one per configuration analysed)
    nt = [0]

    def run(cpp, group):
        nt[0] += 1
        log('union_views: %s (%d union(s))' % (rel_of(cpp), len(group)))
        got = {a: analyse_tu(archs[a], cpp, group, 'tu%d' % nt[0]) for a in ('x86', 'x64')}
        return {i: (got['x86'][1].get(i) or got['x64'][1].get(i), {a: got[a][0].get(i) for a in ('x86', 'x64')})
                for i in group}

    # pass 1: every union in one TU that has it (the preferred untried TU of the first pending union, with every
    # pending union it includes); a union the TU's configuration leaves out goes on to the next TU
    pending = dict(idx)
    tried = {i: set() for i in idx}
    last_err = {}
    while pending:
        i0 = min(pending)
        u0 = pending[i0]
        left = [c for c in cands.get(u0['file'], []) if c not in tried[i0]]
        if not left or len(tried[i0]) >= 4:
            errors.append('%s:%d (%s): %s' % (u0['file'], u0['line'], '::'.join(u0['scope']),
                                              last_err.get(i0, 'no TU of a project includes it')))
            del pending[i0]
            continue
        cpp = left[0]
        group = {i: u for i, u in pending.items() if cpp in cands.get(u['file'], ()) and cpp not in tried[i]}
        for i, (e, r) in run(cpp, group).items():
            tried[i].add(cpp)
            if e:
                last_err[i] = e
                continue
            results[i] = [r]
            del pending[i]
    # pass 2: a header's union also in its own folder's TU (the module's configuration: <MODULE>_EXPORTS, the DLL's
    # view of a header with a client view), when pass 1 used another; a union that configuration leaves out is noted
    second = {}
    for i in results:
        f = idx[i]['file']
        own = [c for c in cands.get(f, []) if os.path.dirname(c) == os.path.dirname(os.path.join(GAME, f))
               and not f.lower().endswith('.cpp')]
        if own and own[0] not in tried[i]:
            second.setdefault(own[0], {})[i] = idx[i]
    notes = []
    for cpp, group in sorted(second.items()):
        for i, (e, r) in run(cpp, group).items():
            if e:
                notes.append('%s:%d (%s): not in %s: %s' % (idx[i]['file'], idx[i]['line'], '::'.join(idx[i]['scope']),
                                                           rel_of(cpp), e))
            else:
                results[i].append(r)
    rows = {}
    for i, rs in results.items():
        u = idx[i]
        cls = '::'.join(u['scope'])
        groups = {}
        r = rs[0]
        if dump:
            for a in ('x86', 'x64'):
                log('%s:%d %s %s: %s' % (u['file'], u['line'], cls, a, ' | '.join(
                    '%s = %s' % (la, ' '.join('%s+%d/%d%s' % (x[3], x[0], x[1], x[2]) for x in xs))
                    for la, xs in r[a].items())))
        for la, al, lb, bl in [h for x in rs for h in hits_of(x['x64'], x['x86'])]:
            k = (u['file'], cls, top(al), top(bl))
            g = groups.setdefault(k, ([], [], u['line']))
            if al not in g[0]:
                g[0].append(al)
            if bl not in g[1]:
                g[1].append(bl)
        for k, (views, ptrs, line) in groups.items():
            rows[k] = {'file': k[0], 'class': k[1], 'member': k[2], 'overlaps': k[3], 'line': line,
                       'x64': '%s over part of %s' % (squeeze(views), squeeze(ptrs)),
                       'x86': x86_desc(r['x86'], views)}
    return rows, errors, notes, len(results), nt[0]


# ---------------------------------------------------------------------------------------------------------------
# 4. the inventory


def read_tsv(path):
    rows = {}
    if os.path.exists(path):
        with open(path, encoding='utf-8', newline='') as f:
            lines = [l.rstrip('\r\n') for l in f if l.strip()]
        head = lines[0].split('\t') if lines else COLS
        for l in lines[1:]:
            v = l.split('\t')
            r = dict(zip(head, v + [''] * (len(head) - len(v))))
            rows[tuple(r[k] for k in KEY)] = r
    return rows


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--tsv', default=TSV)
    ap.add_argument('--root', default=ROOT, help='the tree to scan (default src\\silenthunter_root)')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--update', action='store_true')
    ap.add_argument('--keep', action='store_true', help='keep build\\union_views')
    ap.add_argument('--out', default=OUT)
    ap.add_argument('--dump', action='store_true', help='print the atoms of every union on x86 and x64')
    a = ap.parse_args(argv)
    unions = scan([a.root])
    os.makedirs(a.out, exist_ok=True)
    try:
        rows, errors, notes, done, nt = analyse(unions, a.out, dump=a.dump)
    finally:
        if not a.keep:
            shutil.rmtree(a.out, ignore_errors=True)
    inv = read_tsv(a.tsv)
    # a hit needs a bug / safe row; a hit on a row marked fixed is the bug back
    new = [k for k in sorted(rows) if inv.get(k, {}).get('status', '') not in ('bug', 'safe')]
    stale = [k for k in inv if k not in rows and inv[k].get('status') != 'fixed']
    by = {}
    for k in rows:
        st = inv.get(k, {}).get('status', '') or '(none)'
        by[st] = by.get(st, 0) + 1
    fixed = sum(1 for k in inv if k not in rows and inv[k].get('status') == 'fixed')
    print('union_views: %d union(s), %d analysed in %d TU(s) on x86 and x64; %d hit(s): %s; %d fixed on record; '
          '%d cannot be analysed' % (len(unions), done, nt, len(rows), ', '.join('%s %d' % kv for kv in sorted(by.items())) or '-',
                                     fixed, len(errors)))
    for k in sorted(rows):
        r = rows[k]
        st = inv.get(k, {}).get('status', '')
        print('%s %s:%d %s::%s / %s: x64 %s; x86 %s' % ('AGAIN (row says fixed)' if st == 'fixed' else 'NEW' if k in new else st,
                                                    r['file'], r['line'],
                                                    r['class'], r['member'], r['overlaps'], r['x64'], r['x86']))
    for e in errors:
        print('CANNOT ANALYSE %s' % e)
    for e in notes:
        print('note: %s' % e)
    for k in stale:
        print('inventory row no longer a hit (fixed? set status fixed): %s' % ' / '.join(k))
    if a.update:
        with open(a.tsv, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\t'.join(COLS) + '\n')
            keys = sorted(set(rows) | {k for k in inv if inv[k].get('status') == 'fixed'})
            for k in keys:
                r = dict(inv.get(k, {}))
                r.update({c: rows[k][c] for c in ('file', 'class', 'member', 'overlaps', 'x64', 'x86')} if k in rows else {})
                f.write('\t'.join(r.get(c, '').replace('\t', ' ') for c in COLS) + '\n')
    if a.check and (new or errors):
        print('FAIL: %d hit(s) without a bug / safe row in %s, %d union(s) not analysed'
              % (len(new), os.path.relpath(a.tsv, REPO), len(errors)))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
