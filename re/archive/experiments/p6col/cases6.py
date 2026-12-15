r"""cases6.py [--cov LOG] [--record] [--cases N] [--fpcw both|0x027f|0x007f] FUNC...: the P6 evidence runs
(docs/dll-rebuild/P6.md) with hand-made objects (h6.py).  FUNC: an original address or `all`.  Each function's
runs are the product of the flag / small-enum values its code tests (both values of every bool and flag member),
at 53- and 24-bit x87 precision.  --record adds the emucheck evidence line to re/tools/data/func_eq/
sh3collisions.json when every run of the function passed.
"""
import itertools
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h6  # noqa: E402
from h6 import Mem, F, B, H  # noqa: E402,F401

CASES = {}


def case(addr):
    def deco(fn):
        CASES[addr] = fn
        return fn
    return deco


def product(**kw):
    keys = list(kw)
    for vals in itertools.product(*(kw[k] for k in keys)):
        yield dict(zip(keys, vals))


# --------------------------------------------------------------------------- standard vtables (Kernel.h)
BASE_SLOTS = {0: ('p:Dtor', 4), 1: ('i:GetClassID', 0), 2: ('b:IsKindOf', 4), 3: ('i:Message', 0xc),
              4: ('p:SweepSubObjects', 8)}
def _ext(base, more):
    d = dict(base)
    d.update(more)
    return d


INST_SLOTS = _ext(BASE_SLOTS, {5: ('p:Clone', 0), 6: ('p:GetRuntimeClass', 0), 7: ('i:Load', 8),
                               8: ('p:GetData', 8), 9: ('v:Action', 4), 10: ('v:DeleteMe', 0)})
OBJ_SLOTS = _ext(INST_SLOTS, {11: ('v:AddChild', 4), 12: ('v:RemoveChild', 0xc), 13: ('v:ComputeSector', 4),
                              14: ('b:Render', 0xc), 15: ('v:AfterRender', 0xc), 16: ('p:HierarchySweep', 0xc)})
CTL_SLOTS = _ext(INST_SLOTS, {11: ('v:Reset', 0), 12: ('v:Stop', 0), 13: ('v:Assign', 0xc)})
CLS_SLOTS = _ext(BASE_SLOTS, {5: ('p:CreateInstance', 0xc), 6: ('p:GetInfo', 0), 7: ('i:ClsLoad', 0xc),
                              8: ('p:ClsGetData', 0xc)})


def vt(m, base, extra=None, prefix='V'):
    s = dict(base)
    s.update(extra or {})
    return m.vtable(s, prefix=prefix)


def ret_name(tag, prefix='V'):
    k, nm = tag.split(':', 1)
    r = {'f': 'M', 'i': 'H', 'b': '_N', 'v': 'X', 'p': 'PAX'}[k]
    return '?%s@%s@@UAE%sXZ' % (nm, prefix, r)


FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def names_of(func, labels):
    """--name pairs for the unnamed statics of FUNC (labels: one per data operand, None = skip)."""
    pairs = h6.data_operands(func)
    return [(l, o, n) for l, (o, n) in zip(labels, pairs) if l]


# --------------------------------------------------------------------------- ColisionableObject
def zone_state(m, ztype=None):
    """A CZoneState-like zone: vtable 0 GetType, 3 SetDamage(float, bool, int, float)."""
    vt = m.vtable({0: ('p:GetType', 0), 1: ('f:GetFlood', 0), 2: ('f:GetTimeToSink', 0),
                   3: ('f:SetDamage', 0x10)}, prefix='CZoneStateV')
    return m.obj({}, vt=vt)


@case('10003600')
def hitdamage():
    for o in product(inv=(0, 1), type=(1, 3, 4), self_hit=(0, 1, 2), radius=('pos', 'zero'), sphere=(0, 1),
                     zone=(0, 1), body=(0, 1)):
        if o['inv'] and (o['type'] != 1 or o['self_hit'] or o['radius'] != 'pos' or o['zone'] or o['body']):
            continue
        if o['self_hit'] == 2 and not (o['zone'] and o['radius'] == 'zero'):
            continue
        m = Mem()
        ammo_vt = m.vtable({9: ('f:GetDamage', 0xc)}, prefix='sAmmoDamageInfo')
        fields = {}
        if o['radius'] == 'zero':
            fields[0x28] = F(0.0)
        ammo = m.obj(fields, vt=ammo_vt)
        target = m.obj({})
        zone = zone_state(m) if o['zone'] else 0
        hit = m.obj({0x40: {0: m.obj({}), 1: target, 2: 0}[o['self_hit']], 0x50: zone})
        body = m.obj({}) if o['body'] else 0
        this = m.obj({0x16c: B(o['inv']), 0x2c: target, 0xc8: body})
        ret_of = {'?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z': 0x1234 if o['sphere'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,p,k:%d,k:%d' % (ammo, hit, o['type']),
                              ret_of=ret_of))


def generic(args, n=1, ecx=''):
    def g():
        for i in range(n):
            yield ('generic seed %d' % (i + 1), dict(args=args, ecx=ecx, seed=i + 1))
    return g


for _a, _spec in (('100016a0', 'p,p,p'), ('10001730', 'p,p'), ('100022f0', 'p'), ('10008aa0', 'p,p,p'),
                  ('10007370', 'p,p,p'), ('100134c0', 'p,p')):
    CASES[_a] = generic(_spec, 3)


@case('100024f0')
def computecenter():
    for o in product(valid=(0, 1)):
        m = Mem()
        target = m.obj({0x28: m.obj({})})
        this = m.obj({0x1bc: B(o['valid']), 0x2c: target})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, follow=['?TransformPoint@@YAXPAM00@Z']))


@case('100018f0')
def getarmor():
    # zone->m_fArmor (+0x10), type->m_fArmor (+0x10): both signs from the generated floats; 0 exactly too
    for za, ta in ((None, None), (0.0, None), (-1.0, 0.0), (-2.0, -3.0)):
        m = Mem()
        zone = m.obj({} if za is None else {0x10: F(za)})
        typ = m.obj({} if ta is None else {0x10: F(ta)})
        yield ('za %s ta %s' % (za, ta), dict(mem=m, args='k:%d,k:%d' % (zone, typ)))


def colobj(m, **f):
    """A ColisionableObject at a fixed address (fields by offset)."""
    return m.obj(f.get('fields', {}), size=0x200, vt=f.get('vt'))


@case('100019f0')
def createdamage():
    nm = names_of('100019f0', ['s_pDamageEffectsClass'])
    for o in product(obj=(0, 1), props=(0, 1, 2), cls=(0, 1), found=(0, 1), made=(0, 1), dir=(0, 1),
                     parent=(0, 1), lev=('pos', 'zero')):
        if (not o['obj'] or o['props'] < 2) and (o['cls'] or o['found'] or o['made'] or o['dir'] or o['parent']):
            continue
        if o['found'] and (o['made'] or o['parent']):
            continue
        m = Mem()
        de = m.obj({}, vt=vt(m, CTL_SLOTS))
        clsvt = vt(m, CLS_SLOTS)
        cls = m.obj({}, vt=clsvt) if o['cls'] else 0
        pdata = m.obj({})
        props = {0: 0, 1: m.obj({0x1c: 0}), 2: m.obj({0x1c: pdata})}[o['props']]
        root = m.obj({0x2c: 0})
        target = m.obj({0x2c: root if o['parent'] else 0})
        this = m.obj({0xcc: props, 0x2c: target})
        obj = m.obj({}) if o['obj'] else 0
        zf = {} if o['lev'] == 'pos' else {0x14: F(0.0), 0x5c: F(0.0)}
        zone = m.obj(zf)
        sets = [('s_pDamageEffectsClass', 0, cls, 4)]
        ret_of = {FINDBYID: de if o['found'] else 0, ret_name('p:CreateInstance'): de if o['made'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,%s' % (obj, zone, 'p' if o['dir'] else 'z'),
                              names=nm, sets=sets, ret_of=ret_of))


def zones_ctrl(m, count, states=True, stype=None):
    """A CZonesCtrl: vtable slot 11 GetZoneCount; +0x38 the CZoneState array (0x68 each: vtable 0 GetType,
    3 SetDamage; +0x10 the zone shape: vtable 7 GetCenter, 8 GetHalfSize, 9 GetSize, 10 Distance2)."""
    zvt = m.vtable({0: ('p:GetType', 0), 3: ('f:SetDamage', 0x10)}, prefix='CZoneStateV')
    shvt = m.vtable({7: ('p:GetCenter', 0), 8: ('f:GetHalfSize', 4), 9: ('v:GetSize', 4),
                     10: ('f:Distance2', 8)}, prefix='CZoneShape')
    arr = m.alloc(0x68 * max(count, 1) + 0x10)
    for i in range(count):
        shape = m.obj({}, vt=shvt)
        m.put(arr + 0x68 * i, {0: zvt, 0x10: shape})
    ctrl = m.obj({0x38: arr if states else 0}, vt=m.vtable({11: ('i:GetZoneCount', 0)}, prefix='CZonesCtrl'))
    return ctrl


def zcount_ret(count):
    return {ret_name('i:GetZoneCount', 'CZonesCtrl'): count}


@case('10001ad0')
def sinksweep():
    for o in product(self_=(0, 1), zones=(0, 1), states=(0, 1), count=(0, 1, 3), flot=('rand', 'pos', 'neg')):
        if not (o['zones'] and o['states']) and (o['count'] != 1 or o['flot'] != 'rand'):
            continue
        m = Mem()
        z = zones_ctrl(m, o['count'], o['states']) if o['zones'] else 0
        target = m.obj({})
        owner = m.obj({0x2c: target, 0xd0: z if o['self_'] else m.obj({})})
        sweep = m.obj({0x10: owner})
        obj = target if o['self_'] else m.obj({})
        ret = zcount_ret(o['count'])
        ret[FINDBYID] = z
        if o['flot'] != 'rand':
            ty = m.obj({0x08: F(1.0 if o['flot'] == 'pos' else -1.0)})
            ret[ret_name('p:GetType', 'CZoneStateV')] = ty
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % sweep, args='i:0:5,k:%d,p' % obj, ret_of=ret))


STRNCMP = ('56' '57' '8B74240C' '8B7C2410' '8B4C2414' '33C0' '85C9' '7416' '8A06' '3A07' '7509' '84C0' '740C'
           '46' '47' '49' 'EBED' 'B801000000' 'EB02' '33C0' '5F' '5E' 'C3')      # a real strncmp (== 0 test)
IMP_IDMGR = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
IMP_MSGR = 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'
IMP_ISNIL = 'imp:messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ'
IMP_CREATE = 'imp:messagenet.dll!?Create@IObjectCreator@MsgNet@@SAPAVIBaseObject@2@G@Z'
IMP_FINDCTL = 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
IMP_GETRC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
IMP_RCREATE = 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'


CODE_ALWAYS = {}
# functions whose non-code relocated operands (unnamed vftables, string literals, statics) are named on both
# sides by order of appearance (h6.pair_all): stores of vftable pointers and string arguments then compare
PAIR = {a: True for a in ('10005ff0', '10006170', '10006260', '10007090', '10007970', '100066c0', '10004ac0',
                          '10004d60', '10001e70', '10002730', '10003a40', '100041e0', '10003d60', '10001ad0',
                          '10008fd0', '10008880', '100054b0', '10005780', '10006870', '10006b30', '10012fc0',
                          '100143a0', '10013f60', '100148b0', '10014b00', '10014b90', '10014bf0', '100153a0',
                          '10015560', '10013b00', '10013cd0')}
_PAIRS = {}
_VTIN = {}


def net(m):
    """The MsgNet singletons: the ID manager (0 ReleaseID, 5 SetCrtWorld, 19 RegisterObject) and the
    messenger (1 Post, 2 CancelMessage), returned by their getters."""
    mgr = m.obj({}, vt=m.vtable({0: ('v:ReleaseID', 4), 5: ('i:SetCrtWorld', 4), 19: ('p:RegisterObject', 8)},
                                prefix='IDMgr'))
    msgr = m.obj({}, vt=m.vtable({1: ('v:Post', 0xc), 2: ('v:CancelMessage', 4)}, prefix='Messenger'))
    # RegisterObject returns its SIDNet by value: eax = the hidden result pointer (mov eax, [esp+4]; ret 8)
    CODE_ALWAYS[ret_name('p:RegisterObject', 'IDMgr')] = '8B442404' 'C20800'
    return {IMP_IDMGR: mgr, IMP_MSGR: msgr}


@case('10001c80')
def canbreak():
    for o in product(brk=(0, 1), geom=(0, 1), dmg=('lo', 'hi'), y=('neg', 'pos'), t=('lo', 'hi'),
                     hp=('neg', 'pos')):
        if not o['brk'] and (o['geom'] or o['dmg'] != 'hi' or o['y'] != 'neg' or o['t'] != 'hi' or o['hp'] != 'pos'):
            continue
        m = Mem()
        geom = m.obj({}) if o['geom'] else 0
        target = m.obj({0x28: geom, 0x60: F(-2.0 if o['t'] == 'lo' else 0.5)})
        this = m.obj({0x185: B(o['brk']), 0x2c: target, 0xb8: F(-5.0 if o['hp'] == 'neg' else 50.0),
                      0xb4: F(100.0), 0x1a4: F(0.0)})
        p = m.obj({4: F(-1.0 if o['y'] == 'neg' else 1.0), 8: F(0.05)})
        ammo = m.obj({0x2c: F(10.0)})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this,
                              args='k:%d,k:%d,%s' % (ammo, p, 'f:0:9' if o['dmg'] == 'lo' else 'f:10:400')))


@case('10001da0')
def findhalves():
    for o in product(obj=(0, 1), child=(0, 1), name=(0, 1), kids=(1, 2, 3), match=('none', 'one', 'two', 'all'),
                     geom=(0, 1)):
        if not (o['obj'] and o['child'] and o['name']) and (o['kids'] != 1 or o['match'] != 'none' or not o['geom']):
            continue
        m = Mem()
        nm = m.obj({0: ('raw', b'ship\0')})
        kids, nxt = [], 0
        for k in reversed(range(o['kids'])):
            good = (o['match'] == 'all' or (o['match'] == 'one' and k == 0) or (o['match'] == 'two' and k < 2))
            kn = m.obj({0: ('raw', (b'shipA%d\0' % k) if good else (b'shop%02d\0' % k) if k % 2 else b'shi\0')})
            c = m.obj({0x1c: kn, 0x34: nxt, 0x28: m.obj({}) if o['geom'] else 0})
            nxt = c
            kids.append(c)
        target = m.obj({0x1c: nm if o['name'] else 0, 0x30: nxt if o['child'] else 0}) if o['obj'] else 0
        this = m.obj({0x2c: target, 0x19c: 0, 0x1a0: 0})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, code={'imp:msvcr71.dll!strncmp': STRNCMP}))


def halves_setup(m, o):
    """Break's world: a parent, the ship with children, two halves with geometry, the controllers."""
    ctl = m.obj({}, vt=vt(m, CTL_SLOTS, {29: ('v:ApplyImpulse', 8)}, prefix='Body'))
    col = m.obj({}, vt=vt(m, CTL_SLOTS, prefix='ColV'))
    halves = []
    for i in range(2):
        g = m.obj({0x70: F(-10.0), 0x78: F(-10.0 + 10 * i), 0x7c: F(10.0), 0x84: F(10.0 * i)})
        halves.append(m.obj({0x28: g}, vt=vt(m, OBJ_SLOTS)) if o.get('half%d' % i, 1) else 0)
    kids, nxt = [], 0
    for k in range(o.get('kids', 3)):
        c = m.obj({0x34: nxt, 0xaf: B(k != 1)}, vt=vt(m, OBJ_SLOTS))
        nxt = c
    parent = m.obj({}, vt=vt(m, OBJ_SLOTS)) if o.get('parent', 1) else 0
    target = m.obj({0x2c: parent, 0x30: nxt}, vt=vt(m, OBJ_SLOTS))
    return ctl, col, halves, target, parent


@case('10001e70')
def brk():
    for o in product(parent=(0, 1), brk=(0, 1), nil=(0, 1), msg=(0, 1), body=(0, 1), ctl=(0, 1), col=(0, 1),
                     half1=(0, 1)):
        if not o['parent'] and (o['brk'] or o['nil'] or o['msg'] or o['body'] or o['ctl'] or o['col']):
            continue
        if (not o['brk'] or o['nil']) and not o['msg']:
            continue
        m = Mem()
        ctl, col, halves, target, parent = halves_setup(m, o)
        body = m.obj({}, vt=m.vtable({32: ('v:SetHalves', 8)}, prefix='Rigid')) if o['body'] else 0
        this = m.obj({0x2c: target, 0x19c: halves[0], 0x1a0: halves[1], 0x185: B(o['brk']), 0xc8: body})
        msg = m.obj({}) if o['msg'] else 0
        ret = net(m)
        ret.update({IMP_ISNIL: o['nil'], IMP_CREATE: msg, IMP_FINDCTL: ctl if o['ctl'] else 0,
                    FINDBYID: col if o['col'] else 0})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p', ret_of=ret))


@case('10003230')
def addbreak():
    for o in product(h1=(0, 1), brk=(0, 1), parent=(0, 1)):
        m = Mem()
        target = m.obj({0x2c: m.obj({}) if o['parent'] else 0})
        this = m.obj({0x1a0: m.obj({}) if o['h1'] else 0, 0x185: B(o['brk']), 0x2c: target})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p'))


@case('10002730')
def start():
    nm = names_of('10002730', ['s_pDamageEffectsClass', 'g_ColisionableObjects'])
    for o in product(geom=(0, 1), state=(0, 1), halves=(0, 1), found=(0, 1), props=(0, 1), cls=(0, 1),
                     body=(0, 1, 2), started2=(0, 1), bz=('zero', 'rand')):
        if not o['geom'] and (o['state'] or o['halves'] or o['found'] or o['props'] or o['cls'] or o['body']):
            continue
        if o['state'] == 1 and (o['halves'] or o['found'] or o['props'] or o['bz'] != 'zero'):
            continue
        if not o['halves'] and (o['found'] or o['bz'] != 'zero'):
            continue
        if o['body'] != 1 and o['started2']:
            continue
        m = Mem()
        geomf = {} if o['geom'] else None
        h = [m.obj({0x28: m.obj({})}) for _ in range(2)]
        target = m.obj({0x28: m.obj({}) if o['geom'] else 0, 0x2c: m.obj({0x2c: 0})}, vt=vt(m, OBJ_SLOTS))
        colvt = vt(m, CTL_SLOTS, prefix='ColV')
        col = m.obj({}, vt=colvt)
        clone = m.obj({}, vt=colvt)
        # body: 0 none, 1 not started (Action, then m_bStarted read again), 2 started
        body = m.obj({0x40: B(o['body'] == 2)}, vt=vt(m, CTL_SLOTS, prefix='Rigid')) if o['body'] else 0
        thisvt = vt(m, OBJ_SLOTS, {5: ('p:Clone', 0)}, prefix='ThisV')
        this = m.obj({0x2c: target, 0x178: o['state'], 0xcc: m.obj({}) if o['props'] else 0,
                      0x1a4: F(0.0) if o['bz'] == 'zero' else F(1.5)}, vt=thisvt)
        ret = {FINDBYID: col if o['found'] else 0, ret_name('p:Clone', 'ThisV'): clone, IMP_FINDCTL: body,
               IMP_GETRC: 0x7777, 'code': 0}
        ret.pop('code')
        # FindHalves (a direct call, stubbed): the halves come from m_pHalves
        this_f = {0x19c: h[0], 0x1a0: h[1] if o['halves'] else 0}
        m.put(this, this_f)
        ret['?FindHalves@ColisionableObject@@QAE_NXZ'] = o['halves']
        sets = [('s_pDamageEffectsClass', 0, 0x5555 if o['cls'] else 0, 4)]
        # TransformPoint executed for real: cl knows its register use (it keeps a value in edx across the call)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, names=nm, sets=sets, ret_of=ret,
                              follow=['?TransformPoint@@YAXPAM00@Z']))


@case('10002a10')
def getinterface():
    for iid in (0x47, 0xDC4D7B64, 0xEF92D140, 0x12345):
        for role in (0, 1):
            yield ('iid %#x role %d' % (iid, role), dict(args='k:%d,k:%d' % (iid, role)))


@case('10002a60')
def colmessage():
    for msg in (0x49D021E3, 0xF2127783, 0x095BC8D4, 0x4A342CBD, 0x506DC2C6, 0x1234, 0x7fffffff):
        for o in product(reg=(0, 1), nil=(0, 1)):
            if msg != 0xF2127783 and (o['reg'] or o['nil']):
                continue
            m = Mem()
            netb = m.obj({0: B(1), 1: B(o['reg'])})
            this = m.obj({0x198: m.obj({})})
            ret = net(m)
            ret[IMP_ISNIL] = o['nil']
            yield ('msg %#x %s' % (msg, o), dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,p' % (msg, netb),
                                                 ret_of=ret))


def props_data(m, ntypes=3):
    """SH3ZonesProps' user data (+0x1c of the props): +0x30 the zone types (0x44 each)."""
    types = m.alloc(0x44 * ntypes)
    data = m.obj({0x30: types, 0x34: H(1)})
    return m.obj({0x1c: data}), types


def zones_typed(m, count, states=True):
    """zones_ctrl with each shape's m_nType (+0x08) set to i % 3."""
    zvt = m.vtable({0: ('p:GetType', 0), 3: ('f:SetDamage', 0x10)}, prefix='CZoneStateV')
    shvt = m.vtable({7: ('p:GetCenter', 0), 8: ('f:GetHalfSize', 4), 9: ('v:GetSize', 4),
                     10: ('f:Distance2', 8)}, prefix='CZoneShape')
    arr = m.alloc(0x68 * max(count, 1) + 0x10)
    for i in range(count):
        shape = m.obj({8: i % 3, 4: i % 3}, vt=shvt)
        m.put(arr + 0x68 * i, {0: zvt, 0x10: shape})
    return m.obj({0x38: arr if states else 0, 0x2c: m.obj({})},
                 vt=m.vtable({11: ('i:GetZoneCount', 0)}, prefix='CZonesCtrl'))


@case('10002bd0')
def zonedamage():
    for o in product(inv=(0, 1), self_=(0, 1), zones=(0, 1), states=(0, 1), count=(0, 1, 3),
                     rec=('none', 'sib', 'child', 'both'), dist=('rand', 'zero'), hp=(0, 1)):
        if o['inv'] and (o['self_'] or o['zones'] or o['states'] or o['count'] != 1 or o['rec'] != 'none'):
            continue
        if not (o['zones'] and o['states']) and (o['count'] != 1 or o['dist'] != 'rand' or o['hp']):
            continue
        m = Mem()
        props, types = props_data(m)
        if o['hp']:
            for i in range(3):
                m.put(types + 0x44 * i, {0x30: 0})
        z = zones_typed(m, o['count'], o['states']) if o['zones'] else 0
        target = m.obj({0x34: 0, 0x30: 0})
        leaf = m.obj({0x34: 0, 0x30: 0, 0x20: m.obj({})})
        objf = {0x34: leaf if o['rec'] in ('sib', 'both') else 0, 0x30: leaf if o['rec'] in ('child', 'both') else 0}
        obj = target if o['self_'] else m.obj({})
        m.put(obj, objf)
        this = m.obj({0x16c: B(o['inv']), 0xcc: props, 0x2c: target, 0xd0: z})
        ammo = m.obj({}, vt=m.vtable({9: ('f:GetDamage', 0xc), 11: ('i:Penetrates', 8)}, prefix='sAmmoDamageInfo'))
        ret = zcount_ret(o['count'])
        ret[FINDBYID] = z
        code = {ret_name('f:Distance2', 'CZoneShape'): 'D9EE' 'C20800'} if o['dist'] == 'zero' else {}  # fldz
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,p,k:%d,i:1:4' % (ammo, obj), ret_of=ret,
                              code=code))


@case('10002e70')
def crashdamage():
    for o in product(inv=(0, 1), zones=(0, 1), states=(0, 1), hp=('neg', 'ok', 'over'), body=(0, 1),
                     cd=('lo', 'hi'), count=(0, 2), flood=('rand', 'pos')):
        if o['inv'] and (o['zones'] or o['states'] or o['hp'] != 'ok' or o['body'] or o['count']):
            continue
        if not (o['zones'] and o['states']) and (o['hp'] != 'ok' or o['body'] or o['cd'] != 'lo' or o['count']):
            continue
        if o['hp'] != 'ok' and (o['body'] or o['cd'] != 'lo' or o['count'] or o['flood'] != 'rand'):
            continue
        m = Mem()
        z = zones_typed(m, o['count'], o['states']) if o['zones'] else 0
        hp = {'neg': -1.0, 'ok': 40.0, 'over': 200.0}[o['hp']]
        body = m.obj({}) if o['body'] else 0
        this = m.obj({0x16c: B(o['inv']), 0xd0: z, 0xb8: F(hp), 0xb4: F(100.0), 0xc8: body,
                      0xc0: F(0.7 if o['cd'] == 'lo' else 3.0)})
        ret = zcount_ret(o['count'])
        if o['flood'] == 'pos':
            ret[ret_name('p:GetType', 'CZoneStateV')] = m.obj({0x18: F(2.0)})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p,f:0:2', ret_of=ret))


@case('100050b0')
def constrain():
    for o in product(depth=('zero', 'rand', 'big'), dot=('rand',)):
        m = Mem()
        f = {'zero': {0x10: F(0.0)}, 'rand': {}, 'big': {0x10: F(100.0)}}[o['depth']]
        this = m.obj(f)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p,p'))


@case('10003a40')
def colaction():
    for o in product(target=(0, 1), started=(0, 1), start_ok=(0, 1), body=(0, 1), state=(0, 2, 3),
                     sink=(0, 1), t30=(0, 1), nosink=(0, 1), brk=(0, 1), sub=(0, 1), nil=(0, 1), hp=('neg', 'pos'),
                     alloc=(0, 1)):
        if not o['target'] and (o['started'] or o['body'] or o['state'] or o['sink'] or o['brk'] or o['nil']):
            continue
        if o['started'] and not o['start_ok']:
            continue
        if not o['sink'] and (o['t30'] or o['nosink'] or o['sub']):
            continue
        if o['sink'] and not o['t30'] and (o['nosink'] or o['sub']):
            continue
        if o['state'] == 2 and (o['sink'] or o['hp'] == 'neg'):
            continue
        if (o['state'] != 0 or o['hp'] == 'pos' or not o['brk']) and (o['alloc'] == 0 and not o['sink']):
            continue
        m = Mem()
        parent = m.obj({}, vt=vt(m, OBJ_SLOTS))
        target = m.obj({0x2c: parent}, vt=vt(m, OBJ_SLOTS)) if o['target'] else 0
        body = m.obj({}, vt=vt(m, CTL_SLOTS, prefix='Rigid')) if o['body'] else 0
        thisvt = vt(m, CTL_SLOTS, {16: ('v:Sink', 0), 14: ('b:BeforeRender', 0xc)}, prefix='ThisV')
        this = m.obj({0x2c: target, 0x184: B(o['started']), 0xc8: body, 0x178: o['state'], 0x1b4: o['sink'],
                      0x1b8: F(29.5 if o['t30'] else 1.0), 0x185: B(o['brk']),
                      0xb8: F(-1.0 if o['hp'] == 'neg' else 5.0)}, vt=thisvt)
        ret = net(m)
        ret.update({'?Start@ColisionableObject@@QAE_NXZ': o['start_ok'], IMP_ISNIL: o['nil'],
                    ret_name('b:IsKindOf', 'Rigid'): o['nosink'], '?IsSubmerged@@YA_NPAUsObject@@I@Z': o['sub'],
                    'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': m.obj({}) if o['alloc'] else 0})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0.5:2', ret_of=ret))


def sample(gen, n, seed=6):
    import random
    lst = list(gen)
    if len(lst) <= n:
        return lst
    return random.Random(seed).sample(lst, n)


AMMO_SLOTS = {9: ('f:GetDamage', 0xc), 10: ('v:Randomize', 0), 11: ('i:Penetrates', 8)}


@case('10003d60')
def applydamage():
    combos = product(hit=(0, 1), n34=(0, 1), zone=(0, 1), mhit=('null', 'zones', 'nozones'), mesh=(0, 1),
                     shape=(0, 1, 2), inside=(0, 1), props=(0, 1), expl=('null', 'other', 'shooter'),
                     own=('null', 'm1', 'match', 'diff'), chance=('zero', 'lo', 'hi'), pen=(1, 2), net=(0, 1),
                     crew=('null', 'rnull', 'ok'), msg=(0, 1), nil=(0, 1), src=(0, 1))
    combos = [o for o in combos if o['hit'] or (not o['zone'] and o['mhit'] == 'null' and o['expl'] == 'null')]
    # one factor at a time around two full-path bases (every value of every factor; ~40 runs) instead of
    # a 260-sample (that took hours at 8 cases x 2 precisions x --fpx)
    dom = dict(hit=(0, 1), n34=(0, 1), zone=(0, 1), mhit=('null', 'zones', 'nozones'), mesh=(0, 1),
               shape=(0, 1, 2), inside=(0, 1), props=(0, 1), expl=('null', 'other', 'shooter'),
               own=('null', 'm1', 'match', 'diff'), chance=('zero', 'lo', 'hi'), pen=(1, 2), net=(0, 1),
               crew=('null', 'rnull', 'ok'), msg=(0, 1), nil=(0, 1), src=(0, 1))
    bases = [dict(hit=1, n34=1, zone=1, mhit='zones', mesh=1, shape=1, inside=1, props=1, expl='shooter',
                  own='match', chance='hi', pen=2, net=0, crew='ok', msg=1, nil=0, src=1),
             dict(hit=1, n34=0, zone=1, mhit='nozones', mesh=0, shape=2, inside=0, props=1, expl='other',
                  own='diff', chance='lo', pen=1, net=1, crew='rnull', msg=0, nil=1, src=0)]
    dom['inside'] = (0, 1, 'box')           # 'box': the sphere tests miss, the box tests hit
    dom['mhit'] = ('null', 'zones', 'nozones', 'target')     # 'target': the hit object is our own target
    # base 3: the zone search (no zone in the hit); base 4: the multiplayer path (net, a damage message)
    bases.append(dict(bases[0], zone=0))
    bases.append(dict(bases[0], net=1, n34=0))         # (m_n34 == 1 turns net off)
    vary = {1: ('zone', 'mhit', 'shape', 'expl', 'own', 'net', 'nil'),
            2: ('mhit', 'mesh', 'inside', 'props', 'expl'),
            3: ('mhit', 'expl', 'crew', 'msg', 'nil', 'src')}
    ofat = []
    for bi, b in enumerate(bases):
        ofat.append(dict(b))
        for k, vs in dom.items():
            for v in vs:
                if v != b[k] and (bi == 0 or k in vary[bi]):
                    ofat.append(dict(b, **{k: v}))
    ofat.append(dict(bases[2], inside='box', mhit='nozones'))     # (the controller's own zones searched)
    ofat.append(dict(bases[3], mhit='target', msg=1, nil=0))
    # net with no shooter dereferences the null shooter on both sides (expl->m_pCrew, expl->GetNetID: the
    # game always passes one with net): not generated
    ofat = [o for o in ofat if not (o['net'] and o['expl'] == 'null' and not o['n34'])]
    chosen = sample(combos, 260) if os.environ.get('P6_APPLY_SAMPLE') == '1' else ofat
    for o in chosen + [dict(hit=0, n34=0, zone=0, mhit='null', mesh=0, shape=0, inside=0, props=0,
                                         expl='null', own='null', chance='zero', pen=1, net=0, crew='null', msg=0,
                                         nil=0, src=0)]:
        m = Mem()
        props, types = props_data(m)
        z = zones_typed(m, 3)
        m.put(z, {0x2c: m.obj({}) if o['mesh'] else 0})
        arr = m.alloc(0x10)
        for i in range(3):          # the shapes' m_nShape
            pass
        target = m.obj({0x0c: 11, 0x10: 22, 0x20: m.obj({})})
        zt = m.obj({0x2c: 5, 0x24: F({'zero': 0.0, 'lo': 0.2, 'hi': 0.9}[o['chance']])})
        zvt = m.vtable({0: ('p:GetType', 0), 3: ('f:SetDamage', 0x10)}, prefix='CZoneStateV')
        zshape = m.obj({8: 1, 4: o['shape']})
        hzone = m.obj({0x10: zshape}, vt=zvt) if o['zone'] else 0
        mhit = {'null': 0, 'zones': m.obj({0x20: m.obj({})}), 'nozones': m.obj({0x20: m.obj({})}),
                'target': target}[o['mhit']]
        hit = m.obj({0x50: hzone, 0x40: mhit, 0x3c: target, 0x44: m.obj({}) if o['src'] else 0}) if o['hit'] else 0
        ownv = {'null': 0, 'm1': m.obj({0: 0xffffffff}), 'match': m.obj({0: 5, 4: 11, 8: 22}),
                'diff': m.obj({0: 5, 4: 11, 8: 23})}[o['own']]
        crewvt = m.vtable({3: ('p:CrewMessage', 0xc)}, prefix='Crew')
        crew = {'null': 0, 'rnull': m.obj({}, vt=crewvt), 'ok': m.obj({}, vt=crewvt)}[o['crew']]
        explvt = vt(m, CTL_SLOTS, {25: ('h:GetNetID', 0) if False else ('i:GetNetID', 0),
                                   26: ('v:OnHitTarget', 4)}, prefix='Shooter')
        expl = 0 if o['expl'] == 'null' else m.obj({0xa0: ownv, 0x84: crew}, vt=explvt)
        ammo = m.obj({0x34: 1 if o['n34'] else 0}, vt=m.vtable(AMMO_SLOTS, prefix='sAmmoDamageInfo'))
        dmsg = m.obj({}) if o['msg'] else 0
        # m_pListeners: CHitListeners (its vector at +4: first +8, last +0xc) holding one IExplosive
        lis = m.obj({}, vt=m.vtable({1: ('b:OnHit', 4)}, prefix='IExplosive'))
        larr = m.alloc(0x10)
        m.put(larr, {0: lis})
        this = m.obj({0x2c: target, 0xcc: props if o['props'] else 0, 0xd0: z, 0x198: dmsg,
                      0x180: m.obj({8: larr, 0xc: larr + 4, 0x10: larr + 4})})
        ret = net(m)
        ret.update(zcount_ret(3))
        rr = m.obj({0: m.obj({0x3c: H(7)})})
        ret.update({FINDBYID: z if o['mhit'] == 'zones' else 0, IMP_ISNIL: o['nil'],
                    ret_name('b:IsKindOf', 'Shooter'): 1 if o['expl'] == 'shooter' else 0,
                    ret_name('i:Penetrates', 'sAmmoDamageInfo'): o['pen'],
                    ret_name('p:CrewMessage', 'Crew'): rr if o['crew'] == 'ok' else 0,
                    ret_name('p:GetType', 'CZoneStateV'): zt,
                    '?Contains@CSphereZone@@QAE_NPAM@Z': int(o['inside'] == 1),
                    '?PointInBox@@YA_NPAM0@Z': int(o['inside'] != 0)})
        # Contains / PointInBox are same-TU callees whose register use cl knows (it keeps the zones pointer
        # in edx across Contains): code bodies that return `inside` and touch only eax, not stubs
        sph = '%02x' % (o['inside'] == 1)
        box = '%02x' % (o['inside'] != 0)
        code = {'?Contains@CSphereZone@@QAE_NPAM@Z': '33C0B0' + sph + 'C20400', '?PointInBox@@YA_NPAM0@Z': '33C0B0' + box + 'C3'}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,k:%d,k:%d' % (ammo, expl, hit, o['net']),
                              ret_of=ret, code=code, follow=['??0sAmmoDamageInfo@@QAE@AAV0@@Z']))


@case('100041e0')
def colhandle():
    o_hit, n_hit = h6.operand_at('100041e0', 0x11b, 0x121)     # push &s_NetHit (FindNearest arg 0)
    nm = [('s_NetHit+%02x' % k, o_hit + k, n_hit + k) for k in range(0, 0x60, 4)]     # every field
    for o in product(started=(0, 1), started2=(0, 1), sender=(0, 1), typ=(0x4D, 0x4E, 0x4F, 0x50, 0x51),
                     flags=(0, 2), near=(0, 1), src=(0, 1)):
        if o['started'] and o['started2']:
            continue
        if not (o['started'] or o['started2']) and (o['sender'] == 0 or o['typ'] != 0x4D or o['flags'] or
                                                     o['near'] or o['src']):
            continue
        if o['typ'] != 0x50 and (o['flags'] or o['near'] or o['src']):
            continue
        if o['flags'] and o['near']:
            continue
        m = Mem()
        parent = m.obj({}, vt=vt(m, OBJ_SLOTS))
        target = m.obj({0x2c: parent}, vt=vt(m, OBJ_SLOTS))
        body = m.obj({}, vt=m.vtable({19: ('p:FindShooter', 4)}, prefix='Rigid'))
        thisvt = vt(m, CTL_SLOTS, {16: ('v:Sink', 0)}, prefix='ThisV')
        this = m.obj({0x2c: target, 0x184: B(o['started']), 0xc8: body, 0xd0: m.obj({})}, vt=thisvt, size=0x300)
        sender = m.obj({0x28: 0x1234, 0x2c: 0x5678, 0x30: 0x9abc, 0x34: o['flags']},
                       vt=m.vtable({1: ('i:GetObjectType', 0)}, prefix='Msg')) if o['sender'] else 0
        ret = {ret_name('i:GetObjectType', 'Msg'): o['typ'],
               '?FindNearest@CZonesCtrl@@QAEPAV1@PAMM0PAHIPAUsObject@@@Z': m.obj({0x38: m.obj({})}) if o['near'] else 0,
               ret_name('p:FindShooter', 'Rigid'): m.obj({0x2c: m.obj({})}) if o['src'] else 0}
        if o['started2']:
            # Action(0) (a virtual call, stubbed) does not start it: m_bStarted stays as given
            pass
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % (this + 0x48), args='k:%d' % sender, names=nm, ret_of=ret,
                              follow=['?TransformPoint@@YAXPAM00@Z']))


@case('10004ac0')
def colctor():
    for o in product(list_=(0, 1), owner=(0, 1), chain=(0, 1, 2), found=(-1, 0, 1), created=(0, 1)):
        if not o['owner'] and (o['chain'] or o['found'] != -1 or o['created']):
            continue
        if o['found'] >= o['chain'] or (o['found'] >= 0 and o['created']):
            continue
        m = Mem()
        nodes, nxt = [], 0
        for k in reversed(range(o['chain'])):
            n = m.obj({4: nxt}, vt=m.vtable({2: ('b:IsKindOf%d' % k, 4)}, prefix='Sub'))
            nxt = n
            nodes.insert(0, n)
        owner = m.obj({0x20: nxt}) if o['owner'] else 0
        ret = {IMP_CREATE: m.obj({}), 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': m.obj({}),
               IMP_RCREATE: m.obj({}) if o['created'] else 0}
        for k in range(o['chain']):
            ret[ret_name('b:IsKindOf%d' % k, 'Sub')] = 1 if k == o['found'] else 0
        this = m.obj({}, size=0x300)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='%s,k:%d' % ('p' if o['list_'] else 'z', owner),
                              ret_of=ret))


@case('10004d60')
def colcopy():
    for i in range(2):
        m = Mem()
        ret = {IMP_CREATE: m.obj({}), 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': m.obj({})}
        this = m.obj({}, size=0x300)
        yield ('seed %d' % (i + 1), dict(mem=m, ecx='k:%d' % this, args='p', ret_of=ret, seed=i + 1))


# --------------------------------------------------------------------------- DamageEffects
ZSTATE_SLOTS = {0: ('p:GetType', 0), 1: ('f:GetFlood', 0), 2: ('f:GetTimeToSink', 0), 3: ('f:SetDamage', 0x10)}
SHAPE_SLOTS = {2: ('v:SetCenter', 4), 7: ('p:GetCenter', 0), 8: ('f:GetHalfSize', 4), 9: ('v:GetSize', 4),
               10: ('f:Distance2', 8)}
ZPROPS_NAME = '?g_pZonesProps@@3PAVCZonesProps@@A'


def zprops(m, ntypes=3, tf=None):
    types = m.alloc(0x44 * ntypes)
    for i in range(ntypes):
        m.put(types + 0x44 * i, dict(tf or {}))
    cargo = m.alloc(0x18 * 4)
    for i in range(4):
        m.put(cargo + 0x18 * i, {0x10: m.obj({}), 0x14: F(1.0 + i)})
    return m.obj({0x30: types, 0x38: cargo, 0x40: F(50.0)}), types


def dstates(m, count, shapes=None, extra=None):
    zvt = m.vtable(ZSTATE_SLOTS, prefix='CZoneStateV')
    shvt = m.vtable(SHAPE_SLOTS, prefix='CZoneShape')
    arr = m.alloc(0x68 * max(count, 1) + 0x10)
    for i in range(count):
        sf = {8: i % 3, 4: (shapes or [0, 1, 2])[i % 3]}
        shape = m.obj(sf, vt=shvt)
        f = {0: zvt, 0x10: shape}
        f.update((extra or {}).get(i, {}))
        m.put(arr + 0x68 * i, f)
    return arr


def dzones(m, count, **kw):
    arr = dstates(m, count, **kw)
    return m.obj({0x38: arr, 0x2c: m.obj({0x14: m.obj({}), 0x18: count}), 0x34: 1},
                 vt=m.vtable({11: ('i:GetZoneCount', 0)}, prefix='CZonesCtrl')), arr


@case('10005220')
def damagelinked():
    for o in product(col=(0, 1), par=(0, 1)):
        m = Mem()
        zz = m.obj({}, vt=m.vtable(ZSTATE_SLOTS, prefix='CZoneStateV'))
        zone = m.obj({4: zz if o['par'] else m.obj({})}, vt=m.vtable(ZSTATE_SLOTS, prefix='CZoneStateV'))
        ctx = m.obj({0: m.obj({}), 4: m.obj({}) if o['col'] else 0, 8: zz})
        yield ('%s' % o, dict(mem=m, args='p,k:%d,k:%d' % (zone, ctx)))


@case('10005bd0')
def demessage():
    for msg in (0xF2127783, 0x1234):
        for o in product(reg=(0, 1), state=(0, 1), nil=(0, 1)):
            if msg != 0xF2127783 and (o['reg'] or o['state'] or o['nil']):
                continue
            m = Mem()
            netb = m.obj({0: B(0), 1: B(o['reg'])})
            this = m.obj({0xac: o['state']}, size=0x100)
            ret = net(m)
            ret[IMP_ISNIL] = o['nil']
            yield ('msg %#x %s' % (msg, o), dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,p' % (msg, netb),
                                                 ret_of=ret))


@case('10005c70')
def degetinterface():
    for iid in (0xDC4D7B64, 0xEF92D140, 0x47):
        for role in (0, 1):
            for null in (0, 1):
                ecx = 'k:0x40' if null else 'k:%d' % 0x60000040
                yield ('iid %#x role %d null %d' % (iid, role, null), dict(args='k:%d,k:%d' % (iid, role), ecx=ecx))


@case('10005e60')
def onreceive():
    for o in product(owner=(0, 1), running=(0, 1), zones=(0, 1), count=(0, 2, 4), nst=(0, 2, 5)):
        if not o['owner'] and (o['running'] or o['zones'] or o['count'] or o['nst']):
            continue
        if not o['zones'] and (o['count'] or o['nst']):
            continue
        m = Mem()
        z, arr = dzones(m, o['count'])
        de = m.obj({0x3c: B(o['running']), 0x94: z if o['zones'] else 0}, vt=vt(m, CTL_SLOTS, prefix='DE'))
        states = m.obj({})
        msg = m.obj({0x28: de if o['owner'] else 0, 0x2c: states, 0x30: B(o['nst'])})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % (msg + 4), args='p', ret_of=zcount_ret(o['count'])))


@case('10005ff0')
def dector():
    nm = names_of('10005ff0', ['s_pColObjectClass', 's_pHydroClass'])
    for o in product(col=(0, 1), hyd=(0, 1)):
        m = Mem()
        this = m.obj({}, size=0x100)
        sets = [('s_pColObjectClass', 0, 0x1111 if o['col'] else 0, 4), ('s_pHydroClass', 0, 0x2222 if o['hyd'] else 0, 4)]
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p,p,p', names=nm, sets=sets,
                              ret_of={IMP_GETRC: 0x3333}))


@case('10006170')
def decopy():
    for i in range(2):
        m = Mem()
        this = m.obj({}, size=0x100)
        yield ('seed %d' % (i + 1), dict(mem=m, ecx='k:%d' % this, args='p', seed=i + 1))


IMP_APGET = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'


@case('10006260')
def dedtor():
    for o in product(levels=(0, 1), zones=(0, 1), count=(0, 2), eff=(0, 1), ctl=(0, 1), states=(0, 1),
                     static=(0, 1), flags=(0, 0x84)):
        if not o['zones'] and (o['count'] or o['eff'] or o['ctl']):
            continue
        if not o['eff'] and o['ctl']:
            continue
        m = Mem()
        z, arr = dzones(m, o['count'])
        ctl = m.obj({}, vt=m.vtable({14: ('p:Start', 0x18)}, prefix='EffCtl'))
        e = m.obj({0x24: m.obj({})})
        this = m.obj({0xa8: m.obj({}) if o['levels'] else 0, 0x94: z if o['zones'] else 0,
                      0x6c: m.obj({}) if o['states'] else 0, 0x48: B(o['static']), 0x60: o['flags']}, size=0x100)
        ret = net(m)
        ret.update(zcount_ret(o['count']))
        ret.update({IMP_APGET: e if o['eff'] else 0, FINDBYID: ctl if o['ctl'] else 0})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret))


@case('10006480')
def starteffect():
    for o in product(lev=('neg', 'pos'), cur=(0, 1, 2), nfx=(0, 1, 3), found=(0, 1), pos=(0, 1), clone=(0, 1),
                     ctl=(0, 1)):
        if o['lev'] == 'neg' and (o['cur'] or o['nfx'] != 1 or o['found'] or o['pos'] or o['clone'] or o['ctl']):
            continue
        if not o['found'] and (o['pos'] or o['clone'] or o['ctl']):
            continue
        if not o['clone'] and o['ctl']:
            continue
        if o['nfx'] == 0 and (o['found'] or o['cur']):
            continue
        m = Mem()
        eff = m.obj({})
        n = o['nfx']
        lst = m.alloc(0xc * max(n, 1))
        for i in range(n):
            # levels: 0.2, 0.5, 0.8; the zone level 0.6 (found) or 0.1 (none <= it)
            m.put(lst + 0xc * i, {0: F([0.2, 0.5, 0.8][i] if n == 3 else 0.3), 8: eff if i == 1 or n == 1 else m.obj({})})
        vec = m.obj({4: lst, 8: lst + 0xc * n, 0xc: lst + 0xc * n})
        typ = m.obj({0x38: vec})
        shape = m.obj({}, vt=m.vtable(SHAPE_SLOTS, prefix='CZoneShape'))
        zone = m.obj({0x14: F(-0.5 if o['lev'] == 'neg' else (0.6 if o['found'] else 0.1)), 0x10: shape},
                     vt=m.vtable(ZSTATE_SLOTS, prefix='CZoneStateV'))
        cur = {0: 0, 1: m.obj({0x0c: eff}), 2: m.obj({0x0c: 0x1234})}[o['cur']]
        clone = m.obj({0x24: m.obj({})}) if o['clone'] else 0
        ctl = m.obj({}, vt=m.vtable({14: ('p:Start', 0x18)}, prefix='EffCtl')) if o['ctl'] else 0
        this = m.obj({0x2c: m.obj({}), 0x94: m.obj({})}, size=0x100)
        ret = {IMP_APGET: cur, ret_name('p:GetType', 'CZoneStateV'): typ,
               'imp:utils.dll!?CloneObject@utl@@YAPAUsObject@@PAU2@0PAY02M@Z': clone, FINDBYID: ctl}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,%s' % (zone, 'p' if o['pos'] else 'z'),
                              ret_of=ret))


@case('100066c0')
def dehandle():
    for o in product(sender=(0, 1), run=(0, 1), started=(0, 1), typ=(0x4B, 0x4C, 0x52, 0x53, 0x50),
                     sink=(0, 1), name=(0, 1), remains=(0, 1), idx=(0, 5)):
        if not o['sender'] and (o['run'] or o['started'] or o['typ'] != 0x4B or o['sink'] or o['remains'] or o['idx']):
            continue
        if o['typ'] != 0x4B and (o['sink'] or (o['name'] and o['typ'] != 0x52)):
            continue
        if o['typ'] != 0x4C and o['remains']:
            continue
        if o['typ'] != 0x52 and o['idx']:
            continue
        m = Mem()
        z, arr = dzones(m, 3)
        target = m.obj({0x1c: m.obj({0: ('raw', b'obj\0')}) if o['name'] else 0})
        thisvt = vt(m, CTL_SLOTS, prefix='DEV')
        base = m.obj({0x2c: target, 0x3c: B(o['run']), 0x78: B(o['started']), 0x94: z,
                      0x98: m.obj({}) if o['remains'] else 0}, vt=thisvt, size=0x100)
        sender = m.obj({0x28: o['idx'] if o['typ'] == 0x52 else 0x777, 0x2c: F(1.0), 0x30: F(2.0), 0x34: F(3.0)},
                       vt=m.vtable({1: ('i:GetObjectType', 0)}, prefix='Msg')) if o['sender'] else 0
        ret = zcount_ret(3)
        ret.update({ret_name('i:GetObjectType', 'Msg'): o['typ'], '?Sink@DamageEffects@@QAE_NPAMPAUCZonesCtrlV@@@Z':
                    o['sink']})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % (base + 0x40), args='k:%d' % sender, ret_of=ret))


@case('10007090')
def zsctor():
    yield ('plain', dict(ecx='k:%d' % 0x60000000))


@case('10007120')
def setdamage():
    for o in product(delay=(0, 1), below=(0, 1), lev=('lo', 'full'), timers=(0, 1)):
        m = Mem()
        f = {0x14: F(1.0 if o['lev'] == 'full' else 0.3)}
        if not o['timers']:
            f.update({0x58: F(0.0), 0x60: F(0.0)})
        this = m.obj(f)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this,
                              args='%s,k:%d,i:0:5,%s' % ('f:-2:2', o['below'], 'f:0.1:5' if o['delay'] else 'k:0')))


@case('10007610')
def zsupdate():
    for o in product(delta=(0, 1), wdelta=(0, 1), lev=('lo', 'full'), shape=(0, 1), flot=('pos', 'neg'),
                     t=('neg', 'pos')):
        m = Mem()
        zp, types = zprops(m, 3, {0x08: F(1.0 if o['flot'] == 'pos' else -1.0), 0x14: F(0.1)})
        shape = m.obj({4: o['shape'], 8: 1}, vt=m.vtable(SHAPE_SLOTS, prefix='CZoneShape'))
        f = {0x10: shape, 0x14: F(1.0 if o['lev'] == 'full' else 0.3), 0x20: F(0.5)}
        f[0x5c] = F(0.2) if o['delta'] else F(0.0)
        f[0x54] = F(0.2) if o['wdelta'] else F(0.0)
        f[0x60] = F(-1.0 if o['t'] == 'neg' else 5.0)
        f[0x58] = F(-1.0 if o['t'] == 'neg' else 5.0)
        this = m.obj(f)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1,p', sets=[(ZPROPS_NAME, 0, zp, 4)]))


@case('10007970')
def zsdtor():
    for o in product(linkobj=(0, 1), parent=(0, 1), links=(0, 1, 3), lpar=(0, 1)):
        if not o['links'] and o['lpar']:
            continue
        m = Mem()
        lk = m.alloc(0x10)
        ls = []
        for i in range(o['links']):
            ps = m.obj({0x0c: 2, 0x08: m.obj({})})
            z = m.obj({4: ps if (o['lpar'] and i != 1) else 0}) if i != 2 else 0
            ls.append(z)
            m.put(lk + 4 * i, {0: z})
        lo = m.obj({}, vt=m.vtable({0: ('p:Dtor', 4)}, prefix='AP'))
        this = m.obj({0x50: lo if o['linkobj'] else 0, 4: m.obj({0x0c: 1, 0x08: m.obj({})}) if o['parent'] else 0,
                      8: lk if o['links'] else 0, 0x0c: o['links']})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, follow=['?Unlink@CZoneState@@QAEXPAU1@@Z']))


# --------------------------------------------------------------------------- Explossive, ObjectRemains, RestrictMovement
@case('10008290')
def explexplode():
    for o in product(owner=(0, 1), mgr=(0, 1), obj=(0, 1), hit=(0, 1), body=(0, 1), eff=(0, 1), water=(0, 1),
                     parent=(0, 1), so=(0, 1)):
        if not (o['owner'] and o['mgr'] and o['obj']) and (o['hit'] or o['body'] or o['eff'] or o['water'] or
                                                           o['parent'] or o['so']):
            continue
        if not o['hit'] and o['body']:
            continue
        if not o['parent'] and o['so']:
            continue
        m = Mem()
        body = m.obj({}, vt=m.vtable({29: ('v:ApplyImpulse', 8), 31: ('v:ApplyTorque', 0xc)}, prefix='Rigid'))
        hit = m.obj({0x58: body if o['body'] else 0})
        mgr = m.obj({}, vt=m.vtable({14: ('p:RayCollide', 0x10), 16: ('v:Explode', 0x10)}, prefix='ColMgr'))
        parent = m.obj({}, vt=vt(m, OBJ_SLOTS)) if o['parent'] else 0
        obj = m.obj({0x2c: parent}) if o['obj'] else 0
        this = m.obj({0x38: m.obj({}) if o['owner'] else 0, 0x44: m.obj({}) if o['eff'] else 0,
                      0x48: m.obj({}) if o['water'] else 0})
        so = m.obj({0x4c: m.obj({})}) if o['so'] else 0
        ret = {IMP_FINDCTL: mgr if o['mgr'] else 0, ret_name('p:RayCollide', 'ColMgr'): hit if o['hit'] else 0,
               '?FindController@@YAPAUsController@@IPAUsObject@@_N@Z': so}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % obj, ret_of=ret))


@case('10008880')
def remainsmsg():
    for o in product(msg=(0x6b1f3b60, 0x1234), p1=(0, 1), ready=(0, 1), found=(0, 1)):
        if o['msg'] != 0x6b1f3b60 and (o['p1'] or o['ready'] or o['found']):
            continue
        m = Mem()
        this = m.obj({0x90: B(o['ready']), 0x2c: m.obj({})})
        ret = {'imp:utils.dll!?FindSubObjectByName@utl@@YAPAUsObject@@PAU2@PAD@Z': m.obj({}) if o['found'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,%s,p' % (o['msg'], 'p' if o['p1'] else 'z'),
                              ret_of=ret))


ISM = ('8B442410' 'C7000000803F' 'C740040000803E' 'C74008000000BF' '8B442414' 'C7000000003E' 'B001' 'C3')
ISM0 = 'B000' 'C3'


@case('10008c40')
def rmpush():
    for o in product(hit=(0, 1)):
        m = Mem()
        parent = m.obj({})
        target = m.obj({0x2c: parent})
        this = m.obj({0x2c: target, 0x94: m.obj({0x28: m.obj({})})})
        model = this
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p', code={
            'imp:utils.dll!?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z': ISM if o['hit'] else ISM0}))


@case('10008fd0')
def rmcreate():
    for o in product(mem_=(0, 1)):
        m = Mem()
        ret = {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': m.obj({}, size=0x100) if o['mem_'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='p', args='p,p,p', ret_of=ret))


# --------------------------------------------------------------------------- StaticObject
FOLLOW_GRID = ['?BoxCorner@@YAXPAM00@Z', '?Locate@CCellGrid@@QAEXPAMPAH1@Z', '?GrowBox@@YAXPAM0@Z',
               '?GetCell@CCellGrid@@QAEFHH@Z']


def grid(m, w=4, h=4, runs=None, cell=4.0):
    """A CCellGrid over [-8, 8] x [-8, 8]: cells (short) and the 0-terminated face runs."""
    objs = [m.obj({0x28: m.obj({}), 0xaf: B(1)}) for _ in range(4)]
    runs = runs if runs is not None else {0: [0, 1], 5: [2], 10: [1, 3, 0]}
    faces = []
    cells = [0xffff] * (w * h)
    for c, lst in sorted(runs.items()):
        cells[c] = len(faces)
        faces.extend(objs[i] for i in lst)
        faces.append(0)
    faces.append(0)
    cp = m.alloc(2 * w * h)
    m.put(cp, {2 * i: H(v) for i, v in enumerate(cells)})
    fp = m.alloc(4 * len(faces))
    m.put(fp, {4 * i: v for i, v in enumerate(faces)})
    g = m.obj({0: F(-8.0), 4: F(-8.0), 8: F(-8.0), 0xc: F(8.0), 0x10: F(8.0), 0x14: F(8.0), 0x18: F(cell),
               0x1c: cp, 0x20: w, 0x24: h, 0x28: fp, 0x2c: len(faces)})
    return g, objs


@case('10013360')
def rayboxexit():
    for o in product(normal=(0, 1), dirs=('rand', 'zero', 'neg')):
        m = Mem()
        d = {'rand': {}, 'zero': {0: F(0.0), 4: F(1.0), 8: F(-1e-39)}, 'neg': {0: F(-1.0), 4: F(-0.5), 8: F(0.5)}}
        box = m.obj({0: F(-2.0), 4: F(-2.0), 8: F(-2.0), 0xc: F(2.0), 0x10: F(2.0), 0x14: F(2.0)})
        org = m.obj({0: F(0.5), 4: F(-0.5), 8: F(0.0)}) if o['dirs'] != 'rand' else m.obj({})
        dr = m.obj(d[o['dirs']])
        yield ('%s' % o, dict(mem=m, args='k:%d,k:%d,k:%d,f:0:10,%s' % (box, org, dr, 'p' if o['normal'] else 'z')))


@case('100135c0')
def getrange():
    for i in range(3):
        m = Mem()
        g, objs = grid(m, cell=(1.0, 4.0, 20.0)[i])
        yield ('cell %d' % i, dict(mem=m, ecx='k:%d' % g, args='p,p,p,p,p', follow=FOLLOW_GRID, seed=i + 1))


@case('10013880')
def removeobject():
    for o in product(obj=(0, 1, 2, 3, 4), geom=(0, 1), cell=(4.0, 20.0)):
        if o['obj'] == 0 and (o['geom'] or o['cell'] != 4.0):
            continue
        m = Mem()
        g, objs = grid(m, cell=o['cell'])
        obj = 0 if o['obj'] == 0 else objs[o['obj'] - 1]
        if obj and not o['geom']:
            m.put(obj, {0x28: 0})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % g, args='k:%d' % obj,
                              follow=FOLLOW_GRID + ['?GetRange@CCellGrid@@QAEXPAUsObject@@PAH111@Z']))


@case('100143a0')
def cellgridctor():
    for o in product(obj=(0, 1), kids=(0, 1, 3), geom=('all', 'some'), cell=(2.0, 6.0)):
        if not o['obj'] and (o['kids'] or o['geom'] != 'all' or o['cell'] != 2.0):
            continue
        m = Mem()
        nxt = 0
        for k in range(o['kids']):
            gm = m.obj({0x70: F(-1.0), 0x74: F(-1.0), 0x78: F(-1.0), 0x7c: F(1.0), 0x80: F(1.0), 0x84: F(1.0)})
            nxt = m.obj({0x34: nxt, 0x28: 0 if (o['geom'] == 'some' and k == 1) else gm})
        obj = m.obj({0x30: nxt}) if o['obj'] else 0
        buf = m.obj({}, size=0x4000)
        this = m.obj({})
        ret = {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': buf, '??_U@YAPAXI@Z': m.obj({}, size=0x2000)}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d' % (obj, struct_f(o['cell'])),
                              ret_of=ret, follow=FOLLOW_GRID + ['?GetRange@CCellGrid@@QAEXPAUsObject@@PAH111@Z'],
                              max_insns=3000000, code=bump_alloc(m)))


def bump_alloc(m):
    """EngAlloc / operator new[] as a bump allocator over a hand-made region (distinct blocks per call;
    the allocations are then not recorded as calls)."""
    import struct
    region = m.alloc(0x20000)
    cell = m.obj({0: region})
    c = struct.pack('<I', cell).hex()
    body = 'A1' + c + '8B4C2404' '83C10F' '83E1F0' '010D' + c + 'C3'
    return {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': body, '??_U@YAPAXI@Z': body}


def struct_le(v):
    import struct
    return struct.pack('<I', v).hex()


def struct_f(x):
    import struct
    return struct.unpack('<I', struct.pack('<f', x))[0]


ISBB = ('8B442410''C7000000003F' 'C7400400000000' 'C7400800008040' 'B001' 'C3')   # bp = (0.5, 0, 4)


@case('10013b00')
def scollide():
    nm = names_of('10013b00', ['s_pCandidates'])
    for o in product(target=(0, 1), grid_=(0, 1), bb=(0, 1), hit=(0, 1)):
        if not (o['target'] and o['grid_']) and (o['bb'] or o['hit']):
            continue
        m = Mem()
        g, objs = grid(m)
        this = m.obj({0x2c: m.obj({}) if o['target'] else 0, 0x4c: g if o['grid_'] else 0})
        code = {'imp:utils.dll!?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z': ISBB if o['bb'] else 'B000C3'}
        ret = {'?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z': m.obj({}) if o['hit'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p,p', names=nm, code=code, ret_of=ret,
                              follow=FOLLOW_GRID))


@case('10013cd0')
def scollide2():
    for o in product(target=(0, 1), grid_=(0, 1), inbox=(0, 1), hit=(0, 1)):
        if not (o['target'] and o['grid_']) and (o['inbox'] or o['hit']):
            continue
        m = Mem()
        g, objs = grid(m)
        this = m.obj({0x2c: m.obj({}) if o['target'] else 0, 0x4c: g if o['grid_'] else 0})
        ray = m.obj({0x20: F(30.0)})
        ret = {'?PointInBox@@YA_NPAM0@Z': o['inbox'], '?RayBoxExit@@YAMPAM00M0@Z': 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % ray, ret_of=ret, follow=FOLLOW_GRID))


@case('100148b0')
def saction():
    for o in product(flag=(0, 1), owner=(0, 1), kind=(0, 1), target=(0, 1), cat=(1000, 1001), geom=(0, 1),
                     alloc=(0, 1)):
        if o['flag'] and (o['owner'] or o['kind'] or o['target'] or o['geom'] or o['alloc'] or o['cat'] != 1000):
            continue
        if not (o['owner'] and o['kind']) and (o['target'] or o['geom'] or o['alloc'] or o['cat'] != 1000):
            continue
        if (not o['target'] or o['cat'] != 1001 or o['geom']) and o['alloc'] == 0:
            continue
        m = Mem()
        thisvt = vt(m, CTL_SLOTS, prefix='SO')
        rc = m.obj({0x12: H(o['cat'])})
        target = m.obj({0x28: m.obj({}) if o['geom'] else 0}) if o['target'] else 0
        owner = m.obj({}, vt=vt(m, OBJ_SLOTS, prefix='Owner')) if o['owner'] else 0
        this = m.obj({0x44: B(o['flag']), 0x40: owner, 0x2c: target, 0x4c: m.obj({})}, vt=thisvt)
        ret = {ret_name('b:IsKindOf', 'Owner'): o['kind'], ret_name('p:GetRuntimeClass', 'SO'): rc,
               'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': m.obj({}) if o['alloc'] else 0}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1', ret_of=ret))


@case('10013f60')
def sbeforerender():
    pairs = h6.data_operands('10013f60')
    nm = [('sbr_%d' % i, o, n) for i, (o, n) in enumerate(pairs) if o != 0x100206dc]
    for o in product(grid_=(0, 1), inside=(0, 1), guard=(0, 1), runs=(0, 1)):
        if not o['grid_'] and (o['inside'] or o['guard'] or o['runs']):
            continue
        m = Mem()
        g, objs = grid(m, runs={0: [0, 1], 15: [2], 10: [1, 3]} if o['runs'] else {})
        for ob in objs:
            m.put(ob, {0x1c: m.obj({0: ('raw', b'part\0')})})
        this = m.obj({0x2c: m.obj({}), 0x4c: g if o['grid_'] else 0, 0x48: F(10.0 if o['inside'] else 400.0)})
        cam = m.obj({}, size=0x300)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,p,i:0:1' % cam, names=nm, follow=FOLLOW_GRID))


# --------------------------------------------------------------------------- TerrainCollider
def soh_code(hit):
    """SphereObjectHit that writes normal (0, 1, 0) and depth 0.25 and returns `hit` (cdecl)."""
    import struct
    return ('8B442414' 'C70000000000' 'C740040000803F' 'C7400800000000' '8B442418' 'C7000000803E' 'B8' +
            struct.pack('<I', hit).hex() + 'C3')


def tc_setup(m, o):
    g, objs = grid(m)
    sovt = m.vtable({17: ('p:Collide2', 4), 16: ('p:Collide', 8)}, prefix='StaticV')
    so = m.obj({0x2c: m.obj({}), 0x4c: g if o.get('grid', 1) else 0}, vt=sovt)
    snode = m.obj({4: 0, 0xc: so})
    co = m.obj({0x28: m.obj({0x58: F(50.0), 0x5c: F(50.0), 0x60: F(50.0)})})
    col = m.obj({0x2c: co, 0x154: F(-1.0), 0x158: F(-1.0), 0x15c: F(-1.0), 0x160: F(1.0), 0x164: F(1.0),
                 0x168: F(1.0)})
    cnode = m.obj({4: 0, 0xc: col})
    mgr = m.obj({}, vt=m.vtable({15: ('p:TerrainCollide', 0xc)}, prefix='ColMgr'))
    parent = m.obj({})
    target = m.obj({0x2c: parent})
    cvt = m.vtable({0: ('v:Constrain', 8), 1: ('v:Clear', 4), 2: ('v:Reset', 0)}, prefix='CMoveConstraint')
    this = m.obj({0x2c: target, 0x48: cvt, 0x5c: F(0.5), 0x68: mgr, 0x7c: o.get('mask', 0xffffffff)},
                 vt=vt(m, CTL_SLOTS, prefix='TC'))
    return this, snode, cnode, so, mgr


@case('10014bf0')
def tccollide():
    for o in product(stat=(0, 1), grid=(0, 1), bb=(0, 1), c2=(0, 1), soh=(0, 1), mask=(0, 1, 4, 5),
                     terr=(0, 1), cols=(0, 1)):
        if not o['stat'] and (o['grid'] != 1 or o['bb'] or o['c2'] or o['soh']):
            continue
        if not o['grid'] and (o['bb'] or o['soh']):
            continue
        if not (o['mask'] & 1) and o['terr']:
            continue
        if not (o['mask'] & 4) and o['cols']:
            continue
        m = Mem()
        this, snode, cnode, so, mgr = tc_setup(m, o)
        hitobj = m.obj({})
        sets = [('?g_StaticObjects@@3PAUsAutoList@@A', 0, snode if o['stat'] else 0, 4),
                ('?g_ColisionableObjects@@3PAUsAutoList@@A', 0, cnode if o['cols'] else 0, 4)]
        ret = {ret_name('p:Collide2', 'StaticV'): m.obj({}) if o['c2'] else 0,
               ret_name('p:TerrainCollide', 'ColMgr'): m.obj({0x18: F(0.0), 0x1c: F(1.0), 0x20: F(0.0),
                                                              0x3c: F(0.3)}) if o['terr'] else 0}
        code = {'imp:utils.dll!?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z': ISBB if o['bb'] else 'B000C3',
                # Constrain(from, to): to = from (the constraint itself is proven on its own, 0x100050b0)
                ret_name('v:Constrain', 'CMoveConstraint'): '8B442404' '8B542408' '8B08' '890A' '8B4804' '894A04'
                                                            '8B4808' '894A08' 'C20800'}
        if o['soh']:
            code['?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z'] = soh_code(hitobj)
        nb = h6.sides()[1].by_name
        nm = [(n, ova, nb[n]) for n, ova in (('?g_ColisionableObjects@@3PAUsAutoList@@A', 0x100202d4),
                                            ('?g_StaticObjects@@3PAUsAutoList@@A', 0x100206dc))]
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, sets=sets, ret_of=ret, code=code, follow=FOLLOW_GRID,
                              names=nm))


@case('100153a0')
def tcaction():
    for o in product(target=(0, 1), lflag=(0, 1), flag=(0, 1), owner=(0, 1), mgr=(0, 1), ref=(0, 1, 2),
                     coll=(0, 1), n60=(0, 1)):
        if not o['target'] and (o['lflag'] or o['flag'] or o['owner'] or o['mgr'] or o['ref'] or o['coll']):
            continue
        if o['flag'] and (o['owner'] or o['mgr']):
            continue
        if not o['flag'] and (o['coll'] or o['n60']):
            continue
        m = Mem()
        parent2 = m.obj({0x2c: 0}, vt=vt(m, OBJ_SLOTS, prefix='P2'))
        parent = m.obj({0x2c: parent2 if o['ref'] == 2 else 0}, vt=vt(m, OBJ_SLOTS, prefix='P1'))
        target = m.obj({0x2c: parent if o['ref'] else 0, 0x5b: B(o['lflag'])}) if o['target'] else 0
        n60 = m.obj({}, vt=vt(m, BASE_SLOTS, prefix='N60')) if o['n60'] else 0
        this = m.obj({0x2c: target, 0x44: B(o['flag']), 0x40: m.obj({}) if o['owner'] else 0,
                      0x6c: parent if (o['flag'] and o['ref']) else 0, 0x60: n60},
                     vt=vt(m, CTL_SLOTS, prefix='TC'))
        ret = {FINDBYID: m.obj({}) if o['mgr'] else 0, ret_name('b:IsKindOf', 'P1'): 1 if o['ref'] == 1 else 0,
               ret_name('b:IsKindOf', 'P2'): 1, '?Collide@CTerrainCollider@@QAE_NXZ': o['coll']}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1', ret_of=ret))


@case('10015560')
def tcmessage():
    for msg in (0xFACB8AF1, 0xCE48E005, 0x1651784D, 0x4A342CBD, 0x1234):
        for o in product(p2=(0, 1), ref=(0, 1)):
            if msg not in (0xFACB8AF1,) and o['p2']:
                continue
            if msg != 0xCE48E005 and o['ref']:
                continue
            m = Mem()
            this = m.obj({0x2c: m.obj({}), 0x6c: m.obj({}) if o['ref'] else 0}, vt=vt(m, CTL_SLOTS, prefix='TC'))
            yield ('msg %#x %s' % (msg, o), dict(mem=m, ecx='k:%d' % this,
                                                 args='k:%d,i:0:255,%s' % (msg, 'p' if o['p2'] or msg == 0x4A342CBD
                                                                           else 'z')))


@case('10014b00')
def tcctor():
    for o in product(owner=(0, 1)):
        m = Mem()
        this = m.obj({}, size=0x100)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='p,%s' % ('p' if o['owner'] else 'z')))


@case('10014b90')
def tccopy():
    for i in range(2):
        m = Mem()
        this = m.obj({}, size=0x100)
        yield ('seed %d' % i, dict(mem=m, ecx='k:%d' % this, args='p', seed=i + 1))


# --------------------------------------------------------------------------- SinkingEffects
@case('10012fc0')
def sinkaction():
    nb = h6.sides()[1].by_name
    nm = [('?g_DebrisList@@3PAUsAutoList@@A', 0x1002047c, nb['?g_DebrisList@@3PAUsAutoList@@A'])]
    for o in product(target=(0, 1), started=(0, 1), deb=(0, 1, 3), owner=(0, 1), kind=(0, 1), geom=(0, 1),
                     tilt=('cross', 'flat'), sector=(0, 1), done=('zero', 'big'), box=('sym', 'asym')):
        if not o['target'] and (o['started'] or o['deb'] != 1 or o['owner'] or o['kind'] or o['geom']):
            continue
        if o['started'] and (o['owner'] != 1 or o['kind'] != 1):
            continue
        if not (o['owner'] and o['kind'] and o['geom'] and o['deb']) and (o['tilt'] != 'cross' or o['sector'] or
                                                                           o['done'] != 'zero'):
            continue
        m = Mem()
        nodes, nxt = [], 0
        for k in range(o['deb']):
            nxt = m.obj({4: nxt, 0xc: m.obj({0x2c: m.obj({})})})
        x0, x1 = (-2.0, 2.0) if o['box'] == 'sym' else (-1.1, 2.3)     # asym: the mid-x is not a float
        geom = m.obj({0x70: F(x0), 0x74: F(-1.0), 0x78: F(-10.0), 0x7c: F(x1), 0x80: F(1.0), 0x84: F(10.0)})
        sec = m.obj({0x2c: 0}, vt=vt(m, OBJ_SLOTS, prefix='Sec'))
        tf = {0x78: F(0.0), 0x7c: F(0.5), 0x80: F(0.5), 0x90: F(0.0)} if o['tilt'] == 'cross' else \
            {0x78: F(0.0), 0x7c: F(1.0), 0x80: F(0.0), 0x90: F(5.0)}
        tf.update({0x28: geom if o['geom'] else 0, 0x2c: sec})
        target = m.obj(tf, vt=vt(m, OBJ_SLOTS, prefix='Tgt')) if o['target'] else 0
        owner = m.obj({}, vt=vt(m, OBJ_SLOTS, prefix='Own')) if o['owner'] else 0
        this = m.obj({0x2c: target, 0x4c: B(o['started']), 0x48: o['deb'] if o['started'] else 0, 0x50: owner,
                      0x40: F(0.0 if o['done'] == 'zero' else 100.0), 0x44: F(20.0)}, vt=vt(m, CTL_SLOTS, prefix='SE'))
        ret = {ret_name('b:IsKindOf', 'Own'): o['kind'], ret_name('b:IsKindOf', 'Tgt'): 0,
               ret_name('b:IsKindOf', 'Sec'): o['sector']}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1', names=nm,
                              sets=[('?g_DebrisList@@3PAUsAutoList@@A', 0, nxt, 4)], ret_of=ret))


# --------------------------------------------------------------------------- DamageEffects: Explode, Sink, Flood, Action
GETSIZE = '8B442404' 'C7000000803F' 'C7400400000040' 'C7400800004040' 'C20400'    # size = (1, 2, 3)


@case('100054b0')
def deexplode():
    pairs = h6.data_operands('100054b0')
    hit = h6.operand_at('100054b0', 0x2b2)          # push &s_ExplosionHit (the point) for mgr->Explode
    info = h6.operand_at('100054b0', 0x29e, 0x294)  # push &s_Info
    nm = [('s_InfoGuard', 0x10020478, pairs[0][1]), ('s_Info', info[0], info[1])]
    nm += [('s_ExplosionHit_%02x' % o, hit[0] + o, hit[1] + o) for o in range(0, 0x60, 4)]     # field by field
    nm += [('s_Info_%02x' % o, info[0] + o, info[1] + o) for o in range(0, 0x38, 4)]
    a1 = h6.operand_at('100054b0', 0x2e)
    a2 = h6.operand_at('100054b0', 0x33)
    nm += [('_$E8', a1[0], a1[1]), ('_atexit', a2[0], a2[1])]
    for o in product(guard=(0, 1), col=(0, 1), root=(0, 1), ct=(0, 1), mgr=(0, 1), eff=(0, 1), cargo=(0, 2)):
        if not (o['col'] and o['root'] and o['ct'] and o['mgr']) and (o['eff'] or o['cargo']):
            continue
        m = Mem()
        zp, types = zprops(m)
        if not o['eff']:
            cargo = m.alloc(0x18 * 4)
            for i in range(4):
                m.put(cargo + 0x18 * i, {0x10: 0, 0x14: F(2.0)})
            m.put(zp, {0x38: cargo})
        mgr = m.obj({}, vt=m.vtable({16: ('v:Explode', 0x10)}, prefix='ColMgr'))
        root = m.obj({0x818: mgr if o['mgr'] else 0}, size=0x900) if o['root'] else 0
        col = m.obj({0x2c: m.obj({}) if o['ct'] else 0}) if o['col'] else 0
        zone = m.obj({8: 1}, vt=m.vtable(SHAPE_SLOTS, prefix='CZoneShape'))
        cen = m.obj({0: F(1.5), 4: F(-2.25), 8: F(3.0)})
        this = m.obj({0x2c: m.obj({}), 0x90: root, 0x94: m.obj({0x34: 1})}, size=0x100)
        ret = {'?FindController@@YAPAUsController@@IPAUsObject@@_N@Z': col,
               '?GetCargo@CZoneType@@QAEHH@Z': o['cargo']}
        sets = [(ZPROPS_NAME, 0, zp, 4), ('s_InfoGuard', 0, o['guard'], 4)]
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % zone, names=nm, sets=sets, ret_of=ret,
                              code={ret_name('v:GetSize', 'CZoneShape'): GETSIZE,
                                    ret_name('p:GetCenter', 'CZoneShape'): 'B8' + struct_le(cen) + 'C3'}))


@case('10005780')
def desink():
    nm = names_of('10005780', ['s_pColObjectClass', 's_pHydroClass'])
    for o in product(all_=(0, 1), cls=(0, 1), sector=(0, 1, 2), hcat=(1000, 1001), hfound=(0, 1), geom=(0, 1),
                     dir_=(0, 1, 2), cfound=(0, 1), kids=(0, 2)):
        if not (o['all_'] and o['cls']) and (o['sector'] or o['hfound'] or o['geom'] or o['dir_'] or o['cfound']
                                             or o['kids'] or o['hcat'] != 1000):
            continue
        if not o['sector'] and (o['hfound'] or o['geom'] or o['dir_'] or o['cfound'] or o['kids'] or
                                o['hcat'] != 1000):
            continue
        if o['hfound'] and (o['geom'] or o['dir_']):
            continue
        m = Mem()
        clsvt = vt(m, CLS_SLOTS, prefix='Cls')
        hyd = m.obj({0x12: H(o['hcat'])}, vt=clsvt)
        colc = m.obj({0x12: H(1001 if o['hcat'] == 1000 else 1000)}, vt=clsvt)
        h = m.obj({}, size=0x300, vt=vt(m, CTL_SLOTS, {22: ('v:Settle', 0), 29: ('v:ApplyImpulse', 8)}, prefix='Hyd'))
        sec = m.obj({0x2c: 0}, vt=vt(m, OBJ_SLOTS, prefix='Sec'))
        mid = m.obj({0x2c: sec if o['sector'] == 2 else 0}, vt=vt(m, OBJ_SLOTS, prefix='Mid'))
        kids, nxt = [], 0
        for k in range(o['kids']):
            nxt = m.obj({0x34: nxt, 0x28: m.obj({}) if k else 0, 0xaf: B(1)})
        geom = m.obj({0x70: F(-1.0), 0x74: F(-1.0), 0x78: F(-1.0), 0x7c: F(1.0), 0x80: F(1.0), 0x84: F(1.0)})
        obj = m.obj({0x2c: mid if o['sector'] else 0, 0x28: geom if o['geom'] else 0, 0x30: nxt},
                    vt=vt(m, OBJ_SLOTS, prefix='Obj'))
        zones = m.obj({0x2c: m.obj({0x14: m.obj({}) if o['all_'] else 0})})
        this = m.obj({0x2c: obj, 0x90: m.obj({})}, size=0x100)
        dirp = {0: 'z', 1: 'k:%d' % m.obj({0: F(10.0), 4: F(10.0), 8: F(10.0)}),
                2: 'k:%d' % m.obj({0: F(9000.0), 4: F(9000.0), 8: F(9000.0)})}[o['dir_']]
        ret = {ret_name('b:IsKindOf', 'Mid'): 1 if o['sector'] == 1 else 0, ret_name('b:IsKindOf', 'Sec'): 1,
               FINDBYID: m.obj({}) if o['hfound'] else 0, ret_name('p:CreateInstance', 'Cls'): h}
        sets = [('s_pColObjectClass', 0, colc if o['cls'] else 0, 4), ('s_pHydroClass', 0, hyd, 4)]
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='%s,k:%d' % (dirp, zones), names=nm, sets=sets,
                              ret_of=ret))


@case('10006870')
def deflood():
    for o in product(count=(0, 1, 3), changed=(0, 1), full=(0, 1), cargo=(0, 1), master=(0, 1), nil=(0, 1),
                     links=(0, 1), timer=(0, 1), crit=(0, 1), remains=(0, 1), linkobj=(0, 1, 2)):
        if o['count'] == 0 and any(o[k] for k in o if k != 'count'):
            continue
        if not o['changed'] and (o['cargo'] or o['nil'] or o['links']):
            continue
        if not o['full'] and (o['cargo'] or o['links'] or o['crit'] or o['remains'] or o['linkobj']):
            continue
        if not o['master'] and (o['crit'] or o['remains'] or o['linkobj'] or o['nil']):
            continue
        m = Mem()
        zp, types = zprops(m, 3, {0x28: B(o['crit'])})
        lo = m.obj({}, vt=m.vtable({}, prefix='AP'))
        extra = {i: {0x14: F(1.0 if o['full'] else 0.4), 0x0c: 2 if o['links'] else 0,
                     0x50: lo if o['linkobj'] else 0} for i in range(3)}
        z, arr = dzones(m, o['count'], extra=extra)
        lev = m.obj({0: F(0.4 if not o['changed'] else 0.1), 4: F(0.4 if not o['changed'] else 0.1),
                     8: F(0.4 if not o['changed'] else 0.1)})
        if not o['changed'] and o['full']:
            m.put(lev, {0: F(1.0), 4: F(1.0), 8: F(1.0)})
        sib = m.obj({})
        target = m.obj({0x34: sib}, vt=vt(m, OBJ_SLOTS))
        this = m.obj({0x2c: target, 0x94: z, 0xa8: lev, 0x8c: B(o['master']), 0xb4: F(-1.0 if o['timer'] else 3.0),
                      0x6c: m.obj({}), 0x98: m.obj({}) if o['remains'] else 0, 0xac: 0}, size=0x100)
        lp = {0: 0, 1: m.obj({0x2c: m.obj({})}), 2: sib}[o['linkobj']]
        ret = zcount_ret(o['count'])
        ret.update({'?GetCargo@CZoneType@@QAEHH@Z': o['cargo'], IMP_ISNIL: o['nil'], IMP_CREATE: m.obj({}),
                    IMP_APGET: lp})
        ret.update(net(m))
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1', ret_of=ret, sets=[(ZPROPS_NAME, 0, zp, 4)]))


@case('10006b30')
def deaction():
    nm = [('g_DamagePointer', 0x10020398, h6.sides()[1].by_name['?g_DamagePointer@@3UsAutoPointer@@A'])]
    a = h6.data_operands('10006b30')
    for o in product(started=(0, 1), target=(0, 1), geom=(0, 1), zones=(0, 1), zp=(0, 1), n=(0, 2), root=(0, 1),
                     dp=(0, 1), kind=(0, 1), master=(0, 1), state=(0, 1, 2, 3), sd=('zero', 'neg', 'pos'),
                     fade=('neg', 'lo', 'hi'), flood=(0, 1), sink=(0, 1), nil=(0, 1), timer=(0, 1)):
        if o['started'] and (not o['target'] or o['geom'] or o['zones'] != 1 or o['zp'] != 1 or o['n'] or
                             o['root'] != 1 or o['kind']):
            continue
        if not o['started'] and (o['state'] or o['sd'] != 'zero' or o['fade'] != 'neg' or o['flood'] or
                                 o['sink'] or o['nil'] or o['timer']):
            continue
        if o['state'] != 2 and o['sd'] != 'zero':
            continue
        if o['state'] != 3 and o['fade'] != 'neg':
            continue
        if o['state'] != 0 and (o['flood'] or o['sink'] or o['nil']):
            continue
        if not o['flood'] and o['sink']:
            continue
        m = Mem()
        zz, arr = dzones(m, 2)
        m.put(zz, {0x2c: m.obj({0x14: m.alloc(0x2c * 2), 0x18: 2})})
        for i in range(2):
            pass
        root = m.obj({0x2c: 0, 0xb4: m.obj({0x30: m.obj({})})}, vt=vt(m, OBJ_SLOTS, prefix='Root'))
        parent = m.obj({}, vt=vt(m, OBJ_SLOTS, prefix='Par'))
        target = m.obj({0x28: m.obj({}) if o['geom'] else 0, 0x2c: parent, 0x20: m.obj({})},
                       vt=vt(m, OBJ_SLOTS, prefix='Tgt')) if o['target'] else 0
        sdv = {'zero': 0.0, 'neg': -1.0, 'pos': 2.0}[o['sd']]
        fd = {'neg': -1.0, 'lo': 3.0, 'hi': 15.0}[o['fade']]
        this = m.obj({0x2c: target, 0x78: B(o['started']), 0x94: zz if o['started'] else 0,
                      0x90: root if o['root'] else 0, 0x8c: B(o['master']), 0xac: o['state'], 0x7c: F(sdv),
                      0x84: F(fd), 0xb4: F(-1.0 if o['timer'] else 3.0), 0x80: F(0.1)},
                     vt=vt(m, CTL_SLOTS, prefix='DE'), size=0x100)
        dp = m.obj({}) if o['dp'] else 0
        ret = zcount_ret(o['n'] if not o['started'] else 2)
        ret.update({FINDBYID: zz if o['zones'] else 0, IMP_APGET: dp, ret_name('b:IsKindOf', 'Root'): o['kind'],
                    '?Flood@DamageEffects@@QAEHM@Z': o['flood'], '?Sink@DamageEffects@@QAE_NPAMPAUCZonesCtrlV@@@Z':
                    o['sink'], IMP_ISNIL: o['nil'], IMP_CREATE: m.obj({}), '??_U@YAPAXI@Z': m.obj({})})
        ret.update(net(m))
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:0:1', names=nm, ret_of=ret,
                              sets=[(ZPROPS_NAME, 0, m.obj({}) if o['zp'] else 0, 4)]))


# --------------------------------------------------------------------------- runner
def main(argv):
    record = '--record' in argv
    argv = [a for a in argv if a != '--record']
    ncases, fpcws, cov, want, maxruns, save = 40, (0x037f, 0x027f, 0x007f), None, [], 160, None
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--save':
            save = argv[i + 1]; i += 2
        elif a == '--max-runs':
            maxruns = int(argv[i + 1]); i += 2
        elif a == '--cases':
            ncases = int(argv[i + 1]); i += 2
        elif a == '--fpcw':
            fpcws = (0x037f, 0x027f, 0x007f) if argv[i + 1] == 'both' else (int(argv[i + 1], 0),); i += 2
        elif a == '--cov':
            cov = argv[i + 1]; i += 2
        else:
            want.append(a); i += 1
    if cov:
        import shutil
        copy = os.path.splitext(cov)[0] + '.orig.act'
        shutil.copyfile(h6.ORIG, copy)
        h6.cov_start(cov, copy)
    funcs = list(CASES) if not want or want == ['all'] else want
    bad = 0
    for f in funcs:
        tot = {'equal': 0, 'close': 0, 'timeout': 0, 'fault': 0, 'different': 0, 'cases': 0, 'bytes': 0, 'calls': 0}
        last = None
        nruns = 0
        runs = list(CASES[f]())
        if len(runs) > maxruns:         # a deterministic stride subsample of a large product
            step = -(-len(runs) // maxruns)
            runs = runs[::step]
        for label, kw in runs:
            for cw in fpcws:
                kk = dict(kw)
                if PAIR.get(f):
                    if f not in _PAIRS:
                        _PAIRS[f] = h6.pair_all(f)
                    have = {n for n, o, w in kk.get('names', [])} | {o for n, o, w in kk.get('names', [])}
                    kk['names'] = list(kk.get('names', [])) + [p for p in _PAIRS[f] if p[1] not in have]
                have = {o for n, o, w in kk.get('names', [])}
                kk['names'] = list(kk.get('names', [])) + [p for p in h6.vtable_names() if p[1] not in have]
                if f not in _VTIN:
                    _VTIN[f] = h6.vtables_in(f)
                have = {o for n, o, w in kk['names']}
                kk['names'] += [p for p in _VTIN[f] if p[1] not in have]
                code = dict(CODE_ALWAYS)
                code.update(kk.pop('code', None) or {})
                res = h6.run(f, cases=kk.pop('cases', ncases), fpcw=cw, quiet=True, code=code, **kk)
                nruns += 1
                last = res
                for k in ('equal', 'close', 'timeout', 'fault', 'different'):
                    tot[k] += res[k]
                tot['cases'] += res['cases']
                tot['bytes'] += res.get('bytes_written', 0)
                tot['calls'] += res.get('calls_seen', 0)
                if not res['ok']:
                    bad += 1
                    print('  FAIL %s fpcw %#x %s: %s' % (f, cw, label, res['examples'][:1] or
                                                         '%d returned' % (res['equal'] + res['close'])))
        ok = tot['different'] == 0 and tot['equal'] + tot['close'] > 0
        print('%s %s: %d runs, %d cases: %d equal, %d close, %d timeout, %d fault, %d DIFFERENT (orig: %d bytes '
              'written, %d calls) -> %s' % (f, last and last['function'], nruns, tot['cases'], tot['equal'],
                                            tot['close'], tot['timeout'], tot['fault'], tot['different'],
                                            tot['bytes'], tot['calls'], 'PASS' if ok else 'FAIL'))
        sys.stdout.flush()
        if save:
            import json
            with open(save, 'a') as fh:
                fh.write(json.dumps({'original': f, 'function': last and last['function'], 'runs': nruns // len(fpcws),
                                     'fpcw': [hex(c) for c in fpcws], 'ok': ok, 'fpx': os.environ.get('EMUCHECK_FPX') == '1',
                                     'new': h6.NEW, 'tot': tot}) + '\n')
        if record and ok:
            res = dict(last)
            res.update({'cases': tot['cases'], 'equal': tot['equal'], 'close': tot['close'],
                        'timeout': tot['timeout'], 'fault': tot['fault'], 'reads': True})
            h6.E.record('sh3collisions', res, 'P6 cases6.py: %d hand-made runs x 53/24-bit' % (nruns // len(fpcws)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
