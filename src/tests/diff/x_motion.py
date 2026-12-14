r"""x_motion.py: the SH3Sim motion steps (STAGE3A_WORKPLAN "6.3b results", target 2) for run_diff.py.

drv_motion.cpp (built once by VS2022) runs the same eleven units in both builds of SH3Sim.act: an obj_Hydro body
(in waves and on a flat sea), a ship (unit_Ship: engines UpdateEngines, rudder SAirWing::Act), a submarine (unit_Submarine:
tanks, depth keeping DepthCtl, planes, motors / diesels, fuel and battery) and amun_Torpedo, each iterated N steps
(10,000; --quick 1,000) at a fixed dt of 0.01 s and 1/30 s through the virtual Update.  Every 20th step (quick:
every 2nd) the state is a row: "<case> (dt)" the kinematics (position m, velocity m/s, angular velocity rad/s,
rotation, the game record), "<case> systems (dt)" the engines, shafts, rudder, planes, tanks, air, fuel, battery and
the discrete engine choice.  "<case> decisions (dt)" has every step: the thresholds the step takes, from the state
before it (the sea-grid vertex each hydro point reads in _SimMan::WaveHeight and its distance to the rounding
boundary; the submarine's air-intake target depth < m_f34C and depth - m_f34C).  All tables are iterated ones (column
step): run_diff reports the drift growth.

After the runs, run() writes OUT\motion_evidence.json and prints per case: the decision flips (count, the first
flipped step, the margins of every flip: how close to its threshold the state was) and the kinematic differences in
physical units (position m, velocity m/s, angular velocity rad/s, rotation entries) before the first flip and at the
end.

The driver needs one image static that VC7.1's .map does not list (Sim.cpp's s_aWaves, the sea grid's vertical
speeds): its address is read from _SimMan::WaveHeight's code in each build (the one fld or SSE2 movss dword [reg*4 + disp32]).
"""
import json
import os
import struct

import numpy as np
import pefile

SIDE = 'sim'
WAVEHEIGHT = '?WaveHeight@_SimMan@@QAEMMMPAM@Z'
SYMS = ['SH3Sim!?s_pSimMan@CSimController@@2PAV_SimMan@@A', 'SH3Sim!?g_fWavesAmplitude@@3MA',
        'SH3Sim!?g_fWavesAttenuation@@3MA', 'SH3Sim!s_aWaves', 'SH3Sim!??_7obj_Hydro@@6B@',
        'SH3Sim!??_7unit_Ship@@6B@', 'SH3Sim!??_7unit_Submarine@@6B@', 'SH3Sim!??_7amun_Torpedo@@6B@']
DTS = ('0.01', '0.0333')

R_TEMP = ('VC7.1 keeps float temporaries and named float locals in x87 registers (64-bit), VS2022 /fp:precise '
          'rounds each to 24 bits (the 6.3 mechanism)')
R_FLIP = ('the trajectories part at a threshold flip (see the decisions table of the case): ')
R_CELL = ("_SimMan::WaveHeight reads the sea grid's nearest vertex (no interpolation: the 2^23 round to nearest), "
          'so a hydro point within float noise of a cell boundary reads the neighbouring vertex in one build, a '
          'step in the buoyancy of that point')
R_AIR = ('unit_Submarine::ComputeForces air intake: SimApproach(air, depth < m_f34C, 0.125/s): a wave lifting the boat '
         'across the snorkel depth one step earlier in one build changes the diesel power (UpdateEngines: order x (2 air - 1))')
R_GROW = ('the errors of a turning or wave-driven body grow with time (a heading difference becomes an along-track '
          'offset): polynomial, not exponential; growth 50->100 % of the steps up to the listed factor')


def _b(kind, abs_=None, scale=None, flips=None, growth=None, why=''):
    b = {}
    if abs_ is not None:
        b['abs'] = abs_
    if scale is not None:
        b['scale_ulp'] = scale
    if flips is not None:
        b['flips'] = flips
    if growth is not None:
        b['growth'] = growth
    return (b, why)


# Measured maxima (full run, 10,000 steps) rounded up; STAGE3A_WORKPLAN "6.3b results".  'growth': the drift growth
# 50 -> 100 % accepted for the case (needs run_diff's verdict to read budget['growth'], see the 6.3b note).
BUDGET = {}
for dt in DTS:
    T = lambda case, suffix='': 'sim.%s%s (dt %s)' % (case, suffix, dt)  # noqa: E731
    for case, why in (('torpedo 30 kn gyro 60', ''), ('torpedo 40 kn gyro -30 waves', ''),
                      ('torpedo 44 kn gyro 90 deep', '')):
        BUDGET[T(case)] = _b('', scale=2, why='amun_Torpedo::Update: SimXform / SetRotation of float temporaries; ' +
                                              R_TEMP + '; <= 1 scale ulp, <= 2e-6 scene units (2e-5 m), drift x1.00')
    BUDGET[T('hydro body drop and roll flat')] = _b('', abs_=1e-5, growth=2.5, why='obj_Hydro::ComputeForces + '
        'CSimUnitBase::Update on a flat sea: <= 2e-6 m, no growth; ' + R_TEMP)
    BUDGET[T('ship 0 kn full ahead')] = _b('', abs_=5e-4, growth=2.5, why='unit_Ship from rest to 15 kn: '
        '<= 1.3e-4 m after 100 / 333 s (2 float ulps of the position); ' + R_TEMP)
    BUDGET[T('ship 0 kn full ahead', ' systems')] = _b('', scale=4000, growth=3, why='UpdateEngines thrust = power / '
        'max(|v|, 0.1): <= 0.75 N of 1e5 N; the 1/v at the 0.1 m/s floor amplifies the first steps; ' + R_TEMP)
    BUDGET[T('sub crash dive to 40 m')] = _b('', abs_=1e-3, growth=2.5, why='unit_Submarine crash dive on a flat '
        'sea: <= 3.1e-4 m; ' + R_TEMP)
    BUDGET[T('sub crash dive to 40 m', ' systems')] = _b('', scale=2000, growth=40, why='tanks, planes, '
        'shafts of the dive: <= 0.05 N thrust, plane angles <= 1e-5 rad; ' + R_TEMP)
    BUDGET[T('sub crash dive to 40 m', ' decisions')] = _b('', abs_=1e-3, growth=10, why='no flip; the margins '
        'are the state (<= 3.1e-4 m)')
    # threshold cases: waves (grid cells), the submarine's air intake
    for case, a, f, g, why in (
            ('hydro body drop and roll', 0.1, 60, 5000, R_CELL),
            ('ship 15 kn waves', 0.01, 40, 20, R_CELL),
            ('ship 8 kn rudder 20', 0.005, 20, 200, R_CELL),
            ('sub surfaced 10 kn rudder -15', 0.3, 400, 200, R_CELL + '; ' + R_AIR),
            ('sub 30 m to 15 m on motors', 0.02, 40, 200, R_AIR + ' (surfacing at the end of the climb)')):
        BUDGET[T(case)] = _b('', abs_=a, growth=g, why=R_FLIP + why + '; ' + R_GROW + '; ' + R_TEMP)
        BUDGET[T(case, ' decisions')] = _b('', abs_=a, flips=f, growth=g, why=R_FLIP + why +
                                           ' (margins: OUT\\motion_evidence.json)')
        BUDGET[T(case, ' systems')] = _b('', scale=2e7, growth=1e5, why=R_FLIP + why + '; the shaft angles '
                                         '(integrals of the shaft rates) and fuel / battery integrals part with it')


def s_awaves_rva(ctx, side):
    """the RVA of s_aWaves in one build: WaveHeight's fld dword ptr [reg*4 + disp32] (D9 04 xx, SIB scale 4,
    no base) into the image's data"""
    rd, maps = ctx.runs[side]
    pe = pefile.PE(os.path.join(rd, 'SH3Sim.act'), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    rva = ctx.names[side]['SH3Sim'][WAVEHEIGHT]
    code = pe.get_data(rva, 0x200)
    hits = set()
    for i in range(len(code) - 9):
        at = None
        if code[i] == 0xD9 and code[i + 1] == 0x04 and (code[i + 2] & 0xC7) == 0x85:
            at = i + 3                  # x87: fld dword ptr [reg*4 + disp32]
        elif (code[i] == 0xF3 and code[i + 1] == 0x0F and code[i + 2] in (0x10, 0x58, 0x59, 0x5C)
              and (code[i + 3] & 0xC7) == 0x04 and (code[i + 4] & 0xC7) == 0x85):
            at = i + 5                  # /arch:SSE2 (STAGE3_PLAN 3b): movss / addss / mulss / subss xmm, [reg*4 + disp32]
        if at is not None:
            disp = struct.unpack_from('<I', code, at)[0] - base
            if 0 < disp < pe.OPTIONAL_HEADER.SizeOfImage:
                hits.add(disp)
    if len(hits) != 1:
        raise SystemExit('x_motion (%s): s_aWaves not found in WaveHeight: %r' % (side, sorted(hits)))
    return hits.pop()


def _load(d, name):
    cols = [(c.split(':', 1)[1], c.split(':', 1)[0]) for c in open(os.path.join(d, name + '.cols')).read().split()]
    fmt = {'f': '<f4', 'd': '<f8', 'i': '<i4', 'I': '<i4', 'u': '<u4', 'b': 'u1'}
    dt = np.dtype([(n, fmt[k]) for n, k in cols])
    return np.fromfile(os.path.join(d, name + '.bin'), dtype=dt)


GROUPS = {'position m': ('x', 'y', 'z', 'record.x-origin', 'record.z-origin', 'record.y', 't.x', 't.y', 't.z'),
          'velocity m/s': ('vx', 'vy', 'vz', 'bodyv.x', 'bodyv.y', 'bodyv.z', 'v.x', 'v.y', 'v.z'),
          'angular velocity rad/s': ('wx', 'wy', 'wz'),
          'rotation': ('r00', 'r01', 'r02', 'r10', 'r11', 'r12', 'r20', 'r21', 'r22')}


def evidence(dirs):
    """the flips of the decisions tables and the kinematic differences in physical units"""
    ev = {}
    names = sorted(f[:-5] for f in os.listdir(dirs['v71']) if f.endswith('.cols'))
    for name in names:
        if ' systems (' in name or ' decisions (' in name:
            continue
        a, b = _load(dirs['v71'], name), _load(dirs['vs'], name)
        e = {'steps': int(a['step'][-1]) + 1}
        dname = name.replace(' (dt', ' decisions (dt')
        first = None
        if dname + '.cols' in os.listdir(dirs['v71']):
            da, db = _load(dirs['v71'], dname), _load(dirs['vs'], dname)
            fl = {}
            for col, marg, scale in (('cells', 'cell_margin_m', 1.0), ('air_target', 'air_margin_m', 1.0)):
                bad = np.nonzero(da[col] != db[col])[0]
                if not len(bad):
                    continue
                m = np.maximum(np.abs(da[marg][bad]), np.abs(db[marg][bad])).astype(float)
                fl[col] = {'flips': int(len(bad)), 'first step': int(da['step'][bad[0]]),
                           'first margins (VC7.1, VS2022) m': [float(da[marg][bad[0]]), float(db[marg][bad[0]])],
                           'max margin of a flip m': float(m.max()), 'median margin m': float(np.median(m))}
                first = bad[0] if first is None else min(first, bad[0])
            e['flips'] = fl
            if first is not None:
                e['first flip step'] = int(da['step'][first])
        for g, cols in GROUPS.items():
            cs = [c for c in cols if c in a.dtype.names]
            if not cs:
                continue
            d = np.max([np.abs(a[c].astype(float) - b[c].astype(float)) for c in cs], axis=0)
            e[g] = {'max': float(d.max()), 'end': float(d[-1])}
            if first is not None:
                pre = a['step'] < (e['first flip step'])
                e[g]['max before the first flip'] = float(d[pre].max()) if pre.any() else 0.0
        ev[name] = e
    return ev


def run(ctx):
    exe = ctx.build_driver('drv_motion.cpp')
    steps = 1000 if ctx.quick else 10000
    out = {}
    for side in ('v71', 'vs'):
        ctx.names[side]['SH3Sim']['s_aWaves'] = s_awaves_rva(ctx, side)
        d = os.path.join(ctx.out, 'res_motion_' + side)
        out[side] = ctx.run_driver(exe, side, SYMS, d, [steps])
    ev = evidence(out)
    with open(os.path.join(ctx.out, 'motion_evidence.json'), 'w') as f:
        json.dump(ev, f, indent=1)
    for name, e in ev.items():
        line = '  %-48s pos %.2g m (end %.2g), v %.2g m/s, w %.2g rad/s' % (
            name, e['position m']['max'], e['position m']['end'], e['velocity m/s']['max'],
            e.get('angular velocity rad/s', {}).get('max', 0.0))
        for col, fl in e.get('flips', {}).items():
            line += '; %s: %d flips from step %d, margins <= %.2g m (first %.2g / %.2g), pos before %.2g m' % (
                col, fl['flips'], fl['first step'], fl['max margin of a flip m'], fl['first margins (VC7.1, VS2022) m'][0],
                fl['first margins (VC7.1, VS2022) m'][1], e['position m'].get('max before the first flip', 0))
        print(line, flush=True)
    return [out]
