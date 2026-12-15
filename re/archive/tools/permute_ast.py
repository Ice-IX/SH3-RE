r"""permute_ast.py: the source side of permute.py -- a C++ function-body tokenizer, a statement / expression parser,
a printer that keeps every original token on its original line (`#line` directives where a token moves), and the
effect analysis (reads/writes/memory/calls) that the behaviour-preserving rewrites in permute_mut.py rely on.
Library only (no command line); tests: re/tests/test_permute.py.

Scope: one function body of a real TU.  Everything outside the body is copied verbatim.  The parser covers the
statement forms of this code base (blocks, if/else, for, while, do, switch/case/default, labels, jumps, declarations,
expression statements); a construct it does not understand becomes an opaque statement (kept, never rewritten, and
treated as touching everything).  Expressions are parsed with a precedence parser into small nodes; an expression the
parser cannot read stays an opaque token list.

Behaviour preservation is conservative and syntactic: locals are the names declared in the body or the parameter list;
every other bare name, every `->`, `[]`, unary `*` and `.` on a non-local is memory; a call reads and writes all memory.
Float arithmetic is never re-associated or split; only exact identities are used (commutation of + * & | ^ == !=,
mirrored comparisons, `x = x op y` <-> `x op= y`, ...).  Rewrites that need a type (temporaries, conversions) take it
from a compiler probe (`(E).__pmtN;` -> cl's C2228/C2039 message names E's type).
"""
import copy
import random
import re

# ----------------------------------------------------------------------------------------------------------- tokens

OPS = ['>>=', '<<=', '->*', '...', '::', '->', '++', '--', '<<', '>>', '<=', '>=', '==', '!=', '&&', '||', '+=', '-=',
       '*=', '/=', '%=', '&=', '|=', '^=', '.*']
OPS1 = set('{}()[];:,.?~!+-*/%<>=&|^#')
TOKRE = re.compile(r'''
   (?P<ws>[ \t\f\v]+)
 | (?P<nl>\r?\n)
 | (?P<lc>//[^\r\n]*)
 | (?P<bc>/\*.*?\*/)
 | (?P<str>L?"(?:\\.|[^"\\\r\n])*")
 | (?P<chr>L?'(?:\\.|[^'\\\r\n])*')
 | (?P<num>(?:0[xX][0-9a-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)[uUlLfF]*(?:i64|I64)?)
 | (?P<id>[A-Za-z_$][A-Za-z_0-9$]*)
 | (?P<op>''' + '|'.join(re.escape(o) for o in OPS) + r'''|[{}()\[\];:,.?~!+\-*/%<>=&|^\\])
''', re.S | re.X)


class Tok:
    __slots__ = ('k', 't', 'line')

    def __init__(self, k, t, line):
        self.k, self.t, self.line = k, t, line

    def __repr__(self):
        return self.t


def tokenize(text, line0=1):
    """Tokens of TEXT (comments dropped; a preprocessor line is one token of kind 'pp')."""
    out = []
    line = line0
    i, n = 0, len(text)
    bol = True
    while i < n:
        if bol:
            m = re.match(r'[ \t]*#', text[i:i + 200])
            if m:
                j = i
                while True:
                    e = text.find('\n', j)
                    if e < 0:
                        e = n
                    if text[j:e].rstrip('\r').endswith('\\'):
                        j = e + 1
                        continue
                    break
                s = text[i:e].rstrip('\r')
                out.append(Tok('pp', s.strip(), line))
                line += s.count('\n')
                i = e
                continue
        m = TOKRE.match(text, i)
        if not m:
            raise ValueError('cannot tokenize at line %d: %r' % (line, text[i:i + 20]))
        k = m.lastgroup
        s = m.group()
        if k == 'nl':
            line += 1
            bol = True
        else:
            if k not in ('ws',):
                bol = False if k != 'bc' else bol
            if k == 'bc':
                line += s.count('\n')
            elif k in ('str', 'chr', 'num', 'id', 'op'):
                out.append(Tok('str' if k == 'chr' else k, s, line))
        i = m.end()
    return out


KEYWORDS = set('''if else for while do switch case default return break continue goto try catch throw new delete
sizeof this true false operator typedef static const volatile register extern inline unsigned signed struct class
union enum typename template public private protected virtual friend using namespace __asm'''.split())
BUILTIN = set('void bool char short int long float double unsigned signed __int64 __int8 __int16 __int32 wchar_t'.split())
WINTYPES = set('''BYTE WORD DWORD UINT ULONG LONG BOOL HWND HANDLE LPSTR LPCSTR LPVOID LPDWORD INT FLOAT CHAR UCHAR
USHORT SHORT HRESULT WPARAM LPARAM LRESULT UINT_PTR INT_PTR DWORD_PTR LPBYTE HDC HINSTANCE HMODULE HKEY size_t
LPCTSTR LPTSTR TCHAR WCHAR LPWSTR LPCWSTR HBITMAP HFONT HMENU HICON HCURSOR HBRUSH RECT POINT'''.split())
CASTKW = {'static_cast', 'reinterpret_cast', 'const_cast', 'dynamic_cast'}

# ----------------------------------------------------------------------------------------------------------- expressions

PREC = {',': 1, '=': 2, '+=': 2, '-=': 2, '*=': 2, '/=': 2, '%=': 2, '&=': 2, '|=': 2, '^=': 2, '<<=': 2, '>>=': 2,
        '?': 3, '||': 4, '&&': 5, '|': 6, '^': 7, '&': 8, '==': 9, '!=': 9, '<': 10, '>': 10, '<=': 10, '>=': 10,
        '<<': 11, '>>': 11, '+': 12, '-': 12, '*': 13, '/': 13, '%': 13, '->*': 14, '.*': 14}
ASSIGN = {'=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='}
P_UNARY, P_POSTFIX, P_PRIMARY = 15, 16, 17


class E:
    """Expression node.  kind: atom (toks), bin (op, a, b), un (op, a), post (op, a), call (a, args), idx (a, b),
    mem (a, op, name toks), cast (toks = type tokens incl. parens/keyword form, a; style 'c'|'fn'|'kw'),
    cond (a, b, c), paren (a), opaque (toks)."""
    __slots__ = ('kind', 'op', 'a', 'b', 'c', 'args', 'toks', 'style')

    def __init__(self, kind, op=None, a=None, b=None, c=None, args=None, toks=None, style=None):
        self.kind, self.op, self.a, self.b, self.c, self.args, self.toks, self.style = kind, op, a, b, c, args, toks, style

    def prec(self):
        """Precedence level of this node (higher binds tighter); used to decide where parentheses are needed."""
        k = self.kind
        if k == 'bin':
            return PREC[self.op]
        if k == 'cond':
            return 3
        if k in ('un', 'cast') and self.style != 'fn' and self.style != 'kw':
            return P_UNARY
        if k in ('post', 'call', 'idx', 'mem') or (k == 'cast' and self.style in ('fn', 'kw')):
            return P_POSTFIX
        if k == 'opaque':
            return 0
        return P_PRIMARY

    def children(self):
        out = []
        for x in (self.a, self.b, self.c):
            if x is not None:
                out.append(x)
        if self.args:
            out.extend(self.args)
        return out


class ParseError(Exception):
    pass


class ExprParser:
    """Precedence-climbing parser over a token list; `types` is the set of known type names (casts)."""

    def __init__(self, toks, types):
        self.t = toks
        self.i = 0
        self.types = types

    def peek(self, k=0):
        j = self.i + k
        return self.t[j] if j < len(self.t) else None

    def pt(self, k=0):
        x = self.peek(k)
        return x.t if x is not None else None

    def take(self, s=None):
        x = self.peek()
        if x is None or (s is not None and x.t != s):
            raise ParseError('expected %r got %r' % (s, x))
        self.i += 1
        return x

    def parse(self, minp=1):
        """Parse a binary/conditional expression whose operators bind at least as tightly as `minp`."""
        a = self.unary()
        while True:
            x = self.peek()
            if x is None or x.k != 'op':
                return a
            op = x.t
            if op == '?':
                if 3 < minp:
                    return a
                q = self.take()
                b = self.parse(1)
                cl = self.take(':')
                c = self.parse(2)
                a = E('cond', a=a, b=b, c=c, toks=[q, cl])
                continue
            p = PREC.get(op)
            if p is None or p < minp:
                return a
            self.take()
            if op in ASSIGN:
                b = self.parse(p)          # right associative
            else:
                b = self.parse(p + 1)
            a = E('bin', op=op, a=a, b=b, toks=[x])

    def is_type_start(self, j):
        """tokens from j look like a type name followed by ')'"""
        t = self.t
        k = j
        seen = False
        while k < len(t) and t[k].t in ('const', 'volatile', 'unsigned', 'signed', 'struct', 'class', 'enum'):
            k += 1
            seen = True
        if k < len(t) and t[k].k == 'id' and t[k].t in BUILTIN:
            while k < len(t) and t[k].k == 'id' and t[k].t in BUILTIN:
                k += 1
            base = True
        elif k < len(t) and t[k].k == 'id' and t[k].t not in KEYWORDS:
            k += 1
            while k + 1 < len(t) and t[k].t == '::' and t[k + 1].k == 'id':
                k += 2
            if k < len(t) and t[k].t == '<':
                d = 0
                while k < len(t):
                    if t[k].t == '<':
                        d += 1
                    elif t[k].t == '>':
                        d -= 1
                        if d == 0:
                            k += 1
                            break
                    elif t[k].t == '>>':
                        d -= 2
                        if d <= 0:
                            k += 1
                            break
                    k += 1
            base = t[j].t in self.types or t[k - 1].t in self.types or seen
        else:
            return None
        stars = 0
        while k < len(t) and t[k].t in ('*', '&', 'const', 'volatile'):
            stars += t[k].t in ('*', '&')
            k += 1
        if k < len(t) and t[k].t == ')':
            if base or stars:
                return k
            nxt = t[k + 1] if k + 1 < len(t) else None
            # `(Name) x` / `(Name)(x)` with an unknown single name: a cast when an operand follows directly
            if nxt is not None and (nxt.k in ('id', 'num', 'str') and nxt.t not in KEYWORDS):
                return k
        return None

    def unary(self):
        """Prefix operators, sizeof, C casts and parenthesised expressions, then postfix()."""
        x = self.peek()
        if x is None:
            raise ParseError('eof')
        if x.k == 'op' and x.t in ('!', '~', '-', '+', '*', '&', '++', '--'):
            self.take()
            return E('un', op=x.t, a=self.unary(), toks=[x])
        if x.t == 'sizeof':
            j = self.i
            self.take()
            if self.pt() == '(':
                self.skip_group()
            else:
                self.unary()
            return E('atom', toks=self.t[j:self.i])
        if x.t in ('new', 'delete'):
            raise ParseError('new/delete')
        if x.t == '(':
            k = self.is_type_start(self.i + 1)
            if k is not None:
                ty = self.t[self.i:k + 1]
                self.i = k + 1
                a = self.unary()
                return E('cast', toks=ty, a=a, style='c')
            o = self.take('(')
            a = self.parse(1)
            c = self.take(')')
            return self.postfix(E('paren', a=a, toks=[o, c]))
        return self.postfix(self.primary())

    def skip_group(self):
        """Consume a balanced (...), [...] or {...} group starting at the current token."""
        o = self.peek().t
        close = {'(': ')', '[': ']', '{': '}'}[o]
        d = 0
        while True:
            x = self.take()
            if x.t == o:
                d += 1
            elif x.t == close:
                d -= 1
                if d == 0:
                    return

    def primary(self):
        """Literals, (qualified) names, keyword casts (static_cast<T>(x) ...) and functional casts of builtin types."""
        x = self.peek()
        if x.k in ('num', 'str'):
            j = self.i
            self.take()
            while x.k == 'str' and self.peek() is not None and self.peek().k == 'str':
                self.take()
            return E('atom', toks=self.t[j:self.i])
        if x.k == 'id':
            if x.t in CASTKW:
                j = self.i
                self.take()
                self.take('<')
                d = 1
                while d:
                    y = self.take()
                    d += {'<': 1, '>': -1}.get(y.t, 0)
                if self.pt() != '(':
                    raise ParseError('cast')
                ty = self.t[j:self.i]
                self.take('(')
                a = self.parse(1)
                c = self.take(')')
                return E('cast', toks=ty + [c], a=a, style='kw')
            if x.t in KEYWORDS and x.t not in ('this', 'true', 'false', 'operator'):
                raise ParseError('keyword %s' % x.t)
            j = self.i
            self.take()
            while self.pt() == '::' and self.peek(1) is not None and self.peek(1).k == 'id':
                self.take()
                self.take()
            # functional cast T(x) for builtin types
            if x.t in BUILTIN and self.pt() == '(':
                ty = self.t[j:self.i]
                self.take('(')
                a = self.parse(1)
                c = self.take(')')
                return E('cast', toks=ty + [c], a=a, style='fn')
            return E('atom', toks=self.t[j:self.i])
        if x.t == '::':
            j = self.i
            self.take()
            self.take()
            while self.pt() == '::':
                self.take()
                self.take()
            return E('atom', toks=self.t[j:self.i])
        raise ParseError('primary %r' % x)

    def postfix(self, a):
        """Calls, subscripts, member access and postfix ++/-- applied to `a`."""
        while True:
            x = self.peek()
            if x is None:
                return a
            if x.t == '(':
                o = self.take()
                args = []
                if self.pt() != ')':
                    while True:
                        args.append(self.parse(2))
                        if self.pt() == ',':
                            self.take()
                            continue
                        break
                c = self.take(')')
                a = E('call', a=a, args=args, toks=[o, c])
            elif x.t == '[':
                o = self.take()
                b = self.parse(1)
                c = self.take(']')
                a = E('idx', a=a, b=b, toks=[o, c])
            elif x.t in ('.', '->'):
                op = self.take()
                nt = [self.take()]
                if nt[0].t == '~':
                    nt.append(self.take())
                while self.pt() == '::':
                    nt.append(self.take())
                    nt.append(self.take())
                a = E('mem', op=op.t, a=a, toks=[op] + nt)
            elif x.t in ('++', '--'):
                self.take()
                a = E('post', op=x.t, a=a, toks=[x])
            else:
                return a


def parse_expr(toks, types):
    if not toks:
        return None
    p = ExprParser(toks, types)
    try:
        e = p.parse(1)
        if p.i != len(toks):
            raise ParseError('trailing')
        return e
    except (ParseError, KeyError, IndexError):
        return E('opaque', toks=list(toks))


def T(s, line=None):
    """synthesized tokens from a string"""
    return [Tok(x.k, x.t, line) for x in tokenize(s)]


def etoks(e, minp=0):
    """tokens of expression E (parenthesised when its precedence is below MINP)"""
    out = []
    _emit(e, out)
    if e.prec() < minp:
        return [Tok('op', '(', None)] + out + [Tok('op', ')', None)]
    return out


def _emit(e, out):
    """Append the tokens of expression e to `out`, adding parentheses where precedence requires them."""
    k = e.kind
    if k in ('atom', 'opaque'):
        out.extend(e.toks)
    elif k == 'paren':
        out.append(e.toks[0])
        _emit(e.a, out)
        out.append(e.toks[1])
    elif k == 'bin':
        p = PREC[e.op]
        right = e.op in ASSIGN
        out.extend(etoks(e.a, p + (1 if right else 0)))
        out.append(e.toks[0] if e.toks else Tok('op', e.op, None))
        out.extend(etoks(e.b, p if right else p + 1))
    elif k == 'un':
        out.append(e.toks[0] if e.toks else Tok('op', e.op, None))
        out.extend(etoks(e.a, P_UNARY))
    elif k == 'post':
        out.extend(etoks(e.a, P_POSTFIX))
        out.append(e.toks[0] if e.toks else Tok('op', e.op, None))
    elif k == 'call':
        out.extend(etoks(e.a, P_POSTFIX))
        out.append(e.toks[0] if e.toks else Tok('op', '(', None))
        for i, x in enumerate(e.args):
            if i:
                out.append(Tok('op', ',', None))
            out.extend(etoks(x, 2))
        out.append(e.toks[1] if e.toks else Tok('op', ')', None))
    elif k == 'idx':
        out.extend(etoks(e.a, P_POSTFIX))
        out.append(e.toks[0] if e.toks else Tok('op', '[', None))
        out.extend(etoks(e.b, 1))
        out.append(e.toks[1] if e.toks else Tok('op', ']', None))
    elif k == 'mem':
        out.extend(etoks(e.a, P_POSTFIX))
        out.extend(e.toks)
    elif k == 'cast':
        if e.style == 'c':
            out.extend(e.toks)
            out.extend(etoks(e.a, P_UNARY))
        else:   # fn / kw: toks = type tokens ... + [')'] ; the '(' is synthesized
            out.extend(e.toks[:-1])
            out.append(Tok('op', '(', None))
            out.extend(etoks(e.a, 1))
            out.append(e.toks[-1])
    elif k == 'cond':
        out.extend(etoks(e.a, 4))
        out.append(e.toks[0] if e.toks else Tok('op', '?', None))
        out.extend(etoks(e.b, 1))
        out.append(e.toks[1] if e.toks else Tok('op', ':', None))
        out.extend(etoks(e.c, 2))
    else:
        raise ValueError(k)


def text(toks):
    """canonical one-line text of tokens (key for type lookups and comparisons)"""
    return ' '.join(t.t for t in toks)


def etext(e):
    return text(etoks(e))


def walk(e, parent=None, ctx=None):
    """yield (node, parent, context) over an expression; context 'cond' marks a node evaluated only conditionally
    (right operand of && || or a ?: arm)"""
    yield e, parent, ctx
    k = e.kind
    if k == 'bin' and e.op in ('&&', '||'):
        yield from walk(e.a, e, ctx)
        yield from walk(e.b, e, 'cond')
    elif k == 'cond':
        yield from walk(e.a, e, ctx)
        yield from walk(e.b, e, 'cond')
        yield from walk(e.c, e, 'cond')
    else:
        for c in e.children():
            yield from walk(c, e, ctx)


def replace_child(parent, old, new):
    for f in ('a', 'b', 'c'):
        if getattr(parent, f) is old:
            setattr(parent, f, new)
            return True
    if parent.args:
        for i, x in enumerate(parent.args):
            if x is old:
                parent.args[i] = new
                return True
    return False


def has_side_effects(e):
    for n, _, _ in walk(e):
        if n.kind == 'call' or n.kind == 'opaque':
            return True
        if n.kind == 'bin' and n.op in ASSIGN:
            return True
        if n.kind in ('un', 'post') and n.op in ('++', '--'):
            return True
    return False


def has_call(e):
    return any(n.kind in ('call', 'opaque') for n, _, _ in walk(e))


def root_name(e):
    """the variable an lvalue expression names directly (x, (x)), else None"""
    while e.kind == 'paren':
        e = e.a
    if e.kind == 'atom' and len(e.toks) == 1 and e.toks[0].k == 'id':
        return e.toks[0].t
    return None


def names_in(e):
    return {t.t for n, _, _ in walk(e) if n.kind in ('atom', 'opaque') for t in n.toks if t.k == 'id'}


class Effects:
    """reads / writes of locals, memory read/write, calls"""
    __slots__ = ('rd', 'wr', 'mrd', 'mwr', 'call', 'opaque', 'jump')

    def __init__(self):
        self.rd, self.wr = set(), set()
        self.mrd = self.mwr = self.call = self.opaque = self.jump = False

    def merge(self, o):
        self.rd |= o.rd
        self.wr |= o.wr
        self.mrd |= o.mrd
        self.mwr |= o.mwr
        self.call |= o.call
        self.opaque |= o.opaque
        self.jump |= o.jump


def expr_effects(e, locals_, eff=None, lhs=False):
    """accumulate the effects of expression E into EFF"""
    eff = eff or Effects()
    k = e.kind
    if k == 'opaque':
        eff.opaque = True
        for t in e.toks:
            if t.k == 'id':
                eff.rd.add(t.t)
                eff.wr.add(t.t)
        return eff
    if k == 'atom':
        for t in e.toks:
            if t.k == 'id' and t.t not in KEYWORDS:
                if t.t in locals_:
                    (eff.wr if lhs else eff.rd).add(t.t)
                    if lhs == 'rw':
                        eff.rd.add(t.t)
                elif not (len(e.toks) == 1 and (t.t.isupper() or t.t in ('true', 'false', 'NULL'))):
                    # a bare non-local name: a member or global (memory)
                    if lhs:
                        eff.mwr = True
                        if lhs == 'rw':
                            eff.mrd = True
                    else:
                        eff.mrd = True
        if e.toks and e.toks[0].t == 'this':
            eff.rd.add('this')
        return eff
    if k == 'paren':
        return expr_effects(e.a, locals_, eff, lhs)
    if k == 'bin' and e.op in ASSIGN:
        expr_effects(e.a, locals_, eff, 'rw' if e.op != '=' else True)
        expr_effects(e.b, locals_, eff)
        return eff
    if k in ('un', 'post') and e.op in ('++', '--'):
        return expr_effects(e.a, locals_, eff, 'rw')
    if k == 'un' and e.op == '&':
        r = root_name(e.a)
        if r is not None and r in locals_:
            # an address taken: treat the local as memory too
            eff.rd.add(r)
            eff.wr.add(r)
            eff.mrd = eff.mwr = True
            return eff
        return expr_effects(e.a, locals_, eff)
    if k == 'un' and e.op == '*' or k == 'idx' or (k == 'mem' and (e.op == '->' or root_name(e.a) not in locals_)):
        # memory access; the pointer / index expressions are read
        if k == 'idx':
            expr_effects(e.a, locals_, eff)
            expr_effects(e.b, locals_, eff)
        else:
            expr_effects(e.a, locals_, eff)
        if lhs:
            eff.mwr = True
            if lhs == 'rw':
                eff.mrd = True
        else:
            eff.mrd = True
        return eff
    if k == 'mem':     # local struct field
        return expr_effects(e.a, locals_, eff, lhs)
    if k == 'call':
        eff.call = True
        eff.mrd = eff.mwr = True
        if e.a.kind == 'mem':
            expr_effects(e.a.a, locals_, eff)
        elif e.a.kind != 'atom':
            expr_effects(e.a, locals_, eff)
        for x in e.args:
            expr_effects(x, locals_, eff)
            # a local passed by address is written by the callee
            if x.kind == 'un' and x.op == '&':
                r = root_name(x.a)
                if r:
                    eff.wr.add(r)
        # a local passed by reference may be written: unknown -> pessimistic for plain names
        for x in e.args:
            r = root_name(x)
            if r and r in locals_:
                eff.wr.add(r)
        return eff
    for c in e.children():
        expr_effects(c, locals_, eff)
    return eff


def dependent(a, b, addr_taken=()):
    """True when two effect sets may not be reordered"""
    if a.opaque or b.opaque or a.jump or b.jump:
        return True
    if a.wr & (b.rd | b.wr) or b.wr & a.rd:
        return True
    am = a.mrd or a.mwr or bool((a.rd | a.wr) & set(addr_taken))
    bm = b.mrd or b.mwr or bool((b.rd | b.wr) & set(addr_taken))
    if (a.mwr or a.call) and (bm or b.call):
        return True
    if (b.mwr or b.call) and (am or a.call):
        return True
    return False


# ----------------------------------------------------------------------------------------------------------- statements

class S:
    """Statement node.  kind: block (body), if (cond, then, els), for (init, cond, inc, body), while (cond, body),
    do (body, cond), switch (cond, body), label (toks), jump (toks, e), decl (d), expr (e), empty, opaque (toks), pp.
    `kw` holds the keyword / brace tokens of the original statement (for their line numbers)."""
    __slots__ = ('kind', 'body', 'cond', 'then', 'els', 'init', 'inc', 'toks', 'e', 'd', 'kw', 'line')

    def __init__(self, kind, **kw):
        self.kind = kind
        self.body = self.cond = self.then = self.els = self.init = self.inc = self.e = self.d = None
        self.toks = None
        self.kw = {}
        self.line = None
        for k, v in kw.items():
            setattr(self, k, v)


class Decl:
    """`[static] TYPE d1, d2 ...;`  each declarator: [ptr toks, name tok, suffix toks (arrays), init kind ('=', '(',
    None), init expression (E) or tokens]"""
    __slots__ = ('type', 'decls', 'static', 'semi')

    def __init__(self, type_, decls, static, semi):
        self.type, self.decls, self.static, self.semi = type_, decls, static, semi


class StmtParser:
    """Recursive-descent statement parser over a function body's tokens (anything unknown -> opaque statement)."""

    def __init__(self, toks, types):
        self.t = toks
        self.i = 0
        self.types = types

    def pt(self, k=0):
        j = self.i + k
        return self.t[j].t if j < len(self.t) else None

    def take(self, s=None):
        if self.i >= len(self.t):
            raise ParseError('eof')
        x = self.t[self.i]
        if s is not None and x.t != s:
            raise ParseError('expected %r got %r line %s' % (s, x.t, x.line))
        self.i += 1
        return x

    def group(self, o='(', c=')'):
        """tokens inside a balanced group starting at the current '(' (returns (open, inner, close))"""
        ot = self.take(o)
        d = 1
        j = self.i
        while True:
            x = self.take()
            if x.t in ('(', '[', '{'):
                d += 1
            elif x.t in (')', ']', '}'):
                d -= 1
                if d == 0:
                    if x.t != c:
                        raise ParseError('unbalanced')
                    return ot, self.t[j:self.i - 1], x

    def until_semi(self):
        """(tokens up to the next top-level `;`, the `;` token or None when the block's `}` comes first)."""
        j = self.i
        d = 0
        while True:
            x = self.take()
            if x.t in ('(', '[', '{'):
                d += 1
            elif x.t in (')', ']', '}'):
                d -= 1
                if d < 0:
                    if x.t == '}' and self.i - 1 > j:
                        # a macro statement without `;` before the block's end (e.g. a pin macro)
                        self.i -= 1
                        return self.t[j:self.i], None
                    raise ParseError('unbalanced')
            elif x.t == ';' and d == 0:
                return self.t[j:self.i - 1], x

    def block_items(self, close='}'):
        out = []
        while self.pt() != close:
            if self.pt() is None:
                raise ParseError('eof in block')
            out.append(self.stmt())
        return out

    def stmt(self):
        """Parse one statement at the current position and return its S node."""
        x = self.t[self.i]
        t = x.t
        if x.k == 'pp':
            self.i += 1
            return S('pp', toks=[x], line=x.line)
        if t == '{':
            o = self.take()
            body = self.block_items()
            c = self.take('}')
            return S('block', body=body, kw={'open': o, 'close': c}, line=o.line)
        if t == ';':
            return S('empty', toks=[self.take()], line=x.line)
        if t == 'if':
            k = self.take()
            o, c, cl = self.group()
            then = self.stmt()
            s = S('if', cond=parse_expr(c, self.types), then=then, kw={'if': k, 'o': o, 'c': cl}, line=k.line)
            if self.pt() == 'else':
                s.kw['else'] = self.take()
                s.els = self.stmt()
            return s
        if t == 'while':
            k = self.take()
            o, c, cl = self.group()
            body = self.stmt()
            return S('while', cond=parse_expr(c, self.types), body=body, kw={'while': k, 'o': o, 'c': cl}, line=k.line)
        if t == 'do':
            k = self.take()
            body = self.stmt()
            w = self.take('while')
            o, c, cl = self.group()
            sc = self.take(';')
            return S('do', body=body, cond=parse_expr(c, self.types), kw={'do': k, 'while': w, 'o': o, 'c': cl, 'semi': sc},
                     line=k.line)
        if t == 'for':
            k = self.take()
            o, inner, cl = self.group()
            parts, d, cur = [], 0, []
            for y in inner:
                if y.t in ('(', '[', '{'):
                    d += 1
                elif y.t in (')', ']', '}'):
                    d -= 1
                if y.t == ';' and d == 0:
                    parts.append(cur)
                    cur = []
                else:
                    cur.append(y)
            parts.append(cur)
            if len(parts) != 3:
                raise ParseError('for')
            init = None
            if parts[0]:
                init = self.simple(parts[0], None)
            body = self.stmt()
            return S('for', init=init, cond=parse_expr(parts[1], self.types) if parts[1] else None,
                     inc=parse_expr(parts[2], self.types) if parts[2] else None, body=body,
                     kw={'for': k, 'o': o, 'c': cl}, line=k.line)
        if t == 'switch':
            k = self.take()
            o, c, cl = self.group()
            body = self.stmt()
            return S('switch', cond=parse_expr(c, self.types), body=body, kw={'switch': k, 'o': o, 'c': cl}, line=k.line)
        if t == 'case':
            j = self.i
            self.take()
            d = 0
            while True:
                y = self.take()
                if y.t in ('(', '['):
                    d += 1
                elif y.t in (')', ']'):
                    d -= 1
                elif y.t == ':' and d == 0:
                    break
            return S('label', toks=self.t[j:self.i], line=x.line)
        if t == 'default' and self.pt(1) == ':':
            j = self.i
            self.i += 2
            return S('label', toks=self.t[j:self.i], line=x.line)
        if x.k == 'id' and t not in KEYWORDS and self.pt(1) == ':' and self.pt(2) != ':':
            j = self.i
            self.i += 2
            return S('label', toks=self.t[j:self.i], line=x.line)
        if t in ('return', 'break', 'continue', 'goto', 'throw'):
            k = self.take()
            rest, sc = self.until_semi()
            e = parse_expr(rest, self.types) if (rest and t in ('return', 'throw')) else None
            return S('jump', toks=[k] + rest + [sc], e=e, kw={'kw': k, 'semi': sc}, line=k.line)
        if t in ('try', '__try', 'asm', '__asm'):
            raise ParseError('unsupported %s' % t)
        toks, sc = self.until_semi()
        return self.simple(toks, sc)

    def simple(self, toks, sc):
        d = parse_decl(toks, self.types)
        line = toks[0].line if toks else (sc.line if sc else None)
        if d is not None:
            d.semi = sc
            return S('decl', d=d, line=line)
        if any(y.t in ('new', 'delete', 'typedef', 'using', 'struct', 'class', 'enum', 'union') for y in toks):
            return S('opaque', toks=toks + ([sc] if sc else []), line=line)
        e = parse_expr(toks, self.types)
        return S('expr', e=e, kw={'semi': sc}, line=line)


def parse_decl(toks, types):
    """a declaration statement (no `;`), or None"""
    n = len(toks)
    k = 0
    static = False
    while k < n and toks[k].t in ('static', 'const', 'volatile', 'register', 'unsigned', 'signed', 'struct', 'class',
                                    'enum', 'union'):
        static |= toks[k].t == 'static'
        k += 1
    if k >= n or toks[k].k != 'id':
        return None
    if toks[k].t in BUILTIN:
        while k < n and toks[k].k == 'id' and toks[k].t in BUILTIN:
            k += 1
    elif toks[k].t in KEYWORDS:
        return None
    else:
        k += 1
        while k + 1 < n and toks[k].t == '::' and toks[k + 1].k == 'id':
            k += 2
        if k < n and toks[k].t == '<':
            d = 0
            while k < n:
                if toks[k].t == '<':
                    d += 1
                elif toks[k].t == '>':
                    d -= 1
                    if d == 0:
                        k += 1
                        break
                elif toks[k].t == '>>':
                    d -= 2
                    if d <= 0:
                        k += 1
                        break
                k += 1
    while k < n and toks[k].t in ('const', 'volatile'):
        k += 1
    type_end = k
    # first declarator must be [*&const]* name followed by = ; [ , (
    j = k
    while j < n and toks[j].t in ('*', '&', 'const', 'volatile'):
        j += 1
    if j >= n or toks[j].k != 'id' or toks[j].t in KEYWORDS:
        return None
    if j + 1 < n and toks[j + 1].t not in ('=', '[', ',', '('):
        return None
    if type_end == 0:
        return None
    typ = toks[:type_end]
    # declarators
    decls = []
    cur = []
    d = 0
    parts = []
    for y in toks[type_end:]:
        if y.t in ('(', '[', '{'):
            d += 1
        elif y.t in (')', ']', '}'):
            d -= 1
        if y.t == ',' and d == 0:
            parts.append(cur)
            cur = []
        else:
            cur.append(y)
    parts.append(cur)
    for p in parts:
        i = 0
        while i < len(p) and p[i].t in ('*', '&', 'const', 'volatile'):
            i += 1
        if i >= len(p) or p[i].k != 'id':
            return None
        ptr, name = p[:i], p[i]
        i += 1
        s0 = i
        while i < len(p) and p[i].t == '[':
            dd = 0
            while i < len(p):
                if p[i].t == '[':
                    dd += 1
                elif p[i].t == ']':
                    dd -= 1
                    if dd == 0:
                        i += 1
                        break
                i += 1
        suffix = p[s0:i]
        if i == len(p):
            decls.append([ptr, name, suffix, None, None, None])
        elif p[i].t == '=':
            rest = p[i + 1:]
            if rest and rest[0].t == '{':
                decls.append([ptr, name, suffix, '={', rest, p[i]])
            else:
                decls.append([ptr, name, suffix, '=', parse_expr(rest, types), p[i]])
        elif p[i].t == '(':
            decls.append([ptr, name, suffix, '(', p[i:], None])
        else:
            return None
    return Decl(typ, decls, static, None)


def decl_toks(d):
    """Tokens of a declaration (type, declarators and initialisers), without the `;`."""
    out = list(d.type)
    for i, (ptr, name, suffix, ik, init, eq) in enumerate(d.decls):
        if i:
            out.append(Tok('op', ',', None))
        out += ptr + [name] + suffix
        if ik == '=':
            out.append(eq or Tok('op', '=', None))
            out += etoks(init, 2)
        elif ik == '={':
            out.append(eq or Tok('op', '=', None))
            out += init
        elif ik == '(':
            out += init
    return out


# ----------------------------------------------------------------------------------------------------------- printer

def stmt_toks(s, out):
    """append (token, is_stmt_start) pairs"""
    k = s.kind
    if k == 'block':
        out.append(s.kw.get('open') or Tok('op', '{', None))
        for x in s.body:
            stmt_toks(x, out)
        out.append(s.kw.get('close') or Tok('op', '}', None))
    elif k == 'if':
        out += [s.kw.get('if') or Tok('id', 'if', None), s.kw.get('o') or Tok('op', '(', None)]
        out += etoks(s.cond)
        out.append(s.kw.get('c') or Tok('op', ')', None))
        stmt_toks(s.then, out)
        if s.els is not None:
            out.append(s.kw.get('else') or Tok('id', 'else', None))
            stmt_toks(s.els, out)
    elif k == 'while':
        out += [s.kw.get('while') or Tok('id', 'while', None), s.kw.get('o') or Tok('op', '(', None)]
        out += etoks(s.cond)
        out.append(s.kw.get('c') or Tok('op', ')', None))
        stmt_toks(s.body, out)
    elif k == 'do':
        out.append(s.kw.get('do') or Tok('id', 'do', None))
        stmt_toks(s.body, out)
        out += [s.kw.get('while') or Tok('id', 'while', None), s.kw.get('o') or Tok('op', '(', None)]
        out += etoks(s.cond)
        out += [s.kw.get('c') or Tok('op', ')', None), s.kw.get('semi') or Tok('op', ';', None)]
    elif k == 'for':
        out += [s.kw.get('for') or Tok('id', 'for', None), s.kw.get('o') or Tok('op', '(', None)]
        if s.init is not None:
            if s.init.kind == 'decl':
                out += decl_toks(s.init.d)
            else:
                out += etoks(s.init.e)
        out.append(Tok('op', ';', None))
        if s.cond is not None:
            out += etoks(s.cond)
        out.append(Tok('op', ';', None))
        if s.inc is not None:
            out += etoks(s.inc)
        out.append(s.kw.get('c') or Tok('op', ')', None))
        stmt_toks(s.body, out)
    elif k == 'switch':
        out += [s.kw.get('switch') or Tok('id', 'switch', None), s.kw.get('o') or Tok('op', '(', None)]
        out += etoks(s.cond)
        out.append(s.kw.get('c') or Tok('op', ')', None))
        stmt_toks(s.body, out)
    elif k in ('label', 'opaque', 'empty', 'pp'):
        out += s.toks
    elif k == 'jump':
        kw = s.kw.get('kw') or s.toks[0]
        if s.e is not None:
            out += [kw] + etoks(s.e) + [s.kw.get('semi') or Tok('op', ';', None)]
        else:
            out += s.toks
    elif k == 'decl':
        out += decl_toks(s.d)
        out.append(s.d.semi or Tok('op', ';', None))
    elif k == 'expr':
        out += etoks(s.e)
        out.append(s.kw.get('semi') or Tok('op', ';', None))
    else:
        raise ValueError(k)
    return out


NOSPACE_BEFORE = {',', ';', ')', ']', '.', '->', '::', '++', '--', '['}
NOSPACE_AFTER = {'(', '[', '.', '->', '::', '!', '~'}


def emit_lines(toks, line0):
    """Text for TOKS starting at line LINE0 (the line of the character just after the body's `{`): each token with a
    line number goes on that line; a backwards or far jump gets a `#line N` directive.  Returns (text, last line)."""
    out = []
    cur = line0
    prev = None
    for t in toks:
        L = t.line
        if t.k == 'pp':
            if L is None:
                L = cur
            out.append('\n#line %d\n' % L if L != cur + 1 else '\n')
            out.append(t.t)
            cur = L
            prev = None
            out.append('\n#line %d\n' % (cur + 1))
            cur += 1
            continue
        if L is not None and L != cur:
            if cur < L <= cur + 3:
                out.append('\n' * (L - cur))
            else:
                out.append('\n#line %d\n' % L)
            cur = L
            prev = None
        if prev is not None and needs_space(prev, t):
            out.append(' ')
        out.append(t.t)
        prev = t
    return ''.join(out), cur


_GLUE = set(o[:2] for o in OPS) | {'//', '/*', '*/'}


def needs_space(prev, t):
    if prev.k in ('id', 'num') and t.k in ('id', 'num', 'str'):
        return True
    if prev.k == 'op' and t.k == 'op' and (prev.t[-1] + t.t[0]) in _GLUE:
        return True
    return not (t.t in NOSPACE_BEFORE or prev.t in NOSPACE_AFTER)


def pretty(body, indent=1):
    """readable text of a statement list (for reports, not compiled)"""
    lines = []

    def tk(ts):
        s = []
        prev = None
        for t in ts:
            if prev is not None and needs_space(prev, t):
                s.append(' ')
            s.append(t.t)
            prev = t
        return ''.join(s)

    def p(s, d):
        # print statement s at indent depth d into `lines`
        pad = '    ' * d
        k = s.kind
        if k == 'block':
            lines.append(pad + '{')
            for x in s.body:
                p(x, d + 1)
            lines.append(pad + '}')
        elif k == 'if':
            lines.append(pad + 'if (' + tk(etoks(s.cond)) + ')')
            p(s.then, d + (0 if s.then.kind == 'block' else 1))
            if s.els is not None:
                if s.els.kind == 'if':
                    lines.append(pad + 'else')
                    p(s.els, d)
                else:
                    lines.append(pad + 'else')
                    p(s.els, d + (0 if s.els.kind == 'block' else 1))
        elif k in ('while', 'switch'):
            lines.append(pad + k + ' (' + tk(etoks(s.cond)) + ')')
            p(s.body, d + (0 if s.body.kind == 'block' else 1))
        elif k == 'do':
            lines.append(pad + 'do')
            p(s.body, d + (0 if s.body.kind == 'block' else 1))
            lines.append(pad + 'while (' + tk(etoks(s.cond)) + ');')
        elif k == 'for':
            i = ''
            if s.init is not None:
                i = tk(decl_toks(s.init.d) if s.init.kind == 'decl' else etoks(s.init.e))
            lines.append(pad + 'for (%s; %s; %s)' % (i, tk(etoks(s.cond)) if s.cond else '', tk(etoks(s.inc)) if s.inc else ''))
            p(s.body, d + (0 if s.body.kind == 'block' else 1))
        elif k == 'label':
            lines.append('    ' * max(d - 1, 0) + tk(s.toks))
        else:
            lines.append(pad + tk(stmt_toks(s, [])))

    for s in body:
        p(s, indent)
    return '\n'.join(lines)


# ----------------------------------------------------------------------------------------------------------- clone

def clone_e(e):
    """structural copy of an expression; token objects are shared (rewrites never edit a token in place)"""
    if e is None:
        return None
    n = E(e.kind, op=e.op, a=clone_e(e.a), b=clone_e(e.b), c=clone_e(e.c),
          args=[clone_e(x) for x in e.args] if e.args is not None else None,
          toks=list(e.toks) if e.toks is not None else None, style=e.style)
    return n


def clone_d(d):
    decls = []
    for ptr, name, suffix, ik, init, eq in d.decls:
        decls.append([list(ptr), name, list(suffix), ik, clone_e(init) if isinstance(init, E) else
                      (list(init) if init is not None else None), eq])
    return Decl(list(d.type), decls, d.static, d.semi)


def clone_s(s):
    """Structural copy of a statement (nested statements, expressions and declarations copied; tokens shared)."""
    if s is None:
        return None
    n = S(s.kind)
    n.body = [clone_s(x) for x in s.body] if isinstance(s.body, list) else clone_s(s.body)
    n.then, n.els = clone_s(s.then), clone_s(s.els)
    n.init = clone_s(s.init)
    n.cond, n.inc, n.e = clone_e(s.cond), clone_e(s.inc), clone_e(s.e)
    n.d = clone_d(s.d) if s.d is not None else None
    n.toks = list(s.toks) if s.toks is not None else None
    n.kw = dict(s.kw)
    n.line = s.line
    return n


def clone_body(body):
    return [clone_s(s) for s in body]


# ----------------------------------------------------------------------------------------------------------- function

class Func:
    """One function of a TU: text before the body's `{` (incl.), the body statements, the text from the `}` on."""

    def __init__(self, src, open_pos, close_pos, types, params):
        self.src = src
        self.open_pos, self.close_pos = open_pos, close_pos
        self.line_open = src.count('\n', 0, open_pos) + 1
        self.line_close = src.count('\n', 0, close_pos) + 1
        btext = src[open_pos + 1:close_pos]
        self.types = types
        toks = tokenize(btext, self.line_open)
        # conditional compilation inside a body is not modelled (#define / #undef / #pragma are kept as statements)
        self.has_pp = any(t.k == 'pp' and re.match(r'#\s*(if|ifdef|ifndef|elif|else|endif)\b', t.t) for t in toks)
        sp = StmtParser(toks, types)
        self.body = sp.block_items(close=None) if False else self._parse_all(sp)
        self.params = params

    @staticmethod
    def _parse_all(sp):
        out = []
        while sp.i < len(sp.t):
            out.append(sp.stmt())
        return out

    def render(self, body=None):
        """The whole TU text with `body` (default the parsed one) in place of the function body,
        original tokens on their original lines and the closing `}` on its original line."""
        body = self.body if body is None else body
        toks = []
        for s in body:
            stmt_toks(s, toks)
        txt, cur = emit_lines(toks, self.line_open)
        tail = '\n#line %d\n' % self.line_close if cur != self.line_close else ''
        # the `}` must be on line_close: text after the body continues unchanged
        if cur == self.line_close:
            tail = ''
        elif cur + 1 == self.line_close:
            tail = '\n'
        return self.src[:self.open_pos + 1] + txt + tail + self.src[self.close_pos:]


def find_function(src, line):
    """(open_pos, close_pos, params text) of the first function definition after 1-based LINE"""
    pos = 0
    for _ in range(line):
        nx = src.find('\n', pos)
        if nx < 0:
            break
        pos = nx + 1
    toks = []
    # scan tokens from pos, skipping comments/strings, to the first '{' at paren depth 0
    i = pos
    n = len(src)
    d = 0
    params = None
    pstart = None
    while i < n:
        m = TOKRE.match(src, i)
        if not m:
            if src[i] == '#':
                e = src.find('\n', i)
                i = e if e > 0 else n
                continue
            raise ValueError('scan')
        k, s = m.lastgroup, m.group()
        if k == 'op':
            if s == '(':
                if d == 0 and params is None:
                    pstart = m.end()
                d += 1
            elif s == ')':
                d -= 1
                if d == 0 and params is None:
                    params = src[pstart:m.start()]
            elif s == '{' and d == 0:
                open_pos = m.start()
                break
            elif s == ';' and d == 0:
                params = None     # a declaration, not the definition
        i = m.end()
    else:
        raise ValueError('no body')
    # matching close
    i = open_pos + 1
    depth = 1
    while i < n:
        m = TOKRE.match(src, i)
        if not m:
            if src[i] == '#':
                e = src.find('\n', i)
                i = e if e > 0 else n
                continue
            raise ValueError('scan2')
        s = m.group()
        if m.lastgroup == 'op':
            if s == '{':
                depth += 1
            elif s == '}':
                depth -= 1
                if depth == 0:
                    return open_pos, m.start(), params or ''
        i = m.end()
    raise ValueError('unbalanced function')


def param_names(params, types):
    """Names declared by a parameter-list text (the last identifier of each parameter that has a type before it)."""
    names = set()
    d = 0
    cur = []
    parts = []
    for t in tokenize(params):
        if t.t in ('(', '[', '<'):
            d += 1
        elif t.t in (')', ']', '>'):
            d -= 1
        if t.t == ',' and d == 0:
            parts.append(cur)
            cur = []
        else:
            cur.append(t)
    parts.append(cur)
    for p in parts:
        q = p
        if '=' in [t.t for t in q]:
            q = q[:[t.t for t in q].index('=')]
        ids = [t for t in q if t.k == 'id' and t.t not in KEYWORDS and t.t not in BUILTIN]
        if len(ids) >= 2 or (ids and any(t.t in BUILTIN for t in q)):
            names.add(ids[-1].t)
    return names


TYPENAME_RE = re.compile(r'\b(?:class|struct|union|enum)\s+([A-Za-z_]\w*)')
TYPEDEF_RE = re.compile(r'\btypedef\b[^;{]*?([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*;')


def type_names(texts):
    out = set(WINTYPES)
    for t in texts:
        out.update(TYPENAME_RE.findall(t))
        out.update(TYPEDEF_RE.findall(t))
    return out


# ----------------------------------------------------------------------------------------------------------- program walk

def iter_blocks(body, path=()):
    """yield every statement list (as (list, owner stmt)) of a body"""
    yield body, None
    for s in body:
        yield from _blocks_of(s)


def _blocks_of(s):
    """iter_blocks helper: the nested statement lists below one statement (then/else/body blocks)."""
    for f in ('then', 'els', 'body'):
        x = getattr(s, f)
        if x is None:
            continue
        if isinstance(x, list):
            continue
        if x.kind == 'block':
            yield x.body, x
            for y in x.body:
                yield from _blocks_of(y)
        else:
            yield from _blocks_of(x)


def iter_stmts(body):
    for lst, _ in iter_blocks(body):
        for s in lst:
            yield s


def stmt_exprs(s):
    """(expression, setter) slots directly owned by statement S"""
    out = []
    k = s.kind
    if k in ('if', 'while', 'do', 'switch') and s.cond is not None:
        out.append(('cond', s))
    if k == 'for':
        if s.cond is not None:
            out.append(('cond', s))
        if s.inc is not None:
            out.append(('inc', s))
        if s.init is not None:
            if s.init.kind == 'expr':
                out.append(('e', s.init))
    if k in ('expr', 'jump') and s.e is not None:
        out.append(('e', s))
    if k == 'decl':
        for dd in s.d.decls:
            if dd[3] == '=':
                out.append((dd, s))
    return out


def get_slot(slot):
    f, s = slot
    if isinstance(f, list):
        return f[4]
    return getattr(s, f)


def set_slot(slot, e):
    f, s = slot
    if isinstance(f, list):
        f[4] = e
    else:
        setattr(s, f, e)


def stmt_effects(s, locals_):
    """Effects (locals read/written, memory, calls, jumps, opaque) of a statement and everything nested in it."""
    eff = Effects()
    k = s.kind
    if k in ('opaque', 'pp', 'label'):
        eff.opaque = True
        return eff
    if k == 'jump':
        eff.jump = True
    if k == 'decl':
        for ptr, name, suffix, ik, init, eq in s.d.decls:
            eff.wr.add(name.t)
            if ik == '=':
                expr_effects(init, locals_, eff)
            elif ik in ('(', '={'):
                eff.opaque = True
        if s.d.static:
            eff.opaque = True
        return eff
    for slot in stmt_exprs(s):
        expr_effects(get_slot(slot), locals_, eff)
    for f in ('then', 'els', 'body'):
        x = getattr(s, f)
        if x is not None and not isinstance(x, list):
            eff.merge(stmt_effects(x, locals_))
    if k == 'block':
        for x in s.body:
            eff.merge(stmt_effects(x, locals_))
    if k == 'for' and s.init is not None:
        eff.merge(stmt_effects(s.init, locals_))
    # control transfer inside compound statements (break/continue/return/goto) pins them
    if k in ('if', 'block', 'switch') and _has_jump(s):
        eff.jump = True
    return eff


def _has_jump(s):
    for x in iter_stmts([s]):
        if x.kind in ('jump', 'label'):
            return True
    return False


def declared_locals(body):
    out = set()
    for s in iter_stmts(body):
        if s.kind == 'decl':
            for d in s.d.decls:
                out.add(d[1].t)
        if s.kind == 'for' and s.init is not None and s.init.kind == 'decl':
            for d in s.init.d.decls:
                out.add(d[1].t)
    return out


def addr_taken(body):
    """Root names of every `&x` expression in a body (such locals are treated as memory)."""
    out = set()
    for s in iter_stmts(body):
        for slot in stmt_exprs(s):
            for n, _, _ in walk(get_slot(slot)):
                if n.kind == 'un' and n.op == '&':
                    r = root_name(n.a)
                    if r:
                        out.add(r)
        if s.kind == 'for' and s.init is not None:
            for slot in stmt_exprs(s.init):
                for n, _, _ in walk(get_slot(slot)):
                    if n.kind == 'un' and n.op == '&':
                        r = root_name(n.a)
                        if r:
                            out.add(r)
    return out


def count_uses(body, name):
    n = 0
    for s in iter_stmts(body):
        toks = stmt_toks(s, []) if s.kind not in ('block', 'if', 'while', 'for', 'do', 'switch') else _own_toks(s)
        n += sum(1 for t in toks if t.k == 'id' and t.t == name)
    return n


def _own_toks(s):
    out = []
    for slot in stmt_exprs(s):
        out += etoks(get_slot(slot))
    if s.kind == 'for' and s.init is not None and s.init.kind == 'decl':
        out += decl_toks(s.init.d)
    return out


def all_tokens(s):
    return stmt_toks(s, [])


def mentions(s, name):
    return any(t.k == 'id' and t.t == name for t in all_tokens(s))
