"""Whole-image blob pieces for the .act plugins that are not (or only partly) reconstructed
(CameraBehavior, SH3Controllers, Sound; docs/camerabehavior.md "Relink harness").

The plugin's own bytes become one relink.Blob with several sections (own .text, .text$yc,
.text$yd, .rdata, .CRT$XCU, .data, .bss).  Every reference that leaves the blob becomes a COFF
relocation, so that link.exe rebuilds the rest exactly as the original link did:
  * base relocations (the image's .reloc) whose target is an IAT slot   -> DIR32 __imp_X
  * base relocations whose target is inside the blob                     -> DIR32 to a blob symbol
  * base relocations to CRT data/code                                    -> DIR32 to the CRT name
  * rel32 calls/jumps from blob code to an import thunk                  -> REL32 to the import's
    code symbol (link.exe generates the thunk)
  * rel32 calls/jumps from blob code to a CRT function                   -> REL32 to its name
Exports: the blob defines the exported decorated names; the layout passes /EXPORT for each.

A pure blob relink proves the link recipe (libraries, CRT, section layout, exports, import
directory) before any source is compiled; reconstructed objects replace blob ranges later
(as layouts/kernel.py does with compiled TUs).

Library module (imported by the plugin layouts in re/layouts/, no command line).  Environment:
SH3_VC71 (toolchain root, default E:\\tools\\vc71) for the link.exe /lib run of BlobLib.
"""
import os
import struct
import sys

import capstone
import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coff  # noqa: E402
import relink  # noqa: E402
from layoututil import lib_import_symbols  # noqa: E402


def base_relocs(pe):
    base = pe.OPTIONAL_HEADER.ImageBase
    out = []
    for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
        for e in blk.entries:
            if e.type == 3:
                out.append(base + e.rva)
    return sorted(out)


def import_slots(pe, libs):
    """{iat slot va: (data symbol __imp_X, code symbol X or None)}"""
    syms = lib_import_symbols(libs)
    out = {}
    missing = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        dll = d.dll.decode('latin1').upper()
        for i in d.imports:
            name = '#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
            hit = syms.get((dll, name))
            if hit is None:
                missing.append('%s!%s' % (dll, name))
                continue
            sym, is_code = hit
            out[i.address] = ('__imp_' + sym, sym if is_code else None)
    if missing:
        raise KeyError('imports not found in libraries: %s' % ', '.join(missing))
    return out


def thunks(pe, lo, hi, slots):
    """{thunk va: code symbol} for the `jmp [IAT]` thunks in [lo, hi)."""
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    out = {}
    a = lo
    while a + 6 <= hi:
        o = a - base
        if img[o] == 0xFF and img[o + 1] == 0x25:
            slot = struct.unpack_from('<I', img, o + 2)[0]
            if slot in slots and slots[slot][1]:
                out[a] = slots[slot][1]
            a += 6
        else:
            a += 1
    return out


class ActBlob(relink.Blob):
    """The plugin's own bytes as one blob, with recovered relocations (see the module doc)."""

    def __init__(self, image, name, sections, code_ranges, libs, crt_names, exports=True, comp_id=(96, 3077),
                 thunk_range=None, ref_order=None, extra_refs=(), phantoms=(), discarded_relocs=0, crt_order='statics', peers=(), defines=None, crt_start=None, feat=1):
        """sections: [(coff name, lo, hi, align)]; code_ranges: [(lo, hi)] disassembled for rel32
        references; libs: import library paths (symbol names of the imports); crt_names: {va: symbol}
        for CRT code/data the blob refers to; thunk_range: (lo, hi) of the import thunks;
        ref_order: optional list of symbols to reference first (import load order)."""
        relink.Blob.__init__(self, name, sections, comp_id=comp_id, feat=feat)   # feat None: no @feat.00 (pre-SafeSEH object)
        self.image, self.code_ranges, self.libs = image, code_ranges, libs
        self.crt_names, self.want_exports, self.thunk_range = dict(crt_names), exports, thunk_range
        self.ref_order = list(ref_order or [])
        self.extra_refs = list(extra_refs)
        # DIR32 relocations of COMDATs the original objects had and /OPT:REF discarded: link.exe
        # sizes .reloc (VirtualSize, hence the file size) from all of them
        self.discarded_relocs = discarded_relocs
        self.crt_order = crt_order
        self.phantom_imports = list(phantoms)   # __imp_ symbols referenced only by discardable stubs
        self.unresolved = []
        self.peers = list(peers)     # other blobs of the same image (cross references by name)
        self.extra_defs = {}         # symbols peers built earlier refer to
        self.defines = dict(defines or {})
        self.crt_start = crt_start           # first address of the CRT area (default: first CRT name)   # {va: name} public names the CRT needs (_DllMain@12)

    def peer_name(self, va):
        n = '$%s_%08x' % (self.name, va)
        self.extra_defs[n] = va
        return n

    def peer_of(self, va):
        for p in self.peers:
            if p.owns(va):
                return p
        return None

    def owns(self, va, allow_end=False):
        for s in self.sections:
            if s[1] <= va < s[2] or (allow_end and va == s[2]):
                return True
        return False

    def splice_tus(self, image_key, cpps):
        """Splice the sh3match MATCH functions of these TUs (their sh3match reports) in place of
        their blob bytes at the next build (see prepare)."""
        self.splice_cpps, self.splice_key = list(cpps), image_key

    def _make_splices(self, img, outdir):
        """Once per output dir: compile the TUs given to splice_tus and collect the sections of
        their sh3match MATCH functions (self.splices) and the rejected ones."""
        if getattr(self, '_splices_for', None) == outdir or not getattr(self, 'splice_cpps', None):
            return
        self._splices_for = outdir
        import es_splice   # shared helpers (report_functions, compile_obj); not modified here
        import hybrid
        self.splices, self.splice_rejected = [], []
        import splice_fresh   # missing/stale sh3match reports are regenerated first (re/progress is not in git)
        splice_fresh.ensure_sh3match(self.splice_key, self.splice_cpps)
        for cpp in self.splice_cpps:
            funcs = es_splice.report_functions(self.splice_key, cpp)
            if not funcs:
                continue
            obj = es_splice.compile_obj(cpp, outdir)
            got, rej = hybrid.matched_sections(img, obj, funcs, os.path.basename(cpp))
            self.splices += got
            self.splice_rejected += rej

    def build(self, img, outdir):
        self._make_splices(img, outdir)
        # every blob of the group first resolves its references (which names the symbols its
        # peers must define), then this one is written
        for b in [self] + self.peers:
            b.prepare(img, outdir)
        for n, va in self.extra_defs.items():
            self.symbols.setdefault(n, va)
        path = relink.Blob.build(self, img, outdir)
        if self.discarded_relocs:
            add_discarded_relocs(path, self.name, self.discarded_relocs)
        return path

    def prepare(self, img, outdir):
        """Recover the blob's relocations and symbols (once per output dir): import slots and
        thunks, base relocations, rel32 references out of the code ranges, CRT names, exports,
        spliced compiled functions, the .def file and the reference (pull) order with phantoms."""
        if getattr(self, '_prepared', None) == outdir:
            return
        self._prepared = outdir
        pe = pefile.PE(self.image)
        base = pe.OPTIONAL_HEADER.ImageBase
        mem = pe.get_memory_mapped_image()
        libs = [l.build(img, outdir) if hasattr(l, 'build') else l for l in self.libs]
        slots = import_slots(pe, libs)
        # import thunks anywhere outside the blob (the run after the own code, and the CRT's)
        tsec = [x for x in pe.sections if x.Name.startswith(b'.text')][0]
        th = thunks(pe, base + tsec.VirtualAddress, base + tsec.VirtualAddress + tsec.Misc_VirtualSize, slots)
        th = dict((a, n) for a, n in th.items() if not self.owns(a))
        symbols, relocs = {}, []
        local = {}

        def local_sym(va):
            n = local.get(va)
            if n is None:
                n = local[va] = '$%s_%08x' % (self.name, va)
                symbols[n] = va
            return n

        # exports
        self.export_names = []
        if self.want_exports and hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
            for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
                va = base + e.address
                n = e.name.decode('latin1')
                symbols[n] = va
                local.setdefault(va, n)
                self.export_names.append(n)
        # base relocations
        for site in base_relocs(pe):
            if not self.owns(site) or not self.owns(site + 3):
                continue
            t = struct.unpack_from('<I', mem, site - base)[0]
            if t in slots:
                relocs.append((site, slots[t][0], coff.IMAGE_REL_I386_DIR32, t))
            elif t in th:
                relocs.append((site, th[t], coff.IMAGE_REL_I386_DIR32, t))
            elif self.owns(t, allow_end=True):
                relocs.append((site, local_sym(t), coff.IMAGE_REL_I386_DIR32, t))
            elif t in self.crt_names:
                relocs.append((site, self.crt_names[t], coff.IMAGE_REL_I386_DIR32, t))
            elif self.peer_of(t):
                relocs.append((site, self.peer_of(t).peer_name(t), coff.IMAGE_REL_I386_DIR32, t))
            else:
                self.unresolved.append(('dir32', site, t))
        # rel32 references leaving the blob
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for lo, hi in self.code_ranges:
            code = bytes(mem[lo - base:hi - base])
            for ins in md.disasm(code, lo):
                b = ins.bytes
                if b[0] in (0xE8, 0xE9) and len(b) == 5:
                    fld = ins.address + 1
                elif b[0] == 0x0F and 0x80 <= b[1] <= 0x8F and len(b) == 6:
                    fld = ins.address + 2
                else:
                    continue
                t = (ins.address + len(b) + struct.unpack_from('<i', b, fld - ins.address)[0]) & 0xFFFFFFFF
                if self.owns(t):
                    continue
                if t in th:
                    relocs.append((fld, th[t], coff.IMAGE_REL_I386_REL32, t))
                elif t in self.crt_names:
                    relocs.append((fld, self.crt_names[t], coff.IMAGE_REL_I386_REL32, t))
                elif self.peer_of(t):
                    relocs.append((fld, self.peer_of(t).peer_name(t), coff.IMAGE_REL_I386_REL32, t))
                else:
                    self.unresolved.append(('rel32', fld, t))
        # compiled functions (sh3match MATCH) in place of their bytes: their relocations come from
        # the compiled object, each bound by the target the original encodes (hybrid.reloc_targets)
        # to the symbol a blob reference to that target uses; the compiled addend stays in the
        # field (a field = target + addend, so the bytes are the original's)
        self.spliced = []
        for sp in getattr(self, 'splices', ()):
            if not (self.owns(sp.va) and self.owns(sp.end - 1)):
                continue
            import hybrid
            new, ok = [], True
            for r, ts, t in hybrid.reloc_targets(img, sp):
                site = sp.va + r.offset
                if t in slots:
                    n = slots[t][0]
                elif t in th:
                    n = th[t]
                elif self.owns(t, allow_end=True):
                    n = local_sym(t)
                elif t in self.crt_names:
                    n = self.crt_names[t]
                elif self.peer_of(t):
                    n = self.peer_of(t).peer_name(t)
                else:
                    ok = False
                    break
                new.append((site, n, r.type, t))
            if not ok:
                continue
            relocs = [x for x in relocs if not sp.va <= x[0] < sp.end] + new
            self.spliced.append(sp)
        if getattr(self, 'splices', None) is not None and getattr(self, 'splice_cpps', None):
            import json
            with open(os.path.join(outdir, self.name + '_splice.json'), 'w') as f:
                json.dump({'functions': len(self.spliced), 'bytes': sum(s.end - s.va for s in self.spliced),
                           'relocations': sum(len(s.sec.relocs) for s in self.spliced),
                           'not_bound': len(self.splices) - len(self.spliced),
                           'rejected': len(getattr(self, 'splice_rejected', ()))}, f)
        if self.unresolved:
            raise ValueError('%s: unresolved references: %s' % (self.name, ', '.join(
                '%s %#x->%#x' % u for u in self.unresolved[:20])))
        for n, va in self.extra_defs.items():
            symbols.setdefault(n, va)
        for va, n in self.defines.items():
            symbols[n] = va
        self.symbols, self.relocs = symbols, relocs
        # module name of the export directory (CameraBehavior.act's says "CameraManager.act")
        self.def_path = None
        if self.export_names:
            ed = pe.DIRECTORY_ENTRY_EXPORT
            modname = pe.get_string_at_rva(ed.struct.Name).decode('latin1')
            self.def_path = os.path.join(outdir, self.name + '.def')
            with open(self.def_path, 'w') as f:
                f.write('LIBRARY "%s"\nEXPORTS\n' % modname)
                for n in self.export_names:
                    f.write('    %s\n' % n)
        # reference order: the undefined externals enter the symbol table in this order, which
        # is link.exe's pull order (link710-search-order.md); ref_order lists (dll, name) pairs
        # (tools/iatfit.py --hint-name) or plain symbols
        used = set(r[1] for r in relocs)
        bykey = {}
        for d in pe.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                if i.address in slots:
                    nm = '#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
                    bykey[(d.dll.decode('latin1').upper(), nm)] = slots[i.address]
        # compiled float code references __fltused (pulls the CRT's fltused member)
        # CRT static members first, in address order; imported CRT functions (thunks) follow the
        # import pull order below
        imported_code = set(c for d, c in slots.values() if c)
        if self.crt_order == 'address':
            # msvcrt.lib members in their original address order: the static functions and the
            # MSVCR71 thunks placed among them (all at or after the first CRT function)
            crt0 = self.crt_start or (min(self.crt_names) if self.crt_names else 0)
            code = dict(self.crt_names)
            code.update((a, n) for a, n in th.items() if a >= crt0)
            refs = list(self.extra_refs) + [n for va, n in sorted(code.items()) if n in used]
        else:
            refs = list(self.extra_refs) + [n for va, n in sorted(self.crt_names.items())
                                            if n in used and n not in imported_code]
        for r in self.ref_order:
            if isinstance(r, (list, tuple)):
                data, code = bykey[(r[0].upper(), r[1])]
                r = data if data in used or code not in used else code
            if r not in refs and r in used:
                refs.append(r)
        # phantoms: (symbol, (dll, name) of the import they follow in the load order) or symbol
        # (then appended); the discardable stubs reuse these undefined symbols
        for ph in self.phantom_imports:
            if isinstance(ph, (list, tuple)):
                sym, (dll, name) = ph
                data, code = bykey[(dll.upper(), name)]
                anchor = data if data in refs else code
                refs.insert(refs.index(anchor) + 1, sym)
            else:
                refs.append(ph)
        self.refs = refs
        self.phantom_stubs = [ph[0] if isinstance(ph, (list, tuple)) else ph for ph in self.phantom_imports]


def add_discarded_relocs(path, name, n):
    """Append one unreferenced COMDAT with n DIR32 relocations (dropped by /OPT:REF)."""
    obj = coff.CoffObject.load(path)
    by_index = dict(obj.symbol_by_index)
    for sec in obj.sections:
        for r in sec.relocs:
            r.symidx = by_index[r.symidx]
    sec = obj.add_section(coff.Section('.text', relink.SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT | coff.align_flag(4),
                                       bytes(4 * n)))
    obj.add_section_symbol(sec, comdat_sel=2)
    sym = obj.add_symbol('$discarded_%s' % name, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
    for k in range(n):
        sec.relocs.append(coff.Reloc(4 * k, sym, coff.IMAGE_REL_I386_DIR32))
    obj.assign_indices()
    obj.save(path)


def transplant_dos_header(data, orig):
    """Give the relinked image the original's DOS stub and Rich header (a blob relink has
    other objects than the original link) and move the PE header and section table to the
    original e_lfanew.  Nothing else in the headers refers to their offset."""
    data = bytearray(data)
    lf = struct.unpack_from('<I', data, 0x3c)[0]
    olf = struct.unpack_from('<I', orig, 0x3c)[0]
    nsec = struct.unpack_from('<H', data, lf + 6)[0]
    end = lf + 24 + struct.unpack_from('<H', data, lf + 20)[0] + 40 * nsec
    pe_hdr = bytes(data[lf:end])
    first_raw = min(struct.unpack_from('<I', data, lf + 24 + struct.unpack_from('<H', data, lf + 20)[0] + 40 * i + 20)[0]
                    for i in range(nsec))
    out = bytearray(orig[:olf]) + pe_hdr
    out += bytes(first_raw - len(out))
    out[0x3c:0x40] = struct.pack('<I', olf)
    return bytes(out) + bytes(data[first_raw:])


class HintImpLib(relink.Lib):
    """An import library generated from the DLL (tools/mkimplib.py) with the hints of `image`;
    built once per output directory."""

    def __init__(self, dll, name, image):
        self.dll, self.name, self.image = dll, name, image
        relink.Lib.__init__(self, None)

    def build(self, img, outdir):
        import mkimplib
        out = os.path.join(outdir, os.path.splitext(self.name)[0] + '.lib')
        if not os.path.exists(out):
            _, patched, wanted = mkimplib.build(self.dll, out, (self.image,), self.name)
            if patched != wanted:
                raise SystemExit('%s: %d/%d hints' % (out, patched, wanted))
        return out


class BlobFlags(list):
    """LINK_FLAGS of a blob layout: the common flags plus the .def the blob writes (export
    names and module name, known only after the blob is built)."""

    def __init__(self, blob, extra=()):
        list.__init__(self)
        self.blob, self.extra = blob, list(extra)

    def __iter__(self):
        base = ['/nologo', '/DLL', '/SUBSYSTEM:WINDOWS', '/MACHINE:X86', '/INCREMENTAL:NO', '/NODEFAULTLIB',
                '/OPT:REF', '/BASE:0x10000000'] + self.extra
        return iter(base + (['/DEF:' + self.blob.def_path] if getattr(self.blob, 'def_path', None) else []))


def make_post(image):
    """POST for a blob layout: the original's timestamps (file header, export directory), DOS
    stub and Rich header (transplant_dos_header)."""
    orig = open(image, 'rb').read()
    olf = struct.unpack_from('<I', orig, 0x3c)[0]
    ts = struct.unpack_from('<I', orig, olf + 8)[0]

    def post(data):
        # relinked image bytes -> same with the original timestamps, DOS stub and Rich header
        data = bytearray(data)
        lf = struct.unpack_from('<I', data, 0x3c)[0]
        struct.pack_into('<I', data, lf + 8, ts)
        nsec = struct.unpack_from('<H', data, lf + 6)[0]
        opt = lf + 24
        exp_rva, exp_size = struct.unpack_from('<II', data, opt + 96)
        secs = opt + struct.unpack_from('<H', data, lf + 20)[0]
        if exp_size:
            for i in range(nsec):
                vs, va, _, raw = struct.unpack_from('<IIII', data, secs + 40 * i + 8)
                if va <= exp_rva < va + vs:
                    struct.pack_into('<I', data, raw + exp_rva - va + 4, ts)
        return transplant_dos_header(bytes(data), orig)
    return post


class BlobLib(relink.Lib):
    """A blob archived as the only member of a static library, so that link.exe loads it while
    searching libraries (e.g. the VC6-built Vorbis/Ogg code of Sound.act, which the original
    linked from .lib files: its code follows the import thunks of the first search round)."""

    def __init__(self, blob):
        self.blob = blob
        relink.Lib.__init__(self, None)

    def build(self, img, outdir):
        import subprocess
        obj = self.blob.build(img, outdir)
        out = os.path.join(outdir, self.blob.name + '.lib')
        vc = os.environ.get('SH3_VC71', r'E:\tools\vc71')
        env = dict(os.environ, PATH=os.path.join(vc, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        p = subprocess.run([os.path.join(vc, 'bin', 'link.exe'), '/lib', '/nologo', '/out:' + out, obj],
                           capture_output=True, text=True, env=env)
        if p.returncode:
            raise SystemExit(p.stdout + p.stderr)
        return out
