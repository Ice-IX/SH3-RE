r"""Scan reconstructed TUs for damaged string literals and float constants.

Usage: literal_scan.py <image> [TU.cpp ...] [-j N] [--all] [--no-floats] [--json OUT]

sh3match only checks the contents of referenced literals for functions that MATCH (constcheck), so
a STUB can carry a damaged literal unnoticed (lost backslashes from a bash heredoc, typos, wrong
format strings, wrong float constants).  This tool compiles each TU exactly as sh3match does
(sh3match.compile_tu) and, for every compiled function, follows its DIR32 relocations into `??_C@`
string literals and `__real@`/`__xmm@` constants.  Each literal is looked up in the original:

  * a function bound to an annotation (the symbol recorded in the TU's progress report, at the
    annotated address) is checked at the exact relocation offset when its status is MATCH, and
    otherwise against every data pointer its original code contains (capstone operands plus a raw
    dword scan of the original's whole extent: the furthest of the next known function start,
    Ghidra's body end, and our compiled size + 25%);
  * a literal found there, or in the pointers of any other annotated function of the TU, is fine;
  * otherwise it is a SUSPECT.  "ABSENT" suspects occur nowhere in the original's data sections
    (strongest evidence); "unreferenced" ones exist in the image but none of the TU's annotated
    originals references them (often a STUB whose code differs, or a stale binding: rerun
    sh3match on the TU first).
  * INFORMATIONAL only (never affects the exit status): functions bound to no annotation (helpers,
    inline copies, COMDATs the link discards such as std::use_facet's 'bad cast'), listed when the
    literal is absent from the image (--all: also unreferenced ones); a non-MATCH binding whose
    original ends (ret + int3) before half our size (a similarity binding to a different function);
    and float constants equal to an original constant times 2^k (a folded power-of-two scale such
    as rand() / 2^32: code shape, the source constant is right).

For each suspect the closest original candidate is printed (same text once backslashes are
ignored, else the best difflib ratio among the strings the function's / TU's originals reference).

Default TU list: every `tu` of the progress reports under re/progress/<image> whose .cpp still
exists.  Exit status 1 when any suspect is found or a TU fails to compile, 2 on usage errors.
<image> is a key of sh3match.IMAGES (e.g. sh3exe); -j N parallel compiles (default 4); --json OUT
writes the full results.  Matching-side verification tool.

Limits: bindings come from the progress reports (run sh3match first if they are stale); literals
used only through relocation-bearing data (vtables, string tables in .data) are not followed; a
pointer-scan hit only proves the original function references an identical constant somewhere,
not at the same site (a constant swapped between two sites of one function is not detected).
"""
import argparse
import concurrent.futures
import difflib
import glob
import json
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from constcheck import _is_const_section, _object_extent  # noqa: E402
from image import Image  # noqa: E402

ROOT = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root')
MAX_EXTENT = 0x10000
LITERAL_PREFIXES = ('??_C@', '__real@', '__xmm@')


# ---------------------------------------------------------------- original side

class Original:
    """The original image plus cached per-function pointer sets."""

    def __init__(self, image_key):
        self.key = image_key
        self.img = Image(sh3match.IMAGES[image_key])
        self.starts = sorted(sh3match.known_function_starts(image_key, self.img))
        self.data_secs = [s for s in self.img.sections
                          if not s[0].lower().startswith(('.text', '.reloc', '.rsrc'))]
        self._ptrs = {}
        self._blob = None
        # Ghidra's function bodies: {entry: end of the last body range}
        self.body_end = {}
        p = os.path.join(r'E:\SH3\re\analysis', image_key, 'functions.jsonl')
        if os.path.exists(p):
            with open(p) as f:
                for line in f:
                    try:
                        fn = json.loads(line)
                        self.body_end[int(fn['entry'], 16)] = max(int(e, 16) + 1 for s, e in fn['body'])
                    except (ValueError, KeyError, TypeError):
                        pass

    def is_data(self, va):
        return any(s[1] <= va < s[1] + max(s[2], s[4]) for s in self.data_secs)

    def extent(self, addr, ours=0):
        """Bytes to scan at `addr`: the original's whole extent, i.e. the furthest of the next known
        function start, the end of Ghidra's body for it, and our compiled size plus a quarter
        (known starts include split-off pieces of a function; scanning too far only adds
        candidates, i.e. makes the check more lenient)."""
        import bisect
        i = bisect.bisect_right(self.starts, addr)
        end = self.starts[i] if i < len(self.starts) else addr + MAX_EXTENT
        end = max(end, self.body_end.get(addr, 0), addr + ours + ours // 4 + 0x40)
        sec = self.img.section_of(addr)
        if sec is not None:
            end = min(end, sec[1] + sec[2])
        return max(1, min(end - addr, MAX_EXTENT))

    def padded_end(self, addr, n):
        """Offset just past the first `ret` (c3 / c2 imm16) followed by int3 padding within the
        first `n` bytes at `addr`, or None: where the original function certainly ends."""
        code = sh3match.read_upto(self.img, addr, n + 4)
        for i in range(len(code) - 1):
            if code[i] == 0xC3 and code[i + 1] == 0xCC:
                return i + 1
            if code[i] == 0xC2 and i + 3 < len(code) and code[i + 3] == 0xCC:
                return i + 3
        return None

    def pointers(self, addr, ours=0):
        """Data addresses the original function at `addr` references (`ours`: our compiled size)."""
        key = (addr, ours)
        if key in self._ptrs:
            return self._ptrs[key]
        n = self.extent(addr, ours)
        code = sh3match.read_upto(self.img, addr, n)
        out = set()
        for i in range(len(code) - 3):                       # raw dword scan (robust to desync)
            v = struct.unpack_from('<I', code, i)[0]
            if self.is_data(v):
                out.add(v)
        try:
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            md.detail = True
            for ins in md.disasm(code, addr):
                for op in ins.operands:
                    v = None
                    if op.type == capstone.x86.X86_OP_IMM:
                        v = op.imm & 0xFFFFFFFF
                    elif op.type == capstone.x86.X86_OP_MEM:
                        v = op.mem.disp & 0xFFFFFFFF
                    if v is not None and self.is_data(v):
                        out.add(v)
        except ImportError:
            pass
        self._ptrs[key] = out
        return out

    def matches_at(self, va, want):
        try:
            return self.img.read(va, len(want)) == want
        except ValueError:
            return False

    def in_image(self, want):
        if self._blob is None:
            parts = []
            for name, va, vsz, raw, rsz in self.data_secs:
                parts.append(self.img.raw[raw:raw + rsz])
            self._blob = b'\x01'.join(parts)
        return want in self._blob

    def cstring(self, va, wide=False, cap=1024):
        """The NUL-terminated (wide: 16-bit NUL) string at va including its terminator, or None."""
        try:
            b = sh3match.read_upto(self.img, va, cap)
        except ValueError:
            return None
        if wide:
            i = 0
            while i + 1 < len(b) and b[i:i + 2] != b'\0\0':
                i += 2
            return b[:i + 2]
        i = b.find(b'\0')
        return b[:i + 1] if i >= 0 else None


# ---------------------------------------------------------------- our side

def literal_refs(obj, sec):
    """[(reloc offset, literal symbol name, want bytes, delta)] for the DIR32 relocations of `sec`
    into ??_C@ / __real@ / __xmm@ objects.  `delta`: referenced offset minus the object's start."""
    out = []
    for r in sec.relocs:
        if r.type != 0x06 or r.offset + 4 > len(sec.data):
            continue
        sym = obj.symbol_by_index[r.symidx]
        if sym is None or sym.secnum <= 0:
            continue
        tsec = obj.section(sym.secnum)
        if not _is_const_section(tsec):
            continue
        field = struct.unpack_from('<i', sec.data, r.offset)[0]
        ours = sym.value + field
        owner = None
        for s in obj.symbols:
            if s.secnum == sym.secnum and s.value <= ours and not (s.name or '').startswith('.') and \
                    (owner is None or s.value > owner.value):
                owner = s
        if owner is None or not (owner.name or '').startswith(LITERAL_PREFIXES):
            continue
        start, n = _object_extent(obj, owner, tsec)
        if n <= 0 or start + n > len(tsec.data):
            continue
        out.append((r.offset, owner.name, bytes(tsec.data[start:start + n]), ours - start))
    return out


def show(b):
    if b is None:
        return '<none>'
    t = b.rstrip(b'\0')
    if len(b) in (4, 8, 16) and not all(32 <= c < 127 or c in (9, 10, 13) for c in t):
        if len(b) in (4, 8):
            return '%r (%s)' % (struct.unpack('<f' if len(b) == 4 else '<d', b)[0], b.hex())
        return b.hex()
    return repr(t.decode('latin1'))


def nearest(want, cands):
    """(candidate bytes, note) closest to `want` among `cands`."""
    w = want.rstrip(b'\0')
    best, br = None, -1.0
    for c in cands:
        ct = c.rstrip(b'\0')
        if ct == w:
            continue
        if ct.replace(b'\\', b'') == w.replace(b'\\', b'') and ct.count(b'\\') != w.count(b'\\'):
            return c, 'backslashes differ'
        r = difflib.SequenceMatcher(None, w, ct, autojunk=False).ratio()
        if r > br:
            best, br = c, r
    if best is None:
        return None, ''
    return best, 'ratio %.2f' % br


def pow2_scaled(want, cands):
    """The candidate c (same width, 4 or 8 bytes) with want == c * 2^k for some k != 0, or None."""
    import math
    if len(want) not in (4, 8):
        return None
    fmt = '<f' if len(want) == 4 else '<d'
    w = struct.unpack(fmt, want)[0]
    if not w or math.isnan(w) or math.isinf(w):
        return None
    for c in sorted(cands):
        if len(c) != len(want):
            continue
        v = struct.unpack(fmt, c)[0]
        if not v or math.isnan(v) or math.isinf(v) or v == w:
            continue
        mw, ew = math.frexp(w)
        mv, ev = math.frexp(v)
        if mw == mv:
            return c
    return None


def bindings(tu, image_key):
    """{address: (symbol, status)} from the TU's progress report (empty if none)."""
    p = os.path.join(sh3match.PROGRESS, image_key, os.path.splitext(tu)[0] + '.json')
    try:
        rep = sh3match.load_json(p)
    except (OSError, ValueError):
        return {}
    out = {}
    for f in rep.get('functions', ()):
        if f.get('symbol'):
            out[int(f['address'], 16)] = (f['symbol'], f.get('status'))
    return out


def scan_tu(cpp, orig, show_all=False, bound=None, floats=True):
    """Result dict: {'tu', 'error', 'checked', 'suspects': [...], 'info': [...]}.  `bound`:
    {address: (symbol, status)} overriding the TU's progress report; `floats`: also check
    __real@/__xmm@ constants."""
    tu = os.path.relpath(os.path.abspath(cpp), ROOT)
    res = {'tu': tu, 'error': None, 'checked': 0, 'suspects': [], 'info': []}
    proj_dir, cfg = sh3match.find_build_json(cpp)
    work = sh3match.make_workdir('litscan')
    try:
        out_obj = os.path.join(work, 'tu.obj')
        try:
            sh3match.compile_tu(cpp, proj_dir, cfg, out_obj, workdir=work)
        except SystemExit as e:
            res['error'] = 'compile failed: %s' % e
            return res
        obj = CoffObject.load(out_obj)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    funcs = dict(sh3match.compiled_functions(obj))
    annots = sh3match.annotations(cpp)
    if bound is None:
        bound = bindings(tu, orig.key)
    sym_at = {}                      # symbol -> (address, kind, line, status)
    for kind, addr, line in annots:
        b = bound.get(addr)
        if b and b[0] in funcs:
            sym_at.setdefault(b[0], (addr, kind, line, b[1]))
    size_at = {v[0]: len(funcs[k].data) for k, v in sym_at.items()}
    tu_ptrs = set()
    for kind, addr, line in annots:
        tu_ptrs |= orig.pointers(addr, size_at.get(addr, 0))

    def found_in(ptrs, want, delta):
        return any(orig.matches_at((p - delta) & 0xFFFFFFFF, want) for p in ptrs)

    for name, sec in funcs.items():
        refs = literal_refs(obj, sec)
        if not refs:
            continue
        at = sym_at.get(name)
        if at and at[3] != 'MATCH':
            # a similarity binding to an original that ends (ret + int3 padding) before half our
            # size is a different function (e.g. an unreferenced std::use_facet COMDAT bound to
            # the 16-byte logic_error::what STUB): treat it as unbound
            pe = orig.padded_end(at[0], len(sec.data) // 2)
            if pe is not None and pe < len(sec.data) // 2:
                at = None
        fptrs = orig.pointers(at[0], len(sec.data)) if at else set()
        orig_code = sh3match.read_upto(orig.img, at[0], len(sec.data)) if at else b''
        for off, lit, want, delta in refs:
            res['checked'] += 1
            if at and at[3] == 'MATCH' and off + 4 <= len(orig_code):
                tgt = struct.unpack_from('<I', orig_code, off)[0]
                if orig.matches_at((tgt - delta) & 0xFFFFFFFF, want):
                    continue
            elif at and found_in(fptrs, want, delta):
                continue
            if found_in(tu_ptrs, want, delta):
                continue
            is_float = not lit.startswith('??_C@')
            if is_float and not floats:
                continue
            absent = not orig.in_image(want)
            if not at and not absent and not show_all:
                continue
            wide = lit.startswith('??_C@_1')
            pool = fptrs if at and fptrs else tu_ptrs
            cands = set()
            if lit.startswith('??_C@'):
                for p in pool:
                    c = orig.cstring(p, wide)
                    if c and len(c) > 1:
                        cands.add(c)
            else:
                for p in pool:
                    try:
                        cands.add(orig.img.read(p, len(want)))
                    except ValueError:
                        pass
            cand, note = nearest(want, cands)
            folded = pow2_scaled(want, cands) if is_float else None
            if folded is not None:
                # ours = an original constant times 2^k: cl folded a power-of-two scale (an inline
                # helper such as rand() / 2^32) into the source constant, which is itself right:
                # a code-shape difference, reported as information only
                cand, note = folded, 'ours = original x 2^k: folded scale (code shape)'
            # unbound functions (no original address: helpers, inline copies, COMDATs the link
            # discards) are informational only and do not affect the exit status
            res['suspects' if at and folded is None else 'info'].append({
                'function': name, 'address': '%08x' % at[0] if at else None,
                'kind': at[1] if at else 'unbound', 'line': at[2] if at else None,
                'status': at[3] if at else None, 'offset': off, 'literal': lit,
                'type': 'float' if is_float else 'string',
                'ours': show(want), 'original': show(cand), 'note': note,
                'absent': absent,
            })
    return res


def default_tus(image_key):
    out = []
    for rep in sorted(glob.glob(os.path.join(sh3match.PROGRESS, image_key, '**', '*.json'), recursive=True)):
        try:
            tu = sh3match.load_json(rep)['tu']
        except (OSError, ValueError, KeyError, TypeError):
            continue
        p = os.path.join(ROOT, tu)
        if os.path.exists(p) and sh3match.annotations(p):
            out.append(p)
    return sorted(set(out))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('image', choices=sorted(sh3match.IMAGES))
    ap.add_argument('tus', nargs='*')
    ap.add_argument('-j', type=int, default=4)
    ap.add_argument('--all', action='store_true', help='also list unreferenced literals of unbound functions')
    ap.add_argument('--no-floats', action='store_true', help='check string literals only')
    ap.add_argument('--json', help='write the full results here')
    a = ap.parse_args(argv)
    tus = [os.path.abspath(t) for t in a.tus] or default_tus(a.image)
    for t in tus:
        img = sh3match.find_build_json(t)[1].get('image', 'sh3exe')
        if img != a.image:
            print('%s: belongs to image %s, not %s' % (t, img, a.image))
            return 2
    orig = Original(a.image)
    results = []
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as ex:
        for r in ex.map(lambda t: scan_tu(t, orig, a.all, floats=not a.no_floats), tus):
            results.append(r)
            if r['error']:
                print('%s: %s' % (r['tu'], r['error']))
                continue
            for key, title in (('suspects', 'suspect literal(s)'), ('info', 'informational (unbound functions)')):
                if not r[key]:
                    continue
                print('%s: %d %s of %d checked' % (r['tu'], len(r[key]), title, r['checked']))
                for s in r[key]:
                    print('  %s %s line %s %s +%#x %s %s' % (
                        s['kind'], s['address'] or '-', s['line'] or '-', s['function'], s['offset'], s['type'],
                        'ABSENT from image' if s['absent'] else 'unreferenced'))
                    print('      ours:     %s' % s['ours'])
                    print('      original: %s  (%s)' % (s['original'], s['note'] or 'no candidate'))
            sys.stdout.flush()
    n = sum(len(r['suspects']) for r in results)
    ns = sum(1 for r in results for s in r['suspects'] if s['type'] == 'string')
    ni = sum(len(r['info']) for r in results)
    errs = sum(1 for r in results if r['error'])
    print('%d TU(s) scanned, %d literal reference(s) checked, %d suspect(s) (%d string, %d float), '
          '%d informational, %d compile error(s)' % (
              len(results), sum(r['checked'] for r in results), n, ns, n - ns, ni, errs))
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(results, f, indent=1)
    return 1 if n or errs else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
