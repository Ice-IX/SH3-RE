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


RAD = 0.017453292


def _wrap01(x):
    return x - math.floor(x)


def _cdist(a, b):
    """Distance of two texture offsets on the unit circle (wrapped into [0, 1))."""
    d = abs(_wrap01(a) - _wrap01(b))
    return min(d, 1.0 - d)


def _clouds_ov(heading, u, v, speed=15.0, scale=1, angle=0.0, changing=0, cur=0, change=0, trans=0.0):
    """Clouds (this): rendered (+0x134, so no texture loading), time scale +0x54, wind speed +0x60, heading +0x64,
    the downwind vector (east, north) of SetWindHeading at +0x58 / +0x5c, the front's angle heading + 90 (radians)
    at +0x164, scroll U / V +0x148 / +0x14c, scroll angle +0x150, the weather state (+0x68 ChangeToWeather, +0x80
    CurrentWeather, +0x154 changing, +0x158 / +0x15c from / to, +0x160 transition)."""
    this = obj(0)
    a = (heading + 180.0) * RAD
    wa = (heading + 90.0) * RAD
    if wa >= 6.283185:
        wa -= 6.283185
    ov = {this + 0x54: ibytes(scale), this + 0x58: fbytes(math.sin(a), math.cos(a), speed, heading),
          this + 0x68: ibytes(change), this + 0x7c: fbytes(0.5), this + 0x80: ibytes(cur),
          this + 0x134: bytes([1, 0, 0, 0]), this + 0x148: fbytes(u, v, angle),
          this + 0x154: bytes([changing, 0, 0, 0]) + ibytes(cur, change) + fbytes(trans, wa),
          this + 0x168: P(0)}
    return this, ov


CLOUD_SETS = [  # heading, U, V, speed, time scale, dt, scroll angle
    (0.0, 0.5, 0.5, 15.0, 1, 1.0, 0.0), (45.0, 0.001, 0.999, 10.0, 1, 0.5, 0.0), (90.0, 0.999, 0.001, 15.0, 8, 1.0, 0.0),
    (135.0, 0.0, 0.0, 5.0, 1, 2.0, 0.0), (180.0, 0.25, 0.75, 15.0, 1024, 10.0, 0.0),
    (225.0, 0.75, 0.25, 7.5, 64, 1.0, 0.0), (270.0, 0.5, 0.001, 12.0, 2, 1.0, 0.0), (315.0, 0.001, 0.5, 15.0, 1, 1.0, 0.3)]


def clouds_action_off():
    out = []
    for h, u, v, sp, sc, dt, ang in CLOUD_SETS:
        this, ov = _clouds_ov(h, u, v, sp, sc, ang)
        out.append((regs(ecx=this), [f32_(dt)] + [0] * 11, ov))
    # the weather transition: running (from clear to rain clouds) and starting
    this, ov = _clouds_ov(30.0, 0.4, 0.6, changing=1, cur=0, change=2, trans=0.2)
    out.append((regs(ecx=this), [f32_(1.0)] + [0] * 11, ov))
    this, ov = _clouds_ov(30.0, 0.4, 0.6, changing=0, cur=0, change=1)
    out.append((regs(ecx=this), [f32_(1.0)] + [0] * 11, ov))
    return out


def clouds_action_on(pair, f):
    """GC-17: the dome's texture coordinates run u = east, v = south and the vertex program adds (U, V), so the
    picture moves by (-dU, -dV) in (u, v), i.e. by (-dU) east and (+dV) north: downwind with the fix (upwind in
    1.4b, checked on the same inputs with the switch off)."""
    out = []
    for h, u, v, sp, sc, dt, ang in CLOUD_SETS:
        this, ov = _clouds_ov(h, u, v, sp, sc, ang)
        d = sc * sp * 0.0005 * dt
        a = (h + 180.0) * RAD
        east, north = math.sin(a), math.cos(a)
        ex, ny = math.cos(ang) * east + math.sin(ang) * north, math.cos(ang) * north - math.sin(ang) * east
        res = {}
        for name, sw in (('on', ['FixCloudDriftDirection']), ('off', [])):
            r = pair.run_new(f, regs(ecx=this), [f32_(dt)] + [0] * 11, ov, sw, True)
            res[name] = (r['outcome'] == 'return', wfloat(r, this + 0x148), wfloat(r, this + 0x14c))
        ok, nu, nv = res['on']
        good = ok and nu is not None and nv is not None and 0.0 <= nu < 1.0 and 0.0 <= nv < 1.0 and \
            _cdist(nu, u - ex * d) < 1e-4 and _cdist(nv, v + ny * d) < 1e-4
        if good and d < 0.25 and ang == 0.0:
            # (the picture's step, where it is unambiguous: less than a quarter turn of the texture)
            du = (nu - u + 0.5) % 1.0 - 0.5
            dv = (nv - v + 0.5) % 1.0 - 0.5
            good = (-du) * east + dv * north > 0.99 * d
            ok0, ou, ovv = res['off']
            du0 = (ou - u + 0.5) % 1.0 - 0.5
            dv0 = (ovv - v + 0.5) % 1.0 - 0.5
            good = good and ok0 and (-du0) * east + dv0 * north < -0.99 * d     # (1.4b: upwind)
        out.append(('heading %g, U %g, V %g, step %g: the clouds move downwind, U / V wrapped into [0, 1)'
                    % (h, u, v, d), good))
    return out


def _render_ov(heading, changing, trans=0.3):
    """Clouds::BeforeRender(cam, tr, render): rendered, CurrentWeather 0, ToWeather 1, the program (+0x104) without
    an error text (+0x34), no WaterReflection (+0x168); the camera and the transform are generated memory."""
    this, ov = _clouds_ov(heading, 0.25, 0.75, changing=changing, cur=0, change=1, trans=trans)
    prog = obj(3)
    ov[this + 0x104] = P(prog)
    ov[prog + 0x34] = P(0)
    return this, ov


RENDER_HEADINGS = (0.0, 60.0, 135.0, 200.0, 290.0)
# 1.4b constructs its two Transform3D with Kernel's Transform3D(bool), ours with Kernel's Transform3D::Init(bool, bool)
# (the inline header constructor): both silent stubs (the matrices are stack objects, not compared), and their IAT
# slots' reads left out (1.4b's 0x1001508c; ours added by clouds_render_off from our map)
T3D_CTOR_ORIG = 'imp:kernel.dll!??0Transform3D@@QAE@_N@Z'
T3D_INIT_NEW = 'imp:kernel.dll!?Init@Transform3D@@QAEX_N0@Z'
RENDER_OWN_READS = [(0x1001508c, 0x10015090)]


def _t3d_stubs(on):
    import emucheck
    for name, code in ((T3D_CTOR_ORIG, b'\x8b\xc1\xc2\x04\x00'), (T3D_INIT_NEW, b'\xc2\x08\x00')):
        if on:
            emucheck.INTRINSICS[name] = code
            emucheck.SILENT.add(name)
        else:
            emucheck.INTRINSICS.pop(name, None)
            emucheck.SILENT.discard(name)


def clouds_render_off(pair):
    """The off and teeth checks compare the shader constants too (--deref: the 12 x 4 floats LoadVParameters gets;
    the stack is filled alike on both sides, so the parts the stubs leave unwritten agree); clouds_render_on, which
    runs after them, turns DEREF and the stubs off again."""
    import emucheck
    emucheck.DEREF = 192
    _t3d_stubs(True)
    imp = pair.new.by_name.get('__imp_?Init@Transform3D@@QAEX_N0@Z')
    if imp and (imp, imp + 4) not in RENDER_OWN_READS:
        RENDER_OWN_READS.append((imp, imp + 4))
    out = []
    for h in RENDER_HEADINGS:
        for ch in (1, 0):
            this, ov = _render_ov(h, ch)
            out.append((regs(ecx=this), [obj(1), obj(2), 1] + [0] * 9, ov))
    return out


def _front_constants(r):
    """c6 / c7 of the first LoadVParameters call (v[12][4], its 5th argument)."""
    for c in r['calls']:
        if any('LoadVParameters' in n for n in c['callee']):
            b = (c.get('deref') or {}).get(4)
            if b and len(b) >= 128:
                v = struct.unpack('<32f', b[:128])
                return v[24:28], v[28:32]
    return None


def clouds_render_on(pair, f):
    """GC-17: oT1.x = c6.x u + c6.y v + c6.w with c6.w = m_fTransition growing, so the front (a line of constant
    oT1.x) moves by -(c6.x, c6.y) in (u, v) = (east, south): with the fix that is the downwind direction
    (east, -north) of the heading (1.4b: upwind, checked with the switch off); c7 = (-c6.y, c6.x)."""
    import emucheck
    out = []
    emucheck.DEREF = 192
    _t3d_stubs(True)
    try:
        for h in RENDER_HEADINGS:
            this, ov = _render_ov(h, 1)
            a = (h + 180.0) * RAD
            down = (math.sin(a), -math.cos(a))      # downwind in (u, v)
            got = {}
            for name, sw in (('on', ['FixCloudDriftDirection']), ('off', [])):
                r = pair.run_new(f, regs(ecx=this), [obj(1), obj(2), 1] + [0] * 9, ov, sw, True)
                got[name] = _front_constants(r) if r['outcome'] == 'return' else None
            good = got['on'] is not None and got['off'] is not None
            if good:
                (c6, c7), (o6, o7) = got['on'], got['off']
                move = (-c6[0], -c6[1])
                move0 = (-o6[0], -o6[1])
                good = (move[0] * down[0] + move[1] * down[1] > 0.9999 and
                        move0[0] * down[0] + move0[1] * down[1] < -0.9999 and
                        abs(c6[3] - 0.3) < 1e-7 and abs(c7[0] + c6[1]) < 1e-7 and abs(c7[1] - c6[0]) < 1e-7 and
                        c7[3] == 0.0)
            out.append(('heading %g: the weather front moves downwind (c6 = (cos, sin) of heading - 90)' % h, good))
    finally:
        emucheck.DEREF = 0
        _t3d_stubs(False)
    return out


def _animate_ov(start_h, end_h, speed, end_speed, max_speed=15.0, min_speed=0.45, clouds=True):
    """SEnvMgr::Animate(dt) on a machine that is not the master, without the controllers' weather data (+0x60 = 1:
    no weather period, no messages), the ship check not due (+0x3f8 = 0, +0x3fc = 0), session mode 3 off (+0x4dc).
    Heading / speed (+0x3c8 / +0x3cc), their targets (+0x3d0 / +0x3d4), change speeds (+0x3b0 1 deg/s, +0x3b4 0.1),
    Min / MaxWind (+0x3dc / +0x3e0); the game root (+0x394) holds the sea's wind direction at +0x3e8 (a stale one)."""
    this, root = obj(0), obj(1)
    ov = {this + 0x60: bytes([1, 0, 0, 0]), this + 0x388: P(obj(2) if clouds else 0), this + 0x394: P(root),
          this + 0x3b0: fbytes(1.0, 0.1), this + 0x3c8: fbytes(start_h, speed, end_h, end_speed),
          this + 0x3dc: fbytes(min_speed, max_speed), this + 0x3f8: fbytes(0.0) + bytes([0, 0, 0, 0]),
          this + 0x4d8: bytes(8),
          root + 0x3e8: fbytes(0.7, 0.0, 0.7)}
    return this, root, ov


ANIMATE_SETS = [  # start heading, end heading, speed, end speed: (the bug case: the speed at MaxWind, heading turning)
    (100.0, 130.0, 15.0, 15.0), (100.0, 130.0, 8.0, 9.0), (100.0, 100.0, 8.0, 9.0), (100.0, 100.0, 15.0, 15.0),
    (359.8, 20.0, 0.45, 0.45), (10.0, 300.0, 15.0, 15.0)]


def animate_off():
    out = []
    for sh, eh, sp, es in ANIMATE_SETS:
        for cl in (True, False):
            this, root, ov = _animate_ov(sh, eh, sp, es, clouds=cl)
            out.append((regs(ecx=this), [f32_(0.5)] + [0] * 11, ov))
    return out


def animate_on(pair, f):
    out = []
    for sh, eh, sp, es in ANIMATE_SETS:
        this, root, ov = _animate_ov(sh, eh, sp, es)
        res = {}
        for name, sw in (('on', ['FixSeaWindDirection']), ('off', [])):
            r = pair.run_new(f, regs(ecx=this), [f32_(0.5)] + [0] * 11, ov, sw, True)
            res[name] = r
        on, off = res['on'], res['off']
        waves = [sum(1 for c in r['calls'] if any('UpdateWaves' in n for n in c['callee'])) for r in (on, off)]
        h = wfloat(on, this + 0x3c8)
        turned = h is not None and h != sh
        w = [wfloat(on, root + 0x3e8 + 4 * i) for i in range(3)]
        good = on['outcome'] == 'return' and waves[0] == waves[1]
        if turned:
            a = (h + 180.0) * RAD
            good = good and None not in w and abs(w[0] - math.sin(a)) < 1e-6 and w[1] == 0.0 and \
                abs(w[2] - math.cos(a)) < 1e-6
            what = 'the sea gets the downwind vector of the new heading %g' % h
        else:
            good = good and w == [None, None, None]
            what = 'the heading does not change: the sea\'s direction is not written'
        if turned and not waves[1]:
            what += ' (speed at its limit: 1.4b leaves it stale)'
            good = good and wfloat(off, root + 0x3e8) is None
        out.append(('heading %g -> %g, speed %g -> %g: %s; UpdateWaves called %d time(s), as with the switch off'
                    % (sh, eh, sp, es, what, waves[0]), good))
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


def flood_normal():
    return [c for c in flood_off() if c[2][obj(0) + 0x50] != P(0)]      # with zones


def flood_trigger(pair, f):
    """COL-14's A part (Enabled=1, the switch off): without zones (m_pZones NULL) 1.4b reads through NULL."""
    import emucheck
    this = obj(0)
    ov, rets = _flood_ov([0.0], zones=False), _flood_rets(1)
    emucheck.RET_OF.update(rets)
    try:
        ro = pair.run_orig(f, regs(ecx=this), NOARGS, ov)
        rn = pair.run_new(f, regs(ecx=this), NOARGS, ov, (), True)
    finally:
        for n in rets:
            emucheck.RET_OF.pop(n, None)
    return [('no zones: ours returns false (1.4b: %s)' % ro['outcome'],
             rn['outcome'] == 'return' and rn['regs']['eax'] & 0xff == 0)]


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


# --------------------------------------------------------------------------- SH3Controllers.act
def _mark(water):
    this = obj(0)
    return this, {this + 0x40: P(0), this + 0x44: bytes([1, 0, 0, 0]), this + 0x158: fbytes(water)}


MARK_DT = (0.5, 0.0, 2.0, -1.0)


def mark_off():
    out = []
    for dt in MARK_DT:
        this, ov = _mark(2.0)
        out.append((regs(ecx=this), [f32_(dt)] + [0] * 11, ov))
    return out


def mark_on(pair, f):
    out = []
    for dt in MARK_DT:
        this, ov = _mark(2.0)
        r = pair.run_new(f, regs(ecx=this), [f32_(dt)] + [0] * 11, ov, ['FixSubMarkerHeight'], True)
        got = wfloat(r, this + 0x158)
        want = struct.unpack('<f', struct.pack('<f', 2.0 - 0.05 * dt))[0] if dt > 0 else None   # None: untouched
        out.append(('dt %g: stored sea height %s' % (dt, 'decays by 0.05 / s' if dt > 0 else 'unchanged'),
                    r['outcome'] == 'return' and (got == want if want is not None else got in (None, 2.0))))
    return out


# --------------------------------------------------------------------------- sh3.exe
G_PGAME, G_START_YEAR, G_START_MONTH, G_START_DAY = 0x005449b0, 0x005f5fb4, 0x005f5fb8, 0x005f5fbc   # 1.4b


def _calendar(day, month, year, start=(5, 3, 1940)):
    """CPageCareerMenu::Action while the calendar animates (CareerC()->m_bAnimateCalendar) from day.month.year
    towards the career date `start`; the timer is past 0.1 s, so one day is stepped."""
    this, game, sim, gi = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x8c: P(1), this + 0x4d0: ibytes(day, month, year), this + 0x4dc: fbytes(0.2),
          game + 0xd8: P(sim), sim + 0x83c: P(gi), gi + 0x1d9cf7: bytes([1])}
    data = [(G_PGAME, '?g_pGame@@3PAVCGame@@A', P(game)), (G_START_YEAR, '?g_startYear@@3HA', ibytes(start[2])),
            (G_START_MONTH, '?g_startMonth@@3HA', ibytes(start[1])), (G_START_DAY, '?g_startDay@@3HA', ibytes(start[0]))]
    return this, ov, data


CAL_DATES = [(28, 2, 1940, 29), (28, 2, 1941, 1), (28, 2, 1944, 29), (29, 2, 1940, 1), (30, 4, 1940, 1),
             (15, 2, 1940, 16)]


def calendar_off():
    out = []
    for d, m, y, _ in CAL_DATES:
        this, ov, data = _calendar(d, m, y)
        out.append((regs(ecx=this), [f32_(0.05)] + [0] * 11, ov, {}, data))
    return out


def calendar_on(pair, f):
    out = []
    for d, m, y, want in CAL_DATES:
        this, ov, data = _calendar(d, m, y)
        pair.data = data
        try:
            r = pair.run_new(f, regs(ecx=this), [f32_(0.05)] + [0] * 11, ov, ['FixCalendarLeapDay'], True)
        finally:
            pair.data = ()
        got = wint(r, this + 0x4d0)
        out.append(('%d.%d.%d: next day %d' % (d, m, y, want), r['outcome'] == 'return' and got == want))
    return out


def _timetrig(now, trig):
    """CMisUnitsConfig::CheckTimeTrigger: engine (this+0x0C) date / time now, the trigger's computed date / time."""
    this, eng, t = obj(0), obj(1), obj(2)
    ov = {this + 0x0c: P(eng), eng + 0x34: ibytes(now[0], now[1]), t + 0x1c: bytes([0, 0, 0, 0]),
          t + 0x24: ibytes(trig[1], trig[0])}
    return this, t, ov


# (now, trigger, fires with the fix)
TIMETRIG = [((19400105, 1200), (19400106, 300), False),      # next day: 1.4b fires at once
            ((19400106, 400), (19400105, 2300), True),       # missed at midnight: 1.4b never fires
            ((19400105, 1200), (19400105, 1100), True),
            ((19400105, 1200), (19400105, 1300), False),
            ((19410101, 0), (19401231, 2359), True)]


def timetrig_off():
    out = []
    for now, trig, _ in TIMETRIG:
        this, t, ov = _timetrig(now, trig)
        out.append((regs(ecx=this), [t] + [0] * 11, ov))
    return out


def timetrig_on(pair, f):
    out = []
    for now, trig, want in TIMETRIG:
        this, t, ov = _timetrig(now, trig)
        r = pair.run_new(f, regs(ecx=this), [t] + [0] * 11, ov, ['FixMissionTimeTrigger'], True)
        b = written(r, t + 0x1c, 1)
        got = bool(b and b[0])
        out.append(('now %d %04d, trigger %d %04d: %s' % (now[0], now[1], trig[0], trig[1],
                                                       'fires' if want else 'waits'),
                    r['outcome'] == 'return' and got == want))
    return out


KEYS = 0x404


def setkey_off():
    this = obj(0)
    return [(regs(ecx=this), [k, f32_(v)] + [0] * 10, {}) for k in (0xb0, 0xb1, 0x41, 0xaf) for v in (1.0, 0.0)]


def setkey_off_clicks():
    this = obj(0)
    return [(regs(ecx=this), [k, f32_(v)] + [0] * 10, {}) for k in (6, 1, 0x41) for v in (1.0, 0.0)]


def setkey_on(pair, f):
    this = obj(0)
    out = []
    for k, want in ((0xb0, False), (0xb1, False), (0x41, True), (0xb2, True)):
        r = pair.run_new(f, regs(ecx=this), [k, f32_(1.0)] + [0] * 10, {}, ['FixMediaKeyMouseLook'], True)
        got = wfloat(r, this + KEYS + 4 * k)
        out.append(('key 0x%02x: %s' % (k, 'stored' if want else 'ignored'),
                    r['outcome'] == 'return' and (got == 1.0 if want else got is None)))
    return out


def _image_ones(pair, r):
    """Our image's bytes the run set to 1 (input.cpp's bookkeeping statics)."""
    s = pair.new
    return sorted(a for a, v in r['writes'].items() if s.lo <= a < s.hi and v == 1)


def oneclick_on(pair, f):
    this = obj(0)
    out = []
    r = pair.run_new(f, regs(ecx=this), [0x41, f32_(1.0)] + [0] * 10, {}, ['FixOneFrameClick'], True)
    ones = _image_ones(pair, r)
    out.append(('key 0x41 down: stored and marked "down this frame"',
                r['outcome'] == 'return' and wfloat(r, this + KEYS + 4 * 0x41) == 1.0 and len(ones) == 1))
    if len(ones) == 1:
        down = ones[0] - 0x41
        pair.data = [(None, down + 0x41, b'\x01')]
        try:
            r = pair.run_new(f, regs(ecx=this), [0x41, f32_(0.0)] + [0] * 10, {}, ['FixOneFrameClick'], True)
        finally:
            pair.data = ()
        out.append(('key 0x41 released in the frame it went down: the release waits for the next frame',
                    r['outcome'] == 'return' and written(r, this + KEYS + 4 * 0x41) is None
                    and len(_image_ones(pair, r)) == 1))
    r = pair.run_new(f, regs(ecx=this), [6, f32_(1.0)] + [0] * 10, {}, ['FixOneFrameClick'], True)
    out.append(('key 6 (the double click) is not marked', r['outcome'] == 'return'
                and wfloat(r, this + KEYS + 4 * 6) == 1.0 and len(_image_ones(pair, r)) == 1))
    return out


def dblclick_on(pair, f):
    this = obj(0)
    r0 = pair.run_new(f, regs(ecx=this), [6, f32_(1.0)] + [0] * 10, {}, (), True)
    r1 = pair.run_new(f, regs(ecx=this), [6, f32_(1.0)] + [0] * 10, {}, ['FixFastSecondClick'], True)
    return [('a double click (key 6) marks the second click pending (one more bookkeeping flag than with the '
             'switch off)', r1['outcome'] == 'return' and len(_image_ones(pair, r1)) == len(_image_ones(pair, r0)) + 1)]


# --------------------------------------------------------------------------- Utils.dll
BB_MIN, BB_MAX = (1.0, 2.0, 3.0), (4.0, 5.0, 6.0)


def _bbox(visible=1, faces=4):
    """CBBoxFinder::Message(msg, obj, p2): a visible sub-object (+0xAF) with a geometry (+0x28) of `faces` faces
    (+0x2C) and the box BB_MIN (+0x70) .. BB_MAX (+0x7C); the finder's root at this+4."""
    this, o, g, root = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 4: P(root), o + 0x28: P(g), o + 0xaf: bytes([visible]), g + 0x2c: P(faces),
          g + 0x70: fbytes(*(BB_MIN + BB_MAX))}
    return this, o, g, ov


def bbox_off():
    out = []
    for vis, faces in ((1, 4), (0, 4), (1, 0)):
        this, o, g, ov = _bbox(vis, faces)
        out.append((regs(ecx=this), [0, o, 0] + [0] * 9, ov))
    return out


def bbox_on(pair, f):
    import emucheck
    this, o, g, ov = _bbox()
    emucheck.DEREF = 12          # the corner each TransformPoint gets (a stack array)
    try:
        r = pair.run_new(f, regs(ecx=this), [0, o, 0] + [0] * 9, ov, ['FixCollisionBoxRotation'], True)
    finally:
        emucheck.DEREF = 0
    corners = set()
    for c in r['calls']:
        if any('TransformPoint' in n for n in c['callee']):
            b = (c.get('deref') or {}).get(2)
            if b:
                corners.add(struct.unpack('<3f', b))
    want = {(x, y, z) for x in (BB_MIN[0], BB_MAX[0]) for y in (BB_MIN[1], BB_MAX[1]) for z in (BB_MIN[2], BB_MAX[2])}
    return [('the eight corners of the sub-object\'s box are transformed', r['outcome'] == 'return' and corners == want)]


# --------------------------------------------------------------------------- category A: anim.act
FIND_BY_NAME = 'imp:Kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z'


def _findanim(found, nodes=1):
    """AnimationControl::FindAnim(name, &playing): FindByName answers `found` (an Animation with or without parts at
    +0x28, or 0 for an unknown name)."""
    this, anims, a, name, playing = obj(0), obj(1), obj(2), obj(3), obj(4)
    ov = {this + 0x40: P(anims), a + 0x28: P(obj(5) if nodes else 0), name: b'Anim\0', playing: b'\x55'}
    return this, playing, [name, playing] + [0] * 10, ov, {FIND_BY_NAME: a if found else 0}


def findanim_normal():
    return [(regs(ecx=_findanim(1, n)[0]),) + _findanim(1, n)[2:] for n in (0, 1)]


def findanim_trigger(pair, f):
    import emucheck
    out = []
    this, playing, args, ov, rets = _findanim(0)
    emucheck.RET_OF.update(rets)
    try:
        ro = pair.run_orig(f, regs(ecx=this), args, ov)
        rn = pair.run_new(f, regs(ecx=this), args, ov, (), True)
    finally:
        for n in rets:
            emucheck.RET_OF.pop(n, None)
    b = written(rn, playing, 1)
    out.append(('unknown animation name: 1.4b %s; ours returns NULL with *playing = false' % (
        'faults' if ro['outcome'].startswith('fault') else 'does not fault (' + ro['outcome'] + ')'),
        rn['outcome'] == 'return' and rn['regs']['eax'] == 0 and b == b'\0'))
    return out


# --------------------------------------------------------------------------- category A: SH3Controllers.act
def _radar(n):
    """CRadarView::AddContact(dist, val) on a list of n contacts (+0x170, at +0x174: dist, val pairs, nearest
    first: 10, 20, 30, ...)."""
    this = obj(0)
    ov = {this + 0x170: P(n)}
    for i in range(10):
        ov[this + 0x174 + 8 * i] = fbytes(10.0 * (i + 1), 0.5)
    return this, ov


def radar_normal():
    out = []
    for n, d in ((0, 5.0), (3, 15.0), (3, 50.0), (9, 1.0), (10, 200.0)):
        this, ov = _radar(n)
        out.append((regs(ecx=this), [f32_(d), f32_(0.25)] + [0] * 10, ov))
    return out


def radar_trigger(pair, f):
    out = []
    for d in (5.0, 95.0):
        this, ov = _radar(10)
        ro = pair.run_orig(f, regs(ecx=this), [f32_(d), f32_(0.25)] + [0] * 10, ov)
        rn = pair.run_new(f, regs(ecx=this), [f32_(d), f32_(0.25)] + [0] * 10, ov, (), True)
        n_o, n_n = wint(ro, this + 0x170), wint(rn, this + 0x170)
        out.append(('a full list (10) and a contact at %g: the count stays 10 (1.4b: %s)' % (d, n_o),
                    rn['outcome'] == 'return' and n_n in (None, 10)))
    return out


def stern_off():
    return [(regs(), [obj(0), obj(1), obj(2), f32_(lim)] + [0] * 8, {obj(1): fbytes(45.0)}) for lim in (120.0, 90.0, 30.0)]


def stern_on(pair, f):
    out = []
    for lim in (120.0, 90.0):
        r = pair.run_new(f, regs(), [obj(0), obj(1), obj(2), f32_(lim)] + [0] * 8, {obj(1): fbytes(45.0)},
                         ['FixContactAspectStern'], True)
        rng = None
        for c in r['calls']:
            if any('IsAngleBetween' in n for n in c['callee']):
                a = c['args'] if len(c['args']) >= 3 else c.get('stack') or []
                rng = tuple(struct.unpack('<f', struct.pack('<I', x))[0] for x in a[1:3])
        want = (180.0 - lim / 2, 180.0 + lim / 2)
        out.append(('limit %g: the stern arc is %g..%g' % (lim, want[0], want[1]), rng == want))
    return out


# --------------------------------------------------------------------------- Kernel.dll
SWAP_RECTS = [(1, 10, 20, 300, 200), (0, 0, 0, 640, 480), (2, 5, 7, 100, 100)]


def swap_off():
    return [(regs(), list(r) + [0] * 7, {}) for r in SWAP_RECTS]


def _setrect_args(res):
    for c in res['calls']:
        if any('SetRect' in n for n in c['callee']):
            return c['args'][1:5]
    return None


def swap_on(pair, f):
    out = []
    for tgt, x, y, w, h in SWAP_RECTS:
        r = pair.run_new(f, regs(), [tgt, x, y, w, h] + [0] * 7, {}, ['FixKernelControllers'], True)
        want = [x, y, x + w, y + h]
        out.append(('rect %d,%d %dx%d: SetRect(%d, %d, %d, %d)' % (x, y, w, h, x, y, x + w, y + h),
                    _setrect_args(r) == want))
    return out


# --------------------------------------------------------------------------- SH3Collisions.act
def _colpair(ours, ea, eb):
    """CShipDamageState::OnCollision(pair), called through the hit-listener base at +0x48 (ecx = this + 0x48): our ColisionableObject at this+0x4C; the pair (m_pA +0, m_pB +4, energies
    +0x40 / +0x44); m_fCollision (+0x58) 0, the members behind it (+0x60.., the COL-13 cool-down among them) 0."""
    this, col, other, pr = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x4c: P(col), this + 0x58: fbytes(0.0), this + 0x60: bytes(0x20),
          pr: P(other), pr + 4: P(col if ours else obj(4)), pr + 0x40: fbytes(ea, eb)}
    return this, pr, ov


COLPAIRS = [(True, 6000.0, 6000.0, 12000.0), (False, 6000.0, 6000.0, None), (True, 100.0, 50.0, None)]


def colpair_off():
    out = []
    for ours, ea, eb, _ in COLPAIRS:
        this, pr, ov = _colpair(ours, ea, eb)
        out.append((regs(ecx=this + 0x48), [pr] + [0] * 11, ov))
    return out


def colpair_on(pair, f):
    out = []
    for ours, ea, eb, want in COLPAIRS:
        this, pr, ov = _colpair(ours, ea, eb)
        r = pair.run_new(f, regs(ecx=this + 0x48), [pr] + [0] * 11, ov, ['FixCollisionCrewReaction'], True)
        got = wfloat(r, this + 0x58)
        out.append(('%s pair, energy %g: %s' % ('our boat\'s' if ours else 'another', ea + eb,
                                                 'reported' if want else 'not reported'),
                    r['outcome'] == 'return' and got == want))
    return out


# MenuLabel::GetTipAlpha: the tool-tip globals (1.4b: End 0x53d240, Delay 0x53d244, Fade 0x53d248, timer 0x56619c)
TIP_TIMES = [0.3, 0.55, 0.6, 0.65, 0.69, 1.0, 7.4, 7.6]


def _tip(t):
    this = obj(0)
    ov = {this: P(obj(1)), this + 8: P(obj(2))}     # text, left
    data = [(0x53d240, '?g_MenuTipEnd@@3MA', fbytes(7.5)), (0x53d244, '?g_MenuTipDelay@@3MA', fbytes(0.5)),
            (0x53d248, '?g_MenuTipFade@@3MA', fbytes(0.2)), (0x56619c, '?g_MenuTipTimer_g9@@3MA', fbytes(t))]
    return this, ov, data


def tip_off():
    out = []
    for t in TIP_TIMES:
        this, ov, data = _tip(t)
        out.append((regs(ecx=this), [0] * 12, ov, {}, data))
    return out


def tip_on(pair, f):
    out = []
    for t in TIP_TIMES:
        this, ov, data = _tip(t)
        pair.data = data
        try:
            r = pair.run_new(f, regs(ecx=this), [0] * 12, ov, ['FixToolTipFadeIn'], True)
        finally:
            pair.data = ()
        f32t = struct.unpack('<f', struct.pack('<f', t))[0]
        want = 0.0 if t <= 0.5 or t >= 7.5 else (f32t - 0.5) / 0.2 if t < 0.7 else (7.5 - f32t) / 0.2 if t > 7.3 else 1.0
        got = r.get('st0')
        out.append(('timer %g: alpha %.3f' % (t, want), r['outcome'] == 'return' and got is not None
                    and abs(got - want) < 1e-5))
    return out


# --------------------------------------------------------------------------- CameraBehavior.dll
def _sway(init, pending, mech):
    """CMechShocksPendulum::Action(dt): m_bInit +0x74, m_pMech +0x78, m_vLocal +0x90, target +0x2C (local.t at
    +0x5C); GD-08's m_bConvPending is a member of our class only (+0xF8 in our VC7.1 build)."""
    this, tgt = obj(0), obj(1)
    ov = {this + 0x2c: P(tgt), this + 0x74: bytes([init]), this + 0x78: P(obj(2) if mech else 0),
          this + 0x90: fbytes(1.0, 2.0, 3.0), tgt + 0x5c: fbytes(4.0, 5.0, 6.0), this + 0x9c: bytes(0x64)}
    ov[this + 0xf8] = bytes([pending])
    return this, ov


SWAY_SETS = [(1, 0, 1), (1, 1, 1), (1, 1, 0)]
SWAY_OWN = [(obj(0) + 0x74, obj(0) + 0x7c), (obj(0) + 0x9c, obj(0) + 0x100)]


def sway_off():
    return [(regs(ecx=_sway(*s)[0]), [f32_(0.05)] + [0] * 11, _sway(*s)[1]) for s in SWAY_SETS]


def sway_on(pair, f):
    out = []
    for init, pending, mech in SWAY_SETS:
        this, ov = _sway(init, pending, mech)
        r = pair.run_new(f, regs(ecx=this), [f32_(0.05)] + [0] * 11, ov, ['FixInteriorSwayInit'], True)
        inits = sum(1 for c in r['calls'] if any('Init@CElasticPendulum' in n or 'Init@CMechPendulum' in n
                                                 for n in c['callee']))
        want = 1 if pending and mech else 0
        out.append(('m_bInit %d, conversion pending %d, mechanical controller %s: Init retried %d time(s)' % (
            init, pending, 'yes' if mech else 'no', want), r['outcome'] == 'return' and inits == want))
    return out


# A fake IsKindOf(id) (thiscall, ret 4) that runs for real: true for the ids of the 0-terminated list at `ids`.
def iskindof_code(ids):
    return (bytes.fromhex('8b542404b8') + P(ids) + bytes.fromhex('8b0885c974093bca740a83c004ebf1') +
            bytes.fromhex('33c0c20400b801000000c20400'))


def fake_object(at, ids):
    """A controller at `at` with a vtable at at+0x100: slot 2 (IsKindOf) is iskindof_code (at+0x700, the ids at
    at+0x780), the other slots stubs (fake_vtable).  Returns (overlays, the code range to follow)."""
    vt = at + 0x100
    ov = dict(fake_vtable(vt))
    ov[vt] = ov[vt][:8] + P(at + 0x700) + ov[vt][12:]
    ov[at] = P(vt)
    ov[at + 0x700] = iskindof_code(at + 0x780)
    ov[at + 0x780] = b''.join(P(i) for i in ids) + P(0)
    return ov, (at + 0x700, at + 0x740)


# --------------------------------------------------------------------------- EffectManagers.dll
PARTICLES_ID, TEXCHANGER_ID = 0xb056fa34, 0x714ca7a1
CHANGE_PARENT = 'ChangeParent@sObject'


def _fx(mode, ctls, rctls):
    """InteriorEffectsManager::PlayEffect(obj, mode): obj (parent +0x2C set, no child +0x30 / sibling +0x34), its
    controllers (+0x24) and render controllers (+0xA0), each a fake_object with the class ids given."""
    this, o = obj(0), obj(1)
    ov = {this: P(obj(2)), o + 0x1c: P(obj(3)), obj(3): b'fx\0', o + 0x24: bytes(4), o + 0x2c: P(obj(4)),
          o + 0x30: bytes(8), o + 0xa0: bytes(4)}
    ov.update(fake_vtable(obj(2)))
    code = []
    for head, lst, base in ((0x24, ctls, 0x10), (0xa0, rctls, 0x20)):
        prev = o + head
        for k, ids in enumerate(lst):
            at = obj(base + k)
            c_ov, rng = fake_object(at, ids)
            ov.update(c_ov)
            ov[at + 4] = bytes(4)            # next
            ov[at + 0x8d] = bytes(1)
            ov[at + 0x242] = bytes(1)
            ov[prev if prev == o + head else prev + 4] = P(at)
            prev = at
            code.append(rng)
    return this, o, ov, code


FX_SETS = [  # (mode, controllers' class ids, render controllers' class ids)
    (0, [[TEXCHANGER_ID], []], [[PARTICLES_ID]]),
    (0, [[TEXCHANGER_ID]], [[PARTICLES_ID]]),
    (0, [[]], [[PARTICLES_ID], [TEXCHANGER_ID]]),
    (1, [[TEXCHANGER_ID], []], [[TEXCHANGER_ID]]),
    (2, [[0x17], []], [[PARTICLES_ID]]),
]


def _fx_pops(pair):
    pops = pair.opts['pops']
    for at in [obj(0x10 + k) for k in range(4)] + [obj(0x20 + k) for k in range(4)] + [obj(2) - 0x100]:
        vt = at + 0x100
        for i, n in ((11, 0), (12, 0), (14, 8), (15, 8)):     # Reset, Stop, PlayEffect, Enable(on, loop)
            pops[vt + 0x800 + 16 * i] = n


def fx_off(pair):
    _fx_pops(pair)
    out = []
    for mode, ctls, rctls in FX_SETS:
        this, o, ov, code = _fx(mode, ctls, rctls)
        pair.follow_code(code)
        out.append((regs(ecx=this), [o, mode] + [0] * 10, ov))
    return out


def fx_on(pair, f):
    _fx_pops(pair)
    out = []
    for mode, ctls, rctls in FX_SETS:
        this, o, ov, code = _fx(mode, ctls, rctls)
        pair.follow_code(code)
        r = pair.run_new(f, regs(ecx=this), [o, mode] + [0] * 10, ov, ['FixInteriorTextureEffects'], True)
        changer = any(TEXCHANGER_ID in ids for ids in ctls + rctls)
        moved = any(any(CHANGE_PARENT in n for n in c['callee']) for c in r['calls'])
        # each render-list texture changer is reset (mode 0) / stopped (1, 2): slot 11 / 12 of its vtable
        want_slot = 11 if mode == 0 else 12
        rc = [obj(0x20 + k) for k, ids in enumerate(rctls) if TEXCHANGER_ID in ids]
        hit = all(any(slot(at + 0x100, want_slot) in c['callee'] for c in r['calls']) for at in rc)
        out.append(('mode %d, controllers %s / render %s: %s, render-list changers %s' % (
            mode, ctls, rctls, 'moved to the root\'s parent' if mode == 0 and changer else 'not moved',
            'reset' if mode == 0 else 'stopped'),
            r['outcome'] == 'return' and moved == (mode == 0 and changer) and hit))
    return out


# --------------------------------------------------------------------------- sh3.exe: CGameInfo
HITS_SYM = '?GetValue1feaa0@CGameInfo@@QAEXPAH@Z'
HITS = [(0, 0), (5, 0), (5, 3), (7, 7)]          # (m_patrolHits, s_stabHitBase: the hits of the loaded save)


def _hit_base(pair):
    sv = set().union(*pair.switch_vars.values()) | set(pair.enabled_vars)
    return next(a for a in pair.mem_operands(HITS_SYM) if a not in sv)


def _hits(pair, hits, base):
    this, out = obj(0), obj(0x40)
    return this, out, {this + 0x1feaa0: P(hits), out: P(0x5555)}, [(None, _hit_base(pair), P(base))]


def hits_off(pair):
    res = []
    for h, b in HITS:
        this, out, ov, data = _hits(pair, h, b)
        res.append((regs(ecx=this), [out] + [0] * 11, ov, {}, data))
    return res


def hits_on(pair, f):
    res = []
    for h, b in HITS:
        this, out, ov, data = _hits(pair, h, b)
        pair.data = data
        try:
            r = pair.run_new(f, regs(ecx=this), [out] + [0] * 11, ov, ['FixTorpedoHitMorale'], True)
        finally:
            pair.data = ()
        res.append(('%d hits, %d of them from the loaded save: %d' % (h, b, h - b),
                    r['outcome'] == 'return' and wint(r, out) == h - b))
    return res


# --------------------------------------------------------------------------- sh3.exe: CTDC (MisTDC.cpp)
def _tdc(tube, exclusive, loaded=(1, 0, 1, 0), selected=0b0101, manual=0):
    """CTDC::SelectTube(tube, exclusive): this+0x2C the tube system (+0xAC tubes, stride 0x38: torpedo +0, pos z
    +0x14, load +0x28, launch +0x30; +0xB0 count 4), +0x30 the selection, +0x34 manual, +0x94 / +0x98 the gyros;
    the torpedoes: depth +0xBC, speed index +0xC8, speeds +0xCC (8 bytes each, speed first)."""
    this, sysm, tubes = obj(0), obj(1), obj(2)
    ov = {this + 0x2c: P(sysm), this + 0x30: P(selected), this + 0x34: bytes([manual]),
          this + 0x84: fbytes(-1.0, -1.0), this + 0x94: fbytes(10.0, 20.0, -1.0),
          sysm + 0xac: P(tubes) + P(4)}
    for i, l in enumerate(loaded):
        t = obj(3 + i)
        ov[tubes + 0x38 * i] = P(t if l else 0) + bytes(0x34)
        ov[tubes + 0x38 * i + 0x14] = fbytes(1.0 if i < 2 else -1.0)
        if l:
            ov[t + 0xbc] = fbytes(4.0 + i)
            ov[t + 0xc8] = P(1) + P(obj(8))
    ov[obj(8)] = fbytes(30.0, 0.0, 44.0 + 0.0, 0.0)
    return this, [tube, exclusive] + [0] * 10, ov


TDC_SETS = [(0, 0), (1, 0), (2, 1), (3, 0), (7, 0), (1, 1)]
TDC_FOLLOW = [(0x004b60c0, '?GetNextTube@CTDC@@QAEHH@Z'), (0x004b61e0, '?IsTubeReady@CTDC@@QAE_NH@Z'),
              (None, '?GetTorpedo@CTDC@@QAEPAVamun_Torpedo@@H@Z'), (None, '?GetTubeCount@CTDC@@QAEHXZ')]


def tdc_off():
    return [(regs(ecx=_tdc(t, e)[0]),) + _tdc(t, e)[1:] for t, e in TDC_SETS]


def tdc_trigger(pair, f):
    """MIS-76 (A): manual mode, a stern tube (not toggled) and a selection with no tube inside the count (bit 4 of 4
    tubes): 1.4b indexes tube -1 for its return value; ours returns false without reading it."""
    this, args, ov = _tdc(3, 0, selected=0b10000, manual=1)
    ro = pair.run_orig(f, regs(ecx=this), args, ov)
    rn = pair.run_new(f, regs(ecx=this), args, ov, (), True)
    below = [a for a, n in rn['reads'] if obj(2) - 0x38 <= a < obj(2)]
    obelow = [a for a, n in ro['reads'] if obj(2) - 0x38 <= a < obj(2)]
    return [('no selected tube inside the count: false, tube -1 not read (1.4b reads it: %s)' % bool(obelow),
             rn['outcome'] == 'return' and rn['regs']['eax'] & 0xff == 0 and not below)]


def tdc_on(pair, f):
    out = []
    for t, e in TDC_SETS:
        if t >= 4:
            continue
        this, args, ov = _tdc(t, e)
        r = pair.run_new(f, regs(ecx=this), args, ov, ['FixTdcEmptyTubeSpeed'], True)
        loaded = (1, 0, 1, 0)[t]
        want = (4.0 + t, 44.0) if loaded else (3.0, 30.0)
        got = (wfloat(r, this + 0x84), wfloat(r, this + 0x88))
        out.append(('tube %d %s: depth / run speed %g / %g' % (t, 'loaded' if loaded else 'empty', want[0], want[1]),
                    r['outcome'] == 'return' and got == want))
    return out


# --------------------------------------------------------------------------- findings (wrong behaviour, not fixed)
FINDINGS = {
    'T7-F1': 'GD-20 FixGridSquareNumbers=0 is not 1.4b for an index outside an AppendSubXX table: 1.4b (0x4979d0 '
             'AppendSubAD) reads the neighbouring words of its stack frame; our frame holds the local tables in '
             'another order, so another number is shown (square 0x41, y 30: 1.4b 0x47, ours 0x2c; square 0x47, '
             'y 20: 1.4b 0x44, ours 0x41).  Only the other AppendSubXX functions with local tables can be '
             'affected the same way (AppendSubAD tested).  USER accepted 2026-12-16 (TEST_DECISIONS.md item 18): '
             '1.4b reads garbage there too; FixGridSquareNumbers (default on) fixes it.',
}


# --------------------------------------------------------------------------- sh3.exe: CMapGrid (MapGrid.cpp)
def _dargs(*vals):
    out = []
    for v in vals:
        if isinstance(v, float):
            out += list(struct.unpack('<II', struct.pack('<d', v)))
        else:
            out.append(v & 0xffffffff)
    return out + [0] * (12 - len(out))


# AppendSubAD(square, y): (square, y, the number with the fix); the index is -(int)(y / -1.8f) (t0: 5f..62) or
# -(int)(y / -2.25f) (t3: 9 entries, t2: 6)
GRID_IN = [(0x3f, 0.5, 0x5f), (0x3f, 6.0, 0x62), (0x41, 10.0, 0x4e), (0x47, 10.0, 0x1c), (0x47, 12.0, 0x1d)]
GRID_OUT = [(0x3f, 9.5, 0x62), (0x41, 30.0, 0x59), (0x47, 20.0, 0x1d), (0x41, -3.0, 0x43)]


def _itoa_value(res):
    for c in res['calls']:
        if any('itoa' in n for n in c['callee']):
            return c['args'][0] if c['args'] else (c.get('stack') or [None])[0]
    return None


def grid_off():
    return [(regs(ecx=obj(0)), _dargs(s, y), {obj(0): bytes(16)}) for s, y, _ in GRID_IN + GRID_OUT]


def grid_off_in():
    return [(regs(ecx=obj(0)), _dargs(s, y), {obj(0): bytes(16)}) for s, y, _ in GRID_IN]


def grid_off_out():
    """Finding T7-F1: an index outside the table with the switch off reads the neighbouring stack words of our
    frame, whose local tables lie in another order than 1.4b's (0x4979d0), so the number shown differs."""
    return [(regs(ecx=obj(0)), _dargs(s, y), {obj(0): bytes(16)}) for s, y, _ in GRID_OUT]


def grid_on(pair, f):
    out = []
    for s, y, want in GRID_IN + GRID_OUT:
        r = pair.run_new(f, regs(ecx=obj(0)), _dargs(s, y), {obj(0): bytes(16)}, ['FixGridSquareNumbers'], True)
        out.append(('square 0x%x, y %g: number %d' % (s, y, want), r['outcome'] == 'return' and _itoa_value(r) == want))
    return out


# --------------------------------------------------------------------------- SH3Controllers.act: WatchMan
GET_LOCAL_VARS = '?GetLocalVarsFrom@@YAPAVIVariables@@PAUsRefTarget@@@Z'
WATCH_SETS = [(30.0, True), (0.0, True), (0.0, False), (-45.0, True)]   # (ContactBearing, the variable exists)


def _watch(bearing, exists):
    """WatchMan::RotateToTarget, called on the IWatchMan base (ecx = w: target at w-0x14, m_bActive w+0x14,
    m_fTarget w+0x20; our COL-86 m_bTargetSet w+0x6C).  GetLocalVarsFrom answers a fake IVariables whose
    GetFloat (slot 2) and IsEqual (slot 3) run for real: the bearing, and whether the variable exists."""
    w, v = obj(0) + 0x100, obj(1)
    vt, code = v + 0x100, v + 0x700
    ov = {w - 0x14: P(obj(2)), w + 0x14: b'\x01', w + 0x20: fbytes(-1.0), w + 0x6c: b'\x00',
          v: P(vt), vt: P(0) * 2 + P(code) + P(code + 0x10),
          code: bytes.fromhex('d905') + P(code + 0x40) + bytes.fromhex('c20400'),
          code + 0x10: bytes([0xb8]) + P(1 if exists else 0) + bytes.fromhex('c20800'),
          code + 0x40: fbytes(bearing)}
    return w, ov, {GET_LOCAL_VARS: v, 'imp:Utils.dll!' + GET_LOCAL_VARS: v}, [(code, code + 0x20)]


def watch_off(pair):
    out = []
    for b, e in WATCH_SETS:
        w, ov, rets, code = _watch(b, e)
        pair.follow_code(code)
        out.append((regs(ecx=w), [0] * 12, ov, rets))
    return out


def watch_on(pair, f):
    import emucheck
    out = []
    for b, e in WATCH_SETS:
        w, ov, rets, code = _watch(b, e)
        pair.follow_code(code)
        emucheck.RET_OF.update(rets)
        try:
            r = pair.run_new(f, regs(ecx=w), [0] * 12, ov, ['FixLookoutDeadAhead'], True)
        finally:
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        want = b != 0.0 or e
        got = (written(r, w + 0x6c, 1) or b'\0')[0]
        out.append(('bearing %g, variable %s: target %s' % (b, 'set' if e else 'missing', 'set' if want else 'not set'),
                    r['outcome'] == 'return' and bool(got) == want))
    return out


# --------------------------------------------------------------------------- Utils.dll: CVarSet
VAR_LO, VAR_HI = 1.0, 5.0
VAR_SETS = [0.5, 1.0, 3.0, 5.0, 7.0, None]      # the variable's value (None: not in the map)


STR_CTOR = '??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBD@Z'
STR_DTOR = '??1?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@XZ'


def _string_pops():
    import emucheck
    for dll in ('msvcp71.dll', 'MSVCP71.dll'):
        emucheck.IMPORT_POP[dll + '!' + STR_CTOR] = 4     # basic_string(const char *): thiscall
        emucheck.IMPORT_POP[dll + '!' + STR_DTOR] = 0


def _varset(pair, val):
    _string_pops()
    """CVarSet::Test(name, lo, hi): the map's find (1.4b 0x10006f80, ours Test's first direct call) is replaced by code that returns the node (value at +0x28) or the end (this+8)."""
    this, name, node = obj(0), obj(1), obj(2)
    end = obj(3)
    ret = node if val is not None else end
    code = bytes.fromhex('8b442404c700') + P(ret) + bytes.fromhex('c20800')
    nfind = pair.direct_calls('?Test@CVarSet@@UAE_NPBDMM@Z')[0]      # our map find
    data = pair.replace_callee(0x10006f80, nfind, code)
    ov = {this + 8: P(end), name: b'v\0', node + 0x28: fbytes(val if val is not None else 0.0)}
    return this, [name, f32_(VAR_LO), f32_(VAR_HI)] + [0] * 9, ov, data


def varset_off(pair):
    out = []
    for v in VAR_SETS:
        this, args, ov, data = _varset(pair, v)
        out.append((regs(ecx=this), args, ov, {}, data))
    return out


def varset_on(pair, f):
    out = []
    for v in VAR_SETS:
        this, args, ov, data = _varset(pair, v)
        pair.data = data
        try:
            r = pair.run_new(f, regs(ecx=this), args, ov, ['FixStateMachineVarBetween'], True)
        finally:
            pair.data = ()
        want = v is not None and VAR_LO <= v <= VAR_HI
        out.append(('value %s, between %g and %g: %s' % (v, VAR_LO, VAR_HI, want),
                    r['outcome'] == 'return' and bool(r['regs']['eax'] & 0xff) == want))
    return out


# --------------------------------------------------------------------------- sh3.exe: CMineItem (MineFields.cpp)
MINE_MIN, MINE_MAX = -30.0, -15.0


def _mine():
    """CMineItem::Place(proto, parent, originX, originZ): this: owner +0 (density +0x64 = 1 per km^2, HeightMin
    +0x68, HeightMax +0x6C), x / z +8 / +0x10, radius +0x18 = 0.5 km (one mine), key +0x28; proto->Clone (slot 5)
    answers the mine object, whose local.t (+0x5C) gets the position (y at +0x60, 0.1 m)."""
    this, owner, proto, mine = obj(0), obj(1), obj(2), obj(3)
    ov = {this: P(owner), this + 8: struct.pack('<ddd', 1000.0, 2000.0, 0.5), this + 0x28: P(77),
          owner + 0x64: fbytes(1.0, MINE_MIN, MINE_MAX), proto: P(obj(4)), mine + 0x5c: bytes(16)}
    ov.update(fake_vtable(obj(4)))
    return this, [proto, obj(5), 0, 0] + [0] * 8, ov, {slot(obj(4), 5): mine}


def mine_off():
    out = []
    for k in range(6):
        this, args, ov, rets = _mine()
        out.append((regs(ecx=this), args, ov, rets))
    return out


def mine_on(pair, f):
    import emucheck
    out = []
    ys = []
    for k in range(6):
        this, args, ov, rets = _mine()
        emucheck.RET_OF.update(rets)
        try:
            r = pair.run_new(f, regs(ecx=this), args, ov, ['FixMineDepthBand'], True, case=k)
        finally:
            for n in rets:
                emucheck.RET_OF.pop(n, None)
        y = wfloat(r, obj(3) + 0x60)
        ys.append(y)
    ok = all(y is not None and MINE_MIN - 1e-3 <= y * 10.0 <= MINE_MAX + 1e-3 for y in ys)
    out.append(('6 random draws: every mine between HeightMin and HeightMax (%s m)' % ', '.join(
        '%.1f' % (y * 10.0) if y is not None else '-' for y in ys), ok))
    return out


# --------------------------------------------------------------------------- sh3.exe: CMsgList (gameinfo.cpp)
def _msglist(nodes, count, dup=False):
    """CMsgList::Insert(rec, date, time): m_count +4, m_head +8; records: vtable +0, next +4, id +0xC, priority
    +0x10, date / time +0xBD0 / +0xBD4.  sAutoList::Link is a stub, so the list holds `nodes` records as if rec
    were linked already (rec, priority 0, is linked at the head)."""
    this, rec = obj(0), obj(1)
    ov = {this + 4: P(count) + P(obj(2) if nodes else 0), rec: P(obj(0x3f)), rec + 0xc: P(999 if not dup else 102),
          rec + 0x10: fbytes(0.0)}
    ov.update(fake_vtable(obj(0x3f)))
    for i in range(nodes):
        n = obj(2 + i)
        ov[n] = P(obj(0x3f)) + P(obj(3 + i) if i + 1 < nodes else 0) + P(0) + P(100 + i) + fbytes(1.0 + i)
    return this, [rec, 19400105, 1200] + [0] * 9, ov


MSG_SETS = [(21, 20), (5, 4), (21, 20, True), (20, 19)]
MSG_POPS = {obj(0x3f) + 0x800: 4}       # the records' scalar deleting destructor (slot 0): thiscall, ret 4


def msg_off(pair):
    pair.opts['pops'].update(MSG_POPS)
    out = []
    for s in MSG_SETS:
        this, args, ov = _msglist(*s)
        out.append((regs(ecx=this), args, ov))
    return out


def msg_on(pair, f):
    pair.opts['pops'].update(MSG_POPS)
    out = []
    for s in MSG_SETS:
        this, args, ov = _msglist(*s)
        r = pair.run_new(f, regs(ecx=this), args, ov, ['FixMessageQueueOverflow'], True)
        dup = len(s) > 2 and s[2]
        want = s[1] if dup else min(s[1] + 1, 20)
        got = wint(r, this + 4)
        out.append(('%d queued, %s: the count is %d' % (s[1], 'a repeated id' if dup else 'a new message', want),
                    r['outcome'] == 'return' and (got if got is not None else s[1]) == want))
    return out


# --------------------------------------------------------------------------- category A: generic trigger tests
def a_trigger(items):
    """items: [(description, regs, args, overlays, check(ours, original) -> bool)]: each input is run on 1.4b and on
    ours with Enabled=1 (the switches off); run_t7 sets NULL_FAULT (the first 64 KB fault as on Windows)."""
    def run(pair, f):
        out = []
        for desc, rg, args, ov, check in items:
            ro = pair.run_orig(f, rg, args, ov)
            rn = pair.run_new(f, rg, args, ov, (), True)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), bool(check(rn, ro))))
        return out
    return run


def a_normal(items):
    return lambda: [(rg, args, ov) for rg, args, ov in items]


def returned(r):
    return r['outcome'] == 'return'


def st0(r):
    return r.get('st0')


NAN32 = 0x7fc00000
NEG_INF32 = 0xff800000


def _kc(keys, flags):
    """sFloatController::Reset: target +0x2C (a float), keyCount +0x4C, keyValues +0x54, flags +0x58; vtable obj(3)."""
    this, tgt, vals = obj(0), obj(1), obj(2)
    ov = {this: P(obj(3)), this + 0x2c: P(tgt), this + 0x4c: P(keys), this + 0x54: P(vals if keys else 0),
          this + 0x58: bytes([flags]), tgt: fbytes(7.5), vals: fbytes(1.0, 2.0)}
    ov.update(fake_vtable(obj(3)))
    return this, [0] * 12, ov


def _setspeed(anim_name, own_name):
    """AnimationControl::SetSpeed(animName, speed): name +0x1C, m_pAnims +0x40 (Animation: next +4, m_pNodes +0x28;
    AnimNode: next +4, m_pCtl +0xC, m_pTarget +0x10; controller: speed +0x30, running +0x3C)."""
    this, a, node, ctl = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x1c: P(obj(4) if own_name else 0), obj(4): b'ctl\0', this + 0x40: P(a), a + 4: P(0), a + 0x28: P(node),
          node + 4: P(0) + P(0) + P(ctl) + P(obj(5)), ctl + 0x30: fbytes(1.0), ctl + 0x3c: b'\x01', obj(6): b'Anim\0'}
    return this, [obj(6) if anim_name else 0, f32_(2.5)] + [0] * 10, ov


SETSPEED_RETS = {FIND_BY_NAME: obj(1)}


def _setspeed_trigger(pair, f):
    import emucheck
    this, args, ov = _setspeed(0, 1)
    emucheck.RET_OF.update(SETSPEED_RETS)
    try:
        return a_trigger([('animName NULL: every running animation gets the speed, no FindByName(NULL)',
                           regs(ecx=this), args, ov,
                           lambda rn, ro: returned(rn) and wfloat(rn, obj(3) + 0x30) == 2.5 and not any(
                               'FindByName' in n for c in rn['calls'] for n in c['callee']))])(pair, f)
    finally:
        emucheck.RET_OF.pop(FIND_BY_NAME, None)


GET_TILE = '?GetTile@CTerrainTiles@@QAEPAUCTerrainTile@@HH@Z'


def _sample(tile_found):
    """CTerrainTiles::GetSample(lon, lat, x, y): GetTile (a stub) answers the tile (data +0x18) or 0; m_sizeX +0x10;
    the height table s_heights is the image's."""
    this, tile, data = obj(0), obj(1), obj(2)
    ov = {this + 0x10: P(4), tile + 0x18: P(data), data: bytes(range(16))}
    return this, [1, 2, 3, 2] + [0] * 8, ov, {GET_TILE: tile if tile_found else 0}


def _sample_trigger(pair, f):
    import emucheck
    this, args, ov, rets = _sample(False)
    emucheck.RET_OF.update(rets)
    try:
        return a_trigger([('no tile for (lon, lat): the sea-floor height -16, no NULL read', regs(ecx=this), args, ov,
                           lambda rn, ro: returned(rn) and st0(rn) == -16.0)])(pair, f)
    finally:
        emucheck.RET_OF.pop(GET_TILE, None)


SUBW_ORIG, SUBW_SYM = 0x5546c4, '?g_pSubWeapon@@3PAUCSubTargeting@@A'


def _station(sub):
    """SoundCmd::IsStationActive(station): g_pSubWeapon (CSubTargeting: +4 the selection, whose +4 is the boat;
    the boat's parts +0x4A0, a part: running +0x3C, current / wanted +0xB4 / +0xB8)."""
    st, sel, boat, part = obj(1), obj(2), obj(3), obj(4)
    ov = {st + 4: P(sel), sel + 4: P(boat), boat + 0x4a0: P(part) + P(0), part + 0x3c: b'\x01',
          part + 0xb4: fbytes(1.0, 2.0)}
    return [(SUBW_ORIG, SUBW_SYM, P(st if sub else 0))], ov


def _station_cases(sub, stations=(0, 1)):
    data, ov = _station(sub)
    return [(regs(ecx=obj(0)), [k] + [0] * 11, ov, {}, data) for k in stations]


def _station_trigger(pair, f):
    data, ov = _station(False)
    pair.data = data
    try:
        return a_trigger([('no CSubTargeting yet (g_pSubWeapon NULL): false', regs(ecx=obj(0)), [0] * 12, ov,
                           lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0)])(pair, f)
    finally:
        pair.data = ()


def _envc(types):
    """EnvColors::GetFloat / GetColor(weather, alt, off): m_pWeatherTypes +0x18 (its +4: the count), m_nWeatherTypes
    +0x1C; FindWeather / GetFloatAt / GetColorAt are stubs (the same values on both sides)."""
    this = obj(0)
    return this, [f32_(0.5), f32_(100.0), 4] + [0] * 9, {this + 0x18: P(obj(1) if types else 0) + P(2 if types else 0),
                                                       obj(1): P(0) + P(2)}


ENVC_OWN = [(obj(0) + 0x1c, obj(0) + 0x20)]     # (the fix's test reads m_nWeatherTypes)


CASES_A = [
    {'name': 'EnvColors::GetFloat', 'image': 'envsim', 'ova': 0x10002f30, 'sym': '?GetFloat@EnvColors@@QAEMMMH@Z', 'ret': 'float',
     'switches': [], 'fixes': ['GC-11'], 'entry': 'GC-11', 'own_reads': ENVC_OWN,
     'off': lambda: [(regs(ecx=_envc(1)[0]),) + _envc(1)[1:]],
     'trigger': a_trigger([('no weather types (m_pWeatherTypes NULL, a Clone): 0', regs(ecx=_envc(0)[0]), _envc(0)[1],
                            _envc(0)[2], lambda rn, ro: returned(rn) and st0(rn) == 0.0)]),
     'fix_spec': 'trigger: GetFloat / GetColor without weather types return 0'},
    {'name': 'EnvColors::GetColor', 'image': 'envsim', 'ova': 0x10002fc0, 'sym': '?GetColor@EnvColors@@QAEIMMH@Z', 'ret': 'int',
     'switches': [], 'fixes': ['GC-11'], 'entry': 'GC-11', 'own_reads': ENVC_OWN,
     'off': lambda: [(regs(ecx=_envc(1)[0]),) + _envc(1)[1:]],
     'trigger': a_trigger([('no weather types (m_pWeatherTypes NULL, a Clone): 0', regs(ecx=_envc(0)[0]), _envc(0)[1],
                            _envc(0)[2], lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)]),
     'fix_spec': 'trigger: GetFloat / GetColor without weather types return 0'},
    {'name': 'CTerrainTiles::GetSample', 'image': 'sh3exe', 'ova': 0x00508170,
     'sym': '?GetSample@CTerrainTiles@@UAEMHHHH@Z', 'ret': 'float', 'switches': [], 'fixes': ['SIM-203'],
     'entry': 'SIM-203', 'off': lambda: [(regs(ecx=_sample(True)[0]),) + _sample(True)[1:]],
     'trigger': _sample_trigger, 'fix_spec': 'trigger: a sample of a missing tile gives -16 (the sea floor)'},
    {'name': 'SoundCmd::IsStationActive', 'image': 'sh3exe', 'ova': 0x00514640,
     'sym': '?IsStationActive@SoundCmd@@QAE_NH@Z', 'ret': 'bool', 'switches': [], 'fixes': ['UI-26'],
     'entry': 'UI-26', 'follow': [(0x004b4110, '?GetSelectionB@CSubTargeting@@QAEPAXXZ')],
     'off': lambda: _station_cases(True), 'trigger': _station_trigger,
     'fix_spec': 'trigger: no CSubTargeting (g_pSubWeapon NULL) gives false'},
    {'name': 'AnimationControl::SetSpeed', 'image': 'anim', 'ova': 0x10001330,
     'sym': '?SetSpeed@AnimationControl@@UAE_NPADM@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-84'],
     'own_reads': [(obj(0) + 0x1c, obj(0) + 0x20)],     # (1.4b's test reads the controller's name, ours animName)
     'entry': 'COL-84',
     'off': lambda: [(regs(ecx=_setspeed(n, o)[0]),) + _setspeed(n, o)[1:] + (SETSPEED_RETS,)
                     for n, o in ((1, 1), (0, 0), (1, 0), (0, 1))],
     'normal': lambda: [(regs(ecx=_setspeed(n, o)[0]),) + _setspeed(n, o)[1:] + (SETSPEED_RETS,)
                        for n, o in ((1, 1), (0, 0))],
     'trigger': lambda pair, f: _setspeed_trigger(pair, f),
     'fix_spec': 'trigger: animName NULL sets the speed of every running animation (the controller has a name)'},
    {'name': 'sFloatController::Reset', 'image': 'kernel', 'ova': 0x10004a20, 'sym': '?Reset@sFloatController@@UAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': ['KRN-09'], 'entry': 'KRN-09',
     'pops': {obj(3) + 0x800 + 16 * 14: 8},          # ComputeValue(int, float): thiscall, ret 8
     'own_reads': [(obj(0) + 0x4c, obj(0) + 0x50)],  # (the fix's test reads keyCount)
     'off': lambda: [(regs(ecx=_kc(n, fl)[0]),) + _kc(n, fl)[1:] for n, fl in ((2, 0x80), (2, 0), (1, 0x80), (0, 0))],
     'normal': lambda: [(regs(ecx=_kc(n, fl)[0]),) + _kc(n, fl)[1:] for n, fl in ((2, 0x80), (2, 0), (1, 0x80))],
     'trigger': lambda pair, f: a_trigger([('no keys (keyValues NULL) with flag 0x80: no write through NULL, no '
                                            'ComputeValue', regs(ecx=_kc(0, 0x80)[0]), _kc(0, 0x80)[1], _kc(0, 0x80)[2],
                                            lambda rn, ro: returned(rn) and not rn['calls'])])(pair, f),
     'fix_spec': 'trigger: sFloatController::Reset without keys returns (sByte / sVector / sRGBA Reset not tested)'},
    {'name': 'Clamp (SH3Sound)', 'image': 'sh3sound', 'ova': 0x10001100, 'sym': '?Clamp@@YAMMMM@Z', 'ret': 'float',
     'switches': [], 'fixes': ['GE-12'], 'entry': 'GE-12',
     'off': a_normal([(regs(), [f32_(0.0), f32_(10.0), f32_(v)] + [0] * 9, {}) for v in (5.0, -1.0, 11.0, 0.0, 10.0)]),
     'trigger': a_trigger([('a NaN value gives lo', regs(), [f32_(2.0), f32_(10.0), NAN32] + [0] * 9, {},
                            lambda rn, ro: returned(rn) and st0(rn) == 2.0)]),
     'fix_spec': 'trigger: Clamp(lo, hi, NaN) returns lo'},
    {'name': 'HashCountryName', 'image': 'simdata', 'ova': 0x10004c90, 'sym': '?HashCountryName@@YAHPAD@Z',
     'ret': 'int', 'switches': [], 'fixes': ['MIS-06'], 'entry': 'MIS-06',
     'off': a_normal([(regs(), [obj(0)] + [0] * 11, {obj(0): s}) for s in (b'Germany\0', b'\0', b'USA\0')]),
     'trigger': a_trigger([('a missing Country / Origin key (NULL) gives 0', regs(), [0] * 12, {},
                            lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)]),
     'fix_spec': 'trigger: HashCountryName(NULL) returns 0 (HashCountryName only; GetSensor not tested)'},
    {'name': 'SH3Commands::GetCommandName', 'image': 'sh3exe', 'ova': 0x0050f2f0,
     'sym': '?GetCommandName@SH3Commands@@SAPBDH@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['SH3B-48'],
     'entry': 'SH3B-48',
     'off': a_normal([(regs(), [c] + [0] * 11, {}) for c in (0, 5, 298, 0x10005)]),
     'trigger': a_trigger([('a command id outside the table (0xFFFF) gives NULL', regs(), [0xffff] + [0] * 11, {},
                            lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0),
                           ('id 299 (the first outside) gives NULL', regs(), [299] + [0] * 11, {},
                            lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0)]),
     'fix_spec': 'trigger: an id outside s_cmdNames gives NULL'},
    {'name': 'GetCompassName', 'image': 'sh3exe', 'ova': 0x00448a50, 'sym': '?GetCompassName@@YAPADM@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['GA-14'], 'entry': 'GA-14',
     'off': a_normal([(regs(), [f32_(h)] + [0] * 11, {}) for h in (0.0, 45.0, 359.0, -30.0, -725.0, 1e5)]),
     'trigger': a_trigger([('a heading of -inf returns (1.4b loops forever)', regs(), [NEG_INF32] + [0] * 11, {},
                            lambda rn, ro: returned(rn)),
                           ('a heading of -1e30 returns at once', regs(), [f32_(-1e30)] + [0] * 11, {},
                            lambda rn, ro: returned(rn))]),
     'fix_spec': 'trigger: -inf and huge negative headings return a name'},
]


# --------------------------------------------------------------------------- CameraBehavior.dll: CAxisRotation
def _axrot(init, radius, axe=1):
    """CAxisRotation::Reset: target +0x2C (local at +0x38, local.t +0x5C), m_fRadius +0x4C, m_nAxe +0x58, m_Tr.t
    +0xA4, m_fAngle +0xB4, m_bInit +0xC4."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x4c: fbytes(radius), this + 0x58: P(axe), this + 0xa4: fbytes(10.0, 20.0, 30.0),
          this + 0xc4: bytes([init]), o + 0x5c: fbytes(1.0, 2.0, 3.0)}
    return this, ov


AXROT_SETS = [(1, 5.0), (0, 5.0), (0, 0.0), (1, 0.0)]


def axrot_off():
    return [(regs(ecx=_axrot(*s)[0]), [0] * 12, _axrot(*s)[1]) for s in AXROT_SETS]


def axrot_trigger(pair, f):
    """GD-11 (A): Axe 7 (Reset runs before Action clamps it): our angle is v[0], as for Axe 0."""
    this, ov = _axrot(0, 0.0, 7)
    r7 = pair.run_new(f, regs(ecx=this), [0] * 12, ov, (), True)
    this, ov0 = _axrot(0, 0.0, 0)
    r0 = pair.run_new(f, regs(ecx=this), [0] * 12, ov0, (), True)
    return [('Axe 7: the angle of axis 0, no read past the three angles',
             returned(r7) and written(r7, obj(0) + 0xb4) is not None and written(r7, obj(0) + 0xb4) == written(r0, obj(0) + 0xb4))]


def axrot_on(pair, f):
    out = []
    for init, radius in AXROT_SETS:
        this, ov = _axrot(init, radius)
        r = pair.run_new(f, regs(ecx=this), [0] * 12, ov, ['FixAxisRotationReset'], True)
        placed = written(r, obj(1) + 0x5c, 4) is not None
        want = radius != 0.0 and bool(init)
        out.append(('Init %d, radius %g: %s' % (init, radius, 'placed on the orbit' if want else 'left in place'),
                    returned(r) and placed == want))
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
    {'name': 'Clouds::Action', 'image': 'envsim', 'ova': 0x100017f0, 'sym': '?Action@Clouds@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixCloudDriftDirection'], 'entry': 'GC-17', 'off': clouds_action_off,
     'on': clouds_action_on, 'spec': 'the clouds scroll downwind'},
    {'name': 'Clouds::BeforeRender', 'image': 'envsim', 'ova': 0x10001cb0,
     'sym': '?BeforeRender@Clouds@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 'ret': 'bool',
     'switches': ['FixCloudDriftDirection'], 'entry': 'GC-17', 'off': clouds_render_off, 'on': clouds_render_on,
     'own_reads': RENDER_OWN_READS,
     'spec': 'a weather change\'s front moves downwind'},
    {'name': 'SEnvMgr::Animate', 'image': 'envsim', 'ova': 0x1000d8c0, 'sym': '?Animate@SEnvMgr@@QAEXM@Z',
     'ret': 'void', 'switches': ['FixSeaWindDirection'], 'entry': 'GC-18', 'off': animate_off, 'on': animate_on,
     'own_zero_reads': 'the community patch options of EnvSim (g_cpEnvSim, 0 here) are read by our side only',
     'spec': 'the sea\'s wind direction follows every heading change'},
    {'name': 'SunHorizontal', 'image': 'envsim', 'ova': 0x10007c10, 'sym': '?SunHorizontal@@YA_NMMPAUEnvDate@@PAM11@Z',
     'ret': 'bool', 'switches': ['FixSunDeclination'], 'entry': 'GC-06', 'off': sun_off, 'on': sun_on,
     'follow': [(0x10007660, '?SunEquatorial@@YAXNPAN0@Z'), (0x100078b0, '?HorizontalCoords@@YAXNMMNNPAM0@Z')],
     'spec': 'the declination angle, not its sine, goes to HorizontalCoords'},
    {'name': 'CShipDamageState::HasFlooding', 'image': 'sh3collisions', 'ova': 0x10011ec0,
     'sym': '?HasFlooding@CShipDamageState@@UAE_NXZ', 'ret': 'bool', 'switches': ['FixAnyCompartmentFlooding'],
     'fixes': ['COL-14'], 'entry': 'COL-14', 'off': flood_off, 'on': flood_on, 'normal': flood_normal,
     'trigger': flood_trigger, 'fix_spec': 'trigger (A part, the switch off): no zones gives false, no NULL read',
     'spec': 'true when any zone floods; false without zones (no NULL read)'},
    {'name': 'CUnitMark::Action', 'image': 'sh3controllers', 'ova': 0x10011800, 'sym': '?Action@CUnitMark@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixSubMarkerHeight'], 'entry': 'COL-89', 'off': mark_off, 'on': mark_on,
     'spec': 'the stored sea height decays by 0.05 units per second'},
    {'name': 'CPageCareerMenu::Action', 'image': 'sh3exe', 'ova': 0x00451a00, 'sym': '?Action@CPageCareerMenu@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixCalendarLeapDay'], 'entry': 'SH3A-11', 'off': calendar_off, 'on': calendar_on,
     'spec': 'February has 29 days in a leap year'},
    {'name': 'CMisUnitsConfig::CheckTimeTrigger', 'image': 'sh3exe', 'ova': 0x004b5a30,
     'sym': '?CheckTimeTrigger@CMisUnitsConfig@@QAEXPAVCTimeTrigger@@@Z', 'ret': 'void',
     'switches': ['FixMissionTimeTrigger'], 'entry': 'MIS-18', 'off': timetrig_off, 'on': timetrig_on,
     'spec': 'a timed event fires once the mission time is past its date and time'},
    {'name': 'CGameInput::SetKey', 'image': 'sh3exe', 'ova': 0x004013b0, 'sym': '?SetKey@CGameInput@@QAEXHM@Z',
     'ret': 'void', 'switches': ['FixMediaKeyMouseLook'], 'entry': 'SH3A-31', 'off': setkey_off, 'on': setkey_on,
     'own_zero_reads': 'A3-G1-10 / A3-G1-11 bookkeeping: s_stabDown[key] is read (always 0 with the fixes off)',
     'spec': 'keys 0xB0 / 0xB1 (media next / previous track) are ignored'},
    {'name': 'CGameInput::SetKey (A3-G1-11)', 'image': 'sh3exe', 'ova': 0x004013b0, 'sym': '?SetKey@CGameInput@@QAEXHM@Z',
     'ret': 'void', 'switches': ['FixOneFrameClick'], 'entry': 'A3-G1-11', 'off': setkey_off_clicks,
     'own_statics': [('?SetKey@CGameInput@@QAEXHM@Z', 3)],
     'on': oneclick_on,   # (own_statics: s_stabLeftHeld, read only while a fixed double click is pending)
     'own_zero_reads': 'A3-G1-10 / A3-G1-11 bookkeeping: s_stabDown[key] is read (always 0 with the fixes off)',
     'partial': 'the SetKey part; the release at the next frame start (CGameInput::Update) not tested',
     'spec': 'a key released in the frame it went down is released at the next frame start'},
    {'name': 'CGameInput::SetKey (A3-G1-10)', 'image': 'sh3exe', 'ova': 0x004013b0, 'sym': '?SetKey@CGameInput@@QAEXHM@Z',
     'ret': 'void', 'switches': ['FixFastSecondClick'], 'entry': 'A3-G1-10', 'off': setkey_off_clicks,
     'own_statics': [('?SetKey@CGameInput@@QAEXHM@Z', 3)],
     'on': dblclick_on,   # (own_statics: s_stabLeftHeld, read only while a fixed double click is pending)
     'own_zero_reads': 'A3-G1-10 / A3-G1-11 bookkeeping: s_stabDown[key] is read (always 0 with the fixes off)',
     'partial': 'the SetKey part; the second click in CGameInput::Update not tested',
     'spec': 'a fast second click is marked for the next frame'},
    {'name': 'CBBoxFinder::Message', 'image': 'utils', 'ova': 0x10003f70, 'sym': '?Message@CBBoxFinder@@UAEHHII@Z',
     'ret': 'int', 'switches': ['FixCollisionBoxRotation'], 'entry': 'GE-18', 'off': bbox_off, 'on': bbox_on,
     'spec': 'all eight corners of a sub-object\'s box grow the bounding box'},
    {'name': 'IsSternAspect', 'image': 'sh3exe', 'ova': 0x00490ac0, 'sym': '?IsSternAspect@@YA_NPAVCEarthCoords@@PAM0M@Z',
     'ret': 'bool', 'switches': ['FixContactAspectStern'], 'entry': 'A3-G2-06', 'off': stern_off, 'on': stern_on,
     'spec': 'the stern arc is 180 - limit/2 .. 180 + limit/2'},
    {'name': 'SetSwapTarget', 'image': 'kernel', 'ova': 0x10011560, 'sym': '?SetSwapTarget@@YAXW4SwapTgt@@HHHH@Z',
     'ret': 'void', 'switches': ['FixKernelControllers'], 'entry': 'K-Controllers (4)', 'off': swap_off,
     'on': swap_on, 'spec': 'the swap rectangle\'s bottom is y + h',
     'partial': 'the SetSwapTarget / SetSwapSource part; sFloatController / sVectorController::ComputeValue not tested'},
    {'name': 'SetSwapSource', 'image': 'kernel', 'ova': 0x10011590, 'sym': '?SetSwapSource@@YAXW4SwapSrc@@HHHH@Z',
     'ret': 'void', 'switches': ['FixKernelControllers'], 'entry': 'K-Controllers (4)', 'off': swap_off,
     'on': swap_on, 'spec': 'the swap rectangle\'s bottom is y + h',
     'partial': 'the SetSwapTarget / SetSwapSource part; sFloatController / sVectorController::ComputeValue not tested'},
    {'name': 'CShipDamageState::OnCollision', 'image': 'sh3collisions', 'ova': 0x10012d40,
     'sym': '?OnCollision@CShipDamageState@@UAE_NPAUSColPair@@@Z', 'ret': 'bool',
     'switches': ['FixCollisionCrewReaction'], 'entry': 'COL-13', 'off': colpair_off, 'on': colpair_on,
     'partial': 'OnCollision only (Action\'s and OnImpact\'s sites not tested)',
     'follow': [(None, '?ReportCollision@CShipDamageState@@QAEXM@Z')],
     'spec': 'only a collision of our own boat above the dust-effect energy counts'},
    {'name': 'MenuLabel::GetTipAlpha', 'image': 'sh3exe', 'ova': 0x004ce1c0, 'sym': '?GetTipAlpha@MenuLabel@@QAEMXZ',
     'ret': 'float', 'switches': ['FixToolTipFadeIn'], 'entry': 'A3-G2-22', 'off': tip_off, 'on': tip_on,
     'spec': 'the fade-in runs 0..1 over the fade time after the delay'},
    {'name': 'CMechShocksPendulum::Action', 'image': 'camerabehavior', 'ova': 0x1000a280,
     'sym': '?Action@CMechShocksPendulum@@UAEXM@Z', 'ret': 'void', 'switches': ['FixInteriorSwayInit'],
     'entry': 'GD-08', 'off': sway_off, 'on': sway_on, 'own_reads': SWAY_OWN,
     'partial': 'the first-Init path (m_bInit 0: FindCtl, the collision manager) not emulated',
     'spec': 'while the conversion is pending and the controller lives, Init is retried each frame'},
    {'name': 'InteriorEffectsManager::PlayEffect', 'image': 'effectmanagers', 'ova': 0x10001b70,
     'sym': '?PlayEffect@InteriorEffectsManager@@UAE_NPAUsObject@@H@Z', 'ret': 'bool',
     'switches': ['FixInteriorTextureEffects'], 'entry': 'COL-91', 'off': fx_off, 'on': fx_on,
     'spec': 'a texture changer found in either list moves the effect and is reset / stopped with it'},
    {'name': 'CGameInfo::GetValue1feaa0', 'image': 'sh3exe', 'ova': 0x004e1a00, 'sym': HITS_SYM, 'ret': 'void',
     'switches': ['FixTorpedoHitMorale'], 'entry': 'A3-G1-17', 'off': hits_off, 'on': hits_on,
     'partial': 'the count from the load (Serialize\'s s_stabHitBase) is set by the test, not by a load',
     'spec': 'the barracks counts the hits since the load'},
    {'name': 'CTDC::SelectTube', 'image': 'sh3exe', 'ova': 0x004b6ff0, 'sym': '?SelectTube@CTDC@@QAE_NH_N@Z',
     'ret': 'bool', 'switches': ['FixTdcEmptyTubeSpeed'], 'entry': 'MIS-72', 'off': tdc_off, 'on': tdc_on,
     'follow': TDC_FOLLOW, 'spec': 'an empty tube keeps the defaults 3 / 30 instead of 0',
     'fixes': ['MIS-76'], 'trigger': tdc_trigger,
     'fix_spec': 'trigger: SelectTube with no selected tube inside the count returns false (SetTubeMask not tested)'},
    {'name': 'CMapGrid::AppendSubAD', 'image': 'sh3exe', 'ova': 0x004979d0, 'sym': '?AppendSubAD@CMapGrid@@QAEXHN@Z',
     'ret': 'void', 'switches': ['FixGridSquareNumbers'], 'entry': 'GD-20', 'off': grid_off_in, 'on': grid_on,
     'finding': grid_off_out, 'finding_id': 'T7-F1', 'teeth_cases': grid_off_out,
     'partial': 'AppendSubAD only; off = 1.4b for indices inside the tables, outside them it differs (finding T7-F1)',
     'follow': [(None, '?GridSubPick@@YAHPBHHH@Z')],
     'spec': 'an index outside the table takes the nearest valid number'},
    {'name': 'WatchMan::RotateToTarget', 'image': 'sh3controllers', 'ova': 0x100124f0,
     'sym': '?RotateToTarget@WatchMan@@UAEXXZ', 'ret': 'void', 'switches': ['FixLookoutDeadAhead'], 'entry': 'COL-86',
     'off': watch_off, 'on': watch_on, 'own_reads': [(obj(0) + 0x100 + 0x6c, obj(0) + 0x100 + 0x70)],
     'partial': 'RotateToTarget (the marker); WatchHasTarget in Turn / Action not tested',
     'spec': 'a contact bearing of exactly 0 (dead ahead) is a target when the variable exists'},
    {'name': 'CVarSet::Test', 'image': 'utils', 'ova': 0x10007350, 'sym': '?Test@CVarSet@@UAE_NPBDMM@Z',
     'ret': 'bool', 'switches': ['FixStateMachineVarBetween'], 'entry': 'KRN-30', 'off': varset_off, 'on': varset_on,
     'spec': 'IsGlobalVarBetween / IsLocalVarBetween: lo <= v <= hi'},
    {'name': 'CMineItem::Place', 'image': 'sh3exe', 'ova': 0x0050b740,
     'sym': '?Place@CMineItem@@QAEXPAUsObject@@0HH@Z', 'ret': 'void', 'switches': ['FixMineDepthBand'],
     'entry': 'A3-G2-05', 'off': mine_off, 'on': mine_on,
     'spec': 'the mines lie between HeightIntervalMin and Max'},
    {'name': 'CMsgList::Insert', 'image': 'sh3exe', 'ova': 0x004e45e0, 'sym': '?Insert@CMsgList@@QAEXPAUCMsgRecord@@JJ@Z',
     'ret': 'void', 'switches': ['FixMessageQueueOverflow'], 'entry': 'SIM-207', 'off': msg_off, 'on': msg_on,
     'follow': [(None, '?RemoveAt@CMsgList@@QAEXH@Z')],
     'spec': 'a 21st message removes the last one; the count stays the node count (20)'},
    {'name': 'CAxisRotation::Reset', 'image': 'camerabehavior', 'ova': 0x10002050, 'sym': '?Reset@CAxisRotation@@UAEXXZ',
     'ret': 'void', 'switches': ['FixAxisRotationReset'], 'entry': 'GD-12', 'off': axrot_off, 'on': axrot_on,
     'own_reads': [(obj(0) + 0xc4, obj(0) + 0xc5)],   # (the switch's test reads m_bInit first)
     'fixes': ['GD-11'], 'trigger': axrot_trigger, 'fix_spec': 'trigger: Axe 7 gives the angle of axis 0',
     'spec': 'before the first Action (m_bInit 0) Reset does not place the object on the orbit'},
    {'name': 'AnimationControl::FindAnim', 'image': 'anim', 'ova': 0x10001140,
     'sym': '?FindAnim@AnimationControl@@UAEPAVAnimation@@PADPA_N@Z', 'ret': 'ptr', 'switches': [],
     'fixes': ['COL-54'], 'entry': 'COL-54', 'off': findanim_normal, 'trigger': findanim_trigger,
     'fix_spec': 'trigger: an unknown name gives NULL and *playing false, no NULL read'},
    {'name': 'CRadarView::AddContact', 'image': 'sh3controllers', 'ova': 0x1000c9c0,
     'sym': '?AddContact@CRadarView@@UAEHMM@Z', 'ret': 'int', 'switches': [], 'fixes': ['COL-65'], 'entry': 'COL-65',
     'off': radar_normal, 'normal': lambda: [c for c in radar_normal() if c[2][obj(0) + 0x170] != P(10)],
     'trigger': radar_trigger, 'fix_spec': 'trigger: a contact added to a full list keeps the count at 10'},
]
CASES += CASES_A
