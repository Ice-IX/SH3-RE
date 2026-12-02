r"""n2sub.py NEW [--only 10016d40|10009f20] [--neg] [--jobs J]: N2's ON runs of the two hooked functions whose
evidence harnesses are subprocess ones (docs/community-patches/N2.md "Verification"):
  cmdr_AIFight::Detect (10016d40): p10sim's Detect world (detect_world, copied here with the wolfpack inputs)
      against GWX's SH3Sim (--original), the sensor WP_Visual (MaxRange 29999) or not, the distance below /
      in / above the 1000 / 6000 m bands, the mission fog, the two target slots, the target's pointer bit
      0x100, the game minute (CGameSim +0x836, our m_pGame = GWX's g_pSim);
  unit_Submarine::vf42 (10009f20): p8sim's propeller worlds (ship(), every state), with the electric engine's
      power raised so that the drain crosses 1 W and 22000 W.
Each run goes through the projects' ec.py with site/sitecustomize.py (n2cp.py's stand-ins, mode on; the cave /
helper coverage to a log).  --neg: the negative controls (our switch off, the interface absent on ours): must
FAIL.  Environment: P10_KERNEL (our Kernel.dll, p10sim cases), EMUCHECK_FPX is set to 0 (the caves' compare
operands are not ours)."""
import concurrent.futures as cf
import json
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
EXP = os.path.normpath(os.path.join(HERE, '..', '..'))
GWX = os.environ.get('N2_GWX', r'E:\SH3\build\n2\gwx_sim.act')
ALL_ON = dict(externalTorpedoReload=1, internalTorpedoReload=1, wolfpackSensor=1, batteryFullDrain=1,
              shipSpeedWind=1, shallowWaterAsdic=1, internalReloadMinDepth=16.0, batteryMinDrainW=22000.0)


# ------------------------------------------------------------------ Detect (p10sim's world, copied)
def detect_runs():
    sys.path.insert(0, os.path.join(EXP, 'p10sim'))
    import cases as C       # (p10sim's registry: building it registers p10's runs too; they are not run here)
    from mk import code_write
    out = []

    def world(dist, maxr, obit, minute):
        w, ids, ex = C.ship_world('cmdr_AIFight', npts=1, flags=1, side=0)
        pt = ids['pts'][0]
        fields = {0x130: w.obj(0x100, {0x5c: 3}), 0xb0: 900.0, 0xb4: 5.0, 0xb8: 2400.0,
                  0x10c: -5.0, 0x110: -8.0, 0x114: -20.0, 0x118: 5.0, 0x11c: 12.0, 0x120: 20.0,
                  0x124: 6.0, 0x128: 10.0, 0x12c: 40.0, 0xf4: 2.0, 0xf8: 0.0, 0xfc: 3.0}
        if ((w.next >> 8) & 1) != obit:          # (the target's address bit 0x100: W allocates 0x100-aligned)
            w.obj(0x40, {})
        w2u = w.obj(0x600, fields, vt='??_7unit_Ship@@6B@')
        assert ((w2u >> 8) & 1) == obit
        u = w.obj(0x240, {0x84: w2u, 0xa4: w.obj(0x100, {0x5c: 3}), 0xa8: 1, 0xc8: struct.pack('<d', 10.0),
                          0x198 + 0x4c: 0}, vt='??_7cmdr_AIUnit@@6B@')
        sensors = []
        for t in range(4):
            if t == 3:
                sensors.append(0)
                continue
            s = w.obj(0x100, {0xac: t, 0xb0: 10.0, 0xb4: maxr if t == 0 else 8000.0,
                              0xb8: -50.0 if t == 2 else 0.0, 0xbc: 100.0, 0xc0: -0.5, 0xc4: 1.0, 0xc8: -1.0,
                              0xcc: 1.0, 0xd0: 0.0, 0xd4: 0.0, 0xd8: bytes([1])})
            sensors.append(s)
        arm = w.obj(0x20, {0: 0, 4: 0, 8: 0, 0xc: sensors[0], 0x10: sensors[1], 0x14: sensors[2],
                           0x18: sensors[3]})
        w.set(ids['me'], 0xd8, arm)
        w.set(pt, 0x18, 1)
        w.set(pt, 0x4c, u)
        w.set(pt, 0x10, 30.0)
        for off, v in ((0x74, 905.0), (0x78, 4.0), (0x7c, 2390.0)):
            w.set(pt, off, v)
        w.set(ids['simman'], 0xdb4, 5000.0)
        w.set(ids['simman'], 0xdb8, 1.5)
        w.set(ids['game'], 0x834, (minute << 16) | 13)       # wHour 13, wMinute
        ex = list(ex) + [
            '--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' + code_write(0, [0.6, 0.0, 0.8], ret_float=dist),
            '--code', 'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z=' + code_write(0, [0.3, 0.1, 0.9])]
        r = w.opts() + ex + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=0x%08x' % pt, '--follow-tree', '2',
                             '--cases', '12'] + C.args(C.k(ids['me']), C.k(u), 'f:0:10')
        return r, ids, w2u

    base = dict(dist=3000.0, maxr=29999.0, obit=1, minute=2, fog=0, slots='full')
    vals = dict(dist=(500.0, 999.9, 1000.0, 3000.0, 6000.0, 6000.5, 7000.0, float('nan')), maxr=(29999.0, 8000.0, 29998.0),
                obit=(0, 1), minute=(2, 4, 8, 3, 0x12, 0x14, 0x1f, 0), fog=(0, 2, 3, 5, -1),
                slots=('none', 'one', 'full', 'o0', 'o1'))
    sys.path.insert(0, os.path.join(EXP, 'p9'))
    from c9lib import ofat
    for o in ofat([base, dict(base, slots='none'), dict(base, dist=500.0)], **vals):
        r, ids, w2u = world(o['dist'], o['maxr'], o['obit'], o['minute'])
        x, y = 0x3a000000, 0x3a000100
        sl = {'none': (0, 0), 'one': (x, 0), 'full': (x, y), 'o0': (w2u, 0), 'o1': (x, w2u)}[o['slots']]
        cfg = dict(mode='on', opts=dict(ALL_ON), gsim=ids['game'],
                   live={0x118: ['i', o['fog']], 0x174: ['u', sl[0]], 0x178: ['u', sl[1]]})
        out.append(('10016d40', '%s' % o, r, cfg))
    return out


# ------------------------------------------------------------------ unit_Submarine::vf42 (p8sim's worlds)
def vf42_runs():
    os.environ.setdefault('P8_NEW', NEW)
    sys.path.insert(0, os.path.join(EXP, 'p8sim'))
    import cases as C8
    out = []
    for power in (1.0e3, 1.0e5, 1.0e7):
        for seed in range(32):
            rng = random.Random(seed)
            h = C8.Heap()
            o, _ = C8.ship(h, rng, 'unit_Submarine', extra={0x32c: rng.choice([0.0, 0.5, 100.0])})
            o += C8.gobj(0x3fe10000 + 0x10, {0: power})       # the engine's m_f10 (SShip300 power, W)
            r = ['--cases', '12', '--fill', 'floats', '--seed', str(seed + 1)] + o + \
                C8.args(rng.choice(['f:0:0.1', 'k:0x3f800000'])) + C8.tree(1) + h.opts()
            out.append(('10009f20', 'power %g seed %d' % (power, seed), r, dict(mode='on', opts=dict(ALL_ON))))
    return out


COVR = {'10016d40': ([(0x1004d15a, 0x1004d20a)], ['?CPSimWolfpack@']),
        '10009f20': ([(0x1004d20e, 0x1004d230)], [])}     # (ours: in the caller since 2026-12-01, no helper)


def one(func, label, r, cfg, fp, covlog):
    harness = 'p10sim' if func == '10016d40' else 'p8sim'
    sys.path.insert(0, os.path.join(EXP, harness))
    import json as _j
    import subprocess
    import tempfile
    env = dict(os.environ, N2CP=_j.dumps(cfg), N2CP_COV=covlog, EMUCHECK_FPX='0', EMUCHECK_NULL_FAULT='1',
               PYTHONPATH=os.path.join(HERE, 'site'))
    fd, af = tempfile.mkstemp(prefix='n2args_', suffix='.json')
    with os.fdopen(fd, 'w') as fh:
        _j.dump([func, '--new', NEW, '--original', GWX, '--fpcw', fp] + r, fh)
    try:
        p = subprocess.run([sys.executable, os.path.join(EXP, harness, 'ec.py'), '--argsfile', af],
                           capture_output=True, text=True, env=env, timeout=1800)
    finally:
        os.remove(af)
    line = next((l.strip() for l in reversed(p.stdout.splitlines()) if ' cases: ' in l), '')
    first = next((l.strip() for l in p.stdout.splitlines() if 'DIFFERENT:' in l), '')
    if not line:
        line = (p.stdout + p.stderr).strip()[-400:]
    return p.returncode, line, first


def cov_report(func, covlog):
    import capstone
    sys.path.insert(0, os.path.join(EXP, '..', 'tools'))
    import emucheck as E
    seen = {'original': set(), 'new': set()}
    if os.path.exists(covlog):
        for line in open(covlog):
            for k, v in json.loads(line).items():
                seen[k].update(v)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    new = E.Side('new', NEW, map_path=os.path.splitext(NEW)[0] + '.map')
    raw = open(GWX, 'rb').read()
    caves, helpers = COVR[func]
    out = []
    for label in ('original', 'new'):
        if label == 'original':
            import pefile
            pe = pefile.PE(data=raw)
            img = pe.get_memory_mapped_image()
            ranges = [(lo, hi, img[lo - 0x10000000:hi - 0x10000000]) for lo, hi in caves]
        else:
            ranges = []
            for n, va in new.by_name.items():
                if any(n.startswith(h) for h in helpers):
                    end = new.extent(va)
                    ranges.append((va, end, new.pe.read(va, end - va)))
        s = seen[label]
        both = one_ = none = 0
        miss = []
        for lo, hi, code in ranges:
            for ins in md.disasm(code, lo):
                if ins.mnemonic.startswith('j') and ins.mnemonic != 'jmp' and ins.op_str.startswith('0x'):
                    if ins.address not in s:
                        none += 1
                        miss.append('%x unreached' % ins.address)
                        continue
                    t, f = int(ins.op_str, 16) in s, ins.address + ins.size in s
                    if t and f:
                        both += 1
                    else:
                        one_ += 1
                        miss.append('%x %s only' % (ins.address, 'taken' if t else 'not taken'))
        out.append('%s: %d jcc both ways, %d one way, %d unreached%s' % (
            'GWX caves' if label == 'original' else 'our helpers', both, one_, none,
            (' (' + ', '.join(miss) + ')') if miss else ''))
    return '; '.join(out)


def main(argv):
    global NEW
    NEW = os.path.abspath(argv[0])
    only = argv[argv.index('--only') + 1] if '--only' in argv else None
    jobs = int(argv[argv.index('--jobs') + 1]) if '--jobs' in argv else 2
    neg = '--neg' in argv
    if only not in ('10016d40', '10009f20'):
        raise SystemExit('n2sub: --only 10016d40 or 10009f20 (p8sim and p10sim both have a module `cases`: '
                         'one function per process)')
    runs = detect_runs() if only == '10016d40' else vf42_runs()
    if neg:
        negs = []
        for func in sorted({r[0] for r in runs}):
            func_runs = [r for r in runs if r[0] == func]
            key = {'10016d40': 'wolfpackSensor', '10009f20': 'batteryFullDrain'}[func]
            # (vf42: the power-1e7 worlds, where the drain crosses 22000 W in some cases; a world whose cases all
            # stay below 1 W cannot fail: the count of failing ones is reported)
            for f, lab, r, cfg in (func_runs[:4] if func == '10016d40' else func_runs):
                negs.append((f, lab + ' [our %s off]' % key, r, dict(cfg, opts=dict(ALL_ON, **{key: 0}),
                                                                      gwx_opts=ALL_ON)))
                negs.append((f, lab + ' [interface absent on ours]', r, dict(cfg, mode='absent', gwx=True)))
        runs = negs
    covdir = os.path.join(os.path.dirname(NEW), 'n2cov')
    os.makedirs(covdir, exist_ok=True)
    tot = {}
    bad = 0
    with cf.ThreadPoolExecutor(jobs) as ex:
        futs = {}
        for i, (func, label, r, cfg) in enumerate(runs):
            for fp in ('0x037f', '0x027f', '0x007f'):
                log = os.path.join(covdir, '%s%s.jsonl' % (func, '_neg' if neg else ''))
                futs[ex.submit(one, func, label, r, cfg, fp, log)] = (func, label, fp)
        for fu in cf.as_completed(futs):
            func, label, fp = futs[fu]
            rc, line, first = fu.result()
            t = tot.setdefault(func, [0, 0])
            t[0] += 1
            failed = rc != 0
            t[1] += failed
            if failed != neg:
                bad += 1
            tag = ('FAIL as expected' if neg else 'FAIL') if failed else ('UNEXPECTED PASS' if neg else 'PASS')
            if failed or neg:
                print('%s %s %s fpcw %s: %s | %s' % (tag, func, label, fp, line[:300], first[:300]))
            sys.stdout.flush()
    for func, (n, f) in sorted(tot.items()):
        print('%s %s: %d runs, %d failed' % (func, 'neg' if neg else 'on', n, f))
        if not neg:
            print('  coverage: ' + cov_report(func, os.path.join(covdir, '%s.jsonl' % func)))
    return 1 if bad else 0


NEW = None
if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
