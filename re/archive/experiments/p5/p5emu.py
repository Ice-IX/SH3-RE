r"""p4emu.py [--dead-read ORIGPC ...] [--dead-read-new NEWPC ...] EMUCHECK-ARGS: re/tools/emucheck.py for the
P4 review package (Particles, EnvSim; docs/dll-rebuild/P4.md), with one addition.

--dead-read ORIGPC  the input reads made by the ORIGINAL's instruction at ORIGPC are left out of the read
                    comparison.  Only for an instruction whose result is provably unused (read side by side
                    and written in P4.md), e.g. FastParticleGenerator::Update's debug `strcmp(b->m_Name, "btf")`,
                    whose `repe cmpsb` cl 13.10 kept in the original while the flags it sets are never tested
                    (the if-body was empty); our build drops the whole statement.  Everything else (writes,
                    calls, returns, every other read) is compared unchanged.
--dead-read-new NEWPC  the same for an instruction of OUR build.

The evidence line --record writes says which reads were left out.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402

DEAD = {'orig': set(), 'new': set()}
_read_entries = E.read_entries


def _filtered(t, side, rec):
    dead = DEAD['orig'] if side is t.orig else DEAD['new']
    pcs = rec.get('read_pcs') or {}
    if dead and pcs:
        rec = dict(rec)
        rec['reads'] = {k: v for k, v in rec.get('reads', {}).items() if pcs.get(k) not in dead}
    return _read_entries(t, side, rec)


E.read_entries = _filtered
_record = E.record


def _record_note(image, res, note):
    extra = []
    if DEAD['orig']:
        extra.append('reads of the original\'s dead instruction(s) %s not compared' %
                     ','.join('0x%08x' % x for x in sorted(DEAD['orig'])))
    if DEAD['new']:
        extra.append('reads of our dead instruction(s) %s not compared' %
                     ','.join('0x%08x' % x for x in sorted(DEAD['new'])))
    if OUTS:
        extra.append('callee outputs filled: ' + ' '.join('%s:%s:%d%s' % (s, w, n, ':' + c if c else '')
                                                         for s, w, n, c in OUTS))
    if DEREF_AT:
        extra.append('stack objects compared: ' + ' '.join('%s arg%d %d bytes' % x for x in DEREF_AT))
    if HARNESS.get('mod') is not None:
        extra.append('harness experiments/p4/%s %s' % (HARNESS['name'], ' '.join(
            '%s=%s' % kv for kv in sorted(HARNESS['opts'].items()))))
    return _record(image, res, ', '.join([x.strip() for x in [note] + extra if x]))


E.record = _record_note

# ---- structured per-case inputs (--harness FILE.py [--hopt K=V ...]) ------------------------------------
# FILE defines case(seed, case, regs, args, opts, mem) and may change regs / args (lists / dicts, in place)
# and lay out objects with mem (a Mem); the bytes are overlaid on the generated memory of that case only,
# identically for both sides.
HARNESS = {'mod': None, 'opts': {}, 'ovl': {}}
_make_inputs = E.make_inputs
_page_content = E.page_content


def method(cls, slot):
    """Address of fake method `slot` of fake class `cls` (Mem.vt); a harness module's POPS {address: bytes}
    gives their callee pops (passed as --pop), its calls appear as indirect:0x... in the trace."""
    return 0x06800000 + cls * 0x1000 + slot * 16


class Mem:
    """Byte overlays of one case: mem.f(addr, *floats), mem.i(addr, *dwords), mem.b(addr, *bytes),
    mem.d(addr, *doubles), mem.raw(addr, bytes); mem.alloc(n) -> a fresh address (0x05000000 up, 16-aligned)."""
    def __init__(self):
        self.ovl = {}
        self.top = 0x05000000

    def raw(self, a, data):
        self.ovl[a] = bytes(data)
        return a

    def i(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<I', x & 0xffffffff) for x in v))

    def h(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<H', x & 0xffff) for x in v))

    def f(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<f', x) for x in v))

    def d(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<d', x) for x in v))

    def b(self, a, *v):
        return self.raw(a, bytes(x & 0xff for x in v))

    def vt(self, obj, cls, nslots=64):
        """obj's vftable pointer -> a fake vftable of class number cls whose slot k is method(cls, k)."""
        vt = 0x06000000 + cls * 0x400
        self.i(vt, *[method(cls, k) for k in range(nslots)])
        self.i(obj, vt)
        return vt

    def alloc(self, n, fill=None):
        a = self.top
        self.top = (self.top + n + 0x3f) & ~0x0f
        if fill is not None:
            self.raw(a, bytes([fill]) * n)
        return a


def _mk(seed, case, args_spec, ecx_spec):
    regs, args = _make_inputs(seed, case, args_spec, ecx_spec)
    if HARNESS['mod'] is not None:
        mem = Mem()
        HARNESS['mod'].case(seed, case, regs, args, HARNESS['opts'], mem)
        HARNESS['ovl'][(seed, case)] = mem.ovl
    return regs, args


def _pc(seed, case, page, fill):
    out = _page_content(seed, case, page, fill)
    ovl = HARNESS['ovl'].get((seed, case))
    if not ovl:
        return out
    out = bytearray(out)
    for a, b in ovl.items():
        if a < page + E.PAGE and a + len(b) > page:
            for k, byte in enumerate(b):
                if page <= a + k < page + E.PAGE:
                    out[a + k - page] = byte
    return bytes(out)


E.make_inputs = _mk
E.page_content = _pc

# ---- per-callee stack-object comparison (--deref-at CALLEE_SUBSTRING:ARGINDEX:NBYTES ...) ------------------
# emucheck's --deref N compares N bytes behind EVERY stack pointer passed to ANY callee (neighbouring locals
# included).  --deref-at keeps only the named (callee, argument) objects, each over its own size; emucheck's
# --deref is set to the largest size automatically.
DEREF_AT = []
_compare = E.compare


def _cmp(t, ra, rb, ret_kind, ftol):
    if DEREF_AT:
        for r in (ra, rb):
            for c in r.get('calls', []):
                d = c.get('deref')
                if not d:
                    continue
                keep = {}
                for sub, j, n in DEREF_AT:
                    if sub in str(c.get('callee')) and j in d:
                        keep[j] = d[j][:n]
                c['deref'] = keep
    return _compare(t, ra, rb, ret_kind, ftol)


E.compare = _cmp

# ---- argument counts of cdecl callees from their decorated names ------------------------------------------
# emucheck counts a cdecl callee's stack arguments from the caller's cleanup right after the call
# (`add esp, n` / `pop ecx`).  cl often defers that cleanup (one `add esp` for several calls, or none before
# the epilogue), and then the call is recorded with NO arguments: its arguments are not compared at all
# (seen in FastParticleGenerator::BeforeRender: SetBlendFunction, ColorToVector, LoadVParameters).  This
# patch takes the count from the callee's decorated name (imports and named image functions) when the
# cleanup does not show it.  Names whose argument list cannot be sized (by-value structs, varargs) keep
# emucheck's behaviour.
_cdecl_count = E.cdecl_count
ARGC_BY_TARGET = {}      # callee address (fake import target or image VA, per side) -> dwords
ARGC_STATS = {'by_name': 0}


def _num(s, i):
    """MSVC encoded number at s[i]: '0'..'9' = 1..10, else hex letters A-P ending '@'."""
    if s[i].isdigit():
        return int(s[i]) + 1, i + 1
    j = s.index('@', i)
    v = 0
    for ch in s[i:j]:
        v = v * 16 + (ord(ch) - ord('A'))
    return v, j + 1


def _skip_name(s, i):
    j = s.index('@@', i)
    return j + 2


def _type(s, i, backrefs):
    """(dwords, next index) of the type at s[i] (an argument type); raises on what it cannot size."""
    c = s[i]
    if c.isdigit():
        return backrefs[int(c)], i + 1
    if c in 'CDEFGHIJKM':
        return 1, i + 1
    if c in 'NO':
        return 2, i + 1
    if c == '_':
        d = s[i + 1]
        if d in 'NWDEFGHIJK':
            return 1 if d not in 'JK' else 2, i + 2
        raise ValueError(s[i:])
    if c in 'PQRSA':            # pointer / reference: cv letter, then the pointee
        j = i + 2
        if s[j] == 'Y':         # array pointee: Y dims n1 n2 ... type
            n, j = _num(s, j + 1)
            for _ in range(n):
                _, j = _num(s, j)
        if s[j] == '6':         # function pointer: skip to its terminating 'Z'
            raise ValueError(s[i:])
        _, j = _type_any(s, j, backrefs)
        return 1, j
    if c == 'W':                # enum: W4Name@@
        return 1, _skip_name(s, i + 2)
    raise ValueError(s[i:])


def _type_any(s, i, backrefs):
    """Skip a pointee type (structs allowed)."""
    c = s[i]
    if c in 'UVT':
        return 0, _skip_name(s, i + 1)
    if c == 'X':
        return 0, i + 1
    return _type(s, i, backrefs)


def argdwords(name):
    """Stack argument dwords of a cdecl function from its decorated name, or None."""
    if not name or not name.startswith('?'):
        return None
    m = E.re.search(r'@@([A-Z])', name)
    if not m:
        return None
    acc, i = m.group(1), m.end(1)
    if i + 1 >= len(name):          # (p5 copy) a truncated / data name
        return None
    if acc in 'YCDKLST':
        conv, i = name[i], i + 1
    elif acc in 'ABEFIJMNQRUV':
        conv, i = name[i + 1], i + 2
    else:
        return None
    if conv != 'A':
        return None
    try:
        if name[i] == '?':
            return None
        _, i = _type_any(name, i, [])       # the return type
        if name[i] == 'X':
            return 0
        total, refs = 0, []
        while name[i] not in '@Z':
            n, j = _type(name, i, refs)
            if name[i] not in '0123456789' and j - i > 1 and len(refs) < 10:
                refs.append(n)
            total += n
            i = j
        return total
    except (ValueError, IndexError):
        return None


def _cdecl(uc, ret_addr):
    n, counted = _cdecl_count(uc, ret_addr)
    if counted:
        return n, counted
    from unicorn import x86_const as X
    k = ARGC_BY_TARGET.get(uc.reg_read(X.UC_X86_REG_EIP))
    if k is not None:
        ARGC_STATS['by_name'] += 1
        return k, True
    return n, counted


E.cdecl_count = _cdecl
_side_init = E.Side.__init__


def _side_init_argc(self, *a, **kw):
    _side_init(self, *a, **kw)
    for slot, name in self.pe.iat.items():           # imports: 'dll!decorated'
        k = argdwords(name.split('!', 1)[-1])
        if k is not None:
            ARGC_BY_TARGET[E.imp_target(name)] = k


E.Side.__init__ = _side_init_argc
IMP_NAMES = {}           # fake import target -> 'dll!name' (both sides)
_side_init2 = E.Side.__init__


def _side_init_names(self, *a, **kw):
    _side_init2(self, *a, **kw)
    for slot, name in self.pe.iat.items():
        IMP_NAMES[E.imp_target(name)] = name


E.Side.__init__ = _side_init_names

# ---- callee outputs (--out CALLEE_SUBSTRING:WHERE:NDWORDS[:SRC] ...) --------------------------------------
# A stubbed callee writes nothing, so an output object of the caller (a local array or matrix that a Kernel
# function such as GetColumn / QuatToMatrix / Normalize fills) keeps whatever the stack held: other bytes
# on each side (frame layout), and the comparison fails on harness garbage.  --out makes the stub fill it,
# identically on both sides: WHERE = stack argument index (0 = first) or 'ecx' (the object a thiscall
# callee initialises); NDWORDS dwords are copied from SRC (an argument index / 'ecx' holding an input
# pointer) or, without SRC, are floats in [-2, 2) generated from (callee, n-th call of it, dword index).
# The fill happens when the callee is entered, before the stub records and returns.
OUTS = []
_outstate = {}


def _arg(uc, where):
    from unicorn import x86_const as X
    import struct
    if where == 'ecx':
        return uc.reg_read(X.UC_X86_REG_ECX)
    esp = uc.reg_read(X.UC_X86_REG_ESP)
    return struct.unpack('<I', uc.mem_read(esp + 4 + 4 * int(where), 4))[0]


def _on_callee(uc, addr, size, data):
    import random as _r
    import struct
    name = IMP_NAMES.get(addr) or 'indirect:0x%08x' % addr
    st = _outstate.setdefault(id(uc), {})
    for sub, where, n, src in OUTS:
        if sub not in name:
            continue
        k = st[sub] = st.get(sub, 0) + 1
        try:
            dst = _arg(uc, where)
            if src is not None:
                data_ = bytes(uc.mem_read(_arg(uc, src), 4 * n))
            else:
                rng = _r.Random('%s/%d' % (sub, k))
                data_ = b''.join(struct.pack('<f', rng.uniform(-2, 2)) for _ in range(n))
            uc.mem_write(dst, data_)
        except Exception:
            pass        # an unmapped pointer: emucheck's own handling applies (the stub still runs)


def _install_out_hooks():
    import unicorn as U
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        if OUTS and not getattr(self, '_p4out', False):
            self._p4out = True
            _outstate.pop(id(self), None)
            self.hook_add(U.UC_HOOK_CODE, _on_callee, None, E.IMP_BASE, E.IMP_BASE + E.IMP_SIZE - 1)
            self.hook_add(U.UC_HOOK_CODE, _on_callee, None, 0x06800000, 0x068fffff)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start


_install_out_hooks()


def main(argv):
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] in ('--dead-read', '--dead-read-new'):
            DEAD['orig' if argv[i] == '--dead-read' else 'new'].add(int(argv[i + 1], 16))
            i += 2
            continue
        if argv[i] == '--harness':
            import importlib.util
            spec = importlib.util.spec_from_file_location('p4harness', argv[i + 1])
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            HARNESS['mod'] = mod
            HARNESS['name'] = os.path.basename(argv[i + 1])
            for a_, n_ in getattr(mod, 'POPS', {}).items():
                rest += ['--pop', '%x=%d' % (a_, n_)]
            i += 2
            continue
        if argv[i] == '--out':
            parts = argv[i + 1].split(':')
            # the callee substring may itself hold ':' (indirect:0x...): parse from the right
            if len(parts) >= 4 and (parts[-1] == 'ecx' or parts[-1].isdigit()) and parts[-2].isdigit() and \
                    (parts[-3] == 'ecx' or parts[-3].isdigit()):
                sub, where, n, src = ':'.join(parts[:-3]), parts[-3], int(parts[-2]), parts[-1]
            else:
                sub, where, n, src = ':'.join(parts[:-2]), parts[-2], int(parts[-1]), None
            OUTS.append((sub, where, n, src))
            i += 2
            continue
        if argv[i] == '--deref-at':
            sub, j, n = argv[i + 1].rsplit(':', 2)
            DEREF_AT.append((sub, int(j), int(n, 0)))
            i += 2
            continue
        if argv[i] == '--hopt':
            k, _, v = argv[i + 1].partition('=')
            HARNESS['opts'][k] = v
            i += 2
            continue
        rest.append(argv[i])
        i += 1
    if DEREF_AT and '--deref' not in rest:
        rest += ['--deref', str(max(n for _, _, n in DEREF_AT))]
    return E.main(rest)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
