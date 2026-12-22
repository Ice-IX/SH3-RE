r"""run_passthrough.py: the mod API's pass-through property (MOD_API_STEP2_WORKPLAN.md WP7), in the emulator.

Usage: python run_passthrough.py --vs2022 [--bin DIR] [--cases N] [--only IMAGE,...] [--fn TEXT] [--list] [--teeth]

(Without --vs2022, run_all's VC7.1 column: that build has no mod API; the run passes with a note.)

Every function of our VS2022 x86 build that asks the mod API (a hook: a filter or an event) runs twice on the same
generated inputs (re/tools/emucheck.py: registers, arguments and the memory they point to):

  no host       the game without the API's host: the DLLs' GetProcAddress("SH3Mod_GetHost") finds nothing; in
                sh3.exe the host's handler counts are all 0;
  pass-through  a host on which every filter and every event has a handler, and every handler gives the game's
                value back unchanged (filters) or does nothing (events).

The two runs must agree on everything the game can see: the outcome, the return value, the callee-saved registers,
every byte written outside the stack and the calls with their arguments.  Not compared: the host's own bookkeeping
(the DLLs' Link() statics), the memory reads (a hook reads more to build its context) and the stack (the contexts
live there).  The fake host lives in emucheck's intrinsics region, whose code runs for real without being traced.

The hooked functions are found in the images, not listed: in a DLL, the functions that read the inline Link()'s
static (ModFilterHooks.h); in sh3.exe, the functions outside the host's own objects (Mod*.obj) that read
sh3mod::g_filterCount or g_eventHandlers.  Not run: the hooks' helpers (Mod..., SimMod...), which ask the host
without testing for it first and are called only while a mod has the hook (their callers are run).  Every other
input has small integers (0..7) for its arguments, so that a hook behind an index test is reached as well.  The
function's callees are emucheck's stubs (the same generated results in both runs), except the API's own code, which
runs for real: Link() and the hooks' helpers (their own calls are not compared, and the stubs' results are keyed by
call site, so the helpers' calls leave the game's stubs alone), malloc / free (a heap in the host's region, not
compared: the event payloads), and the CRT functions they call (_finite, floor, memcmp: small
implementations here, used by both runs alike and not traced: a stub's generated result would differ between the
runs once the helper's extra calls had moved the stubs' sequence).  A
function counts as reached when the pass-through run called a handler
at least once; a function no input reaches is listed (generated memory rarely gets past a type check) but does not
fail.  A difference fails.  Images: the VS2022 x86 Release folder (build_vs.cmd -Arch x86), or --bin.
Exit status 0 = no function differs.

--teeth: the host's handlers change every value (a float negated, an integer's low bit flipped, a value struct's
first byte inverted); then at least one reached function must differ (the test can see a hook that is no
pass-through).  Exit status 0 = it did.
"""
import argparse
import bisect
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
import thistree  # noqa: E402,F401
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
import emucheck  # noqa: E402

DEFAULT_BIN = os.path.join(REPO, 'build', 'vs2022', 'Release')
LINK_STATIC = re.compile(r'\?s_looked@\?1\?\?Link@sh3mod_dll@@')
LINK_STATICS = re.compile(r'\?s_(looked|link)@\?1\?\?Link@sh3mod_dll@@')
EXE_COUNTS = ('?g_filterCount@sh3mod@@3PAEA', '?g_eventHandlers@sh3mod@@3PAHA')
EXE_HANDLERS = {            # sh3mod's dispatchers in sh3.exe -> the pass-through stub that replaces them
    'FilterF32': 'f32', 'FilterF64': 'f64', 'FilterI32': 'i32', 'FilterValue': 'val', 'Raise': 'ret'}
HOST_OBJS = set(n.lower() + '.obj' for n in ('ModActions', 'ModConflicts', 'ModEvents', 'ModGame', 'ModHost',
                                             'ModLoader', 'ModSave', 'ModSound', 'ModTunables'))   # sh3.exe's host
HELPER = re.compile(r'\?(Sim)?Mod[A-Z]')   # a hook's helper (ModFogEnd, SimModWeaponFired, ...)
COUNTS = 64                 # handler counts set (more than SH3F_COUNT_ and SH3EV_COUNT_)
# step 2's events (SH3EV_WEAPON_FIRED .. SH3EV_WEATHER_CHANGED): the only events with a listener here.  Step 1's
# events (frame, render, commands, ...) do work of their own with a listener (the widescreen code's state around a
# HUD layer, ...): step 1's in-game check covers them, and their raisers are no test targets.
STEP2_EVENTS = range(15, 19)
EVENT_COUNTS = b''.join(struct.pack('<I', 1 if i in STEP2_EVENTS else 0) for i in range(COUNTS))


def log(msg):
    print(msg)
    sys.stdout.flush()


# ------------------------------------------------------------------------------------------------ the fake host
class Asm:
    """A little x86 assembler with labels (only what the host needs), placed at a known address."""

    def __init__(self, base):
        self.base, self.code, self.labels, self.fix = base, bytearray(), {}, []

    def label(self, n):
        self.labels[n] = self.base + len(self.code)

    def emit(self, *parts):
        for p in parts:
            if isinstance(p, tuple):        # ('abs', label) / ('rel8', label)
                self.fix.append((len(self.code), p))
                self.code += b'\0\0\0\0' if p[0] == 'abs' else b'\0'
            else:
                self.code += p

    def align(self, n=16):
        while len(self.code) % n:
            self.code += b'\xcc'

    def done(self):
        for off, (kind, n) in self.fix:
            if kind == 'abs':
                struct.pack_into('<I', self.code, off, self.labels[n])
            else:
                d = self.labels[n] - (self.base + off + 1)
                assert -128 <= d < 128
                self.code[off] = d & 0xff
        return bytes(self.code)


def host_blob(base, present, teeth=False):
    """The fake host at base: GetProcAddress (the SH3Mod_GetHost name gives the host's function when present, 0
    when not; any other name emucheck's --stab-off function), the host's function, its link block (every count 1)
    and the pass-through handlers, each counting its calls (a dword written: the test's "reached")."""
    a = Asm(base)
    a.label('GetProcAddress')               # stdcall (hModule, name)
    a.emit(b'\x8b\x44\x24\x08', b'\xba', ('abs', 'name'))      # mov eax, [esp+8]; mov edx, name
    a.label('cmp')
    a.emit(b'\x8a\x08', b'\x3a\x0a', b'\x75', ('rel8', 'other'))   # mov cl, [eax]; cmp cl, [edx]; jne other
    a.emit(b'\x40', b'\x42', b'\x84\xc9', b'\x75', ('rel8', 'cmp'))  # inc eax; inc edx; test cl, cl; jne cmp
    a.emit(b'\xa1', ('abs', 'flag'), b'\xc2\x08\x00')             # mov eax, [flag]; ret 8
    a.label('other')
    a.emit(b'\xb8' + struct.pack('<I', emucheck.STAB_FAKE_PROC) + b'\xc2\x08\x00')
    a.align()
    a.label('GetHost')
    a.emit(b'\xb8', ('abs', 'link'), b'\xc3')
    stubs = {'f32': b'\xd9\x44\x24\x0c',    # fld dword [esp+12]
             'f64': b'\xdd\x44\x24\x0c',    # fld qword [esp+12]
             'i32': b'\x8b\x44\x24\x0c',    # mov eax, [esp+12]
             'ret': b''}
    if teeth:
        # (changes a hook accepts: a doubled factor or value, not a negative one that it would refuse)
        stubs = {'f32': b'\xd9\x44\x24\x0c\xd8\xc0',          # fld; fadd st0, st0
                 'f64': b'\xdd\x44\x24\x0c\xd8\xc0',
                 'i32': b'\x8b\x44\x24\x0c\x83\xf0\x01',       # mov eax, [esp+12]; xor eax, 1
                 'val': b'\x8b\x44\x24\x0c\xfe\x00',          # mov eax, [esp+12]; inc byte [eax]
                 'ret': b''}
    else:
        stubs['val'] = b''
    for k, body in stubs.items():
        a.align()
        a.label(k)
        a.emit(b'\xff\x05', ('abs', 'calls'), body, b'\xc3')       # inc dword [calls]; ...; ret
    a.align()
    a.label('link')                         # SH3ModHostLink (x86)
    a.emit(struct.pack('<II', 36, 1), ('abs', 'filters'), ('abs', 'events'),
           ('abs', 'f32'), ('abs', 'f64'), ('abs', 'i32'), ('abs', 'val'), ('abs', 'ret'))
    a.align()
    a.label('filters')
    a.emit(b'\x01' * COUNTS)
    a.label('events')
    a.emit(EVENT_COUNTS)
    a.label('name')
    a.emit(b'SH3Mod_GetHost\0')
    a.align(4)
    a.label('flag')
    a.emit(b'\0\0\0\0')
    a.label('calls')
    a.emit(b'\0\0\0\0')
    a.label('heapptr')
    a.emit(('abs', 'heap'))
    a.align()
    a.label('malloc')                       # cdecl malloc(n): a bump allocator in the host's region (not compared)
    a.emit(b'\x8b\x4c\x24\x04', b'\xa1', ('abs', 'heapptr'), b'\x83\xc1\x0f\x83\xe1\xf0', b'\x01\x0d', ('abs', 'heapptr'),
           b'\xc3')
    a.align()
    a.label('free')
    a.emit(b'\xc3')
    a.align()
    a.label('heap')
    a.emit(b'\0' * HEAP)
    code = bytearray(a.done())
    if present:
        struct.pack_into('<I', code, a.labels['flag'] - base, a.labels['GetHost'])
    return bytes(code), a.labels


GPA = 'imp:kernel32.dll!GetProcAddress'
# The CRT functions the helpers call, run for real (cdecl): _finite(double), floor(double), memcmp(a, b, n).
CRT = {
    '_finite': bytes.fromhex('8B442408' '250000F07F' '3D0000F07F' '0F95C0' '0FB6C0' 'C3'),
    'floor': emucheck._round(0x0400),
    'memcmp': bytes.fromhex('5657' '8B74240C' '8B7C2410' '8B4C2414' '33C0' 'F3A6' '740A' '0FB646FF' '0FB64FFF'
                            '2BC1' '5F5E' 'C3'),
}


def install_crt(side):
    for name in side.pe.iat.values():
        short = name.split('!')[-1]
        if short in CRT:
            emucheck.INTRINSICS['imp:' + name] = CRT[short]
            emucheck.SILENT.add('imp:' + name)


TEETH = [False]


HEAP = 0x6000
HEAP_IMPORTS = []           # the image's malloc / free imports (install_heap)


def install_heap(side):
    """The image's malloc and free go to the host's bump allocator (its region is not compared): a hook's helper
    allocates its event payload there.  The entries are placeholders until install_host fills in the address."""
    HEAP_IMPORTS[:] = []
    for name in side.pe.iat.values():
        short = name.split('!')[-1]
        if short in ('malloc', 'free'):
            emucheck.INTRINSICS['imp:' + name] = b'\xb8\0\0\0\0\xff\xe0'     # mov eax, target; jmp eax
            emucheck.SILENT.add('imp:' + name)
            HEAP_IMPORTS.append(('imp:' + name, short))


FOLLOWED = []               # (lo, hi): the followed helpers of the image being tested
_HELPER_POPS = {}


def indirect_pop(side, ret_addr):
    """emucheck's INDIRECT_POP: a virtual call's pop from its call site, in the function tested
    (emucheck.site_indirect_pop) or in a followed helper (SimModUnit's Message(SIMMSG_QUERYKIND), ...)."""
    p = emucheck.site_indirect_pop(side, ret_addr)
    if p is not None:
        return p
    for lo, hi in FOLLOWED:
        if lo <= ret_addr < hi:
            if (side.label, lo) not in _HELPER_POPS:
                _HELPER_POPS[side.label, lo] = emucheck.site_pops(side, lo)
            return _HELPER_POPS[side.label, lo].get(ret_addr)
    return None


def install_host(present):
    """The fake host as emucheck's GetProcAddress intrinsic; returns its labels (addresses)."""
    emucheck.INTRINSICS.pop(GPA, None)
    off = 0
    for code in emucheck.INTRINSICS.values():       # (emulate() places the intrinsics in this order)
        off += (len(code) + 15) & ~15
    base = emucheck.INTR_BASE + off
    blob, labels = host_blob(base, present, TEETH[0])
    emucheck.INTRINSICS[GPA] = blob
    for key, short in HEAP_IMPORTS:
        emucheck.INTRINSICS[key] = b'\xb8' + struct.pack('<I', labels[short]) + b'\xff\xe0'
    labels['_lo'], labels['_hi'] = base, base + len(blob)
    return labels


# ------------------------------------------------------------------------------------------------ the images
class Same(emucheck.Translator):
    """Both runs are of one image: addresses are the same."""

    def orig_to_new(self, va):
        return va


def map_objects(map_path):
    """{symbol: object file} of a link map."""
    out = {}
    for line in open(map_path, encoding='latin1'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$', line, re.I)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def load(path):
    side = emucheck.Side('new', path, map_path=os.path.splitext(path)[0] + '.map')
    emucheck.place_fixed((side,))
    side.imp_at = {emucheck.imp_target(n): 'imp:' + n for n in side.pe.iat.values()}
    buf = bytearray(side.hi - side.lo)
    hdr = side.pe.raw[:emucheck.PAGE]
    buf[side.pe.base - side.lo:side.pe.base - side.lo + len(hdr)] = hdr
    for name, va, vsize, ch, rawp, rawn in side.pe.sections:
        data = side.pe.raw[rawp:rawp + min(rawn, vsize)]
        buf[va - side.lo:va - side.lo + len(data)] = data
    for slot, name in side.pe.iat.items():
        struct.pack_into('<I', buf, slot - side.lo, emucheck.imp_target(name))
    side.image_bytes = bytes(buf)
    return side


def referrers(side, ranges, calls=(), skip=lambda n: False):
    """[(name, va, end)] of the functions whose code has an absolute memory operand in one of ranges [(lo, hi)]
    (an element of an array: the address plus a constant index) or a direct call to one of calls."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    found = []
    seen = set()
    starts = side.code_starts
    for i, va in enumerate(starts):
        names = sorted(side.pe.names.get(va, ()))
        if not names or va in seen or skip(names[0]):
            continue
        seen.add(va)
        end = starts[i + 1] if i + 1 < len(starts) else va + 0x1000
        code = side.image_bytes[va - side.lo:end - side.lo]
        # (a quick byte search first: an operand's top 3 bytes, or a call's opcode, must be in the function)
        if not any(struct.pack('<I', lo)[1:] in code or struct.pack('<I', hi - 1)[1:] in code for lo, hi in ranges) \
                and not (calls and b'\xe8' in code):
            continue
        for ins in md.disasm(code, va):
            if ins.mnemonic == 'call' and ins.op_str.startswith('0x') and int(ins.op_str, 16) in calls:
                found.append((names[0], va, end))
                break
            if any(op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0
                   and any(lo <= (op.mem.disp & 0xffffffff) < hi for lo, hi in ranges) for op in ins.operands):
                found.append((names[0], va, end))
                break
    return found


def symbol_range(side, name):
    va = side.by_name[name]
    starts = sorted(set(side.pe.names))
    i = bisect.bisect_right(starts, va)
    return va, starts[i] if i < len(starts) else va + 4


# ------------------------------------------------------------------------------------------------ the runs
def run_image(path, ncases, fn_filter, listing):
    side = load(path)
    image = os.path.basename(path)
    exe = image.lower().endswith('.exe')
    t = Same(side, side)
    emucheck.STAB_OFF = True
    emucheck.NEW_ONLY_RANGES[:] = emucheck.stab_off_setup(side)
    emucheck.READS = False
    emucheck.MAX_PAGES = 2048           # (a loop over generated memory: a timeout, not an endless run)
    emucheck.MAX_ACCESSES = 400000
    install_crt(side)
    install_heap(side)
    emucheck.STUB_SEED_BY_SITE = True       # (a helper's extra calls leave the game's stubs' results alone)
    emucheck.INDIRECT_POP = indirect_pop    # (a virtual call's pop from its call site)
    ret_kind = None
    base_bytes = side.image_bytes
    own = []                # (lo, hi): the host's bookkeeping, not compared
    patches = []            # (va, bytes): the pass-through run's image (sh3.exe: counts and dispatchers)
    host_patches = []       # (va, bytes): both runs' image (sh3.exe: the host's functions do nothing)
    follow = []
    if exe:
        if not all(n in side.by_name for n in EXE_COUNTS):
            log('%s: no mod API (sh3mod::g_filterCount missing): skipped' % image)
            return 0, 0
        objs = map_objects(os.path.splitext(path)[0] + '.map')
        host = lambda n: objs.get(n, '').split(':')[-1].lower() in HOST_OBJS or '@sh3mod@@' in n
        ev = side.by_name[EXE_COUNTS[1]]
        ranges = [(side.by_name[EXE_COUNTS[0]], side.by_name[EXE_COUNTS[0]] + COUNTS),
                  (ev + 4 * STEP2_EVENTS[0], ev + 4 * (STEP2_EVENTS[-1] + 1))]
        fns = referrers(side, ranges, skip=host)
        lo, _ = symbol_range(side, EXE_COUNTS[0])
        patches.append((lo, b'\x01' * COUNTS))
        lo, _ = symbol_range(side, EXE_COUNTS[1])
        patches.append((lo, EVENT_COUNTS))
        # The host's functions the hooked functions call (its event raisers, the tunables, ...): in both runs a host
        # whose handlers do nothing (they return at once, a tunable its default), run for real and so not traced;
        # the filter dispatchers go to the handlers (EXE_HANDLERS, below).
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        targets = set()
        for n, va, end in fns:
            for ins in md.disasm(side.image_bytes[va - side.lo:end - side.lo], va):
                if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
                    targets.add(int(ins.op_str, 16))
        for tva in sorted(targets):
            names = sorted(side.pe.names.get(tva, ()))
            if not names or not host(names[0]) or any(names[0].startswith('?%s@sh3mod@@' % s) for s in EXE_HANDLERS):
                continue
            kind = emucheck.name_info(names[0])[0]
            if names[0].startswith('?TunableValue@sh3mod@@'):
                code = b'\xdd\x44\x24\x08\xc3'      # fld qword [esp+8] (def); ret
            elif kind == 'float':
                code = b'\xd9\xee\xc3'                # fldz; ret
            elif kind in (None, 'void'):
                code = b'\xc3'
            else:
                code = b'\x33\xc0\xc3'                # xor eax, eax; ret
            pop = side.callee_pop(tva) or 0        # (stdcall / thiscall with arguments: ret N)
            if pop:
                code = code[:-1] + b'\xc2' + struct.pack('<H', pop)
            host_patches.append((tva, code))
            follow.append((tva, tva + len(code)))
    else:
        looked = [va for n, va in side.by_name.items() if LINK_STATIC.match(n)]
        if not looked:
            log('%s: no hook: skipped' % image)
            return 0, 0
        link = set(va for n, va in side.by_name.items() if n.startswith('?Link@sh3mod_dll@@'))
        fns = [f for f in referrers(side, [(v, v + 1) for v in looked], calls=link) if f[1] not in link]
        for n, va in side.by_name.items():
            if LINK_STATICS.match(n):
                own.append((va, va + 4))
    fns = [f for f in fns if not HELPER.match(f[0]) and (not fn_filter or fn_filter in f[0])]
    for n, hva in side.by_name.items():     # (the API's own code runs for real in both runs)
        if (HELPER.match(n) or n.startswith('?Link@sh3mod_dll@@')) and side.pe.is_code(hva):
            follow.append((hva, side.extent(hva)))
    FOLLOWED[:] = follow
    log('%s: %d hooked function(s)' % (image, len(fns)))
    if listing:
        for n, va, end in fns:
            log('  %08x %s' % (va, n))
        return 0, 0
    failed = 0
    for name, va, end in fns:
        ret_kind = emucheck.name_info(name)[0] or 'int'
        st = {'equal': 0, 'fault': 0, 'timeout': 0, 'different': 0, 'reached': 0, 'examples': [], 'extra': set()}
        t0 = time.time()
        for c in range(ncases):
            regs, args = emucheck.make_inputs(1, c, ',' .join(['i:0:7'] * emucheck.NARGS) if c % 2 else '', '')
            res = []
            for present in (False, True):
                labels = install_host(present)
                buf = bytearray(base_bytes)
                emucheck.FOLLOW_RANGES.clear()
                emucheck.FOLLOW_RANGES[side.label] = list(follow)
                for pva, b in host_patches:
                    buf[pva - side.lo:pva - side.lo + len(b)] = b
                if present and exe:
                    for pva, b in patches:
                        buf[pva - side.lo:pva - side.lo + len(b)] = b
                    for short, stub in EXE_HANDLERS.items():
                        hva = next((v for n, v in side.by_name.items()
                                    if n.startswith('?%s@sh3mod@@' % short)), None)
                        if hva is None:
                            continue
                        jmp = b'\xe9' + struct.pack('<i', labels[stub] - (hva + 5))
                        buf[hva - side.lo:hva - side.lo + 5] = jmp
                        emucheck.FOLLOW_RANGES.setdefault(side.label, []).append((hva, hva + 5))
                side.image_bytes = bytes(buf)
                try:
                    r = emucheck.emulate(side, va, end, dict(regs), list(args), 1, c,
                                         {'fill': 'mixed', 'max_insns': 400000, 'pops': {}, 'fpcw': 0x027f})
                finally:
                    side.image_bytes = base_bytes
                calls = labels['calls']
                n_calls = sum(r['writes'].get(calls + i, 0) << (8 * i) for i in range(4))
                for a in [a for a in r['writes'] if labels['_lo'] <= a < labels['_hi']
                          or any(lo <= a < hi for lo, hi in own)]:
                    del r['writes'][a]
                # (the calls made by the API's own code, Link() and the helpers: not the game's)
                r['calls'] = [cl for cl in r['calls'] if not any(lo <= cl.get('site', 0) < hi for lo, hi in follow)]
                res.append((r, n_calls))
            (ra, _), (rb, nb) = res
            # The pass-through run may make calls of its own in the hooked function (an inlined helper's queries:
            # SimModUnit's Message(SIMMSG_QUERYKIND), FromScene for an event's position): the game's calls must all
            # be there, in order and with the same arguments; the extra ones are listed in the report.
            kept, extra, j = [], [], 0
            for cl in rb['calls']:
                if j < len(ra['calls']) and cl['callee'] & ra['calls'][j]['callee']:
                    kept.append(cl)
                    j += 1
                else:
                    extra.append(cl)
            if j == len(ra['calls']):
                rb['calls'] = kept
                for cl in extra:
                    nm = sorted(cl['callee'])[0]
                    st['extra'].add('indirect' if nm.startswith('indirect:') else nm)
            diffs, _ = emucheck.compare(t, ra, rb, ret_kind, 0.0)
            if nb:
                st['reached'] += 1
            if diffs:
                st['different'] += 1
                if len(st['examples']) < 3:
                    st['examples'].append('case %d: %s' % (c, ' | '.join(diffs)[:600]))
            elif ra['outcome'] == 'timeout':
                st['timeout'] += 1
            elif ra['outcome'] != 'return':
                st['fault'] += 1
            else:
                st['equal'] += 1
        ok = st['different'] == 0
        failed += not ok
        log('%s %s!%s  %d inputs: %d equal, %d both faulted, %d both timed out, %d different; a handler called in %d%s'
            '  (%.1f s)' % (('SAME' if ok else 'DIFF') if TEETH[0] else 'PASS' if ok else 'FAIL', image, name, ncases, st['equal'], st['fault'], st['timeout'],
                            st['different'], st['reached'], '' if st['reached'] else ' (not reached)',
                            time.time() - t0))
        if st['extra']:
            log('       the pass-through run\'s own calls: ' + ', '.join(sorted(st['extra'])))
        for e in st['examples']:
            log('       ' + e)
    emucheck.INTRINSICS.pop(GPA, None)
    return len(fns), failed


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--bin', default=DEFAULT_BIN, help='the VS2022 x86 images and their maps')
    ap.add_argument('--cases', type=int, default=12)
    ap.add_argument('--only', default='', help='image names (sh3.exe, EnvSim.act, ...)')
    ap.add_argument('--fn', default='', help='only functions whose name contains this')
    ap.add_argument('--list', action='store_true', help='list the hooked functions only')
    ap.add_argument('--teeth', action='store_true', help='handlers that change the values: some function must differ')
    ap.add_argument('--vs2022', action='store_true', help='run (the VC7.1 build has no mod API: without it, a note)')
    a = ap.parse_args(argv)
    if not a.vs2022:
        log('run_passthrough: the VC7.1 build has no mod API (nothing to compare); run with --vs2022')
        return 0
    TEETH[0] = a.teeth
    if not os.path.isfile(os.path.join(a.bin, 'sh3.exe')):
        log('run_passthrough: no VS2022 x86 build in %s (build_vs.cmd -Arch x86)' % a.bin)
        return 1
    emucheck.DLL_DIRS[:] = [a.bin]
    only = set(x.strip().lower() for x in a.only.split(',') if x.strip())
    images = sorted(f for f in os.listdir(a.bin) if f.lower().endswith(('.exe', '.dll', '.act'))
                    and os.path.isfile(os.path.join(a.bin, os.path.splitext(f)[0] + '.map'))
                    and (not only or f.lower() in only))
    total = failed = 0
    for f in images:
        n, bad = run_image(os.path.join(a.bin, f), a.cases, a.fn, a.list)
        total += n
        failed += bad
    if a.list:
        return 0
    if a.teeth:
        log('run_passthrough --teeth: %d hooked function(s), %d differ with value-changing handlers%s' % (
            total, failed, '' if failed else ' (FAIL: the test sees no change)'))
        return 0 if failed else 1
    log('run_passthrough: %d hooked function(s), %d differ' % (total, failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
