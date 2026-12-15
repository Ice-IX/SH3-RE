r"""h9.py: the P9 harness (docs/dll-rebuild/P9.md; a copy of p6col/h6.py adapted to SH3Sim.act) on top of
re/tools/emucheck.py, used as a library by cases9.py.  Hand-made objects in generated memory (Mem.obj: fields at
fixed addresses, every other byte stays emucheck's per-case generated content, so floats vary per case) and
hand-made vtables whose methods are named with decorated names (return kind / convention for the stub: a float
method returns st0) and given their callee-pop counts (thiscall virtuals pop their arguments; emucheck cannot
know that for an indirect target).  Every run records its block edges (kbool/sitecustomize.py) when H9_COV
names a log file.

Environment: H9_NEW = our SH3Sim.act (build_dll.py sh3sim OUT; its .map next to it, the dependency builds in
OUT\deps\<image>).
"""
import importlib.util
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import check_dll  # noqa: E402  (the report reader, progress.select_reports until cleanup C10)
if os.environ.get('H9_PROGRESS'):      # p9b: a private ltcgmatch report tree (SH3MATCH_PROGRESS of ltcg.sh)
    check_dll.PROGRESS = os.environ['H9_PROGRESS']
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402

IMAGE = 'sh3sim'
NEW = os.environ.get('H9_NEW', os.path.join(ROOT, '..', 'build', 'p9', 'b0', 'SH3Sim.act'))
ORIG = dll_recipes.RECIPES[IMAGE]['original']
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
        tmp = tempfile.mkdtemp(prefix='h9_')
        copy = os.path.join(tmp, os.path.basename(ORIG))
        shutil.copyfile(ORIG, copy)
        _SIDES = (E.Side('original', copy, image=IMAGE),
                  E.Side('new', NEW, map_path=os.path.splitext(NEW)[0] + '.map'))
    return _SIDES


def addrs(func):
    orig, new = sides()
    ova, nva, _, _ = E.find_function(func, orig, new, IMAGE)
    return ova, nva


def operand_at(func, off, off_new=None):
    """(original, ours) value of the last 4-byte operand of the instruction at FUNC+off on both sides."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva = addrs(func)
    out = []
    for side, va, o in ((orig, ova, off), (new, nva, off if off_new is None else off_new)):
        ins = next(md.disasm(side.pe.read(va + o, 16), va + o))
        v = int(ins.op_str.split()[-1].strip('[]'), 0) if ins.mnemonic in ('push', 'call') else None
        out.append(v)
    return tuple(out)


_VT = None


def vtable_names():
    """--name pairs for every vftable the code of both images stores (check_dll's code_data_refs), paired by
    the identities of their slot targets (equal tuples, unique on both sides)."""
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
                continue
            out.append(('#vft_%08x' % va, va, cs[0]))
    _VT = out
    return out


def vtables_in(func):
    """--name pairs for the vftables FUNC stores on both sides that vtable_names leaves unpaired."""
    import check_dll
    orig, new = sides()
    ova, nva = addrs(func)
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
            out.append(('#vft_%08x' % v, v, cs[0]))
    return out


def reloc_operands(func):
    """[[values] original, [values] ours]: the relocated operands of FUNC that are not code / IAT / vftables,
    in order of first appearance."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva = addrs(func)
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
                        continue
                    if v not in seen:
                        seen.append(v)
            if ins.mnemonic == 'int3':
                break
        out.append(seen)
    return out


def writable(side, v):
    return any(lo <= v < lo + vs and ch & 0x80000000 for name, lo, vs, ch, rp, rn in side.pe.sections)


_SP = None


def static_pairs():
    """--name pairs of the image's unnamed WRITABLE statics, from p8sim/pairs.py (instruction-stream voting over
    every annotated function; run once per build into <NEW>.pairs.txt).  Read-only pairs are dropped: literals and
    constants are compared by content."""
    global _SP
    if _SP is not None:
        return _SP
    import subprocess
    pf = os.path.splitext(NEW)[0] + '.pairs.txt'
    mp = os.path.splitext(NEW)[0] + '.map'
    if not os.path.exists(pf) or os.path.getmtime(pf) < os.path.getmtime(mp):
        subprocess.run([sys.executable, os.path.join(ROOT, 'experiments', 'p8sim', 'pairs.py'), NEW, '--out', pf],
                       check=True, stdout=subprocess.DEVNULL)
    orig, new = sides()
    out = []
    for line in open(pf):
        p = line.split()
        if len(p) == 2 and p[0] == '--name':
            n, v = p[1].split('=', 1)
            o, w = (int(x, 16) for x in v.split(','))
            if writable(orig, o) and writable(new, w) and o not in orig.pe.iat:
                out.append((n, o, w))
    _SP = out
    return out


def all_names(func, extra=()):
    """The standard --name set of a run: EXTRA, the vftables, the static pairs, FUNC's own writable operands."""
    out = list(extra)
    for group in (vtable_names(), vtables_in(func), static_pairs(), pair_all(func, 'op%s' % func)):
        have_o = {o for n, o, w in out}
        have_w = {w for n, o, w in out}
        out += [p for p in group if p[1] not in have_o and p[2] not in have_w]
    return out


def pair_all(func, prefix=None, ro=False):
    """--name pairs for every relocated operand of FUNC that is not code, paired by order of first appearance;
    only when both sides have the same count (else []).  Read-only operands (string literals, constants) are
    left to emucheck's translation by content unless `ro` (a wrong literal must not be hidden by a pairing)."""
    o, n = reloc_operands(func)
    if not ro:
        orig, new = sides()
        o = [v for v in o if writable(orig, v)]
        n = [v for v in n if writable(new, v)]
    if len(o) != len(n):
        print('pair_all %s: %d vs %d operands, not paired' % (func, len(o), len(n)))
        return []
    p = prefix or ('op_%s' % func)
    return [('%s_%d' % (p, i), a, b) for i, (a, b) in enumerate(zip(o, n))]


def data_operands(func):
    """[(original va, our va)] of the relocated writable-data operands of FUNC, paired in order of first
    appearance."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = sides()
    ova, nva = addrs(func)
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


def D(x):
    return ('d', x)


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

    def vtable(self, slots, n=64, prefix='V'):
        """slots: {index: (decorated name or short tag, pop bytes)}; a short tag `kind:name` makes a name:
        kind f (float thiscall), i (int thiscall), b (bool thiscall), v (void thiscall), p (pointer)."""
        vt = self.alloc(4 * n)
        for i in range(n):
            m = self.vnext
            self.vnext += 16
            self.over[vt + 4 * i] = struct.pack('<I', m)
            name, pop = slots.get(i, ('v:slot%d' % i, 0))
            if ':' in name and not name.startswith('?'):
                k, nm = name.split(':', 1)
                ret = {'f': 'M', 'i': 'H', 'b': '_N', 'v': 'X', 'p': 'PAX'}[k]
                name = '?%s@%s@@UAE%sXZ' % (nm, prefix, ret)
            self.ident[m] = name
            self.pops[m] = pop
        return vt


# Byte-sized (bool / char) stack arguments of stubbed callees: only the low byte is defined, so only it is
# compared.  {callee name or name fragment: [argument indices]}
BYTE_ARGS = {}
_ORIG_COMPARE = E.compare


def _mask(res):
    for c in res.get('calls', []):
        names = ' '.join(sorted(c['callee']))
        for frag, idx in BYTE_ARGS.items():
            if frag in names:
                c['args'] = [a & 0xff if i in idx else a for i, a in enumerate(c['args'])]


def _compare(t, ra, rb, ret_kind, ftol):
    _mask(ra)
    _mask(rb)
    return _ORIG_COMPARE(t, ra, rb, ret_kind, ftol)


E.compare = _compare

_ORIG_LITERAL = E.Translator.literal_to_new


def _literal_to_new(self, va, hit=None):
    names, d = self.orig.pe.containing(va)
    if d == 0 and any(n in _EXPLICIT for n in names):
        return None
    return _ORIG_LITERAL(self, va, hit)


_EXPLICIT = set()
E.Translator.literal_to_new = _literal_to_new

# The empty literal "": emucheck's literal translation needs 2+ printable bytes, so a pointer to "" (the
# original's is a shared NUL at the end of another string's padding, 0x1003356b; ours elsewhere) compared by
# address (false FAIL, wpn_CannonClass's CGroupProp("", "")).  A pointer into read-only data at a NUL byte
# preceded by a NUL is the token 'literal ""' on both sides.
_ORIG_VALUE = E.Translator.value


def _empty_literal(side, v):
    if not side.pe.is_code(v) and not writable(side, v) and side.in_image(v) and v not in side.pe.iat:
        b = side.pe.read(v - 1, 2)
        return b == b'\0\0'
    return False


def _value(self, side, v):
    # p9b: the image base itself (both images load at 0x10000000) is no pointer anything refers to: a
    # computed value that equals it (SimPutDouble's low dword of a double, CSimCannonNet::SerializeState)
    # was named by its place in each image, a false FAIL
    if isinstance(v, int) and v == 0x10000000:
        return 'int 0x10000000'
    if isinstance(v, int) and (0x10000000 <= v < 0x20000000) and _empty_literal(side, v):
        return 'literal ""'
    return _ORIG_VALUE(self, side, v)


E.Translator.value = _value

# OUT arguments of stubbed callees.  A stub returns without writing, so a caller's stack buffer that the
# callee fills (VectorialProduct's product, Normalize's result, a GetPointVelocity vector) keeps whatever the
# frame held, and the two frame layouts differ there (a harness artefact).  OUT[name fragment] = fn(read,
# write, args): run when the stub is entered, before the call returns, with the stack arguments; the values it
# writes are computed from the inputs the callee reads, so they agree on both sides exactly when the inputs do.
OUT = {}


def _f32(x):
    try:
        return struct.unpack('<f', struct.pack('<f', x))[0]
    except OverflowError:
        return float('inf') if x > 0 else float('-inf')


def _rd(uc, a, n):
    return list(struct.unpack('<%df' % n, bytes(uc.mem_read(a, 4 * n))))


def _wr(uc, a, vals):
    uc.mem_write(a, struct.pack('<%df' % len(vals), *[_f32(v) for v in vals]))


def out_cross(uc, args):                 # VectorialProduct(out, a, b): out = a x b
    a, b = _rd(uc, args[1], 3), _rd(uc, args[2], 3)
    _wr(uc, args[0], [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]])


def out_normalize(uc, args):             # Normalize(out, in): out = in / |in| (the st0 return stays the stub's)
    v = _rd(uc, args[1], 3)
    n = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) ** 0.5 or 1.0
    _wr(uc, args[0], [x / n for x in v])


def out_copy(dst, src, n):
    def f(uc, args):
        _wr(uc, args[dst], _rd(uc, args[src], n))
    return f


def out_transpose(uc, args):             # MatrixTranspose(m) in place
    m = _rd(uc, args[0], 9)
    _wr(uc, args[0], [m[0], m[3], m[6], m[1], m[4], m[7], m[2], m[5], m[8]])


def out_vit(uc, args):                   # VectorInverseTransform(out, T, v): out = R^T (v - t)
    t = _rd(uc, args[1], 12)
    v = _rd(uc, args[2], 3)
    d = [v[i] - t[9 + i] for i in range(3)]
    _wr(uc, args[0], [t[0 + j] * d[0] + t[3 + j] * d[1] + t[6 + j] * d[2] for j in range(3)])


def out_vt(uc, args):                    # VectorTransform(out, T, v): out = R v + t
    t = _rd(uc, args[1], 12)
    v = _rd(uc, args[2], 3)
    _wr(uc, args[0], [t[3 * i] * v[0] + t[3 * i + 1] * v[1] + t[3 * i + 2] * v[2] + t[9 + i] for i in range(3)])


def out_getmatrix(uc, args):             # GetMatrix(m, dir, x, mode): rows from dir and x (any fixed function)
    d, x = _rd(uc, args[1], 3), _rd(uc, args[2], 3)
    c = [d[1] * x[2] - d[2] * x[1], d[2] * x[0] - d[0] * x[2], d[0] * x[1] - d[1] * x[0]]
    _wr(uc, args[0], x + c + d)


def out_vir(uc, args):                   # VectorInverseRotate(out, R, v): out = R^T v   (p9b)
    r = _rd(uc, args[1], 9)
    v = _rd(uc, args[2], 3)
    _wr(uc, args[0], [r[j] * v[0] + r[3 + j] * v[1] + r[6 + j] * v[2] for j in range(3)])


def out_qprod(uc, args):                 # QuatProduct(r, a, b): r = a * b (Hamilton; r may alias)   (p9b)
    a, b = _rd(uc, args[1], 4), _rd(uc, args[2], 4)
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    _wr(uc, args[0], [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                      aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def out_qva(uc, args):                   # QuatToVersorAngle(out, q): the unit axis and the angle   (p9b)
    import math
    x, y, z, w = _rd(uc, args[1], 4)
    n = (x * x + y * y + z * z) ** 0.5 or 1.0
    w = max(-1.0, min(1.0, w)) if w == w else 0.0
    _wr(uc, args[0], [x / n, y / n, z / n, 2 * math.acos(w)])


OUT.update({'?VectorInverseRotate@': out_vir, '?FastNormalize@': out_normalize, '?QuatProduct@': out_qprod,
            '?QuatToVersorAngle@': out_qva})
OUT.update({'?VectorialProduct@': out_cross, '?Normalize@': out_normalize, '?MatrixTranspose@': out_transpose,
            '?VectorInverseTransform@': out_vit, '?VectorTransform@': out_vt, '?GetMatrix@': out_getmatrix})
_ORIG_ARGC = E.arg_count


def _arg_count(side, uc, callee_va, names, conv, pop, pop_known, ret_addr, opts=None):
    r = _ORIG_ARGC(side, uc, callee_va, names, conv, pop, pop_known, ret_addr, opts)
    if OUT:
        joined = ' '.join(names)
        for frag, fn in OUT.items():
            if frag in joined:
                from unicorn import x86_const as X
                esp = uc.reg_read(X.UC_X86_REG_ESP)
                args = list(struct.unpack('<8I', bytes(uc.mem_read(esp + 4, 32))))
                if conv == 'thiscall':
                    args = [uc.reg_read(X.UC_X86_REG_ECX)] + args
                try:
                    fn(uc, args)
                except Exception:   # noqa: BLE001  (unmapped input: leave the buffer)
                    pass
                break
    return r


E.arg_count = _arg_count

_MAPPED0 = list(E.MAPPED)


def run(func, mem=None, args='', ecx='', cases=60, fpcw=0x027f, follow=(), sets=(), names=(), ret_of=None,
        code=None, seed=1, ret='auto', ftol=0.0, max_insns=200000, regs=None, quiet=False, deref=0, pops=None,
        show=2):
    mem = mem or Mem()
    E.OVERLAYS.clear()
    # function-pointer variable imports (`?X@@3P6A...ZA`): their fake target holds its own address
    fpages = set()
    for side in sides():
        for n in side.pe.iat.values():
            if '@@3P6' in n:
                t = E.imp_target(n)
                E.OVERLAYS.setdefault(t, struct.pack('<I', t))
                E.IMPORT_POP.setdefault(n, 0)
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
    E.DLL_DIRS[:] = [os.path.join(os.path.dirname(os.path.abspath(NEW)), 'deps')]
    E.DEREF = deref
    added = []
    for n, h in (code or {}).items():
        if n not in E.INTRINSICS:
            added.append(n)
        E.INTRINSICS[n] = bytes.fromhex(h)
    p = dict(mem.pops)
    p.update(pops or {})
    try:
        log = (lambda *a: None) if quiet else print
        return E.run(func, NEW, ORIG, IMAGE, None, cases, seed, args, ecx, ret, ftol, 'mixed', max_insns,
                     p, fpcw, show, log)
    finally:
        for n in added:
            E.INTRINSICS.pop(n, None)
