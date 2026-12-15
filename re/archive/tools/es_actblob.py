"""All-blob relink of a large .act plugin (first pass of EnvSim, SH3Collisions, SH3Sim;
docs/envsim.md, docs/sh3collisions.md, docs/sh3sim.md).

The game objects stay verbatim original bytes (relink.Blob pieces).  Everything the linker
makes or pulls itself is real:
  * the import libraries (thunks, IAT, import directory, hint/name table),
  * the VC7.1 CRT members (msvcrt.lib: crtdll, dllmain, atonexit, ftol2, sehprolg, loadcfg, ...),
  * the .reloc table (every DIR32 field of the original's .reloc inside a blob becomes a COFF
    relocation: to the blob's own section symbol, an `__imp_` symbol, an import thunk or a CRT
    public),
  * REL32 calls/jumps from a blob into the thunks and the CRT (found by an exact-target scan),
    and between the blob's own sections (Ghidra refs.tsv flow references).
So the relinked image shows how far the link model (section split, load order of imports and
CRT members, phantom imports, Rich header) reproduces the original, independently of the
source.  Reconstructed TUs replace blob ranges in later passes.

Config (a dict, see layouts/envsim.py):
  image           original image
  text            [(coff section, start, end, align)]  game code before the thunks/CRT
  text_tail       [(coff section, start, end, align)]  game code after the CRT (.text$yc/$yd ...)
  rdata, xcu, data, bss   the same for the data groups
  objects         [(name, {section index: (start, end)})] optional split of the game blob into
                  several objects (Rich object count); default: one object
  extra_objects   number of empty C++ objects (comp.id 96/3077) for the Rich object count
  libs            link inputs after the blob objects, in library order
  ref_order       optional explicit list of symbols the first object references first
                  (default: hint/name load order of the imports, CRT entry symbols interleaved
                  by `crt_refs`)
  crt_refs        [(index in the import load order, symbol)] CRT statics referenced at that point
  phantoms        [(index in the import load order, symbol)] discarded import stubs
  exports         [(name, va, is_data)]
  phantom_names   {dll: [symbol]} explicit phantom symbols (used before the DLL's pool)
  splice          [TU.cpp] reconstructed TUs whose sh3match MATCH functions replace their blob
                  bytes (es_splice.py; match_image = the sh3match IMAGES key)
Further optional keys are documented where they are read (aliases, late, crt_symbols,
compiled_text, phantom_gaps, phantom_dll, phantom_exclude, crt_imports, splice_fn, lib_objects).

Library module: the layouts call pieces(cfg, libs) for their relink.py PIECES (no command line).
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402
from relink import SECTION_FLAGS, kind_of, add_phantom_stubs  # noqa: E402
from es_actmap import ActMap  # noqa: E402
from layoututil import lib_import_symbols  # noqa: E402

DIR32, REL32 = coff.IMAGE_REL_I386_DIR32, coff.IMAGE_REL_I386_REL32


def load_flow_refs(export_dir):
    """[(src, dst)] call/jump references of a Ghidra export (refs.tsv)."""
    out = []
    p = os.path.join(export_dir, 'refs.tsv')
    if not os.path.exists(p):
        return out
    for line in open(p):
        f = line.rstrip('\n').split('\t')
        if len(f) >= 3 and ('CALL' in f[2] or 'JUMP' in f[2]):
            try:
                out.append((int(f[0], 16), int(f[1], 16)))
            except ValueError:
                pass
    return out


class Model:
    """Everything derived from the original image once per link."""

    def __init__(self, cfg, lib_paths):
        """Resolve the image's imports against the libraries, find thunks and CRT publics, and
        collect the configured game ranges."""
        self.cfg = cfg
        self.m = m = ActMap(cfg['image'])
        self.syms = lib_import_symbols(lib_paths)       # (DLL, name) -> (symbol, is_code)
        self.imp_sym = {}                                # iat va -> __imp_ symbol
        self.code_sym = {}                               # (dll, name) -> code symbol
        for dll, name, va in m.imports:
            hit = self.syms.get((dll.upper(), name))
            if hit is None:
                raise SystemExit('import %s!%s not in the libraries' % (dll, name))
            self.imp_sym[va] = cfg.get('aliases', {}).get(name, '__imp_' + hit[0])
            self.code_sym[(dll, name)] = hit[0]
        self.thunk = {}                                  # va -> code symbol
        for va, key in m.thunks().items():
            self.thunk[va] = self.code_sym[key]
        crt, _ = m.crt()
        self.ranges = []                                 # (start, end, group, coff name, align)
        for group in ('text', 'text_tail', 'rdata', 'xcu', 'data', 'bss'):
            for spec in cfg.get(group, ()):
                name, a, b = spec[:3]
                al = spec[3] if len(spec) > 3 else 1
                self.ranges.append((a, b, group, name, al))
        self.ranges.sort()
        # CRT publics found by pattern inside a game range are false positives
        self.crt = {va: s for va, s in crt.items() if not s.startswith('__imp_')
                    and not any(r[0] <= va < r[1] for r in self.ranges)}
        self.crt.update(cfg.get('crt_symbols', {}))
        # late symbols (pulled only after LTCG code generation in the original): referenced
        # through weak aliases of LateLib, resolved one library round later
        self.late = {sym: late_alias(sym) for sym in cfg.get('late', ())}
        # code ranges: thunks occur as tail jumps inside game code too; keep only those outside
        code = [(a, b) for a, b, g, n, al in self.ranges if g in ('text', 'text_tail')]
        # 'compiled_text': ranges a from-source link fills with compiled code (no link thunks there:
        # a `jmp [IAT]` in them is a dllimport tail call or a one-jump function such as operator delete)
        code += [tuple(r) for r in cfg.get('compiled_text', ())]
        self.outside_thunk = {va: s for va, s in self.thunk.items()
                              if not any(a <= va < b for a, b in code)}

    def range_of(self, va, allow_end=False):
        for r in self.ranges:
            if r[0] <= va < r[1] or (allow_end and va == r[1]):
                return r
        return None

    def target_symbol(self, va):
        """Symbol a reference to va outside the blobs binds to, or None."""
        s = self._target_symbol(va)
        return self.late.get(s, s)

    def _target_symbol(self, va):
        if va in self.imp_sym:
            return self.imp_sym[va]
        if va in self.outside_thunk:
            return self.outside_thunk[va]
        if va in self.crt:
            return self.crt[va]
        return None


def bind_compiled(sec, a, sp, k, own, label, ext, model, unresolved):
    """Relocations of a spliced compiled section (hybrid.Spliced at va a): each target is
    recovered from the original bytes (hybrid.reloc_targets) and bound like a blob reference."""
    import hybrid
    for r, ts, t in hybrid.reloc_targets(model.m, sp):
        if ts.secnum == -1 or (ts.secnum == 0 and ts.name in hybrid.ABSOLUTE_SYMBOLS):
            sec.relocs.append(coff.Reloc(r.offset, ext(ts.name), r.type))
            continue
        s = model.target_symbol(t)
        o = None if s else own(t)
        if o is None and s is None and t in [x[1] for x in model.ranges]:
            o = own(t - 1)
        # t is the compiled symbol's address; the field keeps the compiled addend on top of it
        field = struct.unpack_from('<i', sec.data, r.offset)[0]
        if o is not None:
            ta = o[1][0]
            sym = label[ta] if o[0] == k else ext('$es_%x' % ta)
            struct.pack_into('<I', sec.data, r.offset, (t - ta + field) & 0xFFFFFFFF)
        elif s is not None:
            sym = ext(s)
        else:
            unresolved.append((a + r.offset, t))
            continue
        sec.relocs.append(coff.Reloc(r.offset, sym, r.type))


def build_objects(cfg, model, outdir, log, splices=()):
    """Write the blob objects; returns their paths.  splices: [hybrid.Spliced] compiled
    functions that replace their original bytes (es_splice.py)."""
    m = model.m
    objects = cfg.get('objects') or [('game', None)]
    # which ranges each object holds
    plan = []
    for name, sel in objects:
        rs = []
        for r in model.ranges:
            if sel is None:
                rs.append(r)
            else:
                for (a, b) in sel:
                    lo, hi = max(a, r[0]), min(b, r[1])
                    if lo < hi:
                        rs.append((lo, hi) + r[2:])
        plan.append((name, rs))
    owner = []   # (start, end, object index, section key)
    for k, (name, rs) in enumerate(plan):
        for r in rs:
            owner.append((r[0], r[1], k, r))
    owner.sort()

    def own(va):
        for a, b, k, r in owner:
            if a <= va < b:
                return k, r
        return None

    flow = load_flow_refs(cfg.get('export_dir', ''))
    # REL32 sites: (site of the rel32 field, target va)
    rel_sites = {}
    code_ranges = [(a, b) for a, b, k, r in owner if r[2] in ('text', 'text_tail')]
    outside = set(model.outside_thunk) | {va for va in model.crt}
    for a, b in code_ranges:
        data = m.read(a, b - a)
        for i in range(len(data) - 4):
            op = data[i]
            if op in (0xE8, 0xE9):
                t = (a + i + 5 + struct.unpack_from('<i', data, i + 1)[0]) & 0xFFFFFFFF
                if t in outside:
                    rel_sites[a + i + 1] = t
    for src, dst in flow:
        o1, o2 = own(src), own(dst)
        if o1 is None or o2 is None or o1 == o2:
            continue
        # find the rel32 field of the instruction at src
        b0 = m.read(src, 6)
        if b0[0] in (0xE8, 0xE9):
            site = src + 1
        elif b0[0] == 0x0F and 0x80 <= b0[1] <= 0x8F:
            site = src + 2
        else:
            continue
        t = (site + 4 + struct.unpack('<i', m.read(site, 4))[0]) & 0xFFFFFFFF
        if t == dst:
            rel_sites[site] = dst

    paths = []
    unresolved = []
    first = True
    for k, (name, rs) in enumerate(plan):
        obj = CoffObject()
        secs = []
        spliced_secs = []      # (section, start, end, hybrid.Spliced)
        for (a, b, group, sname, al) in rs:
            kind = kind_of(sname)
            # compiled functions spliced in at their original addresses (cfg['splice'],
            # es_splice.py): the range becomes consecutive sections, blob parts and compiled ones
            inside = [sp for sp in splices if a <= sp.va and sp.end <= b] if kind == 'code' else []
            segs, cur = [], a
            for sp in inside:
                if sp.va > cur:
                    segs.append((cur, sp.va, None))
                segs.append((sp.va, sp.end, sp))
                cur = sp.end
            if cur < b:
                segs.append((cur, b, None))
            for sa, sb, sp in segs:
                sal = al if sa == a else 1
                if sp is not None:
                    nat = 1
                    while nat < 16 and sa % (nat * 2) == 0:
                        nat *= 2
                    own_al = 1 << (((sp.sec.chars >> 20) & 0xF) - 1) if (sp.sec.chars >> 20) & 0xF else 16
                    sal = al if sa == a else min(nat, own_al)
                    chars = (sp.sec.chars & ~coff.SCN_LNK_COMDAT & ~0x00F00000) | coff.align_flag(sal)
                    sec = Section(sname, chars, bytearray(sp.sec.data))
                    spliced_secs.append((sec, sa, sb, sp))
                else:
                    chars = SECTION_FLAGS[kind] | coff.align_flag(sal)
                    if kind == 'bss':
                        sec = Section(sname, chars, b'', sb - sa)
                    else:
                        sec = Section(sname, chars, bytearray(m.read(sa, sb - sa)))
                obj.add_section(sec)
                secs.append((sec, sa, sb))
        spliced_ids = {id(x[0]) for x in spliced_secs}
        for sec, a, b in secs:
            obj.add_section_symbol(sec)
        # local labels for every section start (internal relocation targets)
        label = {}
        for sec, a, b in secs:
            label[a] = obj.add_symbol('$es_%x' % a, 0, sec.index, coff.SYM_CLASS_EXTERNAL,
                                      0x20 if kind_of(sec.name) == 'code' else 0)
        for sym, va in cfg.get('symbols', {}).items():
            for sec, a, b in secs:
                if a <= va < b:
                    obj.add_symbol(sym, va - a, sec.index, coff.SYM_CLASS_EXTERNAL,
                                   0x20 if kind_of(sec.name) == 'code' else 0)
        undef = {}

        def ext(sym):
            if sym not in undef:
                undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            return undef[sym]
        if first:
            for sym in cfg.get('ref_order', ()):
                ext(sym)
        # cross-object labels: every range start of every object is public ($es_<va>)
        for sec, a, b, sp in spliced_secs:
            bind_compiled(sec, a, sp, k, own, label, ext, model, unresolved)
        for sec, a, b in secs:
            if kind_of(sec.name) == 'bss' or id(sec) in spliced_ids:
                continue
            for site in [s for s in m.dir32 if a <= s and s + 4 <= b]:
                t = m.u32(site)
                o = None if model.target_symbol(t) else own(t)
                if o is None and model.target_symbol(t) is None and t in [r[1] for r in model.ranges]:
                    o = own(t - 1)     # one past the end of a range
                if o is not None:
                    ta = o[1][0]
                    sym = label[ta] if o[0] == k else ext('$es_%x' % ta)
                    off = site - a
                    struct.pack_into('<I', sec.data, off, (t - ta) & 0xFFFFFFFF)
                    sec.relocs.append(coff.Reloc(off, sym, DIR32))
                    continue
                s = model.target_symbol(t)
                if s is None:
                    unresolved.append((site, t))
                    continue
                off = site - a
                struct.pack_into('<I', sec.data, off, 0)
                sec.relocs.append(coff.Reloc(off, ext(s), DIR32))
            if kind_of(sec.name) != 'code':
                continue
            for site in sorted(s for s in rel_sites if a <= s and s + 4 <= b):
                t = rel_sites[site]
                off = site - a
                o = own(t)
                if o is not None:
                    ta = o[1][0]
                    sym = label[ta] if o[0] == k else ext('$es_%x' % ta)
                    # REL32: field = S + A - (P + 4) ; A = (t - ta)
                    struct.pack_into('<I', sec.data, off, (t - ta) & 0xFFFFFFFF)
                else:
                    sym = ext(model.target_symbol(t))
                    struct.pack_into('<I', sec.data, off, 0)
                sec.relocs.append(coff.Reloc(off, sym, REL32))
        if first:
            add_phantom_stubs(obj, name, [s for s in cfg.get('phantom_syms', ())], undef)
            nb = cfg.get('reloc_ballast', 0)
            if nb:
                # link 7.10 reserves 2 bytes of .reloc per DIR32 relocation of its inputs,
                # discarded COMDATs included (docs/kernel.md): the original's discarded COMDATs
                # are carried by one unreferenced COMDAT (rdata kind: outside link's code ICF)
                bsec = obj.add_section(Section('.rdata', SECTION_FLAGS['rdata'] | coff.SCN_LNK_COMDAT |
                                               coff.align_flag(4), bytes(4 * nb)))
                bsym = obj.add_section_symbol(bsec, comdat_sel=2)
                obj.add_symbol('$es_ballast', 0, bsec.index, coff.SYM_CLASS_EXTERNAL, 0)
                bsec.relocs = [coff.Reloc(4 * i, bsym, DIR32) for i in range(nb)]
        coff.comp_id_symbol(obj, 96, 3077)
        coff.feat_symbol(obj, 1)
        if first and cfg.get('sxdata'):
            hs = []
            for va in cfg['sxdata']:
                for sec, a, b in secs:
                    if a <= va < b:
                        hs.append(obj.add_symbol('$sx_%x' % va, va - a, sec.index, coff.SYM_CLASS_STATIC, 0x20))
            sx = obj.add_section(Section('.sxdata', coff.SCN_LNK_INFO | coff.align_flag(4), b''))
            sx.sxdata_symbols = hs
        for sec, a, b in secs:
            if isinstance(sec.data, bytearray):
                sec.data = bytes(sec.data)
        path = os.path.join(outdir, 'es_%s.obj' % name)
        obj.save(path)
        paths.append(path)
        first = False
    extra = cfg.get('extra_objects', 0)
    if isinstance(extra, int):
        extra = [(96, 3077)] * extra
    for k, cid in enumerate(extra):
        obj = CoffObject()
        coff.comp_id_symbol(obj, *cid)
        coff.feat_symbol(obj, 1)
        path = os.path.join(outdir, 'es_empty%d.obj' % k)
        obj.save(path)
        paths.append(path)
    if unresolved:
        log.write('es_actblob: %d unresolved DIR32 targets, e.g. %s\n' % (
            len(unresolved), ', '.join('%#x->%#x' % x for x in unresolved[:8])))
    return paths


def late_alias(sym):
    """Name of the LateLib weak alias for sym."""
    return '__eslate_' + sym.lstrip('_@').replace('@', '_')


class LateLib:
    """relink.py piece: a library of weak aliases __eslate_X -> X (one member each).  Link it
    after msvcrt.lib: a blob reference to the alias loads the member in that library's turn and
    the default X is resolved a round later, after everything the first round pulled (the
    late CRT members of an LTCG link, docs/ltcg.md section 5, layouts/kernel.py klate.lib)."""

    def __init__(self, syms, name='eslate'):
        self.syms, self.name = list(syms), name
        self.path = None

    def build(self, img, outdir):
        """Write one alias object per symbol and archive them with link /lib; returns the .lib."""
        import subprocess
        from relink import VC
        objs = []
        for k, sym in enumerate(self.syms):
            obj = CoffObject()
            d = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            obj.assign_indices()
            obj.add_symbol(late_alias(sym), 0, 0, 105, 0, struct.pack('<II10x', d.index, 3))
            p = os.path.join(outdir, '%s_%d.obj' % (self.name, k))
            obj.save(p)
            objs.append(p)
        libp = os.path.join(outdir, self.name + '.lib')
        if os.path.exists(libp):
            os.remove(libp)
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        r = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/out:' + libp] + objs,
                           capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        return libp


def phantoms_from_gaps(cfg, model):
    """[(gap, dll)] of es_iatfit (gap = index in its load sequence, null thunks included; an
    all-phantom DLL given as cfg['phantom_dll'] = (name, k) is inserted there) ->
    [(hint/name index, import symbol)], each an export of that DLL the image does not import."""
    from es_iatfit import load_sequence
    seq = load_sequence(cfg['image'])
    if cfg.get('phantom_dll'):
        name, k = cfg['phantom_dll']
        seq = seq[:k] + [(name, None)] + seq[k:]
    used = {(d.upper(), n) for d, n, va in model.m.imports}
    # cfg['phantom_exclude']: import symbols never taken from the pool (a from-source link whose
    # objects define the name themselves, e.g. SH3Sim's inline operator new; layouts/sh3sim_src.py)
    exclude = set(cfg.get('phantom_exclude', ()))
    pool = {}
    for (dll, name), (sym, is_code) in sorted(model.syms.items()):
        if (dll, name) not in used and '__imp_' + sym not in exclude:
            pool.setdefault(dll, []).append('__imp_' + sym)
    # cfg['phantom_names'] {dll: [symbol, ...]}: explicit phantom symbols, used first (e.g. an
    # OLDNAMES alias `__imp__strdup`, which also loads the 105/2067 alias object; Multiplayer)
    named = {d.upper(): list(v) for d, v in cfg.get('phantom_names', {}).items()}
    out = []
    for gap, dll in sorted(cfg['phantom_gaps']):
        survivors = sum(1 for d, n in seq[:gap] if n is not None)
        sym = named[dll.upper()].pop(0) if named.get(dll.upper()) else pool[dll.upper()].pop(0)
        out.append((survivors, sym))
    return out


class _Shared:
    """Builds every blob object once per output directory."""

    def __init__(self, cfg, libs):
        self.cfg, self.libs = cfg, libs
        self.built = {}

    def paths(self, img, outdir):
        """Build (once per outdir) the Model, the reference order (hint/name order with CRT refs
        and phantoms interleaved, unless cfg gives ref_order), the splices and the blob objects;
        returns the object paths."""
        if outdir in self.built:
            return self.built[outdir]
        lib_paths = [p.build(img, outdir) for p in self.libs]
        model = Model(self.cfg, lib_paths)
        cfg = dict(self.cfg)
        order = cfg.get('ref_order')
        if cfg.get('phantom_gaps'):
            cfg['phantoms'] = phantoms_from_gaps(cfg, model)
        phant = {}
        for idx, sym in cfg.get('phantoms', ()):
            phant.setdefault(idx, []).append(sym)
        if order is None:
            from iatfit import hint_name_order
            order = []
            crt = {}
            for idx, sym in cfg.get('crt_refs', ()):
                crt.setdefault(idx, []).append(sym)
            skip = set(cfg.get('crt_imports', ()))
            for i, (dll, name) in enumerate(hint_name_order(cfg['image'])):
                order += [model.late.get(c, c) for c in crt.get(i, [])] + phant.get(i, [])
                if name in skip:
                    continue
                code = model.code_sym[(dll, name)]
                if name in cfg.get('aliases', {}):
                    al = cfg['aliases'][name]
                    order.append(model.late.get(al, al))    # OLDNAMES alias: resolved a round later
                    continue
                sym = code if code in model.outside_thunk.values() else '__imp_' + code
                order.append(model.late.get(sym, sym))
            order += crt.get(-1, []) + phant.get(-1, [])
            cfg['ref_order'] = order
        cfg['phantom_syms'] = [s for i, s in cfg.get('phantoms', ())]
        self.model = model
        splices = []
        if cfg.get('splice'):
            import es_splice
            splices = es_splice.splices(cfg, model, outdir, sys.stdout)
            sys.stdout.write('es_splice: %d functions spliced (%d bytes)\n' % (
                len(splices), sum(sp.end - sp.va for sp in splices)))
        if cfg.get('splice_fn'):
            # an image-specific splice source (SH3Sim's LTCG code: tools/sim2_splice.py)
            extra = cfg['splice_fn'](cfg, model, outdir, sys.stdout)
            sys.stdout.write('splice_fn: %d functions spliced (%d bytes)\n' % (
                len(extra), sum(sp.end - sp.va for sp in extra)))
            splices = sorted(list(splices) + list(extra), key=lambda sp: sp.va)
        self.splices = splices
        self.built[outdir] = build_objects(cfg, model, outdir, sys.stdout, splices)
        return self.built[outdir]


class BlobPart:
    """relink.py piece: the k-th blob object (index len(objects)+j: the j-th empty object)."""

    def __init__(self, shared, k):
        self.shared, self.k = shared, k
        self.path = None

    def build(self, img, outdir):
        return self.shared.paths(img, outdir)[self.k]


class BlobLibPart(BlobPart):
    """The k-th blob object packaged as a one-member static library: it is loaded during the
    library search, after the members of the libraries before it (LTCG plugins: the game data
    follows the pass-1 CRT data, docs/ltcg.md section 5)."""

    def build(self, img, outdir):
        import subprocess
        from relink import VC
        obj = self.shared.paths(img, outdir)[self.k]
        libp = os.path.splitext(obj)[0] + '.lib'
        if os.path.exists(libp):
            os.remove(libp)
        env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        r = subprocess.run([os.path.join(VC, 'bin', 'link.exe'), '/lib', '/nologo', '/out:' + libp, obj],
                           capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        return libp


def pieces(cfg, libs):
    """Blob objects followed by the libraries (relink.py PIECES).  cfg['lib_objects']
    {object index: library position} turns objects into libraries searched at that position."""
    sh = _Shared(cfg, libs)
    extra = cfg.get('extra_objects', 0)
    n = len(cfg.get('objects') or [1]) + (extra if isinstance(extra, int) else len(extra))
    as_lib = cfg.get('lib_objects', {})
    out = [BlobPart(sh, k) for k in range(n) if k not in as_lib]
    libs = list(libs)
    for k, pos in sorted(as_lib.items(), key=lambda kv: -kv[1]):
        libs.insert(pos, BlobLibPart(sh, k))
    return out + libs


# ---------------------------------------------------------------------------- post-link
def _rol(v, n):
    n &= 31
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF


def rich_entries(data):
    """[(prod, build, count)] of the image's Rich header, in order."""
    end = bytes(data[:0x400]).index(b'Rich')
    key = struct.unpack_from('<I', data, end + 4)[0]
    out = []
    p = end - 8
    while True:
        a, b = struct.unpack_from('<II', data, p)
        a ^= key
        b ^= key
        if a == 0x536E6144:          # 'DanS'
            break
        if a or b:
            out.append((a >> 16, a & 0xFFFF, b))
        p -= 8
    return out[::-1]


def rewrite_rich(data, entries, lfanew):
    """Write the Rich header `entries` and move the PE header to `lfanew` (the slot reserve
    follows from it, as link's)."""
    data = bytearray(data)
    old = struct.unpack_from('<I', data, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', data, old + 6)
    pe_hdr = bytes(data[old:old + 24 + opt + 40 * nsec])
    size_of_headers = struct.unpack_from('<I', data, old + 24 + 60)[0]
    reserved = (lfanew - 0x80 - 16 - 8) // 8
    dos = bytearray(data[:0x80])
    struct.pack_into('<I', dos, 0x3c, lfanew)
    key = 0x80
    for i in range(0x80):
        if not 0x3c <= i < 0x40:
            key = (key + _rol(dos[i], i)) & 0xFFFFFFFF
    for prod, build, count in entries:
        key = (key + _rol((prod << 16) | build, count)) & 0xFFFFFFFF
    rich = struct.pack('<4I', 0x536E6144 ^ key, key, key, key)
    for prod, build, count in entries:
        rich += struct.pack('<II', ((prod << 16) | build) ^ key, count ^ key)
    rich += b'Rich' + struct.pack('<I', key) + b'\0' * (8 * (reserved - len(entries)))
    hdr = bytes(dos) + rich
    assert len(hdr) == lfanew, (len(hdr), lfanew)
    hdr += pe_hdr
    data[:size_of_headers] = hdr + b'\0' * (size_of_headers - len(hdr))
    return bytes(data)


def drop_late_rich(data, lfanew):
    """Remove the prodid-0 Rich record of the LateLib alias objects (they have no @comp.id; the
    original has no such objects) and put the PE header back at the original's offset."""
    return rewrite_rich(data, [e for e in rich_entries(data) if e[0] != 0], lfanew)
