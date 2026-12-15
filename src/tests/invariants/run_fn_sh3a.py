r"""run_fn_sh3a.py [--exe SH3EXE] [--only NAME,...] [--vs2022] [--list]: differentials of sh3.exe's float functions
against the emulated ORIGINAL 1.4b sh3.exe (docs/modernization/TEST_PLAN.md T3 / T4, the functions list: the slice
`sh3!` ids before `sh3!CPageNetSync::IsOutOfRangeA`, round 2).

Each case of CASES (fn_sh3a_cases.py) runs ONE function of the original (a copy of sh3.exe.vanilla, read as data)
and the same function of OUR VC7.1 sh3.exe (re/tools/build_exe.py; its .map) in re/tools/emucheck.py's emulator on
the same inputs (src/tests/Stability/t7emu.py's Pair: every [Stability] variable 0, the community-patch options 0,
i.e. the fixes off = 1.4b).  emucheck compares the return value, every byte written outside the stack, the call
trace with its arguments and the memory read; callees are stubs (their effects are not modelled), so a case checks
the function's own logic.  A case passes when no input differs and at least `min_equal` inputs returned on both
sides (inputs that fault or time out on both sides count separately and prove nothing).

The original's address of a function is the one the reconstruction's reports (re/progress/sh3exe, read only) give
its decorated name, else the `// FUNCTION: SH3 0x...` annotation in front of its definition in our source, else
the case's own 'ova'.  A function that exists only in our build (a helper our source splits out of a 1.4b function,
e.g. an inline function VC7.1 did not inline) is checked through its 1.4b caller: the case runs the caller with our
helper executed for real ('follow').

--vs2022: the emulator compares the x87 code of the VC7.1 build with the original's; the VS2022 image (SSE2, other
inlining) is not comparable call by call, so this mode only says so and passes (VS2022 against VC7.1 is
src/tests/diff's run_diff), as Stability/run_t7.py.  Exit status 0 = every case passed.
"""
import argparse
import collections
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TESTS, 'Stability'))
sys.path.insert(0, HERE)
import t7emu  # noqa: E402  (thistree first)
import emucheck  # noqa: E402
import toolpaths  # noqa: E402
import fn_sh3a_cases  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
OUT = os.path.join(HERE, 'build', 'fn_sh3a')
VANILLA_EXE = os.path.join(toolpaths.VANILLA, 'sh3.exe.vanilla')
CASES = fn_sh3a_cases.CASES
CP_RANGE = (0, 0)      # g_cp (main)


def log(msg):
    print(msg)
    sys.stdout.flush()


# the game DLLs sh3.exe imports from: our VC7.1 builds give emucheck the callee pops of those imports
DLLS = 'kernel,simdata,filemanager,messagenet,drawlib,utils,statemachine,missionengine,intro,movietex'


def build_exe():
    """Our VC7.1 sh3.exe (OUT\\exe) and the DLLs it imports (OUT\\<image>, build_all_dlls.py), as run_t7."""
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_all_dlls.py'), OUT, '--only', DLLS, '--jobs', '2',
                        '--no-check'], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    d = os.path.join(OUT, 'exe')
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_exe.py'), d, '--no-icon', '--jobs', '2'],
                       capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_exe.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    return os.path.join(d, 'sh3.exe')


# differences of every function that are no behaviour: (regex of emucheck's difference text, why)
KNOWN = [
    (r'read of iat kernel\.dll!(\?\?0Transform3D@@QAE@_N@Z|\?\?[01]sStdNameFinder@@|\?Get@sAutoPointer@@)',
     'the original reads the import slot of a Kernel function ours has inline (kernel_inlines)'),
    (r'call \d+ imp:kernel\.dll!\?EngAlloc@@YAPAXIPBDH@Z arg 2: ',
     'EngAlloc(size, file, line): the third argument is the allocation\'s source line (Kernel\'s allocation '
     'bookkeeping), which moves with every edit of our source'),
]


def _drop_noop_writes(res, side):
    """t7emu.Pair's rule (writes into the image that leave the bytes as they were are invisible), per written run of
    bytes instead of per byte: a pointer stored over another one keeps its bytes that happen to agree (t7emu drops
    those and the store then compares as `written partly')."""
    img = side.image_bytes
    w = res['writes']
    inimg = sorted(a for a in w if side.lo <= a < side.hi)
    run = []
    for a in inimg + [None]:
        if run and (a is None or a != run[-1] + 1):
            if all(img[x - side.lo] == w[x] for x in run):
                for x in run:
                    del w[x]
            run = []
        if a is not None:
            run.append(a)


t7emu.Pair._drop_noop_writes = staticmethod(_drop_noop_writes)


def _parse_float(t):
    """CommunityPatches.cpp ParseFloat (its digit loops in double), or None."""
    neg = t[:1] == '-'
    if t[:1] in '+-' and t:
        t = t[1:]
    v, digits, i = 0.0, 0, 0
    while i < len(t) and t[i].isdigit():
        v = v * 10.0 + int(t[i])
        i += 1
        digits += 1
    if i < len(t) and t[i] == '.':
        f = 0.1
        i += 1
        while i < len(t) and t[i].isdigit():
            v += int(t[i]) * f
            i += 1
            digits += 1
            f *= 0.1
    if not digits:
        return None
    if i < len(t) and t[i] in 'eE':
        i += 1
        eneg = t[i:i + 1] == '-'
        if t[i:i + 1] in ('+', '-'):
            i += 1
        e = 0
        while i < len(t) and t[i].isdigit():
            e = e * 10 + int(t[i]) if e < 1000 else e
            i += 1
        for _ in range(e):
            v = v / 10.0 if eneg else v * 10.0
    if i != len(t):
        return None
    return -v if neg else v


def _parse_uint(t):
    try:
        return int(t, 16) if t[:2].lower() == '0x' else int(t, 10)
    except ValueError:
        return None


def cp_vanilla(pair):
    """g_cp as CommunityPatches::SetVanilla fills it (the game without communitypatches.ini, or [General]
    Enabled=0: 1.4b's behaviour), from the option table s_options of OUR image (CommunityPatches::Options returns
    it; each entry: section, key, type, count, size, offset, gwx, vanilla, lo, hi) and Apply's parsers (no clamping:
    SetAll passes clamped = NULL).  Returns (g_cp address, bytes)."""
    import capstone
    import struct
    new = pair.new
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    va = new.by_name['?Options@CommunityPatches@@YAPBUOptionDesc@1@PAH@Z']
    count = table = None
    for i in md.disasm(new.pe.read(va, 0x20), va):
        m = re.match(r'mov (dword ptr \[eax\]|eax), (0x[0-9a-f]+)$', i.mnemonic + ' ' + i.op_str)
        if m and m.group(1) == 'eax':
            table = int(m.group(2), 16)
        elif m:
            count = int(m.group(2), 16)
    gcp = new.by_name['?g_cp@@3UCommunityPatchOptions@@A']

    def cstr(a):
        b = new.pe.read(a, 512)
        return b[:b.index(b'\0')].decode('latin-1')
    entries = [struct.unpack('<IIBBHIIIff', new.pe.read(table + 32 * k, 32)) for k in range(count)]
    size = max(e[5] + e[4] for e in entries)
    buf = bytearray(size)
    for sec, key, typ, cnt, fsize, off, gwx, van, lo, hi in entries:
        raw = cstr(van).strip(' \t')
        if typ == 4:                                    # kString
            t = raw.encode('latin-1')[:fsize - 1]
            buf[off:off + fsize] = t + bytes(fsize - len(t))
            continue
        raw = raw.split(';')[0].strip(' \t')
        items = [raw] if typ < 4 else [x.strip(' \t') for x in raw.split(',')]
        vals = []
        for t in items:
            if typ == 0:
                v = {'1': 1, 'true': 1, 'on': 1, 'yes': 1, '0': 0, 'false': 0, 'off': 0, 'no': 0}.get(t.lower())
                vals.append(None if v is None else bytes([v]))
            elif typ in (1, 6):
                neg = t[:1] == '-'
                u = _parse_uint(t.lstrip('+-'))
                vals.append(None if u is None else struct.pack('<I', (-u if neg else u) & 0xffffffff))
            elif typ in (2, 5):
                f = _parse_float(t)
                vals.append(None if f is None else struct.pack('<f', f))
            else:
                u = _parse_uint(t)
                vals.append(None if u is None else struct.pack('<I', u))
        if None in vals or (typ >= 5 and len(vals) != cnt):
            raise SystemExit('cp_vanilla: cannot parse %s/%s = %r' % (cstr(sec), cstr(key), raw))
        b = b''.join(vals)
        buf[off:off + len(b)] = b
    return gcp, bytes(buf)


def kernel_inlines():
    """The four Kernel.dll functions 1.4b's sh3.exe calls through its imports and our sh3.exe has inline (Kernel.h's
    client inline bodies, docs/ENGINE_HEADERS.md): on the original's side the import runs the ORIGINAL Kernel.dll's
    code (read from the Steam Kernel.dll, the reference of 1.4b) instead of a stub, so both sides do the same work
    and the call is not recorded (as ours makes none).  Kernel's own addresses in that code become what our inline
    body sees: an exported vftable -> the value of our import slot (emucheck's fake import address), the call of
    Transform3D::Init -> a call of the import (a stub, recorded as ours is)."""
    import struct
    import check_dll
    import dll_recipes
    k = check_dll.PE(dll_recipes.RECIPES['kernel']['original'])
    ex = {n: va for n, (_, va) in k.exports.items()}
    by_va = {}
    for n, va in ex.items():
        by_va.setdefault(va, n)
    out = {}
    for name in ('?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ', '??0sStdNameFinder@@QAE@PAD@Z',
                 '??1sStdNameFinder@@UAE@XZ'):
        code = bytearray(k.read(ex[name], 0x20))
        code = code[:code.index(0xc3) + 1] if name.startswith('?Get') or name.startswith('??1') else \
            code[:code.index(b'\xc2\x04\x00') + 3]
        for i in range(len(code) - 3):          # exported data addresses (the vftables) -> our import slot's value
            v = struct.unpack_from('<I', code, i)[0]
            if v in by_va and not k.is_code(v):
                struct.pack_into('<I', code, i, emucheck.imp_target('kernel.dll!' + by_va[v]))
        out['imp:kernel.dll!' + name] = bytes(code)
    # Transform3D::Transform3D(bool init) = Kernel 0x100010b0: flag (+0x30) = false; if (init) Init(true, true)
    ctor = k.read(ex['??0Transform3D@@QAE@_N@Z'], 0x1a)
    assert ctor.hex() == '8a44240484c0c64130007409' '6a016a01e8db910000' '8bc1c20400', ctor.hex()
    out['imp:kernel.dll!??0Transform3D@@QAE@_N@Z'] = bytes.fromhex(
        '8a44240484c0c6413000740b' '6a016a01' 'ba' + struct.pack('<I', emucheck.imp_target(
            'kernel.dll!?Init@Transform3D@@QAEX_N0@Z')).hex() + 'ffd2' '8bc1c20400')
    return out


def unify_names(pair):
    """Our decorated name added to the original's function of the same qualified name when each side has exactly
    one function of that name (the reports spell some parameter types otherwise: GetSpeedKnots(SUnitSim *) is our
    GetSpeedKnots(unit_Ship *)), so the call traces compare the callee, not the spelling of its types."""
    def bare(side):
        out = {}
        for va, ns in side.pe.names.items():
            if not side.pe.is_code(va):
                continue
            for n in ns:
                m = re.match(r'\?([^@?]+(?:@[^@?]+)*?)@@', n)
                if m and n.startswith('?') and not n.startswith('??_'):
                    out.setdefault(m.group(1), set()).add(va)
        return out
    bo, bn = bare(pair.orig), bare(pair.new)
    n = 0
    # the renamed functions (cleanup C9: address names became names): our source's `// FUNCTION: SH3 0x...`
    # annotation gives the original's address of our qualified name
    quals = {}
    for k, vas in bn.items():
        q = '::'.join(reversed(k.split('@')))
        quals.setdefault(q, set()).update(vas)
    for q, ovas in fn_sh3a_cases._annotations().items():
        if len(ovas) != 1 or len(quals.get(q, ())) != 1:
            continue
        ova, nva = ovas[0], next(iter(quals[q]))
        if not pair.orig.pe.is_code(ova):
            continue
        for nm in pair.new.pe.names[nva] - pair.orig.pe.names.get(ova, set()):
            if nm.startswith('?'):
                pair.orig.pe.add_name(ova, nm)
                pair.orig.by_name.setdefault(nm, ova)
                n += 1
    for k, vas in bo.items():
        if len(vas) == 1 and len(bn.get(k, ())) == 1:
            ova, nva = next(iter(vas)), next(iter(bn[k]))
            names = pair.new.pe.names[nva] - pair.orig.pe.names.get(ova, set())
            for nm in names:
                if nm.startswith('?' + k + '@@'):
                    pair.orig.pe.add_name(ova, nm)
                    pair.orig.by_name.setdefault(nm, ova)
                    n += 1
    pair.orig._ident.clear()
    return n


def pair_operands(pair, ova, nva):
    """Name the original's data operands of the function under test after ours where the two instruction streams
    align (difflib over mnemonics and operand shapes): the statics our build moved (an unnamed 1.4b static is
    otherwise translated as `nearest name + offset', which is wrong where our data layout differs).  An original
    address that already carries a name our map has keeps it (that pairing is evidence; this one only fills in
    the unnamed)."""
    import capstone
    import difflib
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True

    def insns(side, va):
        end = side.extent(va)
        b = side.pe.read(va, end - va) or b''
        out = []
        for i in md.disasm(b, va):
            data = []
            for op in i.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0:
                    data.append(op.mem.disp & 0xffffffff)
                elif op.type == capstone.x86.X86_OP_IMM and i.mnemonic in ('push', 'mov'):
                    v = op.imm & 0xffffffff
                    if side.in_image(v) and not side.pe.is_code(v):
                        data.append(v)
            shape = re.sub(r'0x[0-9a-f]+', 'N', i.op_str)
            out.append((i.mnemonic + ' ' + shape, data))
            if i.mnemonic == 'int3':
                break
        return out
    a, b = insns(pair.orig, ova), insns(pair.new, nva)
    sm = difflib.SequenceMatcher(None, [x[0] for x in a], [x[0] for x in b], autojunk=False)
    n = 0
    pairs = [(blk.a + k, blk.b + k) for blk in sm.get_matching_blocks() for k in range(blk.size)]
    # (and an instruction shape with a data operand that occurs once on each side, wherever it moved)
    ca = collections.Counter(x[0] for x in a)
    cb = collections.Counter(x[0] for x in b)
    ib = {x[0]: j for j, x in enumerate(b)}
    pairs += [(i, ib[x[0]]) for i, x in enumerate(a) if x[1] and ca[x[0]] == 1 and cb.get(x[0]) == 1]
    if True:
        for ia, jb in pairs:
            da, db = a[ia][1], b[jb][1]
            if len(da) != len(db):
                continue
            for x, y in zip(da, db):
                if not pair.orig.in_image(x) or not pair.new.in_image(y):
                    continue
                if any(nm in pair.new.by_name for nm in pair.orig.pe.names.get(x, ())):
                    continue
                names = pair.new.pe.names.get(y)
                nm = sorted(names)[0] if names else 'st_%08x' % x
                if not names:
                    pair.new.pe.add_name(y, nm)
                    pair.new.by_name.setdefault(nm, y)
                pair.orig.pe.add_name(x, nm)
                pair.orig.by_name.setdefault(nm, x)
                n += 1
    return n


def own_helpers(pair, nva, c, depth=3):
    """[(None, our symbol)]: the direct callees of our function that 1.4b has no function for (helpers our source
    splits out of a 1.4b function, which 1.4b has inline): executed for real on our side, so they compare with
    the original's inline code (and their own helpers, to `depth`).  Not the switch helpers
    (emucheck --stab-off drops their calls) nor a case's 'stub' names."""
    out, seen, todo = [], set(), [(nva, 0)]
    while todo:
        va, d = todo.pop()
        end = pair.new.extent(va)
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:end - pair.new.lo], va):
            if i.mnemonic not in ('call', 'jmp') or not i.op_str.startswith('0x'):
                continue
            t = int(i.op_str, 16)
            names = pair.new.pe.names.get(t, set())
            if t in seen or not names or not pair.new.pe.is_code(t):
                continue
            seen.add(t)
            if any(n in pair.orig.by_name for n in names) or pair.new.pe.thunk_import(t):
                continue
            # (the community-patch code, cp::* and its hooks, runs for real: with its options 0 (emucheck
            # --stab-off) a hook returns the 1.4b value it is given; the switch helpers stay stubs)
            if any((emucheck.STAB_CALLS.search(n) and '@cp@@' not in n) or n in c.get('stub', ())
                   or n in c.get('intrinsics', {}) for n in names):
                continue
            if any(n in pair.new.lib_names for n in names):
                continue
            out.append((None, sorted(names)[0]))
            if d + 1 < depth:
                todo.append((t, d + 1))
    return out


def run_case(pair, c):
    """(ok, line, examples) of one case."""
    sym = c['sym']
    ova = fn_sh3a_cases.original_address(c)
    if ova is None:
        return False, 'no original address for %s' % sym, []
    f = pair.func(ova, c['run'] if c.get('run') else sym)
    # an original function ICF folded under another name ('names'), and the globals a case sets ('data'): ours
    for va, nm in list(c.get('names', ())) + [(o, n) for o, n, _ in c.get('data', ()) if o and isinstance(n, str)]:
        pair.orig.pe.add_name(va, nm)
        pair.orig.by_name.setdefault(nm, va)
        pair.orig._ident.pop(va, None)
    pair_operands(pair, f[0], f[2])
    for o, s in c.get('follow', []):
        if o is not None:
            pair_operands(pair, o, pair.new.by_name[s])
    follow = list(c.get('follow', [])) + own_helpers(pair, f[2], c)
    pair.follow(follow)
    pair.opts['pops'] = dict(c.get('pops', {}))
    for slot, pop in c.get('vpops', {}).items():        # gen_chain's vtable (fn_sh3a_cases)
        pair.opts['pops'][fn_sh3a_cases.obj(1) + 0x800 + 16 * slot] = pop
    pair.opts['max_insns'] = c.get('max_insns', 30000)
    cases = fn_sh3a_cases.inputs(pair, c)
    known = [re.compile(k) for k in c.get('known', ())] + [re.compile(k) for k, _ in KNOWN]
    accepted = [0]
    compare = emucheck.compare

    def compare_known(t, ra, rb, ret_kind, ftol):
        # a difference the user decided (the case's 'known': regexes of emucheck's difference texts, with the
        # decision in the case's 'note') is counted, not failed
        diffs, n = compare(t, ra, rb, ret_kind, ftol)
        rest, hit = [], False
        for d in diffs:
            m = re.match(r'(reads|memory) \(\d+\): (.*)$', d)
            items = m.group(2).split('; ') if m else [d]
            keep = [x for x in items if not any(k.search(x) for k in known)]
            hit |= len(keep) < len(items)
            if keep:
                rest.append('%s (%d): %s' % (m.group(1), len(keep), '; '.join(keep)) if m else d)
        if hit:
            accepted[0] += 1
        return rest, n
    emucheck.compare = compare_known
    # 'intrinsics': {our callee: hex x86 code} run instead of the callee on our side, silently (e.g. a
    # community-patch option at its default, where the emulator's options are 0)
    for n, h in c.get('intrinsics', {}).items():
        emucheck.INTRINSICS[n] = bytes.fromhex(h)
        emucheck.SILENT.add(n)
    try:
        r = pair.off_check(f, c.get('ret', 'auto'), cases, [], ftol=0.0,
                           own_reads=list(c.get('own_reads', ())) + [CP_RANGE])
    finally:
        emucheck.compare = compare
        for n in c.get('intrinsics', {}):
            emucheck.INTRINSICS.pop(n, None)
            emucheck.SILENT.discard(n)
    need = c.get('min_equal', 1)
    ok = r['different'] == 0 and r['equal'] >= need
    line = '%d inputs: %d equal, %d both faulted, %d both timed out, %d different' % (
        len(cases), r['equal'], r['fault'], r['timeout'], r['different'])
    if accepted[0]:
        line += ' (%d with a known difference: %s)' % (accepted[0], c.get('note', 'KNOWN'))
    return ok, line, r['examples']


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--exe', help='our VC7.1 sh3.exe (build_exe.py; its sh3.map next to it; the DLLs it imports '
                    'built by build_all_dlls.py into the folder above it)')
    ap.add_argument('--only', help='comma list of case ids (prefixes, with or without sh3!)')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--list', action='store_true', help='list the cases and exit')
    ap.add_argument('--part', help='K/N: only the K-th of N slices of the cases (parallel runs)')
    a = ap.parse_args(argv)
    if a.list:
        for c in CASES:
            log('%-50s %s' % (c['id'], c['sym']))
        return 0
    if a.vs2022:
        log('run_fn_sh3a --vs2022: the emulator differential compares the VC7.1 build with the original; nothing '
            'to run for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    if not os.path.exists(VANILLA_EXE):
        log('SKIP: no original sh3.exe (%s)' % VANILLA_EXE)
        return 0
    cases = CASES
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        keys = [k if k.startswith('sh3!') else 'sh3!' + k for k in keys]
        cases = [c for c in CASES if any(c['id'] == k[:-1] if k.endswith('$') else c['id'].startswith(k) for k in keys)]
    if a.part:
        k, n = (int(x) for x in a.part.split('/'))
        cases = cases[k - 1::n]
    t0 = time.time()
    exe = a.exe or build_exe()
    log('our sh3.exe: %s (%.0f s)' % (exe, time.time() - t0))
    pair = t7emu.Pair('sh3exe', VANILLA_EXE, exe)
    # the community-patch options as without communitypatches.ini (1.4b), not 0; their reads by our side only
    # are not compared (own_reads of every case)
    gcp, cpb = cp_vanilla(pair)
    b = bytearray(pair.base_new)
    b[gcp - pair.new.lo:gcp - pair.new.lo + len(cpb)] = cpb
    pair.base_new = pair.new.image_bytes = bytes(b)
    global CP_RANGE
    CP_RANGE = (gcp, gcp + len(cpb))
    for n, code in kernel_inlines().items():
        emucheck.INTRINSICS[n] = code
        emucheck.SILENT.add(n)
    log('%d unnamed statics paired by the MATCH functions, %d function names unified' % (
        emucheck.pair_statics(pair.orig, pair.new, 'sh3exe'), unify_names(pair)))
    bad = 0
    try:
        for c in cases:
            t1 = time.time()
            try:
                ok, line, ex = run_case(pair, c)
            except SystemExit as e:
                ok, line, ex = False, 'error: %s' % e, []
            bad += not ok
            log('%s %-46s %s  (%.1f s)' % ('PASS' if ok else 'FAIL', c['id'], line, time.time() - t1))
            for e in ex:
                log('       ' + e)
    finally:
        pair.close()
    log('%d case(s), %d failed' % (len(cases), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
