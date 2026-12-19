"""t7cases_fixb_2.py: round 2 slice fix_b, part 2 of the per-entry T7 emulator cases (the method and helpers:
t7cases_fixb.py; run by run_t7_fixb.py, which imports every t7cases_fixb_*.py part)."""
import struct

from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real,
                          M, P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME)

MOD = 'module'
PART = 't7cases_fixb_2'


def acase2(*a, **kw):
    kw[MOD] = PART
    acase(*a, **kw)


def low_reads(r):
    """the run's reads in the first 64 KB (a NULL object's field; that page is mapped in some runs)."""
    return [k[0] for k in r['read_pcs'] if k[0] < 0x10000]


def switch_tables(pair, sym):
    """the tables of our function's switch jumps (jmp [reg*4 + table])."""
    import capstone
    va = pair.new.by_name[sym]
    b = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(b, va):
        if i.mnemonic == 'jmp' and i.operands and i.operands[0].type == capstone.x86.X86_OP_MEM and \
                i.operands[0].mem.index and i.operands[0].mem.scale == 4:
            out.append(i.operands[0].mem.disp & 0xffffffff)
    return out


def _direct_calls(side, va):
    import capstone
    b = side.image_bytes[va - side.lo:side.extent(va) - side.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    # (a call target outside the image is a switch jump table after the last ret decoded as code: skipped)
    return [t for t in (int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'call' and i.op_str.startswith('0x'))
            if side.lo <= t < side.hi]


def name_callees(pair, ova, sym, skip=()):
    """1.4b's direct callees of ova get our names, pairwise in call order (ours: sym's direct calls, without the
    ones named in skip); checks that both lists have the same length."""
    names = {}
    for n, a in pair.new.by_name.items():
        names.setdefault(a, n)
    uniq = lambda xs: [x for i, x in enumerate(xs) if x not in xs[:i]]     # (distinct callees, first-use order)
    mine = uniq([a for a in _direct_calls(pair.new, pair.new.by_name[sym]) if names.get(a) not in skip])
    theirs = uniq(_direct_calls(pair.orig, ova))
    assert len(mine) == len(theirs), (sym, [names.get(a) for a in mine], [hex(a) for a in theirs])
    for o, n in zip(theirs, mine):
        if n in names:
            name_func(pair, o, names[n])


def follow_named(pair, sym, *skip):
    """our sym's direct callees (but skip) run for real on both sides (1.4b's named by name_callees first)."""
    import emucheck
    names = {}
    for n, a in pair.new.by_name.items():
        names.setdefault(a, n)
    for a in set(_direct_calls(pair.new, pair.new.by_name[sym])):
        n = names.get(a)
        if n in skip or n not in pair.orig.by_name:
            continue
        o = pair.orig.by_name[n]
        emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((o, pair.orig.extent(o)))
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append((a, pair.new.extent(a)))


def calls_to(r, s):
    return [c for c in r['calls'] if any(s in x for x in c['callee'])]


# --------------------------------------------------------------------------- Kernel: sTexture (A2-CPK-02)
DEVICE = (0x100775a4, '?pD3DDevice@@3PAUIDirect3DDevice9@@A')


def _tex(rt, tex, data_format=0, typ=1, auto=1):
    """sTexture obj(0): matFlags +0x38, pixels +0x3c, dataFormat +0x40, texFormat +0x44, type +0x48, data +0x4c =
    obj(1) (sTexData: tex +0 = obj(2) or 0, autoMip +0x24), renderTarget +0x50; the texture obj(2) (vtable obj(3):
    GenerateMipSubLevels slot 16, GetSurfaceLevel slot 18, a stub that writes no surface)."""
    ov = {obj(0) + 0x28: P(64) + P(64), obj(0) + 0x38: P(0) + P(0) + P(data_format) + P(5) + P(typ) + P(obj(1)) +
          bytes([rt]), obj(1): P(obj(2) if tex else 0) + bytes(0x20) + bytes([auto]) + bytes(3), obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3), 32))
    ov.update(fake_vtable(obj(5), 32))
    return (regs(ecx=obj(0), eax=obj(0), edi=obj(0)), [0] * 12, ov, {},
            [DEVICE + (P(obj(4)),)] if True else [])


TEX_OWN = [(obj(0) + 0x4c, obj(0) + 0x50), (obj(1), obj(1) + 4)]     # (the fix's tests of data->tex)
TEX_POPS = {obj(3) + 0x800 + 16 * 16: 4, obj(3) + 0x800 + 16 * 18: 12, obj(3) + 0x800 + 16 * 2: 4,
            obj(5) + 0x800 + 16 * 23: 36, obj(5) + 0x800 + 16 * 25: 32}

acase2('sTexture::UpdateMipMap', 'kernel', 0x1001a700, '?UpdateMipMap@sTexture@@QAEXXZ', 'void', 'A2-CPK-02',
       lambda: [_tex(1, 1, auto=1), _tex(1, 1, auto=0)],
       trig([('the texture was not created (tex NULL), autoMip set: no GenerateMipSubLevels through NULL',
              _tex(1, 0, auto=1), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: UpdateMipMap returns when the creation failed', pops=TEX_POPS, own_reads=TEX_OWN)
acase2('sTexture::Update', 'kernel', 0x1001a610, '?Update@sTexture@@QAEXHHHHHHHHH@Z', 'void', 'A2-CPK-02',
       lambda: [_tex(0, 1), _tex(1, 1, 2), _tex(1, 1, 7)],
       trig([('a render target whose creation failed (tex NULL): no GetSurfaceLevel through NULL',
              _tex(1, 0, 0), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: Update returns when the creation failed', pops=TEX_POPS, own_reads=TEX_OWN)


def _texload(tex_before, data_format=6):
    """Load of a render target (dataFormat 6, type 1) whose CreateTexture fails (the device obj(4), vtable obj(5):
    CreateTexture slot 23 a stub that writes no texture); tex_before: a texture an earlier Load left (obj(2))."""
    rg, args, ov, rets, data = _tex(0, tex_before, data_format, 1)
    ov[obj(4)] = P(obj(5))
    ov[obj(0) + 0x30] = P(1)                     # depth 1
    if data_format == 0:
        ov[obj(0) + 0x3c] = P(obj(6))            # pixels: a 64 x 64 32-bit image
        ov[obj(6)] = bytes(64 * 64 * 4)
    return rg, args, ov, rets, data


def _texload_trigger(pair, f):
    out = []
    for before, fmt, desc in ((0, 6, 'no texture'), (1, 6, 'an old texture left in data->tex'),
                              (0, 0, 'a 64 x 64 image texture (dataFormat 0), no texture')):
        ro, r = run2(pair, f, _texload(before, fmt))
        rel = calls_to(r, slot(obj(3), 2))
        what = ('render target' if fmt == 6 else 'image') + ', CreateTexture fails, ' + desc
        out.append(('%s: renderTarget = 0, dataSize = 0 (Load returns false)%s (1.4b: %s)' % (
                    what, ', the old texture released and cleared' if before else '', ro['outcome']),
                    written(r, obj(0) + 0x50, 1) == b'\0' and wint(r, obj(0) + 0x34) == 0 and
                    (not before or (len(rel) == 1 and wint(r, obj(1)) == 0))))
    return out


acase2('sTexture::Load', 'kernel', 0x10019910, '?Load@sTexture@@QAE_NXZ', 'bool', 'A2-CPK-02',
       lambda: [_tex(1, 1, 6), _tex(0, 1, 0)],
       _texload_trigger,
       'trigger: a render target whose creation fails is not left a render target, what was created is released',
       pops=TEX_POPS, follow=[(None, '?StabLoadFailed@@YAXPAUsTexture@@@Z')],
       )


# --------------------------------------------------------------------------- sh3.exe: crew AI (MIS-77)
GET_AP = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'
GET_AP_CODE = b'\x8b\x41\x28\x8b\x00\xc3'          # Kernel's sAutoPointer::Get: return *m_p (+0x28)
FIND_CTL = 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'


def _radar_on(sensors, radar=-1, manned=1, on=1):
    """CRadarStation obj(0): m_pSensors +8 = obj(1) or 0 (the weapon system: auto pointers +0x40 + 0x2c i, their
    target cell +0x28 -> obj(2) + 4 i, manned bytes +0x1f8 + i); the sensor obj(3) (type +0x48 = 2, on +0x4c)."""
    ov = {obj(0) + 8: P(obj(1) if sensors else 0), obj(2): bytes(40), obj(3) + 0x48: P(2) + bytes([on]),
          obj(1) + 0x1f8: bytes([manned] * 10)}
    for i in range(10):
        ov[obj(1) + 0x68 + 0x2c * i] = P(obj(2) + 4 * i)
    if radar >= 0:
        ov[obj(2) + 4 * radar] = P(obj(3))
    return regs(ecx=obj(0)), [0] * 12, ov


def _radar_normal(pair):
    import emucheck
    pair.follow_code([(0x004c0460, 0x004c04a0)])     # 1.4b's FindRadar (inline in ours) runs for real
    emucheck.INTRINSICS[GET_AP] = GET_AP_CODE
    emucheck.SILENT.add(GET_AP)
    return [_radar_on(1), _radar_on(1, 3), _radar_on(1, 0, 0), _radar_on(1, 9, 1, 0)]


def _radar_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS[GET_AP] = GET_AP_CODE
    emucheck.SILENT.add(GET_AP)
    try:
        ro, r = run2(pair, f, _radar_on(0))
    finally:
        emucheck.INTRINSICS.pop(GET_AP, None)
        emucheck.SILENT.discard(GET_AP)
    return [('no weapon system (m_pSensors NULL): no radar (false, m_nRadar -1), nothing read through it (1.4b: %s)'
             % ro['outcome'], returned(r) and r['regs']['eax'] & 0xff == 0 and wint(r, obj(0) + 0x30) == -1)]


acase2('CRadarStation::IsRadarOn', 'sh3exe', 0x004c04a0, '?IsRadarOn@CRadarStation@@QAE_NXZ', 'bool', 'MIS-77',
       _radar_normal, _radar_trigger, 'trigger: FindRadar answers -1 without a weapon system',
       own_reads=[(0x0051d5e4, 0x0051d5e8)])     # (1.4b's import slot of Get, inline in ours)


def _radar_ctor(ctl):
    """the unit obj(1) (renderControllers +0xa0); FindCtl answers obj(6) (unit_Ship: m_p +0x130 = obj(7)) or 0."""
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, {obj(1) + 0xa0: P(obj(2)), obj(6) + 0x130: P(obj(7))},
            {FIND_CTL: obj(6) if ctl else 0})


acase2('CRadarStation::CRadarStation', 'sh3exe', 0x004c03f0, '??0CRadarStation@@QAE@PAUsObject@@@Z', 'ptr',
       'MIS-77', lambda: [_radar_ctor(1)],
       trig([('a unit without its controller 0x2dd99997 (FindCtl 0): m_pOwnUnit 0, nothing read through it',
              _radar_ctor(0), lambda r, o: returned(r) and wint(r, obj(0) + 0x10) == 0 and
              wint(r, obj(0) + 0xc) == 0 and not low_reads(r))]),
       'trigger: the constructor keeps no owner unit when the controller is missing')


def _radar_upd(ctl):
    """started (+0) 1; m_pCtl +0xc = obj(1) (m_p +0x130 = obj(2): heading +0x78) or 0."""
    return (regs(ecx=obj(0)), [0] * 12, {obj(0): b'\x01', obj(0) + 0xc: P(obj(1) if ctl else 0),
                                         obj(1) + 0x130: P(obj(2)), obj(2) + 0x78: P(f32_(1.5))})


def _radar_upd_normal(pair):
    name_func(pair, 0x004b7f40, '?GetObjectHeading@@YAMPAUsController@@@Z')
    name_func(pair, 0x004c1100, '?Operate@CRadarStation@@QAEXM@Z')
    return [_radar_upd(1)]


acase2('CRadarStation::Update', 'sh3exe', 0x004c11f0, '?Update@CRadarStation@@QAEXM@Z', 'void', 'MIS-77',
       _radar_upd_normal,
       trig([('started, no unit controller (m_pCtl NULL): returns, nothing read through it, no Operate',
              _radar_upd(0), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: Update returns without a unit controller')


def _follow(inst, unit=1, n=0, cur=0):
    """CAlertTask obj(0): vtable obj(5) (Reset slot 6), m_pOwner +4 = obj(1) (m_pInstance +0x128 = obj(2) or 0;
    its m_unit +0x28 = obj(3) or 0: waypoints size +0x2c, current +0x34), m_nFollowCourse +0xc = 1."""
    ov = {obj(0): P(obj(5)), obj(0) + 4: P(obj(1)), obj(0) + 0xc: P(1), obj(1) + 0x128: P(obj(2) if inst else 0),
          obj(2) + 0x28: P(obj(3) if unit else 0), obj(3) + 0x2c: P(n), obj(3) + 0x34: P(cur)}
    ov.update(fake_vtable(obj(5), 8))
    return regs(ecx=obj(0)), [0] * 12, ov


acase2('CAlertTask::FollowCourse', 'sh3exe', 0x004c2840, '?FollowCourse@CAlertTask@@QAEXXZ', 'void', 'MIS-77',
       lambda: [_follow(1), _follow(1, 1, 2, 2)],
       trig([('no unit instance: returns, nothing read through it', _follow(0),
              lambda r, o: returned(r) and not r['calls']),
             ('an instance without its unit: returns, nothing read through it', _follow(1, 0),
              lambda r, o: returned(r) and not r['calls'])]),
       'trigger: FollowCourse returns without an instance or unit')


CONTACTS_MGR = (0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A')
FIND_BY_ID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
CREW_TASKS = (8, 0x28, 0xf0, 0x38, 0xf8, 0x108)     # the tasks' sub-objects (OnMessage: vtable slot 7)


def _dispatch(sub=1, target=1, rc=1, subobj=1, set_handler=0):
    """CCrewAI obj(0): m_pHandler +0x118 (0: the argument obj(1) is taken), m_pSim +0x11c = obj(6), m_pInstance
    +0x128 = 0, m_pWeapons +0x12c = 0, the tasks (vtable obj(5)); the handler obj(1): m_sub +0x84 = obj(2) (target
    +0x2c = obj(3): subObjects +0x20 = obj(4), renderControllers +0xa0 = obj(4)); FindByID answers 0."""
    ov = {obj(0) + 0x118: P(obj(1) if set_handler else 0) + P(obj(6)) + bytes(12) + P(0) + P(0),
          obj(1) + 0x84: P(obj(2) if sub else 0), obj(2) + 0x2c: P(obj(3) if target else 0),
          obj(3) + 0x20: P(obj(4) if subobj else 0), obj(3) + 0xa0: P(obj(4) if rc else 0)}
    for t in CREW_TASKS:
        ov[obj(0) + t] = P(obj(5))
    ov.update(fake_vtable(obj(5), 8))
    return (regs(ecx=obj(0)), [7, 0, 0, 0, obj(1)] + [0] * 7, ov, {FIND_BY_ID: 0},
            [CONTACTS_MGR + (P(obj(8)),), SUBWEAPON + (P(obj(8)),)])


def _dispatch_normal(pair):
    name_func(pair, 0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z')
    name_func(pair, 0x004b84f0, '?GetUnitPosition@@YAXPAXPAVobj_Hydro@@PAVCEarthCoords@@@Z')
    name_func(pair, 0x004bc460, '?OppositeSide@@YAHH@Z')
    return [_dispatch(), _dispatch(set_handler=1), _dispatch(1, 1, 1, 0)]


acase2('CCrewAI::Dispatch', 'sh3exe', 0x004c4100, '?Dispatch@CCrewAI@@UAEHIHHHPAVSubCmd@@@Z', 'int', 'MIS-77',
       _dispatch_normal,
       trig([('a handler without its submarine (m_sub NULL): no weapon system or instance looked up through it, '
              'the tasks still get the order', _dispatch(0),
              lambda r, o: returned(r) and not low_reads(r) and not calls_to(r, 'FindByID') and
              len(calls_to(r, slot(obj(5), 7))) == 6),
             ('a submarine without its node (target NULL): nothing read through it', _dispatch(1, 0),
              lambda r, o: returned(r) and not low_reads(r) and not calls_to(r, 'FindByID')),
             ('a node without its parts (renderControllers NULL): no weapon-system lookup through NULL, the '
              'instance is still looked up', _dispatch(1, 1, 0),
              lambda r, o: returned(r) and len(calls_to(r, 'FindByID')) == 1 and
              len(calls_to(o, 'FindByID')) == 2)]),     # (1.4b: FindByID on NULL, the first of its two)
       'trigger: Dispatch looks nothing up through a missing submarine, node or part list',
       pops={obj(5) + 0x800 + 16 * 7: 16})


def _canatk(motor, prop, null_motor=(), null_prop=(), rud=(0.1, 0.1)):
    """CAttackTask obj(0): m_pOwner +4 = obj(1) (m_pHandler +0x118 = obj(2): m_sub +0x84 = obj(3)); the submarine:
    m_pRecs +0x320 = obj(4) (stride 0x20, m_pProp +0x10 -> obj(6) + 0x100 i: its damage pointer +0xa4 -> obj(7) +
    4 i), m_nRecs +0x324, motor damage pointers +0x37c = obj(5) (-> obj(8) + 4 i), rudders +0x2d4 / +0x2d8 (obj(9),
    obj(9) + 0x100; damage obj(7) + 0x80 / + 0x84)."""
    n = len(motor)
    ov = {obj(0) + 4: P(obj(1)), obj(1) + 0x118: P(obj(2)), obj(2) + 0x84: P(obj(3)),
          obj(3) + 0x320: P(obj(4)) + P(n), obj(3) + 0x37c: P(obj(5)),
          obj(3) + 0x2d4: P(obj(9)) + P(obj(9) + 0x100), obj(9) + 0xa4: P(obj(7) + 0x80),
          obj(9) + 0x1a4: P(obj(7) + 0x84), obj(7) + 0x80: P(f32_(rud[0])) + P(f32_(rud[1])),
          obj(5): b''.join(P(0 if i in null_motor else obj(8) + 4 * i) for i in range(n)),
          obj(8): b''.join(P(f32_(v)) for v in motor), obj(7): b''.join(P(f32_(v)) for v in prop)}
    for i in range(n):
        ov[obj(4) + 0x20 * i + 0x10] = P(0 if i in null_prop else obj(6) + 0x100 * i)
        ov[obj(6) + 0x100 * i + 0xa4] = P(obj(7) + 4 * i)
    return regs(ecx=obj(0)), [0] * 12, ov


acase2('CAttackTask::CanAttack', 'sh3exe', 0x004c1480, '?CanAttack@CAttackTask@@QAE_NXZ', 'bool', 'MIS-77',
       lambda: [_canatk([0.0, 0.0], [0.0, 0.0]), _canatk([0.5, 0.0], [0.0, 0.0]), _canatk([0.1] * 5, [0.3] * 5),
                _canatk([0.1] * 6, [0.1] * 6, rud=(0.5, 0.5)), _canatk([0.1, 0.2, 0.1, 0.1], [0.1] * 4)],
       trig([('a propeller without its motor damage value: skipped, the others decide (attack allowed)',
              _canatk([0.0, 0.0], [0.0, 0.0], null_motor=(1,)),
              lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 1 and not low_reads(r)),
             ('a propeller without its part: skipped, a damaged motor still forbids the attack',
              _canatk([0.0, 0.9], [0.0, 0.0], null_prop=(0,)),
              lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not low_reads(r))]),
       'trigger: CanAttack skips a propeller without motor damage value or part',
       follow=[(None, '?CanAttackStab@@YA_NPAVunit_Submarine@@@Z')],
       partial='0 propellers: 1.4b computes 0 * (1 / 0) = NaN and allows the attack, ours 0 and allows it; the '
               'same answer, the NaN is not observable at the function\'s result')


# --------------------------------------------------------------------------- sh3.exe: CPageLayout::CloseCrewMenu (GA-09)
PROMPT = '?g_stabCrewPromptContact@@3PAUsUnitContact@@A'


def _crewmenu(unit, prompt, cmd=2, always=1):
    """CPageLayout obj(0): vtable obj(1) (FindByID slot 21 answers obj(3)), m_pCrewMenuBox +0x5bc = obj(2) (vtable
    obj(1): Refresh slot 24), m_nCrewMenuUnit +0x5c8 = obj(4) (type +0xfc) or 0; the 'always' item obj(3) (+0x100);
    our prompt contact (the GA-09 global) = obj(4) or 0 (freed)."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x5bc: P(obj(2)), obj(0) + 0x5c8: P(obj(4) if unit else 0), obj(2): P(obj(1)),
          obj(4) + 0xfc: P(2), obj(3) + 0x100: bytes([always])}
    ov.update(fake_vtable(obj(1), 32))
    return (regs(ecx=obj(0)), [cmd] + [0] * 11, ov, {slot(obj(1), 21): obj(3)},
            [(None, PROMPT, P(obj(4) if prompt else 0))])


_cm_wrap, _cm_own = own_global_reads([PROMPT])
acase2('CPageLayout::CloseCrewMenu', 'sh3exe', 0x0047d020, '?CloseCrewMenu@CPageLayout@@QAEXH@Z', 'void', 'GA-09',
       _cm_wrap(lambda: [_crewmenu(1, 1), _crewmenu(1, 1, 0), _crewmenu(1, 1, 3, 0), _crewmenu(0, 0)]),
       trig([('the prompt\'s contact was freed while the prompt was open: no category read through it, no order '
              'and no "always" setting', _crewmenu(1, 0),
              lambda r, o: returned(r) and not calls_to(r, slot(obj(1), 21)) and len(r['calls']) == len(o['calls']) - 4
              and wint(r, obj(0) + 0x5c8) == 0)]),     # (1.4b: GetUnitCategory, FindByID, GetGameplaySettings, OnCrewEvent)
       'trigger: a freed prompt contact is dropped before it is read',
       own_reads=_cm_own, own_statics=[PROMPT], pops={obj(1) + 0x800 + 16 * 21: 12},
       partial='the setter side, ~sUnitContact clearing the prompt pointer when it is freed: our destructor runs the '
               'base sAutoList destructor inline (other vtables and calls than 1.4b), so no off = 1.4b comparison '
               'exists for it; its one line is a store of 0 under an equality test')


# --------------------------------------------------------------------------- sh3.exe: CMenuProgressBar caption (SH3A-17)
ENG_ALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _pb_text(text, old=1):
    """CMenuProgressBar obj(0): m_charText +0xb8 = obj(1) or 0; the text at obj(2) (None: a NULL pointer);
    EngAlloc answers obj(3)."""
    ov = {obj(0) + 0xb8: P(obj(1) if old else 0), obj(3): bytes(0x40)}
    if text is not None:
        ov[obj(2)] = text + b'\0'
    return (regs(ecx=obj(0)), [obj(2) if text is not None else 0] + [0] * 11, ov, {ENG_ALLOC: obj(3)})


def alloc_size(r):
    c = calls_to(r, 'EngAlloc')
    return c[0]['args'][0] if len(c) == 1 else None


acase2('CMenuProgressBar::SetText', 'sh3exe', 0x0044a270, '?SetText@CMenuProgressBar@@UAEXPAD@Z', 'void', 'SH3A-17',
       lambda: [_pb_text(b'Loading'), _pb_text(b'', 0), _pb_text(b'x' * 24)],
       trig([('a 40-character caption: a 41-byte buffer (1.4b: 25 bytes, strcpy past it)', _pb_text(b'c' * 40),
              lambda r, o: returned(r) and alloc_size(r) == 41 and alloc_size(o) == 0x19 and
              written(r, obj(3) + 40, 1) == b'\0'),
             ('a NULL caption: an empty one, no copy from NULL', _pb_text(None),
              lambda r, o: returned(r) and alloc_size(r) == 0x19 and written(r, obj(3), 1) == b'\0')]),
       'trigger: a long caption gets a buffer of its size, a NULL one is empty')


# --------------------------------------------------------------------------- MIS-16: a unit class without roster
from t7cases_fixb import _def, FIND_ROSTER, SIMDATA_PTR, DEF_SETS  # noqa: E402

FIND_COUNTRY = '?FindCountryByName@CUnitsRoster@@QAEPAVCCountry@@PAD@Z'


def _def16(roster=1, cls=1, country=0):
    """IsDefAvailable with one escort (type 0), in service 1939..1945, year 1942: FindUnitRoster answers obj(6) or
    0; cls 0: the unit names no class (the type-only branch: FindCountryByName answers 0 or obj(9), whose first
    roster vector +? is never reached here)."""
    rg, args, ov, rets, data = _def([0], 1939, 1945, 1942)
    rets = dict(rets)
    rets[FIND_ROSTER] = obj(6) if roster else 0
    for d in ('SimData.dll', 'simdata.dll'):
        rets['imp:%s!%s' % (d, FIND_COUNTRY)] = obj(9) if country else 0
    if not cls:
        ov[obj(3) + 0x10] = P(0)
    return rg, args, ov, rets, data


acase2('CMissionGenerator::IsDefAvailable (MIS-16)', 'sh3exe', 0x004bc730,
       '?IsDefAvailable@CMissionGenerator@@QAE_NPAVCRandomUnitGroup@@J@Z', 'bool', 'MIS-16',
       lambda: [_def(*s) for s in DEF_SETS],
       trig([('an escort class without roster: not available, nothing read through it', _def16(0),
              lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not low_reads(r)),
             ('an escort without class whose country is unknown: not available, nothing read through it',
              _def16(1, 0), lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not low_reads(r))]),
       'trigger: a class without roster or a country without entry is not available',
       partial='AddEscorts (0x4bcd60, 0x760 bytes) and the generator (MissionGenerator.cpp:621): the same "no roster: '
               'no name / no mission" test sits after Rand01-driven loops that copy CUnits (new, the CUnit copy '
               'constructor, StrDup, vector growth, DeleteUnit) or after a CMissionEngine built and evolved; a fake '
               'for that is far larger than the one test it reaches. The name side of it, GetNextAvailableName '
               'without a roster, is the SimData case below')


GNAN_SYM = '?GetNextAvailableName@CUsedNamesMap@@QAEPADPAVCClassRoster@@J@Z'


def _gnan16(roster, date=19410101):
    """the roster obj(1) or 0: appearance +0x10, disappearance +0x14, m_szDisplayName +0x18 -> obj(2)."""
    return (regs(ecx=obj(0)), [obj(1) if roster else 0, date] + [0] * 10,
            {obj(1) + 0x10: P(19390101) + P(19450101) + P(obj(2)), obj(2): b'Type VIIC\0'})


acase2('CUsedNamesMap::GetNextAvailableName (MIS-16)', 'simdata', 0x1000c9c0, GNAN_SYM, 'ptr', 'MIS-16',
       lambda pair: (name_func(pair, 0x1000c860, '?GetUnitAvailableName@CUsedNamesMap@@QAEXPAVCClassRoster@@PAD@Z'),
                     name_static(pair, 's_szName@UnitNames', 0x100260c8, pair.func(0x1000c9c0, GNAN_SYM)),
                     [_gnan16(1), _gnan16(1, 19380101)])[2],
       trig([('no roster (an unknown class): no name, nothing read through it', _gnan16(0),
              lambda r, o: returned(r) and r['regs']['eax'] == 0 and not r['calls'] and not low_reads(r))]),
       'trigger: GetNextAvailableName answers no name without a roster',
       own_reads=[(obj(2), obj(2) + 0x400), (obj(1) + 0x18, obj(1) + 0x1c)])


# --------------------------------------------------------------------------- sh3.exe: menu navigation and pages (UI-35)
NAV_KEY = (0x00566194, '?g_MenuLastNavKey@@3HA')
MENU_FOCUS = (0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A')
GET_NAV = '?GetNavTarget@MenuControl@@QAEIHPAV1@@Z'
FIND_BY_ID_EXE = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _nav(found, state=1, control=1, key=0x28):
    """MenuControl obj(0): m_parent +0x54 = obj(1) (m_children +0x50 = obj(2)); FindByID answers `found` (obj(3): a
    control, state +0x8c, m_nav +0xc8..+0xd4 = 7; obj(4): the focus; or 0); both have the vtable obj(5) (IsKindOf
    slot 2 answers `control`); GetNavTarget answers 7."""
    ov = {obj(0) + 0x54: P(obj(1)), obj(1) + 0x50: P(obj(2)), obj(3): P(obj(5)), obj(3) + 0x8c: P(state),
          obj(3) + 0xc8: P(7) * 4, obj(4): P(obj(5))}
    ov.update(fake_vtable(obj(5), 8))
    return (regs(ecx=obj(0)), [0] * 12, ov, {FIND_BY_ID_EXE: found, GET_NAV: 7, slot(obj(5), 2): control},
            [NAV_KEY + (P(key),), MENU_FOCUS + (P(obj(4)),)])


NAV_OWN = [(obj(3) + 0xc8, obj(3) + 0xd8), (0x004ce474, 0x004ce484)]     # (filled in with our jump table)


def _nav_normal(pair):
    va = pair.new.by_name['?Navigate@MenuControl@@QAEXXZ']
    NAV_OWN[2:] = [(a, a + 16) for a in switch_tables(pair, '?Navigate@MenuControl@@QAEXXZ')]
    name_func(pair, 0x004ce2a0, GET_NAV)
    name_func(pair, 0x004cb730, '?SetFocus@MenuItem@@SAXPAV1@_N@Z')
    return [_nav(obj(3)), _nav(0), _nav(obj(4)), _nav(obj(3), 1, 0, 0x26)]


acase2('MenuControl::Navigate', 'sh3exe', 0x004ce380, '?Navigate@MenuControl@@QAEXXZ', 'void', 'UI-35',
       _nav_normal,
       trig([('a navigation cycle of controls none of which can take the focus: the walk ends after 64 steps',
              _nav(obj(3), 0), lambda r, o: returned(r) and len(calls_to(r, 'FindByID')) == 64 and
              len(calls_to(o, 'FindByID')) > 1000),     # (1.4b: endless, until the emulator gives up)
             ('a navigation target that is not a control: no m_nav read from it, the walk ends',
              _nav(obj(3), 0, 0), lambda r, o: returned(r) and len(calls_to(r, 'FindByID')) == 1 and
              not any(obj(3) + 0xc8 <= k[0] < obj(3) + 0xd8 for k in r['read_pcs']))]),
       'trigger: the navigation walk is bounded and reads m_nav only from controls',
       pops={obj(5) + 0x800 + 16 * 2: 4},
       own_reads=NAV_OWN)     # (1.4b reads the next m_nav and its switch table
#        after the focus was set; ours returns there)


def _page(prev, found, delay=0.0, state_delay=0.0):
    """MenuPage obj(0): m_parent +0x54 = obj(1) (m_children +0x50 = obj(2)), m_prevPage; FindByID answers `found`
    (the previous page obj(3) or 0)."""
    ov = {obj(0) + 0x54: P(obj(1)), obj(1) + 0x50: P(obj(2)), obj(0): P(obj(5)), obj(3): P(obj(5))}
    ov.update(fake_vtable(obj(5), 40))
    return (regs(ecx=obj(0)), [prev, f32_(delay)] + [0] * 10, ov, {FIND_BY_ID_EXE: found},
            [MENU_FOCUS + (P(obj(4)),)])


def _page_normal():
    """FindByID runs as code answering obj(3), out of the call trace: ours looks the page up twice when it is
    found (a lookup without effects); both reset by the trigger."""
    import emucheck
    emucheck.INTRINSICS[FIND_BY_ID_EXE] = b'\xb8' + P(obj(3)) + b'\xc2\x0c\x00'
    emucheck.SILENT.add(FIND_BY_ID_EXE)
    return [_page(5, obj(3), 2.5), _page(0, obj(3), 1.0), _page(5, obj(3), 0.0)]


def _page_open_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(FIND_BY_ID_EXE, None)
    emucheck.SILENT.discard(FIND_BY_ID_EXE)
    ro, r = run2(pair, f, _page(5, 0, 2.5))
    return [('a previous page id that names no page: no delay stored through NULL, the page opens (1.4b: %s)' %
             ro['outcome'], returned(r) and written(r, obj(0) + 0x8c) == P(1) and not low_reads(r) and
             not any(a < 0x10000 for a in r['writes']))]


_fbi_wrap, _fbi_own = own_global_reads(['__imp_?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'],
                                       [(0x0051d5f8, 0x0051d5fc)])
acase2('MenuPage::Open', 'sh3exe', 0x004ceb80, '?Open@MenuPage@@QAEXIM@Z', 'void', 'UI-35',
       _fbi_wrap(_page_normal), _page_open_trigger,
       'trigger: Open skips the delay of a previous page that does not exist', pops={obj(5) + 0x800 + 16 * 24: 0},
       own_reads=_fbi_own)


def _page_back(prev, found, delay):
    rg, args, ov, rets, data = _page(0, found)
    ov[obj(0) + 0xec] = P(prev)
    ov[obj(3) + 0xf4] = P(f32_(delay))
    return rg, args, ov, rets, data


acase2('MenuPage::Back', 'sh3exe', 0x004cebe0, '?Back@MenuPage@@UAEXXZ', 'void', 'UI-35',
       lambda: [_page_back(5, obj(3), 0.0), _page_back(5, obj(3), 1.5), _page_back(0, obj(3), 0.0)],
       trig([('a previous page id that names no page: returns, nothing read through NULL', _page_back(5, 0, 0.0),
              lambda r, o: returned(r) and not low_reads(r) and not calls_to(r, slot(obj(5), 23)))]),
       'trigger: Back returns when the previous page does not exist', pops={obj(5) + 0x800 + 16 * 23: 0})


# --------------------------------------------------------------------------- sh3.exe: SendGameMessage's result (SH3A-32)
SGM = '?SendGameMessage@@YAPAUsRuntimeInstance@@IHIIPAH@Z'
CMDLOG_ON = '?CmdLogOn@@YA_NXZ'
SGM_SENT = b'\x8b\x44\x24\x14\xc7\x00\x01\x00\x00\x00\x33\xc0\xc3'     # *result = 1, return 0 (cdecl)


def _sgm(found, garbage=0x1234):
    """g_pGame obj(0) (+0x50 the instance list obj(1)); FindByID answers obj(2) (vtable obj(3): Message slot 3
    answers 7) or 0; result -> obj(4) (0x5a5a5a5a before); ecx (1.4b's uninitialised r: push ecx) = garbage."""
    ov = {obj(0) + 0x50: P(obj(1)), obj(2): P(obj(3)), obj(4): P(0x5a5a5a5a)}
    ov.update(fake_vtable(obj(3), 8))
    return (regs(ecx=garbage), [0x3f000000, 0xaaaa1003, 0x200, 9, obj(4)] + [0] * 7, ov,
            {FIND_BY_ID_EXE: found, slot(obj(3), 3): 7}, [G_PGAME + (P(obj(0)),)])


def _sgm_normal():
    """our [Debug] CmdLogOn runs as code answering false, out of the call trace (1.4b has no such call)."""
    import emucheck
    emucheck.INTRINSICS[CMDLOG_ON] = b'\x33\xc0\xc3'
    emucheck.SILENT.add(CMDLOG_ON)
    return [_sgm(obj(2)), _sgm(obj(2), 0)]


def _sgm_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _sgm(0))
    finally:
        emucheck.INTRINSICS.pop(CMDLOG_ON, None)
        emucheck.SILENT.discard(CMDLOG_ON)
    return [('the object is missing: *result = 0 (1.4b: its uninitialised local, here 0x%x; %s)' % (
             wint(ro, obj(4)) & M if written(ro, obj(4)) else 0, ro['outcome']),
             returned(r) and written(r, obj(4)) == P(0) and r['regs']['eax'] == 0)]


acase2('SendGameMessage', 'sh3exe', 0x00402b50, SGM, 'ptr', 'SH3A-32', _sgm_normal, _sgm_trigger,
       'trigger: SendGameMessage stores 0 as the result when the object is missing',
       pops={obj(3) + 0x800 + 16 * 3: 12})


def _ccc(sent, garbage=0x1234):
    """g_pContactsMgr obj(0): GetClosest answers obj(1) (a contact) for every slot; GetTimeComprManager answers obj(2)
    (vtable obj(3): SetTimeCompr slot 7); SendGameMessage runs as code that sets *result = 1 (sent) or is a stub
    that leaves it (the panel page missing); ecx (1.4b's uninitialised `sent`: push ecx) = garbage."""
    import emucheck
    if sent:
        emucheck.INTRINSICS[SGM] = SGM_SENT
    else:
        emucheck.INTRINSICS.pop(SGM, None)
    ov = {obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3), 8))
    return (regs(ecx=garbage), [0] * 12, ov,
            {'?GetClosest@CContactsManager@@QAEPAUsUnitContact@@H@Z': obj(1),
             'imp:utils.dll!?GetTimeComprManager@@YAPAVITimeComprManager@@XZ': obj(2), SGM: 0},
            [CONTACTS_MGR + (P(obj(0)),)])


RSSM = '?ReduceShipSightedMode@hooks@cp@@YAHH@Z'


def _ccc_normal(pair):
    """our CommunityPatches hook ReduceShipSightedMode runs as code answering 1 (its value with the option off, 1.4b's
    constant), out of the call trace."""
    import emucheck
    emucheck.INTRINSICS[RSSM] = b'\xb8\x01\x00\x00\x00\xc3'
    emucheck.SILENT.add(RSSM)
    name_func(pair, 0x00402b50, SGM)
    name_func(pair, 0x004b2b30, '?GetClosest@CContactsManager@@QAEPAUsUnitContact@@H@Z')
    name_func(pair, 0x004b2b40, '?ClearClosest@CContactsManager@@QAEXH@Z')
    return [_ccc(1)]


def _ccc_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _ccc(0))
    finally:
        emucheck.INTRINSICS.pop(SGM, None)
        emucheck.INTRINSICS.pop(RSSM, None)
        emucheck.SILENT.discard(RSSM)
    return [('the panel page is missing (SendGameMessage leaves the result): no contact cleared (1.4b: %d of 5 '
             'cleared by its uninitialised local)' % len(calls_to(ro, 'ClearClosest')),
             returned(r) and not calls_to(r, 'ClearClosest') and len(calls_to(r, 'SendGameMessage')) == 5 and
             calls_to(ro, 'ClearClosest'))]


acase2('MisCmd::CheckClosestContacts', 'sh3exe', 0x005139f0, '?CheckClosestContacts@MisCmd@@QAEXXZ', 'void',
       'SH3A-32', _ccc_normal, _ccc_trigger,
       'trigger: a message the panel did not take clears no closest contact', pops={obj(3) + 0x800 + 16 * 7: 8})


# --------------------------------------------------------------------------- StateMachineCtl: SMActionInst::PlayAnim (MIS-44)
FIND_BY_ID_SMC = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _playanim(name):
    """SMActionInst obj(0): vtable obj(1) (GetAnimCtl slot 28 answers obj(3), IsAnimating slot 23 answers 0),
    m_pMachine +0x4c = obj(5) (vtable obj(6): GetClass slot 12 answers obj(7), GetNextStateIndex slot 9 answers 2),
    m_pObj +0x50 = obj(2) (renderControllers +0xa0 = obj(9)); FindByID answers the wrapper obj(10) (m_szState
    +0x90); the class obj(7) (vtable obj(8): GetStateData slot 11 answers 1); the control obj(3) (vtable obj(4):
    Message slot 3); the name at obj(11)."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x4c: P(obj(5)) + P(obj(2)), obj(2) + 0xa0: P(obj(9)), obj(3): P(obj(4)),
          obj(5): P(obj(6)), obj(7): P(obj(8)), obj(10): bytes(0x200), obj(11): name + b'\0'}
    for v in (1, 4, 6, 8):
        ov.update(fake_vtable(obj(v), 32))
    return (regs(ecx=obj(0)), [obj(11), f32_(1.0), 0] + [0] * 9, ov,
            {FIND_BY_ID_SMC: obj(10), slot(obj(1), 28): obj(3), slot(obj(1), 23): 0, slot(obj(6), 12): obj(7),
             slot(obj(6), 9): 2, slot(obj(8), 11): 1})


GET_TC = 'imp:utils.dll!?GetTimeCompr@@YAMW4E_TimeCompr@@@Z'


def _pa_normal():
    """GetTimeCompr runs as code answering 1.0 (fld1): TimeStopped is false on both sides."""
    import emucheck
    emucheck.INTRINSICS[GET_TC] = b'\xd9\xe8\xc3'
    return [_playanim(b'Idle'), _playanim(b''), _playanim(b'b' * 63)]


def _pa_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS[GET_TC] = b'\xd9\xe8\xc3'
    try:
        ro, r = run2(pair, f, _playanim(b'a' * 100))
    finally:
        emucheck.INTRINSICS.pop(GET_TC, None)
    st = obj(10) + 0x90
    return [('an animation name of 100 characters: 63 of them and the terminator in the 64-byte debug text, nothing '
             'past it (1.4b: %d bytes past it; %s)' % (sum(1 for a in ro['writes'] if st + 64 <= a < st + 0x100),
                                                        ro['outcome']),
             returned(r) and written(r, st + 63, 1) == b'\0' and written(r, st, 63) == b'a' * 63 and
             not any(st + 64 <= a < st + 0x100 for a in r['writes']) and
             any(st + 64 <= a < st + 0x100 for a in ro['writes']))]


acase2('SMActionInst::PlayAnim', 'statemachinectl', 0x10002ee0, '?PlayAnim@SMActionInst@@UAE_NPADM_N@Z', 'bool',
       'MIS-44', _pa_normal, _pa_trigger,
       'trigger: the wrapper\'s debug state text takes 63 characters at most',
       pops={obj(4) + 0x800 + 16 * 3: 12, obj(8) + 0x800 + 16 * 11: 4},
       own_reads=[(obj(11) + 63, obj(11) + 64)])     # (a 63-character name: ours stops at the limit, not at its NUL)


# --------------------------------------------------------------------------- sh3.exe: MenuItem::~MenuItem (UI-13)
MENU_HOVER = '?g_MenuHover_m5@@3PAVMenuItem@@A'
MENU_TIP = '?g_MenuTipControl_z5@@3PAVMenuControl@@A'
MENU_INPUT = '?g_MenuInput@@3VCMenuInput@@A'
MI_VTABLES = ((0x0052cae8, '??_7MenuItem@@6BsRefTarget@@@'), (0x0052c998, '??_7MenuMaterials@@6B@'),
              (0x0052c97c, '??_7MenuText@@6B@'))     # (1.4b's vtables the destructor stores, named as ours)


def _midtor(pair, hover=0, tip=0, modal=0, prev=0, focus=0):
    """MenuItem obj(0) (no children: +0x50 0); our menu pointers (the UI-13 set: the hover item, the tip control,
    g_MenuInput's modal +0xae4 / previous modal +0xae8) and the focus = this or obj(9)."""
    inp = ours(pair, MENU_INPUT)[0]
    v = lambda x: P(obj(0) if x else obj(9))
    return (regs(ecx=obj(0)), [0] * 12, {obj(0) + 0x50: P(0)}, {},
            [(None, MENU_HOVER, v(hover)), (None, MENU_TIP, v(tip)), (None, inp + 0xae4, v(modal)),
             (None, inp + 0xae8, v(prev)), MENU_FOCUS + (v(focus),)])


_mi_own = []


def _midtor_normal(pair):
    for va, sym in MI_VTABLES:
        name_func(pair, va, sym)
    name_func(pair, 0x004cc5d0, '?Free@MenuMaterials@@QAEXXZ')
    inp = ours(pair, MENU_INPUT)[0]
    _mi_own[:] = [(a, a + 4) for a in ours(pair, MENU_HOVER, MENU_TIP)] + [(inp + 0xae4, inp + 0xaec)]
    return [_midtor(pair), _midtor(pair, focus=1)]


def _midtor_trigger(pair, f):
    out = []
    inp = ours(pair, MENU_INPUT)[0]
    hv, tp = ours(pair, MENU_HOVER, MENU_TIP)
    for kw, at, desc in ((dict(hover=1), hv, 'the hover item'), (dict(tip=1), tp, 'the tip control'),
                         (dict(prev=1), inp + 0xae8, 'the previous modal item')):
        ro, r = run2(pair, f, _midtor(pair, **kw))
        out.append(('a deleted item that is still %s: that pointer is cleared (1.4b: left)' % desc,
                    returned(r) and written(r, at) == P(0) and written(ro, at) is None))
    ro, r = run2(pair, f, _midtor(pair, modal=1))
    out.append(('a deleted item that is still the modal item: the modal state is restored (RestoreModal) and the '
                'pointer cleared', returned(r) and len(calls_to(r, 'RestoreModal')) == 1 and
                written(r, inp + 0xae4) == P(0) and not calls_to(ro, 'RestoreModal')))
    return out


acase2('MenuItem::~MenuItem', 'sh3exe', 0x004ccc80, '??1MenuItem@@UAE@XZ', 'void', 'UI-13', _midtor_normal,
       _midtor_trigger, 'trigger: a deleted menu item leaves no hover, tip or modal pointer to itself',
       own_reads=_mi_own, own_statics=[MENU_HOVER, MENU_TIP])


PB_VTABLES = ((0x00520eb8, '??_7CMenuProgressBar@@6BsRefTarget@@@'),
              (0x00520eb0, '??_7CMenuProgressBar@@6BMenuMaterials@@@'),
              (0x00520e94, '??_7CMenuProgressBar@@6BMenuText@@@'))     # (1.4b's, named as ours)


def _pb_copy(text, border=3):
    """the copy obj(0) of obj(1): its caption m_charText +0xf4 -> obj(2) (None: NULL), m_border +0xf8 (the copy's
    +0xf8 holds the same value before: our copy of it keeps the byte); EngAlloc answers obj(3)."""
    ov = {obj(1) + 0xf4: P(obj(2) if text is not None else 0) + P(border), obj(0) + 0xf8: P(border),
          obj(3): bytes(0x40)}
    if text is not None:
        ov[obj(2)] = text + b'\0'
    return regs(ecx=obj(0)), [obj(1), obj(9)] + [0] * 10, ov, {ENG_ALLOC: obj(3)}


def _pb_copy_normal(pair):
    for va, sym in PB_VTABLES:
        name_func(pair, va, sym)
    name_func(pair, 0x004cecb0, '??0MenuStaticBmp@@QAE@AAV0@PAVMenuItem@@@Z')
    return [_pb_copy(b'Hull'), _pb_copy(b''), _pb_copy(b'x' * 24)]


def _pb_copy_trigger(pair, f):
    out = []
    ro, r = run2(pair, f, _pb_copy(b'c' * 40))
    out.append(('a 40-character caption: the copy gets a 41-byte buffer (1.4b: 25 bytes, strcpy past it)',
                returned(r) and alloc_size(r) == 41 and alloc_size(ro) == 0x19 and written(r, obj(3) + 40, 1) == b'\0'))
    ro, r = run2(pair, f, _pb_copy(None, 7))
    out.append(('a source without caption: the copy gets an empty one (1.4b: NULL, the m_rgb copy loop runs past '
                'm_rgb and copies the source pointer)', returned(r) and alloc_size(r) == 1 and
                written(r, obj(0) + 0xf4) == P(obj(3)) and written(r, obj(3), 1) == b'\0' and
                written(ro, obj(0) + 0xf4) == P(0)))
    return out


acase2('CMenuProgressBar::CMenuProgressBar (copy)', 'sh3exe', 0x0044a1a0,
       '??0CMenuProgressBar@@QAE@AAV0@PAVMenuItem@@@Z', 'ptr', 'SH3A-17', _pb_copy_normal, _pb_copy_trigger,
       'trigger: the copy constructor sizes the caption and gives a missing one an empty caption',
       own_reads=[(obj(0) + 0xf8, obj(0) + 0xfc), (obj(1) + 0xf8, obj(1) + 0xfc)])


def _pb_new(text):
    """CMenuProgressBar(parent obj(9), name obj(8), id 5, colours, value, horizontal, dir, text obj(2) or NULL,
    tint, border 2); EngAlloc answers obj(3)."""
    ov = {obj(8): b'Bar\0', obj(3): bytes(0x40)}
    if text is not None:
        ov[obj(2)] = text + b'\0'
    fl = [f32_(v) for v in (0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7)]
    return (regs(ecx=obj(0)), [obj(9), obj(8), 5] + fl + [1, 0, obj(2) if text is not None else 0] +
            [f32_(1.0)] * 3 + [2], ov, {ENG_ALLOC: obj(3)})


def _pb_new_normal(pair):
    for va, sym in PB_VTABLES:
        name_func(pair, va, sym)
    name_func(pair, 0x004cec40, '??0MenuStaticBmp@@QAE@PAVMenuItem@@PBDI@Z')
    name_func(pair, 0x004cc320, '?SetBitmap@MenuMaterials@@UAEXHPADIIIMMMM@Z')
    name_func(pair, 0x0051da7c, '??_C@_00CNPNBAHC@?$AA@')     # (the empty string SetBitmap gets)
    return [_pb_new(b'Hull'), _pb_new(b''), _pb_new(b'x' * 24)]


def _pb_new_trigger(pair, f):
    out = []
    ro, r = run2(pair, f, _pb_new(b'c' * 40))
    out.append(('a 40-character caption: a 41-byte buffer (1.4b: 25 bytes, strcpy past it)',
                returned(r) and alloc_size(r) == 41 and alloc_size(ro) == 0x19 and written(r, obj(3) + 40, 1) == b'\0'))
    ro, r = run2(pair, f, _pb_new(None))
    out.append(('no caption: an empty one (1.4b: m_charText left unset)', returned(r) and alloc_size(r) == 0x19 and
                written(r, obj(0) + 0xf4) == P(obj(3)) and written(r, obj(3), 1) == b'\0' and
                written(ro, obj(0) + 0xf4) is None))
    return out


acase2('CMenuProgressBar::CMenuProgressBar', 'sh3exe', 0x00449fe0,
       '??0CMenuProgressBar@@QAE@PAVMenuItem@@PBDIMMMMMMM_N21MMMH@Z', 'ptr', 'SH3A-17', _pb_new_normal,
       _pb_new_trigger, 'trigger: the constructor sizes the caption and gives a missing one an empty caption')


def _qanim(name, tail=0):
    """CQueuedAnim obj(0) appended to the list whose head cell is obj(1) (tail: one entry obj(2) there, next +4);
    the name at obj(3) (None: NULL)."""
    ov = {obj(1): P(obj(2) if tail else 0), obj(2) + 4: P(0), obj(0): bytes(0x60)}
    if name is not None:
        ov[obj(3)] = name + b'\0'
    return regs(ecx=obj(0)), [obj(3) if name is not None else 0, obj(1), f32_(1.5), 1] + [0] * 8, ov


def _qanim_normal(pair):
    name_func(pair, 0x100067ac, '??_7CQueuedAnim@@6B@')
    return [_qanim(b'Walk'), _qanim(b'Run', 1), _qanim(None), _qanim(b'c' * 63)]


acase2('CQueuedAnim::CQueuedAnim', 'statemachinectl', 0x10002cf0, '??0CQueuedAnim@@QAE@PADPAPAUsAutoList@@M_N@Z',
       'ptr', 'MIS-44', _qanim_normal,
       trig([('a queued animation name of 100 characters: 63 of them and the terminator in m_szName (64 bytes), '
              'nothing past it', _qanim(b'q' * 100),
              lambda r, o: returned(r) and written(r, obj(0) + 0xc + 63, 1) == b'\0' and
              written(r, obj(0) + 0x4c) == P(f32_(1.5)) and written(r, obj(0) + 0x50, 1) == b'\1' and
              not any(obj(0) + 0x51 <= a < obj(0) + 0x100 for a in r['writes']) and
              written(o, obj(0) + 0x4c) == b'qqqq')]),     # (1.4b: the name runs over m_fSpeed and on)
       'trigger: the queued name takes 63 characters at most',
       own_reads=[(obj(3) + 63, obj(3) + 64)])


# --------------------------------------------------------------------------- sh3.exe: the map pages without their map view (GB-10)
ATK = ('CPageAttackMap', 0x10c, 0x108)      # (class, m_map, m_resetMap)
NAV = ('CPageNavigationMap', None, None)


def _mappage(mp, mapv=1, reset=0, state=1, extra=None):
    """the page obj(0): vtable obj(1) (Show slot 13, FindByID slot 21 answers obj(4): no children), m_state +0x8c,
    m_map at mp[1] = obj(2) or 0 (vtable obj(3)), m_resetMap mp[2]; GetMapView answers obj(2) or 0."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x8c: P(state), obj(2): P(obj(3)), obj(4) + 0x50: P(0)}
    if mp[1] is not None:
        ov[obj(0) + mp[1]] = P(obj(2) if mapv else 0)
        ov[obj(0) + mp[2]] = bytes([reset])
    ov.update(extra or {})
    for v in (1, 3):
        ov.update(fake_vtable(obj(v), 40))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'?GetMapView@@YAPAVCMapView@@H@Z': obj(2) if mapv else 0, slot(obj(1), 21): obj(4)})


MAP_POPS = {obj(1) + 0x800 + 16 * 13: 12, obj(1) + 0x800 + 16 * 21: 12, obj(3) + 0x800 + 16 * 3: 0,
            obj(3) + 0x800 + 16 * 11: 0}


def _ra_normal(ova, cls, mp):
    def run(pair):
        name_callees(pair, ova, '?ResetAlpha@%s@@UAEXXZ' % cls)
        return [_mappage(mp), _mappage(mp, reset=1)] if mp[1] is not None else [_mappage(mp)]
    return run


def _ra_trigger(mp):
    def run(pair, f):
        ro, r = run2(pair, f, _mappage(mp, 0, 1))
        return [('Maps.cfg without the map view (GetMapView 0): returns after it, nothing called through NULL '
                 '(1.4b: %s)' % ro['outcome'], returned(r) and not low_reads(r) and
                 not any(slot(obj(3), k) in c['callee'] for c in r['calls'] for k in range(40)) and
                 any('GetMapView' in x for x in r['calls'][-1]['callee']))]
    return run


acase2('CPageAttackMap::ResetAlpha', 'sh3exe', 0x00474030, '?ResetAlpha@CPageAttackMap@@UAEXXZ', 'void', 'GB-10',
       _ra_normal(0x00474030, ATK[0], ATK), _ra_trigger(ATK),
       'trigger: ResetAlpha returns without the map view', pops=MAP_POPS)
NAV = ('CPageNavigationMap', 0x10c, 0x108)
acase2('CPageNavigationMap::ResetAlpha', 'sh3exe', 0x00473890, '?ResetAlpha@CPageNavigationMap@@UAEXXZ', 'void',
       'GB-10', _ra_normal(0x00473890, NAV[0], NAV), _ra_trigger(NAV),
       'trigger: ResetAlpha returns without the map view', pops=MAP_POPS)


def _msg(mp, msg, a, mapv=1):
    rg, args, ov, rets = _mappage(mp, mapv)
    return rg, [msg, a, 0] + [0] * 9, ov, rets


def _msg_normal(ova, mp):
    def run(pair):
        name_callees(pair, ova, '?Message@%s@@UAEHHII@Z' % mp[0])
        return [_msg(mp, 0x1234, 0), _msg(mp, 0xaaaa0022, 0x46), _msg(mp, 0xaaaa0022, 0x47),
                _msg(mp, 0xaaaa0022, 0x99), _msg(mp, 0x1234, 0, 0)]
    return run


def _msg_trigger(mp):
    def run(pair, f):
        ro, r = run2(pair, f, _msg(mp, 0xaaaa0022, 0x46, 0))
        return [('no map view, the zoom-in key: the message goes to MenuGroup::Message only, nothing through NULL '
                 '(1.4b: %s)' % ro['outcome'], returned(r) and not low_reads(r) and len(r['calls']) == 1 and
                 calls_to(r, 'Message@MenuGroup'))]
    return run


for _ova, _mp in ((0x004742e0, ATK), (0x00473aa0, NAV)):
    acase2('%s::Message' % _mp[0], 'sh3exe', _ova, '?Message@%s@@UAEHHII@Z' % _mp[0], 'int', 'GB-10',
           _msg_normal(_ova, _mp), _msg_trigger(_mp), 'trigger: Message hands everything on without the map view',
           own_reads=[(obj(0) + 0x10c, obj(0) + 0x110)],     # (the fix's test of m_map)
           pops={**MAP_POPS, obj(3) + 0x800 + 16 * 23: 12})


def _act(mp, state=1, mapv=1):
    rg, args, ov, rets = _mappage(mp, mapv, 0, state)
    return rg, [f32_(0.05)] + [0] * 11, ov, rets


def _act_normal(ova, mp):
    def run(pair):
        name_callees(pair, ova, '?Action@%s@@UAEXM@Z' % mp[0])
        return [_act(mp, 0), _act(mp, 0, 0), _act(mp)]
    return run


def _act_trigger(mp):
    def run(pair, f):
        ro, r = run2(pair, f, _act(mp, 1, 0))
        return [('no map view, the page active: MenuPage::Action only, nothing through NULL (1.4b: %s)' %
                 ro['outcome'], returned(r) and not low_reads(r) and len(r['calls']) == 1 and
                 calls_to(r, 'Action@MenuPage'))]
    return run


for _ova, _mp in ((0x004745d0, ATK), (0x00473ec0, NAV)):
    acase2('%s::Action' % _mp[0], 'sh3exe', _ova, '?Action@%s@@UAEXM@Z' % _mp[0], 'void', 'GB-10',
           _act_normal(_ova, _mp), _act_trigger(_mp), 'trigger: Action does only the page part without the map view',
           own_reads=[(obj(0) + 0x10c, obj(0) + 0x110)],
           pops={**MAP_POPS, obj(3) + 0x800 + 16 * 7: 0, obj(3) + 0x800 + 16 * 20: 12, obj(3) + 0x800 + 16 * 4: 4,
                 obj(3) + 0x800 + 16 * 25: 4})


# --------------------------------------------------------------------------- sh3.exe: map tools with an unpaired point (UI-21)
def _mtload(name, n):
    """CMapTool obj(0): vtable obj(3) (AddPoint slot 2), m_name +4; the ini obj(1): vtable obj(2)
    (GetPrivateProfileInt slot 10 answers n, GetPrivateProfileStringPtr slot 8 answers obj(5))."""
    ov = {obj(0): P(obj(3)), obj(0) + 4: name + b'\0', obj(1): P(obj(2)), obj(5): b'1,2,3\0'}
    for v in (2, 3):
        ov.update(fake_vtable(obj(v), 16))
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {slot(obj(2), 10): n, slot(obj(2), 8): obj(5)})


PT_FMT = '??_C@_04NKIENKEK@Pt?$CFd?$AA@'


def _mtload_normal(pair):
    for va, sym in ((0x005294d0, '??_C@_08BGKIJPLO@PointsNb?$AA@'), (0x0051da7c, '??_C@_00CNPNBAHC@?$AA@'),
                    (0x005294c8, PT_FMT)):
        name_func(pair, va, sym)
    return [_mtload(b'Ruler', 2), _mtload(b'Range', 4), _mtload(b'Marks', 3), _mtload(b'ruler', 0)]


acase2('CMapTool::Load', 'sh3exe', 0x004aa540, '?Load@CMapTool@@UAEXPAVCIniFile@@@Z', 'void', 'UI-21',
       _mtload_normal,
       trig([('a ruler with an odd PointsNb (3): its pairs only, 2 points loaded (1.4b: 3, the last unpaired)',
              _mtload(b'Ruler', 3), lambda r, o: returned(r) and len(calls_to(r, slot(obj(3), 2))) == 2 and
              len(calls_to(o, slot(obj(3), 2))) == 3),
             ('a range tool ("range", any case) with 5: 4 points', _mtload(b'range', 5),
              lambda r, o: returned(r) and len(calls_to(r, slot(obj(3), 2))) == 4)]),
       'trigger: the ruler and range tools load whole pairs only',
       follow=[(None, '?StabIEq@@YAHPBD0@Z')], own_reads=[(obj(0) + 4, obj(0) + 0x24)],     # (the name compare)
       pops={obj(2) + 0x800 + 16 * 10: 12, obj(2) + 0x800 + 16 * 8: 12, obj(3) + 0x800 + 16 * 2: 4})


def _mtdraw(npts, m30=0):
    """CMapRuler / CMapRange obj(0): vtable obj(3), m_points +0x24 -> points obj(4 + i) (next +4, m_obj +0xc ->
    obj(10) with x +8, z +0x10: all at the same place, so no line is drawn), m_30 +0x30, m_pending +0x40 0;
    off obj(1), scale obj(2) (1, 1)."""
    ov = {obj(0): P(obj(3)), obj(0) + 0x24: P(obj(4) if npts else 0), obj(0) + 0x30: P(m30), obj(0) + 0x40: P(0),
          obj(1): P(f32_(0.0)) * 2, obj(2): P(f32_(1.0)) * 2, obj(10): bytes(0x20)}
    for i in range(npts):
        ov[obj(4 + i) + 4] = P(obj(5 + i) if i + 1 < npts else 0)
        ov[obj(4 + i) + 0xc] = P(obj(10))
    ov.update(fake_vtable(obj(3), 16))
    return (regs(ecx=obj(0)), [obj(9), f32_(5.0), f32_(5.0), obj(1), obj(2), f32_(1000.0), 1] + [0] * 5, ov)


def _mtdraw_trigger(pair, f):
    ro, r = run2(pair, f, _mtdraw(1))
    out = [('one unpaired point: no pair drawn, nothing read through its missing partner (1.4b: %s)' % ro['outcome'],
            returned(r) and not low_reads(r) and o_fault(ro))]
    ro, r = run2(pair, f, _mtdraw(3))
    out.append(('three points: the first pair only, the unpaired last one skipped (1.4b: %s)' % ro['outcome'],
                returned(r) and not low_reads(r) and o_fault(ro)))
    return out


def o_fault(o):
    return o['outcome'] != 'return'


for _ova, _cls in ((0x004ab710, 'CMapRuler'), (0x004abb80, 'CMapRange')):
    acase2('%s::Draw' % _cls, 'sh3exe', _ova, '?Draw@%s@@UAEXPAUsCamera@@MMPAM1M_N@Z' % _cls, 'void', 'UI-21',
           (lambda o, c: lambda pair: (name_callees(pair, o, '?Draw@%s@@UAEXPAUsCamera@@MMPAM1M_N@Z' % c),
                                       [_mtdraw(0), _mtdraw(2), _mtdraw(4), _mtdraw(2, 1)])[1])(_ova, _cls),
           _mtdraw_trigger, 'trigger: Draw stops before an unpaired last point')


# --------------------------------------------------------------------------- MessageNet: CIDManager::ReleaseID (GA-10)
def _relid(idn, world=0, nxt=0xfffe, last=0xffff, n=8):
    """CIDManager obj(0): m_firstFree +8 -> obj(6), m_lastFree +0x18 -> obj(7) (u16 per world), m_tables +0x2c /
    +0x30 (one world: obj(2), the table: data +4 = obj(3), end +8; entries of 8 bytes: next u16 +0, obj +4),
    m_worlds +0x44 -> obj(4) (8 bytes a world: empty +0, count +4); entry 2's next = nxt."""
    ent = b''.join(P(nxt if i == 2 else 0xfffe) + P(obj(9)) for i in range(n))
    ov = {obj(0) + 8: P(obj(6)), obj(0) + 0x18: P(obj(7)), obj(0) + 0x2c: P(obj(1)) + P(obj(1) + 4),
          obj(0) + 0x44: P(obj(4)), obj(1): P(obj(2)), obj(2) + 4: P(obj(3)) + P(obj(3) + 8 * n), obj(3): ent,
          obj(4): P(0) + P(5), obj(6): struct.pack('<H', 0xffff), obj(7): struct.pack('<H', last)}
    return regs(ecx=obj(0)), [idn | world << 16] + [0] * 11, ov


def _no_mgr_writes(r):
    return not any(obj(0) <= a < obj(10) for a in r['writes'])


acase2('CIDManager::ReleaseID', 'messagenet', 0x10001df0, '?ReleaseID@CIDManager@MsgNet@@UAEXUSIDNet@2@@Z', 'void',
       'GA-10', lambda: [_relid(2), _relid(2, last=5), _relid(0xffff), _relid(2, 0xff)],
       trig([('an id released a second time (its entry already free): nothing changed (1.4b: linked into the free '
              'list again, the world count decremented again)', _relid(2, nxt=0xffff, last=2),
              lambda r, o: returned(r) and _no_mgr_writes(r) and not _no_mgr_writes(o)),
             ('an id past the world\'s table: nothing written', _relid(9),
              lambda r, o: returned(r) and _no_mgr_writes(r) and not _no_mgr_writes(o)),
             ('a world past the tables: nothing read or written there', _relid(2, 3),
              lambda r, o: returned(r) and _no_mgr_writes(r))]),
       'trigger: ReleaseID changes nothing for an id that is not in use',
       own_reads=[(obj(0) + 0x30, obj(0) + 0x34), (obj(2) + 8, obj(2) + 12), (obj(3), obj(3) + 0x40)])     # (the
#        fix's bounds and in-use tests)


def _nsync(nil=0, editing=0, idv=7, mach=0):
    """CPageNetSync obj(0): vtable obj(1) (Show slot 13), m_editing +0x115, m_id +0x116 (id 7, machine 0); the
    default ID manager obj(2) (vtable obj(3): ReleaseID slot 0, SetCrtWorld slot 5 answers 0); IsNil answers nil."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x115: bytes([editing]) + struct.pack('<HB', idv, mach), obj(2): P(obj(3))}
    for v in (1, 3):
        ov.update(fake_vtable(obj(v), 16))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ': obj(2),
             'imp:MessageNet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ': obj(2),
             'imp:messagenet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ': nil,
             'imp:MessageNet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ': nil, slot(obj(3), 5): 0})


acase2('CPageNetSync::Refresh', 'sh3exe', 0x00485420, '?Refresh@CPageNetSync@@UAEXXZ', 'void', 'GA-10',
       lambda pair: (name_callees(pair, 0x00485420, '?Refresh@CPageNetSync@@UAEXXZ'),
                     [_nsync(1), _nsync(0, 0, 0xffff, 0xff)])[1],     # (released: the fix's store, the nil
#                     value again, is the trigger's)
       trig([('the sync ID is released: it is set nil after the release, so a second Refresh does not release it '
              'again (1.4b: kept)', _nsync(),
              lambda r, o: returned(r) and len(calls_to(r, slot(obj(3), 0))) == 1 and
              written(r, obj(0) + 0x116, 3) == b'\xff\xff\xff' and written(o, obj(0) + 0x116, 3) is None)]),
       'trigger: Refresh clears the ID it released', own_reads=[(obj(0) + 0x116, obj(0) + 0x119)],
       pops={obj(1) + 0x800 + 16 * 13: 12, obj(3) + 0x800: 4, obj(3) + 0x800 + 16 * 5: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageMuseum, an empty unit list (SH3B-16)
def _museum(nunits, unit=0, date=19410315):
    """CPageMuseum obj(0): m_yearList +0x11c = obj(5) (vtable obj(6): AddItem slot 39), m_sides +0x128 -> obj(1)
    (side 0 = obj(2)), m_curSide +0x12c 0, m_category +0x134 1, m_unit +0x138; the side's rosters +0x14 + 16 cat
    (data, size): data obj(3) -> rosters obj(4) (appearance date +0x10)."""
    ov = {obj(0) + 0x11c: P(obj(5)), obj(0) + 0x128: P(obj(1)) + P(0), obj(0) + 0x134: P(1) + P(unit & M),
          obj(1): P(obj(2)), obj(2) + 0x24: P(obj(3)) + P(nunits), obj(3): P(obj(4)) * 4, obj(4) + 0x10: P(date),
          obj(5): P(obj(6))}
    ov.update(fake_vtable(obj(6), 48))
    return regs(ecx=obj(0)), [0] * 12, ov


def _museum_normal(pair):
    name_func(pair, 0x0051e67c, '??_C@_02DPKJAMEF@?$CFd?$AA@')
    return [_museum(1), _museum(4, 3, 19380101), _museum(2, 1, 19450101)]


acase2('CPageMuseum::FillYears', 'sh3exe', 0x00468060, '?FillYears@CPageMuseum@@QAEXXZ', 'void', 'SH3B-16',
       _museum_normal,
       trig([('a side without units in the selected list (m_unit 0, size 0): no years, nothing read past the list',
              _museum(0), lambda r, o: returned(r) and not r['calls'] and o['calls'] and
              not any(obj(3) <= k[0] < obj(3) + 0x10 for k in r['read_pcs'])),
             ('m_unit -1: nothing', _museum(2, -1), lambda r, o: returned(r) and not r['calls'])]),
       'trigger: FillYears does nothing without a selected unit in the list',
       own_reads=[(obj(2) + 0x28, obj(2) + 0x2c)], pops={obj(6) + 0x800 + 16 * 39: 4},
       partial='ShowUnit (0x467b40, 0x3f0 bytes): the same bounds test at its start, before it copies a mission '
               'template unit (FindPlatform, the unit constructors, the scene); a fake for that path is far larger '
               'than the test it reaches')


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::Refresh (GA-16)
DROP_CLEARS = b'\xc6\x81\xf4\x06\x00\x00\x00\xc2\x0c\x00'     # the drop handler: m_bDragging = 0, ret 0xc


def _torp_ref(drag):
    """CPageTorpedo obj(0): vtable obj(1) (Message slot 3: the drop handler; Show slot 13, Back slot 31), the info
    items +0x204 / +0x208 / +0x20c / +0x360 = obj(2), m_bDragging +0x6f4."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x204: P(obj(2)) * 3, obj(0) + 0x360: P(obj(2)), obj(0) + 0x6f4: bytes([drag])}
    ov.update(fake_vtable(obj(1), 40))
    return regs(ecx=obj(0)), [0] * 12, ov


def _torp_normal():
    """the drop handler (Message slot 3) runs as code that clears the flag, as the stock handler does when it
    finishes the drop; the trigger's handler is a stub that leaves it (reset there)."""
    import emucheck
    emucheck.INTRINSICS[slot(obj(1), 3)] = DROP_CLEARS
    return [_torp_ref(0), _torp_ref(1)]


def _torp_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(slot(obj(1), 3), None)
    ro, r = run2(pair, f, _torp_ref(1))
    return [('closed while dragging, the drop handler leaves the flag set: it is cleared (1.4b: left set)',
             returned(r) and written(r, obj(0) + 0x6f4, 1) == b'\0' and written(ro, obj(0) + 0x6f4, 1) is None)]


acase2('CPageTorpedo::Refresh', 'sh3exe', 0x00410000, '?Refresh@CPageTorpedo@@UAEXXZ', 'void', 'GA-16',
       lambda pair: (name_func(pair, 0x004ceb50, '?Refresh@MenuPage@@UAEXXZ'), _torp_normal())[1], _torp_trigger,
       'trigger: Refresh ends a drag even when the drop handler did not',
       pops={obj(1) + 0x800 + 16 * 3: 12, obj(1) + 0x800 + 16 * 13: 12})


# --------------------------------------------------------------------------- sh3.exe: CMenuInput cursors (UI-06)
SHOW_CURSOR = (0x00565541, '?g_MenuShowCursor_i4@@3_NA')


def _cursor(cur=1, mat=1, tex=1, show=1):
    """CMenuInput obj(0): m_cursor[16] +0xa00 (cursor 1 = obj(1) or 0: textures[0] +0x50 = obj(2) or 0, width
    +0x28 32, height +0x2c 32), hotspots +0xa40, m_curCursor +0xac0, mouse +0xac4 / +0xac8."""
    ov = {obj(0) + 0xa00: P(0) + P(obj(1) if mat else 0) + P(0) * 14, obj(0) + 0xa40: P(3) * 32,
          obj(0) + 0xac0: P(cur & M) + P(100) + P(200), obj(1) + 0x50: P(obj(2) if tex else 0),
          obj(2) + 0x28: P(32) + P(32)}
    return regs(ecx=obj(0)), [obj(9)] + [0] * 11, ov, {}, [SHOW_CURSOR + (b'\x01' if show else b'\0',)]


acase2('CMenuInput::DrawCursor', 'sh3exe', 0x004ca1f0, '?DrawCursor@CMenuInput@@QAEXPAUsCamera@@@Z', 'void', 'UI-06',
       lambda pair: (name_callees(pair, 0x004ca1f0, '?DrawCursor@CMenuInput@@QAEXPAUsCamera@@@Z'),
                     [_cursor(), _cursor(show=0), _cursor(0, show=0)])[1],
       trig([('the current cursor was not loaded (no material): nothing drawn, nothing read through NULL',
              _cursor(1, 0), lambda r, o: returned(r) and not r['calls'] and not low_reads(r)),
             ('its material has no texture: nothing drawn', _cursor(1, 1, 0),
              lambda r, o: returned(r) and not r['calls'] and not low_reads(r)),
             ('m_curCursor past the 16 cursors (20): nothing read past the array', _cursor(20),
              lambda r, o: returned(r) and not r['calls'] and
              not any(obj(0) + 0xa40 <= k[0] < obj(0) + 0xac0 for k in r['read_pcs']))]),
       'trigger: DrawCursor draws nothing without a loaded cursor')


def _cstr(side, va, n=300):
    try:
        b = side.image_bytes[va - side.lo:va - side.lo + n]
    except Exception:
        return None
    z = b.find(b'\0')
    s = b[:z] if z >= 0 else None
    return s if s is not None and all(32 <= c < 127 for c in s) else None


def _push_imms(side, va):
    import capstone
    b = side.image_bytes[va - side.lo:side.extent(va) - side.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(b, va):
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_IMM and side.lo <= (op.imm & M) < side.lo + len(side.image_bytes):
                out.append(op.imm & M)
    return out


def name_strings(pair, ova, sym):
    """1.4b's string constants used by ova get the names of ours with the same text (used by sym)."""
    names = {}
    for n, a in pair.new.by_name.items():
        names.setdefault(a, n)
    mine = {}
    for a in _push_imms(pair.new, pair.new.by_name[sym]):
        s = _cstr(pair.new, a)
        if s is not None and a in names:
            mine.setdefault(s, names[a])
    for a in _push_imms(pair.orig, ova):
        s = _cstr(pair.orig, a)
        if s in mine:
            name_func(pair, a, mine[s])


LC_SYM = '?LoadCursors@CMenuInput@@QAEXXZ'
SPRINTF_IMP = 'imp:msvcr71.dll!sprintf'


def _lcur(found, name=b'Arrow'):
    """one cursor (GetPrivateProfileIntA answers 1), its Name obj(3); sscanf answers 0 and _strcmpi `found` ?
    0 : 1 (0: the name matches the first code cursor); sprintf a silent no-op in the normal runs (the formats are
    the fix's change: the trigger looks at them); EngAlloc answers obj(4)."""
    ov = {obj(3): name + b'\0', obj(4): bytes(0x80), obj(0): P(obj(5)) + bytes(0xafc)}
    ov.update(fake_vtable(obj(5), 8))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': 1,
             'imp:filemanager.dll!?GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z': obj(3),
             'imp:msvcr71.dll!sscanf': 0, 'imp:msvcr71.dll!_strcmpi': 0 if found else 1, ENG_ALLOC: obj(4)})


def _lcur_normal(pair):
    import emucheck
    name_strings(pair, 0x004caa00, LC_SYM)
    name_callees(pair, 0x004caa00, LC_SYM)
    name_func(pair, 0x00526640, '??_SsMaterial@@6B@')     # (the cursor material's vtable)
    emucheck.INTRINSICS[SPRINTF_IMP] = b'\xc3'
    emucheck.SILENT.add(SPRINTF_IMP)
    # EngAlloc answers obj(4) out of the call trace: its __LINE__ argument differs (106 / 104)
    emucheck.INTRINSICS[ENG_ALLOC] = b'\xb8' + P(obj(4)) + b'\xc3'
    emucheck.SILENT.add(ENG_ALLOC)
    # (the unknown-cursor path only in the trigger: the format pointer the fix changes stays on the stack as a
    # third "argument" of WriteMessage, which the call compare would report)
    return [_lcur(1), _lcur(1, b'')]


def _lcur_trigger(pair, f):
    import emucheck
    for k in (SPRINTF_IMP, ENG_ALLOC):
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)
    out = []
    for found, want, size in ((0, b'%.6s', 64), (1, b'%.231s', 256)):
        ro, r = run2(pair, f, _lcur(found, b'n' * 300))
        fm = [_cstr(pair.new, c['args'][1]) for c in calls_to(r, 'sprintf')[1:]]
        fo = [_cstr(pair.orig, c['args'][1]) for c in calls_to(ro, 'sprintf')[1:]]
        out.append(('a cursor name of 300 characters, %s: the text is formatted with %s, so it fits the %d-byte '
                    'buffer (1.4b: %s)' % ('unknown to the code' if not found else 'a known cursor', want.decode(),
                                           size, fo), returned(r) and len(fm) == 1 and fm[0] and want in fm[0] and
                    fo and b'%s' in fo[0]))
    return out


acase2('CMenuInput::LoadCursors', 'sh3exe', 0x004caa00, LC_SYM, 'void', 'UI-06', _lcur_normal, _lcur_trigger,
       'trigger: the cursor messages and file names are formatted with bounded %s',
       partial='sprintf itself does not run in the emulator (a stub): the case checks the formats it gets; that '
               '%.6s / %.231s keep the text inside 64 / 256 bytes is the CRT\'s precision rule')


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::UpdateEventTriggers (MIS-20)
FIND_TRIG = ('?FindTriggerByName@CMission@@QAEPAVCTrigger@@PBD@Z',
             'imp:simdata.dll!?FindTriggerByName@CMission@@QAEPAVCTrigger@@PBD@Z')
FIND_TRIG_CODE = b'\x8b\x44\x24\x04\x8b\x40\x10\xc2\x04\x00'     # the name's object +0x10: its trigger (or 0)


def _evtrig(found, have=(), fired=0, triggered=(1, 1, 1)):
    """CEvent obj(0): trigger names +0x20 (data obj(1) -> name objects obj(2 + i), each +0x10 = its trigger obj(6 +
    i) or 0), count +0x24; m_bFired +0x2c; m_triggers +0x30 (data +0x34 = obj(9), size +0x38, capacity +0x3c 8)
    already holding `have`; the triggers' m_bTriggered +0x1c; g_pSim -> obj(10) (mission +0x7e4)."""
    n = len(found)
    ov = {obj(0) + 0x20: P(obj(1)) + P(n), obj(0) + 0x2c: bytes([fired]),
          obj(0) + 0x30: P(0) + P(obj(9)) + P(len(have)) + P(8), obj(1): b''.join(P(obj(2 + i)) for i in range(n)),
          obj(9): b''.join(P(obj(6 + i)) for i in have) + bytes(32)}
    for i in range(n):
        ov[obj(2 + i)] = b'Trig\0'
        ov[obj(2 + i) + 0x10] = P(obj(6 + i) if found[i] else 0)
    for i, t in enumerate(triggered):
        ov[obj(6 + i) + 0x1c] = bytes([t])
    return regs(ecx=obj(11)), [obj(0)] + [0] * 11, ov, {}, [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(10)))]


def _evtrig_normal(pair):
    import emucheck
    for k in FIND_TRIG:
        emucheck.INTRINSICS[k] = FIND_TRIG_CODE
    name_func(pair, 0x00491f00, '?resize@?$TVector@PAVCTrigger@@@@QAEXJ@Z')
    return [_evtrig((1, 1)), _evtrig((1, 1), (0, 1)), _evtrig((1, 1), (0, 1), 0, (1, 0)), _evtrig((1, 1), (), 1),
            _evtrig((1, 0, 1))]


def _evtrig_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _evtrig((1, 0), (0,)))
    finally:
        for k in FIND_TRIG:
            emucheck.INTRINSICS.pop(k, None)
    return [('a trigger name that does not resolve (1 of 2 found, the list already holding it from the last step): '
             'resolved again from scratch, 1 trigger (1.4b: appended, %s)' % (wint(ro, obj(0) + 0x38),),
             returned(r) and wint(r, obj(0) + 0x38) == 1 and wint(ro, obj(0) + 0x38) == 2)]


acase2('CMisUnitsConfig::UpdateEventTriggers', 'sh3exe', 0x004b5f50,
       '?UpdateEventTriggers@CMisUnitsConfig@@QAE_NPAVCEvent@@@Z', 'bool', 'MIS-20', _evtrig_normal, _evtrig_trigger,
       'trigger: an event whose trigger names do not all resolve does not grow its trigger list every step')


# --------------------------------------------------------------------------- sh3.exe: OrdersQueue::Execute (UI-45)
OQ_SYM = '?Execute@OrdersQueue@@UAEXHHHH@Z'


def _oq(accepted, p2=0, p3=0, station=-1):
    return (regs(ecx=obj(0)), [0x20000 | 0x123, 4, p2, p3] + [0] * 8, {},
            {'?GetCrewMemberOfCommand@@YAHI@Z': 2, '?IsCrewOrderAccepted@@YA_NHH@Z': accepted,
             '?GetStation@OrdersQueue@@SAHH@Z': station & M})


def _oq_normal(pair):
    name_callees(pair, 0x00516be0, OQ_SYM)
    return [_oq(0), _oq(1), _oq(1, 5, 7), _oq(0, 0, 0)]


acase2('OrdersQueue::Execute', 'sh3exe', 0x00516be0, OQ_SYM, 'void', 'UI-45', _oq_normal,
       trig([('a crew order that is not accepted, with parameters 4, 5, 7: posted with all of them (1.4b: 4, 0, 0)',
              _oq(0, 5, 7), lambda r, o: returned(r) and calls_to(r, 'PostCommand') and
              calls_to(r, 'PostCommand')[0]['args'][:4] == [0x123, 4, 5, 7] and
              calls_to(o, 'PostCommand')[0]['args'][:4] == [0x123, 4, 0, 0])]),
       'trigger: a refused crew order is posted on with its parameters')


# --------------------------------------------------------------------------- sh3.exe: save messages with a short payload (UI-30)
GGS = 'imp:utils.dll!?GetGameplaySettings@@YAPAUGameplaySettings@@XZ'


def _sdiff(nbytes, writing=0):
    """CSaveDifficultySettingsMsg obj(0) (m_switch[17] +0x24 = 0x55 each); the stream obj(1): buffer +4 = obj(2)
    (big-endian ints 1, 2, ...), size +8 = nbytes, pos +0xc 0, writing +0x10, error +0x18 0; the current gameplay
    settings obj(3) (m_bSwitch[] +0: 9 each) for OnSend."""
    ov = {obj(0) + 0x24: P(0x55) * 17, obj(1) + 4: P(obj(2)) + P(nbytes) + P(0) + bytes([writing]) + bytes(11),
          obj(2): b''.join(struct.pack('>I', i + 1) for i in range(17)), obj(3): P(9) * 17}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {GGS: obj(3), '?GetGameplaySettings@@YAPAUSGameplaySettings@@XZ': obj(3)}


def _sdiff_trigger(pair, f):
    ro, r = run2(pair, f, _sdiff(8))
    return [('a payload of 2 of the 17 switches (the stream errs): the message holds the current switches (9), so '
             'OnReceive keeps them (1.4b: 1, 2 and 15 stale values)',
             returned(r) and all(wint(r, obj(0) + 0x24 + 4 * i) == 9 for i in range(17)) and
             wint(ro, obj(0) + 0x24) == 1)]


acase2('CSaveDifficultySettingsMsg::Serialize', 'sh3exe', 0x00495db0,
       '?Serialize@CSaveDifficultySettingsMsg@@UAEXPAUCMsgStream@MsgNet@@@Z', 'void', 'UI-30',
       lambda: [_sdiff(68), _sdiff(68, 1), _sdiff(8, 1), _sdiff(100)], _sdiff_trigger,
       'trigger: a short payload leaves the current switches',
       follow=[(None, '?OnSend@CSaveDifficultySettingsMsg@@UAE_NPAVIMessenger@MsgNet@@@Z')])


AIO_SEND = '?OnSend@CSaveAIOfficersSettingsMsg@@UAE_NPAVIMessenger@MsgNet@@@Z'
AIO_SER = '?Serialize@CSaveAIOfficersSettingsMsg@@UAEXPAUCMsgStream@MsgNet@@@Z'


def _saio(nbytes, writing=0):
    """CSaveAIOfficersSettingsMsg obj(0) (its fields +0x24..: 0x55 each); the stream obj(1) as in _sdiff."""
    ov = {obj(0) + 0x24: P(0x55) * 24, obj(1) + 4: P(obj(2)) + P(nbytes) + P(0) + bytes([writing]) + bytes(11),
          obj(2): b''.join(struct.pack('>I', i + 1) for i in range(24))}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov


def _saio_trigger(pair, f):
    ro, r = run2(pair, f, _saio(12))
    return [('a payload of 3 of its values (the stream errs): the message takes the current officer settings '
             '(OnSend, 1.4b\'s own function) before OnReceive copies them back (1.4b: the stale rest)',
             returned(r) and len(calls_to(r, 'OnSend@CSaveAIOfficersSettingsMsg')) == 1 and
             not calls_to(ro, 'OnSend'))]


acase2('CSaveAIOfficersSettingsMsg::Serialize', 'sh3exe', 0x00495e70, AIO_SER, 'void', 'UI-30',
       lambda pair: (name_callees(pair, 0x00495e70, AIO_SER, skip=(AIO_SEND,)), follow_named(pair, AIO_SER, AIO_SEND),
                     [_saio(96), _saio(96, 1), _saio(12, 1), _saio(200)])[2], _saio_trigger,
       'trigger: a short payload takes the current officer settings')


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::Action (MIS-58)
HIGHLIGHT = '?g_pHighlighted@@3PAUsUnitContact@@A'


def _cma58(hl, expire=True):
    """this obj(0): m_pClosest[5] +0x70 (obj(9) each), m_fTimer +0x84 (0.5; dt 1); g_pContactList -> the contact
    obj(2) (vtable obj(3): the deleting dtor slot 0; m_bRemoved +0x110, sample time +0x34 0, m_lifetime +0x124 10:
    expired at now 1000, or 5000); our g_pHighlighted = obj(2) (hl) or obj(12)."""
    ov = {obj(0) + 0x70: P(obj(9)) * 5 + P(f32_(0.5)), obj(2): P(obj(3)) + P(0), obj(2) + 0x34: P(0),
          obj(2) + 0x110: b'\0', obj(2) + 0x124: P(10 if expire else 5000)}
    ov.update(fake_vtable(obj(3), 4))
    return (regs(ecx=obj(0)), [f32_(1.0)] + [0] * 11, ov, {'?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z': 1000},
            [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(2))),
             (0x0055469c, '?g_pSelectedContact@@3PAUsUnitContact@@A', P(obj(12))),
             (0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(1))), (None, HIGHLIGHT, P(obj(2) if hl else obj(12)))])


def _cma58_names(pair):
    name_func(pair, 0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z')
    name_func(pair, 0x004b8650, '?Selection_OnContactRemoved@@YAXPAUsUnitContact@@@Z')
    _cma58_own[:] = [(a, a + 4) for a in ours(pair, HIGHLIGHT)] + CMA58_FIXED
    return [_cma58(0), _cma58(0, False), _cma58(1, False)]


CMA58_FIXED = [(obj(0) + 0x70, obj(0) + 0x84), (0x0051daac, 0x0051dab0)]     # (MIS-59's slots; 1.4b's 0.0f)
_cma58_own = list(CMA58_FIXED)
acase2('CContactsManager::Action (MIS-58)', 'sh3exe', 0x004b2920, '?Action@CContactsManager@@UAEXM@Z', 'void',
       'MIS-58', _cma58_names,
       lambda pair, f: [('the highlighted contact expires and is deleted: g_pHighlighted cleared with it (1.4b keeps '
                         'the deleted pointer)', returned(r) and written(r, ours(pair, HIGHLIGHT)[0]) == P(0))
                        for r in [run2(pair, f, _cma58(1))[1]]],
       'trigger: deleting an expired contact clears the highlight that pointed to it',
       pops={obj(3) + 0x800: 4}, own_zero_reads=True, own_statics=[HIGHLIGHT], own_reads=_cma58_own)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks face indices (SH3A-46)
FACES = (0x0053e6d8, '?g_OfficerFaces@@3PAY0BAA@DA')     # char[52][256]
POOLS = (0x0056f320, '?g_CrewPools@@3PAUCCrewPool@@A')
POOL_SEL = (0x005fd918, '?g_CrewPoolSel@@3HA')
N_OFFICERS = (0x005fcdfc, '?g_nOfficers@@3HA')
LPF_SYM = '?LoadPoolFaces@CPageBarracks@@QAEXXZ'


def _lpf(face):
    """CPageBarracks obj(0): the pool icons +0x614 (32, all obj(1)), m_nPoolFace +0x89c; pool 0 (g_CrewPoolSel 0)
    with one officer candidate whose face index is `face`."""
    ov = {obj(0) + 0x614: P(obj(1)) * 32}
    return (regs(ecx=obj(0)), [0] * 12, ov, {},
            [POOL_SEL + (P(0),), POOLS + (P(1) + bytes(0x3c) + P(face & M),), N_OFFICERS + (P(4),)])


def _lpf_normal(pair):
    name_strings(pair, 0x004135a0, LPF_SYM)
    name_callees(pair, 0x004135a0, LPF_SYM)
    name_func(pair, FACES[0], FACES[1])
    return [_lpf(0), _lpf(3), _lpf(51)]


def _lpf_trigger(pair, f):
    out = []
    base = ours(pair, FACES[1])[0]
    for face, want in ((99, 51), (-5, 0)):
        ro, r = run2(pair, f, _lpf(face))
        got = [c['stack'][2] for c in calls_to(r, 'sprintf')]     # (varargs: from the stack)
        gor = [c['stack'][2] for c in calls_to(ro, 'sprintf')]
        out.append(('a pool officer with face index %d (crew file): the name of face %d (1.4b: g_OfficerFaces + '
                    '0x%x, outside the 52 names)' % (face, want, (gor[0] - FACES[0]) & M if gor else 0),
                    returned(r) and len(got) == 7 and all(g == base + 256 * want for g in got)))
    return out


acase2('CPageBarracks::LoadPoolFaces', 'sh3exe', 0x004135a0, LPF_SYM, 'void', 'SH3A-46', _lpf_normal, _lpf_trigger,
       'trigger: a face index outside the 52 faces names face 0 or 51')


LOF_SYM = '?LoadOfficerFaces@CPageBarracks@@QAEXXZ'
CREW = (0x005f6238, '?g_crew@@3PAUSCrewRec@@A')     # SCrewRec[13], 0xe4 each, m_index +0x34


def _lof(faces, pool=()):
    """CPageBarracks obj(0) (the portrait +0x1160 = obj(1)); pool 0 with the candidates' faces m_nPoolFace +0x89c
    = pool; the 13 crew records' face indices `faces`."""
    crew = bytearray(13 * 0xe4)
    for i, fc in enumerate(faces):
        crew[i * 0xe4 + 0x34:i * 0xe4 + 0x38] = P(fc & M)
    ov = {obj(0) + 0x1160: P(obj(1)), obj(0) + 0x89c: b''.join(P(x & M) for x in pool) + bytes(4)}
    return (regs(ecx=obj(0)), [0] * 12, ov, {},
            [POOL_SEL + (P(0),), POOLS + (P(len(pool)),), CREW + (bytes(crew),)])


def _lof_normal(pair):
    name_strings(pair, 0x00413710, LOF_SYM)
    name_callees(pair, 0x00413710, LOF_SYM)
    name_func(pair, FACES[0], FACES[1])
    return [_lof(range(13)), _lof([51] * 13, (4, 7)), _lof([0] * 13, (51,))]


def _lof_trigger(pair, f):
    out = []
    base = ours(pair, FACES[1])[0]
    for crew, pool, what, want in (([60] + [1] * 12, (), 'the commander with face index 60', 51),
                                   ([1] * 13, (-3,), 'a pool candidate with face index -3', 0)):
        ro, r = run2(pair, f, _lof(crew, pool))
        got = [c['stack'][2] for c in calls_to(r, 'sprintf')]
        gor = [c['stack'][2] for c in calls_to(ro, 'sprintf')]
        out.append(('%s (crew file): the name of face %d (1.4b: g_OfficerFaces + 0x%x)'
                    % (what, want, (gor[0] - FACES[0]) & M if gor else 0),
                    returned(r) and len(got) == 13 + len(pool) and got[0] == base + 256 * want))
    return out


acase2('CPageBarracks::LoadOfficerFaces', 'sh3exe', 0x00413710, LOF_SYM, 'void', 'SH3A-46', _lof_normal,
       _lof_trigger, 'trigger: a face index outside the 52 faces names face 0 or 51')


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::RegisterUsedNames (MIS-05)
RUN_SYM = '?RegisterUsedNames@CMisUnitsConfig@@QAEXXZ'
FIND_PLAT_U = 'imp:simdata.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PAVCUnit@@@Z'
FIND_PLAT_N = 'imp:simdata.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PADW4EUnitType@@@Z'


def _run(plat_u=True, plat_n=True, cls_plat=True, units=1, rdefs=1, nations=1, by_country=False):
    """g_pSim obj(1): mission +0x7e4 = obj(2), sim data +0x7e8 = obj(3). The mission's units (+0x27b0 data obj(4),
    size +0x27b4) -> the unit obj(5); random groups (+0x27c0 obj(7), +0x27c4) -> group obj(8) (units +0x58 obj(9),
    +0x5c) -> the definition obj(10) (class name +0x10 = obj(11)); the roster's countries (+0x9c obj(12), +0xa0)
    -> the nation obj(13) (rosters[2] +0x34 obj(14), +0x38 1) -> the class obj(15) (date +0x10 0, platform +0x1c
    obj(6) or 0). Both FindPlatform answer obj(6) (file +0x10) or 0; no ID manager."""
    ov = {obj(2) + 0x27a0: P(0) + P(0) + bytes(8) + P(obj(4)) + P(units) + bytes(8) + P(obj(7)) + P(rdefs),
          obj(4): P(obj(5)), obj(7): P(obj(8)), obj(8) + 0x58: P(obj(9)) + P(1), obj(9): P(obj(10)),
          obj(10) + 0x10: P(0 if by_country else obj(11)), obj(11): b'Class\0', obj(3) + 0x9c: P(obj(12)) + P(nations),
          obj(12): P(obj(13)), obj(13) + 0x34: P(obj(14)) + P(1), obj(14): P(obj(15)),
          obj(15) + 0x10: P(0) + bytes(8) + P(obj(6) if cls_plat else 0), obj(1) + 0x7e4: P(obj(2)) + P(obj(3))}
    rets = {'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ': 0,
            FIND_PLAT_U: obj(6) if plat_u else 0, FIND_PLAT_N: obj(6) if plat_n else 0,
            'imp:simdata.dll!?GetCountryDefSide@CDefaultSideList@@QAE?AW4EUnitSide@@PADJ@Z': 1,
            'imp:simdata.dll!?FindCountryByName@CUnitsRoster@@QAEPAVCCountry@@PAD@Z': 0}
    return regs(ecx=obj(0)), [0] * 12, ov, rets, [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(1)))]


def _run_normal(pair):
    name_callees(pair, 0x004b95f0, RUN_SYM)
    name_func(pair, 0x004d7a90, '?LoadUnit@CGameSim@@QAEXPAD0HH@Z')
    return [_run(), _run(units=0, rdefs=0, nations=0), _run(units=2, rdefs=0, nations=1)]


def _run_trigger(pair, f):
    out = []
    for kw, what in (({'plat_u': False, 'rdefs': 0, 'nations': 0}, 'a mission unit whose class has no platform'),
                     ({'plat_n': False, 'units': 0, 'nations': 0}, 'a random-group unit whose class has no platform'),
                     ({'cls_plat': False, 'units': 0, 'rdefs': 0}, 'a roster class without a platform'),
                     ({'by_country': True, 'units': 0, 'nations': 0},
                      'a random-group unit by country whose country is not in the roster')):
        ro, r = run2(pair, f, _run(**kw))
        nfo = len(calls_to(ro, 'FindClassRosterByType'))
        out.append(('%s: skipped, no unit loaded, no class lookup on it (1.4b: %s, %d class lookups)'
                    % (what, ro['outcome'], nfo), returned(r) and not calls_to(r, 'LoadUnit') and
                    not calls_to(r, 'FindClassRosterByType')))
    return out


acase2('CMisUnitsConfig::RegisterUsedNames', 'sh3exe', 0x004b95f0, RUN_SYM, 'void', 'MIS-05', _run_normal,
       _run_trigger, 'trigger: a unit class without a platform is skipped')


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::CycleTarget (MIS-63)
CT_SYM = '?CycleTarget@CSubTargeting@@QAEPAXPAX_N@Z'


def _ct(current, own=True, nxt=True, kind=1, flags=0):
    """g_pOwnContact = obj(2) or 0, g_pContactList = obj(3); a contact's sub object +0xf8 -> obj(4)/obj(5)
    (m_selTarget +0x2c -> obj(6)/obj(7), its object +0x28 = 0x5000/0x6000); GetContact answers obj(3) (kind
    +0x11c, flags +0x100, m_bRemoved +0x110 0) or 0."""
    ov = {obj(2) + 0xf8: P(obj(4)), obj(4) + 0x2c: P(obj(6)), obj(6) + 0x28: P(0x5000),
          obj(3) + 4: P(0), obj(3) + 0xf8: P(obj(5)), obj(3) + 0x100: P(flags), obj(3) + 0x110: b'\0',
          obj(3) + 0x11c: P(kind), obj(5) + 0x2c: P(obj(7)), obj(7) + 0x28: P(0x6000)}
    return (regs(ecx=obj(0)), [current, 0] + [0] * 10, ov,
            {'?GetContact@CSubTargeting@@QAEPAUsUnitContact@@HPAU2@@Z': obj(3) if nxt else 0},
            [(0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(obj(2) if own else 0)),
             (0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(3)))])


def _ct_normal(pair):
    name_callees(pair, 0x004b4430, CT_SYM)
    return [_ct(0), _ct(0x5000), _ct(0x6000), _ct(0x7000), _ct(0x5000, kind=2, flags=4), _ct(0x5000, False)]


acase2('CSubTargeting::CycleTarget', 'sh3exe', 0x004b4430, CT_SYM, 'ptr', 'MIS-63', _ct_normal,
       trig([('no current object and no own-boat contact: returns 0 (1.4b reads through NULL)', _ct(0, False),
              lambda r, o: returned(r) and r['regs']['eax'] == 0 and not low_reads(r)),
             ('a current object and no next contact in 100 tries: returns 0 (1.4b reads through NULL)',
              _ct(0x5000, nxt=False), lambda r, o: returned(r) and r['regs']['eax'] == 0 and not low_reads(r))]),
       'trigger: the camera cycle with no contact to go to returns 0')


# --------------------------------------------------------------------------- sh3.exe: CPageMuseum::GetCategory (SH3B-19)
GC_SYM = '?GetCategory@CPageMuseum@@QAEHH@Z'
STRCMPI_IMP = 'imp:msvcr71.dll!_strcmpi'
# strcmp (the tests' names differ in more than case): the two sides compare from different buffers
STRCMP_CODE = bytes.fromhex('8b4c24048b5424088a013a02750941428 4c075f433c0c31bc083c801c3'.replace(' ', ''))
MS_NAMES = (b'Ships', b'Aircraft', b'Submarines', b'Land units')     # strings 0x59b..0x59e at obj(10) + 0x40 * k
LONG4 = b'Land units, in a long translation'


def _gs_code():
    """g_MenuStrings.GetString(id) answering obj(10) + (id - 0x59b) * 0x40."""
    return bytes.fromhex('8b4424042d9b050000c1e006') + b'\x05' + P(obj(10)) + b'\xc2\x04\x00'


def _gc(item, sel=1, names=MS_NAMES):
    """CPageMuseum obj(0): the category list +0x114 = obj(1) (items +0x10c = obj(2) or 0, selection +0x110);
    the selected item obj(3) = `item`; m_subs +0x178 = 0x55."""
    ov = {obj(0) + 0x114: P(obj(1)), obj(0) + 0x178: b'\x55', obj(1) + 0x10c: P(obj(2) if item is not None else 0)
          + P(sel), obj(2): P(0) * sel + P(obj(3)), obj(3): (item or b'') + b'\0'}
    for k, s in enumerate(names):
        ov[obj(10) + 0x40 * k] = s + b'\0'
    return regs(ecx=obj(0)), [0] * 12, ov


def _gc_normal(pair):
    import emucheck
    name_callees(pair, 0x00467380, GC_SYM)
    for k, code in ((STRCMPI_IMP, STRCMP_CODE), (GETSTR_KEY, _gs_code())):
        emucheck.INTRINSICS[k] = code
    return [_gc(s) for s in MS_NAMES] + [_gc(b'Other'), _gc(None), _gc(b''), _gc(b'Submarines', 0)]


def _gc_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _gc(LONG4, names=MS_NAMES[:3] + (LONG4,)))
        r2 = run2(pair, f, _gc(b'An unknown category with a long name'))[1]
    finally:
        for k in (STRCMPI_IMP, GETSTR_KEY):
            emucheck.INTRINSICS.pop(k, None)
    return [('a category name of 33 characters (a translation) equal to string 0x59e: 2 (1.4b copies it into '
             'name[20] over its return address: %s)' % ro['outcome'], returned(r) and r['regs']['eax'] == 2),
            ('an unknown category name of 36 characters: 0, m_subs false', returned(r2) and r2['regs']['eax'] == 0
             and written(r2, obj(0) + 0x178, 1) == b'\0')]


GETSTR_KEY = '?GetString@CMenuStrings@@UAEPADH@Z'
acase2('CPageMuseum::GetCategory', 'sh3exe', 0x00467380, GC_SYM, 'int', 'SH3B-19', _gc_normal, _gc_trigger,
       'trigger: a category name longer than 19 characters is compared in place',
       own_reads=[(obj(3), obj(3) + 0x40)])     # (1.4b's strcpy reads the whole item; the fix stops at a difference)


# --------------------------------------------------------------------------- CameraManager: CCameraManager::Message (UI-19)
CMM_SYM = '?Message@CCameraManager@@UAEHHII@Z'


def _cmm(msg, p1, n=3, prev=0x7000, beh=(0x1000, 0x2000, 0x3000, 0x7000)):
    """CCameraManager obj(0): m_Camera +0x50 (its pointer +0x78 -> obj(5): 0), m_nCameras +0x44, the camera table
    +0x48 = obj(2) (0x30 each, behaviour +0x2c; the entry past the n cameras holds beh[n]), m_nCurrent +0x4c 1,
    m_Previous +0x7c (pointer +0xa4 -> obj(6): `prev`); each entry's m_Target pointer +0x28 -> obj(7) (0x4444)."""
    tab = bytearray(0x30 * len(beh))
    for i, b in enumerate(beh):
        tab[0x30 * i + 0x28:0x30 * i + 0x30] = P(obj(7)) + P(b)
    ov = {obj(0) + 0x44: P(n) + P(obj(2)) + P(1), obj(0) + 0x78: P(obj(5)), obj(0) + 0xa4: P(obj(6)),
          obj(5): P(0), obj(6): P(prev), obj(7): P(0x4444), obj(2): bytes(tab)}
    return regs(ecx=obj(0)), [msg, p1, 0] + [0] * 9, ov


def _cmm_normal(pair):
    import emucheck
    name_callees(pair, 0x10001a00, CMM_SYM)
    emucheck.INTRINSICS[GET_AP] = GET_AP_CODE
    emucheck.SILENT.add(GET_AP)
    return ([_cmm(0xCE48E008, k) for k in (0, 2, -1 & M, 9)] + [_cmm(0xCE48E009, 0), _cmm(0xCE48E00A, 0)] +
            [_cmm(0xCE48E004, 1, prev=p) for p in (0, 0x2000, 0x9000)] + [_cmm(0xCE48E004, 0)])


def _cmm_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _cmm(0xCE48E008, 3))
        ro2, r2 = run2(pair, f, _cmm(0xCE48E004, 1))
    finally:
        emucheck.INTRINSICS.pop(GET_AP, None)
        emucheck.SILENT.discard(GET_AP)
    act = calls_to(r2, 'ActivateCamera')
    acto = calls_to(ro2, 'ActivateCamera')
    return [('the camera behaviour of index 3 = m_nCameras: 0 (1.4b: 0x%x from the entry past the table)'
             % (ro['regs']['eax'],), returned(r) and r['regs']['eax'] == 0),
            ('activating with a previous camera that only the entry past the 3 cameras holds: not found, '
             'ActivateCamera(-1, prev) (1.4b: ActivateCamera(%s))' % (acto[0]['args'][:1] if acto else '?'),
             returned(r2) and len(act) == 1 and act[0]['args'][:2] == [M, 0x7000])]


acase2('CCameraManager::Message', 'cameramanager', 0x10001a00, CMM_SYM, 'int', 'UI-19', _cmm_normal, _cmm_trigger,
       'trigger: camera index m_nCameras is outside the table',
       # 1.4b's unused m_Camera.Get() at the top (ours drops it: a read with no effect)
       # and the fix's own: the entry past the 3 cameras (behaviour +0xbc) no longer read
       own_reads=[(obj(0) + 0x78, obj(0) + 0x7c), (obj(5), obj(5) + 4), (0x10003084, 0x10003088),
                  (obj(2) + 0xbc, obj(2) + 0xc0)])


ICB_SYM = '?InitCameraBehaviors@CCameraManager@@UAEXPAUsObject@@@Z'
FIND_BY_ID_K = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
CLONE_K = 'imp:utils.dll!?CloneObject@utl@@YAPAUsObject@@PAU2@0PAY02M@Z'


def _icb(cams, n=3, lib=True):
    """CCameraManager obj(0) (vtable obj(9): MakeVirtualCamera slot 18), m_nCameras +0x44 = n, the camera table
    +0x48 = obj(2) (0x30 each, n + 1 entries, behaviour +0x2c 0); the library obj(1): children +0x30 -> obj(3 + k)
    (subobjects +0x20, name +0x1c, sibling +0x34) whose CCamUserData (FindByID: obj(12)) has camera index `cams[k]`
    (+0x40) - FindByID answers the one obj(12) for every child, so the cases use one child; CloneObject answers
    obj(8) (refcount +0x18)."""
    ov = {obj(0): P(obj(9)), obj(0) + 0x44: P(n) + P(obj(2)), obj(2): bytes(0x30 * (n + 1)), obj(8) + 0x18: P(1)}
    ov.update(fake_vtable(obj(9), 24))
    for k in range(len(cams)):
        ov[obj(3 + k) + 0x1c] = P(obj(10)) + P(obj(11)) + bytes(0x10) + P(obj(4 + k) if k + 1 < len(cams) else 0)
    ov[obj(1) + 0x30] = P(obj(3) if cams else 0)
    ov[obj(10)] = b'cam\0'
    ov[obj(12) + 0x40] = P(cams[0] & M if cams else 0)
    return regs(ecx=obj(0)), [obj(1) if lib else 0] + [0] * 11, ov, {FIND_BY_ID_K: obj(12), CLONE_K: obj(8)}


def _icb_normal(pair):
    name_callees(pair, 0x10001530, ICB_SYM)
    name_strings(pair, 0x10001530, ICB_SYM)
    return [_icb([1]), _icb([0]), _icb([2]), _icb([-1]), _icb([]), _icb([1], lib=False), _icb([1], 2)]


acase2('CCameraManager::InitCameraBehaviors', 'cameramanager', 0x10001530, ICB_SYM, 'void', 'UI-19', _icb_normal,
       trig([('a camera user data with camera index 3 = m_nCameras: ignored (1.4b clones it into the entry past '
              'the table)', _icb([3]), lambda r, o: returned(r) and not calls_to(r, 'CloneObject') and
              not written(r, obj(2) + 0x90 + 0x2c, 4) and calls_to(o, 'CloneObject'))]),
       'trigger: camera index m_nCameras is outside the table',
       pops={obj(9) + 0x920: 4},     # (MakeVirtualCamera, slot 18: one argument)
       own_reads=[(obj(2) + 0x90, obj(2) + 0xc0)])     # (the fix no longer reads the entry past the table)


# --------------------------------------------------------------------------- sh3.exe: CPageNetSync::HandleMessage (SH3B-45)
NSH_SYM = '?HandleMessage@CPageNetSync@@UAE_NPAVIBaseObject@MsgNet@@@Z'
NSH_GNP = '?GetNetPlayers@@YAPAVIClientPlayers@@XZ'     # (ours: a function; 1.4b inlines it)
GET_RTC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'


def _nsh(cls=True, local=True, players=True, player=True, kind=0x1a45):
    """the page obj(0), called as its message handler (ecx = obj(0) + 0x10c); the sender obj(1) (vtable obj(2): the
    type, slot 1, = kind; m_text +0x24, m_world +0x124 2, m_time +0x128 5.0); g_pGame obj(3) with the range option
    +0x14d on. The chain: GetRuntimeClass -> obj(4) -> slot 5 obj(6) -> Message slot 3: the master obj(8) -> GetLocal
    slot 9: obj(10) -> Message slot 3: the players obj(12) -> FindPlayerBySlot slot 6: obj(14) (name +3)."""
    ov = {obj(1): P(obj(2)), obj(1) + 0x24: b'hello\0', obj(1) + 0x124: b'\x02\0\0\0' + P(f32_(5.0)),
          obj(3) + 0x14d: b'\x01', obj(14) + 3: b'Bob\0', obj(0) + 0x124: bytes(12)}   # (no lines: m_head +0x124, m_count +0x12c)
    rets = {GET_RTC: obj(4) if cls else 0, slot(obj(2), 1): kind}
    for o, vt, s, val in ((4, 5, 5, obj(6)), (6, 7, 3, obj(8)), (8, 9, 9, obj(10) if local else 0),
                          (10, 11, 3, obj(12) if players else 0), (12, 13, 6, obj(14) if player else 0)):
        ov[obj(o)] = P(obj(vt))
        ov.update(fake_vtable(obj(vt), 12))
        rets[slot(obj(vt), s)] = val
    ov.update(fake_vtable(obj(2), 4))
    return regs(ecx=obj(0) + 0x10c), [obj(1)] + [0] * 11, ov, rets, [G_PGAME + (P(obj(3)),)]


NSH_POPS = {obj(5) + 0x800 + 0x50: 12, obj(7) + 0x800 + 0x30: 12, obj(11) + 0x800 + 0x30: 12,
            obj(13) + 0x800 + 0x60: 4}


def _nsh_normal(pair):
    name_callees(pair, 0x00486270, NSH_SYM, skip=(NSH_GNP, '?GetPlayerNames@@YAPAVIClientPlayers@@XZ'))   # (folded)
    name_strings(pair, 0x00486270, NSH_SYM)
    return [_nsh(), _nsh(player=False), _nsh(kind=0x1a46)]


acase2('CPageNetSync::HandleMessage', 'sh3exe', 0x00486270, NSH_SYM, 'bool', 'SH3B-45', _nsh_normal,
       trig([('a chat line while %s: returns true, no line added (1.4b: a call through NULL)' % what, inp,
              lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 1 and not calls_to(r, 'AddLine') and
              not low_reads(r))
             for what, inp in (('the multiplayer class is gone', _nsh(cls=False)),
                               ('the master has no local object', _nsh(local=False)),
                               ('the local object answers no players', _nsh(players=False)))]),
       'trigger: a chat line during the session teardown is dropped', pops=NSH_POPS, follow=[(None, NSH_GNP)],
       own_reads=[(obj(0) + 0x12c, obj(0) + 0x130)])     # (SH3B-44's line limit: m_count)


NSA_SYM = '?Action@CPageNetSync@@UAEXM@Z'


def _nsa(master=True, state=True, player=True, unit=3, has_unit=True, announced=0):
    """the page obj(0): m_state +0x8c 1, m_dirty +0x114 0, m_editing +0x115 1, m_edit +0x11c obj(1), no lines (+0x124);
    sInput::Input -> obj(19) (no key change). The chain as _nsh's to the master obj(8): GetState slot 15 -> the
    state obj(10) (vtable obj(11): GetPlayerCount slot 11 = 1, GetPlayer slot 12 = obj(14) or 0). The player obj(14):
    name +0, m_joined +0x23 1, m_announced +0x24 0, m_unit +0x2c; g_pGame obj(3) -> m_sim +0xd8 obj(16) -> the
    units +0x7ec obj(17) (m_units +0x1b8: [unit] = obj(18), whose +0xbc 0)."""
    ov = {obj(0) + 0x8c: P(1), obj(0) + 0x114: b'\x00\x01', obj(0) + 0x11c: P(obj(1)), obj(0) + 0x124: P(0),
          obj(19): bytes(0x1000), obj(20): P(obj(19)), obj(14): b'Bob\0', obj(14) + 0x23: bytes([1, announced]),
          obj(14) + 0x2c: P(unit & M), obj(3) + 0xd8: P(obj(16)), obj(16) + 0x7ec: P(obj(17)),
          obj(17) + 0x1b8: P(obj(18) if has_unit else 0) * 32 + P(0x0bad0000) * 8, obj(18) + 0xbc: P(0)}
    rets = {GET_RTC: obj(4), slot(obj(9), 15): obj(10) if state else 0, slot(obj(11), 11): 1,
            slot(obj(11), 12): obj(14) if player else 0}
    for o, vt, s, val in ((4, 5, 5, obj(6)), (6, 7, 3, obj(8) if master else 0)):
        ov[obj(o)] = P(obj(vt))
        ov.update(fake_vtable(obj(vt), 12))
        rets[slot(obj(vt), s)] = val
    for o, vt in ((8, 9), (10, 11)):
        ov[obj(o)] = P(obj(vt))
        ov.update(fake_vtable(obj(vt), 20))
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, rets,
            [G_PGAME + (P(obj(3)),), (0x0051d468, '__imp_?Input@sInput@@2PAU1@A', P(obj(20)))])


def _reads_in(r, lo, hi):
    return any(lo <= k[0] < hi for k in r['read_pcs'])


NSA_POPS = {obj(5) + 0x800 + 0x50: 12, obj(7) + 0x800 + 0x30: 12, obj(11) + 0x800 + 0xb0: 4,
            obj(11) + 0x800 + 0xc0: 8}


def _nsa_normal(pair):
    name_callees(pair, 0x00485ec0, NSA_SYM, skip=NSA_SKIP)
    name_strings(pair, 0x00485ec0, NSA_SYM)
    NSA_OWN[:] = [(a, a + 4) for a in ours(pair, '__imp__sprintf')]     # (ours loads sprintf's address up front)
    return [_nsa(announced=1), _nsa(announced=1, unit=40)]     # (a new peer's announcement: UI-12's text)


NSA_OWN = []
NSA_OURS = ('?GetNetState@@YAPAUINetState@@XZ', '?GetMultiplayerMaster@@YAPAUIMultiplayerSession@@XZ')
# (StabSLen and the unnamed StabFmtCut: UI-12's announcement text, only on the triggers' announce path)
NSA_SKIP = NSA_OURS + ('?StabSLen@@YAIPBD000@Z', None)
acase2('CPageNetSync::Action', 'sh3exe', 0x00485ec0, NSA_SYM, 'void', 'SH3B-45', _nsa_normal,
       trig([('a frame while %s: returns, no line added (1.4b: %s)' % (what, why), inp,
              lambda r, o: returned(r) and not calls_to(r, 'AddLine') and not low_reads(r))
             for what, why, inp in (('the master is gone', 'a call through NULL', _nsa(master=False)),
                                    ('the master has no state object', 'a call through NULL', _nsa(state=False)),
                                    ('the state lists a NULL player', 'reads through NULL', _nsa(player=False)))] +
            [('a joining peer with unit index 40 (past the 32 slots): announced, the unit table not read past its '
              'end', _nsa(unit=40), lambda r, o: returned(r) and len(calls_to(r, 'AddLine')) == 1 and
              not _reads_in(r, obj(17) + 0x238, obj(17) + 0x2b8) and _reads_in(o, obj(17) + 0x238, obj(17) + 0x2b8)
              and not calls_to(r, 'FindCtl'))]),
       'trigger: the chat page during the session teardown or with a bad unit index', pops=NSA_POPS,
       follow=[(None, s) for s in NSA_OURS], own_reads=NSA_OWN)


# --------------------------------------------------------------------------- sh3.exe: CPageHelp::LoadHelp (GB-18)
LH_SYM = '?LoadHelp@CPageHelp@@QAEXXZ'
SHOW_SEC = '?ShowSection@CPageHelp@@QAEXH@Z'


def _lh(found=True, old=True):
    """CPageHelp obj(0): m_sections[8] +0x10c (obj(1).. or 0); fopen answers obj(5) or 0, getc EOF at once (size 30),
    ReadSection the new text obj(6)."""
    ov = {obj(0) + 0x10c: b''.join(P(obj(1) + 0x100 * i if old else 0) for i in range(8))}
    return regs(ecx=obj(0)), [0] * 12, ov, {'imp:msvcr71.dll!fopen': obj(5) if found else 0, 'imp:msvcr71.dll!getc': M,
                                            '?ReadSection@CPageHelp@@QAEPADPAU_iobuf@@HPBD@Z': obj(6)}


def _lh_normal(pair):
    import emucheck
    name_callees(pair, 0x00473700, LH_SYM, skip=(SHOW_SEC,))
    name_strings(pair, 0x00473700, LH_SYM)
    emucheck.INTRINSICS[SHOW_SEC] = b'\xc2\x04\x00'
    emucheck.SILENT.add(SHOW_SEC)
    return [_lh(), _lh(old=False), _lh(False)]


def _lh_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(SHOW_SEC, None)
    emucheck.SILENT.discard(SHOW_SEC)
    ro, r = run2(pair, f, _lh())
    sc = calls_to(r, 'ShowSection')
    return [('reloading the help (a language change) with sections shown: the freed texts replaced, then '
             'ShowSection(0) points the text item at the new section (1.4b: %d EngFree, no ShowSection: the item '
             'keeps the freed text)' % len(calls_to(ro, 'EngFree')),
             returned(r) and len(calls_to(r, 'EngFree')) == 8 and len(sc) == 1 and sc[0]['args'][:1] == [0] and
             r['calls'].index(sc[0]) > max(r['calls'].index(c) for c in calls_to(r, 'EngFree')))]


acase2('CPageHelp::LoadHelp', 'sh3exe', 0x00473700, LH_SYM, 'void', 'GB-18', _lh_normal, _lh_trigger,
       'trigger: reloading the help re-shows section 0')


# --------------------------------------------------------------------------- StateMachineCtl: SMActionInst::PlayAnim (A2-CPK-03)
def _pa3(cls=True, has_data=1):
    rg, args, ov, rets = _playanim(b'Idle')
    rets = dict(rets)
    rets[slot(obj(6), 12)] = obj(7) if cls else 0
    rets[slot(obj(8), 11)] = has_data
    return rg, args, ov, rets


def _pa3_normal():
    import emucheck
    emucheck.INTRINSICS[GET_TC] = b'\xd9\xe8\xc3'
    return [_pa3(), _pa3(has_data=0)]


def _pa3_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS[GET_TC] = b'\xd9\xe8\xc3'
    try:
        ro, r = run2(pair, f, _pa3(cls=False))
    finally:
        emucheck.INTRINSICS.pop(GET_TC, None)
    return [('a state machine whose class is gone (GetClass answers 0): the animation started, returns true, no '
             'call through the NULL class (1.4b: %s)' % ro['outcome'],
             returned(r) and r['regs']['eax'] & 0xff == 1 and not low_reads(r) and
             any(c['args'][:2] == [1, obj(11)] for c in r['calls']))]     # (the control's Message(1, name, &args))


acase2('SMActionInst::PlayAnim (A2-CPK-03)', 'statemachinectl', 0x10002ee0, '?PlayAnim@SMActionInst@@UAE_NPADM_N@Z',
       'bool', 'A2-CPK-03', _pa3_normal, _pa3_trigger,
       'trigger: a state machine without its class still plays the animation',
       # (Message slot 3; the class: GetStateData slot 11, AddTransition slot 6, SetStateData slot 10)
       pops={obj(4) + 0x800 + 16 * 3: 12, obj(8) + 0x800 + 16 * 11: 4, obj(8) + 0x800 + 16 * 6: 24,
             obj(8) + 0x800 + 16 * 10: 8})


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::LoadEquipCfg (A3-G1-45)
LEC_SYM = '?LoadEquipCfg@CPageUboat@@QAEXXZ'
INI_CTOR = 'imp:filemanager.dll!??0CIniFile@@QAE@PBD_N@Z'


def _lec(n):
    """CPageUboat obj(0) (m_pctA[8][5] +0x8bc, m_pctB +0x95c); the stack CIniFile gets the vtable obj(9) from
    its constructor (run as code): GetPrivateProfileInt (slot 10) answers n for every button, the string (slot 8)
    obj(3)."""
    ov = {obj(0) + 0x8bc: bytes(0x200), obj(3): b'1,2\0'}
    ov.update(fake_vtable(obj(9), 12))
    return (regs(ecx=obj(0)), [0] * 12, ov, {slot(obj(9), 10): n, slot(obj(9), 8): obj(3), 'imp:msvcr71.dll!sscanf': 2},
            [(0x005f603c, '?g_CampaignMode@@3HA', P(1))])


def _lec_normal(pair):
    import emucheck
    emucheck.INTRINSICS[INI_CTOR] = b'\xc7\x01' + P(obj(9)) + b'\x8b\xc1\xc2\x08\x00'     # (mov [ecx], vtable)
    emucheck.SILENT.add(INI_CTOR)
    name_strings(pair, 0x00459b90, LEC_SYM)
    return [_lec(0), _lec(3), _lec(5)]


def _cargs(c):
    """a call's arguments, from the stack window for a varargs (cdecl) callee."""
    return c['args'] if len(c['args']) >= 4 else c.get('stack') or []


def _lec_trigger(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _lec(7))
    finally:
        emucheck.INTRINSICS.pop(INI_CTOR, None)
        emucheck.SILENT.discard(INI_CTOR)
    dest = [a for c in calls_to(r, 'sscanf') for a in _cargs(c)[2:4]]
    desto = [a for c in calls_to(ro, 'sscanf') for a in _cargs(c)[2:4]]
    return [('an equip cfg with NbPct=7 for every button: 5 points read per button, all inside m_pctA / m_pctB '
             '(1.4b: %d reads, the last into m_pctB + 0x%x, past its 0xa0 bytes)' % (len(desto) // 2,
                                                                                   max(desto) - (obj(0) + 0x95c)),
             returned(r) and len(dest) == 80 and all(obj(0) + 0x8bc <= a < obj(0) + 0x9fc for a in dest))]


acase2('CPageUboat::LoadEquipCfg', 'sh3exe', 0x00459b90, LEC_SYM, 'void', 'A3-G1-45', _lec_normal, _lec_trigger,
       'trigger: at most 5 Pct points per equipment button', pops={obj(9) + 0x800 + 16 * 10: 12,
                                                                    obj(9) + 0x800 + 16 * 8: 12})


DS_SYM = '?DrawSlots@CPageUboat@@QAEXPAX@Z'


def _ds(rows):
    """CPageUboat obj(0): m_curTab +0x638 = 4, m_pctA +0x8bc / m_pctB +0x95c (rows[i]: button i's points, -1
    after), m_equip[8] +0x690 -> obj(1) (m_current +0x100 2, m_state +0x8c 1: selected), m_pctMarkers[8] +0xa80
    -> obj(2 + i) (vtable obj(12): MoveTo slot 14); g_pGame obj(13) -> +0xd8 obj(14) -> the game info +0x83c
    obj(15); the camera obj(16)."""
    a = [[-1.0] * 5 for _ in range(8)]
    for i, r_ in enumerate(rows):
        a[i][:len(r_)] = r_
    ov = {obj(0) + 0x638: P(4), obj(0) + 0x690: P(obj(1)) * 8, obj(0) + 0xa80: b''.join(P(obj(2 + i)) for i in range(8)),
          obj(0) + 0x8bc: b''.join(P(f32_(x)) for r_ in a for x in r_) * 2, obj(1) + 0x8c: P(1),
          obj(1) + 0x100: P(2), obj(13) + 0xd8: P(obj(14)), obj(14) + 0x83c: P(obj(15))}
    for i in range(8):
        ov[obj(2 + i)] = P(obj(12)) + bytes(0x100)
    ov.update(fake_vtable(obj(12), 16))
    return regs(ecx=obj(0)), [obj(16)] + [0] * 11, ov, {}, [G_PGAME + (P(obj(13)),)]


def _ds_normal(pair):
    name_callees(pair, 0x00459cd0, DS_SYM)
    return [_ds([]), _ds([[10.0, 20.0, 30.0]]), _ds([[10.0, 20.0, 30.0, 40.0], [5.0]])]


acase2('CPageUboat::DrawSlots', 'sh3exe', 0x00459cd0, DS_SYM, 'void', 'A3-G1-45', _ds_normal,
       trig([('a button with 5 points, the next button\'s first point set: the marker at point 4 (1.4b reads the '
              'next row\'s point and draws no marker)', _ds([[10.0, 20.0, 30.0, 40.0, 50.0], [5.0]]),
              lambda r, o: returned(r) and written(r, obj(2) + 0x8c, 4) == P(1) and
              written(o, obj(2) + 0x8c, 4) is None)]),
       'trigger: the graph marker of a 5-point button', pops={obj(12) + 0x800 + 16 * 14: 20},
       own_reads=[(obj(0) + 0x8d0, obj(0) + 0x8d4), (obj(0) + 0x8e4, obj(0) + 0x8e8)])     # (the next rows' first point)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ShowPoolList (A3-G1-19)
SPL_SYM = '?ShowPoolList@CPageBarracks@@QAEXHHHH@Z'


def _spl(recs, n=None, mode=1):
    """CPageBarracks obj(0): the pool's crew icons +0x95c (obj(1 + i)), specialisation icons +0x9dc (obj(13 + i)),
    grade badges +0xa0c (obj(25 + i)), m_nPoolScroll[0] +0x1330 = 0; pool 0's records (0xe4 each from +0xc):
    recs[k] = (grade +0x48, qualification count +0x68, first qualification +0x6c)."""
    pool = bytearray(0x10 + 0xe4 * 16)
    for k, (g, nq, q) in enumerate(recs):
        b = 0xc + 0xe4 * k
        pool[b + 0x48:b + 0x4c] = P(g)
        pool[b + 0x68:b + 0x70] = P(nq) + P(q)
    ov = {obj(0) + 0x95c: b''.join(P(obj(1 + i)) for i in range(12)),
          obj(0) + 0x9dc: b''.join(P(obj(13 + i)) for i in range(12)),
          obj(0) + 0xa0c: b''.join(P(obj(25 + i)) for i in range(12)), obj(0) + 0x1330: P(0)}
    for i in range(37):
        ov[obj(1 + i) + 0x8c] = P(0x55)
    return (regs(ecx=obj(0)), [len(recs) if n is None else n, 0, 0, mode] + [0] * 8, ov, {},
            [POOL_SEL + (P(0),), POOLS + (bytes(pool),)])


acase2('CPageBarracks::ShowPoolList', 'sh3exe', 0x004178e0, SPL_SYM, 'void', 'A3-G1-19',
       lambda: [_spl([(4, 1, 2), (1, 0, 0), (3, 1, 0)]), _spl([(4, 1, 2)] * 12, mode=2), _spl([(0, 0, 0)], mode=0)],
       trig([('a petty officer (grade 4) without a qualification (frame -1): his specialisation icon hidden '
              '(1.4b tests the uniform icon\'s frame 1 and shows it with frame -1)', _spl([(4, 0, 0)]),
              lambda r, o: returned(r) and written(r, obj(13) + 0x8c, 4) == P(0) and
              written(r, obj(13) + 0x100, 4) == P(M) and written(o, obj(13) + 0x8c, 4) == P(1))]),
       'trigger: the specialisation icon of a man without a qualification')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::MoveToCategory (SH3A-49)
MTC_SYM = '?MoveToCategory@CPageBarracks@@QAE_NHH_N@Z'
SLOTPOS = '?g_crewSlotPos@@3PAY0M@USSlotPos@@A'                 # SSlotPos[4][12]


def _mtc(cat, used=0, found=M, can=0):
    """CountUsed answers `used`; every category of campaign mode 0 has 4 slots (.y); FindEmpty2 answers `found`,
    CanUseSlot `can`."""
    table = b''.join(P(0) + P(4) for _ in range(48))
    return (regs(ecx=obj(0)), [cat & M, 20, 0] + [0] * 9, fake_vtable(obj(22), 1),
            {'?CountUsed@CPageBarracks@@QAEHH@Z': used, '?FindEmpty2@CPageBarracks@@QAEHHPAH0H@Z': found,
             '?CanUseSlot@CPageBarracks@@QAE_NHPAH@Z': can},
            [(0x005fd6b0, SLOTPOS, table), (0x005f603c, '?g_CampaignMode@@3HA', P(0)),
             (0x0051d470, '__imp_?WriteMessage@@3P6AXPAD@ZA', P(obj(22)))])     # (-> obj(22): a stub's address)


def _mtc_normal(pair):
    name_callees(pair, 0x00428140, MTC_SYM)
    name_strings(pair, 0x00428140, MTC_SYM)
    return [_mtc(2, 4), _mtc(2, 1), _mtc(0, 0), _mtc(2, 1, 5), _mtc(2, 1, 5, 1)]


acase2('CPageBarracks::MoveToCategory', 'sh3exe', 0x00428140, MTC_SYM, 'bool', 'SH3A-49', _mtc_normal,
       trig([('category -1 (a cats[] entry without a category): false, no slot lookup (1.4b counts category -1 '
              'and reads the slot table before row 0)', _mtc(-1), lambda r, o: returned(r) and
              r['regs']['eax'] & 0xff == 0 and not r['calls'] and calls_to(o, 'CountUsed'))]),
       'trigger: no category moves nobody')


# --------------------------------------------------------------------------- sh3.exe: CNetSettings::FillSession (SH3A-04)
FS_SYM = '?FillSession@CNetSettings@@QAEXPAUCNetSessionDesc@@@Z'


def _fs(mission, m25=b'Srv', lan=b'Host'):
    """CNetSettings obj(0): m_serverName +4, m_password +0x25, m_maxPlayers +0x3d '8', m_lanName +0x149; no session game
    (GetRuntimeClass answers 0: the LAN name); g_LastMission; the description obj(1) (0x1a0 bytes of 0x55, then
    0x77: past it)."""
    ov = {obj(0) + 4: b'Name\0', obj(0) + 0x25: m25 + b'\0', obj(0) + 0x3d: b'8\0', obj(0) + 0x149: lan + b'\0',
          obj(1): b'\x55' * 0x1a0 + b'\x77' * 0x100}
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {GET_RTC: 0, 'imp:msvcr71.dll!atoi': 8},
            [(0x005fce08, '?g_LastMission@@3PADA', mission + b'\0')])


FS_OWN = []


def _fs_normal(pair):
    name_strings(pair, 0x00409ab0, FS_SYM)
    FS_OWN[:] = [(0x005fce08 + 0x3f, 0x005fce08 + 0x40), (obj(0) + 0x35, obj(0) + 0x36),
                 (obj(0) + 0x159, obj(0) + 0x15a)] + [(a + 0x3f, a + 0x40) for a in ours(pair, '?g_LastMission@@3PADA')]
    return [_fs(b'data/Campaigns/x.mis'), _fs(b'', b'', b''), _fs(b'm' * 63, b's' * 16, b'h' * 16)]


def _fs_check(r, desc):
    ok = returned(r) and not any(obj(1) + 0x1a0 <= a < obj(1) + 0x2a0 for a in r['writes'])
    for off, size in ((0x122, 0x11), (0x133, 0x40), (0x173, 0x11)):
        ok = ok and b'\0' in (written(r, obj(1) + off, size) or b'')
        ok = ok and not any(obj(1) + off + size <= a < obj(1) + off + size + 1 for a in r['writes']
                            if off + size not in (0x133, 0x173, 0x184))
    return ok


acase2('CNetSettings::FillSession', 'sh3exe', 0x00409ab0, FS_SYM, 'void', 'SH3A-04', _fs_normal,
       trig([('a last mission path of 100 characters, m_password of 30 and a LAN name of 40: each cut to its field and '
              'terminated, nothing past the description', _fs(b'p' * 100, b'q' * 30, b'r' * 40),
              lambda r, o: _fs_check(r, '') and written(r, obj(1) + 0x133, 0x40) == b'p' * 63 + b'\0' and
              written(r, obj(1) + 0x173, 0x11) == b'r' * 16 + b'\0' and
              written(r, obj(1) + 0x122, 0x11) == b'q' * 16 + b'\0')]),
       'trigger: over-long strings are cut to their description fields',
       # (strings of the fields' full length: ours stops at the limit, not at their NUL)
       own_reads=FS_OWN)


# --------------------------------------------------------------------------- sh3.exe: CreateMapViews (UI-20)
CMV_SYM = '?CreateMapViews@@YAHPADPAVCTerrainMaps@@@Z'
INI_CTOR_P = 'imp:filemanager.dll!??0CIniFile@@QAE@PAD_N@Z'
# EngAlloc as a bump allocator from obj(21) (its pointer at obj(20)), 0x1000 a block
BUMP = b'\xa1' + P(obj(20)) + b'\x81\x05' + P(obj(20)) + P(0x1000) + b'\xc3'
CTOR3 = b'\x8b\xc1\xc2\x0c\x00'     # a constructor of 3 arguments answering this
CMV_CTORS = ('??0CTerrainPal@@QAE@PAVCTerrainMaps@@HH@Z', '??0CAttackMapView@@QAE@HPAVCIniFile@@H@Z',
             '??0CNavMapView@@QAE@HPAVCIniFile@@H@Z')
CMV_OWN = []


def _cmv(n, cmd=0x23):
    ov = {obj(20): P(obj(21)), obj(21): b'\x55' * 0x8000}
    return (regs(), [obj(1), obj(2)] + [0] * 10, ov,
            {'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': n & M,
             'imp:filemanager.dll!?GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z': obj(5),
             '?GetCommandID@SH3Commands@@SAHPBD@Z': cmd},
            [(None, 0x0065b360, P(0x400)),     # (ours: g_cp.tycho.mapRenderLimit, 1.4b's constant 0x400)
             (0x005543e8, '?g_pTerrainPal@@3PAVCTerrainPal@@A', P(0))])


def _cmv_intr(on):
    import emucheck
    for k, code in [(ENG_ALLOC, BUMP)] + [(c, CTOR3) for c in CMV_CTORS]:
        if on:
            emucheck.INTRINSICS[k] = code
        else:
            emucheck.INTRINSICS.pop(k, None)
    (emucheck.SILENT.add if on else emucheck.SILENT.discard)(ENG_ALLOC)     # (its __LINE__ argument differs)


def _cmv_normal(pair):
    name_callees(pair, 0x004a8e40, CMV_SYM)
    name_strings(pair, 0x004a8e40, CMV_SYM)
    CMV_OWN[:] = [(a + 0x4c0, a + 0x4c4) for a in ours(pair, '?g_cp@@3UCommunityPatchOptions@@A')]
    for oa, s in ((0x005543e8, '?g_pTerrainPal@@3PAVCTerrainPal@@A'), (0x00554474, '?g_nMapViews@@3HA'),
                  (0x00554478, '?g_mapViews@@3PAPAVCMapView@@A')):
        name_func(pair, oa, s)
    _cmv_intr(True)
    return [_cmv(0), _cmv(2), _cmv(3, 0x25)]


def _cmv_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _cmv(-3))
        ro2, r2 = run2(pair, f, _cmv(2, 0x99))
    finally:
        _cmv_intr(False)
    nv = ours(pair, '?g_nMapViews@@3HA')[0]
    return [('MapsNb=-3: no map views, returns 0 (1.4b: %d, an allocation of -12 bytes)' % (ro['regs']['eax'] - (1 << 32)
                                                                                        if ro['regs']['eax'] >> 31 else ro['regs']['eax']),
             returned(r) and r['regs']['eax'] == 0 and wint(r, nv) == 0),
            ('2 maps with an unknown MapID: both slots NULL (1.4b leaves them uninitialised)',
             returned(r2) and written(r2, obj(21) + 0x1000, 8) == bytes(8))]


acase2('CreateMapViews', 'sh3exe', 0x004a8e40, CMV_SYM, 'int', 'UI-20', _cmv_normal, _cmv_trigger,
       'trigger: a negative map count and unknown map ids', own_reads=CMV_OWN)


# --------------------------------------------------------------------------- sh3.exe: CMapView::CMapView (UI-20)
MV_SYM = '??0CMapView@@QAE@HPAVCIniFile@@H@Z'
VIEWPORT = ('imp:kernel.dll!?GetViewport@@YAXAAH0@Z', '?Mod_LayoutViewport@@YAXAAH0@Z')     # (1.4b / ours)
VIEWPORT_CODE = bytes.fromhex('8b442404c700200300008b442408c70058020000c3')     # 800 x 600


def _mv_intr(on, alloc=True):
    """the viewport as code; EngAlloc as code answering obj(3) or 0 (silent: its __LINE__ argument differs)."""
    import emucheck
    for k, code in [(v, VIEWPORT_CODE) for v in VIEWPORT] + [(ENG_ALLOC, b'\xb8' + P(obj(3) if alloc else 0) + b'\xc3')]:
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _mv(alloc=True, fill=b'\x77' * 16):
    """the view obj(0) (0x55 everywhere; its vtable's slot 10, called at the end, a stub); EngAlloc answers obj(3)
    (0x77 77 77 77) or 0; InitLayers / LoadConfig stubs (a map section without ZoomLevels: m_zooms keeps the
    constructor's entry)."""
    ov = {obj(0): b'\x55' * 0x100, obj(3): fill}
    return (regs(ecx=obj(0)), [0x23, obj(1), 640] + [0] * 9, ov, {ENG_ALLOC: obj(3) if alloc else 0})


def _mv_normal(pair):
    import emucheck

    name_func(pair, 0x00529198, '??_7CMapView@@6B@')
    name_callees(pair, 0x004a81b0, MV_SYM, skip=VIEWPORT)
    _mv_intr(True)
    return [_mv(fill=P(1) * 4)]


def _mv_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _mv())
        _mv_intr(True, False)
        r2 = run2(pair, f, _mv(False))[1]
    finally:
        _mv_intr(False)
    return [('the one-entry zoom table: zoom level 1 in it (1.4b leaves the allocation\'s bytes: 0x%08x)'
             % wint(ro, obj(3)) if written(ro, obj(3), 4) else 'the one-entry zoom table: zoom level 1 in it (1.4b '
             'leaves the allocation\'s bytes)', returned(r) and written(r, obj(3), 4) == P(1) and
             written(ro, obj(3), 4) is None),
            ('the allocation fails: nothing written through NULL', returned(r2) and not low_reads(r2) and
             not any(a < 0x10000 for a in r2['writes'] if isinstance(a, int)))]


acase2('CMapView::CMapView', 'sh3exe', 0x004a81b0, MV_SYM, 'ptr', 'UI-20', _mv_normal, _mv_trigger,
       'trigger: a view\'s zoom table starts with level 1',
       # (GetViewport's iat; the fresh table, which the normal input fills with level 1 already: the fix's one write
       # leaves it, the trigger's 0x77 fill shows it)
       own_reads=[(0x0051d4a4, 0x0051d4a8), (obj(3), obj(3) + 4)])


# --------------------------------------------------------------------------- sh3.exe: CPageFinal::FillResults (SH3A-05)
FR_SYM = '?FillResults@CPageFinal@@QAEXXZ'


def _fr(objs):
    """CPageFinal obj(0): m_resultText[2] +0x4324 -> obj(1) / obj(2) (text base +0x3c: vtable obj(3), SetText slot 3; m_text +0x48
    set), m_results[2][0xc8] +0x4338 (the object ends at +0x44c8); g_pGame obj(13) -> +0xd8 obj(14) -> the mission
    +0x7e4 obj(15) (objectives +0x27f0 obj(16), count +0x27f4); objective k obj(20 + k): name +0x14, type +0x1c,
    state +0x20. GetString answers 'Done' (obj(6)) as silent code (ours asks again for the length test)."""
    ov = {obj(0) + 0x4324: P(obj(1)) + P(obj(2)), obj(0) + 0x4338: b'\x55' * 0x190, obj(1) + 0x3c: P(obj(3)),
          obj(2) + 0x3c: P(obj(3)), obj(1) + 0x48: P(obj(7)), obj(2) + 0x48: P(obj(7)), obj(6): b'Done\0',
          obj(13) + 0xd8: P(obj(14)), obj(14) + 0x7e4: P(obj(15)),
          obj(15) + 0x27f0: P(obj(16)) + P(len(objs)), obj(16): b''.join(P(obj(20 + k)) for k in range(len(objs)))}
    for k, (name, typ) in enumerate(objs):
        ov[obj(20 + k) + 0x14] = P(obj(40 + k)) + bytes(4) + P(typ) + P(1)
        ov[obj(40 + k)] = name + b'\0'
    ov.update(fake_vtable(obj(3), 8))
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(13)),)]


def _fr_intr(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[GETSTR_KEY] = b'\xb8' + P(obj(6)) + b'\xc2\x04\x00'
        emucheck.SILENT.add(GETSTR_KEY)
    else:
        emucheck.INTRINSICS.pop(GETSTR_KEY, None)
        emucheck.SILENT.discard(GETSTR_KEY)


def _fr_normal(pair):
    name_func(pair, 0x004ca800, GETSTR_KEY)
    name_strings(pair, 0x00455df0, FR_SYM)
    _fr_intr(True)
    return [_fr([(b'Sink the convoy', 0), (b'Return', 1)]), _fr([]), _fr([(b'x' * 100, 1)] * 2)]


def _fr_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _fr([(b'n' * 500, 0), (b'm' * 0x200, 1)]))
    finally:
        _fr_intr(False)
    return [('objective names of 500 / 512 characters (a mission file): their lines dropped, nothing formatted past '
             'the page object (1.4b: %d sprintf into the 200-byte results)' % len(calls_to(ro, 'sprintf')),
             returned(r) and not calls_to(r, 'sprintf') and len(calls_to(ro, 'sprintf')) == 2)]


acase2('CPageFinal::FillResults', 'sh3exe', 0x00455df0, FR_SYM, 'void', 'SH3A-05', _fr_normal, _fr_trigger,
       'trigger: an objective line that would pass the page object is dropped', pops={obj(3) + 0x800 + 16 * 3: 4},
       own_reads=[(obj(6), obj(6) + 8)] + [(obj(40 + k), obj(40 + k) + 0x400) for k in range(4)])   # (the fix's lengths)


# --------------------------------------------------------------------------- sh3.exe: CMenuStrings::Load (UI-48)
MSL_SYM = '?Load@CMenuStrings@@QAEXHPAVMenuItem@@@Z'


def _msl(strings, count=0, n=0):
    """CMenuStrings obj(0): vtable obj(1) (GetMaxStrings slot 3 = n), the CIniFile m_ini +4 (its m_pSections +0x108
    = obj(4)), m_strings +0x130 (obj(5) or 0), m_old +0x134 0, m_count +0x138; the root item obj(6)."""
    ov = {obj(0): P(obj(1)), obj(0) + 4: P(obj(2)), obj(0) + 0x108: P(obj(4)),
          obj(0) + 0x130: P(obj(5) if strings else 0) + P(0) + P(count), obj(6) + 0x3c: P(obj(7)),
          obj(6) + 0x50: P(0)}     # (the root: its text base +0x3c, RemapText slot 4; no children +0x50)
    ov.update(fake_vtable(obj(1), 8))
    ov.update(fake_vtable(obj(7), 8))
    ov.update(fake_vtable(obj(2), 12))
    return regs(ecx=obj(0)), [1, obj(6)] + [0] * 10, ov, {slot(obj(1), 3): n}


def _msl_normal(pair):
    name_callees(pair, 0x004ca680, MSL_SYM)
    name_strings(pair, 0x004ca680, MSL_SYM)
    return [_msl(False)]


acase2('CMenuStrings::Load', 'sh3exe', 0x004ca680, MSL_SYM, 'void', 'UI-48', _msl_normal,
       trig([('a reload (a language change) with strings loaded: the ini\'s section list detached before Destroy, '
              'so the old text stays alive (1.4b: Destroy frees the text the old string pointers point into)',
              _msl(True), lambda r, o: returned(r) and written(r, obj(0) + 0x108, 4) == P(0) and
              r['calls'].index(calls_to(r, 'Destroy')[0]) >= 0 and written(o, obj(0) + 0x108, 4) is None)]),
       'trigger: a language reload keeps the old strings alive', pops={obj(1) + 0x800 + 16 * 3: 0,
                                                                       obj(7) + 0x800 + 16 * 4: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageNetMain::Action (GB-13)
NMA_SYM = '?Action@CPageNetMain@@UAEXM@Z'


def _nma(r1, r2=0, status=2, connect=2):
    """CPageNetMain obj(0): m_state +0x8c 1, m_connect +0x114, m_shutdown +0x118 (0x55); the master chain as
    _nsh's to obj(8) (vtable obj(9): Connect slot 10 answers r1, then r2 (the retry) - one value: r1 = r2 here,
    Shutdown slot 11); GetNetGame answers the game obj(10) (vtable obj(11): GetStatus slot 16, GetError slot 17
    = 5); g_pGame obj(13) (page2a +0x108 -> obj(14), vtable obj(15))."""
    ov = {obj(0) + 0x8c: P(1), obj(0) + 0x114: P(connect) + b'\x55', obj(13) + 0x108: P(obj(14)),
          obj(14): P(obj(15)), obj(10): P(obj(11))}
    rets = {GET_RTC: obj(4), slot(obj(9), 10): r1 & M, slot(obj(11), 16): status, slot(obj(11), 17): 5,
            '?GetNetGame@@YAPAUINetGame@@PAUIMultiplayerSession@@@Z': obj(10)}
    for o, vt, s, val in ((4, 5, 5, obj(6)), (6, 7, 3, obj(8))):
        ov[obj(o)] = P(obj(vt))
        rets[slot(obj(vt), s)] = val
    ov[obj(8)] = P(obj(9))
    for vt in (5, 7, 9, 11):
        ov.update(fake_vtable(obj(vt), 20))
    ov.update(fake_vtable(obj(15), 40))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, rets, [G_PGAME + (P(obj(13)),)]


NMA_POPS = {obj(5) + 0x800 + 0x50: 12, obj(7) + 0x800 + 0x30: 12, obj(9) + 0x800 + 0xa0: 4,
            obj(15) + 0x800 + 16 * 32: 4}     # (page2a: SetStatusTextID slot 32, Close slot 33)


def _nma_normal(pair):
    name_callees(pair, 0x00480c00, NMA_SYM)
    return [_nma(0), _nma(0, connect=1), _nma(0, connect=0)]


def _nma_trigger(pair, f):
    out = []
    for r1, what, want in ((-5, 'a failed connect (error -5)', 1), (0xfbb3 - 0x10000, 'a connect -1101 whose retry '
                            'fails too (same answer)', 1)):
        ro, r = run2(pair, f, _nma(r1))
        out.append(('%s: m_shutdown set, so Back shuts the session down again (1.4b: left as it was)' % what,
                    returned(r) and written(r, obj(0) + 0x118, 1) == bytes([want]) and
                    written(o_ := ro, obj(0) + 0x118, 1) is None))
    ro, r = run2(pair, f, _nma(0, status=1))
    out.append(('a connection whose status is not 2: shut down, m_shutdown set (1.4b: %s)' % ro['outcome'], returned(r) and
                written(r, obj(0) + 0x118, 1) == b'\x01'))
    return out


acase2('CPageNetMain::Action', 'sh3exe', 0x00480c00, NMA_SYM, 'void', 'GB-13', _nma_normal, _nma_trigger,
       'trigger: a failed connect marks the session for shutdown', pops=NMA_POPS,
       own_reads=[(obj(0) + 0x118, obj(0) + 0x119)])


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::FillSecondOfficer (SH3A-51)
FSO_SYM = '?FillSecondOfficer@CPageBarracks@@QAEXXZ'


def _fso(recs):
    """g_crew records 0..12: recs[k] = (id +0x38, health +0x58) (others id -1); AssignOfficer a stub (it refuses:
    nothing moves); the page obj(0) (m_pSkillBars +0x1300 -> obj(1) each); g_pGame obj(13) -> +0xd8 obj(14) -> +0x83c obj(15)."""
    crew = bytearray(13 * 0xe4)
    for k in range(13):
        i_, h = recs.get(k, (-1, 0))
        crew[k * 0xe4 + 0x38:k * 0xe4 + 0x3c] = P(i_ & M)
        crew[k * 0xe4 + 0x58:k * 0xe4 + 0x5c] = P(h)
    ov = {obj(0) + 0x1300: P(obj(1)) * 12, obj(13) + 0xd8: P(obj(14)), obj(14) + 0x83c: P(obj(15))}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [CREW + (bytes(crew),), G_PGAME + (P(obj(13)),)]


def _fso_normal(pair):
    name_callees(pair, 0x0042aea0, FSO_SYM)
    name_func(pair, CREW[0], CREW[1])
    return [_fso({2: (2, 0)}), _fso({2: (-1, 0)}), _fso({2: (2, 1), **{k: (k, 1) for k in (8, 9, 5, 6, 7, 10, 11, 3, 4, 0)}})]


acase2('CPageBarracks::FillSecondOfficer', 'sh3exe', 0x0042aea0, FSO_SYM, 'void', 'SH3A-51', _fso_normal,
       trig([('the second officer hurt, a free post 8, but the move refused (he stays at post 2): no fit officer '
              'brought into post 2 over him (1.4b: AssignOfficer(9, 2) as well)', _fso({2: (2, 1), 9: (9, 0)}),
              lambda r, o: returned(r) and len(calls_to(r, 'AssignOfficer')) == 1 and
              len(calls_to(o, 'AssignOfficer')) == 2)]),
       'trigger: a refused move keeps the hurt second officer')


# --------------------------------------------------------------------------- sh3.exe: CPageSetPlayerName::ListCareers (SH3B-14)
LCA_SYM = '?ListCareers@CPageSetPlayerName@@QAEHXZ'
FIND_KEYS = ('imp:msvcr71.dll!_findfirst', 'imp:msvcr71.dll!_findnext')
# _findfirst / _findnext as code: the next directory name of the table at obj(21) (0x140 bytes each, its pointer
# at obj(20)) into fd->name (+0x14), attrib (+0) _A_SUBDIR; -1 at the table's end (an empty name)
FIND_CODE = (b'\x8b\x4c\x24\x08\x8b\x15' + P(obj(20)) + b'\x80\x3a\x00\x74\x20\xc7\x01\x10\x00\x00\x00\x8d\x49\x14'
             b'\x8a\x02\x88\x01\x42\x41\x84\xc0\x75\xf6\x81\x05' + P(obj(20)) + P(0x140) + b'\x33\xc0\xc3'
             b'\x83\xc8\xff\xc3')


def _lca(names):
    """CPageSetPlayerName obj(0): m_list +0x120 = obj(1) (vtable obj(2): AddItem slot 39), m_names[100][0x32]
    +0x128; no player name; the directories `names`."""
    tab = b''.join(n + bytes(0x140 - len(n)) for n in names) + bytes(0x140)
    ov = {obj(0) + 0x120: P(obj(1)), obj(1): P(obj(2)), obj(20): P(obj(21)), obj(21): tab, obj(7): b'C:\\u\0'}
    ov.update(fake_vtable(obj(2), 48))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'imp:filemanager.dll!?GetUserPath@@YAPADXZ': obj(7), 'imp:msvcr71.dll!_chdir': 0,
             'imp:msvcr71.dll!_mkdir': 0, 'imp:msvcr71.dll!_strcmpi': 1, 'imp:msvcr71.dll!_getcwd': 0},
            [(0x005f5f60, '?g_PlayerName@@3PADA', b'\0')])


def _lca_intr(on):
    import emucheck
    for k in FIND_KEYS:
        if on:
            emucheck.INTRINSICS[k] = FIND_CODE
        else:
            emucheck.INTRINSICS.pop(k, None)


def _lca_normal(pair):
    name_strings(pair, 0x004527f0, LCA_SYM)
    _lca_intr(True)
    return [_lca([b'.', b'..', b'Alpha', b'Beta']), _lca([b'n' * 48])]     # (none at all: SH3B-15's exit)


def _lca_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _lca([b'.', b'L' * 60, b'Gamma']))
    finally:
        _lca_intr(False)
    return [('a career directory with a 60-character name (m_names rows hold 0x32 bytes): skipped, Gamma listed '
             'from its own row (1.4b: copied over the next row; %s)' % ro['outcome'],
             returned(r) and r['regs']['eax'] == 1 and written(r, obj(0) + 0x128, 6) == b'Gamma\0')]


acase2('CPageSetPlayerName::ListCareers', 'sh3exe', 0x004527f0, LCA_SYM, 'int', 'SH3B-14', _lca_normal, _lca_trigger,
       'trigger: a career name that does not fit its row is skipped', pops={obj(2) + 0x800 + 16 * 39: 4})


# --------------------------------------------------------------------------- SH3Sim: CSimSubTorpedoNet::OnNetMessage (A3-REV-05)
STN_SYM = '?OnNetMessage@CSimSubTorpedoNet@@UAEHPAVCSimMsg@@@Z'


def _stn(tube, n=4, torp=(0,), typ=0x97a):
    """this obj(0): the torpedo system +0x80 = obj(3) (tubes +0xac = obj(4), 0x38 each; count +0xb0 = n), the
    target +0x2c = obj(9) (parent +0x2c obj(10)); the message obj(1) (vtable obj(2): type slot 1; tube +0x38);
    tube k's torpedo (+0) obj(5) for k in torp (vtable obj(6): Reset slot 11; its object +0x2c obj(7))."""
    tubes = bytearray(0x38 * 8)
    for k in torp:
        tubes[0x38 * k:0x38 * k + 4] = P(obj(5))
    ov = {obj(0) + 0x2c: P(obj(9)), obj(0) + 0x80: P(obj(3)), obj(3) + 0xac: P(obj(4)) + P(n), obj(4): bytes(tubes),
          obj(9) + 0x2c: P(obj(10)), obj(1): P(obj(2)), obj(1) + 0x38: bytes([tube & 0xff]), obj(5): P(obj(6)),
          obj(5) + 0x2c: P(obj(7))}
    ov.update(fake_vtable(obj(2), 4))
    ov.update(fake_vtable(obj(6), 16))
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {slot(obj(2), 1): typ}


acase2('CSimSubTorpedoNet::OnNetMessage', 'sh3sim', 0x1002b8f0, STN_SYM, 'int',
       'A3-REV-05', lambda pair: (name_callees(pair, 0x1002b8f0, STN_SYM), [_stn(0), _stn(3, torp=()), _stn(2)])[1],
       trig([('an end-of-launch message for tube %d of 4 (from the peer): ignored, returns 1 (1.4b: tube entry %d '
              'past the table, its torpedo re-parented and reset)' % (k, k), _stn(k, torp=(0, 5, 7)),
              (lambda r, o: returned(r) and r['regs']['eax'] == 1 and not calls_to(r, 'ChangeParent') and
               calls_to(o, 'ChangeParent'))) for k in (5, 7)] +
            [('tube -1 (0xff): ignored', _stn(-1, torp=(0, 5, 7)), lambda r, o: returned(r) and
              r['regs']['eax'] == 1 and not calls_to(r, 'ChangeParent') and not low_reads(r))]),
       'trigger: a peer\'s tube index outside the tubes is ignored', pops={obj(2) + 0x800 + 16 * 1: 0},
       own_reads=[(obj(3) + 0xb0, obj(3) + 0xb4)])     # (the fix's bound: m_nTubes)


# --------------------------------------------------------------------------- sh3.exe: CPageCredits::LoadCredits (SH3A-26)
LCR_SYM = '?LoadCredits@CPageCredits@@QAEXXZ'
GET_LANG = 'imp:utils.dll!?GetLanguage@@YAHH@Z'


def _lcr(lang):
    """the page obj(0); GetLanguage answers lang; the credits file does not open (CStdFile::Open answers 0)."""
    return (regs(ecx=obj(0)), [0] * 12, {obj(0): bytes(0x200), obj(30): bytes(0x200)},
            {GET_LANG: lang & M, '?GetLanguage@@YAHH@Z': lang & M, 'imp:filemanager.dll!?Open@CStdFile@@QAE_NPBDIPADH@Z': 0})


def _lcr_normal(pair):
    name_callees(pair, 0x004725d0, LCR_SYM)
    name_strings(pair, 0x004725d0, LCR_SYM)
    return [_lcr(0), _lcr(1), _lcr(2)]


# sprintf as code that copies its first %s argument to obj(30) (the name buffer is on the stack, out of the trace)
SPRINTF_COPY = b'\x56\x57\x8b\x74\x24\x14\xbf' + P(obj(30)) + b'\x8a\x06\x88\x07\x46\x47\x84\xc0\x75\xf6\x5f\x5e\xc3'


def _lcr_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS[SPRINTF_IMP] = SPRINTF_COPY
    try:
        ro, r = run2(pair, f, _lcr(5))
    finally:
        emucheck.INTRINSICS.pop(SPRINTF_IMP, None)
    return [('text language 5 (outside 0..2): the English file name "DATA/Menu/credits" (1.4b formats the '
             'uninitialised name buffer: %r)' % (written(ro, obj(30), 17),),
             returned(r) and written(r, obj(30), 17) == b'DATA/Menu/credits')]


acase2('CPageCredits::LoadCredits', 'sh3exe', 0x004725d0, LCR_SYM, 'void', 'SH3A-26', _lcr_normal, _lcr_trigger,
       'trigger: an unknown text language loads the English credits')


# --------------------------------------------------------------------------- sh3.exe: LoadMapMaterials (UI-43)
LMM_SYM = '?LoadMapMaterials@@YA_NPAVCIniFile@@@Z'
SSCANF_IMP = 'imp:msvcr71.dll!sscanf'


def _lmm(mat=True):
    """the ini obj(1) (vtable obj(2): GetPrivateProfileStringPtr slot 8 answers obj(3)); LoadMapMaterial's texture
    obj(6) or 0, its material obj(5)."""
    ov = {obj(1): P(obj(2)), obj(3): b'0x10,0x10,map.tga\0', obj(5): bytes(0x40)}
    ov.update(fake_vtable(obj(2), 12))
    return (regs(), [obj(1)] + [0] * 11, ov,
            {'imp:kernel.dll!??0sMaterial@@QAE@IIMMMIPAUsTexture@@PAPAUsRuntimeInstance@@@Z': obj(5),
             'imp:filemanager.dll!?LoadTgaTexture@@YAPAUsTexture@@PADII0@Z': obj(6) if mat else 0})


LMM_ALLOC = ('imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')


def _lmm_intr(on, scanf=True):
    """sscanf a silent stub answering 3; EngAlloc (LoadMapMaterial, inlined) answering obj(5)."""
    import emucheck
    for k, code in ([(SSCANF_IMP, b'\xb8\x03\x00\x00\x00\xc3')] if scanf else []) + [(a, b'\xb8' + P(obj(5)) + b'\xc3')
                                                                                    for a in LMM_ALLOC]:
        if on:
            emucheck.INTRINSICS[k] = code
            if k == SSCANF_IMP:
                emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _lmm_normal(pair):
    name_callees(pair, 0x004a8400, LMM_SYM)
    name_strings(pair, 0x004a8400, LMM_SYM)
    name_func(pair, 0x005543f0, '?g_mapIcons@@3PAY03PAUsMaterial@@A')
    name_func(pair, 0x00554440, '?g_pMapBackground@@3PAPAUsMaterial@@A')
    pair.orig.pe.names[0x00554440].discard('?g_mapIcons@@3PAY03PAUsMaterial@@A')    # (paired by order there)
    pair.orig.by_name['?g_mapIcons@@3PAY03PAUsMaterial@@A'] = 0x005543f0
    name_func(pair, 0x00526640, '??_SsMaterial@@6B@')
    name_func(pair, 0x0051da7c, '??_C@_00CNPNBAHC@?$AA@')     # ("")
    _lmm_intr(True)
    return [_lmm(), _lmm(False)]


def _lmm_trigger(pair, f):
    _lmm_intr(False)
    _lmm_intr(True, False)
    try:
        ro, r = run2(pair, f, _lmm())
    finally:
        _lmm_intr(False)
    fm = set(_cstr(pair.new, _cargs(c)[1]) for c in calls_to(r, 'sscanf'))
    fo = set(_cstr(pair.orig, _cargs(c)[1]) for c in calls_to(ro, 'sscanf'))
    return [('the 29 Maps.cfg material entries: read with "0x%%x,0x%%x,%%259s" into tga[260] (1.4b: %s, no bound)'
             % sorted(fo), returned(r) and fm == {b'0x%x,0x%x,%259s'} and len(calls_to(r, 'sscanf')) == 29)]


acase2('LoadMapMaterials', 'sh3exe', 0x004a8400, LMM_SYM, 'bool', 'UI-43', _lmm_normal, _lmm_trigger,
       'trigger: the material file name is read with a bound', pops={obj(2) + 0x800 + 16 * 8: 12},
       partial='sscanf does not run in the emulator: the bound is checked as the format given to it')


# --------------------------------------------------------------------------- sh3.exe: KeyCmd::LoadConfig (UI-04)
KCL_SYM = '?LoadConfig@KeyCmd@@UAEXPAVCIniFile@@@Z'
KCL_ALLOC = ('imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')
# sscanf("0x%X", &key) as code: key = 0x41, answers 1
KCL_SSCANF = b'\x8b\x44\x24\x0c\xc7\x00\x41\x00\x00\x00\xb8\x01\x00\x00\x00\xc3'


def _kcl(n_int, cmd=5):
    """KeyCmd obj(0) (m_keys +0x44 none, m_nbKeys +0x48); the ini obj(1) (vtable obj(2): GetPrivateProfileIntA slot
    10 answers n_int for MaxKeyCommandsNb and CommandsNb alike, GetPrivateProfileStringPtr slot 8 "0x41,,K" for
    every name and key: each command has 10 keys); GetCommandID cmd; new[] answers obj(5) (0x400 bytes);
    WriteMessage a null pointer (obj(22))."""
    ov = {obj(0) + 0x44: bytes(8), obj(1): P(obj(2)), obj(3): b'0x41,,K\0', obj(5): bytes(0x400), obj(22): P(0),
          obj(33): P(0)}
    ov.update(fake_vtable(obj(2), 12))
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov,
            {slot(obj(2), 10): n_int & M, slot(obj(2), 8): obj(3), '?GetCommandID@SH3Commands@@SAHPBD@Z': cmd},
            [(0x0051d470, '__imp_?WriteMessage@@3P6AXPAD@ZA', P(obj(22)))])


def _kcl_intr(on):
    import emucheck
    for k, code in [(SSCANF_IMP, KCL_SSCANF)] + [(a, b'\x8b\x44\x24\x04\xa3' + P(obj(33)) + b'\xb8' + P(obj(5)) + b'\xc3')
                                                for a in KCL_ALLOC]:     # (new[]: its size kept at obj(33))
        if on:
            emucheck.INTRINSICS[k] = code
        else:
            emucheck.INTRINSICS.pop(k, None)


def _kcl_normal(pair):
    name_callees(pair, 0x00516210, KCL_SYM)
    name_strings(pair, 0x00516210, KCL_SYM)
    _kcl_intr(True)
    return [_kcl(1), _kcl(40, 0), _kcl(0), _kcl(5, 0)]     # (keys stored: the trigger, CommandsNb = the maximum)


def _kcl_trigger(pair, f):
    out = []
    try:
        for n, what in ((2, 'MaxKeyCommandsNb = CommandsNb = 2, 10 keys a command'), (12, 'both 12, 10 keys a command'),
                        (-1, 'MaxKeyCommandsNb = CommandsNb = -1')):
            ro, r = run2(pair, f, _kcl(n))
            nb = written(r, obj(0) + 0x48, 4)
            nb = struct.unpack('<I', nb)[0] if nb else 0
            sn = calls_to(r, 'SetName')
            out.append(('%s: at most max(that, 0) keys stored (%d), the table bounded (1.4b: %d keys)'
                        % (what, nb, len(calls_to(ro, 'SetName'))),
                        returned(r) and nb == max(n, 0) and len(sn) == max(n, 0)))
        sz = [x and struct.unpack('<I', x)[0] for x in (written(r, obj(33), 4), written(ro, obj(33), 4))]
        out.append(('MaxKeyCommandsNb = -1: new[] of 0 keys (4 bytes; 1.4b: %r)' % (sz[1],),
                    sz[0] == 4 and sz[1] != 4))
    finally:
        _kcl_intr(False)
    return out


acase2('KeyCmd::LoadConfig', 'sh3exe', 0x00516210, KCL_SYM, 'void', 'UI-04', _kcl_normal, _kcl_trigger,
       'trigger: the key table holds MaxKeyCommandsNb keys at most',
       pops={obj(2) + 0x800 + 16 * 8: 12, obj(2) + 0x800 + 16 * 10: 12})


# --------------------------------------------------------------------------- StateMachineCtl: CReloadCmd::Execute (MIS-43)
RLD_SYM = '?Execute@CReloadCmd@@UAEHAAHPAPADPAVIConsoleOut@@@Z'
STR_CTOR = 'imp:msvcp71.dll!??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBD@Z'
RLD_ALLOC = ('imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')
# EngAlloc as code: a bump allocator from obj(40) (its pointer at obj(39)), 0x40 bytes each
RLD_BUMP = b'\xa1' + P(obj(39)) + b'\x83\x05' + P(obj(39)) + b'\x40\xc3'


def _rld(argc, inst=True, name=b'g'):
    """CReloadCmd obj(0) (vtable obj(1)); argc obj(15), argv obj(16) = ["x.grf", "g"]; out obj(2) (vtable obj(3));
    the game (GetPtr 'emag') obj(12) (vtable obj(13): Message slot 3); globallist -> obj(11) when inst; FindByID
    answers the class instance obj(4) (vtable obj(9): deleting dtor slot 0; next +4 none; m_pClass +0x18 obj(5),
    vtable obj(6): GetName slot 3 obj(7) = name, DetachInstances slot 14 the handle obj(8), vtable obj(14): GetName
    slot 3 obj(7)); EngAlloc a bump allocator."""
    ov = {obj(0): P(obj(1)), obj(2): P(obj(3)), obj(12): P(obj(13)), obj(4): P(obj(9)) + P(0), obj(4) + 0x18: P(obj(5)),
          obj(5): P(obj(6)), obj(8): P(obj(14)), obj(7): name + b'\0', obj(15): P(argc),
          obj(16): P(obj(17)) + P(obj(18)), obj(17): b'x.grf\0', obj(18): b'g\0', obj(10): P(obj(11) if inst else 0),
          obj(39): P(obj(40)), obj(40): bytes(0x400)}
    for v in (1, 3, 6, 9, 13, 14):
        ov.update(fake_vtable(obj(v), 20))
    return (regs(ecx=obj(0)), [obj(15), obj(16), obj(2)] + [0] * 9, ov,
            {'imp:kernel.dll!?GetPtr@sAssocTable@@QAEPAUsVirtual@@I@Z': obj(12),
             'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(4),
             slot(obj(6), 3): obj(7), slot(obj(6), 14): obj(8), slot(obj(14), 3): obj(7)},
            [(0x100060d8, '__imp_?globallist@sRuntimeInstance@@2PAU1@A', P(obj(10)))])


def _rld_intr(on):
    import emucheck
    bs = 'msvcp71.dll!??%s?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@%s'
    emucheck.IMPORT_POP.update({bs % ('0', 'PBD@Z'): 4, bs % ('1', 'XZ'): 0, bs % ('0', 'ABV01@@Z'): 4})  # (thiscall)
    for k in RLD_ALLOC:
        if on:
            emucheck.INTRINSICS[k] = RLD_BUMP
        else:
            emucheck.INTRINSICS.pop(k, None)


def _rld_normal(pair):
    name_callees(pair, 0x10004d90, RLD_SYM)
    _rld_intr(True)
    return [_rld(1), _rld(2, False), _rld(2, name=b'h')]


def _rld_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _rld(2))
    finally:
        _rld_intr(False)
    a = [c['args'][0] for c in calls_to(r, STR_CTOR)]
    ao = [c['args'][0] for c in calls_to(ro, STR_CTOR)]
    return [('"reload x.grf g" with the class g loaded: the map key is made from argv[1], not from the deleted class\'s '
             'name (keys from %s; 1.4b: %s)' % ([hex(x) for x in a], [hex(x) for x in ao]),
             returned(r) and a and set(a) == {obj(18)} and obj(7) in ao)]


acase2('CReloadCmd::Execute', 'statemachinectl', 0x10004d90, RLD_SYM, 'int', 'MIS-43', _rld_normal, _rld_trigger,
       'trigger: the reloaded graph\'s key is the argument string',
       pops={obj(1) + 0x800 + 16 * 2: 0, obj(3) + 0x800 + 16 * 1: 4, obj(13) + 0x800 + 16 * 3: 12,
             obj(9) + 0x800: 4, obj(6) + 0x800 + 16 * 15: 4})


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::Update (MIS-64; its MIS-65 case: part 1)
SUBT_FUNCS = ((0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z'),
              (0x004b7f90, '?GetSpeedKnots@@YAMPAVunit_Ship@@@Z'),
              (0x004b3490, '?UpdatePlayerContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords'
                           '@@PAMMMH@Z'),
              (0x004b8d40, '?SelectPart@CMisSelection@@QAEXHMM@Z'),
              (0x004b7600, '?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z'),
              (0x004bc2b0, '?Update@CSonarStation@@QAEXM@Z'),
              (0x004c11f0, '?Update@CRadarStation@@QAEXM@Z'))
FIND_BY_ID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _stu(sub=True, holder=True):
    """CSubTargeting::Update(dt 0.1), as part 1's MIS-65 case (this obj(0), TDC obj(1), selection obj(2), view obj(3)
    with vtable obj(4), stations obj(7) / obj(8), timers not due), but Get44980 (slot 17) answers the list entry
    obj(11) (controller +0xc obj(12): vtable obj(13), IsKindOf slot 2 true; its unit object +0x2c obj(14); next
    none); the unit's subObjects +0x20 = obj(15) when sub; FindByID answers the selection holder obj(16) (m_selTarget
    +0x2c set) when holder, else none."""
    ov = {obj(0): P(obj(1)) + P(obj(2)) + P(obj(6)), obj(0) + 0x10: P(f32_(5.0)) * 2,
          obj(0) + 0x20: P(obj(7)) + P(obj(8)), obj(1) + 0x34: b'\0', obj(1) + 0xa4: b'\0', obj(2) + 4: P(obj(3)),
          obj(3): P(obj(4)), obj(3) + 0x130: P(obj(5)), obj(11): bytes(0x10), obj(11) + 0xc: P(obj(12)),
          obj(12): P(obj(13)), obj(12) + 0x2c: P(obj(14)), obj(14) + 0x20: P(obj(15) if sub else 0),
          obj(16) + 0x2c: P(obj(17))}
    ov.update(fake_vtable(obj(4), 20))
    ov.update(fake_vtable(obj(13), 4))
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov,
            {slot(obj(4), 17): obj(11), slot(obj(13), 2): 1, FIND_BY_ID: obj(16) if holder else 0},
            [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(9))),
             (0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(10))),
             (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(0)),
             (0x005547f0, '?g_pAimedContact@@3PAUsUnitContact@@A', P(0)),
             (0x005546c8, '?g_bRealismRecognition@@3_NA', b'\1')])


def _stu_intr(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[SUBT_FUNCS[4][1]] = bytes([0xc2, 0x10, 0x00])   # (part 1's note: Observe's bool, codegen)
    else:
        emucheck.INTRINSICS.pop(SUBT_FUNCS[4][1], None)


def _stu_normal(pair):
    for va, sym in SUBT_FUNCS:
        name_func(pair, va, sym)
    _stu_intr(True)
    return [_stu()]


def _stu_trigger(pair, f):
    try:
        out = []
        for kw, what in (({'sub': False, 'holder': False}, 'a unit object without subobjects'),
                         ({'holder': False}, 'a unit object without a selection holder')):
            ro, r = run2(pair, f, _stu(**kw))
            out.append(('%s in the view\'s list: skipped, the update goes on (1.4b: %s)' % (what, ro['outcome']),
                        returned(r) and not ro['outcome'].startswith('return') and
                        len(calls_to(r, FIND_BY_ID)) == (1 if kw.get('sub', True) else 0)))
    finally:
        _stu_intr(False)
    return out


acase2('CSubTargeting::Update', 'sh3exe', 0x004b4fc0, '?Update@CSubTargeting@@QAEXM@Z', 'void', 'MIS-64',
       _stu_normal, _stu_trigger, 'trigger: a unit without a selection holder is skipped',
       pops={obj(4) + 0x800 + 16 * 17: 0, obj(13) + 0x800 + 16 * 2: 4},
       follow=[(None, '?UpdateTDC@CSubTargeting@@QAEX_N@Z')])


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::Init (MIS-64)
STI_SYM = '?Init@CSubTargeting@@QAEXPAUsRefTarget@@PAUsObject@@@Z'
STI_ALLOC = ('imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')
# EngAlloc as code: a bump allocator from obj(40) (its pointer at obj(39)), 0x100 bytes each
STI_BUMP = b'\xa1' + P(obj(39)) + b'\x81\x05' + P(obj(39)) + P(0x100) + b'\xc3'


def _sti(sub=True, holder=True):
    """CSubTargeting obj(0) (no stations yet); Init(player obj(20) (no subobjects), scene obj(21)): the submarine
    (FindSubObjectByID) obj(22) (its object +0x2c obj(24), subObjects obj(25)); new answers 0x100-byte blocks from
    obj(40), each with +4 = the view obj(3) (the selection's m_pView: vtable obj(4), Get44980 slot 17 answers the list
    entry obj(11): controller +0xc obj(12), vtable obj(13) IsKindOf slot 2 true, its unit object +0x2c obj(14) with
    subObjects +0x20 obj(15) when sub); FindByID answers the selection holder obj(16) (m_selTarget set) when holder;
    the constructors stubs; GetGameplaySettings obj(23)."""
    ov = {obj(0): bytes(0x40), obj(20): bytes(0x40), obj(22) + 0x2c: P(obj(24)), obj(24) + 0x20: P(obj(25)),
          obj(23): bytes(0x40), obj(39): P(obj(40)), obj(40): (P(0) + P(obj(3)) + bytes(0xf8)) * 12,
          obj(3): P(obj(4)), obj(26): P(0) + P(obj(3)), obj(27): bytes(0x40), obj(11): bytes(0x10),
          obj(11) + 0xc: P(obj(12)), obj(12): P(obj(13)),
          obj(12) + 0x2c: P(obj(14)), obj(14) + 0x20: P(obj(15) if sub else 0), obj(16) + 0x2c: P(obj(17))}
    ov.update(fake_vtable(obj(4), 20))
    ov.update(fake_vtable(obj(13), 4))
    return (regs(ecx=obj(0)), [obj(20), obj(21)] + [0] * 10, ov,
            {'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(22), slot(obj(4), 17): obj(11),
             slot(obj(13), 2): 1, FIND_BY_ID: obj(16) if holder else 0,
             'imp:utils.dll!?GetGameplaySettings@@YAPAUGameplaySettings@@XZ': obj(23),
             # (the constructors answer `this`: the selection obj(26) (m_pView +4), the others obj(27))
             '??0CMisSelection@@QAE@PAVunit_Submarine@@PAVCZonesProps@@@Z': obj(26), '??0SelTarget@@QAE@XZ': obj(27),
             '??0CTDC@@QAE@PAVwpn_SubTorpedoSys@@@Z': obj(27), '??0CSonarStation@@QAE@PAUsRuntimeInstance@@@Z': obj(27),
             '??0CRadarStation@@QAE@PAUsObject@@@Z': obj(27)},
            [(0x005546c8, '?g_bRealismRecognition@@3_NA', b'\0')])


def _sti_intr(on):
    import emucheck
    for k in STI_ALLOC:
        if on:
            emucheck.INTRINSICS[k] = STI_BUMP
        else:
            emucheck.INTRINSICS.pop(k, None)


def _sti_normal(pair):
    for va, sym in ((0x004b77d0, '??0CTDC@@QAE@PAVwpn_SubTorpedoSys@@@Z'),
                    (0x004b8770, '??0CMisSelection@@QAE@PAVunit_Submarine@@PAVCZonesProps@@@Z'),
                    (0x004b88d0, '?Selection_AddObjectTree@@YAXPAPAUsAutoList@@PAUsObject@@_N@Z'),
                    (0x004b8600, '??0SelTarget@@QAE@XZ'), (0x004bbd20, '??0CSonarStation@@QAE@PAUsRuntimeInstance@@@Z'),
                    (0x004c03f0, '??0CRadarStation@@QAE@PAUsObject@@@Z')):
        name_func(pair, va, sym)
    name_callees(pair, 0x004b4200, STI_SYM)
    _sti_intr(True)
    return [_sti()]


def _sti_trigger(pair, f):
    try:
        out = []
        for kw, what in (({'sub': False, 'holder': False}, 'a unit object without subobjects'),
                         ({'holder': False}, 'a unit object without a selection holder')):
            ro, r = run2(pair, f, _sti(**kw))
            out.append(('%s in the view\'s list: skipped, Init goes on to the stations (1.4b: %s)' % (what, ro['outcome']),
                        returned(r) and not ro['outcome'].startswith('return') and calls_to(r, '??0CRadarStation')))
    finally:
        _sti_intr(False)
    return out


acase2('CSubTargeting::Init', 'sh3exe', 0x004b4200, STI_SYM, 'void', 'MIS-64', _sti_normal, _sti_trigger,
       'trigger: a unit without a selection holder is skipped',
       pops={obj(4) + 0x800 + 16 * 17: 0, obj(13) + 0x800 + 16 * 2: 4})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::GetSavedFilesPerPatrol (A2-EXE-05)
GSF_SYM = '?GetSavedFilesPerPatrol@CGameInfo@@QAEXH@Z'
GSF_CLEAN = '?StabCleanSaveLeftovers@@YAXXZ'
# strstr (cdecl) as code
STRSTR_CODE = bytes.fromhex('5657' '8B74240C' '8B7C2410' '8BC6' '8A0F' '84C9' '7410' '3808' '7504' '40' '47' 'EBF2'
                            '803E00' '7408' '46' 'EBE4' '8BC6' '5F5E' 'C3' '33C0' '5F5E' 'C3')
FIND_FILE_CODE = FIND_CODE.replace(b'\xc7\x01\x10\x00\x00\x00', b'\xc7\x01\x20\x00\x00\x00')   # (plain files)
GSF_SAVES = obj(50) + 0x6dd8 + 0x614c       # patrol 1's m_saves[100][0x20] (career 0's patrols at obj(50))


def _gsf(names):
    """CGameInfo obj(0) (career 0 +0x1d9ce8; its patrols +0x1d9944 -> obj(50), 0x6dd8 each); patrol 1; the
    directory's files `names` (the FIND_FILE_CODE table at obj(21)); chdir succeeds; m_saves prefilled with 0xee."""
    tab = b''.join(n + bytes(0x140 - len(n)) for n in names) + bytes(0x140)
    ov = {obj(0) + 0x1d9944: P(obj(50)), obj(0) + 0x1d9ce8: P(0), obj(50) + 0x6dd8 + 0x6000: b'\xee' * 0xe00,
          obj(20): P(obj(21)), obj(21): tab, obj(7): b'C:\\u\0'}
    return (regs(ecx=obj(0)), [1] + [0] * 11, ov,
            {'imp:filemanager.dll!?GetUserPath@@YAPADXZ': obj(7), 'imp:msvcr71.dll!_chdir': 0,
             'imp:msvcr71.dll!_getcwd': 0, 'imp:msvcr71.dll!_stricmp': 0},
            [(0x005f5f60, '?g_PlayerName@@3PADA', b'P\0')])


def _gsf_intr(on):
    import emucheck
    for k, code in ([(a, FIND_FILE_CODE) for a in FIND_KEYS] + [('imp:msvcr71.dll!strstr', STRSTR_CODE),
                    ('imp:msvcr71.dll!strlen', __import__('t7cases_fixb').CRT_CODE['strlen']), (GSF_CLEAN, b'\xc3')]):
        if on:
            emucheck.INTRINSICS[k] = code
        else:
            emucheck.INTRINSICS.pop(k, None)
    (emucheck.SILENT.add if on else emucheck.SILENT.discard)(GSF_CLEAN)


def _gsf_normal(pair):
    name_callees(pair, 0x004f8f80, GSF_SYM, skip=(None,))
    name_strings(pair, 0x004f8f80, GSF_SYM)
    _gsf_intr(True)
    # (no .cfg: every save listed differs by design -- 1.4b leaves the file name's tail behind the name in its slot,
    # and an empty folder takes the GW-GetSavedFilesPerPatrol exit)
    return [_gsf([b'readme.txt', b'notes.txt'])]


def _gsf_trigger(pair, f):
    nm = b'crew_config_' + b'N' * 31 + b'.cfg'          # 47 characters: the name (31) fits its 32-byte slot
    try:
        ro, r = run2(pair, f, _gsf([nm]))
    finally:
        _gsf_intr(False)
    return [('a save crew_config_<31 characters>.cfg: m_saves[0] = the name, m_saves[1] untouched (1.4b: the whole '
             'file name copied into the 32-byte slot first, 16 bytes into m_saves[1]: %r)'
             % (written(ro, GSF_SAVES + 0x20, 16),),
             returned(r) and written(r, GSF_SAVES, 32) == b'N' * 31 + b'\0' and
             not written(r, GSF_SAVES + 0x20, 1) and written(ro, GSF_SAVES + 0x20, 1))]


acase2('CGameInfo::GetSavedFilesPerPatrol', 'sh3exe', 0x004f8f80, GSF_SYM, 'void', 'A2-EXE-05', _gsf_normal,
       _gsf_trigger, 'trigger: the save name is cut from the file name, not through its slot')


# --------------------------------------------------------------------------- SimData: LoadPlatforms / LoadRoster (MIS-24)
FCLOSE_KEY = 'imp:msvcr71.dll!_findclose'


def _ldir(names, nargs):
    """this obj(0); dir obj(3) "d\\"; the list obj(4); kind 5 (none of the unit kinds); the directory entries
    `names` (folders: FIND_CODE's table at obj(21), empty: _findfirst fails)."""
    tab = b''.join(n + bytes(0x140 - len(n)) for n in names) + bytes(0x140)
    return (regs(ecx=obj(0)), [obj(3), obj(4), 5][:nargs] + [0] * (12 - nargs),
            {obj(0): bytes(0x40), obj(3): b'd\\\0', obj(4): bytes(0x10), obj(20): P(obj(21)), obj(21): tab})


def _ldir_intr(on, quiet):
    """_findfirst / _findnext as FIND_CODE; _findclose silent (the normal inputs: ours closes the handle always)."""
    import emucheck
    for k in FIND_KEYS:
        if on:
            emucheck.INTRINSICS[k] = FIND_CODE
        else:
            emucheck.INTRINSICS.pop(k, None)
    if on and quiet:
        emucheck.INTRINSICS[FCLOSE_KEY] = b'\xc3'
        emucheck.SILENT.add(FCLOSE_KEY)
    else:
        emucheck.INTRINSICS.pop(FCLOSE_KEY, None)
        emucheck.SILENT.discard(FCLOSE_KEY)


def _ldir_case(name, ova, sym, nargs, first_fail):
    own = []

    def normal(pair):
        name_strings(pair, ova, sym)
        own[:] = [(a, a + 4) for a in ours(pair, '__imp___findclose')]     # (the fix's call: its iat slot)
        _ldir_intr(True, True)
        return [_ldir([b'.', b'..'], nargs)]

    def trigger(pair, f):
        _ldir_intr(True, False)
        try:
            out = []
            ro, r = run2(pair, f, _ldir([b'.', b'..'], nargs))
            out.append(('a folder listed to its end: the find handle closed once (1.4b: %d _findclose)'
                        % len(calls_to(ro, '_findclose')), returned(r) and len(calls_to(r, '_findclose')) == 1 and
                        not calls_to(ro, '_findclose')))
            if first_fail:
                ro, r = run2(pair, f, _ldir([], nargs))
                out.append(('_findfirst fails: returns without a pass over the unset find data (1.4b: %d _findnext)'
                            % len(calls_to(ro, '_findnext')), returned(r) and not calls_to(r, '_findnext') and
                            calls_to(ro, '_findnext')))
        finally:
            _ldir_intr(False, False)
        return out

    acase2(name, 'simdata', ova, sym, 'void', 'MIS-24', normal, trigger,
           'trigger: the find handle is closed; a failed _findfirst returns', own_reads=own)


_ldir_case('CPlatformsLibrary::LoadPlatforms', 0x1000f830, '?LoadPlatforms@CPlatformsLibrary@@AAEXPADPAV?$TVector@PAX@@H@Z',
           3, True)
_ldir_case('CCountry::LoadRoster', 0x10012ef0, '?LoadRoster@CCountry@@AAEXPADPAV?$TVector@PAX@@@Z', 2, False)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ShowCategoryInfo (SH3A-58, part 2)
SCI_SYM = '?ShowCategoryInfo@CPageBarracks@@QAEXH_N@Z'
SCI_AMMO = 0x00566a78      # 1.4b: g_subAmmoCfg[0].m_foreTubes (0xa5c each, 12 boats)
SCI_NAMES = []


def _sci(cfg, cat=8, full=True, items=(0x12, 0x20)):
    """the barracks page obj(0): no selection (+0x133c..0x1344 -1), the texts +0x2c38.. obj(1) (vtable obj(2):
    MoveTo slot 14); m_nCatItems[cat] +0x32d8 (count [15]) = items, m_nBoatCfg +0x35d8 = cfg; text language 2 (no
    MoveTo); MenuStr answers obj(5); g_pGame's CGameInfo obj(0x30) (every item on board)."""
    row = b''.join(P(x) for x in items) + bytes(4 * (15 - len(items))) + P(len(items))
    ov = {obj(0) + 0x133c: P(M) * 3, obj(0) + 0x2c38: P(obj(1)) * 3, obj(0) + 0x32d8 + cat * 0x40: row,
          obj(0) + 0x35d8: P(cfg & M), obj(1): P(obj(2)), obj(5): b'x\0'}
    ov.update(fake_vtable(obj(2), 16))
    from t7cases_fixb import _game
    g, data = _game({0x1da38c: bytes(0x100)})
    ov.update(g)
    return (regs(ecx=obj(0)), [cat, int(full)] + [0] * 10, ov,
            {GETSTR_KEY: obj(5), 'imp:utils.dll!?GetLanguage@@YAHH@Z': 2, '?GetLanguage@@YAHH@Z': 2,
             '?IsCategoryFull@CPageBarracks@@QAE_NH@Z': 0}, data)     # (not full: the flooding rows' sprintf("\\n\\n\\n") gets an unused extra argument in 1.4b, codegen)


def _sci_normal(pair):
    name_callees(pair, 0x0042e800, SCI_SYM, skip=('?BarracksRepairHours@hooks@cp@@YA_NMPAD@Z',))
    name_strings(pair, 0x0042e800, SCI_SYM)
    name_func(pair, 0x00566058, '?g_MenuStrings@@3VCMenuStrings@@A')
    # (in a full run another name lands on 0x566058 first and sorts before it: only ours, the others back in the
    # trigger)
    SCI_NAMES[:] = [set(pair.orig.pe.names[0x00566058])]
    pair.orig.pe.names[0x00566058] = {'?g_MenuStrings@@3VCMenuStrings@@A'}
    return [_sci(3), _sci(11), _sci(0, 2, False, (1, 2)), _sci(5, 8, False)]


def _sci_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _sci(12))
    finally:
        if SCI_NAMES:
            pair.orig.pe.names[0x00566058] = SCI_NAMES[0]
    sp = [c for c in calls_to(r, 'sprintf') if len(c['args']) == 4]       # (the "%s %d\\n" rows)
    a = SCI_AMMO + 12 * 0xa5c
    return [('m_nBoatCfg 12 (no g_subAmmoCfg entry): the torpedo counts are 0 + 1 / 0 + 2, no read past the table '
             '(1.4b reads g_subAmmoCfg[12]: %s)' % _reads_in(ro, a, a + 4),
             returned(r) and [_cargs(c)[3] for c in sp] == [1, 2] and _reads_in(ro, a, a + 4))]


acase2('CPageBarracks::ShowCategoryInfo', 'sh3exe', 0x0042e800, SCI_SYM, 'void', 'SH3A-58', _sci_normal, _sci_trigger,
       'trigger: a boat configuration without an ammo entry', pops={obj(2) + 0x800 + 16 * 14: 20},
       partial='site 3 (ResetCrewState\'s touched[11]): in 1.4b\'s frame the byte past touched[11] (esp+0x23) is '
               'padding before cats[], so the overflow has no effect a test could see')


# --------------------------------------------------------------------------- sh3.exe: CPageTransfer::FillFlotillas (SH3B-20)
FFL_SYM = '?FillFlotillas@CPageTransfer@@QAEXXZ'
FFL_ADDMIN = 'imp:simdata.dll!?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z'
FFL_DATE = 19400615
GI = obj(0x30)          # (_game's CGameInfo)


def _ffl(nb, active=None):
    """the transfer page obj(0) (every dword of its first 8 KB -> obj(6), a blank menu item: m_ids +0x108 is filled
    by the function); the career (g_pGame's CGameInfo): m_flotList +0x1fe9dc = 0x386.., m_flotillaIdx +0x1d9e3c 0,
    m_nbFlotilla +0x236350 = nb, flotilla i (0x7800 each): id +0x236358 = 0x386 + i, one base 1939-01 .. 1945-05
    (active at the date 1940-06-15) when i < active."""
    active = nb if active is None else active
    f = {0x1fe9dc: b''.join(P(0x386 + k) for k in range(10)), 0x1d9e3c: P(0), 0x236350: P(nb)}
    for i in range(nb):
        o = i * 0x7800
        f[0x236358 + o] = P(0x386 + i)
        f[0x2377f4 + o] = P(1939 if i < active else 1946)
        f[0x237828 + o] = P(1)
        f[0x237878 + o] = P(1)
        f[0x2378f4 + o] = P(1945)
        f[0x23791c + o] = P(5)
    from t7cases_fixb import _game
    ov, data = _game(f)
    ov.update({obj(0): P(obj(6)) * 0x800, obj(6): bytes(0x400), obj(5): b'x\0'})
    return regs(ecx=obj(0)), [0] * 12, ov, {}, data


def _ffl_intr(on):
    """AddMinutesToDateAndTime writes FFL_DATE; MenuStr answers obj(5), silent (ours asks twice: SH3B-52)."""
    import emucheck
    for k, code in ((FFL_ADDMIN, b'\x8b\x44\x24\x10\xc7\x00' + P(FFL_DATE) + b'\xc3'),
                    (GETSTR_KEY, b'\xb8' + P(obj(5)) + b'\xc2\x04\x00')):
        if on:
            emucheck.INTRINSICS[k] = code
        else:
            emucheck.INTRINSICS.pop(k, None)
    (emucheck.SILENT.add if on else emucheck.SILENT.discard)(GETSTR_KEY)


def _ffl_normal(pair):
    name_func(pair, 0x004d6700, FFL_ADDMIN[4 + len('simdata.dll!'):])
    _ffl_intr(True)
    return [_ffl(3), _ffl(8), _ffl(5, 2)]


def _ffl_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _ffl(10))
    finally:
        _ffl_intr(False)
    return [('10 flotillas active at the date (m_ids holds 8): ids 0..7 listed, nothing written past m_ids (1.4b '
             'writes m_ids[8], m_ids[9] over the next fields: %r)' % (written(ro, obj(0) + 0x128, 8),),
             returned(r) and written(r, obj(0) + 0x108, 32) == b''.join(P(0x386 + k) for k in range(8)) and
             written(r, obj(0) + 0x128, 8) in (None, P(obj(6)) * 2) and
             written(ro, obj(0) + 0x128, 8) == P(0x38e) + P(0x38f))]


acase2('CPageTransfer::FillFlotillas', 'sh3exe', 0x00466080, FFL_SYM, 'void', 'SH3B-20', _ffl_normal, _ffl_trigger,
       'trigger: more than 8 active flotillas')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::BalanceGive (A3-G1-20)
BGV_SYM = '?BalanceGive@CPageBarracks@@QAEXPAH00_N0PA_N@Z'
BGV_RANGES = 0x0056e720     # 1.4b: g_CrewRanges (first, last), 12 categories


def _bgv(pair, n_fit, count):
    """category 3 (the only source: cats obj(2), counts obj(3)+0x10 with counts[3] = count) has n_fit fit, rested
    seamen at the start of its g_CrewRanges range; target 5 (targets obj(4)); low; MoveCrew answers true; the page
    obj(0) (no damage / flooding); t obj(5), changed obj(6)."""
    first, last = 3, 6      # (g_CrewRanges is set at run time: category 3 = crew 3 .. 5 here, the others empty)
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i in range(first, first + n_fit):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(i)
    counts = [0] * 12
    counts[3] = count
    from t7cases_fixb import _game
    ov, data = _game({0x30: bytes(0x40)})       # (m_compState 0: every target weak)
    ov.update({obj(0): bytes(0x200), obj(2): P(3) + P(M) * 11, obj(3): bytes(0x10) + b''.join(P(x) for x in counts),
               obj(4): P(5) + P(M) * 11, obj(5): P(7), obj(6): b'\0'})
    return (regs(ecx=obj(0)), [obj(2), obj(3) + 0x10, obj(4), 1, obj(5), obj(6)] + [0] * 6, ov,
            {'?MoveCrew@CPageBarracks@@QAE_NHHPAH@Z': 1},
            data + [CREW + (bytes(crew),), (BGV_RANGES, '?g_CrewRanges@@3PAUCCrewRange@@A',
                                            b''.join(P(3) + P(6) if k == 3 else P(0) * 2 for k in range(12))),
                    ])



def _bgv_normal(pair):
    name_callees(pair, 0x00428b00, BGV_SYM)
    name_func(pair, BGV_RANGES, '?g_CrewRanges@@3PAUCCrewRange@@A')
    name_func(pair, CREW[0], CREW[1])
    return [_bgv(pair, 2, 3), _bgv(pair, 0, 2), _bgv(pair, 1, 2)]


def _bgv_trigger(pair, f):
    ro, r = run2(pair, f, _bgv(pair, 2, 1))
    return [('category 3 emptied by its first move (counts[3] 1, two fit seamen): the scan stops, one move, '
             'counts[-1] untouched (1.4b: %d moves, counts[-1] %r, reads g_CrewRanges[-1])'
             % (len(calls_to(ro, 'MoveCrew')), written(ro, obj(3) + 0xc, 4)),
             returned(r) and len(calls_to(r, 'MoveCrew')) == 1 and not written(r, obj(3) + 0xc, 4) and
             (written(ro, obj(3) + 0xc, 4) or len(calls_to(ro, 'MoveCrew')) > 1 or _reads_in(ro, BGV_RANGES - 8, BGV_RANGES)))]


acase2('CPageBarracks::BalanceGive', 'sh3exe', 0x00428b00, BGV_SYM, 'void', 'A3-G1-20', _bgv_normal, _bgv_trigger,
       'trigger: an emptied source category ends its scan')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::RecoverCrew (SH3A-40)
RCV_SYM = '?RecoverCrew@CPageBarracks@@QAEXMH@Z'


def _rcv(n, hp):
    """RecoverCrew(n, category 3): g_CrewRanges[3] = crew 20 .. 21 (set at run time), both members (id set, already
    wounded: kind 1) with m_hitPoints (+0xa0) hp, everyone else empty; not the damage-control category;
    TickRecovery runs for real (1 hit point each); the page obj(0)."""
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i in (20, 21):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(i)
        crew[i * 0xe4 + 0x58:i * 0xe4 + 0x5c] = P(1)
        crew[i * 0xe4 + 0xa0:i * 0xe4 + 0xa4] = P(f32_(hp))
    from t7cases_fixb import _game
    ov, data = _game({0: bytes(0x100)})
    ov[obj(0)] = bytes(0x2000)
    return (regs(ecx=obj(0)), [f32_(n), 3] + [0] * 10, ov, {},
            data + [CREW + (bytes(crew),), (BGV_RANGES, '?g_CrewRanges@@3PAUCCrewRange@@A',
                                            b''.join(P(20) + P(22) if k == 3 else P(0) * 2 for k in range(12))),
                    (0x00541c6c, '?g_dcCategory@@3HA', P(M))])


def _rcv_normal(pair):
    name_callees(pair, 0x00427bc0, RCV_SYM, skip=(None,))
    name_func(pair, BGV_RANGES, '?g_CrewRanges@@3PAUCCrewRange@@A')
    name_func(pair, CREW[0], CREW[1])
    return [_rcv(2.0, 3.0), _rcv(1.5, 3.0), _rcv(4.0, 3.0)]


def _rcv_trigger(pair, f):
    out = []
    for n, what in ((5.0, 'the pass loop (n 5 >= the 2 members)'), (3.0, 'the random draws (n 1 left)')):
        ro, r = run2(pair, f, _rcv(n, 0.5))
        out.append(('two members at 0.5 hit points, %s: after one hit each both are in (-1, 0), the loop ends '
                    '(1.4b: %s)' % (what, ro['outcome']),
                    returned(r) and 'timeout' in ro['outcome']))
    return out


acase2('CPageBarracks::RecoverCrew', 'sh3exe', 0x00427bc0, RCV_SYM, 'void', 'SH3A-40', _rcv_normal, _rcv_trigger,
       'trigger: members left with fractional hit points end the loops',
       follow=[(0x00427af0, '?TickRecovery@CPageBarracks@@QAEXH@Z')])


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::UpdateContact (MIS-57)
UCT_SYM = '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z'


def _uct(leader, flags=0):
    """the A3-G2-16 case's report (t7cases_fixb._ucontact: the unit obj(1) already has the contact obj(3)), the unit
    of a group obj(7) (m_pGroup +0x74; IsType slot 1 false: a sensor contact) whose leader (+0x34) is obj(8) or none;
    the group has a contact (obj(9)) when it has a leader."""
    from t7cases_fixb import _ucontact
    rg, args, ov, rets, data = _ucontact(0.0, flags)
    ov.update({obj(1) + 0x74: P(obj(7)), obj(7): bytes(0x40), obj(7) + 0x34: P(obj(8) if leader else 0),
               obj(8): bytes(0x80)})
    if leader:      # (the group has its contact obj(9), next in the list: no recursive call, which runs for real
        # once another case has named UpdateContact and then differs by its EngAlloc __LINE__)
        ov.update({obj(3) + 4: P(obj(9)), obj(9): bytes(0x140), obj(9) + 0xf4: P(obj(7))})
    rets = dict(rets)
    rets[slot(obj(2), 1)] = 0
    return rg, args, ov, rets, data


acase2('CContactsManager::UpdateContact (MIS-57)', 'sh3exe', 0x004b3710, UCT_SYM, 'ptr', 'MIS-57',
       lambda pair: [_uct(True), _uct(True, 0x01)],
       trig([('a sensor report of a unit whose group has no leader: no group contact made (1.4b: reads the missing '
              'leader)', _uct(False), lambda r, o: returned(r) and r['regs']['eax'] == obj(3) and
              not calls_to(r, 'UpdateContact') and not o['outcome'].startswith('return'))]),
       'trigger: a leaderless group gets no group contact', pops={obj(2) + 0x800: 0, obj(2) + 0x810: 4})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::LoadCrewConfig (A2-EXE-02)
LCC_SYM = '?LoadCrewConfig@CGameInfo@@QAEXXZ'
LCC_INT = 'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z'
# GetPrivateProfileIntA (thiscall: section, key, default) as code: "Grad.." -> the dword at obj(31), "NrComp" -> -1
# (every post empty), any other key its default
LCC_INT_CODE = (b'\x8b\x44\x24\x08' b'\x80\x38\x47' b'\x74\x0d' b'\x80\x78\x02\x43' b'\x74\x0f' b'\x8b\x44\x24\x0c'
                b'\xc2\x0c\x00' b'\xa1' + P(obj(31)) + b'\xc2\x0c\x00' b'\x83\xc8\xff' b'\xc2\x0c\x00')
LCC_NAMES = ((0x005f6238, '?g_crew@@3PAUSCrewRec@@A'), (0x005fcdfc, '?g_nOfficers@@3HA'),
             (0x005fce00, '?g_nPettyOfficers@@3HA'), (0x005fce04, '?g_nSeamen@@3HA'),
             (0x005fd928, '?g_crewIni_a@@3VCIniFile@@A'), (0x0051da7c, '??_C@_00CNPNBAHC@?$AA@'))


def _lcc(grade):
    """CGameInfo obj(0); the crew ini answers Grad = grade for every CREW_MEMBER, NrComp -1 (every post empty),
    other numbers their defaults (no qualifications, no medals); g_crew's 121 records zero."""
    return (regs(ecx=obj(0)), [0] * 12, {obj(0): bytes(0x100), obj(31): P(grade)}, {},
            [CREW + (bytes(121 * 0xe4),)])


def _lcc_intr(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[LCC_INT] = LCC_INT_CODE
    else:
        emucheck.INTRINSICS.pop(LCC_INT, None)


def _lcc_normal(pair):
    for va, sym in LCC_NAMES:
        name_func(pair, va, sym)
    _lcc_intr(True)
    return [_lcc(6), _lcc(7), _lcc(8)]     # (grades 3 and 1 fault in 1.4b with this empty game info)


def _lcc_grade(pair, x, side, i):
    base = CREW[0] if side == 'o' else pair.new.by_name[CREW[1]]
    b = written(x, base + i * 0xe4 + 0x48, 4)
    return struct.unpack('<i', b)[0] if b else None


def _lcc_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _lcc(12))
    finally:
        _lcc_intr(False)
    return [('Grad 12 in every crew record, every post empty: record 1 keeps 12 as 1.4b (H.sie\'s BdU tonnage); '
             'records 0 and 2 are clamped to 8 (1.4b: %s)' % [_lcc_grade(pair, ro, 'o', i) for i in range(3)],
             returned(r) and [_lcc_grade(pair, r, 'n', i) for i in range(3)] == [8, 12, 8] and
             _lcc_grade(pair, ro, 'o', 1) == 12)]


acase2('CGameInfo::LoadCrewConfig', 'sh3exe', 0x004ef450, LCC_SYM, 'void', 'A2-EXE-02', _lcc_normal, _lcc_trigger,
       'trigger: an empty record 1 keeps its grade value')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateCrew (SH3A-58 site 1, SH3A-60)
UCR_SYM = '?UpdateCrew@CPageBarracks@@QAEXM@Z'
UCR_GAUGE = 0x00566898      # 1.4b: g_zoneGaugeIdx[200] (char)


def _ucr(ship=True, ztype=None):
    """the barracks page obj(0): m_pPlayerShip +0x288c = obj(10) (no weapons +0x2bc) or none (FindSubObjectByID then
    answers none); g_FullSelNodes -> the node obj(11) (m_pOwner +0xc obj(12): vtable obj(13), deleting dtor slot 0;
    m_pPoint +0x14 obj(14) -> zone +0x10 obj(15) with m_nType +8 = ztype) or no node; g_zoneGaugeIdx all -1 (no
    zone shown)."""
    ov = {obj(0) + 0x288c: P(obj(10) if ship else 0), obj(10): bytes(0x300), obj(11): bytes(0x18),
          obj(11) + 0xc: P(obj(12)), obj(11) + 0x14: P(obj(14)), obj(12): P(obj(13)), obj(14): bytes(0x20),
          obj(14) + 0x10: P(obj(15)), obj(15): bytes(8) + P((ztype or 0) & M)}
    ov.update(fake_vtable(obj(13), 4))
    from t7cases_fixb import _game
    g, data = _game({0: bytes(0x100)})
    ov.update(g)
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov,
            {'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z': 0},
            data + [(0x005547d4, '?g_FullSelNodes@@3PAUsAutoList@@A', P(obj(11) if ztype is not None else 0)),
                    (UCR_GAUGE, '?g_zoneGaugeIdx@@3PADA', b'\xff' * 200)])


def _ucr_normal(pair):
    for va, sym in ((0x004e1a20, '?IsPlayerSubmerged@CGameInfo@@QAEHPAVCGameSim@@@Z'),
                    (0x0042a770, '?UpdateCompartment@CPageBarracks@@QAEXHPAMH0@Z')):
        name_func(pair, va, sym)
    name_func(pair, UCR_GAUGE, '?g_zoneGaugeIdx@@3PADA')
    name_func(pair, 0x005547d4, '?g_FullSelNodes@@3PAUsAutoList@@A')
    return [_ucr(), _ucr(ztype=5), _ucr(ztype=199)]


def _ucr_trigger(pair, f):
    ro, r = run2(pair, f, _ucr(ztype=250))
    a = UCR_GAUGE + 250
    return [('SH3A-58 (1): a damage zone of type 250 (g_zoneGaugeIdx holds 200): dropped like an unknown zone, its '
             'owner deleted, no read past the table (1.4b reads g_zoneGaugeIdx[250]: %s)' % _reads_in(ro, a, a + 1),
             returned(r) and len(calls_to(r, slot(obj(13), 0))) == 1 and _reads_in(ro, a, a + 1))]


acase2('CPageBarracks::UpdateCrew', 'sh3exe', 0x00435b30, UCR_SYM, 'void', 'SH3A-58', _ucr_normal, _ucr_trigger,
       'trigger: a zone type past g_zoneGaugeIdx is dropped', pops={obj(13) + 0x800: 4})
acase2('CPageBarracks::UpdateCrew (SH3A-60)', 'sh3exe', 0x00435b30, UCR_SYM, 'void', 'SH3A-60', _ucr_normal,
       trig([('no player ship and none found (no damage controller): returns', _ucr(ship=False),
              lambda r, o: returned(r) and not o['outcome'].startswith('return'))]),
       'trigger: a boat without the damage controller', pops={obj(13) + 0x800: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateCompartment (SH3A-60)
UCM_SYM = '?UpdateCompartment@CPageBarracks@@QAEXHPAMH0@Z'
UCM_GETSEL = '?GetSelectionA@CSubTargeting@@QAEPAVCZonesProps@@XZ'


def _ucm(sub=True, sel=True):
    """UpdateCompartment(zone type 1, open obj(5) = 0.5, category 3, closed obj(6) = 0) on the page obj(0) (no damage
    yet: the damage grows); g_pSubWeapon obj(9) or none; its GetSelectionA answers obj(20) (zone types +0x30 ->
    obj(21), 0x44 each) or none; g_pGame's CGameInfo zero."""
    from t7cases_fixb import _game
    ov, data = _game({0: bytes(0x100), 0x1d9e00: bytes(0x100)})
    ov.update({obj(0): bytes(0x400), obj(5): P(f32_(0.5)), obj(6): P(0), obj(20) + 0x30: P(obj(21)),
               obj(21): bytes(0x100)})
    ov[obj(22)] = P(obj(20) if sel else 0)
    return (regs(ecx=obj(0)), [1, obj(5), 3, obj(6)] + [0] * 8, ov, {},
            data + [(0x005546c4, '?g_pSubWeapon@@3PAUCSubTargeting@@A', P(obj(9) if sub else 0))])


def _ucm_normal(pair):
    name_func(pair, 0x004b4100, UCM_GETSEL)
    name_func(pair, 0x005546c4, '?g_pSubWeapon@@3PAUCSubTargeting@@A')
    name_func(pair, 0x00427bc0, '?RecoverCrew@CPageBarracks@@QAEXMH@Z')
    _ucm_intr(True)
    return [_ucm()]


def _ucm_intr(on):
    """GetSelectionA as silent code answering the dword at obj(22) (ours asks once more, for the fix's test)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[UCM_GETSEL] = b'\xa1' + P(obj(22)) + b'\xc3'
        emucheck.SILENT.add(UCM_GETSEL)
    else:
        emucheck.INTRINSICS.pop(UCM_GETSEL, None)
        emucheck.SILENT.discard(UCM_GETSEL)


def _ucm_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _ucm(sub=False))
        ro2, r2 = run2(pair, f, _ucm(sel=False))
    finally:
        _ucm_intr(False)
    return [('a compartment hit with no targeting object (g_pSubWeapon none): returns (1.4b: %s)' % ro['outcome'],
             returned(r) and not calls_to(r, 'RecoverCrew')),
            ('a targeting object without a selection: returns (1.4b reads its zone types through none: %s)'
             % ro2['outcome'], returned(r2) and not ro2['outcome'].startswith('return'))]


acase2('CPageBarracks::UpdateCompartment', 'sh3exe', 0x0042a770, UCM_SYM, 'void', 'SH3A-60', _ucm_normal,
       _ucm_trigger,
       'trigger: no selection to read the zone types from')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ResetAlpha (SH3A-60)
RAL_SYM = '?ResetAlpha@CPageBarracks@@UAEXXZ'


def _ral(obj62=True):
    """the barracks page obj(0) (vtable obj(2): Show slot 13; every other dword of its first 16 KB -> the blank menu
    item obj(6)); g_pGame (_game; its children +0x50 obj(14)): FindByID(0x62000000) answers obj(15) (+0x108 ->
    obj(6)) or none; the callees stubs."""
    ov = {obj(0): P(obj(2)) + P(obj(6)) * 0xfff, obj(6): bytes(0x400), obj(13): bytes(0x100),
          obj(13) + 0x50: P(obj(14)), obj(15) + 0x108: P(obj(6))}
    ov.update(fake_vtable(obj(2), 40))
    ov[obj(23)] = P(obj(15) if obj62 else 0)
    from t7cases_fixb import _game
    g, data = _game({0: bytes(0x1000)})
    ov.update(g)
    ov.update({obj(0x20) + 0x50: P(obj(14)), obj(0x21): bytes(0x80)})
    return regs(ecx=obj(0)), [0] * 12, ov, {}, data


def _ral_normal(pair):
    ova = [0x4d4b50, 0x41cb90, 0x4ca800, 0x4cebd0, 0x41e3f0, 0x402b50, 0x435950, 0x435300, 0x403f90, 0x4378a0,
           0x413890, 0x4d0c90, 0x41a530, 0x41b510, 0x41ed70, 0x4135a0, 0x413800, 0x416db0, 0x41d4a0, 0x417210]
    syms = ['?ResetAlpha@MenuPage@@UAEXXZ', '?ResetCrewView@CPageBarracks@@QAEX_N@Z', GETSTR_KEY,
            '?IsActive@MenuPage@@QAE_NXZ', '?SetSortMode@CPageBarracks@@QAEX_N@Z',
            '?SendGameMessage@@YAPAUsRuntimeInstance@@IHIIPAH@Z', '?ReloadOfficerFaces@CPageBarracks@@QAEXXZ',
            '?ResetCrewState@CPageBarracks@@QAEXXZ', '?StopTime@@YAX_N0@Z', '?SetCampaignMode@CPageBarracks@@QAEXH@Z',
            '?BuildCrewPage@CPageBarracks@@QAEXXZ', '?Check@MenuRadio@@QAEXXZ', '?ShowCourse@CPageBarracks@@QAEXXZ',
            '?ShowQualPage@CPageBarracks@@QAEXXZ', '?ShowCrewPage@CPageBarracks@@SAXXZ',
            '?LoadPoolFaces@CPageBarracks@@QAEXXZ', '?ResetPoolList@CPageBarracks@@QAEXXZ',
            '?ShowPoolPos@CPageBarracks@@QAEXH@Z', '?ShowPoolRange@CPageBarracks@@QAEXHHH@Z',
            '?UpdateSlider@CPageBarracks@@QAEXHHH@Z']
    for va, sym in zip(ova, syms):      # (ours also calls StabSLen: run for real)
        name_func(pair, va, sym)
    _ral_intr(True)
    RAL_OWN[:] = [(0x0051d70c, 0x0051d710)] + [(a, a + 4) for a in ours(pair, '__imp__sprintf')]
    return [_ral()]


RAL_FIND = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
RAL_OWN = []



def _ral_intr(on):
    """FindByID as silent code (ours asks for 0x62000000 twice: the fix's test)."""
    import emucheck
    # (and the boat line: 1.4b's sprintf, ours StabFmtCut with StabSLen (UI-12, always on): silent stubs)
    find = (b'\x81\x7c\x24\x04\x00\x00\x00\x62\x75\x08\xa1' + P(obj(23)) + b'\xc2\x0c\x00\xb8' + P(obj(15)) +
            b'\xc2\x0c\x00')      # (id 0x62000000: the dword at obj(23); any other: obj(15))
    for k, code in ((RAL_FIND, find), (SPRINTF_IMP, b'\xc3'),
                    ('?StabFmtCut@@YAPADPADIPBD1IZZ', b'\xc3'), ('?StabSLen@@YAIPBD000@Z', b'\x33\xc0\xc3')):
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _ral_trigger(pair, f):
    _ral_intr(True)
    try:
        ro, r = run2(pair, f, _ral(False))
    finally:
        _ral_intr(False)
    return [('the game has no object 0x62000000: its item is not hidden, the page goes on (1.4b: %s)'
             % ro['outcome'], returned(r) and not low_reads(r) and
             (not ro['outcome'].startswith('return') or 0x108 in low_reads(ro)))]


acase2('CPageBarracks::ResetAlpha', 'sh3exe', 0x00439860, RAL_SYM, 'void', 'SH3A-60', _ral_normal,
       _ral_trigger, 'trigger: a missing game object', pops={obj(2) + 0x800 + 16 * 13: 12},
       own_reads=RAL_OWN)     # (the sprintf iat slots)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::RefreshPage (SH3A-60)
RFP_SYM = '?RefreshPage@CPageBarracks@@QAEXXZ'
RFP_HFIND = 'imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z'
# the page's menu item pointers RefreshPage uses (1.4b's this-relative loads)
RFP_ITEMS = (0xf4c, 0xf0, 0xafc, 0xaf8, 0x72c, 0x728, 0x724, 0x610, 0x60c, 0x608, 0x604, 0x600, 0x5fc, 0x5f8, 0x5dc,
             0x39c, 0x388, 0x37c, 0x378, 0x310, 0x30c, 0x2884, 0x2850, 0x284c, 0x27f4, 0x2760, 0x2104, 0x13fc, 0x10ec,
             0x10e8, 0x10e4, 0x20d8, 0x261c, 0x2664, 0x278c, 0x2790, 0x2888, 0x2890, 0x2a80, 0x2c30, 0x2c34, 0x2c38,
             0x950, 0x958)


def _rfp(ship=True):
    """the barracks page obj(0) (its item pointers RFP_ITEMS -> the blank menu item obj(6), vtable obj(7)); the
    career (_game) zero; HFindByID answers the boat obj(10) (m_p +? -> obj(11)) or none."""
    ov = {obj(0): bytes(0x4000), obj(6): P(obj(7)) + bytes(0x3fc), obj(10): P(obj(11)) * 0x100,
          obj(11): bytes(0x400)}
    for o in RFP_ITEMS:
        ov[obj(0) + o] = P(obj(6))
    ov.update(fake_vtable(obj(7), 40))
    from t7cases_fixb import _game
    g, data = _game({0: bytes(0x1000), 0x281510: bytes(0x400)})
    ov.update(g)
    return (regs(ecx=obj(0)), [0] * 12, ov, {RFP_HFIND: obj(10) if ship else 0},
            data + [(0x005f603c, '?g_CampaignMode@@3HA', P(0))])


def _rfp_normal(pair):
    name_callees(pair, 0x00438c10, RFP_SYM, skip=(None,))
    for va, sym in ((0x00541ad8, '?g_crewSlotPosDefault@@3PAY0M@USSlotPos@@A'),
                    (0x005fd6b0, '?g_crewSlotPos@@3PAY0M@USSlotPos@@A'), (0x00566960, '?g_itemEquipIdx@@3PADA'),
                    (0x005f603c, '?g_CampaignMode@@3HA'), (0x005fcdfc, '?g_nOfficers@@3HA'),
                    (0x005fce00, '?g_nPettyOfficers@@3HA'), (0x005fce04, '?g_nSeamen@@3HA'),
                    (0x005fd914, '?g_gameMode@@3HA'), (0x005fd91c, '?g_crewTotal@@3HA'),
                    (0x00541c6c, '?g_dcCategory@@3HA')):
        name_func(pair, va, sym)
    return [_rfp()]


acase2('CPageBarracks::RefreshPage', 'sh3exe', 0x00438c10, RFP_SYM, 'void', 'SH3A-60', _rfp_normal,
       # (the first 64 KB mapped: the blank page's items left unset are written at NULL + offset on both sides)
       seh_trigger(lambda pair, f: (lambda ro, r: [
           ('the player has no boat object (HFindByID none): the side is not set, the page goes on (1.4b reads '
            'through none: %s)' % sorted(set(low_reads(ro)) - set(low_reads(r))),
            returned(r) and set(low_reads(ro)) - set(low_reads(r)))])(*run2(pair, f, _rfp(False)))),
       'trigger: no boat object', pops={obj(7) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- sh3.exe: CPageTransfer::Message (SH3B-23)
TRM_SYM = '?Message@CPageTransfer@@UAEHHII@Z'
TRM_CAN = '?CanTransfer@CPageTransfer@@QAE_NXZ'
TRM_START = ((0x005f5fb4, '?g_startYear@@3HA', 1940), (0x005f5fb8, '?g_startMonth@@3HA', 6),
             (0x005f5fbc, '?g_startDay@@3HA', 15))


def _trm(active=True, can=1):
    """the transfer page obj(0) (its item pointers -> the blank menu item obj(6); m_ids +0x108: flotilla 0x386,
    m_sel +0x318 = 0); the career (_game): flotilla 0 with one base (0x2ee + 3) from 1939-01 to 1945-05 (or
    1941-01 .. when not active at the start date 1940-06-15), its departure point table (1.4b's index (j * 10 + k):
    m_departurePointLong[0] 10.5, [1] 20.25; m_departurePointLat[0] 54.0) and heading 270."""
    f = {0x1d9e3c: P(0), 0x1d9900: P(3), 0x237878: P(1), 0x2377f4: P(1939 if active else 1941), 0x237828: P(1),
         0x2378f4: P(1945), 0x23791c: P(5), 0x23787c: P(0x2ee + 3),
         0x237948: struct.pack('<dd', 10.5, 20.25), 0x237998: struct.pack('<d', 54.0), 0x2379e8: P(270),
         0x1d9e4c: bytes(0x20)}
    from t7cases_fixb import _game
    ov, data = _game(f)
    pg = bytearray(P(obj(6)) * 0x200)
    pg[0x108:0x10c] = P(0x386)
    pg[0x318:0x31c] = P(0)
    pg[0x74c:0x74c + 0x32 * 8] = bytes(0x32 * 8)
    ov.update({obj(0): bytes(pg), obj(6): bytes(0x400), obj(5): b'x\0'})
    return (regs(ecx=obj(0)), [0xaaaa0004, 0x15000013, 0] + [0] * 9, ov, {TRM_CAN: can},
            data + [(a, s, P(v)) for a, s, v in TRM_START] + [(0x005f603c, '?g_CampaignMode@@3HA', P(0))])


def _trm_normal(pair):
    for va, sym in ((0x00402d40, '?TraceMenuMessage@@YAXPBDIII@Z'), (0x00465da0, TRM_CAN),
                    (0x00443060, '?UpdateFlotillaBase@@YAXXZ'), (0x00445a60, '?AdvanceCareerDays@@YAXH@Z')):
        name_func(pair, va, sym)
    for a, s, v in TRM_START + ((0x005f603c, '?g_CampaignMode@@3HA', 0),):
        name_func(pair, a, s)
    return [_trm(False), _trm(can=0)]


def _trm_trigger(pair, f):
    ro, r = run2(pair, f, _trm())
    gi = obj(0x30) + 0x1d9e50
    return [('the base is active at the start date: the departure point is longitude 10.5, latitude 54.0 '
             '(1.4b: longitude %s = the latitude slot of base 0, latitude not written: %r)'
             % (struct.unpack('<d', written(ro, gi, 8) or bytes(8))[0], written(ro, gi + 8, 8)),
             returned(r) and written(r, gi, 16) == struct.pack('<dd', 10.5, 54.0) and
             written(ro, gi, 8) == struct.pack('<d', 20.25) and written(ro, gi + 8, 8) is None)]


acase2('CPageTransfer::Message', 'sh3exe', 0x004664f0, TRM_SYM, 'int', 'SH3B-23', _trm_normal, _trm_trigger,
       'trigger: transfer to a flotilla whose base is active')


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::InitRoom (SH3B-36)
INR_SYM = '?InitRoom@CPageTorpedo@@QAEXXZ'
INR_FIND = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
INR_EXTRA = 0x1d9e1c        # CGameInfo::m_foreResExtra[2]; m_aftResIntern[2] follows (+0x1d9e24)


def _inr(intern, extra):
    """the torpedo page obj(0) (m_pTorpSys +0x848 none, m_slotType +0x130: fore reserve [12 + i] = 1 + i, the rest
    0); FindSubObjectByID answers the torpedo room obj(10) (m_Banks[0].m_ppSlots +0xb8 -> obj(11)); g_subAmmoCfg[0]
    the boat (type g_CampaignMode 0, version g_subVersion 7) with fore reserve intern / extra, no other slots;
    g_gameMode 0; the career (_game) zero."""
    pg = bytearray(0x900)
    for i in range(27):
        pg[0x130 + 4 * (12 + i):0x134 + 4 * (12 + i)] = P(1 + i % 10)
    cfg = bytearray(0xa5c)
    cfg[4:8] = P(7)
    cfg[0x10:0x14] = P(intern)
    cfg[0x18:0x1c] = P(extra)
    from t7cases_fixb import _game
    ov, data = _game({0: bytes(0x100), 0x1d9c00: bytes(0x400), 0x1fead8: P(5)})
    ov.update({obj(0): bytes(pg), obj(10): bytes(0xb8) + P(obj(11)) + bytes(0x100), obj(11): bytes(0x100)})
    return (regs(ecx=obj(0)), [0] * 12, ov, {INR_FIND: obj(10)},
            data + [(0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', bytes(cfg)),
                    (0x005f603c, '?g_CampaignMode@@3HA', P(0)), (0x005f6040, '?g_subVersion@@3HA', P(7)),
                    (0x005fd914, '?g_gameMode@@3HA', P(0))])


def _inr_normal(pair):
    for va, sym in ((0x0040ac20, '?UpdateRoom@CPageTorpedo@@QAEXXZ'), (0x0040c1e0, '?UpdateUpgrades@CPageTorpedo@@QAEXXZ'),
                    (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A'), (0x005f603c, '?g_CampaignMode@@3HA'),
                    (0x005f6040, '?g_subVersion@@3HA'), (0x005fd914, '?g_gameMode@@3HA')):
        name_func(pair, va, sym)
    return [_inr(1, 1), _inr(2, 0), _inr(0, 2)]


def _inr_trigger(pair, f):
    ro, r = run2(pair, f, _inr(0, 4))
    gi = obj(0x30)
    return [('fore reserve 0 intern + 4 extra: m_foreResExtra[0..1] = slots 1, 2, nothing written past it (1.4b '
             'writes slots 3, 4 over m_aftResIntern: %r)' % (written(ro, gi + INR_EXTRA + 8, 8),),
             returned(r) and written(r, gi + INR_EXTRA, 8) == P(1) + P(2) and
             written(r, gi + INR_EXTRA + 8, 8) is None and written(ro, gi + INR_EXTRA + 8, 8) == P(3) + P(4))]


acase2('CPageTorpedo::InitRoom', 'sh3exe', 0x0040c4b0, INR_SYM, 'void', 'SH3B-36', _inr_normal, _inr_trigger,
       'trigger: more than 2 extra fore reserve slots')


# --------------------------------------------------------------------------- sh3.exe: CPageCareerHist::FillText (SH3A-07)
FTX_SYM = '?FillText@CPageCareerHist@@QAEXXZ'
FTX_LOG, FTX_AT = obj(0x50), 0x00100100      # (FTX_AT in the stack area's unused bottom: not compared)
FTX_STRRCHR = bytes.fromhex('8B54240433C08A0A3A4C240875028BC284C9740342EBEFC3')
# sprintf: with the format "%s" puts the canary 'ZZZZ' in the 4 bytes before the destination (remembered at
# FTX_AT) and copies the argument; any other format writes nothing
FTX_SPRINTF = (bytes.fromhex('8B442408' '6681382573' '752A' '80780200' '7524' '5657' '8B7C240C' '8B742414' '8D47FC'
                             'C7005A5A5A5A') + b'\xa3' + P(FTX_AT) +
               bytes.fromhex('8A06' '8807' '46' '47' '84C0' '75F6' '5F5E' 'C3'))
# MenuStr: answers obj(5); logs the 4 bytes before the last "%s" destination (the emblem name) to FTX_LOG
FTX_GETSTR = (b'\xa1' + P(FTX_AT) + bytes.fromhex('85C0' '7407' '8B00') + b'\xa3' + P(FTX_LOG) + b'\xb8' + P(obj(5)) +
              b'\xc2\x04\x00')
FTX_INTR = [('imp:%s!%s' % (d, n), c) for d in ('msvcr71.dll', 'MSVCR71.dll')
            for n, c in (('sprintf', FTX_SPRINTF), ('strrchr', FTX_STRRCHR))] + \
           [(GETSTR_KEY, FTX_GETSTR), ('?StabSLen@@YAIPBD000@Z', b'\x33\xc0\xc3'),
            ('?StabFmtCut@@YAPADPADIPBD1IZZ', b'\xc3')]


def _ftx_intr(on):
    """all silent: ours asks for more strings (the A2-B-01 bound), uses StabSLen / StabFmtCut for the text and
    strrchr twice ('/' and '\\\\')."""
    import emucheck
    for k, code in FTX_INTR:
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _ftx(path):
    """CPageCareerHist::FillText on obj(0) (m_textBuf +0x110): career 0 (GetCurrentCareer), m_curPatrol (+0x1d9b00)
    1, career record obj(0x41) (m_careers[0] +0x1d9b28: number 0, no flotillas, nothing sunk), the emblem path
    m_e0[0] +0x1d9ec8."""
    gi = obj(0x30)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9a00: bytes(0x600),
          gi + 0x1d9b00: P(1), gi + 0x1d9b28: P(obj(0x41)), obj(0x41): bytes(0x5d0), obj(0): bytes(0x600),
          gi + 0x1d9ec8: path.encode() + b'\0', FTX_LOG: P(0), obj(5): b'x\0'}
    return (regs(ecx=obj(0)), [0] * 12, ov, {'?GetCurrentCareer@CGameInfo@@QAEHXZ': 0, 'imp:msvcr71.dll!_strcmpi': 1},
            [G_PGAME + (P(obj(0x20)),)])


def _ftx_normal(pair):
    name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ')
    _ftx_intr(True)
    return [_ftx('data/Menu/emblems/e1.tga'), _ftx('data/x/abcd')]


def _ftx_trigger(pair, f):
    out = []
    try:
        for path in ('emblem.tga', 'data\\Menu\\e1.tga'):
            ro, r = run2(pair, f, _ftx(path))
            out.append(('the emblem path %r has no \'/\': the text is built (1.4b: %s)' % (path, ro['outcome']),
                        returned(r) and written(r, FTX_LOG, 4) == b'ZZZZ' and
                        (not ro['outcome'].startswith('return') or low_reads(ro))))
        ro, r = run2(pair, f, _ftx('data/x/ab'))
        out.append(('an emblem name of 2 characters: not cut (1.4b writes a 0 2 bytes before the name buffer: %r)'
                    % written(ro, FTX_LOG, 4), returned(r) and written(r, FTX_LOG, 4) == b'ZZZZ' and
                    written(ro, FTX_LOG, 4) == b'ZZ\0Z'))
    finally:
        _ftx_intr(False)
    return out


acase2('CPageCareerHist::FillText', 'sh3exe', 0x00463c00, FTX_SYM, 'void', 'SH3A-07', _ftx_normal, _ftx_trigger,
       'trigger: an emblem path without \'/\', an emblem name shorter than its extension')


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::Init (SH3B-38)
GIN_SYM = '?Init@CGameInfo@@QAEXXZ'
GIN_MAXAMMO = (0x00566a2c, '?g_maxAmmoPerSlot@@3PAHA')
# GetPrivateProfileIntA (thiscall: section, key, default): "MaxA.." -> the dword at obj(31), any other key its default
GIN_INT_CODE = (bytes.fromhex('8B442408' '81384D617841' '7508') + b'\xa1' + P(obj(31)) + b'\xc2\x0c\x00' +
                bytes.fromhex('8B44240C') + b'\xc2\x0c\x00')


def _gin(maxammo):
    """CGameInfo obj(0x30) (zero) runs Init; every ini number its default but [SUBMARINE_AMMOLIMITS1..4]
    MaxAmmoPerSlot = maxammo; the other ini calls, files and strings stubs."""
    gi = obj(0x30)
    return (regs(ecx=gi), [0] * 12, {gi: bytes(0x1000), gi + 0x1d9000: bytes(0x27000), obj(31): P(maxammo)}, {},
            [GIN_MAXAMMO + (bytes(16),)])


def _gin_intr(on):
    import emucheck
    _line_alloc(on)
    if on:
        emucheck.INTRINSICS[LCC_INT] = GIN_INT_CODE
    else:
        emucheck.INTRINSICS.pop(LCC_INT, None)


def _gin_normal(pair):
    for va, sym in (GIN_MAXAMMO, LCC_NAMES[-1], (0x005f5fcc, '?g_awardedMedals@@3PAUSAwardedMedal@@A'),
                    (0x005f6054, '?g_subEmblemIdx@@3HA'), (0x005f6058, '?g_equipment@@3PAUSEquipItem@@A')):
        name_func(pair, va, sym)
    _gin_intr(True)
    return [_gin(40), _gin(1)]


def _gin_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _gin(0))
    finally:
        _gin_intr(False)
    ours = pair.new.by_name[GIN_MAXAMMO[1]]
    return [('MaxAmmoPerSlot missing (0) in all 4 [SUBMARINE_AMMOLIMITS]: g_maxAmmoPerSlot is 1 (1.4b: %r)'
             % written(ro, GIN_MAXAMMO[0], 16), returned(r) and written(r, ours, 16) == P(1) * 4 and
             written(ro, GIN_MAXAMMO[0], 16) == P(0) * 4)]


acase2('CGameInfo::Init', 'sh3exe', 0x004f0c60, GIN_SYM, 'void', 'SH3B-38', _gin_normal, _gin_trigger,
       'trigger: no MaxAmmoPerSlot')


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::CGameInfo (SH3A-23)
GCT_SYM = '??0CGameInfo@@QAE@PAX_N@Z'
GCT_INT = LCC_INT
GCT_EXIST = 'imp:filemanager.dll!?FileExist@CIniFile@@QAE_NPBD@Z'
# 1.4b calls the (imported) SIDNet constructor of m_sid, ours has it inline: silent code
GCT_SIDNET = 'imp:messagenet.dll!??0SIDNet@MsgNet@@QAE@XZ'
GCT_SIDNET_CODE = bytes.fromhex('66C701FFFF' 'C64102FF' '8BC1' 'C3')     # (as ours' inline one: the 3 bytes -1)
GCT_CNT = obj(0x42)         # call counters and answers
GCT_NAMES = ((0x00544698, '?g_MainCfg@@3VCIniFile@@A'), (0x00566898, '?g_zoneGaugeIdx@@3PADA'),
             (0x005f5f60, '?g_PlayerName@@3PADA'), (0x005fd920, '?g_nbCareer@@3HA'),
             (0x005fdde8, '?g_patrolsIni@@3VCIniFile@@A'), (0x005fe048, '?g_careersIni@@3VCIniFile@@A'),
             (0x004dfe60, '?ResetPatrol@CGameInfo@@QAEXHH@Z'), (0x004eece0, '?ResetCareerRecord@CGameInfo@@QAEXHH@Z'),
             (0x004f0c60, GIN_SYM), (0x004e3a30, '?LoadCrewHeads@@YAXPAUSHeadSet@@_N@Z'),
             (0x004e41f0, '??0CGameInfoMsg@@QAE@PAVCGameInfo@@_N@Z'), (0x005237a4, '??_7CLogbook@@6B@'), LCC_NAMES[-1],
             (0x0052dea8, '??_7CMsgRecord@@6B@'), (0x0052debc, '??_7CMsgList@@6B@'),
             (0x0052ed78, '??_7CGameInfo@@6BISaveLoad@MsgNet@@@'), (0x0052ed84, '??_7CGameInfo@@6BIExplosive@@@'),
             (0x0052ed98, '??_7CGameInfo@@6BIMessage@MsgNet@@@'), (0x0052ee04, '??_7CGameInfo@@6BIBaseObject@MsgNet@@@'))


def _gct_code(k, ret):
    """thiscall code answering, call n (counter GCT_CNT + 8k), the dword GCT_CNT + 0x10 + 0x10k + 4n."""
    c, t = GCT_CNT + 8 * k, GCT_CNT + 0x10 + 0x10 * k
    return b'\xa1' + P(c) + b'\xff\x05' + P(c) + b'\x8b\x04\x85' + P(t) + b'\xc2' + struct.pack('<H', ret)


def _gct_intr(on):
    import emucheck
    _line_alloc(on)
    # (ResetPatrol / ResetCareerRecord: silent counters at obj(0x44) / +4: 111 x 75 calls pass the call limit)
    for key, code, silent in ((GCT_INT, _gct_code(0, 12), False), (GCT_EXIST, _gct_code(1, 4), False),
                              (GCT_SIDNET, GCT_SIDNET_CODE, True),
                              ('?ResetPatrol@CGameInfo@@QAEXHH@Z', b'\xff\x05' + P(obj(0x44)) + b'\xc2\x08\x00', True),
                              ('?ResetCareerRecord@CGameInfo@@QAEXHH@Z', b'\xff\x05' + P(obj(0x44) + 4) + b'\xc2\x08\x00',
                               True)):
        if on:
            emucheck.INTRINSICS[key] = code
        else:
            emucheck.INTRINSICS.pop(key, None)
        if silent:
            (emucheck.SILENT.add if on else emucheck.SILENT.discard)(key)


def _gct(patrols, careers):
    """the CGameInfo obj(0x30) built (zero); Patrols.cfg / Careers.cfg exist when their Size (INIT) is given (else
    None: no file); new answers obj(0x40); the rest stubs (Init, the record resets, the crew heads)."""
    gi = obj(0x30)
    sizes = [s for s in (patrols, careers) if s is not None]
    ov = {gi: bytes(0x1000), gi + 0x1d9000: bytes(0x27000), gi + 0x281000: bytes(0x1000), obj(0x40): bytes(0x100), obj(0x44): bytes(8),
          GCT_CNT: bytes(0x40), GCT_CNT + 0x10: b''.join(P(s) for s in sizes),
          GCT_CNT + 0x20: P(patrols is not None) + P(careers is not None)}
    return (regs(ecx=gi), [obj(0x41), 0] + [0] * 10, ov,
            {'imp:kernel.dll!??2@YAPAXIPBDH@Z': obj(0x40), 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': 0,
             'imp:utils.dll!?GetLibrary@@YAPAVIObjectLibrary@@I@Z': obj(0x43)}, [])


def _gct_normal(pair):
    for va, sym in GCT_NAMES:
        name_func(pair, va, sym)
    _gct_intr(True)
    return [_gct(2, 2), _gct(1, 3)]


def _gct_trigger(pair, f):
    gi = obj(0x30)
    out = []
    try:
        for p, c, want, text in ((0, 2, (75, 75), 'Patrols.cfg Size 0: 75 patrol records, 75 career records'),
                                 (2, 0, (2, 75), 'Careers.cfg Size 0: 75 career records'),
                                 (3, 1, (3, 3), 'Careers.cfg Size 1 < Patrols.cfg Size 3: 3 career records'),
                                 (None, None, (75, 75), None)):
            if text is None:
                continue
            ro, r = run2(pair, f, _gct(p, c))
            got = lambda x: tuple(struct.unpack('<i', written(x, a, 4) or P(0))[0]
                                  for a in (gi + 0x1d9b04, gi + 0x1d9ce4, obj(0x44), obj(0x44) + 4))
            out.append(('%s, each reset in all 111 careers (1.4b: sizes %s, %d / %d records reset)'
                        % ((text, got(ro)[:2]) + got(ro)[2:]), returned(r) and got(r) == want + (111 * want[0], 111 * want[1]) and
                        got(ro)[:2] != want))
    finally:
        _gct_intr(False)
    return out


acase2('CGameInfo::CGameInfo', 'sh3exe', 0x004fdda0, GCT_SYM, 'void', 'SH3A-23', _gct_normal, _gct_trigger,
       'trigger: Size 0 in Patrols.cfg / Careers.cfg, fewer career than patrol slots',
       own_reads=[(0x0051d7b4, 0x0051d7b8),      # (1.4b's SIDNet constructor iat slot)
                  # SH3A-63 / SH3A-64: our clears that store the members' own 0: m_crtPort + the departure point,
                  # m_quitAfterSave, m_crewFlags[22..65], m_careerChangePending
                  (obj(0x30) + 0x1d9e4c, obj(0x30) + 0x1d9e64), (obj(0x30) + 0x1da37c, obj(0x30) + 0x1da37d),
                  (obj(0x30) + 0x1da43c + 22, obj(0x30) + 0x1da43c + 0x42), (obj(0x30) + 0x281838, obj(0x30) + 0x281839)])


# --------------------------------------------------------------------------- sh3.exe: CPageShell::Action (SH3B-39)
SHA_SYM = '?Action@CPageShell@@UAEXM@Z'
SHA_IDS = {0: 0, 1: 1, 2: 2, 3: 5, 4: 6, 5: 7}       # gun id of the mount types' guns


def _sha(types, known=True, stale=9):
    """the shell page obj(0) shown (m_state +0x8c 1): its boat obj(10) (m_pWeapons +0x2bc: one node obj(0x70 + k)
    per gun, gun obj(0x80 + k) with 1 shell of each kind, its model obj(0x90 + k) whose first controller obj(0xa0 + k)
    (IsKindOf true: vtable obj(0xb0)) holds the mount type types[k]); the stock buttons obj(0x60 + i), every other item
    obj(6) (hidden, vtable obj(7)); room 0 with 16 shell slots, boxes of 1 shell; m_stocks[4..5].m_type and the
    m_stocks[6] slot (+0x310) left at `stale`; the career's gun lists [type + 1] name each gun id SHA_IDS[type]
    (stricmp: equal when known)."""
    pg = bytearray(0x400)
    pg[0x8c:0x90] = P(1)
    pg[0x110:0x130] = P(obj(6)) * 8
    pg[0x130:0x170] = P(obj(6)) * 16
    for i in range(4):
        pg[0x270 + 4 * i:0x274 + 4 * i] = P(obj(0x60 + i))
    pg[0x284:0x288] = P(obj(10))
    for i in range(6):
        pg[0x298 + 0x14 * i:0x29c + 0x14 * i] = P(stale)
    pg[0x310:0x314] = P(stale)
    for i in range(11):
        pg[0x318 + 0x1c * i:0x31c + 0x1c * i] = P(1)
    ov = {obj(0): bytes(pg), obj(6): P(obj(7)) + bytes(0x1fc), obj(10): bytes(0x2bc) + P(obj(0x70) if types else 0),
          obj(0xc0): b'gun\0', obj(0x20) + 0xf0: P(obj(0x22)), obj(0x20) + 0xd8: P(obj(0x21)),
          obj(0x21) + 0x83c: P(obj(0x30))}
    ov.update(fake_vtable(obj(7), 20))
    ov.update(fake_vtable(obj(0xb0), 4))
    for i in range(4):
        ov[obj(0x60 + i)] = P(obj(7)) + bytes(0x1fc)
    gi = obj(0x30)
    for k, t in enumerate(types):
        ov[obj(0x70 + k)] = bytes(4) + P(obj(0x71 + k) if k + 1 < len(types) else 0) + bytes(4) + P(obj(0x80 + k))
        ov[obj(0x80 + k)] = bytes(0x2c) + P(obj(0x90 + k)) + bytes(0x108) + (P(0) + P(1)) * 4
        ov[obj(0x90 + k)] = bytes(0x1c) + P(obj(0xc0)) + P(obj(0xa0 + k)) + bytes(0x20)
        ov[obj(0xa0 + k)] = P(obj(0xb0)) + bytes(0x3c) + P(t)
        ov[gi + 0x1ffaf0 + 0x440 * (t + 1)] = P(1) + P(0) + P(SHA_IDS[t])
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'?IsActive@MenuPage@@QAE_NXZ': 1, slot(obj(0xb0), 2): 1, 'imp:msvcr71.dll!_stricmp': 0 if known else 1},
            [G_PGAME + (P(obj(0x20)),), (0x00566a3c, '?g_shellSlots@@3PAHA', P(16))])


def _sha_normal(pair):
    for va, sym in ((0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ'), (0x004028d0, '?IsTimeStopped@@YA_NXZ'),
                    (0x004d6460, '?Action@MenuPage@@UAEXM@Z'),
                    (0x004107c0, '?FindShellValue@@YAHPAUsObject@@@Z'), (0x00566a3c, '?g_shellSlots@@3PAHA')):
        name_func(pair, va, sym)
    return [_sha([0, 1, 2, 3, 4, 5]), _sha([5, 4, 3, 2, 1, 0], stale=-1)]


def _sha_trigger(pair, f):
    out = []
    cur = lambda x, i: struct.unpack('<i', written(x, obj(0x60 + i) + 0x100, 4) or P(0x7fffffff))[0]
    ro, r = run2(pair, f, _sha([0, 3]))
    out.append(('guns of mounts 0 and 3 only: mounts 4 / 5 reset, stock button 1 (mount 1, else 4) hidden '
                '(1.4b shows the stale gun id 9 of mount 4: frame %d)' % cur(ro, 1),
                returned(r) and cur(r, 1) < 0 and written(r, obj(0) + 0x2e8, 4) == P(-1) and cur(ro, 1) == 7))
    ro, r = run2(pair, f, _sha([0, 1, 2]))
    out.append(('no gun of mount 3: stock button 3 hidden (1.4b reads m_stocks[6] = the m_gunTotals[0] slot +0x310 '
                '(9): frame %d)' % cur(ro, 3), returned(r) and cur(r, 3) < 0 and cur(ro, 3) == 7))
    ro, r = run2(pair, f, _sha([0], known=False))
    out.append(('a deck gun model not in the career\'s gun list (id -1): its shells are not added before '
                'm_gunTotals[0] (1.4b adds them into +0x2e4..0x2f3: %r)' % written(ro, obj(0) + 0x2e4, 16),
                returned(r) and written(r, obj(0) + 0x2e4, 4) is None and written(r, obj(0) + 0x2ec, 8) is None and
                written(ro, obj(0) + 0x2e4, 16) == P(1) + P(10) + P(1) + P(1)))
    return out


acase2('CPageShell::Action', 'sh3exe', 0x004119a0, SHA_SYM, 'void', 'SH3B-39', _sha_normal, _sha_trigger,
       'trigger: no gun on mounts 3..5, a gun model not in the gun list',
       pops={obj(7) + 0x800 + 16 * 15: 8, obj(0xb0) + 0x800 + 16 * 2: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::ResetCrewSlots (SH3B-25)
RCS_SYM = '?ResetCrewSlots@CPageUboat@@QAEXXZ'
RCS_FIND = '?FindCrewValue@CPageUboat@@QAEXPAH0H@Z'
RCS_START = '?GetStartInfo@CPageUboat@@QAEXPAH000@Z'
RCS_CREW = 0x1da0c8         # CGameInfo::m_compCrew[11][15]; [-1][-1] is +0x1da088
# FindCrewValue(&a, &b, station): the station at the dword obj(31) missing (-1, -1), any other at (1, station & 15)
RCS_FIND_CODE = (bytes.fromhex('8B44240C') + b'\x3b\x05' + P(obj(31)) + bytes.fromhex(
    '7416' '8B4C2404' 'C70101000000' '83E00F' '8B4C2408' '8901' 'C20C00'
    '8B4C2404' 'C701FFFFFFFF' '8B4C2408' 'C701FFFFFFFF' 'C20C00'))
# GetStartInfo(&campaign, &version, &year, &month): 0, 0, 1940, 1
RCS_START_CODE = bytes.fromhex('8B442404' 'C70000000000' '8B442408' 'C70000000000' '8B44240C' 'C700') + P(1940) + \
    bytes.fromhex('8B442410' 'C700') + P(1) + b'\xc2\x10\x00'


def _rcs_intr(on):
    import emucheck
    for k, code in ((RCS_FIND, RCS_FIND_CODE), (RCS_START, RCS_START_CODE)):
        if on:
            emucheck.INTRINSICS[k] = code
        else:
            emucheck.INTRINSICS.pop(k, None)


def _rcs(missing, upg=1):
    """the boat page obj(0); room configuration 0 (FindRoomCfg) of g_subAmmoCfg: Year0 1940, every upgrade of the
    year upg; the career (_game) zero (no compartment slots); FindCrewValue finds every station but `missing`."""
    cfg = bytearray(0xa5c)
    cfg[0x84:0x88] = P(1940)
    cfg[0x8cc:0x8cc + 40] = P(upg) * 10
    from t7cases_fixb import _game
    ov, data = _game({0x1cc000: bytes(0x10000)})
    ov.update({obj(0): bytes(0x100), obj(31): P(missing)})
    return (regs(ecx=obj(0)), [0] * 12, ov, {'?FindRoomCfg@CPageUboat@@QAEHXZ': 0},
            data + [(0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', bytes(cfg))])


def _rcs_normal(pair):
    for va, sym in ((0x00458280, '?FindRoomCfg@CPageUboat@@QAEHXZ'), (0x00457f90, RCS_START),
                    (0x00458570, RCS_FIND), (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A')):
        name_func(pair, va, sym)
    _rcs_intr(True)
    return [_rcs(0x100), _rcs(4), _rcs(0x29, -1), _rcs(6)]


def _rcs_trigger(pair, f):
    out = []
    try:
        for st in (0x2b, 3):
            ro, r = run2(pair, f, _rcs(st))
            at = obj(0x30) + RCS_CREW - 15 * 4 - 4
            out.append(('station 0x%x missing (its pair found): nothing written at m_compCrew[-1][-1] (1.4b: %r)'
                        % (st, written(ro, at, 4)), returned(r) and written(r, at, 4) is None and
                        written(ro, at, 4) == P(st)))
    finally:
        _rcs_intr(False)
    return out


acase2('CPageUboat::ResetCrewSlots', 'sh3exe', 0x004587a0, RCS_SYM, 'void', 'SH3B-25', _rcs_normal, _rcs_trigger,
       'trigger: the paired station 0x2b / 3 missing')


# --------------------------------------------------------------------------- sh3.exe: CPageLoadCareer::Message (SH3B-08)
PLC_SYM = '?Message@CPageLoadCareer@@UAEHHII@Z'
PLC_ASK = '?Ask@CPageMessage@@QAEHPAD0H@Z'
PLC_OWN = []      # (ours loads the sprintf iat slot in front of the type test)


def _plc_intr(on):
    """StabFileExists (ours: the save's .sav / crew_config files): silent, none exists."""
    import emucheck
    if on:
        emucheck.INTRINSICS['_StabFileExists'] = b'\x33\xc0\xc3'
        emucheck.SILENT.add('_StabFileExists')
    else:
        emucheck.INTRINSICS.pop('_StabFileExists', None)
        emucheck.SILENT.discard('_StabFileExists')


def _plc(etype, ask=0):
    """CPageLoadCareer::Message(0xaaaa0004, 0x17000005 'load') on obj(0): its list obj(1) (+0x110 selection 0,
    +0x124 1 item); the selected entry obj(2) (CReplayList::Get) of type etype, patrol 0, save 0; the exit prompt
    answers `ask`; the career (_game) zero."""
    from t7cases_fixb import _game
    ov, data = _game({0x1d9800: bytes(0x800)})
    ov.update({obj(0) + 0x114: P(obj(1)), obj(1): bytes(0x200), obj(1) + 0x124: P(1),
               obj(2): bytes(0x20), obj(2) + 0x10: P(etype), obj(3): bytes(0x400), obj(5): b'x\0'})
    return (regs(ecx=obj(0)), [0xaaaa0004, 0x17000005, 0] + [0] * 9, ov,
            {'?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z': obj(2), PLC_ASK: ask,
             '?GetGameObject@@YAPAUsRuntimeInstance@@I@Z': obj(3), '?GetCurrentCareer@CGameInfo@@QAEHXZ': 0,
             GETSTR_KEY: obj(5)}, data)


def _plc_normal(pair):
    for va, sym in ((0x00402d40, '?TraceMenuMessage@@YAXPBDIII@Z'), (0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ'),
                    (0x00471420, '?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z'),
                    (0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'), (0x0043dd70, PLC_ASK),
                    (0x004fe8d0, '?LoadCareer@CGameInfo@@QAEXHH@Z'),
                    (0x004028a0, '?GetGameObject@@YAPAUsRuntimeInstance@@I@Z'),
                    (0x0045f1f0, '?InitBoatLoaded@CPageUboat@@QAEXXZ'),
                    (0x004f8f80, '?GetSavedFilesPerPatrol@CGameInfo@@QAEXH@Z'),
                    (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A')):
        name_func(pair, va, sym)
    _plc_intr(True)
    PLC_OWN[:] = [(a, a + 4) for a in ours(pair, '__imp__sprintf')]
    return [_plc(6), _plc(3, ask=1), _plc(1)]


def _plc_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _plc(3))
    finally:
        _plc_intr(False)
    return [('a save whose .sav / crew_config file is missing: the load error, the career is not rolled back '
             '(1.4b calls LoadCareer: %d)' % len(calls_to(ro, '?LoadCareer@CGameInfo')),
             returned(r) and not calls_to(r, '?LoadCareer@CGameInfo') and calls_to(r, 'ShowLoadError') and
             calls_to(ro, '?LoadCareer@CGameInfo'))]


acase2('CPageLoadCareer::Message', 'sh3exe', 0x0046a400, PLC_SYM, 'int', 'SH3B-08', _plc_normal, _plc_trigger,
       'trigger: load a save whose files are missing', own_reads=PLC_OWN)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::Message (A3-SIDE-17)
PBM_SYM = '?Message@CPageBarracks@@UAEHHII@Z'
PBM_NAMES = ((0x004028d0, '?IsTimeStopped@@YA_NXZ'), (0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ'),
             (0x0041de80, '?SetTitle@CPageBarracks@@QAEXH@Z'), (0x00419fe0, '?ClearHighlights@CPageBarracks@@QAEXXZ'),
             (0x00419d20, '?ResetGauges@CPageBarracks@@QAEXHPAPAVMenuStatBmpArray@@@Z'),
             (0x0042e800, SCI_SYM), (0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
             (0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A'), (0x00541c6c, '?g_dcCategory@@3HA'),
             (0x005fd918, '?g_CrewPoolSel@@3HA'), (0x0056f320, '?g_CrewPools@@3PAUCCrewPool@@A'),
             (0x005f603c, '?g_CampaignMode@@3HA'))


def _pbm(k, dc=-1):
    """CPageBarracks::Message(0xaaaa0004, 0x27a60001 + k: the icon of compartment k) on obj(0) with the focus obj(7)
    (IsKindOf 0x407: vtable obj(8)), the game page shown; compartment k undamaged (+0x140) with no items
    (+0x3314), its icon / gauge items, the 3 scroll items -> obj(6); g_dcCategory dc; surfaced."""
    pg = bytearray(0x3800)
    for o in [0x2c38, 0x2c3c, 0x2c40] + [0x2760 + 4 * i for i in range(12)] + [0x2714 + 4 * i for i in range(12)]:
        pg[o:o + 4] = P(obj(6))
    from t7cases_fixb import _game
    ov, data = _game({0x1da400: bytes(0x100), 0x1da484: b'\x01'})
    ov.update({obj(0): bytes(pg), obj(6): bytes(0x200), obj(7): P(obj(8)), obj(0x20) + 0xf0: P(obj(0x22))})
    ov.update(fake_vtable(obj(8), 4))
    return (regs(ecx=obj(0)), [0xaaaa0004, 0x27a60001 + k, 0] + [0] * 9, ov,
            {'?IsTimeStopped@@YA_NXZ': 0, '?IsActive@MenuPage@@QAE_NXZ': 1, slot(obj(8), 2): 1},
            data + [(0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A', P(obj(7))),
                    (0x00541c6c, '?g_dcCategory@@3HA', P(dc)), (0x005fd918, '?g_CrewPoolSel@@3HA', P(0)),
                    (0x005f603c, '?g_CampaignMode@@3HA', P(1))])


def _pbm_normal(pair):
    for va, sym in PBM_NAMES:
        name_func(pair, va, sym)
    return [_pbm(1), _pbm(4), _pbm(2, dc=2)]


def _pbm_trigger(pair, f):
    ro, r = run2(pair, f, _pbm(3))
    fmt = lambda x: calls_to(x, 'sprintf') + calls_to(x, 'StabFmtCut')
    return [('an undamaged compartment without damaged items: its title by SetTitle only, no formatted title '
             'after it (as 1.4b: SetTitle %d, format calls %d)' % (len(calls_to(ro, 'SetTitle')), len(fmt(ro))),
             returned(r) and len(calls_to(r, 'SetTitle')) == 1 and not fmt(r) and
             len(calls_to(ro, 'SetTitle')) == 1 and not fmt(ro))]


acase2('CPageBarracks::Message', 'sh3exe', 0x0042f3e0, PBM_SYM, 'int', 'A3-SIDE-17', _pbm_normal, _pbm_trigger,
       'trigger: select an undamaged compartment (the SetTitle branch; Enabled=0 is the off = 1.4b check)',
       pops={obj(8) + 0x800 + 16 * 2: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::SetCampaignMode (A3-G1-32)
SCM_SYM = '?SetCampaignMode@CPageBarracks@@QAEXH@Z'
SCM_MOVETO = slot(obj(7), 14)


def _scm(lang):
    """the barracks page obj(0) (every dword of its first 16 KB -> the blank menu item obj(6), vtable obj(7): MoveTo
    slot 14), campaign mode 1, the game page shown; GetLanguage(0) answers lang."""
    from t7cases_fixb import _game
    ov, data = _game({0: bytes(0x100), 0x1da400: bytes(0x100)})
    ov.update({obj(0): P(obj(6)) * 0x1000, obj(6): P(obj(7)) + bytes(0x3fc), obj(0x20) + 0xf0: P(obj(0x22))})
    ov.update(fake_vtable(obj(7), 24))
    return (regs(ecx=obj(0)), [1] + [0] * 11, ov,
            {'?IsActive@MenuPage@@QAE_NXZ': 1, SCM_LANG: lang},
            data + [(0x005f603c, '?g_CampaignMode@@3HA', P(1))])


SCM_LANG = 'imp:utils.dll!?GetLanguage@@YAHH@Z'


def _scm_widths(r):
    """the widths (3rd float) of the MoveTo calls with height 38 (the station checks)."""
    out = []
    for c in calls_to(r, SCM_MOVETO):
        a = _cargs(c)
        if len(a) >= 4 and a[3] == struct.unpack('<I', struct.pack('<f', 38.0))[0]:
            out.append(struct.unpack('<f', P(a[2]))[0])
    return out


def _scm_normal(pair):
    for va, sym in ((0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ'), (0x005f603c, '?g_CampaignMode@@3HA')):
        name_func(pair, va, sym)
    return [_scm(0), _scm(1), _scm(2)]


def _scm_trigger(pair, f):
    ro, r = run2(pair, f, _scm(3))
    a = [65.0, 65.0, 90.0, 65.0, 90.0, 65.0, 90.0, 90.0, 90.0, 60.0, 45.0]
    return [('TextsLanguage 3 (texts in "en"): the station checks get the English widths (1.4b: %s)'
             % _scm_widths(ro), returned(r) and _scm_widths(r)[:11] == a and _scm_widths(ro)[:11] != a)]


acase2('CPageBarracks::SetCampaignMode', 'sh3exe', 0x004378a0, SCM_SYM, 'void', 'A3-G1-32', _scm_normal, _scm_trigger,
       'trigger: a TextsLanguage outside 0..2', pops={obj(7) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- the allocators with __LINE__ arguments
ALLOC_KEYS = ('imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:kernel.dll!??2@YAPAXIPBDH@Z')
_ALLOC_SAVED = {}


def _line_alloc(on):
    """EngAlloc / operator new(size, __FILE__, __LINE__) as silent code answering obj(0x40): the line numbers are
    source layout (ours differ); an intrinsic another case left for EngAlloc is put aside and restored."""
    import emucheck
    low = {k.lower() for k in ALLOC_KEYS}
    code = b'\xb8' + P(obj(0x40)) + b'\xc3'
    if on:
        for k in [k for k in emucheck.INTRINSICS if k.lower() in low]:
            v = emucheck.INTRINSICS.pop(k)
            if v != code:       # (not ours again: normal runs twice)
                _ALLOC_SAVED[k] = v
        for k in ALLOC_KEYS:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
    else:
        for k in ALLOC_KEYS:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)
        emucheck.INTRINSICS.update(_ALLOC_SAVED)
        _ALLOC_SAVED.clear()


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::UpdateEquip (A3-G1-42)
UEQ_SYM = '?UpdateEquip@CPageUboat@@QAEXH@Z'
UEQ_INI = 'imp:filemanager.dll!??0CIniFile@@QAE@PBD_N@Z'
UEQ_PTR = slot(obj(9), 8)       # CIniFile::GetPrivateProfileStringPtr (virtual)


def _ueq_intr(on):
    """the CIniFile constructor as code: its vtable obj(9) (its calls stubs)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[UEQ_INI] = b'\xc7\x01' + P(obj(9)) + b'\x8b\xc1\xc2\x08\x00'
    else:
        emucheck.INTRINSICS.pop(UEQ_INI, None)


def _ueq(i, pos=True):
    """CPageUboat::UpdateEquip(i) on obj(0): the radar / RWR / snorkel pictures -> obj(6) (vtable obj(7): MoveTo
    slot 14); the conning tower cfg answers every string key with "1,2,3,4" (pos) or "" (no Pos key)."""
    from t7cases_fixb import _game
    ov, data = _game({0x1d9e00: bytes(0x200), 0x1fe000: bytes(0x1000)})
    ov.update({obj(0) + 0xaa0: P(obj(6)) * 3, obj(6): P(obj(7)) + bytes(0x1fc), obj(5): b'1,2,3,4\0\0'})
    ov.update(fake_vtable(obj(7), 24))
    ov.update(fake_vtable(obj(9), 24))
    return regs(ecx=obj(0)), [i] + [0] * 11, ov, {UEQ_PTR: obj(5) + (0 if pos else 8)}, data


def _ueq_normal(pair):
    name_func(pair, *LCC_NAMES[-1])
    _ueq_intr(True)
    return [_ueq(4), _ueq(5), _ueq(7)]


def _ueq_trigger(pair, f):
    out = []
    try:
        for i, nm in ((4, 'radar'), (5, 'radar warning receiver'), (7, 'snorkel')):
            ro, r = run2(pair, f, _ueq(i, False))
            mv = lambda x: len(calls_to(x, slot(obj(7), 14)))
            out.append(('the %s picture without a Pos key: hidden, not placed with stack garbage (1.4b: MoveTo %d, '
                        'shown %r)' % (nm, mv(ro), written(ro, obj(6) + 0x8c, 4)),
                        returned(r) and mv(r) == 0 and written(r, obj(6) + 0x8c, 4) == P(0) and mv(ro) == 1))
    finally:
        _ueq_intr(False)
    return out


acase2('CPageUboat::UpdateEquip', 'sh3exe', 0x00457840, UEQ_SYM, 'void', 'A3-G1-42', _ueq_normal, _ueq_trigger,
       'trigger: the equipment picture has no Pos key',
       pops={obj(7) + 0x800 + 16 * 14: 20, obj(9) + 0x800 + 16 * 8: 12, obj(9) + 0x800 + 16 * 7: 20},
       own_reads=[(obj(5), obj(5) + 1)],      # (ours tests the Pos value's first character)
       partial='the B part (FixSnorkelPicture: the plain "Pos" key after the numbered one is missing) needs one '
               'answer per key from CIniFile\'s virtual GetPrivateProfileStringPtr; a fake vtable slot answers one '
               'value for every key, so the numbered key cannot be missing while "Pos" is present')


# --------------------------------------------------------------------------- Kernel: sGeometry::Load (A2-CPK-04)
GLD_SYM = '?Load@sGeometry@@UAEHPADH@Z'
GLD_HEAP = obj(30)       # (malloc: a bump allocator from obj(31); _msize answers 0x10)
GLD_MALLOC = (b'\xa1' + P(GLD_HEAP) + b'\x8b\x4c\x24\x04\x83\xc1\x0f\x83\xe1\xf0\x01\x0d' + P(GLD_HEAP) + b'\xc3')


def _gld_crt(on):
    import emucheck
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        for n, v in (('malloc', GLD_MALLOC), ('_msize', b'\xb8\x10\x00\x00\x00\xc3')):
            k = 'imp:%s!%s' % (dll, n)
            if on:
                emucheck.INTRINSICS[k] = v
                emucheck.SILENT.add(k)
            else:
                emucheck.INTRINSICS.pop(k, None)
                emucheck.SILENT.discard(k)


def _gld_chunk(ntc, tail=b''):
    """a geometry chunk: ids, flags, 1 vertex, 1 face (corners 0, material 0), ntc texture coordinates (their data
    present only when ntc is small), then tail."""
    return (P(1) + P(2) + b'\x02' + P(1) + struct.pack('<3f', 1.0, 2.0, 3.0) + P(1) + bytes(13) + P(ntc) +
            (bytes(8 * ntc) if ntc <= 4 else b'') + tail)


def _gld(chunk):
    """sGeometry::Load(chunk, its size) on obj(0) (zero); the chunk obj(3)."""
    ov = {obj(0): bytes(0x100), obj(3): chunk, GLD_HEAP: P(obj(31)), obj(31): bytes(0x1000)}
    return regs(ecx=obj(0)), [obj(3), len(chunk)] + [0] * 10, ov


def _gld_normal(pair):
    for va, sym in ((0x1000d2d0, '?ComputeNormals@sGeometry@@QAEX_N00@Z'),
                    (0x1000d110, '?ComputeBoundingBox@sGeometry@@QAEXXZ')):
        name_func(pair, va, sym)
    _gld_crt(True)
    return [_gld(_gld_chunk(1)), _gld(_gld_chunk(0)), _gld(_gld_chunk(2, b'NORM' + bytes(12))),
            _gld(_gld_chunk(0, b'TMAP\x01\x01' + bytes(6)))]


def _gld_trigger(pair, f):
    out = []
    try:
        for text, ch in (('a texture-coordinate count (0x1000) past the chunk: no coordinates, the extra blocks '
                          'skipped', _gld_chunk(0x1000)),
                         ('2 bytes after the coordinates: no block tag read past the chunk', _gld_chunk(0, b'AB')),
                         ('a TMAP tag as the chunk\'s last 4 bytes: its set count not read past the chunk',
                          _gld_chunk(0, b'TMAP'))):
            ro, r = run2(pair, f, _gld(ch))
            end = obj(3) + len(ch)
            past = lambda x: _reads_in(x, end - 3, end + 0x10000)      # (a read starting within 3 bytes of the end runs past it)
            out.append(('%s (1.4b reads past it: %s)' % (text, bool(past(ro)) or ro['outcome']),
                        returned(r) and not past(r) and (bool(past(ro)) or not ro['outcome'].startswith('return'))))
    finally:
        _gld_crt(False)
    return out


acase2('sGeometry::Load', 'kernel', 0x10009d60, GLD_SYM, 'int', 'A2-CPK-04', _gld_normal, _gld_trigger,
       'trigger: texture-coordinate count, block tag and TMAP set count past the chunk',
       follow=[(None, '?EngAlloc@@YAPAXIPBDH@Z')])


# --------------------------------------------------------------------------- sh3.exe: LoadPlayerSubmarine (SH3A-20 site 1)
LPS_SYM = '?LoadPlayerSubmarine@@YAX_N@Z'
LPS_FIND = '?FindCrewSlotForQual@@YAXPAH0H@Z'


def _lps_intr(on):
    """FindCrewSlotForQual(&comp, &slot, qual) as code: every qualification at compartment 1, slot 1."""
    import emucheck
    if on:
        emucheck.INTRINSICS[LPS_FIND] = bytes.fromhex('8B442404C700010000008B442408C70001000000C3')
    else:
        emucheck.INTRINSICS.pop(LPS_FIND, None)


def _lps(entry):
    """campaign mode 1, version 0; g_subAmmoCfg: entry `entry` (or none) is the boat (type 1, SNK_MASK "MASK"),
    the others type 0; the career (_game): no guns (-1), no snorkel upgrade."""
    tab = bytearray(12 * 0xa5c)
    if entry is not None:
        tab[entry * 0xa5c:entry * 0xa5c + 4] = P(1)
        tab[entry * 0xa5c + 0x50:entry * 0xa5c + 0x55] = b'MASK\0'
    from t7cases_fixb import _game
    ov, data = _game({0x1d9e00: bytes(0x200), 0x1d9e68: P(-1) * 10, 0x1fe000: bytes(0x4000)})
    return (regs(), [1] + [0] * 11, ov, {},
            data + [(0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', bytes(tab)),
                    (0x005f603c, '?g_CampaignMode@@3HA', P(1)), (0x005f6040, '?g_subVersion@@3HA', P(0))])


def _lps_normal(pair):
    for va, sym in ((0x0043df60, LPS_FIND), (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A'),
                    (0x005f603c, '?g_CampaignMode@@3HA'), (0x005f6040, '?g_subVersion@@3HA')):
        name_func(pair, va, sym)
    _lps_intr(True)
    return [_lps(0), _lps(5)]


def _lps_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _lps(None))
    finally:
        _lps_intr(False)
    n = lambda x: len(calls_to(x, 'SetPrivateProfileString'))
    return [('no [SUBMARINE_AMMO] entry for the boat: no SNK_MASK written (1.4b writes g_subAmmoCfg[12]\'s, past the '
             'table: %d strings against %d)' % (n(ro), n(r)), returned(r) and n(ro) == n(r) + 1)]


acase2('LoadPlayerSubmarine', 'sh3exe', 0x00444e80, LPS_SYM, 'void', 'SH3A-20', _lps_normal, _lps_trigger,
       'trigger: the boat has no [SUBMARINE_AMMO] entry')


# --------------------------------------------------------------------------- sh3.exe: SetCampaignDate (SH3A-20 site 2)
SCD_SYM = '?SetCampaignDate@@YAXH@Z'
SCD_UPG = 0x1d9e90         # CGameInfo::m_upgrades
SCD_OWN = []      # (ours reads each entry's NbYears)


def _scd(entry, year0=1939, year=1941):
    """campaign mode 1, version 0, game mode 0 (no flotilla patrol area), start year `year`; g_subAmmoCfg: entry
    `entry` (or none) is the boat (type 1, Year0 year0, 5 years, every upgrade 2, every mount gun 3), the others
    type 0; the career (_game): upgrades 7, tower and guns 5 (kept when there is no row)."""
    tab = bytearray(12 * 0xa5c)
    if entry is not None:
        o = entry * 0xa5c
        tab[o:o + 4] = P(1)
        tab[o + 0x24:o + 0x28] = P(5)
        tab[o + 0x84:o + 0x88] = P(year0)
        tab[o + 0x8cc:o + 0x8cc + 400] = P(2) * 100
        tab[o + 0x7b4:o + 0x7b4 + 280] = P(3) * 70
    from t7cases_fixb import _game
    ov, data = _game({0x1cc000: bytes(0x10000), 0x1d9e00: bytes(0x200), 0x1d9e64: P(5) * 8,
                      0x1fe000: bytes(0x4000), 0x236300: bytes(0x100)})
    gi = obj(0x30)
    ov[gi + SCD_UPG] = P(7) * 10
    return (regs(), [0] + [0] * 11, ov, {},
            data + [(0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', bytes(tab)),
                    (0x005f603c, '?g_CampaignMode@@3HA', P(1)), (0x005f6040, '?g_subVersion@@3HA', P(0)),
                    (0x005f5fb4, '?g_startYear@@3HA', P(year)), (0x005fd914, '?g_gameMode@@3HA', P(0))])


def _scd_normal(pair):
    for va, sym in ((0x0043df60, LPS_FIND), (0x0043e050, '?CheckEquipmentCrewSlot@@YAXH@Z'), (0x00444e80, LPS_SYM),
                    (0x0053d2d8, '?g_BoatNames@@3PAY14BAA@DA'), (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A'),
                    (0x005f603c, '?g_CampaignMode@@3HA'), (0x005f6040, '?g_subVersion@@3HA'),
                    (0x005f5fb4, '?g_startYear@@3HA'), (0x005fd914, '?g_gameMode@@3HA')):
        name_func(pair, va, sym)
    _lps_intr(True)
    t = pair.new.by_name['?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A']
    SCD_OWN[:] = [(t + 0xa5c * k + 0x24, t + 0xa5c * k + 0x28) for k in range(12)]
    return [_scd(0), _scd(4, 1940, 1944)]


def _scd_trigger(pair, f):
    out = []
    gi = obj(0x30)
    guns = lambda x: [struct.unpack('<i', written(x, gi + o, 4) or P(0x7fffffff))[0]
                      for o in [0x1d9e64] + [0x1d9e68 + 4 * k for k in range(1, 7)]]
    try:
        for text, inp in (('no [SUBMARINE_AMMO] entry for the boat', _scd(None)),
                          ('the start year before the entry\'s Year0', _scd(0, 1942, 1941)),
                          ('the start year past its NbYears', _scd(0, 1930, 1941))):
            ro, r = run2(pair, f, inp)
            out.append(('%s: tower and mounts kept (5) (1.4b: %s)' % (text, guns(ro)),
                        returned(r) and guns(r) == [5] * 7 and guns(ro) != [5] * 7))
    finally:
        _lps_intr(False)
    return out


acase2('SetCampaignDate', 'sh3exe', 0x00445b60, SCD_SYM, 'void', 'SH3A-20', _scd_normal, _scd_trigger,
       'trigger: no ammunition table entry / row for the year', own_reads=SCD_OWN)


# --------------------------------------------------------------------------- EnvSim: VisualDamage::OnHit (A3-SIDE-02)
VDH_SYM = '?OnHit@VisualDamage@@QAE_NPAUSRayHit@@M@Z'


def _vdh(nmat, dverts=0, has_verts=False, src_tc=0):
    """VisualDamage obj(0) loaded (+0x9c), damage 0..1 (+0x40 / +0x44), alpha 0.5, ranges 1 / 0.5; its target
    (+0x2c) obj(2) with the geometry obj(3) (no vertices or faces, vertices array obj(10), src_tc texture
    coordinates); the decal (+0xa0) obj(4) with the geometry obj(5): dverts vertices (array obj(11) when has_verts),
    nmat materials (array obj(12) -> material obj(13), vtable obj(14)); the hit obj(6) all 1.0, level 0.5; EngAlloc
    silent code answering obj(0x40)."""
    one = struct.pack('<f', 1.0)
    ov = {obj(0): bytes(0x100), obj(0) + 0x2c: P(obj(2)), obj(0) + 0x40: one + P(0) + struct.pack('<3f', 0.5, 1.0, 0.5),
          obj(0) + 0x9c: P(1) + P(obj(4)),
          obj(2): bytes(0x28) + P(obj(3)) + one * 0x20, obj(3): bytes(0x28) + P(0) * 2 + P(src_tc) + P(0) +
          P(obj(10)) + bytes(0x60), obj(4): bytes(0x28) + P(obj(5)) + bytes(0x40),
          obj(5): bytes(0x28) + P(dverts) + P(0) + P(0) + P(nmat) + P(obj(11) if has_verts else 0) + bytes(0x20) +
          P(obj(12)) + bytes(0x40), obj(6): one * 0x20, obj(10): bytes(0x40), obj(11): bytes(0x40),
          obj(12): P(obj(13)) * 0x101, obj(13): P(obj(14)) + bytes(0x80), obj(0x40): P(obj(13)) * 0x400}
    ov.update(fake_vtable(obj(14), 24))
    return regs(ecx=obj(0)), [obj(6), struct.unpack('<I', struct.pack('<f', 0.5))[0]] + [0] * 10, ov


def _vdh_normal(pair):
    _line_alloc(True)
    return [_vdh(0), _vdh(1, 4, True), _vdh(255, 10, True, 5)]


def _vdh_trigger(pair, f):
    out = []
    try:
        for text, inp in (('a decal of 256 materials: no 257th material', _vdh(256, 4, True)),
                          ('a decal of 65530 vertices + 10 texture coordinates: not grown past 65536 vertices',
                           _vdh(1, 65530, True, 10))):
            ro, r = run2(pair, f, inp)
            nm = lambda x: written(x, obj(5) + 0x28, 16)
            out.append(('%s (1.4b grows it: counts %r, %s)' % (text, nm(ro), ro['outcome']),
                        returned(r) and (r['regs']['eax'] & 0xff) == 0 and nm(r) is None and
                        (nm(ro) is not None or ro['outcome'] == 'timeout')))     # (1.4b copying 65530 vertices passes the write limit)
    finally:
        _line_alloc(False)
    return out


acase2('VisualDamage::OnHit', 'envsim', 0x10012a20, VDH_SYM, 'bool', 'A3-SIDE-02', _vdh_normal, _vdh_trigger,
       'trigger: a decal at 256 materials / 65536 vertices',
       own_reads=[(obj(0) + 0x9c, obj(0) + 0x9d)])      # (ours: COL-25's loaded test first)


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::CreateAirStrike (MIS-33)
CAS_SYM = '?CreateAirStrike@CMisUnitsConfig@@QAEXPAVCTypeID@@HH0HVCEarthCoords@@1@Z'
CAS_RETS = {}       # (filled in normal: the simdata calls' names)


def _cas_coords(x, z, y):
    return [0, 0] + list(struct.unpack('<4I', struct.pack('<dd', x, z))) + [struct.unpack('<I', struct.pack('<f', y))[0], 0]


def _cas(frm, to, planes=2):
    """CreateAirStrike(base obj(1), group 0, planes, target obj(3), seed 7, from, to) on the config obj(0) (date
    +0x14 19420601): g_pSim obj(0x20) (+0x7e8 sim data obj(0x21)); the base (a sea unit, type 5, side 1) has the
    platform obj(4) whose air group obj(5) has squadron 0 obj(6) of the aircraft obj(7) (type 200, speed 100, no
    loadouts); its roster obj(8); names obj(0x16); every new plane is obj(9) whose waypoints (+0x28) are obj(11),
    obj(12)."""
    ov = {obj(0): bytes(0x40), obj(0) + 0x14: P(19420601), obj(0x20): bytes(0x7e8) + P(obj(0x21)), obj(0x21): bytes(0x100),
          obj(1): bytes(0x4c) + P(5) + P(obj(0x14)) + P(obj(0x15)) + P(0) + P(1) + bytes(0x60), obj(3): bytes(0x4c) + P(3),
          obj(5): bytes(0x14) + P(obj(6)), obj(6): bytes(0x10) + P(obj(7)),
          obj(7): bytes(8) + P(obj(0x15)) + P(200) + P(0) + struct.pack('<f', 100.0) + bytes(0x60),
          obj(9): bytes(0x28) + P(obj(10)) + P(2) + bytes(0xc0), obj(10): P(obj(11)) + P(obj(12)),
          obj(11): bytes(0x20), obj(12): bytes(0x20), obj(0x14): b'DE\0', obj(0x15): b'Ju88\0', obj(0x16): b'Name\0'}
    rets = {k: v for k, v in CAS_RETS.items()}
    return (regs(ecx=obj(0)), [obj(1), 0, planes, obj(3), 7] + _cas_coords(*frm) + _cas_coords(*to), ov, rets,
            [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(0x20)))])


CAS_HOOKS = ('?CamPlaneName@hooks@cp@@YAXPBD@Z', '?CamStrikeEnd@hooks@cp@@YAXXZ')
CAS_CTOR = 'imp:simdata.dll!??0CUnit@'


def _cas_intr(on):
    """ours' camera hooks (cp): silent; the allocators: silent, answering obj(0x40) (the new plane)."""
    import emucheck
    _line_alloc(on)
    for k in CAS_HOOKS:
        if on:
            emucheck.INTRINSICS[k] = b'\xc3'
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _cas_normal(pair):
    CAS_RETS.update({'imp:simdata.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PAVCUnit@@@Z': obj(4),
                     'imp:simdata.dll!?GetAirGroup@CSea@@QAEPAVCAirGroup@@J@Z': obj(5),
                     'imp:simdata.dll!?FindUnitRoster@CUnitsRoster@@QAEPAVCClassRoster@@PAD0@Z': obj(8),
                     'imp:simdata.dll!?GetNextAvailableName@CUsedNamesMap@@QAEPADPAVCClassRoster@@J@Z': obj(0x16)})
    _cas_intr(True)
    return [_cas((1000.0, 2000.0, 100.0), (5000.0, 9000.0, 0.0)), _cas((-300.0, 0.0, 50.0), (0.0, 400.0, 0.0), 1)]


def _cas_x(r):
    """the plane positions (x, z) given to the CUnit constructors."""
    out = []
    for c in calls_to(r, CAS_CTOR):
        a = _cargs(c)
        out.append(struct.unpack('<dd', struct.pack('<4I', *a[8:12])) if len(a) >= 12 else None)
    return out


def _cas_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _cas((5000.0, 9000.0, 0.0), (5000.0, 9000.0, 0.0)))
    finally:
        _cas_intr(False)
    return [('base and target at one point: the planes start 41 km east of it (1.4b: 0 / 0, NaN: %s)' % _cas_x(ro),
             returned(r) and _cas_x(r) == [(46000.0, 9000.0)] * 2 and
             all(p is not None and p[0] != p[0] for p in _cas_x(ro)))]


acase2('CMisUnitsConfig::CreateAirStrike', 'sh3exe', 0x004bee70, CAS_SYM, 'void', 'MIS-33', _cas_normal, _cas_trigger,
       'trigger: base and target at one point')


# --------------------------------------------------------------------------- sh3.exe: CMapView::DrawContacts (UI-42)
DCT_SYM = '?DrawContacts@CMapView@@QAEXPAUsCamera@@_N@Z'
DCT_DRAW = '?DrawSymbol@CMapView@@QAE_NPAUsCamera@@MMPAY0CA@DPAUsMaterial@@PAM3_N4@Z'


def _dct(size):
    """DrawContacts(cam obj(2), no click) on the map view obj(0) (fake vtable: MapToScreenX / Y slots 0x10, 0x11):
    one contact obj(1) of kind 3 (an aircraft symbol), type 200 (GetUnitCategory: 4), size class `size`; no own
    contact; the icons g_mapIcons[5][4] obj(0x30) + i, the map materials after them obj(0x38) + i."""
    ov = {obj(0): P(obj(5)) + bytes(0x100), obj(1): bytes(0x130), obj(1) + 0xfc: P(200), obj(1) + 0x108: P(1),
          obj(1) + 0x10c: P(size), obj(1) + 0x11c: P(3), obj(1) + 0x124: P(1), obj(3): bytes(0x40)}
    ov.update(fake_vtable(obj(5)))
    rets = {'?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z': 10, GGS: obj(3),
            '?GetGameplaySettings@@YAPAUGameplaySettings@@XZ': obj(3), '?GetUnitCategory@@YAHH@Z': 4,
            '?GetSideColor@@YAPAUSMapColor@@HM@Z': obj(6), '?GetContactLabels@@YAPADPAUsUnitContact@@_N@Z': obj(7)}
    data = [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(1))),
            (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(0)),
            (0x005547ec, '?g_pSourceContact@@3PAUsUnitContact@@A', P(0)),
            (0x005543f0, '?g_mapIcons@@3PAY03PAUsMaterial@@A', b''.join(P(obj(0x30) + i) for i in range(20))),
            (0x00554440, '?g_pMapBackground@@3PAPAUsMaterial@@A', b''.join(P(obj(0x38) + i) for i in range(9))),
            (0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(0x20)))]
    return regs(ecx=obj(0)), [obj(2), 0] + [0] * 10, ov, rets, data


def _dct_icon(r):
    return [_cargs(c)[4] if len(_cargs(c)) > 4 else None for c in calls_to(r, DCT_DRAW)]


DCT_COLOR = '?GetSideColor@@YAPAUSMapColor@@HM@Z'
DCT_LABELS = '?GetContactLabels@@YAPADPAUsUnitContact@@_N@Z'


def _dct_intr(on):
    """GetSideColor (pure): a silent obj(6); ours (the STAB_SEL icon argument) calls GetUnitCategory before it,
    1.4b after it.  GetContactLabels: a silent obj(7) (its bool argument: 1.4b pushes stack garbage above the low
    byte)."""
    import emucheck
    for k, v in ((DCT_COLOR, obj(6)), (DCT_LABELS, obj(7))):
        if on:
            emucheck.INTRINSICS[k] = b'\xb8' + P(v) + b'\xc3'
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _dct_normal(pair):
    _dct_intr(True)
    return [_dct(0), _dct(3)]


def _dct_trigger(pair, f):
    try:
        ro, r = run2(pair, f, _dct(7))
    finally:
        _dct_intr(False)
    return [('size class 7 (category 4: flat 23): no icon (1.4b: past g_mapIcons, the map material [3]: %s)'
             % [hex(x) for x in _dct_icon(ro) if x is not None],
             returned(r) and _dct_icon(r) == [0] and _dct_icon(ro) == [obj(0x38) + 3])]


acase2('CMapView::DrawContacts', 'sh3exe', 0x004a6c20, DCT_SYM, 'void', 'UI-42', _dct_normal, _dct_trigger,
       'trigger: an icon index past the table', pops={slot(obj(5), 0x10): 8, slot(obj(5), 0x11): 8})


# --------------------------------------------------------------------------- sh3.exe: CRadioReports::SendContactReport (UI-29)
SCR_SYM = '?SendContactReport@CRadioReports@@QAEXPAVCGameSim@@@Z'
SCR_FMT = '?StabFmt@@YAPADPADIPBD1IZZ'
SCR_LEN = 0x1f0     # every formatted line: 0x1f0 'A's (the report format GetString gives)
# sprintf: copies its format (the header's "%s %s", the lines' 0x1f0 'A's) to the destination
SCR_SPRINTF = b'\x8b\x44\x24\x04\x8b\x4c\x24\x08\x8a\x11\x88\x10\x40\x41\x84\xd2\x75\xf6\xc3'


def _scr_line_edi(n):
    """ours' StabFmt (whole-program register convention: the destination in edi): the same n 'A's."""
    return b'\x89\xf9' + b'\xba' + P(n) + b'\xc6\x01\x41\x41\x4a\x75\xf9' + b'\xc6\x01\x00\x89\xf8\xc3'


def _scr_intr(on):
    """the line formatters (1.4b sprintf, ours StabFmt / StabSLen: UI-12) and the allocators: silent code."""
    import emucheck
    _line_alloc(on)
    for k, code in ((SPRINTF_IMP, SCR_SPRINTF), (SCR_FMT, _scr_line_edi(SCR_LEN)),
                    ('?StabSLen@@YAIPBD000@Z', b'\x33\xc0\xc3'),
                    ('?WolfpackKeepAllContacts@hooks@cp@@YA_NXZ', b'\x33\xc0\xc3'),
                    ('?WolfpackStep@hooks@cp@@YAXPAX@Z', b'\xc3')):
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _scr(n):
    """SendContactReport(sim obj(0x20)): the units config obj(0x21) (+0x88 the player's unit obj(0x22), no report
    yet); g_pContactsMgr obj(0x23); the own contact obj(0x24) (side 1); n fresh enemy (side 2) warship contacts
    obj(0x50 + i) (kind 0, type 5, flag 1, seen at 50: now 100, size class 2)."""
    ov = {obj(0x20): bytes(0x900), obj(0x20) + 0x7ec: P(obj(0x21)), obj(0x21): bytes(0x100),
          obj(0x21) + 0x88: P(obj(0x22)), obj(0x22): bytes(0x100), obj(0x24): bytes(0x130), obj(0x24) + 0x108: P(1),
          obj(0x23): bytes(0x20), obj(0x25): b'A' * SCR_LEN + b'\0', obj(0x26): b'01.06.42 12:00\0'}
    for i in range(n):
        c = obj(0x50 + i)
        ov[c] = P(0) + P(obj(0x51 + i) if i + 1 < n else 0) + bytes(0x128)
        ov.update({c + 0x34: P(50), c + 0xfc: P(5), c + 0x100: P(1), c + 0x108: P(2), c + 0x10c: P(2)})
    rets = {'?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z': 100, GETSTR_KEY: obj(0x25),
            'imp:simdata.dll!?FormatDateTimeDDMMYY@@YAPADJJ@Z': obj(0x26), 'imp:simdata.dll!?FormatTime@@YAPADJ@Z': obj(0x26),
            '?FormatPosition@@YAPADNN_N@Z': obj(0x26)}
    data = [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(0x50) if n else 0)),
            (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(obj(0x24))),
            (0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(0x23))),
            (0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(0x20)))]
    return regs(ecx=obj(0)), [obj(0x20)] + [0] * 11, ov, rets, data


def _scr_normal(pair):
    name_func(pair, 0x004bede0, '?OnContactReported@CMisUnitsConfig@@QAEXXZ')     # (1.4b: folded names)
    name_func(pair, 0x004bedb0, '?OnRadioMessageSent@CMisUnitsConfig@@QAEXXZ')
    _scr_intr(True)
    return [_scr(1), _scr(3), _scr(8)]


def _scr_trigger(pair, f):
    lim = pair.opts['max_insns']
    pair.opts['max_insns'] = 4000000      # (the strcat scans of an 8 KB text)
    try:
        ro, r = run2(pair, f, _scr(20))
    finally:
        pair.opts['max_insns'] = lim
        _scr_intr(False)
    return [('21 lines of 0x1f0 characters: the report keeps those that fit in text[0x2000] (1.4b: strcat runs %d bytes '
             'past it, over the saved registers and return address: %s)' % (21 * (SCR_LEN + 1) + 15 - 0x2000, ro['outcome']),
             returned(r) and len(calls_to(r, '?AddEntry@CLogbook')) == 1 and len(calls_to(r, '??0CLogText@')) == 1
             and not returned(ro))]


acase2('CRadioReports::SendContactReport', 'sh3exe', 0x00492a30, SCR_SYM, 'void', 'UI-29', _scr_normal, _scr_trigger,
       'trigger: 20 contacts of 0x1f0-character lines (0x2000 text)', own_reads=[(obj(0x25), obj(0x25) + 0x200)],
       follow=[(0x00490820, '??0?$TVector@PAUsUnitContact@@@@QAE@XZ'),
               (0x00492a00, '?push_back@?$TVector@PAUsUnitContact@@@@QAEXABQAUsUnitContact@@@Z')])
