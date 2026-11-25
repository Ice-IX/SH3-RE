r"""callcheck.py IMAGE [--new DLL] [--out DIR] [--orig ORIGINAL] [--status MATCH|FUNCEQ|BOTH|ALL]
                    [--addr A,B,...] [-v] [--json FILE]

Call / jump / data TARGET check of a functional build against the original, independent of the names
sh3match / ltcgmatch inferred.  (sh3match binds a relocation whose target it cannot resolve by name to
whatever the original uses there, so a call to the WRONG function or a wrong data address can pass as
MATCH: Intro's strstr vs _mbsstr, Multiplayer's swapped replay helpers, CSessionDesc WriteBytes vs
WriteString.)

IMAGE is a dll_recipes key (lipssync, kernel, ...).  NEW is our build (default DIR\<image>\<dll>, DIR from
--out, default E:\SH3\build\callcheck\out: build_all_dlls.py output) with its link map next to it.  The
original (recipe `original`, or --orig) is copied to a temp dir and read as data only.

Functions checked: every annotated original address (re/progress/<image> reports, progress.select_reports)
whose status is MATCH, and every DIFF address recorded in tools/data/func_eq/<image>.json (FUNC-EQ); our
copy is found by the annotation's symbol (or an alias) in our map (a name the map has once).

Names: the ORIGINAL is named only by the annotations (symbol + aliases), never by the reports' `inferred`
targets (those are the bindings under test; they are shown in the output for reading only).  A PIN is an
annotation: our symbol S <-> original address A; it is strong when A is a MATCH or FUNC-EQ address.

Per function:
  * MATCH (same size): both byte ranges are compared with relocated dwords and rel32 call / jmp / jcc
    fields masked (any other byte differing is a SHAPE error), the relocation offsets must be the same, and
    every target pair (vo original, vn ours) - each relocated dword and each rel32 target - is resolved:
  * FUNC-EQ (code differs): the targets of both sides are collected (relocs + rel32 leaving the function)
    and paired greedily by the same resolution; anything left unpaired on either side is reported.
Resolution of a pair (vo, vn):
  self    both inside the current function at the same offset (branches, jump tables, its own data);
  imp     IAT slot or import thunk (jmp [slot]) on both sides with the same dll!name;
  pin     vn's name (or the name of its containing symbol, + the same delta) is annotated at vo, by a MATCH /
          FUNC-EQ annotation;  ICF: vo is not the pinned address but the original's code at vo equals the
          pinned one (masked bytes over its whole size: our linker folded what the original kept apart, or
          the annotation sits on the other copy);
  code    no strong pin: the target functions are compared as a whole (walk: masked bytes over our extent -
          our next map name, padding trimmed - then every target inside resolved the same way, recursively,
          memoised): statically linked CRT internals, compiler-generated code, thunks, DIFF-annotated code;
  rdata   read-only data: the bytes equal over the operand width (constants) or our object's extent (to our
          next map name, a C string to its NUL), relocated dwords masked and resolved recursively (vftables,
          RTTI, string / function tables);
  wdata   writable data (.data / .bss): initial bytes over the extent equal and relocated dwords resolved;
          then over the WHOLE image: every original address must pair with one our symbol + delta and every
          our symbol with one original base (CONFLICT otherwise), and the pairs of a section must keep the
          original's order (our layouts follow the original's object order; a pair off the longest ordered
          chain is ORDER).  Zero-initialised data confirmed only by that is reported as weak (wzero) in -v.
Verdicts: FAIL (an unresolved target: a call / jump / data operand that goes somewhere else than the
original's), WEAK (resolved by name only through a DIFF annotation, or a data pair only the image-wide
consistency supports), OK.  Prints one line per function with FAIL (and WEAK with -v) and a summary;
--json writes everything.  Exit status 1 when anything FAILs.

Pipeline role: verification, the global target check (docs/dll-rebuild/CALLCHECK.md).
"""
import argparse
import bisect
import json
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', 'tools')
sys.path.insert(0, TOOLS)
import capstone  # noqa: E402
import check_dll  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MD.skipdata = True
DEFAULT_OUT = r'E:\SH3\build\callcheck\out'
PAD = (0xcc, 0x90)
CAP_CODE = 0x4000
CAP_DATA = 0x400


def is_writable(pe, va):
    s = pe.section_of(va)
    return bool(s and s[3] & 0x80000000)


class Side:
    def __init__(self, path, names, objnames=None):
        self.pe = check_dll.PE(path)
        for va, n in names:
            self.pe.add_name(va, n)
        cnt = {}
        for va, ns in self.pe.names.items():
            for n in ns:
                cnt[n] = cnt.get(n, 0) + 1
        for va, n, obj in objnames or ():         # a TU-local name the map has several times: name@obj
            if cnt.get(n, 0) > 1:
                self.pe.add_name(va, '%s@%s' % (n, obj))
                cnt['%s@%s' % (n, obj)] = cnt.get('%s@%s' % (n, obj), 0) + 1
        self.by_name = {n: va for va, ns in self.pe.names.items() for n in ns if cnt[n] == 1}
        self.obj = {va: obj for va, n, obj in objnames or ()}
        self.starts = sorted(self.pe.names)
        # every address some relocated dword points to: the start of an object (data boundaries where the
        # map has no name: CRT statics, EH tables, unnamed constants)
        refs = set()
        for r in self.pe.relocs:
            v = self.pe.u32(r)
            if v is not None and not self.pe.is_code(v):
                refs.add(v)
        self.refs = sorted(refs)
        self.lo = min(s[1] for s in self.pe.sections)
        self.hi = max(s[1] + s[2] for s in self.pe.sections)

    def in_image(self, va):
        return self.lo <= va < self.hi

    def imp(self, va):
        """'dll!name' of an IAT slot or an import thunk at va"""
        if va in self.pe.iat:
            return self.pe.iat[va].lower()
        if self.pe.is_code(va):
            t = self.pe.thunk_import(va)
            if t:
                return t[4:].lower()
        return None

    def next_start(self, va):
        i = bisect.bisect_right(self.starts, va)
        return self.starts[i] if i < len(self.starts) else None

    def containing(self, va):
        i = bisect.bisect_right(self.starts, va) - 1
        if i < 0:
            return None, 0
        return self.starts[i], va - self.starts[i]

    def data_object(self, va):
        """(start, delta) of the data object holding va: the nearest name or referenced address at or below"""
        s, d = self.containing(va)
        i = bisect.bisect_right(self.refs, va) - 1
        if i >= 0 and (s is None or self.refs[i] > s):
            return self.refs[i], va - self.refs[i]
        return s, d

    def data_end(self, va):
        """the next name or referenced address above va"""
        nx = self.next_start(va)
        i = bisect.bisect_right(self.refs, va)
        r = self.refs[i] if i < len(self.refs) else None
        c = [x for x in (nx, r) if x is not None]
        return min(c) if c else None

    def masked(self, va, n, rel32=()):
        b = bytearray(self.pe.read(va, n) or b'')
        for i in range(len(b)):
            if va + i in self.pe.relocs:
                b[i:i + 4] = b'\0\0\0\0'
        for off in rel32:
            b[off:off + 4] = b'\0\0\0\0'
        return bytes(b[:n])

    def relocs_in(self, va, n):
        return [a - va for a in range(va, va + n) if a in self.pe.relocs]


def code_extent(side, va, cap=CAP_CODE):
    """our extent of the code at va: to the next name, trailing int3 / nop padding trimmed"""
    nx = side.next_start(va)
    end = min(nx if nx is not None else va + 16, va + cap)
    s = side.pe.section_of(va)
    if s:
        end = min(end, s[1] + min(s[2], s[5]))     # not past the section's raw data (the last function)
    b = side.pe.read(va, end - va) or b''
    n = len(b)
    while n > 1 and (b[n - 1] in PAD or b[n - 1] == 0 and (s is None or end >= s[1] + min(s[2], s[5]) - 0x10)):
        n -= 1
    if nx is None or nx > end:      # the last function of a section: up to its last ret / jmp
        code = b[:n]
        last = None
        for ins in MD.disasm(code, va):
            if ins.mnemonic in ('ret', 'jmp'):
                last = ins.address + ins.size - va
        n = last or n
    return n


def decode(side, va, n):
    """[(offset, size, mnemonic, rel32 field offset or None, rel32 target or None, op_str)]"""
    code = side.pe.read(va, n) or b''
    out = []
    for ins in MD.disasm(code, va):
        rel = tgt = None
        b0 = code[ins.address - va]
        if ins.size == 5 and b0 in (0xe8, 0xe9) or \
                ins.size == 6 and b0 == 0x0f and 0x80 <= code[ins.address - va + 1] <= 0x8f:
            rel = ins.address - va + ins.size - 4
            tgt = (ins.address + ins.size + struct.unpack_from('<i', code, rel)[0]) & 0xffffffff
            # data decoded as code (jump / pointer tables inside a function): a "branch" overlapping a
            # relocated dword or leaving the image is no branch; its bytes stay compared unmasked
            if any(ins.address + i in side.pe.relocs for i in range(ins.size)) or not side.in_image(tgt):
                rel = tgt = None
        out.append((ins.address - va, ins.size, ins.mnemonic, rel, tgt, ins.op_str))
    return out


def width_at(ins_list, off):
    """bytes read through the memory operand of the instruction covering a reloc at off; None when the
    address is used as a value (push / mov imm / lea)"""
    for o, sz, mn, rel, tgt, ops in ins_list:
        if o <= off < o + sz:
            # an indexed operand ([reg + table], [reg*4 + table]): the displacement may be a biased table
            # base (before the object: `movsx eax, byte ptr [ecx + table - 0x20]`); marked by a negative width
            m = re.search(r'\[([^\]]*)\]', ops)
            idx = bool(m and re.search(r'\b[a-d]x\b|e[a-ds][xip]|e[sd]i|esp|ebp', m.group(1)))
            if '[' not in ops or mn == 'lea':
                return -4 if idx and mn == 'lea' else None
            for k, v in (('tbyte', 10), ('xword', 10), ('qword', 8), ('dword', 4), ('word', 2), ('byte', 1)):
                if k + ' ptr' in ops:
                    return -v if idx else v
            return -4 if idx else 4
    return None


class Checker:
    def __init__(self, key, new_path, orig_path, verbose=False):
        rec = dll_recipes.RECIPES[key]
        self.key, self.image = key, rec['image']
        self.verbose = verbose
        ann = []                     # (va, name)
        self.status = {}             # orig va -> MATCH / FUNC-EQ / DIFF / STUB / MISSING
        self.size = {}
        self.syms = {}               # orig va -> [names]
        self.inferred = {}           # orig va -> {names} (reading only)
        self.feq = progress.func_eq_entries(self.image)
        for p, rep in progress.select_reports(self.image):
            for f in rep['functions']:
                try:
                    va = int(f.get('address') or '', 16)
                except ValueError:
                    continue
                names = [x for x in [f.get('symbol')] + list(f.get('aliases') or []) if x]
                stem = os.path.splitext(os.path.basename(rep['tu'].replace('\\', '/')))[0].lower() + '.obj'
                names += ['%s@%s' % (x, stem) for x in names]
                st = f.get('status')
                if f.get('kind') == 'STUB':
                    st = 'STUB'
                old = self.status.get(va)
                if st != 'MATCH' and '%08x' % va in self.feq:
                    st = 'FUNC-EQ'
                rank = {'MATCH': 3, 'FUNC-EQ': 2}
                if old is None or rank.get(st, 0) > rank.get(old, 0):
                    self.status[va] = st
                    if f.get('size'):
                        self.size[va] = f['size']
                elif not self.size.get(va) and f.get('size'):
                    self.size[va] = f['size']
                for n in names:
                    ann.append((va, n))
                    self.syms.setdefault(va, [])
                    if n not in self.syms[va]:
                        self.syms[va].append(n)
                for n, a in (f.get('inferred') or {}).items():
                    try:
                        self.inferred.setdefault(int(a, 16), set()).add(n)
                    except (TypeError, ValueError):
                        pass
            # an annotation that names its symbol after the address (`// FUNCTION: IMG 0xADDR  ?sym`, used for
            # the compiler-generated members sh3match binds by shape) is a candidate name as well
            try:
                src = open(os.path.join(progress.SRC_ROOT, rep['tu']), encoding='latin1').read()
            except OSError:
                src = ''
            for m in re.finditer(r'//\s*FUNCTION:\s*\w+\s+0x([0-9a-fA-F]+)[ \t]+([?@$_A-Za-z][^\s]*)', src):
                va = int(m.group(1), 16)
                n = m.group(2)
                if n.startswith('?') and va in self.syms and n not in self.syms[va]:
                    self.syms[va].append(n)
        for a, e in self.feq.items():
            va = int(a, 16)
            if e.get('symbol') and va not in self.syms:
                ann.append((va, e['symbol']))
                self.syms[va] = [e['symbol']]
                self.status[va] = 'FUNC-EQ'
        self.O = Side(orig_path, ann)
        mp = os.path.splitext(new_path)[0] + '.map'
        objn = []
        self.nfuncs = []             # [(va, name, 'lib:obj' as the map prints it)] of our 'f' symbols
        for line in open(mp, encoding='latin1'):
            m = check_dll.MAPLINE.match(line)
            if m and int(m.group(1), 16) > 0:
                objn.append((int(m.group(4), 16), m.group(3), m.group(7).split(':')[-1].lower()))
                if m.group(5):
                    self.nfuncs.append((int(m.group(4), 16), m.group(3), m.group(7)))
        self.N = Side(new_path, check_dll.read_map(mp), objn)
        # pins: our name -> original address (a name annotated at one address only)
        pin, cnt = {}, {}
        for va, n in ann:
            if pin.get(n) != va:
                cnt[n] = cnt.get(n, 0) + 1
            pin[n] = va
        self.pin = {n: va for n, va in pin.items() if cnt[n] == 1}
        # a FUNC-EQ record pins its symbol to its address (the proof compared exactly that pair; the report's
        # annotation name there may be a binding artefact: CameraManager's ??_G entries)
        for a, e in self.feq.items():
            if e.get('symbol'):
                self.pin[e['symbol']] = int(a, 16)
                self.syms.setdefault(int(a, 16), [])
                if e['symbol'] not in self.syms[int(a, 16)]:
                    self.syms[int(a, 16)].append(e['symbol'])
        self.memo = {}
        # hand-reviewed pairs of unannotated code whose bytes differ but whose behaviour is the same
        # (reviewed.json next to this script: {image: {original va: {"ours": symbol, "evidence": text}}})
        rp = os.path.join(HERE, 'reviewed.json')
        rj = json.load(open(rp)) if os.path.exists(rp) else {}
        self.reviewed = {int(k, 16): v for k, v in (rj.get(self.image) or {}).items()}
        self.wpairs = []             # (vo, our symbol start, delta, where)
        self.ncheck = 0
        self.wwhere = {}             # (our object start, original base) -> {checked function (original va)}
        self.cur = None
        self.record = True           # False while the paired mode tries candidates (no data pairs recorded)
        self.paired = False          # True in the paired (FUNC-EQ) mode

    # ------------------------------------------------------------------ naming (for the output)
    def oname(self, va):
        im = self.O.imp(va)
        if im:
            return im
        s, d = self.O.containing(va)
        if s is not None and s in self.syms and d < (self.size.get(s) or 1):
            n = self.syms[s][0] + ('+%#x' % d if d else '')
        else:
            n = '%08x' % va
        if va in self.inferred:
            n += ' (inferred %s)' % sorted(self.inferred[va])[0]
        return n

    def nname(self, va):
        im = self.N.imp(va)
        if im:
            return im
        s, d = self.N.containing(va)
        if s is None:
            return '%08x' % va
        return sorted(self.N.pe.names[s])[0] + ('+%#x' % d if d else '')

    def bytes_note(self, vo, vn, n=16):
        return 'orig %s | ours %s' % ((self.O.pe.read(vo, n) or b'').hex(), (self.N.pe.read(vn, n) or b'').hex())

    # ------------------------------------------------------------------ pins
    def pins_of(self, vn):
        """{(orig va, strong)} of the annotations of our names at vn (or of the containing symbol + delta)"""
        out = set()
        s, d = self.N.containing(vn)
        if s is None:
            return out
        for n in self.N.pe.names.get(s, ()):
            if n in self.pin and self.N.by_name.get(n) == s:
                a = self.pin[n]
                out.add((a + d, self.status.get(a) in ('MATCH', 'FUNC-EQ')))
        return out

    def code_starts_o(self):
        """the original's function starts: annotated addresses and every code address a relocated dword or a
        rel32 call of an annotated function points to"""
        if getattr(self, '_cso', None) is None:
            s = {va for va in self.status if self.O.pe.is_code(va)}
            for r in self.O.pe.relocs:
                v = self.O.pe.u32(r)
                # (from data only: vftables, function tables; a jump table inside .text points INTO its
                # function)
                if v is not None and self.O.pe.is_code(v) and not self.O.pe.is_code(r):
                    s.add(v)
            for va in list(self.status):
                n = self.size.get(va)
                if n and self.O.pe.is_code(va):
                    for o, sz, mn, rf, t, ops in decode(self.O, va, n):
                        if rf is not None and mn == 'call' and self.O.pe.is_code(t):
                            s.add(t)
            self._cso = sorted(s)
        return self._cso

    def find_twin(self, ova, nva, size):
        """an original function other than ova whose masked bytes equal ours and against which ours
        resolves completely (an annotation bound to the wrong one of two byte-identical twins)"""
        insn = decode(self.N, nva, size)
        rel = [r for _, _, _, r, _, _ in insn if r is not None]
        mn = self.N.masked(nva, size, rel)
        ro = self.N.relocs_in(nva, size)
        for c in self.code_starts_o():
            if c == ova or self.O.masked(c, size, rel) != mn or self.O.relocs_in(c, size) != ro:
                continue
            key = ('c', c, nva)
            saved = self.memo.get(key)
            self.memo[key] = ('OK', 'code', '')
            r = self.compare_range(c, nva, size, size, code=True)
            if saved is None:
                del self.memo[key]
            if r[0] == 'OK':
                return c
        return None

    def find_twin_ours(self, ova, nva, size):
        """a function of OURS other than nva with the same masked bytes against which the original at ova
        resolves completely (the report bound the annotation to a byte-identical sibling)"""
        for va in sorted({v for v, n, lib in self.nfuncs}):
            if va == nva or ':' in (self.N.obj.get(va) or ''):
                continue
            insn = decode(self.N, va, size)
            rel = [r for _, _, _, r, _, _ in insn if r is not None]
            if self.N.masked(va, size, rel) != self.O.masked(ova, size, rel):
                continue
            r = self.compare_range(ova, va, size, size, code=True)
            if r[0] == 'OK':
                return va
        return None

    def same_orig_code(self, a, b):
        """the original's code at a and b is the same (ICF candidates): masked bytes over a's size"""
        # (an ICF twin is identical INCLUDING its relocation targets: two ??_G that differ only by the
        # vftable they store are different functions)
        n = self.size.get(a) or code_extent(self.O, a)
        ia, ib = decode(self.O, a, n), decode(self.O, b, n)
        rel = [r for _, _, _, r, _, _ in ia if r is not None]
        if self.O.masked(a, n, rel) != self.O.masked(b, n, rel) or self.O.relocs_in(a, n) != self.O.relocs_in(b, n):
            return False
        if any(self.O.pe.u32(a + off) != self.O.pe.u32(b + off) for off in self.O.relocs_in(a, n)):
            return False
        ta = [t for _, _, _, r, t, _ in ia if r is not None]
        tb = [t for _, _, _, r, t, _ in ib if r is not None]
        return [t - a if a <= t < a + n else t for t in ta] == [t - b if b <= t < b + n else t for t in tb]

    # ------------------------------------------------------------------ resolution
    def resolve(self, vo, vn, fo, fn, size_o, size_n, width=None, code_op=None):
        """(verdict 'OK' | 'WEAK' | 'FAIL', how, note)"""
        if fo <= vo < fo + size_o or fn <= vn < fn + size_n:
            if vo - fo == vn - fn and fo <= vo < fo + size_o and fn <= vn < fn + size_n:
                return 'OK', 'self', ''
            return 'FAIL', 'self', 'inside the function at different offsets (+%#x / +%#x)' % (vo - fo, vn - fn)
        io, inn = self.O.imp(vo), self.N.imp(vn)
        if io or inn:
            if io and inn and io == inn:
                return 'OK', 'imp', ''
            return 'FAIL', 'imp', 'import %s / %s' % (io or self.oname(vo), inn or self.nname(vn))
        if not (self.O.in_image(vo) and self.N.in_image(vn)):
            return ('OK', 'value', '') if vo == vn else ('FAIL', 'value', '%#x / %#x' % (vo, vn))
        co, cn = self.O.pe.is_code(vo), self.N.pe.is_code(vn)
        if co != cn:
            return 'FAIL', 'kind', 'code / data mismatch'
        if co:
            return self.resolve_code(vo, vn)
        return self.resolve_data(vo, vn, width)

    def resolve_code(self, vo, vn):
        rv = self.reviewed.get(vo)
        if rv and rv.get('ours') in self.N.pe.names.get(vn, ()):
            return 'OK', 'reviewed', ''
        pins = self.pins_of(vn)
        if pins:
            hit = [s for a, s in pins if a == vo]
            if hit:
                if any(hit):
                    return 'OK', 'pin', ''
                v, how, note = self.walk(vo, vn)
                return ('OK', 'pin+code', '') if v == 'OK' else ('WEAK', 'pin(DIFF)', note)
            for a, s in pins:
                if self.status.get(vo) is not None and self.same_orig_code(vo, a) or \
                        self.status.get(vo) is None and self.same_orig_code(a, vo):
                    return 'OK', 'icf', ''
            v, how, note = self.walk(vo, vn)
            if v == 'OK':
                return 'OK', 'icf-code', ''
            return 'FAIL', 'pin', 'ours %s is annotated at %s, the original calls %s' % (
                self.nname(vn), ','.join('%08x' % a for a, s in sorted(pins)), self.oname(vo))
        v, how, note = self.walk(vo, vn)
        if v == 'OK':
            return 'OK', 'code', ''
        if self.status.get(vo) in ('MATCH', 'FUNC-EQ'):
            others = [n for n in self.syms.get(vo, ()) if n in self.N.by_name]
            if others:
                note += '; the original target is our %s at %08x' % (others[0], self.N.by_name[others[0]])
        return v, 'code', note

    def walk(self, vo, vn, n=None):
        """compare two whole functions (masked bytes, then every target), memoised"""
        key = ('c', vo, vn)
        if key in self.memo:
            return self.memo[key]
        self.memo[key] = ('OK', 'code', '')        # assumed while in progress (recursion)
        if n is None:
            n = self.size.get(vo) or code_extent(self.N, vn)
        r = self.compare_range(vo, vn, n, n, code=True)
        self.memo[key] = r
        return r

    def compare_range(self, vo, vn, n_o, n_n, code):
        """the range [vo, vo+n) against [vn, vn+n): masked bytes, reloc offsets, targets resolved"""
        insn = decode(self.N, vn, n_n) if code else []
        rel = [r for _, _, _, r, _, _ in insn if r is not None]
        mo, mn = self.O.masked(vo, n_n, rel), self.N.masked(vn, n_n, rel)
        if mo != mn:
            i = next(k for k in range(min(len(mo), len(mn)) + 1) if k >= len(mo) or k >= len(mn) or mo[k] != mn[k])
            return 'FAIL', 'bytes', 'bytes differ at +%#x: %s' % (i, self.bytes_note(vo + i, vn + i, 12))
        ro, rn = self.O.relocs_in(vo, n_n), self.N.relocs_in(vn, n_n)
        if ro != rn:
            return 'FAIL', 'bytes', 'relocations at different offsets (+%s / +%s)' % (
                sorted(set(ro) - set(rn))[:3], sorted(set(rn) - set(ro))[:3])
        worst = ('OK', '', '')
        for off in rn:
            a, b = self.O.pe.u32(vo + off), self.N.pe.u32(vn + off)
            r = self.resolve(a, b, vo, vn, n_n, n_n, width_at(insn, off) if code else 4)
            if r[0] != 'OK':
                r = (r[0], r[1], '+%#x %s -> %s: %s' % (off, self.oname(a), self.nname(b), r[2]))
                if r[0] == 'FAIL':
                    return r
                worst = r
        for o, sz, mnem, rf, tgt, ops in insn:
            if rf is None:
                continue
            a = (vo + o + sz + struct.unpack('<i', self.O.pe.read(vo + rf, 4))[0]) & 0xffffffff
            r = self.resolve(a, tgt, vo, vn, n_n, n_n)
            if r[0] != 'OK':
                r = (r[0], r[1], '+%#x %s %s -> %s: %s' % (o, mnem, self.oname(a), self.nname(tgt), r[2]))
                if r[0] == 'FAIL':
                    return r
                worst = r
        return worst

    def data_extent(self, vn, width):
        if width:
            return width
        s, d = self.N.containing(vn)
        nx = self.N.data_end(vn)
        n = min((nx - vn) if nx else 16, CAP_DATA)
        names = self.N.pe.names.get(s, ()) if s is not None else ()
        if any(x.startswith('??_7') for x in names):
            # a vftable: its code pointers only (the next vftable's RTTI locator dword follows)
            k = 0
            while k + 4 <= n and vn + k in self.N.pe.relocs and self.N.pe.is_code(self.N.pe.u32(vn + k) or 0):
                k += 4
            return max(k, 4)
        if any(x.startswith('??_C@') for x in names):
            b = self.N.pe.read(vn, n) or b''
            n = (b.index(b'\0') + 1) if b'\0' in b else n
            if any(x.startswith('??_C@_1') for x in names):     # wide string: to the 16-bit NUL
                k = 0
                while k + 1 < len(b) and (b[k] or b[k + 1]):
                    k += 2
                n = min(k + 2, len(b))
        else:
            b = self.N.pe.read(vn, n) or b''
            while n > 4 and b[n - 1] == 0 and vn + n - 4 not in self.N.pe.relocs:
                n -= 1          # trailing zero padding of ours (the original's neighbour may sit there)
            n = max(n, 4)
        return max(n, 1)

    def resolve_data(self, vo, vn, width):
        wo, wn = is_writable(self.O.pe, vo), is_writable(self.N.pe, vn)
        if wo != wn:
            return 'FAIL', 'kind', 'writable / read-only mismatch'
        indexed = width is not None and width < 0
        if indexed:
            width = -width
        n = self.data_extent(vn, None if indexed else width)
        key = ('d', vo, vn, n, self.paired)
        if key in self.memo:
            r = self.memo[key]
        else:
            self.memo[key] = ('OK', 'data', '')
            r = self.compare_range(vo, vn, n, n, code=False)
            if r[0] == 'FAIL' and indexed:
                # a biased table base: the table is the next object of ours (at most 0x100 above)
                nx = self.N.data_end(vn)
                while nx is not None and nx - vn <= 0x100:
                    k = nx - vn
                    m = self.data_extent(nx, None)
                    r2 = self.compare_range(vo + k, vn + k, m, m, code=False)
                    if r2[0] == 'OK' and m >= 8 and (self.N.pe.read(nx, m) or b'').strip(b'\0'):
                        r = ('OK', 'rdata-biased', '')
                        break
                    nx = self.N.data_end(nx)
            if r[0] == 'FAIL' and width is None and self.paired:
                # a pointer used as a value in FUNC-EQ code (a loop's start / end pointer into a table,
                # started one element later on one side): the same bytes 16 before or after, within 16
                for delta in range(-16, 20, 4):
                    for lo in (-16, 0):
                        bo = self.O.masked(vo + delta + lo, 16)
                        if bo == self.N.masked(vn + lo, 16) and bo.strip(b'\0'):
                            r = ('OK', 'rebased', '')
                            break
                    if r[0] == 'OK':
                        break
            if r[0] == 'FAIL' and indexed and self.paired:
                # FUNC-EQ code may index the same table with a differently biased register (a 1-based
                # index on one side): find our table (the first non-trivial object from vn on) in the
                # original within +-0x100 bytes of the same place
                t = vn
                while r[0] == 'FAIL' and t is not None and t - vn <= 0x100:
                    m = self.data_extent(t, None)
                    if m >= 8 and (self.N.pe.read(t, m) or b'').strip(b'\0'):
                        for delta in range(-0x100, 0x104, 4):
                            if self.compare_range(vo + (t - vn) + delta, t, m, m, code=False)[0] == 'OK':
                                r = ('OK', 'table-rebased', '')
                                break
                    t = self.N.data_end(t)
            if r[0] == 'FAIL' and width is None and not wn:
                # an address used as a value (a loop's end pointer, a table base): the operand width is
                # unknown; 4 bytes and the original's own extent decide
                r2 = self.compare_range(vo, vn, 4, 4, code=False)
                if r2[0] == 'OK' and self.O.pe.read(vo, 4) != b'\0\0\0\0':
                    r = ('WEAK', 'rdata4', 'only 4 bytes equal: ' + r[2])
            self.memo[key] = r
        if r[0] == 'FAIL':
            return r[0], 'wdata' if wn else 'rdata', r[2]
        if wn:
            s, d = self.N.data_object(vn)
            if self.record:
                self.wpairs.append((vo, s, d))
                self.wwhere.setdefault((s, vo - d), set()).add(self.cur)
            init = (self.N.pe.read(vn, n) or b'').strip(b'\0')
            return ('OK', 'wdata', '') if init else ('OK', 'wzero', '')
        return r[0], 'rdata', r[2]

    # ------------------------------------------------------------------ functions
    def targets(self, side, va, n):
        insn = decode(side, va, n)
        out = []
        for off in side.relocs_in(va, n):
            out.append((off, side.pe.u32(va + off), width_at(insn, off)))
        for o, sz, mnem, rf, tgt, ops in insn:
            if rf is not None and not va <= tgt < va + n:
                out.append((o, tgt, None))
        return [t for t in out if not va <= t[1] < va + n]

    def check_exports(self):
        """exported CODE the reports do not annotate (header inlines a dllexport class emits: copy ctors,
        operator=, inline accessors), paired by export name and compared whole (walk)"""
        out = []
        for name, (ordn, vo) in sorted(self.O.pe.exports.items()):
            if vo in self.status or not self.O.pe.is_code(vo) or name not in self.N.pe.exports:
                continue
            vn = self.N.pe.exports[name][1]
            if not self.N.pe.is_code(vn):
                continue
            self.ncheck += 1
            self.cur = vo
            n = code_extent(self.N, vn)
            res = {'address': '%08x' % vo, 'symbol': name, 'status': 'EXPORT', 'ours': '%08x' % vn,
                   'issues': [], 'mode': 'export', 'targets': len(self.targets(self.N, vn, n))}
            r = self.walk(vo, vn, n)
            if r[0] != 'OK':
                rv = self.reviewed.get(vo)
                if rv and rv.get('ours') == name:
                    r = ('OK', 'reviewed', '')
                else:
                    res['issues'].append((r[0], 'export', r[2]))
            out.append(res)
        return out

    def check_function(self, ova):
        st = self.status[ova]
        names = self.syms.get(ova, [])
        fs = (self.feq.get('%08x' % ova) or {}).get('symbol')
        if st == 'FUNC-EQ' and fs:
            names = [fs] + [x for x in names if x != fs]     # the pair the proof compared
        cands = []
        for x in names:
            v = self.N.by_name.get(x)
            if v is not None and v not in [c[0] for c in cands]:
                cands.append((v, x))
        if not cands:
            res = {'address': '%08x' % ova, 'symbol': names[0] if names else '', 'status': st, 'issues': []}
            res['issues'].append(('SKIP', 'none', 'not in our map (inlined / discarded)'))
            return res
        self.ncheck += 1
        if st == 'MATCH' or len(cands) == 1:
            return self.check_pair(ova, cands[0][0], cands[0][1], st)
        # a FUNC-EQ address with two names of ours (the report's annotation and the record's symbol, one of
        # them a binding artefact: CameraManager's ??_G records, SimData's CCountry ones): the closer pair
        best = None
        for v, x in cands:
            saved = (list(self.wpairs), dict(self.wwhere))
            r = self.check_pair(ova, v, x, st)
            key = (sum(1 for i in r['issues'] if i[0] == 'FAIL'), sum(1 for i in r['issues'] if i[0] != 'OK'))
            if best is None or key < best[0]:
                best = (key, r)
            self.wpairs, self.wwhere = saved
        best[1]['candidates'] = [x for v, x in cands]
        return best[1]

    def check_pair(self, ova, nva, sym, st):
        res = {'address': '%08x' % ova, 'symbol': sym, 'status': st, 'issues': []}
        res['ours'] = '%08x' % nva
        size = self.size.get(ova) or code_extent(self.O, ova)
        nsize = code_extent(self.N, nva)
        self.cur = ova
        if st == 'MATCH':
            # (our map extent may be shorter: EH funclets / folded neighbours inside the original's size)
            key = ('c', ova, nva)
            prior = self.memo.get(key)
            self.memo[key] = ('OK', 'code', '')        # while in progress (recursion)
            r = self.compare_range(ova, nva, size, size, code=True)
            # the real result for callers checked later (never the presumption: a caller of a FAILing
            # function must see it fail), unless an earlier walk already decided it
            self.memo[key] = prior if prior is not None else r
            if r[0] != 'OK':
                tw = self.find_twin(ova, nva, size)
                tn = self.find_twin_ours(ova, nva, size) if tw is None else None
                if tn is not None:
                    res['twin_ours'] = '%08x' % tn
                    res['issues'].append(('NOTE', 'twin', 'the annotation names the wrong one of byte-identical '
                                          'functions: the original matches our %s (%08x) completely' % (
                                              self.nname(tn), tn)))
                elif tw is not None:
                    res['twin'] = '%08x' % tw
                    res['issues'].append(('NOTE', 'twin', 'the annotation sits on a byte-identical twin: ours matches '
                                          'the original %08x (%s) completely (targets included)' % (
                                              tw, self.oname(tw))))
                else:
                    res['issues'] += self.all_issues(ova, nva, size)
            res['mode'] = 'aligned'
            res['targets'] = len(self.targets(self.N, nva, size))
            return res
        # FUNC-EQ: pair the targets.  A DIFF report's size is OUR compiled size: the original's extent is up
        # to its next annotated function (trailing padding trimmed)
        cs = self.code_starts_o()
        i = bisect.bisect_right(cs, ova)
        if i < len(cs):
            end = cs[i]
            b = self.O.pe.read(ova, end - ova) or b''
            k = len(b)
            while k > 1 and b[k - 1] in PAD:
                k -= 1
            if 0 < k <= CAP_CODE:
                size = k
        res['mode'] = 'paired'
        self.paired = True
        self.record = False     # the image's data pairs come from the aligned (MATCH) functions only
        to, tn = self.targets(self.O, ova, size), self.targets(self.N, nva, nsize)
        res['targets'] = max(len(to), len(tn))
        lone_o, lone_n = self.pair(to, tn, ova, nva, size, nsize, res)
        # inlining differences: a call on one side whose callee's targets are on the other (our compiler
        # inlined what the original called, or the reverse): expand the lone in-image calls by their callees'
        # targets and pair again (two levels)
        for depth in range(2):
            if not (lone_o and lone_n):
                break
            eo, en = self.expand(self.O, lone_o), self.expand(self.N, lone_n)
            if eo == lone_o and en == lone_n:
                break
            lone_o, lone_n = self.pair(eo, en, ova, nva, size, nsize, res)
        # a target on ONE side only is a code difference the FUNC-EQ proof covers (a folded constant, a
        # call our compiler inlined): NOTE.  Targets left on BOTH sides may be a wrong target: FAIL.
        # A lone target that resolves to one the other side uses elsewhere (an import called directly on
        # one side and through a register on the other: a different use count) is no wrong target.
        def dup(lst, other_side_all, ours):
            out = []
            for t in lst:
                ok = False
                for u in other_side_all:
                    a, b = (u[1], t[1]) if ours else (t[1], u[1])
                    if self.resolve(a, b, ova, nva, size, nsize, t[2] if t[2] is not None else u[2])[0] == 'OK':
                        ok = True
                        break
                if not ok:
                    out.append(t)
            return out
        lone_n, lone_o = dup(lone_n, to, True), dup(lone_o, tn, False)
        # Read-only constants (a folded x*0.5*pi/180, a float vs a double 0.0) are a code difference the
        # proof covers: NOTE.
        self.paired = False
        self.record = True

        def const(side, va):
            return not side.pe.is_code(va) and not is_writable(side.pe, va) and side.in_image(va) and \
                not side.imp(va)
        hard_n = [t for t in lone_n if not const(self.N, t[1])]
        hard_o = [t for t in lone_o if not const(self.O, t[1])]
        for offn, b, w in lone_n:
            v = 'FAIL' if hard_n and hard_o and (offn, b, w) in hard_n else 'NOTE'
            res['issues'].append((v, 'unpaired', 'ours +%#x %s: no original target resolves to it' % (
                offn, self.nname(b))))
        for offo, a, w in lone_o:
            v = 'FAIL' if hard_n and hard_o and (offo, a, w) in hard_o else 'NOTE'
            res['issues'].append((v, 'unpaired', 'original +%#x %s: no target of ours resolves to it' % (
                offo, self.oname(a))))
        return res

    def expand(self, side, lone):
        out = []
        for off, va, w in lone:
            if side.pe.is_code(va) and side.in_image(va) and not side.imp(va):
                n = self.size.get(va) if side is self.O else None
                n = n or code_extent(side, va)
                sub = self.targets(side, va, n)
                if len(sub) <= 24:          # small callees only (inline candidates)
                    out += [(off, t, tw) for o2, t, tw in sub]
                    continue
                out.append((off, va, w))
            else:
                out.append((off, va, w))
        return out

    def pair(self, to, tn, ova, nva, size, nsize, res):
        """pair the target lists greedily; returns the unpaired (lone_o, lone_n) [(off, va, width)]"""
        used = set()
        lone_n = []
        known = self.wtable()
        for offn, b, w in tn:
            best = None
            for i, (offo, a, wo) in enumerate(to):
                if i in used:
                    continue
                r = self.resolve(a, b, ova, nva, size, nsize, w if w is not None else wo)
                if r[0] == 'FAIL' and self.fconst_equal(a, wo, b, w):
                    r = ('OK', 'fconst', '')
                if r[0] == 'FAIL':
                    continue
                score = 3 if r[0] == 'OK' else 1
                if r[1] in ('wdata', 'wzero'):
                    s, d = self.N.data_object(b)
                    kb = known[0].get(s)
                    ko = known[1].get(a - d)
                    if kb is not None or ko is not None:
                        if kb != a - d or ko != s:
                            continue                     # contradicts the image's pairs
                    elif r[1] == 'wzero':
                        # a new zero pair: the layout decides: a MATCH-paired object of the same object
                        # file of ours with the same original - ours distance
                        c, _ = self.N.containing(s)
                        ob = self.N.obj.get(c)
                        dl = (a - d) - s
                        if ob and ob != '<common>' and dl in self.obj_deltas().get(ob, ()):
                            score = 3
                            r = ('OK', 'wlayout', '')
                        else:
                            score = 2
                            r = ('WEAK', 'wzero-new', 'zero-initialised data no MATCH function pairs (orig %08x)' % a)
                if best is None or score > best[2]:
                    best = (i, r, score)
                    if score == 3 and not r[1].startswith('w'):
                        break
            if best is None:
                lone_n.append((offn, b, w))
            else:
                used.add(best[0])
                if best[1][0] == 'WEAK':
                    res['issues'].append(('WEAK', best[1][1], 'ours +%#x %s: %s' % (offn, self.nname(b),
                                                                                    best[1][2])))
        return [t for i, t in enumerate(to) if i not in used], lone_n

    def fconst_equal(self, a, wa, b, wb):
        """an x87 constant read as float on one side and as double on the other, with the same value"""
        wa, wb = abs(wa or 0), abs(wb or 0)
        if wa == wb or {wa, wb} - {4, 8}:
            return False
        if is_writable(self.O.pe, a) or is_writable(self.N.pe, b) or self.O.pe.is_code(a) or self.N.pe.is_code(b):
            return False
        ra, rb = self.O.pe.read(a, wa), self.N.pe.read(b, wb)
        if not ra or not rb or len(ra) != wa or len(rb) != wb:
            return False
        va = struct.unpack('<f' if wa == 4 else '<d', ra)[0]
        vb = struct.unpack('<f' if wb == 4 else '<d', rb)[0]
        return va == vb

    def obj_deltas(self):
        """{our object file: {original - ours distance}} of the writable pairs the MATCH functions made"""
        if getattr(self, '_od_n', None) != len(self.wpairs):
            od = {}
            for vo, s, d in self.wpairs:
                c, _ = self.N.containing(s)
                ob = self.N.obj.get(c)
                if ob:
                    od.setdefault(ob, set()).add((vo - d) - s)
            self._od, self._od_n = od, len(self.wpairs)
        return self._od

    def wtable(self):
        """({our object start: original base}, {original base: our object start}) of the pairs so far"""
        a, b = {}, {}
        for vo, s, d in self.wpairs:
            a.setdefault(s, vo - d)
            b.setdefault(vo - d, s)
        return a, b

    def all_issues(self, ova, nva, size):
        """every unresolved target of an aligned function (not only the first)"""
        out = []
        insn = decode(self.N, nva, size)
        rel = [r for _, _, _, r, _, _ in insn if r is not None]
        mo, mn = self.O.masked(ova, size, rel), self.N.masked(nva, size, rel)
        if mo != mn or self.O.relocs_in(ova, size) != self.N.relocs_in(nva, size):
            r = self.compare_range(ova, nva, size, size, code=True)
            return [(r[0], r[1], r[2])]
        for off in self.N.relocs_in(nva, size):
            a, b = self.O.pe.u32(ova + off), self.N.pe.u32(nva + off)
            r = self.resolve(a, b, ova, nva, size, size, width_at(insn, off))
            if r[0] != 'OK':
                out.append((r[0], r[1], '+%#x %s -> %s: %s' % (off, self.oname(a), self.nname(b), r[2])))
        for o, sz, mnem, rf, tgt, ops in insn:
            if rf is None:
                continue
            a = (ova + o + sz + struct.unpack('<i', self.O.pe.read(ova + rf, 4))[0]) & 0xffffffff
            r = self.resolve(a, tgt, ova, nva, size, size)
            if r[0] != 'OK':
                out.append((r[0], r[1], '+%#x %s %s -> %s: %s' % (o, mnem, self.oname(a), self.nname(tgt), r[2])))
        return out

    # ------------------------------------------------------------------ writable data, image-wide
    def data_consistency(self):
        """CONFLICT / ORDER issues of the writable pairs: [(vo, our name, text)]"""
        out = []
        base_of = {}                 # our symbol start -> {original base}
        at = {}                      # original va -> {(our start, delta)}
        for vo, s, d in self.wpairs:
            base_of.setdefault(s, set()).add(vo - d)
            at.setdefault(vo, set()).add((s, d))
        for s, bases in base_of.items():
            if len(bases) > 1:
                out.append((min(bases), self.nname(s), 'CONFLICT: our %s pairs with original %s' % (
                    self.nname(s), ', '.join('%08x' % b for b in sorted(bases)))))
        for vo, ss in at.items():
            if len({s for s, d in ss}) > 1:
                out.append((vo, '', 'CONFLICT: original %08x pairs with our %s' % (
                    vo, ', '.join(self.nname(s + d) for s, d in sorted(ss)))))
        # order: per (original section, our section), the pairs sorted by our address must ascend in the
        # original's; pairs off the longest ascending chain are reported
        groups = {}
        for s, bases in base_of.items():
            if len(bases) != 1:
                continue
            b = next(iter(bases))
            # per section and per OBJECT of ours (the link order of libraries' objects may differ: Intro's
            # statically linked CRT); the object of an unnamed address is that of the name below it
            so, sn = self.O.pe.section_of(b), self.N.pe.section_of(s)
            c, _ = self.N.containing(s)
            if self.N.obj.get(c) == '<common>':
                continue            # COMMON symbols: the linker's own order, not the objects'
            groups.setdefault((so and so[0], sn and sn[0], self.N.obj.get(c)), []).append((s, b))
        for g, lst in groups.items():
            lst.sort()
            seq = [b for s, b in lst]
            keep = lis(seq)
            for i, (s, b) in enumerate(lst):
                if i not in keep:
                    out.append((b, self.nname(s), 'ORDER: our %s (%08x) pairs with original %08x, out of the '
                                'original order of its section %s' % (self.nname(s), s, b, g[0])))
        self.wcounts = {'pairs': len(self.wpairs), 'symbols': len(base_of)}
        return out


LIB_OBJ = re.compile(r'^(libcmt|msvcrt|libcpmt|msvcprt|oldnames|uuid|kernel32|user32|gdi32|advapi32|ole32|'
                     r'oleaut32|winmm|dxguid|d3dx9|d3d9|dsound|dinput8|strmiids|quartz|libc|libcp|vfw32|'
                     r'shell32|comdlg32|ws2_32|wsock32|version|ddraw|dxerr9|amstrmid|strmbase)[^:]*:', re.I)
GEN_NAME = re.compile(r'^(\?\?_[GEDR]|\?\?__[EF]|_\$E|\$L|\$LN|__ehhandler|__unwindfunclet|__catch|\[thunk\]|'
                      r'__tryblocktable|__unwindtable|\?\?_7|\?\?_C@)')


def classify_ours(name, lib):
    if ':' in (lib or '') or LIB_OBJ.match(lib or ''):
        return 'library'            # from a .lib (libcmt:..., msvcrt:..., an SDK import library)
    if GEN_NAME.match(name):
        return 'compiler-generated'
    if name.startswith('?') and ('@std@@' in name or '?$' in name):
        return 'template / STL instance'
    return 'game code'


def coverage(ck):
    """(ours_unbound, orig_unbound): our map functions no annotation / walk pairs with an original address,
    and the original's function starts no annotation / walk pairs with ours"""
    bound_n = set(getattr(ck, 'bound_ours', ()))
    for va, ns in ck.N.pe.names.items():
        if any(n in ck.pin for n in ns):
            bound_n.add(va)
    bound_o = set(ck.status) | set(getattr(ck, 'bound_orig', ()))
    for k, r in ck.memo.items():
        if k[0] == 'c' and r[0] == 'OK':
            bound_o.add(k[1])
            bound_n.add(k[2])
    for vo, rv in ck.reviewed.items():
        bound_o.add(vo)
        if rv.get('ours') in ck.N.by_name:
            bound_n.add(ck.N.by_name[rv['ours']])
    # our functions by start (the map's 'f' symbols; several names at one start: ICF)
    starts = {}
    for va, n, lib in ck.nfuncs:
        starts.setdefault(va, []).append((n, lib))
    ours = []
    for va, lst in sorted(starts.items()):
        if va in bound_n or ck.N.imp(va):
            continue
        n, lib = lst[0]
        ours.append(('%08x' % va, n, lib, classify_ours(n, lib), len(lst)))
    # the original's function starts: code_starts_o + every rel32 call target of a linear sweep of .text that
    # sits after padding / a ret (a function start), not inside an annotated function
    cs = set(ck.code_starts_o())
    for s in ck.O.pe.sections:
        if not s[3] & check_dll.SCN_EXEC:
            continue
        code = ck.O.pe.read(s[1], min(s[2], s[5])) or b''
        for i in range(len(code) - 5):
            if code[i] == 0xe8:
                t = (s[1] + i + 5 + struct.unpack_from('<i', code, i + 1)[0]) & 0xffffffff
                if s[1] <= t < s[1] + len(code) and t - s[1] > 0 and code[t - s[1] - 1] in (0xcc, 0xc3, 0x90) \
                        and (t & 3) == 0:
                    cs.add(t)
    ann = sorted((va, ck.size.get(va) or 1) for va in ck.status)
    akeys = [a for a, n in ann]
    orig = []
    nmasked = {}                        # our functions: extent -> [(va, masked bytes, rel32 offsets)]
    for va in sorted(starts, key=lambda v: v in bound_n):       # the unbound ones first
        e = code_extent(ck.N, va)
        insn = decode(ck.N, va, e)
        rel = [r for _, _, _, r, _, _ in insn if r is not None]
        nmasked.setdefault(e, []).append((va, ck.N.masked(va, e, rel), rel))
    for c in sorted(cs):
        if c in bound_o or ck.O.imp(c):
            continue
        i = bisect.bisect_right(akeys, c) - 1
        if i >= 0 and c < ann[i][0] + ann[i][1]:
            continue                    # inside an annotated function (a funclet / an interior label)
        if i >= 0 and ck.status.get(ann[i][0]) != 'MATCH':
            # a DIFF report's size is ours: inside the original's own extent of that function?
            prev = ann[i][0]
            b = ck.O.pe.read(prev, c - prev) or b''
            if c - prev < CAP_CODE and not re.search(b'\xc3\xcc|\xc2..\xcc|\xcc\xcc\xcc', b, re.S):
                continue
        first = next(iter(MD.disasm(ck.O.pe.read(c, 16) or b'', c)), None)
        if first is not None and re.search(r'\[ebp [-+]', first.op_str) and first.mnemonic != 'push':
            continue                    # an SEH filter / handler funclet (reads the frame before any push ebp)
        if (ck.O.pe.read(c, 4) or b'') == b'\x33\xc0\x40\xc3':
            continue                    # an SEH filter returning EXCEPTION_EXECUTE_HANDLER
        ext = code_extent_o(ck, c)
        twin = None
        head = ck.O.masked(c, 2)
        cands = []
        for e, lst in nmasked.items():
            for va, mb, rel in lst:
                if e >= 2 and mb[:2] != head and not any(r < 2 for r in rel):
                    continue
                if mb == ck.O.masked(c, e, rel):
                    cands.append(va)
        for va in cands:                # the byte-identical one whose targets resolve too
            if ck.walk(c, va)[0] == 'OK':
                twin = va
                break
        if twin is None and cands:
            twin = cands[0]
        where = 'after the last annotated function (the CRT / library tail)' if c > akeys[-1] else \
            'between annotated functions'
        if twin:
            r = ck.walk(c, twin)
            where += '; twin %s' % ('verified (targets resolved)' if r[0] == 'OK' else 'DIFFERS: ' + r[2][:200])
        orig.append(('%08x' % c, ext, ck.oname(c), ('%08x %s' % (twin, sorted(ck.N.pe.names.get(twin, ['?']))[0]))
                     if twin else '', where))
    return ours, orig


def code_extent_o(ck, va):
    """the original's extent of the code at va: to the next known start, padding trimmed"""
    cs = ck.code_starts_o()
    i = bisect.bisect_right(cs, va)
    end = cs[i] if i < len(cs) else va + 0x100
    ann = [a for a in ck.status if a > va]
    if ann:
        end = min(end, min(ann))
    end = min(end, va + CAP_CODE)
    b = ck.O.pe.read(va, end - va) or b''
    n = len(b)
    while n > 1 and b[n - 1] in PAD:
        n -= 1
    return n


def lis(seq):
    """indices of one longest strictly ascending subsequence"""
    tails, idx, prev = [], [], [-1] * len(seq)
    for i, x in enumerate(seq):
        k = bisect.bisect_left(tails, x)
        if k == len(tails):
            tails.append(x)
            idx.append(i)
        else:
            tails[k] = x
            idx[k] = i
        prev[i] = idx[k - 1] if k else -1
    out, i = set(), idx[-1] if idx else -1
    while i >= 0:
        out.add(i)
        i = prev[i]
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('--new')
    ap.add_argument('--out', default=DEFAULT_OUT)
    ap.add_argument('--orig')
    ap.add_argument('--status', default='BOTH', choices=('MATCH', 'FUNCEQ', 'BOTH', 'ALL'))
    ap.add_argument('--addr')
    ap.add_argument('-v', action='store_true')
    ap.add_argument('--pair', nargs=2, metavar=('VO', 'VN'), help='resolve one target pair and explain')
    ap.add_argument('--wdump',action='store_true', help='print the writable-data pair table')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    rec = dll_recipes.RECIPES[a.image]
    new = a.new or os.path.join(a.out, a.image, rec['dll'])
    src = a.orig or rec['original']
    tmp = tempfile.mkdtemp(prefix='callcheck_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        ck = Checker(a.image, new, copy, a.v)
        if a.pair:
            vo, vn = int(a.pair[0], 16), int(a.pair[1], 16)
            for w in (None, 4, -4):
                print('width %s: %s' % (w, ck.resolve(vo, vn, 0, 0, 0, 0, w)))
            return 0
        want = {'MATCH':('MATCH',), 'FUNCEQ': ('FUNC-EQ',), 'BOTH': ('MATCH', 'FUNC-EQ')}.get(a.status)
        addrs = sorted(va for va, st in ck.status.items() if want is None or st in want)
        if a.addr:
            sel = {int(x, 16) for x in a.addr.split(',')}
            addrs = [x for x in addrs if x in sel]
        # MATCH first: their data pairs are the reference the FUNC-EQ functions' pairing uses
        addrs.sort(key=lambda va: (ck.status[va] != 'MATCH', va))
        results = [ck.check_function(va) for va in addrs]
        if not a.addr and a.status in ('BOTH', 'ALL'):
            results += ck.check_exports()
        results.sort(key=lambda r: r['address'])
        ck.bound_ours = {int(r['ours'], 16) for r in results if r.get('ours')}
        ck.bound_orig = {int(r['address'], 16) for r in results}
        dcons = ck.data_consistency()
        if a.wdump:
            for s, vo in sorted({(s, vo - d) for vo, s, d in ck.wpairs}):
                print('WPAIR ours %08x %-40s orig %08x  delta %+#x  in %s' % (
                    s, ck.nname(s)[:40], vo, vo - s, ' '.join(
                        ck.syms.get(f, ['%08x' % f])[0][:40] for f in sorted(ck.wwhere.get((s, vo), ())))[:300]))
        nf = nw = ns = nn = 0
        ntg = nun = 0
        for r in results:
            fails = [i for i in r['issues'] if i[0] == 'FAIL']
            weaks = [i for i in r['issues'] if i[0] == 'WEAK']
            notes = [i for i in r['issues'] if i[0] == 'NOTE']
            skips = [i for i in r['issues'] if i[0] == 'SKIP']
            nf += bool(fails)
            nw += bool(weaks) and not fails
            nn += bool(notes) and not fails
            ns += bool(skips)
            ntg += r.get('targets', 0)
            nun += len(fails)
            for i in fails + notes + (weaks + skips if a.v else []):
                print('%s %s %s [%s, ours %s] %s: %s' % (i[0], r['address'], r['symbol'][:90], r['status'],
                                                        r.get('ours', '-'), i[1], i[2]))
        for vo, nm, text in dcons:
            print('DATA %08x %s' % (vo, text))
        cov_n, cov_o = coverage(ck) if a.status in ('BOTH', 'ALL') and not a.addr else ([], [])
        kinds = {}
        for va, n, lib, kind, nnames in cov_n:
            kinds[kind] = kinds.get(kind, 0) + 1
            if kind not in ('library',) or a.v:
                print('UNBOUND-OURS %s %s [%s] %s%s' % (va, n[:100], lib, kind, (' (+%d ICF names)' % (nnames - 1))
                                                         if nnames > 1 else ''))
        for va, ext, nm, twin, where in cov_o:
            print('UNBOUND-ORIG %s %#x bytes %s%s [%s]' % (va, ext, nm[:80], ('  = ours ' + twin[:110]) if twin else
                                                           '  (no byte-identical function of ours)', where))
        counts_cov = {'ours_unbound': kinds, 'orig_unbound': len(cov_o),
                      'orig_unbound_with_twin': sum(1 for x in cov_o if x[3])}
        counts = {'checked': ck.ncheck, 'not_in_map': ns, 'targets': ntg, 'unresolved': nun, 'fail': nf,
                  'weak': nw, 'note': nn, 'pairs': len(ck.memo), 'wdata_refs': ck.wcounts['pairs'],
                  'wdata_symbols': ck.wcounts['symbols'], 'data_issues': len(dcons)}
        print('%s: %d functions checked (%d not in our map), %d targets, %d unresolved in %d functions (FAIL), '
              '%d WEAK only, %d NOTE only; %d target pairs resolved recursively; writable data: %d references '
              'to %d objects, %d CONFLICT/ORDER' % (
                  a.image, ck.ncheck, ns, ntg, nun, nf, nw, nn, len(ck.memo), ck.wcounts['pairs'],
                  ck.wcounts['symbols'], len(dcons)))
        print('%s coverage: our functions no annotation binds: %s; original function starts with no binding: '
              '%d (%d with a byte-identical function of ours)' % (
                  a.image, ', '.join('%d %s' % (v, k) for k, v in sorted(kinds.items())) or '0',
                  len(cov_o), counts_cov['orig_unbound_with_twin']))
        counts.update(counts_cov)
        if a.json:
            with open(a.json, 'w') as f:
                json.dump({'image': a.image, 'new': new, 'functions': results,
                           'data': [{'orig': '%08x' % v, 'ours': n, 'text': t} for v, n, t in dcons],
                           'unbound_ours': cov_n, 'unbound_orig': cov_o,
                           'counts': counts}, f, indent=1)
        dfail = [d for d in dcons if 'CONFLICT' in d[2]]
        return 1 if nf or dfail else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
