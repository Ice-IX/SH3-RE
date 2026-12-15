r"""t7cases.py: the T7 cases of the category B switches and stability fixes that run in the emulator (t7emu.py).

Each case: one function of one image, the switches (and fix ids) whose code it holds, the original's address (the
FUNCTION annotation of our source) and our decorated name, the inputs of the off check (generated ones plus fixed
objects that reach the switch) and, where the spec can be checked in the function, an `on` check: a list of
(description, ok) for our build with the switch on.  The expected values of the on checks are those of
docs/stability/GAMEPLAY_FIXES.md (the "With the fix" text of the entry named in `entry`); the off check compares
with the emulated original, so its expectations are the original's own results.

Object layouts are those of our headers; the off check verifies them indirectly: a wrong offset would make the
directed inputs miss the switch (the case then fails for "not reached") or the original and ours differ.
"""
import math
import struct

from t7emu import obj, fbytes, ibytes, random_cases, wint, wfloat, written

P = lambda v: struct.pack('<I', v & 0xffffffff)     # noqa: E731
ZERO_REGS = {'eax': 0, 'ecx': 0, 'edx': 0, 'ebx': 0, 'esi': 0, 'edi': 0, 'ebp': 0}
NOARGS = [0] * 12


def regs(**kw):
    r = dict(ZERO_REGS)
    r.update(kw)
    return r


def fake_vtable(at, n=24):
    """A vtable at `at` whose slot i points to the fake code address at + 0x800 + 16 i (an indirect call there is a
    stub: emucheck records 'indirect:0x...' and returns RET_OF's value for it)."""
    return {at: b''.join(P(at + 0x800 + 16 * i) for i in range(n))}


def slot(at, i):
    return 'indirect:0x%08x' % (at + 0x800 + 16 * i)


# --------------------------------------------------------------------------- anim.act
def _isplaying_ov(nodes_first, running=1):
    this, a1, a2, node, ctl = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {this + 0x40: P(a1),
          a1 + 0x04: P(a2), a1 + 0x28: P(node if nodes_first else 0),
          a2 + 0x04: P(0), a2 + 0x28: P(0),
          node + 0x0c: P(ctl), ctl + 0x3c: bytes([running, 0, 0, 0])}
    return ov


def isplaying_off():
    this = obj(0)
    return [(regs(ecx=this), NOARGS, _isplaying_ov(n, r)) for n in (0, 1) for r in (0, 1)] + \
        random_cases(20, ecx_spec='p')


def isplaying_on(pair, f):
    this = obj(0)
    out = []
    for nodes, running, want in ((0, 0, 0), (1, 1, 1), (1, 0, 0)):
        r = pair.run_new(f, regs(ecx=this), NOARGS, _isplaying_ov(nodes, running), ['FixAnimationEndDetection'], True)
        out.append(('first animation %s parts%s: playing %d' % ('with' if nodes else 'without',
                                                                ', running' if running and nodes else '', want),
                    r['outcome'] == 'return' and (r['regs']['eax'] & 0xff) == want))
    return out


def _extanim_ov(lo, hi, init=0):
    this = obj(0)
    return {this + 0x44: fbytes(lo, hi), this + 0x50: P(0), this + 0x64: bytes([init, 0, 0, 0])}


def extanim_off():
    this = obj(0)
    return [(regs(ecx=this), NOARGS, _extanim_ov(lo, hi, i)) for lo, hi in ((5, 5), (0, 0), (1, 4)) for i in (0, 1)] + \
        random_cases(20, ecx_spec='p')


def extanim_on(pair, f):
    this = obj(0)
    out = []
    for lo, hi, want in ((5.0, 5.0, 15.0), (-2.0, -2.0, 8.0), (1.0, 4.0, None)):
        r = pair.run_new(f, regs(ecx=this), NOARGS, _extanim_ov(lo, hi), ['FixExtAnimEmptyRange'], True)
        got = wfloat(r, this + 0x48)
        out.append(('MinValue %g MaxValue %g: MaxValue %s' % (lo, hi, 'becomes %g' % want if want is not None
                                                             else 'unchanged'),
                    r['outcome'] == 'return' and got == want))
    return out


# --------------------------------------------------------------------------- EnvSim.act
WIND_RECEIVER = 0xB056FA34
FAST_GENERATOR = 0x2D4176A5


def _wind_setup(kind_of):
    """GlobalWind::Action: target (this+0x2C) -> object whose renderControllers (+0xA0) is one controller with a
    fake vtable: GetClassID (slot 1) answers a particle generator's id, IsKindOf (slot 2) `kind_of`."""
    this, objt, ctl, vt = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x2c: P(objt), objt + 0xa0: P(ctl), ctl: P(vt), ctl + 4: P(0)}
    ov.update(fake_vtable(vt))
    rets = {slot(vt, 1): FAST_GENERATOR, slot(vt, 2): kind_of}
    return this, ctl, ov, rets


def _wind_pops(pair):
    vt = obj(3)
    pair.opts['pops'][vt + 0x800 + 16 * 2] = 4      # IsKindOf(classID): thiscall, ret 4


def wind_off(pair):
    _wind_pops(pair)
    out = []
    for k in (0, 1):
        this, ctl, ov, rets = _wind_setup(k)
        out.append((regs(ecx=this), NOARGS, ov, rets))
    return out


def wind_on(pair, f):
    import emucheck
    _wind_pops(pair)
    out = []
    for k, want in ((1, True), (0, False)):
        this, ctl, ov, rets = _wind_setup(k)
        emucheck.RET_OF.update(rets)
        try:
            r = pair.run_new(f, regs(ecx=this), NOARGS, ov, ['FixGlobalWindOnEffects'], True)
        finally:
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        got = written(r, ctl + 0x70, 12) is not None
        out.append(('a controller that %s a wind receiver %s the wind' % ('is' if k else 'is not',
                                                                         'gets' if want else 'does not get'),
                    r['outcome'] == 'return' and got == want))
    return out


def _sun_case(seed):
    """SunHorizontal(lon, lat, date, &alt, &az, unused): SunEquatorial runs for real (follow); the declination
    handed to HorizontalCoords (its 7th and 8th argument dwords, a double) is checked."""
    date, alt, az = obj(0), obj(1), obj(2)
    return (regs(), [f32_(0.3 * seed), f32_(0.8), date, alt, az, 0] + [0] * 6, {})


def f32_(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def sun_off():
    return [_sun_case(s) for s in range(8)]


def _dec_arg(res):
    for c in res['calls']:
        if any('HorizontalCoords' in n for n in c['callee']):
            a = c['args'] if len(c['args']) >= 8 else c.get('stack') or []   # (cdecl: the stack window)
            return struct.unpack('<d', struct.pack('<II', a[6], a[7]))[0] if len(a) >= 8 else None
    return None


def sun_on(pair, f):
    pair.follow([(0x10007660, '?SunEquatorial@@YAXNPAN0@Z')])     # HorizontalCoords a stub: its arguments seen
    out = []
    for s in range(8):
        regs_, args, ov = _sun_case(s)
        off = pair.run_new(f, regs_, args, ov, case=s)
        on = pair.run_new(f, regs_, args, ov, ['FixSunDeclination'], True, case=s)
        a, b = _dec_arg(off), _dec_arg(on)
        good = a is not None and b is not None and -1 <= a <= 1 and abs(b - math.asin(a)) <= 1e-12
        out.append(('case %d: HorizontalCoords gets asin(%.6f) = %s (off: the sine)' % (
            s, a if a is not None else float('nan'), b), good))
    return out


def _flood_ov(floods, zones=True, states=True):
    this, zc, st, vt = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x50: P(zc if zones else 0), zc: P(vt), zc + 0x38: P(st if states else 0)}
    ov.update(fake_vtable(vt))
    for i, fl in enumerate(floods):
        ov[st + 0x68 * i + 0x1c] = fbytes(fl)
    return ov


def _flood_rets(n):
    vt = obj(3)
    return {slot(vt, i): n for i in range(24)}      # every virtual of the zones controller answers n (GetZoneCount)


FLOOD_SETS = [([0.0, 0.0], True), ([0.0, 0.5], True), ([0.25, 0.0], True), ([0.0, 0.0], False)]


def flood_off():
    this = obj(0)
    return [(regs(ecx=this), NOARGS, _flood_ov(fl, z), _flood_rets(len(fl))) for fl, z in FLOOD_SETS]


def flood_on(pair, f):
    import emucheck
    this = obj(0)
    out = []
    for fl, z in FLOOD_SETS + [([0.5], False)]:
        want = bool(z and any(x > 0 for x in fl))
        rets = _flood_rets(len(fl))
        emucheck.RET_OF.update(rets)
        try:
            r = pair.run_new(f, regs(ecx=this), NOARGS, _flood_ov(fl, z, z), ['FixAnyCompartmentFlooding'], True)
        finally:
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        out.append(('zones %s, flood levels %s: %s' % ('present' if z else 'missing', fl, want),
                    r['outcome'] == 'return' and bool(r['regs']['eax'] & 0xff) == want))
    return out


CASES = [
    {'name': 'AnimationControl::IsPlaying', 'image': 'anim', 'ova': 0x10001180,
     'sym': '?IsPlaying@AnimationControl@@UAE_NXZ', 'ret': 'bool',
     'switches': ['FixAnimationEndDetection'], 'entry': 'COL-83', 'off': isplaying_off, 'on': isplaying_on,
     'spec': 'an animation without parts is not playing'},
    {'name': 'MngExtAnim::Action', 'image': 'anim', 'ova': 0x10002740, 'sym': '?Action@MngExtAnim@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixExtAnimEmptyRange'], 'entry': 'COL-96', 'off': extanim_off, 'on': extanim_on,
     'spec': 'an empty MinValue..MaxValue range gets the width 10'},
    {'name': 'GlobalWind::Action', 'image': 'envsim', 'ova': 0x10004c50, 'sym': '?Action@GlobalWind@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixGlobalWindOnEffects'], 'entry': 'GC-02', 'off': wind_off, 'on': wind_on,
     'spec': 'every controller of the wind receiver family gets the wind'},
    {'name': 'SunHorizontal', 'image': 'envsim', 'ova': 0x10007c10, 'sym': '?SunHorizontal@@YA_NMMPAUEnvDate@@PAM11@Z',
     'ret': 'bool', 'switches': ['FixSunDeclination'], 'entry': 'GC-06', 'off': sun_off, 'on': sun_on,
     'follow': [(0x10007660, '?SunEquatorial@@YAXNPAN0@Z'), (0x100078b0, '?HorizontalCoords@@YAXNMMNNPAM0@Z')],
     'spec': 'the declination angle, not its sine, goes to HorizontalCoords'},
    {'name': 'CShipDamageState::HasFlooding', 'image': 'sh3collisions', 'ova': 0x10011ec0,
     'sym': '?HasFlooding@CShipDamageState@@UAE_NXZ', 'ret': 'bool', 'switches': ['FixAnyCompartmentFlooding'],
     'fixes': ['COL-14'], 'entry': 'COL-14', 'off': flood_off, 'on': flood_on,
     'spec': 'true when any zone floods; false without zones (no NULL read)'},
]
