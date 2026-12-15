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

--vs2022: the emulator compares the x87 code of the VC7.1 build with the original's; VS2022's images (SSE2, other
inlining) are not comparable call by call, so this mode only says so and passes (as Stability/run_t7.py; VS2022
against VC7.1 is src/tests/diff's run_diff).  run_all runs this runner as a "both" row (once).
--status prints the status rows (functions.tsv form) of the passing functions.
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
MAX_INSNS = 50000      # per input and side (a run into generated garbage ends as a both-sides timeout)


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
    orig._ident.clear()
    return added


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


def install_narrow_compare():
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
            calls.append(c)
        return dict(res, calls=calls)

    def compare(t, ra, rb, ret_kind, ftol):
        return base(t, mask(ra), mask(rb), ret_kind, ftol)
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


def worker(img_dir, name, ncases):
    """One function: prints one JSON line {name, equal, different, fault, timeout, examples}."""
    import t7emu
    import emucheck
    import dll_recipes
    if name in fn_sim_cases.OWN:
        return worker_own(img_dir, name)
    c = fn_sim_cases.BY_NAME[name]
    r = dll_recipes.RECIPES[c['image']]
    p = t7emu.Pair(c['image'], r['original'], os.path.join(img_dir, c['image'], r['dll']), dll_dirs=[img_dir])
    try:
        emucheck.DLL_DIRS[:] = [img_dir]
        add_aliases(p, c['image'])
        try:
            emucheck.pair_statics(p.orig, p.new, c['image'])     # (the reports' MATCH functions: unnamed statics)
        except Exception:                                       # (no re/progress reports: names only)
            pass
        p.orig._ident.clear()
        install_narrow_compare()
        p.t = ContextTranslator(emucheck.Translator(p.orig, p.new))
        f = p.func(c['ova'], c['sym'])
        p.follow(c.get('follow', []))
        p.opts['pops'] = dict(c.get('pops', {}))
        p.opts['max_insns'] = c.get('max_insns', int(os.environ.get('FN_SIM_MAX_INSNS', MAX_INSNS)))
        cases = t7emu.random_cases(c.get('cases', ncases), seed=c.get('seed', 1), args_spec=c.get('args', ''),
                                   ecx_spec=c.get('ecx', ''), overlays=c.get('overlays'))
        res = p.off_check(f, c.get('ret') or emucheck.name_info(c['sym'])[0], cases, [], ftol=c.get('ftol', 0.0))
    finally:
        p.close()
    print('RESULT ' + json.dumps({'name': name, 'equal': res['equal'], 'different': res['different'],
                                  'fault': res['fault'], 'timeout': res['timeout'], 'examples': res['examples']}))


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


def run_one(img_dir, name, ncases, limit=TIME_LIMIT):
    t0 = time.time()
    try:
        r = subprocess.run([sys.executable, os.path.abspath(__file__), '--worker', name, '--img', img_dir,
                            '--cases', str(ncases)], capture_output=True, text=True, errors='replace',
                           timeout=limit)
    except subprocess.TimeoutExpired:
        return {'name': name, 'error': 'time limit %d s' % limit, 'secs': time.time() - t0}
    for line in r.stdout.splitlines():
        if line.startswith('RESULT '):
            d = json.loads(line[7:])
            d['secs'] = time.time() - t0
            return d
    return {'name': name, 'error': (r.stdout + r.stderr)[-800:], 'secs': time.time() - t0}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--img', help='build_all_dlls.py OUT of our VC7.1 images')
    ap.add_argument('--only', help='comma list of case names (prefixes)')
    ap.add_argument('--cases', type=int, default=24)
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--status', action='store_true')
    ap.add_argument('--time-limit', type=int, default=TIME_LIMIT, help='seconds per function')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--worker', help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    if a.worker:
        worker(a.img, a.worker, a.cases)
        return 0
    if a.vs2022:
        log('run_fn_sim --vs2022: the emulator differential compares the VC7.1 build with the original; nothing to '
            'run for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    cases = fn_sim_cases.CASES + [{'name': n, 'id': v[0]} for n, v in fn_sim_cases.OWN.items()]
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        cases = [c for c in cases if any(c['name'].startswith(k) for k in keys)]
    t0 = time.time()
    img_dir = build(a.img)
    log('images: %s (%.0f s); %d functions, %d inputs each' % (img_dir, time.time() - t0, len(cases), a.cases))
    failed = 0
    rows = []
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
                ok = d['different'] == 0 and d['equal'] > 0
                desc = '%d equal, %d both faulted, %d both timed out, %d different' % (
                    d['equal'], d['fault'], d['timeout'], d['different'])
            log('%s %-60s %s (%.0f s)' % ('ok  ' if ok else 'FAIL', c['name'], desc, d['secs']))
            if not ok:
                failed += 1
                for e in d.get('examples', [])[:2]:
                    log('       ' + e[:500])
            elif a.status and 'checks' in d:
                rows.append('%s\ttest\tinvariants/run_fn_sim.py %s\tours only (no 1.4b counterpart): %d checks of its '
                            'specification on our VC7.1 build' % (c['id'], c['name'], len(d['checks'])))
            elif a.status:
                rows.append('%s\ttest\tinvariants/run_fn_sim.py %s\temulated against the original 1.4b (0x%08x): '
                            '%d generated inputs equal (VC7.1 build, fixes off)' % (
                                c['id'], c['name'], c['ova'], d['equal']))
    if a.status:
        for r in rows:
            print('STATUS\t' + r)
    log('run_fn_sim: %d functions, %d failed (%.0f s)' % (len(cases), failed, time.time() - t0))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
