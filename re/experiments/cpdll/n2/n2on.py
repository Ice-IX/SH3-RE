r"""n2on.py [--only FUNC] [--cases N] [--fpcw both|0x027f|0x007f] [--save JSONL] [--neg]: N2's in-process
evidence runs (docs/community-patches/N2.md "Verification") on top of p9's h9 harness and n2cp.py:
  wpn_SubTorpedoSys::Reload (10013360), unit_Ship::vf41 (10007c10), the obj_Sensor copy ctor (1002fe80):
  * OFF: mode absent and mode present (every switch off) against the Steam original;
  * ON:  mode on, every switch on, against GWX's patched SH3Sim.act, with the exe-side stand-ins of n2cp.py.
  --neg: the negative controls (each must FAIL): ON runs with one of our switches off, or one GWX selector /
  live value differing between the sides, so that a PASS cannot come from a cave that never runs.
Environment: H9_NEW (our SH3Sim.act).  The x87 value multiset (EMUCHECK_FPX) is compared in the OFF runs; a run
whose only differences are extra x87 stores of ours (the double argument of a helper: mode present) is repeated
without it and reported PASS-SPILL.  ON runs compare everything but the multiset (the caves' compare operands
are not ours: they are other instructions)."""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'p9'))
sys.path.insert(0, HERE)
import h9  # noqa: E402
import n2cp  # noqa: E402
from c9lib import ofat  # noqa: E402
from h9 import Mem, F, B  # noqa: E402
import cases9_defs as P9  # noqa: E402

E = h9.E
STEAM = h9.ORIG
GWX = os.environ.get('N2_GWX', r'E:\SH3\build\n2\gwx_sim.act')     # a COPY of E:\SH3\GWX\SH3Sim.act
HELD = 0x3f800001
ALL_ON = dict(externalTorpedoReload=1, internalTorpedoReload=1, wolfpackSensor=1, batteryFullDrain=1,
              shipSpeedWind=1, shallowWaterAsdic=1, internalReloadMinDepth=16.0, batteryMinDrainW=22000.0)


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def fk(x):
    return 'k:%d' % struct.unpack('<I', struct.pack('<f', x))[0]


def set_orig(path):
    if h9.ORIG != path:
        h9.ORIG = path
        h9._SIDES = None
        h9._VT = None
        h9._SP = None


# ============================================================ wpn_SubTorpedoSys::Reload (p9's world + the boat)
def reload_world(o):
    """p9 cases9_defs.tdc_reload's world (copied), plus: m_Link.m_pTarget (+0x84) a boat with gc_height
    (+0x180) and y (+0xb4) giving the keel depth o['depth'], GWX's g_pGuiDials with that depth at +0x10; the
    first transfer slot's value o['x0'] (None: p9's) as raw bits."""
    m = Mem()
    ovt = P9.vt(m, P9.OBJ, prefix='sObject')
    tubes = {}
    blk = m.obj({0: B(o['blocked'])})
    for i, (stern, torp, prog) in enumerate(((0, 0, 0.0), (0, 1, 0.0), (1, 0, 0.0), (1, 1, 0.0))):
        p = prog
        if (o['loading'] == 'bow' and i == 0) or (o['loading'] == 'stern' and i == 2):
            p = o['prog']
        tobj = m.obj({0x2c: m.obj({}, vt=ovt)}) if (torp or p) else 0
        base = 0x38 * i
        tubes.update({base: tobj, base + 8: blk, base + 0x14: F(-3.0 if stern else 3.0), base + 0x28: F(p),
                      base + 0x2c: B(o['unload']), base + 0x24: 7})
    tp = m.obj(tubes, size=0x400)
    stor = m.obj({0: 11, 4: 0 if o['store'] == 'free' else 12, 8: 13})
    xp = {'none': (0, 0), 'one': (1, 0), 'two': (2, 1)}[o['xfer']]
    x0 = F(0.0 if not xp[0] else o['xprog']) if o.get('x0') is None else o['x0']
    pf = m.obj({0: x0, 4: F(0.8)})
    pt = m.obj({0: 21, 4: 22})
    dmg = m.obj({0: F(o['dmg'])})
    crew = m.obj({0: F(o['crew'])})
    gc = 3.0
    boat = m.obj({0x180: F(gc), 0xb4: F(gc - o['depth'])}, size=0x200)
    own = f32(gc - f32(gc - o['depth']))        # the boat's keel depth as our helper computes it
    g = o.get('gauge')                          # the player's depth gauge (None: this boat is the player's)
    dials = m.obj({0x10: F(own if g is None else g)})
    f = {0x148: 0, 0xac: tp, 0xb0: o['nt'], 0x141: B(o['auto']), 0x50: B(o['master']), 0x84: boat}
    for side in (0, 1):
        b = 0xb4 + 0x20 * side
        f.update({b: o['nstor'], b + 4: stor, b + 8: F(o['lt']), b + 0xc: F(o['lt']), b + 0x10: crew,
                  b + 0x14: dmg, b + 0x18: (tp + 0x38 * 2 * side) if o['pre'] else 0, b + 0x1c: 0})
        pa = 0xf4 + 12 * side
        f.update({pa: xp[0], pa + 4: pt, pa + 8: pf})
    this = m.obj(f, vt=P9.vt(m, P9.SIMCTL, {30: ('i:vf30', 8)}, prefix='wpn_SubTorpedoSys'), size=0x200)
    return dict(mem=m, args='k:%d,%s' % (this, fk(o['dt']))), {'dials': dials, 'boat': boat, 'this': this}


R_BASES = [dict(auto=1, loading='bow', blocked=0, master=1, dmg=0.1, crew=1.0, lt=60.0, prog=0.5, unload=0,
                store='free', xfer='two', xprog=0.5, dt=0.1, pre=0, nt=4, nstor=3),
           dict(auto=0, loading='none', blocked=0, master=1, dmg=0.1, crew=1.0, lt=60.0, prog=0.001,
                unload=0, store='free', xfer='two', xprog=0.001, dt=5.0, pre=0, nt=4, nstor=3),
           dict(auto=0, loading='none', blocked=0, master=1, dmg=0.1, crew=1.0, lt=60.0, prog=0.001,
                unload=0, store='free', xfer='two', xprog=0.5, dt=0.1, pre=0, nt=4, nstor=3),
           dict(auto=0, loading='bow', blocked=0, master=0, dmg=0.1, crew=1.0, lt=60.0, prog=0.001, unload=0,
                store='free', xfer='none', xprog=0.5, dt=5.0, pre=1, nt=4, nstor=3)]
R_CP = dict(ib=1, depth=10.0, eb=1, abort=0, x0=None, es=0)
R_CPVALS = dict(ib=(0, 1, 7), depth=(10.0, 16.0, 30.0), eb=(0, 1, 2), abort=(0, 2, 1),
                x0=(None, ('raw', struct.pack('<I', HELD)), F(0.25), F(1.0), ('raw', struct.pack('<I', 0x80000000))),
                es=(0, 5), dt=(0.1, 5.0, 100.0), prog=(0.5, 0.001), xprog=(0.5, 0.001, 0.2))


GD = {'ok': 0x5543dc, 'null': 0, 'nulldials': n2cp.LIVE + 0x1f0}     # CPLiveState::guiDials (+0x1f0: a zero dword)


def reload_one(o):
    """(label, kw, cfg extras) of one Reload world.  o['fix']: FixReloadDepthOwnBoat (None: OFF runs);
    o['gd']: our live->guiDials ('ok' = &g_pGuiDials, the address GWX reads; 'null'; 'nulldials' -> 0)."""
    kw, ids = reload_world(o)
    live = {0x110: ['i', o['eb']], 0x114: ['i', o['ib']], 0x140: ['i', o['abort']], 0x144: ['i', o['es']],
            0x158: ['i', 9], 0x008: ['u', GD[o.get('gd', 'ok')]]}
    gauge_ours = o.get('fix') == 0 and o.get('gd', 'ok') == 'ok'     # our side reads the gauge too
    ex = dict(live=live, dials=ids['dials'],
              skip_new=[[ids['this'] + 0x84, ids['this'] + 0x88], [ids['boat'] + 0xb4, ids['boat'] + 0xb8],
                        [ids['boat'] + 0x180, ids['boat'] + 0x184]],
              skip_orig=[] if gauge_ours else [[ids['dials'] + 0x10, ids['dials'] + 0x14]])
    if o.get('fix') is not None:
        ex['opts'] = dict(ALL_ON, fixReloadDepthOwnBoat=o['fix'])
    lab = '%s' % {k: v for k, v in o.items() if k in R_CP or k in ('loading', 'xfer', 'dt', 'prog', 'xprog', 'fix',
                                                                  'gauge', 'gd')}
    return lab, kw, ex


def reload_runs(on):
    """[(label, kw, cfg extras)].  ON: FixReloadDepthOwnBoat 1 (the gauge = the boat's own depth: GWX's player
    boat) over every factor, and 0 (GWX's gauge) with the gauge differing from the boat's own depth (AI boats)
    and our guiDials 0 / pointing at 0 (then our own depth: the gauge equals it there)."""
    bases = [dict(b, **R_CP) for b in R_BASES]
    if not on:
        return [reload_one(dict(b)) for b in bases]
    # (the weather fine again with a held transfer: the restart from full)
    bases.append(dict(R_BASES[1], **dict(R_CP, eb=0, x0=('raw', struct.pack('<I', HELD)))))
    out = [reload_one(o) for o in ofat([dict(b, fix=1) for b in bases], **R_CPVALS)]
    b0 = [dict(b, fix=0, gd='ok') for b in bases]
    out += [reload_one(o) for o in ofat(b0, gauge=(None, 3.0, 10.0, 16.0, 15.999999, 30.0),
                                        gd=('ok', 'null', 'nulldials'), **R_CPVALS)]
    # AI boats (the gauge is the player's, not this boat's depth), every factor but our guiDials (0 / -> 0 with
    # a differing gauge: our own depth then, a negative control)
    ai = [dict(bases[0], fix=0, gd='ok', depth=10.0, gauge=30.0), dict(bases[0], fix=0, gd='ok', depth=30.0,
                                                                       gauge=10.0)]
    out += [reload_one(o) for o in ofat(ai, **R_CPVALS) if o['depth'] != o['gauge']]
    return out


def reload_negs():
    """must FAIL against GWX: our own depth (fix 1) / no gauge (guiDials 0) where GWX's gauge differs from it"""
    b = dict(R_BASES[0], **R_CP)
    out = []
    for lab, o in (('fix 1, gauge 30 / own 10', dict(b, fix=1, depth=10.0, gauge=30.0)),
                   ('fix 1, gauge 10 / own 30', dict(b, fix=1, depth=30.0, gauge=10.0)),
                   ('fix 0, our guiDials 0, gauge 30 / own 10', dict(b, fix=0, gd='null', depth=10.0, gauge=30.0)),
                   ('fix 0, our *guiDials 0, gauge 10 / own 30', dict(b, fix=0, gd='nulldials', depth=30.0,
                                                                       gauge=10.0))):
        l2, kw, ex = reload_one(o)
        out.append((lab, kw, ex))
    return out


# ============================================================ unit_Ship::vf41(order, prop)
def vf41_world(o):
    m = Mem()
    on = m.obj({0: F(o['running'])})
    e = m.obj({0: on, 0x10: F(4.0e5), 0x14: F(30.0), 0x18: F(o['vmax']), 0x1c: F(2.5)})
    recs = {}
    for i in range(2):
        recs.update({0x20 * i + 4: e, 0x20 * i + 0x1c: B(1 if i == 1 and o['decl'] else 0)})
    rp = m.obj(recs)
    vt = P9.vt(m, P9.UNIT, {41: ('i:vf41', 8)}, prefix='unit_Ship')
    this = m.obj({0x320: rp, 0x324: 2}, vt=vt, size=0x400)
    return dict(mem=m, ecx='k:%d' % this, args='%s,k:%d' % (fk(o['order']), o['prop'] & 0xffffffff))


V_BASES = [dict(order=0.5, vmax=10.0, prop=0, running=1.0, decl=0, wind=12, por=0),
           dict(order=0.8, vmax=50.0, prop=1, running=0.0, decl=0, wind=14, por=2)]
V_VALS = dict(order=(0.5, 0.1, 1.0, -0.5, 0.15, 2.0, -3.0, 0.0, 0.8), vmax=(10.0, 50.0, 40.0, 1.5, float('nan')),
              prop=(0, 1, -1, 2, -2), running=(1.0, 0.0), decl=(0, 1), wind=(0, 9, 10, 13, 14, 30, -1),
              por=(0, 1, 2))


def vf41_runs(on):
    out = []
    it = ofat(V_BASES, **V_VALS) if on else ofat(V_BASES, order=V_VALS['order'], vmax=V_VALS['vmax'],
                                                 prop=V_VALS['prop'], running=(1.0, 0.0), decl=(0, 1))
    for o in it:
        out.append(('%s' % o, vf41_world(o), dict(live={0x104: ['i', o['wind']], 0x1082: ['b', o['por']]})))
    return out


# ============================================================ the obj_Sensor copy ctor (this esi, other edi)
def sensor_runs(on):
    out = []
    srcs = (100.0, 99.99999, 150.0, 0.0)
    vals = (0, 150.0, 300.0, 'negzero') if on else (0,)
    for s in srcs:
        for v in vals:
            m = Mem()
            dst = m.obj({}, size=0x100)
            src = m.obj({0xd0: F(s)}, size=0x100)
            bits = 0x80000000 if v == 'negzero' else struct.unpack('<I', struct.pack('<f', v))[0]
            out.append(('src %r live %r' % (s, v),
                        dict(mem=m, regs={'esi': '0x%x' % dst, 'edi': '0x%x' % src}),
                        dict(live={0x103b: ['u', bits]})))
    return out


FUNCS = {'10013360': reload_runs, '10007c10': vf41_runs, '1002fe80': sensor_runs}


COV = {   # func: (GWX's cave ranges, our helpers)
    '10013360': ([(0x1004d031, 0x1004d092), (0x1004d096, 0x1004d0fe), (0x1004d102, 0x1004d156)],
                 ['?CPSimIntReloadPaused@', '?CPSimExtReloadSlot@', '?CPSimExtReloadMode@']),
    '10007c10': ([(0x1004d519, 0x1004d57b)], ['?CPSimShipSpeed@']),
    '1002fe80': ([(0x10032a70, 0x10032a92)], ['?CPSimAsdic@'])}


def cov_report(func, seen):
    """per conditional jump of the cave / our helpers: taken both ways, one way, not reached"""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    orig, new = h9.sides()
    caves, helpers = COV[func]
    ranges = {'original': caves, 'new': []}
    for n, va in new.by_name.items():
        if any(n.startswith(h) for h in helpers):
            ranges['new'].append((va, new.extent(va)))
    out = []
    for label, side in (('original', orig), ('new', new)):
        s = seen.get(label, set())
        both = one = none = 0
        miss = []
        for lo, hi in ranges[label]:
            for ins in md.disasm(side.pe.read(lo, hi - lo), lo):
                if ins.mnemonic.startswith('j') and ins.mnemonic != 'jmp' and ins.op_str.startswith('0x'):
                    if ins.address not in s:
                        none += 1
                        miss.append('%x unreached' % ins.address)
                        continue
                    t, f = int(ins.op_str, 16) in s, ins.address + ins.size in s
                    if t and f:
                        both += 1
                    else:
                        one += 1
                        miss.append('%x %s only' % (ins.address, 'taken' if t else 'not taken'))
        out.append('%s: %d jcc both ways, %d one way, %d unreached%s' % (
            'GWX caves' if label == 'original' else 'our helpers', both, one, none,
            (' (' + ', '.join(miss) + ')') if miss else ''))
    return '; '.join(out)


def spill_only(res):
    ex = res.get('examples') or []
    return ex and all(all('fp multiset' in d and 'original only []' in d for d in e['diffs']) and len(e['diffs']) == 1
                      for e in ex)


def run1(func, label, kw, cfg, fpcw, cases, fpx):
    n2cp.apply(E, cfg)
    E.FPX = fpx
    kk = dict(kw)
    kk['names'] = h9.all_names(func, kk.get('names', ()))
    return h9.run(func, cases=cases, fpcw=fpcw, quiet=True, show=1, **kk)


def main(argv):
    only, ncases, fpcws, save, neg = None, 16, (0x037f, 0x027f, 0x007f), None, '--neg' in argv
    i = 0
    while i < len(argv):
        if argv[i] == '--only':
            only = argv[i + 1]; i += 2
        elif argv[i] == '--cases':
            ncases = int(argv[i + 1]); i += 2
        elif argv[i] == '--fpcw':
            fpcws = (0x037f, 0x027f, 0x007f) if argv[i + 1] == 'both' else (int(argv[i + 1], 0),); i += 2
        elif argv[i] == '--save':
            save = argv[i + 1]; i += 2
        else:
            i += 1
    modes = ['absent', 'present', 'on'] if not neg else ['neg']
    if os.environ.get('N2_MODES'):
        modes = os.environ['N2_MODES'].split(',')
    bad = 0
    for func, gen in FUNCS.items():
        if only and func != only:
            continue
        for mode in modes:
            tot = dict(runs=0, cases=0, equal=0, close=0, timeout=0, fault=0, different=0, spill=0, failed=0)
            if mode in ('absent', 'present'):
                set_orig(STEAM)
                runs = gen(False)
            else:
                set_orig(GWX)
                runs = gen(True)
            negs = []
            if mode == 'neg':       # every negative control on the first ON run of the function
                lab, kw, ex = runs[0]
                keys = {'10013360': ('externalTorpedoReload', 'internalTorpedoReload'),
                        '10007c10': ('shipSpeedWind',)}.get(func, ())
                for k in keys:      # (GWX's selectors stay on: gwx_opts)
                    negs.append(('our %s off' % k, kw, dict(ex, opts=dict(ALL_ON, **{k: 0}), gwx_opts=ALL_ON)))
                negs.append(('interface absent on ours', kw, dict(ex, mode='absent', gwx=True)))
                if func == '10013360':
                    negs += reload_negs()
                if func == '1002fe80':
                    lab, kw, ex = runs[1]      # (src 100, live 150)
                    negs = [('interface absent on ours', kw, dict(ex, mode='absent', gwx=True))]
                runs = negs
            n2cp.CUR['cov'] = {} if mode == 'on' else None
            for label, kw, ex in runs:
                cfg = dict(ex)
                cfg.setdefault('mode', 'on' if mode in ('on', 'neg') else mode)
                if cfg['mode'] == 'on' and 'opts' not in cfg:
                    cfg['opts'] = dict(ALL_ON)
                for cw in fpcws:
                    fpx = mode in ('absent', 'present')
                    res = run1(func, label, kw, cfg, cw, ncases, fpx)
                    kind = 'PASS' if res['ok'] else 'FAIL'
                    if not res['ok'] and fpx and spill_only(res):
                        res = run1(func, label, kw, cfg, cw, ncases, False)
                        kind = 'PASS-SPILL' if res['ok'] else 'FAIL'
                        tot['spill'] += res['ok']
                    tot['runs'] += 1
                    for k in ('cases', 'equal', 'close', 'timeout', 'fault', 'different'):
                        tot[k] += res[k]
                    if kind == 'FAIL':
                        tot['failed'] += 1
                    if (kind == 'FAIL') != (mode == 'neg'):
                        bad += 1
                        print('  %s %s %s fpcw %#x %s: %s' % ('UNEXPECTED' if mode == 'neg' else 'FAIL', func,
                                                             mode, cw, label, res['examples'][:1]))
                    elif mode == 'neg':
                        print('  neg %s fpcw %#x %s: FAIL as expected: %s' % (func, cw, label,
                                                                          str(res['examples'][:1])[:300]))
            print('%s %s %s: %d runs, %d cases: %d equal, %d timeout, %d fault, %d DIFFERENT, %d PASS-SPILL, '
                  '%d failed runs' % (func, res and res.get('function'), mode, tot['runs'], tot['cases'],
                                      tot['equal'], tot['timeout'], tot['fault'], tot['different'], tot['spill'],
                                      tot['failed']))
            if mode == 'on':
                tot['coverage'] = cov_report(func, n2cp.CUR['cov'])
                print('  coverage: ' + tot['coverage'])
            n2cp.CUR['cov'] = None
            sys.stdout.flush()
            if save:
                with open(save, 'a') as fh:
                    fh.write(json.dumps(dict(func=func, mode=mode, new=h9.NEW, **tot)) + '\n')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
