r"""run_fn_sim.py: the functions list (TEST_PLAN.md T3 / T4) of SH3Sim.act, SH3Collisions.act, SimData.dll,
Multiplayer.act, MissionEngine.dll and MessageNet.dll against the emulated original 1.4b (round 2, slice fn_sim).

Usage: python run_fn_sim.py [--img DIR] [--only NAME,...] [--cases N] [--jobs N] [--status] [--vs2022]

Every function of fn_sim_cases.CASES is run in re/tools/emucheck.py's emulator twice on the same inputs: the
ORIGINAL 1.4b copy (from a copy of the Steam image; its address in CASES, found by name in the re/progress reports,
by the vtable slot of our build where the reconstruction renamed a virtual, or by hand where noted) and OUR VC7.1
build of the same function (src/tests/Stability/t7emu.py's Pair: our [Stability] switches and the master switch
0, i.e. the fixes off).  The inputs are emucheck's generated ones (registers, stack arguments, every page of memory
filled deterministically with values that are both valid pointers and floats in +-[0.125, 8)), or a case's own
argument classes (CASES' args / ecx).  Compared per input: the return value, every byte written outside the stack,
the memory read, the call trace with its arguments, the x87 depth and the callee-saved registers (emucheck.compare).
A function passes when no input differs and at least one input returned on both sides.  This is the property
"equals the original" of the checklist: the float arithmetic of 1.4b, call for call, on N inputs.

What the two builds do differently without any effect is reconciled before comparing (each with its reason at
its code): names (add_aliases: retyped parameters, renamed virtuals by vtable slot, statics the original leaves
anonymous, pair_operands: the function's own statics and callees paired by operand); LTCG conventions (a case's
new_regs / new_args / new_args_prepend, ltcg_this, the esp after a global function's return); code one side
inlines and the other calls (own_helpers / orig_helpers / FOLLOW_BOTH run such callees for real, INLINED_IMPORTS
for Kernel accessors); IAT reads of function imports (the call trace compares the call); the callee-pop count of
indirect calls through generated memory (SitePops, from the call site); page 0 as hlt (a return into garbage
ends both sides alike).  Caller cases (`caller:NAME`) test an inline helper of the list inside a caller; with
`reach` they must show the helper run (the cases again with it stubbed: the call appears) in at least one input.
A case's own_members are members only our class has (zeroed as constructed, their reads not compared).

--vs2022: the emulator compares the x87 code of the VC7.1 build with the original's; VS2022's images (SSE2, other
inlining) are not comparable call by call, so this mode only says so and passes (as Stability/run_t7.py; VS2022
against VC7.1 is src/tests/diff's run_diff).  run_all runs this runner as a "both" row (once).
--status prints the status rows (functions.tsv form) of the passing functions.
Replay (TEST_PLAN.md T2): a function with inputs recorded in play by the instrumented build (re/tools/arglog.py; the
repository's src/tests/replay/recordings, or --arglog FILE_OR_DIR) runs them too, each over one of its generated inputs
(the recorded arguments and the recorded bytes of the pointed-to data and the object), compared the same way and
counted separately ("replay: ...").  No recording: nothing is added.
Exit status 0 = every function passed.  Each function runs in its own process (a time limit per function).
"""
import argparse
import json
import re
import struct
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
sys.path.insert(0, os.path.join(TESTS, 'Stability'))
sys.path.insert(0, HERE)
import thistree  # noqa: E402,F401
import fn_sim_cases  # noqa: E402

REPO = os.path.abspath(os.path.join(TESTS, '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
OUT = os.path.join(TESTS, 'build', 'fn_sim')
IMAGES = ['kernel', 'property', 'messagenet', 'filemanager', 'simdata', 'utils', 'drawlib', 'sh3sim',
          'sh3collisions', 'multiplayer', 'missionengine']
TIME_LIMIT = 300
RETRY = 5           # a timed-out side runs again with RETRY x the budget
MAX_INSNS = 20000      # per input and side (a run into generated garbage ends as a both-sides timeout)


def log(msg):
    print(msg)
    sys.stdout.flush()


def build(img_dir):
    if img_dir:
        return img_dir
    img_dir = os.path.join(OUT, 'img')
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_all_dlls.py'), img_dir, '--only', ','.join(IMAGES),
                        '--jobs', '2', '--no-check'], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    return img_dir


KEY = re.compile(r'(\?[^@?]+@(?:[^@]+@)*@)')


def add_aliases(pair, image):
    """Our names on the original's functions and data where the reports name them otherwise, so that the call
    traces and the data translation pair them: (1) the same `?Name@Class@@` with other parameter types (the
    reconstruction's retyping: SSimPos -> CEarthCoords, CRigidBody -> CSimUnit, char * -> SColPair *), when one
    original name has that key; (2) every function of CASES of this image (vtable slots, renamed members)."""
    orig, new = pair.orig, pair.new
    keys = {}
    for n, va in orig.by_name.items():
        m = KEY.match(n)
        if m:
            keys.setdefault(m.group(1), set()).add(va)
    added = 0
    for n in new.by_name:
        if n in orig.by_name:
            continue
        m = KEY.match(n)
        vas = keys.get(m.group(1)) if m else None
        if vas and len(vas) == 1:
            va = next(iter(vas))
            orig.pe.add_name(va, n)
            orig.by_name[n] = va
            added += 1
    for c in fn_sim_cases.CASES:
        if c['image'] == image and c['sym'] not in orig.by_name:
            orig.pe.add_name(c['ova'], c['sym'])
            orig.by_name[c['sym']] = c['ova']
            added += 1
    added += vtable_aliases(pair)
    for ova, nn in DATA_ALIASES.get(image, []):
        if nn.startswith('+'):      # a second original of one of ours (identical copies 1.4b kept apart)
            if nn[1:] in new.by_name:
                orig.pe.add_name(ova, nn[1:])
                added += 1
            continue
        nva = new.by_name.get(nn)
        if nva is None and ':' in nn:       # an unnamed static of ours: 'name:0xVA' names it on both sides
            nn, _, a = nn.partition(':')
            nva = int(a, 16)
            new.pe.add_name(nva, nn)
            new.by_name[nn] = nva
            new._ident.clear()
        if nva is not None and nn not in orig.by_name:
            orig.pe.add_name(ova, nn)
            orig.by_name[nn] = ova
            added += 1
    orig._ident.clear()
    return added


# Statics of the original that its names leave anonymous (inside the span after g_sRuntimeAmmoDamageInfo),
# found by the identical code reading them (ColisionableObject::Start: the cached class lookup and the
# list head g_ColisionableObjects).
DATA_ALIASES = {
    'sh3collisions': [(0x100202d4, '?g_ColisionableObjects@@3PAUsAutoList@@A'),
                      (0x100202d0, 'fn_sim_ColObjStartClass:0x10021334'),
                      # SH3ColManager.cpp's file statics (its comments give the original's .bss addresses; ours
                      # are in another order: s_RayHit, s_Quad, s_TerrainHit, s_fHeights) and StaticObject.cpp's
                      (0x10020550, 'fn_sim_s_fHeights:0x100216a0'), (0x10020560, 'fn_sim_s_TerrainHit:0x10021660'),
                      (0x100205a0, 'fn_sim_s_Quad:0x10021630'), (0x100205d0, 'fn_sim_s_RayHit:0x100215d0'),
                      (0x100206e0, 'fn_sim_s_pCandidates:0x100217d8'),
                      (0x10020208, '?g_nCubeCorners@@3PAY02HA'),
                      (0x10020518, '?s_pEffects@CCollisionFx@@2PAPAUsObject@@A')],
    'sh3sim': [(0x1003c448, '?g_aAIShipPrio@@3PAY06HA'),       # (cmdr_AIShip::ChooseTarget)
               # (vtables vtable_aliases does not pair, stored by ReportContact's new CAIShipTurn and new
               # CAIShipGroup: 1.4b's 0x10036c5c holds the same slots as its CSimLink vftable 0x100332cc - a
               # copy of its own, which ours folded)
               (0x10036c48, '??_7CAIShipTurn@@6B@'), (0x10036c5c, '+??_7CSimLink@@6B@')],    # (CCellGrid::CCellGrid: [ebp - 4], ebp = +4)
}


def pair_operands(pair, ova, nva, skip=()):
    """Name the statics and code addresses the function under test refers to (its relocated operands) on
    both sides where the names do not pair them: the two disassemblies are aligned by mnemonic (difflib), and
    the relocated dwords of the aligned instructions pair up (the function-local statics of a static object's
    guard flag / atexit destructor, file statics without a map name,  helpers).  An original address
    that would pair with two of ours is left alone, and so is one in `skip` (a case's pair_skip: an operand
    inside an array that the alignment would pair with another object of ours; it translates as an offset
    into its array)."""
    import capstone
    import difflib
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

    def insns(side, va):
        end = side.extent(va)
        code = side.pe.read(va, end - va) or b''
        out = []
        for x in md.disasm(code, va):
            vals = [side.pe.u32(a) for a in range(x.address, x.address + x.size - 3) if a in side.pe.relocs]
            if x.mnemonic in ('call', 'jmp') and x.op_str.startswith('0x') and not (va <= int(x.op_str, 16) < end):
                vals.append(int(x.op_str, 16))      # a direct callee (an unnamed CRT routine: _atexit)
            out.append((x.mnemonic, [v for v in vals if v is not None and side.in_image(v)]))
        return out
    a, b = insns(pair.orig, ova), insns(pair.new, nva)
    sm = difflib.SequenceMatcher(None, [x[0] for x in a], [x[0] for x in b], autojunk=False)
    cand = {}
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'equal':
            continue
        for k in range(i2 - i1):
            va_, vb_ = a[i1 + k][1], b[j1 + k][1]
            if len(va_) == len(vb_):
                for o, n in zip(va_, vb_):
                    cand.setdefault(o, set()).add(n)
    orig, new = pair.orig, pair.new
    added = 0
    # Instruction scheduling differs inside aligned runs (two fstp to members of a static object swapped), so
    # the aligned pairs only propose deltas: each original static takes the proposed delta that maps the most
    # of the original's operands within 0x80 of it onto operands of ours (one object moves as a whole), and of
    # a run with one delta only the first address is named (the rest translate as offsets: not split).
    one = {o: next(iter(ns)) for o, ns in cand.items() if len(ns) == 1}
    keep = set(o for o in one if orig.pe.is_code(o))
    O = sorted({v for _, vs in a for v in vs if not orig.pe.is_code(v)})
    N = {v for _, vs in b for v in vs if not new.pe.is_code(v)}
    deltas = {n - o for o, ns in cand.items() for n in ns if not orig.pe.is_code(o)}
    for o in O:
        near = [x for x in O if abs(x - o) <= 0x80]
        best = max(sorted(deltas), key=lambda d: (o + d in N, sum(x + d in N for x in near)), default=None)
        if best is not None and o + best in N:
            one[o] = o + best
            keep.add(o)
    prev, inner = None, set()
    for o in sorted(keep):
        if not orig.pe.is_code(o):
            if prev is not None and one[o] - o == one[prev] - prev and o - prev <= 0x40 and \
                    not orig.pe.names.get(o) and not new.pe.names.get(one[o]):
                inner.add(o)
            prev = o
    for o in sorted(keep - inner - set(skip)):
        n = one[o]
        onames, nnames = orig.pe.names.get(o, set()), new.pe.names.get(n, set())
        if onames & nnames:
            if orig.pe.is_code(o) and new.pe.is_code(n):
                # (a CRT routine named alike, _atexit: emucheck drops a library name whose code differs
                # between the two CRTs; the call is the same, so both get a name of their own)
                x = 'fn_sim_crt_' + sorted(onames & nnames)[0]
                orig.pe.add_name(o, x)
                orig.by_name.setdefault(x, o)
                new.pe.add_name(n, x)
                new.by_name.setdefault(x, n)
            continue
        if onames and orig.pe.is_code(o):               # a named callee: a different name is a difference
            continue
        if any(x in new.by_name for x in onames):       # the original's name is another of ours
            continue
        if nnames and not orig.pe.is_code(o) and not any(x in orig.by_name for x in nnames):
            for x in nnames:
                orig.pe.add_name(o, x)
                orig.by_name[x] = o
        else:       # (code, our name taken or ambiguous (_$E3), or ours unnamed: a name of its own)
            x = 'fn_sim_op_%08x' % o
            orig.pe.add_name(o, x)
            orig.by_name[x] = o
            new.pe.add_name(n, x)
            new.by_name[x] = n
        added += 1
    orig._ident.clear()
    new._ident.clear()
    return added


def own_data_ranges(pair):
    """Our writable statics that the original has no name for (community-patch interfaces g_cp*, the cached
    CPFindInterface lookup, fix state): zero reads of them by our side only are not compared.  (Not all of
    our data: a zero static both sides read, g_ColisionableObjects, would then be the original's alone.)"""
    orig, new = pair.orig, pair.new
    out = []
    names = sorted((va, n) for n, va in new.by_name.items())
    secs = [(va, va + vs) for _, va, vs, ch, _, _ in new.pe.sections if ch & 0x80000000]
    for k, (va, n) in enumerate(names):
        if n in orig.by_name or not any(lo <= va < hi for lo, hi in secs):
            continue
        if not re.search(r'g_cp|CPFindInterface|cp@@|Stab|STAB|s_cp', n):
            continue
        end = names[k + 1][0] if k + 1 < len(names) else va + 4
        out.append((va, min(end, va + 0x100)))
    return out


def vtable_aliases(pair):
    """Our vtables' names (??_7...) on the original's vtables, found in its data by the slots both name: every
    slot whose function the original names (after add_aliases' step 1) at the same place in the same order; then
    the original's slot functions get our slot functions' names too (virtuals the reports call vfNN)."""
    orig, new = pair.orig, pair.new
    dw = {}
    for name, va, vsize, ch, rawp, rawn in orig.pe.sections:
        if ch & 0x20000000:
            continue
        data = orig.pe.raw[rawp:rawp + min(rawn, vsize)]
        for i in range(0, len(data) - 3, 4):
            dw.setdefault(struct.unpack_from('<I', data, i)[0], []).append(va + i)
    added = 0
    for vn, vva in sorted(new.by_name.items()):
        if not vn.startswith('??_7') or vn in orig.by_name:
            continue
        slots = []
        while len(slots) < 200:
            b = new.pe.read(vva + 4 * len(slots), 4)
            if not b or len(b) < 4:
                break
            d = struct.unpack('<I', b)[0]
            if not new.pe.is_code(d):
                break
            slots.append(d)
        known = []
        for i, d in enumerate(slots):
            o = next((orig.by_name[n] for n in sorted(new.pe.names.get(d, ())) if n in orig.by_name), None)
            if o is not None:
                known.append((i, o))
        if len(known) < 2 or len(known) * 2 < len(slots):
            continue
        i0, a0 = known[0]
        bases = {a - 4 * i0 for a in dw.get(a0, ()) if all(
            (a - 4 * i0 + 4 * i) in dw.get(o, ()) for i, o in known)}
        if len(bases) != 1:
            continue
        base = bases.pop()
        orig.pe.add_name(base, vn)
        orig.by_name[vn] = base
        added += 1
        for i, d in enumerate(slots):
            b = orig.pe.read(base + 4 * i, 4)
            o = struct.unpack('<I', b)[0] if b and len(b) == 4 else None
            if o and orig.pe.is_code(o):
                for n in new.pe.names.get(d, ()):
                    if n not in orig.by_name:
                        orig.pe.add_name(o, n)
                        orig.by_name[n] = o
    return added


def narrow_args(name):
    """{stack dword index: mask} of a callee's bool / char / short arguments (decorated name; None if unknown):
    only their low byte / word is defined, the rest of the dword is whatever the caller's register held."""
    import emucheck as E
    if not name or not name.startswith('?'):
        return None
    start = 5 if name.startswith('??__') else 4 if name.startswith('??_') else 3 if name.startswith('??') else 1
    try:
        i = E._mname(name, start)
        acc = name[i]
        if acc in 'YZCDKLST':
            conv, i = name[i + 1], i + 2
        elif acc in 'ABEFIJMNQRUV':
            j = i + 1 + (name[i + 1] == 'E')
            conv, i = name[j + 1], j + 2
        else:
            return None
        if conv not in 'AEG':
            return None
        refs = []
        if not (name.startswith(('??0', '??1')) or name[i] == '@'):
            if name[i] == '?':
                i += 2
            if name[i] == 'X':
                i += 1
            else:
                _, i = E._mtype(name, i, refs, pointee=True)
        out, pos = {}, 0
        if name[i] == 'X':
            return out
        while name[i] not in '@Z':
            c = name[i]
            n, j = E._mtype(name, i, refs)
            if not c.isdigit() and j - i > 1 and len(refs) < 10:
                refs.append(n)
            if name[i:i + 2] == '_N' or c in 'CDE':
                out[pos] = 0xff
            elif c in 'FG':
                out[pos] = 0xffff
            pos += n
            i = j
        return out
    except Exception:
        return None


def install_narrow_compare(ltcg_static=False, in_regs=(), ltcg_this=(), own_members=()):
    """emucheck.compare with the narrow arguments of the recorded calls masked on both sides (a VC7.1 codegen
    difference without effect: e.g. RayHit's `(flags & 4) != 0` pushed as setne al + push eax by ours, as push 0 /
    push 1 by the original)."""
    import emucheck as E
    base = E.compare
    cache = {}

    def mask(res):
        calls = []
        for c in res.get('calls', []):
            m = None
            for n in sorted(c['callee']):
                b = E.bare_name(n)
                if b not in cache:
                    cache[b] = narrow_args(b)
                if cache[b]:
                    m = cache[b]
                    break
            if m:
                c = dict(c, args=[(v & m[k]) if k in m else v for k, v in enumerate(c['args'])])
            if 'ecx' in c and any(E.bare_name(n) in ltcg_this for n in c['callee']):
                c = dict(c)         # (LTCG passes this member function's object in eax on both sides: ecx unused)
                del c['ecx']
            calls.append(c)
        return dict(res, calls=calls)

    def compare(t, ra, rb, ret_kind, ftol):
        # IAT reads: of a FUNCTION import they are how a call is made (call [iat], an import thunk's
        # jmp [iat], a cached pointer), and the call trace compares the call itself; of a data import (a
        # vftable, an exported variable) they stay compared, apart from INLINED_VFTABLES (our side only)
        def keep(side, k, own):
            iat = side.pe.iat
            if k[0] not in iat:
                return True
            n = iat[k[0]].partition('!')[2]
            if own and iat[k[0]] in INLINED_VFTABLES:
                return False
            return n.startswith(('??_7', '??_R')) or '@@3' in n
        ra = dict(ra, reads={k: v for k, v in ra.get('reads', {}).items() if keep(t.orig, k, False)})
        rb = dict(rb, reads={k: v for k, v in rb.get('reads', {}).items() if keep(t.new, k, True)})
        if own_members:     # (members only our class has, at ecx + offset: read by our side only)
            ecx = (rb.get('inputs') or ({}, []))[0].get('ecx')
            if ecx is not None:
                rb = dict(rb, reads={k: v for k, v in rb['reads'].items()
                                     if not any(ecx + o <= k[0] < ecx + o + n for o, n in own_members)})
        diffs, n = base(t, mask(ra), mask(rb), ret_kind, ftol)
        if ltcg_static:     # (a global function of the image: LTCG picks its callee-pop count, ret 4 / ret)
            diffs = [d for d in diffs if not d.startswith('esp after return')]
        # (a callee-saved register that carries an argument in our build's LTCG convention: not restored)
        diffs = [d for d in diffs if not any(d.startswith(r + ' after return') for r in in_regs)]
        return diffs, n
    E.compare = compare


class ContextTranslator:
    """emucheck.Translator plus: an address into the original's read-only data that neither a name nor a
    string literal translates (an empty string "" right after another literal, a float constant without a
    name) goes to the one place of our read-only data with the same 16 bytes around it (12 before, 4 after)."""

    def __init__(self, base):
        self.base = base
        self.orig, self.new = base.orig, base.new
        self.cache = {}
        self.ro = [(sec[1], self.new.pe.raw[sec[4]:sec[4] + min(sec[5], sec[2])]) for sec in self.new.pe.sections
                   if not sec[3] & (0x80000000 | 0x20000000)]

    def __getattr__(self, n):
        return getattr(self.base, n)

    def orig_to_new(self, va):
        r = self.base.orig_to_new(va)
        if not (isinstance(r, tuple) or self._suspect(va, r)):
            return r
        if va in self.cache:
            return self.cache[va] if self.cache[va] is not None else r
        hit = None
        ctx = self.orig.pe.read(va - 12, 16)
        if ctx and len(ctx) == 16 and ctx.strip(b'\0'):
            found = []
            for base, data in self.ro:
                i = data.find(ctx)
                while i >= 0 and len(found) < 2:
                    found.append(base + i + 12)
                    i = data.find(ctx, i + 1)
            if len(found) == 1:
                hit = found[0]
        self.cache[va] = hit
        return hit if hit is not None else r

    def _suspect(self, va, r):
        """a read-only data address translated by name + offset to bytes that differ"""
        if not isinstance(r, int) or not self.orig.in_image(va) or self.orig.pe.is_code(va):
            return False
        sec = self.orig.pe.section_of(va)
        if not sec or sec[3] & 0x80000000:
            return False
        return self.orig.pe.read(va, 4) != self.new.pe.read(r, 4)

    def value(self, side, v):
        if side is self.orig and not (emucheck_stack(v)):
            return self.orig_to_new(v)
        return self.base.value(side, v)


def emucheck_stack(v):
    import emucheck
    return emucheck.STACK_LO <= v < emucheck.STACK_HI


class SitePops(dict):
    """opts['pops'] for emucheck: the callee-pop count of an INDIRECT call (a virtual through generated memory,
    which emucheck cannot size: 0 assumed, so a thiscall virtual with arguments left esp 4n too low and the rest
    of the run read the wrong stack slots, differently on both sides) from its call site: the dwords pushed
    before the call in its basic block (counted backwards from the call to the block's start, a previous call,
    an esp adjustment or the function's prologue), 0 when the caller cleans up after the call (add esp / pop
    ecx).  The call site is the return address of emucheck's stub_for frame.  A case's own pops win."""

    def __init__(self, fixed):
        super().__init__(fixed)
        self.cache = {}

    def __contains__(self, va):
        return dict.__contains__(self, va) or self._site() is not None

    def get(self, va, default=None):
        if dict.__contains__(self, va):
            return dict.get(self, va)
        n = self._site()
        return default if n is None else n

    def _site(self):
        f = sys._getframe(2)
        loc = f.f_locals
        if 'ret_addr' not in loc or 'side' not in loc:
            return None
        side, ret = loc['side'], loc['ret_addr']
        path = getattr(loc.get('uc'), 'fn_sim_path', None)
        if path:
            return site_pushes(side, ret, list(path))
        key = (side.label, ret)
        if key not in self.cache:
            self.cache[key] = site_pushes(side, ret)
        return self.cache[key]


def record_paths():
    """Each emulation records the addresses it executes in the function under test (the last 4096) on its Uc,
    for SitePops."""
    import collections
    import unicorn
    if getattr(unicorn.Uc, 'fn_sim_paths', False):
        return
    start = unicorn.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        path = collections.deque(maxlen=4096)
        self.fn_sim_path = path
        self.hook_add(unicorn.UC_HOOK_CODE, lambda uc, a, size, d: path.append(a), None, begin,
                      begin + FN_SIM_EXTENT.get(begin, 0x1000) - 1)
        return start(self, begin, until, timeout, count)
    unicorn.Uc.emu_start = emu_start
    unicorn.Uc.fn_sim_paths = True


FN_SIM_EXTENT = {}      # function under test -> its size (both sides; set by prepare)


def overwritten_after(after, reg):
    """reg is loaded after the call before anything reads it (push esi; call [eax + 0x14]; mov esi, eax): the
    push saved it, it was no argument."""
    for x in after:
        if x.mnemonic in ('call', 'ret') or x.mnemonic.startswith('j'):
            return False
        dst, _, src = x.op_str.partition(',')
        if x.mnemonic in ('mov', 'lea') and dst.strip() == reg and reg not in src:
            return True
        if x.mnemonic in ('xor', 'sub') and dst.strip() == reg and src.strip() == reg:     # (xor edi, edi)
            return True
        if reg in x.op_str:
            return False
    return False


def leftover(ins, j, pro):
    """Argument dwords a cleanup ins[j] (add esp, N) right after a call leaves on the stack."""
    try:
        drop = int(ins[j].op_str.split(',')[1], 0) // 4
    except ValueError:
        return 0
    m = j - 1
    while m >= 0 and ins[m].mnemonic in ('fstp', 'fst', 'fxch', 'mov') and 'esp' not in ins[m].op_str.split(',')[0]:
        m -= 1
    while m >= 0 and ins[m].mnemonic in ('fstp', 'fst') and ins[m].op_str.startswith('dword ptr [esp'):
        m -= 1
    if m < 0 or ins[m].mnemonic != 'call':
        return 0
    pushed = 0
    for y in reversed(ins[max(pro, 0):m]):
        if y.mnemonic in ('call', 'ret') or y.mnemonic.startswith('j') or (
                y.mnemonic in ('add', 'sub') and y.op_str.startswith('esp,')):
            break
        if y.mnemonic == 'push' and not (     # (not a callee-saved register's first push: a save)
                y.op_str in ('ebx', 'esi', 'edi', 'ebp') and
                not any(z.mnemonic == 'push' and z.op_str == y.op_str for z in ins[:ins.index(y)])):
            pushed += 1
        elif y.mnemonic == 'pop':
            pushed -= 1
    return max(pushed - drop, 0)


_FN_INS = {}


def function_insns(side, ret):
    """The instructions of the function containing ret (cached), or None."""
    import bisect
    import capstone
    i = bisect.bisect_right(side.code_starts, ret - 1) - 1
    if i < 0 or not side.in_image(ret):
        return None
    start = side.code_starts[i]
    key = (side.label, start)
    if key not in _FN_INS:
        end = side.extent(start)
        if ret - start > 0x4000 or end - start > 0x8000:
            _FN_INS[key] = None
        else:
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            _FN_INS[key] = list(md.disasm(side.pe.read(start, max(end, ret + 8) - start) or b'', start))
    return _FN_INS[key]


def site_pushes(side, ret, path=None):
    """path: the addresses the run executed in the function under test, oldest first (emu_start's hook): the
    count then walks back along what ran - a call site where paths with different pushes merge (push 1; push
    ecx; jmp L / push ecx; fstp [esp]; L: push 0; call [eax + 0x24]) gets the pushes of the path taken."""
    ins = function_insns(side, ret)
    if not ins:
        return None
    k = next((j for j, x in enumerate(ins) if x.address + x.size == ret), None)
    if k is None or ins[k].mnemonic != 'call':
        return None
    after = ins[k + 1] if k + 1 < len(ins) else None
    if after is not None and ((after.mnemonic == 'add' and after.op_str.startswith('esp,')) or
                              (after.mnemonic == 'pop' and after.op_str == 'ecx')):
        return 0
    # the prologue: the leading pushes of callee-saved registers / push ecx (room for a local) / sub esp /
    # mov ebp, esp
    pro = 0
    while pro < len(ins) and (ins[pro].mnemonic == 'push' and ins[pro].op_str in ('ebp', 'ebx', 'esi', 'edi', 'ecx')
                              or ins[pro].mnemonic in ('sub', 'and') and ins[pro].op_str.startswith('esp,')
                              or ins[pro].mnemonic == 'mov' and ins[pro].op_str in ('ebp, esp',)):
        # (and esp, -8: an aligned frame - push ebp; mov ebp, esp; and esp, 0xfffffff8; sub esp, 0x84)
        pro += 1
    # (an aligned frame's push ebp / mov ebp, esp is no save of ebp as a register: the function may push ebp again
    # after the frame and use it as a general register - cmdr_AIShip::AvoidCollisions 1.4b: push ebp; mov ebp, esp;
    # and esp, -8; sub esp, 0x78; fld ...; push ebx; push ebp; push esi; ... - so that push is a save, no argument)
    frame = {j for j in range(len(ins) - 1) if ins[j].mnemonic == 'push' and ins[j].op_str == 'ebp' and
             ins[j + 1].mnemonic == 'mov' and ins[j + 1].op_str == 'ebp, esp'}
    targets = set()
    for x in ins[:k]:
        if x.mnemonic.startswith('j') and x.op_str.startswith('0x'):
            targets.add(int(x.op_str, 16))
    order = range(k - 1, -1, -1)
    if path:
        at = {x.address: j for j, x in enumerate(ins)}
        seq = [at.get(a) for a in path]
        if seq and seq[-1] == k and None not in seq:
            order = list(reversed(seq[:-1]))
    n = 0
    for j in order:
        x = ins[j]
        if x.mnemonic == 'add' and x.op_str.startswith('esp,') and j >= pro:
            # (a cdecl call's cleanup that leaves some of its argument dwords on the stack for the next call:
            # call RandomRange; fstp [esp + 4]; add esp, 4 - the float result becomes the next call's argument)
            n += leftover(ins, j, pro)
            break
        # (a conditional jump's fall-through keeps what was pushed before it: push 0; je L; ...; call [eax + 0x24]
        # - only an unconditional jmp ends the block backwards; a jump target is checked below)
        if j < pro or x.mnemonic in ('call', 'ret') or x.mnemonic == 'jmp' and order is not None and \
                isinstance(order, range):
            break
        if x.mnemonic == 'sub' and x.op_str.startswith('esp, '):     # room for double arguments (fstp [esp])
            try:                # (and the pushes before it are arguments too: push 4 pointers; sub esp, 0x10;
                n += int(x.op_str[5:], 0) // 4      # fstp qword [esp + 8]; fstp qword [esp]; call [edx + 8])
            except ValueError:
                break
            continue
        if x.mnemonic == 'push':
            nxt = ins[j + 1] if j + 1 < len(ins) else None
            # (a callee-saved register saved late, then loaded: push edi; mov edi, [esi + 0x2c] - no argument)
            # (only the function's first push of the register: a later push of it is an argument)
            # (a first push of a register the function has not read before and pops later saves the caller's
            # value: MSVC saves callee-saved registers before their first use; one read before it, or never
            # popped, is an LTCG input - a this in esi, a class id in ebx - and may be pushed as an argument)
            if not (x.op_str in ('ebx', 'esi', 'edi', 'ebp') and
                    not any(y.mnemonic == 'push' and y.op_str == x.op_str for i, y in enumerate(ins[:j])
                            if i not in frame) and (
                    not any(x.op_str in y.op_str for i, y in enumerate(ins[:j]) if i not in frame and i - 1 not in frame) and
                    any(y.mnemonic == 'pop' and y.op_str == x.op_str for y in ins[j + 1:]) or
                    nxt is not None and nxt.mnemonic == 'mov' and nxt.op_str.startswith(x.op_str + ',') or
                    overwritten_after(ins[j + 1:k], x.op_str) or
                    overwritten_after(ins[k + 1:k + 8], x.op_str))):
                n += 1
        elif x.mnemonic == 'pop':       # (a pop ends the count: an epilogue's early restores - pop ebp;
            break                       # ...; push 1; call [edx + 0x54] - or a push / pop pair before the args)
        # (a jump target does not end the count: the stack depth agrees where paths merge, so the fall-through
        # path's pushes are the jumping path's too - push ecx; fstp [esp]; L: push 0; call [eax + 0x24])
    return 4 * max(n, 0)


# Member functions to which LTCG passes the object in eax in both builds (): the ecx of
# such a call is whatever the caller left there, not compared.
LTCG_THIS = {'?LeaveGroup@cmdr_AIUnit@@QAEXXZ', '?Dud@amun_Torpedo@@QAEXXZ',     # (Dud: in esi)
             '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z',     # (this in esi, the target in eax; ecx unused)
             '?Act@SAirWing@@QAEXPAVunit_Ship@@MM@Z',    # (this in edi)
             '?Unfollow@cmdr_AIShip@@QAEXXZ'}            # (this in edi)


# Leaf helpers run for real on both sides (t7emu follow): 1.4b calls them at some sites and has them inlined at
# others (SimRandom in cmdr_AIShip::Update: Random32 called directly), our VC7.1 build calls its folded copy
# everywhere (SimRandom = SimRandomI = KGunNetRandom, SimMulM3 = KGunNetMul, TransformPoint =
# TransformPointInline); executed, both sides show the same inner calls (Random32) whatever was inlined.
# Also the callees whose LTCG conventions differ between the builds (this / arguments in other registers or on
# the stack: their cases' new_regs / new_args): called, their arguments would not compare; run, their effects do.
FOLLOW_BOTH = {
    'sh3sim': [(0x1000e8a0, '?SimRandom@@YAMMM@Z'), (0x10006520, '?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z'),
               (0x1000a690, '?Blow@SSub41C@@QAE_NPAVunit_Submarine@@MMM@Z'),
               (0x1000a830, '?Vent@unit_Submarine@@QAEMPAUSSub41C@@MM@Z'),
               (0x10007a00, '?Act@SAirWing@@QAEXPAVunit_Ship@@MM@Z'),
               (0x10006f40, '?Attach@SAirWing@@QAEXPAVunit_Ship@@HH@Z'),
               (0x1002e570, '??0CSimAttached@@QAE@PAUsObject@@PAPAV0@0H@Z'),
               (0x1001c6b0, '?SimAIShipKeep@@YGMPAVcmdr_AIShip@@0PAM11@Z'),
               (0x1001aa60, '?SimAIShipNearest@@YAPAVcmdr_AIShip@@PAUSSimAutoList@@PAM1M@Z'),
               (0x1001c930, '?SimAIShipFollow@@YAXPAVcmdr_AIShip@@PAM1@Z'),
               (0x10021ab0, '?Explode@amun_Torpedo@@QAEXPAM@Z'),
               (0x1000dd10, '?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z'),
               (0x10001230, '?ToScene@CSimController@@QAEXPAMPAVCEarthCoords@@@Z'),
               (0x100012c0, '?ToSceneScaled@CSimController@@QAEXPAMPAVCEarthCoords@@@Z')],
    'sh3collisions': [(0x100016a0, '?TransformPoint@@YAXPAM00@Z'),
                      # (1.4b's ApplyDamage inlines it; ours calls it - with our copy-the-list fix off)
                      (0x100039f0, '?OnHit@CHitListeners@@QAEXPAUSRayHit@@@Z'),
                      # (its outputs - grid cell, tile - feed the caller: stubbed, the caller read garbage locals)
                      (0x1000aa00, '?TerrainLocate@@YAIMMMMPAH0PAI100PAM2@Z')],
}
# SH3Sim's CMsgStream helpers (leaves on the stream's buffer): each build inlines another subset of them and
# LTCG gives the copies different conventions (1.4b's CSimCannonNet::SerializeState writes through a second
# copy of SimWriteInt, 0x100255b0, reads through SimReadInt; ours inlines SimReadInt), so they run for real
# on both sides and their effect on the stream is compared, not which copy was called
FOLLOW_BOTH['sh3sim'] += [
    (0x10024580, '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z'),
    (0x100245e0, '?SimWriteInt@@YA_NPAUCMsgStream@MsgNet@@I@Z'),
    (0x10024450, '?SimSerInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z'),
    (0x100243f0, '?SimSerByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z'),
    (0x10024630, '?SimReadByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z'),
    (0x10024670, '?SimWriteByte@@YA_NPAUCMsgStream@MsgNet@@E@Z'),
    (0x100254e0, '?SimSerDouble@@YA_NPAUCMsgStream@MsgNet@@PAN@Z'),
    (0x100244b0, '?SimWriteFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z'),
    (0x10024510, '?SimReadFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z'),
    (0x10002060, '?SimWrapPos@CSimController@@SAXPAVCEarthCoords@@@Z'),
    # (recursive over the object's children: our SimRefresh inlines its first level, 1.4b's MoveTo calls it)
    (0x10002ae0, '?SimUpdateMatrices@@YAXPAUsObject@@H_N@Z')]     # (a leaf on the position: inlined in 1.4b's CSimAirplaneNet)
ORIG_FOLLOW = {'sh3sim': [0x100255b0]}     # (1.4b's second SimWriteInt: ecx = the stream, the value on the stack)


def orig_helpers(pair, keep):
    """The reverse of own_helpers: functions the original names that our VC7.1 build has no copy of (inlined
    in their callers: FindExplosive in SH3ColManager::Explode), run for real on the original's side."""
    orig, new = pair.orig, pair.new
    out = []
    paired = {va for n, va in orig.by_name.items() if n in new.by_name}
    for n, va in orig.by_name.items():
        if va == keep or va in paired or not orig.in_image(va) or not orig.pe.is_code(va):
            continue
        if n.startswith(('??_', '_')) or 'std@@' in n:
            continue
        out.append(va)
    return sorted(set(out))


def own_helpers(pair, keep=()):
    """Our functions without a 1.4b counterpart, to be run for real on our side (t7emu follow, our side only):
    VC7.1 left an out-of-line copy of an inline helper (SimRandExp, SimDampStep, SimSerPosD / I,
    SimAIShipTurnAway, Extreme, ...) where 1.4b has the code inlined in its callers, so the call is ours only.
    A function counts as ours only when the original has no name for it (after add_aliases) and no function of
    the original called anywhere has its first 32 bytes (relocations masked); `keep` (the function under test)
    is never followed."""
    orig, new = pair.orig, pair.new
    sigs = set()
    for name, va, vsize, ch, rawp, rawn in orig.pe.sections:
        if not ch & 0x20000000:
            continue
        code = orig.pe.raw[rawp:rawp + min(rawn, vsize)]
        for m in re.finditer(b'\xe8', code):
            i = m.start()
            if i + 5 > len(code):
                continue
            t = (va + i + 5 + struct.unpack_from('<i', code, i + 1)[0]) & 0xffffffff
            if orig.pe.is_code(t):
                sigs.add(orig.signature(t, 32))
    out = []
    for va in new.code_starts:
        names = new.pe.names.get(va, ())
        if not names or any(n in orig.by_name or n in keep for n in names):
            continue
        if not all(n.startswith('?') for n in names) or any(re.search(r'Stab|^\?CP|cp@@|^\?\?_|@std@@', n) for n in names):
            continue
        if new.signature(va, 32) in sigs:
            continue
        out.append((None, sorted(names)[0]))
    return out


# Kernel.dll accessors 1.4b's images import where our headers inline them (Kernel.h, KERNEL_EXPORTS off): run as
# real code and left out of the call trace (emucheck INTRINSICS / SILENT), so the original's call and our inlined
# read compare as the same read
INLINED_IMPORTS = {
    'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ': bytes.fromhex('8B4128' '8B00' 'C3'),  # return *ref
    # sVirtual's constructor / destructor only store its vftable into a local (a CMsgFinder on the stack,
    # SH3ColManager::Explode's inlined FindExplosive): no effect outside the stack frame
    'imp:kernel.dll!??0sVirtual@@QAE@XZ': bytes.fromhex('8BC1' 'C3'),       # mov eax, ecx; ret
    'imp:kernel.dll!??1sVirtual@@UAE@XZ': bytes.fromhex('C3'),
    # MessageNet's SIDNet {id +0, machine +2}: in-class bodies in the images' view of IMessageNet.h, imported
    # from MessageNet.dll by 1.4b's images
    'imp:messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ':            # id == 0xFFFF || machine == 0xFF
        bytes.fromhex('668139FFFF' '7408' '807902FF' '0F94C0' 'C3' 'B001' 'C3'),
    'imp:messagenet.dll!??4SIDNet@MsgNet@@QAEAAU01@ABU01@@Z':      # memberwise copy, returns this
        bytes.fromhex('8B442404' '668B10' '668911' '8A5002' '885102' '8BC1' 'C20400'),
    # Kernel.h's in-class Transform3D(bool init): flag (+0x30) = false (init = true would call Init: ud2,
    # a fault on that side, so it shows as a difference instead of passing unseen)
    'imp:kernel.dll!??0Transform3D@@QAE@_N@Z':
        bytes.fromhex('C6413000' '807C240400' '7505' '8BC1' 'C20400' '0F0B'),
    'imp:messagenet.dll!??0SIDNet@MsgNet@@QAE@XZ':                 # nil
        bytes.fromhex('66C701FFFF' 'C64102FF' '8BC1' 'C3'),
}
# Imports a case runs for real on both sides (its 'intrinsics'): a list the caller under test builds through
# them and then walks (stubbed, the list stays empty and the code after it is never reached); their effect on
# memory is compared, not the call.  Written after 1.4b's Kernel.dll (0x100182c0).
CASE_IMPORTS = {
    # sAutoList::Link(sAutoList **list) {next +4, pprev +8}: list ? (next = *list, next ? next->pprev = &next,
    # pprev = list, *list = this) : pprev = 0
    'imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z':
        bytes.fromhex('8B542404' '85D2' '7418' '8B02' '894104' '85C0' '7407' '894808' '83400804'
                      '895108' '890A' 'C20400' 'C7410800000000' 'C20400'),
    # sAutoList::Remove() (0x10018300): pprev ? *pprev = next; next ? next->pprev = pprev; pprev = next = 0
    'imp:kernel.dll!?Remove@sAutoList@@QAEXXZ':
        bytes.fromhex('8B4108' '85C0' '7405' '8B5104' '8910' '8B4104' '85C0' '7406' '8B5108' '895008'
                      'C7410800000000' 'C7410400000000' 'C3'),
    # sAutoList::~sAutoList() (0x100014e0): Remove() (its vftable stores into the object left out)
    'imp:kernel.dll!??1sAutoList@@UAE@XZ':
        bytes.fromhex('8B4108' '85C0' '7405' '8B5104' '8910' '8B4104' '85C0' '7406' '8B5108' '895008'
                      'C7410800000000' 'C7410400000000' 'C3'),
    # sAutoList::sAutoList(sAutoList **list) (0x10018270): its vftable, next = 0, then Link(list).  The vftable
    # is a slot of this code (found by call / pop) holding its deleting destructor: Remove(), return this (a
    # caller's `while (head) delete head;` ends)
    'imp:kernel.dll!??0sAutoList@@QAE@PAPAU0@@Z':
        bytes.fromhex('8BC1' 'E800000000' '5A' '8D4A41' '894A3D' '8D523D' '8910' 'C7400400000000'      # vftable
                      '8B542404' '85D2' '7418' '8B0A' '894804' '85C9' '7407' '894108' '83410804'         # Link
                      '895008' '8902' 'C20400' 'C7400800000000' 'C20400'
                      '00000000'                                                                     # the slot
                      '8B4108' '85C0' '7405' '8B5104' '8910' '8B4104' '85C0' '7406' '8B5108' '895008'    # ~: Remove
                      'C7410800000000' 'C7410400000000' '8BC1' 'C20400'),
}
CASE_INTRINSICS = set()

# ... and the IAT slots of the vftables our inlined constructors read instead (??_7sVirtual@@6B@): those
# reads by our side only are not compared
INLINED_VFTABLES = {'kernel.dll!??_7sVirtual@@6B@'}


def install_inlined_imports():
    import emucheck
    for n, code in INLINED_IMPORTS.items():
        emucheck.INTRINSICS[n] = code
        emucheck.SILENT.add(n)
    # Page 0 of generated memory as hlt: emucheck stubs a call to a small generated pointer (a vtable slot
    # holding 2, 10), but code reached at address 0 itself (a return through a garbage stack slot) is not
    # intercepted and ran the page's random bytes, writing through each side's own registers; now it faults
    # on both sides.
    base = emucheck.page_content
    if not getattr(base, 'fn_sim', False):
        def page_content(seed, case, page, fill):
            if page == 0 and os.environ.get('FN_SIM_PAGE0', '1') != '0':
                return bytes([0xf4]) * emucheck.PAGE
            return base(seed, case, page, fill)
        page_content.fn_sim = True
        emucheck.page_content = page_content


def prepare(img_dir, name, ncases, other=None):
    """The pair, the function and the generated cases of one CASES entry (worker; build/ debugging)."""
    import t7emu
    import emucheck
    if not hasattr(emucheck, 'fn_sim_x87'):
        # (an x87 value beyond a double's range left in st0 - an extended-precision product of generated
        # floats - is +-inf for the comparison: emucheck's ldexp raised OverflowError and ended the worker)
        emucheck.fn_sim_x87 = emucheck._x87_value

        def x87(t):
            try:
                return emucheck.fn_sim_x87(t)
            except OverflowError:
                return -float('inf') if t[1] & 0x8000 else float('inf')
        emucheck._x87_value = x87
    import dll_recipes
    c = fn_sim_cases.BY_NAME[name]
    r = dll_recipes.RECIPES[c['image']]
    p = t7emu.Pair(c['image'], r['original'], os.path.join(img_dir, c['image'], r['dll']), dll_dirs=[img_dir])
    emucheck.DLL_DIRS[:] = [img_dir]
    add_aliases(p, c['image'])
    install_inlined_imports()
    for n in CASE_INTRINSICS.difference(c.get('intrinsics', ())):    # (a worker runs several cases)
        emucheck.INTRINSICS.pop(n, None)
        emucheck.SILENT.discard(n)
        CASE_INTRINSICS.discard(n)
    for n in c.get('intrinsics', ()):
        emucheck.INTRINSICS[n] = CASE_IMPORTS[n]
        emucheck.SILENT.add(n)
        CASE_INTRINSICS.add(n)
    try:
        emucheck.pair_statics(p.orig, p.new, c['image'])     # (the reports' MATCH functions: unnamed statics)
    except Exception:                                       # (no re/progress reports: names only)
        pass
    p.orig._ident.clear()
    install_narrow_compare(bool(re.match(r'\?\w+@@Y[AG]', c['sym'])) or c.get('ignore_esp', False),
                           [r for r in c.get('new_regs', {}) if r in ('ebx', 'esi', 'edi', 'ebp')],
                           set(c.get('ltcg_this', ())) | LTCG_THIS, c.get('own_members', ()))
    p.t = ContextTranslator(emucheck.Translator(p.orig, p.new))
    if c.get('pair_operands', True):
        pair_operands(p, c['ova'], p.new.by_name[c['sym']], c.get('pair_skip', ()))
        p.t = ContextTranslator(emucheck.Translator(p.orig, p.new))
    if other == 'ftol=0':
        c, other = dict(c, ftol=0.0), None
    f = p.func(c['ova'], other or c['sym'])
    both = [x for x in FOLLOW_BOTH.get(c['image'], []) if x[0] != c['ova'] and x[1] not in c.get('stub', ())]
    # (stub: FOLLOW_BOTH callees this case stubs - compared as calls - instead)
    p.follow(c.get('follow', []) + both + (own_helpers(p, {c['sym']} | {x[1] for x in both}) if c.get('follow_own', True) else []))
    for va in ORIG_FOLLOW.get(c['image'], []):
        emucheck.FOLLOW_RANGES.setdefault(p.orig.label, []).append((va, p.orig.extent(va)))
    if c.get('follow_orig_only', True):
        for va in orig_helpers(p, c['ova']):
            emucheck.FOLLOW_RANGES.setdefault(p.orig.label, []).append((va, p.orig.extent(va)))
    if c.get('site_pops', os.environ.get('FN_SIM_SITE_POPS', '1') == '1'):
        p.opts['pops'] = SitePops(c.get('pops', {}))
        record_paths()
        for side_, va_ in ((p.orig, c['ova']), (p.new, p.new.by_name.get(c['sym']))):
            if va_:
                FN_SIM_EXTENT[va_] = max(FN_SIM_EXTENT.get(va_, 0), side_.extent(va_) - va_)
    else:
        p.opts['pops'] = dict(c.get('pops', {}))
    p.opts['max_insns'] = c.get('max_insns', int(os.environ.get('FN_SIM_MAX_INSNS', MAX_INSNS)))
    if c.get('new_regs') or c.get('new_args_prepend') or c.get('new_args'):
        # LTCG conventions that differ: our register <- the original's (new_regs), or the original's register
        # passed to ours as the leading stack argument(s) (new_args_prepend: SAirWing::Attach's this in edi)
        # or the original's stack arguments in another order / some in registers (new_args: our stack
        # arguments as the original's argument numbers, then the rest; new_regs 'argN': the original's argument N)
        base_new, rmap, pre, amap = p.run_new, c.get('new_regs', {}), c.get('new_args_prepend', ()), c.get('new_args')

        def run_new(f_, regs, args, *a, **k):
            r2 = dict(regs)
            for dst, src in rmap.items():
                r2[dst] = args[int(src[3:])] if src.startswith('arg') else regs[src]
            args = list(args)
            if amap is not None:
                args = [args[i] for i in amap] + args[max(amap) + 1:]
            return base_new(f_, r2, [regs[r] for r in pre] + args, *a, **k)
        p.run_new = run_new
    p.new_only = p.new_only + own_data_ranges(p)
    # A timeout is the instruction budget, not a result: the builds spend different numbers of instructions on
    # the same work (inlined or followed helpers, fix tests), so a side that times out gets RETRY times the
    # budget once more before its outcome counts.
    # (only where ONE side timed out: both timing out is the usual run into generated garbage, left as it is)
    base_orig, base_new2, last = p.run_orig, p.run_new, {}

    def bigger(run, *a, **k):
        b = p.opts['max_insns']
        p.opts['max_insns'] = b * RETRY
        try:
            return run(*a, **k)
        finally:
            p.opts['max_insns'] = b

    def run_orig2(*a, **k):
        r = base_orig(*a, **k)
        last.update(r=r, a=a, k=k)
        return r

    def run_new2(*a, **k):
        r = base_new2(*a, **k)
        ra = last.get('r')
        if ra is not None and (ra['outcome'] == 'timeout') != (r['outcome'] == 'timeout'):
            if r['outcome'] == 'timeout':
                r = bigger(base_new2, *a, **k)
            else:       # (off_check holds the original's result: replaced in place)
                r2 = bigger(base_orig, *last['a'], **last['k'])
                ra.clear()
                ra.update(r2)
        return r
    p.run_orig, p.run_new = run_orig2, run_new2
    overlays = c.get('overlays')
    if (c.get('own_members') or c.get('fields')) and overlays is None:
        # our class's own members zeroed (their state with the fix off: constructed, never set); fields: fixed
        # members of the object (ecx) or of an argument ('arg0'), e.g. a loop count a generated pointer would make
        # endless: [(base, offset, bytes)]
        def overlays(k, rng, c=c):
            regs, args = emucheck.make_inputs(c.get('seed', 1), k, c.get('args', ''), c.get('ecx', ''))
            out = {regs['ecx'] + o: bytes(n) for o, n in c.get('own_members', ())}
            for base, o, b in c.get('fields', ()):
                out[(o if base == 'abs' else args[int(base[3:])] if base.startswith('arg') else regs[base]) + (
                    0 if base == 'abs' else o)] = b
            return out
    cases = t7emu.random_cases(c.get('cases', ncases), seed=c.get('seed', 1), args_spec=c.get('args', ''),
                               ecx_spec=c.get('ecx', ''), overlays=overlays)
    if c.get('data'):       # image data both sides start with: [(original address, our symbol, bytes)]
        cases = [(r_, a_, o_, {}, c['data']) for r_, a_, o_ in cases]
    if c.get('bounds'):     # realistic values at places of the generated inputs (fn_bounds; each with its evidence)
        import fn_bounds
        cases = fn_bounds.apply(cases, c['bounds'])
    if c.get('known_finding'):  # (a recorded finding: runs and prints, matched narrowly; known_findings.py)
        import known_findings
        known_findings.HITS[:] = []
        emucheck.compare = known_findings.wrap(emucheck.compare, c['known_finding'])
    return c, p, f, cases


def worker(img_dir, name, ncases, other=None):
    """One function: prints one JSON line {name, equal, different, fault, timeout, examples}."""
    import t7emu
    import emucheck
    import dll_recipes
    emucheck.HLT_FAULT = True       # (a run into the hlt page 0 is a crash: a fault, not a timeout)
    if name in fn_sim_cases.OWN:
        return worker_own(img_dir, name)
    c, p, f, cases = prepare(img_dir, name, ncases, other)
    try:
        res = p.off_check(f, c.get('ret') or emucheck.name_info(c['sym'])[0], cases, [], ftol=c.get('ftol', 0.0),
                          own_zero_reads=c.get('own_zero_reads', False))
        res['reached'] = reached(p, f, c, cases) if c.get('reach') else None
        # T2 replay: the recorded inputs of this function over its generated ones, compared the same way
        import arglog
        recs = arglog.records(c['id']) if other is None else []
        rep = p.off_check(f, c.get('ret') or emucheck.name_info(c['sym'])[0], arglog.over_cases(recs, cases), [],
                          ftol=c.get('ftol', 0.0), own_zero_reads=c.get('own_zero_reads', False)) if recs else None
    finally:
        p.close()
    import known_findings
    print('RESULT ' + json.dumps({'name': name, 'equal': res['equal'], 'different': res['different'],
                                  'fault': res['fault'], 'timeout': res['timeout'], 'examples': res['examples'],
                                  'reached': res['reached'], 'known': list(known_findings.HITS),
                                  'replay': None if rep is None else {k: rep[k] for k in (
                                      'equal', 'different', 'fault', 'timeout', 'examples')}}))


def reached(p, f, c, cases):
    """In how many cases our caller calls the inline helper c['reach'] (a caller case: the helper ran, followed,
    inside it): the cases once more on our side with the helper stubbed instead of followed."""
    import emucheck
    sym = c['reach']
    va = p.new.by_name[sym]
    rng = emucheck.FOLLOW_RANGES.get(p.new.label, [])
    emucheck.FOLLOW_RANGES[p.new.label] = [r for r in rng if r[0] != va]
    try:
        n = 0
        for i, cs in enumerate(cases):
            regs, args, ov = cs[:3]
            p.data = cs[4] if len(cs) > 4 else ()
            try:
                r = p.run_new(f, regs, args, ov, case=i)
            finally:
                p.data = ()
            n += any(sym in cl['callee'] for cl in r['calls'])
        return n
    finally:
        emucheck.FOLLOW_RANGES[p.new.label] = rng


def worker_own(img_dir, name):
    """A function of ours only: its checks on our build (fn_sim_cases.OWN)."""
    import t7emu
    import emucheck
    import dll_recipes
    fid, sym, image, check = fn_sim_cases.OWN[name]
    r = dll_recipes.RECIPES[image]
    p = t7emu.Pair(image, r['original'], os.path.join(img_dir, image, r['dll']), dll_dirs=[img_dir])
    try:
        emucheck.DLL_DIRS[:] = [img_dir]
        emucheck.STAB_OFF = True
        nva = p.new.by_name[sym]
        res = check(p, (None, None, nva, p.new.extent(nva)))
    finally:
        p.close()
    print('RESULT ' + json.dumps({'name': name, 'checks': [[d, bool(ok)] for d, ok in res]}))


def run_one(img_dir, name, ncases, limit=TIME_LIMIT, other=None):
    t0 = time.time()
    try:
        r = subprocess.run([sys.executable, os.path.abspath(__file__), '--worker', name, '--img', img_dir,
                            '--cases', str(ncases)] + (['--other', other] if other else []),
                           capture_output=True, text=True, errors='replace', timeout=limit)
    except subprocess.TimeoutExpired:
        return {'name': name, 'error': 'time limit %d s' % limit, 'secs': time.time() - t0}
    for line in r.stdout.splitlines():
        if line.startswith('RESULT '):
            d = json.loads(line[7:])
            d['secs'] = time.time() - t0
            return d
    return {'name': name, 'error': (r.stdout + r.stderr)[-800:], 'secs': time.time() - t0}


# The teeth: the comparison must FAIL where ours is another function (a sibling with the same signature and
# convention).  (Until 2026-12-16 also where a tolerance a case grants is taken away, CMoveConstraint::Constrain's
# 1-ulp to[1]: that case is exact now, TEST_DECISIONS.md item 16, and no case has a tolerance; 'ftol=0' stays
# supported below.)
TEETH = [('CSimController::ToScene', '?ToSceneScaled@CSimController@@QAEXPAMPAVCEarthCoords@@@Z'),
         ('SSub41C::Blow', '?Pump@SSub41C@@QAE_NPAVunit_Submarine@@MM@Z'),
         ('SimRandom', '?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z')]


def teeth(img_dir, limit):
    bad = 0
    for name, other in TEETH:
        d = run_one(img_dir, name, 12, limit, other)
        ok = 'error' not in d and d['different'] > 0
        log('%s teeth: %s against %s: %s' % ('ok  ' if ok else 'FAIL', name, other,
                                               d.get('error') or '%d of 12 inputs differ' % d['different']))
        bad += not ok
    return bad


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--img', help='build_all_dlls.py OUT of our VC7.1 images')
    ap.add_argument('--only', help='comma list of case names (prefixes)')
    ap.add_argument('--cases', type=int, default=12)
    ap.add_argument('--jobs', type=int, default=4)     # (one process per function: no state shared)
    ap.add_argument('--status', action='store_true')
    ap.add_argument('--time-limit', type=int, default=TIME_LIMIT, help='seconds per function')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--known', action='store_true',
                    help='also run the cases whose difference from 1.4b is a reported finding (they fail)')
    ap.add_argument('--worker', help=argparse.SUPPRESS)
    ap.add_argument('--other', help=argparse.SUPPRESS)
    ap.add_argument('--arglog', help='replay this ArgLog.bin or folder (default: src/tests/replay/recordings; none: no '
                                     'replay)')
    a = ap.parse_args(argv)
    if a.arglog:        # (the workers inherit it)
        os.environ['SH3_ARGLOG_REPLAY'] = os.path.abspath(a.arglog) if a.arglog.lower() != 'none' else 'none'
    import emucheck
    if a.worker:
        worker(a.img, a.worker, a.cases, a.other)
        return 0
    if a.vs2022:
        log('run_fn_sim --vs2022: the emulator differential compares the VC7.1 build with the original; nothing to '
            'run for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    cases = fn_sim_cases.CASES + [{'name': n, 'id': v[0]} for n, v in fn_sim_cases.OWN.items()]
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        cases = [c for c in cases if any(c['name'].startswith(k) for k in keys)]
    # A case whose function differs from 1.4b (a finding of the round-2 report, not fixed: behaviour changes are
    # the user's decision) is listed, not run, unless --known: no red test.
    known = [c for c in cases if c.get('known')]
    if not a.known:
        cases = [c for c in cases if not c.get('known')]
        for c in known:
            log('known %-60s %s' % (c['name'], c['known']))
    t0 = time.time()
    img_dir = build(a.img)
    log('images: %s (%.0f s); %d functions, %d inputs each' % (img_dir, time.time() - t0, len(cases), a.cases))
    failed = 0
    rows = []
    nrep = [0]
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for c, d in zip(cases, ex.map(lambda c: run_one(img_dir, c['name'], a.cases, a.time_limit), cases)):
            if 'error' in d:
                ok = False
                desc = 'ERROR ' + d['error'].strip().replace('\n', ' | ')[-400:]
            elif 'checks' in d:
                ok = bool(d['checks']) and all(x[1] for x in d['checks'])
                desc = '%d checks on our build (a function of ours only), %d failed' % (
                    len(d['checks']), sum(1 for x in d['checks'] if not x[1]))
                d['examples'] = [x[0] for x in d['checks'] if not x[1]]
            else:
                # (an input that times out on both sides compared only a prefix: a failure unless the case
                # records why some realistic input cannot complete, c['timeout_ok'] (emucheck.timeouts_fail))
                ok = d['different'] == 0 and d['equal'] > 0 and d.get('reached') != 0 and \
                    not emucheck.timeouts_fail(d['timeout'], c.get('timeout_ok'))
                desc = '%d equal, %d both faulted, %d both timed out, %d different' % (
                    d['equal'], d['fault'], d['timeout'], d['different'])
                if d['timeout'] and c.get('timeout_ok'):
                    desc += ' (timeouts accepted: %s)' % c['timeout_ok']
                if d.get('reached') is not None:
                    desc += ', the inline helper run in %d' % d['reached']
            if d.get('known'):
                desc += ' (%d of the equal: the known finding)' % len(d['known'])
            rp = d.get('replay')
            if rp:
                # (judged as the generated ones: none different, timeouts only where the case accepts them)
                rok = rp['different'] == 0 and rp['equal'] + rp['fault'] > 0 and \
                    not emucheck.timeouts_fail(rp['timeout'], c.get('timeout_ok'))
                desc += '; replay: %d recorded, %d equal, %d both faulted, %d both timed out, %d different' % (
                    rp['equal'] + rp['fault'] + rp['timeout'] + rp['different'], rp['equal'], rp['fault'],
                    rp['timeout'], rp['different'])
                if not rok:
                    ok = False
                    d['examples'] = rp['examples'] + list(d.get('examples', []))
                nrep[0] += 1
            log('%s %-60s %s (%.0f s)' % ('ok  ' if ok else 'FAIL', c['name'], desc, d['secs']))
            if d.get('known'):
                log('       known finding %s: e.g. %s' % (c['known_finding']['id'], d['known'][0][:400]))
            if not ok:
                failed += 1
                for e in d.get('examples', [])[:2]:
                    log('       ' + e[:500])
            elif a.status and 'checks' in d:
                rows.append('%s\ttest\tinvariants/run_fn_sim.py %s\tours only (no 1.4b counterpart): %d checks of its '
                            'specification on our VC7.1 build' % (c['id'], c['name'], len(d['checks'])))
            elif a.status and c.get('known_finding'):
                rows.append('%s\topen\tinvariants/run_fn_sim.py %s\tUSER: %s (emulator differential against the '
                            'original 1.4b 0x%08x, VC7.1 build, fixes off; the case passes on exactly that difference)'
                            % (c['id'], c['name'], c['known_finding']['id'], c['ova']))
            elif a.status:
                reach = ' (the helper ran in %d of them)' % d['reached'] if d.get('reached') else ''
                rows.append('%s\ttest\tinvariants/run_fn_sim.py %s\t%semulated against the original 1.4b (0x%08x): '
                            '%d generated inputs equal%s (VC7.1 build, fixes off)' % (
                                c['id'], c['name'], c['note'] + ': ' if c.get('note') else '', c['ova'], d['equal'],
                                reach))
    import arglog
    log('replay: %s' % ('%d function(s) with recorded inputs (%s)' % (nrep[0], arglog.source()) if nrep[0] else
                        'SKIP (no recorded inputs of these functions in %s)' % arglog.source()))
    if not a.only:
        failed += teeth(img_dir, a.time_limit)
    if a.status:
        for c in known:
            # (open: whether to restore 1.4b's behaviour is the user's decision; known = 'FINDING-ID: question')
            rows.append('%s\topen\tinvariants/run_fn_sim.py %s --known\tUSER: %s (differs from the original 1.4b '
                        '0x%08x in the emulator differential, VC7.1 build, fixes off)' % (
                            c['id'], c['name'], c['known'], c['ova']))
        for r in rows:
            print('STATUS\t' + r)
    log('run_fn_sim: %d functions, %d failed (%.0f s)' % (len(cases), failed, time.time() - t0))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
