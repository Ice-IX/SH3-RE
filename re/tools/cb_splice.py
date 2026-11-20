"""TU splice for the cb_actblob.py relinkers (CameraBehavior, SH3Controllers, Sound): compiled
translation units replace their blob ranges (docs/camerabehavior.md, "TU splice").

The original links the objects in command-line order (alphabetical .cpp names), so each TU owns
one contiguous range in every section kind: .text, .text$yc (dynamic initializers), .text$yd
(atexit destructors), .rdata, .CRT$XCU, .data, .bss.  The splice cuts the plugin's own bytes at
the TU boundaries of each kind and links, in the original order,

    head, blob run, compiled TU, blob run, compiled TU, ..., then the libraries

  * head: no bytes; it references every import / CRT symbol in the original pull order (the
    whole-image ActBlob's reference list), the phantom imports and the discarded-COMDAT
    relocations, so the import directory and the IAT keep their order whatever the pieces
    reference;
  * blob run: an ActBlob over the ranges of consecutive blob TUs; references into a compiled
    TU's ranges become relocations to that object's symbols;
  * compiled TU: the object sh3match compiles, after "surgery": a COMDAT whose original copy lies
    outside this TU's ranges (a header inline another TU emitted first, an ICF-folded copy, a
    pooled literal or constant) is redirected to that copy (its definition becomes an undefined
    reference, the COMDAT is left unreferenced for /OPT:REF);
  * filler (measured): after each compiled TU, int3 / zero bytes so that the next piece starts at
    its original address when the compiled TU is shorter than the original (a trial link
    measures the gaps; a longer TU shifts what follows).

TU boundaries (tu_ranges): every address a TU's code references (base relocations) belongs to the
first TU in link order that references it; the boundary of a TU in a section kind is its lowest
owned address.  .text$yc functions are found through the .CRT$XCU slots and belong to the TU
whose code they call or whose data they initialize; .text$yd ones to the initializer that
registers them.

Symbol addresses (Splice.solve): the sh3match report of each compiled TU (functions bound to
annotations; for MATCH functions also the addresses their relocations resolve to), then by
propagation through compiled data whose bytes match the original (vftables give the folded
??_G, Clone, ... of their slots).

A TU whose splice fails (blob code refers into it at an address no compiled symbol names) falls
back to its blob range; the layout reports it.

Library module (used by the plugin layouts in re/layouts/ and tools/cb_splicedbg.py).
"""
import json
import os
import re
import struct
import subprocess
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coff  # noqa: E402
import relink  # noqa: E402
from cb_actblob import ActBlob, add_discarded_relocs, base_relocs  # noqa: E402

KINDS = ('.text', '.text$yc', '.text$yd', '.rdata', '.CRT$XCU', '.data', '.bss')
ALIGN_CAP = {'.text': 16, '.text$yc': 16, '.text$yd': 16, '.rdata': 8, '.CRT$XCU': 4, '.data': 8, '.bss': 8}


def low_align(va, cap):
    a = 1
    while a < cap and va % (a * 2) == 0:
        a *= 2
    return a


def tu_ranges(image, tus, sections):
    """tus: [(name, text_lo, text_hi)] in link order; sections: [(kind, lo, hi, align)] of the
    plugin's own bytes (one per kind).  Returns ({tu: {kind: (lo, hi)}}, warnings)."""
    pe = pefile.PE(image)
    base = pe.OPTIONAL_HEADER.ImageBase
    mem = pe.get_memory_mapped_image()
    u32 = lambda va: struct.unpack_from('<I', mem, va - base)[0]   # noqa: E731
    sec = dict((s[0], (s[1], s[2])) for s in sections)
    names = [t[0] for t in tus]
    warnings = []

    def tu_of_text(va):
        for k, (n, lo, hi) in enumerate(tus):
            if lo <= va < hi:
                return k
        return None
    sites = base_relocs(pe)
    refs = {}
    for s in sites:
        k = tu_of_text(s)
        if k is not None:
            refs.setdefault(u32(s), set()).add(k)
    # rel32 calls of a code range
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

    def calls(lo, hi):
        out = []
        for ins in md.disasm(bytes(mem[lo - base:hi - base]), lo):
            if ins.bytes[0] in (0xE8, 0xE9) and len(ins.bytes) == 5:
                out.append((ins.address + 5 + struct.unpack_from('<i', ins.bytes, 1)[0]) & 0xFFFFFFFF)
        return out

    def monotone(own):
        """{va: tu} -> boundaries: suffix minimum (an item an earlier TU emits but only a later TU's
        code references belongs to the earlier TU), first owned address per TU."""
        first = {}
        run = len(tus)
        fixed = {}
        for va in sorted(own, reverse=True):
            run = min(run, own[va])
            fixed[va] = run
        for va in sorted(fixed):
            first.setdefault(fixed[va], va)
        return first

    def ranges_from(kind, first):
        # {tu index: first owned address} -> {tu: (lo, hi)} covering the whole section kind
        lo, hi = sec[kind]
        bounds = [None] * len(tus)
        nxt = hi
        for k in range(len(tus) - 1, -1, -1):
            if k in first:
                nxt = first[k]
            bounds[k] = nxt
        bounds[0] = lo
        res = {}
        for k, n in enumerate(names):
            b = bounds[k]
            e = bounds[k + 1] if k + 1 < len(tus) else hi
            res[n] = (b, max(b, e))
        return res
    out = dict((n, {'.text': (lo, hi)}) for n, lo, hi in tus)
    # phase 1: data owned through the TUs' code
    for kind in ('.rdata', '.data', '.bss'):
        if kind not in sec:
            continue
        lo, hi = sec[kind]
        own = dict((t, min(r)) for t, r in refs.items() if lo <= t < hi)
        for n, r in ranges_from(kind, monotone(own)).items():
            out[n][kind] = r

    def tu_of_data(t):
        for kind in ('.bss', '.data', '.rdata'):
            if kind in sec and sec[kind][0] <= t < sec[kind][1]:
                for k, n in enumerate(names):
                    a, b = out[n][kind]
                    if a <= t < b:
                        return k
        return None
    # phase 2: .CRT$XCU slots -> .text$yc functions: the TU whose .bss/.data they initialize,
    # else the TU whose code they call; .text$yd functions follow the initializer registering them
    if '.CRT$XCU' in sec and '.text$yc' in sec:
        xlo, xhi = sec['.CRT$XCU']
        ylo, yhi = sec['.text$yc']
        starts = sorted(set(u32(a) for a in range(xlo, xhi, 4) if ylo <= u32(a) < yhi))
        ends = starts[1:] + [yhi]
        yc_owner, yd_owner = {}, {}
        for f, e in zip(starts, ends):
            fsites = [s for s in sites if f <= s < e]
            k = None
            for s in fsites:
                t = u32(s)
                if any(kind in sec and sec[kind][0] <= t < sec[kind][1] for kind in ('.bss', '.data')):
                    k = tu_of_data(t)
                    if k is not None:
                        break
            if k is None:
                for t in calls(f, e):
                    k = tu_of_text(t)
                    if k is not None:
                        break
            if k is None:
                for s in fsites:
                    k = tu_of_data(u32(s))
                    if k is not None:
                        break
            if k is None:
                warnings.append('yc %#x: no owner' % f)
                continue
            yc_owner[f] = k
            for s in fsites:
                t = u32(s)
                if '.text$yd' in sec and sec['.text$yd'][0] <= t < sec['.text$yd'][1]:
                    yd_owner[t] = k
        xcu = {}
        last = None
        for a in range(xlo, xhi, 4):
            f = u32(a)
            if f in yc_owner:
                last = yc_owner[f]
            if last is not None:
                xcu[a] = last
        for kind, own in (('.text$yc', yc_owner), ('.CRT$XCU', xcu), ('.text$yd', yd_owner)):
            if kind in sec:
                for n, r in ranges_from(kind, monotone(own)).items():
                    out[n][kind] = r
    return out, warnings


def parse_map(path):
    """{public symbol: va} of a link.exe /MAP file."""
    out = {}
    pat = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s')
    for line in open(path, encoding='latin1'):
        m = pat.match(line)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


class SpliceBlob(ActBlob):
    """An ActBlob over a run of blob TUs: defines only the exports it owns, plus the names
    compiled objects need inside its ranges (`names`: [(name, va)])."""

    def prepare(self, img, outdir):
        if getattr(self, '_prepared', None) == outdir:
            return
        ActBlob.prepare(self, img, outdir)
        for n in list(self.symbols):
            if n in self.export_names and not self.owns(self.symbols[n], allow_end=True):
                del self.symbols[n]
        for n, va in getattr(self, 'names', ()):
            if self.owns(va, allow_end=True):
                self.symbols[n] = va
        self.def_path = None
        # the head references the imports in their original order; this piece only adds its own
        self.phantom_stubs = []


class Head(relink.Blob):
    """No bytes: the original's reference order (imports, CRT), phantoms, discarded relocations."""

    def __init__(self, splice):
        relink.Blob.__init__(self, splice.name + '_head', [])
        self.splice = splice

    def build(self, img, outdir):
        sp = self.splice
        sp.solve(img, outdir)
        full = sp.full
        self.refs = list(full.refs)
        self.phantom_stubs = list(full.phantom_stubs)
        path = relink.Blob.build(self, img, outdir)
        if full.discarded_relocs:
            add_discarded_relocs(path, self.name, full.discarded_relocs)
        if sp.fill and getattr(sp, '_measured', None) != outdir and getattr(sp, 'all_pieces', None):
            sp._measured = outdir
            sp.measure(img, outdir, sp.link_flags,
                       lambda: [path if p is self else p.build(img, outdir) for p in sp.all_pieces])
        return path


class Filler(relink.Blob):
    """int3 / zero bytes after a compiled TU (sizes set by Splice.measure)."""

    def __init__(self, name, sizes):
        relink.Blob.__init__(self, name, [])
        self.sizes = dict(sizes)

    def build(self, img, outdir):
        obj = coff.CoffObject()
        for kind in KINDS:
            n = self.sizes.get(kind, 0)
            k = relink.kind_of(kind)
            if k == 'bss':
                s = coff.Section(kind, relink.SECTION_FLAGS[k] | coff.align_flag(1), b'', n)
            else:
                s = coff.Section(kind, relink.SECTION_FLAGS[k] | coff.align_flag(1),
                                 (b'\xcc' if k == 'code' else b'\0') * n)
            obj.add_section(s)
            obj.add_section_symbol(s)
            obj.add_symbol('$fill_%s_%s' % (self.name, kind.replace('$', '_')), 0, s.index,
                           coff.SYM_CLASS_EXTERNAL, 0x20 if k == 'code' else 0)
        coff.comp_id_symbol(obj, 96, 3077)
        coff.feat_symbol(obj, 1)
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


class SpliceError(Exception):
    def __init__(self, tu, msg):
        Exception.__init__(self, '%s: %s' % (tu, msg))
        self.tu = tu


class Carve(ActBlob):
    """Original functions of a compiled TU's .text range that blob code calls but the TU does not
    define (not yet written): their bytes, linked right after the compiled object."""

    def __init__(self, splice, tu, **kw):
        self.splice, self.tu = splice, tu
        self.wanted = {}
        ActBlob.__init__(self, splice.image, '%s_carve_%s' % (splice.name, tu), [], [], splice.libs,
                         splice.crt_names, exports=False, **kw)

    def request(self, va):
        """Carve the original function starting at va (up to the next function start inside the
        TU's .text range) and return the symbol that names it."""
        if va not in self.wanted:
            starts = self.splice.func_starts
            import bisect
            i = bisect.bisect_right(starts, va)
            end = starts[i] if i < len(starts) else self.splice.ranges[self.tu]['.text'][1]
            end = min(end, self.splice.ranges[self.tu]['.text'][1])
            self.wanted[va] = end
            self.splice._carves_changed = True
        n = '$cbcarve_%08x' % va
        self.extra_defs[n] = va
        return n

    def owns(self, va, allow_end=False):
        for lo, hi in self.wanted.items():
            if lo <= va < hi or (allow_end and va == hi):
                return True
        return False

    def prepare(self, img, outdir):
        self.sections = [('.text', lo, hi, 1) for lo, hi in sorted(self.wanted.items())]
        self.code_ranges = sorted(self.wanted.items())
        if not self.sections:
            self.symbols, self.relocs, self.export_names, self.refs, self.def_path = {}, [], [], [], None
            self.phantom_stubs = []
            self._prepared = outdir
            return
        ActBlob.prepare(self, img, outdir)
        self.def_path = None
        self.phantom_stubs = []

    def build(self, img, outdir):
        self.splice.solve(img, outdir)
        for n, va in self.extra_defs.items():
            self.symbols.setdefault(n, va)
        if not self.sections:
            obj = coff.CoffObject()
            coff.comp_id_symbol(obj, 96, 3077)
            path = os.path.join(outdir, self.name + '.obj')
            obj.save(path)
            return path
        return relink.Blob.build(self, img, outdir)


class CompiledTU:
    """A compiled TU in place of its blob ranges (see the module doc)."""

    def __init__(self, splice, tu, cpp):
        self.splice, self.tu, self.cpp = splice, tu, cpp
        self.name = 'tu_' + tu
        self.ranges = splice.ranges[tu]
        self.kept = set()
        self.redirected = set()
        self.carve = None

    def owns(self, va, allow_end=False):
        for lo, hi in self.ranges.values():
            if lo <= va < hi or (allow_end and va == hi and hi > lo):
                return True
        return False

    def peer_name(self, va):
        for n in self.splice.names_at.get(va, ()):
            if n in self.kept:
                return n
        # a function of the original this TU does not (yet) define: carve its bytes
        if self.carve is not None and self.ranges['.text'][0] <= va < self.ranges['.text'][1]:
            return self.carve.request(va)
        raise SpliceError(self.tu, 'no compiled symbol at %#x' % va)

    def prepare(self, img, outdir):
        self.splice.solve(img, outdir)

    def compile(self, outdir):
        """Compile the TU as sh3match does and run sh3match on it with a private report dir
        (outdir/reports); loads the object and the report."""
        import sh3match
        self.obj_path = os.path.join(outdir, self.name + '.compiled.obj')
        proj, cfg = sh3match.find_build_json(self.cpp)
        sh3match.compile_tu(self.cpp, proj, cfg, self.obj_path)
        rep_dir = os.path.join(outdir, 'reports')
        env = dict(os.environ, SH3MATCH_REPORT_DIR=rep_dir)
        subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'sh3match.py'),
                        self.cpp], capture_output=True, text=True, env=env)
        tu = os.path.relpath(os.path.abspath(self.cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        rep = os.path.join(rep_dir, cfg.get('image'), os.path.dirname(tu),
                           os.path.splitext(os.path.basename(tu))[0] + '.json')
        self.report = json.load(open(rep))
        self.obj = coff.CoffObject.load(self.obj_path)

    def plan(self):
        """kept: names this object defines in the spliced link; candidates: COMDATs whose
        original copy lies outside this TU ({name: address})."""
        addr = self.splice.addr
        self.kept, self.candidates = set(), {}
        for s in self.obj.symbols:
            if s.secnum <= 0 or s.sclass != coff.SYM_CLASS_EXTERNAL:
                continue
            a = addr.get(s.name)
            if a is not None and not self.owns(a) and self.obj.section(s.secnum).is_comdat and s.value == 0:
                self.candidates[s.name] = a
            else:
                self.kept.add(s.name)

    def surgery(self, outdir, rename):
        """Redirect the candidates (rename: {name: name defined at its address}, None = keep
        our copy) and write the object."""
        obj = coff.CoffObject.load(self.obj_path)
        by_index = dict(obj.symbol_by_index)
        for sec in obj.sections:
            for r in sec.relocs:
                r.symidx = by_index[r.symidx]
        weak = [(s, by_index[struct.unpack_from('<I', s.aux, 0)[0]]) for s in obj.symbols if s.sclass == 105 and s.aux]
        addr = self.splice.addr
        secsym = dict((s.secnum, s) for s in obj.symbols if s.sclass == coff.SYM_CLASS_STATIC and s.value == 0
                      and 0 < s.secnum and obj.section(s.secnum).name == s.name and len(s.aux) == 18)
        k = 0
        self.redirected = set()
        for s in list(obj.symbols):
            if s.secnum <= 0 or s.sclass != coff.SYM_CLASS_EXTERNAL or s.name not in self.candidates:
                continue
            target = rename.get(s.name, s.name)
            if target is None:
                self.kept.add(s.name)
                continue
            sec = obj.section(s.secnum)
            # the original keeps another object's copy: refer to it, drop ours
            dead = coff.Symbol('$cbdead_%s_%d' % (self.tu, k), 0, s.secnum, s.type, coff.SYM_CLASS_STATIC)
            k += 1
            obj.symbols.insert(obj.symbols.index(secsym[s.secnum]) + 1, dead)
            self.redirected.add(s.name)
            s.secnum, s.value, s.name = 0, 0, target
            sec.relocs = []
        obj.assign_indices()
        for s, tag in weak:
            s.aux = struct.pack('<I', tag.index) + s.aux[4:]
        self.undefined = set(s.name for s in obj.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL)
        self.path = os.path.join(outdir, self.name + '.obj')
        obj.save(self.path)

    def build(self, img, outdir):
        self.splice.solve(img, outdir)
        return self.path


class Splice:
    """The pieces of a spliced relink (see the module doc)."""

    def __init__(self, image, name, tus, sections, libs, crt_names, compiled, func_starts=(), fill=True, **blob_kw):
        """tus: [(name, text_lo, text_hi)]; sections: ActBlob section list of the plugin's own
        bytes (one per kind); compiled: {tu: cpp path}; func_starts: the original's function
        starts (carve ends); blob_kw: the whole-image ActBlob's arguments (thunk_range,
        ref_order, extra_refs, phantoms, discarded_relocs, ...)."""
        self.image, self.name, self.tus = image, name, tus
        self.sections = sections
        self.libs, self.crt_names, self.blob_kw = libs, crt_names, blob_kw
        self.func_starts = sorted(func_starts)
        self.fill = fill
        self.ranges, self.warnings = tu_ranges(image, tus, sections)
        extra = [r for r in self.ranges.values()]
        code = []
        for r in extra:
            code += [r[k] for k in ('.text', '.text$yc', '.text$yd') if k in r]
        self.full = ActBlob(image, name + '_full', sections, code, libs, crt_names, **blob_kw)
        self.compiled = dict((t, c) for t, c in compiled.items() if t in self.ranges)
        self.failed = {}
        self._solved = None
        self.head = Head(self)
        self._objs = {}
        self.pieces = self._make_pieces()

    def _piece_kw(self):
        kw = dict(self.blob_kw)
        for key in ('ref_order', 'extra_refs', 'phantoms', 'discarded_relocs'):
            kw.pop(key, None)
        return kw

    def _make_pieces(self):
        """Link-ordered piece list: head, then blob runs (SpliceBlob) between compiled TUs, each
        compiled TU followed by its Carve and (with fill) its Filler; sets self.units."""
        order = [t[0] for t in self.tus]
        self.units = []       # [(kind, [tus] or tu, piece)]
        pieces = [self.head]
        run = []

        def flush():
            if not run:
                return
            secs = []
            code = []
            for kind, lo, hi, al in self.sections:
                a = self.ranges[run[0]][kind][0] if kind in self.ranges[run[0]] else lo
                b = self.ranges[run[-1]][kind][1] if kind in self.ranges[run[-1]] else hi
                if b > a:
                    secs.append((kind, a, b, low_align(a, ALIGN_CAP.get(kind, al)) if a != lo else al))
                    if kind.startswith('.text'):
                        code.append((a, b))
            p = SpliceBlob(self.image, '%s_b%d' % (self.name, len(self.units)), secs, code, self.libs, self.crt_names,
                           **self._piece_kw())
            self.units.append(('blob', list(run), p))
            pieces.append(p)
            del run[:]
        for t in order:
            if t in self.compiled and t not in self.failed:
                flush()
                c = self._objs.get(t) or CompiledTU(self, t, self.compiled[t])
                self._objs[t] = c
                c.carve = Carve(self, t, **self._piece_kw())
                self.units.append(('compiled', t, c))
                self.units.append(('carve', t, c.carve))
                pieces += [c, c.carve]
                if self.fill:
                    f = Filler('%s_fill_%s' % (self.name, t), {})
                    c.filler = f
                    pieces.append(f)
            else:
                run.append(t)
        flush()
        allp = [u[2] for u in self.units]
        for p in allp:
            if isinstance(p, ActBlob):
                p.peers = [q for q in allp if q is not p]
        return pieces

    # ------------------------------------------------------------------ symbols
    def solve(self, img, outdir):
        """Compile, place symbols, prepare every blob piece; a TU blob code cannot refer into
        falls back to its blob range (self.failed) and the pieces are rebuilt in place."""
        if self._solved == outdir or getattr(self, '_solving', False):
            return
        self._solving = True
        try:
            while True:
                self._solve_once(img, outdir)
                try:
                    for rnd in range(3):
                        self._carves_changed = False
                        for kind, t, p in self.units:
                            if isinstance(p, ActBlob):
                                p._prepared = None
                                p.extra_defs = {}
                        self._assign_names()
                        for kind, t, p in self.units:
                            if isinstance(p, ActBlob):
                                p.prepare(img, outdir)
                        if not self._carves_changed:
                            break
                    break
                except SpliceError as e:
                    self.failed[e.tu] = str(e)
                    sys.stderr.write('splice: %s falls back to its blob (%s)\n' % (e.tu, e))
                    old = len(self.pieces)
                    self.pieces = self._make_pieces()
                    ap = getattr(self, 'all_pieces', None)
                    if ap is not None:
                        ap[:old] = self.pieces
        finally:
            self._solving = False
        self._solved = outdir

    def _solve_once(self, img, outdir):
        """One solve round: compile the TUs, collect symbol addresses (reports, then propagation
        through matching compiled data), plan and do the object surgery, list the names blob runs
        must define (self.need_names)."""
        self.full.prepare(img, outdir)
        comp = [u[2] for u in self.units if u[0] == 'compiled']
        for c in comp:
            if getattr(c, '_compiled', None) != outdir:
                c.compile(outdir)
                c._compiled = outdir
        addr = {}

        def put(n, a):
            if n and a and n not in addr and not n.startswith('__imp_'):
                addr[n] = a
        for c in comp:
            for f in c.report.get('functions', ()):
                if 'symbol' in f:
                    put(f['symbol'], int(f['address'], 16))
        for c in comp:
            for f in c.report.get('functions', ()):
                if f.get('status') == 'MATCH':
                    for n, a in f.get('inferred', {}).items():
                        put(n, int(a, 16))
        # propagation through compiled data whose bytes match the original
        im = self.full_image()
        changed = True
        while changed:
            changed = False
            for c in comp:
                obj = c.obj
                for sec in obj.sections:
                    if relink.kind_of(sec.name) not in ('code', 'rdata', 'data') or not sec.relocs:
                        continue
                    if getattr(sec, '_cb_done', False):
                        continue
                    anchor = [s for s in obj.symbols_in(sec.index) if s.sclass == coff.SYM_CLASS_EXTERNAL and s.name in addr]
                    if not anchor:
                        continue
                    base = addr[anchor[0].name] - anchor[0].value
                    data = bytearray(sec.data)
                    try:
                        orig = bytearray(im.read(base, len(data)))
                    except ValueError:
                        continue
                    for r in sec.relocs:
                        orig[r.offset:r.offset + 4] = data[r.offset:r.offset + 4]
                    if orig != data:
                        continue
                    sec._cb_done = True
                    for r in sec.relocs:
                        t = obj.symbol_by_index[r.symidx]
                        if t.sclass != coff.SYM_CLASS_EXTERNAL or t.name in addr:
                            continue
                        val = struct.unpack_from('<I', im.read(base + r.offset, 4))[0]
                        add = struct.unpack_from('<I', data, r.offset)[0]
                        if r.type == coff.IMAGE_REL_I386_DIR32:
                            put(t.name, (val - add) & 0xFFFFFFFF)
                        elif r.type == coff.IMAGE_REL_I386_REL32:
                            put(t.name, (val + base + r.offset + 4 - add) & 0xFFFFFFFF)
                        else:
                            continue
                        changed = True
        self.addr = addr
        self.names_at = {}
        for n, a in addr.items():
            self.names_at.setdefault(a, []).append(n)
        for c in comp:
            c.plan()
        for c in comp:
            rename = {}
            for n, a in c.candidates.items():
                owner = [y for y in comp if y is not c and y.owns(a)]
                if not owner:
                    continue                       # a blob run defines n at a
                y = owner[0]
                kept = [m for m in self.names_at.get(a, ()) if m in y.kept]
                if n in y.kept:
                    continue
                if kept:
                    rename[n] = kept[0]            # an alias (ICF) another compiled object defines
                elif y.ranges['.text'][0] <= a < y.ranges['.text'][1]:
                    continue                       # y's carve defines n
                else:
                    rename[n] = None               # keep our copy
            c.surgery(outdir, rename)
        # names the blob runs must define: what compiled objects reference (or gave up) there
        need = set()
        for c in comp:
            need |= c.undefined
        self.need_names = [(n, addr[n]) for n in sorted(need) if n in addr]

    def _assign_names(self):
        """Blob runs and carves define the names compiled objects need in their ranges."""
        for kind, run, p in self.units:
            if kind == 'blob':
                p.names = [(n, a) for n, a in self.need_names if p.owns(a, allow_end=True)]
            elif kind == 'carve':
                lo, hi = self.ranges[run]['.text']
                c = self._objs[run]
                for n, a in self.need_names:
                    if lo <= a < hi and n not in c.kept and not any(m in c.kept for m in self.names_at.get(a, ())):
                        p.request(a)
                        p.extra_defs[n] = a

    def full_image(self):
        from image import Image
        return Image(self.image)

    # ------------------------------------------------------------------ fillers
    def measure(self, img, outdir, flags, link_inputs):
        """Trial links: grow each compiled TU's filler until the next piece starts at its
        original address (or the TU is longer than the original)."""
        if not self.fill:
            return
        comp = [(i, u) for i, u in enumerate(self.units) if u[0] == 'compiled']
        for rnd in range(4):
            inputs = link_inputs()
            tdir = os.path.join(outdir, 'trial')
            os.makedirs(tdir, exist_ok=True)
            exe = os.path.join(tdir, 'trial.dll')
            rc, log = relink.run_link(inputs, exe, list(flags), tdir)
            mp = os.path.splitext(exe)[0] + '.map'
            if rc or not os.path.exists(mp):
                return log
            pub = parse_map(mp)
            grew = False
            for i, (kind, tu, c) in comp:
                f = c.filler
                for sk in KINDS:
                    if sk not in self.ranges[tu]:
                        continue
                    want = self.ranges[tu][sk][1]
                    sym = '$fill_%s_%s' % (f.name, sk.replace('$', '_'))
                    at = pub.get(sym)
                    if at is None:
                        continue
                    pad = want - at
                    if pad > 0 and pad < 0x10000:
                        f.sizes[sk] = f.sizes.get(sk, 0) + pad
                        grew = True
            if not grew:
                return None
        return None

    def report(self):
        """One summary line per compiled TU (text range, kept/redirected symbols, filler sizes)."""
        out = []
        for kind, t, p in self.units:
            if kind == 'compiled':
                r = self.ranges[t]
                out.append('%-20s compiled  text %#x-%#x  kept %d, redirected %d, filler %s' % (
                    t, r['.text'][0], r['.text'][1], len(p.kept), len(p.redirected),
                    dict((k, v) for k, v in getattr(p, 'filler', Filler('', {})).sizes.items() if v)))
        return '\n'.join(out)
