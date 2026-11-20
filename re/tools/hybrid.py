"""Hybrid pieces: compiled functions spliced into a blob (phase 2 of the harness).

A piece of the relink layout is normally a *blob*: verbatim original bytes
with recovered relocations.  For a reconstructed translation unit, the
functions the matcher proved identical (status MATCH) are taken from the
compiled object instead: their sections (bytes and relocations, as cl.exe
emitted them) are spliced into the piece's object at their original
addresses.  Everything else of the piece -- STUB/DIFF/missing functions,
padding, data -- stays original bytes ("splice from original").

Because everything goes into ONE object, the link order of the piece's
contributions is unchanged, so the image must stay byte-identical.  That
checks the compiled code end to end, including its relocations, which link.exe
now resolves.

Relocation targets of a compiled section are bound by address: the target VA is
recovered from the original bytes at the relocated field and the compiled
addend.
  * Targets inside the piece get a symbol of that name in the merged object.
  * Imports keep their (`spelled`) name.
  * Other targets use the layout's delinker name for that address (`name_for_va`).

Pipeline role: core of the relinking stage, a library used by the layouts (layouts/sh3exe.py and
the plugin layouts); no command line.
Environment (read at build time):
  HYBRID_CARVE_REFS=0        blob references into its own code carves stay plain bytes (default: relocations)
  HYBRID_DATA_CARVE_REFS=0   the same for the data carves
  HYBRID_SPLICE_COMDAT=1     spliced functions become COMDATs (opt-in; ignored when SH3_HYBRID=0)
  HYBRID_CHUNK_COMDAT=1      read by the layouts: one COMDAT per original function (Chunk)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402

DIR32, REL32 = coff.IMAGE_REL_I386_DIR32, coff.IMAGE_REL_I386_REL32
# Absolute symbols the CRT defines (see the probe link map: __except_list, __fltused, ...);
# a compiled reference to one of them must bind by name, never by (meaningless) address.
ABSOLUTE_SYMBOLS = {'__except_list', '__fltused', '__ldused', '___safe_se_handler_count'}


class Spliced:
    """One compiled section placed at `va`."""

    def __init__(self, va, obj, sec, tag):
        self.va, self.obj, self.sec, self.tag = va, obj, sec, tag
        self.end = va + len(sec.data)


def matched_sections(img, obj_path, functions, tag):
    """Compiled sections of `obj_path` for the functions {symbol: va} whose bytes
    equal the original outside relocated fields.  Returns ([Spliced], [rejected names])."""
    obj = CoffObject.load(obj_path)
    by_name = {}
    for s in obj.symbols:
        if s.secnum > 0 and s.value == 0 and s.is_function:
            by_name.setdefault(s.name, obj.sections[s.secnum - 1])
    out, rejected = [], []
    for name, va in sorted(functions.items(), key=lambda kv: kv[1]):
        sec = by_name.get(name)
        if sec is None:
            rejected.append(name)
            continue
        orig = bytearray(img.read(va, len(sec.data)))
        mine = bytearray(sec.data)
        for r in sec.relocs:
            orig[r.offset:r.offset + 4] = mine[r.offset:r.offset + 4] = b'\0\0\0\0'
        if orig != mine:
            rejected.append(name)
            continue
        out.append(Spliced(va, obj, sec, tag))
    return out, rejected


def reloc_targets(img, sp):
    """[(reloc, target symbol in its object, target VA)] for a spliced section."""
    out = []
    for r in sp.sec.relocs:
        ts = sp.obj.symbol_by_index[r.symidx]
        field = struct.unpack_from('<i', sp.sec.data, r.offset)[0]
        orig = struct.unpack('<i', img.read(sp.va + r.offset, 4))[0]
        if r.type == DIR32:
            t = (orig - field) & 0xFFFFFFFF
        elif r.type == REL32:
            t = (sp.va + r.offset + 4 + orig - field) & 0xFFFFFFFF
        else:
            raise ValueError('%s: unsupported reloc type %#x' % (sp.tag, r.type))
        out.append((r, ts, t))
    return out


class Carve:
    """Original bytes [va, va+size) offered as a COMDAT (selection ANY) named `name`, so a
    compiled object loaded later that defines the same COMDAT (inline function, vtable,
    constant) binds to this, the original's copy, and its own copy is discarded."""

    def __init__(self, va, size, name):
        self.va, self.end, self.name, self.tag = va, va + size, name, 'carve'


def carve_refs_on():
    """References from a blob's own plain parts into one of its code carves become relocations
    (default on since 2026-11-11; HYBRID_CARVE_REFS=0 disables): without them a carve that only
    its own blob references (a vftable slot, a call in the same TU) is unreferenced for /OPT:REF,
    and when the full member's copy wins the ICF sort the carve's bytes drop out of the image."""
    return os.environ.get('HYBRID_CARVE_REFS') != '0'


def splice_comdat_on():
    """Spliced functions as COMDATs: opt-in (HYBRID_SPLICE_COMDAT=1), never for SH3_HYBRID=0."""
    return os.environ.get('HYBRID_SPLICE_COMDAT') == '1' and os.environ.get('SH3_HYBRID') != '0'


class Chunk(Carve):
    """HYBRID_CHUNK_COMDAT=1: one function's original bytes [va, end) as its own section, a COMDAT
    (selection ANY, piece-unique name) unless `plain`, so link's /OPT:ICF sort sees every function of
    the piece as the original link did (docs/sh3exe-link.md "COMDAT splices")."""

    def __init__(self, va, end, piece, plain=False):
        Carve.__init__(self, va, end - va, '$fn_%s_%06x' % (piece.replace('.', '_'), va))
        self.tag, self.plain = 'chunk', plain


def build_hybrid(blob, img, outdir, spliced, name_for_va, spelled, carves=()):
    """Build blob (relink.Blob) as one object with `spliced` compiled sections and
    `carves` (COMDAT-named original items) in place."""
    # a carve wins over a spliced function at the same address (same bytes; the COMDAT
    # name is what matters there)
    carve_at = {c.va for c in carves}
    spliced = [s for s in spliced if s.va not in carve_at]
    spliced = sorted(list(spliced) + list(carves), key=lambda s: s.va)
    kept = []
    for s in spliced:
        if kept and s.va < kept[-1].end:
            # the same function proven by two TUs (e.g. an inline in both): splice once
            continue
        kept.append(s)
    spliced = kept
    obj = CoffObject()
    placed = []      # (section, start, end, spliced or None)
    dead = []        # (section, relocation count): HYBRID_DEAD_DUPS dead COMDATs
    kinds = {}
    from relink import SECTION_FLAGS, kind_of
    for spec in blob.sections:
        name, start, end = spec[:3]
        align = spec[3] if len(spec) > 3 else 1
        k = kind_of(name)
        inside = [s for s in spliced if start <= s.va < end]
        cur = start
        segs = []
        for s in inside:
            if s.end > end:
                raise ValueError('%s: compiled %s crosses %s end' % (blob.name, s.tag, name))
            if s.va > cur:
                segs.append((cur, s.va, None))
            segs.append((s.va, s.end, s))
            cur = s.end
        if cur < end:
            segs.append((cur, end, None))
        if getattr(blob, 'func_starts', None) is not None and k == 'code':
            # original-byte code split at the function starts inside it
            fstarts = getattr(blob, 'func_starts', ())
            plain_vas = getattr(blob, 'plain_vas', set())
            split = []
            for a, b, s in segs:
                if s is not None:
                    split.append((a, b, s))
                    continue
                cuts = [v for v in fstarts if a <= v < b]
                if not cuts:
                    split.append((a, b, None))
                    continue
                if cuts[0] > a:
                    split.append((a, cuts[0], None))
                for v, w in zip(cuts, cuts[1:] + [b]):
                    split.append((v, w, Chunk(v, w, blob.name, plain=v in plain_vas)))
            # a COMDAT function's section is the function alone: link pads to the next section's
            # alignment with int3 (0xCC). Trim a chunk's trailing int3 run when the next section's
            # natural alignment reproduces the next start (else keep it: data, not padding)
            def natural(x):
                al = 1
                while al < 16 and x % (al * 2) == 0:
                    al *= 2
                return al
            trimmed = []
            for i, (a, b, s) in enumerate(split):
                if isinstance(s, Chunk) and i + 1 < len(split) and split[i + 1][2] is not None:
                    data = img.read(a, b - a)
                    x = b
                    while x > a + 1 and data[x - a - 1] == 0xCC:
                        x -= 1
                    al = natural(b)
                    if x < b and (x + al - 1) // al * al == b:
                        s.end = x
                        b = x
                trimmed.append((a, b, s))
            segs = trimmed
        for i, (a, b, s) in enumerate(segs):
            if s is None or isinstance(s, Carve):
                al = align if a == start else 1
                chars = SECTION_FLAGS[k] | coff.align_flag(al)
                if isinstance(s, Chunk) and s.plain:
                    al = 1
                    while al < 16 and a % (al * 2) == 0:
                        al *= 2
                    chars = SECTION_FLAGS[k] | coff.align_flag(al if a != start else max(al, align))
                elif isinstance(s, Carve):
                    al = 1
                    while al < 16 and a % (al * 2) == 0:
                        al *= 2
                    chars = SECTION_FLAGS[k] | coff.align_flag(min(al, 4 if k != 'code' else 16)) | coff.SCN_LNK_COMDAT
                sec = Section(name, chars, b'', b - a) if k == 'bss' else Section(name, chars, img.read(a, b - a))
            else:
                # never discarded (it is in the image); alignment no larger than the
                # original address allows (functions after a non-16-aligned piece start)
                al = 1
                while al < 16 and a % (al * 2) == 0:
                    al *= 2
                own = 1 << (((s.sec.chars >> 20) & 0xF) - 1) if (s.sec.chars >> 20) & 0xF else 16
                chars = (s.sec.chars & ~coff.SCN_LNK_COMDAT & ~0x00F00000) | coff.align_flag(min(al, own))
                sec = Section(name, chars, bytes(s.sec.data))
            obj.add_section(sec)
            placed.append((sec, a, b, s))
            kinds[id(sec)] = k
            # HYBRID_DEAD_DUPS: the TU's own copies of shared inline functions (discarded duplicates in
            # the original, still in link's /OPT:ICF array) as dead COMDATs right after the function
            # the compiled object emits them after; only their size and relocation count matter
            for size, nrel in getattr(blob, 'dead_after', {}).get(a, ()):
                n = max(size, 4 * nrel, 1)
                dsec = obj.add_section(Section('.text', SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT | coff.align_flag(16),
                                               b'\xcc' * n))
                dead.append((dsec, nrel))
    # HYBRID_SPLICE_COMDAT=1: spliced compiled functions stay COMDATs (selection ANY, a piece-unique
    # name), so they enter link's /OPT:ICF sort as the original objects' functions did
    # (docs/sh3exe-link.md "Full library members"); default: plain sections as before
    splice_comdat = splice_comdat_on()
    for sec, a, b, s in placed:
        if splice_comdat and s is not None and not isinstance(s, Carve) and kinds[id(sec)] == 'code' \
                and s.sec.is_comdat and not getattr(s, 'no_comdat', False):
            sec.chars |= coff.SCN_LNK_COMDAT
            obj.add_section_symbol(sec, comdat_sel=2)
        else:
            obj.add_section_symbol(sec, comdat_sel=2 if isinstance(s, Carve) and sec.chars & coff.SCN_LNK_COMDAT else 0)

    for k, (dsec, nrel) in enumerate(dead):
        obj.add_section_symbol(dsec, comdat_sel=2)
        dsym = obj.add_symbol('$dead_%s_%d' % (blob.name.replace('.', '_'), k), 0, dsec.index,
                              coff.SYM_CLASS_EXTERNAL, 0x20)
        for j in range(nrel):
            dsec.relocs.append(coff.Reloc(4 * j, dsym, DIR32))

    def locate(va, code_only=False):
        for sec, a, b, s in placed:
            if a <= va < b or (va == b and sec is placed[-1][0]):
                if not code_only or kinds[id(sec)] == 'code':
                    return sec, va - a
        return None

    defined = {}

    def define(name, va, static=False):
        # the merged object's symbol `name` at va (created once; a second binding must agree)
        if name in defined:
            if defined[name][1] != va:
                raise ValueError('%s: %s bound to %#x and %#x' % (blob.name, name, defined[name][1], va))
            return defined[name][0]
        loc = locate(va)
        if loc is None:
            raise ValueError('%s: %s @%#x outside the piece' % (blob.name, name, va))
        sec, off = loc
        sym = obj.add_symbol(name, off, sec.index, coff.SYM_CLASS_STATIC if static else coff.SYM_CLASS_EXTERNAL,
                             0x20 if kinds[id(sec)] == 'code' else 0)
        defined[name] = (sym, va)
        return sym

    # a COMDAT's name must be the first external symbol of its section
    for sec, a, b, s in placed:
        if isinstance(s, Carve):
            define(s.name, a)
        elif s is not None and sec.chars & coff.SCN_LNK_COMDAT:
            define('$sp_%s_%06x' % (blob.name.replace('.', '_'), a), a)
    for sym, va in sorted(blob.symbols.items(), key=lambda kv: kv[1]):
        define(sym, va)
    undef = {}

    def external(name):
        if name in defined:
            return defined[name][0]
        if name not in undef:
            undef[name] = obj.add_symbol(name, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        return undef[name]

    for name in blob.refs:
        external(name)
    # SH3_FIRSTDEF_CARVES: shared inline functions whose first definition (in load order) was this
    # member's object in the original link: a live COMDAT under the real name with the compiled
    # bytes, so a later full member's copy is discarded by name and the ICF array holds the node
    # where the original's did (docs/sh3exe-link.md "First-definer carves")
    for xname, xdata, xrelocs, xchars in getattr(blob, 'extra_comdats', ()):
        if xname in defined:
            continue
        xsec = obj.add_section(Section('.text', (xchars & ~0x00F00000) | coff.SCN_LNK_COMDAT | coff.align_flag(16),
                                       bytes(xdata)))
        obj.add_section_symbol(xsec, comdat_sel=2)
        xsym = obj.add_symbol(xname, 0, xsec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        defined[xname] = (xsym, None)
        for off, typ, tname in xrelocs:
            xsec.relocs.append(coff.Reloc(off, external(tname), typ))
    carved = [(a, b) for sec, a, b, s in placed if s is not None and not isinstance(s, Carve)]
    # relocations of the blob parts (sites inside spliced code are the compiled ones')
    for site, sym, rtype, target in blob.relocs:
        if any(a <= site < b for a, b in carved):
            continue
        loc = None
        for sec, a, b, s in placed:
            if (s is None or isinstance(s, Carve)) and a <= site and site + 4 <= b and kinds[id(sec)] != 'bss':
                loc = (sec, site - a)
                break
        if loc is None:
            raise ValueError('%s: reloc site %#x outside blob parts' % (blob.name, site))
        sec, off = loc
        field = struct.unpack_from('<I', sec.data, off)[0]
        if rtype == DIR32:
            addend = (field - target) & 0xFFFFFFFF
        else:
            addend = (field - (target - (site + 4))) & 0xFFFFFFFF
        struct.pack_into('<I', sec.data, off, addend)
        sec.relocs.append(coff.Reloc(off, external(sym), rtype))
    # COMDAT splices: references from the blob's own original-byte parts into a spliced function
    # (no relocation was needed while the piece was one layout) become relocations, so /OPT:REF
    # sees them; the field keeps its bytes (addend = field - target as for the blob relocations)
    whole = splice_comdat or getattr(blob, 'func_starts', None) is not None
    carve_refs = carve_refs_on()
    data_carve_refs = os.environ.get('HYBRID_DATA_CARVE_REFS') != '0'
    if whole or carve_refs:
        import delink
        # COMDAT sections of this object: spliced functions and function chunks; with carve_refs
        # also the code carves, as targets of the blob's plain (non-COMDAT) parts only
        cs = []
        carve_names = set()
        for sec, a, b, s in placed:
            if not sec.chars & coff.SCN_LNK_COMDAT or kinds[id(sec)] != 'code':
                continue
            if isinstance(s, Chunk):
                if whole:
                    cs.append((a, b, sec, s.name))
            elif isinstance(s, Carve):
                if carve_refs:
                    cs.append((a, b, sec, s.name))
                    carve_names.add(s.name)
            elif s is not None and whole:
                cs.append((a, b, sec, '$sp_%s_%06x' % (blob.name.replace('.', '_'), a)))
        cs.sort(key=lambda t: t[0])
        cstarts = [t[0] for t in cs]
        import bisect as _bisect
        for frm, to, rtype in getattr(blob, 'intra_refs', ()):
            k = _bisect.bisect_right(cstarts, to) - 1
            if k < 0 or not (cs[k][0] <= to < cs[k][1]):
                continue
            ta, tb, tsec, tname = cs[k]
            src = None
            for sec, a, b, s in placed:
                if (s is None or isinstance(s, Carve)) and a <= frm < b and kinds[id(sec)] != 'bss':
                    src = (sec, a, b)
                    if s is not None and tname in carve_names and (kinds[id(sec)] == 'code' or not data_carve_refs):
                        # a code carve's own relocation count is its ICF key: left as it was.  A data
                        # carve (a vftable a later full object also defines, e.g. PageLoading's
                        # ??_SsMaterial@@6B@ 0x526640) is not in the ICF array: its slot's reference to
                        # a code carve (??_GsMaterial) is relocated, or that carve, referenced by
                        # nothing else, is dropped by /OPT:REF (HYBRID_DATA_CARVE_REFS=0: as before)
                        src = None
                    break
            if src is None or src[0] is tsec:
                continue
            sec, a, b = src
            if rtype in delink.FLOW_TYPES:
                site, kind = delink.rel32_field(img, frm, to), REL32
            else:
                site, kind = delink.abs32_field(img, frm, to, kinds[id(sec)] == 'code'), DIR32
            if site is None or not (a <= site and site + 4 <= b):
                continue
            off = site - a
            if any(r.offset == off for r in sec.relocs):
                continue
            field = struct.unpack_from('<I', sec.data, off)[0]
            if kind == DIR32:
                addend = (field - ta) & 0xFFFFFFFF
            else:
                addend = (field - (ta - (site + 4))) & 0xFFFFFFFF
            struct.pack_into('<I', sec.data, off, addend)
            sec.relocs.append(coff.Reloc(off, defined[tname][0], kind))
    # relocations of the spliced compiled sections
    for sec, a, b, s in placed:
        if s is None or isinstance(s, Carve):
            continue
        for r, ts, t in reloc_targets(img, s):
            if ts.name.startswith('__imp_'):
                target = external(spelled(ts.name))
            elif ts.secnum == -1 or (ts.secnum == 0 and ts.name in ABSOLUTE_SYMBOLS):
                # absolute symbols (e.g. __except_list = 0, the fs:[0] SEH chain head used
                # by EH frames) are not addresses in the image: keep their own name
                target = external(ts.name)
            elif locate(t) is not None:
                # piece-local name: other pieces bind by delinker names, and a compiled
                # name (e.g. an inline COMDAT) may exist in several pieces
                target = define('$h_%06x' % t, t, static=True)
            else:
                target = external(name_for_va(t, ts.name))
            sec.relocs.append(coff.Reloc(r.offset, target, r.type))
    from relink import add_phantom_stubs
    stubs = getattr(blob, 'phantom_stubs', [])
    for sym in stubs:
        external(sym)
    add_phantom_stubs(obj, blob.name, stubs, undef)
    if blob.sxdata:
        handlers = []
        for va in blob.sxdata:
            loc = locate(va, code_only=True)
            if loc is None:
                raise ValueError('%s: SafeSEH handler %#x outside its code' % (blob.name, va))
            sec, off = loc
            handlers.append(obj.add_symbol('$sx_%06x' % va, off, sec.index, coff.SYM_CLASS_STATIC, 0x20))
        sx = obj.add_section(Section('.sxdata', coff.SCN_LNK_INFO | coff.align_flag(4), b''))
        sx.sxdata_symbols = handlers
    coff.comp_id_symbol(obj, *blob.comp_id)
    if blob.feat is not None:
        coff.feat_symbol(obj, blob.feat)
    path = os.path.join(outdir, blob.name + '.obj')
    obj.save(path)
    return path
