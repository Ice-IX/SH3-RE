r"""permute.py: an automated source permuter for one function of a real sh3.exe TU (in the spirit of the
matching-decomp community's decomp-permuter, adapted to cl 13.10.3077 and this tree's rules).

    permute.py TU.cpp ADDR [--minutes M] [--jobs N] [--seed S] [--out DIR] [--guide] [--devices] [--no-c2]
    permute.py TU.cpp ADDR --check          parse + print round trip only (no search): the printed body must compile
                                            to the same object code as the original
    permute.py TU.cpp ADDR --probe          print the probed expression types

What it does:
  * Finds the function by its annotation (`// FUNCTION|STUB: SH3 0xADDR`), parses its body (permute_ast.py) and
    compiles copies of the whole TU in scratch (E:\SH3\build\permute\<tag>\w<k>, the TU's build.json flags, cwd and
    includes; cl's TMP from cltmp; at most 4 compiles at once).  The real TU is never written.
  * Every original token keeps its source line in the copy (`#line` where a token moves), so __LINE__ values and the
    other functions' code are unchanged by formatting.
  * Probes expression types with the compiler (`(E).__pmtN;` -> C2228/C2039 messages) for the rewrites that need one.
  * Scores a candidate against sh3.exe at the original extent (rank.py's rule): register-exact instruction diff
    (difflib, as tieclass/tp.py) + 0.01 x positional raw byte diffs (relocated fields masked), plus a penalty for
    every other function of the TU whose code changes (100 for a MATCH, 3 for a DIFF), 10 per function that appears
    or disappears and 15 for a changed COMDAT order.  0 = byte-identical instructions and jump targets.
  * Hill climbs from the parsed original with 1-4 random rewrites per candidate (permute_mut.NATURAL; --devices adds
    unnatural code-neutral devices, reported as such), accepts equal scores with probability 0.25, restarts from the
    original or a recorded improver after 150 candidates without progress, and stops at score 0 or the time limit.
  * Records every candidate that improves on the original or reaches 0 (DIR/results.jsonl: score, the rewrite
    chain, the pretty-printed body; DIR/best.cpp.txt the best body), plus DIR/summary.json.
  * --guide: compiles the original once with /FAsc, maps the instructions that differ from sh3.exe to source lines
    and weights rewrites on those lines (x6, neighbours x3); with c2 tracing (c2probe c2il/c2col, unless --no-c2)
    it also reports which IL values sit at the differing instructions -- colourer candidates (vN, register,
    priority order) or tree temps (tN) -- in DIR/guide.txt, and biases the rewrite families by the diff class
    (register-only hunks: temporaries/declarations/order; moved instructions: order; other: control flow).

Results are proposals: review each against the rules (real source forms, no error-cancelling fits, no invented
volatile, no behaviour change) before applying anything to the real TU.

More options: --tag NAME (scratch subdirectory, default the address), --restart N (candidates without progress
before a restart, default 150), --stall-minutes M / --min-minutes M (stop when no new best for M minutes, but not
before --min-minutes of search; defaults 8/8).  DIR defaults to PERMUTE_SCRATCH\results\<addr>.
Environment: PERMUTE_SCRATCH (scratch root, default E:\SH3\build\permute; a file PAUSE in it suspends new
compiles while it exists), PERMUTE_TRACE=N (debugging: dump every thread's stack every N seconds).
Matching-side search tool; helpers permute_ast.py (parser/printer), permute_mut.py (rewrites), permute_min.py,
permute_review.py, permute_run.py.
"""
import argparse
import concurrent.futures as cf
import copy
import difflib
import glob
import hashlib
import json
import os
import random
import re
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import capstone  # noqa: E402
import cltmp  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

import permute_ast as pa  # noqa: E402
import permute_mut as pm  # noqa: E402

PROG = r'E:\SH3\re\progress\sh3exe'
SRC = r'E:\SH3\src\silenthunter_root'
SCRATCH = os.environ.get('PERMUTE_SCRATCH', r'E:\SH3\build\permute')
IMG = Image(sh3match.IMAGES['sh3exe'])
MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MAXJOBS = 4
PAUSE = os.path.join(SCRATCH, 'PAUSE')

# ----------------------------------------------------------------------------------------------------------- target


def progress_all():
    """[(address, report entry, tu)] of every sh3.exe progress report, sorted by address."""
    fs = []
    for p in glob.glob(os.path.join(PROG, '**', '*.json'), recursive=True):
        d = json.load(open(p))
        for f in d['functions']:
            fs.append((int(f['address'], 16), f, d['tu']))
    fs.sort(key=lambda x: x[0])
    return fs


def orig_extent(fs, addr):
    """Size of the original function at addr: up to the next annotated address, int3/nop padding stripped."""
    for k, (a, f, tu) in enumerate(fs):
        if a == addr:
            if k + 1 < len(fs):
                b = IMG.read(a, fs[k + 1][0] - a)
                n = len(b)
                while n > 0 and b[n - 1] in (0xcc, 0x90):
                    n -= 1
                return n
            return f.get('size') or 0
    raise SystemExit('address %x not in progress' % addr)


class Target:
    def __init__(self, cpp, addr):
        self.cpp = os.path.abspath(cpp)
        self.addr = addr
        fs = progress_all()
        rel = os.path.relpath(self.cpp, SRC)
        self.tu_rel = rel
        mine = [f for a, f, tu in fs if os.path.normcase(tu) == os.path.normcase(rel)]
        if not mine:
            raise SystemExit('no progress report for %s' % rel)
        self.status = {f['symbol']: f['status'] for f in mine if f.get('symbol')}
        ent = [f for f in mine if int(f['address'], 16) == addr]
        if not ent:
            raise SystemExit('%x not annotated in %s' % (addr, rel))
        self.symbol = ent[0]['symbol']
        self.line = ent[0]['line']
        self.size = orig_extent(fs, addr)
        self.orig = IMG.read(addr, self.size)
        self.raw = open(self.cpp, 'rb').read()
        self.src = self.raw.decode('latin1')
        m = re.match(r'\?[^@]+@([A-Za-z_]\w*)@@', self.symbol)
        self.klass = m.group(1) if m and not self.symbol.startswith('??') else None
        if self.symbol.startswith('??') and m is None:
            m2 = re.match(r'\?\?[0-9A-Z_]([A-Za-z_]\w*)@@', self.symbol)
            self.klass = m2.group(1) if m2 else None


# ----------------------------------------------------------------------------------------------------------- compile


class Compiler:
    """compiles TU texts in per-slot scratch directories with the TU's real flags (non-PCH and PCH TUs)"""

    def __init__(self, target, tag):
        self.t = target
        self.proj, self.cfg = sh3match.find_build_json(target.cpp)
        rel = os.path.relpath(target.cpp, self.proj)
        self.flags, self.pch = sh3match.tu_flags(self.cfg, rel)
        self.flags = list(self.flags)
        for inc in self.cfg.get('includes', []):
            self.flags += ['/I', sh3match.toolpaths.tool_path(inc)]     # tp: / SH3_TOOLS, as sh3match compiles
        self.flags += ['/I', os.path.dirname(target.cpp)]
        self.cwd = sh3match.to_build_path(self.proj)
        self.env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES),
                        PATH=os.path.join(sh3match.VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        self.root = os.path.join(SCRATCH, tag)
        os.makedirs(self.root, exist_ok=True)
        self.slots = [threading.Lock() for _ in range(16)]
        self.pchfile = None
        self.lock = threading.Lock()

    def _pch(self):
        """Path of the TU's precompiled header, compiled /Yc once (thread-safe) on first use."""
        with self.lock:
            if self.pch and self.pchfile is None:
                d = os.path.join(self.root, 'pch')
                os.makedirs(d, exist_ok=True)
                p = os.path.join(d, 'p.pch')
                psrc = self.cfg.get('source_prefix', '.\\') + self.pch.get('source', 'StdAfx.cpp')
                r = cltmp.run([os.path.join(sh3match.VC, 'bin', 'cl.exe')] + self.flags +
                              ['/Yc' + self.pch.get('header', 'StdAfx.h'), '/Fp' + p, '/Fo' + os.path.join(d, 'p.obj'), psrc],
                              cwd=self.cwd, env=self.env, capture_output=True, text=True)
                if r.returncode:
                    raise RuntimeError('PCH compile failed: ' + r.stdout[-2000:])
                self.pchfile = p
            return self.pchfile

    def compile(self, text, slot, extra=(), keep_out=False):
        """(obj path or None, compiler output).  The object stays valid until the slot is reused."""
        d = os.path.join(self.root, 'w%d' % slot)
        os.makedirs(d, exist_ok=True)
        src = os.path.join(d, os.path.basename(self.t.cpp))
        with open(src, 'w', encoding='latin1', newline='') as f:
            f.write(text)
        obj = os.path.join(d, 'out.obj')
        if os.path.exists(obj):
            os.remove(obj)
        flags = list(self.flags)
        if self.pch:
            flags += ['/Yu' + self.pch.get('header', 'StdAfx.h'), '/Fp' + self._pch()]
        r = cltmp.run([os.path.join(sh3match.VC, 'bin', 'cl.exe')] + flags + list(extra) + ['/Fo' + obj, src],
                      cwd=self.cwd, env=self.env, capture_output=True, text=True)
        if r.returncode or not os.path.exists(obj):
            return None, r.stdout
        return obj, r.stdout


def functions(obj):
    """{symbol: (code bytes, reloc mask set)} and the COMDAT order of an object"""
    o = CoffObject.load(obj)
    out = {}
    order = []
    for name, sec in sh3match.compiled_functions(o):
        mask = set()
        for r in sec.relocs:
            mask.update(range(r.offset, r.offset + 4))
        out[name] = (bytes(sec.data), mask)
        order.append(name)
    return out, order


def masked(code, mask):
    b = bytearray(code)
    for k in mask:
        if k < len(b):
            b[k] = 0
    return hashlib.sha1(bytes(b)).hexdigest()


REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p)\b')


NUM = re.compile(r'(?<![*\w])(0x[0-9a-f]+|\d+)\b')
ADDR = re.compile(r'\b0x([0-9a-f]{6,8})\b')


def dis(code, mask):
    """normalised instructions: an instruction with a relocated field in our object has its numbers (not scale
    factors) as X; in any instruction an image address constant (0x400000..0x6fffff) is X, so the original's
    absolute addresses compare equal to our relocated fields"""
    out = []
    if mask:
        # our relocated fields hold section offsets: give them an image-address value, normalised below as X
        b = bytearray(code)
        run = 0
        for k in range(len(b)):
            if k in mask:
                b[k] = (0x00, 0x00, 0x50, 0x00)[run % 4]
                run += 1
            else:
                run = 0
        code = bytes(b)
    for i in MD.disasm(code, 0):
        s = i.mnemonic + ' ' + i.op_str
        s = ADDR.sub(lambda m: 'X' if 0x400000 <= int(m.group(1), 16) < 0x700000 else m.group(0), s)
        if i.mnemonic.startswith('j') or (i.mnemonic == 'call' and 'ptr' not in i.op_str and not REG.fullmatch(i.op_str)):
            s = i.mnemonic + ' T'
        out.append((i.address, s))
    return out


def _best_orig(a, code, mask, orig, pairs=False):
    """the original's instruction list (and matcher against A): decoded as is, and for an equal size also with our
    relocation sentinel at our relocated offsets (jump tables, data in code); the better alignment wins.  The patched
    decode alone corrupts the original wherever the two instruction streams are not aligned (a same-size baseline
    then scores far worse than it is: pb38 finding)."""
    best = None
    for m in ([None, mask] if len(code) == len(orig) else [None]):
        o = dis(orig, m)
        sm = difflib.SequenceMatcher(None, a if not pairs else [s for _, s in a], [s for _, s in o], autojunk=False)
        ex = sum(t.size for t in sm.get_matching_blocks())
        if best is None or ex > best[0]:
            best = (ex, o, sm)
    o = best[1] if pairs else [s for _, s in best[1]]
    return o, best[2]


def score_code(code, mask, orig):
    """(score, exact, n_orig_ins, raw) of a compiled function against the original bytes"""
    a = [s for _, s in dis(code, mask)]
    o, sm = _best_orig(a, code, mask, orig)
    exact = sum(t.size for t in sm.get_matching_blocks())
    raw = 0
    for k in range(max(len(code), len(orig))):
        if k >= len(code) or k >= len(orig):
            raw += 1
        elif k not in mask and code[k] != orig[k]:
            raw += 1
    insdiff = len(a) + len(o) - 2 * exact
    return insdiff + 0.01 * raw, exact, len(o), raw


# ----------------------------------------------------------------------------------------------------------- probes

def probe_types(comp, func, body, slot=0, known=None, log=None):
    """{expression text: cl type} for the subexpressions of BODY (compiler probes, batches of 90)"""
    known = dict(known or {})
    sites = []          # (list, index, text)
    seen = set(known)
    def own(s):
        # S and its non-block sub-statements (a nested block is its own list, probed there)
        yield s
        for f in ('then', 'els', 'body'):
            y = getattr(s, f)
            if y is not None and not isinstance(y, list) and y.kind != 'block':
                yield from own(y)

    for lst in pm.blocks(body):
        for i, s in enumerate(lst):
            for x in own(s):
                slots = pa.stmt_exprs(x)
                if x.kind == 'for' and x.init is not None:
                    slots = slots + pa.stmt_exprs(x.init)
                for sl in slots:
                    for n, p, c in pa.walk(pa.get_slot(sl)):
                        if n.kind in ('opaque',):
                            continue
                        if n.kind == 'atom' and n.toks[0].k == 'str':
                            continue
                        key = pa.etext(n)
                        if key in seen:
                            continue
                        seen.add(key)
                        sites.append((id(lst), i, key, n))
    lists = {id(l): l for l in pm.blocks(body)}
    out = dict(known)
    B = 90
    chunks = [sites[k0:k0 + B] for k0 in range(0, len(sites), B)]
    slots = slot if isinstance(slot, (list, tuple)) else [slot]
    jobs = []
    for ci, chunk in enumerate(chunks):
        b2 = pa.clone_body(body)
        # map lists of the copy by position: recompute by walking both in the same order
        orig_lists = pm.blocks(body)
        copy_lists = pm.blocks(b2)
        idmap = {id(a): b for a, b in zip(orig_lists, copy_lists)}
        ins = {}
        for j, (lid, i, key, n) in enumerate(chunk):
            ins.setdefault((lid, i), []).append((j, n))
        for (lid, i), items in sorted(ins.items(), key=lambda kv: -kv[0][1]):
            lst = idmap[lid]
            for j, n in reversed(items):
                e = pa.E('mem', op='.', a=pa.E('paren', a=copy.deepcopy(n), toks=pa.T('()')),
                         toks=[pa.Tok('op', '.', None), pa.Tok('id', '__pmt%d' % j, None)])
                lst.insert(i, pa.S('expr', e=e, kw={}, line=None))
        jobs.append((chunk, func.render(b2)))

    def run(k):
        return comp.compile(jobs[k][1], slots[k % len(slots)])[1]

    msgs = [None] * len(jobs)
    for w0 in range(0, len(jobs), len(slots)):
        idx = list(range(w0, min(w0 + len(slots), len(jobs))))
        with cf.ThreadPoolExecutor(len(idx)) as ex:
            for k, msg in zip(idx, ex.map(run, idx)):
                msgs[k] = msg
    for (chunk, _), msg in zip(jobs, msgs):
        for m in re.finditer(r"left of '\.__pmt(\d+)' must have class/struct/union type\s*\r?\n\s*type is '(.*?)'\r?$", msg, re.M):
            j = int(m.group(1))
            if j < len(chunk) and 'unknown-type' not in m.group(2):
                out[chunk[j][2]] = m.group(2)
        for m in re.finditer(r"'__pmt(\d+)' : is not a member of '(.*?)'", msg):
            j = int(m.group(1))
            if j < len(chunk):
                out[chunk[j][2]] = m.group(2)
    return out


# ----------------------------------------------------------------------------------------------------------- helpers

HELPER_RE = None


def tu_helpers(target, types):
    """expression helpers `R NAME(T a, ..) [const] { return EXPR; }` defined in the TU and in the quoted headers it
    includes from its own directory: free inline/static functions and non-virtual in-class members"""
    texts = [(target.src, target.cpp)]
    for m in re.finditer(r'^\s*#\s*include\s*"([^"]+)"', target.src, re.M):
        p = os.path.normpath(os.path.join(os.path.dirname(target.cpp), m.group(1)))
        if os.path.exists(p) and os.path.getsize(p) < 600000:
            texts.append((open(p, encoding='latin1').read(), p))
    out = []
    for txt, path in texts:
        try:
            toks = pa.tokenize(txt)
        except ValueError:
            continue
        stack = []      # class names / None
        members = {}
        i = 0
        n = len(toks)
        pending_class = None
        while i < n:
            t = toks[i]
            if t.t in ('class', 'struct') and i + 1 < n and toks[i + 1].k == 'id':
                j = i + 2
                while j < n and toks[j].t not in ('{', ';'):
                    j += 1
                if j < n and toks[j].t == '{':
                    pending_class = toks[i + 1].t
            if t.t == '{':
                stack.append(pending_class)
                pending_class = None
            elif t.t == '}':
                if stack:
                    stack.pop()
            elif t.t == ';':
                pending_class = None
            # NAME ( params ) [const] { return EXPR ; }
            if t.k == 'id' and i + 1 < n and toks[i + 1].t == '(' and t.t not in pa.KEYWORDS:
                j = i + 1
                d = 0
                while j < n:
                    if toks[j].t == '(':
                        d += 1
                    elif toks[j].t == ')':
                        d -= 1
                        if d == 0:
                            break
                    j += 1
                k = j + 1
                if k < n and toks[k].t == 'const':
                    k += 1
                if k + 1 < n and toks[k].t == '{' and toks[k + 1].t == 'return':
                    e = k + 2
                    while e < n and toks[e].t != ';':
                        e += 1
                    if e + 1 < n and toks[e + 1].t == '}':
                        # return type: tokens before NAME back to a ; } { : or access label
                        b = i - 1
                        while b >= 0 and toks[b].t not in (';', '}', '{', ':') and toks[b].k != 'pp':
                            b -= 1
                        head = [x.t for x in toks[b + 1:i]]
                        klass = stack[-1] if stack and stack[-1] else None
                        if 'virtual' in head or '::' in head or 'operator' in head or 'template' in head:
                            i += 1
                            continue
                        if klass is None and not ({'inline', 'static', '__forceinline'} & set(head)):
                            pass
                        ret = ' '.join(x for x in head if x not in ('inline', 'static', '__forceinline', 'extern'))
                        if not ret or ret == 'void':
                            i += 1
                            continue
                        ret = ret.replace(' *', '*').replace('*', ' *').replace('  ', ' ').strip()
                        params = []
                        ok = True
                        ptoks = toks[i + 2:j]
                        if ptoks and not (len(ptoks) == 1 and ptoks[0].t == 'void'):
                            cur = []
                            parts = []
                            for x in ptoks:
                                if x.t == ',':
                                    parts.append(cur)
                                    cur = []
                                else:
                                    cur.append(x)
                            parts.append(cur)
                            for p in parts:
                                if len(p) < 2 or p[-1].k != 'id' or '=' in [x.t for x in p] or '&' in [x.t for x in p]:
                                    ok = False
                                    break
                                pt = ' '.join(x.t for x in p[:-1])
                                pt = pt.replace(' *', '*').replace('*', ' *').replace('  ', ' ').strip()
                                params.append((pt, p[-1].t))
                        if ok:
                            ex = pa.parse_expr(toks[k + 2:e], types)
                            if ex.kind != 'opaque':
                                uses = {}
                                for x, _, _ in pa.walk(ex):
                                    if x.kind == 'atom':
                                        for y in x.toks:
                                            uses[y.t] = uses.get(y.t, 0) + 1
                                pn = {p[1] for p in params}
                                mem = {nm for nm in uses if nm not in pn and nm not in pa.KEYWORDS and not nm.isupper()
                                       and klass is not None}
                                if klass is not None and any(x.kind == 'call' for x, _, _ in pa.walk(ex)):
                                    i += 1
                                    continue
                                out.append({'name': t.t, 'ret': ret, 'params': params, 'expr': ex, 'klass': klass,
                                            'members': mem, 'uses': uses, 'member_ok': klass is not None,
                                            'where': '%s:%d' % (os.path.basename(path), t.line)})
            i += 1
    # a name defined twice (overloads, several classes) is ambiguous for expansion: keep only unique ones
    cnt = {}
    for h in out:
        cnt[h['name']] = cnt.get(h['name'], 0) + 1
    return [h for h in out if cnt[h['name']] == 1]


# ----------------------------------------------------------------------------------------------------------- guidance

def listing_lines(path, symbol):
    """{code offset: source line} of SYMBOL from a /FAsc listing"""
    out = {}
    on = False
    line = None
    for l in open(path, encoding='latin1'):
        if not on:
            if l.startswith(symbol + '\tPROC') or l.startswith(symbol + ' PROC'):
                on = True
            continue
        if l.startswith(symbol + '\tENDP') or l.startswith(symbol + ' ENDP'):
            break
        m = re.match(r'; (\d+)\s*:', l)
        if m:
            line = int(m.group(1))
            continue
        m = re.match(r'\s+([0-9a-f]{5})\s', l)
        if m and line is not None:
            out[int(m.group(1), 16)] = line
    return out


def diff_positions(code, mask, orig):
    """our instruction offsets that differ from the original (difflib), and the diff class"""
    a = dis(code, mask)
    o, sm = _best_orig(a, code, mask, orig, pairs=True)
    offs = []
    regonly = moved = other = 0
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op == 'equal':
            continue
        offs += [a[k][0] for k in range(i1, i2)]
        xa = [REG.sub('R', s) for _, s in a[i1:i2]]
        xo = [REG.sub('R', s) for _, s in o[j1:j2]]
        if xa == xo:
            regonly += max(i2 - i1, 1)
        elif sorted(xa) == sorted(xo):
            moved += max(i2 - i1, 1)
        else:
            other += max(i2 - i1, j2 - j1, 1)
    return offs, (regonly, moved, other), a, o, sm


FAMILY = {
    'reg': {'m_intro_temp', 'm_elim_temp', 'm_swap', 'm_move', 'm_split_decl', 'm_reuse_local', 'm_own_counter',
            'm_helper', 'm_zero_trip'},
    'order': {'m_swap', 'm_move', 'm_commute', 'm_compound', 'm_intro_temp', 'm_elim_temp', 'm_comma', 'm_reassoc'},
    'flow': {'m_if_swap', 'm_if_split', 'm_ternary', 'm_early_return', 'm_loop', 'm_cond_form', 'm_index', 'm_cast'},
}


def guide(target, comp, func, base_text, outdir, use_c2=True):
    """line weights {line: w}, family weights {mutation name: factor} and a report"""
    rep = []
    weights = {}
    fam = {}
    d = os.path.join(comp.root, 'guide')
    os.makedirs(d, exist_ok=True)
    lst = os.path.join(d, 'g.cod')
    obj, msg = comp.compile(base_text, 15, extra=['/FAsc', '/Fa' + lst])
    if not obj:
        rep.append('guide: listing compile failed')
        return weights, fam, '\n'.join(rep)
    fns, order = functions(obj)
    if target.symbol not in fns:
        return weights, fam, 'guide: symbol not in object'
    code, mask = fns[target.symbol]
    lines = listing_lines(lst, target.symbol)
    offs, cls, a, o, sm = diff_positions(code, mask, target.orig)
    dl = {}
    for off in offs:
        ln = lines.get(off)
        if ln is None:
            ks = [k for k in lines if k <= off]
            ln = lines[max(ks)] if ks else None
        if ln is not None:
            dl[ln] = dl.get(ln, 0) + 1
    for ln, c in dl.items():
        weights[ln] = max(weights.get(ln, 1.0), 6.0)
        for dd in (-1, 1):
            weights[ln + dd] = max(weights.get(ln + dd, 1.0), 3.0)
    regonly, moved, other = cls
    rep.append('diff class: register-only %d, moved %d, other %d instructions' % cls)
    rep.append('differing source lines: ' + ', '.join('%d(x%d)' % kv for kv in sorted(dl.items())))
    tot = max(regonly + moved + other, 1)
    for k, n in (('reg', regonly), ('order', moved), ('flow', other)):
        f = 1.0 + 2.0 * n / tot
        for name in FAMILY[k]:
            fam[name] = max(fam.get(name, 1.0), f)
    # hunks
    rep.append('')
    rep.append('hunks (ours | sh3.exe):')
    for g in sm.get_grouped_opcodes(2):
        for op, i1, i2, j1, j2 in g:
            for k in range(max(i2 - i1, j2 - j1)):
                x = a[i1 + k][1] if i1 + k < i2 else ''
                y = o[j1 + k][1] if j1 + k < j2 else ''
                off = a[i1 + k][0] if i1 + k < i2 else None
                ln = lines.get(off) if off is not None else None
                rep.append('%s %5s %-44s | %s' % ('  ' if op == 'equal' else '!!', ln or '', x, y))
        rep.append('   ----')
    if use_c2:
        try:
            rep += c2_report(target, base_text, a, sm, lines)
        except Exception as ex:      # the tracer is a research tool: never let it stop a run
            rep.append('c2 report failed: %r' % (ex,))
    return weights, fam, '\n'.join(rep)


IL_OP = {'001': 'mov', '012': 'lea', '00d': 'push', '00e': 'call', '00f': 'jcc', '010': 'jmp', '02f': 'cmp'}


def _coarse(mn):
    """Coarse operation class of an x86 instruction text, comparable with IL_OP's (for the IL alignment)."""
    m = mn.split()[0]
    if m in ('mov', 'movsx', 'movzx'):
        return 'mov'
    if m == 'lea':
        return 'lea'
    if m == 'push':
        return 'push'
    if m == 'call':
        return 'call'
    if m.startswith('j') and m != 'jmp':
        return 'jcc'
    if m in ('jmp', 'ret'):
        return 'jmp'
    if m in ('cmp', 'test'):
        return 'cmp'
    return '?'


def c2_report(target, base_text, ours, sm, lines):
    """c2 IL values at the differing instructions (c2probe c2il / c2col over a copy of the TU)"""
    sys.path.insert(0, r'E:\SH3\re\experiments\c2probe')
    import c2col, c2il, c2trace
    proj, cfg = sh3match.find_build_json(target.cpp)
    rel = os.path.relpath(target.cpp, proj)
    flags, pch = sh3match.tu_flags(cfg, rel)
    if pch:
        return ['c2: PCH user, IL report skipped']
    scr = os.path.join(SCRATCH, 'c2')
    spec = c2trace.tu_cmd(target.cpp, text=base_text, scr=scr)
    rc, il = c2il.run(None, cmdspec=spec)
    il = c2trace.only(il, target.symbol)
    spec = c2trace.tu_cmd(target.cpp, text=base_text, scr=scr)
    rc2, col = c2col.trace(None, cmdspec=spec)
    col = c2col.only(col, target.symbol)
    out = ['', 'c2 colourer order (#sym prio -> reg):']
    POP = re.compile(r'POP\s+n\d+\(#(\d+) k(\d+)\)\s+prio\s+(-?\d+)')
    PICK = re.compile(r'PICK.*=> (\w+)')
    cur = None
    colour = {}
    for l in col:
        m = POP.search(l)
        if m:
            cur = m.groups()
            continue
        m = PICK.search(l)
        if m and cur and cur[1] != '13':
            colour[cur[0]] = (int(cur[2]), m.group(1))
            out.append('  #%s k%s prio %s -> %s' % (cur[0], cur[1], cur[2], m.group(1)))
            cur = None
    ins = [l for l in il if re.match(r'\s+B\d+\s+[0-9a-f]{3}\s', l)]
    # align IL instructions with our instructions by coarse operation
    ilc = []
    for l in ins:
        m = re.match(r'\s+B\d+\s+([0-9a-f]{3})\s', l)
        ilc.append(IL_OP.get(m.group(1), '?'))
    oc = [_coarse(s) for _, s in ours]
    sm2 = difflib.SequenceMatcher(None, oc, ilc, autojunk=False)
    amap = {}
    for blk in sm2.get_matching_blocks():
        for k in range(blk.size):
            amap[blk.a + k] = blk.b + k
    diffidx = set()
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op != 'equal':
            diffidx.update(range(i1, i2))
    out.append('')
    out.append('IL at differing instructions (vN = colourer candidate, tN = tree temp / local allocator):')
    vals = {}
    for k in sorted(diffidx):
        j = amap.get(k)
        if j is None:
            # an unmatched instruction: interpolate from the nearest aligned one before it
            lower = [x for x in amap if x < k]
            if not lower:
                continue
            kk = max(lower)
            j = amap[kk] + (k - kk)
            if j >= len(ins):
                continue
        l = ins[j]
        for v in re.findall(r'\b([vt])(\d+)\b', l):
            vals.setdefault(v, []).append(k)
        out.append('  %-40s L%-5s %s' % (ours[k][1], lines.get(ours[k][0], ''), l.strip()))
    out.append('')
    for (kind, num), ks in sorted(vals.items(), key=lambda kv: int(kv[0][1])):
        if kind == 'v':
            pr = colour.get(num)
            out.append('  v%s: colourer candidate%s, at %d differing instruction(s)' % (
                num, ' prio %d -> %s' % pr if pr else '', len(ks)))
        else:
            out.append('  t%s: tree temp (RegForTemp rotation), at %d differing instruction(s)' % (num, len(ks)))
    return out


# ----------------------------------------------------------------------------------------------------------- search

class Cand:
    __slots__ = ('body', 'chain', 'score', 'text', 'detail', 'muts')

    def __init__(self, body, chain, score=None, text=None, detail=None, muts=()):
        self.body, self.chain, self.score, self.text, self.detail = body, chain, score, text, detail
        self.muts = muts


def body_hash(func, body):
    return hashlib.sha1(func.render(body).encode('latin1', 'replace')).hexdigest()


class Permuter:
    def __init__(self, target, args):
        self.t = target
        self.a = args
        tag = args.tag or ('%08x' % target.addr)
        self.comp = Compiler(target, tag)
        self.out = args.out or os.path.join(SCRATCH, 'results', '%08x' % target.addr)
        os.makedirs(self.out, exist_ok=True)
        open_pos, close_pos, params = pa.find_function(target.src, target.line)
        hdr = [target.src]
        for m in re.finditer(r'^\s*#\s*include\s*"([^"]+)"', target.src, re.M):
            p = os.path.normpath(os.path.join(os.path.dirname(target.cpp), m.group(1)))
            if os.path.exists(p):
                hdr.append(open(p, encoding='latin1').read())
        self.typenames = pa.type_names(hdr)
        self.func = pa.Func(target.src, open_pos, close_pos, self.typenames, set())
        self.func.params = pa.param_names(params, self.typenames)
        self.rng = random.Random(args.seed)
        self.tu_names = set(re.findall(r'[A-Za-z_]\w*', target.src))
        self.helpers = tu_helpers(target, self.typenames)
        self.void_fn = not any(s.kind == 'jump' and s.toks[0].t == 'return' and s.e is not None
                               for s in pa.iter_stmts(self.func.body))
        self.log = open(os.path.join(self.out, 'log.txt'), 'a')
        self.results = open(os.path.join(self.out, 'results.jsonl'), 'a')
        self.seen = set()
        self.recorded = []
        self.stats = {}

    def p(self, *a):
        s = ' '.join(str(x) for x in a)
        print(s, flush=True)
        self.log.write(s + '\n')
        self.log.flush()

    def evaluate(self, text, slot):
        """(score, detail) of a TU text: target score plus the penalties for changes to the TU's
        other functions and COMDAT order (module docstring); (None, message) if it fails."""
        obj, msg = self.comp.compile(text, slot)
        if obj is None:
            return None, msg
        fns, order = functions(obj)
        if self.t.symbol not in fns:
            return None, 'symbol missing'
        code, mask = fns[self.t.symbol]
        sc, exact, nins, raw = score_code(code, mask, self.t.orig)
        pen = 0
        changed = []
        for name, (c, m) in self.base_fns.items():
            if name == self.t.symbol:
                continue
            x = fns.get(name)
            if x is None:
                pen += 10
                changed.append('-' + name)
                continue
            if masked(*x) != masked(c, m):
                pen += 100 if self.t.status.get(name) == 'MATCH' else 3
                changed.append(name)
        for name in fns:
            if name not in self.base_fns:
                pen += 10
                changed.append('+' + name)
        if order != self.base_order:
            pen += 15
            changed.append('<order>')
        return sc + pen, {'target': round(sc, 2), 'exact': exact, 'ins': nins, 'raw': raw, 'size': len(code),
                          'penalty': pen, 'changed': changed[:8]}

    def run(self):
        """Baseline checks, type probes, optional --guide, then the parallel hill climb; returns the summary."""
        t0 = time.time()
        a = self.a
        self.p('== %s %08x %s (orig %d bytes) status %s' % (self.t.tu_rel, self.t.addr, self.t.symbol, self.t.size,
                                                          self.t.status.get(self.t.symbol)))
        if self.func.has_pp:
            self.p('body has preprocessor conditionals: not supported')
            return self.finish(None, 'unsupported (preprocessor in body)')
        nst = sum(1 for _ in pa.iter_stmts(self.func.body))
        nop = sum(1 for s in pa.iter_stmts(self.func.body) if s.kind == 'opaque' or (s.kind == 'expr' and s.e.kind == 'opaque'))
        self.p('parsed: %d statements, %d opaque; %d TU helpers; void %s' % (nst, nop, len(self.helpers), self.void_fn))
        # baseline: the original text, then the printed (unmutated) body; they must compile to the same code
        obj, msg = self.comp.compile(self.t.src, 0)
        if obj is None:
            self.p('original does not compile in scratch:', msg[-1500:])
            return self.finish(None, 'compile failed')
        self.base_fns, self.base_order = functions(obj)
        if self.t.symbol not in self.base_fns:
            return self.finish(None, 'symbol not in object')
        btext = self.func.render()
        obj2, msg2 = self.comp.compile(btext, 1)
        if obj2 is None:
            self.p('printed body does not compile:', msg2[-3000:])
            return self.finish(None, 'printer: compile failed')
        f2, o2 = functions(obj2)
        bad = [n for n in self.base_fns if n not in f2 or masked(*f2[n]) != masked(*self.base_fns[n])]
        if bad or o2 != self.base_order:
            self.p('printer round trip changes code:', bad[:6], 'order' if o2 != self.base_order else '')
            return self.finish(None, 'printer: code changed (%s)' % ','.join(bad[:3]))
        code, mask = self.base_fns[self.t.symbol]
        s0, exact, nins, raw = score_code(code, mask, self.t.orig)
        self.base_score = s0
        self.p('baseline score %.2f (exact %d/%d, raw %d, size %d vs %d)' % (s0, exact, nins, raw, len(code), self.t.size))
        if a.check:
            # the scratch copy must compile to the code of the in-tree build (sh3match.compile_tu)
            wd = sh3match.make_workdir('permute')
            try:
                ref = os.path.join(wd, 'ref.obj')
                sh3match.compile_tu(self.t.cpp, self.comp.proj, self.comp.cfg, ref, workdir=wd)
                f3, o3 = functions(ref)
            finally:
                shutil.rmtree(wd, ignore_errors=True)
            bad = [n for n in f3 if n not in self.base_fns or masked(*f3[n]) != masked(*self.base_fns[n])]
            if bad:
                self.p('scratch copy differs from the in-tree build:', bad[:6])
                return self.finish(None, 'scratch: code differs')
            if o3 != self.base_order:
                # the pointer-ordered thunk batches move with the source path (envtest/results.md): code is equal,
                # and candidates are compared with the scratch baseline's order
                return self.finish(None, 'check ok (scratch COMDAT order differs, code equal)')
            return self.finish(None, 'check ok')
        types = probe_types(self.comp, self.func, self.func.body, slot=[8, 9, 10, 11][:max(1, min(a.jobs, MAXJOBS))])
        self.types = types
        self.p('probed %d expression types' % len(types))
        if a.probe:
            for k, v in sorted(types.items()):
                print('%-60s %s' % (k[:60], v))
            return self.finish(None, 'probe')
        weights, fam = {}, {}
        if a.guide:
            weights, fam, rep = guide(self.t, self.comp, self.func, btext, self.out, use_c2=not a.no_c2)
            open(os.path.join(self.out, 'guide.txt'), 'w').write(rep + '\n')
            self.p('guide: %d weighted lines; families %s' % (len(weights), ','.join('%s x%.1f' % (k[2:], v) for k, v in sorted(fam.items()))))
        muts = list(pm.NATURAL) + (list(pm.DEVICES) if a.devices else [])
        muts = [(f, w * fam.get(f.__name__, 1.0)) for f, w in muts]
        self.muts = muts
        self.weights = weights
        base = Cand(self.func.body, [], s0)
        best = cur = base
        stall = 0
        n = 0
        n_ok = 0
        deadline = time.time() + a.minutes * 60     # the time box starts after setup (probes, guide)
        jobs = max(1, min(a.jobs, MAXJOBS))
        pool = cf.ThreadPoolExecutor(jobs)
        free = list(range(4, 4 + jobs))
        inflight = {}
        lock = threading.Lock()
        last_probe = time.time()
        want_probe = False
        exhausted = 0
        last_note = time.time()
        self.nulls = 0
        t_search = last_best_t = time.time()
        while time.time() < deadline and best.score > 0:
            # stall stop: no new best for --stall-minutes once --min-minutes have passed
            now = time.time()
            if a.stall_minutes and now - t_search > a.min_minutes * 60 and now - last_best_t > a.stall_minutes * 60:
                self.p('stall stop: no new best for %.0f min' % ((now - last_best_t) / 60))
                break
            # refresh type probes on the current candidate now and then (new subexpressions from rewrites); the
            # probe compile takes one of the JOBS slots, so the pool is topped up to jobs - 1 meanwhile
            if time.time() - last_probe > 300 and cur is not base:
                want_probe = True
            if want_probe and len(inflight) <= jobs - 1:
                want_probe = False
                last_probe = time.time()
                try:
                    self.types = probe_types(self.comp, self.func, cur.body, slot=3, known=self.types)
                except Exception as ex:
                    self.p('probe error', repr(ex))
            # PAUSE file: stop submitting while it exists (verification compiles elsewhere keep cl <= 4); the
            # paused time does not count against the time box
            if os.path.exists(PAUSE):
                if not inflight:
                    p0 = time.time()
                    while os.path.exists(PAUSE):
                        time.sleep(5)
                    deadline += time.time() - p0
                    self.p('resumed after %.0fs pause' % (time.time() - p0))
                else:
                    cf.wait(list(inflight), timeout=5)
                    for fut in [f for f in inflight if f.done()]:
                        c, slot = inflight.pop(fut)
                        free.append(slot)
                        try:
                            sc, det = fut.result()
                        except Exception:
                            continue
                        if sc is not None:
                            c.score, c.detail = sc, det
                            if sc < self.base_score - 1e-9 or sc == 0:
                                self.record(c, body=sc < best.score - 1e-9 or sc == 0)
                            if sc < best.score - 1e-9:
                                best = cur = c
                    continue
            nulls = 0
            while len(inflight) < jobs - (1 if want_probe else 0) and time.time() < deadline:
                c = self.make(cur)
                if c is None:
                    nulls += 1
                    self.nulls += 1
                    if nulls > 300:
                        # nothing new reachable from here: restart from the original or a recorded improver
                        cur = self.rng.choice(self.recorded[-20:]) if self.recorded and self.rng.random() < 0.5 else base
                        if nulls > 3000:
                            exhausted += 1
                            break
                    continue
                slot = free.pop()
                fut = pool.submit(self.evaluate, c.text, slot)
                inflight[fut] = (c, slot)
            if exhausted > 20 and not inflight:
                self.p('search space exhausted (no new candidate in %d draws)' % (exhausted * 3000))
                break
            if time.time() - last_note > 120:
                last_note = time.time()
                self.p('[%5.0fs] %d candidates, %d compiled, %d empty draws, best %.2f, current %.2f' % (
                    time.time() - t0, n, n_ok, self.nulls, best.score, cur.score))
            done, _ = cf.wait(list(inflight), timeout=5, return_when=cf.FIRST_COMPLETED)
            for fut in done:
                c, slot = inflight.pop(fut)
                free.append(slot)
                n += 1
                try:
                    sc, det = fut.result()
                except Exception as ex:
                    self.p('eval error', repr(ex))
                    continue
                for m in c.muts:
                    st = self.stats.setdefault(m, [0, 0, 0, 0])   # tried, compile failed, better, equal
                    st[0] += 1
                    if sc is None:
                        st[1] += 1
                    elif sc < cur.score - 1e-9:
                        st[2] += 1
                    elif abs(sc - cur.score) < 1e-9:
                        st[3] += 1
                if sc is None:
                    continue
                n_ok += 1
                c.score, c.detail = sc, det
                if sc < self.base_score - 1e-9 or sc == 0:
                    self.record(c, body=sc < best.score - 1e-9 or sc == 0)
                if sc < cur.score - 1e-9 or (abs(sc - cur.score) < 1e-9 and self.rng.random() < 0.25):
                    cur = c
                if sc < best.score - 1e-9:
                    best = c
                    stall = 0
                    last_best_t = time.time()
                    self.p('[%5.0fs #%d] best %.2f  %s  %s' % (time.time() - t0, n, sc, json.dumps(det), ' | '.join(c.chain)[-300:]))
                else:
                    stall += 1
                if stall > a.restart:
                    stall = 0
                    pool_ = [x for x in self.recorded[-20:]]
                    cur = self.rng.choice(pool_) if pool_ and self.rng.random() < 0.5 else base
        for fut in list(inflight):
            fut.cancel()
        pool.shutdown(wait=True)
        self.p('done: %d candidates (%d compiled) in %.0fs; best %.2f from %.2f' % (n, n_ok, time.time() - t0, best.score, s0))
        return self.finish(best, 'searched', n=n, n_ok=n_ok, secs=time.time() - t0)

    def make(self, cur):
        """A new candidate: 1-4 weighted random rewrites of a copy of cur's body; None if no rewrite
        applied or the rendered text was already seen."""
        body = pa.clone_body(cur.body)
        ctx = pm.Ctx(self.func, self.types, self.helpers, self.rng, self.weights, self.a.devices, self.tu_names,
                     self.t.klass, self.void_fn)
        k = 1
        while k < 4 and self.rng.random() < 0.45:
            k += 1
        chain = list(cur.chain)
        used = []
        did = 0
        tries = 0
        while did < k and tries < 12:
            tries += 1
            ctx.refresh(body)
            fs, ws = zip(*self.muts)
            f = self.rng.choices(fs, weights=ws)[0]
            try:
                d = f(body, ctx)
            except Exception as ex:   # a rewrite that trips on an odd tree is skipped, never fatal
                d = None
            if d:
                chain.append(d)
                used.append(f.__name__[2:])
                did += 1
        if not did:
            return None
        try:
            text = self.func.render(body)
        except Exception:
            return None
        h = hashlib.sha1(text.encode('latin1', 'replace')).hexdigest()
        if h in self.seen:
            return None
        self.seen.add(h)
        return Cand(body, chain, text=text, muts=used)

    def record(self, c, body=False):
        """every improver is recorded (score, rewrite chain); the body text only for a new best or a 0"""
        self.recorded.append(c)
        # the chain grows along an accepted path: keep its length and the last steps (the full chain of the best
        # is in summary.json); a full chain per record filled gigabytes on the long runs
        rec = {'score': round(c.score, 3), 'detail': c.detail, 'chain_len': len(c.chain), 'chain': c.chain[-5:]}
        if body:
            rec['body'] = pa.pretty(c.body)
        self.results.write(json.dumps(rec) + '\n')
        self.results.flush()

    def finish(self, best, status, **kw):
        """Write summary.json (and best.cpp.txt / best_tu.cpp.txt), close the logs, return the summary."""
        summ = {'tu': self.t.tu_rel, 'address': '%08x' % self.t.addr, 'symbol': self.t.symbol, 'status': status,
                'orig_size': self.t.size, 'baseline': getattr(self, 'base_score', None),
                'best': best.score if best is not None else None, 'chain': best.chain if best is not None else None,
                'detail': best.detail if best is not None else None, 'recorded': len(self.recorded),
                'mutation_stats': {k: dict(zip(('tried', 'failed', 'better', 'equal'), v)) for k, v in sorted(self.stats.items())}}
        summ.update(kw)
        json.dump(summ, open(os.path.join(self.out, 'summary.json'), 'w'), indent=1)
        if best is not None and best.chain:
            open(os.path.join(self.out, 'best.cpp.txt'), 'w').write(pa.pretty(best.body) + '\n')
            open(os.path.join(self.out, 'best_tu.cpp.txt'), 'w', encoding='latin1', newline='').write(self.func.render(best.body))
        self.log.close()
        self.results.close()
        return summ


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('addr')
    ap.add_argument('--minutes', type=float, default=20)
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--seed', type=int, default=None)
    ap.add_argument('--out')
    ap.add_argument('--tag')
    ap.add_argument('--restart', type=int, default=150)
    ap.add_argument('--stall-minutes', type=float, default=8)
    ap.add_argument('--min-minutes', type=float, default=8)
    ap.add_argument('--guide', action='store_true')
    ap.add_argument('--no-c2', action='store_true')
    ap.add_argument('--devices', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--probe', action='store_true')
    a = ap.parse_args(argv)
    if os.environ.get('PERMUTE_TRACE'):      # debugging: dump every thread's stack every N seconds
        import faulthandler
        faulthandler.dump_traceback_later(int(os.environ['PERMUTE_TRACE']), repeat=True,
                                          file=open(os.path.join(SCRATCH, 'trace_%d.txt' % os.getpid()), 'w'))
    t = Target(a.cpp, int(a.addr, 16))
    s = Permuter(t, a).run()
    print(json.dumps(s))


if __name__ == '__main__':
    main()
