r"""cases.py [--cases N] [--fpcw both|0x027f|0x007f] [--json OUT] [--new-root DIR] GROUP...: the N4 evidence runs
(docs/community-patches/N4.md) of the hooked functions of CameraBehavior.act, SH3Collisions.act, SH3Sound.act and
FileManager.dll, with the harness n4h.py.

GROUP names a run set: <image>.<function>.<state>, state one of
  off0  our build, the interface ABSENT (every plugin static zero, as without CP_GetInterface), against the
        Steam original;
  off1  our build, the interface PRESENT with every switch off (the statics as our initializers set them from
        an exe whose options are all off / its live flags zero), against the Steam original;
  on    our build, the feature ON, against GWX's patched plugin (E:\SH3\GWX\<dll>), GWX's fixed exe addresses
        mapped to the same values our side reads through the interface.
or a prefix of such names (`camerabehavior`, `sh3collisions.getdamage`, `all`).  Every run is made at the x87
precision of MSVCRT (0x027f) and at D3D's 24-bit mode (0x007f) unless --fpcw says otherwise.  Exit 1 if a run
fails.  NEW: E:\SH3\build\n4\new\<image>\<dll> (--new-root).
"""
import itertools
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import n4h  # noqa: E402
from n4h import Mem, F, B, S  # noqa: E402

STEAM = r'E:\SH3\vanilla\steam'
GWX = r'E:\SH3\GWX'
NEW_ROOT = r'E:\SH3\build\n4\new'
DLL = {'camerabehavior': 'CameraBehavior.act', 'sh3collisions': 'SH3Collisions.act', 'sh3sound': 'SH3Sound.act',
       'filemanager': 'FileManager.dll'}
LIVE = 0x0063e000           # GWX's .pdata block: CPLiveState is laid out like it
OPTS_COL = 0x0063c0b0       # CPPluginOptions placed so that collisionDamageFactor (+0x14) is GWX's 0x63c0c4
GROUPS = {}


def group(name):
    def deco(fn):
        GROUPS[name] = fn
        return fn
    return deco


def newva(image, sym):
    """our build's address of SYM (its link map)"""
    mp = os.path.join(NEW_ROOT, image, os.path.splitext(DLL[image])[0] + '.map')
    for line in open(mp, encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym:
            return int(p[2], 16)
    raise KeyError(sym)


def cave(image, orig_va):
    """--follow pair for a GWX cave (code outside the hooked function that the hook jumps into): the cave
    executes for real on GWX's side; our side gets CPFindInterface, which the hooked function never runs."""
    return '%x=%x' % (orig_va, newva(image, '?CPFindInterface@@YAPBUCPInterface@@XZ'))


def product(**kw):
    keys = list(kw)
    for vals in itertools.product(*(kw[k] for k in keys)):
        yield dict(zip(keys, vals))


# =========================================================================== CameraBehavior
CAM_VIB = '?g_cpCamVibration@@3PBHB'
CAM_FUNC = '?Action@CCameraEffects@@UAEXM@Z'


def cam_world(m, o):
    """CCameraEffects + game camera (IsKindOf slot 2, the sea at +0x2a8 with GetHeight slot 17) + target."""
    cam_vt = m.vtable({2: ('b:IsKindOf', 4)}, prefix='CGameCamera')
    sea_vt = m.vtable({17: ('f:GetHeight', 8)}, prefix='CBSea')
    cam = m.obj({0x2a8: sea_vt}, size=0xa00, vt=cam_vt)
    tgt = m.obj({0x68: B(o.get('upd', 0))})
    f = {0x40: cam, 0x44: B(o['flag']), 0x2c: tgt, 0x60: B(o['enabled'])}
    if o.get('depth') is not None:
        f[0x58] = F(o['depth'])
    if o.get('radius') is not None:
        f[0x50] = F(o['radius'])
    if o.get('time') is not None:
        f[0x54] = F(o['time'])
    this = m.obj(f)
    return this


def cam_runs(state):
    flags = (0, 1, 2) if state == 'on' else (0,)
    for o in product(flag=(0, 1), enabled=(0, 1), depth=(None, -5.0, -0.01, 0.0, 0.01, 5.0),
                     radius=(None, 0.03, 2.0), time=(None, 0.0), vib=flags):
        if o['flag'] == 0 and (o['depth'] is not None or o['radius'] is not None or o['vib'] or o['time'] is not None):
            continue
        m = Mem()
        this = cam_world(m, o)
        sets, skip = [], []
        if state in ('off1', 'on'):
            sets.append((CAM_VIB, 0, LIVE + 0x138, 4))
            m.put(LIVE, {0x138: o['vib']})
            if state == 'off1':
                skip.append((LIVE, LIVE + 0x2000))      # (the Steam original reads no live state)
        follow = [cave('camerabehavior', 0x1000bfd0)] if state == 'on' else []
        yield '%s' % o, dict(mem=m, ecx='k:%d' % this, args='f:-1:1', sets=sets, new_only=[CAM_VIB], skip=skip,
                             follow=follow)
    # without the game camera: IsKindOf false / no owner / no target
    for owner, kind in ((0, 0), (1, 0), (1, 1)):
        m = Mem()
        this = cam_world(m, {'flag': 0, 'enabled': 1})
        if not owner:
            m.put(this, {0x40: 0})
        yield 'owner %d kind %d' % (owner, kind), dict(mem=m, ecx='k:%d' % this, args='f:-1:1',
                                                         ret_of={'?IsKindOf@CGameCamera@@UAE_NXZ': kind},
                                                         new_only=[CAM_VIB])


for _st in ('off0', 'off1', 'on'):
    GROUPS['camerabehavior.action.' + _st] = (lambda st: lambda: ('camerabehavior', CAM_FUNC, st, cam_runs(st)))(_st)


# =========================================================================== SH3Collisions
GD = '?GetDamage@sAmmoDamageInfo@@UAEMMMH@Z'
HD = '?HitDamage@ColisionableObject@@QAEMPAUsRuntimeInstance@@0PAUSRayHit@@H@Z'
OC = '?OnCollision@SH3CollisionEffects@@UAE_NPAD@Z'
HB = '?CPCol_HullBegin@@YAXPAX00@Z'
COL_FACTOR = '?g_cpColFactor@@3PBMB'
COL_SCALED = '?g_cpColScaled@@3PAXA'
COL_NEW_ONLY = [COL_FACTOR, COL_SCALED]
G_PSIM = 0x00554a88
CHAIN = 0x61000000          # GWX's g_pSim chain objects (the same objects for our SH3CollisionEffects chain)
SOURCE = 0x62000000         # our SH3CollisionEffects (OnCollision's `this`, HitDamage's second argument)
RET_GWX_PATH = 0x004d741f   # SH3ColManager::Action's return into CGameSim::Action (GWX's first stack test)
RET_KERNEL_CHILD = 0x1000e8a0   # sObject::Action's child-call return (the second test: low 16 bits 0xe8a0)


def col_chain(m, player):
    """g_pSim -> +0xc4 loader -> +0x2240 World() -> +0x24 first controller -> +0x4c player's ColisionableObject,
    and our SH3CollisionEffects whose m_pObject (+0x1c, sAutoPointer: ref at +0x28) is the same CGameSim."""
    sim, loader, world, ctl = CHAIN, CHAIN + 0x1000, CHAIN + 0x4000, CHAIN + 0x5000
    m.put(G_PSIM, {0: sim})
    m.put(sim, {0xc4: loader})
    m.put(loader, {0x2240: world})
    m.put(world, {0x24: ctl})
    m.put(ctl, {0x4c: player})
    m.put(SOURCE, {0x1c + 0x28: SOURCE + 0x100, 0x100: sim})
    return SOURCE


def argspec(slots, n):
    """an --args list of n dwords: slots {index: spec}, the rest generated ('p')"""
    return ','.join(slots.get(i, 'p') for i in range(n))


def gd_runs(state):
    conds = ('all', 'ret', 'kern', 'player') if state == 'on' else ('none', 'other') if state == 'off1' else ('none',)
    for o in product(cond=conds, mode=(0, 1, 2), dist=('zero', 'pos'), factor=(8.0, 0.5)):
        if state != 'on' and o['factor'] != 8.0:
            continue
        m = Mem()
        this = m.obj({0x24: F(0.5), 0x28: F(2.0)})
        player = m.obj({})
        slots = {0: 'k:0' if o['dist'] == 'zero' else 'f:0.01:4', 1: 'f:-4:12', 2: 'k:%d' % o['mode']}
        sets, kw = [], {}
        if state in ('off1', 'on'):
            m.put(OPTS_COL, {0x14: F(o['factor'])})
            sets.append((COL_FACTOR, 0, OPTS_COL + 0x14, 4))
            if o['cond'] == 'all':
                sets.append((COL_SCALED, 0, this, 4))
            elif o['cond'] == 'other':
                sets.append((COL_SCALED, 0, m.obj({}), 4))
        if state == 'on':
            col_chain(m, player)
            slots[110] = 'k:%d' % (RET_GWX_PATH if o['cond'] != 'ret' else RET_GWX_PATH + 1)
            slots[105] = 'k:%d' % (RET_KERNEL_CHILD if o['cond'] != 'kern' else RET_KERNEL_CHILD + 4)
            kw = dict(nargs=112, regs={'edi': '%d' % (player if o['cond'] != 'player' else this)},
                      follow=[cave('sh3collisions', 0x10018050)],
                      skip=[(G_PSIM & ~0xfff, (G_PSIM & ~0xfff) + 0x1000), (CHAIN, CHAIN + 0x10000)])
        yield '%s' % o, dict(mem=m, ecx='k:%d' % this, args=argspec(slots, kw.get('nargs', 3)), sets=sets,
                             new_only=COL_NEW_ONLY, **kw)


for _st in ('off0', 'off1', 'on'):
    GROUPS['sh3collisions.getdamage.' + _st] = (lambda st: lambda: ('sh3collisions', GD, st, gd_runs(st)))(_st)


def zone_state(m):
    vt = m.vtable({0: ('p:GetType', 0), 1: ('f:GetFlood', 0), 2: ('f:GetTimeToSink', 0),
                   3: ('f:SetDamage', 0x10)}, prefix='CZoneStateV')
    return m.obj({}, vt=vt)


DISPATCH = 0x6e000000       # the ammo's GetDamage slot: each side jumps to its OWN GetDamage (by return address)


def dispatcher(m, ret_orig, orig_gd, new_gd):
    """x86 at DISPATCH: `cmp dword [esp], ret_orig; jne L; jmp orig_gd; L: jmp new_gd`.  Both sides execute the
    same bytes; the return address into HitDamage (the image's own) selects the image's own GetDamage."""
    d = DISPATCH
    code = (b'\x81\x3c\x24' + struct.pack('<I', ret_orig) + b'\x75\x05' +
            b'\xe9' + struct.pack('<i', orig_gd - (d + 0xe)) + b'\xe9' + struct.pack('<i', new_gd - (d + 0x13)))
    m.over[d] = code
    return d


def hd_runs(state):
    """HitDamage with the real GetDamage of each side (dispatcher) and CPCol_HullBegin / GWX's cave executed.
    on: type 3 from OnCollision (zones = our SH3CollisionEffects; GWX's two stack slots as on that path), the
    damaged object the player's or not, every hull branch; type 1 (zones = a CZonesCtrl, GWX's slots not on the
    collision path).  off1: the factor present, zones 0 (OnImpact) or type 1."""
    new = os.path.join(NEW_ROOT, 'sh3collisions', DLL['sh3collisions'])
    ngd, nhb = n4h.map_va(new, GD), n4h.map_va(new, HB)
    for o in product(type=(3, 1), player=(1, 0), self_hit=(1, 0), radius=('pos', 'zero'), sphere=(1, 0),
                     zone=(0, 1), factor=(8.0, 0.5)):
        if o['type'] == 1 and (o['player'] == 0 or o['factor'] != 8.0):
            continue
        if state == 'off1' and o['factor'] != 8.0:
            continue
        m = Mem()
        ammo_vt = m.alloc(0xc0)
        m.put(ammo_vt, {0x24: dispatcher(m, 0x100036b6, 0x10001460, ngd)})
        ammo = m.obj({0x24: F(0.1), 0x28: F(0.5) if o['radius'] == 'pos' else F(0.0)}, vt=ammo_vt)
        target = m.obj({})
        zone = zone_state(m) if o['zone'] else 0
        hit = m.obj({0x40: target if o['self_hit'] else m.obj({}), 0x50: zone})
        this = m.obj({0x16c: B(0), 0x2c: target, 0xc8: m.obj({})}, size=0x200)
        player = this if o['player'] else m.obj({})
        m.put(OPTS_COL, {0x14: F(o['factor'])})
        sets = [(COL_FACTOR, 0, OPTS_COL + 0x14, 4)]
        src = col_chain(m, player)
        on_path = o['type'] == 3 and state == 'on'
        zones = src if on_path else (0 if o['type'] == 3 else m.obj({}))
        slots = {0: 'k:%d' % ammo, 1: 'k:%d' % zones, 2: 'k:%d' % hit, 3: 'k:%d' % o['type'],
                 96: 'k:%d' % (RET_GWX_PATH if on_path else RET_GWX_PATH + 1), 91: 'k:%d' % RET_KERNEL_CHILD}
        ret_of = {'?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z': 0x1234 if o['sphere'] else 0}
        follow = ['%x=%x' % (DISPATCH, DISPATCH), '10001460=%x' % ngd, '10018050=%x' % nhb]
        skip = [(G_PSIM & ~0xfff, (G_PSIM & ~0xfff) + 0x1000), (SOURCE, SOURCE + 0x1000)]
        if on_path and not o['self_hit'] and not o['sphere']:
            # no hull GetDamage call: GWX's cave never runs, while CPCol_HullBegin has already looked the player
            # up (before the call; nothing is armed that is used): the chain reads are ours only
            skip.append((CHAIN, CHAIN + 0x10000))
        yield '%s' % o, dict(mem=m, ecx='k:%d' % this, args=argspec(slots, 97), nargs=97, sets=sets,
                             new_only=COL_NEW_ONLY, ret_of=ret_of, follow=follow, skip=skip)


for _st in ('off1', 'on'):
    GROUPS['sh3collisions.hitdamage.' + _st] = (lambda st: lambda: ('sh3collisions', HD, st, hd_runs(st)))(_st)


def oc_runs(state):
    """OnCollision with every callee stubbed: on, both HitDamage calls carry this SH3CollisionEffects as the
    second argument (GWX: 0; masked only when it is exactly that); off1 (factor pointer 0): 0 as the original."""
    for o in product(ma=(1.0, None), mb=(1.0, 0.05), ea=(2.0, -5.0), eb=(4.0,)):
        m = Mem()
        def co(mass):
            body = m.obj({0x58: F(mass)}) if mass is not None else 0
            obj = m.obj({}, size=0x100)
            return m.obj({0xc8: body, 0x2c: obj}, size=0x200), obj
        a, oa = co(o['ma'])
        b, ob = co(o['mb'])
        pair = m.obj({0: a, 4: b, 8: oa, 0xc: ob, 0x40: F(o['ea']), 0x44: F(o['eb'])})
        props = m.obj({0x44: F(0.5)})
        this = m.obj({0: 0x7ff50000})
        sets = [('?g_pZonesProps@@3PAVCZonesProps@@A', 0, props, 4)]
        masks = []
        if state == 'on':
            sets.append((COL_FACTOR, 0, OPTS_COL + 0x14, 4))
            # (OnCollision is IExplosive's slot: ecx is the IExplosive base at +0x18, the object starts 0x18 lower)
            masks = [('HitDamage@ColisionableObject', 1, 0, this - 0x18)]
        yield '%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % pair, sets=sets, new_only=COL_NEW_ONLY,
                             masks=masks, ret_of={'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ': 0})


for _st in ('off1', 'on'):
    GROUPS['sh3collisions.oncollision.' + _st] = (lambda st: lambda: ('sh3collisions', OC, st, oc_runs(st)))(_st)


# =========================================================================== SH3Sound
SPEAK = '?Speak@SdSpeechCtl@@UAEXPAD@Z'
SND_LIVE = '?g_cpSndLive@@3PAXA'
SND_R = '?g_cpSndRepeat@@3EA'
SND_NAME = '?CPSnd_SpeechName@@YAPADPAD@Z'
GWX_R = 0x1000a322          # Stiebler's byte R in GWX's .text
FILES = ['4\\WaO_K_Ship_spotted', '4\\WaO_P_Ship_spotted', '4\\SoM_K_Depth_charges_in_the_water_sir',
         '4\\WaO_K_Bearing', '4\\SoM_K_Ship_spotted', '4\\WaO_K_Depth_charges_in_the_water_sir',
         '4\\WaO_K_Ship_spotted_x', '4\\W']


SND_FIX = '?g_cpSndFixRepeat@@3EA'


def speak_runs(state):
    """states beyond off0 / off1 / on (FixSpeechRepeat 0, against GWX):
    onfix  FixSpeechRepeat 1, R 0 (every substitution case) against GWX;
    fixr   FixSpeechRepeat 1, R 1 against the STEAM original: the line after a substitution plays as requested."""
    new = os.path.join(NEW_ROOT, 'sh3sound', DLL['sh3sound'])
    fix = state in ('onfix', 'fixr')
    on = state in ('on', 'onfix')            # against GWX, R named on both sides
    live = state != 'off0'
    flags = state in ('on', 'onfix', 'fixr')
    rvals = {'on': (0, 1), 'onfix': (0,), 'fixr': (1,)}.get(state, (0,))
    for o in product(file=range(len(FILES)), smoke=(0, 1, 2) if flags else (0,), fido=(0, 1) if flags else (0,),
                     r=rvals, voice=(1, 0), old=(0, 1), cur=(0, 1), env=(3, 0)):
        if (o['voice'] == 0 or o['old'] or o['cur'] or o['env']) and (o['file'] not in (0, 2) or
                                                                         (o['r'] and state != 'fixr')):
            continue
        m = Mem()
        vvt = m.vtable({0: ('p:Dtor', 4), 9: ('v:Action', 4), 13: ('v:Assign', 0xc), 15: ('v:Play', 8)},
                       prefix='SoundSource')
        voice = m.obj({}, size=0x300, vt=vvt)
        cvt = m.vtable({5: ('p:CreateInstance', 0xc)}, prefix='SoundSourceClass')
        cls = m.obj({}, vt=cvt)
        f = {0x14c: o['cur'], 0x150: m.obj({}, vt=vvt) if o['old'] else 0, 0x154: 0, 0x48: S('data\\Sound\\Speech\\')}
        this = m.obj(f, size=0x400)
        fname = m.obj({0: S(FILES[o['file']])})
        sets = [('?g_pSoundSourceClass@@3PAUsRuntimeClass@@A', 0, cls, 4), ('?g_nAmbientEnv@@3HA', 0, o['env'], 4)]
        # (the original's two statics are unnamed in the reports: named on both sides by their operands in Speak,
        # `mov ecx, [0x1000fa40]` and `cmp ecx, [0x1000f964]`)
        names = [(n, va, n4h.map_va(new, n)) for n, va in (('?g_pSoundSourceClass@@3PAUsRuntimeClass@@A', 0x1000fa40),
                                                            ('?g_nAmbientEnv@@3HA', 0x1000f964))]
        skip, follow = [], []
        if live:
            sets.append((SND_LIVE, 0, LIVE, 4))
            m.put(LIVE, {0x1000: 0, 0x1002: B(o['smoke']), 0x108a: B(o['fido'])})
            follow.append('%x=%x' % (0x1000a2a7, n4h.map_va(new, SND_NAME)))   # (GWX: unreferenced bytes)
            if not on:
                skip.append((LIVE, LIVE + 0x2000))      # (the Steam original reads no live state)
        if fix and os.environ.get('N4_NOFIX') != '1':   # (N4_NOFIX=1: negative control, the fix left off)
            sets.append((SND_FIX, 0, 1, 1))
        if state == 'fixr':
            sets.append((SND_R, 0, 1, 1))
        if on:
            follow.append(cave('sh3sound', 0x1000a1fb))
            # GWX's strings sit in its RWX .text (0x1000a300..): emucheck classes them as writable unnamed data
            # (compared by content, one side only) where ours are .rdata literals (constants); the name chosen
            # is compared through the path Speak writes into the voice (+0x140).  R (0x1000a322) stays compared.
            skip += [(0x1000a300, GWX_R), (GWX_R + 1, 0x1000a370)]
            names.append((SND_R, GWX_R, n4h.map_va(new, SND_R)))
            # (a name right behind R on both sides: emucheck's data_key compares the initial bytes from the name
            # to the next name, and behind GWX's R come its strings, behind ours our next static)
            names.append(('#n4_after_R', GWX_R + 1, n4h.map_va(new, SND_R) + 1))
            sets.append((SND_R, 0, o['r'], 1))
        yield '%s %s' % (FILES[o['file']], o), dict(
            mem=m, ecx='k:%d' % this, args='k:%d' % fname, sets=sets, names=names, follow=follow, skip=skip,
            new_only=[SND_LIVE, SND_FIX] + ([] if on else [SND_R]),
            ret_of={'?CreateInstance@SoundSourceClass@@UAEPAXXZ': voice if o['voice'] else 0})


for _st in ('off0', 'off1', 'on', 'onfix', 'fixr'):
    GROUPS['sh3sound.speak.' + _st] = (lambda st: lambda: ('sh3sound', SPEAK, st, speak_runs(st)))(_st)


# =========================================================================== FileManager
SETUSERPATH = '?SetUserPath@@YAHXZ'
NEWSECTION = '?NewSection@CIniFile@@IAEXPADHHH@Z'
FIND_S_CP = '?s_cp@?1??CPFindInterface@@YAPBUCPInterface@@XZ@4PBU2@B'
FIND_S_FN = '?s_fn@?1??CPFindInterface@@YAPBUCPInterface@@XZ@4P6APBU2@XZA'
FIND_S_LOOKED = '?s_looked@?1??CPFindInterface@@YAPBUCPInterface@@XZ@4_NA'
FM_NEW_ONLY = [FIND_S_CP, FIND_S_FN, FIND_S_LOOKED]
FM_FOLLOW = ['?CPFm_UserFolder@@YAPBDXZ', '?CPFm_NewSectionFix@@YAHXZ', '?CPFindInterface@@YAPBUCPInterface@@XZ']
IFACE = 0x64000000          # a fake CPInterface {1, 16, options, live} and its CPPluginOptions (harness-only)
OPTS = IFACE + 0x1000


def orig_bytes(path, va, n):
    import pefile
    pe = pefile.PE(path, fast_load=True)
    return pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, n)


def fm_iface(m, state, fix=0, name=''):
    """the CPFindInterface statics for the state, and the fake interface (present states)"""
    if state == 'off0':          # an exe without the export, already looked up
        return [(FIND_S_CP, 0, 0, 4), (FIND_S_FN, 0, 0, 4), (FIND_S_LOOKED, 0, 1, 1)]
    m.put(IFACE, {0: 1, 4: 16, 8: OPTS, 0xc: IFACE + 0x2000})
    m.put(OPTS, {0: 0x3c, 0x2a: B(fix), 0x2c: ('raw', name.encode() + b'\0' * (16 - len(name)))})
    return [(FIND_S_CP, 0, IFACE, 4), (FIND_S_LOOKED, 0, 1, 1)]


def fm_follow(image):
    """our helpers execute; on the original side they pair with GWX / Steam bytes never executed (the reloc
    table's end of .text: a page of int3 / zero after the last function)"""
    new = os.path.join(NEW_ROOT, image, DLL[image])
    return ['%x=%x' % (0x10008f00 + 0x40 * i, n4h.map_va(new, s)) for i, s in enumerate(FM_FOLLOW)]


def sup_runs(state):
    names = ('KC', 'ABCDEFGHIJKLMNO') if state == 'on' else ('',)
    for o in product(lib=(1, 0), proc=(0,), name=names):
        if state == 'on' and o['name'] != 'KC':
            continue        # (GWX's file has "KC"; another name: the expected-writes check of fm_name_runs)
        m = Mem()
        sets = fm_iface(m, state, name=o['name'])
        ret_of = {'imp:kernel32.dll!LoadLibraryA': 0x7a000000 if o['lib'] else 0,
                  'imp:kernel32.dll!GetProcAddress': 0}
        kw = {}
        new = os.path.join(NEW_ROOT, 'filemanager', DLL['filemanager'])
        if state == 'on':
            # wsprintf's last argument: GWX's "KC" literal (0x10009678) / our copy of the ini's name
            # (masked only when the original's string there IS the name: GWX's "KC"; Steam's "SH3" stays a
            # difference: the negative control)
            if orig_bytes(orig_of('filemanager', state), 0x10009678, 3) == b'KC\0':
                kw['masks'] = [('wsprintf', 3, 0x10009678, n4h.map_va(new, '?g_cpFmUserFolder@@3PADA'))]
            kw['expect_writes'] = [(n4h.map_va(new, '?g_cpFmUserFolder@@3PADA'), b'KC' + b'\0' * 14)]
        yield '%s' % o, dict(mem=m, sets=sets, new_only=FM_NEW_ONLY, ret_of=ret_of, follow=fm_follow('filemanager'),
                             skip=[(IFACE, IFACE + 0x3000)], gwx_block=False, **kw)


def ns_runs(state):
    for o in product(end=(-1, 6), comment=(-1, 8), crypt=(0, 1), fix=(1, 0) if state != 'off0' else (0,),
                     last=(0, 1)):
        if state == 'on' and not o['fix']:
            continue
        if state == 'off1' and o['fix']:
            continue
        m = Mem()
        sets = fm_iface(m, state, fix=o['fix'])
        sec = m.obj({}, size=0x40)
        line = m.obj({0: S('[Section] ; comment text')})
        # the section list: empty, or one section as the current one (its next 0), so the walk to the end stops
        last = m.obj({0x10: 0}, size=0x40) if o['last'] else 0
        this = m.obj({0x115: B(o['crypt']), 0x104: last, 0x108: last}, size=0x200)
        ret_of = {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': sec}
        yield '%s' % o, dict(mem=m, ecx='k:%d' % this, sets=sets, new_only=FM_NEW_ONLY, ret_of=ret_of,
                             args='k:%d,k:0,k:%d,k:%d' % (line, o['end'] & 0xffffffff, o['comment'] & 0xffffffff),
                             follow=fm_follow('filemanager'), skip=[(IFACE, IFACE + 0x3000)], gwx_block=False)


for _st in ('off0', 'off1', 'on'):
    GROUPS['filemanager.setuserpath.' + _st] = (lambda st: lambda: ('filemanager', SETUSERPATH, st, sup_runs(st)))(_st)
    GROUPS['filemanager.newsection.' + _st] = (lambda st: lambda: ('filemanager', NEWSECTION, st, ns_runs(st)))(_st)


# =========================================================================== driver
def orig_of(image, state):
    # N4_SWAP=1: negative control, every state against the OTHER original (must fail where the feature acts)
    on = (state in ('on', 'onfix')) != (os.environ.get('N4_SWAP') == '1')
    return os.path.join(GWX if on else STEAM, DLL[image])


def main(argv):
    global NEW_ROOT
    ncases, fpcws, out, want, maxruns = 40, (0x037f, 0x027f, 0x007f), None, [], 0
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--cases':
            ncases = int(argv[i + 1]); i += 2
        elif a == '--fpcw':
            fpcws = (0x037f, 0x027f, 0x007f) if argv[i + 1] == 'both' else (int(argv[i + 1], 0),); i += 2
        elif a == '--json':
            out = argv[i + 1]; i += 2
        elif a == '--max-runs':
            maxruns = int(argv[i + 1]); i += 2
        elif a == '--new-root':
            NEW_ROOT = argv[i + 1]; i += 2
        else:
            want.append(a); i += 1
    names = [g for g in GROUPS if not want or 'all' in want or any(g == w or g.startswith(w + '.') or
                                                                    g.startswith(w) for w in want)]
    bad = 0
    results = []
    for g in names:
        image, func, state, runs = GROUPS[g]()
        new = os.path.join(NEW_ROOT, image, DLL[image])
        orig = orig_of(image, state)
        tot = dict(runs=0, cases=0, equal=0, different=0, fault=0, timeout=0, failed=0)
        runs = list(runs)
        if maxruns:
            runs = runs[:maxruns]
        for label, kw in runs:
            for cw in fpcws:
                kk = dict(kw)
                res = n4h.run(image, func, new, orig, cases=kk.pop('cases', ncases), fpcw=cw, **kk)
                tot['runs'] += 1
                for k in ('cases', 'equal', 'different', 'fault', 'timeout'):
                    tot[k] += res[k]
                if not res['ok']:
                    tot['failed'] += 1
                    bad += 1
                    ex = res['examples'][:1]
                    print('  FAIL %s fpcw %#x %s: %s' % (g, cw, label, ex[0]['diffs'][:3] if ex else res))
        print('%-45s %s: %d runs, %d cases, %d equal, %d different, %d fault, %d timeout, %d runs failed' % (
            g, 'PASS' if not tot['failed'] else 'FAIL', tot['runs'], tot['cases'], tot['equal'], tot['different'],
            tot['fault'], tot['timeout'], tot['failed']), flush=True)
        results.append(dict(group=g, image=image, function=func, state=state, original=orig, new=new, **tot))
    if out:
        with open(out, 'w') as f:
            json.dump(results, f, indent=1)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
