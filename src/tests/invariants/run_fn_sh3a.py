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
OWN_RANGES = []        # other statics only ours has and tests (main)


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
    (r'call \d+ imp:kernel\.dll!\?EngAlloc@@YAPAXIPBDH@Z arg 1: ',
     'EngAlloc(size, file, line): the second argument is the allocation\'s source file name (Kernel\'s allocation '
     'bookkeeping; our source paths differ)'),
    (r'read of iat kernel\.dll!(\?\?0Transform3D@@QAE@_N@Z|\?\?[01]sStdNameFinder@@|\?Get@sAutoPointer@@|\?\?0sVirtual@@QAE@XZ)',
     'the original reads the import slot of a Kernel function ours has inline (kernel_inlines)'),
    (r'read of iat messagenet\.dll!(\?\?0SIDNet@|\?IsNil@SIDNet@|\?SetNil@SIDNet@|\?\?4SIDNet@)',
     'the original reads the import slot of a MessageNet SIDNet member ours has inline (kernel_inlines)'),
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
    """The five Kernel.dll functions 1.4b's sh3.exe calls through its imports and our sh3.exe has inline (Kernel.h's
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
                 '??1sStdNameFinder@@UAE@XZ', '??0sVirtual@@QAE@XZ'):
        code = bytearray(k.read(ex[name], 0x20))
        code = code[:code.index(0xc3) + 1] if not name.startswith('??0sStd') else \
            code[:code.index(b'\xc2\x04\x00') + 3]
        for i in range(len(code) - 3):          # exported data addresses (the vftables) -> our import slot's value
            v = struct.unpack_from('<I', code, i)[0]
            if v in by_va and not k.is_code(v):
                struct.pack_into('<I', code, i, emucheck.imp_target('kernel.dll!' + by_va[v]))
        out['imp:kernel.dll!' + name] = bytes(code)
    # MessageNet's SIDNet members (IMessageNet.h: inline in our sh3.exe, imported by 1.4b): the original
    # MessageNet.dll's bodies (no calls, no absolute addresses), up to the int3 padding
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    m = check_dll.PE(dll_recipes.RECIPES['messagenet']['original'])
    mex = {n: va for n, (_, va) in m.exports.items()}
    for name in ('?IsNil@SIDNet@MsgNet@@QAE_NXZ', '?SetNil@SIDNet@MsgNet@@QAEXXZ', '??0SIDNet@MsgNet@@QAE@XZ',
                 '??4SIDNet@MsgNet@@QAEAAU01@ABU01@@Z'):
        raw = m.read(mex[name], 0x40)
        n = 0
        for i in md.disasm(raw, mex[name]):
            if i.mnemonic == 'int3':
                break
            assert i.mnemonic != 'call' and not re.search(r'0x1[0-9a-f]{7}\]', i.op_str), (name, i.op_str)
            n = i.address + i.size - mex[name]
        out['imp:messagenet.dll!' + name] = bytes(raw[:n])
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
    # globals: the 1.4b address our definition's comment gives (data_comments), for an unnamed original address
    ours = {}
    for nm in pair.new.by_name:
        mm = re.match(r'\?([A-Za-z_]\w*)@@3', nm)
        if mm:
            ours.setdefault(mm.group(1), []).append(nm)
    for bare, ovas in fn_sh3a_cases.data_comments().items():
        if len(ovas) != 1 or len(ours.get(bare, ())) != 1:
            continue
        ova = next(iter(ovas))
        nm = ours[bare][0]
        if pair.orig.in_image(ova) and not pair.orig.pe.is_code(ova) and not pair.orig.pe.names.get(ova) \
                and nm not in pair.orig.by_name:
            pair.orig.pe.add_name(ova, nm)
            pair.orig.by_name[nm] = ova
            n += 1
    # string literals: our ??_C@ constant's bytes found in the original image (at a string start, or 4-aligned for
    # eight bytes and more) and nowhere
    # named there: the same literal (`data/NavalAcademy/%s/...' at 0x5237c4)
    ob = pair.orig.image_bytes
    for nm, va in list(pair.new.by_name.items()):
        if not nm.startswith('??_C@_0'):
            continue
        nb = pair.new.image_bytes
        o = va - pair.new.lo
        e = nb.find(b'\0', o)
        if e < 0 or e - o < 2 or e - o > 200:
            continue
        lit = nb[o:e + 1]
        k = ob.find(lit)
        while k >= 0:      # (every copy that starts a string: the same text, compared by name)
            ova = pair.orig.lo + k
            if (not k or ob[k - 1] == 0 or (ova % 4 == 0 and len(lit) >= 8)) and not pair.orig.pe.names.get(ova) and not pair.orig.pe.is_code(ova):
                pair.orig.pe.add_name(ova, nm)
                pair.orig.by_name.setdefault(nm, ova)
                n += 1
            k = ob.find(lit, k + 1)
    pair.orig._ident.clear()
    pair.orig._ident[0x51760c] = frozenset(['_atexit'])
    return n


TRIVIAL = {b'\xc3': 'ret', b'\x33\xc0\xc3': 'return 0', b'\x32\xc0\xc3': 'return false',
           b'\xb0\x01\xc3': 'return true', b'\xb8\x01\x00\x00\x00\xc3': 'return 1'}


def name_trivial(pair):
    """A shared name `<trivial: ...>' for the functions of both images whose whole body is one of TRIVIAL (or
    `ret n'): identical code folding gives such a function the name of whichever function the linker kept (1.4b's
    empty OrdersQueue::Update is ?vf03@TObjectCreator<CUpdateLogicMsg>), so a call of it compares by body."""
    n = 0
    for side in (pair.orig, pair.new):
        for va in [v for v in side.pe.names if side.pe.is_code(v)]:
            b = side.pe.read(va, 8) or b''
            for code, what in TRIVIAL.items():
                if b.startswith(code):
                    break
            else:
                if b[:1] == b'\xc2' and b[2:3] == b'\0':
                    what = 'ret %d' % b[1]
                else:
                    continue
            side.pe.add_name(va, '<trivial: %s>' % what)
            n += 1
        side._ident.clear()
    return n


def pair_vtables(pair):
    """Our vtables (??_7...) named in the original: the original's run of code pointers at which most of our
    vtable's entries are functions of the same names (after unify_names; an import thunk by its import), at least
    two and at least half of them (identical code folding merges different functions on the two sides, so a few
    entries differ); only a unique best match is taken.  A constructor's stored vtable then compares by name."""
    import bisect
    import struct
    orig, new = pair.orig, pair.new
    ob = orig.image_bytes
    at = {}
    for i in range(0, len(ob) - 3, 4):
        v = struct.unpack_from('<I', ob, i)[0]
        if orig.lo <= v < orig.hi:
            at.setdefault(v, []).append(orig.lo + i)

    def ident(side, v):
        t = side.pe.thunk_import(v)
        return {t} if t else set(side.pe.names.get(v, ()))
    n = 0
    for nm, va in list(new.by_name.items()):
        if not nm.startswith('??_7') or nm in orig.by_name:
            continue
        cls = '@' + nm[4:nm.index('@@')] + '@@'
        ents = []
        sn = new.pe.sorted_named()          # (no RTTI: vtables follow each other; ours ends at the next name)
        nxt = sn[bisect.bisect_right(sn, va)] if bisect.bisect_right(sn, va) < len(sn) else va + 0x100
        while len(ents) < 64 and va + 4 * len(ents) < nxt:
            v = struct.unpack('<I', new.pe.read(va + 4 * len(ents), 4))[0]
            if not new.pe.is_code(v):
                break
            ents.append(ident(new, v))
        if len(ents) < 2:
            continue
        cands = set()
        for k, e in enumerate(ents):
            for x in e:
                if x in orig.by_name:
                    cands.update(p - 4 * k for p in at.get(orig.by_name[x], ()))
                elif x.startswith('imp:'):
                    pass
        score = {}
        for c in cands:
            sc = 0
            for k, e in enumerate(ents):
                v = struct.unpack('<I', orig.pe.read(c + 4 * k, 4) or b'\0' * 4)[0]
                if not orig.pe.is_code(v):
                    sc = -1
                    break
                sc += bool(ident(orig, v) & e)
            if sc >= max(2, (len(ents) + 1) // 2):
                # (ties: the run whose functions carry the class's own name most often, e.g. CAlertTask's and
                # CGunCrewTask's vtables share most of their identically folded functions)
                own = sum(any(cls in x for x in ident(orig, struct.unpack('<I', orig.pe.read(c + 4 * k, 4))[0]))
                          for k in range(len(ents)))
                score[c] = (sc, own)
        if not score:
            continue
        best = max(score.values())
        good = [c for c, v in score.items() if v == best]
        if len(good) == 1 and not orig.pe.names.get(good[0]):
            orig.pe.add_name(good[0], nm)
            orig.by_name[nm] = good[0]
            n += 1
    return n


_read_value_key = emucheck.read_value_key


def _read_value_key_text(t, side, size, v):
    """emucheck's key of a 4-byte value read, but a value whose bytes are 3 printable characters and a NUL (a
    string constant such as "id_" = 0x005f6469 read as a dword) by its raw value, not as an image pointer: such a
    value falls inside sh3.exe's address range by chance and was translated as one (a real pointer that reads
    like this compares raw, which can only fail, never pass falsely: the two images differ)."""
    if isinstance(v, int) and size == 4 and v >> 24 == 0 and not (side.in_image(v) and side.pe.is_code(v)) and \
            not (t.orig.in_image(v) and t.orig.pe.is_code(v)) and not (t.new.in_image(v) and t.new.pe.is_code(v)) and all(32 <= (v >> s_) & 0xff < 127 for s_ in (0, 8, 16)):
        return ('text', v)
    return _read_value_key(t, side, size, v)


emucheck.read_value_key = _read_value_key_text
_orig_to_new = emucheck.Translator.orig_to_new


def _orig_to_new_vt(self, va):
    """emucheck's translation, but a vtable (??_7, pair_vtables) by its name before the literal guess (a vtable's
    first code address such as 0x004d7760 reads as the string "`wM")."""
    if self.orig.in_image(va):
        names, d = self.orig.pe.containing(va)
        for n in sorted(names):
            if n.startswith('??_7') and n in self.new.by_name and d < 0x100:
                return self.new.by_name[n] + d
    return _orig_to_new(self, va)


emucheck.Translator.orig_to_new = _orig_to_new_vt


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
                cn, cd = pair.orig.pe.containing(x)
                if cd < 0x40 and any(nm in pair.new.by_name and not nm.startswith('st_') for nm in cn):
                    continue        # (inside a global both sides name, e.g. an array element: name + offset)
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
            if any(n in pair.orig.by_name or n.startswith('<trivial') for n in names) or pair.new.pe.thunk_import(t):
                continue
            # (the community-patch code, cp::* and its hooks, runs for real: with its options 0 (emucheck
            # --stab-off) a hook returns the 1.4b value it is given; the switch helpers stay stubs)
            if any((emucheck.STAB_CALLS.search(n) and '@cp@@' not in n) or n in c.get('stub', ())
                   or n in c.get('intrinsics', {}) for n in names):
                continue
            if any(n in pair.new.lib_names for n in names) and not any(n.startswith('?Mod_') for n in names):   # (Modernization's hooks: run, their default config is vanilla)
                continue
            out.append((None, sorted(names)[0]))
            if d + 1 < depth:
                todo.append((t, d + 1))
    return out


def _direct_calls(side, va):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    end = side.extent(va)
    return [int(i.op_str, 16) for i in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va)
            if i.mnemonic in ('call', 'jmp') and i.op_str.startswith('0x') and not va <= int(i.op_str, 16) < end]


def orig_helpers(pair, ova, ours):
    """[(lo, hi)]: the original's direct callees that our function (with the helpers it runs for real) does not
    call by any of their names: functions 1.4b calls and our build has inline (a header template such as a
    TVector constructor), executed for real on the original's side."""
    names = set()
    for va in ours:
        for t in _direct_calls(pair.new, va):
            names |= pair.new.pe.names.get(t, set())
    out = []
    for t in set(_direct_calls(pair.orig, ova)):
        ns = pair.orig.pe.names.get(t, set())
        if not pair.orig.pe.is_code(t) or not ns or ns & names or pair.orig.pe.thunk_import(t):
            continue
        end = pair.orig.extent(t)
        if end - t > 0x80 or _has_loop(pair.orig, t, end):
            continue        # (header inline bodies are small and straight: a bigger callee stays a stub)
        out.append((t, end))
    return out


def _has_loop(side, va, end):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for i in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va):
        if i.mnemonic.startswith('j') and i.op_str.startswith('0x') and int(i.op_str, 16) <= i.address:
            return True
    return False


def site_pops(side, va, slot_pops=None):
    """{return address: callee pop}: the virtual calls of the function at va whose callee pops its arguments (no `add esp, N` after the call): the bytes pushed for them, counted back from
    the call (push 4, sub esp N, pop -4) to the previous call, jump, return, jump target or `add esp, N' (an earlier
    cdecl call's clean-up)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    end = side.extent(va)
    ins = list(md.disasm(side.image_bytes[va - side.lo:end - side.lo], va))
    targets = set()
    for i in ins:
        if i.mnemonic.startswith('j') and i.op_str.startswith('0x'):
            targets.add(int(i.op_str, 16))
    pro = 0                     # the prologue (saved registers, frame) is no argument
    while pro < len(ins) and (ins[pro].mnemonic == 'push' and ins[pro].op_str in ('ebp', 'ebx', 'esi', 'edi') or
                              ins[pro].op_str in ('ebp, esp',) or ins[pro].op_str.startswith('esp, ')):
        pro += 1
    out, keys = {}, {}
    for k, i in enumerate(ins):
        if i.mnemonic != 'call' or k <= pro:
            continue
        # only a virtual call (call [reg + slot]: thiscall, the callee pops); a function pointer in a global
        # (call [abs]) or a register is cdecl here (MapGrid's g_pGridLabel: its caller cleans up later)
        if not re.match(r'dword ptr \[e[a-z]{2}( \+ (0x[0-9a-f]+|\d))?\]$', i.op_str):   # (capstone: +8 as decimal)
            continue
        nxt = ins[k + 1] if k + 1 < len(ins) else None
        if nxt is not None and nxt.mnemonic == 'add' and nxt.op_str.startswith('esp, '):
            continue                # (cdecl: the caller cleans up; emucheck counts that itself)
        n = best = 0          # (best: the most pushed since any point back; a pop of an older push (pop esi
                              #  after an inline strcpy) lowers the start, not the arguments)
        for j in range(k - 1, pro - 1, -1):
            x = ins[j]
            if x.mnemonic == 'call' and x.op_str.startswith('0x') and side.in_image(int(x.op_str, 16)) and \
                    side.callee_pop(int(x.op_str, 16)) == 0 and not (
                    ins[j + 1].mnemonic == 'add' and ins[j + 1].op_str.startswith('esp, ')):
                continue            # (a cdecl helper whose argument slot stays as one of this call's arguments:
                                    #  Mod_LayoutW(x), its result stored over x with fstp [esp])
            # (a conditional jump is passed: the stack depth is the same on both of its paths)
            if x.mnemonic in ('call', 'ret', 'jmp'):
                break
            if x.mnemonic == 'push':
                # (a register saved for later, not an argument: it is overwritten before the call)
                r = x.op_str
                # (a register pushed again after being reloaded is an argument each time: push edi; mov edi, ..;
                #  push edi)
                # (a callee-saved register pushed before anything wrote it is the prologue's save, scheduled
                #  among the first call's arguments: push edi; push ebx (0); push ebx; push 0x67000011; call)
                if r in ('ebx', 'esi', 'edi', 'ebp') and not any(
                        y.op_str.split(',')[0].strip() == r and y.mnemonic not in ('cmp', 'test', 'push')
                        for y in ins[:j]):
                    continue
                saved = r in ('ebx', 'esi', 'edi', 'ebp') and any(
                    y.op_str.split(',')[0].strip() == r and y.mnemonic not in ('cmp', 'test', 'push')
                    for y in ins[j + 1:k]) and not any(
                    y.mnemonic == 'push' and y.op_str == r for y in ins[j + 1:k])
                n += 0 if saved else 4
            elif x.mnemonic == 'pop':
                n -= 4
            elif x.mnemonic == 'add' and x.op_str.startswith('esp, '):
                break               # (the clean-up of an earlier cdecl call: this call's arguments come after it)
            elif x.mnemonic in ('sub', 'add') and x.op_str.startswith('esp, ') and \
                    re.match(r'esp, (0x[0-9a-f]+|\d+)$', x.op_str):
                v = int(x.op_str[5:], 0)
                n += v if x.mnemonic == 'sub' else -v
            elif x.op_str.split(',')[0].strip() == 'esp' and x.mnemonic not in ('mov', 'lea'):
                break               # (esp itself changed some other way; a memory operand [esp + n] is no change)
            best = max(best, n)
            # (a jump target is passed when the code also falls into it: the depth is the same on every path into
            #  it; after a jmp / ret the arguments were pushed on the other paths)
            if x.address in targets and (j == 0 or ins[j - 1].mnemonic in ('jmp', 'ret')):
                break
        n = max(best, n)
        if n > 0:
            out[i.address + i.size] = n
            src = next((y.op_str.split(', ', 1)[1] for y in reversed(ins[max(0, k - 12):k])
                        if y.mnemonic == 'mov' and y.op_str.startswith('ecx, ')), None)
            keys[i.address + i.size] = (re.sub(r'\[e[a-z]{2}', '[', i.op_str), src)
    # (the same slot called on the same object again is the same method: its pop is the smallest count (a count
    #  back to the previous call can take in an argument pushed early for a later cdecl call: sprintf(.., f(),
    #  o->vtbl[13](a, 1, b), o->vtbl[13](a, 1, b + 16)))
    low = {}
    for r, kk in keys.items():
        if kk[1] is not None:
            low[kk] = min(low.get(kk, out[r]), out[r])
    for r, kk in keys.items():
        if kk in low:
            out[r] = low[kk]
    # (where the stack depth is known both before a virtual call (from the entry, along the code's paths) and after
    #  it (from the straight path on to a `ret'), the difference is its pop: it counts arguments pushed before a
    #  branch (push 0; jne ..; push eax; push 0; call [edx + 0xc]) that the backward count above stops at)
    out.update(_depth_pops(side, ins, pro, dict(out)))
    # (a case's 'slot_pops' {vtable offset: pop}: the method's own pop, where the counts cannot tell an argument
    #  of a later cdecl call from one of the method's (1.4b's sprintf(.., GetDisplayName(..), o->Get(a, 1), ..)))
    for x in ins:
        m_ = re.match(r'dword ptr \[e[a-z]{2}(?: \+ (0x[0-9a-f]+|\d+))?\]$', x.op_str) if x.mnemonic == 'call' else None
        if m_ and slot_pops and int(m_.group(1) or '0', 0) in slot_pops:
            out[x.address + x.size] = slot_pops[int(m_.group(1) or '0', 0)]
    return out


def _depth_pops(side, ins, pro, back):
    """{return address: pop} of the virtual calls (call [reg + n]) whose pop follows from the stack depths."""
    at = {x.address: k for k, x in enumerate(ins)}

    def delta(x):
        """esp change of one instruction that is no virtual call, or None (unknown)"""
        m, o = x.mnemonic, x.op_str
        if m == 'push':
            return 4
        if m == 'pop':
            return -4
        if m in ('sub', 'add') and o.startswith('esp, '):
            v = re.match(r'esp, (0x[0-9a-f]+|\d+)$', o)
            if not v:
                return None
            return int(v.group(1), 0) * (1 if m == 'sub' else -1)
        if m == 'call':
            if o.startswith('0x'):
                t = int(o, 16)
                p = side.callee_pop(t) if side.in_image(t) else None
                return None if p is None else -p
            v = re.fullmatch(r'dword ptr \[(0x[0-9a-f]+)\]', o)
            if v and int(v.group(1), 16) in side.pe.iat:
                p = emucheck.IMPORT_POP.get(side.pe.iat[int(v.group(1), 16)])
                if p is None:
                    p = emucheck.import_pop(side.pe.iat[int(v.group(1), 16)])
                return None if p is None else -p
            return None
        if o.split(',')[0].strip() == 'esp':
            return 0 if (m == 'lea' and o in ('esp, [esp]',)) else None
        return 0

    def after_depth(k):
        """the depth after instruction k from the straight path on to a ret (None: unknown)"""
        d, seen = 0, set()
        while k < len(ins) and k not in seen:
            seen.add(k)
            x = ins[k]
            if x.mnemonic == 'ret':
                return -d
            if x.mnemonic == 'jmp':
                if not x.op_str.startswith('0x') or int(x.op_str, 16) not in at:
                    return None
                k = at[int(x.op_str, 16)]
                continue
            if re.match(r'dword ptr \[e[a-z]{2}( \+ (0x[0-9a-f]+|\d+))?\]$', x.op_str) and x.mnemonic == 'call':
                return None
            e = delta(x)
            if e is None:
                return None
            d += e
            k += 1
        return None

    # the depth of the function's own frame (saved registers, locals): what its epilogue releases before the first
    # `ret' (counted back from it to the previous call or jump; None: unknown, no fallback)
    base = None
    for kr, x in enumerate(ins):
        if x.mnemonic == 'ret':
            base = 0
            for y in reversed(ins[:kr]):
                if y.mnemonic == 'call' or y.mnemonic.startswith('j'):
                    break
                e = delta(y)
                if e is None:
                    base = None
                    break
                base -= e
            break
    out, depth, work = {}, {0: 0}, [0]
    while work:
        k = work.pop()
        d = depth[k]
        while k < len(ins):
            x = ins[k]
            if x.mnemonic == 'ret' or x.mnemonic == 'int3':
                break
            if x.mnemonic == 'call' and re.match(r'dword ptr \[e[a-z]{2}( \+ (0x[0-9a-f]+|\d+))?\]$', x.op_str):
                a_ = after_depth(k + 1)
                if a_ is None and base is not None and x.address + x.size not in back and d > base:
                    # (no ret on the straight path without another such call, and no push counted back to the
                    #  previous call: the bytes above the prologue's are this call's (TransformPoint(p, m, p) then
                    #  add esp, 4: its other 8 bytes are the double argument of the virtual call that follows))
                    a_ = base
                if a_ is None or d - a_ < 0:
                    break
                out[x.address + x.size] = d - a_
                d = a_
            elif x.mnemonic.startswith('j'):
                if x.op_str.startswith('0x') and int(x.op_str, 16) in at:
                    t = at[int(x.op_str, 16)]
                    if t not in depth:
                        depth[t] = d
                        work.append(t)
                if x.mnemonic == 'jmp':
                    break
            else:
                e = delta(x)
                if e is None:
                    break
                d += e
            k += 1
            if k in depth:
                break
            depth[k] = d
    return {r: p for r, p in out.items() if p > 0}


class SitePops(dict):
    """emucheck's opts['pops'] {callee: pop} that also answers an indirect call by its call site: stub_for() looks
    the callee up with its return address in a local variable (ret_addr), which this reads from the caller's frame."""
    sites = {}

    def _site(self):
        f = sys._getframe(2)
        while f is not None and 'ret_addr' not in f.f_locals:
            f = f.f_back
        if f is None or 'side' not in f.f_locals:
            return None
        return self.sites.get((f.f_locals['side'].label, f.f_locals['ret_addr']))

    def get(self, k, d=None):
        if dict.__contains__(self, k):
            return dict.get(self, k)
        s = self._site() if isinstance(k, int) else None
        return d if s is None else s

    def __contains__(self, k):
        return dict.__contains__(self, k) or (isinstance(k, int) and self._site() is not None)


def run_case(pair, c):
    """(ok, line, examples) of one case."""
    sym = c['sym']
    ova = fn_sh3a_cases.original_address(c)
    if ova is None:
        return False, 'no original address for %s' % sym, []
    f = pair.func(ova, c['run'] if c.get('run') else sym)
    # an original function ICF folded under another name ('names'), and the globals a case sets ('data'): ours
    for t in c.get('names', ()):        # (original, name, 'object!symbol' of our map): a name for an address pair
        if len(t) == 3:                 # (no unique name: e.g. a static's destructor _$E3 of one object file)
            va = map_symbol(pair.new, t[2])
            pair.new.pe.add_name(va, t[1])
            pair.new.by_name[t[1]] = va
            pair.new._ident[va] = frozenset([t[1]])
    for va, nm in [t[:2] for t in c.get('names', ())] + [(o, n) for o, n, _ in c.get('data', ()) if o and isinstance(n, str)]:
        pair.orig.pe.add_name(va, nm)
        pair.orig.by_name[nm] = va
        pair.orig._ident.pop(va, None)
    for va, nm in [t[:2] for t in c.get('names', ())]:   # (a case's name is a fact: no library-signature check, e.g. 1.4b's _atexit)
        pair.orig._ident[va] = frozenset([nm])
    pair_operands(pair, f[0], f[2])
    for o, s in c.get('follow', []):
        if o is not None:
            pair_operands(pair, o, pair.new.by_name[s])
    follow = list(c.get('follow', [])) + own_helpers(pair, f[2], c)
    pair.follow(follow)
    for lo, hi in orig_helpers(pair, f[0], [f[2]] + [pair.new.by_name[s] for _, s in follow]):
        emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((lo, hi))
    pops = SitePops(c.get('pops', {}))
    pops.sites = {}
    for side, vas in ((pair.orig, [f[0]] + [lo for lo, _ in emucheck.FOLLOW_RANGES.get(pair.orig.label, ())]),
                      (pair.new, [f[2]] + [lo for lo, _ in emucheck.FOLLOW_RANGES.get(pair.new.label, ())])):
        for va in vas if c.get('site_pops') else ():     # (opt-in: a call [reg + n] may be a cdecl pointer member)
            pops.sites.update({(side.label, a): n for a, n in site_pops(side, va, c.get('slot_pops')).items()})
    pair.opts['pops'] = pops
    pops.update(c.get('code_pops', {}))                # fake code addresses of a case's generator: their pops
    for slot, pop in c.get('vpops', {}).items():        # gen_chain's vtable (fn_sh3a_cases)
        pair.opts['pops'][fn_sh3a_cases.obj(1) + 0x800 + 16 * slot] = pop
    pair.opts['max_insns'] = c.get('max_insns', 30000)
    cases = fn_sh3a_cases.inputs(pair, c)
    # 'skip_inputs': generated inputs whose pointers alias in a way the game cannot produce (the case's comment
    # says how); the rest keep their numbers' stub values
    keep = [k for k in range(len(cases)) if k not in c.get('skip_inputs', ())]
    cases = [cases[k] for k in keep]
    run_o, run_n = pair.run_orig, pair.run_new      # (input k keeps its own stub values: case=k)
    if len(keep) < len(keep) + len(c.get('skip_inputs', ())):
        pair.run_orig = lambda *a, **kw: run_o(*a, **dict(kw, case=keep[kw['case']]))
        pair.run_new = lambda *a, **kw: run_n(*a, **dict(kw, case=keep[kw['case']]))
    known = [re.compile(k) for k in c.get('known', ())] + [re.compile(k) for k, _ in KNOWN]
    accepted = [0]
    compare = emucheck.compare

    side_obj = {'original': pair.orig, 'new': pair.new}

    def compare_known(t, ra, rb, ret_kind, ftol):
        # a difference the user decided (the case's 'known': regexes of emucheck's difference texts, with the
        # decision in the case's 'note') is counted, not failed
        # a call of a function that only returns (name_trivial) does nothing: not compared (identical code
        # folding shares it with unrelated names, e.g. ours with a community-patch hook --stab-off drops)
        ra, rb = ({**r_, 'calls': [x for x in r_.get('calls', []) if '<trivial: ret>' not in x['callee']
                                   and not any(nm_.startswith('<trivial: ret ') for nm_ in x['callee'])]}
                  for r_ in (ra, rb))
        diffs, n = compare(t, ra, rb, ret_kind, ftol)
        # (a return with esp not where the function's own `ret N' leaves it: the emulated stack went astray (unknown
        #  callee pops of a fake; e.g. a `ret' to address 0 and random bytes run there until they reach the return
        #  address); nothing after that compares the two builds: a failure of the case's set-up, never equal)
        for side_, r_, fva in (('original', ra, f[0]), ('new', rb, f[2])):
            pop_ = side_obj[side_].callee_pop(fva)      # (None: no own ret before int3, e.g. a tail jump)
            want = emucheck.STACK_TOP + 4 + (pop_ or 0)
            if pop_ is not None and r_.get('outcome') == 'return' and r_['regs']['esp'] != want:
                diffs = list(diffs) + ['%s side returned with esp %+d from its ret: set-up astray' % (
                    side_, r_['regs']['esp'] - want)]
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
        r = pair.off_check(f, c.get('ret', 'auto'), cases, [], ftol=c.get('ftol', 0.0),
                           own_reads=list(c.get('own_reads', ())) + [CP_RANGE] + OWN_RANGES)
    finally:
        pair.run_orig, pair.run_new = run_o, run_n
        emucheck.compare = compare
        for n in c.get('intrinsics', {}):
            emucheck.INTRINSICS.pop(n, None)
            emucheck.SILENT.discard(n)
    need = c.get('min_equal', 1)
    ok = r['different'] == 0 and r['equal'] >= need
    # (every input is compared: a timeout is the instruction limit max_insns (or emucheck's write / call limits),
    #  never a wall clock; both sides stopped there have their calls, writes and reads up to it compared)
    compared = r['equal'] + r['fault'] + r['timeout'] + r['different']
    assert compared == len(cases), (compared, len(cases))
    line = '%d inputs, %d compared: %d equal, %d both faulted, %d both timed out (at %d instructions), %d different' % (
        len(cases), compared, r['equal'], r['fault'], r['timeout'], pair.opts['max_insns'], r['different'])
    if c.get('skip_inputs'):
        line += ' (inputs %s skipped)' % ','.join(str(k) for k in c['skip_inputs'])
    if accepted[0]:
        line += ' (%d with a known difference: %s)' % (accepted[0], c.get('note', 'KNOWN'))
    return ok, line, r['examples']


_MAP_CACHE = {}
NEW_EXE = [None]          # our sh3.exe (main)


def map_symbol(side, ref):
    """Our address of 'object!symbol' from our .map (a symbol not unique in the image, located by its object
    file; looked up by name so that the specs do not depend on where our image was built)."""
    obj, sym = ref.split('!', 1)
    path = os.path.splitext(NEW_EXE[0])[0] + '.map'
    if path not in _MAP_CACHE:
        _MAP_CACHE[path] = open(path, encoding='latin-1').read().split('\n')
    hits = []
    for line in _MAP_CACHE[path]:
        f = line.split()
        if len(f) >= 4 and f[1] == sym and f[-1].lower() == obj.lower():
            hits.append(int(f[2], 16))
    if len(hits) != 1:
        raise SystemExit('map_symbol: %s found %d times in %s' % (ref, len(hits), path))
    return hits[0]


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
    NEW_EXE[0] = exe
    pair = t7emu.Pair('sh3exe', VANILLA_EXE, exe)
    # (the callee pops of the game DLLs' imports: our builds next to our sh3.exe (build_exe's layout) when they are
    #  there, else the original 1.4b DLLs (an export's own `ret n`), so that any build of sh3.exe can be checked,
    #  e.g. one built in another folder without its DLLs; an import found in neither faults the input visibly)
    emucheck.DLL_DIRS.append(os.path.join(toolpaths.VANILLA, 'steam'))
    # the community-patch options as without communitypatches.ini (1.4b), not 0; their reads by our side only
    # are not compared (own_reads of every case)
    gcp, cpb = cp_vanilla(pair)
    b = bytearray(pair.base_new)
    b[gcp - pair.new.lo:gcp - pair.new.lo + len(cpb)] = cpb
    pair.base_new = pair.new.image_bytes = bytes(b)
    global CP_RANGE
    # (the whole struct: fields after the options, e.g. derived values, are ours only too)
    CP_RANGE = (gcp, max(gcp + len(cpb), min(v for v in pair.new.by_name.values() if v > gcp)))
    # StateDump's [Debug] StateDump switch s_on (StateDump.cpp, ours only, off by default): its test is ours alone
    for n, va in pair.new.by_name.items():
        if re.match(r'\?s_on@\?A0x[0-9a-f]+@@3_NA$', n):
            OWN_RANGES.append((va, va + 1))
    # _atexit (a function-local static's destructor registration; 1.4b's CRT copy differs from ours, so its
    # library name is not taken): returns 0 on both sides, its calls not compared (their argument is a
    # compiler-made destructor stub of each image)
    pair.orig.pe.add_name(0x51760c, '_atexit')
    emucheck.INTRINSICS['_atexit'] = bytes.fromhex('31c0c3')
    emucheck.SILENT.add('_atexit')
    # (std::string::operator=(const char *): a thiscall of msvcp71 with one argument)
    emucheck.IMPORT_POP['msvcp71.dll!??4?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV01@PBD@Z'] = 4
    for n, code in kernel_inlines().items():
        emucheck.INTRINSICS[n] = code
        emucheck.SILENT.add(n)
    log('%d unnamed statics paired by the MATCH functions, %d function names unified, %d vtables paired, '
        '%d trivial functions' % (emucheck.pair_statics(pair.orig, pair.new, 'sh3exe'), unify_names(pair),
                                  pair_vtables(pair), name_trivial(pair)))
    pair.orig._ident[0x51760c] = frozenset(['_atexit'])     # (after the name passes, which clear the cache)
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
