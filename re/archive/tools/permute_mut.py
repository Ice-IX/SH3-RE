r"""permute_mut.py: the behaviour-preserving source rewrites of permute.py (see permute_ast.py for the model).

Every mutation is `fn(body, ctx) -> str | None`: it edits BODY (a deep copy of the current function body) in place and
returns a one-line description, or None when it found no applicable site.  `ctx` (Ctx) carries the function's locals,
address-taken names, the probed expression types, the TU helpers, the guidance weights and the random generator.

Natural mutations are the default set.  `--devices` adds code-neutral but unnatural devices (zero-trip loops,
redundant parentheses); a result that needs one is reported as FITTED, never as a natural form.
"""
import copy
import re

from permute_ast import (ASSIGN, BUILTIN, E, KEYWORDS, PREC, S, T, Tok, WINTYPES, Decl, addr_taken, count_uses,
                         declared_locals, dependent, etext, etoks, expr_effects, get_slot, has_call, has_side_effects,
                         iter_blocks, iter_stmts, mentions, names_in, parse_expr, replace_child, root_name, set_slot,
                         stmt_effects, stmt_exprs, stmt_toks, text, walk, Effects)

INT_TYPES = {'int', 'unsigned int', 'long', 'unsigned long', 'short', 'unsigned short', 'char', 'unsigned char',
             'signed char', 'bool', '__int64', 'unsigned __int64', 'DWORD', 'UINT', 'BYTE', 'WORD', 'BOOL', 'LONG'}
FLOAT_TYPES = {'float', 'double', 'long double'}


def norm_type(t):
    if t is None:
        return None
    t = t.strip()
    if t.startswith('const ') and '*' not in t:
        t = t[6:]
    if t.startswith('volatile ') and '*' not in t:
        t = t[9:]
    return t


def is_scalar_type(t):
    t = norm_type(t)
    if not t or 'unknown' in t or '(' in t or '[' in t or t == 'void' or '<' in t or '&' in t:
        return False
    if t.endswith('*'):
        return True
    return t in INT_TYPES or t in FLOAT_TYPES or t.startswith('enum ')


def is_int_type(t):
    t = norm_type(t)
    return t in INT_TYPES and t != 'bool'


def is_ptr_type(t):
    t = norm_type(t)
    return bool(t) and t.endswith('*') and 'unknown' not in t


def decl_type_text(d, k=0):
    """type of declarator k as cl would print it (approximately): 'float', 'CFoo *'"""
    base = ' '.join(x.t for x in d.type if x.t not in ('static', 'register'))
    ptr = d.decls[k][0]
    stars = ''.join(x.t for x in ptr if x.t in ('*', '&'))
    if d.decls[k][2]:
        return None
    return (base + (' ' + stars if stars else '')).strip()


def scalar_decl(d, k=0):
    """True when declarator k of Decl d is a non-static scalar (builtin/Windows type or pointer; no array, no reference)."""
    if d.static:
        return False
    ptr = d.decls[k][0]
    if d.decls[k][2]:
        return False                       # array
    if any(x.t == '&' for x in ptr):
        return False
    if any(x.t == '*' for x in ptr):
        return True
    words = [x.t for x in d.type if x.t not in ('const', 'volatile', 'register')]
    return all(w in BUILTIN or w in WINTYPES for w in words) and words != []


class Ctx:
    """Per-candidate context passed to every mutation (see the module docstring); refresh() after each edit."""

    def __init__(self, func, types, helpers, rng, weights=None, devices=False, tu_names=(), klass=None, void_fn=False):
        self.func = func
        self.types = types              # expr text -> cl type string
        self.helpers = helpers
        self.rng = rng
        self.weights = weights or {}    # source line -> weight
        self.devices = devices
        self.tu_names = set(tu_names)
        self.klass = klass
        self.void_fn = void_fn
        self.locals = set()
        self.addr = set()

    def refresh(self, body):
        self.locals = declared_locals(body) | set(self.func.params) | {'this'}
        self.addr = addr_taken(body)

    def w(self, line):
        return self.weights.get(line, 1.0)

    def pick(self, items, wfn=None):
        """weighted choice; items non-empty"""
        if not items:
            return None
        if wfn is None:
            return self.rng.choice(items)
        ws = [max(wfn(x), 1e-6) for x in items]
        tot = sum(ws)
        r = self.rng.random() * tot
        for x, w in zip(items, ws):
            r -= w
            if r <= 0:
                return x
        return items[-1]

    def type_of(self, e):
        return self.types.get(etext(e))

    def fresh(self, base):
        """A new local name derived from `base` (m_/g_/s_/p_ prefixes dropped) unused in the TU; reserved on return."""
        base = re.sub(r'^(m_|g_|s_|p_)', '', base) or 't'
        base = re.sub(r'[^A-Za-z0-9_]', '', base)
        if not base or base[0].isdigit():
            base = 't'
        if len(base) > 1 and base[0] in 'mp' and base[1].isupper() and base[0] == 'm':
            base = base[1].lower() + base[2:]
        cands = [base] + ['%s%d' % (base, k) for k in range(2, 50)]
        for c in cands:
            if c not in self.tu_names and c not in self.locals and c not in KEYWORDS and c not in BUILTIN:
                self.tu_names.add(c)
                return c
        return None


def stmt_line(s):
    return s.line or 0


def blocks(body):
    return [lst for lst, _ in iter_blocks(body)]


def movable(s, ctx):
    """True when statement s may be moved by the order rewrites (no labels/jumps/opaque; only scalar declarations)."""
    if s.kind in ('label', 'jump', 'pp', 'opaque'):
        return False
    if s.kind == 'decl':
        if s.d.static:
            return False
        for k, dd in enumerate(s.d.decls):
            if dd[3] in ('(', '={'):
                return False
            if not scalar_decl(s.d, k):
                return False
    return True


# ------------------------------------------------------------------------------------------------- statement order

def m_swap(body, ctx):
    """swap two adjacent independent statements (also moves declarations)"""
    cands = []
    for lst in blocks(body):
        for i in range(len(lst) - 1):
            a, b = lst[i], lst[i + 1]
            if a.kind == 'empty' or b.kind == 'empty':
                continue
            if movable(a, ctx) and movable(b, ctx):
                cands.append((lst, i))
    ctx.rng.shuffle(cands)
    cands.sort(key=lambda c: -ctx.w(stmt_line(c[0][c[1]])) - ctx.w(stmt_line(c[0][c[1] + 1])) + ctx.rng.random() * 4)
    for lst, i in cands[:30]:
        a, b = lst[i], lst[i + 1]
        ea, eb = stmt_effects(a, ctx.locals), stmt_effects(b, ctx.locals)
        if dependent(ea, eb, ctx.addr):
            continue
        lst[i], lst[i + 1] = b, a
        return 'swap L%s/L%s' % (a.line, b.line)
    return None


def m_move(body, ctx):
    """move one statement several places up or down past independent statements"""
    cands = [(lst, i) for lst in blocks(body) for i in range(len(lst)) if movable(lst[i], ctx) and len(lst) > 2]
    if not cands:
        return None
    lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[0][c[1]])))
    s = lst[i]
    es = stmt_effects(s, ctx.locals)
    d = ctx.rng.choice((-1, 1))
    j = i
    lim = ctx.rng.randint(2, 6)
    while 0 <= j + d < len(lst) and abs(j - i) < lim:
        o = lst[j + d]
        if not movable(o, ctx) or o.kind == 'empty':
            break
        if dependent(es, stmt_effects(o, ctx.locals), ctx.addr):
            break
        j += d
    if abs(j - i) < 2:
        return None
    lst.pop(i)
    lst.insert(j, s)
    return 'move L%s by %+d' % (s.line, j - i)


# ------------------------------------------------------------------------------------------------- temporaries

def _use_nodes(e, name):
    return [(n, p) for n, p, _ in walk(e) if n.kind == 'atom' and len(n.toks) == 1 and n.toks[0].t == name]


def _all_uses_in_stmt(s, name):
    """(node, parent, slot) of every use of NAME in S including nested statements"""
    out = []
    for x in iter_stmts([s]):
        for slot in stmt_exprs(x):
            e = get_slot(slot)
            for n, p in _use_nodes(e, name):
                out.append((n, p, slot, x))
        if x.kind == 'for' and x.init is not None:
            for slot in stmt_exprs(x.init):
                for n, p in _use_nodes(get_slot(slot), name):
                    out.append((n, p, slot, x.init))
    return out


def _written(e, name):
    for n, p, _ in walk(e):
        if n.kind == 'bin' and n.op in ASSIGN and root_name(n.a) == name:
            return True
        if n.kind in ('un', 'post') and n.op in ('++', '--', '&') and root_name(n.a) == name:
            return True
    return False


def _safe_eval_point(e, use):
    """True when no side effect of expression E can happen before USE (a node inside E) is evaluated"""
    if not has_side_effects(e):
        return True
    root = e
    while root.kind == 'paren':
        root = root.a
    def pure(x):
        return not has_side_effects(x)
    def contains(x):
        return any(n is use for n, _, _ in walk(x))
    if root.kind == 'bin' and root.op in ASSIGN:
        if not pure(root.a):
            return False
        r = root.b
        while r.kind == 'paren':
            r = r.a
        if pure(r):
            return True
        if r.kind == 'call' and all(pure(x) for x in r.args) and pure(r.a.a if r.a.kind == 'mem' else r.a):
            return True
        return False
    if root.kind == 'call':
        callee = root.a.a if root.a.kind == 'mem' else root.a
        return all(pure(x) for x in root.args) and pure(callee)
    return False


def m_elim_temp(body, ctx):
    """replace a local's uses by its initializer (all uses: the declaration goes; some: a re-read at that use)"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind != 'decl' or len(s.d.decls) != 1 or s.d.static:
                continue
            ptr, name, suffix, ik, init, eq = s.d.decls[0]
            if ik != '=' or not scalar_decl(s.d) or name.t in ctx.addr or init.kind == 'opaque':
                continue
            if has_side_effects(init):
                continue
            cands.append((lst, i))
    if not cands:
        return None
    lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[0][c[1]])))
    s = lst[i]
    ptr, name, suffix, ik, init, eq = s.d.decls[0]
    v = name.t
    T_ = decl_type_text(s.d)
    ty = ctx.type_of(init)
    if ty is None or not is_scalar_type(ty):
        return None
    same = norm_type(ty) == norm_type(T_)
    if not same and not (is_scalar_type(T_)):
        return None
    deps = expr_effects(init, ctx.locals)
    # every statement after the declaration that mentions v must be reachable with init's operands unchanged
    uses = []
    total = count_uses(body, v) - 1
    for j in range(i + 1, len(lst)):
        x = lst[j]
        if not mentions(x, v):
            ex = stmt_effects(x, ctx.locals)
            if ex.jump and any(mentions(y, v) for y in lst[j + 1:]):
                return None
            if ex.wr & deps.rd or ex.opaque or ((deps.mrd) and (ex.mwr or ex.call)):
                # init's value may change here: only uses before this point can be replaced
                if any(mentions(y, v) for y in lst[j + 1:]):
                    break
            continue
        us = _all_uses_in_stmt(x, v)
        for n, p, slot, owner in us:
            uses.append((n, p, slot, owner, x))
        ex = stmt_effects(x, ctx.locals)
        if v in ex.wr:
            break
        if ex.wr & deps.rd or ex.opaque or ((deps.mrd) and (ex.mwr or ex.call)):
            break
    if not uses:
        return None
    # each use must be at a safe evaluation point of its statement, and the statement not a loop (re-evaluation)
    good = []
    for n, p, slot, owner, top in uses:
        if p is not None and ((p.kind == 'bin' and p.op in ASSIGN and p.a is n) or (p.kind in ('un', 'post') and p.op in ('++', '--', '&'))):
            return None
        if owner is not top:
            ex = stmt_effects(top, ctx.locals)
            if top.kind in ('while', 'for', 'do') and (ex.wr & deps.rd or (deps.mrd and (ex.mwr or ex.call))):
                continue
            if ex.wr & deps.rd or (deps.mrd and (ex.mwr or ex.call)) or ex.opaque:
                continue
        else:
            if top.kind in ('while', 'do') or (top.kind == 'for' and slot[0] in ('cond', 'inc')):
                ex = stmt_effects(top, ctx.locals)
                if ex.wr & deps.rd or (deps.mrd and (ex.mwr or ex.call)):
                    continue
            e = get_slot(slot)
            if not _safe_eval_point(e, n):
                continue
        good.append((n, p, slot))
    if not good:
        return None
    all_ = len(good) == total
    if all_ and ctx.rng.random() < 0.7:
        chosen = good
    else:
        k = ctx.rng.randint(1, len(good))
        chosen = ctx.rng.sample(good, k)
    for n, p, slot in chosen:
        rep = copy.deepcopy(init)
        if not same:
            rep = E('cast', toks=T('(%s)' % T_), a=E('paren', a=rep, toks=T('()')), style='c') if rep.prec() < 15 else \
                E('cast', toks=T('(%s)' % T_), a=rep, style='c')
        if rep.prec() < 16 and not (p is not None and p.kind in ('call',) and n in (p.args or [])):
            rep = E('paren', a=rep, toks=T('()'))
        if p is None:
            set_slot(slot, rep)
        else:
            replace_child(p, n, rep)
    if len(chosen) == total:
        lst.pop(i)
        return 'inline local %s (%d uses)' % (v, len(chosen))
    return 're-read %s at %d of %d uses' % (v, len(chosen), total)


def _cands_subexpr(s, ctx, slot):
    """[(node, parent, type)] of the scalar-typed subexpressions of a slot that can be named by a temporary
    (no lvalues, operands of ++/--/&, calls' callees, locals or constants)."""
    e = get_slot(slot)
    out = []
    for n, p, c in walk(e):
        if c == 'cond':
            continue
        if p is not None and ((p.kind == 'bin' and p.op in ASSIGN and p.a is n) or
                              (p.kind in ('un', 'post') and p.op in ('++', '--', '&')) or
                              (p.kind == 'mem' and p.op == '.' and p.a is n) or
                              (p.kind == 'call' and p.a is n)):
            continue
        if n.kind in ('paren', 'opaque'):
            continue
        if n.kind == 'atom' and (n.toks[0].k != 'id' or n.toks[0].t in ctx.locals or n.toks[0].t in ('this', 'true', 'false')
                                 or n.toks[0].t.isupper()):
            continue
        if n.kind == 'bin' and n.op in ASSIGN:
            continue
        if n.kind == 'post' or (n.kind == 'un' and n.op in ('++', '--')):
            continue
        ty = ctx.type_of(n)
        if ty is None or not is_scalar_type(ty):
            continue
        out.append((n, p, ty))
    return out


def m_intro_temp(body, ctx):
    """name a subexpression in a local declared just before its statement (optionally also its later equal uses)"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind not in ('expr', 'decl', 'if', 'switch', 'jump', 'for'):
                continue
            for slot in stmt_exprs(s):
                if s.kind == 'for' and slot[0] in ('cond', 'inc'):
                    continue
                for n, p, ty in _cands_subexpr(s, ctx, slot):
                    cands.append((lst, i, slot, n, p, ty))
            if s.kind == 'for' and s.init is not None and s.init.kind == 'expr':
                for slot in stmt_exprs(s.init):
                    for n, p, ty in _cands_subexpr(s.init, ctx, slot):
                        cands.append((lst, i, slot, n, p, ty))
    if not cands:
        return None
    lst, i, slot, n, p, ty = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[0][c[1]])) * (2.0 if c[3].kind in ('mem', 'idx', 'call') else 1.0))
    s = lst[i]
    e = get_slot(slot)
    if n is e and s.kind == 'expr':
        return None                     # `T t = f(x); t;` is no form
    root = e
    while root.kind == 'paren':
        root = root.a
    if root.kind == 'bin' and root.op in ASSIGN and has_call(root.b) and not any(x is n for x, _, _ in walk(root.b)):
        return None                     # an lvalue part read before a call on the right: order unknown
    if has_side_effects(n):
        # the hoisted calls must be the only side effects of the statement and nothing reads memory before them
        rest = expr_effects(e, ctx.locals)
        if sum(1 for x, _, _ in walk(e) if x.kind == 'call') != sum(1 for x, _, _ in walk(n) if x.kind == 'call'):
            return None
        if has_side_effects(e) and not _safe_eval_point(e, n):
            return None
    elif not _safe_eval_point(e, n):
        return None
    if s.kind in ('if', 'switch', 'jump', 'expr', 'decl', 'for'):
        pass
    key = etext(n)
    ty = norm_type(ty)
    nm = None
    if n.kind == 'mem':
        nm = n.toks[-1].t
    elif n.kind == 'atom':
        nm = n.toks[-1].t
    elif n.kind == 'call':
        f = n.a.toks[-1].t if n.a.kind in ('mem', 'atom') else 'r'
        nm = re.sub(r'^(Get|Is|Has)', '', f) or 'r'
        nm = nm[0].lower() + nm[1:]
    elif n.kind == 'idx':
        nm = 'v'
    else:
        nm = 't'
    name = ctx.fresh(nm)
    if name is None:
        return None
    deps = expr_effects(n, ctx.locals)
    # also replace equal occurrences in this statement, and optionally in following statements
    reps = [(x, q) for x, q, c in walk(e) if c != 'cond' and etext(x) == key and x is not n] if not has_side_effects(n) else []
    targets = [(n, p, slot)]
    if reps and ctx.rng.random() < 0.6:
        targets += [(x, q, slot) for x, q in reps]
    if not has_side_effects(n) and ctx.rng.random() < 0.5:
        es = stmt_effects(s, ctx.locals)
        if not (es.wr & deps.rd or (deps.mrd and (es.mwr or es.call))):
            for j in range(i + 1, len(lst)):
                x = lst[j]
                if x.kind not in ('expr', 'decl', 'if', 'switch', 'jump'):
                    break
                for sl in stmt_exprs(x):
                    for y, q, c in walk(get_slot(sl)):
                        if c != 'cond' and etext(y) == key:
                            if q is not None and ((q.kind == 'bin' and q.op in ASSIGN and q.a is y) or (q.kind in ('un', 'post') and q.op in ('++', '--', '&'))):
                                continue
                            if _safe_eval_point(get_slot(sl), y):
                                targets.append((y, q, sl))
                ex = stmt_effects(x, ctx.locals)
                if ex.wr & deps.rd or (deps.mrd and (ex.mwr or ex.call)) or ex.jump:
                    break
    init = copy.deepcopy(n)
    for x, q, sl in targets:
        a = E('atom', toks=[Tok('id', name, None)])
        if q is None:
            set_slot(sl, a)
        else:
            replace_child(q, x, a)
    tt = ty.replace(' *', '*')
    dl = T('%s %s = x;' % (tt, name), s.line)[:-2]
    toks = T(tt, s.line)
    if tt.endswith('*'):
        base, stars = tt.rstrip('*').strip(), '*' * (len(tt) - len(tt.rstrip('*')))
        toks = T(base, s.line)
        ptr = T(stars, s.line)
    else:
        ptr = []
    d = Decl(toks, [[ptr, Tok('id', name, s.line), [], '=', init, None]], False, None)
    lst.insert(i, S('decl', d=d, line=s.line))
    ctx.locals.add(name)
    return 'temp %s %s = %s (%d uses)' % (tt, name, key[:60], len(targets))


def m_split_decl(body, ctx):
    """`T v = E;` <-> `T v; v = E;`"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind == 'decl' and len(s.d.decls) == 1 and not s.d.static and scalar_decl(s.d):
                dd = s.d.decls[0]
                if dd[3] == '=':
                    cands.append(('split', lst, i))
                elif dd[3] is None and i + 1 < len(lst):
                    nx = lst[i + 1]
                    if nx.kind == 'expr' and nx.e.kind == 'bin' and nx.e.op == '=' and root_name(nx.e.a) == dd[1].t \
                            and not any(t.t == dd[1].t for t in etoks(nx.e.b)):
                        cands.append(('merge', lst, i))
    if not cands:
        return None
    k, lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[1][c[2]])))
    s = lst[i]
    dd = s.d.decls[0]
    if k == 'split':
        init = dd[4]
        dd[3], dd[4], dd[5] = None, None, None
        a = E('bin', op='=', a=E('atom', toks=[Tok('id', dd[1].t, s.line)]), b=init, toks=[Tok('op', '=', None)])
        lst.insert(i + 1, S('expr', e=a, kw={}, line=s.line))
        return 'split decl %s' % dd[1].t
    nx = lst.pop(i + 1)
    dd[3], dd[4], dd[5] = '=', nx.e.b, None
    return 'merge decl %s' % dd[1].t


def m_reuse_local(body, ctx):
    """a later local of the same type whose life starts after an earlier one ends becomes the earlier one"""
    for lst in blocks(body):
        pass
    cands = []
    for lst in blocks(body):
        decls = [(i, s) for i, s in enumerate(lst) if s.kind == 'decl' and len(s.d.decls) == 1 and scalar_decl(s.d)
                 and not s.d.static]
        for ia, a in decls:
            for ib, b in decls:
                if ib <= ia:
                    continue
                if decl_type_text(a.d) != decl_type_text(b.d):
                    continue
                na, nb = a.d.decls[0][1].t, b.d.decls[0][1].t
                if na in ctx.addr or nb in ctx.addr:
                    continue
                if any(mentions(x, na) for x in lst[ib:]):
                    continue
                if b.d.decls[0][3] != '=':
                    continue
                cands.append((lst, ia, ib, na, nb))
    if not cands:
        return None
    lst, ia, ib, na, nb = ctx.rng.choice(cands)
    # the earlier local must be dead at b: no use after ib (checked), and nothing nested declares na again
    b = lst[ib]
    init = b.d.decls[0][4]
    lst[ib] = S('expr', e=E('bin', op='=', a=E('atom', toks=[Tok('id', na, b.line)]), b=init, toks=[Tok('op', '=', None)]),
                kw={}, line=b.line)
    for x in lst[ib + 1:]:
        for t in stmt_toks(x, []):
            pass
        _rename(x, nb, na)
    return 'reuse %s for %s' % (na, nb)


def _rn(toks, old, new):
    """a new token list with OLD renamed (tokens are shared between candidates: never edited in place)"""
    return [Tok(t.k, new, t.line) if t.k == 'id' and t.t == old else t for t in toks]


def _rename(s, old, new):
    """Rename identifier `old` to `new` everywhere in statement s (expressions and declarators)."""
    for x in iter_stmts([s]):
        for slot in stmt_exprs(x):
            for n, _, _ in walk(get_slot(slot)):
                if n.kind in ('atom', 'opaque'):
                    n.toks = _rn(n.toks, old, new)
        if x.kind == 'decl':
            for dd in x.d.decls:
                if dd[1].t == old:
                    dd[1] = Tok(dd[1].k, new, dd[1].line)
        if x.kind == 'for' and x.init is not None:
            _rename(x.init, old, new)
        if x.kind in ('opaque', 'jump', 'label') and x.toks:
            x.toks = _rn(x.toks, old, new)


def m_own_counter(body, ctx):
    """`for (i = 0; ..)` on a shared counter <-> its own `for (int j = 0; ..)` (VC7.1 scope rule)"""
    cands = []
    flat = list(_flatten(body))
    for k, (s, lst) in enumerate(flat):
        if s.kind == 'for' and s.init is not None and s.init.kind == 'expr' and s.init.e.kind == 'bin' and s.init.e.op == '=':
            v = root_name(s.init.e.a)
            if v is None or v not in ctx.locals or v in ctx.addr:
                continue
            # v must not be read after the loop: not mentioned anywhere after it (outside it)
            later = [x for x, _ in flat[k + 1:] if not _inside(x, s)]
            if not any(_own_mentions(x, v) for x in later):
                cands.append(s)
    if not cands:
        return None
    s = ctx.rng.choice(cands)
    v = root_name(s.init.e.a)
    ty = None
    for x in iter_stmts(body):
        if x.kind == 'decl':
            for kk, dd in enumerate(x.d.decls):
                if dd[1].t == v:
                    ty = decl_type_text(x.d, kk)
    if ty is None or not is_int_type(ty):
        return None
    name = None
    for c in ('i', 'j', 'k', 'n', 'm', 'l', 'a', 'b', 'c', 'x', 'y'):
        if c not in ctx.locals and c not in ctx.tu_names:
            name = c
            break
    if name is None:
        return None
    ctx.tu_names.add(name)
    init_e = s.init.e.b
    _rename(s.body, v, name)
    for slot in (('cond', s), ('inc', s)):
        e = get_slot(slot)
        if e is not None:
            for n, _, _ in walk(e):
                if n.kind == 'atom':
                    n.toks = _rn(n.toks, v, name)
    s.init = S('decl', d=Decl(T(ty, s.line), [[[], Tok('id', name, s.line), [], '=', init_e, None]], False, None), line=s.line)
    ctx.locals.add(name)
    return 'own counter %s for %s' % (name, v)


def _flatten(body, lst=None):
    for x in (body if isinstance(body, list) else [body]):
        yield x, body
        for f in ('then', 'els', 'body'):
            y = getattr(x, f)
            if y is not None and not isinstance(y, list):
                yield from _flatten([y])
        if x.kind == 'block':
            yield from _flatten(x.body)


def _inside(x, s):
    return any(y is x for y in iter_stmts([s]))


def _own_mentions(x, v):
    for slot in stmt_exprs(x):
        if any(t.t == v for t in etoks(get_slot(slot))):
            return True
    if x.kind == 'for' and x.init is not None:
        return _own_mentions(x.init, v)
    if x.kind in ('opaque', 'jump') and x.toks:
        return any(t.t == v for t in x.toks)
    if x.kind == 'decl':
        return any(t.t == v for t in stmt_toks(x, []))
    return False


# ------------------------------------------------------------------------------------------------- expressions

def _expr_sites(body, ctx, pred):
    out = []
    for x in iter_stmts(body):
        slots = stmt_exprs(x)
        if x.kind == 'for' and x.init is not None:
            slots = slots + stmt_exprs(x.init)
        for slot in slots:
            for n, p, c in walk(get_slot(slot)):
                if pred(n, p):
                    out.append((n, p, slot, x))
    return out


def _pick_site(sites, ctx):
    return ctx.pick(sites, lambda s: ctx.w(stmt_line(s[3])))


def _put(n, p, slot, new):
    if p is None:
        set_slot(slot, new)
    else:
        replace_child(p, n, new)


def m_commute(body, ctx):
    """`a op b` -> `b op a` for + * & | ^ == != (operands without side effects); `a < b` -> `b > a`"""
    MIRROR = {'<': '>', '>': '<', '<=': '>=', '>=': '<='}
    sites = _expr_sites(body, ctx, lambda n, p: n.kind == 'bin' and (n.op in ('+', '*', '&', '|', '^', '==', '!=') or n.op in MIRROR)
                        and not has_side_effects(n.a) and not has_side_effects(n.b))
    if not sites:
        return None
    n, p, slot, x = _pick_site(sites, ctx)
    if n.op == '+':
        ta, tb = ctx.type_of(n.a), ctx.type_of(n.b)
        # pointer + int stays valid commuted; strings / unknown types too, but keep string literals out
        if any(t.k == 'str' for t in etoks(n)):
            return None
    n.a, n.b = n.b, n.a
    if n.op in MIRROR:
        n.op = MIRROR[n.op]
        n.toks = [Tok('op', n.op, n.toks[0].line if n.toks else None)]
    return 'commute %s' % etext(n)[:60]


def m_compound(body, ctx):
    """`x = x op y` <-> `x op= y`; `x += 1` <-> `x++` <-> `++x` (statement level)"""
    sites = []
    for x in iter_stmts(body):
        slots = stmt_exprs(x)
        for slot in slots:
            e = get_slot(slot)
            if slot[0] in ('e', 'inc') and e is not None:
                sites.append((e, slot, x))
    cands = []
    for e, slot, x in sites:
        if e.kind == 'bin' and e.op == '=' and e.b.kind == 'bin' and e.b.op in ('+', '-', '*', '/', '%', '&', '|', '^', '<<', '>>') \
                and etext(e.b.a) == etext(e.a) and not has_side_effects(e.a):
            cands.append(('tocomp', e, slot, x))
        if e.kind == 'bin' and e.op in ('+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>=') and not has_side_effects(e.a):
            cands.append(('fromcomp', e, slot, x))
            if e.op in ('+=', '-=') and e.b.kind == 'atom' and text(e.b.toks) == '1':
                cands.append(('toinc', e, slot, x))
        if (e.kind == 'post' or (e.kind == 'un' and e.op in ('++', '--'))) and e.op in ('++', '--'):
            cands.append(('flipinc', e, slot, x))
            cands.append(('fromince', e, slot, x))
    if not cands:
        return None
    k, e, slot, x = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[3])))
    if k == 'tocomp':
        new = E('bin', op=e.b.op + '=', a=e.a, b=e.b.b, toks=[Tok('op', e.b.op + '=', None)])
    elif k == 'fromcomp':
        op = e.op[:-1]
        new = E('bin', op='=', a=e.a, b=E('bin', op=op, a=copy.deepcopy(e.a), b=e.b, toks=[Tok('op', op, None)]),
                toks=[Tok('op', '=', None)])
    elif k == 'toinc':
        op = '++' if e.op == '+=' else '--'
        new = E('post', op=op, a=e.a, toks=[Tok('op', op, None)]) if ctx.rng.random() < 0.7 else E('un', op=op, a=e.a, toks=[Tok('op', op, None)])
    elif k == 'flipinc':
        new = E('un' if e.kind == 'post' else 'post', op=e.op, a=e.a, toks=[Tok('op', e.op, None)])
    else:
        op = '+=' if e.op == '++' else '-='
        new = E('bin', op=op, a=e.a, b=E('atom', toks=[Tok('num', '1', None)]), toks=[Tok('op', op, None)])
    set_slot(slot, new)
    return '%s %s' % (k, etext(new)[:60])


NEG = {'==': '!=', '!=': '==', '<': '>=', '>=': '<', '>': '<=', '<=': '>'}


def negate(e, ctx):
    """logical negation of condition E, written naturally (relational flips only for integer / pointer operands)"""
    x = e
    while x.kind == 'paren':
        x = x.a
    if x.kind == 'un' and x.op == '!':
        a = x.a
        return a.a if a.kind == 'paren' and a.a.prec() >= 4 and False else a
    if x.kind == 'bin' and x.op in ('==', '!='):
        return E('bin', op=NEG[x.op], a=x.a, b=x.b, toks=[Tok('op', NEG[x.op], None)])
    if x.kind == 'bin' and x.op in NEG:
        ta, tb = ctx.type_of(x.a), ctx.type_of(x.b)
        if (is_int_type(ta) or is_ptr_type(ta)) and (is_int_type(tb) or is_ptr_type(tb)):
            return E('bin', op=NEG[x.op], a=x.a, b=x.b, toks=[Tok('op', NEG[x.op], None)])
    inner = x if x.prec() >= 15 else E('paren', a=x, toks=T('()'))
    return E('un', op='!', a=inner, toks=[Tok('op', '!', None)])


def _bool_ctx_nodes(body):
    """nodes evaluated as conditions: if/while/for/do conditions, operands of ! && || and ?: tests"""
    out = []
    for x in iter_stmts(body):
        if x.kind in ('if', 'while', 'do', 'for') and x.cond is not None:
            out.append((x.cond, None, ('cond', x), x))
        for slot in stmt_exprs(x):
            for n, p, c in walk(get_slot(slot)):
                if n.kind == 'un' and n.op == '!':
                    out.append((n.a, n, slot, x))
                if n.kind == 'bin' and n.op in ('&&', '||'):
                    out.append((n.a, n, slot, x))
                    out.append((n.b, n, slot, x))
                if n.kind == 'cond':
                    out.append((n.a, n, slot, x))
    return out


def m_cond_form(body, ctx):
    """`p` <-> `p != 0` / `p != NULL`, `!p` <-> `p == 0`, `!(a op b)` <-> negated op, De Morgan"""
    nodes = _bool_ctx_nodes(body)
    cands = []
    for n, p, slot, x in nodes:
        y = n
        if y.kind == 'bin' and y.op in ('!=', '==') and y.b.kind == 'atom' and text(y.b.toks) in ('0', 'NULL') \
                and not has_side_effects(y.a):
            cands.append(('drop0', n, p, slot, x))
        elif y.kind == 'un' and y.op == '!':
            t = ctx.type_of(y.a)
            if is_int_type(t) or is_ptr_type(t):
                cands.append(('not2eq', n, p, slot, x))
            z = y.a
            while z.kind == 'paren':
                z = z.a
            if z.kind == 'bin' and (z.op in ('==', '!=', '&&', '||') or z.op in NEG):
                cands.append(('pushnot', n, p, slot, x))
        elif y.kind == 'bin' and y.op in ('&&', '||'):
            cands.append(('demorgan', n, p, slot, x))
        else:
            t = ctx.type_of(y)
            if (is_int_type(t) or is_ptr_type(t)) and y.kind not in ('bin',) or (y.kind == 'bin' and y.op in ('&', '|', '^', '+', '-', '*') and is_int_type(t)):
                if is_int_type(t) or is_ptr_type(t):
                    cands.append(('add0', n, p, slot, x))
    if not cands:
        return None
    k, n, p, slot, x = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[4])))
    if k == 'drop0':
        if n.op == '!=':
            new = n.a
        else:
            a = n.a if n.a.prec() >= 15 else E('paren', a=n.a, toks=T('()'))
            new = E('un', op='!', a=a, toks=[Tok('op', '!', None)])
    elif k == 'not2eq':
        t = ctx.type_of(n.a)
        zero = 'NULL' if is_ptr_type(t) and ctx.rng.random() < 0.5 else '0'
        new = E('bin', op='==', a=n.a, b=E('atom', toks=[Tok('num' if zero == '0' else 'id', zero, None)]), toks=[Tok('op', '==', None)])
    elif k == 'pushnot':
        z = n.a
        while z.kind == 'paren':
            z = z.a
        if z.kind == 'bin' and z.op in ('&&', '||'):
            op = '||' if z.op == '&&' else '&&'
            new = E('bin', op=op, a=negate(z.a, ctx), b=negate(z.b, ctx), toks=[Tok('op', op, None)])
            new = _paren_if(new, p)
        else:
            new = negate(z, ctx)
            if new.kind == 'un':
                return None
    elif k == 'demorgan':
        op = '||' if n.op == '&&' else '&&'
        inner = E('bin', op=op, a=negate(n.a, ctx), b=negate(n.b, ctx), toks=[Tok('op', op, None)])
        new = E('un', op='!', a=E('paren', a=inner, toks=T('()')), toks=[Tok('op', '!', None)])
    else:
        t = ctx.type_of(n)
        zero = 'NULL' if is_ptr_type(t) and ctx.rng.random() < 0.5 else '0'
        new = E('bin', op='!=', a=n, b=E('atom', toks=[Tok('num' if zero == '0' else 'id', zero, None)]), toks=[Tok('op', '!=', None)])
    new = _paren_if(new, p)
    _put(n, p, slot, new)
    return '%s %s' % (k, etext(new)[:60])


def _paren_if(new, parent):
    if parent is None:
        return new
    need = 15 if parent.kind == 'un' else (PREC.get(parent.op, 4) + 1 if parent.kind == 'bin' else 4)
    if new.prec() < need:
        return E('paren', a=new, toks=T('()'))
    return new


def m_paren(body, ctx):
    """(devices) redundant parentheses around a binary subexpression, or drop redundant ones"""
    sites = _expr_sites(body, ctx, lambda n, p: n.kind == 'bin' and n.op not in ASSIGN and p is not None)
    drops = _expr_sites(body, ctx, lambda n, p: n.kind == 'paren' and p is not None and n.a.prec() > (
        PREC.get(p.op, 0) if p.kind == 'bin' else 16))
    if drops and ctx.rng.random() < 0.4:
        n, p, slot, x = _pick_site(drops, ctx)
        replace_child(p, n, n.a)
        return 'drop parens %s' % etext(n.a)[:50]
    if not sites:
        return None
    n, p, slot, x = _pick_site(sites, ctx)
    replace_child(p, n, E('paren', a=n, toks=T('()')))
    return 'parens %s' % etext(n)[:50]


def m_cast(body, ctx):
    """`(T)x` <-> `T(x)`; drop a cast to the operand's own type; a redundant `(float)` on a float product/sum"""
    cands = []
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: n.kind == 'cast'):
        words = [t.t for t in n.toks if t.t not in ('(', ')')]
        if n.style == 'c' and len(words) == 1 and words[0] in BUILTIN:
            cands.append(('fn', n, p, slot, x))
        if n.style == 'fn':
            cands.append(('c', n, p, slot, x))
        if n.style in ('c', 'fn') and norm_type(ctx.type_of(n.a)) == ' '.join(words) and is_scalar_type(' '.join(words)):
            cands.append(('drop', n, p, slot, x))
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: n.kind == 'bin' and n.op in ('+', '-', '*', '/') and
                                     not (p is not None and p.kind == 'cast')):
        if norm_type(ctx.type_of(n)) == 'float':
            cands.append(('addf', n, p, slot, x))
    if not cands:
        return None
    k, n, p, slot, x = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[4])))
    if k == 'fn':
        w = [t for t in n.toks if t.t not in ('(', ')')]
        new = E('cast', toks=w + [Tok('op', ')', None)], a=n.a, style='fn')
    elif k == 'c':
        w = [t for t in n.toks[:-1]]
        new = E('cast', toks=[Tok('op', '(', None)] + w + [Tok('op', ')', None)], a=n.a, style='c')
    elif k == 'drop':
        new = n.a if n.a.prec() >= 15 or p is None else E('paren', a=n.a, toks=T('()'))
        if p is not None:
            new = _paren_if(n.a, p) if n.a.kind != 'paren' else n.a
    else:
        new = E('cast', toks=T('(float)'), a=E('paren', a=n, toks=T('()')), style='c')
    _put(n, p, slot, new)
    return 'cast %s %s' % (k, etext(new)[:60])


def m_index(body, ctx):
    """`p[i]` <-> `*(p + i)`; `&p[i]` <-> `p + i`; `(*p).m` <-> `p->m`"""
    cands = []
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: True):
        ta0 = ctx.type_of(n.a) if n.kind == 'idx' else None
        if n.kind == 'idx' and not has_side_effects(n) and (is_ptr_type(ta0) or (ta0 and '[' in ta0)):
            if p is not None and p.kind == 'un' and p.op == '&':
                continue
            cands.append(('deref', n, p, slot, x))
        if n.kind == 'un' and n.op == '&' and n.a.kind == 'idx' and not has_side_effects(n.a) and \
                (is_ptr_type(ctx.type_of(n.a.a)) or '[' in (ctx.type_of(n.a.a) or '')):
            cands.append(('addr', n, p, slot, x))
        if n.kind == 'un' and n.op == '*':
            a = n.a
            while a.kind == 'paren':
                a = a.a
            if a.kind == 'bin' and a.op == '+' and not has_side_effects(a):
                ta = ctx.type_of(a.a)
                if is_ptr_type(ta) or (ta and '[' in ta):
                    cands.append(('toidx', n, p, slot, x))
        if n.kind == 'mem' and n.op == '.' and n.a.kind == 'paren' and n.a.a.kind == 'un' and n.a.a.op == '*':
            cands.append(('arrow', n, p, slot, x))
        if n.kind == 'bin' and n.op == '+' and is_ptr_type(ctx.type_of(n.a)) and is_int_type(ctx.type_of(n.b)) and not has_side_effects(n):
            cands.append(('toaddr', n, p, slot, x))
    if not cands:
        return None
    k, n, p, slot, x = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[4])))
    if k == 'deref':
        new = E('un', op='*', a=E('paren', a=E('bin', op='+', a=n.a, b=n.b, toks=[Tok('op', '+', None)]), toks=T('()')),
                toks=[Tok('op', '*', None)])
        new = _paren_if(new, p) if p is not None and p.kind not in ('call', 'idx') else new
    elif k == 'addr':
        new = E('bin', op='+', a=n.a.a, b=n.a.b, toks=[Tok('op', '+', None)])
        new = _paren_if(new, p) if p is not None and p.kind not in ('call', 'idx') else new
    elif k == 'toidx':
        a = n.a
        while a.kind == 'paren':
            a = a.a
        new = E('idx', a=a.a, b=a.b, toks=T('[]'))
    elif k == 'toaddr':
        new = E('un', op='&', a=E('idx', a=n.a, b=n.b, toks=T('[]')), toks=[Tok('op', '&', None)])
        new = _paren_if(new, p) if p is not None and p.kind not in ('call', 'idx') else new
    else:
        new = E('mem', op='->', a=n.a.a.a, toks=[Tok('op', '->', None)] + n.toks[1:])
    if p is not None and p.kind in ('mem', 'call', 'idx', 'post') and new.prec() < 16 and (p.a is n):
        new = E('paren', a=new, toks=T('()'))
    _put(n, p, slot, new)
    return 'index %s %s' % (k, etext(new)[:60])


def m_reassoc(body, ctx):
    """integer `(a + b) + c` <-> `a + (b + c)` (exact for int arithmetic)"""
    cands = []
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: n.kind == 'bin' and n.op in ('+', '*', '&', '|', '^')):
        if not is_int_type(ctx.type_of(n)):
            continue
        a = n.a
        if a.kind == 'bin' and a.op == n.op and is_int_type(ctx.type_of(a)) and not has_side_effects(n):
            cands.append(('right', n, p, slot, x))
        b = n.b
        while b.kind == 'paren':
            b = b.a
        if b.kind == 'bin' and b.op == n.op and is_int_type(ctx.type_of(b)) and not has_side_effects(n):
            cands.append(('left', n, p, slot, x))
    if not cands:
        return None
    k, n, p, slot, x = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[4])))
    if k == 'right':
        a = n.a
        new = E('bin', op=n.op, a=a.a, b=E('paren', a=E('bin', op=n.op, a=a.b, b=n.b, toks=[Tok('op', n.op, None)]), toks=T('()')),
                toks=[Tok('op', n.op, None)])
    else:
        b = n.b
        while b.kind == 'paren':
            b = b.a
        new = E('bin', op=n.op, a=E('bin', op=n.op, a=n.a, b=b.a, toks=[Tok('op', n.op, None)]), b=b.b, toks=[Tok('op', n.op, None)])
    new = _paren_if(new, p) if p is not None and p.kind == 'bin' else new
    _put(n, p, slot, new)
    return 'reassoc %s' % etext(new)[:60]


def m_comma(body, ctx):
    """`a; b;` <-> `a, b;`"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind == 'expr' and s.e.kind == 'bin' and s.e.op == ',':
                cands.append(('split', lst, i))
            if s.kind == 'expr' and i + 1 < len(lst) and lst[i + 1].kind == 'expr' and s.e.kind != 'opaque' and lst[i + 1].e.kind != 'opaque':
                cands.append(('merge', lst, i))
    if not cands:
        return None
    k, lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[1][c[2]])))
    s = lst[i]
    if k == 'split':
        a, b = s.e.a, s.e.b
        s.e = a
        lst.insert(i + 1, S('expr', e=b, kw={}, line=s.line))
        return 'comma split'
    nx = lst.pop(i + 1)
    s.e = E('bin', op=',', a=s.e, b=nx.e, toks=[Tok('op', ',', None)])
    return 'comma merge'


# ------------------------------------------------------------------------------------------------- control flow

def _as_block(s):
    if s.kind == 'block':
        return s
    return S('block', body=[s], kw={}, line=s.line)


def m_if_swap(body, ctx):
    """`if (c) A else B` -> `if (!c) B else A`"""
    cands = [x for x in iter_stmts(body) if x.kind == 'if' and x.els is not None]
    if not cands:
        return None
    s = ctx.pick(cands, lambda x: ctx.w(x.line))
    s.cond = negate(s.cond, ctx)
    a, b = s.then, s.els
    if b.kind == 'if':
        b = _as_block(b)
    s.then, s.els = b, a
    return 'if swap L%s' % s.line


def m_if_split(body, ctx):
    """`if (a && b) S` <-> `if (a) { if (b) S }` (no else)"""
    cands = []
    for x in iter_stmts(body):
        if x.kind == 'if' and x.els is None:
            c = x.cond
            while c.kind == 'paren':
                c = c.a
            if c.kind == 'bin' and c.op == '&&':
                cands.append(('split', x))
            t = x.then
            if t.kind == 'block' and len(t.body) == 1:
                t = t.body[0]
            if t.kind == 'if' and t.els is None:
                cands.append(('merge', x))
    if not cands:
        return None
    k, s = ctx.pick(cands, lambda c: ctx.w(c[1].line))
    if k == 'split':
        c = s.cond
        while c.kind == 'paren':
            c = c.a
        inner = S('if', cond=c.b, then=s.then, kw={}, line=s.line)
        s.cond = c.a
        s.then = S('block', body=[inner], kw={}, line=s.line) if ctx.rng.random() < 0.6 else inner
        return 'if split L%s' % s.line
    t = s.then
    if t.kind == 'block':
        t = t.body[0]
    a = s.cond if s.cond.prec() > 5 else E('paren', a=s.cond, toks=T('()'))
    b = t.cond if t.cond.prec() > 5 else E('paren', a=t.cond, toks=T('()'))
    s.cond = E('bin', op='&&', a=a, b=b, toks=[Tok('op', '&&', None)])
    s.then = t.then
    return 'if merge L%s' % s.line


def _single_assign(st):
    if st.kind == 'block' and len(st.body) == 1:
        st = st.body[0]
    if st.kind == 'expr' and st.e.kind == 'bin' and st.e.op == '=':
        return st.e
    return None


def _single_return(st):
    if st.kind == 'block' and len(st.body) == 1:
        st = st.body[0]
    if st.kind == 'jump' and st.toks[0].t == 'return' and st.e is not None:
        return st
    return None


def m_ternary(body, ctx):
    """`if (c) x = A; else x = B;` <-> `x = c ? A : B;`; `if (c) return A; [else] return B;` <-> `return c ? A : B;`"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind == 'if' and s.els is not None:
                a, b = _single_assign(s.then), _single_assign(s.els)
                if a is not None and b is not None and etext(a.a) == etext(b.a) and not has_side_effects(a.a):
                    ta, tb = ctx.type_of(a.b), ctx.type_of(b.b)
                    if ta is not None and norm_type(ta) == norm_type(tb):
                        cands.append(('asg', lst, i))
                ra, rb = _single_return(s.then), _single_return(s.els)
                if ra and rb and ctx.type_of(ra.e) and norm_type(ctx.type_of(ra.e)) == norm_type(ctx.type_of(rb.e)):
                    cands.append(('ret2', lst, i))
            if s.kind == 'if' and s.els is None and i + 1 < len(lst):
                ra, rb = _single_return(s.then), _single_return(lst[i + 1])
                if ra and rb and ctx.type_of(ra.e) and norm_type(ctx.type_of(ra.e)) == norm_type(ctx.type_of(rb.e)):
                    cands.append(('ret1', lst, i))
            if s.kind == 'expr' and s.e.kind == 'bin' and s.e.op == '=' and s.e.b.kind == 'cond' and not has_side_effects(s.e.a):
                cands.append(('toif', lst, i))
            if s.kind == 'jump' and s.e is not None and s.e.kind == 'cond':
                cands.append(('retif', lst, i))
    if not cands:
        return None
    k, lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[1][c[2]])))
    s = lst[i]
    def tern(c, a, b):
        c2 = c if c.prec() > 3 else E('paren', a=c, toks=T('()'))
        return E('cond', a=c2, b=a, c=b if b.prec() >= 3 else E('paren', a=b, toks=T('()')), toks=T('?:'))
    if k == 'asg':
        a, b = _single_assign(s.then), _single_assign(s.els)
        lst[i] = S('expr', e=E('bin', op='=', a=a.a, b=tern(s.cond, a.b, b.b), toks=[Tok('op', '=', None)]), kw={}, line=s.line)
    elif k in ('ret2', 'ret1'):
        ra = _single_return(s.then)
        rb = _single_return(s.els if k == 'ret2' else lst[i + 1])
        new = S('jump', toks=[Tok('id', 'return', s.line), Tok('op', ';', None)], e=tern(s.cond, ra.e, rb.e),
                kw={'kw': Tok('id', 'return', s.line)}, line=s.line)
        lst[i] = new
        if k == 'ret1':
            lst.pop(i + 1)
    elif k == 'toif':
        c = s.e.b
        cond = c.a.a if c.a.kind == 'paren' else c.a
        a1 = S('expr', e=E('bin', op='=', a=s.e.a, b=c.b, toks=[Tok('op', '=', None)]), kw={}, line=s.line)
        a2 = S('expr', e=E('bin', op='=', a=copy.deepcopy(s.e.a), b=c.c, toks=[Tok('op', '=', None)]), kw={}, line=s.line)
        lst[i] = S('if', cond=cond, then=a1, els=a2, kw={}, line=s.line)
    else:
        c = s.e
        cond = c.a.a if c.a.kind == 'paren' else c.a
        r1 = S('jump', toks=[Tok('id', 'return', s.line), Tok('op', ';', None)], e=c.b, kw={'kw': Tok('id', 'return', s.line)}, line=s.line)
        r2 = S('jump', toks=[Tok('id', 'return', s.line), Tok('op', ';', None)], e=c.c, kw={'kw': Tok('id', 'return', s.line)}, line=s.line)
        if ctx.rng.random() < 0.5:
            lst[i] = S('if', cond=cond, then=r1, els=r2, kw={}, line=s.line)
        else:
            lst[i] = S('if', cond=cond, then=r1, kw={}, line=s.line)
            lst.insert(i + 1, r2)
    return 'ternary %s L%s' % (k, s.line)


def m_early_return(body, ctx):
    """void function: a trailing `if (c) { BODY }` <-> `if (!c) return; BODY`"""
    if not ctx.void_fn:
        return None
    cands = []
    for lst in blocks(body):
        if lst is not body:
            continue
        if lst and lst[-1].kind == 'if' and lst[-1].els is None and lst[-1].then.kind == 'block':
            cands.append(('flat', lst))
        for i, s in enumerate(lst):
            if s.kind == 'if' and s.els is None:
                t = s.then
                if t.kind == 'block' and len(t.body) == 1:
                    t = t.body[0]
                if t.kind == 'jump' and t.toks[0].t == 'return' and t.e is None and i + 1 < len(lst):
                    cands.append(('nest', lst, i))
    if not cands:
        return None
    c = ctx.rng.choice(cands)
    if c[0] == 'flat':
        lst = c[1]
        s = lst[-1]
        # names declared in the block must not clash with outer ones
        outer = {d[1].t for x in lst[:-1] if x.kind == 'decl' for d in x.d.decls}
        inner = {d[1].t for x in s.then.body if x.kind == 'decl' for d in x.d.decls}
        if outer & inner:
            return None
        if any(x.kind == 'label' for x in s.then.body):
            return None
        ret = S('jump', toks=[Tok('id', 'return', s.line), Tok('op', ';', None)], e=None, kw={}, line=s.line)
        lst[-1] = S('if', cond=negate(s.cond, ctx), then=ret, kw={}, line=s.line)
        lst.extend(s.then.body)
        return 'early return L%s' % s.line
    lst, i = c[1], c[2]
    s = lst[i]
    rest = lst[i + 1:]
    if any(x.kind == 'label' for x in rest):
        return None
    del lst[i + 1:]
    lst[i] = S('if', cond=negate(s.cond, ctx), then=S('block', body=rest, kw={}, line=s.line), kw={}, line=s.line)
    return 'nest tail L%s' % s.line


def _has_continue(s):
    """a `continue` that belongs to S's loop (not to a nested loop)"""
    def rec(x, top):
        if x.kind == 'jump' and x.toks[0].t == 'continue':
            return True
        if not top and x.kind in ('for', 'while', 'do'):
            return False
        for f in ('then', 'els', 'body'):
            y = getattr(x, f)
            if y is not None and not isinstance(y, list):
                if rec(y, False):
                    return True
        if x.kind == 'block':
            return any(rec(y, False) for y in x.body)
        return False
    return rec(s, True)


def m_loop(body, ctx):
    """for <-> while (no continue), while -> for(;c;), for(;;) <-> while (1), while -> if + do-while"""
    cands = []
    for lst in blocks(body):
        for i, s in enumerate(lst):
            if s.kind == 'for':
                if not _has_continue(s.body):
                    cands.append(('for2while', lst, i))
                if s.init is None and s.cond is None and s.inc is None:
                    cands.append(('ever2while', lst, i))
            if s.kind == 'while':
                cands.append(('while2for', lst, i))
                c = text(etoks(s.cond))
                if c in ('1', 'true'):
                    cands.append(('while2ever', lst, i))
                elif not has_side_effects(s.cond):
                    cands.append(('while2do', lst, i))
    if not cands:
        return None
    k, lst, i = ctx.pick(cands, lambda c: ctx.w(stmt_line(c[1][c[2]])))
    s = lst[i]
    L = s.line
    if k == 'for2while':
        cond = s.cond or E('atom', toks=[Tok('num', '1', None)])
        b = _as_block(s.body)
        b = S('block', body=list(b.body), kw=dict(b.kw), line=b.line)
        if s.inc is not None:
            b.body.append(S('expr', e=s.inc, kw={}, line=None))
        w = S('while', cond=cond, body=b, kw={'while': Tok('id', 'while', L)}, line=L)
        new = [w]
        if s.init is not None:
            new.insert(0, s.init)
        lst[i:i + 1] = new
    elif k == 'ever2while':
        lst[i] = S('while', cond=E('atom', toks=[Tok('num', '1', None)]), body=s.body, kw={'while': Tok('id', 'while', L)}, line=L)
    elif k == 'while2for':
        c = text(etoks(s.cond))
        cond = None if c in ('1', 'true') else s.cond
        lst[i] = S('for', init=None, cond=cond, inc=None, body=s.body, kw={'for': Tok('id', 'for', L)}, line=L)
    elif k == 'while2ever':
        lst[i] = S('while', cond=E('atom', toks=[Tok('id', 'true', None)]) if text(etoks(s.cond)) == '1' else
                   E('atom', toks=[Tok('num', '1', None)]), body=s.body, kw={'while': Tok('id', 'while', L)}, line=L)
    else:
        d = S('do', body=_as_block(s.body), cond=copy.deepcopy(s.cond), kw={}, line=L)
        lst[i] = S('if', cond=s.cond, then=d, kw={'if': Tok('id', 'if', L)}, line=L)
    return 'loop %s L%s' % (k, L)


# ------------------------------------------------------------------------------------------------- helpers

def m_helper(body, ctx):
    """expand a call of a TU helper `R H(P..) { return EXPR; }` in place, or write a matching expression as a call"""
    if not ctx.helpers:
        return None
    hs = ctx.helpers
    # expansion sites
    exp = []
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: n.kind == 'call'):
        f = n.a
        name = None
        if f.kind == 'atom' and len(f.toks) == 1:
            name = f.toks[0].t
            obj = None
        elif f.kind == 'mem' and len(f.toks) == 2:
            name = f.toks[1].t
            obj = f
        if name is None:
            continue
        for h in hs:
            if h['name'] != name or len(h['params']) != len(n.args) or has_side_effects(h['expr']):
                continue
            if h['klass'] is None and obj is not None:
                continue
            if h['klass'] is not None and obj is None and h['klass'] != ctx.klass:
                continue
            exp.append((h, n, p, slot, x, obj))
    ext = []
    for n, p, slot, x in _expr_sites(body, ctx, lambda n, p: n.kind in ('bin', 'un', 'cond', 'mem', 'idx', 'cast', 'call')):
        for h in hs:
            if h['klass'] is not None and h['klass'] != ctx.klass and not h['member_ok']:
                continue
            m = match_pattern(h, n, ctx)
            if m is not None:
                ext.append((h, n, p, slot, x, m))
    if not exp and not ext:
        return None
    if exp and (not ext or ctx.rng.random() < 0.5):
        h, n, p, slot, x, obj = ctx.rng.choice(exp)
        args = n.args
        for a, (pt, pn) in zip(args, h['params']):
            if has_side_effects(a):
                return None
            if h['uses'].get(pn, 0) > 1 and a.kind not in ('atom', 'mem', 'idx', 'paren'):
                return None
        body_e = copy.deepcopy(h['expr'])
        subst = {}
        for a, (pt, pn) in zip(args, h['params']):
            ta = ctx.type_of(a)
            rep = a
            if ta is None or norm_type(ta) != norm_type(pt):
                if ta is None:
                    return None
                rep = E('cast', toks=T('(%s)' % pt), a=a if a.prec() >= 15 else E('paren', a=a, toks=T('()')), style='c')
            subst[pn] = rep
        new = _substitute(body_e, subst, obj.a if obj is not None else None, obj.op if obj is not None else None, h)
        if new is None:
            return None
        # the helper converted its value to its return type: keep that conversion unless the call's probed type
        # shows the expression already has it (a later `cast drop` removes a redundant one once probed)
        new = E('paren', a=new, toks=T('()')) if new.prec() < 15 else new
        if not _helper_ret_same(h, new, ctx):
            new = E('cast', toks=T('(%s)' % h['ret']), a=new if new.prec() >= 15 else E('paren', a=new, toks=T('()')), style='c')
        new = E('paren', a=new, toks=T('()')) if new.prec() < 16 and p is not None and p.kind not in ('call',) else new
        _put(n, p, slot, new)
        return 'expand %s' % h['name']
    h, n, p, slot, x, m = ctx.rng.choice(ext)
    args, objexpr, op = m
    if objexpr is not None:
        callee = E('mem', op=op, a=objexpr, toks=[Tok('op', op, None), Tok('id', h['name'], None)])
    else:
        callee = E('atom', toks=[Tok('id', h['name'], None)])
    new = E('call', a=callee, args=[args[pn] for pt, pn in h['params']], toks=T('()'))
    _put(n, p, slot, new)
    return 'call helper %s' % h['name']


def _helper_ret_same(h, new, ctx):
    t = ctx.type_of(new)
    if t is not None:
        return norm_type(t) == norm_type(h['ret'])
    # a bare member / parameter of the return type
    x = new
    while x.kind == 'paren':
        x = x.a
    return False


def _substitute(e, subst, objexpr, op, h):
    """replace parameter atoms by arguments; members of the helper's class get OBJ-> when called through an object"""
    def rec(x):
        if x.kind == 'atom' and len(x.toks) == 1 and x.toks[0].k == 'id':
            nm = x.toks[0].t
            if nm in subst:
                return copy.deepcopy(subst[nm])
            if objexpr is not None and nm in h['members']:
                return E('mem', op=op, a=copy.deepcopy(objexpr), toks=[Tok('op', op, None), Tok('id', nm, None)])
            if objexpr is not None and nm == 'this':
                return None
            return x
        if x.kind == 'opaque':
            return None
        for f in ('a', 'b', 'c'):
            y = getattr(x, f)
            if y is not None:
                r = rec(y)
                if r is None:
                    return None
                setattr(x, f, r)
        if x.args:
            for i, y in enumerate(x.args):
                r = rec(y)
                if r is None:
                    return None
                x.args[i] = r
        return x
    return rec(e)


def match_pattern(h, n, ctx):
    """match expression N against helper H's expression; returns (param -> arg, obj expr, op) or None"""
    binds = {}
    objref = [None, None]
    pnames = {pn for pt, pn in h['params']}

    def same(a, b):
        return etext(a) == etext(b)

    def rec(p, x):
        while p.kind == 'paren' and x.kind != 'paren':
            p = p.a
        while x.kind == 'paren' and p.kind != 'paren':
            x = x.a
        if p.kind == 'atom' and len(p.toks) == 1 and p.toks[0].t in pnames:
            nm = p.toks[0].t
            if nm in binds:
                return same(binds[nm], x)
            if has_side_effects(x):
                return False
            binds[nm] = x
            return True
        if p.kind == 'atom' and len(p.toks) == 1 and p.toks[0].t in h['members']:
            # implicit this in the helper: bare member in a same-class caller, or OBJ->member elsewhere
            if x.kind == 'atom' and same(p, x) and h['klass'] == ctx.klass:
                if objref[0] not in (None, 'this'):
                    return False
                objref[0] = 'this'
                return True
            if x.kind == 'mem' and x.toks[-1].t == p.toks[0].t and len(x.toks) == 2 and not has_side_effects(x.a):
                if objref[0] is None:
                    objref[0], objref[1] = x.a, x.op
                    return True
                return objref[0] != 'this' and same(objref[0], x.a) and objref[1] == x.op
            return False
        if p.kind != x.kind:
            return False
        if p.kind in ('atom',):
            return same(p, x)
        if p.kind in ('bin', 'un', 'post') and p.op != x.op:
            return False
        if p.kind == 'mem' and (p.op != x.op or text(p.toks[1:]) != text(x.toks[1:])):
            return False
        if p.kind == 'cast' and text(p.toks) != text(x.toks):
            return False
        if p.kind == 'opaque':
            return False
        pc, xc = p.children(), x.children()
        if len(pc) != len(xc):
            return False
        return all(rec(a, b) for a, b in zip(pc, xc))

    pat = h['expr']
    if pat.kind == 'atom' and len(pat.toks) == 1 and pat.toks[0].t in pnames:
        return None     # identity helpers match everything
    if pat.kind == 'atom' and h['klass'] is None:
        return None
    if not rec(pat, n):
        return None
    if set(binds) != pnames:
        return None
    # argument types must equal the parameter types, the expression's type the return type
    for pt, pn in h['params']:
        ta = ctx.type_of(binds[pn])
        if ta is None or norm_type(ta) != norm_type(pt):
            return None
    tn = ctx.type_of(n)
    if tn is None or norm_type(tn) != norm_type(h['ret']):
        return None
    if objref[0] == 'this':
        return binds, None, None
    if h['klass'] is not None and objref[0] is None:
        if h['klass'] != ctx.klass:
            return None
        return binds, None, None
    return binds, objref[0], objref[1]


# ------------------------------------------------------------------------------------------------- devices

def m_zero_trip(body, ctx):
    """(device) a zero-trip loop `for (int z = 0; z < 0; z++) ;` (an IL local without code, items 82/92)"""
    lsts = blocks(body)
    lst = ctx.rng.choice(lsts)
    i = ctx.rng.randint(0, len(lst))
    name = ctx.fresh('z')
    if name is None:
        return None
    line = lst[i].line if i < len(lst) else (lst[-1].line if lst else None)
    toks = T('for (int %s = 0; %s < 0; %s++) ;' % (name, name, name), line)
    from permute_ast import StmtParser
    sp = StmtParser(toks, set())
    s = sp.stmt()
    s.line = line
    lst.insert(i, s)
    ctx.locals.add(name)
    return 'DEVICE zero-trip %s' % name


NATURAL = [
    (m_swap, 6), (m_move, 3), (m_elim_temp, 4), (m_intro_temp, 5), (m_split_decl, 2), (m_reuse_local, 1),
    (m_own_counter, 1), (m_commute, 3), (m_compound, 2), (m_cond_form, 3), (m_cast, 2), (m_index, 2),
    (m_reassoc, 1), (m_comma, 1), (m_if_swap, 2), (m_if_split, 2), (m_ternary, 2), (m_early_return, 1),
    (m_loop, 2), (m_helper, 2),
]
DEVICES = [(m_zero_trip, 2), (m_paren, 2)]
