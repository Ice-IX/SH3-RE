"""ec.py FUNC --new OUR\\SH3Sim.act [emucheck options...]: emucheck.py --image sh3sim with the static pairs of
pairs.py (regenerated next to NEW when the map is newer) added as --name options, plus P8's --regmap /
--esp-delta for LTCG custom conventions.  Every P10 evidence run goes through this wrapper
(docs/dll-rebuild/P10.md "Harness"; copied from p8sim/ec.py, itself from p7col)."""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.normpath(os.path.join(HERE, '..', '..', 'tools'))


def pair_args(new):
    mp = os.path.splitext(new)[0] + '.map'
    pf = os.path.splitext(new)[0] + '.pairs.txt'
    if not os.path.exists(pf) or os.path.getmtime(pf) < os.path.getmtime(mp):
        subprocess.run([sys.executable, os.path.join(HERE, 'pairs.py'), new, '--out', pf], check=True,
                       stdout=subprocess.DEVNULL)
    out = []
    for line in open(pf):
        line = line.split()
        if len(line) == 2:
            out += line
    return out


def map_addr(new, sym):
    """Our address of a map symbol (SYM or SYM+OFF)."""
    off = 0
    if '+' in sym:
        sym, o = sym.rsplit('+', 1)
        off = int(o, 0)
    for line in open(os.path.splitext(new)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym and ':' in p[0]:
            return int(p[2], 16) + off
    raise SystemExit('ec.py: %s not in our map' % sym)


def direct_callees(side, va):
    """in-image rel32 call / jmp targets outside the function at va (copied from p8sim/ec.py)"""
    import capstone
    import re as re_
    end = side.extent(va)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for ins in md.disasm(side.pe.read(va, end - va) or b'', va):
        if ins.mnemonic == 'int3':
            break
        if ins.mnemonic in ('call', 'jmp') and re_.fullmatch(r'0x[0-9a-f]+', ins.op_str):
            t = int(ins.op_str, 16)
            if not va <= t < end and side.pe.is_code(t) and t not in out:
                out.append(t)
    return out


def follow_tree(func, new, depth, skip):
    """--follow ORIG=NEW pairs for every function reachable by direct calls from FUNC (to DEPTH levels) that has
    the same name on both sides (copied from p8sim/ec.py: LTCG gives internal callees custom conventions that
    differ between the two links, so a caller is only comparable together with them)"""
    import shutil
    import tempfile
    sys.path.insert(0, TOOLS)
    import p10env  # noqa: F401
    import emucheck as E
    import dll_recipes
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10ft_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        nw = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        ova, nva, _, _ = E.find_function(func, orig, nw, 'sh3sim')
        pairs, seen = [], {ova}
        level = [(ova, nva)]
        for _ in range(depth):
            nxt = []
            for o, n in level:
                ours = {}
                for t in direct_callees(nw, n):
                    for nm in nw.pe.names.get(t, ()):
                        ours[nm] = t
                for t in direct_callees(orig, o):
                    if t in seen:
                        continue
                    nm = next((x for x in sorted(orig.pe.names.get(t, ())) if x in ours), None)
                    if nm is None or any(s in nm for s in skip):
                        continue
                    seen.add(t)
                    pairs.append((t, ours[nm], nm))
                    nxt.append((t, ours[nm]))
            level = nxt
        return pairs
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


_VT_NEW = {}
# original vftables that neither a name nor the slot names find (the CAIShip orders' tables hold only
# sAutoList thunks; addresses from their ctors' stores, AIShip.cpp)
KNOWN_VT = {'??_7CAIShipTurn@@6B@': 0x10036c48, '??_7CAIShipWait@@6B@': 0x10036c34,
            '??_7CAIShipZig@@6B@': 0x10036c0c, '??_7CAIShipPos@@6B@': 0x10036d60, '??_7CAIShipGo@@6B@': 0x10036d74}


def vt_orig(orig, sym, new_path):
    """The original's address of our vftable `sym`: the dword-aligned read-only address whose first slots (up
    to 12, as many as ours has code slots) point to functions with the same names as our slots (the reports'
    bindings of the original, our map); the best-scoring candidate must match at least 3 slots and more than
    any other.  Ties / no match: SystemExit (give the table by hand)."""
    import emucheck as E
    if new_path not in _VT_NEW:
        _VT_NEW[new_path] = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
    nw = _VT_NEW[new_path]
    va = nw.by_name[sym]
    if sym in KNOWN_VT:
        return KNOWN_VT[sym]
    named = orig.by_name.get(sym)
    if named is not None:
        # the original's own name (its exported / report-bound tables; a second, inferred ??_7 name at the
        # same address is dropped by vt_addr)
        return named

    def ident(side, t):
        return set(side.pe.names.get(t, ()))
    slots = []
    for i in range(40):
        t = nw.pe.u32(va + 4 * i)
        if not t or not nw.pe.is_code(t) or (i and any(n.startswith('??_7') for n in nw.pe.names.get(va + 4 * i, ()))):
            break           # (the end of the table: not code, or the next table's name)
        slots.append(ident(nw, t))
    ocache = {}

    def oident(t):
        if t not in ocache:
            ocache[t] = ident(orig, t) if orig.pe.is_code(t) else set()
        return ocache[t]
    cands = {}
    for name, lo, size, ch, _, _ in orig.pe.sections:
        if ch & 0x20000000 or ch & 0x80000000:      # (code or writable sections: no vftables)
            continue
        data = orig.pe.read(lo, size) or b''
        for off in range(0, len(data) - 4 * len(slots) + 1, 4):
            if not orig.pe.is_code(struct.unpack_from('<I', data, off)[0]):
                continue
            score = 0
            for i, want in enumerate(slots):
                t = struct.unpack_from('<I', data, off + 4 * i)[0]
                if want and want & oident(t):
                    score += 1
            if score >= 3:
                cands[lo + off] = score
    named = orig.by_name.get(sym)

    def score(a):
        return sum(1 for i, want in enumerate(slots) if want and want & oident(orig.pe.u32(a + 4 * i)))
    # the original's own name wins when no candidate matches more slots (exported tables are named right;
    # an inferred second name, as CSimUnitNet's table named CSimSubNet's too, scores lower than the right one)
    if named is not None and (not cands or score(named) >= max(cands.values())):
        return named
    if not cands:
        raise SystemExit('ec.py: --vtmem %s: no original vftable matches its slots' % sym)
    best = sorted(cands.items(), key=lambda x: (-x[1], x[0]))
    if len(best) > 1 and best[1][1] == best[0][1]:
        # a tie between tables with the same slots so far (ISaveLoad's three): identical for the calls the
        # code makes through them; the read of the vptr compares by the name this table gets (vt_addr)
        tied = [a for a, sc in best if sc == best[0][1]]
        if any(orig.pe.read(a, 4 * len(slots)) != orig.pe.read(tied[0], 4 * len(slots)) for a in tied):
            raise SystemExit('ec.py: --vtmem %s: tied original candidates %s' % (
                sym, ' '.join('%08x' % a for a in tied)))
    return best[0][0]


def main(argv):
    if argv[:1] == ['--argsfile']:      # (runcases.py: hand-made objects exceed the Windows command line)
        import json
        argv = json.load(open(argv[1])) + argv[2:]
    new = argv[argv.index('--new') + 1]
    # --mapname NAME=ORIGVA,OURSYM[+OFF]: --name with our address taken from the current map
    while '--mapname' in argv:
        i = argv.index('--mapname')
        n, v = argv[i + 1].split('=', 1)
        o, s = v.split(',', 1)
        argv = argv[:i] + ['--name', '%s=%s,%08x' % (n, o, map_addr(new, s))] + argv[i + 2:]
    # --followmap ORIGVA=OURSYM: --follow with our address taken from the current map
    while '--followmap' in argv:
        i = argv.index('--followmap')
        o, s = argv[i + 1].split('=', 1)
        argv = argv[:i] + ['--follow', '%s=%08x' % (o, map_addr(new, s))] + argv[i + 2:]
    # --regmap NEWREG=ORIGREG (P8): an LTCG custom register convention of the function under test that names
    # its register inputs differently on the two sides (ToScene: the SSimPos in edx in the original, in ecx
    # in ours).  Our side's NEWREG gets the value the original side's ORIGREG has; repeat for a permutation.
    # ORIGREG may be argN: the original's stack argument N (an LTCG convention that passes `this` on the
    # stack where ours takes ecx).  --esp-delta D: the original pops D bytes more than ours (that `this`
    # argument); our esp after the return is compared as if it had popped them too.
    regmap = []
    while '--regmap' in argv:
        i = argv.index('--regmap')
        n, o = argv[i + 1].lower().split('=', 1)
        regmap.append((n, o))
        argv = argv[:i] + argv[i + 2:]
    esp_delta = 0
    if '--esp-delta' in argv:
        i = argv.index('--esp-delta')
        esp_delta = int(argv[i + 1], 0)
        argv = argv[:i] + argv[i + 2:]
    # --follow-tree DEPTH [--no-follow SUBSTR ...]: follow_tree() above (P8)
    skip = []
    while '--no-follow' in argv:
        i = argv.index('--no-follow')
        skip.append(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    if '--follow-tree' in argv:
        i = argv.index('--follow-tree')
        depth = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
        have = {argv[j + 1] for j in range(len(argv) - 1) if argv[j] == '--follow'}
        for o, n, nm in follow_tree(argv[0], new, depth, skip):
            if nm not in have:
                print('  follow-tree: %s original 0x%08x, new 0x%08x' % (nm, o, n))
                argv += ['--follow', '%08x=%08x' % (o, n)]
    # --vtmem ADDR=SYM[+OFF] (P10): a dword in generated memory that holds the address of a named image item,
    # per side (each side its own address of SYM): the real vftable of a hand-made object, so that its virtual
    # calls reach named image functions (callee pops from their `ret n`) instead of generated pointers.
    vtmem = []
    while '--vtmem' in argv:
        i = argv.index('--vtmem')
        a, s = argv[i + 1].split('=', 1)
        off = 0
        if '+' in s:
            s, o = s.rsplit('+', 1)
            off = int(o, 0)
        vtmem.append((int(a, 16), s, off))
        argv = argv[:i] + argv[i + 2:]
    # --follow-vt SYM:i,j,... (P10): execute the slot targets i, j of the vftable SYM on both sides (each side its
    # own table: vt_orig), so that a virtual call of a hand-made object runs the real method (GetClassID,
    # IsKindOf, ...) instead of a stub with a generated return value.
    fvt = []
    while '--follow-vt' in argv:
        i = argv.index('--follow-vt')
        s, sl = argv[i + 1].split(':', 1)
        fvt.append((s, [int(x, 0) for x in sl.split(',')]))
        argv = argv[:i] + argv[i + 2:]
    if fvt:
        import shutil
        import tempfile
        sys.path.insert(0, TOOLS)
        import p10env  # noqa: F401
        import emucheck as E_
        import dll_recipes
        src = dll_recipes.RECIPES['sh3sim']['original']
        tmp = tempfile.mkdtemp(prefix='p10fv_')
        try:
            copy = os.path.join(tmp, os.path.basename(src))
            shutil.copyfile(src, copy)
            orig = E_.Side('original', copy, image='sh3sim')
            nw = E_.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
            for s, slots in fvt:
                oa, na = vt_orig(orig, s, new), nw.by_name[s]
                for sl in slots:
                    argv += ['--follow', '%08x=%08x' % (orig.pe.u32(oa + 4 * sl), nw.pe.u32(na + 4 * sl))]
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
    # --nan-rate R (P10): each generated dword is a quiet NaN (0x7fc00000) with probability R (the same on both
    # sides: a deterministic function of the page content), so that the NaN paths of the x87 compares run
    # (emucheck's generated floats are never NaN).
    nan_rate = 0.0
    if '--nan-rate' in argv:
        i = argv.index('--nan-rate')
        nan_rate = float(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    cmd = [sys.executable, os.path.join(TOOLS, 'emucheck.py')] + argv
    if '--image' not in argv:
        cmd += ['--image', 'sh3sim']
    deps = os.path.join(os.path.dirname(os.path.abspath(new)), 'deps')
    if '--dlls' not in argv and os.path.isdir(deps):   # build_dll.py: OUT\deps; build_all_dlls.py: emucheck's
        cmd += ['--dlls', deps]                        # default (the directory above NEW's)
    cmd += pair_args(new)
    sys.path.insert(0, TOOLS)          # emucheck in this process (no command-line length limit)
    import p10env  # noqa: F401        (P10_PROGRESS: the private reports)
    import emucheck
    # (P10) NEWREG may also be argN: our side's stack argument N gets the original side's ORIGREG / argM
    # (the original passes it in a register, ours on the stack).  A callee-saved register that is a regmap
    # target on our side is compared as "preserved on both sides" (each side's value after the return equals
    # its own input), not by value, since the inputs differ by construction.
    if regmap:
        real = emucheck.emulate

        def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
            if side.label == 'new':
                src = dict(regs)
                srca = list(args)
                regs = dict(regs)
                args = list(args)
                for n, o in regmap:
                    v = srca[int(o[3:])] if o.startswith('arg') else src[o]
                    if n.startswith('arg'):
                        args[int(n[3:])] = v
                    else:
                        regs[n] = v
            r = real(side, fn_va, fn_end, regs, args, seed, case, opts)
            r['_in'] = dict(regs)
            return r
        emucheck.emulate = emulate
    if vtmem:
        import struct
        cur = [None]
        real_e = emucheck.emulate
        real_pc = emucheck.page_content

        def emulate_v(side, *a, **kw):
            for _, s, _ in vtmem:           # (resolved here, outside unicorn's hooks: their errors would be
                vt_addr(side, s)            # swallowed and show as a fault of the run)
            cur[0] = side
            try:
                return real_e(side, *a, **kw)
            finally:
                cur[0] = None

        resolved = {}

        def vt_addr(side, s):
            """our side: the map name.  The original: the vftable whose slot targets carry the same names as
            ours (the original's names of unexported vftables are inferred by the reports and can belong to a
            neighbouring table: CSimUnitNet's named CSimSubNet's); cached per run"""
            if side.label == 'new':
                if s not in side.by_name:
                    raise SystemExit('ec.py: --vtmem %s not in our map' % s)
                return side.by_name[s]
            if s in resolved:
                return resolved[s]
            a = resolved[s] = vt_orig(side, s, new)
            # the original's name of that table becomes `s` alone (an inferred second ??_7 name there, e.g.
            # CSimSubNet's at CSimUnitNet's table, would translate a read of the vptr to the wrong table)
            side.pe.names[a] = {n for n in side.pe.names.get(a, ()) if not n.startswith('??_7')} | {s}
            side.pe._sorted = None
            side.by_name[s] = a
            return a

        def page_content(seed, case, page, fill):
            out = bytearray(real_pc(seed, case, page, fill))
            side = cur[0]
            for a, s, off in vtmem:
                if page <= a < page + emucheck.PAGE and side is not None:
                    struct.pack_into('<I', out, a - page, vt_addr(side, s) + off)
            return bytes(out)
        emucheck.emulate = emulate_v
        emucheck.page_content = page_content
        # a read of a --vtmem dword is compared by the table it holds (emucheck compares reads outside the
        # images raw: there both sides start from the same bytes, which is not so for these per-side dwords)
        vt_at = {a for a, _, _ in vtmem}
        real_re = emucheck.read_entries

        def read_entries(t, side, rec):
            reads = rec.get('reads') or {}
            if any(a in vt_at for a, _ in reads):
                reads = dict(reads)
                for (a, n), v in list(reads.items()):
                    if a in vt_at and n == 4 and v is not None:
                        reads[(a, n)] = ('vtmem', emucheck.read_value_key(t, side, 4, v))
                rec = dict(rec, reads=reads)
            return real_re(t, side, rec)
        emucheck.read_entries = read_entries
    if nan_rate:
        import random
        import struct as st_
        real_pc2 = emucheck.page_content

        def page_content_nan(seed, case, page, fill):
            out = bytearray(real_pc2(seed, case, page, fill))
            rng = random.Random((seed * 7919 + case) * 0x100000 + (page >> 12))
            fixed = [(a, len(b)) for a, b in emucheck.OVERLAYS.items() if a < page + emucheck.PAGE and
                     a + len(b) > page] + [(a, 4) for a, _, _ in vtmem]
            for i in range(0, emucheck.PAGE, 4):
                if rng.random() < nan_rate and not any(a <= page + i < a + n for a, n in fixed):
                    st_.pack_into('<I', out, i, 0x7fc00000)
            return bytes(out)
        emucheck.page_content = page_content_nan
    saved = [n for n, o in regmap if n in ('ebx', 'esi', 'edi', 'ebp')]
    if esp_delta or saved:
        real_cmp = emucheck.compare

        def compare(t, ra, rb, ret_kind, ftol):
            if rb.get('regs'):
                regs = dict(rb['regs'], esp=rb['regs']['esp'] + esp_delta)
                for n in saved:
                    if regs[n] == rb['_in'][n] and ra.get('regs') and ra['regs'][n] == ra['_in'][n]:
                        regs[n] = ra['regs'][n]
                rb = dict(rb, regs=regs)
            return real_cmp(t, ra, rb, ret_kind, ftol)
        emucheck.compare = compare
    # (P10) a pointer to a stack local stored into memory both sides write (a list head that is a local of
    # the function: its nodes' back pointers): the two frame layouts differ, so the values do; both values in
    # the emulation stack are taken as equal (the stores themselves are still compared)
    real_cmp2 = emucheck.compare
    lo, top = emucheck.STACK_TOP - 0x100000, emucheck.STACK_TOP

    def compare_stack(t, ra, rb, ret_kind, ftol):
        wb = rb.get('writes')
        if wb and ra.get('writes'):
            wa = {}
            for a, v in ra['writes'].items():
                n = t.orig_to_new(a)
                if not isinstance(n, tuple):
                    wa[n] = (a, v)
            wb = dict(wb)
            for base in set(k & ~3 for k in wb if not isinstance(k, tuple)):
                db = [wb.get(base + i) for i in range(4)]
                da = [wa.get(base + i, (None, None))[1] for i in range(4)]
                if None in db or None in da:
                    continue
                xa = int.from_bytes(bytes(da), 'little')
                xb = int.from_bytes(bytes(db), 'little')
                same = xa != xb and lo <= xa < top and lo <= xb < top
                # (a flag bit stored into the high byte of a vptr: the vftables compared by name)
                if not same and xa != xb and (xa ^ xb) & 0x80000000 == 0 and xa & 0x80000000:
                    pa, pb = xa & 0x7fffffff, xb & 0x7fffffff
                    same = t.orig.in_image(pa) and t.orig_to_new(pa) == pb
                if same:
                    for i in range(4):
                        wb[base + i] = da[i]
            rb = dict(rb, writes=wb)
        return real_cmp2(t, ra, rb, ret_kind, ftol)
    emucheck.compare = compare_stack
    # (P10) reads of IAT slots are not inputs: one side loads an import's address into a register before a
    # loop that may not run (the original hoists `mov ebx, [__imp_Link]`), the other at each call
    real_re2 = emucheck.read_entries

    def read_entries_noiat(t, side, rec):
        loc, c, n = real_re2(t, side, rec)
        loc = {k: v for k, v in loc.items() if not (isinstance(k[0], tuple) and k[0][:1] == ('iat',))}
        return loc, c, n
    emucheck.read_entries = read_entries_noiat
    if os.environ.get('P10_FPTRACE') == '1':
        # (diagnosis) each x87 multiset entry with the eip that made it; the entries of one side only are
        # printed per differing case, to find the site of an FPXO difference
        from unicorn import x86_const as X_
        real_inst = emucheck.install_fpx_hooks

        class TraceList(list):
            def __init__(self, uc):
                super().__init__()
                self.uc, self.eips = uc, []

            def append(self, v):
                self.eips.append(self.uc.reg_read(X_.UC_X86_REG_EIP))
                super().append(v)

        def inst(uc, side, ranges, state, map_page=None):
            state['fpx'] = TraceList(uc)
            return real_inst(uc, side, ranges, state, map_page)
        emucheck.install_fpx_hooks = inst
        real_cmp3 = emucheck.compare

        def compare_tr(t, ra, rb, ret_kind, ftol):
            out = real_cmp3(t, ra, rb, ret_kind, ftol)
            xa, xb = ra.get('fpx'), rb.get('fpx')
            if out and isinstance(xa, TraceList) and isinstance(xb, TraceList):
                import collections as C_
                ca, cb = C_.Counter(map(repr, xa)), C_.Counter(map(repr, xb))
                for lab, x in (('orig', xa), ('new', xb)):
                    other = cb if lab == 'orig' else ca
                    left = C_.Counter(other)
                    for e, v in zip(x.eips, x):
                        if left[repr(v)] > 0:
                            left[repr(v)] -= 1
                        else:
                            print('  fptrace %s 0x%08x %s' % (lab, e, repr(v)[:120]))
            return out
        emucheck.compare = compare_tr
    return emucheck.main(cmd[2:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
