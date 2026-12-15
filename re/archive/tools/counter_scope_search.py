r"""counter_scope_search.py: search loop-counter scoping of one function (codegen-recipes items 64, 67, 82, 91).

cl 13.10 gives every *symbol* one frame home and packs symbols by reference count (item 91), and the
`lea [a+b]` operand-order ties read the number of IL locals (items 72, 82, 91).  Whether a loop counts
with its own `for (int i = ..)` (VC7.1, for-scope off: a new variable for the loop), with a counter
it shares with neighbouring loops, or with one function-scope counter therefore decides frame slots
and register ties.  This tool enumerates those choices for the `for` loops of one function, compiles
each variant from a COPY of the TU (the real source is never written by a search), and scores it
against the original.

Usage
  counter_scope_search.py search <TU.cpp> <orig-addr> [options]
      --sym S          decorated-name substring of the function (default: from the annotation's
                       function, i.e. the compiled function defined below `// FUNCTION|STUB: .. 0x<addr>`)
      --loops a,b,..   only these loop numbers (as listed by `loops`) are varied
      --states OSF     states tried per loop: O own `for (int i`, S shared (the enclosing / an added
                       function-scope declaration of the same name), F one function-scope counter
                       shared by every loop in state F (named by --fname, default `cnt`; FITTED name)
      --fname NAME     the shared function-scope counter's name (must be unused in the function)
      --drop-pins      remove the function's zero-trip pins (`for (int z = 0; z < 0; z++) ;`, item 82)
                       from the base first (re-try a pin as a missing for-declaration)
      --exhaustive N   enumerate every state combination when there are at most N (else greedy)
      --rounds R       greedy rounds (default 4); each round tries every single-loop change of the
                       current best and keeps the best improvement
      --fpairs W       while no loop is in state F, each round also tries every pair of non-nesting
                       loops at most W apart (in the varied list) in state F (default 3; 0: off): one
                       loop alone in F is the same symbol count as O, so F groups start from pairs
      --jobs J         parallel compiles (default 4)
      --key K          ranking: exact (default: identical instructions, then frame agreement, then
                       -bytes), frame (frame agreement first) or bytes (positional byte diffs first)
      --out DIR        write the pinned copy (`pinned.cpp`), the best variant (`best.cpp`) and the
                       table (`results.txt`) there (default E:\SH3\build\counter_scope\<name>)
  counter_scope_search.py loops <TU.cpp> <orig-addr> [--drop-pins]
      list the function's for loops: number, line, counter, current form, whether its value is
      dead after the loop (only such loops are varied), nesting
  counter_scope_search.py score <TU.cpp> <orig-addr> [--sym S] [--variant FILE]
      score the TU (or FILE, a full copy of the TU) once
  counter_scope_search.py pinsweep <TU.cpp> <orig-addr>[,addr2=decorated..] [--labels L1,L2]
                          [--top-from results.txt --top-k K] [--label-file F] [--pos top,end,brace]
                          [--counts 0-120[:step]] [--jobs J (default 5)] [--listing] [--drop-pins]
                          [--show N] [--no-fidelity] [--base COPY.cpp] [--out DIR]
      the pin dimension (items 82, 92): every (counter label) x (position) x (count) of zero-trip pins
      `for (int zpN = 0; zpN < 0; zpN++) ;` (each its own local), inline on the position's line.
      Labels are search's one-character-per-loop strings (the base is always included); positions:
      top (after the opening brace), end (before the last top-level statement), brace (before the
      closing brace), stmtK (before top-level statement K, negative from the end), lineN.  Prints
      the MATCH counts per (label, position) (item 92's windows and periods) and writes best.cpp.
  counter_scope_search.py pinform <TU.cpp> <orig-addr> <pos> <count> <MACRO> <out.cpp> [--label L] [--comment C]
      the kept form: label applied, `#define MACRO <pins>  // C` on the blank line directly above the
      annotation (refused if there is none) and MACRO at the position; no line is added
  counter_scope_search.py apply <TU.cpp> <variant.cpp> <pinned.cpp>
      write variant.cpp over TU.cpp, refusing unless TU.cpp is byte-identical to pinned.cpp (the
      copy the search started from); writes are retried for 60 s and the result is hash-checked

Every subcommand except apply also takes --allow-goto (vary loops in functions with `goto`).
Environment: COUNTER_SCOPE_ROOT overrides the scratch/output root E:\SH3\build\counter_scope.
Matching-side search tool.

Scores (one line per variant): size (ours / original), bytes (positional byte differences with our
relocation fields masked, plus the size difference: sh3match's byte_diffs up to its relocation
checks), exact (identical instructions, registers and esp offsets kept, relocated fields masked,
difflib over the whole function), frame (frame_map: N of M aligned frame accesses at the original
offset).  bytes 0 at the original size is a MATCH candidate: confirm with sh3match after `apply`.

Fidelity: the copy is compiled from a scratch directory with cwd, flags, includes, PCH and
`__FILE__`/`__LINE__` of the real compile (a `#line` directive names the original path; for a /Yu
TU it is placed after the PCH include line).  `search` and `score` first compare the base copy's
object with an in-place compile of the real TU (every code section's bytes) and stop if they differ.

Semantics: a loop is varied only when its init clause assigns the counter (`i = ..` or `int i = ..`,
one declarator, an integer type, or a pointer `T* p = ..` (states O and S only)), the counter's address is never taken in the function, and the
next occurrence of the counter after the loop (following every enclosing loop's back edge) is a
write: then no read sees which variable the loop used and every variant behaves the same.  Paths
through `goto` follow the jump to its label.  The loops
in state F must not nest.  Scripted edits skip string literals, character literals and comments
(the lexer) and never add or remove a line (a declaration that has to be added goes on the
function's opening-brace line).

Scope of the edits: only the header's `int ` and renames of the counter inside a loop (header and
body) and one declaration after the opening brace.  Mark kept declarations FITTED where several
forms give the same code (codegen-recipes item 64).
"""
import argparse
import difflib
import hashlib
import itertools
import os
import re
import shutil
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import capstone  # noqa: E402

import cltmp  # noqa: E402
import frame_map  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402

SCRATCH = os.environ.get('COUNTER_SCOPE_ROOT') or r'E:\SH3\build\counter_scope'
INT_TYPES = {'int', 'unsigned', 'signed', 'short', 'long', 'char', 'bool'}

# ---------------------------------------------------------------- lexer


class Tok:
    __slots__ = ('kind', 'text', 'start', 'end', 'line')

    def __init__(self, kind, text, start, end, line):
        self.kind, self.text, self.start, self.end, self.line = kind, text, start, end, line

    def __repr__(self):
        return '%s:%r@%d' % (self.kind, self.text, self.line)


_TOKRE = re.compile(r'''
    (?P<ws>[ \t\r\f\v]+) | (?P<nl>\n) |
    (?P<lc>//[^\n]*) | (?P<bc>/\*.*?\*/) |
    (?P<str>L?"(?:\\.|[^"\\\n])*") | (?P<chr>L?'(?:\\.|[^'\\\n])*') |
    (?P<num>\.?[0-9](?:[eE][+-]|[pP][+-]|[0-9A-Za-z_.])*) |
    (?P<id>[A-Za-z_]\w*) |
    (?P<op>->\*|<<=|>>=|\.\.\.|::|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|.)
''', re.S | re.X)


def lex(text):
    """Code tokens only (comments, strings, char literals and preprocessor lines are skipped as
    code but strings/chars are kept as kind 'str' so statements still parse)."""
    toks = []
    line = 1
    pos = 0
    bol = True          # at the beginning of a line (only whitespace so far)
    n = len(text)
    while pos < n:
        if bol:
            m = re.match(r'[ \t]*#', text[pos:pos + 200])
            if m:
                # preprocessor line, with backslash continuations
                end = pos
                while True:
                    e = text.find('\n', end)
                    if e < 0:
                        e = n
                    seg = text[end:e].rstrip('\r')
                    if seg.endswith('\\') and e < n:
                        line += 1
                        end = e + 1
                        continue
                    break
                pos = e
                bol = False
                continue
        m = _TOKRE.match(text, pos)
        if not m:
            raise ValueError('lex error at line %d' % line)
        k = m.lastgroup
        s = m.group()
        if k == 'nl':
            line += 1
            bol = True
        elif k in ('ws',):
            pass
        elif k in ('lc', 'bc'):
            line += s.count('\n')
            if s.count('\n'):
                bol = False
        else:
            toks.append(Tok('str' if k in ('str', 'chr') else k, s, m.start(), m.end(), line))
            bol = False
        pos = m.end()
    return toks


def match_close(toks, i):
    """Index of the bracket closing toks[i] ('(', '{' or '[')."""
    o = toks[i].text
    c = {'(': ')', '{': '}', '[': ']'}[o]
    d = 0
    for k in range(i, len(toks)):
        t = toks[k].text
        if toks[k].kind != 'op':
            continue
        if t == o:
            d += 1
        elif t == c:
            d -= 1
            if d == 0:
                return k
    raise ValueError('unbalanced %s at line %d' % (o, toks[i].line))


def stmt_end(toks, i):
    """Index of the last token of the statement starting at toks[i]."""
    t = toks[i]
    if t.text == '{':
        return match_close(toks, i)
    if t.kind == 'id' and t.text in ('for', 'while', 'switch'):
        c = match_close(toks, i + 1)
        return stmt_end(toks, c + 1)
    if t.kind == 'id' and t.text == 'if':
        c = match_close(toks, i + 1)
        e = stmt_end(toks, c + 1)
        if e + 1 < len(toks) and toks[e + 1].text == 'else':
            return stmt_end(toks, e + 2)
        return e
    if t.kind == 'id' and t.text == 'do':
        e = stmt_end(toks, i + 1)
        # while ( .. ) ;
        c = match_close(toks, e + 2)
        return c + 1
    if t.kind == 'id' and t.text in ('case', 'default'):
        k = i
        while toks[k].text != ':':
            k += 1
        return k
    # a labelled statement `name :` (not `::`)
    if t.kind == 'id' and i + 1 < len(toks) and toks[i + 1].text == ':' and t.text not in ('public', 'private', 'protected'):
        return i + 1
    k = i
    while True:
        x = toks[k]
        if x.kind == 'op' and x.text in ('(', '[', '{'):
            k = match_close(toks, k) + 1
            continue
        if x.text == ';':
            return k
        k += 1


# ---------------------------------------------------------------- the function and its loops


class Loop:
    def __init__(self, n, tok_for, lpar, rpar, body_lo, body_hi):
        self.n = n
        self.tok_for, self.lpar, self.rpar, self.body_lo, self.body_hi = tok_for, lpar, rpar, body_lo, body_hi
        self.name = None
        self.declared = False        # `for (int i = ..`
        self.type_toks = None        # (first, last) token index of the declared type in the header
        self.ok = False
        self.why = ''
        self.parents = []            # enclosing loops (any kind): (header_lo, body_lo, body_hi)
        self.line = None
        self.ptr = False             # a pointer counter (`for (T* p = ..`): states O and S only

    def __repr__(self):
        return 'loop %d line %d %s%s' % (self.n, self.line, 'int ' if self.declared else '', self.name)


class Func:
    pass


def find_function(text, toks, addr):
    """Token range (open brace, close brace) of the function annotated with `addr`."""
    pat = re.compile(r'^\s*//\s*(?:FUNCTION|STUB)\s*:\s*\S+\s+0x0*%x\b' % addr, re.I | re.M)
    m = pat.search(text)
    if not m:
        raise SystemExit('no annotation for %#x' % addr)
    pos = m.end()
    k = next(i for i, t in enumerate(toks) if t.start >= pos)
    # the first '{' at depth 0 after a ')' (skipping a ctor's initializer list)
    while True:
        t = toks[k]
        if t.text == '(':
            k = match_close(toks, k) + 1
            continue
        if t.text == '{':
            # the annotation's own line (the pattern's leading \s* can start on an earlier blank line)
            return k, match_close(toks, k), text[:text.index('//', m.start())].count('\n') + 1
        if t.text == ';':
            raise SystemExit('annotation %#x is not followed by a definition' % addr)
        k += 1


ENCLOSERS = ('for', 'while', 'do')


def analyse(text, addr, allow_goto=False):
    """Func for the function annotated with addr: tokens, body range and its `for` loops, each marked
    ok (may be varied) or with the reason it is fixed (see "Semantics" in the module docstring)."""
    toks = lex(text)
    lo, hi, annot_line = find_function(text, toks, addr)
    f = Func()
    f.text, f.toks, f.lo, f.hi, f.annot_line = text, toks, lo, hi, annot_line
    f.loops = []
    f.enclosers = []          # (kind, header_lo, body_lo, body_hi)
    f.has_goto = any(t.kind == 'id' and t.text == 'goto' for t in toks[lo:hi])
    for k in range(lo + 1, hi):
        t = toks[k]
        if t.kind != 'id' or t.text not in ENCLOSERS:
            continue
        if t.text == 'do':
            b0 = k + 1
            b1 = stmt_end(toks, b0)
            c = match_close(toks, b1 + 2)
            f.enclosers.append(('do', k, b0, c))
            continue
        if toks[k + 1].text != '(':
            continue
        rp = match_close(toks, k + 1)
        if t.text == 'while':
            # the tail of a do-while has no body
            if toks[rp + 1].text == ';' and any(e[0] == 'do' and e[3] == rp + 1 for e in f.enclosers):
                continue
            b1 = stmt_end(toks, rp + 1)
            f.enclosers.append(('while', k, rp + 1, b1))
            continue
        b1 = stmt_end(toks, rp + 1)
        f.enclosers.append(('for', k, rp + 1, b1))
        L = Loop(len(f.loops), k, k + 1, rp, rp + 1, b1)
        L.line = t.line
        f.loops.append(L)
    # init clause of each for loop
    for L in f.loops:
        semi = L.lpar + 1
        d = 0
        while True:
            x = toks[semi]
            if x.text in ('(', '[', '{'):
                d += 1
            elif x.text in (')', ']', '}'):
                d -= 1
            elif x.text == ';' and d == 0:
                break
            semi += 1
        init = list(range(L.lpar + 1, semi))
        L.init = init
        words = [toks[i] for i in init]
        ti = 0
        while ti < len(words) and words[ti].kind == 'id' and words[ti].text in INT_TYPES:
            ti += 1
        if ti and ti + 1 < len(words) and words[ti].kind == 'id' and words[ti + 1].text == '=':
            L.declared = True
            L.type_toks = (init[0], init[ti - 1])
            L.name = words[ti].text
            L.name_tok = init[ti]
            rest = init[ti + 2:]
        elif len(words) >= 2 and words[0].kind == 'id' and words[1].text == '=':
            L.name = words[0].text
            L.name_tok = init[0]
            rest = init[2:]
        elif ptr_decl(words) is not None:
            k = ptr_decl(words)
            L.declared = True
            L.ptr = True
            L.type_toks = (init[0], init[k - 1])
            L.name = words[k].text
            L.name_tok = init[k]
            rest = init[k + 2:]
        else:
            L.why = 'init clause is not `[int] name = ..`'
            continue
        if any(toks[i].text == ',' for i in rest):
            L.why = 'comma in the init clause'
            L.name = None
            continue
    for L in f.loops:
        L.parents = [e for e in f.enclosers if e[1] < L.tok_for and L.body_hi <= e[3] and e[1] != L.tok_for]
    f.decl_types = declared_types(f)
    for L in f.loops:
        if L.name is None:
            continue
        ok, why = live_out_dead(f, L)
        if ok and not L.declared and f.decl_types.get(L.name) is None:
            ok, why = False, 'no integer declaration of %s found' % L.name
        L.ok, L.why = ok, why
    return f


def ptr_decl(words):
    """`T [::T]* *.. name =`: index of the name, else None."""
    k = 0
    stars = 0
    while k < len(words) and (words[k].kind == 'id' or words[k].text in ('::', '*')):
        if words[k].text == '*':
            stars += 1
        k += 1
        if k < len(words) and words[k].text == '=' and words[k - 1].kind == 'id' and stars and k >= 3:
            return k - 1
    return None


def declared_types(f):
    """name -> type text of an integer declaration of the name inside the function (statement
    or for-init), or of a parameter."""
    toks = f.toks
    out = {}
    # parameters: the tokens between the last '(' .. ')' before the body
    k = f.lo - 1
    while k > 0 and toks[k].text != ')':
        k -= 1
    depth = 0
    j = k
    while j > 0:
        if toks[j].text == ')':
            depth += 1
        elif toks[j].text == '(':
            depth -= 1
            if depth == 0:
                break
        j -= 1
    spans = [(j + 1, k), (f.lo + 1, f.hi)]
    for a, b in spans:
        i = a
        while i < b:
            t = toks[i]
            if t.kind == 'id' and t.text in INT_TYPES and (i == a or toks[i - 1].text in ('(', ';', '{', '}', ',', ')') or
                                                         toks[i - 1].text in INT_TYPES or toks[i - 1].text == 'for'):
                j = i
                while j < b and toks[j].kind == 'id' and toks[j].text in INT_TYPES:
                    j += 1
                typ = ' '.join(toks[x].text for x in range(i, j))
                # declarators: name [= ..] (, name [= ..])*
                while j < b and toks[j].kind == 'id':
                    out.setdefault(toks[j].text, typ)
                    j += 1
                    # skip to ',' or ';' at depth 0
                    d = 0
                    while j < b:
                        x = toks[j].text
                        if x in ('(', '[', '{'):
                            d += 1
                        elif x in (')', ']', '}'):
                            if d == 0:
                                break
                            d -= 1
                        elif d == 0 and x in (',', ';'):
                            break
                        j += 1
                    if j < b and toks[j].text == ',':
                        j += 1
                        continue
                    break
                i = j
                continue
            i += 1
    return out


def is_decl(toks, i):
    """toks[i] is a name declared here (`int i`, or a further declarator `int a, i`)?"""
    prv = toks[i - 1].text if i > 0 else ''
    if prv in INT_TYPES:
        return True
    if prv == ',':
        # a further declarator of a declaration statement: look back for a type at statement start
        k = i - 1
        d = 0
        while k > 0:
            x = toks[k].text
            if x in (')', ']'):
                d += 1
            elif x in ('(', '['):
                if d == 0:
                    break
                d -= 1
            elif d == 0 and x in (';', '{', '}'):
                break
            k -= 1
        if toks[k + 1].text in INT_TYPES:
            return True
    return False


def is_write(toks, i):
    """toks[i] is the name: is this occurrence a plain write (`name = ..` or a declaration)?"""
    nxt = toks[i + 1].text if i + 1 < len(toks) else ''
    prv = toks[i - 1].text if i > 0 else ''
    if is_decl(toks, i):
        return True
    return nxt == '=' and prv not in ('.', '->', '::', '&', '*', '[')


def path_ranges(f, pos, stop):
    """Token ranges control can reach from token `pos` in textual order: to the end of each
    enclosing loop, around its back edge (header and body up to `stop`), then on after it."""
    toks = f.toks
    out = []
    start = pos
    encl = [e for e in f.enclosers if e[1] < pos <= e[3]]
    for kind, h, b0, b1 in sorted(encl, key=lambda e: e[3] - e[1]):
        out.append((start, b1 + 1))
        out.append((b0 if kind == 'do' else h, stop))
        start = b1 + 1
    out.append((start, f.hi))
    return out


def live_out_dead(f, L):
    """The counter's value after the loop is never read: on every path from the loop's exit
    (fall-through, enclosing loops' back edges, gotos to their labels) the next occurrence of the
    name is a write."""
    toks = f.toks
    name = L.name
    occ = [i for i in range(f.lo + 1, f.hi) if toks[i].kind == 'id' and toks[i].text == name]
    for i in occ:
        if toks[i - 1].text == '&' and toks[i - 2].text in ('(', ',', '=', 'return', '?', ':'):
            return False, 'address of %s taken (line %d)' % (name, toks[i].line)
    labels = {}
    for i in range(f.lo + 1, f.hi):
        t = toks[i]
        if t.kind == 'id' and toks[i + 1].text == ':' and toks[i - 1].text in (';', '{', '}', ':') and \
                t.text not in ('default', 'public', 'private', 'protected') and toks[i - 1].text != '?':
            labels[t.text] = i
    occset = set(occ)
    seen = set()
    work = [(L.body_hi + 1, L.tok_for)]
    while work:
        pos, stop = work.pop()
        if pos in seen:
            continue
        seen.add(pos)
        for a, b in path_ranges(f, pos, stop):
            hit = False
            for i in range(a, b):
                if i in occset:
                    if not is_write(toks, i):
                        return False, '%s read after the loop (line %d)' % (name, toks[i].line)
                    hit = True
                    break
                t = toks[i]
                if t.kind == 'id' and t.text == 'goto':
                    lab = toks[i + 1].text
                    if lab not in labels:
                        return False, 'goto %s: label not found' % lab
                    work.append((labels[lab], labels[lab]))
            if hit:
                break
    return True, ''


# ---------------------------------------------------------------- variants


def make_variant(f, states, fname='cnt'):
    """states: {loop number: 'O' | 'S' | 'F'} (loops not named keep their form).  Returns the new
    text (same line count) or raises ValueError."""
    toks = f.toks
    edits = []          # (start, end, replacement)
    floops = [f.loops[n] for n, s in states.items() if s == 'F']
    for a, b in itertools.combinations(floops, 2):
        if a.tok_for < b.tok_for <= a.body_hi or b.tok_for < a.tok_for <= b.body_hi:
            raise ValueError('loops %d and %d in state F nest' % (a.n, b.n))
    need_decl = {}      # name -> type for an added function-scope declaration
    if floops:
        if any(t.kind == 'id' and t.text == fname for t in toks[f.lo:f.hi]):
            raise ValueError('%s already used in the function' % fname)
        need_decl[fname] = 'int'
    # which loops keep (or get) a for-declaration of each name, to know whether S needs a declaration
    for n, s in states.items():
        L = f.loops[n]
        if not L.ok:
            raise ValueError('loop %d is not variable: %s' % (n, L.why))
        typ = ' '.join(toks[i].text for i in range(L.type_toks[0], L.type_toks[1] + 1)) if L.declared else \
            f.decl_types.get(L.name, 'int')
        if s == 'F' and L.ptr:
            raise ValueError('loop %d: a pointer counter has no state F' % n)
        if s == 'O':
            if not L.declared:
                edits.append((toks[L.name_tok].start, toks[L.name_tok].start, typ + ' '))
        elif s in ('S', 'F'):
            if L.declared:
                edits.append((toks[L.type_toks[0]].start, toks[L.name_tok].start, ''))
            if s == 'F':
                for i in range(L.lpar, L.body_hi + 1):
                    t = toks[i]
                    if t.kind == 'id' and t.text == L.name and toks[i - 1].text not in ('.', '->', '::'):
                        if toks[i - 1].text in INT_TYPES and i != L.name_tok:
                            raise ValueError('loop %d redeclares %s inside' % (n, L.name))
                        edits.append((t.start, t.end, fname))
        else:
            raise ValueError('state %r' % s)
    text = f.text
    # does every name still have a declaration visible at each use? Let the compiler decide, but
    # add a function-scope declaration when an S loop's name would have none: a declaration
    # statement (not a for-init) of the name, or a for-declaration that stays, before the loop in
    # an enclosing block.
    for n, s in states.items():
        if s != 'S':
            continue
        L = f.loops[n]
        if not has_visible_decl(f, L, states):
            if L.ptr:
                need_decl.setdefault(L.name, ' '.join(toks[i].text for i in range(L.type_toks[0], L.type_toks[1] + 1)))
            else:
                need_decl.setdefault(L.name, f.decl_types.get(L.name, 'int'))
    if need_decl:
        ob = toks[f.lo]
        decl = ' ' + ' '.join('%s %s;' % (t, nm) for nm, t in sorted(need_decl.items()))
        edits.append((ob.end, ob.end, decl))
    edits.sort(key=lambda e: (e[0], e[1]))
    out = []
    pos = 0
    for a, b, r in edits:
        if a < pos:
            raise ValueError('overlapping edits')
        out.append(text[pos:a])
        out.append(r)
        pos = b
    out.append(text[pos:])
    new = ''.join(out)
    if new.count('\n') != text.count('\n'):
        raise ValueError('line count changed')
    return new


def has_visible_decl(f, L, states):
    """True when a declaration of loop L's counter name in an enclosing block precedes L (under `states`)."""
    toks = f.toks
    blocks = enclosing_blocks(f, L.tok_for)
    for i in range(f.lo + 1, L.tok_for):
        t = toks[i]
        if t.kind != 'id' or t.text != L.name or not is_decl(toks, i):
            continue
        # a for-declaration of another loop counts only if that loop keeps it
        other = next((M for M in f.loops if M.declared and M.name_tok == i), None)
        if other is not None and states.get(other.n, 'O') != 'O':
            continue
        # in a block enclosing L?
        if any(b0 < i < b1 for b0, b1 in blocks):
            return True
    return False


def enclosing_blocks(f, k):
    """[(open, close)] token indices of the `{ }` blocks of the function that contain token k."""
    toks = f.toks
    out = []
    stack = []
    for i in range(f.lo, f.hi + 1):
        if toks[i].text == '{':
            stack.append(i)
        elif toks[i].text == '}':
            o = stack.pop()
            if o < k < i:
                out.append((o, i))
    return out


ZERO_PIN = re.compile(r'for\s*\(\s*int\s+(\w+)\s*=\s*0\s*;\s*\1\s*<\s*0\s*;\s*\1\s*\+\+\s*\)\s*;')

# ---------------------------------------------------------------- the pin dimension (items 82, 92)

PIN_PREFIX = 'zp'


def top_statements(f):
    """Token index ranges (first, last) of the function body's top-level statements."""
    toks = f.toks
    out = []
    k = f.lo + 1
    while k < f.hi:
        e = stmt_end(toks, k)
        out.append((k, e))
        k = e + 1
    return out


def pin_offset(f, pos):
    """Character offset where pins go for position `pos`:
       top     after the opening brace (on its line)
       end     before the function's last top-level statement (item 92's SaveCareerSection form)
       brace   before the closing brace (item 92's ReadCareerFile form)
       stmtK   before top-level statement K (0-based; negative counts from the end)
       lineN   before the first code token on source line N (inside the function)"""
    toks = f.toks
    if pos == 'top':
        return toks[f.lo].end, ' '
    if pos == 'brace':
        return toks[f.hi].start, ''
    sts = top_statements(f)
    if pos == 'end' or pos.startswith('stmt'):
        k = -1 if pos == 'end' else int(pos[4:])
        if not sts:
            raise ValueError('function has no statements')
        try:
            return toks[sts[k][0]].start, ''
        except IndexError:
            raise ValueError('no top-level statement %d' % k)
    if pos.startswith('line'):
        n = int(pos[4:])
        for i in range(f.lo + 1, f.hi + 1):
            if toks[i].line == n:
                return toks[i].start, ''
        raise ValueError('no code token on line %d in the function' % n)
    raise ValueError('pin position %r' % pos)


def pin_text(count, prefix=PIN_PREFIX):
    return ''.join('for (int %s%d = 0; %s%d < 0; %s%d++) ; ' % (prefix, i, prefix, i, prefix, i) for i in range(count))


def add_pins(text, addr, pos, count, macro=None, comment='', allow_goto=False):
    """`text` with `count` zero-trip pins (each its own `for (int zpN`, item 92) at `pos` of the
    function annotated with `addr`.  No line is added: inline, or with `macro` a `#define` on the
    blank line directly above the annotation and the macro name at the position."""
    if count == 0:
        return text
    f = analyse(text, addr, allow_goto)
    used = {t.text for t in f.toks[f.lo:f.hi + 1] if t.kind == 'id'}
    if any(n.startswith(PIN_PREFIX) and n[len(PIN_PREFIX):].isdigit() for n in used):
        raise ValueError('pin names %sN already used in the function' % PIN_PREFIX)
    off, sep = pin_offset(f, pos)
    body = pin_text(count).rstrip()
    if macro is None:
        new = text[:off] + sep + body + ' ' + text[off:]
    else:
        if re.search(r'\b%s\b' % re.escape(macro), text):
            raise ValueError('macro name %s already used' % macro)
        lines = text.split('\n')
        k = f.annot_line - 2            # 0-based index of the line above the annotation
        while k >= 0 and lines[k].strip().startswith('//'):
            k -= 1                      # above a comment block that heads the function
        if k < 0 or lines[k].strip():
            raise ValueError('no blank line directly above the annotation (line %d)' % (k + 1))
        cr = '\r' if lines[k].endswith('\r') else ''
        start = sum(len(l) + 1 for l in lines[:k])
        define = '#define %s %s%s%s' % (macro, body, ('  // ' + comment) if comment else '', cr)
        old = lines[k]
        if off < start:
            raise ValueError('pin position above the annotation')
        new = text[:off] + sep + macro + ' ' + text[off:]
        new = new[:start] + define + new[start + len(old):]
    if new.count('\n') != text.count('\n'):
        raise ValueError('line count changed')
    return new


def statement_lines(f):
    """Source lines inside the function body whose first code token starts a statement (the previous
    code token is `{`, `}`, `;` or a label/case colon): candidate pin positions (`lines` mode)."""
    toks = f.toks
    out = []
    seen = set()
    for i in range(f.lo + 1, f.hi):
        t = toks[i]
        if t.line in seen or toks[i - 1].line == t.line:
            continue
        seen.add(t.line)
        if toks[i - 1].text in ('{', '}', ';', ':') and t.text not in ('else', '}', 'case', 'default', 'while', 'catch') \
                and not (toks[i - 1].text == ':' and toks[i - 2].text == '?'):
            out.append(t.line)
    return out


def parse_counts(spec):
    """Sorted pin counts from a spec like '0-120', '0-60:5,80' (ranges with optional :step, single values)."""
    out = []
    for part in spec.split(','):
        if '-' in part:
            a, b = part.split('-', 1)
            step = 1
            if ':' in b:
                b, step = b.split(':')
            out += list(range(int(a), int(b) + 1, int(step)))
        else:
            out.append(int(part))
    return sorted(set(out))


def states_from_label(f, label):
    """Inverse of label_of: one character per loop, O/S/F set that loop, anything else keeps it."""
    if len(label) != len(f.loops):
        raise ValueError('label %r has %d characters for %d loops' % (label, len(label), len(f.loops)))
    return {L.n: c for L, c in zip(f.loops, label) if c in 'OSF' and L.ok}


def drop_pins(text, f):
    """Remove the zero-trip pins of the function (text outside comments/strings only: the pin
    pattern is matched on code token boundaries)."""
    a, b = f.toks[f.lo].start, f.toks[f.hi].end
    body = text[a:b]
    spans = []
    for m in ZERO_PIN.finditer(body):
        s, e = a + m.start(), a + m.end()
        # inside a code token run? check the 'for' token is a code token
        if any(t.start == s and t.text == 'for' for t in f.toks[f.lo:f.hi]):
            spans.append((s, e))
    for s, e in reversed(spans):
        text = text[:s] + text[e:]
    return text, len(spans)


# ---------------------------------------------------------------- compiling a copy


def _hash(b):
    return hashlib.sha256(b).hexdigest()


def compile_copy(cpp, text, workdir, listing=True):
    """Compile `text` as if it were `cpp` (same cwd, flags, includes, PCH, __FILE__ and __LINE__).
    Returns (obj path, listing text or None)."""
    cpp = os.path.abspath(cpp)
    proj_dir, cfg = sh3match.find_build_json(cpp)
    rel = os.path.relpath(cpp, proj_dir)
    flags, pch = sh3match.tu_flags(cfg, rel)
    inc = ['/I', os.path.dirname(sh3match.to_build_path(cpp))]
    for i in cfg.get('includes', []):
        inc += ['/I', sh3match.toolpaths.tool_path(i)]     # tp: / SH3_TOOLS, as sh3match compiles
    flags = flags + inc
    src_name = cfg.get('source_prefix', '.\\') + rel
    nl = '\r\n' if '\r\n' in text else '\n'
    lines = text.split('\n')
    lit = src_name.replace('\\', '\\\\')
    if pch:
        hdr = pch.get('header', 'StdAfx.h').lower()
        k = next((i for i, l in enumerate(lines) if re.match(r'\s*#\s*include\s*"([^"]+)"', l) and
                  re.match(r'\s*#\s*include\s*"([^"]+)"', l).group(1).lower() == hdr), None)
        if k is None:
            raise SystemExit('PCH include not found')
        lines.insert(k + 1, '#line %d "%s"%s' % (k + 2, lit, '\r' if nl == '\r\n' else ''))
    else:
        lines.insert(0, '#line 1 "%s"%s' % (lit, '\r' if nl == '\r\n' else ''))
    os.makedirs(workdir, exist_ok=True)
    src = os.path.join(workdir, os.path.basename(cpp))
    with open(src, 'w', encoding='latin1', newline='') as fh:
        fh.write('\n'.join(lines))
    obj = os.path.join(workdir, 'out.obj')
    asm = os.path.join(workdir, 'out.cod')
    cwd = sh3match.to_build_path(proj_dir)
    env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES),
               PATH=os.path.join(sh3match.VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl = os.path.join(sh3match.VC, 'bin', 'cl.exe')
    if pch:
        pfile = os.path.join(workdir, 'cs_pch.pch')
        psrc = cfg.get('source_prefix', '.\\') + pch.get('source', 'StdAfx.cpp')
        r = cltmp.run([cl] + flags + ['/Yc' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile,
                                      '/Fo' + os.path.join(workdir, 'cs_pch.obj'), psrc],
                      cwd=cwd, env=env, capture_output=True, text=True)
        if r.returncode:
            return None, r.stdout + r.stderr
        flags = flags + ['/Yu' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile]
    extra = ['/FAsc', '/Fa' + asm] if listing else []
    r = cltmp.run([cl] + flags + extra + ['/Fo' + obj, src], cwd=cwd, env=env, capture_output=True, text=True)
    if r.returncode:
        return None, r.stdout + r.stderr
    lst = open(asm, encoding='latin1').read() if listing else None
    return obj, lst


def code_sections(obj):
    o = CoffObject.load(obj)
    return o, {n: bytes(s.data) for n, s in sh3match.compiled_functions(o)}


# ---------------------------------------------------------------- scoring

_MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
_REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p)\b')


def _norm(ins, mask):
    s = ins.mnemonic + ' ' + ins.op_str
    if mask is None or any((ins.address + k) in mask for k in range(ins.size)):
        s = re.sub(r'0x[0-9a-f]{5,8}', 'X', s)
    if ins.mnemonic.startswith('j') or (ins.mnemonic == 'call' and 'ptr' not in ins.op_str and not _REG.fullmatch(ins.op_str)):
        s = ins.mnemonic + ' T'
    return s


def exact_count(ours, omask, orig):
    a = [_norm(i, omask) for i in _MD.disasm(ours, 0)]
    b = [_norm(i, None) for i in _MD.disasm(orig, 0)]
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    return sum(t.size for t in sm.get_matching_blocks()), len(b)


def byte_diffs(ours, omask, orig):
    n = abs(len(ours) - len(orig))
    for i in range(min(len(ours), len(orig))):
        if i not in omask and ours[i] != orig[i]:
            n += 1
    return n


class Target:
    def __init__(self, cpp, addr, sym=None):
        self.cpp = os.path.abspath(cpp)
        self.addr = addr
        _, cfg = sh3match.find_build_json(self.cpp)
        self.image = cfg.get('image', 'sh3exe')
        self.sym = sym
        self.orig = None

    def pick(self, obj, lst):
        """(decorated name, bytes, reloc mask, ListingFunc) of the function in a compiled copy."""
        o = CoffObject.load(obj)
        funcs = sh3match.compiled_functions(o)
        if self.sym is None:
            raise SystemExit('--sym needed')
        cands = [(n, s) for n, s in funcs if self.sym in n]
        if len(cands) != 1:
            raise SystemExit('--sym %r matches %d functions: %s' % (self.sym, len(cands), [n for n, s in cands][:8]))
        name, sec = cands[0]
        data = bytes(sec.data)
        mask = frame_map.reloc_offsets(sec)
        lf = frame_map.parse_listing(lst, name) if lst else None
        if self.orig is None:
            self.orig = frame_map.original_bytes(self.image, self.addr, len(data))
        return name, data, mask, lf

    def score(self, obj, lst):
        """Score dict of a compiled copy: size, positional byte diffs, exact instructions, frame agreement, match."""
        name, data, mask, lf = self.pick(obj, lst)
        exact, total = exact_count(data, mask, self.orig)
        bd = byte_diffs(data, mask, self.orig)
        fs = ft = 0
        if lf is not None:
            try:
                fm = frame_map.map_frame(lf, data, mask, self.orig)
                fs, ft = fm.agreement()
            except Exception:
                pass
        return {'size': len(data), 'osize': len(self.orig), 'bytes': bd, 'exact': exact, 'total': total,
                'frame': fs, 'ftotal': ft, 'match': bd == 0 and len(data) == len(self.orig)}


def fmt(sc):
    if sc is None:
        return 'COMPILE FAILED'
    return 'size %5d/%-5d bytes %5d exact %5d/%-5d frame %4d/%-4d%s' % (
        sc['size'], sc['osize'], sc['bytes'], sc['exact'], sc['total'], sc['frame'], sc['ftotal'],
        '  MATCH?' if sc['match'] else '')


def keyfn(kind):
    if kind == 'frame':
        return lambda s: (s['match'], s['frame'], s['exact'], -s['bytes'])
    if kind == 'bytes':
        return lambda s: (s['match'], -s['bytes'], s['exact'], s['frame'])
    return lambda s: (s['match'], s['exact'], s['frame'], -s['bytes'])


# ---------------------------------------------------------------- commands


def guess_sym(cpp, text, addr):
    """The function name written after the annotation, as a decorated-name substring."""
    m = re.search(r'^\s*//\s*(?:FUNCTION|STUB)\s*:\s*\S+\s+0x0*%x\b[^\n]*\n(?:\s*//[^\n]*\n|\s*\n)*([^\n]*)' % addr,
                  text, re.I | re.M)
    if not m:
        return None
    head = m.group(1)
    m2 = re.search(r'([A-Za-z_]\w*)::(~?[A-Za-z_]\w*)\s*\(', head)
    if m2:
        cls, fn = m2.groups()
        if fn == cls:
            return '??0%s@@' % cls
        if fn == '~' + cls:
            return '??1%s@@' % cls
        return '?%s@%s@@' % (fn, cls)
    m2 = re.search(r'([A-Za-z_]\w*)\s*\(', head)
    return '?%s@@' % m2.group(1) if m2 else None


def check_fidelity(cpp, text, work):
    """The base copy's object equals the in-place compile of the real TU (every code section)."""
    proj, cfg = sh3match.find_build_json(cpp)
    real = os.path.join(work, 'real.obj')
    sh3match.compile_tu(cpp, proj, cfg, real, workdir=tempfile.mkdtemp(prefix='cs_real.', dir=work))
    obj, err = compile_copy(cpp, text, os.path.join(work, 'base'), listing=False)
    if obj is None:
        raise SystemExit('base copy does not compile:\n' + err[-3000:])
    _, a = code_sections(real)
    _, b = code_sections(obj)
    bad = [n for n in a if a.get(n) != b.get(n)] + [n for n in b if n not in a]
    return bad


def run_variants(target, cpp, texts, work, jobs):
    """texts: [(label, text)] -> {label: score or None}"""
    res = {}

    def one(arg):
        k, (label, text) = arg
        d = os.path.join(work, 'v%04d' % k)
        try:
            obj, lst = compile_copy(cpp, text, d)
            if obj is None:
                return label, None
            return label, target.score(obj, lst)
        finally:
            shutil.rmtree(d, ignore_errors=True)
    with ThreadPoolExecutor(jobs) as ex:
        for label, sc in ex.map(one, list(enumerate(texts))):
            res[label] = sc
    return res


def label_of(states, f):
    return ''.join(states.get(L.n, '.') if L.ok else '-' for L in f.loops)


def current_state(L):
    return 'O' if L.declared else 'S'


def cmd_loops(a):
    """`loops` command: list the function's for loops and whether each is varied."""
    text = open(a.cpp, encoding='latin1', newline='').read()
    f = analyse(text, a.addr, a.allow_goto)
    if a.drop_pins:
        text, n = drop_pins(text, f)
        print('dropped %d zero-trip pins' % n)
        f = analyse(text, a.addr, a.allow_goto)
    print('function body lines %d-%d, %d for loops%s' % (f.toks[f.lo].line, f.toks[f.hi].line, len(f.loops),
                                                          ', has goto' if f.has_goto else ''))
    for L in f.loops:
        depth = len(L.parents)
        print('%3d  line %5d  depth %d  %-10s %-4s %s' % (L.n, L.line, depth, L.name or '?',
                                                          ('own' if L.declared else 'shr') if L.name else '',
                                                          'varied' if L.ok else 'fixed: ' + L.why))
    return f


def cmd_score(a):
    """`score` command: compile the TU (or --variant) once and print its score line."""
    text = open(a.variant or a.cpp, encoding='latin1', newline='').read()
    sym = a.sym or guess_sym(a.cpp, text, a.addr)
    t = Target(a.cpp, a.addr, sym)
    work = tempfile.mkdtemp(prefix='score.', dir=_root())
    try:
        obj, lst = compile_copy(a.cpp, text, work)
        if obj is None:
            print(lst[-3000:])
            return 1
        print(fmt(t.score(obj, lst)))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


def _root():
    os.makedirs(SCRATCH, exist_ok=True)
    return SCRATCH


def cmd_search(a):
    """`search` command: fidelity check, then exhaustive or greedy search over loop states; writes OUT."""
    pinned_text = open(a.cpp, encoding='latin1', newline='').read()
    text = pinned_text
    f = analyse(text, a.addr, a.allow_goto)
    if a.drop_pins:
        text, n = drop_pins(text, f)
        print('dropped %d zero-trip pins from the base' % n)
        f = analyse(text, a.addr, a.allow_goto)
    sym = a.sym or guess_sym(a.cpp, text, a.addr)
    target = Target(a.cpp, a.addr, sym)
    name = '%s_%x' % (os.path.splitext(os.path.basename(a.cpp))[0], a.addr)
    out = a.out or os.path.join(_root(), name)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'pinned.cpp'), 'w', encoding='latin1', newline='') as fh:
        fh.write(pinned_text)
    work = tempfile.mkdtemp(prefix='w.', dir=out)
    log = open(os.path.join(out, 'results.txt'), 'w')

    def say(s):
        print(s)
        log.write(s + '\n')
        log.flush()
    try:
        bad = check_fidelity(a.cpp, pinned_text, work)
        if bad:
            say('FIDELITY: the copy compiles differently from the real TU in %d functions (%s); stopping'
                % (len(bad), bad[:4]))
            return 2
        sel = set(int(x) for x in a.loops.split(',')) if a.loops else None
        var = [L for L in f.loops if L.ok and (sel is None or L.n in sel)]
        say('%s %#x sym %s: %d loops, %d varied (%s)' % (os.path.basename(a.cpp), a.addr, sym, len(f.loops), len(var),
                                                      ' '.join('%d:%s@%d' % (L.n, L.name, L.line) for L in var)))
        base_states = {L.n: current_state(L) for L in var}
        key = keyfn(a.key)
        cache = {}

        def evaluate(cands):
            # compile and score the state dicts not yet in `cache` (keyed by label; None = invalid/failed)
            todo = []
            for st in cands:
                lab = label_of(st, f)
                if lab in cache:
                    continue
                try:
                    todo.append((lab, make_variant(f, st, a.fname)))
                except ValueError as e:
                    cache[lab] = None
                    continue
            if todo:
                res = run_variants(target, a.cpp, todo, work, a.jobs)
                for (lab, txt) in todo:
                    cache[lab] = (res[lab], txt)
                    say('%-*s %s' % (max(8, len(f.loops)), lab, fmt(res[lab])))
        evaluate([base_states])
        base = cache[label_of(base_states, f)]
        if base is None or base[0] is None:
            say('base variant failed')
            return 2
        best_st, (best_sc, best_txt) = dict(base_states), base
        states = a.states
        combos = 1
        for L in var:
            combos *= len(states)
        if combos <= a.exhaustive:
            allst = [dict(zip([L.n for L in var], c)) for c in itertools.product(states, repeat=len(var))]
            evaluate(allst)
        else:
            for rnd in range(a.rounds):
                cands = []
                for L in var:
                    for s in states:
                        if s != best_st[L.n]:
                            st = dict(best_st)
                            st[L.n] = s
                            cands.append(st)
                # a function-scope counter shared by one loop is just an own counter: seed state F with
                # pairs of loops at most --fpairs apart (non-nesting), later rounds grow the group
                if 'F' in states and a.fpairs and 'F' not in best_st.values():
                    for x, y in itertools.combinations(var, 2):
                        if abs(var.index(y) - var.index(x)) > a.fpairs:
                            continue
                        if x.tok_for < y.tok_for <= x.body_hi:
                            continue
                        st = dict(best_st)
                        st[x.n] = st[y.n] = 'F'
                        cands.append(st)
                evaluate(cands)
                improved = False
                for st in cands:
                    v = cache.get(label_of(st, f))
                    if v and v[0] and key(v[0]) > key(best_sc):
                        best_st, best_sc, best_txt, improved = st, v[0], v[1], True
                say('round %d best %s %s' % (rnd + 1, label_of(best_st, f), fmt(best_sc)))
                if not improved:
                    break
        for lab, v in cache.items():
            if v and v[0] and key(v[0]) > key(best_sc):
                best_sc, best_txt = v
                best_st = None
        ranked = sorted(((v[0], lab) for lab, v in cache.items() if v and v[0]), key=lambda x: key(x[0]), reverse=True)
        say('\nlegend: one character per loop (%s); O own `for (int`, S shared, F the function-scope `%s`, - fixed'
            % (' '.join('%d@%d' % (L.n, L.line) for L in f.loops), a.fname))
        say('base  %s %s' % (label_of(base_states, f), fmt(base[0])))
        for sc, lab in ranked[:12]:
            say('top   %s %s' % (lab, fmt(sc)))
        with open(os.path.join(out, 'best.cpp'), 'w', encoding='latin1', newline='') as fh:
            fh.write(best_txt)
        say('best variant: %s (apply: counter_scope_search.py apply %s %s %s)'
            % (os.path.join(out, 'best.cpp'), a.cpp, os.path.join(out, 'best.cpp'), os.path.join(out, 'pinned.cpp')))
    finally:
        log.close()
        shutil.rmtree(work, ignore_errors=True)
    return 0


_TARGETS = {}       # per worker process: (cpp, addr, sym) -> Target (keeps the original's bytes)


def _score_job(obj, lst, specs):
    out = {}
    for spec in specs:
        t = _TARGETS.get(spec)
        if t is None:
            t = _TARGETS[spec] = Target(*spec)
        out[spec[1]] = t.score(obj, lst)
    return out


def cmd_pinsweep(a):
    """(counter-scoping labels) x (pin positions) x (pin counts), from copies only.  With several
    addresses (comma separated) every variant puts the same pins into each of those functions and
    scores each one (item 92: the count is per function), so one compile serves them all; labels
    then apply to the first address only."""
    pinned_text = open(a.cpp, encoding='latin1', newline='').read()
    syms = {int(x.split('=', 1)[0], 16): x.split('=', 1)[1] for x in a.addrs.split(',') if '=' in x}
    addrs = [int(x.split('=', 1)[0], 16) for x in a.addrs.split(',')]
    text0 = pinned_text
    if a.base:
        # a calibration base (e.g. a kept device removed); compiled as the TU, no fidelity check
        text0 = open(a.base, encoding='latin1', newline='').read()
        a.no_fidelity = True
    if a.drop_pins:
        for ad in addrs:
            text0, n = drop_pins(text0, analyse(text0, ad, a.allow_goto))
            print('%#x: dropped %d zero-trip pins from the base' % (ad, n))
    f0 = analyse(text0, addrs[0], a.allow_goto)
    targets = {}
    for ad in addrs:
        sym = syms.get(ad) or (a.sym if (a.sym and len(addrs) == 1) else None) or guess_sym(a.cpp, text0, ad)
        targets[ad] = Target(a.cpp, ad, sym)
    name = '%s_%x' % (os.path.splitext(os.path.basename(a.cpp))[0], addrs[0]) + ('_m%d' % len(addrs) if len(addrs) > 1 else '')
    out = a.out or os.path.join(_root(), name + '_pins')
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'pinned.cpp'), 'w', encoding='latin1', newline='') as fh:
        fh.write(pinned_text)
    work = tempfile.mkdtemp(prefix='w.', dir=out)
    log = open(os.path.join(out, 'results.txt'), 'w')

    def say(s):
        print(s, flush=True)
        log.write(s + '\n')
        log.flush()
    # per function a list of counter labels; round r applies each function's r-th label (its base
    # when the list is shorter), so one compile measures one label of every function
    fa0 = {ad: analyse(text0, ad, a.allow_goto) for ad in addrs}
    base_lab = {ad: label_of({L.n: current_state(L) for L in fa0[ad].loops if L.ok}, fa0[ad]) for ad in addrs}
    labsets = {ad: [base_lab[ad]] for ad in addrs}
    extra = []
    if a.labels:
        extra += [x for x in a.labels.split(',') if x]
    if a.top_from:
        rx = re.compile(r'^top\s+(\S+)\s')
        got = [m.group(1) for m in (rx.match(l) for l in open(a.top_from)) if m]
        extra += got[:a.top_k]
    labsets[addrs[0]] += extra
    if a.label_file:
        for ln in open(a.label_file):
            p = ln.split()
            if len(p) == 2 and int(p[0], 16) in labsets:
                labsets[int(p[0], 16)].append(p[1])
    for ad in addrs:
        labsets[ad] = list(dict.fromkeys(labsets[ad]))
    nrounds = max(len(v) for v in labsets.values())
    base_label = base_lab[addrs[0]]
    positions = a.pos.split(',')
    counts = parse_counts(a.counts)
    key = keyfn(a.key)
    try:
        if not a.no_fidelity:
            bad = check_fidelity(a.cpp, pinned_text, work)
            if bad:
                say('FIDELITY: the copy compiles differently from the real TU in %d functions (%s); stopping'
                    % (len(bad), bad[:4]))
                return 2
        say('%s %s: %d label rounds, positions %s counts %d..%d (%d)' % (
            os.path.basename(a.cpp), ' '.join('%#x=%s' % (ad, targets[ad].sym) for ad in addrs), nrounds, positions,
            counts[0], counts[-1], len(counts)))
        todo = []
        slotmap = {}
        roundlab = []           # round -> {addr: label or None (base, already measured)}
        for r in range(nrounds):
            t1 = text0
            labs = {}
            try:
                for ad in addrs:
                    if r < len(labsets[ad]):
                        labs[ad] = labsets[ad][r]
                        if r:
                            fa = analyse(t1, ad, a.allow_goto)
                            t1 = make_variant(fa, states_from_label(fa, labsets[ad][r]), a.fname)
                    else:
                        labs[ad] = None
            except ValueError as e:
                say('round %d: %s' % (r, e))
                continue
            roundlab.append(labs)
            # slots: (name, {addr: (position name, offset, sep) or None}); `lines` expands to one slot per
            # statement-start line index k (each function's k-th such line)
            fas = {}
            try:
                for ad in addrs:
                    fa = analyse(t1, ad, a.allow_goto)
                    if any(t.kind == 'id' and t.text.startswith(PIN_PREFIX) and t.text[len(PIN_PREFIX):].isdigit()
                           for t in fa.toks[fa.lo:fa.hi + 1]):
                        raise ValueError('pin names %sN already used in %#x' % (PIN_PREFIX, ad))
                    fas[ad] = fa
            except ValueError as e:
                say('round %d: %s' % (r, e))
                continue
            slots = []
            for pos in positions:
                if pos == 'lines':
                    per = {ad: statement_lines(fas[ad]) for ad in addrs}
                    for k in range(max(len(v) for v in per.values())):
                        m = {}
                        for ad in addrs:
                            if k < len(per[ad]):
                                pn = 'line%d' % per[ad][k]
                                m[ad] = (pn,) + pin_offset(fas[ad], pn)
                            else:
                                m[ad] = None
                        slots.append(('L%d' % k, m))
                    continue
                m = {}
                for ad in addrs:
                    try:
                        m[ad] = (pos,) + pin_offset(fas[ad], pos)
                    except ValueError as e:
                        say('round %d %s %#x: %s' % (r, pos, ad, e))
                        m[ad] = None
                slots.append((pos, m))
            for si, (sname, m) in enumerate(slots):
                slotmap[(len(roundlab) - 1, sname)] = {ad: (v[0] if v else None) for ad, v in m.items()}
                offs = sorted((v[1], v[2]) for v in m.values() if v)
                offs.reverse()
                for c in counts:
                    if c == 0 and si != 0:
                        continue
                    t2 = t1
                    if c:
                        body = pin_text(c).rstrip()
                        for off, sep in offs:
                            t2 = t2[:off] + sep + body + ' ' + t2[off:]
                    todo.append(((len(roundlab) - 1, sname, c), t2))
        res = {}            # (addr, label, pos, count) -> score
        texts = {}

        # scoring (difflib over large functions) holds the GIL: it runs in worker processes
        from concurrent.futures import ProcessPoolExecutor
        specs = [(a.cpp, ad, targets[ad].sym) for ad in addrs]
        spool = ProcessPoolExecutor(a.jobs)

        def one(arg):
            k, (lab, txt) = arg
            d = os.path.join(work, 'v%05d' % k)
            try:
                obj, lst = compile_copy(a.cpp, txt, d, listing=a.listing)
                if obj is None:
                    return lab, None
                return lab, spool.submit(_score_job, obj, lst, specs).result()
            finally:
                shutil.rmtree(d, ignore_errors=True)
        tx = dict(todo)
        with ThreadPoolExecutor(a.jobs) as ex:
            for kk, scs in ex.map(one, list(enumerate(todo))):
                r, sname, c = kk
                for ad in addrs:
                    lab = roundlab[r][ad]
                    pos = slotmap[(r, sname)][ad]
                    if lab is None or pos is None:
                        continue
                    sc = scs[ad] if scs else None
                    k = (ad, lab, pos, c)
                    if k in res:
                        continue
                    res[k] = sc
                    texts[k] = kk
                    say('%06x %-20s %-7s %4d %s' % (ad, lab, pos, c, fmt(sc)))
        spool.shutdown()
        for ad in addrs:
            base = next((res[k] for k in res if k[0] == ad and k[1] == base_lab[ad] and k[3] == 0), None)
            say('\n%06x %s base  %s %s' % (ad, targets[ad].sym, base_lab[ad], fmt(base)))
            mine = [k for k in res if k[0] == ad and res[k]]
            ranked = sorted(mine, key=lambda k: key(res[k]), reverse=True)
            for k in ranked[:a.show]:
                say('%06x top   %-20s %-7s %4d %s' % (ad, k[1], k[2], k[3], fmt(res[k])))
            if base:
                better = [k for k in ranked if res[k]['exact'] > base['exact']]
                say('%06x improved (more identical instructions): %d variants' % (ad, len(better)))
            for lab in labsets[ad]:
                for pos in sorted({k[2] for k in ranked}):
                    m = [k[3] for k in ranked if res[k]['match'] and k[1] == lab and k[2] == pos]
                    if m:
                        say('%06x MATCH counts %s %s: %s' % (ad, lab, pos, sorted(m)))
            if ranked:
                b = ranked[0]
                fn = os.path.join(out, 'best_%06x.cpp' % ad)
                with open(fn, 'w', encoding='latin1', newline='') as fh:
                    fh.write(tx[texts[b]])
                say('%06x best variant %s %s %d: %s' % (ad, b[1], b[2], b[3], fn))
    finally:
        log.close()
        shutil.rmtree(work, ignore_errors=True)
    return 0


def cmd_pinform(a):
    """Write the kept form of a pin variant: counter label applied, pins as a `#define` macro on the
    blank line above the annotation and the macro name at the position (no line added)."""
    text = open(a.cpp, encoding='latin1', newline='').read()
    f = analyse(text, a.addr, a.allow_goto)
    if a.label:
        text = make_variant(f, states_from_label(f, a.label), a.fname)
    new = add_pins(text, a.addr, a.pos, a.count, macro=a.macro, comment=a.comment, allow_goto=a.allow_goto)
    with open(a.out, 'w', encoding='latin1', newline='') as fh:
        fh.write(new)
    print('wrote %s' % a.out)
    return 0


def cmd_apply(a):
    cur = open(a.cpp, 'rb').read()
    pin = open(a.pinned, 'rb').read()
    if cur != pin:
        print('REFUSED: %s differs from the pinned copy %s' % (a.cpp, a.pinned))
        return 3
    new = open(a.variant, 'rb').read()
    if new.count(b'\n') != cur.count(b'\n'):
        print('REFUSED: the variant changes the line count')
        return 3
    # same number of CRLF and of bare LF line ends (a mixed file stays mixed the same way)
    if cur.count(b'\r\n') != new.count(b'\r\n') or cur.count(b'\n') != new.count(b'\n'):
        print('REFUSED: line endings differ')
        return 3
    deadline = time.time() + 60
    while True:
        try:
            with open(a.cpp, 'wb') as fh:
                fh.write(new)
            break
        except PermissionError:
            if time.time() > deadline:
                raise
            time.sleep(0.5)
    if _hash(open(a.cpp, 'rb').read()) != _hash(new):
        print('WRITE CHECK FAILED: restoring the pinned copy')
        with open(a.cpp, 'wb') as fh:
            fh.write(pin)
        return 4
    print('applied %s -> %s (sha256 %s)' % (a.variant, a.cpp, _hash(new)[:16]))
    return 0


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = p.add_subparsers(dest='cmd')
    for nm in ('search', 'loops', 'score'):
        q = sp.add_parser(nm)
        q.add_argument('cpp')
        q.add_argument('addr', type=lambda s: int(s, 16))
        q.add_argument('--sym')
        q.add_argument('--drop-pins', action='store_true')
        q.add_argument('--allow-goto', action='store_true')
        if nm == 'search':
            q.add_argument('--loops')
            q.add_argument('--states', default='OSF')
            q.add_argument('--fname', default='cnt')
            q.add_argument('--exhaustive', type=int, default=0)
            q.add_argument('--rounds', type=int, default=4)
            q.add_argument('--fpairs', type=int, default=3)
            q.add_argument('--jobs', type=int, default=4)
            q.add_argument('--key', default='exact', choices=('exact', 'frame', 'bytes'))
            q.add_argument('--out')
        if nm == 'score':
            q.add_argument('--variant')
    q = sp.add_parser('pinsweep')
    q.add_argument('cpp')
    q.add_argument('addrs', help='hex addresses, comma separated; `addr=decorated` names the symbol')
    q.add_argument('--show', type=int, default=8)
    q.add_argument('--sym')
    q.add_argument('--drop-pins', action='store_true')
    q.add_argument('--allow-goto', action='store_true')
    q.add_argument('--labels', help='counter-scoping labels (as printed by search), comma separated')
    q.add_argument('--top-from', help="a search results.txt: take its first --top-k 'top' labels")
    q.add_argument('--top-k', type=int, default=3)
    q.add_argument('--label-file', help='lines `<hex addr> <label>`: labels per function (rounds)')
    q.add_argument('--pos', default='top,end,brace')
    q.add_argument('--counts', default='0-120')
    q.add_argument('--fname', default='cnt')
    q.add_argument('--jobs', type=int, default=5)
    q.add_argument('--key', default='exact', choices=('exact', 'frame', 'bytes'))
    q.add_argument('--listing', action='store_true', help='also compile listings (frame agreement)')
    q.add_argument('--no-fidelity', action='store_true')
    q.add_argument('--base', help='sweep from this full copy of the TU instead (calibration)')
    q.add_argument('--out')
    q = sp.add_parser('pinform')
    q.add_argument('cpp')
    q.add_argument('addr', type=lambda s: int(s, 16))
    q.add_argument('pos')
    q.add_argument('count', type=int)
    q.add_argument('macro')
    q.add_argument('out')
    q.add_argument('--label')
    q.add_argument('--fname', default='cnt')
    q.add_argument('--comment', default='')
    q.add_argument('--allow-goto', action='store_true')
    q = sp.add_parser('apply')
    q.add_argument('cpp')
    q.add_argument('variant')
    q.add_argument('pinned')
    a = p.parse_args(argv)
    if a.cmd == 'pinsweep':
        return cmd_pinsweep(a)
    if a.cmd == 'pinform':
        return cmd_pinform(a)
    if a.cmd == 'loops':
        cmd_loops(a)
        return 0
    if a.cmd == 'score':
        return cmd_score(a)
    if a.cmd == 'search':
        return cmd_search(a)
    if a.cmd == 'apply':
        return cmd_apply(a)
    p.print_help()
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
