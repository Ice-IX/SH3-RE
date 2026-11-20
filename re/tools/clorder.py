"""Predict (and steer) how cl 13.10.3077 orders a TU's global variables in .bss/.data.

Model (reverse-engineered from c1xx.dll, validated against the real compiler;
see docs/cl-data-order.md):

* Every identifier gets a 32-bit front-end hash (fe_hash: Bob Jenkins'
  one-at-a-time over little-endian dwords, then bytes, seeded 0xb170a1bf, then
  an LCG step h*0x19660d+0x3c6ef35f).  The name table stores
  key = (h ^ h>>16) & 0xffff.
* Each scope has a chained hash table: bucket = key & mask, mask 0x3ff for the
  global scope and 0xff for a namespace.  New entries are pushed at the head of
  their chain (latest declaration first).  Class static data members are not in
  the class table for this purpose: their out-of-class definition enters the
  global table under the full decorated name ("?x@C@@2HA").
* .data (non-zero constant initialiser) and "zero" variables (explicit
  constant-zero initialiser, which go to .bss) are emitted while parsing:
  definition order.
* At end of TU the front end walks the global table (bucket 0..mask, each chain
  head first, recursing into a namespace's table where the namespace's own entry
  sits) and emits:
    - every uninitialised variable ("bss": no initialiser, no constructor);
    - every dynamically initialised variable ("dyn": constructor or non-constant
      initialiser) the first time the walk reaches either the variable's own
      entry or the entry of its compiler-generated CRT pointer "$S<n>" (always
      in the global table).  The $E/$S numbers come from one per-TU counter:
      each dyn object takes $E<n> (initialiser), [$E<n+1> (atexit dtor thunk) if
      it has a non-trivial destructor], then $S<next>; local statics with
      guards also consume numbers.  Read real numbers from the .obj.
* .bss layout = [bss in walk order] + [zero in definition order]
                + [dyn in REVERSE walk-emission order].
  .data layout = definition order.

API
  fe_hash(s), key(s), bucket(s, mask)
  predict(syms)                      -> {'.bss': [...], '.data': [...]}
  solve(order, bases, kind, ...)     -> {id: name}
  objinfo(obj_path)                  -> facts about a compiled .obj (layout, $S owners)

CLI
  clorder.py obj <file.obj>                 dump .bss/.data layout and dyn $S numbers
  clorder.py solve spec.json                run solve() from a JSON spec (see solve_cli)

Matching-side analysis library (data layout of a TU: .bss/.data order is checked by the
relinks); supersedes mission_bss.py / mission_bssorder.py.  Tests: re/tests/test_clorder.py.
"""
import json
import os
import struct
import sys

M32 = 0xffffffff
GLOBAL_MASK = 0x3ff
NAMESPACE_MASK = 0xff


# --------------------------------------------------------------------------- hash
def fe_hash(s):
    """c1xx name-table hash (c1xx.dll 0x10425e9e and siblings; c1.dll 0x1060ddf3)."""
    b = s.encode('latin1') if isinstance(s, str) else bytes(s)
    h = 0xb170a1bf
    n = len(b) // 4
    for i in range(n):
        w = struct.unpack_from('<I', b, i * 4)[0]
        h = ((h + w) * 0x401) & M32
        h ^= h >> 6
    for c in b[n * 4:]:
        if c >= 128:
            c -= 256                       # movsx: chars are signed
        h = ((h + c) * 0x401) & M32
        h ^= h >> 6
    return (h * 0x19660d + 0x3c6ef35f) & M32


def key(s):
    h = fe_hash(s)
    return (h ^ (h >> 16)) & 0xffff


def bucket(s, mask=GLOBAL_MASK):
    return key(s) & mask


# ------------------------------------------------------------------------ predict
def _norm(sym, i):
    d = {'kind': 'bss', 'ns': (), 'hashname': None, 'dtor': False, 'snum': None,
         'decl': None}
    d.update(sym)
    d['ns'] = tuple(d['ns'] or ())
    d['hashname'] = d['hashname'] or d['name']
    d['decl'] = i if d['decl'] is None else d['decl']
    d['idx'] = i
    return d


def assign_snums(syms, start=1):
    """Default $S numbering: one counter, per dyn object $E, [$E dtor], $S."""
    c = start
    for s in syms:
        if s['kind'] == 'dyn':
            c += 2 if s['dtor'] else 1
            if s['snum'] is None:
                s['snum'] = c
            c = s['snum'] + 1


def build_tables(syms):
    """Return {scope path: [(hashname, seq, payload)]} in insertion order.

    Insertion sequence: a variable's entry at its first declaration (field
    'decl', default = list position); a namespace's entry when its first member
    appears; '$S<n>' right after the dyn variable's definition."""
    events = []      # (time, subtime, scope, hashname, payload)
    seen_ns = set()
    for s in syms:
        for k in range(len(s['ns'])):
            p = s['ns'][:k + 1]
            if p not in seen_ns:
                seen_ns.add(p)
                events.append((min(s['decl'], s['idx']), -1, p[:-1], p[-1], ('ns', p)))
        scope = () if s.get('class_static') else s['ns']
        events.append((s['decl'], 0, scope, s['hashname'], ('var', s)))
        if s['kind'] == 'dyn':
            events.append((s['idx'], 1, (), '$S%d' % s['snum'], ('S', s)))
    events.sort(key=lambda e: (e[0], e[1]))
    tables = {(): []}
    for seq, (_, _, scope, hn, payload) in enumerate(events):
        tables.setdefault(scope, []).append((hn, seq, payload))
        if payload[0] == 'ns':
            tables.setdefault(payload[1], [])
    return tables


def walk(tables, scope=()):
    """Yield (entry hashname, seq, payload) in the end-of-TU walk order."""
    mask = GLOBAL_MASK if scope == () else NAMESPACE_MASK
    chains = {}
    for e in tables.get(scope, []):
        chains.setdefault(key(e[0]) & mask, []).insert(0, e)
    for b in sorted(chains):
        for e in chains[b]:
            yield e
            if e[2][0] == 'ns':
                yield from walk(tables, e[2][1])


def predict(syms, s_start=1, detail=False):
    """syms: list (source/definition order) of dicts:
         name      symbol name to report (any string; identifier by default)
         kind      'bss' | 'zero' | 'data' | 'dyn'
         ns        tuple of enclosing named namespaces, () for global/file scope
         hashname  string the front end hashes (default name).  For a class
                   static data member use its decorated name, e.g. '?x@C@@2HA',
                   and set class_static=True.
         dtor      dyn object with non-trivial destructor (affects $S numbering)
         snum      explicit $S number (read it from the .obj when known)
         decl      position of the first declaration (e.g. an earlier extern),
                   in the same units as list indices (floats allowed)
       returns {'.bss': [names], '.data': [names]} (and the emission log if detail)."""
    syms = [_norm(s, i) for i, s in enumerate(syms)]
    assign_snums(syms, s_start)
    tables = build_tables(syms)
    pods, dyn, done = [], [], set()
    for hn, seq, (typ, obj) in walk(tables):
        if typ == 'var' and obj['kind'] == 'bss':
            pods.append(obj['name'])
        elif typ in ('var', 'S') and obj['kind'] == 'dyn' and obj['idx'] not in done:
            done.add(obj['idx'])
            dyn.append(obj['name'])
    zero = [s['name'] for s in syms if s['kind'] == 'zero']
    data = [s['name'] for s in syms if s['kind'] == 'data']
    res = {'.bss': pods + zero + dyn[::-1], '.data': data}
    if detail:
        res['dyn_emission'] = dyn
        res['snum'] = {s['name']: s['snum'] for s in syms if s['kind'] == 'dyn'}
    return res


def offsets(order, size, align=None):
    """Lay out names in order; align[name] defaults to the cl rule: natural
    alignment for scalars, max(natural, 4) for arrays/structs (pass explicitly)."""
    off, out = 0, {}
    for n in order:
        a = (align or {}).get(n, min(size[n], 4) if size[n] in (1, 2, 4) else 4)
        off = (off + a - 1) // a * a
        out[n] = off
        off += size[n]
    return out


# -------------------------------------------------------------------------- solve
def default_suffixes(max_len=2):
    import itertools
    import string
    al = string.ascii_lowercase + string.digits
    out = ['']
    for L in range(1, max_len + 1):
        out += ['_' + ''.join(p) for p in itertools.product(al, repeat=L)]
    return out


def solve(order, bases, kind='dyn', snum=None, ins=None, ns_mask=GLOBAL_MASK,
          suffixes=None, fixed=(), taken=()):
    """Choose names so that the items come out in `order` (layout order).

    order   list of item ids, lowest address first (only the items of one group:
            all 'bss' items of a scope, or all 'dyn' items of the TU)
    bases   {id: readable base name}
    kind    'bss' (walk order = layout) or 'dyn' (layout = reverse emission)
    snum    {id: $S number} for 'dyn' (fixed by definition order, read from .obj)
    ins     {id: (var_seq, S_seq)} insertion sequence numbers used to break ties
            inside one bucket (default: definition order = position of the item
            in sorted(snum) for dyn / position in `bases` for bss)
    fixed   ids whose base must not be changed
    taken   names that must not be produced (already used in the TU)
    Returns {id: name}; raises ValueError if impossible."""
    suffixes = suffixes or default_suffixes()
    taken = set(taken)
    ids = list(order)
    if ins is None:
        if kind == 'dyn':
            byS = sorted(ids, key=lambda i: snum[i])
            ins = {i: (2 * k, 2 * k + 1) for k, i in enumerate(byS)}
        else:
            ins = {i: (k, k) for k, i in enumerate(bases)}

    def value(i, name):
        v = (key(name) & ns_mask, -ins[i][0])
        if kind == 'dyn':
            v = min(v, (bucket('$S%d' % snum[i]), -ins[i][1]))
        return v

    # emission order: increasing value
    seq = ids if kind == 'bss' else ids[::-1]
    n = len(seq)
    cands = []
    for i in seq:
        if i in fixed:
            names = [bases[i]]
        else:
            names = [bases[i] + s for s in suffixes if bases[i] + s not in taken or s == '']
        vals = {}
        for nm in names:
            v = value(i, nm)
            vals.setdefault(v, nm)     # most readable name for each value
        cands.append(sorted(vals.items()))
    import bisect
    keys = [[v for v, _ in c] for c in cands]

    def fill(a, b, lo, hi):
        """greedy-min feasibility for seq[a:b] strictly inside (lo, hi)."""
        cur = lo
        for k in range(a, b):
            j = bisect.bisect_right(keys[k], cur)
            if j == len(keys[k]):
                return None
            cur = keys[k][j]
            if hi is not None and cur >= hi:
                return None
        return cur

    LO = (-1, 0)
    base_v = [value(i, bases[i]) for i in seq]
    # DP over kept items (keep base name); -1 = start sentinel
    best = {-1: (0, None)}
    for j in range(n + 1):
        hi = base_v[j] if j < n else None
        bj = None
        for i in list(best):
            lo = base_v[i] if i >= 0 else LO
            if hi is not None and lo >= hi:
                continue
            if fill(i + 1, j, lo, hi) is None:
                continue
            sc = best[i][0] + (1 if j < n else 0)
            if bj is None or sc > bj[0]:
                bj = (sc, i)
        if bj is not None:
            best[j] = bj
    if n not in best:
        raise ValueError('no assignment found; allow longer suffixes')
    kept = []
    j = best[n][1]
    while j is not None and j >= 0:
        kept.append(j)
        j = best[j][1]
    kept = sorted(kept)
    out = {}
    bounds = [-1] + kept + [n]
    for a, b in zip(bounds, bounds[1:]):
        if a >= 0:
            out[seq[a]] = bases[seq[a]]
        lo = base_v[a] if a >= 0 else LO
        hi = base_v[b] if b < n else None
        cur = lo
        for k in range(a + 1, b):
            # most readable candidate that keeps the rest feasible
            opts = [(len(nm), nm, v) for v, nm in cands[k] if v > cur and (hi is None or v < hi)]
            opts.sort()
            for _, nm, v in opts:
                if fill(k + 1, b, v, hi) is not None:
                    out[seq[k]] = nm
                    cur = v
                    break
            else:
                raise ValueError('internal: gap fill failed')
    return out


# ---------------------------------------------------------------------- obj facts
def objinfo(path):
    """Read a compiled .obj: .bss/.data layout and, for each dyn object, its $S."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from coff import CoffObject
    o = CoffObject.load(path)
    res = {}
    for sec in o.sections:
        if sec.name in ('.bss', '.data') and not sec.is_comdat:
            syms = sorted((s.value, s.name) for s in o.symbols
                          if s.secnum == sec.index and s.name != sec.name)
            res.setdefault(sec.name, []).extend(syms)
    # $S<n> (in .CRT$XCU) -> $E -> first .bss/.data symbol the $E references
    E_target = {}
    for s in o.symbols:
        if s.name.startswith('_$E') and s.secnum > 0:
            sec = o.section(s.secnum)
            for r in sorted(sec.relocs, key=lambda r: r.offset):
                t = o.symbol_by_index[r.symidx]
                if t.secnum > 0 and o.section(t.secnum).name in ('.bss', '.data'):
                    E_target[s.name] = t.name
                    break
    S_owner = {}
    for s in o.symbols:
        if s.name.startswith('_$S') and s.secnum > 0:
            sec = o.section(s.secnum)
            for r in sec.relocs:
                if r.offset == s.value:
                    e = o.symbol_by_index[r.symidx].name
                    if e in E_target:
                        S_owner[int(s.name[3:])] = E_target[e]
    res['S_owner'] = S_owner
    return res


def ident_of(decorated):
    """Hash name the front end uses for a variable symbol in an .obj."""
    if decorated.startswith('?'):
        body = decorated[1:]
        scope = body.split('@@', 1)[0].split('@')
        if len(scope) == 1:
            return scope[0], (), False
        # ?x@C@@2... (class static, storage class 2) vs ?x@N@@3... (namespace)
        sc = decorated.split('@@', 1)[1][:1]
        if sc == '2':
            return decorated, (), True
        return scope[0], tuple(reversed(scope[1:])), False
    return decorated[1:] if decorated.startswith('_') else decorated, (), False


def main(argv):
    if len(argv) >= 2 and argv[0] == 'obj':
        info = objinfo(argv[1])
        for sec in ('.bss', '.data'):
            for v, n in info.get(sec, []):
                print('%-6s %6x %s' % (sec, v, n))
        for k in sorted(info['S_owner']):
            print('$S%d %s' % (k, info['S_owner'][k]))
    elif len(argv) >= 2 and argv[0] == 'solve':
        spec = json.load(open(argv[1]))
        snum = {k: int(v) for k, v in spec.get('snum', {}).items()}
        res = solve(spec['order'], spec['bases'], spec.get('kind', 'dyn'), snum,
                    fixed=set(spec.get('fixed', ())), taken=set(spec.get('taken', ())))
        for i in spec['order']:
            flag = '' if res[i] == spec['bases'][i] else '   (renamed)'
            print('%s %s%s' % (i, res[i], flag))
    else:
        print(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
