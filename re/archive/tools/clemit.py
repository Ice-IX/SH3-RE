"""Model of cl 13.10.3077's function emission order inside one object file.

See re/docs/cl-emission-order.md for the rules and the evidence.  Short version:

1. The front end (c1xx) writes the functions to the IL in "IL order": source order of the
   definitions, with compiler-generated functions inserted at their trigger points, and
   template instantiations plus inline functions taken from a precompiled header (/Yu)
   appended at the end of the translation unit.
2. With /Og (any of /O1 /O2 /Ox), the back end (c2) walks the IL in order and compiles a
   function in place only if every function it references (calls or takes the address of)
   that is defined in this TU has already been compiled.  Otherwise the function is deferred.
   References along call-graph cycles are ignored: c2 classifies edges with a depth-first
   search whose roots are the functions in reverse IL order and whose children are visited in
   declaration order; back edges (to a function still on the DFS stack) do not count.
3. After the last IL function, the deferred list is swept repeatedly, in deferral order; every
   function whose dependencies are now compiled is emitted (Gauss-Seidel: a function emitted
   earlier in the same sweep counts).  Sweeps repeat until the list is empty.
4. Extra dependencies and exceptions: a constructor also waits for the destructors of its
   bases and members (unwind actions, present in the IL even without /EHsc); a function that
   c2 only inlined (absent from the object) is transparent (its users wait for what it
   references); dynamic initializers / atexit thunks ($E) are compiled after the sweeps, in IL
   order; the dtor and copy constructors named by a `throw`'s throw info are compiled on
   demand right after the throwing function (deferred ones are inserted right after it in
   the deferred list).
Without /Og (/Od, or /O2 /Og-) the emission order is the IL order, except that c2 compiles
inline/static functions lazily (at their first referencing function).

How the IL order is recovered (class IL): the TU is compiled again with /Og- /Ob0 /Gy /Zd
(/Zd gives each function's file and line), once more with /EHa (constructor unwind actions),
and preprocessed with /E (stream position of every file/line, end of the PCH).  Source
functions are ordered by stream position; template instances, PCH inlines (/Yu) go to the
end; generated functions are placed by rules (scalar deleting dtor, vftable-only virtuals) or
next to their neighbour in the IL compile.

Not modelled (flagged by explain, see PCH_PUMP_HINT): under /Yu with /Gy, the vector deleting
dtors (??_E) and adjustor thunks (@@W<n>) of the precompiled header's classes come from a lazy
generator that walks the PCH classes in definition order, one class per IL-volume step; the
/Og- IL compile does not show these slots (the real compile is the only source).


Commands
  clemit.py order <obj>                          emission order of the code sections
  clemit.py predict <source.cpp> [--flags F] [--pch H [--pch-cpp C]] [-I dir]
        compiles the source once more with /Og- /Ob0 appended (IL order and references),
        simulates c2 and prints the predicted /Og order, checked against a normal compile.
  clemit.py explain <obj> <source.cpp> [--flags F] [--pch H] [--image PE] [--build-json]
        explains each function of <obj>: in place, deferred (waiting for which function, end
        sweep number), end-of-TU IL (template / PCH inline).  With --image the original order
        of the same functions is shown and mismatches are diagnosed.
  Common options: --build-json (flags, defines, includes and working directory from the TU's
  build.json, as sh3match compiles it; --flags is then appended), --lo/--hi (address window
  in the image for explain), --keep DIR (work directory for the compiles; default a fresh
  temp directory).  predict/explain exit 1 when the model and the real compile differ.

Analysis tool of the matching side (emission order is needed for full members of the
from-source link, see sh3match's "emission_out_of_order"); tests: re/tests/test_clemit.py.
"""
# off until clemit knows __declspec(noinline): the rule also caught the std exception dtors
# (test_clemit ThrowInfo); cl-emission-order.md "Scalar deleting dtor"
NOINLINE_DTOR_AFTER_G = False
# ??_GX whose operator delete (or another callee) has its IL after X's class definition: deferred at
# the class (head of the deferred list); X defined in the /Yu PCH: ??_GX among the PCH inlines,
# right after X's in-class dtor (cl-emission-order.md "??_G and late callees"; re/experiments/gemit)
GDTOR_CLASS_ANCHOR = True
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from coff import (CoffObject, SCN_CNT_CODE, SYM_CLASS_EXTERNAL, SYM_CLASS_STATIC,  # noqa: E402
                  IMAGE_REL_I386_DIR32, IMAGE_REL_I386_REL32)
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402

CL = os.path.join(VC, 'bin', 'cl.exe')
TEMPLATE_BFS = False
PCH_ANCHOR = True             # /Yu: leaf PCH inlines take their IL slot from the real compile (anchor_pch_leaves)
IMPLICIT_BEFORE_USER = False  # tried: implicit members right before their first user (net worse on sh3commands)   # tried: breadth-first instantiation order fits worse than the IL compile order
FLAGS = '/nologo /c /O2 /MD /W3'


# ----------------------------------------------------------------------------- objects
class Func:
    def __init__(self, name, sec, start, size):
        self.name, self.sec, self.start, self.size = name, sec, start, size
        self.refs = []          # names of function symbols referenced, in reloc order
        self.drefs = []         # every symbol referenced (data too), in reloc order
        self.reloc_fields = []  # offsets (relative to start) of 4-byte relocated fields

    @property
    def data(self):
        return bytes(self.sec.data[self.start:self.start + self.size])

    def __repr__(self):
        return 'Func(%s)' % self.name


def obj_functions(obj):
    """Functions of an object in emission order (code sections in section-table order,
    symbols by offset inside a section).  Each Func carries the functions it references."""
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    funcs = []
    func_syms = {}
    for sec in o.sections:
        if not (sec.chars & SCN_CNT_CODE) or not sec.size:
            continue
        syms = [s for s in o.symbols if s.secnum == sec.index and s.sclass in (SYM_CLASS_EXTERNAL, SYM_CLASS_STATIC)
                and s.name != sec.name and (s.is_function or s.sclass == SYM_CLASS_EXTERNAL)]
        syms.sort(key=lambda s: s.value)
        starts = []
        for s in syms:
            if starts and starts[-1][0] == s.value:
                continue
            starts.append((s.value, s.name))
        for i, (v, n) in enumerate(starts):
            end = starts[i + 1][0] if i + 1 < len(starts) else sec.size
            f = Func(n, sec, v, end - v)
            funcs.append(f)
            func_syms[n] = f
        for r in sec.relocs:
            owner = None
            for f in funcs:
                if f.sec is sec and f.start <= r.offset < f.start + f.size:
                    owner = f
            if owner is None:
                continue
            owner.reloc_fields.append(r.offset - owner.start)
            tgt = o.symbol_by_index.get(r.symidx)
            if tgt is None or r.type not in (IMAGE_REL_I386_DIR32, IMAGE_REL_I386_REL32):
                continue
            owner.refs.append(tgt.name)
            owner.drefs.append(tgt.name)
    # EH funclets (__ehhandler$X, $L123 unwind/catch blocks) belong to the preceding function
    merged = []
    for f in funcs:
        if (f.name.startswith('__ehhandler$') or re.match(r'\$L\d+$', f.name)) and merged:
            merged[-1].refs += f.refs
            merged[-1].drefs += f.drefs
            merged[-1].funclets = getattr(merged[-1], 'funclets', []) + [f]
            continue
        merged.append(f)
    funcs = merged
    names = set(f.name for f in funcs)
    for f in funcs:
        seen = []
        for n in f.refs:
            if n in names and n != f.name and n not in seen:
                seen.append(n)
        f.refs = seen
    return funcs


def obj_order(obj):
    return [f.name for f in obj_functions(obj)]


def obj_lines(obj):
    """{function: (file, line of the opening brace)} from the /Zd COFF records
    (.file aux before each function symbol, .bf aux line)."""
    import struct
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    out = {}
    cur_file = None
    first_func = {}
    for s in o.symbols:
        if s.secnum > 0 and s.is_function and not s.name.startswith(('$', '__ehhandler$')):
            first_func.setdefault((s.secnum, s.value), s.name)
    for s in o.symbols:
        if s.name == '.file':
            cur_file = s.aux.rstrip(b'\0').decode('latin1')
        elif s.name == '.bf':
            # .bf follows its function; match by section (COMDAT) or by the latest function
            f = first_func.get((s.secnum, s.value)) or first_func.get((s.secnum, 0))
            if f and f not in out:
                out[f] = (cur_file, struct.unpack_from('<IH', s.aux)[1])
    return out


def is_template(name):
    """Template function or member of a class template (from the decorated scope)."""
    base = name.split('@@')[0]
    return '?$' in base[1:]


def comdat_any(obj):
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    res = set()
    for f in obj_functions(o):
        if f.sec.is_comdat and f.sec.comdat_sel == 2:
            res.add(f.name)
    for s in o.symbols:
        if s.sclass == SYM_CLASS_STATIC and s.is_function and s.secnum > 0:
            res.add(s.name)
    return res


# ----------------------------------------------------------------------------- compiling
def _env():
    return dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
                PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))


def run_cl(src, flags, out, cwd, includes=()):
    args = [CL] + flags.split()
    for inc in includes:
        args += ['/I', inc]
    r = cltmp.run(args + ['/Fo' + out, src], env=_env(), capture_output=True, text=True, cwd=cwd)
    if r.returncode:
        raise RuntimeError(r.stdout + r.stderr)
    return out


def compile_case(files, main='t.cpp', flags=FLAGS, pch=None, workdir=None):
    """Write {name: text} into a work dir and compile main.  pch=(header, creator.cpp) builds
    the precompiled header with /Yc first and compiles main with /Yu."""
    d = workdir or tempfile.mkdtemp(prefix='clemit')
    os.makedirs(d, exist_ok=True)
    for fn, txt in files.items():
        with open(os.path.join(d, fn), 'w') as f:
            f.write(txt)

    def obj(src):
        return os.path.join(d, os.path.splitext(src)[0] + '.obj')
    if pch:
        hdr, pcpp = pch
        fp = ' /Fp' + os.path.join(d, 'x.pch')
        run_cl(pcpp, flags + ' /Yc' + hdr + fp, obj(pcpp), d)
        return run_cl(main, flags + ' /Yu' + hdr + fp, obj(main), d)
    return run_cl(main, flags, obj(main), d)


def compile_src(src, flags=FLAGS):
    return compile_case({'t.cpp': src}, flags=flags)


def case_model(files, main='t.cpp', flags=FLAGS, pch=None):
    """Compile a synthetic case for real and for the IL view; returns
    (real order, predicted order restricted to the real functions, IL object, simulate info)."""
    d = tempfile.mkdtemp(prefix='clemit')
    real_obj = compile_case(files, main, flags, pch, os.path.join(d, 'real'))
    real = obj_order(real_obj)
    il_obj = compile_case(files, main, il_flags(flags), pch, os.path.join(d, 'il'))
    stream = Stream(preprocess(main, flags, os.path.join(d, 'il')), os.path.join(d, 'il'), main,
                    pch[0] if pch else None)
    il = IL(il_obj, stream, yu=bool(pch))
    if True:   # also with /EHsc: /EHa makes every constructor list all its unwind actions
        add_unwind_refs(il, compile_case(files, main, il_flags(flags) + ' /EHa', pch, os.path.join(d, 'eh')))
    pred, info = simulate_il(il, real_obj)
    keep = set(real)
    shutil.rmtree(d, ignore_errors=True)
    return real, [n for n in pred if n in keep], il, info


def has_eh(flags):
    return any(f.startswith(('/EHs', '/EHa', '/GX')) and not f.endswith('-') for f in flags.split())


def add_unwind_refs(il, eh_obj):
    """c1xx puts the destructors of a constructor's bases and members into the IL even
    without /EHsc (they are the unwind actions), and c2 waits for them.  They only show up as
    relocations (in the unwind funclets) when compiling with /EHsc: take them from there."""
    funcs = obj_functions(eh_obj)
    byname = {f.name: f for f in funcs}
    lines = obj_lines(eh_obj)
    lazy = comdat_any(eh_obj)
    for f in funcs:
        if f.name.startswith('??0') and f.name in il.refs:
            for r in f.refs:
                if not r.startswith('??1') or r in il.refs[f.name] or scope_of(r) == scope_of(f.name):
                    continue
                if r not in il.refs and r in byname:
                    il.add_extra(r, [x for x in byname[r].refs if x in il.refs], lines.get(r), r in lazy, f.name)
                if r in il.refs:
                    il.refs[f.name].append(r)
                    il.unwind.setdefault(f.name, []).append(r)
    il._build()


def il_flags(flags):
    """Flags that keep the IL but switch off c2's reordering (/Og-) and inlining (/Ob0);
    /Zd adds the COFF .file/.bf records that give each function's source position."""
    return flags + ' /Og- /Ob0 /Gy /Zd'


# ----------------------------------------------------------------------------- the model
def classify_edges(il, refs, decl=None):
    """Dependencies that count for c2: refs minus DFS back edges.
    DFS roots: functions in reverse IL order; children: in declaration order (decl, default IL)."""
    decl = decl or il
    pos = {n: i for i, n in enumerate(decl)}
    known = set(il)
    post, state = {}, {}
    sys.setrecursionlimit(max(10000, 4 * len(il) + 100))

    def kids(v):
        ks = [w for w in refs.get(v, ()) if w in known and w != v]
        return sorted(set(ks), key=lambda w: pos.get(w, len(pos)))

    for root in reversed(il):
        if root in state:
            continue
        # iterative DFS
        stack = [(root, iter(kids(root)))]
        state[root] = 1
        while stack:
            v, it = stack[-1]
            for w in it:
                if w not in state:
                    state[w] = 1
                    stack.append((w, iter(kids(w))))
                    break
            else:
                stack.pop()
                state[v] = 2
                post[v] = len(post)
    deps = {}
    for v in il:
        deps[v] = [w for w in refs.get(v, ()) if w in known and w != v and post[w] < post[v]]
    back = {v: [w for w in refs.get(v, ()) if w in known and w != v and post[w] > post[v]] for v in il}
    return deps, back


class Placement:
    def __init__(self, name, il_index):
        self.name, self.il_index = name, il_index
        self.deferred = False
        self.waits = []        # dependencies not compiled when the IL reached this function
        self.sweep = 0         # end-phase sweep number (1-based) for deferred functions
        self.back = []         # references ignored as back edges (recursion)
        self.post = False      # dynamic initializer: compiled after the end phase
        self.skipped = False   # lazy function nobody needed at its IL position
        self.demanded_by = None  # compiled on demand after this function (throw info)

    def describe(self):
        if self.demanded_by:
            return 'on demand after %s%s' % (short(self.demanded_by, 40),
                                                          ', deferred' if self.deferred else '')
        if self.post:
            return 'after the end phase (dynamic initializers/atexit thunks, IL order)'
        if not self.deferred:
            return 'in place'
        return 'deferred (waits for %s), end sweep %d' % (', '.join(short(w) for w in self.waits), self.sweep)


def simulate(il, refs, decl=None, og=True, post=(), demand=None, lazy=(), final_refs=None, present=None):
    """Emission order for IL order `il` and references `refs` {name: [names]}.

    demand {F: [G...]}: functions that compiling F requests through data it emits (the throw
    info of a `throw`: the thrown type's dtor and copy constructors).  Such a G that is lazy
    (inline/static) is skipped at its own IL position when nothing still needs it there: no
    function that is not compiled yet references it in the IL, and no compiled function still
    calls it after inlining (final_refs: references in the real object).
    present: the functions the real object contains.  A function c2 never compiled (an inline
    function inlined everywhere) does not hold anything back.
    Returns (order, {name: Placement})."""
    info = {n: Placement(n, i) for i, n in enumerate(il)}
    for i, n in enumerate(post):
        info[n] = Placement(n, len(il) + i)
        info[n].post = True
    if not og:
        return list(il) + list(post), info
    deps, back = classify_edges(il, refs, decl)
    for n in il:
        info[n].back = back[n]
    if present is not None:
        # a function c2 compiled only to inline it (absent from the object) is transparent:
        # its users wait for what it references
        def expand(d, seen):
            if d in present:
                return [d]
            if d in seen:
                return []
            seen.add(d)
            out_ = []
            for x in deps.get(d, ()):
                out_ += expand(x, seen)
            return out_
        newdeps = {}
        for n, v in deps.items():
            acc = []
            for d in v:
                for x in expand(d, {n}):
                    if x not in acc and x != n:
                        acc.append(x)
            newdeps[n] = acc
        deps = newdeps
    demand = demand or {}
    demanded = set(g for v in demand.values() for g in v)
    final_refs = final_refs or {}
    referrers = {}
    for f in il:
        for g in refs.get(f, ()):
            referrers.setdefault(g, []).append(f)
    done, out, queue = set(), [], []
    queued = set()

    skipped = set()

    def ready(n):
        # a skipped function satisfies a dependency (it was inlined into its users), except
        # for functions that are themselves compiled on demand
        return all(d in done or (d in skipped and n not in demanded) for d in deps[n])

    def compile_(n, pos):
        # emit n, then the functions it demands (throw info, skipped lazy callees): compiled at
        # once when ready, else inserted into the deferred queue at `pos` (None: appended);
        # returns the next insertion position
        done.add(n)
        out.append(n)
        wanted = list(demand.get(n, ())) + [r for r in final_refs.get(n, ()) if r in skipped]
        for d in wanted:
            if d in done or d in queued or d not in deps:
                continue
            info[d].demanded_by = n
            if ready(d):
                pos = compile_(d, pos)
            else:
                info[d].deferred = True
                info[d].waits = [x for x in deps[d] if x not in done]
                queued.add(d)
                if pos is None:
                    queue.append(d)
                else:
                    queue.insert(pos, d)
                    pos += 1
        return pos

    for n in il:
        if n in done or n in queued:
            continue
        if present is not None and n not in present:
            info[n].skipped = True
            continue
        rf = referrers.get(n, ())
        if n in lazy and final_refs and n in demanded:
            # IL references from deleting dtors (which inline the dtor) and from other
            # on-demand functions do not count; compiled code that still calls it does
            needed = any(f not in done and not f.startswith(('??_G', '??_E')) and
                         not (f in demanded and f in lazy) for f in referrers.get(n, ())) or                 any(f in done and n in final_refs.get(f, ()) for f in referrers.get(n, ()))
            if not needed:
                info[n].skipped = True
                skipped.add(n)
                continue
        w = [d for d in deps[n] if d not in done and d not in skipped]
        if w:
            info[n].deferred, info[n].waits = True, w
            queue.append(n)
            queued.add(n)
        else:
            compile_(n, None)
    sweep = 0
    while queue:
        sweep += 1
        progress = False
        i = 0
        while i < len(queue):
            n = queue[i]
            if ready(n):
                queue.pop(i)
                info[n].sweep = sweep
                progress = True
                compile_(n, i)
            else:
                i += 1
        if not progress:
            # functions waiting for a skipped lazy function that nothing requested: give up
            # in queue order (does not happen in the measured cases)
            n = queue.pop(0)
            info[n].sweep = sweep
            done.add(n)
            out.append(n)
    return out + list(post), info


def throw_demands(obj):
    """{function: [functions its throw info references]} for an object: a `throw` makes the
    thrower reference __TI<n>..., whose relocations name the thrown type's dtor and the
    __CTA list of __CT entries, each naming a copy constructor."""
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    funcs = obj_functions(o)
    fnames = set(f.name for f in funcs)
    sym_sec = {}
    for s in o.symbols:
        if s.secnum > 0:
            sym_sec.setdefault(s.name, s.secnum)

    def walk(name, acc, seen):
        # follow __TI -> __CTA -> __CT relocations down to function symbols, collected in `acc`
        if name in seen:
            return
        seen.add(name)
        if name in fnames:
            if name not in acc:
                acc.append(name)
            return
        if not name.startswith(('__TI', '__CTA', '__CT')):
            return
        sec = sym_sec.get(name)
        if not sec:
            return
        for r in o.sections[sec - 1].relocs:
            t = o.symbol_by_index.get(r.symidx)
            if t is not None:
                walk(t.name, acc, seen)
    out = {}
    for f in funcs:
        acc = []
        for sec in [f.sec] + [g.sec for g in getattr(f, 'funclets', [])]:
            for r in sec.relocs:
                t = o.symbol_by_index.get(r.symidx)
                if t is not None and t.name.startswith('__TI'):
                    walk(t.name, acc, set())
        if acc:
            out[f.name] = acc
    return out


def anchor_pch_leaves(il, real_obj):
    """/Yu: put the PCH inlines that are leaves (no reference to a function of this TU) at
    their real IL slot.

    c1xx does not simply append the PCH inlines after the template instances: it merges the
    two lists by a key that depends on its memory use (the size of the TU and of the PCH; see
    cl-emission-order.md "PCH inlines among the template instances"), so the slot cannot be
    derived from the source.  A leaf is never deferred, so its position among the other
    leaves of the real /Og object is its IL position: the PCH leaf goes right after the
    nearest other leaf the real object emits before it (or first).  That can even be in front
    of the TU's own functions (VarSet.cpp with <string> outside the PCH: placement new first).
    Returns the names moved."""
    if not il.yu:
        return []
    names = set(il.order) | set(il.post)

    def leaf(n):
        return not any(r in names and r != n for r in il.refs.get(n, ()))
    pch = [n for n in il.order if il.where.get(n, '').endswith('/Yu PCH)') and leaf(n)]
    pchset = set(pch)
    leaves = set(n for n in il.order if leaf(n) and n not in pchset)
    real = obj_order(real_obj)
    moved = []
    for p in sorted((n for n in pch if n in real), key=real.index):
        i = real.index(p)
        anchor = None
        for q in reversed(real[:i]):
            if q in leaves or q in moved:
                anchor = q
                break
        order = il.order
        order.remove(p)
        order.insert(0 if anchor is None else order.index(anchor) + 1, p)
        il.where[p] = 'end-of-TU (inline from the /Yu PCH; IL slot read from the real compile)'
        moved.append(p)
    # ??_GX of a PCH class (GDTOR_CLASS_ANCHOR) follows X in PCH definition order: right after the
    # anchored PCH leaf defined last before X's dtor
    for g in [n for n in il.order if il.where.get(n, '').endswith('/Yu PCH class, IL at the class')]:
        d = next((f for f in il.order if f.startswith('??1%s@@' % scope_of(g))), None)
        dp = keyed_pos(il, d) if d else None
        if dp is None:
            continue
        before = [p for p in moved if (keyed_pos(il, p) or -1) < dp]
        if not before:
            continue
        il.order.remove(g)
        il.order.insert(max(il.order.index(p) for p in before) + 1, g)
    return moved


def simulate_il(il, real_obj=None):
    """simulate() for an IL instance, with the throw-info demands and the post-inlining
    references read from the real object."""
    demand, final, present = {}, {}, None
    if real_obj is not None:
        if PCH_ANCHOR:
            anchor_pch_leaves(il, real_obj)
        demand = throw_demands(real_obj)
        final = {f.name: f.refs for f in obj_functions(real_obj)}
        present = set(final)
    return simulate(il.order, il.refs, post=il.post, demand=demand, lazy=il.lazy, final_refs=final,
                    present=present)


def short(name, width=70):
    """Readable short form of a decorated name for listings (Class::member, ctor X, ??_GX, ...)."""
    m = re.match(r'\?(\w+)@(\w+)@', name)
    s = name
    if name.startswith('??_G') or name.startswith('??_E'):
        m2 = re.match(r'\?\?_[GE](\w+)@', name)
        s = name[:4] + (m2.group(1) if m2 else '')
    elif name.startswith('??0') or name.startswith('??1'):
        m2 = re.match(r'\?\?[01](\?\$)?(\w+)@', name)
        s = ('ctor ' if name[2] == '0' else 'dtor ') + (m2.group(2) if m2 else name)
    elif name.startswith('??$'):
        m2 = re.match(r'\?\?\$(\w+)@', name)
        s = 'template ' + (m2.group(1) if m2 else name)
    elif m:
        s = m.group(2) + '::' + m.group(1) if not name.startswith('?' + m.group(1) + '@@') else m.group(1)
    elif name.startswith('?') and '@@' in name:
        s = name[1:name.index('@')]
    if len(s) > width:
        s = s[:width - 3] + '...'
    return s


def kind(name):
    """Compiler-generated / template classification from the decorated name."""
    if is_template(name):
        return 'template instance' + (' (scalar deleting dtor)' if name.startswith('??_G') else '')
    if name.startswith('??_G'):
        return 'scalar deleting dtor'
    if name.startswith('??_E'):
        return 'vector deleting dtor' + (' adjustor thunk' if is_adjustor_thunk(name) else '')
    if is_adjustor_thunk(name):
        return 'adjustor thunk'
    if name[:4] in ('??_H', '??_I', '??_L', '??_M'):
        return 'vector ctor/dtor iterator'
    if name.startswith('_$E') or name.startswith('$E'):
        return 'dynamic initializer / atexit thunk'
    return ''


# ----------------------------------------------------------------------------- IL order
def _norm(path, cwd):
    if not os.path.isabs(path):
        path = os.path.join(cwd or '.', path)
    return os.path.normcase(os.path.normpath(path))


class Stream:
    """Position of every (file, line) in the preprocessed translation unit (cl /E)."""

    def __init__(self, text, cwd, main=None, pch=None):
        self.pos = {}
        self.cwd = cwd
        cur, line, idx = None, 0, 0
        self.pch_end = None
        self.jumps = []
        for raw in text.split('\n'):
            m = re.match(r'#line (\d+) "(.*)"', raw)
            if m:
                line = int(m.group(1))
                cur = _norm(m.group(2).replace('\\\\', '\\'), cwd)
                self.jumps.append((idx + 1, cur, line))
                continue
            idx += 1
            self.pos.setdefault(cur, {}).setdefault(line, idx)
            line += 1
        self.files = {f: sorted(d.items()) for f, d in self.pos.items()}
        if main and pch:
            mf = _norm(main, cwd)
            try:
                lines = open(os.path.join(cwd, main) if not os.path.isabs(main) else main, encoding='latin1').read().split('\n')
            except OSError:
                lines = []
            for i, l in enumerate(lines, 1):
                if re.match(r'\s*#\s*include\s*["<]%s[">]' % re.escape(pch), l, re.I):
                    # first return to the main file after the PCH include
                    for idx, f, ln in self.jumps:
                        if f == mf and ln > i:
                            self.pch_end = idx
                            break
                    break

    def lookup(self, f, line, after=False):
        """Stream index of (file, line): the last recorded line <= `line`, or with after=True the
        first one >= `line`; None if the file never appears."""
        f = _norm(f, self.cwd)
        lst = self.files.get(f)
        if not lst:
            return None
        best = None
        for ln, idx in lst:
            if after:
                if ln >= line:
                    return idx
            elif ln <= line:
                best = idx
            else:
                break
        return best


def preprocess(source, flags, cwd, includes=()):
    """cl /E output of `source` (PCH and output switches dropped from `flags`)."""
    fl = ' '.join(x for x in flags.split() if not x.startswith(('/Yu', '/Yc', '/Fp', '/c', '/Fo')))
    args = [CL] + fl.split() + ['/E']
    for inc in includes:
        args += ['/I', inc]
    r = cltmp.run(args + [source], env=_env(), capture_output=True, text=True, cwd=cwd, errors='replace')
    if r.returncode:
        raise RuntimeError(r.stderr[-2000:])
    return r.stdout


class IL:
    """IL order reconstructed from an il_flags() compile plus the preprocessed stream.

    Functions with a source position that c2 compiles lazily without /Og (inline, static) are
    put back at their definition; template instances and, under /Yu, inline functions defined
    in the precompiled header go to the end of the TU (in the order the IL compile emitted
    them); compiler-generated functions without a position keep their place after the
    function the IL compile emitted before them."""

    def __init__(self, il_obj, stream=None, yu=False):
        funcs = obj_functions(il_obj)
        self.stream, self.yu = stream, yu
        self.refs = {f.name: f.refs for f in funcs}
        self.drefs = {f.name: f.drefs for f in funcs}
        self.exports = obj_exports(il_obj)
        self.exported_scopes = set(scope_of(e) for e in self.exports)
        self.vftables = obj_vftables(il_obj)
        self.unwind = {}            # ctor -> member/base dtors (see add_unwind_refs)
        self.observed = [f.name for f in funcs]
        self.lines = obj_lines(il_obj)
        self.lazy = comdat_any(il_obj)
        self.where = {}
        self.extra = []             # (name, anchor) functions known only from the /EHsc compile
        self._build()

    def _classify(self, n):
        """(placement class text, stream position or None) of function n; _build sorts on the text prefix."""
        p = None
        if self.stream is not None and n in self.lines:
            p = self.stream.lookup(*self.lines[n])
        st = self.stream
        if is_template(n):
            return 'end-of-TU (template instance)', p
        if n.startswith(('_$E', '$E')):
            return 'after the end phase (dynamic initializer / atexit thunk)', p
        if self.yu and p is not None and st.pch_end is not None and p < st.pch_end and n in self.lazy:
            return 'end-of-TU (inline from the /Yu PCH)', p
        if p is None:
            return 'generated (no source position)', p
        return 'source', p

    def _build(self):
        """Compute self.order (IL order) and self.post (end-phase $E functions) from the IL compile."""
        keyed, end, gen, post = [], [], [], []
        for i, n in enumerate(self.observed):
            w, p = self._classify(n)
            self.where[n] = w
            if w.startswith('end-of-TU'):
                end.append(n)
            elif w.startswith('after'):
                post.append(n)
            elif w.startswith('generated'):
                gen.append((i, n))
            else:
                keyed.append((p, i, n))
        keyed.sort()
        order = [n for _, _, n in keyed]
        # scalar deleting dtors of non-exported classes: see place_deleting_dtor
        rest = []
        for i, n in gen:
            k = None
            if n.startswith('??_G') and scope_of(n) not in self.exported_scopes:
                k = self._deleting_dtor_slot(n, order)
                if GDTOR_CLASS_ANCHOR:
                    a = self._class_anchor(n, order, end, k)
                    if a is not None:
                        where, pos = a
                        if where == 'end':
                            end.insert(pos, n)
                            self.where[n] = 'generated: scalar deleting dtor of a /Yu PCH class, IL at the class'
                        else:
                            order.insert(pos, n)
                            self.where[n] = ('generated: scalar deleting dtor, IL at the class (a callee has '
                                             'its IL after the class: deferred)')
                        continue
            if k is None:
                rest.append((i, n))
            else:
                order.insert(k, n)
                self.where[n] = 'generated: scalar deleting dtor, placed after the vftable user / dtor'
                # an in-class (lazy) noinline dtor that only ??_G calls is emitted on demand right
                # after ??_G (cl-emission-order.md; sh3.exe MisUnitsDestroyed 0x4c8350/0x4c8370)
                d = next((f for f in order if f.startswith('??1%s@@' % scope_of(n))), None)
                if NOINLINE_DTOR_AFTER_G and d and d in self.lazy and d in self.refs.get(n, ()) and not any(
                        d in self.refs.get(f, ()) for f in order if f not in (n, d)):
                    order.remove(d)
                    order.insert(order.index(n) + 1, d)
                    self.where[d] = 'in-class noinline dtor only ??_G calls: emitted right after ??_G'
        # implicit members (ctor, dtor, operator=) of non-exported classes: generated while
        # c1xx compiles their first user, so their IL comes right before it
        rest2 = []
        for i, n in rest:
            if IMPLICIT_BEFORE_USER and n[:3] in ('??0', '??1', '??4') and scope_of(n) not in self.exported_scopes:
                users = [k for k, f in enumerate(order) if n in self.refs.get(f, ())]
                if users:
                    order.insert(users[0], n)
                    self.where[n] = 'generated implicit member: IL before its first user %s' % short(order[users[0] + 1], 40)
                    continue
            rest2.append((i, n))
        # other generated functions: after their predecessor in the observed order
        for i, n in rest2:
            j = i - 1
            while j >= 0 and self.observed[j] not in order:
                j -= 1
            order.insert(order.index(self.observed[j]) + 1 if j >= 0 else 0, n)
        for n, anchor in self.extra:
            w, p = self._classify(n)
            self.where[n] = w + ' [seen only as an unwind action]'
            if w.startswith('end-of-TU'):
                end.append(n)
            elif p is not None:
                k = 0
                while k < len(order) and (keyed_pos(self, order[k]) or -1) <= p:
                    k += 1
                order.insert(k, n)
            else:
                order.insert(order.index(anchor) if anchor in order else len(order), n)
        order = self._place_vtable_only(order)
        if TEMPLATE_BFS:
            end = self._bfs_end(order, end, post)
        self.order = order + end
        self.post = post            # compiled after the deferred sweep, never deferred
        self.positions = {n: self.lines.get(n) for n in self.observed}

    def _place_vtable_only(self, order):
        """Inline virtual functions that only a vftable references get their IL when the
        vftable is emitted: right after the first function that references the vftable."""
        referenced = set(r for f, rs in self.refs.items() for r in rs)
        moved, seen = [], set()
        for vft, slots in self.vftables.items():
            # the vftable (with the IL of its inline virtuals) is emitted with the first
            # out-of-line function that references it; in-class ctors do not count
            users = [n for n in order if vft in self.drefs.get(n, ()) and n not in self.lazy]
            if not users:
                continue
            for f in slots:
                if f in order and f in self.lazy and f not in referenced and not f.startswith('??_')                         and f not in seen:
                    u = users[0]
                    if u in self.lazy and scope_of(u) == scope_of(f):
                        continue        # in-class bodies of one class: compiled together
                    if order.index(f) > order.index(u):
                        continue
                    seen.add(f)
                    moved.append((f, u))
        for f, user in moved:
            order.remove(f)
        # insert after the user, in source order of the virtuals
        moved.sort(key=lambda fu: (keyed_pos(self, fu[0]) or 0))
        for f, user in reversed(moved):
            order.insert(order.index(user) + 1, f)
        for f, user in moved:
            self.where[f] = 'vftable-only inline virtual: IL after %s' % short(user, 40)
        return order

    def _bfs_end(self, order, end, post):
        """Order of the end-of-TU functions: breadth first from the references of the TU's
        own functions (in IL order), each instance queuing what it references."""
        endset = set(end)
        seen, out, q = set(), [], []
        for f in order + post:
            for r in self.refs.get(f, ()):
                if r in endset and r not in seen:
                    seen.add(r)
                    q.append(r)
        while q:
            f = q.pop(0)
            out.append(f)
            for r in self.refs.get(f, ()):
                if r in endset and r not in seen:
                    seen.add(r)
                    q.append(r)
        return out + [n for n in end if n not in seen]

    def _deleting_dtor_slot(self, g, order):
        """IL slot of ??_GX: right after the first function that references X's vftable or is
        X's destructor; when that function is an inline member of X, after the run of X's inline
        members that follows it (in-class bodies are compiled together at the class end)."""
        scope = scope_of(g)
        if not scope:
            return None
        vft = '??_7%s@@6B@' % scope
        anchor = None
        for k, n in enumerate(order):
            if n.startswith('??_G'):
                continue
            is_dtor = n.startswith('??1%s@@' % scope)
            if (vft in self.drefs.get(n, ()) and not is_dtor) or (is_dtor and n not in self.lazy):
                anchor = k
                break
        if anchor is None:
            return None
        k = anchor
        if order[k] in self.lazy and scope_of(order[k]) == scope:
            while k + 1 < len(order) and order[k + 1] in self.lazy and scope_of(order[k + 1]) == scope:
                k += 1
        return k + 1

    def _class_anchor(self, g, order, end, slot):
        """??_GX tied to X's class definition instead of its vftable user (re/experiments/gemit):
        * X's in-class dtor is a /Yu PCH inline: ??_GX goes among the PCH inlines right after it
          (('end', index));
        * X's in-class dtor is in the TU and a function ??_GX references (operator delete, ...) has
          its IL after it: ??_GX's IL is at the class, so it is deferred and heads the deferred
          list (('order', index)).
        None: the ordinary placement (_deleting_dtor_slot)."""
        scope = scope_of(g)
        if not scope:
            return None
        d = next((f for f in order + end if f.startswith('??1%s@@' % scope)), None)
        if d is None or d not in self.lazy:
            return None
        deps = [r for r in self.refs.get(g, ()) if r != d]
        if d in end:
            return 'end', end.index(d) + 1
        i = order.index(d)
        if slot is not None and i >= slot:
            return None            # dtor defined after the vftable user: the ordinary rule
        late = [r for r in deps if r in end or (r in order and order.index(r) > i)]
        if not late:
            return None
        return 'order', i + 1

    def add_extra(self, name, refs, lines, lazy, anchor):
        self.refs[name] = list(refs)
        if lines:
            self.lines[name] = lines
        if lazy:
            self.lazy.add(name)
        self.extra.append((name, anchor))
        self._build()


def scope_of(name):
    """Qualified scope of a member function from its decorated name ('A', 'CMessage@MsgNet')."""
    m = re.match(r'\?\?(?:_[0-9A-Z]|[0-9A-Z])(.+?)@@', name)
    if not m:
        m = re.match(r'\?[^?@][^@]*@(.+?)@@', name)
    return m.group(1) if m else None


def obj_vftables(obj):
    """{'??_7X@@6B@': [functions in slot order]} for the vftables defined in an object."""
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    out = {}
    for s in o.symbols:
        if s.name.startswith('??_7') and s.secnum > 0:
            sec = o.sections[s.secnum - 1]
            rel = sorted(sec.relocs, key=lambda r: r.offset)
            out[s.name] = [o.symbol_by_index[r.symidx].name for r in rel
                           if r.offset >= s.value and r.symidx in o.symbol_by_index]
    return out


def obj_exports(obj):
    """Names exported through /EXPORT: directives in .drectve."""
    o = CoffObject.load(obj) if isinstance(obj, str) else obj
    out = set()
    for sec in o.sections:
        if sec.name == '.drectve':
            for m in re.finditer(r'/EXPORT:(\S+)', bytes(sec.data).decode('latin1')):
                out.add(m.group(1).split(',')[0])
    return out


def keyed_pos(il, n):
    if il.stream is None or n not in il.lines:
        return None
    return il.stream.lookup(*il.lines[n])


def model_source(source, flags=FLAGS, pch=None, pch_cpp=None, includes=(), outdir=None, cwd=None):
    """Compile `source` (relative to cwd) for real and for the IL view.
    Returns (real obj, IL instance, predicted order, simulate info)."""
    outdir = outdir or tempfile.mkdtemp(prefix='clemit')
    os.makedirs(outdir, exist_ok=True)
    cwd = cwd or os.path.dirname(os.path.abspath(source))
    base = os.path.splitext(os.path.basename(source))[0]
    res = []
    for tag, fl in (('real', flags), ('il', il_flags(flags))):
        extra = ''
        if pch:
            fp = os.path.join(outdir, tag + '.pch')
            pc = pch_cpp or os.path.splitext(pch)[0] + '.cpp'
            run_cl(pc, fl + ' /Yc%s /Fp%s' % (pch, fp), os.path.join(outdir, tag + '_pch.obj'), cwd, includes)
            extra = ' /Yu%s /Fp%s' % (pch, fp)
        res.append(run_cl(source, fl + extra, os.path.join(outdir, '%s_%s.obj' % (base, tag)), cwd, includes))
    stream = Stream(preprocess(source, flags, cwd, includes), cwd, source, pch)
    il = IL(res[1], stream, yu=bool(pch))
    if True:   # also with /EHsc: /EHa makes every constructor list all its unwind actions
        fl = il_flags(flags) + ' /EHa'
        extra = ''
        if pch:
            fp = os.path.join(outdir, 'eh.pch')
            pc = pch_cpp or os.path.splitext(pch)[0] + '.cpp'
            run_cl(pc, fl + ' /Yc%s /Fp%s' % (pch, fp), os.path.join(outdir, 'eh_pch.obj'), cwd, includes)
            extra = ' /Yu%s /Fp%s' % (pch, fp)
        add_unwind_refs(il, run_cl(source, fl + extra, os.path.join(outdir, '%s_eh.obj' % base), cwd, includes))
    pred, info = simulate_il(il, res[0])
    return res[0], il, pred, info


# ----------------------------------------------------------------------------- image lookup
def locate_in_image(obj, image_path, lo=None, hi=None):
    """[(name, address or None)]: where each function's bytes occur in a PE image
    (relocated fields masked; unique matches only, ties resolved by emission order)."""
    from image import Image
    im = Image(image_path)
    name, va, vsz, raw, rsz = im.section('.text')
    text = im.read(va, min(vsz, rsz))
    out = []
    last = lo or va
    for f in obj_functions(obj):
        data = f.data
        if len(data) < 2:
            out.append((f.name, None))
            continue
        # strip int3/nop padding at the end
        n = len(data)
        while n > 1 and data[n - 1] in (0xCC, 0x90):
            n -= 1
        mask = set()
        for off in f.reloc_fields:
            mask.update(range(off, off + 4))
        pat = b''.join(b'.' if i in mask else re.escape(data[i:i + 1]) for i in range(n))
        hits = [m.start() + va for m in re.finditer(pat, text, re.S) if (m.start() + va) % 16 == 0
                and (lo is None or lo <= m.start() + va) and (hi is None or m.start() + va < hi)]
        if not hits:
            out.append((f.name, None))
            continue
        after = [h for h in hits if h >= last]
        a = after[0] if after else hits[0]
        if len(hits) > 1:
            a = (a, hits)
        out.append((f.name, a))
    return out


# ----------------------------------------------------------------------------- explain
def explain(obj, il, pred, info, image=None, lo=None, hi=None, out=sys.stdout):
    real = obj_order(obj)
    refs = il.refs
    allil = set(il.order + il.post)
    pred_r = [n for n in pred if n in set(real)]
    real_f = [n for n in real if n in allil]
    orig = {}
    if image:
        for n, a in locate_in_image(obj, image, lo, hi):
            if isinstance(a, tuple):
                a = a[0]
            orig[n] = a
    out.write('IL functions: %d, emitted: %d, model %s on the %d shared ones\n'
              % (len(allil), len(real), 'MATCHES' if pred_r == real_f else 'DIFFERS', len(real_f)))
    for i, n in enumerate(real):
        p = info.get(n)
        k = kind(n)
        if is_pch_pump(n):
            k += '; /Yu PCH pump if its class is in the PCH: not modelled'
        desc = p.describe() if p else 'not in the IL compile'
        if p:
            w = il.where.get(n, '')
            desc = 'IL#%-3d %s%s' % (p.il_index, desc, ('; IL: ' + w) if w and w != 'source' else '')
        line = '%3d %-44s %s%s' % (i, short(n, 44), desc, ('  [%s]' % k) if k else '')
        if image:
            a = orig.get(n)
            line = '%-10s ' % (hex(a) if a else '-') + line
        out.write(line + '\n')
    if pred_r != real_f:
        out.write('\nmodel order (shared functions):\n')
        for n in pred_r:
            out.write('    %s\n' % short(n, 100))
    if image:
        diagnose(real, orig, info, refs, out)
    return pred_r == real_f


def is_head_buynode(name):
    """The no-argument head-node allocator of std::list/_Tree (VC7.1 <list>/<xtree>)."""
    return name.startswith('?_Buynode@') and name.endswith('@XZ')


HEAD_BUYNODE_HINT = ('head-node _Buynode(): waits for allocator<_Nodeptr>::construct -> _Construct -> '
                     'placement new; it is one sweep later only when placement new has its IL after '
                     '_Construct, i.e. is a /Yu PCH inline merged in after the template instances '
                     '(never without a PCH; cl-emission-order.md "Head-node _Buynode()")')


def is_adjustor_thunk(name):
    """`this`-adjustor thunk of a virtual function in a non-first base (`?F@X@@W7AE...`,
    `??_EX@@W7AE...`: access code G/O/W + displacement digit after the scope)."""
    return re.search(r'@@[GOW]\d', name) is not None


def is_pch_pump(name):
    """Generated by the /Yu "pump" of the precompiled header's classes (vector deleting dtors and
    adjustor thunks, cl-emission-order.md "??_E and adjustor thunks of PCH classes")."""
    return not is_template(name) and (name.startswith('??_E') or is_adjustor_thunk(name))


PCH_PUMP_HINT = ('/Yu ??_E/adjustor thunk of a PCH class: c1xx generates them in PCH *definition* '
                 'order, one class per IL-volume step (unused statics/inlines count, comments do '
                 'not); in place only if a compiled function already referenced the vftable when the '
                 'step reached the class, else at the end of the object; classes not reached by the '
                 'last TU function follow it, then the PCH template members, then the thunks. '
                 'Without /Gy (/Od) all at the end (cl-emission-order.md)')


def diagnose(real, orig, info, refs, out):
    """Compare our emission order with the original's; for each function that we emit before
    the original does, tell whether it is in place in ours (needs a dependency to be deferred)."""
    placed = [(orig[n], n) for n in real if orig.get(n)]
    if not placed:
        return
    orig_order = [n for _, n in sorted(placed)]
    ours = [n for n in real if orig.get(n)]
    out.write('\noriginal order of the located functions (%d):\n' % len(orig_order))
    pos_ours = {n: i for i, n in enumerate(ours)}
    for i, n in enumerate(orig_order):
        p = info.get(n)
        flag = '' if pos_ours[n] == i else '   <- ours #%d' % pos_ours[n]
        out.write('  %#x %-50s %s%s\n' % (orig[n], short(n, 50), p.describe() if p else '?', flag))
    # longest common subsequence -> functions out of place
    lcs = _lcs(orig_order, ours)
    moved = [n for n in orig_order if n not in lcs]
    if moved:
        out.write('\nout of place relative to the original (not in the LCS): %d\n' % len(moved))
        for n in moved:
            p = info.get(n)
            i = orig_order.index(n)
            prev = orig_order[i - 1] if i else None
            pp = info.get(prev) if prev else None
            hint = ''
            if p and not p.deferred and pp and pp.deferred:
                hint = ('original emits it in the end phase after %s: it must reference a function '
                        'that is not compiled yet when the IL reaches it' % short(prev, 40))
            elif p and p.deferred and pp and not pp.deferred:
                hint = 'original emits it in place: none of its references may be pending there'
            if not hint and is_head_buynode(n):
                hint = HEAD_BUYNODE_HINT
            if is_pch_pump(n):
                hint = PCH_PUMP_HINT
            out.write('  %-50s %s\n' % (short(n, 50), hint))


def _lcs(a, b):
    """Set of the elements of one longest common subsequence of sequences a and b."""
    m, n = len(a), len(b)
    t = [[0] * (n + 1) for _ in range(m + 1)]
    for i in range(m - 1, -1, -1):
        for j in range(n - 1, -1, -1):
            t[i][j] = t[i + 1][j + 1] + 1 if a[i] == b[j] else max(t[i + 1][j], t[i][j + 1])
    i = j = 0
    res = set()
    while i < m and j < n:
        if a[i] == b[j]:
            res.add(a[i])
            i += 1
            j += 1
        elif t[i + 1][j] >= t[i][j + 1]:
            i += 1
        else:
            j += 1
    return res


# ----------------------------------------------------------------------------- CLI
def _project_flags(source):
    """flags, includes and cwd from the project's build.json (sh3match conventions)."""
    import sh3match
    proj, cfg = sh3match.find_build_json(source)
    cfg = dict(cfg, flags=cfg.get('flags', FLAGS))
    flags = ' '.join(sh3match.tu_flags(cfg, os.path.relpath(os.path.abspath(source), proj))[0])   # + "tu_options"
    incs = [sh3match.toolpaths.tool_path(i) for i in cfg.get('includes', [])]     # tp: / SH3_TOOLS, as sh3match
    return flags, incs, sh3match.to_build_path(proj), \
        cfg.get('source_prefix', '.\\') + os.path.relpath(os.path.abspath(source), proj)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cmd', choices=['order', 'predict', 'explain'])
    ap.add_argument('args', nargs='+')
    ap.add_argument('--flags', default=None)
    ap.add_argument('--build-json', action='store_true', help='take flags/defines/includes from build.json')
    ap.add_argument('--pch', help='precompiled header name (/Yc<pch> via <pch>.cpp, then /Yu<pch>)')
    ap.add_argument('--pch-cpp')
    ap.add_argument('-I', dest='inc', action='append', default=[])
    ap.add_argument('--image', help='original PE image: show and diagnose the original order')
    ap.add_argument('--lo', type=lambda s: int(s, 0))
    ap.add_argument('--hi', type=lambda s: int(s, 0))
    ap.add_argument('--keep', help='work directory for the compiles')
    a = ap.parse_args(argv)
    if a.cmd == 'order':
        for n in obj_order(a.args[0]):
            print(n)
        return 0
    source = a.args[-1]
    flags, incs, cwd, src_arg = a.flags or FLAGS, a.inc, None, source
    if a.build_json:
        flags, pincs, cwd, src_arg = _project_flags(source)
        incs = list(pincs) + incs
        if a.flags:
            flags += ' ' + a.flags
    outdir = a.keep or tempfile.mkdtemp(prefix='clemit')
    os.makedirs(outdir, exist_ok=True)
    if cwd is None:
        cwd, src_arg = os.path.dirname(os.path.abspath(source)), os.path.basename(source)
    real_obj, il, pred, info = model_source(src_arg, flags, a.pch, a.pch_cpp, incs, outdir, cwd)
    if a.cmd == 'predict':
        keep = set(obj_order(real_obj))
        pred = [n for n in pred if n in keep]
        real = [n for n in obj_order(real_obj) if n in info]
        for n in pred:
            k = kind(n)
            print('%-60s %s%s' % (short(n, 60), info[n].describe(), ('  [%s]' % k) if k else ''))
        print('\ncheck against the real compile: %s' % ('MATCH' if pred == real else 'DIFFERS'))
        if pred != real:
            for n in real:
                print('   real: %s' % short(n, 100))
        return 0 if pred == real else 1
    obj = a.args[0] if len(a.args) > 1 else real_obj
    ok = explain(obj, il, pred, info, a.image, a.lo, a.hi)
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
