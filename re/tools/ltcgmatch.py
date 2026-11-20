r"""LTCG function matcher: compile TUs with /GL, link them /LTCG into a scratch DLL, and verify
the annotated functions against the original image (see docs/ltcg.md).

Usage: ltcgmatch.py <TU.cpp> [<TU2.cpp> ...] [--show] [--order] [--keep] [--report-only A.cpp]

  * Every TU is compiled with its project's build.json (same call as sh3match.py) plus /GL.
    All TUs given are linked together, so cross-TU inlining between them happens as in the
    original link.  Every TU given is reported unless --report-only narrows it.
  * The link is `/DLL /LTCG /OPT:REF /MAP /BASE:0x10000000 /NOENTRY` against the VC7.1 CRT import
    library and the Platform SDK libraries.  Symbols that stay unresolved (other Kernel TUs,
    d3d9, ...) are defined by a generated stub object (plain COFF, never inlined) and the link is
    repeated.
  * Annotations: `// FUNCTION: KERNEL 0x...` / `// STUB: KERNEL 0x...` (any tag, as in sh3match).
    Each annotation is bound to the generated function (map symbol of that TU's object) whose
    bytes fit best, ties broken by source-line distance, as in sh3match.
  * Verification of a bound function:
      - bytes identical outside relocated fields; the relocated fields are the DIR32 entries of
        the scratch DLL's .reloc and the rel32 operands of call/jmp/jcc that leave the function;
      - every relocated field resolves to the address the original encodes: the target symbol
        (from the map) is looked up as a function bound in this run, an import (IAT slot), an
        export of the original, or a function bound by an earlier report of another Kernel TU;
        other targets are inferred from the original and must be consistent across sites, and
        read-only data (string literals, __real@ constants, other .rdata) must have the same
        contents in both images;
      - the original function ends where the generated one ends (int3 padding, a known
        function start or the end of .text).
Results go to E:\SH3\re\progress\<image>\<tu>.ltcg.json (sh3match's <tu>.json is not touched).

Matching tool for the /GL images (Kernel.dll, SH3Sim.act); sh3match.py covers everything else.
  --order        print the generated .text order with the bindings
  --keep         keep the scratch build directory E:\SH3\build\ltcgmatch\<pid>
  --report-only  verify only these TUs (the others are linked for cross-TU inlining only)
Environment: SH3MATCH_PROGRESS (via sh3match.PROGRESS: where reports are read and written);
LTCGMATCH_DEBUG=1 prints the inferred targets seeded from exactly matching functions.
"""
import argparse
import glob
import json
import os
import re
import shutil
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cltmp  # noqa: E402
import sh3match  # noqa: E402
from cc import VC, PSDK  # noqa: E402
from coff import (CoffObject, Section, SCN_CNT_CODE, SCN_MEM_EXECUTE, SCN_MEM_READ, SCN_MEM_WRITE,  # noqa: E402
                  align_flag)
from image import Image  # noqa: E402
from symbols import imports_of, undecorate_import  # noqa: E402

VC7LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
LIBS = [os.path.join(VC7LIB, 'msvcrt.lib'), os.path.join(VC7LIB, 'oldnames.lib'),
        os.path.join(VC, 'lib', 'kernel32.lib')] + [
    os.path.join(PSDK, 'Lib', n) for n in ('User32.Lib', 'Gdi32.Lib', 'AdvAPI32.Lib', 'WSock32.Lib')]
BUILD = r'E:\SH3\build\ltcgmatch'
STALE_HOURS = 6     # pid work directories older than this are leftovers


def _sweep_stale():
    """Remove pid work directories older than STALE_HOURS, as tests/relinktmp.py does. A run that
    was killed, or whose files a lingering mspdbsrv.exe held at exit, leaves its directory."""
    import time
    cutoff = time.time() - STALE_HOURS * 3600
    try:
        names = os.listdir(BUILD)
    except OSError:
        return
    for name in names:
        p = os.path.join(BUILD, name)
        try:
            if name.isdigit() and os.path.isdir(p) and os.path.getmtime(p) < cutoff:
                shutil.rmtree(p, True)
        except OSError:
            pass

# the f and i flags are separate tokens: an object name starting with f/i must not lose its first letter
MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)
UNRESOLVED = re.compile(r'unresolved external symbol .*\((\S+)\)\s*(?:referenced in function .*)?$')
UNRESOLVED_C = re.compile(r'unresolved external symbol (\S+)(?: referenced in function .*)?$')


# --------------------------------------------------------------------------- build
def compile_gl(cpp, out_obj, defines=()):
    """`defines`: extra /D names (build_kernel.py's functional-build switches); ltcgmatch passes none."""
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg)
    cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' ' + cfg.get('ltcg_flags', '/GL')
    if defines:
        cfg['defines'] = list(cfg.get('defines') or []) + list(defines)
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    return proj_dir, cfg


STUB_SIZE = 0x1000


def stub_object(names, path):
    """A plain COFF object defining every name (STUB_SIZE bytes each, in one RWX section).  Being
    non-/GL code, LTCG can neither inline nor re-convention these definitions.  The slots are
    large because a stubbed name may be data: a field reference (font.textures[0]) must stay
    inside its own stub, or the matcher attributes it to the next stubbed name (Close3DEngine's
    sCamera::font field was read as _D3DXAssembleShader@28)."""
    obj = CoffObject()
    slot = b'\xc3' + b'\xcc' * (STUB_SIZE - 1)
    sec = obj.add_section(Section('.stub', SCN_CNT_CODE | SCN_MEM_EXECUTE | SCN_MEM_READ | SCN_MEM_WRITE |
                                  align_flag(16), slot))
    sec.data = bytearray(slot * max(1, len(names)))
    obj.add_section_symbol(sec)
    for i, n in enumerate(sorted(names)):
        obj.add_symbol(n, STUB_SIZE * i, sec.index, type_=0x20)
    obj.save(path)


def link(objs, out_dll, extra=(), libs=LIBS):
    """Link the /GL objects /LTCG into a scratch DLL, adding a stub object for every unresolved
    symbol and relinking (up to 4 rounds); returns the sorted stubbed names."""
    stubs = set()
    stub_path = os.path.join(os.path.dirname(out_dll), 'ltcg_stubs.obj')
    env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    for _ in range(4):
        args = [os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/DLL', '/LTCG', '/OPT:REF', '/NOENTRY',
                '/MAP:' + out_dll + '.map', '/OUT:' + out_dll, '/BASE:0x10000000', '/NODEFAULTLIB',
                '/MACHINE:X86', '/INCREMENTAL:NO'] + list(extra) + list(objs)
        if stubs:
            stub_object(stubs, stub_path)
            args.append(stub_path)
        # /LTCG: c2 runs inside link.exe with its TMP -> the fixed-length one (cltmp.py)
        r = cltmp.run(args + list(libs), env=env, tag='link', capture_output=True, text=True)
        new = set()
        for line in (r.stdout + r.stderr).splitlines():
            if 'LNK2001' in line or 'LNK2019' in line:
                m = UNRESOLVED.search(line) or UNRESOLVED_C.search(line)
                if m:
                    new.add(m.group(1))
        if r.returncode == 0:
            return sorted(stubs)
        if not new - stubs:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit('link failed')
        stubs |= new
    raise SystemExit('link failed: unresolved symbols keep appearing')


def read_map(path):
    """[(va, name, secnum, objname)] sorted by address."""
    out = []
    for line in open(path):
        m = MAPLINE.match(line)
        if m and int(m.group(1), 16) > 0:
            out.append((int(m.group(4), 16), m.group(3), int(m.group(1), 16), m.group(7)))
    out.sort(key=lambda t: (t[0], t[1]))
    return out


# --------------------------------------------------------------------------- scratch image
class Scratch:
    def __init__(self, dll):
        self.img = Image(dll)
        self.img.pe.close()     # Image keeps a mapping; reads use its raw copy (lets the dir be removed)
        self.map = read_map(dll + '.map')
        self.addrs = sorted({va for va, n, s, o in self.map})
        self.by_addr = {}
        for va, n, s, o in self.map:
            self.by_addr.setdefault(va, []).append((n, o))
        self.relocs = self._base_relocs()
        self.text = self.img.section('.text')

    def _base_relocs(self):
        import pefile
        pe = pefile.PE(self.img.path)
        out = set()
        for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    out.add(self.img.base + e.rva)
        pe.close()
        return out

    def symbol_at(self, va):
        """(name, delta) of the map symbol containing va (nearest at or below), or (None, 0)."""
        import bisect
        i = bisect.bisect_right(self.addrs, va) - 1
        if i < 0:
            return None, 0
        a = self.addrs[i]
        names = self.by_addr[a]
        # prefer a name that is not a linker/import artefact
        names = sorted(names, key=lambda t: (t[0].startswith('\x7f'), t[0]))
        return names[0][0], va - a

    def next_symbol(self, va):
        import bisect
        i = bisect.bisect_right(self.addrs, va)
        return self.addrs[i] if i < len(self.addrs) else None

    def functions(self, objname):
        """[(va, size, [names])] of code symbols defined by objname (case-insensitive)."""
        lo, vs = self.text[1], self.text[2]
        out = []
        for va in self.addrs:
            if not lo <= va < lo + vs:
                continue
            names = [n for n, o in self.by_addr[va] if o.lower() == objname.lower()]
            if not names:
                continue
            nxt = self.next_symbol(va) or lo + vs
            nxt = min(nxt, lo + vs)
            code = self.img.read(va, nxt - va)
            n = len(code)
            while n > 0 and code[n - 1] == 0xCC:
                n -= 1
            out.append((va, n, names))
        return out


def reloc_fields(scr, va, size):
    """{offset: kind} of the relocated 4-byte fields of a generated function: base-relocated
    DIR32 fields, and rel32 operands of call/jmp/jcc whose target lies outside the function."""
    import capstone
    out = {}
    for r in scr.relocs:
        if va <= r < va + size:
            out[r - va] = 'dir32'
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = scr.img.read(va, size)
    for ins in md.disasm(code, va):
        b = ins.bytes
        if b[0] in (0xE8, 0xE9) and len(b) == 5:
            off = ins.address - va + 1
        elif b[0] == 0x0F and 0x80 <= b[1] <= 0x8F and len(b) == 6:
            off = ins.address - va + 2
        else:
            continue
        # a "call" decoded inside data (a switch jump table: its entries are base-relocated
        # dwords whose bytes may contain 0xE8) is not code (sHashTable::Find's table at +0x90)
        if any(out.get(o) == 'dir32' for o in range(off - 3, off + 4)):
            continue
        tgt = ins.address + ins.size + struct.unpack_from('<i', b, len(b) - 4)[0]
        if not va <= tgt < va + size:
            out[off] = 'rel32'
    return out


# --------------------------------------------------------------------------- original-side knowledge
def exports_of(path):
    import pefile
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
    out = {}
    for s in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None).symbols if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else []:
        if s.name:
            out[s.name.decode('latin1')] = pe.OPTIONAL_HEADER.ImageBase + s.address
    return out


def prior_bindings(image_key, skip):
    """{symbol: address} from earlier reports (sh3match and ltcgmatch) of other TUs of the image."""
    out = {}
    for rep in glob.glob(os.path.join(sh3match.PROGRESS, image_key, '**', '*.json'), recursive=True):
        if os.path.normcase(rep) in skip:
            continue
        try:
            for fn in json.load(open(rep))['functions']:
                if fn.get('status') == 'MATCH' and fn.get('symbol'):
                    out.setdefault(fn['symbol'], int(fn['address'], 16))
        except (ValueError, KeyError, TypeError):
            pass
    return out


def name_pattern(sym):
    """Regex for the source definition of a decorated C++/C symbol (None if not recognised)."""
    m = re.match(r'\?\?([01])([A-Za-z_0-9]+)@', sym)
    if m:
        cls = re.escape(m.group(2))
        return re.compile(r'\b%s::%s%s\s*\(' % (cls, '~' if m.group(1) == '1' else '', cls))
    m = re.match(r'\?\?(_U|2|_V|3)@', sym)
    if m:
        op = {'_U': r'new\s*\[\]', '2': r'new', '_V': r'delete\s*\[\]', '3': r'delete'}[m.group(1)]
        return re.compile(r'\boperator\s+%s\s*\(' % op)
    m = re.match(r'\?([A-Za-z_0-9]+)@([A-Za-z_0-9]+)@@', sym)
    if m:
        return re.compile(r'\b%s::%s\s*\(' % (re.escape(m.group(2)), re.escape(m.group(1))))
    m = re.match(r'\?([A-Za-z_0-9]+)@@', sym) or re.match(r'_([A-Za-z_0-9]+)$', sym)
    if m:
        return re.compile(r'\b%s\s*\(' % re.escape(m.group(1)))
    return None


HINT = re.compile(r'0x[0-9a-fA-F]+\s+(~?[A-Za-z_]\w*)::(~?[A-Za-z_]\w*|`[a-z ]+\'|operator\s*=)(\s*\()?')


DHINT = re.compile(r'0x[0-9a-fA-F]+\s+(\?\S+)')


def hint_prefixes(annotation_line):
    """Decorated-name prefixes named by an annotation's trailing `Class::Member` hint (used for
    header-inline / compiler-generated members, which have no definition below the annotation).
    A trailing decorated-name prefix (`0x... ?GetType@?$TSimCreator@VsObjDestroyMsg@@`) names
    template members, which `Class::Member` cannot (added for SH3Sim; no Kernel TU uses it)."""
    m = DHINT.search(annotation_line)
    if m:
        return [m.group(1)]
    m = HINT.search(annotation_line)
    if not m:
        return []
    cls, mem = m.group(1), m.group(2)
    if mem == cls:
        return ['??0%s@@' % cls]
    if mem == '~' + cls:
        return ['??1%s@@' % cls]
    if mem.startswith('`vector deleting'):
        return ['??_E%s@@' % cls]
    if mem.startswith('`scalar deleting'):
        return ['??_G%s@@' % cls]
    if mem.startswith('`default constructor'):
        return ['??_F%s@@' % cls]
    if mem.startswith('operator'):
        return ['??4%s@@' % cls]
    return ['?%s@%s@@' % (mem, cls)]


def defined_after(src_lines, line, names, span=4):
    """True when one of names is defined within `span` lines after an annotation line, or is
    named by the annotation's `Class::Member` hint."""
    prefixes = hint_prefixes(src_lines[line - 1]) if 0 < line <= len(src_lines) else []
    if prefixes and any(n.startswith(p) for n in names for p in prefixes):
        return True
    text = '\n'.join(src_lines[line:line + span])
    for n in names:
        p = name_pattern(n)
        if p and p.search(text):
            return True
    return False


def data_size(scr, name, va):
    """Bytes of a read-only data symbol to compare."""
    m = re.match(r'__real@([48])', name)
    if m:
        return int(m.group(1))
    if re.match(r'__real@[0-9a-f]{8}(?:[0-9a-f]{8})?$', name):
        # other constants (e.g. __real@3f8ccccd): their own size, not the gap to the next symbol
        return (len(name) - 7) // 2
    if name.startswith('??_C@'):
        n = 4096
        while True:     # a literal near the end of a small scratch image (SH3Sim runs)
            try:
                raw = scr.img.read(va, n)
                break
            except ValueError:
                if n <= 16:
                    return 0
                n //= 2
        return raw.index(b'\0') + 1 if b'\0' in raw else 0
    nxt = scr.next_symbol(va)
    return min((nxt - va) if nxt else 16, 64)


# --------------------------------------------------------------------------- matching
class Result:
    def __init__(self, addr, name, gva, size):
        self.addr, self.name, self.gva, self.size = addr, name, gva, size
        self.byte_diffs = []
        self.reloc_errors = []
        self.inferred = {}
        self.ends_early = False

    @property
    def ok(self):
        return not self.byte_diffs and not self.reloc_errors and not self.ends_early


def similarity(gen, orig, fields):
    covered = set()
    for o in fields:
        covered.update(range(o, o + 4))
    n = len(gen)
    same = sum(1 for i in range(min(n, len(orig))) if i in covered or gen[i] == orig[i])
    return same / max(n, 1)


def verify(scr, img, gva, size, addr, name, known, inferred_global):
    """Check the generated function at scratch VA `gva` against the original at `addr`.

    Bytes outside relocated fields must be equal; each relocated field must resolve to the
    address the original encodes, through known(sym) or else inferred (and kept consistent in
    `inferred_global`); referenced read-only data and vftable slots are compared too."""
    res = Result(addr, name, gva, size)
    gen = scr.img.read(gva, size)
    orig = sh3match.read_upto(img, addr, size)
    fields = reloc_fields(scr, gva, size)
    covered = set()
    for o in fields:
        covered.update(range(o, o + 4))
    for i in range(size):
        if i not in covered and (i >= len(orig) or gen[i] != orig[i]):
            res.byte_diffs.append(i)
    for o, kind in sorted(fields.items()):
        if o + 4 > len(orig):
            res.reloc_errors.append((o, '?', 'past end', None))
            continue
        gfield = struct.unpack_from('<i', gen, o)[0]
        ofield = struct.unpack_from('<i', orig, o)[0]
        if kind == 'dir32':
            tg, to = gfield & 0xFFFFFFFF, ofield & 0xFFFFFFFF
        else:
            tg = (gva + o + 4 + gfield) & 0xFFFFFFFF
            to = (addr + o + 4 + ofield) & 0xFFFFFFFF
        if gva <= tg < gva + size:
            # into the function itself (switch jump tables)
            if addr + (tg - gva) != to:
                res.reloc_errors.append((o, '<self+%#x>' % (tg - gva), addr + (tg - gva), to))
            continue
        sym, delta = scr.symbol_at(tg)
        if sym is None:
            res.reloc_errors.append((o, '<%#x>' % tg, 'unknown target', to))
            continue
        label = sym + ('+%#x' % delta if delta else '')
        sec = scr.img.section_of(tg)
        unnamed_rdata = (delta and sec is not None and sec[0] == '.rdata' and sym.startswith('??_C@')
                         and delta >= data_size(scr, sym, tg - delta))
        if unnamed_rdata or (delta and sec is not None and sec[0] in ('.data', '.bss') and not sym.startswith('__imp_')):
            # LTCG maps omit many static data symbols: an offset into a named neighbour is
            # most likely an unnamed static; only consistency per scratch address is checked.
            # In .rdata this applies past the end of a string literal (a static const table
            # after it, e.g. OTLENG's Identity after "Incompatible 3D engine version": its
            # offset from the literal depends on alignment padding, not on the source)
            key = '<data %#x>' % tg
            prev = inferred_global.get(key)
            if prev is not None and prev != to:
                res.reloc_errors.append((o, label, prev, to))
                continue
            inferred_global[key] = to
            res.inferred[key] = to
            continue
        expect = known(sym)
        if expect is not None:
            if expect + delta != to:
                res.reloc_errors.append((o, label, expect + delta, to))
            elif sec is not None and sec[0] == '.rdata' and not sym.startswith(('__imp_', '??_7')):
                # known address: still compare the referenced constant (constcheck.py: a known
                # binding of the wrong __real@/literal must not pass on the address alone)
                n = data_size(scr, sym, tg - delta)
                try:
                    if n and scr.img.read(tg - delta, n) != img.read(to - delta, n):
                        res.reloc_errors.append((o, label + ' contents', to - delta, None))
                except ValueError:
                    pass
            continue
        base = (to - delta) & 0xFFFFFFFF
        prev = inferred_global.get(sym)
        if prev is not None and prev != base:
            res.reloc_errors.append((o, label, prev + delta, to))
            continue
        inferred_global[sym] = base
        res.inferred[sym] = base
        # read-only data: compare contents
        sec = scr.img.section_of(tg - delta)
        if sym.startswith('??_7') and sec is not None and sec[0] == '.rdata':
            # vftable: check every slot whose function is known on the original side
            n = data_size(scr, sym, tg - delta)
            for k in range(0, n - 3, 4):
                fs, fd = scr.symbol_at(scr.img.u32(tg - delta + k))
                exp = known(fs) if fs else None
                try:
                    got = img.u32(base + k)
                except ValueError:          # a misbound function inferred a bogus vftable address
                    got = None
                if exp is not None and exp + fd != got:
                    res.reloc_errors.append((o, '%s slot %d (%s)' % (sym, k // 4, fs), exp + fd, got))
        elif sec is not None and sec[0] == '.rdata' and not sym.startswith('__imp_'):
            n = data_size(scr, sym, tg - delta)
            try:
                a = scr.img.read(tg - delta, n)
                b = img.read(base, n)
            except ValueError:
                a, b = b'x', b'y'
            if a != b:
                res.reloc_errors.append((o, label + ' contents', base, None))
    return res


def show(scr, img, r):
    """Print a side-by-side disassembly (generated | original) of one result."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    gen = scr.img.read(r.gva, r.size)
    orig = sh3match.read_upto(img, r.addr, r.size + 16)
    left = ['%04x %-20s %s %s' % (i.address, i.bytes.hex(), i.mnemonic, i.op_str) for i in md.disasm(gen, 0)]
    right = ['%04x %-20s %s %s' % (i.address, i.bytes.hex(), i.mnemonic, i.op_str) for i in md.disasm(orig[:max(r.size, 1)], 0)]
    for k in range(max(len(left), len(right))):
        a = left[k] if k < len(left) else ''
        b = right[k] if k < len(right) else ''
        mark = '  ' if a.split(' ')[1:2] == b.split(' ')[1:2] else '!='
        print('    %-58s %s %s' % (a[:58], mark, b[:58]))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cpps', nargs='+')
    ap.add_argument('--show', action='store_true', help='side-by-side disassembly of non-matching functions')
    ap.add_argument('--order', action='store_true', help='print the generated .text order with bindings')
    ap.add_argument('--keep', action='store_true', help='keep the scratch build directory')
    ap.add_argument('--report-only', action='append', default=[], metavar='CPP',
                    help='verify only these TUs (the others are linked for cross-TU inlining only)')
    a = ap.parse_args(argv)
    cpps = [os.path.abspath(c) for c in a.cpps]
    # the E:\ubi_projects junction spelling of a TU (layouts/sh3sim.py) must give the same report
    # path as the E:\SH3\src one; relpath from SRC_ROOT would put it outside re/progress
    # (E:\SH3\ubi_projects\...)
    _src = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root')
    cpps = [os.path.join(_src, c[c.lower().index('silenthunter_root\\') + len('silenthunter_root\\'):])
            if 'silenthunter_root\\' in c.lower() and not c.lower().startswith(_src.lower()) else c
            for c in cpps]
    report_set = {os.path.normcase(os.path.abspath(c)) for c in a.report_only} or {os.path.normcase(c) for c in cpps}
    _sweep_stale()
    work = os.path.join(BUILD, str(os.getpid()))
    os.makedirs(work, exist_ok=True)
    if not a.keep:   # also on compile/link failure (SystemExit)
        import atexit
        atexit.register(shutil.rmtree, work, True)
    objs, image_key = [], None
    fixed_syms = {}
    for c in cpps:
        o = os.path.join(work, os.path.splitext(os.path.basename(c))[0] + '.obj')
        _, cfg = compile_gl(c, o)
        objs.append(o)
        image_key = image_key or cfg.get('image')
        # addresses of external symbols the image takes from a static library (build.json
        # "known_symbols", e.g. Kernel's d3dx9.lib entry points located by tools/libsyms.py):
        # authoritative, never inferred from relocations
        for k, v in (cfg.get('known_symbols') or {}).items():
            fixed_syms[k] = int(v, 16)
    dll = os.path.join(work, 'ltcg.dll')
    stubs = link(objs, dll)
    scr = Scratch(dll)
    img = Image(sh3match.IMAGES[image_key])
    exports = exports_of(sh3match.IMAGES[image_key])
    iat = imports_of(sh3match.IMAGES[image_key])
    tu_paths = {}
    for c in cpps:
        tu = os.path.relpath(c, os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        tu_paths[c] = (tu, os.path.join(sh3match.PROGRESS, image_key, os.path.dirname(tu),
                                        os.path.splitext(os.path.basename(tu))[0] + '.ltcg.json'))
    prior = prior_bindings(image_key, {os.path.normcase(p) for t, p in tu_paths.values()} |
                           {os.path.normcase(p[:-len('.ltcg.json')] + '.json') for t, p in tu_paths.values()})
    starts = sh3match.known_function_starts(image_key, img)

    # ---- bind annotations to generated functions, per TU
    bound = {}       # symbol -> original address (all TUs of this run)
    plans = []
    for c, o in zip(cpps, objs):
        annots = sh3match.annotations(c)
        funcs = scr.functions(os.path.basename(o))
        src_lines = open(c, encoding='latin1').read().splitlines()
        lines = sh3match.function_lines(c, None, [(n, None) for va, sz, names in funcs for n in names])
        pairs = []
        for ai, (kind, addr, line) in enumerate(annots):
            for fi, (gva, size, names) in enumerate(funcs):
                gen = scr.img.read(gva, size)
                orig = sh3match.read_upto(img, addr, size)
                score = similarity(gen, orig, reloc_fields(scr, gva, size))
                fl = min([lines[n] for n in names if n in lines] or [None], key=lambda x: (x is None, x))
                dist = (fl - line) if fl is not None and fl >= line else 10 ** 6
                # the function defined right below the annotation wins over byte similarity
                # (header-inline copies and ICF aliases of other functions are candidates too)
                named = defined_after(src_lines, line, names)
                phase = (0 if score == 1.0 else 1) if named else (2 if score == 1.0 else 3)
                pairs.append((phase, -score, dist, ai, fi))
        pairs.sort()
        ta, tf = {}, set()
        for p in pairs:
            if p[3] in ta or p[4] in tf:
                continue
            ta[p[3]] = (p[4], -p[1])
            tf.add(p[4])
        plans.append((c, annots, funcs, ta, src_lines))
        for ai, (fi, score) in ta.items():
            for n in funcs[fi][2]:
                bound.setdefault(n, annots[ai][1])
    # ICF aliases: report the name defined below the annotation

    def known(sym):
        # authoritative address of a symbol, or None (then verify() infers it): build.json
        # known_symbols, this run's bindings, imports, exports, earlier reports of other TUs
        if sym in fixed_syms:
            return fixed_syms[sym]
        # dynamic initializers / atexit thunks (_$E<n>) are object-local names: every TU has its
        # own _$E5, so a binding by name would point a reference at another object's initializer
        # (SH3Sim: Hydro's atexit thunk _$E5 vs Extensible's initializer _$E5, 2026-11-04); infer them
        if sh3match.DYN_INIT.match(sym):
            return None
        if sym in bound:
            return bound[sym]
        if sym.startswith('__imp_'):
            return iat.get(undecorate_import(sym[6:]))
        if sym in exports:
            return exports[sym]
        if sym in prior:
            return prior[sym]
        return None

    # Inferred targets (unnamed statics, literals, functions of TUs not in this run) are seeded
    # from functions whose bytes match exactly: a mismatching function bound to misaligned
    # code would otherwise poison them for every other function (match.py does the same).
    inferred_global = {}
    for c, annots, funcs, ta, src_lines in plans:
        for ai, (fi, score) in ta.items():
            gva, size, names = funcs[fi]
            addr = annots[ai][1]
            r = verify(scr, img, gva, size, addr, names[0], known, {})
            if not r.byte_diffs and not r.reloc_errors and (addr + size in starts or
                                                            img.read(addr + size, 1) == b'\xcc'):
                for k, v in r.inferred.items():
                    inferred_global.setdefault(k, v)
                    if os.environ.get('LTCGMATCH_DEBUG'):
                        print('  seed %s = %08x from %08x %s' % (k, v, addr, names[0]))
    total_ok = 0
    for c, annots, funcs, ta, src_lines in plans:
        if os.path.normcase(c) not in report_set:
            continue
        tu, rep_path = tu_paths[c]
        report = {'tu': tu, 'image': image_key, 'mode': 'ltcg', 'link': [os.path.basename(x) for x in cpps],
                  'functions': []}
        print('== %s' % tu)
        ok = 0
        for ai, (kind, addr, line) in enumerate(annots):
            if ai not in ta:
                print('MISSING %08x line %d (no generated function left to bind)' % (addr, line))
                report['functions'].append({'address': '%08x' % addr, 'line': line, 'status': 'MISSING'})
                continue
            fi, score = ta[ai]
            gva, size, names = funcs[fi]
            names = sorted(names, key=lambda n: not defined_after(src_lines, line, [n]))
            name = names[0]
            r = verify(scr, img, gva, size, addr, name, known, inferred_global)
            end = addr + size
            sec = img.section_of(end - 1)
            if not ((sec is not None and end >= sec[1] + sec[2]) or end in starts or img.read(end, 1) == b'\xcc'):
                r.ends_early = True
            status = 'MATCH' if r.ok else 'DIFF'
            ok += r.ok
            extra = '' if r.ok else '(similarity %.0f%%, %d byte diffs, %d reloc errors%s)' % (
                score * 100, len(r.byte_diffs), len(r.reloc_errors), ', original continues' if r.ends_early else '')
            print('%-5s %08x line %-5d %s %s' % (status, addr, line, name, extra))
            if a.show and not r.ok:
                show(scr, img, r)
                for o, s, e, f in r.reloc_errors:
                    print('      reloc @+%#x %s expected %s found %s' % (
                        o, s, e if isinstance(e, str) else '%#x' % e, 'n/a' if f is None else '%#x' % f))
            report['functions'].append({
                'address': '%08x' % addr, 'line': line, 'symbol': name, 'aliases': names[1:], 'kind': kind,
                'status': status, 'size': size, 'similarity': round(score, 3), 'generated': '%08x' % gva,
                'byte_diffs': len(r.byte_diffs),
                'reloc_errors': [[o, s, str(e), str(f)] for o, s, e, f in r.reloc_errors],
                'inferred': {k: '%08x' % v for k, v in r.inferred.items()}})
        total_ok += ok
        print('%d/%d MATCH' % (ok, len(annots)))
        os.makedirs(os.path.dirname(rep_path), exist_ok=True)
        with open(rep_path + '.%d.tmp' % os.getpid(), 'w') as f:
            json.dump(report, f, indent=1)
        os.replace(rep_path + '.%d.tmp' % os.getpid(), rep_path)
    if a.order:
        print('== generated .text order (scratch va, size, original address if bound, names)')
        rev = {}
        for c, annots, funcs, ta, src_lines in plans:
            for ai, (fi, score) in ta.items():
                rev[funcs[fi][0]] = annots[ai][1]
        for c, o in zip(cpps, objs):
            for gva, size, names in scr.functions(os.path.basename(o)):
                print('  %08x %5d %s %s  [%s]' % (gva, size, '%08x' % rev[gva] if gva in rev else '--------',
                                                  ' '.join(names), os.path.basename(o)))
    if stubs:
        print('(%d unresolved symbols stubbed)' % len(stubs))
    if not a.keep:
        shutil.rmtree(work, ignore_errors=True)
    else:
        print('scratch build kept in %s' % work)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
