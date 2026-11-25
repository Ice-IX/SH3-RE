r"""h6.py: the P6 harness (docs/dll-rebuild/P6.md) on top of re/tools/emucheck.py, used as a library by
cases6.py.  Hand-made objects in generated memory (Mem.obj: fields at fixed addresses, every other byte stays
emucheck's per-case generated content, so floats vary per case) and hand-made vtables whose methods are named
with decorated names (return kind / convention for the stub: a float method returns st0) and given their
callee-pop counts (thiscall virtuals pop their arguments; emucheck cannot know that for an indirect target).
Every run records its block edges (kbool/sitecustomize.py) when H6_COV names a log file.
"""
import importlib.util
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402

NEW = os.environ.get('H6_NEW', os.path.join(ROOT, '..', 'build', 'p6', 'all', 'sh3collisions', 'SH3Collisions.act'))
ORIG = dll_recipes.RECIPES['sh3collisions']['original']
_COV = None


def cov_start(log, orig_copy):
    """Load kbool/sitecustomize.py (the block-edge recorder) for this process."""
    global _COV
    if _COV:
        return
    os.environ['BRANCHCOV_LOG'] = log
    os.environ['BRANCHCOV_ORIG'] = orig_copy
    os.environ['BRANCHCOV_NEW'] = NEW
    spec = importlib.util.spec_from_file_location('kbool_sitecustomize',
                                                  os.path.join(ROOT, 'experiments', 'kbool', 'sitecustomize.py'))
    _COV = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(_COV)


_SIDES = None


def sides():
    global _SIDES
    if _SIDES is None:
        import shutil
        import tempfile
        tmp = tempfile.mkdtemp(prefix='h6_')
        copy = os.path.join(tmp, os.path.basename(ORIG))
        shutil.copyfile(ORIG, copy)
        _SIDES = (E.Side('original', copy, image='sh3collisions'),
                  E.Side('new', NEW, map_path=os.path.splitext(NEW)[0] + '.map'))
    return _SIDES


def operand_at(func, off, off_new=None):
    """(original, ours) value of the last 4-byte operand of the instruction at FUNC+off on both sides (a
    call / push target at the same offset of a common prologue)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva, _, _ = E.find_function(func, orig, new, 'sh3collisions')
    out = []
    for side, va, o in ((orig, ova, off), (new, nva, off if off_new is None else off_new)):
        ins = next(md.disasm(side.pe.read(va + o, 16), va + o))
        v = int(ins.op_str.split()[-1].strip('[]'), 0) if ins.mnemonic in ('push', 'call') else None
        out.append(v)
    return tuple(out)


_VT = None


def vtable_names():
    """--name pairs for every vftable the code of both images stores (check_dll's code_data_refs), paired by
    the identities of their slot targets (equal tuples, unique on both sides), so stored vptrs compare by name
    whether or not the original names the table (only its exported ones are named)."""
    global _VT
    if _VT is not None:
        return _VT
    import check_dll
    orig, new = sides()
    tabs = []
    for side in (orig, new):
        d = {}
        for va in side.pe.code_data_refs():
            slots = check_dll.vft_slots(side.pe, va)
            if not slots:
                continue
            d[va] = [None if any(n.startswith('code:') for n in side.identity(t)) else
                     {n.lstrip('~') for n in side.identity(t)} for t in slots]
        tabs.append(d)

    def compatible(a, b):
        known = 0
        for x, y in zip(a, b):
            if x is None or y is None:
                continue
            if not (x & y):
                return False
            known += 1
        return len(a) == len(b) and known >= max(1, len(a) // 2)

    cand = {va: [nb for nb, b in tabs[1].items() if compatible(a, b)] for va, a in tabs[0].items()}
    rev = {}
    for va, cs in cand.items():
        for c in cs:
            rev.setdefault(c, []).append(va)
    out = []
    for va, cs in cand.items():
        if len(cs) == 1 and len(rev[cs[0]]) == 1:
            on, nn = orig.pe.names.get(va), new.pe.names.get(cs[0])
            if on and nn and on & nn:
                continue                    # already the same name on both sides
            # '#' sorts before '?' / '_': the Translator takes an address's first name in sorted order
            name = '#vft_%08x' % va
            out.append((name, va, cs[0]))
    _VT = out
    return out


def vtables_in(func):
    """--name pairs for the vftables FUNC stores on both sides that vtable_names leaves unpaired (ambiguous
    globally): paired by slot compatibility among the tables this function stores on each side."""
    import check_dll
    orig, new = sides()
    ova, nva, _, _ = E.find_function(func, orig, new, 'sh3collisions')
    done = {o for n, o, w in vtable_names()} | {w for n, o, w in vtable_names()}
    sets = []
    for side, va in ((orig, ova), (new, nva)):
        refs = side.pe.code_data_refs()
        end = side.extent(va)
        vs = []
        for a in range(va, end - 3):
            if a in side.pe.relocs:
                v = side.pe.u32(a)
                if v in refs and v not in done and v not in vs:
                    vs.append(v)
        sets.append([(v, [None if any(n.startswith('code:') for n in side.identity(t)) else
                          {n.lstrip('~') for n in side.identity(t)} for t in check_dll.vft_slots(side.pe, v)])
                     for v in vs])
    out = []
    for v, a in sets[0]:
        cs = [w for w, b in sets[1] if len(a) == len(b) and all(x is None or y is None or (x & y)
                                                                  for x, y in zip(a, b))]
        if len(cs) == 1:
            nn = new.pe.names.get(cs[0])
            out.append(('#vft_%08x' % v, v, cs[0]))
    return out


def pair_all(func, prefix=None):
    """--name pairs for every relocated operand of FUNC that is not code (vftables, string literals, statics),
    paired by order of first appearance; only when both sides have the same count (else [])."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva, _, _ = E.find_function(func, orig, new, 'sh3collisions')
    out = []
    for side, va in ((orig, ova), (new, nva)):
        end = side.extent(va)
        code = side.pe.read(va, end - va) or b''
        seen = []
        for ins in md.disasm(code, va):
            for off in range(ins.size - 3):
                a = ins.address + off
                if a in side.pe.relocs:
                    v = struct.unpack_from('<I', code, a - va)[0]
                    if v in side.pe.iat or side.pe.is_code(v) or v in side.pe.code_data_refs():
                        continue        # (vftables: vtable_names pairs them by slot identity)
                    if v not in seen:
                        seen.append(v)
            if ins.mnemonic == 'int3':
                break
        out.append(seen)
    if len(out[0]) != len(out[1]):
        print('pair_all %s: %d vs %d operands, not paired' % (func, len(out[0]), len(out[1])))
        return []
    p = prefix or ('op_%s' % func)
    return [('%s_%d' % (p, i), o, n) for i, (o, n) in enumerate(zip(out[0], out[1]))]


def data_operands(func):
    """[(original va, our va)] of the relocated writable-data operands of FUNC, paired in order of first
    appearance (used to name a TU's unnamed statics on both sides: --name)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva, _, _ = E.find_function(func, orig, new, 'sh3collisions')
    out = []
    for side, va in ((orig, ova), (new, nva)):
        end = side.extent(va)
        code = side.pe.read(va, end - va) or b''
        seen = []
        for ins in md.disasm(code, va):
            for off in range(ins.size - 3):
                a = ins.address + off
                if a in side.pe.relocs:
                    v = struct.unpack_from('<I', code, a - va)[0]
                    for name, lo, vs, ch, rp, rn in side.pe.sections:
                        if lo <= v < lo + vs and ch & 0x80000000 and v not in seen:
                            seen.append(v)
            if ins.mnemonic == 'int3':
                break
        out.append(seen)
    return list(zip(out[0], out[1]))


def F(x):
    return ('f', x)


def B(x):
    return ('b', x)


def H(x):
    return ('h', x)


class Mem:
    """Hand-made memory for one run."""

    def __init__(self, base=0x60000000):
        self.next = base
        self.vnext = 0x6f000000
        self.pops = {}
        self.over = {}
        self.ident = {}

    def alloc(self, size=0x100):
        a = self.next
        self.next += (size + 0xff) & ~0xff
        return a

    def put(self, addr, fields):
        for off, v in fields.items():
            if isinstance(v, tuple):
                k, x = v
                b = {'f': lambda: struct.pack('<f', x), 'b': lambda: struct.pack('<B', x & 0xff),
                     'h': lambda: struct.pack('<H', x & 0xffff), 'd': lambda: struct.pack('<d', x),
                     'raw': lambda: x}[k]()
            else:
                b = struct.pack('<I', v & 0xffffffff)
            self.over[addr + off] = b
        return addr

    def obj(self, fields=None, size=0x200, vt=None):
        a = self.alloc(size)
        if vt is not None:
            self.put(a, {0: vt})
        return self.put(a, fields or {})

    def vtable(self, slots, n=48, prefix='V'):
        """slots: {index: (decorated name or short tag, pop bytes)}; a short tag `kind:name` makes a name:
        kind f (float thiscall), i (int thiscall), b (bool thiscall), v (void thiscall), p (pointer)."""
        vt = self.alloc(4 * n)
        for i in range(n):
            m = self.vnext
            self.vnext += 16
            self.over[vt + 4 * i] = struct.pack('<I', m)
            if i in slots:
                name, pop = slots[i]
                if ':' in name and not name.startswith('?'):
                    k, nm = name.split(':', 1)
                    ret = {'f': 'M', 'i': 'H', 'b': '_N', 'v': 'X', 'p': 'PAX'}[k]
                    name = '?%s@%s@@UAE%sXZ' % (nm, prefix, ret)
                self.ident[m] = name
                self.pops[m] = pop
        return vt


# Byte-sized (bool / char) stack arguments of stubbed callees: only the low byte is defined (cl pushes the
# whole register; the upper bytes are whatever the register held), so only it is compared.  {callee name or
# name fragment: [argument indices]}
BYTE_ARGS = {'SetDamage@CZoneStateV': [1], '?SetDamage@CZoneState@@UAEMM_NHM@Z': [1],
             '?ChangeParent@sObject@@QAEXPAU1@_N@Z': [1], 'RemoveChild@': [1, 2], 'Render@': [2],
             '?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z': [2], '?SetNetHierarchy@@YAXPAUsObject@@_N1@Z': [1, 2],
             'SetPosition@Rigid': [1], '?HitDamage@ColisionableObject@@QAEMPAUsRuntimeInstance@@0PAUSRayHit@@H@Z': [-1],
'?IsSubmerged@@YA_NPAUsObject@@I@Z': [], '?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': [2],
             '?RemoveChild@': [1, 2]}
_ORIG_COMPARE = E.compare


def _mask(res):
    for c in res.get('calls', []):
        names = ' '.join(sorted(c['callee']))
        for frag, idx in BYTE_ARGS.items():
            if frag in names:
                c['args'] = [a & 0xff if i in idx else a for i, a in enumerate(c['args'])]
                if -1 in idx and len(c['args']) > 1:
                    # HitDamage's second argument is never read by HitDamage (original 0x10003600: no access to
                    # [entry esp + 8]; the slot only carries whatever the caller's `zones` slot held)
                    c['args'][1] = 0


def _compare(t, ra, rb, ret_kind, ftol):
    _mask(ra)
    _mask(rb)
    return _ORIG_COMPARE(t, ra, rb, ret_kind, ftol)


E.compare = _compare

# emucheck's literal translation (read-only bytes that look like a C string are matched by content) also
# catches vftables whose first slot's bytes happen to be printable + NUL (e.g. `d\0` of 0x10006460): an
# address the harness named explicitly on both sides (NAMES: vftables, statics) keeps its name translation.
_ORIG_LITERAL = E.Translator.literal_to_new


def _literal_to_new(self, va, hit=None):
    names, d = self.orig.pe.containing(va)
    if d == 0 and any(n in _EXPLICIT for n in names):
        return None
    return _ORIG_LITERAL(self, va, hit)


_EXPLICIT = set()
E.Translator.literal_to_new = _literal_to_new


_MAPPED0 = list(E.MAPPED)


def run(func, mem=None, args='', ecx='', cases=60, fpcw=0x027f, follow=(), sets=(), names=(), ret_of=None,
        code=None, seed=1, ret='auto', ftol=0.0, max_insns=200000, regs=None, quiet=False, deref=0):
    mem = mem or Mem()
    E.OVERLAYS.clear()
    # a function-pointer variable import (?WriteMessage@@3P6AXPAD@ZA: `mov r, [IAT]; call [r]`): its fake
    # target holds its own address, so the indirect call is the import's call, not a jump into fill bytes
    # (emucheck maps the import region zero-filled, where OVERLAYS do not apply: the variable's page is
    # left out of MAPPED so that it is generated on first access, with this overlay)
    fpages = set()
    for side in sides():
        for n in side.pe.iat.values():
            if '@@3P6' in n:
                t = E.imp_target(n)
                E.OVERLAYS.setdefault(t, struct.pack('<I', t))
                E.IMPORT_POP.setdefault(n, 0)       # (P6AX...: a cdecl function pointer, caller cleans)
                fpages.add(t & ~0xfff)
    mapped = []
    for lo, hi in _MAPPED0:
        if lo == E.IMP_BASE:
            a = lo
            for p in sorted(fpages):
                if a < p:
                    mapped.append((a, p))
                a = p + 0x1000
            if a < hi:
                mapped.append((a, hi))
        else:
            mapped.append((lo, hi))
    E.MAPPED[:] = mapped
    E.OVERLAYS.update(mem.over)
    E.EXTRA_IDENT.clear()
    E.EXTRA_IDENT.update(mem.ident)
    E.SETS[:] = list(sets)
    E.NAMES[:] = list(names)
    _EXPLICIT.clear()
    _EXPLICIT.update(n for n, o, w in names)
    E.RET_OF.clear()
    E.RET_OF.update(ret_of or {})
    E.FOLLOW_SYMS[:] = list(follow)
    E.FIXED_REGS.clear()
    E.FIXED_REGS.update(regs or {})
    E.DLL_DIRS[:] = [os.path.dirname(os.path.dirname(os.path.abspath(NEW)))]
    E.DEREF = deref
    added = []
    for n, h in (code or {}).items():
        if n not in E.INTRINSICS:
            added.append(n)
        E.INTRINSICS[n] = bytes.fromhex(h)
    try:
        log = (lambda *a: None) if quiet else print
        return E.run(func, NEW, ORIG, 'sh3collisions', None, cases, seed, args, ecx, ret, ftol, 'mixed', max_insns,
                     dict(mem.pops), fpcw, 2, log)
    finally:
        for n in added:
            E.INTRINSICS.pop(n, None)
