"""Relink an original image from "blob" objects (verbatim original bytes) plus
real libraries, using link.exe 7.10, and compare the result with the original.

This is the byte-identity harness: every reconstructed translation unit
replaces part of a blob, and the relinked image must stay identical.

A layout module (see layouts/sh3exe.py) provides:
    IMAGE         original image path
    PIECES        ordered link inputs: Blob(...) / Lib(path) / Obj(path)
    LINK_FLAGS    extra link.exe flags
    POST          optional callable(bytes) -> bytes applied after linking
                  (header fields link 7.10 cannot set: the timestamp, and for
                  sh3.exe the Rich header, see docs/sh3exe-link.md)
    REFERENCE     optional image to compare against (default IMAGE)

Pipeline role: core of the relinking stage (every re/layouts/*.py and the
re/tests/test_relink_*.py tests go through it).

Usage: relink.py <layout.py> [--out DIR]
    --out   output directory (default E:\\SH3\\build\\relink\\<layout name>)

Writes the piece objects (<piece>.obj), link.rsp, link.log (/VERBOSE output),
the relinked image and its .map into the output directory, and prints the
link errors/warnings and a per-section byte diff.  Exit status: 0 identical,
2 differing bytes, else link.exe's error code.

Toolchain: link.exe from toolpaths.VC71 (env SH3_VC71 / SH3_TOOLS); PATH is
extended with its bin directory and LIB is cleared for the link.
"""
import argparse
import importlib.util
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
import cltmp  # noqa: E402
import coff  # noqa: E402
from coff import CoffObject, Section  # noqa: E402
from image import Image  # noqa: E402

import toolpaths  # noqa: E402

VC = toolpaths.VC71          # SH3_VC71, else SH3_TOOLS\vc71 (default E:\tools\vc71)

SECTION_FLAGS = {
    'code': coff.SCN_CNT_CODE | coff.SCN_MEM_EXECUTE | coff.SCN_MEM_READ,
    'rdata': coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_READ,
    'data': coff.SCN_CNT_INITIALIZED_DATA | coff.SCN_MEM_READ | coff.SCN_MEM_WRITE,
    'bss': coff.SCN_CNT_UNINITIALIZED_DATA | coff.SCN_MEM_READ | coff.SCN_MEM_WRITE,
}


def kind_of(name):
    if name.startswith('.text'):
        return 'code'
    if name.startswith('.bss'):
        return 'bss'
    if name.startswith(('.data', '.CRT')):
        return 'data'
    return 'rdata'


class Blob:
    """Verbatim original bytes, contributed to the given COFF sections.

    sections: list of (coff_section_name, start_va, end_va[, align])
    symbols:  {name: va} public symbols defined inside the blob
    refs:     undefined external symbols the blob must pull in (imports, CRT)
    comp_id:  (prod, build) recorded for the Rich header
    """

    def __init__(self, name, sections, symbols=None, refs=(), comp_id=(96, 3077), feat=1, relocs=(), sxdata=()):
        """relocs: [(site_va, symbol, type, target_va)] -- the field at site_va is
        rewritten to the addend that makes the linker reproduce the original bytes
        when `symbol` resolves to target_va.
        sxdata: addresses of SafeSEH handlers registered by this piece."""
        self.name, self.sections, self.symbols, self.refs = name, sections, dict(symbols or {}), list(refs)
        self.comp_id, self.feat = comp_id, feat
        self.relocs = list(relocs)
        self.sxdata = list(sxdata)
        self.phantom_stubs = []   # import symbols referenced only by discardable stubs

    def build(self, img, outdir):
        """Write <outdir>/<name>.obj: one COFF section per (name, start, end) spec
        filled with the original bytes, the public symbols, the undefined refs, the
        relocations (fields rewritten to addends), phantom stubs, .sxdata and the
        @comp.id / @feat.00 symbols.  Returns the object path."""
        obj = CoffObject()
        secs = []
        for spec in self.sections:
            name, start, end = spec[:3]
            align = spec[3] if len(spec) > 3 else 1
            k = kind_of(name)
            chars = SECTION_FLAGS[k] | coff.align_flag(align)
            if k == 'bss':
                sec = Section(name, chars, b'', end - start)
            else:
                sec = Section(name, chars, img.read(start, end - start))
            obj.add_section(sec)
            secs.append((sec, start, end))
        for sec, start, end in secs:
            obj.add_section_symbol(sec)
        for sym, va in sorted(self.symbols.items(), key=lambda kv: kv[1]):
            for sec, start, end in secs:
                if start <= va < end or (va == end and sec is secs[-1][0]):
                    obj.add_symbol(sym, va - start, sec.index, coff.SYM_CLASS_EXTERNAL,
                                   0x20 if kind_of(sec.name) == 'code' else 0)
                    break
            else:
                raise ValueError('%s: symbol %s @%#x outside blob' % (self.name, sym, va))
        undef = {}
        for sym in self.refs:
            undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        for site, sym, rtype, target in self.relocs:
            for sec, start, end in secs:
                if start <= site and site + 4 <= end and kind_of(sec.name) != 'bss':
                    break
            else:
                raise ValueError('%s: reloc site %#x outside blob' % (self.name, site))
            if sym not in undef:
                undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            off = site - start
            field = struct.unpack_from('<I', sec.data, off)[0]
            if rtype == coff.IMAGE_REL_I386_DIR32:
                addend = (field - target) & 0xFFFFFFFF
            elif rtype == coff.IMAGE_REL_I386_REL32:
                addend = (field - (target - (site + 4))) & 0xFFFFFFFF
            else:
                raise ValueError('unsupported reloc type %#x' % rtype)
            struct.pack_into('<I', sec.data, off, addend)
            # symidx holds the Symbol; CoffObject.serialize resolves it to its index
            sec.relocs.append(coff.Reloc(off, undef[sym], rtype))
        add_phantom_stubs(obj, self.name, self.phantom_stubs, undef)
        if self.sxdata:
            handlers = []
            for va in self.sxdata:
                for sec, start, end in secs:
                    if start <= va < end and kind_of(sec.name) == 'code':
                        handlers.append(obj.add_symbol('$sx_%06x' % va, va - start, sec.index,
                                                       coff.SYM_CLASS_STATIC, 0x20))
                        break
                else:
                    raise ValueError('%s: SafeSEH handler %#x outside its code' % (self.name, va))
            sx = obj.add_section(Section('.sxdata', coff.SCN_LNK_INFO | coff.align_flag(4), b''))
            sx.sxdata_symbols = handlers
        coff.comp_id_symbol(obj, *self.comp_id)
        if self.feat is not None:
            coff.feat_symbol(obj, self.feat)
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


DATA_STUBS = set()   # imports whose phantom stub is a data COMDAT (add_phantom_stubs)


def add_phantom_stubs(obj, piece, imports, undef):
    """Discardable stubs: one unreferenced COMDAT `jmp [__imp_X]` per import.  link.exe
    loads the import member while searching (Rich Import0, and its place in the IAT
    qsort) and /OPT:REF then drops the stub and the import -- what the original's
    discarded COMDATs did (docs/sh3exe-link.md, tests/test_comdat_imports.py).
    undef: {symbol name: Symbol} of the object's undefined externals (extended here).
    An import in DATA_STUBS gets a read-only data COMDAT (`dd __imp_X`) instead: the same
    import load and DIR32 count, but no node in link's code /OPT:ICF array (FITTED
    measurement variant of the sh3exe layout, SH3_PHANTOM_FIT=1)."""
    for k, sym in enumerate(imports):
        if sym in DATA_STUBS:
            sec = obj.add_section(Section('.rdata', SECTION_FLAGS['rdata'] | coff.SCN_LNK_COMDAT | coff.align_flag(4),
                                          bytes(4)))
            obj.add_section_symbol(sec, comdat_sel=2)
            obj.add_symbol('$phantom_%s_%d' % (piece.replace('.', '_'), k), 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0)
            if sym not in undef:
                undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
            sec.relocs.append(coff.Reloc(0, undef[sym], coff.IMAGE_REL_I386_DIR32))
            continue
        sec = obj.add_section(Section('.text', SECTION_FLAGS['code'] | coff.SCN_LNK_COMDAT | coff.align_flag(1),
                                      bytes([0xFF, 0x25, 0, 0, 0, 0])))
        obj.add_section_symbol(sec, comdat_sel=2)
        obj.add_symbol('$phantom_%s_%d' % (piece.replace('.', '_'), k), 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        if sym not in undef:
            undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        sec.relocs.append(coff.Reloc(2, undef[sym], coff.IMAGE_REL_I386_DIR32))


class Lib:
    """A library (or any ready-made link input) passed to link.exe unchanged."""

    def __init__(self, path):
        self.path = path

    def build(self, img, outdir):
        return self.path


class Obj(Lib):
    """A compiled object passed to link.exe unchanged."""
    pass


class FullObj(Obj):
    """A compiled object linked as-is, plus discardable phantom stubs
    (add_phantom_stubs).  stubs: [(import symbol, anchor symbol or None)].  The
    phantom's undefined symbol goes right after its anchor in the symbol table, since
    link.exe inserts an object's externals in symbol-table order and that order is
    the import load order (docs/sh3exe-link.md)."""

    def __init__(self, path, name, stubs):
        Lib.__init__(self, path)
        self.name, self.stubs = name, list(stubs)
        # undefined references appended at the END of the symbol table (inserted last):
        # e.g. the sh3exe layout's chain reference to the next library member
        self.extra_refs = []
        # [(import symbol, anchor symbol or None)]: plain undefined references (no stub, no node in the
        # ICF array) inserted right after the anchor (None: before the object's first undefined
        # external), in list order -- what a blob's `refs` give: the import is loaded at that point
        # of the object's symbol-table insertion (the sh3exe layout's EARLY_REFS of a full member)
        self.early_refs = []
        # [(alias name, symbol the object defines)]: weak externals with the ALIAS search (what cl writes for
        # `??_E` -> `??_G`), appended at the END of the symbol table.  The sh3exe layout's FULL_HOME_ALIASES:
        # a name of the original's fold group whose surviving copy lies inside this member (fableL19)
        self.aliases = []

    def build(self, img, outdir):
        """Return the object path unchanged, or (when stubs / extra refs / early refs /
        aliases are set) a rewritten copy <outdir>/<name>.obj with the undefined
        symbols inserted at their anchors."""
        if not self.stubs and not self.extra_refs and not self.early_refs and not self.aliases:
            return self.path
        obj = coff.CoffObject.load(self.path)
        by_index = dict(obj.symbol_by_index)
        # relocations, .sxdata and weak-external tags hold raw symbol indices; turn
        # them into Symbol references before the table is reordered
        for sec in obj.sections:
            for r in sec.relocs:
                r.symidx = by_index[r.symidx]
            if sec.name == '.sxdata':
                sec.sxdata_symbols = [by_index[struct.unpack_from('<I', sec.data, k)[0]]
                                      for k in range(0, len(sec.data), 4)]
        weak = []
        for s in obj.symbols:
            if s.sclass == 105 and s.aux:          # IMAGE_SYM_CLASS_WEAK_EXTERNAL
                weak.append((s, by_index[struct.unpack_from('<I', s.aux, 0)[0]]))
        undef = {s.name: s for s in obj.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL}
        prev = None
        for sym, anchor in self.early_refs:
            if sym in undef:
                continue
            new = coff.Symbol(sym, 0, 0, 0, coff.SYM_CLASS_EXTERNAL)
            at = undef.get(anchor) if anchor else prev
            if anchor and at is None:
                raise ValueError('%s: early reference %s anchor %s is not referenced' % (self.name, sym, anchor))
            if at is None:
                first = next(s for s in obj.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL)
                obj.symbols.insert(obj.symbols.index(first), new)
            else:
                obj.symbols.insert(obj.symbols.index(at) + 1, new)
            undef[sym] = prev = new
        for k, (sym, anchor) in enumerate(self.stubs):
            if sym in undef:
                continue
            new = coff.Symbol(sym, 0, 0, 0, coff.SYM_CLASS_EXTERNAL)
            at = undef.get(anchor)
            if at is None:
                raise ValueError('%s: phantom %s anchor %s is not referenced' % (self.name, sym, anchor))
            obj.symbols.insert(obj.symbols.index(at) + 1, new)
            undef[sym] = new
        add_phantom_stubs(obj, self.name, [s for s, a in self.stubs], undef)
        for sym in self.extra_refs:
            if sym not in undef:
                undef[sym] = obj.add_symbol(sym, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        defined = {s.name: s for s in obj.symbols if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL}
        for alias, target in self.aliases:
            if alias in defined or alias in undef or target not in defined:
                continue
            weak.append((obj.add_symbol(alias, 0, 0, 105, 0, struct.pack('<II', 0, 3) + bytes(10)), defined[target]))
        obj.assign_indices()
        for s, tag in weak:
            s.aux = struct.pack('<I', tag.index) + s.aux[4:]
        path = os.path.join(outdir, self.name + '.obj')
        obj.save(path)
        return path


def load_layout(path):
    """Import a layout module from its file path."""
    spec = importlib.util.spec_from_file_location('layout', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def run_link(inputs, out_exe, flags, cwd):
    """Run link.exe 7.10 through a response file in cwd (writes out_exe and its .map).
    Returns (exit code, stdout + stderr)."""
    rsp = os.path.join(cwd, 'link.rsp')
    with open(rsp, 'w') as f:
        for x in flags + ['/OUT:' + out_exe, '/MAP:' + os.path.splitext(out_exe)[0] + '.map'] + inputs:
            f.write('"%s"\n' % x if ' ' in x else x + '\n')   # also /OUT:, /MAP:, /IMPLIB:, /DEF: (a clone or -Out path with a space)
    env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''), LIB='')
    args = [os.path.join(VC, 'bin', 'link.exe'), '@' + rsp]
    if any(f.upper().startswith('/LTCG') for f in flags):
        # /LTCG: c2 runs inside link.exe with its TMP -> the fixed-length one (cltmp.py)
        p = cltmp.run(args, env=env, tag='link', capture_output=True, text=True, cwd=cwd)
    else:
        p = subprocess.run(args, capture_output=True, text=True, env=env, cwd=cwd)
    return p.returncode, p.stdout + p.stderr


def compare(orig_path, new_path, out=None, limit=12):
    """Report differences by section; returns number of differing bytes."""
    out = out or sys.stdout
    a = open(orig_path, 'rb').read()
    b = open(new_path, 'rb').read()
    img = Image(orig_path)
    if len(a) != len(b):
        out.write('size differs: original %d, relinked %d\n' % (len(a), len(b)))
    n = min(len(a), len(b))
    diffs = [i for i in range(n) if a[i] != b[i]]
    total = len(diffs) + abs(len(a) - len(b))
    out.write('%d differing bytes\n' % total)

    def where(off):
        for name, va, vs, raw, rs in img.sections:
            if raw <= off < raw + rs:
                return '%s+%#x (va %#x)' % (name, off - raw, va + off - raw)
        return 'headers+%#x' % off

    runs = []
    for i in diffs:
        if runs and i <= runs[-1][1] + 16:
            runs[-1][1] = i
        else:
            runs.append([i, i])
    for s, e in runs[:limit]:
        out.write('  %-34s len %-6d orig %s\n  %-34s            new  %s\n' % (
            where(s), e - s + 1, a[s:min(e + 1, s + 24)].hex(), '', b[s:min(e + 1, s + 24)].hex()))
    if len(runs) > limit:
        out.write('  ... %d more runs\n' % (len(runs) - limit))
    return total


def main(argv):
    """Build every piece, link, apply POST, compare with REFERENCE (see module doc)."""
    ap = argparse.ArgumentParser()
    ap.add_argument('layout')
    ap.add_argument('--out', default=None)
    a = ap.parse_args(argv)
    lay = load_layout(a.layout)
    outdir = a.out or os.path.join(r'E:\SH3\build', 'relink', os.path.splitext(os.path.basename(a.layout))[0])
    os.makedirs(outdir, exist_ok=True)
    img = Image(lay.IMAGE)
    inputs = [p.build(img, outdir) for p in lay.PIECES]
    out_exe = os.path.join(outdir, os.path.basename(lay.IMAGE))
    rc, log = run_link(inputs, out_exe, list(lay.LINK_FLAGS) + ['/VERBOSE'], outdir)
    with open(os.path.join(outdir, 'link.log'), 'w', encoding='latin1', errors='replace') as f:
        f.write(log)
    for line in log.splitlines():
        if ' error ' in line or ' warning ' in line or 'fatal' in line:
            print(line)
    if rc:
        return rc
    post = getattr(lay, 'POST', None)
    if post:
        data = post(open(out_exe, 'rb').read())
        with open(out_exe, 'wb') as f:
            f.write(data)
    reference = getattr(lay, 'REFERENCE', lay.IMAGE)
    return 0 if compare(reference, out_exe) == 0 else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
