r"""run_fn_dll.py: the functions list (TEST_PLAN.md T3 / T4) of the game DLLs and plugins other than sh3.exe, SH3Sim,
SH3Collisions, SimData, Multiplayer, MissionEngine and MessageNet: one emulator differential per function, OUR VC7.1
build against the emulated original 1.4b (the cases: fn_dll_cases.py).

Usage: python run_fn_dll.py [--img DIR] [--only NAME,...] [--vs2022] [--list]

 1. Builds OUR images with VC7.1 (re/tools/build_all_dlls.py --only ...) into build\fn_dll\img, unless --img names an
    existing build_all_dlls.py OUT.
 2. Per case: the function of the original (a copy of the Steam DLL, read as data) and ours are run in
    re/tools/emucheck.py's emulator (through Stability/t7emu.py, every [Stability] variable 0 = 1.4b behaviour) on the
    same inputs: generated registers, arguments and memory (emucheck's value classes; the case may fix arguments,
    objects and callee results).  emucheck.compare decides each input: the outcome, the return value, the callee-saved
    registers, every byte written, the call trace with its arguments and the memory read.  A case passes when no
    input differs and at least one returned normally (both sides faulting the same way counts as neither).
    Cases with `checks` also run our build on fixed inputs and test a property (our additions: the spec).
--vs2022: the emulator compares the x87 code of the VC7.1 build with the original's; the VS2022 images (SSE2, other
inlining, the UCRT floor and _lm_cosf / _lm_sinf, which the emulator stubs) are not comparable call by call, so this
mode only says so and passes; VS2022 against VC7.1 is run_diff's job (src/tests/diff).  run_all runs it as "both".
Replay (TEST_PLAN.md T2): a function with inputs recorded in play by the instrumented build (re/tools/arglog.py; the
repository's src/tests/replay/recordings, or --arglog FILE_OR_DIR) runs them too, each over one of its generated cases
(the recorded arguments and the recorded bytes of the pointed-to data and the object), compared the same way: one more
line "replay: ..." per such function.  No recording: nothing is added.
Exit status 0 = every case passed.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TESTS, 'Stability'))
sys.path.insert(0, HERE)
import t7emu  # noqa: E402  (thistree first)
import run_t7  # noqa: E402
import emucheck  # noqa: E402
import toolpaths  # noqa: E402
import dll_recipes  # noqa: E402
import fn_dll_cases  # noqa: E402
import fn_bounds
import known_findings  # noqa: E402
import arglog  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
OUT = os.path.join(HERE, 'build', 'fn_dll')


def log(msg):
    print(msg)
    sys.stdout.flush()


SRC_EXT = (b'.h', b'.hpp', b'.c', b'.cpp', b'.inl')
FILE_MARK = 0x46494c45      # 'FILE': a __FILE__ literal argument


def _file_literal(side, v):
    """v points at a source file name literal of the image (__FILE__: the allocators' debug arguments; our build's
    path is that of the checkout, the original's that of Ubisoft's tree, so the bytes differ by design)."""
    if not side.in_image(v):
        return False
    b = side.pe.read(v, 260) or b''
    s = b.split(b'\0', 1)[0]
    return len(s) > 3 and s.lower().endswith(SRC_EXT) and all(32 <= c < 127 for c in s)


def _norm_calls(res, side):
    calls = []
    for c in res.get('calls', []):
        args = list(c['args'])
        if any(n.endswith('_atexit') for n in c['callee']) and args and side.pe.is_code(args[0]):
            args[0] = FILE_MARK + 2         # the destructor thunk of a function-local static (unnamed on both sides)
        for i, a in enumerate(c['args']):
            if _file_literal(side, a):          # __FILE__ and the __LINE__ after it
                args[i] = FILE_MARK
                if i + 1 < len(args):
                    args[i + 1] = FILE_MARK + 1
        if args != c['args']:
            c = dict(c, args=args)
        calls.append(c)
    return dict(res, calls=calls)


_compare = emucheck.compare


FREE_IAT_READS = [False]     # a case's free_iat_reads: no IAT slot read compared (an import address kept in a register
                             # across calls: which one is codegen; the calls themselves are compared)


DEAD_READS = [()]           # a case's dead_reads: the original's instructions whose reads nothing uses (a compare whose
                             # flags are overwritten before any test: the disassembly in the case's comment shows it)


def _drop_inline_iat_reads(res, side):
    """the reads of the import slots of KERNEL_INLINES (the original's calls; our build inlines the body)"""
    slots = {a for a, n in side.pe.iat.items() if n.partition('!')[2] in KERNEL_INLINES + MESSAGENET_INLINES + INLINE_CALLEES
             or FREE_IAT_READS[0]}
    pcs = res.get('read_pcs') or {}
    dead = DEAD_READS[0] if side.label == 'original' else ()
    if not slots and not dead:
        return res
    return dict(res, reads={k: v for k, v in res['reads'].items() if k[0] not in slots and pcs.get(k) not in dead})


def compare_file_literals(t, ra, rb, ret_kind, ftol):
    """emucheck.compare with __FILE__ literal arguments of calls (and the __LINE__ after them) compared as equal (see
    _file_literal), and without the reads of the KERNEL_INLINES import slots."""
    ra, rb = _drop_inline_iat_reads(ra, t.orig), _drop_inline_iat_reads(rb, t.new)
    if ra.get('regs') and rb.get('regs'):
        # a register left holding an image address (an LTCG function that does not restore it) compares by name
        regs = dict(rb['regs'])
        for r in ('ebx', 'esi', 'edi', 'ebp'):
            if ra['regs'][r] != regs[r] and t.orig.in_image(ra['regs'][r]) and                     t.value(t.orig, ra['regs'][r]) == t.value(t.new, regs[r]):
                regs[r] = ra['regs'][r]
        rb = dict(rb, regs=regs)
    diffs, nclose = _compare(t, _norm_calls(ra, t.orig), _norm_calls(rb, t.new), ret_kind, ftol)
    return [d for d in (_drop_same_number(d) for d in diffs) if d], nclose


_SAME_NUMBER = re.compile(r"original 0x([0-9a-f]{8}), new \('img', (\d+)\)")


def _drop_same_number(d):
    """a read whose value is the same number on both sides, an image address only in our (larger) image: equal"""
    if not d.startswith('reads (') or d.endswith('...'):
        return d
    head, _, items = d.partition('): ')
    keep = [x for x in items.split('; ') if not (_SAME_NUMBER.search(x) and
                                                  int(_SAME_NUMBER.search(x).group(1), 16) == int(_SAME_NUMBER.search(x).group(2)))]
    return '%s): %s' % (head.split(' (')[0] + ' (%d' % len(keep), '; '.join(keep)) if keep else None


emucheck.compare = compare_file_literals


def _transform3d_ctor():
    """Transform3D::Transform3D(bool init) (Kernel 0x100010b0): flag = false; if (init) Init(true, true).  The Init
    call goes to the import's fake target (recorded as the call to Init that our inlined body makes)."""
    init = emucheck.imp_target('kernel.dll!?Init@Transform3D@@QAEX_N0@Z')
    return bytes.fromhex('C6413000' '807C240400' '740D' '51' '6A01' '6A01' 'B8') + struct.pack('<I', init) + \
        bytes.fromhex('FFD0' '59' '8BC1' 'C20400')


# Kernel exports that 1.4b's plugins call and our functional build's client view of Kernel.h inlines (KERNEL_EXPORTS
# bodies, e.g. Transform3D's constructor and sAutoPointer::Get; Kernel.h "client inline bodies"): the original's call
# runs the export's code (copied from the original Kernel.dll: a leaf without relocations, or the constructor above)
# and is not recorded, so both sides compare by their effects.
KERNEL_INLINES = ['??0Transform3D@@QAE@_N@Z', '?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ',
                  '??BsAutoPointer@@QAEPAUsRefTarget@@XZ', '?GetColumn@Transform3D@@QAEXAAY02MH@Z']


# MessageNet's likewise (MsgNet::SIDNet's constructor: the invalid id 0xffff / 0xff)
MESSAGENET_INLINES = ['??0SIDNet@MsgNet@@QAE@XZ', '??4SIDNet@MsgNet@@QAEAAU01@ABU01@@Z']
# (and the import Transform3D's constructor calls: our inlined body reads its slot, the original's runs the call above)
INLINE_CALLEES = ['?Init@Transform3D@@QAEX_N0@Z',
                  '??0sAutoPointer@@QAE@XZ',   # (the constructor of a member of ours only: a case's intrinsic)
                  '??0sVirtual@@QAE@XZ', '??1sVirtual@@UAE@XZ',     # (a local finder's base: a case's intrinsic)
                  '??_7sVirtual@@6B@',          # (and its vtable, which our inlined destructor stores)
                  # (sMaterial::SetGlobalPixelShader, inline in our Kernel.h: our side stores through the data imports)
                  '?SetGlobalPixelShader@sMaterial@@SAXW4PixelShaderMode@@PAUsPixelShader@@@Z',
                  '?PSMode@sMaterial@@2W4PixelShaderMode@@A', '?pGlobalPixelShader@sMaterial@@2PAUsPixelShader@@A']


def _leaf_code(pe, va):
    """The bytes of the original's leaf function at va up to its ret, or None (a call, a relocation, too long)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for i in md.disasm(pe.read(va, 0x80) or b'', va):
        if i.mnemonic == 'call' or any(a in pe.relocs for a in range(i.address, i.address + i.size)):
            return None
        if i.mnemonic == 'ret':
            return pe.read(va, i.address + i.size - va)
    return None


def install_kernel_inlines():
    import check_dll
    for image, names in (('kernel', KERNEL_INLINES), ('messagenet', MESSAGENET_INLINES)):
        orig = check_dll.PE(dll_recipes.RECIPES[image]['original'])
        dll = dll_recipes.RECIPES[image]['dll'].lower()
        for name in names:
            if name not in orig.exports:
                continue
            code = _transform3d_ctor() if name.startswith('??0Transform3D') else _leaf_code(orig, orig.exports[name][1])
            if code:
                emucheck.INTRINSICS['imp:%s!%s' % (dll, name)] = code
                emucheck.SILENT.add('imp:%s!%s' % (dll, name))


if all(os.path.exists(dll_recipes.RECIPES[i]['original']) for i in ('kernel', 'messagenet')):
    install_kernel_inlines()        # (without the originals main() prints SKIP)

def _relayout(pair, layout):
    """layout = (base, size, [(original offset, our offset, n)]): the object at base has another member layout in
    our build (members inserted by a stage-2 fix).  The case's overlay at base is the original's object; our side
    gets those bytes at our offsets (the rest of our object zero), and the addresses our side touches there are
    mapped back to the original's offsets (writes, reads, call arguments, ecx), so the two compare as one object; calls on a member of ours only (ecx there) are dropped."""
    base, size, ranges = layout
    run = type(pair).run_new.__get__(pair)

    def to_orig(v):
        if isinstance(v, int):
            for o, n, k in ranges:
                if base + n <= v < base + n + k:
                    return base + o + v - (base + n)
        return v

    def run_new(f, regs, args, overlays=None, *a, **kw):
        ov = dict(overlays or {})
        if base in ov:      # (no object bytes at base: the same generated memory, the members in place)
            blob = ov.pop(base)
            mine = bytearray(size)
            for o, n, k in ranges:
                mine[n:n + k] = blob[o:o + k].ljust(k, b'\0')
            ov[base] = bytes(mine)
        r = run(f, regs, args, ov, *a, **kw)
        r['writes'] = {to_orig(x): y for x, y in r['writes'].items()}
        r['reads'] = {(to_orig(x[0]),) + tuple(x[1:]): y for x, y in r['reads'].items()}
        # (the calls on a member of ours only, its constructor / destructor: not compared)
        r['calls'] = [rec for rec in r.get('calls', ()) if not (isinstance(rec.get('ecx'), int) and
                      base <= rec['ecx'] < base + size and not any(n <= rec['ecx'] - base < n + k for o, n, k in ranges))]
        for rec in r['calls']:
            rec['args'] = [to_orig(x) for x in rec['args']]
            if 'ecx' in rec:
                rec['ecx'] = to_orig(rec['ecx'])
        return r
    pair.run_new = run_new


_page_content = emucheck.page_content


def _page_content_low_nop(seed, case, page, fill):
    """A call to a small generated address (a vtable entry of 8, ...) maps the low page to fetch from: unicorn runs
    the first instruction there before the call's stub takes over, and generated bytes (00 00: add [eax], al) would
    write through each side's leftover eax.  Page 0 (a null object's vtable slot) is nops here."""
    if page == 0:
        return b'\x90' * emucheck.PAGE
    return _page_content(seed, case, page, fill)


emucheck.page_content = _page_content_low_nop

_own_writes = run_t7.own_writes


def _own_writes_and_members(pair, c):
    """run_t7's own_statics, and c['own_members']: [(lo, hi)] members of our class only (stage-2 bookkeeping, not in
    the original layout), whose writes by our side alone are not compared"""
    return _own_writes(pair, c) + list(c.get('own_members', ()))


run_t7.own_writes = _own_writes_and_members


def apply_names(pair, c):
    """c['names']: [(name, original address, ours (see ours()))]: unnamed statics (or misnamed functions) named on both
    sides, so they compare by name (emucheck --name)."""
    if not c.get('names'):
        return
    for n, ova, nv in c['names']:
        nva = ours(pair, nv)
        if pair.orig.pe.is_code(ova):       # a function: this name only on both sides (the reports' name is wrong,
            pair.orig.pe.names[ova] = set()     # or ours folds it with others by ICF)
            if pair.new.pe.is_code(nva):
                pair.new.pe.names[nva] = set()
        for s, va in ((pair.orig, ova), (pair.new, nva)):
            s.pe.add_name(va, n)
            s.by_name.setdefault(n, va)
            s._ident.clear()
    pair.t = emucheck.Translator(pair.orig, pair.new)


def ours(pair, nv):
    """Our side's address of a static, independent of our build's layout (the path strings of the checkout shift it):
    our symbol; (our function, k, 'abs'): the k-th image data operand of our function (_abs_operands); (our function,
    k, 'code'): its k-th code address immediate that is no call or jump target (an atexit destructor pushed); (our
    function, k): its k-th [imm32] operand (Pair.mem_operands); ('ptr', ours, offset): the pointer stored there in our
    image; ('+', ours, offset). (A bare int is our address as such: only for what the layout cannot move.)"""
    if isinstance(nv, int):
        return nv
    if isinstance(nv, str):
        return pair.new.by_name[nv]
    if nv[0] == 'ptr':
        va = ours(pair, nv[1]) + nv[2]
        return struct.unpack_from('<I', pair.new.image_bytes, va - pair.new.lo)[0]
    if nv[0] == '+':
        return ours(pair, nv[1]) + nv[2]
    if len(nv) == 3:
        f = pair.new.by_name[nv[0]]
        end = max(f + 0x200, pair.new.extent(f))
        return (_abs_operands(pair.new, f, end) if nv[2] == 'abs' else _code_operands(pair.new, f, end))[nv[1]]
    return pair.mem_operands(nv[0])[nv[1]]


def _code_operands(side, va, end):
    """The code addresses among the immediates of the code va..end that are no call or jump targets, in order."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va):
        if i.mnemonic == 'call' or i.mnemonic.startswith('j'):
            continue
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_IMM and side.pe.is_code(op.imm & 0xffffffff):
                out.append(op.imm & 0xffffffff)
    return out


def _abs_operands(side, va, end):
    """The image data addresses among the operands ([imm32], [reg + imm32], push / mov imm32) of the code va..end, in
    order: the statics the function reads, writes and passes on."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va):
        for op in i.operands:
            a = op.mem.disp & 0xffffffff if op.type == capstone.x86.X86_OP_MEM else                 op.imm & 0xffffffff if op.type == capstone.x86.X86_OP_IMM else None
            if a is not None and side.in_image(a) and not side.pe.is_code(a) and a not in side.pe.iat:
                out.append(a)
    return out


def _named(side, va):
    return bool(side.pe.names.get(va))


def pair_operands(pair, f):
    """Name the statics of the function under test on both sides when the original's and our operand lists agree in
    length (the same statics in the same order; the reconstruction keeps the original's statement order): an unnamed
    static of the original is named after ours (or both 'st_<original address>'), so its reads and writes compare by
    name.  A list of another length pairs nothing (the case then names what it needs with `names`)."""
    a, b = _abs_operands(pair.orig, f[0], f[1]), _abs_operands(pair.new, f[2], f[3])
    if len(a) != len(b):
        return 0
    n = 0
    for x, y in zip(a, b):
        on, nn = _named(pair.orig, x), _named(pair.new, y)
        if on and nn:
            continue
        nm = sorted(pair.new.pe.names[y])[0] if nn else sorted(pair.orig.pe.names[x])[0] if on else 'st_%08x' % x
        for side, v, named in ((pair.orig, x, on), (pair.new, y, nn)):
            if not named:
                side.pe.add_name(v, nm)
                side.by_name.setdefault(nm, v)
        n += 1
    if n:
        for s in (pair.orig, pair.new):
            s._ident.clear()
        pair.t = emucheck.Translator(pair.orig, pair.new)
    return n


def prepare_pair(pair, image):
    """The statics that the MATCH functions of the image refer to, named on both sides (emucheck --pair-statics)."""
    emucheck.pair_statics(pair.orig, pair.new, image)
    # (the Kernel imports that the installed inline bodies call, e.g. Transform3D::Init from the constructor's: named
    # on the original side too, which may not import them itself)
    for n in INLINE_CALLEES:
        pair.orig.imp_at.setdefault(emucheck.imp_target('kernel.dll!' + n), 'imp:kernel.dll!' + n)
    for s in (pair.orig, pair.new):
        s._ident.clear()
    pair.t = emucheck.Translator(pair.orig, pair.new)


def bounded(off, bounds):
    """the case's inputs (its `off`) with fn_bounds' realistic values at the places of `bounds`"""
    def f(pair):
        return fn_bounds.apply(off(pair) if off.__code__.co_argcount else off(), bounds)
    return f


def replay(pair, c):
    """The recorded inputs of the case's function (T2), run as the case's generated ones: [(check, ok, detail)]."""
    recs = arglog.records(c['name'].split('#')[0]) if not c['switches'] and c.get('ova') else []
    if not recs:
        return []
    off = c['off']
    rc = {k: v for k, v in c.items() if k not in ('fixes', 'finding', 'on', 'trigger', 'teeth_cases', 'normal')}
    rc['off'] = lambda: arglog.over_cases(recs, off(pair) if off.__code__.co_argcount else off())
    r = run_t7.run_case(pair, rc)[0]
    return [('replay: %d recorded input(s): %s' % (len(recs), r[0].split(': ', 1)[1]), r[1], r[2])]


def build(images, img_dir):
    if img_dir:
        return img_dir
    img_dir = os.path.join(OUT, 'img')
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')     # functional builds: any TMP length (cltmp.py)
    if 'SH3_THIRD_PARTY' not in env and not os.path.isdir(os.path.join(REPO, 'third_party')):
        # a worktree: Sound.act's libogg / libvorbis / dr_mp3 sources from the main checkout (read only)
        main = os.path.join(os.path.dirname(os.path.dirname(REPO)), 'third_party')
        if os.path.basename(os.path.dirname(REPO)).lower() == 'build' and os.path.isdir(main):
            env['SH3_THIRD_PARTY'] = main
    r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'build_all_dlls.py'), img_dir, '--only',
                        ','.join(sorted(images)), '--jobs', '2', '--no-check'], capture_output=True, text=True,
                       errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    return img_dir


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--img', help='build_all_dlls.py OUT of our VC7.1 DLLs')
    ap.add_argument('--only', help='comma list of case names (prefixes) or images')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--list', action='store_true', help='print the cases and exit')
    ap.add_argument('--arglog', help='replay this ArgLog.bin or folder (default: src/tests/replay/recordings; none: no '
                                     'replay)')
    a = ap.parse_args(argv)
    if not a.list:
        toolpaths.skip_unless('fn_dll (a differential of the original DLLs)', os.path.join(toolpaths.VANILLA, 'steam'))
    if a.arglog:
        os.environ['SH3_ARGLOG_REPLAY'] = os.path.abspath(a.arglog) if a.arglog.lower() != 'none' else 'none'
    if a.vs2022:
        log('run_fn_dll --vs2022: the emulator differential compares the VC7.1 build with the original; nothing to '
            'run for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    cases = fn_dll_cases.CASES
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        cases = [c for c in cases if any(c['name'].startswith(k) or c['image'] == k for k in keys)]
    if a.list:
        for c in cases:
            log('%-60s %-16s %8s %s' % (c['name'], c['image'], '%08x' % c['ova'] if c.get('ova') else 'ours', c['sym']))
        return 0
    t0 = time.time()
    img_dir = build({c['image'] for c in cases} | fn_dll_cases.DEPENDENCIES, a.img)
    log('images: %s (%.0f s)' % (img_dir, time.time() - t0))
    pairs, failed, checks = {}, 0, 0
    for c in cases:
        if c['image'] not in pairs:
            r = dll_recipes.RECIPES[c['image']]
            pairs[c['image']] = t7emu.Pair(c['image'], r['original'], os.path.join(img_dir, c['image'], r['dll']),
                                           dll_dirs=[img_dir])
            prepare_pair(pairs[c['image']], c['image'])
        pair = pairs[c['image']]
        emucheck.DLL_DIRS[:] = [img_dir]
        pair.opts['max_insns'] = c.get('max_insns', 100000)
        pair.opts['fpcw'] = c.get('fpcw', 0x027f)
        log('%s (%s)' % (c['name'], c['sym']))
        try:
            res = []
            if c.get('bounds'):     # realistic values at the places a generated one makes the function loop (fn_bounds)
                c = dict(c, off=bounded(c['off'], c['bounds']))
            if c.get('gates'):      # [(our static, size)]: a community-patch gate (zero, off) read by our side only
                c = dict(c, own_reads=list(c.get('own_reads', ())) + [
                    (pair.new.by_name[g], pair.new.by_name[g] + n) for g, n in c['gates']])
            if c.get('ova') is not None:        # (None: a function of ours only, checked against its spec)
                if c.get('pair_ops', True):
                    pair_operands(pair, pair.func(c['ova'], c['sym']))
                apply_names(pair, c)
                if any(not isinstance(lo, int) for lo, _ in c.get('own_reads', ())):     # (ours (see ours()), size)
                    c = dict(c, own_reads=[(lo, hi) if isinstance(lo, int) else (ours(pair, lo), ours(pair, lo) + hi)
                                           for lo, hi in c['own_reads']])
                if c.get('layout'):
                    _relayout(pair, c['layout'])
                if c.get('ftol'):       # (a float tolerance, relative: only with a finding that explains it)
                    check = type(pair).off_check.__get__(pair)
                    pair.off_check = lambda *a, **k: check(*a, ftol=c['ftol'], **k)
                if c.get('follow_orig'):    # [original address]: 1.4b calls it, ours inlines it: run it for real
                    fol = type(pair).follow.__get__(pair)

                    def follow(funcs, fol=fol, extra=c['follow_orig']):
                        fol(funcs)
                        for ova in extra:
                            emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append(
                                (ova, pair.orig.extent(ova)))
                    pair.follow = follow
                FREE_IAT_READS[0] = bool(c.get('free_iat_reads'))
                DEAD_READS[0] = tuple(c.get('dead_reads', ()))
                own = {k: v for k, v in c.get('intrinsics', {}).items() if k not in emucheck.INTRINSICS}
                emucheck.INTRINSICS.update(own)     # (a case's model callees: code run for real on both sides)
                emucheck.SILENT.update(own)
                base_cmp = emucheck.compare
                known_findings.HITS[:] = []
                if c.get('known_finding'):      # (a recorded finding: runs, prints, matched narrowly)
                    emucheck.compare = known_findings.wrap(base_cmp, c['known_finding'])
                try:
                    res = run_t7.run_case(pair, c)
                    res += replay(pair, c)
                    if known_findings.HITS:
                        res.append(('known finding %s: %d inputs differ in exactly that way, e.g. %s' % (
                            c['known_finding']['id'], len(known_findings.HITS), known_findings.HITS[0]), True, ''))
                finally:
                    emucheck.compare = base_cmp
                    for k in own:
                        emucheck.INTRINSICS.pop(k, None)
                        emucheck.SILENT.discard(k)
                    pair.__dict__.pop('run_new', None)
                    pair.__dict__.pop('off_check', None)
                    pair.__dict__.pop('follow', None)
                    FREE_IAT_READS[0] = False
            for desc, good in (c['checks'](pair, None) if c.get('checks') else ()):
                res.append(('check: %s' % desc, bool(good), ''))
        except (SystemExit, Exception) as e:    # a broken case fails, the others still run
            res = [('setup / run: %s: %s' % (type(e).__name__, e), False, '')]
        finally:
            pair.opts['fpcw'] = 0x027f
        for desc, ok, detail in res:
            if ok is None:
                log('  note ' + desc)
                continue
            checks += 1
            log('  %s %s' % ('ok  ' if ok else 'FAIL', desc))
            if not ok:
                failed += 1
                if detail:
                    log('       ' + detail.replace('\n', '\n       '))
    for p in pairs.values():
        p.close()
    nrep = sum(len(arglog.records(c['name'].split('#')[0])) for c in cases if c.get('ova') and not c['switches'])
    log('replay: %s' % ('%d recorded input(s) of these functions (%s)' % (nrep, arglog.source()) if nrep else
                        'SKIP (no recorded inputs of these functions in %s)' % arglog.source()))
    log('run_fn_dll: %d cases, %d checks, %d failed (%.0f s)' % (len(cases), checks, failed, time.time() - t0))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
