r"""sd_volpins.py -- the FITTED IL-volume pins of SimData's /Yu TUs (generated includes).

The SimData TUs are compiled /Yu: the vector deleting dtors (??_E) and adjustor thunks of the PCH
classes come from a lazy generator that walks SimData.h's classes one per IL-volume step
(re/docs/cl-emission-order.md "??_E and adjustor thunks of PCH classes", docs/simdata.md "Seventh
pass").  Where the original had more IL in front of a slot (unknown what), the source carries
*volume pins*: unused `static inline` functions of N dummy statements that emit nothing but move
the steps.  Pins only advance the walk (a slot that comes too EARLY cannot be pinned).  Their
bodies are not source; they live in one generated `<TU>_pins.inc` per object (OBJECTS below), and
the .cpp only has `#include "<TU>_pins.inc"` plus one-line `FITTED_VOLUME_PIN(k)` markers at the
slots (policy: re/docs/decomp-guide.md "Volume pins").

  python sd_volpins.py gen [OBJ]              write the .inc of OBJ (default: every object)
  python sd_volpins.py check [OBJ] [--root R] exit 1 if an .inc differs from its PINS (R: a snapshot's
                                              silenthunter_root instead of the live tree)
  python sd_volpins.py fit [OBJ] K N1 N2.. [--cpp FILE]
                                              sweep OBJ's slot K (default OBJ MissionObjects) in a
                                              private snapshot; --cpp: that TU's text instead of the
                                              live one (markers being tried); prints the inversions and
                                              each wanted ??_E slot (`*` = right predecessor)
  python sd_volpins.py score OBJFILE [OBJ] [-v] OBJ's emission order vs the original (inversions)

Refit after any edit upstream of a slot (the TU before it, SimData.h, the PCH): sweep the slots one
after the other, each until its ??_E lands at its wanted predecessor (`*`; the S: column), put the
values into PINS, `gen`, then refit the ICF nodes (docs/simdata.md).  Targets: the original address
of every function of the object (sd_mo_target.json, sd_mission_target.json).
Matching-side generator for SimData.dll; `check` is part of the SimData relink checks.  The fit snapshot
goes through tests/relinktmp.py (honours RELINK_TMP)."""
import bisect
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tests'))   # relinktmp (private trees)

SRC_ROOT = r'E:\SH3\src\silenthunter_root'
PROJ_REL = os.path.join('silenthunter3', 'src', 'SimData')
SNAPSHOT = [os.path.join('silenthunter_root', 'lib', 'include')] + [
    os.path.join('silenthunter_root', 'silenthunter3', 'src', d) for d in ('Kernel', 'FileManager', 'MessageNet',
                                                                             'SimData')]
# set by _fit_tree() to a per-process snapshot (relinktmp.src_tree: E:\SH3\build\z?, same length as
# E:\ubi_projects) and a per-process output dir; both removed afterwards
FIT_ROOT = None
FIT_OUT = None


def _is_type(c):
    return '?IsType@C%s@@UAE_NJ@Z' % c


def _e(c):
    return '??_EC%s@@UAEPAXI@Z' % c


# per object: the TU, its pins (slot, statements, where the step lands), the fit key (??_E symbol,
# accepted predecessors) and the target (original address of every function of the object).
# MissionObjects: fitted 2026-11-03 (simdata.md "Seventh pass"); slot 1 was 1548 with the bodies
# inline in the .cpp: the #include of the .inc itself adds a little volume (window then 1544..1547);
# 1376 since the eighth pass's SimData.h class order (CEvent family after the CTrig family; window
# 1374..1378+); 1380 since the ninth pass (implicit ~CObjTonnage in the DLL's SimData.h view; window
# 1379..1383).
OBJECTS = {
    'MissionObjects': {
        'cpp': 'MissionObjects.cpp',
        'pins': [
            (0, 100, '??_ECEarthCoords right after DistanceTo'),
            (1, 1380, 'skips CMapNote..CObjTonnage, ??_ECTrigger after CTrigger::IsType'),
            (2, 30, '??_ECTrigReach after CTrigReach::IsType'),
            (3, 40, '??_ECTrigTime right after ??_ECTrigReach'),
            (4, 30, '??_ECTrigObjective after its IsType'),
            (5, 60, '??_ECTrigUnitDestroyed/ClassDestroyed after their IsType'),
            (6, 2400, 'TVector<void *> members + adjustor thunks before RandomizeWithDistance'),
        ],
        'key': [(_e(c), (_is_type(c), '??1CTrigTonnage@@UAE@XZ' if c == 'TrigTime' else '-'))
                for c in ('EarthCoords', 'MapPos', 'Trigger', 'TrigReach', 'TrigTime', 'TrigObjective',
                          'TrigUnitDestroyed', 'TrigClassDestroyed')],
        'target': 'sd_mo_target.json',
    },
    'Mission': {
        'cpp': 'Mission.cpp',
        # fitted, NOT applied (simdata.md "Tenth pass"): one pin in front of CEventMessage::IsType,
        # 1320..1322 statements, puts all three Event ??_E right after their IsType, but no Placeholder
        # refit then keeps every ICF survivor (fit-scoring rule): (0, 1322, '??_ECEventMessage ..')
        'pins': [],
        'key': [(_e(c), (_is_type(c),)) for c in ('EventMessage', 'EventUpdObj', 'EventUpdInst')],
        'target': 'sd_mission_target.json',
    },
}

# MissionObjects' names, kept for the experiment scripts in build/sd7, build/sd9
PINS = OBJECTS['MissionObjects']['pins']
INC_NAME = 'MissionObjects_pins.inc'
TARGET = os.path.join(HERE, OBJECTS['MissionObjects']['target'])
KEY = ['EarthCoords', 'MapPos', 'Trigger', 'TrigReach', 'TrigTime', 'TrigObjective', 'TrigUnitDestroyed',
       'TrigClassDestroyed']


def inc_name(obj):
    return '%s_pins.inc' % obj


def body(n):
    """VP64/VP16/VP4/VP1 macro calls that expand to exactly n dummy statements."""
    out, j = [], 0
    for k, m in ((64, 'VP64'), (16, 'VP16'), (4, 'VP4'), (1, 'VP1')):
        while n - j >= k:
            out.append('%s(%d)' % (m, j))
            j += k
    return ' '.join(out)


def generate(pins=None, obj='MissionObjects'):
    """Text of OBJ's generated <TU>_pins.inc (header comment, VP macros, one FITTED_VOLUME_PIN_k per pin)."""
    if pins is None:
        pins = OBJECTS[obj]['pins']
    nl = '\n'
    lines = [
        '// %s -- GENERATED by re/tools/sd_volpins.py from its PINS table; do not edit.' % inc_name(obj),
        '//',
        '// FITTED (not recovered source): IL-volume pins for the /Yu ??_E generator.  The vector deleting',
        '// destructors and adjustor thunks of the PCH classes are generated in SimData.h definition order,',
        '// one class per IL-volume step, in place only when the class\'s vftable was already referenced',
        '// (re/docs/cl-emission-order.md "??_E and adjustor thunks of PCH classes", simdata.md "Seventh',
        '// pass").  Each FITTED_VOLUME_PIN(k) marker in %s expands to an unused inline' % OBJECTS[obj]['cpp'],
        '// function of N dummy statements; it emits nothing (nor does g_afVolumePin), only its volume',
        '// moves the steps to the original\'s slots.  The original had more IL there (unknown what).',
        '// Policy: re/docs/decomp-guide.md "Volume pins"; refit with sd_volpins.py after edits upstream.',
        'static int g_afVolumePin[64];',
        '#define VP1(i) g_afVolumePin[(i) & 63] = (i);',
        '#define VP4(i) VP1(i) VP1((i) + 1) VP1((i) + 2) VP1((i) + 3)',
        '#define VP16(i) VP4(i) VP4((i) + 4) VP4((i) + 8) VP4((i) + 12)',
        '#define VP64(i) VP16(i) VP16((i) + 16) VP16((i) + 32) VP16((i) + 48)',
        '#define FITTED_VOLUME_PIN(k) FITTED_VOLUME_PIN_##k',
    ]
    for k, n, why in pins:
        lines.append('// slot %d: %d statements (%s)' % (k, n, why))
        lines.append('#define FITTED_VOLUME_PIN_%d static inline void FittedVolumePin%d() { %s }' % (k, k, body(n)))
    return nl.join(lines) + nl


def inc_path(root=SRC_ROOT, obj='MissionObjects'):
    return os.path.join(root, PROJ_REL, inc_name(obj))


def write(path, text):
    with open(path, 'w', newline='') as f:
        f.write(text)


def target(obj='MissionObjects'):
    return {k: int(v, 16) for k, v in json.load(open(os.path.join(HERE, OBJECTS[obj]['target']))).items()}


def score(objfile, verbose=False, obj='MissionObjects'):
    """(LNDS, mapped, inversions) of the original addresses along our order."""
    import clemit
    T = target(obj)
    names = clemit.obj_order(objfile)
    seq = [T[n] for n in names if n in T]
    tails = []
    for a in seq:
        i = bisect.bisect_right(tails, a)
        if i == len(tails):
            tails.append(a)
        else:
            tails[i] = a
    if verbose:
        for i, n in enumerate(names):
            print('%3d %-10s %s' % (i, hex(T[n]) if n in T else '-', n[:60]))
    inv = sum(1 for i in range(len(seq)) for j in range(i + 1, len(seq)) if seq[j] < seq[i])
    return len(tails), len(seq), inv


def _fit_tree():
    """Per-process snapshot of the sources + output dir (module globals FIT_ROOT/FIT_OUT); builds
    the PCH there.  Returns (SimData project dir, /Yu cfg)."""
    global FIT_ROOT, FIT_OUT
    import relinktmp
    import sh3match
    FIT_ROOT = relinktmp.src_tree(SNAPSHOT)
    FIT_OUT = relinktmp.mkdtemp('sd_volpins_')
    proj = os.path.join(FIT_ROOT, 'silenthunter_root', PROJ_REL)
    cfg = dict(json.load(open(os.path.join(proj, 'build.json'))))
    pch = os.path.join(FIT_OUT, 'SimData.pch')
    c = dict(cfg, flags=cfg['flags'] + ' /YcStdAfx.h /Fp' + pch)
    sh3match.compile_tu(os.path.join(proj, 'StdAfx.cpp'), proj, c, os.path.join(FIT_OUT, 'StdAfx.obj'))
    cfg['flags'] += ' /YuStdAfx.h /Fp' + pch
    return proj, cfg


def slots(names, obj):
    """[(index or None, ok)] of OBJECTS[obj]['key'] in an emission order."""
    pos = {n: i for i, n in enumerate(names)}
    out = []
    for sym, preds in OBJECTS[obj]['key']:
        i = pos.get(sym)
        out.append((i, i is not None and i > 0 and names[i - 1] in preds))
    return out


def fit(slot, values, obj='MissionObjects', cpp=None):
    """The `fit` command: compile OBJ in a private snapshot once per pin value of `slot` and print the result."""
    import sh3match
    import clemit
    d = OBJECTS[obj]
    proj, cfg = _fit_tree()
    try:
        if cpp:
            shutil.copy(cpp, os.path.join(proj, d['cpp']))
        for v in values:
            pins = [(k, v if k == slot else n, w) for k, n, w in d['pins']]
            if not any(k == slot for k, n, w in pins):
                pins.append((slot, v, 'being fitted'))
            write(os.path.join(proj, inc_name(obj)), generate(sorted(pins), obj))
            objfile = os.path.join(FIT_OUT, obj + '.obj')
            sh3match.compile_tu(os.path.join(proj, d['cpp']), proj, cfg, objfile)
            names = clemit.obj_order(objfile)
            s = slots(names, obj)
            sig = ' '.join('%s:%s%s' % (sym[4:12], '-' if i is None else i, '*' if ok else '')
                           for (sym, _), (i, ok) in zip(d['key'], s))
            extra = ''
            if obj == 'MissionObjects':
                pos = {n: i for i, n in enumerate(names)}
                extra = '  TV:%s/%s/%s' % (pos.get('??0?$TVector@PAX@@QAE@XZ', '-'), pos.get('??_ECTrigger@@W7AEPAXI@Z'),
                                           pos.get('?RandomizeWithDistance@CMapPos@@QAEXM@Z'))
            print('%-6d inv %d  %s%s  S:%s' % (v, score(objfile, obj=obj)[2], sig, extra,
                                               ''.join('1' if ok else '0' for _, ok in s)), flush=True)
    finally:
        shutil.rmtree(FIT_ROOT, ignore_errors=True)
        shutil.rmtree(FIT_OUT, ignore_errors=True)


def main(argv):
    if not argv or argv[0] not in ('gen', 'check', 'fit', 'score'):
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    root = SRC_ROOT
    if '--root' in rest:
        i = rest.index('--root')
        root = rest[i + 1]
        del rest[i:i + 2]
    cpp = None
    if '--cpp' in rest:
        i = rest.index('--cpp')
        cpp = rest[i + 1]
        del rest[i:i + 2]
    verbose = '-v' in rest
    rest = [x for x in rest if x != '-v']
    if cmd in ('gen', 'check'):
        objs = [rest[0]] if rest else list(OBJECTS)
        bad = 0
        for o in objs:
            p = inc_path(root, o)
            if cmd == 'gen':
                if not OBJECTS[o]['pins']:
                    print('%s: no pins' % o)
                    continue
                write(p, generate(obj=o))
                print('wrote', p)
                continue
            # an object without pins has no .inc (and no #include)
            want = generate(obj=o) if OBJECTS[o]['pins'] else None
            cur = open(p, newline='').read() if os.path.exists(p) else None
            if cur != want:
                print('%s is out of date: run sd_volpins.py gen %s' % (p, o))
                bad = 1
        if cmd == 'check' and not bad:
            print('ok')
        return bad
    if cmd == 'fit':
        obj = rest[0] if rest[0] in OBJECTS else 'MissionObjects'
        if rest[0] in OBJECTS:
            rest = rest[1:]
        fit(int(rest[0]), [int(x) for x in rest[1:]], obj, cpp)
    else:
        obj = rest[1] if len(rest) > 1 else 'MissionObjects'
        print('LNDS %d / %d inv %d' % score(rest[0], verbose, obj))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
