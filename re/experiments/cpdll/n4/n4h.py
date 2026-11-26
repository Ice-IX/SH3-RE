r"""n4h.py: the N4 harness (docs/community-patches/N4.md) on top of re/tools/emucheck.py, used as a library by
cases.py.  emucheck is used unchanged; this module only sets its documented globals (OVERLAYS, SETS, NAMES,
RET_OF, FOLLOW_SYMS, FIXED_REGS, DLL_DIRS, NARGS, EXTRA_IDENT) and wraps its compare step with two documented
filters for the community-patch interface:

  * NEW-ONLY data (`new_only`, decorated names of OUR map): the plugin's interface statics (g_cpColFactor,
    g_cpCamVibration, CPFindInterface's statics, ...) exist only in our image.  Our side's reads AND writes of
    them are dropped before the comparison, whatever the value (emucheck's own NEW_ONLY_DATA drops zero reads
    only).  Everything they point at is compared as usual.
  * harness-only memory (`skip`, address ranges): the fake CPInterface / CPPluginOptions headers our side reads
    to reach a field, and GWX's fixed-address pointer chains (g_pSim 0x554a88) the other side reads to reach the
    same objects.  Reads there are dropped on both sides.  The fields themselves (live / options values, the
    objects of a chain) are placed where GWX's fixed addresses put them (0x63c000 / 0x63e000 blocks, the same
    objects for both chains), so both sides' reads of them are compared by address.

Mem: hand-made objects in generated memory (as re/experiments/p6col/h6.py: fields at fixed addresses, every
other byte stays emucheck's per-case content) and vtables with named, popping methods.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..', '..'))     # the repository
sys.path.insert(0, os.path.join(ROOT, 're', 'tools'))
import emucheck as E  # noqa: E402

DLLS = os.environ.get('N4_DLLS', r'E:\SH3\build\eos_final')
NEW_ONLY = set()
SKIP = []
# call-argument masks [(callee name fragment, argument index, original's expected value, ours)]: an argument
# that differs BY DESIGN (OnCollision passes its SH3CollisionEffects to HitDamage where GWX passes 0) is set to
# 0 on each side only when it holds exactly that side's expected value; any other value is compared as is.
MASKS = []
# expected writes of our side [(address, bytes)] to a buffer only our image has (FileManager's copy of the user
# folder name): dropped from the comparison when they are exactly these bytes, else left in (a difference)
EXPECT = []
# argument counts of vararg callees whose cleanup the caller defers (emucheck records them as "args unknown"
# with a stack window): wsprintfA(buf, fmt, path, name) in SetUserPath, sprintf(path, fmt, dir) after it
ARGC = {'wsprintfA': 4, 'msvcr71.dll!sprintf': 3}
_NARGS0 = E.NARGS


class Mem:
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
                     'd': lambda: struct.pack('<d', x), 'raw': lambda: x}[k]()
            else:
                b = struct.pack('<I', v & 0xffffffff)
            self.over[addr + off] = b
        return addr

    def obj(self, fields=None, size=0x200, vt=None, at=None):
        a = at if at is not None else self.alloc(size)
        if vt is not None:
            self.put(a, {0: vt})
        return self.put(a, fields or {})

    def vtable(self, slots, n=48, prefix='V'):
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


def F(x):
    return ('f', x)


def B(x):
    return ('b', x)


def S(s):
    return ('raw', s.encode('latin1') + b'\0')


def _spans(side):
    out = []
    for n in NEW_ONLY:
        va = side.by_name.get(n)
        if va is None:
            raise SystemExit('n4h: new-only name %s not in our map' % n)
        nx = side.pe.next_named(va)         # (a byte static: up to the next name, at most 4 bytes)
        out.append((va, min(va + 4, nx) if nx and nx > va else va + 4))
    return out


def _filter(t, ra, rb):
    sp = _spans(t.new)

    def new_only(a):
        return any(lo <= a < hi for lo, hi in sp)

    def skipped(a):
        return any(lo <= a < hi for lo, hi in SKIP)
    for rec, side in ((ra, 'orig'), (rb, 'new')):
        reads = rec.get('reads') or {}
        for k in list(reads):
            a = k[0]
            if not isinstance(a, int):
                continue
            if skipped(a) or (side == 'new' and new_only(a)):
                del reads[k]
        for c in rec.get('calls') or []:
            names = ' '.join(sorted(c['callee']))
            for frag, n in ARGC.items():    # a vararg callee emucheck cannot size: its first n stack dwords
                if frag in names and not c['counted'] and c.get('stack') is not None:
                    c['args'], c['counted'] = list(c['stack'][:n]), True
            for frag, idx, want_orig, want_new in MASKS:
                if frag in names and len(c['args']) > idx:
                    want = want_new if side == 'new' else want_orig
                    if c['args'][idx] == want:      # the expected value: masked; any other value stays and fails
                        c['args'][idx] = 0
        if side == 'new':
            w = rec.get('writes') or {}
            for addr, data in EXPECT:       # our own buffer: exactly the expected bytes -> dropped, else kept (fails)
                if all(w.get(addr + i) == data[i] for i in range(len(data))):
                    for i in range(len(data)):
                        del w[addr + i]
            for a in list(w):
                if isinstance(a, int) and new_only(a):
                    del w[a]


# GWX's exe block 0x63c000-0x63ffff lies inside emucheck's fake-import region (IMP_BASE 0x600000, mapped zero-filled,
# where overlays do not apply): those pages are left out of MAPPED, so they are generated on first access and the
# hand-made live / options fields (overlays) land there.  No import's fake target may fall in them (checked).
GWX_BLOCK = (0x0063c000, 0x00640000)
_MAPPED = []
for _lo, _hi in E.MAPPED:
    if _lo < GWX_BLOCK[1] and GWX_BLOCK[0] < _hi:
        if _lo < GWX_BLOCK[0]:
            _MAPPED.append((_lo, GWX_BLOCK[0]))
        if GWX_BLOCK[1] < _hi:
            _MAPPED.append((GWX_BLOCK[1], _hi))
    else:
        _MAPPED.append((_lo, _hi))
_MAPPED0 = list(E.MAPPED)


# Imports whose fake target lies in the block but which no hooked function under test calls (only the plugins'
# load-time initializers do): kernel32!GetProcAddress 0x63c2e0.  FileManager's SetUserPath does call it: its runs
# do not use the block (gwx_block=False keeps emucheck's own mapping).
ALLOWED_IN_BLOCK = {'kernel32.dll!getprocaddress'}


def _check_imports(path):
    import pefile
    pe = pefile.PE(path)
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for imp in d.imports:
            n = '%s!%s' % (d.dll.decode(), imp.name.decode() if imp.name else '#%d' % imp.ordinal)
            t = E.imp_target(n)
            if GWX_BLOCK[0] <= t < GWX_BLOCK[1]:
                if n.lower() not in ALLOWED_IN_BLOCK and n not in _NOTED:
                    _NOTED.add(n)
                    # (a call of it would run in generated memory and show as a fault / difference)
                    print('n4h: note: the fake import target of %s (0x%08x) is in the GWX block; the functions '
                          'under test must not call it' % (n, t))


_CHECKED = set()
_NOTED = set()


def _pe_base(path):
    import pefile
    return pefile.PE(path, fast_load=True).OPTIONAL_HEADER.ImageBase


def map_va(dll, sym):
    """our build's address of SYM (the link map next to DLL)"""
    for line in open(os.path.splitext(dll)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym:
            return int(p[2], 16)
    raise KeyError(sym)


_ORIG_COMPARE = E.compare


def _compare(t, ra, rb, ret_kind, ftol):
    _filter(t, ra, rb)
    return _ORIG_COMPARE(t, ra, rb, ret_kind, ftol)


E.compare = _compare


def run(image, func, new, orig, mem=None, args='', ecx='', cases=40, fpcw=0x027f, follow=(), sets=(), names=(),
        ret_of=None, regs=None, new_only=(), skip=(), nargs=None, seed=1, ret='auto', max_insns=200000,
        log=None, gwx_block=True, masks=(), expect_writes=()):
    MASKS[:] = list(masks)
    EXPECT[:] = list(expect_writes)
    mem = mem or Mem()
    E.MAPPED[:] = _MAPPED if gwx_block else _MAPPED0
    for p in (new, orig):
        if gwx_block and p not in _CHECKED:
            _check_imports(p)
            _CHECKED.add(p)
    E.OVERLAYS.clear()
    E.OVERLAYS.update(mem.over)
    E.EXTRA_IDENT.clear()
    E.EXTRA_IDENT.update(mem.ident)
    E.SETS[:] = list(sets)
    E.NAMES[:] = list(names)
    # a --set of new-only data: emucheck sets named data on both sides, so the name is also given to a dead
    # header slot of the original (image base + 0xf00.., zero bytes no function reads)
    obase = _pe_base(orig)
    for i, n in enumerate(sorted({s[0] for s in sets if s[0] in new_only})):
        E.NAMES.append((n, obase + 0xf00 + 8 * i, map_va(new, n)))
    E.RET_OF.clear()
    E.RET_OF.update(ret_of or {})
    E.FOLLOW_SYMS[:] = list(follow)
    E.FIXED_REGS.clear()
    E.FIXED_REGS.update(regs or {})
    E.DLL_DIRS[:] = [DLLS]
    E.NARGS = nargs or _NARGS0
    NEW_ONLY.clear()
    NEW_ONLY.update(new_only)
    SKIP[:] = list(skip)
    try:
        return E.run(func, new, orig, image, None, cases, seed, args, ecx, ret, 0.0, 'mixed', max_insns,
                     dict(mem.pops), fpcw, 2, log or (lambda *a: None))
    finally:
        E.NARGS = _NARGS0
