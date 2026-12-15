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
    (r'call \d+ imp:kernel\.dll!\?EngAlloc@@YAPAXIPBDH@Z arg 2: ',
     'EngAlloc(size, file, line): the third argument is the allocation\'s source line (Kernel\'s allocation '
     'bookkeeping), which moves with every edit of our source'),
]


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
    for blk in sm.get_matching_blocks():
        for k in range(blk.size):
            da, db = a[blk.a + k][1], b[blk.b + k][1]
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


def run_case(pair, c):
    """(ok, line, examples) of one case."""
    sym = c['sym']
    ova = fn_sh3a_cases.original_address(c)
    if ova is None:
        return False, 'no original address for %s' % sym, []
    f = pair.func(ova, c['run'] if c.get('run') else sym)
    pair_operands(pair, f[0], f[2])
    for o, s in c.get('follow', []):
        if o is not None:
            pair_operands(pair, o, pair.new.by_name[s])
    pair.follow(c.get('follow', []))
    pair.opts['pops'] = dict(c.get('pops', {}))
    pair.opts['max_insns'] = c.get('max_insns', 30000)
    cases = fn_sh3a_cases.inputs(pair, c)
    known = [re.compile(k) for k in c.get('known', ())] + [re.compile(k) for k, _ in KNOWN]
    accepted = [0]
    compare = emucheck.compare

    def compare_known(t, ra, rb, ret_kind, ftol):
        # a difference the user decided (the case's 'known': regexes of emucheck's difference texts, with the
        # decision in the case's 'note') is counted, not failed
        diffs, n = compare(t, ra, rb, ret_kind, ftol)
        rest = [d for d in diffs if not any(k.search(d) for k in known)]
        if len(rest) < len(diffs):
            accepted[0] += 1
        return rest, n
    emucheck.compare = compare_known
    try:
        r = pair.off_check(f, c.get('ret', 'auto'), cases, [], ftol=0.0, own_reads=c.get('own_reads', ()))
    finally:
        emucheck.compare = compare
    need = c.get('min_equal', 1)
    ok = r['different'] == 0 and r['equal'] >= need
    line = '%d inputs: %d equal, %d both faulted, %d both timed out, %d different' % (
        len(cases), r['equal'], r['fault'], r['timeout'], r['different'])
    if accepted[0]:
        line += ' (%d with a known difference: %s)' % (accepted[0], c.get('note', ''))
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
