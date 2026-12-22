r"""emucheck.py FUNC [--new DLL] [--original DLL] [--image IMAGE] [--cases N] [--seed S] [--args SPEC]
              [--ecx SPEC] [--ret KIND] [--ftol REL] [--fill MODE] [--max-insns N] [--pop ADDR=N ...]
              [--show N] [--record] [--json OUT]:
differential emulation of ONE function: the original's copy against our build's (user decision 2026-11-20,
docs/dll-rebuild/QUESTIONS.md Q5: single original functions, from a copy of the original DLL, in an
emulator; never the game, never a whole binary).

FUNC is a symbol (decorated, as in the reports and our link map), or the original's address (hex).  The
original's address comes from the re/progress/<IMAGE> reports, ours from NEW's link map.  Both images are
mapped (as data) into their own unicorn x86-32 instance at their preferred base; only the function under
test is executed, from its first instruction until it returns.

Inputs (the same for both sides, generated per case from --seed):
  * registers eax ecx edx ebx esi edi ebp and 12 stack argument dwords.  Default value class "p": a
    dword in 0x3e000000-0x40ffffff or 0xbe000000-0xc0ffffff, which is at the same time a valid pointer
    (into the lazily mapped memory) and a float in +-[0.125, 8).  --args gives per-argument classes
    (comma list, in stack order): p | f[:LO:HI] (float32) | i[:LO:HI] (int) | x (any dword) | z (0) |
    k:VALUE.  --ecx sets the class of ecx (`this`).
  * memory: every page outside the images, the stack and the stubs is mapped on first touch and filled
    with deterministic content (--fill mixed: 85 % p-values, 10 % small ints 0..15, 5 % zero; floats:
    100 % p-values), keyed by seed, case and address, so both sides see the same bytes.
  * x87 control word 0x027f (MSVCRT's default, 53-bit precision); D3D's 24-bit mode: --fpcw 0x007f; the
    game's own (DoFrame sets _PC_64 every frame): --fpcw 0x037f.  --fpcw std = the three STANDARD_FPCWS
    (0x037f, 0x027f, 0x007f), each a run of its own, the result their sum; a comma list likewise.
    EMUCHECK_FPCW=std|LIST overrides the precision of every run (also of a harness that calls run() with its
    own), so a harness without a precision option is re-run at 64-bit with EMUCHECK_FPCW=0x037f.
  * --stab-off (EMUCHECK_STAB_OFF=1): the stage-2 switches off on our side and their check artefacts not
    compared (docs/stability/FLOAT_RESTORE.md), so the stage-1 evidence harnesses run on the functional
    build: our [Stability] statics (Stability.h: the variables the .CRT$XCL initializers ?StabInit* write,
    sh3.exe's g_stabEnabled) and the community-patch options (sh3.exe's g_cp) are 0 and a zero read of
    them by our side only is not compared; an older build's switch calls (StabOn, StabSw_*, StabSwitchRead,
    the SH3_Stability* exports through GetProcAddress, CPFindInterface) and sh3.exe's community-patch hooks
    (cp::hooks::*, called with their options off) return 0 and are dropped from both call traces.  Every other read, write, call and the x87 results are compared as before.
Calls out of the function are not executed.  The callee is named (our map; the original's exports,
reports, build.json known_symbols, import thunks, else by a masked 16-byte signature against our named
functions) and recorded with its stack arguments, ecx for thiscall and ecx/edx for fastcall names.  The
argument count (emufix, 2026-11-21; "call argument counts" below, arg_count): the callee pop from its
`ret n`; for a callee that pops nothing (cdecl) its decorated name, the VC7.1 CRT prototypes (memcpy ...),
the caller's `add esp, n` / `pop ecx` after this call or after the image's other calls to it, the stack
slots an LTCG-static callee reads; a call none of these can size is recorded as "args unknown" and named
in the summary line ("call args sized: ... N UNKNOWN (...)"), never silently with no arguments (before,
every cdecl call whose caller deferred the cleanup was).  EMUCHECK_ARGC=0: the old counting, for
comparison runs.
It returns a deterministic value (per call ordinal) in eax/edx, plus st0 when its decorated name returns
float/double.  CRT helpers are emulated for real: __ftol2/_ftol, __chkstk/__alloca_probe,
__security_check_cookie (no-op), floor, ceil and the _CIsqrt/_CIsin/_CIcos/_CItan/_CIatan/_CIatan2/
_CIasin/_CIacos/_CIlog/_CIpow x87 helpers.

Compared per case: the outcome (return / timeout / fault), the return value (--ret auto: from the
decorated name; void|int|bool|short|int64|float|ptr), callee-saved registers ebx/esi/edi/ebp, the esp
delta (callee pop), the x87 stack depth, the final contents of every byte written outside the stack
(addresses in the images translated by name + offset, so a global at another address in our build
compares to the same global), the call trace in order, and (kread, 2026-11-21) the memory READS outside
the stack: the set of locations read before the function wrote them, with their values (image data by
name + offset or, where the names are not credible, by content; generated memory by address), so that a
read of another place or through another number of indirections fails even when the writes agree (see
"memory reads" below; EMUCHECK_READS=0 turns it off).  Pointers into the original's read-only data that
point at a string literal translate by CONTENT to our literal with the same bytes (the originals'
literals are unnamed: Translator.literal_to_new; EMUCHECK_LITERALS=0 turns it off).  Opt-in --fpx
(EMUCHECK_FPX=1): the x87 value multiset, every fst/fist value and fcom operand pair of the function
(stack intermediates included), compared per case ("x87 value multiset" below).  --ftol REL accepts float32/64 values that
differ by at most REL relative (x87 precision of spills); such cases count as "close", not "equal".

Limits (see docs/dll-rebuild/KERNEL_ASSESSMENT.md "Differential emulation"): callees are stubs, so only
the function's own logic is compared (a callee inlined on one side only shows as a call-trace
difference); D3D / COM / virtual calls are recorded traces only, their effects are not modelled; an
indirect call's callee-pop count is unknown (0 assumed; --pop ADDR=N for a known one; its arguments are
"args unknown" unless the caller cleans up right after it, and on one side only they are compared by the
other side's count); LTCG custom
register conventions of static callees are not recorded (only stack args, ecx/edx by name); stores to
the stack are not compared (frame layout), nor are pointers into the stack (compared as "stack");
aliasing between argument buffers is not generated; loops bounded by generated values may time out
(--max-insns, default 200000; both sides timing out counts as "timeout", not as a difference, but fails the
check unless --timeout-ok REASON records why: bound such inputs to realistic ranges instead); x87 is
QEMU softfloat (80-bit, fsin/fcos via the host), identical for both sides.

Any image (s1a, 2026-11-21): --image names the re/progress image (kernel, simdata, sh3sim, ...), the
original defaults to that image's dll_recipes.py `original` (the Steam copy), --new is our build_dll.py /
build_all_dlls.py output (its .map next to it).  Imports of the other game DLLs (a plugin's calls into
Kernel.dll, property.dll, ...) get their callee pops from OUR builds of those DLLs (--dlls DIR, default the
directory above --new's: build_all_dlls.py's OUT); system imports from the decorated symbols of the SDK
import libraries (kernel32!GetTickCount: __imp__GetTickCount@0); an import with no pop count still faults
as "unsupported import".

Harness options (folded in from the K1-K4 / kmsaa harnesses, so a review package's harness stays small):
  --follow SYM | ORIGVA=NEWVA   execute a callee for real on both sides (each its own copy, by map name)
  --set NAME[+OFF]=V[:SIZE]     initial value of named image data on both sides (a TU static / global)
  --name NAME=ORIGVA,NEWVA      name an unnamed static on both sides; --pair-statics names every unnamed
                                static the MATCH functions refer to (operands of byte-identical code)
  --mem ADDR=HEX                fixed bytes in generated memory (hand-made objects)
  --reg R=SPEC                  fixed input register: a number or a value class
  --ret-of NAME=V               a stubbed callee returns V (NAME as in the call trace: symbol, imp:dll!name,
                                indirect:0xADDR); --code NAME=HEX runs real x86 code instead of the stub
  --com TARGET=IFACE            a fake COM object of an SDK interface (IDirect3DDevice9, IDirect3D9,
                                IDirectSound8, ...): methods named IFACE::Method with the stdcall pops of
                                the SDK header, in the global TARGET or returned by ret:CALLEE
                                (`--com ret:imp:d3d9.dll!Direct3DCreate9=IDirect3D9`)
  --deref N                     compare the first N bytes of every stack object passed to a callee
How to use it for a review package: build the images (build_all_dlls.py OUT), then per DIFF function
`emucheck.py FUNC --image IMG --new OUT\IMG\X.dll --cases 200`; give arguments value classes (--args) so
counts and indices stay in range, flags / small enums both values (bools: see KERNEL_ASSESSMENT.md 9.3:
generic inputs make every bool true), hand-made objects (--mem / --set / --com) where the function walks
structures, and --follow for helpers that must run (an LTCG-static callee).  A run that writes nothing and
calls nothing tested little (read the summary line); calls listed as "UNKNOWN" there had their arguments
compared at most by the other side's count: give an indirect target its pop (--pop ADDR=N, --com) or
review those arguments side by side.  In a side-by-side review (and in any disassembly helper), name the
original's constants by their BYTES (the float / double at the address), never by a report's inferred name
(`__real@...` bound by similarity): such a name can belong to a neighbouring constant (p5's false "0.1 vs
0.01" BirdCtrl finding, 2026-11-23).  Known unicorn limitation: `fld m32/m64` + `fstp` of a SIGNALLING NaN
keeps it signalling (real x87 quiets it: 0x7ff0000000000001 -> 0x7ff8000000000001), so an x87 copy and an
integer copy of a float / double are indistinguishable for SNaN inputs; review such copies side by side
(p10's SimSerDouble, 2026-11-24).  --record adds the evidence line to
tools/data/func_eq/<IMAGE>.json once the run passes (FUNC-EQ needs a written review verdict as well).

Exit status 0 when no case differs (and at least one case returned on both sides), 1 on a difference,
2 on a usage error.  --record (only for a DIFF function, only on exit 0) adds an emucheck evidence entry
to tools/data/func_eq/<IMAGE>.json (FUNC-EQ status).  Library use: run(...) -> dict.
Pipeline role: verification tool for the functional DLL rebuild (review packages K1-K5).
"""
import argparse
import bisect
import datetime
import glob
import json
import math
import os
import random
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import check_dll  # noqa: E402
import toolpaths  # noqa: E402

PAGE = 0x1000
# EMUCHECK_NULL_FAULT=1 (P7, opt-in): accesses below 0x10000 fault instead of mapping generated memory, as
# on Windows (the first 64 KB are never mapped), so a NULL dereference on both sides counts as a fault.
NULL_FAULT = os.environ.get('EMUCHECK_NULL_FAULT', '0') == '1'
# "Both timed out" (round 3, 2026-12-16): an input on which both sides ran into the instruction budget compared only
# the prefix of the two runs, so it FAILS the check by default.  A case bounds its generated inputs to realistic
# ranges (loop counts, list lengths, indices: evidence from the original) so that every input runs to its ret.  The
# only opt-out is per case, with a recorded reason (TIMEOUT_OK / --timeout-ok REASON; the runners' `timeout_ok` key).
# The runners that compute their own verdict (run_fn_sh3a.py, run_fn_sh3b.py) keep theirs until they call
# timeouts_fail() too.
TIMEOUT_OK = None
# A run stopped by a hlt outside the images (a harness's hlt page 0: a call or return through a null pointer) is a fault
# ('fault: hlt outside the code'), not a timeout: on for the runners that set it (run_fn_sim.py); off, the runners whose
# own verdicts count such runs as timeouts (run_fn_sh3a.py / run_fn_sh3b.py, the T7 hlt cases) keep their counts.
HLT_FAULT = False


def timeouts_fail(n, reason=None):
    """True when n inputs that timed out on both sides make a check fail: n > 0 and no recorded reason (the case's
    reason, else the module's TIMEOUT_OK)."""
    return bool(n) and not (reason or TIMEOUT_OK)
STACK_LO, STACK_HI = 0x00100000, 0x00200000
STACK_TOP = 0x001f0000
RET_ADDR = 0x00300000
STUB_BASE, STUB_SIZE = 0x00400000, 0x00100000
STUB_DATA = STUB_BASE + 0x00080000
INTR_BASE = 0x00500000
IMP_BASE, IMP_SIZE = 0x00600000, 0x00100000    # fake import targets: the IAT slots point here
NARGS = 12
MAX_WRITES = 1 << 18        # bytes written outside the stack before a case counts as a timeout
STUB_SEED_BY_SITE = False   # the stubs' generated results keyed by call site and the site's call count, not by the
                            # run's call sequence: extra calls at other sites (a mod API hook's helper,
                            # src/tests/ModApi/run_passthrough.py) leave the other stubs' results as they were
MAX_PAGES = None            # pages of generated memory mapped before a case counts as a timeout (None: no limit)
MAX_ACCESSES = None         # memory reads + writes outside the stack before a case counts as a timeout (None: no
                            # limit; a `rep movs` / `stos` with a generated count is one instruction for max_insns)
FIXED = [(STACK_LO, STACK_HI), (RET_ADDR, RET_ADDR + PAGE), (STUB_BASE, STUB_BASE + STUB_SIZE),
         (INTR_BASE, INTR_BASE + 0x10000)]
MAPPED = FIXED + [(IMP_BASE, IMP_BASE + IMP_SIZE)]


def imp_target(name):
    """The fake address an import's IAT slot holds (deterministic by name, the same on both sides)."""
    import zlib
    return IMP_BASE + 16 * (zlib.crc32(name.lower().encode()) % (IMP_SIZE // 16))

# --------------------------------------------------------------------------- CRT helpers (x87 code)
_FTOL2 = bytes.fromhex('83EC0C' 'D97C2408' '668B442408' '660D000C' '668944240A' 'D96C240A' 'DF3C24'
                       'D96C2408' '8B0424' '8B542404' '83C40C' 'C3')


def _round(mode):      # floor (0x0400) / ceil (0x0800): cdecl, double at [esp+4], result in st0
    return bytes.fromhex('DD442404' '83EC04' 'D93C24' '668B0424' '6625FFF3' '660D' + struct.pack('<H', mode).hex() +
                         '6689442402' 'D96C2402' 'D9FC' 'D92C24' '83C404' 'C3')


_ONE_MINUS_SQ_SQRT = 'D9C0' 'D8C8' 'D9E8' 'DEE1' 'D9FA'      # st0 = x -> st0 = sqrt(1 - x*x), st1 = x
INTRINSICS = {
    '__ftol2': _FTOL2,
    'imp:msvcr71.dll!_ftol': _FTOL2,
    '__chkstk': bytes.fromhex('51' '8D4C2408' '2BC8' '8BC4' '8BE1' '8B08' '8B4004' '50' 'C3'),
    '@__security_check_cookie@4': bytes.fromhex('C3'),
    'imp:msvcr71.dll!floor': _round(0x0400),
    'imp:msvcr71.dll!ceil': _round(0x0800),
    'imp:msvcr71.dll!_CIsqrt': bytes.fromhex('D9FA' 'C3'),
    'imp:msvcr71.dll!_CIsin': bytes.fromhex('D9FE' 'C3'),
    'imp:msvcr71.dll!_CIcos': bytes.fromhex('D9FF' 'C3'),
    'imp:msvcr71.dll!_CItan': bytes.fromhex('D9F2' 'DDD8' 'C3'),
    'imp:msvcr71.dll!_CIatan': bytes.fromhex('D9E8' 'D9F3' 'C3'),
    'imp:msvcr71.dll!_CIatan2': bytes.fromhex('D9F3' 'C3'),
    'imp:msvcr71.dll!_CIasin': bytes.fromhex(_ONE_MINUS_SQ_SQRT + 'D9F3' 'C3'),
    'imp:msvcr71.dll!_CIacos': bytes.fromhex(_ONE_MINUS_SQ_SQRT + 'D9C9' 'D9F3' 'C3'),
    'imp:msvcr71.dll!_CIlog': bytes.fromhex('D9ED' 'D9C9' 'D9F1' 'C3'),
    'imp:msvcr71.dll!_CIpow': bytes.fromhex('D9C9' 'D9F1' 'D9C0' 'D9FC' 'DCE9' 'D9C9' 'D9F0' 'D9E8' 'DEC1'
                                            'D9FD' 'DDD9' 'C3'),
}
ALIASES = {'__alloca_probe': '__chkstk'}
SILENT = {'@__security_check_cookie@4', '__chkstk'}      # not recorded in the call trace (frame mechanics)
# stdcall argument bytes of imports a stub may meet (other non-CRT imports: unsupported -> fault)
IMPORT_POP = {'kernel32.dll!GetTickCount': 0, 'kernel32.dll!QueryPerformanceCounter': 4,
              'kernel32.dll!QueryPerformanceFrequency': 4, 'kernel32.dll!Sleep': 4,
              'kernel32.dll!OutputDebugStringA': 4, 'd3d9.dll!Direct3DCreate9': 4,
              # PresentFrame (rectangles, the device-lost message loop)
              'user32.dll!SetRect': 20, 'user32.dll!GetClientRect': 8, 'user32.dll!GetMessageA': 16,
              'user32.dll!TranslateMessage': 4, 'user32.dll!DispatchMessageA': 4}


# --------------------------------------------------------------------------- generic harness options (s1a)
# Folded in from the K1-K4 / kmsaa harnesses (2026-11-21), so a review package's harness stays small.  All
# empty by default (a plain run is unchanged); set by main() from the command line, or by a harness.
OVERLAYS = {}        # --mem ADDR=HEX, --com: fixed bytes in generated memory {address: bytes}
SETS = []            # --set NAME[+OFF]=VALUE[:SIZE]: initial image data on both sides [(name, off, value, size)]
NAMES = []           # --name NAME=ORIGVA,NEWVA: an unnamed static named on both sides [(name, ova, nva)]
FIXED_REGS = {}      # --reg R=SPEC: an input register's value class (or a number) {register: spec}
RET_OF = {}          # --ret-of NAME=V, --com ret:NAME=IFACE: a callee's return value in eax {name: value}
IMP_DATA = {}        # {dll!name: bytes}: initial contents of an imported variable (e.g. a Kernel static pointer)
SITE_POPS_RETRY = True  # emulate(): an input whose stack went astray is run again with the call-site pops
ESP_CHECK_SKIP = set()  # function addresses (either side) exempt from emulate()'s stack check (a case's opt-out)
INDIRECT_POP = None  # f(side, return address) -> callee-pop bytes of a call to a generated address, or None
FOLLOW_SYMS = []     # --follow SYM (or ORIGVA=NEWVA): callees executed for real, each side its own copy
                     # (k3emu.py has its own FOLLOW dict and patch; both work)
FOLLOW_RANGES = {}   # set by run(): side label -> [(lo, hi)] of the followed callees
EXTRA_IDENT = {}     # va outside the images -> name (the fake COM methods: 'IFACE::Method')
DEREF = 0            # --deref N: compare the first N bytes of every stack object passed to a callee
COMS = []            # --com TARGET=IFACE: fake COM objects [(target, interface)] (add_com, set up by run())
DLL_DIRS = []        # --dlls DIR: our builds of the other game DLLs (callee pops of their imports)
PAIR_STATICS = False  # --pair-statics: name unnamed statics on both sides from the MATCH functions' operands
COM_BASE = 0x00800000    # --com objects: object i at COM_BASE + i * 0x20000 (vtable +0x100, methods +0x10000)
SDK_INCLUDES = [os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Include'), os.path.join(toolpaths.PSDK, 'Include')]


def com_methods(iface):
    """[(method name, stdcall pop bytes incl. this)] of a COM interface's vtable, from the SDK headers
    (DECLARE_INTERFACE_ blocks list the IUnknown methods too, in vtable order)."""
    for d in SDK_INCLUDES:
        for p in sorted(glob.glob(os.path.join(d, '*.h'))):
            try:
                text = open(p, encoding='latin1').read()
            except OSError:
                continue
            m = re.search(r'DECLARE_INTERFACE_\(\s*%s\s*,' % re.escape(iface), text)
            if not m:
                continue
            body = text[m.end():]
            body = body[:body.index('};')]
            out = []
            for mm in re.finditer(r'STDMETHOD_?\(([^)]*)\)\s*\((THIS_?)([^)]*)\)', body):
                name = mm.group(1).split(',')[-1].strip()
                args = mm.group(3).strip()
                n = 0 if mm.group(2) == 'THIS' or not args else args.count(',') + 1
                out.append((name, 4 * (1 + n)))
            if out:
                return out
    raise SystemExit('emucheck: interface %s not found in %s' % (iface, SDK_INCLUDES))


def add_com(target, iface, index, opts):
    """A fake COM object of `iface` (methods named IFACE::Method, callee pops from the SDK header).
    target: a global NAME (its dword set to the object on both sides) or ret:CALLEE (the callee returns
    it).  Returns the object's address."""
    obj = COM_BASE + 0x20000 * index
    vt, meth = obj + 0x100, obj + 0x10000
    methods = com_methods(iface)
    OVERLAYS[obj] = struct.pack('<I', vt)
    OVERLAYS[vt] = b''.join(struct.pack('<I', meth + 16 * i) for i in range(len(methods)))
    for i, (name, pop) in enumerate(methods):
        EXTRA_IDENT[meth + 16 * i] = '%s::%s' % (iface, name)
        opts['pops'][meth + 16 * i] = pop
    if target.startswith('ret:'):
        RET_OF[target[4:]] = obj
    else:
        SETS.append((target, 0, obj, 4))
    return obj


_IMPORT_POP_CACHE = {}

# The Winsock imports (wsock32.dll / ws2_32.dll): the Platform SDK's import libraries have no decorated
# `_name@N` members for them (the DLLs export by ordinal), so neither the name nor sdk_import_pops() gives the
# pop count and the undecorated name would be taken for cdecl (pop 0: every socket call left esp 4*n bytes
# low, both sides then ran on with a shifted frame).  WSAAPI / PASCAL = __stdcall: pops from winsock2.h's /
# winsock.h's prototypes (P12's finding, 2026-11-24; Kernel.dll's WSOCK32 imports were affected too).
WINSOCK_POPS = {'accept': 12, 'bind': 12, 'closesocket': 4, 'connect': 12, 'gethostbyaddr': 12,
                'gethostbyname': 4, 'gethostname': 8, 'getpeername': 12, 'getprotobyname': 4,
                'getservbyname': 8, 'getsockname': 12, 'getsockopt': 20, 'htonl': 4, 'htons': 4,
                'inet_addr': 4, 'inet_ntoa': 4, 'ioctlsocket': 12, 'listen': 8, 'ntohl': 4, 'ntohs': 4,
                'recv': 16, 'recvfrom': 24, 'select': 20, 'send': 16, 'sendto': 24, 'setsockopt': 20,
                'shutdown': 8, 'socket': 12, 'WSAStartup': 8, 'WSACleanup': 0, 'WSAGetLastError': 0,
                'WSASetLastError': 4, 'WSAIoctl': 36, 'WSAAsyncSelect': 16, '__WSAFDIsSet': 8}


def import_pop(key):
    """Callee-pop bytes of an import 'dll!name', or None: a decorated stdcall C name (_Name@N), else our
    own build of that DLL (--dlls: DIR\\<dll> or DIR\\<image>\\<dll>, its export's first `ret n`)."""
    if key in _IMPORT_POP_CACHE:
        return _IMPORT_POP_CACHE[key]
    dll, _, name = key.partition('!')
    pop = None
    m = re.fullmatch(r'_?[A-Za-z_]\w*@(\d+)', name)
    sdk = sdk_import_pops()
    if m:
        pop = int(m.group(1))
    elif (dll.lower(), name) in sdk:
        pop = sdk[(dll.lower(), name)]
    elif dll.lower() in ('ws2_32.dll', 'wsock32.dll') and name in WINSOCK_POPS:
        pop = WINSOCK_POPS[name]
    elif name_info(name)[1] == 'cdecl':
        pop = 0
    else:
        for d in DLL_DIRS:
            cands = [os.path.join(d, dll)] + glob.glob(os.path.join(d, '*', dll))
            path = next((c for c in cands if os.path.isfile(c)), None)
            if not path:
                continue
            side = _IMPORT_POP_CACHE.setdefault(('side', path.lower()), None)
            if side is None:
                side = _IMPORT_POP_CACHE[('side', path.lower())] = Side('dep', path)
            exp = next((va for n, (o, va) in side.pe.exports.items() if n.lower() == name.lower()), None)
            if exp is not None:
                pop = side.callee_pop(exp)
                if pop is None and side.pe.is_code(exp):
                    pop = 0
            break
    _IMPORT_POP_CACHE[key] = pop
    return pop


_SDK_POPS = {}


def sdk_import_pops():
    """{(dll lower case, import name): stdcall pop bytes} from the decorated symbols (_Name@N) of the
    Platform SDK's, the toolkit's and the DirectX SDK's import libraries (an undecorated system import such
    as kernel32!GetTickCount gets its pop count from its import library's `__imp__GetTickCount@0`)."""
    if _SDK_POPS:
        return _SDK_POPS
    from arlib import import_name, members
    dirs = [os.path.join(toolpaths.PSDK, 'Lib'), os.path.join(toolpaths.VC71, 'lib'),
            os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Lib')]
    libs = [lib for d in dirs for lib in sorted(glob.glob(os.path.join(d, '*.lib')) + glob.glob(os.path.join(d, '*.Lib')))]
    # (the table from the disk cache when no library changed: every runner process needed ~0.5 s for it)
    sig = []
    for lib in libs:
        try:
            st = os.stat(lib)
            sig.append((lib, st.st_size, st.st_mtime_ns))
        except OSError:
            sig.append((lib, None, None))
    cached = _cache_load('sdk_import_pops', sig)
    if cached is not None:
        _SDK_POPS.update(cached)
        return _SDK_POPS
    for lib in libs:
        try:
            ms = members(lib)
        except (OSError, ValueError):
            continue
        for mb in ms:
            if not mb.is_short_import:
                continue
            try:
                dllname, sym, typ, nt, _ = mb.short_import()
            except Exception:
                continue
            mm = re.fullmatch(r'_[A-Za-z_]\w*@(\d+)', sym)
            if mm and typ == 0:
                _SDK_POPS.setdefault((dllname.lower(), import_name(sym, nt)), int(mm.group(1)))
    _SDK_POPS.setdefault(('', ''), 0)      # (cached even when no library was found)
    _cache_save('sdk_import_pops', sig, dict(_SDK_POPS))
    return _SDK_POPS


CACHE_DIR = os.environ.get('EMUCHECK_CACHE') or os.path.join(toolpaths.BUILD, 'emucheck_cache')


def _cache_load(name, sig):
    """A value _cache_save stored under `name` with the same signature `sig` (the inputs' paths, sizes and times),
    else None.  EMUCHECK_CACHE=0 turns the disk cache off."""
    if CACHE_DIR == '0':
        return None
    import pickle
    try:
        with open(os.path.join(CACHE_DIR, name + '.pickle'), 'rb') as f:
            s_, v = pickle.load(f)
    except Exception:
        return None
    return v if s_ == sig else None


def _cache_save(name, sig, value):
    if CACHE_DIR == '0':
        return
    import pickle
    try:
        os.makedirs(CACHE_DIR, exist_ok=True)
        tmp = os.path.join(CACHE_DIR, '%s.%d.tmp' % (name, os.getpid()))
        with open(tmp, 'wb') as f:
            pickle.dump((sig, value), f)
        os.replace(tmp, os.path.join(CACHE_DIR, name + '.pickle'))
    except OSError:
        pass


def _extent_of(side, va):
    """Bytes from va to the next name of `side` (at most 0x10000; 4 when it is the last)."""
    nx = side.pe.next_named(va)
    return min(nx - va, 0x10000) if nx is not None else 4


def pair_statics(orig, new, image):
    """Name the original's unnamed data that MATCH functions refer to by the name of ours at the same
    operand ('st_<orig va>' on both sides when ours is unnamed too): byte-identical functions have their
    relocated operands at the same offsets.  Returns the number of pairs."""
    pairs = {}
    count = {}
    for va_, ns_ in new.pe.names.items():
        for n_ in ns_:
            count[n_] = count.get(n_, 0) + 1
    for p, rep in check_dll.select_reports(image):
        for f in rep['functions']:
            if f.get('status') != 'MATCH' or not f.get('size'):
                continue
            ova = int(f['address'], 16)
            # (a name our map has more than once, such as the TU-local dynamic initialisers _$E2, is no
            # binding: SH3Controllers' Caustics _$E2 was compared with AimCannon's, p5 2026-11-21)
            nva = next((new.by_name[n] for n in [f.get('symbol')] + list(f.get('aliases') or [])
                        if n and n in new.by_name and count.get(n, 0) == 1), None)
            if nva is None:
                continue
            for off in range(f['size'] - 3):
                if ova + off in orig.pe.relocs and nva + off in new.pe.relocs:
                    a, b = orig.pe.u32(ova + off), new.pe.u32(nva + off)
                    if a is not None and b is not None and not orig.pe.is_code(a) and not new.pe.is_code(b):
                        pairs.setdefault(a, b)
    # p5 (2026-11-21, SH3Controllers Caustics::Action): never pair a static with an INTERIOR offset of another
    # symbol.  The original's 0x1001f290 (g_CausticsClass+0x1c, CausticsClass::m_pData) was paired with our
    # g_AimCannonClass, and a read of it then compared as a read of g_AimCannonClass+0.  An original address
    # inside the extent (our symbol's size: up to our next name) of a symbol whose start is known on the
    # original's side (an existing name of ours, or another pair to a named start of ours) is left to the
    # name + offset translation; an address of ours claimed by several original addresses is not paired.
    starts = {}
    for va, ns in orig.pe.names.items():
        for nm in ns:
            if nm in new.by_name and not new.pe.is_code(new.by_name[nm]) and not orig.pe.is_code(va):
                starts[va] = max(starts.get(va, 0), _extent_of(new, new.by_name[nm]))
    for a, b in pairs.items():
        if new.pe.names.get(b):
            starts[a] = max(starts.get(a, 0), _extent_of(new, b))
    sk = sorted(starts)
    claims = {}
    for a, b in pairs.items():
        claims.setdefault(b, set()).add(a)
    n = 0
    for a, b in sorted(pairs.items()):
        if a in orig.pe.names:
            continue
        i = bisect.bisect_left(sk, a) - 1
        if i >= 0 and a < sk[i] + starts[sk[i]]:
            continue                # interior of a known symbol: name + offset
        if len(claims[b]) > 1:
            continue                # ambiguous
        names = new.pe.names.get(b)
        name = sorted(names)[0] if names else 'st_%08x' % a
        if not names:
            new.pe.add_name(b, name)
            new.by_name.setdefault(name, b)
        orig.pe.add_name(a, name)
        orig.by_name.setdefault(name, a)
        n += 1
    return n


# --------------------------------------------------------------------------- decorated names
def bare_name(n):
    """The symbol of a call-trace identity: 'imp:DLL!NAME' -> NAME, '__imp_NAME' -> NAME, '~NAME' (signature
    guess) -> NAME."""
    if n.startswith('~'):
        n = n[1:]
    if n.startswith('imp:'):
        n = n.partition('!')[2]
    if n.startswith('__imp_'):
        n = n[6:]
    return n


def norm_callee(n):
    """A callee name as the call trace spells it: the DLL part of 'imp:DLL!NAME' in lower case (the IAT's
    spelling), so --ret-of / --code imp:Kernel.dll!X match."""
    if n.startswith('imp:') and '!' in n:
        dll, _, rest = n[4:].partition('!')
        return 'imp:%s!%s' % (dll.lower(), rest)
    return n


_KINDS_MEMO = {}


def callee_kinds(names):
    """callee_kinds_of(names), memoized by the names (a pure function of them: every stub of a run asks for it)."""
    k = tuple(names)
    r = _KINDS_MEMO.get(k)
    if r is None:
        r = _KINDS_MEMO[k] = callee_kinds_of(names)
    return r


def callee_kinds_of(names):
    """(convention, return kind) of a callee from its call-trace names.  Decorated names first (the part
    after 'imp:DLL!' for an import: p4, 2026-11-21, before that every import counted as an undecorated cdecl
    name, so a float-returning import's stub pushed no st0 and a thiscall import's ecx was not compared);
    undecorated CRT functions returning double (atof, sqrt ...) return 'float'."""
    dec = [bare_name(n) for n in names if bare_name(n).startswith(('?', '@')) or
           re.fullmatch(r'_\w+@\d+', bare_name(n))]
    kinds = [name_info(n) for n in dec] + [name_info(bare_name(n)) for n in names if bare_name(n) not in dec]
    conv = next((c for k, c in kinds if c), None)
    rkind = next((k for k, c in kinds if k), None)
    if rkind is None and not dec and crt_float(names):
        rkind = 'float'
    return conv, rkind


def name_info(name):
    """(return kind, convention) from an MSVC decorated name: kind void|int|bool|short|int64|float|ptr|
    struct|None, convention cdecl|stdcall|fastcall|thiscall|None."""
    if not name or not name.startswith('?'):
        if name and name.startswith('@'):
            return None, 'fastcall'
        if name and re.match(r'_\w+@\d+$', name):
            return None, 'stdcall'
        return None, 'cdecl' if name else None
    m = re.search(r'@@([A-Z])', name)
    if not m:
        return None, None
    i = m.end(1)
    acc = m.group(1)
    if acc in 'YCDKLST':            # global or static member: convention, return
        conv_c = name[i:i + 1]
        i += 1
    elif acc in 'ABEFIJMNQRUV':     # member: this-cv, convention, return
        conv_c = name[i + 1:i + 2]
        i += 2
    else:
        return None, None
    conv = {'A': 'cdecl', 'E': 'thiscall', 'G': 'stdcall', 'I': 'fastcall'}.get(conv_c)
    r = name[i:]
    if name.startswith(('??0', '??1')) or r.startswith('@'):
        return 'void', conv
    kinds = [('_N', 'bool'), ('_J', 'int64'), ('_K', 'int64'), ('X', 'void'), ('M', 'float'), ('N', 'float'),
             ('O', 'float'), ('H', 'int'), ('I', 'int'), ('J', 'int'), ('K', 'int'), ('W4', 'int'), ('C', 'bool'),
             ('D', 'bool'), ('E', 'bool'), ('F', 'short'), ('G', 'short'), ('P', 'ptr'), ('Q', 'ptr'),
             ('?A', 'struct'), ('V', 'struct'), ('U', 'struct')]
    for code, kind in kinds:
        if r.startswith(code):
            return kind, conv
    return None, conv


TOOLCHAIN_LIBS = {'libcmt', 'libc', 'libcmtd', 'msvcrt', 'libcpmt', 'libcp', 'msvcprt', 'oldnames', 'uuid',
                  'd3dx9', 'd3dx9d', 'dxguid', 'libcimt', 'libci', 'msvcirt', 'atls', 'atl', 'strmbase'}


# --------------------------------------------------------------------------- one side (an image)
_PE_FIELDS = ('path', 'base', 'sections', 'exports', 'imports', 'iat', 'relocs', 'names', '_sorted')


def load_pe(path):
    """check_dll.PE(path), its parsed tables from the disk cache when the same file (by content) was parsed before
    (pefile took ~0.15 s an image in every runner process).  The cached object has no pefile object (.pe None):
    emucheck uses the tables only."""
    import hashlib
    import inspect
    raw = open(path, 'rb').read()
    key = hashlib.sha1(raw).hexdigest()
    sig = (os.path.basename(path).lower(), hashlib.sha1(inspect.getsource(check_dll.PE.__init__).encode()).hexdigest())
    v = _cache_load('pe_' + key, sig)
    if v is not None:
        pe = check_dll.PE.__new__(check_dll.PE)
        for k, x in zip(_PE_FIELDS, v):
            setattr(pe, k, x)
        pe.path = path
        pe.raw = raw
        pe.pe = None
        return pe
    pe = check_dll.PE(path)
    if pe.raw == raw:
        _cache_save('pe_' + key, sig, tuple(getattr(pe, k) for k in _PE_FIELDS))
    return pe


class Side:
    def __init__(self, label, path, map_path=None, image=None, mapnames=None):
        self.label = label
        self.pe = load_pe(path)
        if map_path:
            for va, n in check_dll.read_map(map_path):
                self.pe.add_name(va, n)
        if image:
            if not check_dll.name_original(self.pe, image):     # a clone without re/progress
                check_dll.original_names(self.pe, image)
            for va, n in known_symbols(image):
                self.pe.add_name(va, n)
        self.by_name = {}
        for va, names in self.pe.names.items():
            for n in names:
                self.by_name.setdefault(n, va)
        self.code_starts = sorted(va for va in self.pe.names if self.pe.is_code(va))
        self.lo = min(s[1] for s in self.pe.sections) & ~(PAGE - 1)
        self.lo = min(self.lo, self.pe.base)
        self.hi = (max(s[1] + s[2] for s in self.pe.sections) + PAGE - 1) & ~(PAGE - 1)
        self._pop = {}
        self._ident = {}
        self.sig_names = None             # set by the runner for the original (signature fallback)
        self.lib_peer = None              # (new side, its library-member names): set by the runner
        self.lib_names = set()            # names a map attributes to a library member (LIB:obj)
        if map_path:
            for line in open(map_path, encoding='latin1'):
                m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s+(?:f\s+)?(?:i\s+)?(\S+:\S+)\s*$',
                             line, re.I)
                # only the toolchain's / SDKs' own libraries (identical objects in both builds), not the
                # game's own .lib-linked code (which may differ legitimately)
                if m and m.group(2).split(':')[0].lower() in TOOLCHAIN_LIBS:
                    self.lib_names.add(m.group(1))
        # the IAT is not bound (no loader): every slot gets a fake target that names its import
        self.imp_at = {imp_target(n): 'imp:' + n for n in self.pe.iat.values()}

    def extent(self, va):
        i = bisect.bisect_right(self.code_starts, va)
        nxt = self.code_starts[i] if i < len(self.code_starts) else va + 0x10000
        return min(nxt, va + 0x10000)

    def in_image(self, va):
        return self.lo <= va < self.hi

    def identity(self, va):
        if va in self._ident:
            return self._ident[va]
        if va in self.imp_at:
            self._ident[va] = frozenset([self.imp_at[va]])
            return self._ident[va]
        ids = set(self.pe.identity(va)) if self.in_image(va) else set()
        if ids and self.lib_peer is not None:
            # A name the reports INFERRED for one of the original's statically linked library helpers (CRT
            # __alldiv / __aulldiv, ...) is only taken when its code equals our library copy of that name:
            # library code is the same object on both sides, so a byte difference means the inferred name is
            # wrong (callcheck 2026-11-24: SimData MinutesBetweenDates called __aulldiv where the original
            # calls __alldiv; both sides resolved to "__aulldiv" and the run passed falsely).
            peer, lib_names = self.lib_peer
            for n in [n for n in ids if n in lib_names]:
                pva = peer.by_name.get(n)
                if pva is None or self.signature(va, 32) != peer.signature(pva, 32):
                    ids.discard(n)
            if not ids:
                ids = {'code:0x%08x' % va}
        if not ids and self.in_image(va) and self.sig_names is not None:
            ids = set(self.sig_names(self, va))
        ids = {ALIASES.get(n, n) for n in ids}
        if not ids and va in EXTRA_IDENT:         # a fake COM method (--com)
            ids = {EXTRA_IDENT[va]}
        if not ids:
            ids = {'%s:0x%08x' % ('code' if self.in_image(va) else 'indirect', va)}
            if not self.in_image(va):
                ids = {'indirect:0x%08x' % va}      # same address on both sides (generated memory)
        self._ident[va] = frozenset(ids)
        return self._ident[va]

    def signature(self, va, n=16):
        """First n bytes of the function at va with relocated dwords and rel32 call/jmp operands masked."""
        b = bytearray(self.pe.read(va, n) or b'')
        for off in range(len(b)):
            if va + off in self.pe.relocs:
                b[off:off + 4] = b'\0\0\0\0'[:len(b) - off]
        return bytes(b)

    def callee_pop(self, va):
        """Bytes a callee pops (its first `ret n`), or None if not found: the scan stops at int3 padding and at the
        function's end, an unconditional jmp that no earlier branch jumps past (a tail jump whose next function
        follows without padding: that function's ret is not this one's)."""
        if va in self._pop:
            return self._pop[va]
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        code = self.pe.read(va, 0x4000) or b''
        pop = None
        reach = va                      # the furthest branch target seen so far
        for ins in md.disasm(code, va):
            if ins.mnemonic == 'ret':
                pop = int(ins.op_str, 0) if ins.op_str else 0
                break
            if ins.mnemonic == 'int3':
                break
            if ins.mnemonic.startswith('j') or ins.mnemonic.startswith('loop'):
                try:
                    reach = max(reach, int(ins.op_str, 0))
                except ValueError:
                    pass
                if ins.mnemonic == 'jmp' and ins.address + ins.size > reach:
                    break
        self._pop[va] = pop
        return pop

    def site_argc(self, target):
        """Argument dwords of the callee at `target` (an image address, or an import's fake target) by the
        cleanups after the image's other calls to it (`call rel32` / `call [IAT slot]` followed by `add esp,
        n` / `pop ecx`): the most frequent `add esp` count (ties: the smaller), else the `pop ecx` one; None
        when no call site cleans up right after the call."""
        sites = self.__dict__.get('_sites')
        if sites is None:
            sites = self._sites = {}
            for _n, va, vsize, ch, rawp, rawn in self.pe.sections:
                if not ch & 0x20000000:         # IMAGE_SCN_MEM_EXECUTE
                    continue
                code = self.pe.raw[rawp:rawp + min(vsize, rawn)]
                for m in re.finditer(b'\xe8|\xff\x15', code):
                    i = m.start()
                    if code[i] == 0xe8:
                        if i + 9 > len(code):
                            continue
                        tgt = (va + i + 5 + struct.unpack_from('<i', code, i + 1)[0]) & 0xffffffff
                        end = i + 5
                    else:
                        if i + 10 > len(code):
                            continue
                        slot = struct.unpack_from('<I', code, i + 2)[0]
                        if slot not in self.pe.iat:
                            continue
                        tgt = imp_target(self.pe.iat[slot])
                        end = i + 6
                    n, ok = cleanup_count(code[end:end + 6])
                    if ok:
                        d = sites.setdefault(tgt, ({}, {}))[0 if code[end] != 0x59 else 1]
                        d[n] = d.get(n, 0) + 1
        found = sites.get(target)
        if not found:
            return None
        d = found[0] or found[1]
        return min(d, key=lambda n: (-d[n], n))

    def stack_args_read(self, va):
        """(dwords, complete) of the stack argument slots the image function at va reads (the highest
        [esp + d] / [ebp + d] slot above its return address, + 1; lea of a slot counts), by a linear scan
        that tracks the stack depth (push / pop / sub / add esp, mov ebp, esp, callee pops of direct and IAT
        calls; forward branch targets inherit the depth at the branch).  complete is False when the scan met
        an instruction whose effect on esp it cannot tell (an indirect call, mov esp ...): the count is then
        only a lower bound.  An LTCG-static callee with register arguments reads no stack slot (its decorated
        name over-counts: ComposeTransform's out-of-line copy takes eax / ecx / edx)."""
        cache = self.__dict__.setdefault('_argreads', {})
        if va in cache:
            return cache[va]
        import capstone
        from capstone import x86 as CX
        md = self.__dict__.get('_mdd')
        if md is None:
            md = self._mdd = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            md.detail = True
        end = min(self.extent(va), va + 0x4000)
        code = self.pe.read(va, end - va) or b''
        off, ebp_off = 0, None
        targets = {}
        top, complete = 0, True
        for ins in md.disasm(code, va):
            if ins.address in targets:
                off, ebp_off = targets[ins.address]
            elif off is None:
                continue                        # unreachable by fall-through, no known branch here
            m, ops = ins.mnemonic, ins.operands
            for op in ops:
                if op.type == CX.X86_OP_MEM and op.mem.index == 0:
                    d = op.mem.disp
                    slot = None
                    if op.mem.base == CX.X86_REG_ESP:
                        slot = d - off
                    elif op.mem.base == CX.X86_REG_EBP and ebp_off is not None:
                        slot = d - ebp_off
                    if slot is not None and slot >= 4:
                        top = max(top, (slot - 4) // 4 + 1)
            reg0 = ops[0].reg if ops and ops[0].type == CX.X86_OP_REG else None
            imm1 = ops[1].imm if len(ops) > 1 and ops[1].type == CX.X86_OP_IMM else None
            if m == 'push':
                off += 4
            elif m == 'pop':
                off -= 4
                if reg0 == CX.X86_REG_EBP:
                    ebp_off = None
            elif reg0 == CX.X86_REG_ESP and m in ('sub', 'add') and imm1 is not None:
                off += imm1 if m == 'sub' else -imm1
            elif reg0 == CX.X86_REG_ESP and m == 'mov' and len(ops) > 1 and ops[1].type == CX.X86_OP_REG \
                    and ops[1].reg == CX.X86_REG_EBP and ebp_off is not None:
                off = ebp_off
            elif reg0 == CX.X86_REG_ESP and m not in ('cmp', 'test'):
                complete = False
                break
            elif reg0 == CX.X86_REG_EBP and m == 'mov' and len(ops) > 1 and ops[1].type == CX.X86_OP_REG \
                    and ops[1].reg == CX.X86_REG_ESP:
                ebp_off = off
            elif reg0 == CX.X86_REG_EBP and m not in ('cmp', 'test', 'push'):
                ebp_off = None
            elif m == 'call':
                pop = None
                if ops and ops[0].type == CX.X86_OP_IMM:
                    tgt = ops[0].imm & 0xffffffff
                    pop = self.callee_pop(tgt) if self.in_image(tgt) else None
                    if pop is not None and pop == 0 and self.pe.read(tgt, 2) == b'\xff\x25':
                        pop = None              # an import thunk: the import's pop below
                        tgt_slot = struct.unpack('<I', self.pe.read(tgt + 2, 4))[0]
                        pop = self._iat_pop(tgt_slot)
                elif ops and ops[0].type == CX.X86_OP_MEM and ops[0].mem.base == 0 and ops[0].mem.index == 0:
                    pop = self._iat_pop(ops[0].mem.disp & 0xffffffff)
                if pop is None:
                    complete = False
                    break
                off -= pop
            elif m in ('ret', 'jmp'):
                if m == 'jmp' and ops and ops[0].type == CX.X86_OP_IMM:
                    targets.setdefault(ops[0].imm & 0xffffffff, (off, ebp_off))
                if m == 'jmp' and ops and ops[0].type == CX.X86_OP_MEM and ops[0].mem.index:
                    continue                    # a switch: its cases follow at the same depth
                off = None
                continue
            elif m.startswith('j') or m.startswith('loop'):
                if ops and ops[0].type == CX.X86_OP_IMM:
                    targets.setdefault(ops[0].imm & 0xffffffff, (off, ebp_off))
            elif m == 'int3':
                break
        cache[va] = (top, complete)
        return cache[va]

    def exported(self, va):
        ex = self.__dict__.get('_exported')
        if ex is None:
            ex = self._exported = {v for _o, v in self.pe.exports.values()}
        return va in ex

    def _iat_pop(self, slot):
        """Callee-pop bytes of the import in IAT slot `slot` (0 for msvcr71 / cdecl), None if unknown."""
        name = self.pe.iat.get(slot)
        if name is None:
            return None
        if name.lower().startswith('msvcr'):
            return 0
        if name in IMPORT_POP:
            return IMPORT_POP[name]
        return import_pop(name)


def known_symbols(image):
    """[(va, name)] of the build.json "known_symbols" of every project of `image`."""
    out = []
    for p in glob.glob(os.path.join(toolpaths.SRC, '**', 'build.json'), recursive=True):
        try:
            cfg = json.load(open(p))
        except ValueError:
            continue
        if cfg.get('image') == image:
            for n, a in (cfg.get('known_symbols') or {}).items():
                out.append((int(a, 16), n))
    return out


# --------------------------------------------------------------------------- inputs
def pval(rng):
    hi = rng.choice((0x3e, 0x3f, 0x40, 0xbe, 0xbf, 0xc0))
    return (hi << 24) | (rng.getrandbits(24) & ~3)


def gen_value(rng, spec):
    kind, _, rest = spec.partition(':')
    if kind == 'p':
        return pval(rng)
    if kind == 'f':
        lo, hi = (float(x) for x in rest.split(':')) if rest else (-8.0, 8.0)
        return struct.unpack('<I', struct.pack('<f', rng.uniform(lo, hi)))[0]
    if kind == 'i':
        lo, hi = (int(x, 0) for x in rest.split(':')) if rest else (0, 15)
        return rng.randint(lo, hi) & 0xffffffff
    if kind == 'x':
        return rng.getrandbits(32)
    if kind == 'z':
        return 0
    if kind == 'k':
        return int(rest, 0) & 0xffffffff
    raise ValueError('bad value class %r' % spec)


_PVAL_HI = tuple(h << 24 for h in (0x3e, 0x3f, 0x40, 0xbe, 0xbf, 0xc0))
_PAGE_CACHE = {}        # (seed, case, page, fill) -> the generated bytes before the overlays
_PAGE_CACHE_MAX = 8192  # (32 MB)


def _page_bytes(seed, case, page, fill):
    """The generated bytes of a page (without OVERLAYS): per dword rng.random() < 0.85 (or fill 'floats') a p-value
    (pval: rng.choice of the high byte, rng.getrandbits(24) & ~3), < 0.95 rng.randint(0, 15), else 0.  The same random
    calls as before, made through the Random's own methods (choice(seq) is seq[_randbelow(len(seq))], randint(0, 15)
    is _randbelow(16)): about twice as fast, the bytes identical (speed-up 2026-12-16)."""
    key = (seed, case, page, fill)
    b = _PAGE_CACHE.get(key)
    if b is not None:
        return b
    rng = random.Random((seed * 1000003 + case) * 0x100000 + (page >> 12))
    rnd, below, bits = rng.random, rng._randbelow, rng.getrandbits
    hi = _PVAL_HI
    vals = [0] * (PAGE // 4)
    floats = fill == 'floats'
    for i in range(PAGE // 4):
        r = rnd()
        if floats or r < 0.85:
            vals[i] = hi[below(6)] | (bits(24) & 0xfffffc)
        elif r < 0.95:
            vals[i] = below(16)
    b = struct.pack('<%dI' % (PAGE // 4), *vals)
    if len(_PAGE_CACHE) >= _PAGE_CACHE_MAX:
        _PAGE_CACHE.clear()
    _PAGE_CACHE[key] = b
    return b


def page_content(seed, case, page, fill):
    """The deterministic content of a page of generated memory (both sides map the same bytes; cached, as the two
    sides, the retries and a case's other runs map the same pages), with the OVERLAYS (--mem, --com) on top."""
    b = _page_bytes(seed, case, page, fill)
    hits = [(a, v) for a, v in OVERLAYS.items() if a < page + PAGE and a + len(v) > page]
    if not hits:
        return b
    out = bytearray(b)
    for a, v in hits:                       # (in OVERLAYS' order: a later overlay over an earlier one)
        lo, hi = max(a, page), min(a + len(v), page + PAGE)
        out[lo - page:hi - page] = v[lo - a:hi - a]
    return bytes(out)


def make_inputs(seed, case, args_spec, ecx_spec):
    rng = random.Random(seed * 7919 + case)
    regs = {r: pval(rng) for r in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')}
    if ecx_spec:
        regs['ecx'] = gen_value(rng, ecx_spec)
    specs = [s.strip() for s in args_spec.split(',')] if args_spec else []
    args = [gen_value(rng, specs[i] if i < len(specs) and specs[i] else 'p') for i in range(NARGS)]
    return regs, args


# --------------------------------------------------------------------------- emulation of one side
REGS = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')


def _x87_value(t):
    mant, ex = t
    sign = -1.0 if ex & 0x8000 else 1.0
    e = ex & 0x7fff
    if e == 0x7fff:
        return float('nan') if mant & ((1 << 63) - 1) else sign * float('inf')
    if mant == 0:
        return 0.0 * sign
    return sign * math.ldexp(mant, e - 16383 - 63)


# EMUCHECK_TRACE=DIR (a test tool, off by default): every emulate() result (a digest of all of it: outcome,
# registers, x87, writes, calls with their arguments, reads, read pcs, x87 values) and every compare() verdict (the
# difference texts) appended as JSON lines to DIR\<pid>.jsonl, so that two runs of a runner can be compared input by
# input (src/tests/emu_equiv.py: the equivalence check of the emulator speed-ups).
TRACE = os.environ.get('EMUCHECK_TRACE')
_TRACE_FILE = []


def _canon(x):
    """A deterministic, order-independent text form of a result value (dicts and sets sorted)."""
    if isinstance(x, dict):
        return '{%s}' % ','.join(sorted('%s:%s' % (_canon(k), _canon(v)) for k, v in x.items()))
    if isinstance(x, (set, frozenset)):
        return '<%s>' % ','.join(sorted(_canon(v) for v in x))
    if isinstance(x, (list, tuple)):
        return '[%s]' % ','.join(_canon(v) for v in x)
    if isinstance(x, (bytes, bytearray)):
        return 'b' + bytes(x).hex()
    return repr(x)


def trace(rec):
    if not TRACE:
        return
    if not _TRACE_FILE:
        os.makedirs(TRACE, exist_ok=True)
        _TRACE_FILE.append(open(os.path.join(TRACE, '%d.jsonl' % os.getpid()), 'a', newline='\n'))
    _TRACE_FILE[0].write(json.dumps(rec, sort_keys=True) + '\n')
    _TRACE_FILE[0].flush()


def _digest(x):
    import hashlib
    return hashlib.sha1(_canon(x).encode()).hexdigest()


def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
    res = _emulate_retry(side, fn_va, fn_end, regs, args, seed, case, opts)
    if TRACE:
        trace({'k': 'emu', 'side': side.label, 'fn': fn_va, 'end': fn_end, 'case': case, 'seed': seed,
               'fpcw': opts.get('fpcw'), 'max': opts.get('max_insns'), 'in': _digest((regs, args)),
               'out': res['outcome'], 'nw': len(res['writes']), 'nc': len(res['calls']), 'nr': len(res['reads']),
               'd': _digest({k: v for k, v in res.items()})})
        if os.environ.get('EMUCHECK_TRACE_FULL') == '1':      # (the whole result as text: for a digest that differs)
            trace({'k': 'full', 'side': side.label, 'fn': fn_va, 'case': case, 'res': _canon(res)})
    return res


def _emulate_retry(side, fn_va, fn_end, regs, args, seed, case, opts):
    """One run of the function (_emulate); when its stack went astray (the stack check) and the call-site pops
    were not in use, once more with them (site_indirect_pop after the harness's own INDIRECT_POP rule): the
    virtual calls of fake objects then pop what their call sites pushed.  The second run's result stands (its
    'site_pops' True); astray again, it is reported as astray."""
    global INDIRECT_POP
    res = _emulate(side, fn_va, fn_end, dict(regs), list(args), seed, case, opts)
    if 'stack astray' not in str(res['outcome']):
        return res
    _note_astray(side, fn_va)
    if not SITE_POPS_RETRY or INDIRECT_POP is site_indirect_pop:
        return res
    old = INDIRECT_POP

    def chained(side_, ret_addr):
        p_ = old(side_, ret_addr) if old is not None else None
        return p_ if p_ is not None else site_indirect_pop(side_, ret_addr)
    INDIRECT_POP = chained
    try:
        res = _emulate(side, fn_va, fn_end, dict(regs), list(args), seed, case, opts)
    finally:
        INDIRECT_POP = old
    res['site_pops'] = True
    if 'stack astray' not in str(res['outcome']):
        ASTRAY['fixed'] += 1
    return res


ASTRAY = {'inputs': 0, 'fixed': 0, 'functions': set()}


def _note_astray(side, fn_va):
    if not ASTRAY['inputs']:
        import atexit
        atexit.register(_report_astray)
    ASTRAY['inputs'] += 1
    ASTRAY['functions'].add((side.label, fn_va))


def _report_astray():
    sys.stdout.write('emucheck stack check: %d emulated runs went astray (%d functions); %d of them compared after '
                     'a second run with the call-site pops, %d stay astray (reported as differences)\n' % (
                         ASTRAY['inputs'], len(ASTRAY['functions']), ASTRAY['fixed'],
                         ASTRAY['inputs'] - ASTRAY['fixed']))
    sys.stdout.write('  at: %s\n' % ', '.join('%s 0x%08x' % f for f in sorted(ASTRAY['functions'])))
    sys.stdout.flush()


def _emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
    CURRENT_FN[side.label] = fn_va
    import unicorn as U
    from unicorn import x86_const as X
    R = {n: getattr(X, 'UC_X86_REG_' + n.upper()) for n in REGS}
    uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
    img = side.image_bytes
    uc.mem_map(side.lo, side.hi - side.lo)
    uc.mem_write(side.lo, img)
    for lo, hi in MAPPED:
        uc.mem_map(lo, hi - lo)
    for name, data in IMP_DATA.items():      # an imported variable's contents (its fake import target)
        uc.mem_write(imp_target(name), data)
    uc.mem_write(RET_ADDR, b'\xf4' * PAGE)
    intr_at = {}
    off = 0
    for name, code in INTRINSICS.items():
        intr_at[name] = INTR_BASE + off
        uc.mem_write(INTR_BASE + off, code)
        off += (len(code) + 15) & ~15
    state = {'writes': {}, 'calls': [], 'seq': 0, 'error': None, 'reads': {}}
    intr_norm = {norm_callee(k): k for k in INTRINSICS}       # (the DLL part of imp: names case-insensitive)
    ret_norm = {norm_callee(k): v for k, v in RET_OF.items()}

    def on_unmapped(uc_, access, addr, size, value, data):
        for page in {addr & ~(PAGE - 1), (addr + max(size, 1) - 1) & ~(PAGE - 1)}:
            if any(lo <= page < hi for lo, hi in MAPPED) or side.lo <= page < side.hi:
                continue
            if MAX_PAGES is not None:
                state['pages'] = state.get('pages', 0) + 1
                if state['pages'] > MAX_PAGES:
                    state['error'] = 'limit: more than %d pages of generated memory' % MAX_PAGES
                    uc_.emu_stop()
                    return False
            if NULL_FAULT and page < 0x10000 and access != U.UC_MEM_FETCH_UNMAPPED:
                return False                # (a call to a small generated pointer is still stubbed)
            try:
                uc_.mem_map(page, PAGE)
            except U.UcError:
                continue
            uc_.mem_write(page, page_content(seed, case, page, opts['fill']))
        return True

    def on_write(uc_, access, addr, size, value, data):
        if STACK_LO <= addr < STACK_HI:
            return
        if MAX_ACCESSES is not None:
            state['accesses'] = state.get('accesses', 0) + 1
            if state['accesses'] > MAX_ACCESSES:
                state['error'] = 'limit: more than %d memory accesses' % MAX_ACCESSES
                uc_.emu_stop()
        v = value & ((1 << (8 * size)) - 1) if size <= 8 else value
        for i in range(min(size, 8)):
            state['writes'][addr + i] = (v >> (8 * i)) & 0xff
        if len(state['writes']) > MAX_WRITES:
            state['error'] = 'limit: more than %d bytes written' % MAX_WRITES
            uc_.emu_stop()

    def stub_for(callee_va, ident, ret_addr):
        """Address of the generated stub for one generic call; records the call."""
        esp = uc.reg_read(R['esp'])
        names = sorted(ident)
        conv, rkind = callee_kinds(names)
        imp = next((n for n in names if n.startswith('imp:')), None)
        if imp:
            key = imp[4:]
            if key.startswith('msvcr'):
                pop, known = 0, False
            elif key in IMPORT_POP:
                pop, known = IMPORT_POP[key], True
            elif import_pop(key) is not None:      # decorated stdcall name / our build of the DLL (--dlls)
                pop = import_pop(key)
                dll_, _, iname = key.partition('!')
                # (a pop of 0 is a callee-pop fact only for a stdcall / thiscall name or an SDK import)
                known = pop > 0 or name_info(iname)[1] in _CALLEE_POP_CONV or \
                    re.fullmatch(r'_?[A-Za-z_]\w*@\d+', iname) is not None or \
                    (dll_.lower(), iname) in sdk_import_pops()
            else:
                state['error'] = 'unsupported import %s' % key
                uc.emu_stop()
                return None
        elif side.in_image(callee_va):
            pop = side.callee_pop(callee_va)
            known = pop is not None and (pop > 0 or conv in _CALLEE_POP_CONV)
            pop = pop or 0
        else:
            pop = opts['pops'].get(callee_va, 0)
            known = callee_va in opts['pops']
            if not known and ret_addr == RET_ADDR and side.callee_pop(fn_va) is not None:
                # (a tail jump of the function itself (jmp [edx + 0x64] after its epilogue): the callee returns
                #  to our caller in its place, with the function's own pop)
                pop, known = side.callee_pop(fn_va), True
            if not known and INDIRECT_POP is not None:      # a harness's call-site rule (None: 0 assumed)
                p_ = INDIRECT_POP(side, ret_addr)
                if p_ is not None:
                    pop, known = p_, True
        nargs, counted, src = arg_count(side, uc, callee_va, names, conv, pop, known, ret_addr, opts)
        a = list(struct.unpack('<%dI' % nargs, uc.mem_read(esp + 4, 4 * nargs))) if nargs > 0 else []
        rec = {'callee': ident, 'args': a, 'counted': counted, 'argsrc': src}
        ARGSTATS[src] = ARGSTATS.get(src, 0) + 1
        if not counted and ARGC:        # args unknown: the dwords above the return address (compare())
            rec['stack'] = list(struct.unpack('<%dI' % NARGS, uc.mem_read(esp + 4, 4 * NARGS)))
            un = ARGSTATS.setdefault('unknown_names', {})
            un[names[0]] = un.get(names[0], 0) + 1
        if conv in ('thiscall', 'fastcall'):
            rec['ecx'] = uc.reg_read(R['ecx'])
        if conv == 'fastcall':
            rec['edx'] = uc.reg_read(R['edx'])
        if DEREF:       # --deref N: the first N bytes of every stack object passed by pointer
            rec['deref'] = {}
            for j, v in enumerate(rec.get('stack') or a):       # (args unknown: the stack window)
                if STACK_LO <= v < STACK_HI - DEREF:
                    rec['deref'][j] = bytes(uc.mem_read(v, DEREF))
        rec['site'] = ret_addr
        state['calls'].append(rec)
        seq = state['seq']
        state['seq'] += 1
        if STUB_SEED_BY_SITE:       # (a stub's result from its call site and that site's own call count)
            sites = state.setdefault('site_seq', {})
            n_ = sites.get(ret_addr, 0)
            sites[ret_addr] = n_ + 1
            seq = (ret_addr * 0x10001 + n_) & 0x7fffffff
        rng = random.Random(seed * 31337 + case * 7 + seq)
        eax, edx = pval(rng), pval(rng)
        scripted = next((ret_norm[n] for n in names if n in ret_norm), None)
        if scripted is None and STAB_OFF and any(STAB_CALLS.search(n) for n in names):
            scripted = 0        # --stab-off: a switch helper / community-patch hook (cp::hooks::*) returns 0 (off)
        if scripted is not None:        # --ret-of NAME=V / --com ret:NAME=IFACE
            eax = scripted
        code = bytearray(b'\xb8' + struct.pack('<I', eax) + b'\xba' + struct.pack('<I', edx))
        if rkind == 'float':
            dptr = STUB_DATA + 8 * (seq % 0x8000)
            uc.mem_write(dptr, struct.pack('<d', rng.uniform(-8, 8)))
            code += b'\xdd\x05' + struct.pack('<I', dptr)
        code += (b'\xc2' + struct.pack('<H', pop)) if pop else b'\xc3'
        at = STUB_BASE + 32 * (seq % 0x3000)
        uc.mem_write(at, bytes(code))
        return at

    def on_code(uc_, addr, size, data):
        if not side.lo <= addr < side.hi and any(lo <= addr < hi for lo, hi in FIXED):
            return
        if fn_va <= addr < fn_end:
            return
        if FOLLOW_RANGES and any(lo <= addr < hi for lo, hi in FOLLOW_RANGES.get(side.label, ())):
            return      # --follow: a callee executed for real (each side its own copy)
        if state['seq'] > 20000:
            state['error'] = 'limit: calls'
            uc_.emu_stop()
            return
        ident = side.identity(addr)
        ret_addr = struct.unpack('<I', uc_.mem_read(uc_.reg_read(R['esp']), 4))[0]
        intr = next((intr_norm[n] for n in ident if n in intr_norm), None)
        if intr:
            if intr not in SILENT:
                state['calls'].append({'callee': frozenset([intr]), 'args': [], 'counted': True})
            uc_.reg_write(X.UC_X86_REG_EIP, intr_at[intr])
            return
        at = stub_for(addr, ident, ret_addr)
        if at is not None:
            uc_.reg_write(X.UC_X86_REG_EIP, at)

    uc.hook_add(U.UC_HOOK_MEM_READ_UNMAPPED | U.UC_HOOK_MEM_WRITE_UNMAPPED | U.UC_HOOK_MEM_FETCH_UNMAPPED,
                on_unmapped)
    # (outside the stack only: on_write ignores the stack's writes, and every push no longer calls into Python)
    fast_hook(uc, U.UC_HOOK_MEM_WRITE, on_write, 0, STACK_LO - 1)
    fast_hook(uc, U.UC_HOOK_MEM_WRITE, on_write, STACK_HI, 0xffffffff)
    if READS:
        install_read_hooks(uc, state)
    if FPX:             # --fpx / EMUCHECK_FPX=1: the x87 value multiset
        install_fpx_hooks(uc, side, [(fn_va, fn_end)] + list(FOLLOW_RANGES.get(side.label, ())), state,
                          map_page=lambda uc_, a, n: on_unmapped(uc_, U.UC_MEM_READ_UNMAPPED, a, n, 0, None))
    # only code outside the function is intercepted (no Python callback per instruction inside it), nor in the
    # fixed regions (stubs, intrinsics, the return page) and the followed callees, where on_code returns at once
    for lo_, hi_ in code_hook_ranges(side, fn_va, fn_end):
        fast_hook(uc, U.UC_HOOK_CODE, on_code, lo_, hi_)
    esp = STACK_TOP
    frame = struct.pack('<I', RET_ADDR) + b''.join(struct.pack('<I', a) for a in args)
    uc.mem_write(esp, frame)
    for n, v in regs.items():
        uc.reg_write(R[n], v)
    uc.reg_write(R['esp'], esp)
    uc.reg_write(X.UC_X86_REG_FPCW, opts['fpcw'])
    uc.reg_write(X.UC_X86_REG_FPTAG, 0xffff)
    outcome = 'return'
    try:
        uc.emu_start(fn_va, RET_ADDR, count=opts['max_insns'])
        if state['error']:
            outcome = 'timeout' if state['error'].startswith('limit') else 'fault: ' + state['error']
        elif uc.reg_read(X.UC_X86_REG_EIP) != RET_ADDR:
            outcome = 'timeout'
            eip_ = uc.reg_read(X.UC_X86_REG_EIP)
            try:
                if HLT_FAULT and not side.in_image(eip_ - 1) and bytes(uc.mem_read(eip_ - 1, 1)) == b'\xf4':
                    # (a hlt outside the image ended the run: control left the code, e.g. a return or call into a
                    # harness's hlt page 0 (run_fn_sim.py); the game would crash there: a fault, not the budget)
                    outcome = 'fault: hlt outside the code'
            except U.UcError:
                pass
    except U.UcError as e:
        outcome = 'timeout' if (state['error'] or '').startswith('limit') else 'fault: %s' % e
    # the stack check: a return must leave esp where the function's own `ret N' puts it.  Anything else means the
    # emulated stack went astray (a callee given the wrong pop: e.g. an unknown thiscall of a fake object taken as
    # popping 0; the `ret' then took a wrong return address and random bytes ran until they reached RET_ADDR); what
    # ran after that compares nothing.  Such an input is a fault 'stack astray' and compare() reports it as a
    # difference, never as equal.  Skipped for a function without a ret of its own before its int3 padding (a
    # tail jump: callee_pop None) and for the functions in ESP_CHECK_SKIP / opts['esp_check'] False.
    if outcome == 'return' and opts.get('esp_check', True) and fn_va not in ESP_CHECK_SKIP:
        pop_ = side.callee_pop(fn_va)
        if pop_ is not None:
            d_ = uc.reg_read(X.UC_X86_REG_ESP) - (STACK_TOP + 4 + pop_)
            if d_:
                outcome = 'fault: stack astray (esp %+d after the ret)' % d_
    out = {'outcome': outcome, 'writes': state['writes'], 'calls': state['calls'], 'reads': state['reads'],
           'read_overflow': state.get('read_overflow', False), 'fn': (fn_va, fn_end), 'inputs': (regs, args),
           'read_pcs': state.get('read_pcs'), 'fpx': state.get('fpx')}
    out['regs'] = {n: uc.reg_read(R[n]) for n in REGS}
    out['eip'] = uc.reg_read(X.UC_X86_REG_EIP)       # (where a timeout stopped)
    sw = uc.reg_read(X.UC_X86_REG_FPSW)
    top = (sw >> 11) & 7
    out['fpu_top'] = top
    out['st0'] = _x87_value(uc.reg_read(X.UC_X86_REG_FP0 + top))
    return out


def fast_hook(uc, htype, callback, begin, end):
    """uc.hook_add(htype, callback, None, begin, end) for UC_HOOK_MEM_READ / UC_HOOK_MEM_WRITE / UC_HOOK_CODE with one
    Python call layer less per event (the binding's per-hook closure and its exception guard, here in one wrapper that
    does what the guard does: an exception is kept for emu_start to raise and stops the emulation).  The callback gets
    the same arguments (user data None).  Falls back to hook_add when the binding's internals are not there."""
    import ctypes
    import unicorn as U
    try:
        from unicorn.unicorn_py3 import unicorn as ub
        add = uc._Uc__do_hook_add
        mem_t, code_t = ub.HOOK_MEM_ACCESS_CFUNC, ub.HOOK_CODE_CFUNC
    except (ImportError, AttributeError):
        return uc.hook_add(htype, callback, None, begin, end)
    if htype in (U.UC_HOOK_MEM_READ, U.UC_HOOK_MEM_WRITE):
        def mem_cb(handle, access, address, size, value, key):
            try:
                callback(uc, access, address, size, value, None)
            except BaseException as e:
                if uc._hook_exception is None:
                    uc._hook_exception = e
                uc.emu_stop()
        return add(htype, ctypes.cast(mem_t(mem_cb), mem_t), begin, end)
    if htype == U.UC_HOOK_CODE:
        def code_cb(handle, address, size, key):
            try:
                callback(uc, address, size, None)
            except BaseException as e:
                if uc._hook_exception is None:
                    uc._hook_exception = e
                uc.emu_stop()
        return add(htype, ctypes.cast(code_t(code_cb), code_t), begin, end)
    return uc.hook_add(htype, callback, None, begin, end)


def code_hook_ranges(side, fn_va, fn_end):
    """[(first, last)] address ranges of emulate()'s code hook: 1 .. 0xffffffff without the function under test, the
    FIXED regions outside the image and the side's FOLLOW_RANGES (on_code returns at once there: the same calls into
    Python less every instruction of a stub, an intrinsic or a followed callee)."""
    skip = [(fn_va, fn_end)]
    for lo, hi in FIXED:            # (the part outside the image: on_code tests `not in the image and in FIXED')
        skip += [(lo, min(hi, side.lo)), (max(lo, side.hi), hi)]
    if FOLLOW_RANGES:
        skip += list(FOLLOW_RANGES.get(side.label, ()))
    out = []
    cuts = sorted((lo, hi) for lo, hi in skip if lo < hi)
    a = 1
    for lo, hi in cuts:
        if lo > a:
            out.append((a, lo - 1))
        a = max(a, hi)
    if a <= 0xffffffff:
        out.append((a, 0xffffffff))
    return out


def cdecl_count(uc, ret_addr):
    """(argument dwords, counted?) from the caller's stack cleanup right after the call."""
    try:
        b = bytes(uc.mem_read(ret_addr, 6))
    except Exception:
        return 0, False
    return cleanup_count(b)


def cleanup_count(b):
    """(argument dwords, counted?) from the bytes right after a call: `add esp, n` / `pop ecx` (x2)."""
    if b[:2] == b'\x83\xc4' and len(b) >= 3:
        return b[2] // 4, True
    if b[:2] == b'\x81\xc4' and len(b) >= 6:
        return struct.unpack('<I', b[2:6])[0] // 4, True
    if b[:1] == b'\x59':
        return (2 if b[1:2] == b'\x59' else 1), True
    return 0, False


# --------------------------------------------------------------------------- call argument counts (emufix)
# A callee's stack arguments are recorded and compared, so their NUMBER must be known.  A callee-pop count
# (`ret n`, n > 0: stdcall / thiscall / fastcall with stack arguments; SDK import pops; --pop; --com) is the
# count.  For a callee that pops nothing (cdecl), the caller's `add esp, n` / `pop ecx` right after the call
# used to be the only source: cl /O2 often DEFERS that cleanup (one `add esp` for several calls, or none
# before the epilogue), and such calls were recorded with NO arguments, so their arguments were never
# compared (found by package p4: FastParticleGenerator::BeforeRender's SetBlendFunction, ColorToVector,
# LoadVParameters; re/archive/experiments/p4/p4emu.py had a local fix).  arg_count() now sizes every call, for
# direct, import-thunk, IAT-indirect (`call [__imp_X]`) and register-indirect (`call ebp` holding a cached
# import pointer) calls alike (the callee is identified by the address executed, so all four are the same
# case), in this order:
#   callee pop > 0                                   'pop'
#   callee-pop convention (by name) that pops 0       'pop'      (no stack arguments)
#   an import (no LTCG across a DLL boundary): the decorated name (argdwords), else the VC7.1 CRT headers'
#     prototype of an undecorated C name (crt_argdwords: memcpy 3, sqrt 2 ...)            'name'
#     else this call's cleanup 'cleanup', else the cleanup at the image's other `call [IAT]` sites 'sites'
#   an image function with a sizable name: the name ('name'); for a function that is not exported (LTCG
#     may give it register arguments or drop unused ones) capped by the stack slots it reads
#     (stack_args_read, 'reads'); when that scan stopped early (an indirect call), a cleanup here or at
#     the other sites between the two counts ('cleanup' / 'sites'), else the slots read, counted False
#     ('partial').  Cleanups are NOT trusted over the name: they over-count when shared with an earlier call
#     and under-count when cl reuses a slot for the next call (`call RandomRange; add esp, 4; fstp [esp]`,
#     p6's SH3Collisions DamageEffects::StartEffect, 2026-11-21: reported "2 vs 1 arguments").
#   an image function without a sizable name: this call's cleanup, else the most frequent `add esp` count
#     after the image's other `call rel32` sites to it ('sites')
#   an indirect target: --pop N=0 (0 arguments) or this call's cleanup
#   otherwise "args unknown": recorded with no arguments, counted False, and with the NARGS dwords above the
#     return address ('stack'), and reported in the summary line ("N UNKNOWN") and res['call_args'].
# Varargs (a name / prototype with ...): this call's cleanup if there is one, else the fixed arguments
# (counted False, source 'varargs', reported like unknown).
# compare(): both sides sized -> the counts must be equal and every argument is compared; one side sized,
# the other unknown -> the unknown side's stack window, cut to the sized side's count, is compared; both
# unknown -> nothing (reported).  EMUCHECK_ARGC=0 restores the old counting (callee pop, else this call's
# cleanup, else nothing) for comparison runs.
ARGC = os.environ.get('EMUCHECK_ARGC', '1') != '0'
ARGSTATS = {}       # per run(): {source: calls}, 'unknown_names': {callee: calls}
_CALLEE_POP_CONV = ('stdcall', 'thiscall', 'fastcall')


class _Unsized(Exception):
    """A type whose stack size the decorated-name parser cannot tell (a struct by value, ...)."""


def _mnum(s, i):
    """An MSVC encoded number at s[i]: '0'..'9' = 1..10, else hex digits A-P ending in '@'."""
    if s[i].isdigit():
        return int(s[i]) + 1, i + 1
    j = s.index('@', i)
    v = 0
    for ch in s[i:j]:
        v = v * 16 + (ord(ch) - ord('A'))
    return v, j + 1


def _mname(s, i):
    """Skip a qualified name (fragments, name backrefs 0-9, templates ?$NAME@ARGS@) up to its '@'."""
    while True:
        c = s[i]
        if c == '@':
            return i + 1
        if c.isdigit():
            i += 1
        elif s.startswith('?$', i):
            i = s.index('@', i + 2) + 1
            while s[i] != '@':
                i = _mtype(s, i, [], template=True)[1]
            i += 1
        elif c == '?':                      # a nested special name (?A0x... anonymous namespace, ...)
            i = s.index('@', i + 1) + 1
        else:
            i = s.index('@', i) + 1


def _mtype(s, i, refs, template=False, pointee=False):
    """(stack dwords, next index) of the type at s[i]; raises _Unsized for what it cannot size (structs by
    value are sized 0 only as pointees / template arguments, where the size does not matter)."""
    c = s[i]
    if c.isdigit() and not template:
        return refs[int(c)], i + 1
    if c in 'CDEFGHIJKM':
        return 1, i + 1
    if c in 'NO':
        return 2, i + 1
    if c == 'X':
        if pointee or template:
            return 0, i + 1
        raise _Unsized(s[i:])
    if c == '_':
        d = s[i + 1]
        if d in 'JK':
            return 2, i + 2
        if d in 'NWDEFGHI':
            return 1, i + 2
        raise _Unsized(s[i:])
    if c in 'PQRSAB':                       # pointer / reference: (E __ptr64) cv letter, then the pointee
        j = i + 1
        if s[j] == 'E':
            j += 1
        if s[j] == '6':                     # function pointer: convention, return, arguments
            _, j = _margs(s, j + 2, ret=True)
            return 1, j
        j += 1
        if s[j] == 'Y':                     # pointer / reference to an array: Y dims n1 n2 ... type
            n, j = _mnum(s, j + 1)
            for _ in range(n):
                _, j = _mnum(s, j)
        _, j = _mtype(s, j, refs, template, pointee=True)
        return 1, j
    if c == 'W':                            # enum: W<size digit>NAME@@
        return 1, _mname(s, i + 2)
    if c in 'TUV':                          # union / struct / class
        j = _mname(s, i + 1)
        if pointee or template:
            return 0, j
        raise _Unsized(s[i:])
    if template and c == '$':               # template value arguments ($0 number, $1 address)
        if s[i + 1] == '0':
            return 0, _mnum(s, i + 2)[1]
        if s[i + 1] == '1':
            return 0, _mname(s, i + 3) if s[i + 2] == '?' else _mname(s, i + 2)
    raise _Unsized(s[i:])


def _margs(s, i, ret=False):
    """(per-argument [(dwords, register-able)] or the string 'varargs:N', next index) of the argument list at
    s[i]; with ret, the return type before it is skipped first."""
    refs = []
    if ret:
        if s[i] == '?':                     # return-type storage class (?A / ?B)
            i += 2
        if s[i] == 'X':
            i += 1
        else:
            _, i = _mtype(s, i, refs, pointee=True)
    if s[i] == 'X':
        return [], i + 2 if s[i + 1:i + 2] == 'Z' else i + 1
    out = []
    while True:
        c = s[i]
        if c == '@':                        # end of the list, then the throw spec 'Z'
            return out, i + 2
        if c == 'Z':                        # '...'
            return 'varargs:%d' % sum(n for n, _ in out), i + 1
        n, j = _mtype(s, i, refs)
        if not c.isdigit() and j - i > 1 and len(refs) < 10:
            refs.append(n)
        out.append((n, c not in 'MNO' and not (c == '_' and s[i + 1] in 'JK')))
        i = j


def argdwords(name):
    """Stack argument dwords of a callee from its MSVC decorated name: (dwords, exact) or None.  C++ names
    (any convention; fastcall's first two dword arguments that are not floats go in ecx / edx), _Name@N
    (stdcall), @Name@N (C fastcall: N / 4 - 2, assuming dword arguments).  exact is False for varargs (dwords
    is then the fixed arguments' count, a lower bound).  None for data, undecorated names, by-value structs."""
    if not name:
        return None
    m = re.fullmatch(r'_[A-Za-z_]\w*@(\d+)', name)
    if m:
        return int(m.group(1)) // 4, True
    m = re.fullmatch(r'@[A-Za-z_]\w*@(\d+)', name)
    if m:
        return max(0, int(m.group(1)) // 4 - 2), True
    if not name.startswith('?'):
        return None
    # (??0 / ??1 / ??2 ..., ??_E / ??_G ..., ??__E ...: a special name code before the class name)
    start = 5 if name.startswith('??__') else 4 if name.startswith('??_') else 3 if name.startswith('??') else 1
    try:
        i = _mname(name, start)
        acc = name[i]
        if acc in 'YZCDKLST':                # global function / static member: convention next
            conv, i = name[i + 1], i + 2
        elif acc in 'ABEFIJMNQRUV':          # member: (E __ptr64) this-cv, then convention
            j = i + 1
            if name[j] == 'E':
                j += 1
            conv, i = name[j + 1], j + 2
        else:
            return None
        if conv not in 'AEGI':
            return None
        if name.startswith(('??0', '??1')) or name[i] == '@':   # ctor / dtor: no return type
            args, _ = _margs(name, i + 1)
        else:
            args, _ = _margs(name, i, ret=True)
    except (_Unsized, ValueError, IndexError, KeyError):
        return None
    if isinstance(args, str):
        return int(args.split(':')[1]), False
    if conv == 'I':                          # fastcall: the first two register-able dword arguments
        regs = n = 0
        for d, ok in args:
            if ok and d == 1 and regs < 2:
                regs += 1
            else:
                n += d
        return n, True
    return sum(d for d, _ in args), True


_CRT_ARGS = {}
CRT_FLOAT = set()       # undecorated CRT functions returning double / float (crt_argdwords fills it)


def crt_float(names):
    """True when an undecorated callee name is a CRT function returning a floating value (st0)."""
    crt_argdwords()
    for n in names:
        b = bare_name(n)
        if b.startswith(('?', '@')) or re.search(r'@\d+$', b):
            continue
        if b in CRT_FLOAT or (b.startswith('_') and b[1:] in CRT_FLOAT and not n.startswith('imp:')):
            return True
    return False


def crt_argdwords():
    """{C name: (dwords, exact)} of the cdecl functions the VC7.1 CRT headers declare (`... __cdecl
    name(args);`), for undecorated msvcr71 imports and static CRT functions (exact False: varargs)."""
    if _CRT_ARGS:
        return _CRT_ARGS
    inc = os.path.join(toolpaths.VC71, 'include')
    for p in sorted(glob.glob(os.path.join(inc, '*.h'))):
        try:
            text = open(p, encoding='latin1').read()
        except OSError:
            continue
        text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
        text = re.sub(r'//[^\n]*', ' ', text)
        for m in re.finditer(r'\b_CRTIMP\s+(?:double|float)\s+__cdecl\s+(\w+)\s*\(', text):
            CRT_FLOAT.add(m.group(1))       # (exported atof, fmod, sqrt ...: the result in st0; not the
                                            # C++ inline overloads such as double abs(double))
        for m in re.finditer(r'\b__cdecl\s+(\w+)\s*\(([^;{}()]*(?:\([^()]*\)[^;{}()]*)*)\)\s*;', text):
            name, params = m.group(1), m.group(2).strip()
            if name in _CRT_ARGS:
                continue
            if not params or params == 'void':
                _CRT_ARGS[name] = (0, True)
                continue
            n, exact = 0, True
            for prm in re.split(r',(?![^()]*\))', params):
                prm = prm.strip()
                if prm == '...':
                    exact = False
                elif '(' in prm or '*' in prm or '[' in prm:
                    n += 1
                elif re.search(r'\b(double|__int64)\b', prm):
                    n += 2
                elif re.search(r'\b(va_list|size_t|int|long|unsigned|char|short|float|wchar_t|wint_t|'
                               r'_?[A-Za-z]*_t|bool|[A-Z_]+)\b', prm):
                    n += 1
                else:
                    n = None
                    break
            if n is not None:
                _CRT_ARGS[name] = (n, exact)
    _CRT_ARGS.setdefault('', (0, True))     # (cached even when no header was found)
    return _CRT_ARGS


_ARGDW_MEMO = {}


def name_argdwords(names):
    """name_argdwords_of(names), memoized by the names (a pure function of them)."""
    k = tuple(names)
    if k in _ARGDW_MEMO:
        return _ARGDW_MEMO[k]
    r = _ARGDW_MEMO[k] = name_argdwords_of(names)
    return r


def name_argdwords_of(names):
    """(dwords, exact) of the first sizable callee name of a call trace identity, or None: decorated names
    (also behind imp:DLL! and __imp_), then undecorated C names by the CRT headers (with or without the
    leading '_'); signature-guessed names ('~NAME') last."""
    plain = [n for n in names if not n.startswith('~')] + [n[1:] for n in names if n.startswith('~')]
    keys = []
    for n in plain:
        if n.startswith('imp:'):
            n = n.split('!', 1)[-1]
        if n.startswith('__imp_'):
            n = n[6:]
        keys.append(n)
    for n in keys:
        r = argdwords(n)
        if r is not None:
            return r
    crt = crt_argdwords()
    for n in keys:
        for k in (n, n[1:] if n.startswith('_') else None):
            if k and k in crt:
                return crt[k]
    return None


def arg_count(side, uc, callee_va, names, conv, pop, pop_known, ret_addr, opts=None):
    """(argument dwords, counted, source) of one call (see the section comment).  pop: the callee-pop bytes
    found (0 when none); pop_known: the callee pops its own arguments and pop is that number (also when it
    is 0: a stdcall / thiscall callee without stack arguments, an explicit --pop ADDR=0)."""
    here, here_ok = cdecl_count(uc, ret_addr)
    if not ARGC:        # EMUCHECK_ARGC=0: the old counting
        if pop and pop_known:
            return pop // 4, True, 'pop'
        return here, here_ok, 'cleanup' if here_ok else 'unknown'
    if pop_known:
        return pop // 4, True, 'pop'
    nm = name_argdwords(names)
    if any(n.startswith('imp:') for n in names):
        if nm and nm[1]:
            return nm[0], True, 'name'
        if here_ok:
            return here, True, 'cleanup'
        if nm:
            return nm[0], False, 'varargs'
        cons = side.site_argc(callee_va)
        if cons is not None:
            return cons, True, 'sites'
        return 0, False, 'unknown'
    if side.in_image(callee_va):
        cons = side.site_argc(callee_va)
        if nm and nm[1]:
            n = nm[0]
            if not n or side.exported(callee_va):
                return n, True, 'name'
            # a static callee: LTCG may pass arguments in registers (or drop unused ones), so the name's
            # count is capped by the stack slots the callee reads (stack_args_read)
            rd, complete = side.stack_args_read(callee_va)
            if rd >= n:
                return n, True, 'name'
            if complete:
                return rd, True, 'reads'
            if (here_ok and here == n) or cons == n:
                return n, True, 'name'          # (the scan stopped early; a cleanup confirms the name)
            ev = [c for c in (here if here_ok else None, cons) if c is not None and rd <= c < n]
            if ev:
                return max(ev), True, 'cleanup' if here_ok and here == max(ev) else 'sites'
            return rd, False, 'partial'
        if here_ok:
            return here, True, 'cleanup'
        if cons is not None:
            return cons, True, 'sites'
        if nm:
            return nm[0], False, 'varargs'
        return 0, False, 'unknown'
    if here_ok:
        return here, True, 'cleanup'
    if nm and nm[1]:
        return nm[0], True, 'name'
    return 0, False, 'unknown'


# --------------------------------------------------------------------------- x87 value multiset (p3 / emufix)
# Stores to the stack are not compared (frame layout), so a float intermediate computed with another
# association / rounding is invisible when the function's result is a bool or a comparison (package p3 found
# two such real bugs in Utils with its prototype fpx.py).  --fpx (EMUCHECK_FPX=1) records, for every x87
# store (fst / fstp / fist / fistp / fisttp to memory: the 80-bit st0 before the store) and every compare
# (fcom* / fucom* / ficom* / fcomi* / ftst: st0 and the other operand: a register's 80-bit value, a memory
# operand's bytes, 0 for ftst; the pair unordered, as `fcom a, b` and the reversed `fcom b, a` compare the
# same values) executed by the function under test and its --follow callees, a MULTISET per case, and
# compare() fails on a difference ("fp multiset").  Order and frame layout do not matter; a spill or a
# duplicate store on one side only does (an extra stored value), and so does x87 code a harness runs through
# its own follow mechanism (k1emu --follow-new, k3emu --follow: not hooked), so the check is opt-in: measured
# on the Kernel evidence it FAILs 7 proven-equal K1 / K3 functions that way (KERNEL_ASSESSMENT.md 14.3).
FPX = os.environ.get('EMUCHECK_FPX', '0') == '1'
_FPX_SITES = {}


def _fpx_sites(side, lo, hi):
    """{address: (kind, mnemonic, memory operand (base, index, scale, disp, size) | None, st(i) | None)}."""
    key = (side.label, id(side), lo, hi)
    if key in _FPX_SITES:
        return _FPX_SITES[key]
    import capstone
    from capstone import x86 as CX
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = {}
    for x in md.disasm(side.pe.read(lo, hi - lo) or b'', lo):
        m = x.mnemonic
        if m in ('fst', 'fstp', 'fist', 'fistp', 'fisttp'):
            kind = 'store'
        elif m.startswith(('fcom', 'fucom', 'ficom')) or m == 'ftst':
            kind = 'cmp'
        else:
            continue
        mem = sti = None
        for op in x.operands:
            if op.type == CX.X86_OP_MEM:
                mem = (md.reg_name(op.mem.base) if op.mem.base else None,
                       md.reg_name(op.mem.index) if op.mem.index else None, op.mem.scale, op.mem.disp, op.size)
            elif op.type == CX.X86_OP_REG and md.reg_name(op.reg).startswith('st'):
                n = md.reg_name(op.reg)
                i = int(n[3]) if n.startswith('st(') else 0
                if i:
                    sti = i
        if kind == 'store' and mem is None:
            continue                        # fstp st(i): a register move, not a value leaving the x87
        out[x.address] = (kind, m, mem, sti)
    _FPX_SITES[key] = out
    return out


def fpx_value(v, integer=False):
    """The exact value of an x87 compare operand, whatever its source: an 80-bit register (mantissa,
    exponent), the bytes of a memory operand (float32 / float64 / 80-bit, or an int16 / int32 of ficom), or a
    number.  A Fraction (exact, comparable), or 'nan' / '+inf' / '-inf'."""
    from fractions import Fraction
    if isinstance(v, (bytes, bytearray)):
        n = len(v)
        if integer:
            return Fraction(int.from_bytes(v, 'little', signed=True))
        if n == 4:
            f = struct.unpack('<f', v)[0]
        elif n == 8:
            f = struct.unpack('<d', v)[0]
        elif n == 10:
            return fpx_value((int.from_bytes(v[:8], 'little'), int.from_bytes(v[8:], 'little')))
        else:
            return 'bytes:' + v.hex()
        if math.isnan(f):
            return 'nan'
        if math.isinf(f):
            return '+inf' if f > 0 else '-inf'
        return Fraction(f)
    if isinstance(v, (tuple, list)):
        mant, ex = v
        e = ex & 0x7fff
        neg = bool(ex & 0x8000)
        if e == 0x7fff:
            return 'nan' if mant & ((1 << 63) - 1) else ('-inf' if neg else '+inf')
        x = Fraction(mant) * Fraction(2) ** (max(e, 1) - 16383 - 63)
        return -x if neg else x
    return Fraction(v)


def _fpx_order(x):
    return (0, x, '') if not isinstance(x, str) else (1, 0, x)


def install_fpx_hooks(uc, side, ranges, state, map_page=None):
    """map_page(uc, addr, size): maps lazily generated memory (emulate's on_unmapped), for compare operands
    on pages not touched yet."""
    import unicorn as U
    from unicorn import x86_const as X
    vals = state.setdefault('fpx', [])
    sites = {}
    for lo, hi in ranges:
        sites.update(_fpx_sites(side, lo, hi))

    def st(i):
        top = (uc.reg_read(X.UC_X86_REG_FPSW) >> 11) & 7
        v = uc.reg_read(X.UC_X86_REG_FP0 + ((top + i) & 7))
        return tuple(v) if isinstance(v, (tuple, list)) else v

    def on_code(uc_, addr, size, data):
        s = sites.get(addr)
        if s is None:
            return
        kind, m, mem, sti = s
        a = st(0)
        if kind == 'store':
            vals.append(('s', a))
            return
        if mem is not None:
            base, index, scale, disp, n = mem
            ea = disp
            if base:
                ea += uc_.reg_read(getattr(X, 'UC_X86_REG_' + base.upper()))
            if index:
                ea += scale * uc_.reg_read(getattr(X, 'UC_X86_REG_' + index.upper()))
            ea &= 0xffffffff
            try:
                raw = bytes(uc_.mem_read(ea, n))
            except Exception:
                # (p6: a generated page the compare itself maps first: the hook runs before the access, so
                # map it now with the same deterministic content as on_unmapped would; one side had it mapped
                # by an earlier access and the other not, which gave false 'unreadable' pairs)
                raw = None
                if map_page is not None:
                    try:
                        map_page(uc_, ea, n)
                        raw = bytes(uc_.mem_read(ea, n))
                    except Exception:
                        raw = None
            b = fpx_value(raw, m.startswith('fi')) if raw is not None else 'unreadable'
        elif m == 'ftst':
            b = fpx_value(0)
        else:
            b = fpx_value(st(sti or 1))
        # (p6: keyed by VALUE only, register or memory alike, and the pair sorted by value: `fld a; fcomp b`
        # and `fld b; fcomp a`, or a constant in a register vs in memory, compare the same values)
        vals.append(('c',) + tuple(sorted((fpx_value(a), b), key=_fpx_order)))
    for a in sites:
        uc.hook_add(U.UC_HOOK_CODE, on_code, None, a, a)


# ------------------------------------------------------------------ call-site pops of virtual calls
# (a harness's rule for emulate()'s indirect calls to generated code: run_fn_sh3a.py first; any runner can set
#  INDIRECT_POP = site_indirect_pop, or use site_pops() for its own table)
def site_pops(side, va, slot_pops=None):
    """{return address: callee pop}: the virtual calls of the function at va whose callee pops its arguments (no `add esp, N` after the call): the bytes pushed for them, counted back from
    the call (push 4, sub esp N, pop -4) to the previous call, jump, return, jump target or `add esp, N' (an earlier
    cdecl call's clean-up)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    end = side.extent(va)
    code_ = side.image_bytes[va - side.lo:end - side.lo] if hasattr(side, 'image_bytes') else side.pe.read(va, end - va)
    ins = list(md.disasm(code_ or b'', va))
    targets = set()
    for i in ins:
        if i.mnemonic.startswith('j') and i.op_str.startswith('0x'):
            targets.add(int(i.op_str, 16))
    pro = 0                     # the prologue (saved registers, frame) is no argument
    while pro < len(ins) and (ins[pro].mnemonic == 'push' and ins[pro].op_str in ('ebp', 'ebx', 'esi', 'edi') or
                              ins[pro].op_str in ('ebp, esp',) or ins[pro].op_str.startswith('esp, ')):
        pro += 1
    out, keys, partial = {}, {}, set()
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
                if n <= 0:
                    partial.add(i.address + i.size)     # (nothing pushed since: the bytes it left may be ours)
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
    out.update(_depth_pops(side, ins, pro, dict(out), partial))
    # (a case's 'slot_pops' {vtable offset: pop}: the method's own pop, where the counts cannot tell an argument
    #  of a later cdecl call from one of the method's (1.4b's sprintf(.., GetDisplayName(..), o->Get(a, 1), ..)))
    for x in ins:
        m_ = re.match(r'dword ptr \[e[a-z]{2}(?: \+ (0x[0-9a-f]+|\d+))?\]$', x.op_str) if x.mnemonic == 'call' else None
        if m_ and slot_pops and int(m_.group(1) or '0', 0) in slot_pops:
            out[x.address + x.size] = slot_pops[int(m_.group(1) or '0', 0)]
    return out


def _depth_pops(side, ins, pro, back, partial=()):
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
                p = IMPORT_POP.get(side.pe.iat[int(v.group(1), 16)])
                if p is None:
                    p = import_pop(side.pe.iat[int(v.group(1), 16)])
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
                if a_ is None and base is not None and x.address + x.size in partial and d > base:
                    # (no ret on the straight path without another such call, and the count back stopped at a
                    #  partial cdecl clean-up: the bytes above the frame's are this call's (TransformPoint(p, m, p) then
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




_SITE_CACHE = {}
CURRENT_FN = {}         # side label -> the function emulate() runs (set by emulate)


def site_indirect_pop(side, ret_addr):
    """An INDIRECT_POP rule: the pop of a virtual call in the function emulate() runs, from its call site
    (site_pops); None elsewhere (a followed helper's call, a call [abs] / register call)."""
    fva = CURRENT_FN.get(side.label)
    if fva is None:
        return None
    key = (side.label, fva)
    if key not in _SITE_CACHE:
        _SITE_CACHE[key] = site_pops(side, fva)
    return _SITE_CACHE[key].get(ret_addr)


def compare_fpx(ra, rb, ftol):
    """[difference text] of the two sides' x87 value multisets (--fpx)."""
    import collections
    xa, xb = ra.get('fpx'), rb.get('fpx')
    if xa is None or xb is None:
        return []
    ca, cb = collections.Counter(map(repr, xa)), collections.Counter(map(repr, xb))
    if ca == cb:
        return []
    if ftol and len(xa) == len(xb):         # --ftol: the stored values sorted, compared within ftol
        fa = sorted(_x87_value(v[1]) for v in xa if v[0] == 's')
        fb = sorted(_x87_value(v[1]) for v in xb if v[0] == 's')
        ka = collections.Counter(repr(v) for v in xa if v[0] == 'c')
        kb = collections.Counter(repr(v) for v in xb if v[0] == 'c')
        if ka == kb and len(fa) == len(fb) and all(close(u, w, ftol) for u, w in zip(fa, fb)):
            return []
    only_a = list((ca - cb).elements())[:2]
    only_b = list((cb - ca).elements())[:2]
    return ['fp multiset: %d vs %d values; original only %s; new only %s' % (len(xa), len(xb), only_a, only_b)]


def argc_summary(stats=None):
    s = ARGSTATS if stats is None else stats
    if not ARGC:
        return 'call args counted the old way (EMUCHECK_ARGC=0)'
    parts = ['%d %s' % (s.get(k, 0), k) for k in ('pop', 'name', 'cleanup', 'sites') if s.get(k)]
    unk = s.get('unknown', 0) + s.get('varargs', 0)
    text = 'call args sized: %s' % (', '.join(parts) or 'none')
    if unk:
        names = s.get('unknown_names', {})
        text += ', %d UNKNOWN (%s%s)' % (unk, ' '.join(sorted(names)[:4]), ' ...' if len(names) > 4 else '')
    return text


# --------------------------------------------------------------------------- memory reads (kread, 2026-11-21)
# A function that reads a different location, or the same data through another number of indirections
# (an array element read through a pointer loaded from the array's first slot: the InitRenderStates crash,
# docs/dll-rebuild/KERNEL_ASSESSMENT.md section 10), can produce the same writes and calls on generated
# memory.  So every read outside the stack is recorded too: the first value of each (address, width) that
# the function did not write itself before ("input reads"), from the function and everything it executes
# (followed / inlined callees; not the stubs, the intrinsics or the stack).  Compared as a SET, not a
# sequence: hoisted, re-loaded and reordered loads are code generation, not behaviour (the writes and the
# call trace, compared in order, carry the order of effects).  Keys (see read_entries):
#   image, writable section  the location by name + offset (the original's address translated to ours);
#                            an IAT slot by its import
#   image, read-only section the content (a constant read elsewhere is the same constant)
#   anything else            the address itself (generated / heap / harness memory is laid out identically
#                            for both sides, so a pointer chased from the same inputs lands on the same
#                            address); reported as "argument / object + offset" (read_label)
# A read on one side only fails, except a read of the same bytes at another width or split (`test byte`
# vs `test dword`, a qword move vs two dword moves: the entry lies inside the other side's coverage or
# contains one of its reads) and a read-only constant that carries no pointer (fld1 vs a 1.0 literal);
# both are counted, not failed.  Writable image data whose name is not credible on both sides (data_key)
# is compared by content (a multiset of (width, value)), and such content on one side only fails.
# Values: equal per location; in the images image pointers by name + offset, pointers to a function by its
# identity (code_value_key: an import thunk as its import, the original's function also by its signature;
# vftable slots, p5 2026-11-21), other code pointers as "code"; outside the images raw (both sides start
# from the same bytes).
# A value unknown at hook time (the page was mapped by that very access) matches anything.
# EMUCHECK_READS=0 turns the check off.
READS = os.environ.get('EMUCHECK_READS', '1') != '0'
# NEW-ONLY DATA (--new-only-data / EMUCHECK_NEW_ONLY_DATA, comma-separated names of OUR map): data that
# exists only in the new image by design (e.g. the KERNEL_MSAA switches _MsRequest / _MsActive of the
# functional Kernel.dll, read by its hooks before they do anything).  A read of such a datum by the new side
# is not compared when the value read is 0 (the switch is off, as in every generated case); it is counted
# in the summary line.  Any other value, and every other read, is compared as above.  The KERNEL_MSAA
# switches are in the set by default (every harness then runs unchanged on the MSAA build).
NEW_ONLY_DATA = set(['_MsRequest', '_MsActive'] +
                    [n for n in os.environ.get('EMUCHECK_NEW_ONLY_DATA', '').split(',') if n])
NEW_ONLY_RANGES = []    # (lo, hi): new-image ranges whose zero reads by the new side are not compared (--stab-off)
READ_PCS = True     # the reading instruction of each recorded read (read_entries, diagnostics)
MAX_READS = 1 << 17
READ_SKIP = [(RET_ADDR, RET_ADDR + PAGE), (STUB_BASE, STUB_BASE + STUB_SIZE), (INTR_BASE, INTR_BASE + 0x10000),
             (IMP_BASE, IMP_BASE + IMP_SIZE)]
READSTATS = {'located': 0, 'width': 0, 'const_soft': 0, 'overflow': 0, 'new_only': 0}


STANDARD_FPCWS = (0x037f, 0x027f, 0x007f)     # 64-bit (the game's), 53-bit (MSVCRT's default), 24-bit (D3D's)
STAB_OFF = os.environ.get('EMUCHECK_STAB_OFF', '0') == '1'      # --stab-off
# the switch helpers and the community-patch interface lookup (older builds call them; --stab-off)
STAB_CALLS = re.compile(r'Stab(On|Sw_|SwitchRead|EnabledRead|Init)|SH3_Stability|CPFindInterface|@hooks@cp@@|'
                        r'imp:kernel32\.dll!(GetModuleHandleA|GetProcAddress)$|^indirect:0x50000000$')
STAB_FAKE_PROC = 0x50000000         # --stab-off: what GetProcAddress returns (a function returning 0)


def parse_fpcws(v):
    """'std' | '0x037f' | '0x037f,0x007f' -> tuple of control words (None: None)."""
    if v is None or isinstance(v, int):
        return v
    if isinstance(v, (tuple, list)):
        return tuple(v)
    v = v.strip().lower()
    if v in ('std', 'all', 'standard'):
        return STANDARD_FPCWS
    out = tuple(int(x, 0) for x in v.split(',') if x)
    return out[0] if len(out) == 1 else out


def stab_statics(side):
    """{va} of our [Stability] statics: the dword stores of every ?StabInit* initializer (Stability.h's
    STAB_CRT_INIT functions write exactly their switch), and sh3.exe's g_stabEnabled."""
    import capstone
    from capstone import x86 as CX
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = set()
    seen = set()
    pairs = [(n, va) for va, ns in side.pe.names.items() for n in ns]     # (a name can be at several addresses)
    for n, va in pairs:
        if re.search(r'g_stabEnabled', n) and not side.pe.is_code(va):
            out.add(va)
        if not n.startswith('?StabInit') or va in seen:
            continue
        seen.add(va)
        code = side.pe.read(va, 0x80)
        if not code:
            continue
        for ins in md.disasm(code, va):
            if ins.mnemonic == 'mov' and len(ins.operands) == 2 and ins.operands[0].type == CX.X86_OP_MEM:
                m = ins.operands[0].mem
                if m.base == 0 and m.index == 0 and side.in_image(m.disp & 0xffffffff):
                    out.add(m.disp & 0xffffffff)
            if ins.mnemonic in ('ret', 'int3'):
                break
    return out


# the [Debug] logs' flags that our hooks test (0 with the logs off; nothing in 1.4b): sh3.exe's g_sh3LtOn
# (Stability/LoadTimeHooks.cpp), Kernel's g_krnLtOn (Kernel/LoadTimes.cpp), FileManager's CTextFile close hook
# (FileManager.h, tested in CTextFile's inline destructor)
LOG_FLAGS = ('?g_sh3LtOn@@3HA', '_g_krnLtOn', '?g_fmLtTextClose@@3P6AXPAVCTextFile@@@ZA')


def stab_off_setup(new):
    """--stab-off on the new side (see the docstring): returns the (lo, hi) ranges not compared."""
    rng = [(a, a + 4) for a in sorted(stab_statics(new))]
    names = sorted(new.by_name.items(), key=lambda kv: kv[1])
    starts = sorted(set(v for _, v in names))
    for n, va in names:
        if n in ('?g_cp@@3UCommunityPatchOptions@@A',):
            i = bisect.bisect_right(starts, va)
            hi = starts[i] if i < len(starts) else va + 0x1000
            rng.append((va, min(hi, va + 0x4000)))
        elif n in LOG_FLAGS:
            rng.append((va, va + 4))
    RET_OF.setdefault('?StabOn@@YAHXZ', 0)
    RET_OF.setdefault('indirect:0x%08x' % STAB_FAKE_PROC, 0)
    # GetProcAddress (an older build's StabOn, CPFindInterface): a function that returns 0
    INTRINSICS.setdefault('imp:kernel32.dll!GetProcAddress', b'\xb8' + struct.pack('<I', STAB_FAKE_PROC) + b'\xc2\x08\x00')
    return rng


def place_fixed(sides):
    """The fixed regions of the stubs, the intrinsics, the fake import targets and the --com objects lie at
    0x400000-0x9fffff, where sh3.exe (base 0x400000) is: for an image there (--image sh3exe), they move to
    0x0c000000 (the same relative layout).  The stack (0x100000) and the return address (0x300000) stay."""
    global STUB_BASE, STUB_DATA, INTR_BASE, IMP_BASE, COM_BASE, FIXED, MAPPED, READ_SKIP
    clash = any(s.lo < 0x00a00000 and s.hi > 0x00300000 for s in sides)
    base = 0x0c000000 if clash else 0x00400000
    if base == STUB_BASE:
        return base             # (unchanged: a harness may have edited MAPPED / READ_SKIP in place)
    STUB_BASE, STUB_DATA = base, base + 0x00080000
    INTR_BASE, IMP_BASE, COM_BASE = base + 0x00100000, base + 0x00200000, base + 0x00400000
    FIXED = [(STACK_LO, STACK_HI), (RET_ADDR, RET_ADDR + PAGE), (STUB_BASE, STUB_BASE + STUB_SIZE),
             (INTR_BASE, INTR_BASE + 0x10000)]
    MAPPED = FIXED + [(IMP_BASE, IMP_BASE + IMP_SIZE)]
    READ_SKIP = [(RET_ADDR, RET_ADDR + PAGE), (STUB_BASE, STUB_BASE + STUB_SIZE), (INTR_BASE, INTR_BASE + 0x10000),
                 (IMP_BASE, IMP_BASE + IMP_SIZE)]
    return base


SCN_WRITE = 0x80000000


def read_hook(state, skip=None, stack=(STACK_LO, STACK_HI)):
    """A UC_HOOK_MEM_READ_AFTER callback recording state['reads'][(addr, size)] = first value, for
    reads of bytes not written before by this run (state['writes'])."""
    reads, writes = state['reads'], state['writes']
    skip = READ_SKIP if skip is None else skip
    slo, shi = stack

    def on_read(uc_, access, addr, size, value, data):
        if slo <= addr < shi:
            return
        if MAX_ACCESSES is not None:
            state['accesses'] = state.get('accesses', 0) + 1
            if state['accesses'] > MAX_ACCESSES:
                state['error'] = 'limit: more than %d memory accesses' % MAX_ACCESSES
                uc_.emu_stop()
                return
        if (addr, size) in reads:
            return
        for lo, hi in skip:
            if lo <= addr < hi:
                return
        if all((addr + i) in writes for i in range(size)):
            return              # the function's own store read back (its effect is compared as a write)
        if len(reads) >= MAX_READS:
            state['read_overflow'] = True
            return
        try:        # (the Python binding has no UC_HOOK_MEM_READ_AFTER: the value is read here)
            reads[(addr, size)] = int.from_bytes(bytes(uc_.mem_read(addr, size)), 'little')
        except Exception:
            reads[(addr, size)] = None      # a page not mapped yet (lazily generated): value unknown
        if pcs is not None:
            from unicorn import x86_const
            pcs[(addr, size)] = uc_.reg_read(x86_const.UC_X86_REG_EIP)
    pcs = state.setdefault('read_pcs', {}) if READ_PCS else None
    return on_read


def install_read_hooks(uc, state, skip=None, stack=(STACK_LO, STACK_HI)):
    import unicorn as U
    state.setdefault('reads', {})
    cb = read_hook(state, skip, stack)
    fast_hook(uc, U.UC_HOOK_MEM_READ, cb, 0, stack[0] - 1)
    fast_hook(uc, U.UC_HOOK_MEM_READ, cb, stack[1], 0xffffffff)


def read_value_key(t, side, size, v):
    if v is None or size != 4:
        return v
    if STACK_LO <= v < STACK_HI:
        return 'stack'
    if not side.in_image(v):
        return v
    if side.pe.is_code(v):
        return code_value_key(t, side, v)
    return ('img', t.value(side, v))


def code_value_key(t, side, v):
    """The key of a code pointer read from the image (a vftable slot, a function-pointer table): by TARGET
    identity (p5, 2026-11-21: a FITTED vftable copy read by a virtual call FAILed, its slots holding a
    function of another address per build): an import thunk as its import, a function by our address of
    its name (the original's function named by its reports / exports / build.json, else by its masked
    signature against our named functions, Side.identity), ('code',) for a pointer into the middle of code
    (switch tables) on both sides.  A function on one side only, or another function, differs."""
    ids = {n[1:] if n.startswith('~') else n for n in side.identity(v)}
    ids = {n for n in ids if not n.startswith(('code:', 'indirect:'))}
    imp = sorted(n for n in ids if n.startswith('imp:'))
    if imp:
        return ('code', imp[0])
    if not ids:
        return ('code',)
    if side is t.orig:
        for n in sorted(ids):
            if n in t.new.by_name and t.new.pe.is_code(t.new.by_name[n]):
                return ('code', t.new.by_name[n])
        return ('code', 'original only', v)
    return ('code', v)


def data_key(t, side, a):
    """Our address of the image datum at `a` of `side` when it is credibly named on both sides: the
    containing name exists on both sides, on the other side no other name lies between that name and
    name + delta (the original names only exports and report bindings, so its nearest name below an
    unnamed static can be far away), and the image's initial dword there is the same on both sides.
    None otherwise (the read is then compared by content)."""
    cache = t.__dict__.setdefault('_dkey', {})
    ck = (side.label, a)
    if ck in cache:
        return cache[ck]
    other = t.new if side is t.orig else t.orig
    names, d = side.pe.containing(a)
    key = None
    for n in sorted(names):
        if n in other.by_name and n in t.new.by_name:
            oa = other.by_name[n] + d
            onames, od = other.pe.containing(oa)
            # and the initial bytes agree (a static laid out at another offset behind the name, e.g.
            # sTexture::Load's TexFormatTable behind TextureStages, has other bytes there)
            if n in onames and od == d:
                # window: up to 12 bytes before / 16 from a, inside the name's range on both sides
                lo = max(d - 12, 0)
                hi = d + 16
                for s_, base in ((side, a - d), (other, oa - d)):
                    nx = s_.pe.next_named(base)
                    if nx is not None:
                        hi = min(hi, nx - base)
                hi = max(hi, d + 1)
                if side.pe.read(a - d + lo, hi - lo) == other.pe.read(oa - d + lo, hi - lo):
                    key = t.new.by_name[n] + d
                    break
    cache[ck] = key
    return key


def insn_disp(side, pc):
    """The displacement of the memory operand of the instruction at pc (in the image), or None."""
    cache = side.__dict__.setdefault('_disp', {})
    if pc not in cache:
        cache[pc] = None
        if side.in_image(pc):
            import capstone
            md = side.__dict__.get('_md')
            if md is None:
                md = side._md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
                md.detail = True
            for ins in md.disasm(side.pe.read(pc, 16) or b'', pc, 1):
                for op in ins.operands:
                    if op.type == capstone.x86.X86_OP_MEM and op.mem.disp:
                        cache[pc] = op.mem.disp & 0xffffffff
    return cache[pc]


def read_entries(t, side, rec):
    """(located {(loc, size): value key}, constants {(size, value key)}, unnamed data {(size, value key)})
    of one side's input reads.  A read outside the images by an instruction whose displacement is an
    image datum G ([reg + G] with an index far out of G's range: a generated slot number into a static
    table) is located as (G by name, offset), as the two builds place G at different addresses."""
    loc, const, anon = {}, set(), set()
    iat = side.pe.iat
    pcs = rec.get('read_pcs') or {}
    for (a, n), v in rec.get('reads', {}).items():
        if not side.in_image(a) and (a, n) in pcs:
            d = insn_disp(side, pcs[(a, n)])
            if d is not None and side.in_image(d) and not side.pe.is_code(d):
                g = data_key(t, side, d) if side.pe.section_of(d) and side.pe.section_of(d)[3] & SCN_WRITE \
                    else None
                if g is not None:
                    # (the value is not compared: the bytes there are generated per real address)
                    loc[(('rel', g, (a - d) & 0xffffffff), n)] = None
                    continue
        # outside the images both sides start from the same bytes: raw values (a random dword that
        # happens to look like an image address must not be translated)
        vk = read_value_key(t, side, n, v) if side.in_image(a) else v
        if NEW_ONLY_RANGES and side is t.new and v == 0 and any(lo <= a and a + n <= hi for lo, hi in NEW_ONLY_RANGES):
            READSTATS['new_only'] += 1
            continue
        if NEW_ONLY_DATA and side is t.new and side.in_image(a) and v == 0:
            names, d = side.pe.containing(a)
            if names & NEW_ONLY_DATA and 0 <= d and d + n <= 4:
                READSTATS['new_only'] += 1
                continue
        if side.in_image(a):
            if a in iat:
                loc[(('iat', iat[a]), n)] = None
                continue
            s = side.pe.section_of(a)
            if s is None or not s[3] & SCN_WRITE:
                const.add((n, vk))
                continue
            k = data_key(t, side, a)
            if k is None:
                anon.add((n, vk))
                continue
            a = k
        loc[(a, n)] = vk
    return loc, const, anon


def read_label(t, side, rec, a, depth=0):
    """'Sym+0x10' for image addresses, 'arg1+0x8', 'ecx+0x4', '[ecx+0x4]+0x20' ... for generated memory."""
    if isinstance(a, tuple):
        if a[0] == 'rel':
            return '%s+0x%x (out of range)' % (read_label(t, side, rec, a[1], depth), a[2])
        return 'unnamed original 0x%08x' % a[1] if a[0] == 'orig' else '%s %s' % a
    if t.new.in_image(a):
        names, d = t.new.pe.containing(a)
        return '%s+0x%x' % (sorted(names)[0], d) if names else '0x%08x' % a
    bases = rec.setdefault('_bases', None)
    if bases is None:
        regs, args = rec.get('inputs') or ({}, [])
        bases = {}
        for i, v in enumerate(args):
            bases.setdefault(v, 'arg%d' % i)
        if 'ecx' in regs:
            bases.setdefault(regs['ecx'], 'ecx')
        for (ra, n), v in sorted(rec.get('reads', {}).items(), key=lambda kv: (str(type(kv[0][0])), kv[0])):
            if n == 4 and v is not None and not (STACK_LO <= v < STACK_HI) and not side.in_image(v):
                bases.setdefault(v, ('read', ra))
        for k, v in sorted(regs.items()):
            if v >= 0x10000:
                bases.setdefault(v, k)
        rec['_bases'] = bases
        rec['_bkeys'] = sorted(bases)
    keys = rec['_bkeys']
    i = bisect.bisect_right(keys, a) - 1
    if i >= 0 and a - keys[i] < 0x1000 and depth < 3:
        b = bases[keys[i]]
        if isinstance(b, tuple):
            ra = b[1]
            inner = read_label(t, side, rec, t.orig_to_new(ra) if side is t.orig else ra, depth + 1)
            b = '[%s]' % inner
        return '%s+0x%x' % (b, a - keys[i]) if a != keys[i] else b
    return '0x%08x' % a


def read_summary(stats=None):
    s = READSTATS if stats is None else stats
    if not READS:
        return 'reads NOT compared'
    text = 'reads compared: %d located, %d width-tolerated, %d plain constants one side only' % (
        s['located'], s['width'], s['const_soft'])
    if NEW_ONLY_DATA:
        text += ', %d zero reads of new-only data (%s) not compared' % (s.get('new_only', 0),
                                                                         ','.join(sorted(NEW_ONLY_DATA)))
    return text


def compare_reads(t, ra, rb, stats=None):
    """[difference text] of the two sides' input reads (see the section comment)."""
    stats = READSTATS if stats is None else stats
    la, ca, na = read_entries(t, t.orig, ra)
    lb, cb, nb = read_entries(t, t.new, rb)
    diffs = []
    if ra.get('read_overflow') or rb.get('read_overflow'):
        stats['overflow'] += 1
        return ['reads: more than %d locations recorded (raise MAX_READS)' % MAX_READS]
    stats['located'] += len(la)

    def cover(d):
        c = set()
        for (a, n) in d:
            if isinstance(a, int):
                c.update(range(a, a + n))
        return c
    cva, cvb = cover(la), cover(lb)
    starts = {}
    for side_, d_ in (('a', la), ('b', lb)):
        starts[side_] = sorted((b, m) for b, m in d_ if isinstance(b, int))

    def contains_one(a, n, st):         # does [a, a+n) contain a whole read of the other side?
        i = bisect.bisect_left(st, (a, 0))
        while i < len(st) and st[i][0] < a + n:
            if st[i][0] + st[i][1] <= a + n:
                return True
            i += 1
        return False
    bad = []
    for mine, other, cov, who, ost in ((la, lb, cvb, 'original', starts['b']), (lb, la, cva, 'new', starts['a'])):
        for (a, n), vk in sorted(mine.items(), key=lambda kv: str(kv[0])):
            if (a, n) in other:
                continue
            if isinstance(a, int) and (all(x in cov for x in range(a, a + n)) or contains_one(a, n, ost)):
                stats['width'] += 1
                continue
            r = ra if who == 'original' else rb
            pc = ''
            if r.get('read_pcs'):           # EMUCHECK_READPC=1: the instruction (raw address of that side)
                raw = [k_ for k_ in r['reads'] if k_[1] == n and
                       (k_[0] == a or (who == 'original' and t.orig.in_image(k_[0]) and data_key(t, t.orig, k_[0]) == a))]
                pc = ' (at 0x%08x)' % r['read_pcs'][raw[0]] if raw and raw[0] in r['read_pcs'] else ''
            bad.append('%d-byte read of %s by the %s only%s' % (n, read_label(t, t.orig if who == 'original'
                                                                            else t.new, r, a), who, pc))
    for key in sorted(set(la) & set(lb), key=str):
        if la[key] != lb[key] and la[key] is not None and lb[key] is not None:
            a, n = key
            u, w = la[key], lb[key]
            bad.append('%d-byte read of %s: original %s, new %s' % (
                n, read_label(t, t.new, rb, a), hex(u) if isinstance(u, int) else u,
                hex(w) if isinstance(w, int) else w))
    for (n, vk) in sorted(ca ^ cb, key=str):
        if isinstance(vk, tuple) or vk == 'stack':
            bad.append('read-only %d-byte pointer %s read by the %s only' % (n, vk, 'original' if (n, vk) in ca
                                                                              else 'new'))
        else:
            stats['const_soft'] += 1
    for (n, vk) in sorted(na ^ nb, key=str):
        bad.append('%d-byte read of unnamed image data (value %s) by the %s only' % (
            n, hex(vk) if isinstance(vk, int) else vk, 'original' if (n, vk) in na else 'new'))
    if bad:
        diffs.append('reads (%d): %s%s' % (len(bad), '; '.join(bad[:4]), ' ...' if len(bad) > 4 else ''))
    return diffs


# --------------------------------------------------------------------------- comparison
def _f32(v):
    return struct.unpack('<f', struct.pack('<I', v & 0xffffffff))[0]


def close(a, b, ftol):
    if a == b:
        return True
    if not ftol:
        return False
    if isinstance(a, float) or isinstance(b, float):
        x, y = float(a), float(b)
    else:
        x, y = _f32(a), _f32(b)
    if math.isnan(x) and math.isnan(y):
        return True
    if not (math.isfinite(x) and math.isfinite(y)):
        return False
    return abs(x - y) <= ftol * max(abs(x), abs(y), 1e-30)


# String literals by content (p3): see Translator.literal_to_new.  EMUCHECK_LITERALS=0 turns it off.
LITERALS = os.environ.get('EMUCHECK_LITERALS', '1') != '0'


def _readonly_data(side, va):
    s = side.pe.section_of(va)
    return s is not None and not s[3] & (SCN_WRITE | 0x20000000)


def _c_string(side, va):
    """The NUL-terminated printable string at va (with its NUL; 2+ characters), or None.  A 1-character
    literal ("N", "E" ... of EnvSim::BeforeRender, p4b 2026-11-23) only in its own NUL-padded 4-aligned slot
    (char, NUL, NUL, NUL): then the 4 bytes are returned and literal_to_new accepts 4-aligned matches only
    (a lone printable byte inside binary data, e.g. a double's last byte, is never 4-aligned with 3 NULs
    after it, or is the int / float constant of those same bytes)."""
    b = side.pe.read(va, 1024) or b''
    n = b.find(b'\0')
    if n == 1 and va % 4 == 0 and b[1:4] == b'\0\0\0' and 32 < b[0] < 127:
        return b[:4]
    if n < 2 or not all(32 <= c < 127 or c in (9, 10, 13) for c in b[:n]):
        return None
    return b[:n + 1]


class Translator:
    """Image addresses of the original -> our address (by name + offset); others unchanged."""

    def __init__(self, orig, new):
        self.orig, self.new = orig, new

    def orig_to_new(self, va):
        if not self.orig.in_image(va):
            return va
        names, d = self.orig.pe.containing(va)
        hit = None
        for n in sorted(names):
            if n in self.new.by_name:
                hit = self.new.by_name[n] + d
                break
        if LITERALS and _readonly_data(self.orig, va):
            lit = self.literal_to_new(va, hit)
            if lit is not None:
                return lit
        return hit if hit is not None else ('orig', va)

    def literal_to_new(self, va, hit=None):
        """Our address of the string literal the original's read-only pointer va points at (p3, 2026-11-21:
        the originals' literals are unnamed, or named after an unrelated neighbour such as __imp__chdir+NNN,
        so name + offset lands elsewhere and sprintf / GetPrivateProfileString arguments failed falsely).
        The NUL-terminated printable bytes at va (2 or more) are looked up in our read-only data: the
        name + offset translation `hit` when it holds the same bytes, else the first WHOLE literal with them
        (preceded by a NUL, else 4-aligned and preceded by a non-text byte, else 4-aligned at all: the tail
        of a longer string only when nothing better exists).
        None when va is no string or ours has none."""
        cache = self.__dict__.setdefault('_lits', {})
        if va in cache:
            return cache[va]
        s = _c_string(self.orig, va)
        res = None
        if s is not None:
            if hit is not None and _readonly_data(self.new, hit) and self.new.pe.read(hit, len(s)) == s:
                res = hit
            else:
                for sec in self.new.pe.sections:
                    if sec[3] & (SCN_WRITE | 0x20000000):
                        continue
                    data = self.new.pe.raw[sec[4]:sec[4] + min(sec[5], sec[2])]
                    cands, i = [], data.find(s)
                    while i >= 0:
                        cands.append(i)
                        i = data.find(s, i + 1)
                    if len(s) == 4 and s[1:] == b'\0\0\0':      # a 1-character literal: its own slot only
                        cands = [c for c in cands if (sec[1] + c) % 4 == 0]
                    # (a literal right after binary data whose last byte is printable, e.g. SimData's
                    # "EditorParams" after the double 100.0 (last byte '@'), p3: the 4-aligned occurrence)
                    best = [c for c in cands if c == 0 or data[c - 1] == 0] or \
                        [c for c in cands if (sec[1] + c) % 4 == 0 and not (32 <= data[c - 1] < 127)] or \
                        [c for c in cands if (sec[1] + c) % 4 == 0]
                    if best:
                        res = sec[1] + best[0]
                        break
        cache[va] = res
        return res

    def value(self, side, v):
        if STACK_LO <= v < STACK_HI:
            return 'stack'
        if side is self.orig:
            return self.orig_to_new(v)
        return v


def _stab_keep(c):
    return not any(STAB_CALLS.search(n) for n in c['callee'])


def compare(t, ra, rb, ret_kind, ftol):
    """[difference text] and the number of float-tolerance acceptances."""
    diffs, nclose = _compare(t, ra, rb, ret_kind, ftol)
    if TRACE:
        trace({'k': 'cmp', 'fn': [ra.get('fn'), rb.get('fn')], 'in': _digest(ra.get('inputs')),
               'oa': str(ra.get('outcome')), 'ob': str(rb.get('outcome')), 'diffs': diffs, 'close': nclose})
    return diffs, nclose


def _compare(t, ra, rb, ret_kind, ftol):
    if STAB_OFF:            # --stab-off: the switch helpers' calls are not compared (older builds make them)
        ra = dict(ra, calls=[c for c in ra.get('calls', []) if _stab_keep(c)])
        rb = dict(rb, calls=[c for c in rb.get('calls', []) if _stab_keep(c)])
    diffs = []
    nclose = [0]

    def eq(a, b):
        if a == b:
            return True
        if close(a, b, ftol):
            nclose[0] += 1
            return True
        return False
    astray = [n_ for n_, r_ in (('original', ra), ('new', rb)) if 'stack astray' in str(r_.get('outcome'))]
    if astray:              # (never equal, never "both faulted": the input compared nothing; see emulate())
        return ['%s: %s' % (n_, (ra if n_ == 'original' else rb)['outcome']) for n_ in astray], 0
    if ra['outcome'] != rb['outcome']:
        return ['outcome: original %s, new %s' % (ra['outcome'], rb['outcome'])], 0
    if ra['outcome'] != 'return':
        return [], 0
    A, B = ra['regs'], rb['regs']
    if ret_kind in ('int', 'ptr', 'struct', None):
        va, vb = t.value(t.orig, A['eax']), t.value(t.new, B['eax'])
        if va != vb:
            diffs.append('return eax: original 0x%08x, new 0x%08x' % (A['eax'], B['eax']))
    elif ret_kind == 'bool' and (A['eax'] & 0xff) != (B['eax'] & 0xff):
        diffs.append('return al: original %d, new %d' % (A['eax'] & 0xff, B['eax'] & 0xff))
    elif ret_kind == 'short' and (A['eax'] & 0xffff) != (B['eax'] & 0xffff):
        diffs.append('return ax: original 0x%04x, new 0x%04x' % (A['eax'] & 0xffff, B['eax'] & 0xffff))
    elif ret_kind == 'int64' and (A['eax'], A['edx']) != (B['eax'], B['edx']):
        diffs.append('return edx:eax differs')
    elif ret_kind == 'float':
        if not eq(ra['st0'], rb['st0']) and not (math.isnan(ra['st0']) and math.isnan(rb['st0'])):
            diffs.append('return st0: original %r, new %r' % (ra['st0'], rb['st0']))
    for r in ('ebx', 'esi', 'edi', 'ebp'):
        if A[r] != B[r]:
            diffs.append('%s after return: original 0x%08x, new 0x%08x' % (r, A[r], B[r]))
    if A['esp'] != B['esp']:
        diffs.append('esp after return: original +%d, new +%d' % (A['esp'] - STACK_TOP, B['esp'] - STACK_TOP))
    if ra['fpu_top'] != rb['fpu_top']:
        diffs.append('x87 stack depth after return differs (TOP %d vs %d)' % (ra['fpu_top'], rb['fpu_top']))
    # memory: final bytes written outside the stack, in our address space
    wa = {}
    for a, v in ra['writes'].items():
        wa[t.orig_to_new(a)] = v
    wb = rb['writes']
    keys = set(wa) | set(wb)
    bad = []
    done = set()
    for k in sorted(keys, key=lambda x: (isinstance(x, tuple), x if not isinstance(x, tuple) else x[1])):
        if k in done:
            continue
        if wa.get(k) == wb.get(k):
            continue
        if isinstance(k, tuple):
            bad.append('write to unnamed original address 0x%08x' % k[1])
            continue
        base = k & ~3
        da = [wa.get(base + i) for i in range(4)]
        db = [wb.get(base + i) for i in range(4)]
        done.update(base + i for i in range(4))
        if None not in da and None not in db:
            xa, xb = (struct.unpack('<I', bytes(d))[0] for d in (da, db))
            if eq(xa, xb) or (t.orig.in_image(xa) and t.orig_to_new(xa) == xb):
                continue        # (a stored pointer into the image: compared by name + offset)
            bad.append('0x%08x: original 0x%08x, new 0x%08x' % (base, xa, xb))
        else:
            bad.append('0x%08x: written %s, %s' % (base, 'by the original' if None not in da else 'partly',
                                                    'by new' if None not in db else 'partly'))
    if bad:
        diffs.append('memory (%d): %s%s' % (len(bad), '; '.join(bad[:4]), ' ...' if len(bad) > 4 else ''))
    # calls
    ca, cb = ra['calls'], rb['calls']
    if len(ca) != len(cb):
        diffs.append('calls: original %d, new %d (%s / %s)' % (
            len(ca), len(cb), ' '.join(sorted(c['callee'])[0] for c in ca[:6]),
            ' '.join(sorted(c['callee'])[0] for c in cb[:6])))
    for i, (x, y) in enumerate(zip(ca, cb)):
        if not x['callee'] & y['callee']:
            diffs.append('call %d: original %s, new %s' % (i, sorted(x['callee'])[0], sorted(y['callee'])[0]))
            break
        xa, ya = x['args'], y['args']
        if x['counted'] != y['counted']:    # one side sized: the other's stack window, cut to that count
            k = len(xa) if x['counted'] else len(ya)
            win = (y if x['counted'] else x).get('stack')
            if win is not None and len(win) < k:
                diffs.append('call %d %s: %d arguments on one side, args unknown on the other' % (
                    i, sorted(x['callee'])[0], k))
            elif win is not None:
                if x['counted']:
                    ya = win[:k]
                else:
                    xa = win[:k]
        n = min(len(xa), len(ya))     # a count difference is reported below (p7: was an IndexError)
        if x['counted'] and y['counted'] and len(xa) != len(ya):
            diffs.append('call %d %s: %d vs %d arguments' % (i, sorted(x['callee'])[0], len(xa), len(ya)))
        for j in range(n):
            u, w = t.value(t.orig, xa[j]), t.value(t.new, ya[j])
            if u != w and not (isinstance(u, int) and isinstance(w, int) and eq(u, w)):
                diffs.append('call %d %s arg %d: original 0x%08x, new 0x%08x' % (
                    i, sorted(x['callee'])[0], j, xa[j], ya[j]))
        for r in ('ecx', 'edx'):
            if r in x and r in y:
                u, w = t.value(t.orig, x[r]), t.value(t.new, y[r])
                if u != w:
                    diffs.append('call %d %s %s: original 0x%08x, new 0x%08x' % (
                        i, sorted(x['callee'])[0], r, x[r], y[r]))
        for j in sorted(k_ for k_ in set(x.get('deref') or {}) | set(y.get('deref') or {}) if k_ < n):  # --deref
            if (x.get('deref') or {}).get(j) != (y.get('deref') or {}).get(j):
                diffs.append('call %d %s arg %d: the stack object it points to differs' % (
                    i, sorted(x['callee'])[0], j))
    if READS and 'reads' in ra and 'reads' in rb:
        diffs += compare_reads(t, ra, rb)
    if FPX:
        diffs += compare_fpx(ra, rb, ftol)
    return diffs, nclose[0]


# --------------------------------------------------------------------------- driver
def find_function(func, orig, new, image):
    """(original va, our va, symbol, report status) for FUNC (symbol or original address)."""
    want_va = None
    if re.fullmatch(r'(0x)?[0-9a-fA-F]{6,8}', func):
        want_va = int(func, 16)
    for p, rep in check_dll.select_reports(image):
        for f in rep['functions']:
            names = [f.get('symbol')] + list(f.get('aliases') or [])
            va = int(f['address'], 16)
            if (want_va is not None and va == want_va) or func in names:
                mine = next((new.by_name[n] for n in names if n and n in new.by_name), None)
                return va, mine, f.get('symbol'), f.get('status')
    if func in orig.by_name and func in new.by_name:
        return orig.by_name[func], new.by_name[func], func, None
    return None, None, func, None


def signature_names(new):
    table = {}
    for va in new.code_starts:
        if not new.in_image(va):
            continue
        sig = new.signature(va)
        if len(sig) == 16 and sig.strip(b'\0\xcc'):
            table.setdefault(sig, set()).update(new.pe.names[va])
    def lookup(side, va):
        names = table.get(side.signature(va))
        return {'~' + n for n in names} | set(names) if names else set()
    return lookup


def run(func, new_dll, orig_dll, image='kernel', new_map=None, cases=200, seed=1, args_spec='', ecx_spec='',
        ret='auto', ftol=0.0, fill='mixed', max_insns=200000, pops=None, fpcw=0x027f, show=3, log=print):
    """One check; fpcw a control word, a tuple / comma list or 'std' (STANDARD_FPCWS: one run each, the result
    their sum, 'fpcws' lists them).  EMUCHECK_FPCW overrides fpcw."""
    env = os.environ.get('EMUCHECK_FPCW')
    fps = parse_fpcws(env) if env else parse_fpcws(fpcw)
    if isinstance(fps, int):
        return _run1(func, new_dll, orig_dll, image, new_map, cases, seed, args_spec, ecx_spec, ret, ftol, fill,
                     max_insns, pops, fps, show, log)
    tot = None
    for cw in fps:
        r = _run1(func, new_dll, orig_dll, image, new_map, cases, seed, args_spec, ecx_spec, ret, ftol, fill,
                  max_insns, pops, cw, show, log)
        r['fpcw'] = '0x%04x' % cw
        if tot is None:
            tot = dict(r, fpcws=[], runs=[])
            for k in ('cases', 'equal', 'close', 'timeout', 'fault', 'different', 'bytes_written', 'calls_seen'):
                tot[k] = 0
            tot['examples'] = []
        for k in ('cases', 'equal', 'close', 'timeout', 'fault', 'different', 'bytes_written', 'calls_seen'):
            tot[k] += r.get(k, 0)
        tot['examples'] += [dict(e, fpcw=r['fpcw']) for e in r['examples']]
        tot['fpcws'].append(r['fpcw'])
        tot['runs'].append({k: r.get(k) for k in ('fpcw', 'equal', 'close', 'timeout', 'fault', 'different', 'ok')})
    tot['ok'] = all(x['ok'] for x in tot['runs'])
    log('  all precisions (%s): %d cases, %d DIFFERENT -> %s' % (', '.join(tot['fpcws']), tot['cases'],
                                                                 tot['different'], 'PASS' if tot['ok'] else 'FAIL'))
    return tot


def _run1(func, new_dll, orig_dll, image, new_map, cases, seed, args_spec, ecx_spec, ret, ftol, fill, max_insns,
          pops, fpcw, show, log):
    tmp = tempfile.mkdtemp(prefix='emucheck_')
    try:
        copy = os.path.join(tmp, os.path.basename(orig_dll))
        shutil.copyfile(orig_dll, copy)            # the original is used only through this copy
        orig = Side('original', copy, image=image)
        new = Side('new', new_dll, map_path=new_map or os.path.splitext(new_dll)[0] + '.map')
        place_fixed((orig, new))                        # (sh3.exe: the stubs above the image)
        for name, ova_, nva_ in NAMES:                  # --name
            for s, va_ in ((orig, ova_), (new, nva_)):
                s.pe.add_name(va_, name)
                s.by_name.setdefault(name, va_)
        if PAIR_STATICS:                                 # --pair-statics
            log('  %d unnamed statics paired by the MATCH functions\' operands' % pair_statics(orig, new, image))
        opts = {'fill': fill, 'max_insns': max_insns, 'pops': dict(pops or {}), 'fpcw': fpcw}
        for i, (target, iface) in enumerate(COMS):       # --com (adds SETS / RET_OF / OVERLAYS / pops)
            log('  fake %s at 0x%08x for %s' % (iface, add_com(target, iface, i, opts), target))
        for s in (orig, new):
            buf = bytearray(s.hi - s.lo)
            hdr = s.pe.raw[:PAGE]
            buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
            for name, va, vsize, ch, rawp, rawn in s.pe.sections:
                data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
                buf[va - s.lo:va - s.lo + len(data)] = data
            for slot, name in s.pe.iat.items():      # bind the IAT to the fake import targets
                struct.pack_into('<I', buf, slot - s.lo, imp_target(name))
            for name, off, val, size in SETS:        # --set / --com: initial values of named data
                if name not in s.by_name:
                    raise SystemExit('emucheck: --set %s: not known on the %s side' % (name, s.label))
                o = s.by_name[name] + off - s.lo
                buf[o:o + size] = (val & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
            s.image_bytes = bytes(buf)
        NEW_ONLY_RANGES[:] = []
        if STAB_OFF:                                     # --stab-off: our switch statics 0, their reads not compared
            NEW_ONLY_RANGES[:] = stab_off_setup(new)
            buf = bytearray(new.image_bytes)
            for lo_, hi_ in NEW_ONLY_RANGES:
                if (lo_, hi_) and hi_ - lo_ == 4:       # (the switch statics; g_cp stays as in the image: zero)
                    buf[lo_ - new.lo:hi_ - new.lo] = b'\0\0\0\0'
            new.image_bytes = bytes(buf)
        orig.sig_names = signature_names(new)
        orig.lib_peer = (new, new.lib_names)
        ova, nva, sym, status = find_function(func, orig, new, image)
        if ova is None or nva is None:
            raise SystemExit('emucheck: %s not found (original %s, new %s)' % (
                func, ova and hex(ova), nva and hex(nva)))
        oend, nend = orig.extent(ova), new.extent(nva)
        rkind = name_info(sym)[0] if ret == 'auto' else (None if ret == 'unknown' else ret)
        FOLLOW_RANGES.clear()
        for f in FOLLOW_SYMS:                            # --follow SYM | ORIGVA=NEWVA
            if '=' in f:
                fo, fn = (int(x, 16) for x in f.split('='))
            else:
                fo, fn, _, _ = find_function(f, orig, new, image)
                if fo is None or fn is None:
                    raise SystemExit('emucheck: --follow %s not found (original %s, new %s)' % (
                        f, fo and hex(fo), fn and hex(fn)))
            FOLLOW_RANGES.setdefault(orig.label, []).append((fo, orig.extent(fo)))
            FOLLOW_RANGES.setdefault(new.label, []).append((fn, new.extent(fn)))
            log('  following %s: original 0x%08x, new 0x%08x' % (f, fo, fn))
        log('emucheck %s  original 0x%08x (%d bytes) / new 0x%08x (%d bytes), report status %s, return %s, '
            'fpcw 0x%04x%s' % (sym, ova, oend - ova, nva, nend - nva, status, rkind, fpcw,
                               ', stab-off (%d statics)' % len(NEW_ONLY_RANGES) if STAB_OFF else ''))
        t = Translator(orig, new)
        for k in READSTATS:
            READSTATS[k] = 0
        ARGSTATS.clear()
        res = {'function': sym, 'original': '%08x' % ova, 'new': '%08x' % nva, 'status': status,
               'fpcw': '0x%04x' % fpcw, 'stab_off': STAB_OFF, 'cases': cases, 'seed': seed, 'equal': 0, 'close': 0, 'timeout': 0, 'fault': 0, 'different': 0,
               'examples': []}
        for case in range(cases):
            regs, args = make_inputs(seed, case, args_spec, ecx_spec)
            if FIXED_REGS:                               # --reg R=SPEC
                rng_ = random.Random(seed * 104729 + case)
                for r_, spec in FIXED_REGS.items():
                    regs[r_] = int(spec, 0) & 0xffffffff if re.fullmatch(r'0x[0-9a-fA-F]+|\d+', spec) else \
                        gen_value(rng_, spec)
            ra = emulate(orig, ova, oend, regs, args, seed, case, opts)
            rb = emulate(new, nva, nend, regs, args, seed, case, opts)
            diffs, nclose = compare(t, ra, rb, rkind, ftol)
            res['bytes_written'] = res.get('bytes_written', 0) + len(ra['writes'])
            res['calls_seen'] = res.get('calls_seen', 0) + len(ra['calls'])
            if diffs:
                res['different'] += 1
                if len(res['examples']) < show:
                    res['examples'].append({'case': case, 'diffs': diffs})
                    log('  case %d DIFFERENT: %s' % (case, ' | '.join(diffs)))
            elif ra['outcome'] == 'timeout':
                res['timeout'] += 1
            elif ra['outcome'] != 'return':
                res['fault'] += 1
                if res['fault'] == 1:
                    log('  case %d: both %s' % (case, ra['outcome']))
            elif nclose:
                res['close'] += 1
            else:
                res['equal'] += 1
        res['ok'] = res['different'] == 0 and (res['equal'] + res['close']) > 0 and not timeouts_fail(res['timeout'])
        res['reads'] = dict(READSTATS) if READS else None
        res['call_args'] = dict(ARGSTATS, unknown_names=dict(ARGSTATS.get('unknown_names', {})),
                                argc=ARGC)
        res['fpx'] = FPX
        log('  %d cases: %d equal, %d equal within ftol %g, %d both timed out, %d both faulted, %d DIFFERENT'
            ' -> %s  (original side: %d bytes written, %d calls in all cases; %s; %s, both sides)' % (
                cases, res['equal'], res['close'], ftol, res['timeout'], res['fault'], res['different'],
                'PASS' if res['ok'] else 'FAIL', res.get('bytes_written', 0), res.get('calls_seen', 0),
                read_summary(), argc_summary() + ('; x87 value multiset compared' if FPX else '')))
        return res
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def _argc_note(res):
    """The evidence line's call-argument part (emufix): '' for a run without the sizing (old harnesses)."""
    ca = res.get('call_args')
    if not ca or not ca.get('argc'):
        return ''
    unk = ca.get('unknown', 0) + ca.get('varargs', 0)
    return '; call args sized' + (' (%d calls args unknown: %s)' % (unk, ' '.join(sorted(ca['unknown_names'])[:3]))
                                  if unk else '') + ('; x87 value multiset compared' if res.get('fpx') else '')


def record(image, res, note):
    path = os.path.join(HERE, 'data', 'func_eq', image + '.json')   # (the reconstruction's are in re/archive)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = json.load(open(path)) if os.path.exists(path) else {}
    e = data.setdefault(res['original'], {'symbol': res['function'], 'evidence': []})
    e['evidence'] = [x for x in e.get('evidence', []) if not x.startswith('emucheck')]
    fp = ', fpcw ' + '/'.join(res.get('fpcws') or [res.get('fpcw', '0x027f')]) + \
        (', stab-off' if res.get('stab_off') else '')
    e['evidence'].append('emucheck %s: %d cases (seed %d%s%s), %d equal, %d within ftol, %d timeout, %d fault, '
                         '0 different%s' % (datetime.date.today().isoformat(), res['cases'], res['seed'],
                                            (', ' + note) if note else '', fp, res['equal'], res['close'],
                                            res['timeout'], res['fault'],
                                            ('; memory reads compared' if res.get('reads') else '') +
                                            _argc_note(res)))
    with open(path, 'w', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')
    return path


def configure(a):
    """The generic harness options of main()'s namespace into the module tables."""
    global DEREF, PAIR_STATICS, FPX
    if getattr(a, 'fpx', False):
        FPX = True
    DLL_DIRS[:] = list(a.dlls) or [os.path.dirname(os.path.dirname(os.path.abspath(a.new)))]
    FOLLOW_SYMS[:] = list(a.follow)
    for spec in a.set:
        lhs, rhs = spec.split('=', 1)
        off, size = 0, 4
        if '+' in lhs:
            lhs, o = lhs.rsplit('+', 1)
            off = int(o, 0)
        if ':' in rhs:
            rhs, s = rhs.split(':')
            size = int(s)
        SETS.append((lhs, off, int(rhs, 0), size))
    for spec in a.mem:
        ad, h = spec.split('=', 1)
        OVERLAYS[int(ad, 16) if not ad.lower().startswith('0x') else int(ad, 0)] = bytes.fromhex(h)
    for spec in a.name:
        n, v = spec.split('=', 1)
        o, w = v.split(',')
        NAMES.append((n, int(o, 16), int(w, 16)))
    for spec in a.reg:
        r, v = spec.split('=', 1)
        FIXED_REGS[r.lower()] = v
    for spec in a.ret_of:
        n, v = spec.rsplit('=', 1)
        RET_OF[n] = int(v, 0) & 0xffffffff
    for spec in a.code:
        n, h = spec.rsplit('=', 1)
        INTRINSICS[n] = bytes.fromhex(h)
    for spec in a.com:
        t, i = spec.rsplit('=', 1)
        COMS.append((t, i))
    DEREF = a.deref
    PAIR_STATICS = a.pair_statics


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('func')
    ap.add_argument('--new', default=os.path.join(toolpaths.BUILD, 'kernel', 'Kernel.dll'),
                    help='our build (build_kernel.py OUT\\Kernel.dll; its .map next to it)')
    ap.add_argument('--map')
    ap.add_argument('--original', help='the original DLL (default: build_kernel.py\'s recipe)')
    ap.add_argument('--image', default='kernel')
    ap.add_argument('--cases', type=int, default=200)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--args', default='')
    ap.add_argument('--ecx', default='')
    ap.add_argument('--ret', default='auto',
                    choices=['auto', 'void', 'int', 'bool', 'short', 'int64', 'float', 'ptr', 'struct', 'unknown'])
    ap.add_argument('--ftol', type=float, default=0.0)
    ap.add_argument('--fill', default='mixed', choices=['mixed', 'floats'])
    ap.add_argument('--fpcw', type=parse_fpcws, default=0x027f,
                    help='x87 control word(s): 0x037f (64-bit, the game), 0x027f (default), 0x007f, a comma list, '
                         'or std = %s (EMUCHECK_FPCW overrides)' % ', '.join('0x%04x' % x for x in STANDARD_FPCWS))
    ap.add_argument('--stab-off', action='store_true',
                    help='the stage-2 switches off on our side, their check artefacts not compared '
                         '(EMUCHECK_STAB_OFF=1; docs/stability/FLOAT_RESTORE.md)')
    ap.add_argument('--max-insns', type=int, default=200000)
    ap.add_argument('--timeout-ok', metavar='REASON',
                    help='inputs that time out on both sides do not fail the check (the recorded reason why '
                         'they cannot be bounded to complete); without it any such input is a failure')
    ap.add_argument('--pop', action='append', default=[], help='ADDR=N: callee-pop bytes of an indirect target')
    ap.add_argument('--show', type=int, default=3)
    ap.add_argument('--record', action='store_true')
    ap.add_argument('--json')
    ap.add_argument('--new-only-data', default='',
                    help='NAME[,NAME]: our data that has no original counterpart; zero reads of it by the new '
                         'side are not compared (see NEW_ONLY_DATA)')
    # generic harness options (s1a, 2026-11-21; see "Harness options" in the docstring)
    ap.add_argument('--dlls', action='append', default=[], metavar='DIR',
                    help='our builds of the other game DLLs (DIR\\X.dll or DIR\\<image>\\X.dll): callee pops of '
                         'their imports (default: the directory above --new\'s, as build_all_dlls.py lays out)')
    ap.add_argument('--follow', action='append', default=[], metavar='SYM',
                    help='a callee executed for real on both sides (symbol, or ORIGVA=NEWVA)')
    ap.add_argument('--set', action='append', default=[], metavar='NAME[+OFF]=VALUE[:SIZE]',
                    help='initial value of named image data on both sides')
    ap.add_argument('--mem', action='append', default=[], metavar='ADDR=HEX', help='fixed bytes in generated memory')
    ap.add_argument('--name', action='append', default=[], metavar='NAME=ORIGVA,NEWVA',
                    help='name an unnamed static on both sides (reads / writes then compare by name)')
    ap.add_argument('--pair-statics', action='store_true',
                    help='name the unnamed statics the MATCH functions refer to, on both sides')
    ap.add_argument('--reg', action='append', default=[], metavar='R=SPEC',
                    help='input register: a number or a value class (p, f:LO:HI, i:LO:HI, x, z, k:V)')
    ap.add_argument('--ret-of', action='append', default=[], metavar='NAME=VALUE',
                    help='a stubbed callee (by name, imp:DLL!NAME or indirect:0xADDR) returns VALUE in eax')
    ap.add_argument('--code', action='append', default=[], metavar='NAME=HEX',
                    help='real x86 code run instead of a stub for that callee (recorded without arguments)')
    ap.add_argument('--com', action='append', default=[], metavar='TARGET=IFACE',
                    help='a fake COM object of an SDK interface (methods IFACE::Method with the header\'s pops) '
                         'in the global TARGET, or returned by ret:CALLEE (e.g. ret:imp:d3d9.dll!Direct3DCreate9)')
    ap.add_argument('--fpx', action='store_true',
                    help='also compare the x87 value multiset (every fst/fist value and fcom operand pair; '
                         'EMUCHECK_FPX=1)')
    ap.add_argument('--deref', type=int, default=0, metavar='N',
                    help='compare the first N bytes of every stack object passed to a callee by pointer')
    a = ap.parse_args(argv)
    global STAB_OFF, TIMEOUT_OK
    TIMEOUT_OK = a.timeout_ok
    if a.stab_off:
        STAB_OFF = True
    NEW_ONLY_DATA.update(n for n in a.new_only_data.split(',') if n)
    configure(a)
    orig = a.original
    if not orig:
        import dll_recipes
        orig = dll_recipes.RECIPES[a.image]['original'] if a.image in dll_recipes.RECIPES else None
    if not orig or not os.path.exists(a.new):
        ap.error('need --original and an existing --new build')
    pops = {int(k, 16): int(v, 0) for k, v in (p.split('=') for p in a.pop)}
    res = run(a.func, a.new, orig, a.image, a.map, a.cases, a.seed, a.args, a.ecx, a.ret, a.ftol, a.fill,
              a.max_insns, pops, a.fpcw, a.show)
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(res, f, indent=1)
    if a.record:
        if not res['ok']:
            print('not recorded: the check did not pass')
        elif res['status'] == 'MATCH':
            print('not recorded: the function is a MATCH (FUNC-EQ is for DIFF functions)')
        else:
            note = ', '.join(x for x in ['args ' + a.args if a.args else '', 'ftol %g' % a.ftol if a.ftol else '']
                             if x)
            print('recorded in %s' % record(a.image, res, note))
    return 0 if res['ok'] else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
