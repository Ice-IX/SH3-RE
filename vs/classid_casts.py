r"""classid_casts.py [--tsv F] [--check] [--all]: class-ID lookups whose result is used as an unrelated type (stage 3c,
STAGE3C_WORKPLAN section 13, check 1).

The "foreign view" bug class: code looks an object up by class ID (FindByID(0, ID, ..), FindSubObjectByID,
HFindByID, SimFindCtl, SimFindCtlHere, ShipFind, ShipFindAll, SubFind, HydroFind, FindInHierarchy, FindCtl,
FindController) and then reads it through a
type that is neither the class with that ID nor one of its bases.  On x86 the offsets it reads may coincide with the
real class's; on x64 they need not (EvLaunch.cpp read amun_Torpedo's m_pTargetInfo as sObject::renderControllers,
8f4af865).

From the sources (comments removed, every #if branch seen):
  * class ID -> class: GetClassID() { return X; } bodies (in-class or Class::GetClassID), IsKindOf bodies
    `id == X || Base::IsKindOf(id)`, TRuntime<Class, ID, Base, ..> bases and function-like macros that declare a
    class with an ID (SIM_WEAPON_NET); X resolved through the file's #defines / enums, its includes, then the whole
    tree.  Runtime-class objects (sRuntimeClass descendants, which return their instances' ID) are left out.  A
    class without its own GetClassID has its first base's ID.
  * the inheritance graph from class / struct heads (typedef'd template bases resolved).
  * every lookup with a constant class ID; its result type: a cast around the call ((T *), static_cast /
    reinterpret_cast), else the declared type of the variable or member it is assigned to, and then the casts of
    that variable in the following lines (best effort).  Also `R->IsKindOf(ID)` followed (same statement or the next
    lines) by a cast `(T *)R`.
A use is a hit when T is a class of the tree but neither a class with that ID (or a descendant that keeps it) nor a
base of one (a base reached only through a second base counts as a hit too: the cast does not adjust the pointer).

--tsv F (default docs/modernization/X64_CLASSID_CASTS.tsv) is the triage: file, line, id, found class, cast type, kind,
status (bug-fixed / harmless / false-positive), note.  Rows match on (file, id, found, cast type, kind): line numbers
may move.  --check: exit 1 if a hit has no triage row with a status (the test, src/tests/Modernization/
run_classid_casts.py).  --update rewrites the TSV with the current hits, keeping the triage columns.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))
GAME = os.path.join(REPO, r'src\silenthunter_root\silenthunter3\src')
LIBINC = os.path.join(REPO, r'src\silenthunter_root\lib\include')
TSV = os.path.join(REPO, r'docs\modernization\X64_CLASSID_CASTS.tsv')
EXTS = ('.h', '.hpp', '.cpp', '.inl', '.c')
# lookup name -> (index of the class-ID argument, member call only / free call only / either, first argument must be 0)
LOOKUPS = {
    'FindByID': (1, 'member', True),
    'FindSubObjectByID': (1, 'member', True),
    'HFindByID': (1, 'member', True),
    'SimFindCtl': (1, 'free', False),
    'SimFindCtlHere': (1, 'free', False),
    'ShipFind': (1, 'free', False),
    'ShipFindAll': (1, 'free', False),
    'SubFind': (1, 'free', False),
    'HydroFind': (1, 'free', False),
    'FindInHierarchy': (1, 'free', False),     # StateMachineCtl/ObjFind.cpp
    'FindCtl': (1, 'free', False),             # Utils/ObjectUtils.cpp
}
# FindController: ElasticPendulum's free FindController(id, obj, running); Sim's CSimMgr::FindController(obj, id, p)
PRIM = {'void', 'char', 'int', 'unsigned', 'short', 'long', 'float', 'double', 'bool', 'BYTE', 'WORD', 'DWORD',
        'intptr_t', 'uintptr_t', 'size_t', 'UINT', 'INT_PTR', 'UINT_PTR', 'DWORD_PTR', 'LONG_PTR', 'uint8_t',
        'int8_t', 'uint32_t', 'int32_t', 'signed'}


def strip_comments(s):
    """s with comments and string / char literals blanked (newlines kept)."""
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c == '/' and i + 1 < n and s[i + 1] == '/':
            j = s.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i))
            i = j
        elif c == '/' and i + 1 < n and s[i + 1] == '*':
            j = s.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', s[i:j]))
            i = j
        elif c in '"\'':
            j = i + 1
            while j < n and s[j] != c and s[j] != '\n':
                j += 2 if s[j] == '\\' else 1
            j = min(j + 1, n)
            out.append(c + re.sub(r'[^\n]', ' ', s[i + 1:j - 1]) + (c if j - 1 > i else ''))
            i = j
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def match_close(s, i, o='(', c=')'):
    """index after the bracket closing the one at s[i]"""
    d = 0
    for j in range(i, len(s)):
        if s[j] == o:
            d += 1
        elif s[j] == c:
            d -= 1
            if d == 0:
                return j + 1
    return len(s)


def match_open(s, j, o='(', c=')'):
    """index of the bracket opening the one closing at s[j]"""
    d = 0
    for i in range(j, -1, -1):
        if s[i] == c:
            d += 1
        elif s[i] == o:
            d -= 1
            if d == 0:
                return i
    return 0


def split_args(s):
    out, d, cur = [], 0, ''
    for ch in s:
        if ch in '(<[':
            d += 1
        elif ch in ')>]':
            d -= 1
        if ch == ',' and d == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


class Tree:
    def __init__(self, roots):
        self.files = {}         # rel path -> stripped text
        self.raw = {}
        for root in roots:
            for dp, dn, fn in os.walk(root):
                for f in fn:
                    if f.lower().endswith(EXTS):
                        p = os.path.join(dp, f)
                        rel = os.path.relpath(p, GAME)
                        with open(p, encoding='latin-1') as fh:
                            raw = fh.read().replace('\r\n', '\n')
                        self.raw[rel] = raw
                        self.files[rel] = strip_comments(raw)
        self.lower = {k.lower(): k for k in self.files}
        self.defs = {}          # rel -> {name: value}
        self.alldefs = {}       # name -> set(values)
        self.fmacros = []       # (name, params, body)
        self.includes = {}
        self.bases = {}         # class -> [bases] (union over declarations, in order)
        self.ids = {}           # class -> set of ids (own)
        self.where = {}         # class -> set of rel files declaring it with a body
        self.typedefs = {}      # name -> type text
        self.kbases = {}        # class -> bases named by its IsKindOf body
        self.cenums = {}        # class -> {enum constant: value} declared in its body
        for rel, s in self.files.items():
            self._scan_pp(rel, s)
        for _ in range(2):      # the second pass sees every class's enums and typedefs
            for rel, s in self.files.items():
                self._scan_classes(rel, s)
        self._scan_macro_classes()

    # --- preprocessor-level facts ---
    def _scan_pp(self, rel, s):
        d = {}
        inc = []
        lines = s.split('\n')
        i = 0
        while i < len(lines):
            line = lines[i]
            full = line
            while full.rstrip().endswith('\\') and i + 1 < len(lines):
                i += 1
                full = full.rstrip()[:-1] + ' ' + lines[i]
            m = re.match(r'\s*#\s*define\s+(\w+)(\([^)]*\))?\s*(.*)$', full)
            if m:
                if m.group(2):
                    self.fmacros.append((m.group(1), [p.strip() for p in m.group(2)[1:-1].split(',')], m.group(3)))
                else:
                    v = self.lit(m.group(3))
                    if v is not None:
                        d[m.group(1)] = v
                        self.alldefs.setdefault(m.group(1), set()).add(v)
            i += 1
        for m in re.finditer(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', self.raw[rel], re.M):    # (s has the strings blanked)
            if re.match(r'[ \t]*#', s[m.start():m.start() + 40]):     # not inside a comment
                inc.append(m.group(1))
        for m in re.finditer(r'\benum\b[^{;]*\{([^}]*)\}', s):
            for e in re.finditer(r'(\w+)\s*=\s*([^,]+)', m.group(1)):
                v = self.lit(e.group(2))
                if v is not None:
                    d.setdefault(e.group(1), v)
                    self.alldefs.setdefault(e.group(1), set()).add(v)
        for m in re.finditer(r'\bstatic\s+const\s+(?:unsigned\s+)?(?:int|long|DWORD|unsigned)\s+(\w+)\s*=\s*([^;]+);', s):
            v = self.lit(m.group(2))
            if v is not None:
                d.setdefault(m.group(1), v)
                self.alldefs.setdefault(m.group(1), set()).add(v)
        self.defs[rel] = d
        self.includes[rel] = inc

    @staticmethod
    def lit(t):
        t = t.strip()
        t = re.sub(r'^\(\s*(?:int|unsigned(?:\s+int)?|DWORD|unsigned\s+long)\s*\)\s*', '', t)
        t = t.strip()
        while t.startswith('(') and t.endswith(')') and match_close(t, 0) == len(t):
            t = t[1:-1].strip()
        m = re.match(r'^(0[xX][0-9a-fA-F]+|\d+)[uUlL]*$', t)
        if m:
            return int(m.group(1), 0) & 0xFFFFFFFF
        return None

    def resolve_inc(self, rel, name):
        d = os.path.dirname(rel)
        for base in (d, '', 'Kernel', os.path.dirname(d)):
            k = os.path.normpath(os.path.join(base, name)).lower()
            if k in self.lower:
                return self.lower[k]
        for k in self.lower:      # a module include dir
            if k.endswith('\\' + name.replace('/', '\\').lower()):
                return self.lower[k]
        return None

    def visible(self, rel):
        """rel and its transitive includes"""
        seen, todo = [], [rel]
        while todo:
            r = todo.pop()
            if r in seen or r is None:
                continue
            seen.append(r)
            for n in self.includes.get(r, []):
                todo.append(self.resolve_inc(r, n))
        return seen

    def value(self, rel, expr, cls=None):
        """the integer value of a class-ID expression in file rel, or None"""
        v = self.lit(expr)
        if v is not None:
            return v
        e = expr.strip()
        e = re.sub(r'^\(\s*(?:int|unsigned(?:\s+int)?|DWORD)\s*\)\s*', '', e).strip()
        m = re.match(r'^(?:(\w+)::)?(\w+)$', e)
        if not m:
            return None
        name = m.group(2)
        for c in (m.group(1), cls):
            if c and name in self.cenums.get(c, {}):
                return self.cenums[c][name]
        for r in self.visible(rel):
            if name in self.defs.get(r, {}):
                return self.defs[r][name]
        vals = self.alldefs.get(name, set())
        if len(vals) == 1:
            return next(iter(vals))
        return None

    # --- classes ---
    HEAD = re.compile(r'\b(class|struct)\s+(?:__declspec\s*\([^)]*\)\s*)?(?:[A-Z][A-Z0-9_]*\s+)?(\w+)\s*(?:final\s*)?'
                      r'(:\s*[^;{()]*(?:<[^;{]*>[^;{()]*)*)?\{')

    def _base_names(self, text, rel, cls):
        out = []
        for b in split_args(text):
            b = re.sub(r'\b(public|private|protected|virtual)\b', '', b).strip()
            out += self._resolve_base(b, rel, cls)
        return out

    def _resolve_base(self, b, rel, cls):
        b = self.typedefs.get(b, b)
        m = re.match(r'(?:\w+::)*(\w+)\s*<(.*)>$', b, re.S)
        if m:
            args = split_args(m.group(2))
            if len(args) >= 3 and re.match(r'(?:\w+::)*%s\b' % re.escape(cls), args[0]) and self.value(rel, args[1], cls) is not None:   # TRuntime<Class, ID, Base, ..>, TRuntimeCtl, TConfiguratorCtl's
                v = self.value(rel, args[1], cls)
                if v is not None:
                    self.ids.setdefault(cls, set()).add(v)
                return self._resolve_base(args[2], rel, cls)
            return [m.group(1)]
        m = re.match(r'(?:\w+::)*(\w+)$', b)
        return [m.group(1)] if m else []

    def _scan_classes(self, rel, s):
        for m in re.finditer(r'\btypedef\s+([^;]+?)\s+(\w+)\s*;', s):
            if '<' in m.group(1) or re.match(r'^(?:\w+::)*\w+$', m.group(1).strip()):
                self.typedefs.setdefault(m.group(2), re.sub(r'\s+', ' ', m.group(1).strip()))
        spans = []
        for m in self.HEAD.finditer(s):
            cls = m.group(2)
            if cls in ('public', 'private', 'protected'):
                continue
            body0 = m.end() - 1
            body1 = match_close(s, body0, '{', '}')
            spans.append((body0, body1, cls))
            self.where.setdefault(cls, set()).add(rel)
            bl = self.bases.setdefault(cls, [])
            if m.group(3):
                for b in self._base_names(m.group(3)[1:], rel, cls):
                    if b not in bl and b != cls:
                        bl.append(b)
        spans.sort()
        for m in re.finditer(r'\benum\b[^{;]*\{([^}]*)\}', s):
            best = None
            for b0, b1, c in spans:
                if b0 < m.start() < b1 and (best is None or b0 > best[0]):
                    best = (b0, c)
            if best:
                for e in re.finditer(r'(\w+)\s*=\s*([^,]+)', m.group(1)):
                    v = self.lit(e.group(2))
                    if v is not None:
                        self.cenums.setdefault(best[1], {})[e.group(1)] = v

        def owner(pos):
            best = None
            for b0, b1, c in spans:
                if b0 < pos < b1 and (best is None or b0 > best[0]):
                    best = (b0, c)
            return best[1] if best else None

        for m in re.finditer(r'\bGetClassID\s*\(\s*\)\s*(?:const\s*)?\{\s*return\s+([^;]+);', s):
            cls = owner(m.start())
            if cls:
                v = self.value(rel, m.group(1), cls)
                if v is not None:
                    self.ids.setdefault(cls, set()).add(v)
        for m in re.finditer(r'\b(\w+)\s*::\s*GetClassID\s*\(\s*\)\s*(?:const\s*)?\{\s*return\s+([^;]+);', s):
            v = self.value(rel, m.group(2), m.group(1))
            if v is not None:
                self.ids.setdefault(m.group(1), set()).add(v)
        for m in re.finditer(r'\bIsKindOf\s*\(\s*unsigned\s+int\s+(\w+)\s*\)\s*(?:const\s*)?\{\s*return\s+([^;]+);', s):
            cls = owner(m.start())
            q = re.match(r'(?:\w+::)*(\w+)\s*::\s*IsKindOf', s[max(0, m.start() - 80):m.start() + 9].split('\n')[-1])
            self._iskindof(rel, cls, m.group(1), m.group(2))
        for m in re.finditer(r'\b(\w+)\s*::\s*IsKindOf\s*\(\s*unsigned\s+int\s+(\w+)\s*\)\s*(?:const\s*)?\{\s*return\s+([^;]+);', s):
            self._iskindof(rel, m.group(1), m.group(2), m.group(3))

    def _iskindof(self, rel, cls, var, body):
        if not cls:
            return
        for e in re.finditer(r'\b%s\s*==\s*([\w:()]+)' % var, body):
            v = self.value(rel, e.group(1), cls)
            if v is not None:
                self.ids.setdefault(cls, set()).add(v)
        for e in re.finditer(r'(\w+)\s*::\s*IsKindOf', body):     # a base, used where no head names one (finish)
            bl = self.kbases.setdefault(cls, [])
            if e.group(1) not in bl and e.group(1) != cls:
                bl.append(e.group(1))

    def _scan_macro_classes(self):
        for name, params, body in self.fmacros:
            m = re.search(r'\bclass\s+(\w+)\s*:\s*public\s+(\w+)', body)
            r = re.search(r'GetClassID\s*\(\s*\)\s*\{\s*return\s+(\w+)\s*;', body)
            if not (m and r and m.group(1) in params and r.group(1) in params):
                continue
            ci, ii = params.index(m.group(1)), params.index(r.group(1))
            for rel, s in self.files.items():
                for inv in re.finditer(r'^\s*%s\s*\(' % name, s, re.M):
                    o = inv.end() - 1
                    args = split_args(s[o + 1:match_close(s, o) - 1])
                    if len(args) == len(params):
                        cls = args[ci]
                        self.bases.setdefault(cls, [])
                        if m.group(2) not in self.bases[cls]:
                            self.bases[cls].append(m.group(2))
                        self.where.setdefault(cls, set()).add(rel)
                        v = self.value(rel, args[ii])
                        if v is not None:
                            self.ids.setdefault(cls, set()).add(v)

    def ancestors(self, cls, seen=None):
        seen = [] if seen is None else seen
        for b in self.bases.get(cls, []):
            if b not in seen:
                seen.append(b)
                self.ancestors(b, seen)
        return seen

    def primary_ancestors(self, cls):
        out, c = [], cls
        while self.bases.get(c):
            c = self.bases[c][0]
            if c in out:
                break
            out.append(c)
        return out

    def finish(self):
        for c, bl in self.kbases.items():
            if not self.bases.get(c):
                self.bases[c] = list(bl)
        rt = {c for c in self.bases if 'sRuntimeClass' in self.ancestors(c) or c == 'sRuntimeClass'
              or c in ('RuntimeClass',)}
        self.runtime = rt
        self.byid = {}

        def eff(c, depth=0):
            if c in self.ids and c not in rt:
                return self.ids[c]
            if depth > 30 or not self.bases.get(c):
                return set()
            return eff(self.bases[c][0], depth + 1)
        for c in self.bases:
            if c in rt:
                continue
            for v in eff(c):
                self.byid.setdefault(v, set()).add(c)

    def related(self, cast, vid):
        """('ok' | 'secondary' | 'unrelated' | 'unknown-id' | 'unknown-type', found classes)"""
        found = self.byid.get(vid, set())
        if not found:
            return 'unknown-id', found
        if cast in found:
            return 'ok', found
        if any(cast in self.primary_ancestors(c) for c in found):
            return 'ok', found
        if any(cast in self.ancestors(c) for c in found):
            return 'secondary', found
        if cast not in self.bases:
            return 'unknown-type', found
        if any(c in self.ancestors(cast) for c in found):
            return 'downcast', found
        return 'unrelated', found


def expr_start(s, end):
    """start of the postfix expression ending at s[end-1] (backwards over names, ->, ., ::, (), [])"""
    i = end
    j = i
    while j > 0 and s[j - 1] in ' \t\n':
        j -= 1
    if s[max(0, j - 2):j] in ('->', '::'):
        i = j - 2
    elif j > 0 and s[j - 1] == '.':
        i = j - 1
    else:
        return end
    while True:
        j = i
        while j > 0 and s[j - 1] in ' \t\n':
            j -= 1
        if j > 0 and s[j - 1] in ')]':
            o = match_open(s, j - 1, '(' if s[j - 1] == ')' else '[', s[j - 1])
            i = o
            # a call: name before the parens
            k = o
            while k > 0 and (s[k - 1].isalnum() or s[k - 1] == '_'):
                k -= 1
            if k < o and not re.match(r'(if|while|return|sizeof|for|switch)$', s[k:o]):
                i = k
        elif j > 0 and (s[j - 1].isalnum() or s[j - 1] == '_'):
            k = j
            while k > 0 and (s[k - 1].isalnum() or s[k - 1] == '_'):
                k -= 1
            if re.match(r'(return|case|else|new|delete|throw)$', s[k:j]):
                return i
            i = k
        else:
            return i
        j = i
        while j > 0 and s[j - 1] in ' \t\n':
            j -= 1
        if s[max(0, j - 2):j] in ('->', '::'):
            i = j - 2
        elif j > 0 and s[j - 1] == '.' and not (j > 1 and s[j - 2].isdigit()):
            i = j - 1
        else:
            return i


CAST_BEFORE = re.compile(r'\(\s*(?:const\s+)?((?:\w+::)*\w+)\s*\*\s*\)\s*$')
XCAST_BEFORE = re.compile(r'\b(?:static|reinterpret|dynamic)_cast\s*<\s*(?:const\s+)?((?:\w+::)*\w+)\s*\*\s*>\s*\(\s*$')


def cast_of(s, start, end):
    """(type, start of the cast) of a cast applied to s[start:end], or None"""
    before = s[max(0, start - 200):start]
    for rx in (CAST_BEFORE, XCAST_BEFORE):
        m = rx.search(before)
        if m:
            return m.group(1), start - len(before) + m.start()
    b = before.rstrip()
    if b.endswith('('):            # (T *)(expr)
        o = start - (len(before) - len(b)) - 1
        c = match_close(s, o)
        if s[end:c].strip() == ')':
            r = cast_of(s, o, c)
            if r:
                return r
    return None


def iskindof_scope(s, start, end):
    """(r0, r1, condition span or None): where a cast of the receiver of the IsKindOf test s[start:end] relies on it:
    in an if / while condition the rest of it and the statement it controls (negated, `if (!x->IsKindOf(..))`: the
    rest of the enclosing block, as after an early return); otherwise the rest of the statement (a ? (T *)x : ..)."""
    d, i = 0, start - 1
    while i >= 0:
        ch = s[i]
        if ch in ')]':
            d += 1
        elif ch in '([':
            if d == 0:
                k = s[:i].rstrip()
                if re.search(r'\b(if|while)$', k):
                    ce = match_close(s, i)
                    neg = re.match(r'\s*!\s*$', s[i + 1:start]) is not None
                    j = ce
                    while j < len(s) and s[j] in ' \t\n':
                        j += 1
                    if neg:
                        e, dd = j, 0
                        while e < len(s):
                            if s[e] == '{':
                                dd += 1
                            elif s[e] == '}':
                                dd -= 1
                                if dd < 0:
                                    break
                            e += 1
                        return end, e, (i, ce)
                    if j < len(s) and s[j] == '{':
                        return end, match_close(s, j, '{', '}'), (i, ce)
                    return end, stmt_end(s, j), (i, ce)
            else:
                d -= 1
        elif ch in ';{}' and d == 0:
            break
        i -= 1
    return end, stmt_end(s, end), None


def stmt_end(s, i):
    d = 0
    while i < len(s):
        ch = s[i]
        if ch in '([{':
            d += 1
        elif ch in ')]}':
            d -= 1
            if d < 0:
                return i
        elif ch == ';' and d == 0:
            return i + 1
        i += 1
    return i


def lineno(s, pos):
    return s.count('\n', 0, pos) + 1


class Scanner:
    def __init__(self, tree):
        self.t = tree
        self.hits = []      # dict rows
        self.seen = set()
        self.verbose = False
        self.stats = {'lookups': 0, 'dynamic': 0, 'checked': 0, 'ok': 0, 'iskindof_casts': 0}

    def decl_type(self, rel, name):
        """declared pointer type of variable / member `name` visible in rel (best effort)"""
        pat = re.compile(r'\b((?:\w+::)*\w+)\s*\*\s*(?:const\s+)?%s\s*(?:[;=,)\[]|$)' % re.escape(name), re.M)
        for r in self.t.visible(rel) + [rel.replace('.cpp', '.h')]:
            s = self.t.files.get(r)
            if not s:
                continue
            for m in pat.finditer(s):
                if m.group(1) not in ('return', 'delete', 'new', 'else', 'case'):
                    return m.group(1)
        return None

    def emit(self, rel, pos, vid, cast, kind, s):
        self.stats['checked'] += 1
        if cast in PRIM:
            return
        rel_kind, found = self.t.related(cast, vid)
        if rel_kind == 'ok':
            self.stats['ok'] += 1
            return
        if (rel, lineno(s, pos), cast, vid, kind) in self.seen:
            return
        self.seen.add((rel, lineno(s, pos), cast, vid, kind))
        self.hits.append({'file': rel.replace('\\', '/'), 'line': lineno(s, pos), 'id': '0x%08X' % vid,
                          'found': '/'.join(sorted(found)) or '?', 'cast': cast, 'kind': kind + ':' + rel_kind,
                          'text': self.t.raw[rel].split('\n')[lineno(s, pos) - 1].strip()[:160]})

    def later_casts(self, rel, s, var, pos, vid, kind):
        """casts (T *)var in the lines after pos, until var is assigned again"""
        lim = s.find('\n', pos)
        for _ in range(60):
            nl = s.find('\n', lim + 1)
            if nl < 0:
                break
            lim = nl
        seg = s[pos:lim]
        re_assign = re.compile(r'(?<![\w>.])%s\s*=[^=]' % re.escape(var))
        a = re_assign.search(seg, seg.find(';') + 1 if ';' in seg else 0)
        if a:
            seg = seg[:a.start()]
        for m in re.finditer(r'\(\s*(?:const\s+)?((?:\w+::)*\w+)\s*\*\s*\)\s*\(?\s*%s\b(?!\s*(?:->|\.)\s*\w)(?!\s*[(\[])' % re.escape(var), seg):
            self.emit(rel, pos + m.start(), vid, m.group(1), kind + '-var', s)

    def member_casts(self, rel, var, vid, pos, s0):
        """casts (T *)m_x / (T *)this->m_x anywhere in rel's module files (a member set from a lookup)"""
        mod = rel.split(os.sep)[0]
        rx = re.compile(r'\(\s*(?:const\s+)?((?:\w+::)*\w+)\s*\*\s*\)\s*\(?\s*(?:this\s*->\s*)?(?<![\w>.])%s\b(?!\s*(?:->|\.)\s*\w)(?!\s*[(\[])' % re.escape(var))
        for r2, s in self.t.files.items():
            if r2.split(os.sep)[0] != mod or var not in s:
                continue
            for m in rx.finditer(s):
                self.emit(r2, m.start(), vid, m.group(1), 'member', s)

    def scan(self):
        names = '|'.join(list(LOOKUPS) + ['FindController'])
        for rel, s in sorted(self.t.files.items()):
            for m in re.finditer(r'\b(%s)\s*\(' % names, s):
                name = m.group(1)
                o = m.end() - 1
                c = match_close(s, o)
                args = split_args(s[o + 1:c - 1])
                pre = s[:m.start()].rstrip()
                member = pre.endswith('->') or pre.endswith('.')
                # a declaration / definition, not a call
                if re.search(r'(?:\*|\b(?:int|void|bool)\s+|::)\s*$', pre) and not member:
                    continue
                if re.match(r'\s*(?:const\s*)?\{', s[c:c + 20]) or re.match(r'\s*;', s[c:c + 3]) and re.search(r'\b(unsigned|int)\s+\w+', s[o:c]):
                    continue
                if name == 'FindController':     # (id, obj, running) / (obj, id, p) / sController's (0, id, mode)
                    if len(args) != 3:
                        continue
                    idx = 1 if member or self.t.lit(args[0]) == 0 else 0
                    if idx == 1 and self.t.lit(args[2]) != 0:    # CSimLinked's p != 0: the answer to SIMMSG_QUERYKIND p
                        continue
                else:
                    idx, mode, zero = LOOKUPS[name]
                    if (mode == 'member') != member:
                        continue
                    if zero and (not args or self.t.lit(args[0]) != 0):
                        continue
                if len(args) <= idx:
                    continue
                self.stats['lookups'] += 1
                vid = self.t.value(rel, args[idx])
                if vid is None:
                    self.stats['dynamic'] += 1
                    if self.verbose:
                        print('dynamic ID: %s:%d %s(%s)' % (rel, lineno(s, m.start()), name, ', '.join(args)))
                    continue
                start = expr_start(s, m.start()) if member else m.start()
                post = s[c:c + 40].lstrip()
                if post.startswith('->') or post.startswith('.') and not post.startswith('..'):
                    continue                # Find(..)->member: read through the found class's own type
                if post[:1] not in (';', ',', ')', ''):
                    continue                # Find(..) ? a : b, Find(..) && ..: a test, not the value used
                r = cast_of(s, start, c)
                if r and r[0] not in PRIM:
                    self.emit(rel, m.start(), vid, r[0], 'cast', s)
                    continue
                if r:                       # (intptr_t)Find..: kept in an integer, cast back where it is used
                    start = r[1]
                before = s[max(0, start - 300):start].rstrip()
                am = re.search(r'([\w\]\)]+)\s*(?<![=!<>])=$', before)
                if not am:
                    continue
                lhs = before[:-1].rstrip()
                dm = re.search(r'\b((?:\w+::)*\w+)\s*\*\s*(\w+)$', lhs)
                local = False
                if dm and dm.group(1) not in ('return',):
                    typ, var, local = dm.group(1), dm.group(2), True
                else:
                    vm = re.search(r'(\w+)$', lhs)
                    if not vm:
                        continue
                    var = vm.group(1)
                    typ = self.decl_type(rel, var)
                if typ and not r:
                    self.emit(rel, m.start(), vid, typ, 'assign', s)
                if not re.match(r'\w+$', var):
                    continue
                if local or not var.startswith('m_'):
                    self.later_casts(rel, s, var, c, vid, 'assign')
                else:
                    self.member_casts(rel, var, vid, m.start(), s)
            # R->IsKindOf(ID) ... (T *)R
            for m in re.finditer(r'(->|\.)\s*IsKindOf\s*\(', s):
                o = m.end() - 1
                c = match_close(s, o)
                arg = s[o + 1:c - 1]
                vid = self.t.value(rel, arg)
                if vid is None:
                    continue
                start = expr_start(s, s.index('IsKindOf', m.start()))
                recv = s[start:m.start()].strip()
                cm = re.match(r'^\(\s*\(\s*(?:const\s+)?(?:\w+::)*\w+\s*\*\s*\)\s*(.+)\)$', recv, re.S)
                if cm:
                    recv = cm.group(1).strip()
                if not re.match(r'^[\w]+(?:\s*(?:->|\.)\s*\w+)*$', recv) or recv == 'this':
                    continue
                r0, r1, cond = iskindof_scope(s, start, c)
                seg = s[r0:r1]
                rp = r'\s*(?:->|\.)\s*'.join(re.escape(p) for p in re.split(r'\s*(?:->|\.)\s*', recv))
                a = re.search(r'(?<![\w>.])%s\s*=[^=]' % rp, seg)
                if a:
                    seg = seg[:a.start()]
                # the other IDs the same receiver is tested for in the same condition (a || b: either may be meant)
                alts = [vid]
                if cond:
                    for k in re.finditer(r'%s\s*(?:->|\.)\s*IsKindOf\s*\(([^()]+)\)' % rp, s[cond[0]:cond[1]]):
                        v2 = self.t.value(rel, k.group(1))
                        if v2 is not None and v2 not in alts:
                            alts.append(v2)
                for cm in re.finditer(r'\(\s*(?:const\s+)?((?:\w+::)*\w+)\s*\*\s*\)\s*\(?\s*%s\b(?!\s*(?:->|\.)\s*\w)(?!\s*[(\[])' % rp, seg):
                    self.stats['iskindof_casts'] += 1
                    if any(self.t.related(cm.group(1), v2)[0] == 'ok' for v2 in alts[1:]):
                        self.stats['ok'] += 1
                        continue
                    self.emit(rel, r0 + cm.start(), vid, cm.group(1), 'iskindof', s)


KEY = ('file', 'id', 'found', 'cast', 'kind')
COLS = ['file', 'line', 'id', 'found', 'cast', 'kind', 'status', 'note', 'text']


def read_tsv(path):
    rows = []
    if os.path.exists(path):
        with open(path, encoding='utf-8', newline='') as f:
            lines = [l.rstrip('\r\n') for l in f if l.strip()]
        head = lines[0].split('\t') if lines else []
        for l in lines[1:]:
            v = l.split('\t')
            rows.append(dict(zip(head, v + [''] * (len(head) - len(v)))))
    return rows


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--tsv', default=TSV)
    ap.add_argument('--check', action='store_true', help='exit 1 on a hit without a triage status')
    ap.add_argument('--update', action='store_true', help='rewrite the TSV with the current hits')
    ap.add_argument('--dump-ids', action='store_true')
    ap.add_argument('-v', '--verbose', action='store_true', help='also list the lookups with a non-constant ID')
    a = ap.parse_args(argv)
    tree = Tree([GAME])
    tree.finish()
    if a.dump_ids:
        for v in sorted(tree.byid):
            print('0x%08X %s' % (v, ' '.join(sorted(tree.byid[v]))))
    sc = Scanner(tree)
    sc.verbose = a.verbose
    sc.scan()
    old = read_tsv(a.tsv)
    known = {}
    for r in old:
        known.setdefault(tuple(r.get(k, '') for k in KEY), []).append(r)
    new, used = [], set()
    for h in sc.hits:
        k = tuple(h[x] for x in KEY)
        rs = known.get(k)
        if rs and rs[0].get('status'):
            h['status'], h['note'] = rs[0]['status'], rs[0].get('note', '')
            used.add(k)
        else:
            h['status'], h['note'] = '', ''
            new.append(h)
    print('classid_casts: %d class IDs -> %d classes; %d lookups with a class-ID argument (%d with a non-constant ID), '
          '%d result types checked (%d related), %d IsKindOf+cast sites; %d hits, %d without triage'
          % (len(tree.byid), sum(len(v) for v in tree.byid.values()), sc.stats['lookups'], sc.stats['dynamic'],
             sc.stats['checked'], sc.stats['ok'], sc.stats['iskindof_casts'], len(sc.hits), len(new)))
    for h in sc.hits:
        print('%s %s:%d  id %s found %s  cast %s  (%s)%s' % ('NEW ' if not h['status'] else '%-5s' % h['status'][:5],
              h['file'], h['line'], h['id'], h['found'], h['cast'], h['kind'], ('  ' + h['note']) if h['note'] else ''))
    stale = [r for k, rs in known.items() if k not in used for r in rs]
    for r in stale:
        if not r.get('status', '').startswith('bug-fixed'):     # (a fixed site stays on record)
            print('stale triage row (no longer found): %s %s %s %s' % (r.get('file'), r.get('id'), r.get('cast'), r.get('kind')))
    if a.update:
        with open(a.tsv, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\t'.join(COLS) + '\n')
            for h in sorted(sc.hits, key=lambda h: (h['file'], h['line'])):
                f.write('\t'.join(str(h.get(c, '')).replace('\t', ' ') for c in COLS) + '\n')
            for r in stale:
                if r.get('status', '').startswith('bug-fixed'):
                    f.write('\t'.join(r.get(c, '') for c in COLS) + '\n')
    if a.check and new:
        print('FAIL: %d hit(s) without triage in %s' % (len(new), os.path.relpath(a.tsv, REPO)))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
