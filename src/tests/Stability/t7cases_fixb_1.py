"""t7cases_fixb_1.py: round 2 slice fix_b, part 1 -- emulator cases in the style of t7cases_fixb.py (whose helpers this
module uses); run_t7_fixb.py imports it after t7cases_fixb and its acase calls add to t7cases_fixb.CASES."""
import struct
from t7cases_fixb import *     # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real, M,
                          P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME)

MOD = 't7cases_fixb_1'


def then(trigger, cleanup):
    """trigger, then cleanup() (the intrinsics a case set for itself), also when it raises."""
    def run(pair, f):
        try:
            return trigger(pair, f)
        finally:
            cleanup()
    return run


def calls_to(r, s):
    return [c for c in r['calls'] if any(s in x for x in c['callee'])]


# --------------------------------------------------------------------------- Kernel: sTexture::Release, ResetDevice (A2-CPK-01)
def _tex_data(depth_surf, tex=1, depth_tex=1):
    """sTexData obj(1): tex +0 (obj(2)), depthTex +4 (obj(3)), depthSurf +8 (obj(4)); each a COM object with the
    vtable obj(9) (Release slot 2, stdcall, a stub)."""
    ov = {obj(1): P(obj(2) if tex else 0) + P(obj(3) if depth_tex else 0) + P(obj(4) if depth_surf else 0)}
    for i in (2, 3, 4):
        ov[obj(i)] = P(obj(9))
    ov.update(fake_vtable(obj(9), 4))
    return ov


def _texrel(depth_surf, tex=1, depth_tex=1):
    """sTexture obj(0): data +0x4c = obj(1), renderTarget +0x50."""
    ov = _tex_data(depth_surf, tex, depth_tex)
    ov[obj(0) + 0x4c] = P(obj(1)) + b'\x01'
    return regs(ecx=obj(0)), [0] * 12, ov


acase('sTexture::Release', 'kernel', 0x100197b0, '?Release@sTexture@@QAEXXZ', 'void', 'A2-CPK-01',
      lambda: [_texrel(0), _texrel(0, 0, 0), _texrel(0, 1, 0)],
      trig([('a render target with a depth surface: released once and forgotten (depthSurf = 0)', _texrel(1),
             lambda r, o: returned(r) and wint(r, obj(1) + 8) == 0 and len(calls_to(r, slot(obj(9), 2))) == 3)]),
      'trigger: after the release depthSurf is 0, so a later Release / ResetDevice does not release it again',
      pops={obj(9) + 0x800 + 16 * 2: 4}, module=MOD, own_reads=[(obj(1) + 8, obj(1) + 12)])

DEV = obj(0x10)
RESET_GLOBALS = [(0x10077580, '?PrimVB@@3PAUIDirect3DVertexBuffer9@@A'),
                 (0x10077584, '?CurStreamSource@@3PAUIDirect3DVertexBuffer9@@A'),
                 (0x100775a4, '?pD3DDevice@@3PAUIDirect3DDevice9@@A'),
                 (0x10077688, '?globallist@sTexture@@2PAU1@A'),
                 (0x100775f8, '?DrawLists@@3PAUsRuntimeInstance@@A'),
                 (0x100775fc, '?QuerryList@sOcclusionQuery@@2PAU1@A')]


def _reset(depth_surf, fmt=6):
    """ResetDevice with the device's Reset failing (slot 16 answers -1: the early `return 0`): PrimVB obj(5) (vtable
    obj(9)), no stream source, the texture list one sTexture obj(0) (dataFormat +0x40, next +4, data +0x4c = obj(1)),
    no draw lists, no occlusion queries; the device DEV (vtable obj(0x11))."""
    ov = _tex_data(depth_surf)
    ov[obj(0) + 4] = P(0)
    ov[obj(0) + 0x40] = P(fmt)
    ov[obj(0) + 0x4c] = P(obj(1)) + b'\x01'
    ov[obj(5)] = P(obj(9))
    ov[DEV] = P(obj(0x11))
    ov.update(fake_vtable(obj(0x11), 120))
    vals = [obj(5), obj(6), DEV, obj(0), 0, 0]
    data = [g + (P(v),) for g, v in zip(RESET_GLOBALS, vals)]
    return regs(), [0] * 12, ov, {slot(obj(0x11), 16): M}, data


acase('ResetDevice', 'kernel', 0x10011350, '?ResetDevice@@YAHXZ', 'int', 'A2-CPK-01',
      lambda: [_reset(0), _reset(0, 3), _reset(1, 1)],
      trig([('a failed reset with a render target that has a depth surface: depthSurf = 0 (1.4b kept it and the next '
             'reset released it again)', _reset(1),
             lambda r, o: returned(r) and wint(r, obj(1) + 8) == 0 and r['regs']['eax'] == 0)]),
      'trigger: the reset clears the released depth surface pointer, as tex / depthTex',
      pops={obj(9) + 0x800 + 16 * 2: 4, obj(0x11) + 0x800 + 16 * 16: 8, obj(0x11) + 0x800 + 16 * 100: 20},
      module=MOD, own_reads=[(obj(1) + 8, obj(1) + 12)])     # (the fix stores the 0 depthSurf already holds)


# --------------------------------------------------------------------------- sh3.exe: MIS-65 (the targeting helpers without a tube system)
def _speed(msg, order, sonar=True):
    """CSpeedTask obj(0): vtable obj(1) (Reset slot 6, a stub), m_nOrder +8, m_fRetargetTimer +0xc; g_pSubWeapon
    obj(2) -> m_pSonarStation +0x20 = obj(3) (m_pReportContact +0x1c) or none."""
    ov = {obj(0): P(obj(1)), obj(0) + 8: P(order) + P(f32_(3.0)), obj(2) + 0x20: P(obj(3) if sonar else 0),
          obj(3) + 0x1c: P(obj(4))}
    ov.update(fake_vtable(obj(1), 8))
    return regs(ecx=obj(0)), [msg, 0, 0, 0] + [0] * 8, ov, {}, [SUBWEAPON + (P(obj(2)),)]


acase('CSpeedTask::OnMessage', 'sh3exe', 0x004c3be0, '?OnMessage@CSpeedTask@@UAEHIHHH@Z', 'int', 'MIS-65',
      lambda: [_speed(m, o) for m, o in ((0x125, 0), (0x126, 0x125), (0x125, 0x125), (0x124, 0x125), (0x10125, 0),
                                          (0x99, 0))],
      trig([('order 0x125 with no sonar station (Init found no tube system): no store through it, the order set',
             _speed(0x125, 0, False), lambda r, o: returned(r) and wint(r, obj(0) + 8) == 0x125)]),
      'trigger: a speed order without the sonar station skips the report-contact reset', module=MOD)


def _subtgt(tdc):
    """CSubTargeting obj(0): m_pTDC +0 = obj(1) or none (the TDC call a stub)."""
    return regs(ecx=obj(0)), [f32_(45.0)] + [0] * 11, {obj(0): P(obj(1) if tdc else 0)}


for _nm, _ova, _sym, _ret, _tdc in (
        ('CSubTargeting::SetObservedBearing', 0x004b4510, '?SetObservedBearing@CSubTargeting@@QAEXM@Z', 'void',
         '?SetObservedBearing@CTDC@@QAEXM@Z'),
        ('CSubTargeting::SetObsBearing', 0x004b4520, '?SetObsBearing@CSubTargeting@@QAE_NM@Z', 'bool',
         '?SetObsBearing@CTDC@@QAE_NM@Z')):
    acase(_nm, 'sh3exe', _ova, _sym, _ret, 'MIS-65', lambda: [_subtgt(1)],
          trig([('no TDC: returns (false), no call through it', _subtgt(0),
                 (lambda rt: lambda r, o: returned(r) and not r['calls'] and
                  (rt == 'void' or (r['regs']['eax'] & 0xff) == 0))(_ret))]),
          'trigger: no TDC returns without the call', module=MOD)


FNE = '?FindNearestEx@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMPAXP6A_NH@ZP6A_NPAU2@1@Z@Z'


def _speedx(weapons=True, sonar=True, flank=0):
    """CSpeedTask::Execute: this obj(0) (vtable obj(1): Reset slot 6), m_pOwner +4 = the crew AI obj(5) (m_pWeapons
    +0x12c, m_nEnemySide +0x124, m_pos +0x130), m_fRetargetTimer +0xc; g_pSubWeapon obj(2) -> m_pSonarStation +0x20 =
    obj(3) (m_pReportContact +0x1c none) or none; FindNearestEx answers no contact (PlayCrewSound(5), Reset)."""
    ov = {obj(0): P(obj(1)) + P(obj(5)), obj(0) + 0xc: P(f32_(2.0)), obj(5) + 0x124: P(2),
          obj(5) + 0x12c: P(obj(6) if weapons else 0), obj(2) + 0x20: P(obj(3) if sonar else 0), obj(3) + 0x1c: P(0)}
    ov.update(fake_vtable(obj(1), 8))
    return regs(ecx=obj(0)), [f32_(0.5), flank] + [0] * 10, ov, {FNE: 0}, [SUBWEAPON + (P(obj(2)),)]


acase('CSpeedTask::Execute', 'sh3exe', 0x004c3c40, '?Execute@CSpeedTask@@QAEXM_N@Z', 'void', 'MIS-65',
      lambda pair: (name_func(pair, 0x004b3270, FNE),
                    name_func(pair, 0x004c2010, '?IsRecentContact@@YA_NPAUsUnitContact@@PAVCCrewTask@@@Z'),
                    [_speedx(), _speedx(True, True, 1), _speedx(False)])[-1],
      trig([('no sonar station (Init found no tube system): returns after the timer, no read through it',
             _speedx(True, False), lambda r, o: returned(r) and not r['calls'])]),
      'trigger: without the sonar station Execute returns before the report contact is read', module=MOD)


CMDS = (0x006307b8, '?s_pSH3Commands@SH3Commands@@2PAV1@A')


def _sat(tdc=True, cmds=True, same=True):
    """CTargetTask::SelectAttackTarget: SH3Commands::s_pSH3Commands obj(1) -> target +0x2c = the sim obj(2) (m_player
    +0x7f8 = obj(7)); this obj(0): m_pOwner +4 = obj(3) -> +0x118 obj(4) -> +0x84 obj(5) (the crew unit: target +0x2c);
    g_pSubWeapon obj(6) -> m_pTDC +0 = obj(8) or none; IsSternTube answers -1 (no tube: return)."""
    ov = {obj(1) + 0x2c: P(obj(2)), obj(2) + 0x7f8: P(obj(7)), obj(0) + 4: P(obj(3)), obj(3) + 0x118: P(obj(4)),
          obj(4) + 0x84: P(obj(5)), obj(5) + 0x2c: P(obj(7) if same else obj(9)), obj(6): P(obj(8) if tdc else 0)}
    return (regs(ecx=obj(0)), [0] * 12, ov, {'?IsSternTube@CTDC@@QAEHH@Z': M, '?GetNextTube@CTDC@@QAEHH@Z': 1},
            [CMDS + (P(obj(1) if cmds else 0),), SUBWEAPON + (P(obj(6)),)])


acase('CTargetTask::SelectAttackTarget', 'sh3exe', 0x004c4490, '?SelectAttackTarget@CTargetTask@@QAEXXZ', 'void',
      'MIS-65', lambda pair: (name_func(pair, 0x004b62a0, '?IsSternTube@CTDC@@QAEHH@Z'), [_sat()])[-1],
      # (not the player's boat: our build loads g_pSubWeapon before the target test, a read 1.4b makes only later:
      # codegen; no commands controller: the MIS-66 part)
      trig([('the player\'s boat without a TDC: returns, no call through it', _sat(False),
             lambda r, o: returned(r) and not r['calls'])]),
      'trigger: no TDC returns before the tube lookups', module=MOD)


GSIM = (0x00554a88, '?g_pSim@@3PAVCGameSim@@A')
IIR = '?IsInRange@@YA_NPAUsController@@PAUsUnitContact@@M@Z'


def _gunsel(subw=True, sel=True, inrange=0, c=True):
    """TargetWithDeckGun / TargetWithAAGun(c obj(1)): g_pSim obj(2) (IsInRange a stub: 0, not in port),
    g_pSubWeapon obj(3) or none -> m_pSelection +4 = obj(4) or none -> m_pView +4 = obj(5); the crew range test
    IsInRange (a stub) answers inrange (0: out of range, ShowGameMessage and false)."""
    ov = {obj(3) + 4: P(obj(4) if sel else 0), obj(4) + 4: P(obj(5))}
    return (regs(), [obj(1) if c else 0] + [0] * 11, ov,
            {'?IsInRange@CGameSim@@QAE_NPAUsObject@@_N@Z': 0, IIR: inrange},
            [GSIM + (P(obj(2)),), SUBWEAPON + (P(obj(3) if subw else 0),)])


def _gun_names(pair, cfg):
    name_func(pair, 0x004b27e0, '?GetPlayerContactPlatform@@YAHXZ')
    name_func(pair, 0x004c23e0, IIR)
    name_func(pair, cfg[0], cfg[1])


for _nm, _ova, _sym, _cfg in (
        ('TargetWithDeckGun', 0x004b47b0, '?TargetWithDeckGun@@YA_NPAUsUnitContact@@@Z',
         (0x004c1440, '?GetCannonSelectionRange@CCrewAIConfig@@SAMXZ')),
        ('TargetWithAAGun', 0x004b48c0, '?TargetWithAAGun@@YA_NPAUsUnitContact@@@Z',
         (None, '?GetAAGunsSelectionRange@CCrewAIConfig@@SAMXZ'))):
    acase(_nm, 'sh3exe', _ova, _sym, 'bool', 'MIS-65',
          (lambda cfg: lambda pair: (_gun_names(pair, cfg) if cfg[0] else None, [_gunsel(), _gunsel(c=False)])[-1])(_cfg),
          trig([('no gun selection (m_pSelection NULL): false, no read through it', _gunsel(True, False),
                 lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0),
                ('no g_pSubWeapon: false', _gunsel(False), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0)]),
          'trigger: no targeting selection returns false before the range test', module=MOD)


REALISM = (0x005546c8, '?g_bRealismRecognition@@3_NA')


def _updtdc(tdc=True, sel=True, realism=1, manual=0, env=1):
    """CSubTargeting::UpdateTDC(fire): m_pTDC +0 = obj(1) (m_bManualSpeed +0x34) or none, m_pSelection +4 = obj(2) or
    none; IsInFiringEnvelope / SelectPart / Observe stubs (IsInFiringEnvelope answers env)."""
    ov = {obj(0): P(obj(1) if tdc else 0) + P(obj(2) if sel else 0), obj(1) + 0x34: bytes([manual])}
    return (regs(ecx=obj(0)), [1] + [0] * 11, ov, {'?IsInFiringEnvelope@CTDC@@QAE_N_N@Z': env},
            [REALISM + (bytes([realism]),)])


acase('CSubTargeting::UpdateTDC', 'sh3exe', 0x004b4c70, '?UpdateTDC@CSubTargeting@@QAEX_N@Z', 'void', 'MIS-65',
      lambda pair: (name_func(pair, 0x004b7600, '?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z'),
                    [_updtdc(), _updtdc(realism=0), _updtdc(realism=0, manual=1), _updtdc(realism=0, env=0)])[-1],
      trig([('no TDC: returns, no call', _updtdc(False), lambda r, o: returned(r) and not r['calls']),
            ('no selection: returns, no call', _updtdc(True, False), lambda r, o: returned(r) and not r['calls'])]),
      'trigger: no TDC or no selection returns before the TDC is fed', module=MOD)
# (Enabled=1: our build pushes IsInFiringEnvelope's bool from a register that held m_pSelection: the upper three bytes
# of the argument differ, the bool (al) is the same -- codegen; so the normal inputs avoid that call)
CASES[-1]['normal'] = lambda pair: (name_func(pair, 0x004b7600, '?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z'),
                                    [_updtdc(), _updtdc(realism=0, manual=1)])[-1]


SUBT_UPDATE_FUNCS = ((0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z'),
                     (0x004b7f90, '?GetSpeedKnots@@YAMPAVunit_Ship@@@Z'),
                     (0x004b3490, '?UpdatePlayerContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords'
                                  '@@PAMMMH@Z'),
                     (0x004b8d40, '?SelectPart@CMisSelection@@QAEXHMM@Z'),
                     (0x004b7600, '?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z'),
                     (0x004bc2b0, '?Update@CSonarStation@@QAEXM@Z'),
                     (0x004c11f0, '?Update@CRadarStation@@QAEXM@Z'))


def _subupd(tdc=True, sel=True, sonar=True, radar=True):
    """CSubTargeting::Update(dt 0.1): this obj(0): m_pTDC +0 = obj(1) (m_bManualSpeed +0x34, m_bLocked +0xa4 0),
    m_pSelection +4 = obj(2) (m_pView +4 = obj(3): vtable obj(4) whose Get44980 slot 17 answers no list, m_p +0x130 =
    obj(5)), m_pMission +8 = obj(6), the timers +0x10 / +0x14 = 5 (not due), m_pSonarStation +0x20 = obj(7),
    m_pRadarStation +0x24 = obj(8); g_pSim obj(9), g_pContactsMgr obj(10), no own / aimed contact, realism on; the
    callees stubs."""
    ov = {obj(0): P(obj(1) if tdc else 0) + P(obj(2) if sel else 0) + P(obj(6)), obj(0) + 0x10: P(f32_(5.0)) * 2,
          obj(0) + 0x20: P(obj(7) if sonar else 0) + P(obj(8) if radar else 0), obj(1) + 0x34: b'\0',
          obj(1) + 0xa4: b'\0', obj(2) + 4: P(obj(3)), obj(3): P(obj(4)), obj(3) + 0x130: P(obj(5))}
    ov.update(fake_vtable(obj(4), 20))
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {slot(obj(4), 17): 0},
            [GSIM + (P(obj(9)),), (0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(10))),
             (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A', P(0)),
             (0x005547f0, '?g_pAimedContact@@3PAUsUnitContact@@A', P(0)), REALISM + (b'\1',)])


OBSERVE = '?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z'


def _subupd_n(pair):
    import emucheck
    for va, sym in SUBT_UPDATE_FUNCS:
        name_func(pair, va, sym)
    # Observe's bool (g_pAimedContact != 0) is pushed from a register whose upper bytes differ (setne cl in both,
    # a different register before: codegen); an intrinsic `ret 0x10` records the call without its arguments
    emucheck.INTRINSICS[OBSERVE] = bytes([0xc2, 0x10, 0x00])
    return [_subupd()]


acase('CSubTargeting::Update', 'sh3exe', 0x004b4fc0, '?Update@CSubTargeting@@QAEXM@Z', 'void', 'MIS-65', _subupd_n,
      trig([('(Observe stubbed again)', lambda: (__import__('emucheck').INTRINSICS.pop(OBSERVE, None), _subupd())[1],
             lambda r, o: returned(r)),
            ('no TDC (Init found no tube system): returns, no call', _subupd(tdc=False),
             lambda r, o: returned(r) and not r['calls']),
            ('no sonar station: returns, no call', _subupd(sonar=False), lambda r, o: returned(r) and not r['calls']),
            ('no radar station: returns, no call', _subupd(radar=False), lambda r, o: returned(r) and not r['calls']),
            ('no selection: returns, no call', _subupd(sel=False), lambda r, o: returned(r) and not r['calls'])]),
      'trigger: a targeting object without its TDC / selection / stations returns before the update', module=MOD,
      follow=[(None, '?UpdateTDC@CSubTargeting@@QAEX_N@Z')])


# --------------------------------------------------------------------------- EventCamera: UI-38 (the hit listener's registry)
AP_DTOR = 'imp:Kernel.dll!??1sAutoPointer@@UAE@XZ'


def _quiet_apdtor(on):
    """Our CEventCamera / EvLaunch* have a new sAutoPointer member (fixes-on bookkeeping): its destructor call has no
    1.4b counterpart; an intrinsic `ret` kept out of the trace."""
    import emucheck
    if on:
        emucheck.INTRINSICS[AP_DTOR] = b'\xc3'
        emucheck.SILENT.add(AP_DTOR)
    else:
        emucheck.INTRINSICS.pop(AP_DTOR, None)
        emucheck.SILENT.discard(AP_DTOR)


def _ecdtor(reg=False, alive=1, listener=True):
    """CEventCamera obj(0) (no event objects, no root): m_pListener +0x498 = obj(1) (vtable obj(2): the deleting dtor
    slot 0), m_pReg +0x49c = obj(3) (vtable obj(4): Unregister slot 2) or 0, m_RegRef +0x4a0 (its link +0x28 = obj(5),
    [obj(5)] = alive: the registry's owner still there)."""
    ov = {obj(0) + 0x498: P(obj(1) if listener else 0) + P(obj(3) if reg else 0), obj(0) + 0x4c8: P(obj(5)),
          obj(5): P(alive), obj(1): P(obj(2)), obj(3): P(obj(4)), obj(0) + 0x1fc: bytes(16), obj(0) + 0x40: P(0)}
    ov.update(fake_vtable(obj(2), 4))
    ov.update(fake_vtable(obj(4), 4))
    return regs(ecx=obj(0)), [0] * 12, ov


def _ecdtor_t(*a):
    def inp():
        _quiet_apdtor(True)
        return _ecdtor(*a)
    return inp


_ec_wrap, _ec_own = own_global_reads(['__imp_??1sAutoPointer@@UAE@XZ'], [(obj(0) + 0x49c, obj(0) + 0x4cc)])


def _ecdtor_n(pair):
    name_func(pair, 0x10004454, '??_7CEventCamera@@6B@')
    _quiet_apdtor(True)
    return [_ecdtor(), _ecdtor(listener=False)]


acase('CEventCamera::~CEventCamera', 'eventcamera', 0x10001710, '??1CEventCamera@@UAE@XZ', 'void', 'UI-38',
      _ec_wrap(_ecdtor_n),
      trig([('registered through the tracked path, the registry alive: the listener is unregistered before its delete',
             _ecdtor_t(True), lambda r, o: returned(r) and len(r['calls']) == len(o['calls']) + 1 and
             slot(obj(4), 2) in r['calls'][0]['callee'] and r['calls'][0]['args'][:1] == [obj(1)]),
            ('the registry\'s owner deleted (Get() 0): no Unregister', _ecdtor_t(True, 0),
             lambda r, o: returned(r) and len(r['calls']) == len(o['calls'])),
            ('(no listener: no Unregister)', lambda: (_ecdtor(True, 1, False), _quiet_apdtor(False))[0],
             lambda r, o: returned(r) and not calls_to(r, slot(obj(4), 2)))]),
      'trigger: ~CEventCamera unregisters m_pListener from the registry it was registered with while that registry '
      'exists (1.4b deleted the listener and left it registered: a later hit called the freed listener)',
      pops={obj(2) + 0x800: 4, obj(4) + 0x800 + 32: 4}, module=MOD, own_reads=_ec_own)     # (+0x49c..: our new members)


FINDCHILD = '?FindChild@@YAPAUsObject@@PAU1@PAD@Z'
AP_ASSIGN = 'imp:Kernel.dll!?Assign@sAutoPointer@@QAEXPAUsRefTarget@@PAPAXPAUsVirtual@@I@Z'


def _ecact(listener=True, game=True, reg=True, kind5=1):
    """CEventCamera::Action, the first frame: this obj(0): m_pRoot +0x40 = obj(1) (vtable obj(2): IsKindOf slot 2
    answers 1; m_equipmentLib +0xb4; m_colManager +0x818 = obj(4) or 0), not initialized (+0x241), m_pListener +0x498 =
    obj(8) or 0, m_pReg +0x49c = 0; FindChild answers no waypoints; the collision manager obj(4) (vtable obj(5):
    IsKindOf slot 2 answers kind5, Message slot 3 answers the registry obj(6) or 0; obj(6)'s vtable obj(7): Register
    slot 1)."""
    ov = {obj(0) + 0x40: P(obj(1)), obj(0) + 0x241: b'\0', obj(0) + 0x498: P(obj(8) if listener else 0) + P(0),
          obj(1): P(obj(2)), obj(1) + 0xb4: P(obj(3)), obj(1) + 0x818: P(obj(4) if game else 0), obj(4): P(obj(5)),
          obj(6): P(obj(7))}
    for v in (2, 5, 7):
        ov.update(fake_vtable(obj(v), 4))
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov,
            {slot(obj(2), 2): 1, slot(obj(5), 2): kind5, slot(obj(5), 3): obj(6) if reg else 0, FINDCHILD: 0})


acase('CEventCamera::Action', 'eventcamera', 0x10002a50, '?Action@CEventCamera@@UAEXM@Z', 'void', 'UI-38',
      lambda pair: (name_func(pair, 0x100017e0, FINDCHILD),
                    [_ecact(False), _ecact(True, False), _ecact(True, True, False)])[-1],
      trig([('the collision manager answers the registry: it is remembered (m_pReg) and its owner followed (Assign)',
             _ecact(), lambda r, o: returned(r) and wint(r, obj(0) + 0x49c) == obj(6) and
             any(AP_ASSIGN.lower() in {x.lower() for x in c['callee']} and c['args'][:1] == [obj(4)]
                 for c in r['calls'])),
            ('a collision manager that is not the game\'s (IsKindOf(5) false): not remembered', _ecact(kind5=0),
             lambda r, o: returned(r) and not written(r, obj(0) + 0x49c, 4) and not calls_to(r, 'Assign'))]),
      'trigger: the registry the listener was registered with is remembered, with its owner\'s lifetime, for '
      '~CEventCamera\'s Unregister', module=MOD,
      pops={obj(2) + 0x800 + 32: 4, obj(5) + 0x800 + 32: 4, obj(5) + 0x800 + 48: 12, obj(7) + 0x800 + 16: 4})


# EvLaunch*: target +0x2c, m_pOwner +0x40, m_bFlag +0x44, m_pEventCamera +0x48; ours: m_CamRef +0x4c (its ref +0x74),
# the original's later members 0x2c further on
FINDBYID = 'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
CAM = obj(5)


def _evl(flag, cam_found=0, alive=True, extra=None):
    """this obj(0) (vtable obj(1): DeleteMe slot 10), target obj(2), owner obj(3) (subObjects +0x20 = obj(4)), the
    event camera CAM (vtable obj(6): Message slot 3) in m_pEventCamera; ours' m_CamRef.ref -> the cell obj(9) holding
    CAM (alive) or 0 (the camera deleted); FindByID answers cam_found on the first frame."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x2c: P(obj(2)), obj(0) + 0x40: P(obj(3)) + bytes([flag, 0, 0, 0]) + P(CAM),
          obj(0) + 0x74: P(obj(9)), obj(9): P(CAM if alive else 0), obj(3) + 0x20: P(obj(4)), CAM: P(obj(6))}
    ov.update(fake_vtable(obj(1), 12))
    ov.update(fake_vtable(obj(6), 4))
    ov.update(extra or {})
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {FINDBYID: cam_found}


EVL_POPS = {obj(6) + 0x800 + 48: 12}
EVL_OWN = [(obj(0) + 0x48, obj(0) + 0x4c), (obj(0) + 0x74, obj(0) + 0x78), (obj(9), obj(9) + 4)]


def _ship(flag, y, cam_found=0, alive=True):
    return _evl(flag, cam_found, alive, {obj(2) + 0x94: P(f32_(y))})


def _msgs(r):
    return calls_to(r, slot(obj(6), 3))


acase('EvLaunchShip::Action', 'eventcamera', 0x10003040, '?Action@EvLaunchShip@@UAEXM@Z', 'void', 'UI-38',
      lambda: [_ship(1, -5.0), _ship(1, 3.0), _ship(0, 3.0, 0, False), _ship(0, -5.0, 0, False)],
      trig([('sunk with the event camera deleted (m_CamRef 0): no message to it (1.4b: Message 11 to the freed camera)',
             _ship(1, -5.0, 0, False), lambda r, o: returned(r) and not _msgs(r) and len(_msgs(o)) == 1),
            ('the first frame finds the camera: its lifetime is followed (Assign)', _ship(0, 3.0, CAM),
             lambda r, o: returned(r) and any(c['args'][:1] == [CAM] for c in calls_to(r, 'Assign@sAutoPointer')))]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN)


def _dc(dist, sent=0, alive=True, player=True):
    """EvLaunchDepthCharge::Action after the first frame: the player obj(10) (m_pOwner +0x7f8, world.t +0x90 at the
    origin), m_pCharge obj(7) (1.4b +0x4c, ours +0x78; its target obj(8) at (dist, 0, 0)), m_bSent (1.4b +0x50,
    ours +0x7c)."""
    ex = {obj(3) + 0x7f8: P(obj(10) if player else 0), obj(10) + 0x90: P(0) * 3, obj(0) + 0x4c: P(obj(7)) + P(sent),
          obj(0) + 0x78: P(obj(7)) + P(sent), obj(7) + 0x2c: P(obj(8)), obj(8) + 0x90: P(f32_(dist)) + P(0) * 2}
    return _evl(1, 0, alive, ex)


acase('EvLaunchDepthCharge::Action', 'eventcamera', 0x10002f70, '?Action@EvLaunchDepthCharge@@UAEXM@Z', 'void',
      'UI-38', lambda: [_dc(20.0), _dc(2.0, 1), _dc(2.0, 0, True, False)],
      trig([('the charge near the player with the event camera deleted: no message (1.4b: Message 10 to the freed '
             'camera)', _dc(2.0, 0, False), lambda r, o: returned(r) and not _msgs(r) and len(_msgs(o)) == 1),
            ('the camera alive: Message 10 as 1.4b', _dc(2.0), lambda r, o: returned(r) and len(_msgs(r)) == 1 and
             _msgs(r)[0]['args'][:1] == [10] and len(_msgs(o)) == 1)]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN + [(obj(0) + 0x4c, obj(0) + 0x54), (obj(0) + 0x78, obj(0) + 0x80)],
      # (m_pCharge / m_bSent moved by the new member: the same fields read at 1.4b's and at our offset; the first
      # frame's Assign is the code of EvLaunchShip::Action's, tested there)
      )


AP_GET = 'imp:Kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'


def _torp_x(dist, t=True):
    """EvLaunchTorpedo's m_Target: 1.4b +0x50 (its operator sRefTarget*, an import, answers obj(11)), ours +0x7c
    (ref +0xa4 -> the cell obj(12) holding obj(11)); obj(11) at (dist, 0, 0), the target obj(2) at the origin."""
    return {obj(0) + 0xa4: P(obj(12)), obj(12): P(obj(11) if t else 0), obj(2) + 0x90: P(0) * 3,
            obj(11) + 0x90: P(f32_(dist)) + P(0) * 2}


def _tdtor(dist, alive=True, cam=True, target=True):
    inp = _evl(1, 0, alive, _torp_x(dist))
    inp[2][obj(0) + 0x40] = P(obj(3)) + b'\x01\0\0\0' + P(CAM if cam else 0)
    if not target:
        inp[2][obj(0) + 0x2c] = P(0)
    inp[3][AP_GET] = obj(11)
    return inp


def _tdtor_n(pair):
    name_func(pair, 0x100047c0, '??_7EvLaunchTorpedo@@6B@')
    name_func(pair, 0x10002c40, '?SetLocal@@YAXAAUTransform3D@@00@Z')
    _quiet_apdtor(True)
    _quiet_get(True)
    return [_tdtor(50.0), _tdtor(2.0, False, False), _tdtor(2.0, True, True, False)]


def _quiet_get(on, val=obj(11)):
    """1.4b calls Kernel's sAutoPointer::Get for m_Target, ours has it inline (*ref): an intrinsic answering obj(11),
    kept out of the trace (its IAT read is in own_reads)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[AP_GET] = b'\xb8' + P(val) + b'\xc3'
        emucheck.SILENT.add(AP_GET)
    else:
        emucheck.INTRINSICS.pop(AP_GET, None)
        emucheck.SILENT.discard(AP_GET)


def _tdtor_last(*a):
    def inp():
        _quiet_apdtor(False)
        _quiet_get(False)
        return _tdtor(*a)
    return inp


acase('EvLaunchTorpedo::~EvLaunchTorpedo', 'eventcamera', 0x10002c90, '??1EvLaunchTorpedo@@UAE@XZ', 'void', 'UI-38',
      _tdtor_n,
      trig([('teardown near the target with the event camera already deleted: no impact message (1.4b: Message to '
             'the freed camera)', _tdtor_last(2.0, False),
             lambda r, o: returned(r) and not _msgs(r) and len(_msgs(o)) == 1)]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN + [(obj(0) + 0xa4, obj(0) + 0xa8), (obj(12), obj(12) + 4),
                                          (0x10004070, 0x10004074)])     # (1.4b's IAT slot of sAutoPointer::Get)


def _tact(alive=True, cam=True):
    """EvLaunchTorpedo::Action after the first frame: m_fCruiseTime 0 (1.4b +0x7c, ours +0xa8), m_Target empty (1.4b:
    Kernel's Get answers 0; ours: the cell obj(12) holds 0): Message(-93) to the camera, then return."""
    ex = _torp_x(0.0, False)
    ex.update({obj(0) + 0x7c: P(0), obj(0) + 0xa8: P(0)})
    inp = _evl(1, 0, alive, ex)
    inp[2][obj(0) + 0x40] = P(obj(3)) + b'\x01\0\0\0' + P(CAM if cam else 0)
    inp[3][AP_GET] = 0
    return inp


def _tact_n():
    _quiet_get(True, 0)
    return [_tact(), _tact(False, False)]


def _tact_last():
    _quiet_get(False)
    return _tact(False)


acase('EvLaunchTorpedo::Action', 'eventcamera', 0x10002dc0, '?Action@EvLaunchTorpedo@@UAEXM@Z', 'void', 'UI-38',
      _tact_n,
      trig([('the event camera deleted while the torpedo runs: no message (1.4b: Message -93 to the freed camera '
             'every frame)', _tact_last, lambda r, o: returned(r) and not _msgs(r) and len(_msgs(o)) == 1)]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN + [(obj(0) + 0xa4, obj(0) + 0xa8), (obj(12), obj(12) + 4),
                                          (0x10004070, 0x10004074), (obj(0) + 0x7c, obj(0) + 0x80),
                                          (obj(0) + 0xa8, obj(0) + 0xac)])     # (m_fCruiseTime moved: +0x7c / +0xa8)


ECGT = '?GetTarget@CEventCamera@@QAEPAUsRefTarget@@XZ'


def _plane(timer, alive=True, torp=0, state=0):
    """EvLaunchPlane::Action after the first frame: the plane obj(2) at y 5; m_fTimer (1.4b +0x54, ours +0x80),
    m_pTorpedo (+0x4c / +0x78), m_nState (+0x50 / +0x7c); the camera's m_nEvent +0x210 = 14 and GetTarget (a stub)
    answers the plane."""
    ex = {obj(2) + 0x94: P(f32_(5.0)), obj(0) + 0x4c: P(torp) + P(state) + P(f32_(timer)),
          obj(0) + 0x78: P(torp) + P(state) + P(f32_(timer)), CAM + 0x210: P(14)}
    inp = _evl(1, 0, alive, ex)
    inp[3][ECGT] = obj(2)
    return inp


acase('EvLaunchPlane::Action', 'eventcamera', 0x100030a0, '?Action@EvLaunchPlane@@UAEXM@Z', 'void', 'UI-38',
      lambda pair: (name_func(pair, 0x10002c20, ECGT), [_plane(0.0), _plane(0.0, True, 0, 2)])[-1],
      trig([('the stop timer runs out with the event camera deleted: no message (1.4b: read m_nEvent of the freed '
             'camera and sent it MSG_EVENT_STOP)', _plane(0.05, False),
             lambda r, o: returned(r) and not _msgs(r) and len(_msgs(o)) == 1)]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN + [(obj(0) + 0x4c, obj(0) + 0x58), (obj(0) + 0x78, obj(0) + 0x84)])
# (m_pTorpedo / m_nState / m_fTimer moved by the new member: read at 1.4b's and at our offsets)


def _bomb(alive=True, sent=1):
    """EvLaunchBomb::Action after the first frame: m_pAirplane / m_pAI / m_bSent (1.4b +0x4c / +0x50 / +0x54, ours
    +0x78 / +0x7c / +0x80): no AI, m_bSent as given."""
    ex = {obj(0) + 0x4c: P(0) + P(0) + P(sent), obj(0) + 0x78: P(0) + P(0) + P(sent)}
    return _evl(1, 0, alive, ex)


def _bomb_n(pair):
    f = pair.func(0x100031e0, '?Action@EvLaunchBomb@@UAEXM@Z')
    name_static(pair, 'EvLaunchBomb_cosMax_guard', 0x100061b8, f)
    name_static(pair, 'EvLaunchBomb_cosMax', 0x100061b4, f)
    return [_bomb(), _bomb(True, 0)]


acase('EvLaunchBomb::Action', 'eventcamera', 0x100031e0, '?Action@EvLaunchBomb@@UAEXM@Z', 'void', 'UI-38', _bomb_n,
      trig([('the event camera deleted: m_pEventCamera becomes 0 (1.4b kept the freed camera for the bomb\'s '
             'Message)', _bomb(False, 0), lambda r, o: returned(r) and wint(r, obj(0) + 0x48) == 0 and
             not _msgs(r))]),
      'trigger: m_pEventCamera is refreshed from m_CamRef, 0 once the camera is deleted', module=MOD,
      pops=EVL_POPS, own_reads=EVL_OWN + [(obj(0) + 0x4c, obj(0) + 0x58), (obj(0) + 0x78, obj(0) + 0x84)])


# --------------------------------------------------------------------------- SH3A-15: no Multiplayer.Master (the act not loaded)
GRC = 'imp:Kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
GMM = '?GetMultiplayerMaster@@YAPAUIMultiplayerSession@@XZ'
MP_CLS, MP_INST, MP_SESS, MP_STATE, MP_PLAYER = obj(0x20), obj(0x22), obj(0x24), obj(0x26), obj(0x28)


def mp(master=True, mode=0, rets=None):
    """(overlays, rets) of GetMultiplayerMaster's chain: GetRuntimeClass("Multiplayer.Master") answers MP_CLS (or
    0: the act not loaded), its CreateInstance (slot 5) MP_INST, whose Message (slot 3) answers the session MP_SESS
    (vtable obj(0x25): GetState slot 15 -> MP_STATE, GetMode slot 31 -> mode, SetHost slot 32); the state's vtable
    obj(0x27): FindPlayer slot 13 / GetLocalPlayer slot 14 -> MP_PLAYER (m_id +0x2c = 3), Command slot 4."""
    ov = {MP_CLS: P(obj(0x21)), MP_INST: P(obj(0x23)), MP_SESS: P(obj(0x25)), MP_STATE: P(obj(0x27)),
          MP_PLAYER + 0x2c: b'\x03'}
    for v in (0x21, 0x23, 0x25, 0x27):
        ov.update(fake_vtable(obj(v), 34))
    r = {GRC: MP_CLS if master else 0, slot(obj(0x21), 5): MP_INST, slot(obj(0x23), 3): MP_SESS,
         slot(obj(0x25), 15): MP_STATE, slot(obj(0x25), 31): mode, slot(obj(0x27), 13): MP_PLAYER,
         slot(obj(0x27), 14): MP_PLAYER}
    r.update(rets or {})
    return ov, r


MP_POPS = {obj(0x21) + 0x800 + 16 * 5: 12, obj(0x23) + 0x800 + 16 * 3: 12, obj(0x25) + 0x800 + 16 * 32: 4,
           obj(0x27) + 0x800 + 16 * 13: 8, obj(0x27) + 0x800 + 16 * 4: 8}


def _quiet_gmm(on, val=MP_SESS):
    """Our fix's extra GetMultiplayerMaster() (the NULL test before the use: Enabled=1 only) as an intrinsic answering
    val, kept out of the trace."""
    import emucheck
    if on:
        emucheck.INTRINSICS[GMM] = b'\xb8' + P(val) + b'\xc3'
        emucheck.SILENT.add(GMM)
    else:
        emucheck.INTRINSICS.pop(GMM, None)
        emucheck.SILENT.discard(GMM)


SIDNET_ASSIGN = 'imp:MessageNet.dll!??4SIDNet@MsgNet@@QAEAAU01@ABU01@@Z'
# 1.4b's out-of-line SIDNet::operator= (ours inline): mov eax,[esp+4]; mov dx,[eax]; mov [ecx],dx; mov dl,[eax+2];
# mov [ecx+2],dl; mov eax,ecx; ret 4
SIDNET_CODE = bytes.fromhex('8b442404668b10668911 8a5002 885102 8bc1 c20400'.replace(' ', ''))


MSGR = 'imp:MessageNet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'


def _chat(send, master=True):
    """CNetChat::AddText(text obj(1) "hi", send, 2.5): this (the IMessage base) obj(0) + 0x68."""
    ov, r = mp(master)
    ov.update({obj(1): b'hi\0', obj(0) + 0x68 - 4: b'\x01\x02\x03\0', obj(0x2a): P(obj(0x2b))})
    ov.update(fake_vtable(obj(0x2b), 4))
    r[MSGR] = obj(0x2a)
    return regs(ecx=obj(0) + 0x68), [obj(1), send, f32_(2.5)] + [0] * 9, ov, r


def _chat_n():
    import emucheck
    emucheck.INTRINSICS[SIDNET_ASSIGN] = SIDNET_CODE
    emucheck.SILENT.add(SIDNET_ASSIGN)
    _quiet_gmm(True)
    return [_chat(1)]


def _chat_t():
    _quiet_gmm(True, 0)
    return _chat(1, False)


def _chat_clean():
    import emucheck
    _quiet_gmm(False)
    emucheck.INTRINSICS.pop(SIDNET_ASSIGN, None)
    emucheck.SILENT.discard(SIDNET_ASSIGN)


acase('CNetChat::AddText', 'sh3exe', 0x004af830, '?AddText@CNetChat@@UAEHPBD_NM@Z', 'int', 'SH3A-15', _chat_n,
      then(trig([('send without Multiplayer.Master (the act not loaded): -1, nothing posted (1.4b: a call through '
                  'NULL)', _chat_t,
                  lambda r, o: returned(r) and r['regs']['eax'] == M and not calls_to(r, 'GetDefaultMessenger'))]),
           _chat_clean),
      'trigger: no Multiplayer.Master: the chat line is not sent', module=MOD,
      pops={**MP_POPS, obj(0x2b) + 0x800 + 16: 12}, own_reads=[(0x0051d7cc, 0x0051d7d0)])     # (1.4b's IAT slot of SIDNet::operator=)


def _chatrx(master=True, player=True):
    """CNetChat::OnReceive: this (the IMessage base) obj(0) + 0x68; FindPlayer answers MP_PLAYER or 0."""
    ov, r = mp(master, 0, {slot(obj(0x27), 13): MP_PLAYER if player else 0})
    ov[obj(0) + 0x68 + 0x2c] = b'hi\0'
    return regs(ecx=obj(0) + 0x68), [obj(1)] + [0] * 11, ov, r


def _chatrx_n():
    _quiet_gmm(True)
    return [_chatrx(), _chatrx(True, False)]


acase('CNetChat::OnReceive', 'sh3exe', 0x004afc00, '?OnReceive@CNetChat@@UAE_NPAVIMessenger@MsgNet@@@Z', 'bool',
      'SH3A-15', _chatrx_n,
      then(trig([('a chat message without Multiplayer.Master: shown without a player name (1.4b: GetState through '
                  'NULL)', _chatrx(False), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and
                  len(calls_to(r, 'AddLine')) == 1 and not calls_to(r, slot(obj(0x25), 15)))]), lambda: _quiet_gmm(False)),
      'trigger: no Multiplayer.Master: as without a state', module=MOD, pops=MP_POPS)


# --------------------------------------------------------------------------- MIS-14: a destroyed unit's side outside 0..2
GLT = '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z'
DU_CTOR = '??0CDestroyedUnit@@QAE@PAD0HHHPAMU_SYSTEMTIME@@@Z'
ENGALLOC = 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _quiet_alloc(on, val=obj(1)):
    """EngAlloc answering val without a trace (its __LINE__ argument differs: the source lines moved)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[ENGALLOC] = b'\xb8' + P(val) + b'\xc3'
        emucheck.SILENT.add(ENGALLOC)
    else:
        emucheck.INTRINSICS.pop(ENGALLOC, None)
        emucheck.SILENT.discard(ENGALLOC)


def _du_tally_ok(r, side):
    """the count +1, and no tally write (m_nTonnage[3] +8, m_nUnits[3] +0x14 and beyond) for a bad side."""
    return returned(r) and wint(r, obj(0) + 4) == 8 and not any(obj(0) + 8 <= a < obj(0) + 0x40 for a in r['writes'])


def _duadd(side):
    """CDestroyedUnits::Add(unit obj(1)): this obj(0) (m_nCount +4 = 7, the tallies after it, 0x20 bytes of 0x11
    beyond), the unit's tonnage +0x14 = 5000, side +0x1c; GetListTail answers obj(2)."""
    ov = {obj(0) + 4: P(7) + bytes(24) + b'\x11' * 32, obj(1) + 0x14: P(5000), obj(1) + 0x1c: P(side)}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {GLT: obj(2)}


acase('CDestroyedUnits::Add(unit)', 'sh3exe', 0x004c8200, '?Add@CDestroyedUnits@@QAEPAUCDestroyedUnit@@PAU2@@Z', 'ptr',
      'MIS-14', lambda pair: (name_func(pair, 0x004b7950, GLT), [_duadd(s) for s in (0, 1, 2)])[-1],
      trig([('side %d: listed and counted, no tally write (1.4b: m_nTonnage[%d] / m_nUnits[%d] out of bounds)'
             % (s, s, s), _duadd(s), lambda r, o: _du_tally_ok(r, 0) and r['regs']['eax'] == obj(1))
            for s in (3, 7, M)]),
      'trigger: a side outside 0..2 is listed but not tallied', module=MOD)


def _duadd2(side):
    """CDestroyedUnits::Add(name, cls, 5000, type 3, side, pos, st): operator new answers obj(1), the ctor a stub."""
    ov = {obj(0) + 4: P(7) + bytes(24) + b'\x11' * 32}
    return regs(ecx=obj(0)), [obj(5), obj(6), 5000, 3, side, obj(7)] + [0] * 6, ov, {GLT: obj(2), DU_CTOR: obj(1)}


acase('CDestroyedUnits::Add(fields)', 'sh3exe', 0x004c83b0,
      '?Add@CDestroyedUnits@@QAEPAUCDestroyedUnit@@PAD0HHHPAMU_SYSTEMTIME@@@Z', 'ptr', 'MIS-14',
      lambda pair: (name_func(pair, 0x004b7950, GLT), name_func(pair, 0x004c8250, DU_CTOR), _quiet_alloc(True),
                    [_duadd2(s) for s in (0, 1, 2)])[-1],
      then(trig([('side %d: listed and counted, no tally write' % s, _duadd2(s),
                  lambda r, o: _du_tally_ok(r, 0) and r['regs']['eax'] == obj(1)) for s in (3, M)]),
           lambda: _quiet_alloc(False)),
      'trigger: a side outside 0..2 is listed but not tallied', module=MOD)


TVEC_UNIT = '??0?$TVector@PAVCUnit@@@@QAE@J@Z'
DTP = '?DistanceToPlayer@CMisUnitsConfig@@QAENPAVCUnit@@@Z'
AIR_FUNCS = ((0x004bed20, '?IsAirWatchDark@@YAHPAVCMisUnitsConfig@@@Z'),
             (0x004bed70, '?GetAirBaseSide@@YAHPAVCMisUnitsConfig@@@Z'), (0x004b9c20, DTP))


def _air(side, typ=407, in_group=False):
    """CMisUnitsConfig::UpdateAirStrikes on a step that runs: this obj(0) (m_bServer +0x2c2c, m_nAirTimer +0x24 = 1,
    the mission window +0x14 / +0x18 = 5 / 5); g_pSim obj(1) -> m_mission +0x7e4 = obj(2) (fog +0x275c 0, units +0x27b0
    / +0x27b4, groups +0x27a0 / +0x27a4); one unit obj(4) (window +0xa4..+0xb0 = 0 0 10 10, type +0x4c, side +0x5c, not
    persistent), in the units list or as the leader (+0x34) of a group obj(6) (units +0x28 / +0x2c); no air base, so
    the step ends after the scan."""
    ov = {obj(0) + 0x2c2c: b'\x01', obj(0) + 0x14: P(5) * 2, obj(0) + 0x24: P(1), obj(1) + 0x7e4: P(obj(2)),
          obj(2) + 0x275c: P(0), obj(2) + 0x27a0: P(obj(7)) + P(1 if in_group else 0), obj(2) + 0x27b0: P(obj(3)) +
          P(0 if in_group else 1), obj(3): P(obj(4)), obj(7): P(obj(6)), obj(6) + 0x28: P(obj(8)) + P(1),
          obj(6) + 0x34: P(obj(4)), obj(8): P(obj(4)), obj(4) + 0x4c: P(typ), obj(4) + 0x5c: P(side),
          obj(4) + 0xa4: P(0) * 2 + P(10) * 2 + b'\0\0\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {DTP: 0}, [GSIM + (P(obj(1)),)]


def _air_n(pair):
    for va, sym in AIR_FUNCS:
        name_func(pair, va, sym)
    _quiet_alloc(True, obj(0x30))
    return [_air(s, t, g) for s in (0, 1, 2) for t in (407, 0x12c) for g in (False, True)]


acase('CMisUnitsConfig::UpdateAirStrikes', 'sh3exe', 0x004bf4d0, '?UpdateAirStrikes@CMisUnitsConfig@@QAEXXZ', 'void',
      'MIS-14', _air_n,
      then(trig([('a submarine of side %d (%s): skipped, no DistanceToPlayer for nearestSub[%d] (1.4b: an '
                  'out-of-bounds stack slot)' % (s, 'a group leader' if g else 'the units list', s), _air(s, 407, g),
                  lambda r, o: returned(r) and not calls_to(r, 'DistanceToPlayer') and calls_to(o, 'DistanceToPlayer'))
                 for s in (3, 9) for g in (False, True)]), lambda: _quiet_alloc(False)),
      'trigger: a unit whose side is outside 0..2 is left out of the air-strike scan', module=MOD,
      follow=[(0x004bc3c0, TVEC_UNIT)], own_reads=[(obj(4) + 0x5c, obj(4) + 0x60)])     # (the fix's side test)


# --------------------------------------------------------------------------- SH3A-37: DrawValue / DrawClock cut to buf[32]
MENUFONTS = (0x00544998, '?g_pMenuFonts@@3PAVCMenuFontList@@A')
STABCOPY = '?StabCopy@@YAPADPADPBDI@Z'
FONT = obj(0x10)


def _sprintf_a(n):
    """sprintf writing n 'A's and the terminator to its buffer, answering n (the formatted text's length)."""
    return bytes([0x57, 0x8b, 0x7c, 0x24, 0x08, 0xb9]) + P(n) + bytes([0xb0, 0x41, 0xf3, 0xaa, 0xc6, 0x07, 0x00, 0x5f,
                                                                      0xb8]) + P(n) + b'\xc3'


def _set_crt(name, code):
    import emucheck
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        if code is None:
            emucheck.INTRINSICS.pop('imp:%s!%s' % (dll, name), None)
        else:
            emucheck.INTRINSICS['imp:%s!%s' % (dll, name)] = code


def _fonts():
    """g_pMenuFonts obj(0x11): 8 fonts (+0), the array +8 = obj(0x12) whose [7] is FONT (vtable obj(0x13): Render
    slot 2, 14 arguments)."""
    ov = {obj(0x11): P(8) + P(0) + P(obj(0x12)), obj(0x12) + 0x1c: P(FONT), FONT: P(obj(0x13))}
    ov.update(fake_vtable(obj(0x13), 4))
    return ov, [MENUFONTS + (P(obj(0x11)),)]


def _render_text(r):
    c = calls_to(r, slot(obj(0x13), 2))
    return c[0].get('deref', {}).get(5) if c else None


def _dval(precision, flags=0):
    ov, data = _fonts()
    return regs(), [obj(1), f32_(3.5), f32_(10.0), f32_(20.0), 0xffffffff, flags, obj(2), precision] + [0] * 4, ov, \
        {}, data


def _dval_n():
    import emucheck
    emucheck.DEREF = 6
    _set_crt('sprintf', _sprintf_a(5))
    return [_dval(2, fl) for fl in (0, 1, 2, 4, 8)]


def _dval_t(n, precision):
    """n 'A's from sprintf (DEREF 40: the drawn text's bytes), or with n None a sprintf stub (its arguments
    recorded)."""
    def inp():
        import emucheck
        emucheck.DEREF = 40
        _set_crt('sprintf', _sprintf_a(n) if n else None)
        return _dval(precision)
    return inp


def _dval_clean():
    import emucheck
    emucheck.DEREF = 0
    _set_crt('sprintf', None)


acase('DrawValue', 'sh3exe', 0x00448830, '?DrawValue@@YAXPAUsCamera@@MMMIIPADH@Z', 'void', 'SH3A-37', _dval_n,
      then(trig([('a 40-character value: the text drawn is cut to 31 characters (1.4b: sprintf past buf[32])',
                  _dval_t(40, 2), lambda r, o: returned(r) and _render_text(r) is not None and
                  _render_text(r)[:32] == b'A' * 31 + b'\0'),
                 ('precision 50: sprintf gets 20 (StabClamp)', _dval_t(None, 50), lambda r, o: returned(r) and
                  any(c['args'][2:3] == [20] for c in calls_to(r, 'sprintf'))),
                 ('precision -3: sprintf gets 0', _dval_t(None, M - 2), lambda r, o: returned(r) and
                  any(c['args'][2:3] == [0] for c in calls_to(r, 'sprintf')))]), _dval_clean),
      'trigger: the formatted value is cut to buf[32], its precision clamped to 0..20', module=MOD,
      follow=[(None, STABCOPY)], pops={obj(0x13) + 0x800 + 32: 56})


GETSTR = '?GetString@CMenuStrings@@UAEPADH@Z'


def _quiet_getstr(val):
    """CMenuStrings::GetString answering val without a trace (ours asks twice: the NULL test, then the copy)."""
    import emucheck
    if val is None:
        emucheck.INTRINSICS.pop(GETSTR, None)
        emucheck.SILENT.discard(GETSTR)
    else:
        emucheck.INTRINSICS[GETSTR] = b'\xb8' + P(val) + b'\xc2\x04\x00'
        emucheck.SILENT.add(GETSTR)


def _dclock(seconds, text=b'Unknown\0'):
    ov, data = _fonts()
    ov[obj(3)] = text
    return regs(), [obj(1), seconds, f32_(10.0), f32_(20.0), 0xffffffff, 0] + [0] * 6, ov, {}, data


def _dclock_n(pair):
    import emucheck
    name_func(pair, 0x004ca800, GETSTR)
    emucheck.DEREF = 8
    crt_real()
    _set_crt('sprintf', _sprintf_a(5))
    _quiet_getstr(obj(3))
    return [_dclock(s) for s in (0, 6000, M)] + [_dclock(s) for s in (1, 75, 5998)]


def _dclock_t(text, val=obj(3)):
    def inp():
        import emucheck
        emucheck.DEREF = 40
        _quiet_getstr(val)
        return _dclock(0, text)
    return inp


def _dclock_clean():
    _dval_clean()
    _quiet_getstr(None)
    for n in ('strncpy', 'strcpy', 'strlen'):
        _set_crt(n, None)


acase('DrawClock', 'sh3exe', 0x00448900, '?DrawClock@@YAXPAUsCamera@@HMMII@Z', 'void', 'SH3A-37', _dclock_n,
      then(trig([('a 40-character translation of string 0x7fe: cut to 31 characters (1.4b: strcpy past buf[32])',
                  _dclock_t(b'B' * 40 + b'\0'), lambda r, o: returned(r) and _render_text(r) is not None and
                  _render_text(r)[:32] == b'B' * 31 + b'\0'),
                 ('string 0x7fe missing (NULL): an empty text (1.4b: strcpy from NULL)', _dclock_t(b'', 0),
                  lambda r, o: returned(r) and _render_text(r) is not None and _render_text(r)[:1] == b'\0')]),
           _dclock_clean),
      'trigger: string 0x7fe is cut to buf[32], a missing one drawn empty', module=MOD,
      follow=[(None, STABCOPY)], pops={obj(0x13) + 0x800 + 32: 56})


CONSOLE_FUNCS = ((0x0050f660, '?PopContext@SH3Commands@@SAGXZ'), (0x00403f90, '?StopTime@@YAX_N0@Z'),
                 (0x004ceb50, '?Refresh@MenuPage@@UAEXXZ'), (0x004ca420, '?RestoreModal@CMenuInput@@QAEXXZ'),
                 (0x004ca090, '?ShowSystemCursor@CMenuInput@@QAE_N_N@Z'))


def _conref(pushed, cursor=1):
    """CPageConsole::Refresh: this obj(0) (vtable obj(1): Show slot 13), m_systemCursor +0x118, ours' m_stabPushed
    +0x119."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x118: bytes([cursor, pushed])}
    ov.update(fake_vtable(obj(1), 16))
    return regs(ecx=obj(0)), [0] * 12, ov


STABPUSHED = 'CPageConsole::m_stabPushed (test object)'


def _conref_n(pair):
    for va, sym in CONSOLE_FUNCS:
        name_func(pair, va, sym)
    # m_stabPushed is our member only (bookkeeping the fix reads): its clearing is not compared (own_statics resolves
    # names through our side's name table, so the test object's byte gets a name there)
    pair.new.by_name[STABPUSHED] = obj(0) + 0x119
    return [_conref(1), _conref(1, 0)]


acase('CPageConsole::Refresh', 'sh3exe', 0x00478ed0, '?Refresh@CPageConsole@@UAEXXZ', 'void', 'SH3A-37', _conref_n,
      trig([('a Refresh without the "Console" context pushed by ResetAlpha (m_stabPushed false): no PopContext (1.4b '
             'popped another page\'s command context)', _conref(0),
             lambda r, o: returned(r) and not calls_to(r, 'PopContext') and calls_to(o, 'PopContext') and
             written(r, obj(0) + 0x119, 1) in (None, b'\0', [0])),
            ('pushed: popped once, m_stabPushed cleared', _conref(1),
             lambda r, o: returned(r) and len(calls_to(r, 'PopContext')) == 1 and r['writes'].get(obj(0) + 0x119, 0)
             == 0)]),
      'trigger: the console pops the "Console" command context only when its ResetAlpha pushed it', module=MOD,
      pops={obj(1) + 0x800 + 16 * 13: 12}, own_reads=[(obj(0) + 0x119, obj(0) + 0x11a)], own_statics=[STABPUSHED])


# --------------------------------------------------------------------------- MIS-07: a nameless trigger / unit / group is no match
S_A, S_B = obj(5), obj(6)
NAME_OV = {S_A: b'Type2C\0', S_B: b'Other\0'}


def _ctrig(arg, cls, name=0, trig_off=(0x1c, 0x20, 0x24, 0x28), count=0, need=1, done=0):
    """a CCountTrigger obj(1) (m_bTriggered, m_nArg, m_nArg2, m_nCount at trig_off) and a CDestroyedUnit obj(2)
    (m_pszName +0xc, m_pszClass +0x10), this obj(0)."""
    t, a, n, c = trig_off
    ov = dict(NAME_OV)
    ov.update({obj(1) + t: bytes([done]), obj(1) + a: P(arg), obj(1) + n: P(need), obj(1) + c: P(count),
               obj(2) + 0xc: P(name) + P(cls)})
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, ov


acase('CMisUnitsConfig::CheckNameTrigger', 'sh3exe', 0x004b5580,
      '?CheckNameTrigger@CMisUnitsConfig@@QAEXPAVCCountTrigger@@PAUCDestroyedUnit@@@Z', 'void', 'MIS-07',
      lambda: [_ctrig(S_A, S_A), _ctrig(S_A, S_B), _ctrig(S_A, S_A, 0, count=1, need=3), _ctrig(S_B, S_A, done=1)],
      trig([('a unit without a class: no match, no fault (1.4b: strcmp of NULL)', _ctrig(S_A, 0, need=5),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x28, 4)),
            ('a trigger without its class name: no match', _ctrig(0, S_A, need=5),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x28, 4))]),
      'trigger: a NULL class on either side is no match', module=MOD)

acase('CMisUnitsConfig::CheckGroupTrigger', 'sh3exe', 0x004b55e0,
      '?CheckGroupTrigger@CMisUnitsConfig@@QAEXPAVCCountTrigger@@PAUCDestroyedUnit@@@Z', 'void', 'MIS-07',
      lambda: [_ctrig(S_A, 0, S_A), _ctrig(S_A, 0, S_B), _ctrig(S_A, 0, 0, done=1)],
      trig([('a unit without a name: no match, no fault', _ctrig(S_A, 0, 0),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x1c, 1)),
            ('a trigger without its group name: no match', _ctrig(0, 0, S_A),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x1c, 1))]),
      'trigger: a NULL name on either side is no match', module=MOD)


def _nobj(arg, cls, state=0, count=0, need=1):
    """a CDestroyObjective obj(1): m_nState +0x1c and +0x20 (done), m_nArg +0x28, m_nNeed +0x2c, m_nCount +0x30."""
    ov = dict(NAME_OV)
    ov.update({obj(1) + 0x1c: P(state) + P(0), obj(1) + 0x28: P(arg) + P(need) + P(count), obj(2) + 0x10: P(cls)})
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, ov


acase('CMisUnitsConfig::UpdateNamedObjective', 'sh3exe', 0x004b5900,
      '?UpdateNamedObjective@CMisUnitsConfig@@QAEXPAVCDestroyObjective@@PAUCDestroyedUnit@@@Z', 'void', 'MIS-07',
      lambda: [_nobj(S_A, S_A), _nobj(S_A, S_B), _nobj(S_A, S_A, 0, 0, 2), _nobj(S_A, S_A, 2)],
      trig([('a unit without a class: no count, no fault', _nobj(S_A, 0, need=5),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x30, 4)),
            ('an objective without its class name: no count', _nobj(0, S_A, need=5),
             lambda r, o: returned(r) and not written(r, obj(1) + 0x30, 4))]),
      'trigger: a NULL class on either side is no match', module=MOD)


FGBN = '?FindGroupByName@CMission@@QAEPAVCUnitGroup@@PBD@Z'
GFUBN = '?FindUnitByName@CUnitGroup@@QAEPAVCUnit@@PBD@Z'
GRP, U1, U2 = obj(10), obj(11), obj(12)


def _mission(gname=S_A, uname1=S_B, uname2=S_A, grp_units=True):
    """CMission obj(0): groups +0x27a0 / +0x27a4 = [GRP] (name +0x20, units +0x28 / +0x2c = [U1, U2] or none), units
    +0x27b0 / +0x27b4 = [U1, U2] (name +0x58)."""
    ov = dict(NAME_OV)
    ov.update({obj(0) + 0x27a0: P(obj(3)) + P(1), obj(0) + 0x27b0: P(obj(4)) + P(2), obj(3): P(GRP),
               obj(4): P(U1) + P(U2), GRP + 0x20: P(gname), GRP + 0x28: P(obj(4)) + P(2 if grp_units else 0),
               U1 + 0x58: P(uname1), U2 + 0x58: P(uname2)})
    return ov


def _fgbn(name, **kw):
    return regs(ecx=obj(0)), [name] + [0] * 11, _mission(**kw)


acase('CMission::FindGroupByName', 'simdata', 0x100077e0, FGBN, 'ptr', 'MIS-07',
      lambda: [_fgbn(S_A), _fgbn(S_B), _fgbn(S_A, gname=S_B)],
      trig([('a group without a name (a RndGroup without GroupName): skipped, no fault', _fgbn(S_A, gname=0),
             lambda r, o: returned(r) and r['regs']['eax'] == 0),
            ('no name asked: 0', _fgbn(0), lambda r, o: returned(r) and r['regs']['eax'] == 0)]),
      'trigger: a NULL name on either side is no match', module=MOD)


def _fubn(name, group, **kw):
    return regs(ecx=obj(0)), [name, group] + [0] * 10, _mission(**kw)


acase('CMission::FindUnitByName', 'simdata', 0x10007860, '?FindUnitByName@CMission@@QAEPAVCUnit@@PBD0@Z', 'ptr',
      'MIS-07', lambda: [_fubn(S_A, 0), _fubn(S_B, 0), _fubn(S_A, S_A), _fubn(S_B, S_B), _fubn(0, 0)],
      trig([('a nameless unit before the one asked for: skipped, the named one found', _fubn(S_A, 0, uname1=0),
             lambda r, o: returned(r) and r['regs']['eax'] == U2),
            ('in a group with a nameless unit', _fubn(S_A, S_A, uname1=0),
             lambda r, o: returned(r) and r['regs']['eax'] == U2)]),
      'trigger: a nameless unit is no match', module=MOD,
      follow=[(0x100077e0, FGBN), (0x10018540, GFUBN)])

acase('CMission::FindUnitByNameInMission', 'simdata', 0x10007910,
      '?FindUnitByNameInMission@CMission@@QAEPAVCUnit@@PBD@Z', 'ptr', 'MIS-07',
      lambda: [_fgbn(S_A), _fgbn(S_B), _fgbn(obj(7)), _fgbn(0)],
      trig([('a nameless unit before the one asked for: skipped', _fgbn(S_A, uname1=0),
             lambda r, o: returned(r) and r['regs']['eax'] == U2),
            ('all nameless, the group scan too: 0', _fgbn(S_A, uname1=0, uname2=0),
             lambda r, o: returned(r) and r['regs']['eax'] == 0)]),
      'trigger: a nameless unit is no match', module=MOD, follow=[(0x10018540, GFUBN)])


def _grp(name=0, leader=S_A, u1=S_B, u2=S_A):
    """CUnitGroup GRP: units +0x28 / +0x2c = [U1, U2], m_pLeader +0x34, m_pszLeaderName +0x38."""
    ov = _mission(uname1=u1, uname2=u2)
    ov[GRP + 0x34] = P(obj(9)) + P(leader)
    return regs(ecx=GRP), [name] + [0] * 11, ov


acase('CUnitGroup::FindUnitByName', 'simdata', 0x10018540, GFUBN, 'ptr', 'MIS-07',
      lambda: [_grp(S_A), _grp(S_B), _grp(obj(7)), _grp(0)],
      trig([('a nameless unit: skipped', _grp(S_A, u1=0), lambda r, o: returned(r) and r['regs']['eax'] == U2)]),
      'trigger: a nameless unit is no match', module=MOD)

acase('CUnitGroup::UpdateUnitsReferences', 'simdata', 0x100185d0, '?UpdateUnitsReferences@CUnitGroup@@QAEXXZ', 'void',
      'MIS-07', lambda: [_grp(), _grp(leader=S_B), _grp(leader=obj(7))],
      trig([('no CommandUnitName: the leader stays 0, no fault', _grp(leader=0),
             lambda r, o: returned(r) and wint(r, GRP + 0x34) == 0),
            ('a nameless unit: skipped, the named leader found', _grp(u1=0),
             lambda r, o: returned(r) and wint(r, GRP + 0x34) == U2)]),
      'trigger: a NULL leader name or unit name is no match', module=MOD)


def _fbn(vec, key, name, n1=S_B, n2=S_A):
    """CMission obj(0)'s vector at vec (data, size) = [obj(11), obj(12)], their name key at +key."""
    ov = dict(NAME_OV)
    ov.update({obj(0) + vec: P(obj(4)) + P(2), obj(4): P(U1) + P(U2), U1 + key: P(n1), U2 + key: P(n2)})
    return regs(ecx=obj(0)), [name] + [0] * 11, ov


for _ova, _cls, _vec, _key in ((0x100079d0, 'MapZone', 0x27e0, 0x20), (0x10007a60, 'MapNote', 0x27d0, 0x20),
                               (0x10007af0, 'RndGroup', 0x27c0, 0x50), (0x10007b80, 'Trigger', 0x2800, 0x14),
                               (0x10007c10, 'Objective', 0x27f0, 0x14), (0x10007ca0, 'Event', 0x2810, 0x14)):
    _ret = {'MapZone': 'CMapZone', 'MapNote': 'CMapNote', 'RndGroup': 'CRandomUnitGroup'}.get(_cls, 'C' + _cls)
    acase('CMission::Find%sByName' % _cls, 'simdata', _ova, '?Find%sByName@CMission@@QAEPAV%s@@PBD@Z' % (_cls, _ret),
          'ptr', 'MIS-07',
          (lambda v, k: lambda: [_fbn(v, k, S_A), _fbn(v, k, S_B), _fbn(v, k, obj(7)), _fbn(v, k, 0)])(_vec, _key),
          trig([('an element without its name key: skipped, the named one found', _fbn(_vec, _key, S_A, 0),
                 lambda r, o: returned(r) and r['regs']['eax'] == U2),
                ('none named: 0', _fbn(_vec, _key, S_A, 0, 0), lambda r, o: returned(r) and r['regs']['eax'] == 0)]),
          'trigger: an element without its name key is no match', module=MOD)


# --------------------------------------------------------------------------- GB-03: the host's option bytes / a peer's side as table indexes
FORMATROW = ('?FormatRow@CNetSessionModel@@UAEXPAUCNetPlayerInfo@@AAV?$basic_string@DU?$char_traits@D@std@@V?$allocato'
             'r@D@2@@std@@@Z')


STR_ASSIGN = 'imp:msvcp71.dll!??4?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV01@PBD@Z'


def _str_assign(on):
    """std::string::operator=(const char*) (msvcp71, not emulated): returns this."""
    import emucheck
    if on:
        emucheck.INTRINSICS[STR_ASSIGN] = b'\x8b\xc1\xc2\x04\x00'
    else:
        emucheck.INTRINSICS.pop(STR_ASSIGN, None)


def _frow(side):
    """FormatRow(p obj(1): m_side +0x20 (signed byte), m_ready +0x22, m_ping +0x28; text obj(2)): this obj(0)."""
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, {obj(1) + 0x20: bytes([side & 0xff, 0, 1]),
                                                            obj(1) + 0x28: P(5)}


def _getstr_args(r):
    return [c['args'][0] for c in calls_to(r, 'GetString')]


def _frow_trigger(pair, f):
    out = []
    for side, like in ((3, 2), (5, 2), (0x7f, 2), (-1, 0), (-100, 0)):
        o, r = run2(pair, f, _frow(side))
        ok_like, _ = run2(pair, f, _frow(like))
        out.append(('side %d: the string of side %d (1.4b: the 3-entry table read at %d)' % (side, like, side),
                    returned(r) and _getstr_args(r) == _getstr_args(ok_like) and len(_getstr_args(r)) == 1))
    return out


acase('CNetSessionModel::FormatRow', 'sh3exe', 0x004850d0, FORMATROW, 'void', 'GB-03',
      lambda pair: (name_func(pair, 0x004ca800, GETSTR), _str_assign(True), [_frow(s) for s in (0, 1, 2)])[-1],
      then(_frow_trigger, lambda: _str_assign(False)),
      'trigger: a peer\'s side outside 0..2 is clamped for the side name', module=MOD)


def _uinfo(o0, o1, o4):
    """CPageNetSession::UpdateInfo(true): this obj(0) (m_info +0x340); g_pGame obj(1): m_net +0x10c (options +0x40 /
    +0x41 / +0x44, m_sessionType +0x3c = 0: the mission file name)."""
    ov = {obj(1) + 0x10c + 0x3c: b'\0', obj(1) + 0x10c + 0x40: bytes([o0 & 0xff, o1 & 0xff, 0, 0, o4 & 0xff])}
    return regs(ecx=obj(0)), [1] + [0] * 11, ov, {}, [G_PGAME + (P(obj(1)),)]


def _uinfo_trigger(pair, f):
    out = []
    for opts, like, what in (((5, 0, 0), (0, 0, 0), 'm_options[0] 5'), ((0x80, 0, 0), (0, 0, 0), 'm_options[0] 0x80'),
                             ((0, 2, 0), (0, 0, 0), 'm_options[1] 2'), ((0, 0, 7), (0, 0, 0), 'm_options[4] 7'),
                             ((0, 0xff, 0xff), (0, 0, 0), 'm_options[1] / [4] 0xff')):
        o, r = run2(pair, f, _uinfo(*opts))
        _, k = run2(pair, f, _uinfo(*like))
        out.append(('%s: the strings of the 0 entries (1.4b: a table read out of range)' % what,
                    returned(r) and _getstr_args(r) == _getstr_args(k)))
    return out


acase('CPageNetSession::UpdateInfo', 'sh3exe', 0x004827c0, '?UpdateInfo@CPageNetSession@@QAEX_N@Z', 'void', 'GB-03',
      lambda pair: (name_func(pair, 0x004ca800, GETSTR), [_uinfo(a, b, c) for a in (0, 3) for b in (0, 1)
                                                         for c in (0, 1)])[-1], _uinfo_trigger,
      'trigger: the host\'s option bytes outside their tables give the first entry\'s string', module=MOD)


# --------------------------------------------------------------------------- SH3B-02: CPageReplay::LoadList empties the entry list first
RL_CLEAR = '?Clear@CReplayList@@QAEXXZ'


def _rlist(entries):
    """CPageReplay obj(0): m_listBox +0x11c = obj(1) (vtable obj(2): Clear slot 41; m_numItems +0x124 = 0), m_entries
    +0x120 (count, head: the entry obj(5) or none; obj(5)'s deleting dtor, vtable obj(6) slot 0, unlinks it)."""
    ov = {obj(0) + 0x11c: P(obj(1)) + P(entries) + P(obj(5) if entries else 0), obj(1): P(obj(2)),
          obj(1) + 0x124: P(0), obj(5): P(obj(6))}
    ov.update(fake_vtable(obj(2), 44))
    ov.update(fake_vtable(obj(6), 2))
    return regs(ecx=obj(0)), [0] * 12, ov


def _rlist_n(pair):
    import emucheck
    name_func(pair, 0x00470ae0, '?ScanDir@CPageReplay@@QAEXPBDHH@Z')
    # (obj(5)'s deleting destructor: mov dword [obj(0)+0x124], 0; ret 4 -- it unlinks itself)
    emucheck.INTRINSICS[slot(obj(6), 0)] = b'\xc7\x05' + P(obj(0) + 0x124) + P(0) + b'\xc2\x04\x00'
    return [_rlist(0)]


acase('CPageReplay::LoadList', 'sh3exe', 0x00470cb0, '?LoadList@CPageReplay@@QAEXXZ', 'void', 'SH3B-02', _rlist_n,
      then(trig([('a rescan with one entry listed (after a delete): the old entry deleted, the count 0 before the scan '
                  '(1.4b appended to it)', _rlist(1),
                  lambda r, o: returned(r) and wint(r, obj(0) + 0x120) == 0 and wint(r, obj(0) + 0x124) == 0 and
                  not written(o, obj(0) + 0x120, 4))]),
           lambda: __import__('emucheck').INTRINSICS.pop(slot(obj(6), 0), None)),
      'trigger: the replay list is emptied before the rescan', module=MOD, follow=[(None, RL_CLEAR)],
      pops={obj(2) + 0x800 + 16 * 41: 0}, own_reads=[(obj(0) + 0x120, obj(0) + 0x128)])


# --------------------------------------------------------------------------- SH3B-18: CPageMuseum::LoadSides frees the previous table
def _msides(prev):
    """CPageMuseum obj(0): m_sides +0x128 = prev; g_pGame obj(1) -> m_sim +0xd8 = obj(2) -> m_simData +0x7e8 = obj(3)
    (the countries vector +0x9c / +0xa0: none); EngAlloc answers obj(8)."""
    ov = {obj(0) + 0x128: P(prev), obj(1) + 0xd8: P(obj(2)), obj(2) + 0x7e8: P(obj(3)), obj(3) + 0x9c: P(obj(4)) + P(0)}
    return regs(ecx=obj(0)), [0] * 12, ov, {ENGALLOC: obj(8)}, [G_PGAME + (P(obj(1)),)]


acase('CPageMuseum::LoadSides', 'sh3exe', 0x00467480, '?LoadSides@CPageMuseum@@QAEXXZ', 'void', 'SH3B-18',
      lambda: [_msides(0)],
      trig([('a second visit: the previous table freed before the new one (1.4b leaked it)', _msides(obj(7)),
             lambda r, o: returned(r) and any(c['args'][:1] == [obj(7)] for c in calls_to(r, 'EngFree')) and
             wint(r, obj(0) + 0x128) == obj(8))]),
      'trigger: the previous visit\'s side table is freed', module=MOD,
      own_reads=[(obj(0) + 0x128, obj(0) + 0x12c)])     # (the fix's test of the old pointer)


# --------------------------------------------------------------------------- SH3B-52: grade / course strings cut to their rows
ACAD = (0x005fd314, '?g_AcademyResults@@3PAMA')


def _fcourse(text):
    """FillCourseNames: no exam taken (g_AcademyResults all -1: grade 0), string 0x582 (GetString, an intrinsic) at
    obj(3) = text; this obj(0): m_courseNames[5][50] at +0x1a4."""
    ov = {obj(3): text, obj(0) + 0x1a4: b'\x55' * 250}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [ACAD + (P(f32_(-1.0)) * 5,)]


def _fcourse_n(pair):
    name_func(pair, 0x004ca800, GETSTR)
    _quiet_getstr(obj(3))
    return [_fcourse(b'Exam passed\0'), _fcourse(b'\0')]


def _fc_t(text, val=obj(3)):
    def inp():
        _quiet_getstr(val)
        return _fcourse(text)
    return inp


acase('CPageNavalAcademy::FillCourseNames', 'sh3exe', 0x00466f00, '?FillCourseNames@CPageNavalAcademy@@QAEXXZ', 'void',
      'SH3B-52', _fcourse_n,
      then(trig([('a 70-character grade string: each row cut to 49 characters (1.4b: strcpy over the next rows and '
                  'past the table)', _fc_t(b'G' * 70 + b'\0'),
                  lambda r, o: returned(r) and all(written(r, obj(0) + 0x1a4 + 50 * i, 50) == b'G' * 49 + b'\0'
                                                   for i in range(5)) and
                  not any(obj(0) + 0x1a4 + 250 <= a < obj(0) + 0x300 for a in r['writes'])),
                 ('a missing string (NULL): empty rows (1.4b: strcpy from NULL)', _fc_t(b'', 0),
                  lambda r, o: returned(r) and all(written(r, obj(0) + 0x1a4 + 50 * i, 1) == b'\0' for i in range(5)))]),
           lambda: _quiet_getstr(None)),
      'trigger: the course strings are bounded to their 50-byte rows, a missing one empty', module=MOD,
      follow=[(None, STABCOPY)])


# --------------------------------------------------------------------------- A3-SIDE-01: the host leaving (MP-101's deferred disconnect)
CLI = obj(0) + 0xc


def _pleft(master, leaver=7):
    """CClient::OnReceive_PlayerLeft(leaver) on the interface at CLI = obj(0) + 0xc (the CClient obj(0): vtable obj(1),
    Disconnect slot 3): no barrier set (CLI + 0x1c + 0x2c * b), two players (CLI + 0xa4 + 0x20 * i: id word +0, m_bMaster
    +0x1c): 1 (this client) and 7 (the host when master), their count CLI + 0x1a4; m_bConnected CLI + 0x36c = 1,
    m_nReason left as it is."""
    ov = {obj(0): P(obj(1)), CLI + 0x1c: b'\0', CLI + 0x1c + 0x2c: b'\0', CLI + 0x1c + 0x58: b'\0',
          CLI + 0xa4: struct.pack('<H', 1) + bytes(30) + struct.pack('<H', 7) + bytes(26) + P(master),
          CLI + 0x1a4: P(2), CLI + 0x36c: b'\x01'}
    ov.update(fake_vtable(obj(1), 6))
    return regs(ecx=CLI), [leaver] + [0] * 11, ov


acase('CClient::OnReceive_PlayerLeft', 'multiplayer', 0x10001920, '?OnReceive_PlayerLeft@CClient@@UAEXG@Z', 'void',
      'A3-SIDE-01', lambda: [_pleft(0), _pleft(0, 3), _pleft(0, 1)],
      trig([('the host leaves: m_bConnected false for Action\'s disconnect with reason 5, nothing else (no Disconnect '
             'from inside the library callback, the reason not parked)', _pleft(1),
             lambda r, o: returned(r) and written(r, CLI + 0x36c, 1) == b'\0' and not calls_to(r, slot(obj(1), 3)) and
             calls_to(o, slot(obj(1), 3)) and set(r['writes']) - {CLI + 0x36c} <= set(o['writes']))]),
      # (its other writes, the player array, are 1.4b's: the reason is not among them)
      'trigger: the host leaving only marks the client disconnected (Action ends the session)', module=MOD)


def _cact(connected, reason):
    """CClient::Action on the CClient obj(0) (vtable obj(1): Disconnect slot 3): m_pClient +0xac = obj(2) (vtable obj(3):
    Process slot 2), m_bConnected +0x378, m_nReason +0x380."""
    ov = {obj(0): P(obj(1)), obj(0) + 0xac: P(obj(2)), obj(2): P(obj(3)), obj(0) + 0x378: bytes([connected]),
          obj(0) + 0x380: P(reason)}
    ov.update(fake_vtable(obj(1), 6))
    ov.update(fake_vtable(obj(3), 4))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov


acase('CClient::Action', 'multiplayer', 0x10002d30, '?Action@CClient@@UAEHM@Z', 'int', 'A3-SIDE-01',
      lambda: [_cact(0, 666), _cact(0, 3)],
      trig([('after the host left (m_bConnected false, the reason untouched 666): reason 5 ("Server closed", as 1.4b '
             'after its Disconnect) and the disconnect', _cact(0, 666),
             lambda r, o: returned(r) and wint(r, obj(0) + 0x380) == 5 and len(calls_to(r, slot(obj(1), 3))) == 1)]),
      'trigger: Action ends the session with reason 5 once OnReceive_PlayerLeft has marked it disconnected', module=MOD)


# --------------------------------------------------------------------------- A3-FIX-03: SdMusic's loader wait (30 s cut-off, the handle per object)
WFSO = 'imp:KERNEL32.dll!WaitForSingleObject'
CLOSEH = 'imp:KERNEL32.dll!CloseHandle'
SLEEP = 'imp:KERNEL32.dll!Sleep'


def _sdm_dtor(loaded, h=0, wait=0x102):
    """~SdMusic on obj(0): m_bLoaded +0x1a8, ours' m_StabLoad.h +0x1c4 = h (the loader thread), no states (+0x58 0),
    nothing loaded (+0x98 0); WaitForSingleObject answers wait (0x102: the loader still runs)."""
    ov = {obj(0) + 0x1a8: bytes([loaded]), obj(0) + 0x1c4: P(h), obj(0) + 0x58: P(0) + P(obj(3)), obj(0) + 0x98: P(0)}
    return regs(ecx=obj(0)), [0] * 12, ov, {WFSO: wait}


SDM_IAT = '(A3-FIX-03 test: our WaitForSingleObject IAT slot)'


def _sdm_n(pair):
    """(our loop loads the WaitForSingleObject IAT slot up front; 1.4b's slot at the same address is Sleep's, so
    own_reads cannot tell them apart: our read of it is left out like a switch test, through a pseudo switch entry
    that only the read filter uses; removed after the trigger)"""
    name_func(pair, 0x1000bb30, '??_7SdMusic@@6B@')
    pair.switch_vars[SDM_IAT] = set(ours(pair, '__imp__WaitForSingleObject@8'))
    return [_sdm_dtor(1)]


acase('SdMusic::~SdMusic', 'sh3sound', 0x10003e30, '??1SdMusic@@UAE@XZ', 'void', 'A3-FIX-03', _sdm_n,
      lambda pair, f: then(_sdm_trig, lambda: pair.switch_vars.pop(SDM_IAT, None))(pair, f),
      'trigger: the destructor waits for this object\'s own loader, at most 30 s', module=MOD,
      own_reads=[(obj(0) + 0x1c4, obj(0) + 0x1c8)])     # (m_StabLoad: ours)
_sdm_trig = trig([('a loader still reading: waits up to 2000 x 15 ms (30 s; 1.4b: 200, 3 s), then closes its handle',
             _sdm_dtor(0, obj(9)), lambda r, o: returned(r) and len(calls_to(r, 'Sleep')) == 2000 and
             len(calls_to(o, 'Sleep')) == 200 and any(c['args'][:1] == [obj(9)] for c in calls_to(r, 'CloseHandle'))),
            ('the loader ended (its handle signalled) without m_bLoaded: no wait', _sdm_dtor(0, obj(9), 0),
             lambda r, o: returned(r) and not calls_to(r, 'Sleep')),
            ('no loader thread for this object (a copy made during a load): no wait', _sdm_dtor(0, 0),
             lambda r, o: returned(r) and not calls_to(r, 'Sleep'))])


RAND32 = 'imp:Kernel.dll!?Random32@@YAIXZ'
CTHREAD = 'imp:KERNEL32.dll!CreateThread'


def _sdm_load(same, old_h=0):
    """SdMusic::StartLoad on obj(0): loaded (+0x1a8), state 0 of 1 (m_nStates +0x58, m_pStates +0x5c = obj(3): one
    0x4c-byte state, m_nTracks +0x44 = 1, m_pTracks +0x48 = obj(4), a 256-byte name 'music1'), m_nState +0x1ac = 0,
    the playing track m_pTrack +0x60 (its name +0x140) the same track or none; Random32 answers 0; CreateThread
    obj(9); ours' m_StabLoad.h +0x1c4 = old_h."""
    ov = {obj(0) + 0x1a8: b'\x01', obj(0) + 0x58: P(1) + P(obj(3)) + P(obj(6) if same else 0), obj(0) + 0x98: P(0),
          obj(0) + 0x1ac: P(0), obj(0) + 0x1c4: P(old_h), obj(3) + 0x44: P(1) + P(obj(4)), obj(4): b'music1\0',
          obj(6) + 0x140: b'music1\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {RAND32: 0, CTHREAD: obj(9)}


acase('SdMusic::StartLoad', 'sh3sound', 0x10004540, '?StartLoad@SdMusic@@QAEXXZ', 'void', 'A3-FIX-03',
      lambda: [_sdm_load(True)],
      trig([('a new track: the loader thread\'s handle is kept in this object (1.4b closed it at once)',
             _sdm_load(False), lambda r, o: returned(r) and wint(r, obj(0) + 0x1c4) == obj(9) and
             not any(c['args'][:1] == [obj(9)] for c in calls_to(r, 'CloseHandle')) and
             any(c['args'][:1] == [obj(9)] for c in calls_to(o, 'CloseHandle'))),
            ('the previous loader\'s handle is closed', _sdm_load(False, obj(8)),
             lambda r, o: returned(r) and wint(r, obj(0) + 0x1c4) == obj(9) and
             any(c['args'][:1] == [obj(8)] for c in calls_to(r, 'CloseHandle')))]),
      'trigger: each music object keeps its own loader handle for the destructor\'s wait', module=MOD,
      own_reads=[(obj(0) + 0x1c4, obj(0) + 0x1c8), (obj(0) + 0x58, obj(0) + 0x5c)])     # (+0x58: KRN-45's test)


# --------------------------------------------------------------------------- SH3A-18: the log text bounded to the smallest caller buffer
def _blog(title, text):
    """BuildLogText(msg obj(1): m_pszTitle +0x14 = obj(3) or 0, m_pszText +0x18 = obj(4) or 0; out obj(2))."""
    ov = {obj(1) + 0x14: P(obj(3) if title is not None else 0) + P(obj(4) if text is not None else 0),
          obj(2): b'\x55' * 0x40}
    if title is not None:
        ov[obj(3)] = title + b'\0'
    if text is not None:
        ov[obj(4)] = text + b'\0'
    return regs(), [obj(1), obj(2)] + [0] * 10, ov


def _blog_ok(r, total):
    end = max([a for a in r['writes'] if obj(2) <= a < obj(3)] or [obj(2)])
    return returned(r) and end - obj(2) == total - 1 and r['writes'][end] == 0


acase('BuildLogText', 'sh3exe', 0x00449720, '?BuildLogText@@YAXPAVCLogText@@PAD@Z', 'void', 'SH3A-18',
      lambda: [_blog(b'Title', b'Some text'), _blog(None, b'Text'), _blog(b'Title', None), _blog(None, None)],
      trig([('a 0x3000-character title: cut, the whole text within 0x237e bytes (1.4b: strcat past the page buffer)',
             _blog(b'T' * 0x3000, b'x'), lambda r, o: _blog_ok(r, 0x237e)),
            ('a 0x3000-character text after a title: within 0x237e bytes', _blog(b'Title', b'X' * 0x3000),
             lambda r, o: _blog_ok(r, 0x237e)),
            ('a long text without a title', _blog(None, b'Y' * 0x3000), lambda r, o: _blog_ok(r, 0x237e))]),
      'trigger: the log text is bounded to 0x237e bytes (CPageCaptainLog::m_pageText)', module=MOD,
      follow=[(None, STABCOPY)])


GINFO = obj(0x40)
CLOG_FUNCS = ((0x004d4b50, '?ResetAlpha@MenuPage@@UAEXXZ'), (0x004b7a50, '?Clear@CLogbook@@QAEXXZ'),
              (0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ'),
              (0x00449a20, '?InitLogText@@YAXPAHH0PAVCLogText@@PAVMenuItem@@PAD0@Z'))


def _clog():
    """CPageCaptainLog::ResetAlpha out of the game (g_pGame obj(2): m_pageGame +0xf0 = 0), the career log empty:
    this obj(0) (vtable obj(1): Show slot 13; the items +0x128 / +0x130 / +0x148 = obj(5..7)); m_sim +0xd8 = obj(3)
    -> m_gameInfo +0x83c = GINFO: m_log +0x1d9b18 (vtable obj(8): Load slot 0; m_nCount +0x1d9b1c = 0),
    m_selPatrol +0x1d9e40 = 3."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x128: P(obj(5)), obj(0) + 0x130: P(obj(6)), obj(0) + 0x148: P(obj(7)),
          obj(2) + 0xd8: P(obj(3)), obj(2) + 0xf0: P(0), obj(3) + 0x83c: P(GINFO),
          GINFO + 0x1d9b18: P(obj(8)) + P(0) + P(0) + P(0), GINFO + 0x1d9e40: P(3)}
    ov.update(fake_vtable(obj(1), 16))
    ov.update(fake_vtable(obj(8), 2))
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(2)),)]


def _clog_n(pair):
    for va, sym in CLOG_FUNCS:
        name_func(pair, va, sym)
    _set_crt('sprintf', _sprintf_a(40))
    return [_clog()]


def _clog_t():
    _set_crt('sprintf', _sprintf_a(0x200))
    return _clog()


acase('CPageCaptainLog::ResetAlpha', 'sh3exe', 0x00475ff0, '?ResetAlpha@CPageCaptainLog@@UAEXXZ', 'void', 'SH3A-18',
      _clog_n,
      then(trig([('a 0x200-character log path (a long user path / player name): built in 0x400 bytes and loaded '
                  '(1.4b: sprintf past its 0x100-byte buffer)', _clog_t,
                  lambda r, o: returned(r) and len(calls_to(r, slot(obj(8), 0))) == 1 and not returned(o))]),
           lambda: _set_crt('sprintf', None)),
      'trigger: the career log path is built in a 0x400-byte buffer', module=MOD,
      pops={obj(1) + 0x800 + 16 * 13: 12, obj(8) + 0x800: 8})


# --------------------------------------------------------------------------- A3-G1-07: CPageCaptainLog's page counters, LoadSalvos' empty caption
CLOG_VT = ((0x00524610, '??_7CPageCaptainLog@@6BsRefTarget@@@'), (0x00524604, '??_7CPageCaptainLog@@6BMenuMaterials@@@'),
           (0x005245e8, '??_7CPageCaptainLog@@6BMenuText@@@'))


def _clogc(page):
    """the CPageCaptainLog ctor on obj(0) (MenuPage's ctor a stub): m_page +0x110 holds page (what the allocation left
    there)."""
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, {obj(0) + 0x110: P(page)}, {'??0MenuPage@@QAE@PAVMenuItem@@PBDI@Z': obj(0)}


def _clogc_n(pair):
    for va, sym in CLOG_VT:
        name_func(pair, va, sym)
    name_func(pair, 0x004d4a70, '??0MenuPage@@QAE@PAVMenuItem@@PBDI@Z')
    return [_clogc(0)]


acase('CPageCaptainLog::CPageCaptainLog', 'sh3exe', 0x00475e00, '??0CPageCaptainLog@@QAE@PAVMenuItem@@PBD@Z', 'ptr',
      'A3-G1-07', _clogc_n,
      trig([('heap garbage in m_page: m_page / m_curPage / m_pages all 0 (1.4b copied the garbage)', _clogc(0x55555555),
             lambda r, o: returned(r) and all(wint(r, obj(0) + k) == 0 for k in (0x108, 0x10c, 0x110)) and
             wint(o, obj(0) + 0x108) == 0x55555555)]),
      'trigger: the page counters start at 0', module=MOD, own_reads=[(obj(0) + 0x110, obj(0) + 0x114)])


FINDPLAT = 'imp:SimData.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PAVCUnit@@@Z'
GPPSP = 'imp:FileManager.dll!?GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z'
FINDBYID_K = 'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


PARSEINT = '?ParseIntList@@YAPADPAPADPAH@Z'


def _salvos(keys=False):
    """CPageTDC::LoadSalvos with no [Salvo] keys (II / VII boats): this obj(0) (vtable obj(10): FindByID slot 21
    answers no caption control; m_salvo[8][32] from +0x154, pattern-filled), g_pGame obj(1) -> m_sim +0xd8 = obj(2)
    (m_player +0x7f8 = obj(3), its subObjects +0x20; m_simData +0x7e8 = obj(6)); the unit sub-object obj(5) (+0x28
    the unit obj(8)), the platform obj(7) (name +0x10 'VIIC'); GetPrivateProfileStringPtr answers no list;
    g_pSubWeapon obj(11) -> m_pTDC obj(12)."""
    ov = {obj(0): P(obj(10)), obj(0) + 0x140: b'\x55' * 0x140, obj(2) + 0x7e8: P(obj(6)), obj(2) + 0x7f8: P(obj(3)),
          obj(3) + 0x20: P(obj(4)), obj(5) + 0x28: P(obj(8)), obj(7) + 0x10: P(obj(9)), obj(9): b'VIIC\0',
          obj(11): P(obj(12)), obj(13): b'1\0', obj(14): b'T1\0'}
    ov[obj(1) + 0xd8] = P(obj(2))
    ov.update(fake_vtable(obj(10), 24))
    return (regs(ecx=obj(0)), [0] * 12, ov, {FINDBYID_K: obj(5), FINDPLAT: obj(7), GPPSP: obj(13) if keys else 0,
                                    slot(obj(10), 21): 0, '?GetTorpedoName@@YAPADH@Z': obj(14)},
            [G_PGAME + (P(obj(1)),), SUBWEAPON + (P(obj(11)),)])


def _salvo_rows_ok(r):
    """the eight captions (32-byte rows from +0x175) emptied, nothing else written in the object."""
    return returned(r) and {a for a in r['writes'] if obj(0) <= a < obj(1)} == {obj(0) + 0x175 + 0x20 * k
                                                                               for k in range(8)}


def _salvos_n(pair):
    name_func(pair, 0x004d674e, FINDPLAT)
    name_func(pair, 0x004b6190, '?SetTubeData@CTDC@@QAEXHH@Z')
    name_func(pair, 0x004478f0, '?ParseIntList@@YAPADPAPADPAH@Z')
    name_func(pair, 0x00447870, '?GetTorpedoName@@YAPADH@Z')
    name_func(pair, 0x0051da7c, '??_C@_00CNPNBAHC@?$AA@')     # (the "" default of GetPrivateProfileStringPtr)
    import emucheck
    _set_crt('sprintf', _sprintf_a(4))
    # ParseIntList(&list, &tube): tube 1, the list ended (mov eax,[esp+8]; mov dword [eax],1; xor eax,eax; ret)
    emucheck.INTRINSICS[PARSEINT] = bytes.fromhex('8b442408c7000100000033c0c3')
    return [_salvos(True)]


acase('CPageTDC::LoadSalvos', 'sh3exe', 0x0047fce0, '?LoadSalvos@CPageTDC@@QAEXXZ', 'void', 'A3-G1-07',
      _salvos_n,
      then(trig([('no Salvo keys: the empty captions are left alone (1.4b wrote 0 two bytes before each row)', _salvos,
                  lambda r, o: _salvo_rows_ok(r) and not _salvo_rows_ok(o) and len(calls_to(r, 'SetTubeData')) == 8)]),
           lambda: (_set_crt('sprintf', None), __import__('emucheck').INTRINSICS.pop(PARSEINT, None))),
      'trigger: an empty salvo caption is not cut (no write at index -2)', module=MOD,
      pops={obj(10) + 0x800 + 16 * 21: 12})


# --------------------------------------------------------------------------- MIS-03: a random group's CommandEntry outside its unit list
UPDCONTACT = '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z'


def _rrg(entry, typ=3):
    """ReportRandomGroup(group obj(1): m_units +0x58 / +0x5c = [obj(3), obj(4)], m_nCommandEntry +0x74; 2, inst
    obj(2), 100): g_pContactsMgr obj(9); the units' type +8 (typ), side +0x14."""
    ov = {obj(1) + 0x58: P(obj(5)) + P(2), obj(1) + 0x74: P(entry), obj(5): P(obj(3)) + P(obj(4)),
          obj(3) + 8: P(typ), obj(4) + 8: P(20), obj(3) + 0x14: P(1), obj(4) + 0x14: P(2)}
    return regs(ecx=obj(0)), [obj(1), 2, obj(2), 100] + [0] * 8, ov, {DTP: 0}, \
        [(0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(9)))]


acase('CMisUnitsConfig::ReportRandomGroup', 'sh3exe', 0x004c9280,
      '?ReportRandomGroup@CMisUnitsConfig@@QAEXPAVCRandomUnitGroup@@HPAVCRandomUnitGroupInst@@K@Z', 'void', 'MIS-03',
      lambda pair: (name_func(pair, 0x004b9c20, DTP), name_func(pair, 0x004b3710, UPDCONTACT),
                    [_rrg(0), _rrg(1), _rrg(0, 20)])[-1],
      trig([('CommandEntry %d of 2 units: no report, no read past the list' % e, _rrg(e),
             lambda r, o: returned(r) and not r['calls']) for e in (2, 7, M)]),
      'trigger: a CommandEntry outside the unit list reports nothing', module=MOD,
      own_reads=[(obj(1) + 0x5c, obj(1) + 0x60)])     # (the fix's size test)


# --------------------------------------------------------------------------- MIS-60: the sonar station's tracked contact deleted
HIGHL1 = '?g_pHighlighted@@3PAUsUnitContact@@A'


def _cma60(sw, tracked=True, expire=True):
    """CContactsManager::Action(1.0) on obj(0) (m_pClosest[5] +0x70 obj(9), m_fTimer +0x84 0.5): g_pContactList ->
    obj(2) (vtable obj(3), deleting dtor slot 0; +0x34 sample time 0, +0x110 m_bRemoved 0, +0x124 lifetime 10 or
    5000; now 1000); g_pSubWeapon = obj(5) (sw) or 0, its m_pSonarStation +0x20 = obj(6) whose +0x1c tracks obj(2)
    (tracked) or obj(12)."""
    ov = {obj(0) + 0x70: P(obj(9)) * 5 + P(f32_(0.5)), obj(2): P(obj(3)) + P(0), obj(2) + 0x34: P(0),
          obj(2) + 0x110: b'\0', obj(2) + 0x124: P(10 if expire else 5000), obj(5) + 0x20: P(obj(6)),
          obj(6) + 0x1c: P(obj(2) if tracked else obj(12))}
    ov.update(fake_vtable(obj(3), 4))
    return (regs(ecx=obj(0)), [f32_(1.0)] + [0] * 11, ov, {'?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z': 1000},
            [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(2))),
             (0x0055469c, '?g_pSelectedContact@@3PAUsUnitContact@@A', P(obj(12))),
             GSIM + (P(obj(1)),), (None, HIGHL1, P(obj(12))), SUBWEAPON + (P(obj(5) if sw else 0),)])


_cma60_own = []


def _cma60_n(pair):
    name_func(pair, 0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z')
    name_func(pair, 0x004b8650, '?Selection_OnContactRemoved@@YAXPAUsUnitContact@@@Z')
    _cma60_own[:] = [(a, a + 4) for a in ours(pair, HIGHL1)] + [(a, a + 4) for a in ours(pair, SUBWEAPON[1])] + \
        [(obj(0) + 0x70, obj(0) + 0x84), (0x0051daac, 0x0051dab0), (obj(5) + 0x20, obj(5) + 0x24),
         (obj(6) + 0x1c, obj(6) + 0x20)]
    return [_cma60(0), _cma60(1, False), _cma60(1, True, False), _cma60(1, False, False)]


acase('CContactsManager::Action (MIS-60)', 'sh3exe', 0x004b2920, '?Action@CContactsManager@@UAEXM@Z', 'void',
      'MIS-60', _cma60_n,
      trig([('the contact the sonar station tracks expires and is deleted: the station\'s slot cleared (1.4b kept the '
             'deleted pointer)', lambda: _cma60(1),
             lambda r, o: returned(r) and written(r, obj(6) + 0x1c) == P(0) and obj(6) + 0x1c not in o['writes'] and
             len(r['calls']) == len(o['calls']))]),
      'trigger: deleting an expired contact clears the sonar station\'s tracking slot', module=MOD,
      pops={obj(3) + 0x800: 4}, own_reads=_cma60_own)


# --------------------------------------------------------------------------- MIS-49: PlayNumber's file prefix bounded to SayNumber's name[64]
GETSP = 'imp:StateMachine.dll!?GetStringParam@CArgsParser@SME@@QAEPADH@Z'
GETDEFSET = 'imp:Utils.dll!?GetDefaultSet@@YAPAVIVariables@@XZ'


def _pna(name):
    """CPlayNumberAction::Execute(owner obj(1), args obj(10)): the owner's GetUnit (vtable obj(2) slot 14) = the unit
    obj(3) (subObjects +0x20 obj(11)); both string parameters = obj(4) = name; GetDefaultSet obj(5) (vtable obj(6),
    GetFloat slot 2); FindByID = the speech controller obj(7) (vtable obj(8), PlayNumber slot 18)."""
    ov = {obj(1): P(obj(2)), obj(3) + 0x20: P(obj(11)), obj(4): name + b'\0', obj(5): P(obj(6)), obj(7): P(obj(8)),
          obj(10): b'x\0'}
    for v in (obj(2), obj(6), obj(8)):
        ov.update(fake_vtable(v, 20))
    return regs(ecx=obj(0)), [obj(1), obj(10)] + [0] * 10, ov, {slot(obj(2), 14): obj(3), GETSP: obj(4),
                                                                GETDEFSET: obj(5), slot(obj(8), 18): 1}


def _pna_quiet(on, h=None):
    """FindByID answers the speech controller obj(7) (or h) silently: ours asks twice (the fix's test, then the
    call)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[FINDBYID_K] = b'\xb8' + P(obj(7) if h is None else h) + b'\xc2\x0c\x00'
        emucheck.SILENT.add(FINDBYID_K)
    else:
        emucheck.INTRINSICS.pop(FINDBYID_K, None)
        emucheck.SILENT.discard(FINDBYID_K)


acase('CPlayNumberAction::Execute', 'sh3exe', 0x00494970, '?Execute@CPlayNumberAction@@UAE_NPAXPAD@Z', 'bool', 'MIS-49',
      lambda pair: (name_func(pair, 0x00494300, '?SetSoundVariant@@YAXPAD@Z'), _pna_quiet(1),
                    [_pna(b'Num'), _pna(b'N' * 58)])[-1],
      then(trig([('a %d-character file prefix: no PlayNumber (SayNumber\'s name[64] holds prefix + digit + "_end")' % n,
             _pna(b'N' * n), lambda r, o: returned(r) and r['regs']['eax'] & 0xff == 0 and not calls_to(r, slot(obj(8), 18)) and
             calls_to(o, slot(obj(8), 18))) for n in (59, 200)]), lambda: _pna_quiet(0)),
      'trigger: a prefix SayNumber cannot hold is not played', module=MOD,
      pops={obj(2) + 0x800 + 16 * 14: 0, obj(6) + 0x800 + 16 * 2: 4, obj(8) + 0x800 + 16 * 18: 8},
      own_reads=[(obj(4), obj(4) + 0x100)])     # (the fix's strlen)


def _sayn(prefix):
    """SayNumber(obj(1), inst obj(2) (vtable obj(3): PlayPhrase slot 17), 7, prefix obj(4)); sprintf writes the one
    digit 'A'."""
    ov = {obj(2): P(obj(3)), obj(4): prefix + b'\0'}
    ov.update(fake_vtable(obj(3), 20))
    return regs(), [obj(1), obj(2), 7, obj(4)] + [0] * 8, ov


def _sayn_on(on):
    import emucheck
    _set_crt('sprintf', _sprintf_a(1) if on else None)
    _set_crt('strncpy', CRT_CODE['strncpy'] if on else None)
    emucheck.DEREF = 80 if on else 0


def _sayn_name(r):
    c = calls_to(r, slot(obj(3), 17))
    return bytes(c[0]['deref'].get(0, b'')).split(b'\0')[0] if len(c) == 1 else None


acase('SayNumber', 'statemachinectl', 0x10002360, '?SayNumber@@YA_NPAUsObject@@PAVSMActionInst@@IPAD@Z', 'bool',
      'MIS-49', lambda: (_sayn_on(1), [_sayn(b'Num'), _sayn(b'N' * 58), _sayn(b'')])[-1],
      then(trig([('a %d-character prefix: cut to 58, the phrase "<58>A_end" fits name[64] (1.4b: copied 64 '
                  'unterminated bytes and wrote the digit and "_end" past them)' % n, _sayn(b'N' * n),
                  lambda r, o: returned(r) and _sayn_name(r) == b'N' * 58 + b'A_end' and
                  _sayn_name(o) != _sayn_name(r)) for n in (59, 64, 200)]), lambda: _sayn_on(0)),
      'trigger: the phrase name stays inside name[64]', module=MOD, pops={obj(3) + 0x800 + 16 * 17: 4},
      own_reads=[(obj(4) + 0x3a, obj(4) + 0x40)])     # (1.4b's strncpy reads the terminator of a 58-char prefix)



# --------------------------------------------------------------------------- SH3B-26: g_subAmmoCfg rows clamped / a boat not in the table
from t7cases_fixb import _game     # noqa: E402
AMMOCFG = (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A')     # SSubAmmoCfg[12], 0xa5c bytes each
GETSTARTINFO = '?GetStartInfo@CPageUboat@@QAEXPAH000@Z'
FINDROOMCFG = '?FindRoomCfg@CPageUboat@@QAEHXZ'


def _ammocfg():
    """g_subAmmoCfg[0]: m_year[0] 1939, m_guns[r][0] = 100 + r for the 12 rows from +0x7b4 (rows 10 and 11 are the
    next fields: what 1.4b read for a later year)."""
    b = bytearray(0x7b4 + 12 * 0x1c)
    b[0x84:0x88] = P(1939)
    for r in range(12):
        b[0x7b4 + r * 0x1c:0x7b8 + r * 0x1c] = P(100 + r)
    return AMMOCFG + (bytes(b),)


def _ubt(year, cfg=0, reset=1):
    """CPageUboat::UpdateBoatType(reset) on obj(0): GetStartInfo answers `year`, FindRoomCfg cfg; m_coningTower
    (gi +0x1d9e64) 7."""
    import emucheck
    emucheck.INTRINSICS[GETSTARTINFO] = bytes.fromhex('8B44240CC700') + P(year) + bytes.fromhex('C21000')
    ov, data = _game({0x1d9e64: P(7)})
    return regs(ecx=obj(0)), [reset] + [0] * 11, ov, {FINDROOMCFG: cfg & M}, data + [_ammocfg()]


def _ubt_n(pair):
    name_func(pair, 0x00457f90, GETSTARTINFO)
    name_func(pair, 0x00458280, FINDROOMCFG)
    return [_ubt(1939), _ubt(1945), _ubt(1948), _ubt(1945, 0, 0)]


def _gi_tower(r):
    return wint(r, obj(0x30) + 0x1d9e64)


acase('CPageUboat::UpdateBoatType', 'sh3exe', 0x004582c0, '?UpdateBoatType@CPageUboat@@QAEX_N@Z', 'void', 'SH3B-26',
      _ubt_n,
      then(trig([('the year 1950 (row 11 of 10): the last row\'s type 109 (1.4b read 111 past the table)',
                  lambda: _ubt(1950), lambda r, o: returned(r) and _gi_tower(r) == 109 and _gi_tower(o) == 111),
                 ('a year before the table (1938, row -1): row 0', lambda: _ubt(1938),
                  lambda r, o: returned(r) and _gi_tower(r) == 100),
                 ('the boat is not in the table (FindRoomCfg -1): nothing changed (1.4b read g_subAmmoCfg[-1])',
                  lambda: _ubt(1940, -1), lambda r, o: returned(r) and not r['writes'] and o['writes'])]),
           lambda: __import__('emucheck').INTRINSICS.pop(GETSTARTINFO, None)),
      'trigger: the year row is clamped to the table, a boat without a row keeps its values', module=MOD)


SETUPBOAT = '?SetupBoat@CPageUboat@@QAEXHHH_N@Z'
STARTYEAR = (0x005f5fb4, '?g_startYear@@3HA')


def _selb(year, campaign=0, keep=0):
    """CPageUboat::SelectBoat(campaign, 0, keep) on obj(0) (m_pCampaignPic +0x60c obj(1)); g_startYear year; the
    career's m_coningTower 100, m_curPatrol (+0x1d9b00) 0."""
    ov, data = _game({0x1d9e64: P(100), 0x1d9b00: P(0)})
    ov[obj(0) + 0x60c] = P(obj(1))
    return regs(ecx=obj(0)), [campaign, 0, keep] + [0] * 9, ov, {}, data + [_ammocfg(), STARTYEAR + (P(year),)]


def _setup_type(r):
    c = calls_to(r, 'SetupBoat')
    return c[0]['args'][0] if len(c) == 1 else None


acase('CPageUboat::SelectBoat', 'sh3exe', 0x0045f760, '?SelectBoat@CPageUboat@@QAEXHH_N@Z', 'void', 'SH3B-26',
      lambda pair: (name_func(pair, 0x0045e6a0, SETUPBOAT), [_selb(1939), _selb(1944), _selb(1948, 0, 1)])[-1],
      trig([('g_startYear 1950 (row 11 of 10): the last row\'s type 109 (1.4b: 111, read past the row table)',
             _selb(1950), lambda r, o: returned(r) and _setup_type(r) == 109 and _setup_type(o) == 111),
            ('a campaign not in the table: no SetupBoat (1.4b read the entry after the table)', _selb(1940, 5),
             lambda r, o: returned(r) and not calls_to(r, 'SetupBoat') and _setup_type(o) is not None)]),
      'trigger: the year row is clamped to the table, a boat without a row is not set up', module=MOD)


# --------------------------------------------------------------------------- MIS-29: an invalid date (SystemTimeToFileTime fails)
ST2FT = 'imp:KERNEL32.dll!SystemTimeToFileTime'
DATE_FOLLOW = [(None, '?SplitDateTime@@YAXAAU_SYSTEMTIME@@JJ@Z'),
               (None, '?GetDateTimeFromSystemTime@@YAXPAU_SYSTEMTIME@@PAJ1@Z')]     # (inline in 1.4b)


def _addm(ok, date=19410315, time=1230):
    """Add/SubstractMinutes(date, time, 90, obj(1), obj(2)) / MinutesBetweenDates(date, time, 19410316, 0):
    SystemTimeToFileTime answers ok."""
    return regs(), [date, time, 90, obj(1), obj(2)] + [0] * 7, {obj(1): P(0x55555555), obj(2): P(0x55555555)}, \
        {ST2FT: ok}


def _mbd(ok, date=19410315, time=1230):
    return regs(), [date, time, 19410316, 0] + [0] * 8, {}, {ST2FT: ok}


for _nm, _ova, _sym in (('AddMinutesToDateAndTime', 0x10013d80, '?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z'),
                        ('SubstractMinutesFromDateAndTime', 0x10014000,
                         '?SubstractMinutesFromDateAndTime@@YAXJJJPAJ0@Z')):
    acase(_nm, 'simdata', _ova, _sym, 'void', 'MIS-29',
          lambda pair: (name_func(pair, 0x10019590, '__allmul'), [_addm(1), _addm(1, 19411231, 2359)])[-1],
          trig([('an invalid date (19411332; SystemTimeToFileTime fails): the date and time come back unchanged, '
                 'nothing converted (1.4b converted the uninitialised FILETIME)', _addm(0, 19411332),
                 lambda r, o: returned(r) and wint(r, obj(1)) == 19411332 and wint(r, obj(2)) == 1230 and
                 len(r['calls']) == 1 and len(o['calls']) > 1)]),
          'trigger: a date SystemTimeToFileTime rejects is returned unchanged', module=MOD, follow=DATE_FOLLOW)
acase('MinutesBetweenDates', 'simdata', 0x10013e90, '?MinutesBetweenDates@@YAJJJJJ@Z', 'int', 'MIS-29',
      lambda pair: (name_func(pair, 0x100195d0, '__alldiv'), [_mbd(1)])[-1],
      trig([('an invalid date: 0 minutes, nothing computed from the uninitialised FILETIME', _mbd(0, 19411332),
             lambda r, o: returned(r) and r['regs']['eax'] == 0 and len(r['calls']) == 1 and len(o['calls']) > 1)]),
      'trigger: a date SystemTimeToFileTime rejects gives 0 minutes', module=MOD, follow=DATE_FOLLOW)


def _advt(ok):
    """CMissionEngine::AdvanceTime(0.5) on obj(0): m_stCurrent +0x24 (1941-03-15 12:30), m_nDate / m_nTime +0x34
    (19410315 / 1230), m_nPrevDate / m_nPrevTime +0x3c (1, 2), m_dTime +0x48 10.0; SystemTimeToFileTime answers ok."""
    st = struct.pack('<8H', 1941, 3, 6, 15, 12, 30, 0, 0)
    ov = {obj(0) + 0x24: st + P(19410315) + P(1230) + P(1) + P(2), obj(0) + 0x48: struct.pack('<d', 10.0) + P(0)}
    return regs(ecx=obj(0)), [0, 0x3fe00000] + [0] * 10, ov, {ST2FT: ok}


acase('CMissionEngine::AdvanceTime', 'missionengine', 0x10001240, '?AdvanceTime@CMissionEngine@@AAEXN@Z', 'void',
      'MIS-29', lambda pair: (name_func(pair, 0x10002420, '__allmul'), [_advt(1)])[-1],
      trig([('an invalid current date (SystemTimeToFileTime fails): the clock is kept, the previous date / time set '
             'to it (1.4b converted the uninitialised FILETIME into m_stCurrent)', _advt(0),
             lambda r, o: returned(r) and wint(r, obj(0) + 0x3c) == 19410315 and wint(r, obj(0) + 0x40) == 1230 and
             not any(obj(0) + 0x24 <= a < obj(0) + 0x3c for a in r['writes']) and len(o['calls']) > len(r['calls']))]),
      'trigger: an invalid date keeps the mission clock', module=MOD,
      follow=[(0x100023a0, '__ftol2')])


# --------------------------------------------------------------------------- SH3A-12: a crew-file qualification outside 0..8
GCREW = (0x005f6238, '?g_crew@@3PAUSCrewRec@@A')     # SCrewRec[], 0xe4 bytes each (id +0x38, grade +0x48, m_nQual
#                                                    +0x68, m_qual[] +0x6c, m_qualFlag[9] +0xda)
GCREWRANGES = (0x0056e720, '?g_CrewRanges@@3PAUCCrewRange@@A')     # CCrewRange[12] {first, last}
_gcrew_va = []


def _iqf(q0, q1, p0):
    """InitQualificationFlags: officer 0 (id 5, two qualifications q0, q1), officers 1..12 empty (id -1); the petty
    officer 13 (id 7, grade 3, one qualification p0) in range 0 (13..14), the other ranges empty."""
    b = bytearray(14 * 0xe4)
    for i in range(14):
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    b[0x38:0x3c] = P(5)
    b[0x68:0x74] = P(2) + P(q0 & M) + P(q1 & M)
    r = 13 * 0xe4
    b[r + 0x38:r + 0x3c] = P(7)
    b[r + 0x48:r + 0x4c] = P(3)
    b[r + 0x68:r + 0x70] = P(1) + P(p0 & M)
    return regs(), [0] * 12, {}, {}, [GCREW + (bytes(b),), GCREWRANGES + (P(13) + P(14) + bytes(88),)]


def _iqf_n(pair):
    _gcrew_va[:] = ours(pair, GCREW[1])
    return [_iqf(1, 4, 2), _iqf(0, 8, 8), _iqf(8, 0, 0)]


def _iqf_inside(r, base):
    """every write of r is a qualification flag (+0xda .. +0xe2) of record 0 or 13."""
    return all(any(base + k * 0xe4 + 0xda <= a < base + k * 0xe4 + 0xe3 for k in (0, 13)) for a in r['writes'])


acase('InitQualificationFlags', 'sh3exe', 0x0043ebb0, '?InitQualificationFlags@@YA_NXZ', 'bool', 'SH3A-12', _iqf_n,
      trig([('an officer qualification %d: no flag written outside the record\'s nine (1.4b cleared a byte elsewhere)'
             % q, _iqf(1, q, 2), lambda r, o: returned(r) and _iqf_inside(r, _gcrew_va[0]) and
             not _iqf_inside(o, GCREW[0])) for q in (300, -100)] +
           [('a petty officer qualification 40: no flag written outside the record', _iqf(1, 4, 40),
             lambda r, o: returned(r) and _iqf_inside(r, _gcrew_va[0]) and not _iqf_inside(o, GCREW[0]))]),
      'trigger: a qualification outside 0..8 clears no flag', module=MOD)


# --------------------------------------------------------------------------- GB-09: CPageNetLobby::Action without a net state
GETRTCLASS = 'imp:Kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'


def _nlobby(state, status=3):
    """CPageNetLobby::Action(0.1) on obj(0) (m_state +0x8c 1, m_escPage +0xf0 7): the net state chain
    GetRuntimeClass -> obj(1) (vtable obj(2), slot 5) -> obj(3) (vtable obj(4), slot 3) -> obj(5) (vtable obj(6), slot
    15) = the state obj(7) (vtable obj(8): GetStatus slot 2 = status), or none (state 0); g_pGame obj(9)."""
    ov = {obj(0) + 0x8c: P(1), obj(0) + 0xf0: P(7), obj(1): P(obj(2)), obj(3): P(obj(4)), obj(5): P(obj(6)),
          obj(7): P(obj(8)), obj(9) + 0x108: P(obj(10)), obj(9) + 0x2a0: bytes(0x40)}
    for v in (obj(2), obj(4), obj(6), obj(8)):
        ov.update(fake_vtable(v, 20))
    ov.update(fake_vtable(obj(11), 40))
    ov[obj(10)] = P(obj(11))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {GETRTCLASS: obj(1), slot(obj(2), 5): obj(3),
                                                          slot(obj(4), 3): obj(5), slot(obj(6), 15): obj(7) if state else 0,
                                                          slot(obj(8), 2): status}, [G_PGAME + (P(obj(9)),)]


acase('CPageNetLobby::Action', 'sh3exe', 0x00481550, '?Action@CPageNetLobby@@UAEXM@Z', 'void', 'GB-09',
      lambda pair: (name_func(pair, 0x004d6460, '?Action@MenuPage@@UAEXM@Z'),
                    name_func(pair, 0x004ceb80, '?Open@MenuPage@@QAEXIM@Z'), [_nlobby(1), _nlobby(1, 4)])[-1],
      trig([('no net state: back to the escape page and return (1.4b called GetStatus through a null pointer)',
             _nlobby(0), lambda r, o: returned(r) and len(calls_to(r, 'Open@MenuPage')) == 1 and
             o['outcome'] != 'return')]),
      'trigger: without a net state the lobby closes without using it', module=MOD,
      follow=[(None, '?GetNetState@@YAPAUINetState@@XZ')],
      pops={obj(2) + 0x800 + 16 * 5: 12, obj(4) + 0x800 + 16 * 3: 12, obj(6) + 0x800 + 16 * 15: 0,
            obj(8) + 0x800 + 16 * 2: 0, obj(11) + 0x800 + 16 * 33: 0})


# --------------------------------------------------------------------------- SH3B-50: no selectable player unit
STL_GET = '?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z'     # (CSubTypeList::Get, folded with it)


def _smmsg(item):
    """CPageSingleMission::Message(0xaaaa000e, 0x66000006, 0) on obj(0): m_units +0x282c obj(1) (m_sel +0x110 0),
    the year text item m_2840 obj(2) (vtable obj(3) at +0x3c); CSubTypeList::Get answers obj(4) (year +0x10, type
    +0xc) or none."""
    ov = {obj(0) + 0x282c: P(obj(1)), obj(0) + 0x2840: P(obj(2)), obj(1) + 0x110: P(0), obj(2) + 0x3c: P(obj(3)),
          obj(4) + 0xc: P(1) + P(1941)}
    ov.update(fake_vtable(obj(3), 20))
    return regs(ecx=obj(0)), [0xaaaa000e, 0x66000006, 0] + [0] * 9, ov, {STL_GET: obj(4) if item else 0}


acase('CPageSingleMission::Message', 'sh3exe', 0x00454900, '?Message@CPageSingleMission@@UAEHHII@Z', 'int', 'SH3B-50',
      lambda pair: (name_func(pair, 0x00471420, STL_GET), name_func(pair, 0x00440ba0, '?GetYearPeriod@@YAHHH@Z'),
                    name_func(pair, 0x004ce840, '?Message@MenuGroup@@UAEHHII@Z'), [_smmsg(1)])[-1],
      trig([('the unit list selection has no entry: no year text, the message passed on (1.4b read the entry '
             'through a null pointer)', _smmsg(0), lambda r, o: returned(r) and
             not calls_to(r, 'GetYearPeriod') and len(calls_to(r, 'Message@MenuGroup')) == 1 and
             o['outcome'] != 'return')]),
      'trigger: an empty unit selection skips the year text', module=MOD, pops={obj(3) + 0x800 + 16 * 2: 4})


# --------------------------------------------------------------------------- SH3B-44: the chat lines' count and display time
NSYNC = obj(0) + 0x10c     # (the CPageNetSync message-handler base: the page at -0x10c, the line list's base at -4)
ADDLINE = '?AddLine@CPageNetSync@@QAEHPBDM@Z'


def _nsync(time, count=3):
    """CPageNetSync::HandleMessage(msg obj(20)) on NSYNC: the message's type (vtable obj(21) slot 1) 0x1a45, sender
    slot +0x124 2, text +0x24, display time +0x128; g_pGame obj(19) with the range option +0x14d on; the players
    reached through GetRuntimeClass obj(1) -> slot 5 obj(3) -> slot 3 obj(5) -> slot 9 obj(7) -> slot 3 obj(9)
    (FindPlayerBySlot slot 6: none); the line list (vtable obj(12) at NSYNC - 4: RemoveLine slot 1) m_head +0x18 obj(13),
    m_count +0x20."""
    ov = {obj(20): P(obj(21)), obj(20) + 0x24: b'hello\0', obj(20) + 0x124: b'\x02', obj(20) + 0x128: P(time),
          obj(19) + 0x14d: b'\x01', obj(1): P(obj(2)), obj(3): P(obj(4)), obj(5): P(obj(6)), obj(7): P(obj(8)),
          obj(9): P(obj(10)), NSYNC - 4: P(obj(12)), NSYNC + 0x18: P(obj(13)) + P(0) + P(count), obj(13) + 4: P(5)}
    for v in (obj(2), obj(4), obj(6), obj(8), obj(10), obj(12), obj(21)):
        ov.update(fake_vtable(v, 20))
    return regs(ecx=NSYNC), [obj(20)] + [0] * 11, ov, {
        slot(obj(21), 1): 0x1a45, GETRTCLASS: obj(1), slot(obj(2), 5): obj(3), slot(obj(4), 3): obj(5),
        slot(obj(6), 9): obj(7), slot(obj(8), 3): obj(9), slot(obj(10), 6): 0}, [G_PGAME + (P(obj(19)),)]


def _nsync_on(on):
    """RemoveLine (slot 1 of obj(12)) for real enough: the head line removed (m_head +0x1c from its this)."""
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(obj(12), 1)] = bytes.fromhex('C7411C00000000C20400')
    else:
        emucheck.INTRINSICS.pop(slot(obj(12), 1), None)


def _addline_t(r):
    c = calls_to(r, 'AddLine@CPageNetSync')
    return c[0]['args'][1] if len(c) == 1 else None


acase('CPageNetSync::HandleMessage', 'sh3exe', 0x00486270, '?HandleMessage@CPageNetSync@@UAE_NPAVIBaseObject@MsgNet@@@Z',
      'bool', 'SH3B-44',
      lambda pair: (name_func(pair, 0x00485a60, ADDLINE), name_func(pair, 0x00485cb0, '?IsOutOfRangeB@CPageNetSync@@QAE_NXZ'),
                    _nsync_on(1), [_nsync(f32_(5.0)), _nsync(f32_(60.0)), _nsync(f32_(0.5), 63)])[-1],
      then(trig([('a peer\'s display time %s: the stock 10 s (1.4b: kept)' % d, _nsync(t),
                  lambda r, o, t=t: returned(r) and _addline_t(r) == f32_(10.0) and _addline_t(o) == t)
                 for d, t in (('0', 0), ('NaN', 0x7fc00000), ('1e9', f32_(1e9)), ('-5', f32_(-5.0)))] +
                [('64 lines shown: the oldest removed before the new one (1.4b: no limit)', _nsync(f32_(5.0), 64),
                  lambda r, o: returned(r) and len(calls_to(r, slot(obj(12), 1))) == 1 and
                  not calls_to(o, slot(obj(12), 1)) and _addline_t(r) == f32_(5.0))]),
           lambda: _nsync_on(0)),
      'trigger: at most 64 lines; a display time outside (0, 60] becomes 10 s', module=MOD,
      follow=[(None, '?GetNetPlayers@@YAPAVIClientPlayers@@XZ'), (None, '?GetMultiplayerMaster@@YAPAUIMultiplayerSession@@XZ')],
      pops={obj(2) + 0x800 + 16 * 5: 12, obj(4) + 0x800 + 16 * 3: 12, obj(6) + 0x800 + 16 * 9: 0,
            obj(8) + 0x800 + 16 * 3: 12, obj(10) + 0x800 + 16 * 6: 4, obj(21) + 0x800 + 16: 0},
      own_reads=[(NSYNC + 0x18, NSYNC + 0x24)])


# --------------------------------------------------------------------------- GB-05: the results / ranking rows of a player not in the roster
FINDPLAYER_SLOT = 13
NETST_FOLLOW = [(None, '?GetNetState@@YAPAUINetState@@XZ')]


def _netst(state, player, extra=None, rets=None):
    """the net state chain (GetRuntimeClass obj(1) -> slot 5 obj(3) -> slot 3 obj(5) -> slot 15) = the state obj(7)
    (vtable obj(8): FindPlayer slot 13 = the player obj(9) (name +0x10 'Kurt', boat +0x? ) or none), or no state."""
    ov = {obj(1): P(obj(2)), obj(3): P(obj(4)), obj(5): P(obj(6)), obj(7): P(obj(8)), obj(9) + 0x10: b'Kurt\0',
          obj(12): b'none\0'}
    for v in (obj(2), obj(4), obj(6), obj(8)):
        ov.update(fake_vtable(v, 20))
    ov.update(extra or {})
    r = {GETRTCLASS: obj(1) if state else 0, slot(obj(2), 5): obj(3), slot(obj(4), 3): obj(5), slot(obj(6), 15): obj(7),
         slot(obj(8), FINDPLAYER_SLOT): obj(9) if player else 0, GETSTR: obj(12)}
    r.update(rets or {})
    _fp_quiet(obj(9) if player else 0)
    return ov, r


def _fp_quiet(val):
    """FindPlayer answers val silently (ours asks once more, for the fix's test); val None: off."""
    import emucheck
    k = slot(obj(8), FINDPLAYER_SLOT)
    if val is None:
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)
    else:
        emucheck.INTRINSICS[k] = b'\xb8' + P(val) + b'\xc2\x08\x00'
        emucheck.SILENT.add(k)


NETST_POPS = {obj(2) + 0x800 + 16 * 5: 12, obj(4) + 0x800 + 16 * 3: 12, obj(6) + 0x800 + 16 * 15: 0,
              obj(8) + 0x800 + 16 * FINDPLAYER_SLOT: 8}


def _crow(state, player, m=0, w=2):
    """CNetClassModel::FormatRow(e obj(10): m_player +0 3, merchants +4, warships +8, renown +0xc 12.5; text obj(11))."""
    ov, rets = _netst(state, player, {obj(10): P(3) + P(m) + P(w) + P(f32_(12.5))})
    return regs(ecx=obj(0)), [obj(10), obj(11)] + [0] * 10, ov, rets


def _row_unknown(r, o):
    return returned(r) and not calls_to(r, 'sprintf') and len(calls_to(r, 'basic_string')) == 1


acase('CNetClassModel::FormatRow', 'sh3exe', 0x0048f2b0,
      '?FormatRow@CNetClassModel@@UAEXPAUCClassEntry@@AAV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z',
      'void', 'GB-05',
      lambda pair: (name_func(pair, 0x004ca800, GETSTR), _str_assign(True), [_crow(1, 1), _crow(1, 1, 4, 0)])[-1],
      then(trig([('a player not in the roster: the row is "?" (1.4b formatted through FindPlayer\'s null)',
                  lambda: _crow(1, 0), lambda r, o: _row_unknown(r, o) and calls_to(o, 'sprintf')),
                 ('no net state: the row is "?" (1.4b called FindPlayer through a null state)', lambda: _crow(0, 0),
                  lambda r, o: _row_unknown(r, o) and o['outcome'] != 'return')]),
           lambda: (_str_assign(False), _fp_quiet(None))),
      'trigger: a row whose player is unknown shows "?"', module=MOD, follow=NETST_FOLLOW, pops=NETST_POPS)


def _fp_by_id(present):
    """FindPlayer (silent) answering the player obj(9) for the ids in `present`, else none."""
    import emucheck
    k = slot(obj(8), FINDPLAYER_SLOT)
    code = b'\x33\xc0'
    for pid in present:     # cmp dword [esp+4], pid; jne +5; mov eax, obj(9)
        code += b'\x83\x7c\x24\x04' + bytes([pid]) + b'\x75\x05\xb8' + P(obj(9))
    emucheck.INTRINSICS[k] = code + b'\xc2\x08\x00'
    emucheck.SILENT.add(k)


def _cmp_in(state, present, col, poff):
    """Compare(a obj(10) (player 1 at poff), b obj(11) (player 2), col) on obj(0)."""
    ov, rets = _netst(state, 1, {obj(10) + poff: P(1), obj(11) + poff: P(2), obj(9): b'Kurt\0', obj(9) + 0x10: b'U-1\0'})
    _fp_by_id(present)
    return regs(ecx=obj(0)), [obj(10), obj(11), col] + [0] * 9, ov, rets


def _al(r):
    return r['regs']['eax'] & 0xff


for _cls, _ova, _sym, _poff in (('CNetClassModel', 0x0048f120, '?Compare@CNetClassModel@@UAE_NPAUCClassEntry@@0H@Z', 0),
                                ('CNetResultsModel', 0x0048d760, '?Compare@CNetResultsModel@@UAE_NPAUCResultEntry@@0H@Z',
                                 0x40)):
    _tr = [('no net state: false (1.4b called FindPlayer through a null state)',
            (lambda p: lambda: _cmp_in(0, (1, 2), 0, p))(_poff),
            lambda r, o: returned(r) and _al(r) == 0 and o['outcome'] != 'return')]
    if _cls == 'CNetResultsModel':
        _tr += [('column %d, player a not in the roster: a sorts first (true; 1.4b read through the null)' % c,
                 (lambda c: lambda: _cmp_in(1, (2,), c, 0x40))(c),
                 lambda r, o: returned(r) and _al(r) == 1 and o['outcome'] != 'return') for c in (0, 1)] + \
               [('column 0, player b not in the roster: false', lambda: _cmp_in(1, (1,), 0, 0x40),
                 lambda r, o: returned(r) and _al(r) == 0 and o['outcome'] != 'return')]
    acase(_cls + '::Compare', 'sh3exe', _ova, _sym, 'bool', 'GB-05',
          (lambda p: lambda: [_cmp_in(1, (1, 2), c, p) for c in (0, 1, 2, 5)])(_poff),     # (one FindPlayer for all)
          then(trig(_tr), lambda: _fp_quiet(None)),
          'trigger: no net state, or (results) a player missing from the roster, sorts without reading through null',
          module=MOD, follow=NETST_FOLLOW, pops=NETST_POPS)


# --------------------------------------------------------------------------- SH3B-41: a message box asked for while one runs
STABLABELS = 'CPageMessage::m_stabLabels (test object)'
PM_FUNCS = ((0x004ca080, '?IsSystemCursorVisible@CMenuInput@@QAE_NXZ'),
            (0x004ca090, '?ShowSystemCursor@CMenuInput@@QAE_N_N@Z'), (0x00402490, '?GetSeconds@CTimer@@UAEMH@Z'))
PMRUN = '?Run@CPageMessage@@QAEXHPAD0PAHPAPAD@Z'


def _pmrun(running, n=2):
    """CPageMessage::Run(n, title obj(20), text obj(21), result obj(22), labels obj(23)) on obj(0) (vtable obj(1)):
    m_title +0xec obj(8), m_text +0xf4 obj(9), the buttons +0xf8 obj(2..5) (vtable obj(6): MoveTo slot 14; their
    text part +0x3c with vtable obj(7): SetText slot 3); m_running +0x115; an outer box being shown: m_title / m_text
    texts obj(24) / obj(25), 3 buttons, m_result obj(26), our m_stabLabels +0x130 obj(27)."""
    ov = {obj(0): P(obj(1)), obj(0) + 0xec: P(obj(8)) + P(0) + P(obj(9)) + b''.join(P(obj(k)) for k in (2, 3, 4, 5)),
          obj(0) + 0x10c: P(obj(26)) + P(3) + bytes([0, running]), obj(0) + 0x128: P(obj(28)),
          obj(0) + 0x130: P(obj(27) if running else 0), obj(8) + 0x48: P(obj(24)), obj(9) + 0x48: P(obj(25)),
          obj(23): P(obj(30)) * 4, obj(27): P(obj(31)) * 4}
    for k in (2, 3, 4, 5):
        ov[obj(k)] = P(obj(6))
        ov[obj(k) + 0x3c] = P(obj(7))
    for v in (1, 6, 7):
        ov.update(fake_vtable(obj(v), 30))
    return regs(ecx=obj(0)), [n, obj(20), obj(21), obj(22), obj(23)] + [0] * 7, ov


SHOWCUR = '?ShowSystemCursor@CMenuInput@@QAE_N_N@Z'


def _pm_on(on):
    """ShowSystemCursor as an intrinsic (its bool argument's upper bytes are codegen): returns 1."""
    import emucheck
    if on:
        emucheck.INTRINSICS[SHOWCUR] = b'\xb0\x01\xc2\x04\x00'
    else:
        emucheck.INTRINSICS.pop(SHOWCUR, None)


def _pmrun_n(pair):
    for va, sym in PM_FUNCS:
        name_func(pair, va, sym)
    for k in range(4):     # (own_statics names one byte each)
        pair.new.by_name[STABLABELS + str(k)] = obj(0) + 0x130 + k
    _pm_on(1)
    return [_pmrun(0, n) for n in (1, 2, 3, 4)]


def _pm_nested_ok(r, o):
    """ours: the nested box ran (its Run executes for real: one modal Action), then the outer box is back (texts,
    3 buttons, result, running); 1.4b: the outer box replaced, not running."""
    return (returned(r) and len(calls_to(r, slot(obj(1), 9))) == 1 and written(r, obj(0) + 0x115, 1) == b'\x01' and
            wint(r, obj(0) + 0x10c) == obj(26) and wint(r, obj(8) + 0x48) == obj(24) and
            wint(r, obj(9) + 0x48) == obj(25) and wint(r, obj(0) + 0x110) == 3 and
            written(o, obj(0) + 0x115, 1) == b'\x00' and wint(o, obj(8) + 0x48) == obj(20))


acase('CPageMessage::Run', 'sh3exe', 0x0043d460, PMRUN, 'void', 'SH3B-41', _pmrun_n,
      then(trig([('a box asked for while a 3-button box runs: the new box runs (a nested Run), then the outer box is laid out '
             'again with its own texts, buttons and result and stays running (1.4b replaced it and ran the new one in '
             'its place)', _pmrun(1), _pm_nested_ok)]), lambda: _pm_on(0)),
      'trigger: a nested box runs on its own and the outer one is restored', module=MOD,
      follow=[(None, '?Layout@CPageMessage@@AAEXHPAD0PAPAD@Z')],
      pops={obj(1) + 0x800 + 16 * 9: 4, obj(6) + 0x800 + 16 * 14: 20, obj(7) + 0x800 + 16 * 3: 4},
      own_reads=[(obj(0) + 0x130, obj(0) + 0x134), (obj(0) + 0x115, obj(0) + 0x116)],
      own_statics=[STABLABELS + str(k) for k in range(4)])


# --------------------------------------------------------------------------- SH3B-12 / A2-EXE-01: the patrol list's label cut to buf[28]
def _fph(fmt):
    """CPagePatrolHist::FillPatrolList on obj(0) (m_patrols +0x1518 obj(1), vtable obj(2): AddItem slot 39): two
    patrols (gi +0x1d9b00), career 0's records obj(5) (stride 0x6dd8, number +0); the label format string 0x5f =
    fmt (obj(12))."""
    ov, data = _game({0x1d9b00: P(2), 0x1d9944: P(obj(5)), 0x1d9e40: P(0)})
    ov.update({obj(0) + 0x1518: P(obj(1)), obj(1): P(obj(2)), obj(5): P(0), obj(5) + 0x6dd8: P(1), obj(12): fmt + b'\0'})
    ov.update(fake_vtable(obj(2), 60))
    return regs(ecx=obj(0)), [0] * 12, ov, {GETSTR: obj(12), '?GetCurrentCareer@CGameInfo@@QAEHXZ': 0}, data


def _fph_on(n):
    """sprintf / vsprintf writing n 'A's; DEREF 64: AddItem's text; n None: off."""
    import emucheck
    for nm in ('sprintf', 'vsprintf'):     # (silent: 1.4b's sprintf is our StabFmtCut's vsprintf)
        _set_crt(nm, None if n is None else _sprintf_a(n))
        for dll in ('msvcr71.dll', 'MSVCR71.dll'):
            (emucheck.SILENT.discard if n is None else emucheck.SILENT.add)('imp:%s!%s' % (dll, nm))
    emucheck.DEREF = 0 if n is None else 64


def _fph_labels(r):
    return [bytes(c['deref'].get(0, b'')).split(b'\0')[0] for c in calls_to(r, slot(obj(2), 39))]


def _follow_ours_call(pair, fsym, k):
    """our function fsym's k-th direct call target runs for real (a static helper with several copies of one name,
    e.g. StabFmtCut)."""
    import capstone, emucheck
    va = pair.new.by_name[fsym] if isinstance(fsym, str) else fsym
    b = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    t = [int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'call' and i.op_str.startswith('0x')][k]
    emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append((t, pair.new.extent(t)))
    return t


FPH_OWN = [(0x0051d70c, 0x0051d710), (obj(12), obj(12) + 0x40)]
_fph_jt = list(FPH_OWN)     # (+ StabFmtNeed's jump table, found in _fph_n)


def _fph_n(pair):
    name_func(pair, 0x004ca800, GETSTR)
    name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ')
    cut = _follow_ours_call(pair, '?FillPatrolList@CPagePatrolHist@@QAEXXZ', 2)     # (StabFmtCut)
    need = _follow_ours_call(pair, cut, 0)     # (its StabFmtNeed)
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    b = pair.new.image_bytes[need - pair.new.lo:pair.new.extent(need) - pair.new.lo]
    _fph_jt[:] = FPH_OWN + [(a, a + 4) for nm in ('__imp__sprintf', '__imp__vsprintf') for a in ours(pair, nm)] + [(i.operands[0].mem.disp, i.operands[0].mem.disp + 0x100) for i in md.disasm(b, need)
                  if i.mnemonic == 'jmp' and i.operands[0].type == capstone.x86.X86_OP_MEM]
    _fph_on(9)
    return [_fph(b'Patrol %d')]


def _fph_t():
    _fph_on(45)
    return _fph(b'Feindfahrt Nummer %d (lokalisierte Bezeichnung)')


acase('CPagePatrolHist::FillPatrolList', 'sh3exe', 0x00463760, '?FillPatrolList@CPagePatrolHist@@QAEXXZ', 'void',
      ('SH3B-12', 'A2-EXE-01'),
      _fph_n,
      then(trig([('a localised label of 45 characters: each line cut to 27 (1.4b: sprintf past buf[28])', _fph_t,
                  lambda r, o: returned(r) and _fph_labels(r) == [b'A' * 27] * 2 and o['outcome'] != 'return')]),
           lambda: _fph_on(None)),
      'trigger: the patrol label is cut to the 28-byte buffer (1.4b\'s overflow ran over its saved registers)',
      module=MOD, pops={obj(2) + 0x800 + 16 * 39: 4},
      own_reads=_fph_jt)     # (the sprintf / vsprintf IAT slots; StabFmtNeed's look at
#                                                                  the format, its jump table)


# --------------------------------------------------------------------------- MIS-10: a persistent group whose units ResetUnitObject keeps
FINDGROUP = 'imp:SimData.dll!?FindGroupByName@CMission@@QAEPAVCUnitGroup@@PBD@Z'
FINDUNIT = 'imp:SimData.dll!?FindUnitByName@CMission@@QAEPAVCUnit@@PBD0@Z'


def _due(persistent):
    """DoUnitEntryEvent(ev obj(1) (flags +0x44 2: remove, target +0x40 obj(10)), sim obj(2) (m_mission +0x7e4 obj(3),
    m_units +0x7ec obj(4), vtable obj(5): ResetUnitObject slot 11, a stub: the unit stays in its group)) on obj(0):
    no unit of that name; the group obj(6) (m_units +0x28 = [obj(8), obj(9)], leader +0x34 obj(8), persistent
    +0xb6), listed in the mission's m_groups (+0x27a0 = [obj(6)])."""
    ov = {obj(1) + 0x40: P(obj(10)) + P(2), obj(10): b'Convoy\0', obj(2) + 0x7e4: P(obj(3)), obj(2) + 0x7ec: P(obj(4)),
          obj(4): P(obj(5)), obj(6) + 0x28: P(obj(7)) + P(2) + P(2) + P(obj(8)), obj(7): P(obj(8)) + P(obj(9)),
          obj(8) + 0xb6: bytes([persistent]), obj(3) + 0x27a0: P(obj(11)) + P(1) + P(1), obj(11): P(obj(6))}
    ov.update(fake_vtable(obj(5), 20))
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, ov, {FINDUNIT: 0, FINDGROUP: obj(6)}, \
        [(0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(12)))]


acase('CMisUnitsConfig::DoUnitEntryEvent', 'sh3exe', 0x004b5bb0,
      '?DoUnitEntryEvent@CMisUnitsConfig@@QAEXPAVCEvent@@PAVCGameSim@@@Z', 'void', 'MIS-10',
      lambda pair: (name_func(pair, 0x004b2ad0, '?ForgetUnit@CContactsManager@@QAEXPAVCTypeID@@@Z'), _quiet_alloc(1, obj(15)),
                    [_due(0)])[-1],
      then(trig([('a persistent group whose units ResetUnitObject leaves in it: each unit reset once, then the group '
                  'deleted (1.4b looped on unit 0 for ever)', _due(1),
                  lambda r, o: returned(r) and len(calls_to(r, slot(obj(5), 11))) == 2 and
                  len(calls_to(r, 'DeleteGroup')) == 1 and o['outcome'] != 'return')]),
           lambda: _quiet_alloc(0)),
      'trigger: a persistent group\'s units are reset once each, the group deleted if still there', module=MOD,
      pops={obj(5) + 0x800 + 16 * 11: 4},
      follow=[(None, '??0?$TVector@PAVCUnit@@@@QAE@XZ'), (None, '?resize@?$TVector@PAUCCampaignRadioMsg@@@@QAEXJ@Z')])


# --------------------------------------------------------------------------- GB-06: the rows pointing into the refilled entries
STRDTOR = 'imp:msvcp71.dll!??1?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@XZ'
ROWS_TIDY = ('?_Tidy@?$vector@URow@?$TListModel@PAUCClassEntry@@@@V?$allocator@URow@?$TListModel@PAUCClassEntry@@@@@std@@'
             '@std@@IAEXXZ')


def _cfill(rows):
    """CNetClassModel::Fill on obj(0): m_rows +8 (begin / end / capacity: `rows` rows of 0x24 bytes at obj(13)),
    m_entries +0x24 (empty); the net state's FindPlayer answers no player for all 32 ids."""
    ov, rets = _netst(1, 0, {obj(0) + 8: P(obj(13) if rows else 0) + P(obj(13) + 0x24 * rows if rows else 0) * 2,
                             obj(0) + 0x24: bytes(16)})
    return regs(ecx=obj(0)), [0] * 12, ov, rets


def _cfill_on(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[STRDTOR] = b'\xc3'
    else:
        emucheck.INTRINSICS.pop(STRDTOR, None)
        _fp_quiet(None)


acase('CNetClassModel::Fill', 'sh3exe', 0x0048fbb0, '?Fill@CNetClassModel@@QAEXXZ', 'void', 'GB-06',
      lambda: (_cfill_on(1), [_cfill(0)])[-1],
      then(trig([('two rows left from the last fill: the row list emptied with the entries (1.4b kept rows pointing '
                  'into the freed entries)', lambda: _cfill(2),
                  lambda r, o: returned(r) and wint(r, obj(0) + 8) == 0 and wint(r, obj(0) + 0xc) == 0 and
                  obj(0) + 8 not in o['writes'])]), lambda: _cfill_on(0)),
      'trigger: Fill empties the rows with the entries they point into', module=MOD,
      follow=NETST_FOLLOW + [(None, ROWS_TIDY)], pops=NETST_POPS, own_reads=[(obj(0) + 8, obj(0) + 0x14)])


ROWS_TIDY_R = ('?_Tidy@?$vector@URow@?$TListModel@PAUCResultEntry@@@@V?$allocator@URow@?$TListModel@PAUCResultEntry@@@@@std@@'
               '@std@@IAEXXZ')


def _rfill(rows):
    """CNetResultsModel::Fill on obj(0): m_rows +8 (`rows` rows of 0x24 bytes at obj(13)), m_entries +0x24 (empty);
    the mission state (g_pGame -> m_sim -> m_units +0x7ec = obj(30)) with no player slot in use (all zero)."""
    ov = {obj(0) + 8: P(obj(13) if rows else 0) + P(obj(13) + 0x24 * rows if rows else 0) * 2, obj(0) + 0x24: bytes(16),
          obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x7ec: P(obj(30)), obj(30): bytes(0x10000)}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(0x20)),)]


acase('CNetResultsModel::Fill', 'sh3exe', 0x0048e3b0, '?Fill@CNetResultsModel@@QAEXXZ', 'void', 'GB-06',
      lambda: (_cfill_on(1), [_rfill(0)])[-1],
      then(trig([('two rows left from the last fill: the row list emptied with the entries', lambda: _rfill(2),
                  lambda r, o: returned(r) and wint(r, obj(0) + 8) == 0 and wint(r, obj(0) + 0xc) == 0 and
                  obj(0) + 8 not in o['writes'])]), lambda: _cfill_on(0)),
      'trigger: Fill empties the rows with the entries they point into', module=MOD,
      follow=[(None, ROWS_TIDY_R)], own_reads=[(obj(0) + 8, obj(0) + 0x14)])


# --------------------------------------------------------------------------- UI-01: CNetChat::Action after removing a line that does not fit
def _nchat(big):
    """CNetChat::Action(1.0) on obj(0) (its object reaches +0x10189: obj(1) unused): m_tail +0x17c = the line obj(3)
    (text +0 obj(4): 0x10000 characters when big, else 'hi'; id +4 7; time +8 0; prev +0xc the line obj(6) (text
    'old', time 5.0, prev none)); the line list (vtable obj(8) at +0x68: RemoveLine slot 1, a stub); the target +0x2c
    obj(9) (vtable obj(10): IsKindOf slot 2 answers no); m_atEnd / m_dirty (+0x10189 / +0x10188) 0."""
    ov = {obj(0) + 0x17c: P(obj(3)), obj(0) + 0x68: P(obj(8)), obj(0) + 0x2c: P(obj(9)), obj(0) + 0x10188: b'\0\0',
          obj(3): P(obj(4)) + P(7) + P(0) + P(obj(6)), obj(4): (b'x' * 0x10000 if big else b'hi') + b'\0',
          obj(6): P(obj(7)) + P(8) + P(f32_(5.0)) + P(0), obj(7): b'old\0', obj(9): P(obj(10))}
    ov.update(fake_vtable(obj(8), 4))
    ov.update(fake_vtable(obj(10), 4))
    return regs(ecx=obj(0)), [f32_(1.0)] + [0] * 11, ov, {slot(obj(10), 2): 0}


acase('CNetChat::Action', 'sh3exe', 0x004af420, '?Action@CNetChat@@UAEXM@Z', 'void', 'UI-01',
      lambda: [_nchat(0)],
      trig([('the newest line is 64 KB long: removed, and the loop goes on with the line before it (1.4b looped on '
             'the freed line)', _nchat(1), lambda r, o: returned(r) and
             [c['args'][:1] for c in calls_to(r, slot(obj(8), 1))] == [[7]] and o['outcome'] != 'return' and
             written(r, obj(6) + 8, 4) == P(f32_(4.0)))]),
      'trigger: after removing an oversized line the loop continues with the previous one', module=MOD,
      pops={obj(8) + 0x800 + 16: 4, obj(10) + 0x800 + 32: 4})


# --------------------------------------------------------------------------- SH3B-01: CPageSaveInGame::ScanDir's 50 names and the base name
def _scan_on(name=None, more=False):
    """_findfirst writing `name` (from obj(20)) into the find data, _findnext answering 0 (more) or -1, strrchr the
    name's last dot; strncpy real.  name None: off."""
    import emucheck
    keys = ['imp:%s!%s' % (d, n) for d in ('msvcr71.dll', 'MSVCR71.dll') for n in ('_findfirst', '_findnext', 'strrchr')]
    if name is None:
        for k in keys:
            emucheck.INTRINSICS.pop(k, None)
        _set_crt('strncpy', None)
        return
    ff = bytes.fromhex('8B442408C70000000000' '5657' '8D7814' 'BE') + P(obj(20)) + bytes.fromhex('ACAA84C075FA5F5EB801000000C3')
    fn = b'\xb8' + P(0 if more else M) + b'\xc3'
    sr = bytes.fromhex('8B44240405') + P(name.rindex(b'.')) + b'\xc3'
    for d in ('msvcr71.dll', 'MSVCR71.dll'):
        emucheck.INTRINSICS['imp:%s!_findfirst' % d] = ff
        emucheck.INTRINSICS['imp:%s!_findnext' % d] = fn
        emucheck.INTRINSICS['imp:%s!strrchr' % d] = sr
    _set_crt('strncpy', CRT_CODE['strncpy'])


def _scan(name):
    """ScanDir(obj(21) 'dir', obj(22) 'sav') on obj(0) (m_list +0x124 obj(2), vtable obj(3): AddItem slot 39; m_names
    from +0xa38, 50 x 0x100: the object's end)."""
    ov = {obj(0) + 0x124: P(obj(2)), obj(2): P(obj(3)), obj(20): name + b'\0', obj(21): b'dir\0', obj(22): b'sav\0'}
    ov.update(fake_vtable(obj(3), 40))
    return regs(ecx=obj(0)), [obj(21), obj(22)] + [0] * 10, ov


def _scan_t(name, more):
    _scan_on(name, more)
    return _scan(name)


acase('CPageSaveInGame::ScanDir', 'sh3exe', 0x0046f320, '?ScanDir@CPageSaveInGame@@QAEHPBD0@Z', 'int', 'SH3B-01',
      lambda: (_scan_on(b'Patrol 3.sav'), [_scan(b'Patrol 3.sav')])[-1],
      then(trig([('a directory of more than 50 saves: 50 names, nothing written past m_names[50] (1.4b: the 51st '
                  'and later past the object)', lambda: _scan_t(b'Patrol 3.sav', True),
                  lambda r, o: returned(r) and r['regs']['eax'] == 50 and len(calls_to(r, slot(obj(3), 39))) == 50 and
                  not any(obj(0) + 0x3e38 <= a < obj(1) for a in r['writes']) and
                  any(obj(0) + 0x3e38 <= a < obj(1) for a in o['writes'])),
                 ('a 257-character base name: skipped (1.4b: copied into base[0x100] past its end)',
                  lambda: _scan_t(b'L' * 257 + b'.s', False),
                  lambda r, o: returned(r) and r['regs']['eax'] == 0 and not calls_to(r, slot(obj(3), 39)))]),
           lambda: _scan_on(None)),
      'trigger: at most 50 names, a base name of 256+ characters skipped', module=MOD,
      pops={obj(3) + 0x800 + 16 * 39: 4})


# --------------------------------------------------------------------------- MIS-39: a state machine description cut short
MEMIN_READ = bytes.fromhex('5657' '8B442410' '8B5108' '3BD0' '7218' '8B7104' '8B7C240C' '51' '8BC8' 'F3A4' '59' '897104'
                           '294108' '5F5EC20800' '33C05F5EC20800')     # Read(buf, n): n bytes from the cursor +4, or 0


def _sml(data):
    """CStateMachineClass::Load(data, size) on obj(0) (m_states +0x10 = [obj(5)], the state's vtable obj(6): SetName
    slot 2): CreateMemInStream answers the stream obj(1) (vtable obj(2): Release 0, Read 1 for real from obj(3),
    ReadString 2 reads nothing)."""
    ov = {obj(0) + 0x10: P(obj(7)) + P(obj(7) + 4), obj(7): P(obj(5)), obj(5): P(obj(6)),
          obj(1): P(obj(2)) + P(obj(3)) + P(len(data)), obj(3): data}
    ov.update(fake_vtable(obj(2), 8))
    ov.update(fake_vtable(obj(6), 8))
    return regs(ecx=obj(0)), [obj(3), len(data)] + [0] * 10, ov, {'?CreateMemInStream@@YAPAVIInStream@@PAXI@Z': obj(1),
                                                                   slot(obj(2), 2): 0}


def _sml_on(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[slot(obj(2), 1)] = MEMIN_READ
    else:
        emucheck.INTRINSICS.pop(slot(obj(2), 1), None)


STATENAME = P(0x6cf46e74)
acase('CStateMachineClass::Load', 'statemachine', 0x10002030, '?Load@CStateMachineClass@SME@@UAE_NPAXI@Z', 'bool',
      'MIS-39', lambda pair: (name_func(pair, 0x100010f0, '?CreateMemInStream@@YAPAVIInStream@@PAXI@Z'), _sml_on(1),
                              [_sml(STATENAME + P(0)), _sml(b''), _sml(P(0x12345678))])[-1],
      then(trig([('a state-name chunk cut after its tag: no state named (1.4b indexed m_states with the uninitialised '
                  'index)', _sml(STATENAME), lambda r, o: returned(r) and not calls_to(r, slot(obj(6), 2)) and
                  (o['outcome'] != 'return' or calls_to(o, slot(obj(6), 2)))),
                 ('a state-name chunk with index 1 of 1 state: not named (1.4b: read past m_states)',
                  _sml(STATENAME + P(1)), lambda r, o: returned(r) and not calls_to(r, slot(obj(6), 2)) and
                  o['outcome'] != 'return')]), lambda: _sml_on(0)),
      'trigger: a state index that was not read or is out of range names no state', module=MOD,
      pops={obj(2) + 0x800 + 16 * 2: 8, obj(6) + 0x800 + 16 * 2: 4}, own_reads=[(obj(0) + 0x14, obj(0) + 0x18)])


# --------------------------------------------------------------------------- MIS-32 / MIS-15: an air base's crew rating, an air base of no platform
AIRSTRIKE = (0x00554c48, '?g_AirStrike@@3UCAirStrikeSettings@@A')     # m_dMaxRange +0, crew modifiers +8 (5 floats)
GETAIR_LAND = 'imp:SimData.dll!?GetAirGroup@CLand@@QAEPAVCAirGroup@@J@Z'
GETAIR_SEA = 'imp:SimData.dll!?GetAirGroup@CSea@@QAEPAVCAirGroup@@J@Z'


def _airb(rating, plat):
    """UpdateAirStrikes as _air with one air base (type 406, side 0, crew rating +0x98) in range (g_AirStrike's
    m_dMaxRange 1e9; crew modifiers 0.5 .. 2.5, then 9.0 past them); FindPlatform answers obj(10) or none, its air
    group none (the base loop ends there)."""
    rg, args, ov, rets, data = _air(0, 0x196)
    ov[obj(4) + 0x98] = P(rating & M)
    ov[obj(1) + 0x7e8] = P(obj(9))
    rets.update({FINDPLAT: obj(10) if plat else 0, GETAIR_LAND: 0, GETAIR_SEA: 0})
    st = struct.pack('<d', 1e9) + b''.join(f32_(0.5 * (k + 1)).to_bytes(4, 'little') for k in range(5)) + \
        f32_(9.0).to_bytes(4, 'little') * 8
    return rg, args, ov, rets, data + [AIRSTRIKE + (st,)]


def _crew_read(r, base, rating):
    return any(k[0] == base + 8 + 4 * rating for k in r['reads'])


_airb_va = []


def _airb_n(pair):
    _air_n(pair)
    _airb_va[:] = ours(pair, AIRSTRIKE[1])
    return [_airb(k, 1) for k in (0, 2, 4)]


acase('CMisUnitsConfig::UpdateAirStrikes (air base)', 'sh3exe', 0x004bf4d0, '?UpdateAirStrikes@CMisUnitsConfig@@QAEXXZ',
      'void', ('MIS-32', 'MIS-15'), _airb_n,
      then(trig([('an air base of crew rating %d: the modifier of rating %d (1.4b read past the five)' % (k, c),
                  _airb(k, 1), lambda r, o, k=k, c=c: returned(r) and _crew_read(r, _airb_va[0], c) and
                  not _crew_read(r, _airb_va[0], k) and _crew_read(o, AIRSTRIKE[0], k)) for k, c in ((7, 4), (-3, 0))] +
                [('an air base whose class has no platform: skipped (1.4b asked the null platform for its air group)',
                  _airb(2, 0), lambda r, o: returned(r) and not calls_to(r, 'GetAirGroup') and
                  calls_to(o, 'GetAirGroup'))]),
           lambda: _quiet_alloc(False)),
      'trigger: the crew rating is clamped to the five modifiers; a base without a platform is skipped', module=MOD,
      follow=[(0x004bc3c0, TVEC_UNIT)], own_reads=[(obj(4) + 0x5c, obj(4) + 0x60)])


# --------------------------------------------------------------------------- SH3B-22: a transfer with no flotilla selected
def _xfer(sel):
    """CPageTransfer::Message(0xaaaa0004, 0x15000013 (Transfer), 0) on obj(0): CanTransfer answers yes; m_sel +0x318;
    the career (gi) m_flotillaIdx +0x1d9e3c 2, m_status[] +0x72c (obj(3) each)."""
    ov, data = _game({0x1d9e3c: P(2)})
    ov.update({obj(0) + 0x318: P(sel & M), obj(0) + 0x72c: P(obj(3)) * 16})
    return regs(ecx=obj(0)), [0xaaaa0004, 0x15000013, 0] + [0] * 9, ov, {'?CanTransfer@CPageTransfer@@QAE_NXZ': 1}, data


acase('CPageTransfer::Message', 'sh3exe', 0x004664f0, '?Message@CPageTransfer@@UAEHHII@Z', 'int', 'SH3B-22',
      lambda pair: (name_func(pair, 0x00465da0, '?CanTransfer@CPageTransfer@@QAE_NXZ'),
                    name_func(pair, 0x004ce840, '?Message@MenuGroup@@UAEHHII@Z'),
                    [_xfer(-1)[:3] + ({'?CanTransfer@CPageTransfer@@QAE_NXZ': 0},) + _xfer(-1)[4:]])[-1],
      trig([('Transfer with no flotilla selected (m_sel -1): nothing changed, the message passed on (1.4b saved -1 as '
             'the career\'s flotilla)', _xfer(-1), lambda r, o: returned(r) and not r['writes'] and
             len(calls_to(r, 'Message@MenuGroup')) == 1 and
             (o['outcome'] != 'return' or wint(o, obj(0x30) + 0x1d9e3c) == M))]),
      'trigger: a transfer needs a selected flotilla', module=MOD, own_reads=[(obj(0) + 0x318, obj(0) + 0x31c)])


# --------------------------------------------------------------------------- SH3B-47: an order id past the string table
def _getstr_quiet(val):
    """CMenuStrings::GetString answering val silently (ours asks twice when it is not null); None: off."""
    import emucheck
    if val is None:
        emucheck.INTRINSICS.pop(GETSTR, None)
        emucheck.SILENT.discard(GETSTR)
    else:
        emucheck.INTRINSICS[GETSTR] = b'\xb8' + P(val) + b'\xc2\x04\x00'
        emucheck.SILENT.add(GETSTR)


FORMATTIME = 'imp:SimData.dll!?FormatTime@@YAPADJ@Z'


def _ucb(s):
    """CPageLayout::UpdateCrewBar(g obj(1), sel 3, false, 1 line) on obj(0) (m_szCrewBarText +0x190): one log line
    (next +4 none, m_nC +0xc 1, text +0x14 obj(2) 'Dive', order +0x1c 3, time +0x24); FormatTime answers obj(3); the
    order's string (GetString 0x819) s."""
    _getstr_quiet(s)
    ov = {obj(1) + 4: P(0), obj(1) + 0xc: P(1), obj(1) + 0x14: P(obj(2)), obj(1) + 0x1c: P(3), obj(1) + 0x24: P(1200),
          obj(2): b'Dive\0', obj(3): b'12:00\0', obj(4): b'Order\0'}
    return regs(ecx=obj(0)), [obj(1), 3, 0, 1] + [0] * 8, ov, {FORMATTIME: obj(3)}


acase('CPageLayout::UpdateCrewBar', 'sh3exe', 0x0047bb50, '?UpdateCrewBar@CPageLayout@@QAEXPAVCLogText@@H_NH@Z', 'void',
      ('SH3B-47', 'SH3B-52'), lambda pair: (name_func(pair, 0x004ca800, GETSTR), [_ucb(obj(4))])[-1],
      then(trig([('an order with no string (GetString null): an empty order name (1.4b: strlen(NULL))', lambda: _ucb(0),
                  lambda r, o: returned(r) and o['outcome'] != 'return')]), lambda: _getstr_quiet(None)),
      'trigger: an order id past the string table shows no name', module=MOD)


# --------------------------------------------------------------------------- GA-13: a 0-player network session
READBIN = 'imp:FileManager.dll!?ReadBinaryFile@@YAPADPADPAH@Z'
WRITEBIN = 'imp:FileManager.dll!?WriteBinaryFile@@YA_NPAD0H_N@Z'
GETDATAPATH = 'imp:FileManager.dll!?GetDataPath@@YAPADXZ'
NGS_FUNCS = ((0x0040a480, '?StartNetGame@@YAHXZ'),
             (0x0043dd70, '?Ask@CPageMessage@@QAEHPAD0H@Z'), (0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
             (0x004ceb80, '?Open@MenuPage@@QAEXIM@Z'), (0x004ce840, '?Message@MenuGroup@@UAEHHII@Z'))


def _ngs(humans, maxp):
    """CPageNetGameSettings::Message(BUTTON_RELEASED, 0x58000003 (Start), 0) on obj(0): m_humanPlayers +0x291c,
    m_dir +0x2920 'mp/', the mission list +0x108 obj(1) (items +0x10c obj(2) = ['M1'], selection +0x110 0); atoi of
    m_maxPlayers answers maxp; the mission file reads and writes back; g_pGame obj(0x20) (its net block zeroed)."""
    ov = {obj(0) + 0x108: P(obj(1)), obj(0) + 0x291c: P(humans) + b'mp/\0', obj(1) + 0x10c: P(obj(2)) + P(0),
          obj(2): P(obj(3)), obj(3): b'M1\0', obj(0x20): bytes(0x800), obj(5): b'data', obj(6): b'C:/d\0'}
    rets = {'imp:msvcr71.dll!atoi': maxp, READBIN: obj(5), WRITEBIN: 1, GETDATAPATH: obj(6),
            '?Ask@CPageMessage@@QAEHPAD0H@Z': 0, '?StartNetGame@@YAHXZ': 0, '?Message@MenuGroup@@UAEHHII@Z': 0}
    return regs(ecx=obj(0)), [0xaaaa0004, 0x58000003, 0] + [0] * 9, ov, rets, \
        [G_PGAME + (P(obj(0x20)),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))]


def _ngs_n(pair):
    for va, sym in NGS_FUNCS:
        name_func(pair, va, sym)
    return [_ngs(4, 2), _ngs(2, 2)]


def _itoa_arg(r):
    c = calls_to(r, '_itoa')
    return c[0]['args'][0] if len(c) == 1 else None


acase('CPageNetGameSettings::Message', 'sh3exe', 0x00487680, '?Message@CPageNetGameSettings@@UAEHHII@Z', 'int', 'GA-13',
      _ngs_n,
      trig([('Start with 0 human players of 4: the session is opened for 1 (1.4b: for 0)', _ngs(0, 4),
             lambda r, o: _itoa_arg(r) == 1 and _itoa_arg(o) == 0)]),
      'trigger: a session is never set to 0 players', module=MOD,
      follow=[(0x004825c0, '?GetSelText@CListBoxH@@QAEPADXZ')],     # (inline in 1.4b)
      own_reads=[(obj(0) + 0x2920, obj(0) + 0x2930), (obj(3), obj(3) + 8), (obj(0x20) + 0x254, obj(0x20) + 0x255)])
#                (GA-12's length test of the path parts; its terminator of m_missionFile)


# --------------------------------------------------------------------------- SH3B-46: the local player's record from a peer not in the roster
NSES = obj(0) + 0x108     # (the CPageNetSession message-handler base: the page at -0x108)


def _nses_hm(src, opt3=0):
    """CPageNetSession::HandleMessage(msg obj(1): type +0x28 2, value +0x2c 3 = the local id) on NSES: the session
    chain of mp() (the state's GetLocalID slot 15 = 3; GetSessionState answers MP_STATE: FindPlayer = the peer's
    record obj(2) (boat +0x?, side) or none, GetLocalPlayer MP_PLAYER); g_pGame obj(0x30)'s m_options[2] / [3]
    (+0x14e / +0x14f) 1 / opt3."""
    ov, rets = mp(rets={slot(obj(0x27), 15): 3, slot(obj(0x27), 13): obj(2) if src else 0,
                        '?GetSessionState@@YAHPAUIMultiplayerSession@@@Z': MP_STATE})
    ov.update({obj(1) + 0x28: P(2) + P(3), obj(0x30) + 0x14e: bytes([1, opt3]), obj(2): bytes(0x40)})
    return regs(ecx=NSES), [obj(1)] + [0] * 11, ov, rets, [G_PGAME + (P(obj(0x30)),)]


acase('CPageNetSession::HandleMessage', 'sh3exe', 0x004830a0,
      '?HandleMessage@CPageNetSession@@UAE_NPAVIBaseObject@MsgNet@@@Z', 'bool', 'SH3B-46',
      lambda pair: (name_func(pair, 0x00403f40, '?GetSessionState@@YAHPAUIMultiplayerSession@@@Z'),
                    name_func(pair, 0x00482f10, '?SendSettings@CPageNetSession@@QAEXH@Z'),
                    [_nses_hm(1), _nses_hm(1, 1)])[-1],
      trig([('the local player\'s record arrives from a peer the roster does not hold: ignored (1.4b copied the '
             'side from the null record)', _nses_hm(0), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and
             not calls_to(r, 'SendSettings') and o['outcome'] != 'return')]),
      'trigger: no adoption from a record that is not there', module=MOD,
      follow=[(None, GMM), (None, '?GetMultiplayerState@@YAPAUINetState@@XZ')],
      pops={obj(0x21) + 0x800 + 16 * 5: 12, obj(0x23) + 0x800 + 16 * 3: 12, obj(0x25) + 0x800 + 16 * 15: 0,
            obj(0x27) + 0x800 + 16 * 15: 4, obj(0x27) + 0x800 + 16 * 13: 8, obj(0x27) + 0x800 + 16 * 14: 0})


# --------------------------------------------------------------------------- MIS-02: ColumnsNo 0 / fewer convoy ships than columns
def _agu(cols, cat=1):
    """CUnitGroup::ArrangeGroupUnits(special obj(5), convoy obj(6) (both empty), cols, 500) on obj(0): category +0x1c,
    two units +0x28 / +0x2c (obj(2), obj(3)), the leader +0x34 obj(2) (x +8 1000.0, z +0x10 2000.0)."""
    ov = {obj(0) + 0x1c: P(cat), obj(0) + 0x28: P(obj(1)) + P(2) + P(2) + P(obj(2)), obj(1): P(obj(2)) + P(obj(3)),
          obj(2) + 8: struct.pack('<dd', 1000.0, 2000.0), obj(3) + 8: struct.pack('<dd', 0.0, 0.0),
          obj(2) + 0x78: P(0), obj(3) + 0x78: P(0), obj(5): bytes(0x40), obj(6): bytes(0x40)}
    return regs(ecx=obj(0)), [obj(5), obj(6), cols & M, 500] + [0] * 8, ov


acase('CUnitGroup::ArrangeGroupUnits', 'simdata', 0x10018ed0,
      '?ArrangeGroupUnits@CUnitGroup@@QAEXAAVCUnitNamesList@@0HH@Z', 'void', 'MIS-02',
      lambda pair: (name_func(pair, 0x100186e0, '?PivotAroundLeader@CUnitGroup@@QAEXM@Z'),
                    [_agu(c, k) for c in (1, 2, 3) for k in (1, 2)])[-1],
      trig([('ColumnsNo 0 (category %d): laid out as one column (1.4b divided by zero)' % k, _agu(0, k),
             lambda r, o: returned(r) and o['outcome'] != 'return') for k in (1, 2)]),
      'trigger: a group with ColumnsNo 0 is arranged in one column', module=MOD)


# --------------------------------------------------------------------------- SH3A-38: RecoverCrew's list[25]
DCCAT = (0x00541c6c, '?g_dcCategory@@3HA')


def _rcrew(fit, cat=0):
    """CPageBarracks::RecoverCrew(0.5, cat) on obj(0): the category's range (g_CrewRanges[cat]) records 13 ..
    13 + fit, all present (id 5) and fit (hit points +0xa0 = 1.0); the other records absent; damage control
    elsewhere (g_dcCategory -1)."""
    b = bytearray(140 * 0xe4)
    for i in range(140):
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i in range(13, 13 + fit):
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(5)
        b[i * 0xe4 + 0xa0:i * 0xe4 + 0xa4] = P(f32_(1.0))
    rg = bytearray(96)
    rg[cat * 8:cat * 8 + 8] = P(13) + P(13 + fit)
    return regs(ecx=obj(0)), [f32_(0.5), cat] + [0] * 10, {}, {}, \
        [GCREW + (bytes(b),), GCREWRANGES + (bytes(rg),), DCCAT + (P(M),)]


acase('CPageBarracks::RecoverCrew', 'sh3exe', 0x00427bc0, '?RecoverCrew@CPageBarracks@@QAEXMH@Z', 'void', 'SH3A-38',
      lambda pair: (name_func(pair, 0x0042a750, '?TickRecovery@CPageBarracks@@QAEXH@Z'),
                    [_rcrew(n, c) for n in (0, 3, 10) for c in (0, 3)])[-1],
      trig([('%d fit men in the category: the list holds 25 (1.4b wrote past list[25] over its stack frame)' % n,
             _rcrew(n), lambda r, o: returned(r) and o['outcome'] != 'return') for n in (30, 40)]),
      'trigger: the casualty list keeps to its 25 entries', module=MOD)


# --------------------------------------------------------------------------- MIS-11: a cycle of waypoints that makes no progress
def _evu(dist, chance=100):
    """CMissionEngine::EvolveUnit(unit obj(1), 60 s) on obj(0) (m_nDate / m_nTime +0x34 19410101 / 1200): the unit
    spawned (+0x48), not human (+0x60 0), in its period (+0xa4.. 0 0 19451231 0), speed +0x7c 5 kn, at (100, 200)
    (+8 / +0x10), one waypoint obj(3) (+0x28 / +0x2c, current +0x34 0, no group +0x74, no delete +0xa0) `dist` m
    north, speed 5, Loop to itself (+0x28 0) with chance `chance` (RandomInt answers 0)."""
    ov = {obj(0) + 0x34: P(19410101) + P(1200), obj(1) + 8: struct.pack('<ddf', 100.0, 200.0, 0.0),
          obj(1) + 0x28: P(obj(2)) + P(1) + P(1) + P(0), obj(1) + 0x48: b'\x01', obj(1) + 0x60: P(0),
          obj(1) + 0x74: P(0) + P(0) + P(f32_(5.0)), obj(1) + 0xa0: b'\0\0\0\0' + P(0) * 2 + P(19451231) + P(0),
          obj(2): P(obj(3)), obj(3) + 8: struct.pack('<ddf', 100.0, 200.0 + dist, 0.0), obj(3) + 0x20: P(f32_(5.0)),
          obj(3) + 0x28: P(0) + P(chance)}
    return regs(ecx=obj(0)), [obj(1), 0, 0x404e0000] + [0] * 9, ov, {'?RandomInt@@YAHH@Z': 0}


acase('CMissionEngine::EvolveUnit', 'missionengine', 0x10001460, '?EvolveUnit@CMissionEngine@@AAEXPAVCUnit@@N@Z', 'void',
      'MIS-11', lambda pair: (name_func(pair, 0x100010b0, '?RandomInt@@YAHH@Z'), [_evu(1000.0), _evu(50.0, 0)])[-1],
      trig([('a single waypoint at the unit\'s position that loops to itself for sure: the step ends after a cycle '
             '(1.4b looped for ever)', _evu(0.0), lambda r, o: returned(r) and o['outcome'] == 'timeout')]),
      'trigger: a no-progress cycle of fixed transitions ends the step', module=MOD,
      follow=[(0x10001190, '?OffsetWithMeters@CEarthCoords@@QAEXNNM@Z'), (0x100011c0, '?AngleTo@CEarthCoords@@QAEMAAV1@@Z'),
              (None, '?InPeriod@@YA_NJJJJJJ@Z')],
      own_reads=[(obj(1) + 0xa8, obj(1) + 0xac), (obj(1) + 0xb0, obj(1) + 0xb4)])     # (InPeriod's arguments: inline in 1.4b)


# --------------------------------------------------------------------------- MIS-48: a graph that loads after the controller's first frame
def _smc(machine):
    """StateMachineCtl::Action(0.1) on obj(0) (vtable obj(8)), initialised (+0x85): the wrapper +0x88 obj(3) (vtable
    obj(4): GetMachine slot 20 = obj(7), Pause 19), the object +0x8c obj(5) (child +0x30 obj(6) = m_pChild +0x90),
    the action instance +0x94 obj(1) (vtable obj(2): IsValid 10 (yes), Init 11, Set 12; m_pMachine +0x4c)."""
    ov = {obj(0): P(obj(8)), obj(0) + 0x85: b'\x01', obj(0) + 0x88: P(obj(3)) + P(obj(5)) + P(obj(6)) + P(obj(1)),
          obj(5) + 0x30: P(obj(6)), obj(1): P(obj(2)), obj(1) + 0x4c: P(machine), obj(3): P(obj(4))}
    for v in (2, 4, 8):
        ov.update(fake_vtable(obj(v), 24))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {slot(obj(4), 20): obj(7), slot(obj(2), 10): 1}


acase('StateMachineCtl::Action', 'statemachinectl', 0x10002510, '?Action@StateMachineCtl@@UAEXM@Z', 'void', 'MIS-48',
      lambda: [_smc(obj(7))],
      trig([('the instance has no machine yet and the wrapper\'s graph has loaded since: bound to it (Set) (1.4b left '
             'the instance without a machine)', _smc(0), lambda r, o: returned(r) and
             [c['args'][:2] for c in calls_to(r, slot(obj(2), 12))] == [[obj(5), obj(7)]] and
             not calls_to(o, slot(obj(2), 12)))]),
      'trigger: an instance without a machine is bound once the graph is there', module=MOD,
      pops={obj(2) + 0x800 + 16 * 12: 8}, own_reads=[(obj(1) + 0x4c, obj(1) + 0x50)])


# --------------------------------------------------------------------------- SH3A-30: the screenshot's allocation and its BMP row padding
GETVIEWPORT = 'imp:Kernel.dll!?GetViewport@@YAXAAH0@Z'
GETSCRPIX = 'imp:Kernel.dll!?GetScreenPixels@@YAXHHHHPAXPAW4PixelFormat@@PAW4DataType@@@Z'


def _ss(w, h, fmt, data=obj(5)):
    """SaveScreenshot(obj(1)): GetViewport answers w x h, EngAlloc data (silently), GetScreenPixels the pixel format
    fmt (9: RGB, written to a file), fopen obj(9)."""
    import emucheck
    emucheck.INTRINSICS[GETVIEWPORT] = bytes.fromhex('8B442404C700') + P(w) + bytes.fromhex('8B442408C700') + P(h) + b'\xc3'
    emucheck.INTRINSICS[GETSCRPIX] = bytes.fromhex('8B442418C700') + P(fmt) + b'\xc3'
    _quiet_alloc(True, data)
    return regs(), [obj(1)] + [0] * 11, {obj(1): b'shot.bmp\0'}, {'imp:msvcr71.dll!fopen': obj(9)}


def _ss_off():
    import emucheck
    for k in (GETVIEWPORT, GETSCRPIX):
        emucheck.INTRINSICS.pop(k, None)
    _quiet_alloc(False)


def _fwrites(r):
    return [c['args'][1:3] for c in calls_to(r, 'fwrite')]


acase('SaveScreenshot', 'sh3exe', 0x004016f0, '?SaveScreenshot@@YAXPBD@Z', 'void', 'SH3A-30',
      lambda: [_ss(640, 480, 8)],
      then(trig([('no memory for the pixels (EngAlloc null): nothing read or written (1.4b read the screen into null)',
                  lambda: _ss(4, 2, 9, 0), lambda r, o: returned(r) and len(r['calls']) == 1 and calls_to(o, 'GetScreenPixels')),
                 ('a 3 x 2 screen: each 9-byte row written and padded to 12 (1.4b: one unpadded block)',
                  lambda: _ss(3, 2, 9), lambda r, o: returned(r) and
                  _fwrites(r) == [[1, 14], [1, 40], [1, 9], [1, 3], [1, 9], [1, 3]] and
                  _fwrites(o) == [[1, 14], [1, 40], [3, 6]])]), _ss_off),
      'trigger: no screenshot without memory; the BMP rows are padded to 4 bytes', module=MOD,
      follow=[(None, '?StabWriteBmpRows@@YAXPAU_iobuf@@PBXHH@Z')])


# --------------------------------------------------------------------------- A2-EXE-19: the hover zoom queries the camera only when needed
def _pick(hovered=0):
    """CUnitPicker::Pick(no camera, 10, 20, false) on obj(0) (m_hovered +4); g_pGame obj(0x20) with the camera
    manager +0xe4 obj(0x22) (vtable obj(0x23): Query slot 3)."""
    ov = {obj(0): P(0) + P(hovered) + P(0) * 4, obj(0x20) + 0xe4: P(obj(0x22)), obj(0x22): P(obj(0x23)),
          obj(3) + 0x68: b'\x01'}     # (obj(3): selectable)
    ov.update(fake_vtable(obj(0x23), 8))
    return regs(ecx=obj(0)), [0, 10, 20, 0] + [0] * 8, ov, {'?FindOrderCtl@@YAPAUsController@@PAUsObject@@IPAPAU2@@Z': 0}, \
        [G_PGAME + (P(obj(0x20)),)]


ZOOMCAM = 's_stabZoomCam (UnitPicker.cpp)'
PICK_OWN = []       # (own_reads: s_stabZoomCam, filled per build by _pick_zoomcam)


def unnamed_static(pair, sym):
    """Our function sym's one absolute operand in writable data that is no switch / Enabled static and starts no
    name of the map (a file static of ours: its address moves with every data change, so it is found per build)."""
    import emucheck
    st = set(emucheck.stab_statics(pair.new))
    out = []
    for a in pair.mem_operands(sym, 0x1000):
        s = pair.new.pe.section_of(a)
        if s and s[3] & emucheck.SCN_WRITE and a not in st and pair.new.pe.containing(a)[1] != 0 and a not in out:
            out.append(a)
    assert len(out) == 1, '%s: unnamed statics %s' % (sym, [hex(a) for a in out])
    return out[0]


PICK_SYM = '?Pick@CUnitPicker@@QAEPAVFocusable3DObj@@PAUsCamera@@HH_N@Z'
PICK_OWN = [(0x0057be00, 0x0057be04)]     # s_stabZoomCam: a pending zoom-out, ours only (set by _pick_zoomcam)


def _pick_zoomcam(pair):
    """s_stabZoomCam: the static our Pick reads (no map name)."""
    a = unnamed_static(pair, '?Pick@CUnitPicker@@QAEPAVFocusable3DObj@@PAUsCamera@@HH_N@Z')
    for k in range(4):
        pair.new.by_name[ZOOMCAM + str(k)] = a + k
    PICK_OWN[:] = [(a, a + 4)]


def _queries(r):
    return [c['args'][0] for c in calls_to(r, slot(obj(0x23), 3))]


def _pick_on(pair, f):
    out = []
    for h in (0,):
        ro, rn = run2(pair, f, _pick(h), switches=['FixCrewHoverZoom'])
        out.append(('FixCrewHoverZoom on, no zoom-in pending (hovered %#x): only the hover query 0xce48e007, the '
                    'camera (0xce48e009) is not asked (1.4b: %s)' % (h, _queries(ro)),
                    returned(rn) and _queries(rn) == [0xce48e007] == _queries(ro)))
    return out


acase('CUnitPicker::Pick', 'sh3exe', 0x004a2ec0, '?Pick@CUnitPicker@@QAEPAVFocusable3DObj@@PAUsCamera@@HH_N@Z', 'ptr',
      'A2-EXE-19', lambda pair: (name_func(pair, 0x004a2b60, '?FindOrderCtl@@YAPAUsController@@PAUsObject@@IPAPAU2@@Z'),
                                 _pick_zoomcam(pair), [_pick(), _pick(obj(3))])[-1], _pick_on,
      'trigger: with no zoom-out pending the camera object is not queried each frame', module=MOD,
      switches=['FixCrewHoverZoom'], pops={obj(0x23) + 0x800 + 16 * 3: 12}, own_statics=[ZOOMCAM + str(k) for k in range(4)],
      own_reads=PICK_OWN)     # (s_stabZoomCam: a pending zoom-out, ours only)


# --------------------------------------------------------------------------- SH3B-11: the patrol report's equipment name
STRRCHR = bytes.fromhex('8B54240433C08A0A3A4C240875028BC284C9740342EBEFC3')


PH_LOG = obj(0x50)


def _sprintf_spy(n):
    """_sprintf_a(n) that first puts the canary 'ZZZZ' in the 4 bytes before a stack destination and, for the report
    text (m_textBuf obj(0)+0x110), logs the 4 bytes before its 21st argument (the equipment name) to PH_LOG."""
    return (bytes.fromhex('8B4424043D00002000') + bytes.fromhex('7307C740FC5A5A5A5A') + b'\x3d' + P(obj(0) + 0x110) +
            bytes.fromhex('750C8B4424588B40FCA3') + P(PH_LOG) + _sprintf_a(n))


def _phist(path, n, spy=False):
    """CPagePatrolHist::ShowPatrol(0) on obj(0) (m_textBuf +0x110): career 0 (GetCurrentCareer), m_curPatrol
    (+0x1d9b00) 1; patrol record obj(0x40) (m_patrols[0] +0x1d9944), career record obj(0x41) (m_careers[0]
    +0x1d9b28) with the E01 equipment path +0x1cc; sprintf writes n 'A's, strrchr runs for real."""
    _set_crt('sprintf', (_sprintf_spy if spy else _sprintf_a)(n))
    _set_crt('strrchr', STRRCHR)
    import emucheck
    emucheck.SILENT.update(('imp:msvcr71.dll!strrchr', 'imp:MSVCR71.dll!strrchr'))     # (ours: '/' and '\\' (SH3A-07))
    gi = obj(0x30)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9b00: P(1), gi + 0x1d9944: P(obj(0x40)),
          gi + 0x1d9b28: P(obj(0x41)), obj(0x40): bytes(0x6dd8), obj(0x41): bytes(0x5d0),
          obj(0x41) + 0x1cc: path.encode() + b'\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {'?GetCurrentCareer@CGameInfo@@QAEHXZ': 0, 'imp:msvcr71.dll!_strcmpi': 1}, \
        [G_PGAME + (P(obj(0x20)),)]


def _phist_off():
    _set_crt('sprintf', None)
    _set_crt('strrchr', None)
    import emucheck
    emucheck.SILENT.difference_update(('imp:msvcr71.dll!strrchr', 'imp:MSVCR71.dll!strrchr'))


acase('CPagePatrolHist::ShowPatrol', 'sh3exe', 0x00462500, '?ShowPatrol@CPagePatrolHist@@QAEXH@Z', 'void', 'SH3B-11',
      lambda pair: (name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ'),
                    [_phist('data/Menu/emblems/e1.tga', 8), _phist('data/x/abcd', 8)])[-1],
      then(trig([('an equipment file name of 2 characters: not cut (1.4b wrote a 0 2 bytes before the name buffer)',
                  lambda: _phist('data/x/ab', 2, True), lambda r, o: returned(r) and
                  written(r, PH_LOG, 4) == b'ZZZZ' and written(o, PH_LOG, 4) == b'ZZ\0Z')]), _phist_off),
      'trigger: a name shorter than its 4-character extension is shown as it is', module=MOD)


# --------------------------------------------------------------------------- A3-G2-02: Page Down on an empty list box
MENUINPUT = (0x00565560, '?g_MenuInput@@3VCMenuInput@@A')
MENUFOCUS = (0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A')


def _lbact(n, pgdn=True):
    """MenuListBox::Action(0) on obj(0) with the focus (g_MenuFocus_p3): m_sel +0x110 0, m_visible +0x11c 4, m_top
    +0x120 0, m_numItems +0x124 n, parent +0x54 obj(1) (vtable obj(2): Message slot 3), ID +0xc 7; g_MenuInput with
    VK_NEXT released (m_released +0x100) and the mouse elsewhere (IsMouseOver false)."""
    mi = bytearray(0x300)
    mi[0x122] = 1 if pgdn else 0
    ov = {obj(0) + 0xc: P(7), obj(0) + 0x54: P(obj(1)), obj(0) + 0x110: P(0) * 3 + P(4) + P(0) + P(n), obj(1): P(obj(2))}
    ov.update(fake_vtable(obj(2), 8))
    return regs(ecx=obj(0)), [0] * 12, ov, {'?IsMouseOver@CMenuInput@@QAE_NPAVMenuItem@@@Z': 0}, \
        [MENUINPUT + (bytes(mi),), MENUFOCUS + (P(obj(0)),)]


def _lb_names(pair):
    name_func(pair, 0x004ca290, '?IsMouseOver@CMenuInput@@QAE_NPAVMenuItem@@@Z')
    name_func(pair, 0x004ca450, '?ClearReleased@CMenuInput@@QAEXH@Z')


acase('MenuListBox::Action', 'sh3exe', 0x004d3130, '?Action@MenuListBox@@UAEXM@Z', 'void', 'A3-G2-02',
      lambda pair: (_lb_names(pair), [_lbact(n, k) for n in (0, 3, 9) for k in (False, True) if n or not k])[-1],
      trig([('Page Down on an empty list: no selection -1, no selection change reported (1.4b: m_sel = m_top = -1 and '
             'Message 0xaaaa000e)', _lbact(0), lambda r, o: returned(r) and not calls_to(r, slot(obj(2), 3)) and
             written(o, obj(0) + 0x110, 4) == P(M) and calls_to(o, slot(obj(2), 3)) and
             no_obj_writes(r, obj(0) + 0x110, obj(0) + 0x124))]),
      'trigger: Page Down on an empty list box changes nothing', module=MOD,
      pops={obj(2) + 0x800 + 16 * 3: 12})


# --------------------------------------------------------------------------- UI-15: CDial::Load's SndList names and missing keys
EVSINK = (0x00566198, '?g_MenuEventSink@@3PAUsVirtual@@A')


SSCANF_W = bytes.fromhex('8B4424088B4C240C807801667511C7010000003F8B4C2410C7010000403FC3C70100000000C3')


def _sscanf(on):
    """sscanf writing 0.5 / 0.75 for "%f,%f" and 0 for "0x%X" (on), or the stub (reads nothing)."""
    _set_crt('sscanf', SSCANF_W if on else None)


def _dial(snd, nsnd=1, scan=True):
    """CDial::Load(values obj(3), 2, ini obj(1)) on obj(0): the ini (vtable obj(2): GetInt slot 10 answers Type 5,
    GetStringPtr 8 every key the string obj(5) = snd, YesNo 16 false, GetFloat 12 0); sscanf as _sscanf(scan); atoi answers nsnd; no menu event sink."""
    _sscanf(scan)
    ov = {obj(1): P(obj(2)), obj(5): snd.encode() + b'\0'}
    ov.update(fake_vtable(obj(2), 24))
    return regs(ecx=obj(0)), [obj(3), 2, obj(1)] + [0] * 9, ov, \
        {slot(obj(2), 10): 5, slot(obj(2), 8): obj(5), slot(obj(2), 16): 0, 'imp:msvcr71.dll!atoi': nsnd}, \
        [EVSINK + (P(0),)]


def _dial_names(pair):
    for va, n in ((0x004a1270, '?Init@CDial@@QAEXPADPAMHMMMMIM@Z'), (0x004a15f0, '?SetSounds@CDial@@QAEXHM@Z'),
                  (0x004a1680, '?AddSound@CDial@@QAEXMH@Z'), (0x0050f2b0, '?GetCommandMask@SH3Commands@@SAHPBDD@Z')):
        name_func(pair, va, n)
    name_static(pair, 'CDial::Load ""', 0x0051da7c, (0x004a1790, None, pair.new.by_name['?Load@CDial@@QAEXPAMHPAVCIniFile@@@Z']))


def _init_ranges(r):
    return [c['args'][3:7] for c in calls_to(r, '?Init@CDial')]


acase('CDial::Load', 'sh3exe', 0x004a1790, '?Load@CDial@@QAEXPAMHPAVCIniFile@@@Z', 'void', 'UI-15',
      lambda pair: (_dial_names(pair), [_dial('1,click,5'), _dial('2,a,1,bb,2', 2), _dial('', 0)])[-1],
      then(trig([('a SndList sound name of 400 characters: the name buffer (128) keeps 127 of them (1.4b wrote past '
             'snd[128] over its stack frame)', lambda: _dial('1,' + 'Q' * 400 + ',5'),
             lambda r, o: returned(r) and o['outcome'] != 'return'),
                 ('no DialVal / RealVal / Dial / CrtVal / NewVal (sscanf reads nothing): ranges 0..1, no item looked up',
             lambda: _dial('', 0, False), lambda r, o: returned(r) and
             _init_ranges(r) == [[0, f32_(1.0), 0, f32_(1.0)]] and _init_ranges(o) != _init_ranges(r))]),
      lambda: _sscanf(False)),
      'trigger: the sound name keeps to its buffer; missing values have defaults', module=MOD,
      pops={obj(2) + 0x800 + 16 * 10: 12, obj(2) + 0x800 + 16 * 8: 12, obj(2) + 0x800 + 16 * 16: 12,
            obj(2) + 0x800 + 16 * 12: 12})


# --------------------------------------------------------------------------- SH3A-02: SetCampaignDate with a crew station missing
FCSQ = '?FindCrewSlotForQual@@YAXPAH0H@Z'
# FindCrewSlotForQual(comp, slot, q): qualifications 4 and 6 at compartment 0 slot 1, every other one missing (-1 / -1)
FCSQ_CODE = bytes.fromhex('8B4424048B4C24088B54240C83FA04741283FA06740D') + \
    bytes.fromhex('C700FFFFFFFFC701FFFFFFFFC3') + bytes.fromhex('C70000000000C70101000000C3')


def _follow_orig(pair, ova):
    """The original's function ova runs for real (ours has it inline)."""
    import emucheck
    emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((ova, pair.orig.extent(ova)))


FCSQ_ALL = bytes.fromhex('8B4424048B4C2408C70000000000C70101000000C3')     # every qualification at compartment 0 slot 1
SCD_OWN = []


def _scd(missing=False):
    """SetCampaignDate(0): campaign mode 0, version 0, year 0, game mode 0 (no flotilla), g_subAmmoCfg[0] of type 0 /
    version 0 with one year row (all upgrades level 0); the game info obj(0x30) zero."""
    import emucheck
    emucheck.INTRINSICS[FCSQ] = FCSQ_CODE if missing else FCSQ_ALL
    cfg = bytearray(12 * 0xa5c)
    for i in range(1, 12):
        cfg[i * 0xa5c:i * 0xa5c + 8] = P(9) + P(9)
    return regs(), [0] * 12, {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(obj(0x30)),
                              obj(0x30) + 0x1cc000: bytes(0x6b000)}, {}, \
        [G_PGAME + (P(obj(0x20)),), AMMOCFG + (bytes(cfg),), (0x005f603c, '?g_CampaignMode@@3HA', P(0)),
         (0x005f6040, '?g_subVersion@@3HA', P(0)), (0x005f5fb4, '?g_startYear@@3HA', P(0)),
         (0x005fd914, '?g_gameMode@@3HA', P(0))]


def _scd_own(pair):
    """g_subAmmoCfg[0].m_nbYears (ours: SH3A-20's row test) and the original CheckEquipmentCrewSlot's jump table."""
    a = pair.new.by_name[AMMOCFG[1]] + 0x24
    t = _jump_table(pair, '?CheckEquipmentCrewSlot@@YAXH@Z')
    SCD_OWN[:] = [(a, a + 4), (0x0043e47c, 0x0043e47c + 0x18), (t, t + 0x18)]


def _jump_table(pair, sym):
    """The table address of our function sym's first jmp [reg*4 + table]."""
    import capstone
    va = pair.new.by_name[sym]
    b = pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x400]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for i in md.disasm(b, va):
        if i.mnemonic == 'jmp' and i.operands[0].type == capstone.x86.X86_OP_MEM and i.operands[0].mem.scale == 4:
            return i.operands[0].mem.disp & 0xffffffff
    raise KeyError(sym)


def _scd_off():
    __import__('emucheck').INTRINSICS.pop(FCSQ, None)


acase('SetCampaignDate', 'sh3exe', 0x00445b60, '?SetCampaignDate@@YAXH@Z', 'void', 'SH3A-02',
      lambda pair: (name_func(pair, 0x0043df60, FCSQ), name_func(pair, 0x00444e80, '?LoadPlayerSubmarine@@YAX_N@Z'),
                    _scd_off(), _scd_own(pair), [_scd()])[-1],
      then(trig([('qualification stations 0x2b and 3 missing (FindCrewSlotForQual -1 / -1): nothing stored at '
                  'm_compCrew[-1][-1] (1.4b wrote 0x2b / 3 there, 64 bytes before the table)', lambda: _scd(True),
                  lambda r, o: returned(r) and written(o, obj(0x30) + 0x1da088, 4) in (P(0x2b), P(3)) and
                  written(r, obj(0x30) + 0x1da088, 4) is None)]), _scd_off),
      'trigger: a missing crew station is not written at index -1', module=MOD,
      follow=[(0x0043e050, '?CheckEquipmentCrewSlot@@YAXH@Z')], own_reads=SCD_OWN)


# --------------------------------------------------------------------------- A2-CPK-16: no particle pool at all
def _cpart(init, pool=obj(5)):
    """ParticleGenerator::CreateParticles(one description obj(1) (0x300 bytes, zero: Life 0 -> 5 particles), 1, 0.1,
    update obj(9), size 0x40, 0x300) on obj(0) (m_bInit +0x10c = init); EngAlloc answers pool (silently); the free
    list m_nFirst -1."""
    _quiet_alloc(True, pool)
    ov = {obj(0): bytes(0x200), obj(0) + 0x10c: bytes([init]), obj(1): bytes(0x300), obj(5): bytes(0x200)}
    return regs(ecx=obj(0)), [obj(1), 1, f32_(0.1), obj(9), 0x40, 0x300] + [0] * 6, ov


acase('ParticleGenerator::CreateParticles', 'particles', 0x10008380,
      '?CreateParticles@ParticleGenerator@@QAEXPAUParticleDesc@@HMP6AXPAUParticle@@0PAV1@M@ZHH@Z', 'void', 'A2-CPK-16',
      lambda: [_cpart(1)],     # (m_bInit 0: Transform3D's constructor is inline in ours, an import in 1.4b)
      then(trig([('EngAlloc fails for the pool and for the one-element fallback: no pool, no free element, nothing '
                  'written through the null pool (1.4b wrote the free list into address 0)', lambda: _cpart(0, 0),
                  lambda r, o: returned(r) and o['outcome'] != 'return')]), lambda: _quiet_alloc(False)),
      'trigger: a generator without any pool memory stays without particles', module=MOD,
      own_reads=[(obj(0) + 0x10e, obj(0) + 0x110)])     # (COL-88's m_bStabRotBitmap / m_bStabRotObject)


# --------------------------------------------------------------------------- GA-07: CTorpedoNet::Serialize bounds what it reads
def _tnet(types, counts, writing=False):
    """CTorpedoNet::Serialize(stream obj(1)) on obj(0) (m_slotType[39] +0x24, then the 8 counts): the stream (buffer +4
    obj(2), size +8, position +0xc 0, writing +0x10, error +0x18) holds the 39 types and 8 counts big-endian and the
    auto-reload byte."""
    data = b''.join(struct.pack('>i', v) for v in list(types) + list(counts)) + b'\x01'
    ov = {obj(1) + 4: P(obj(2)) + P(len(data)) + P(0) + bytes([writing]) + bytes(15), obj(2): data,
          obj(0): bytes(0x100)}
    if writing:
        m = bytearray(0x100)
        for k, v in enumerate(types):
            m[0x24 + 4 * k:0x28 + 4 * k] = struct.pack('<i', v)
        for o, v in zip(TNET_COFF, counts):
            m[o:o + 4] = struct.pack('<i', v)
        ov[obj(0)] = bytes(m)
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov


TNET_COFF = (0xc0, 0xc4, 0xc8, 0xcc, 0xd0, 0xd8, 0xdc, 0xe0)     # m_roomCounts[3], fore internal, aft internal, aft
# external, aft tubes, fore tubes
TNET_OK = ([-1, 0, 13, 5] + [2] * 35, [12, 23, 4, 17, 2, 4, 2, 6])
TNET_BAD = ([99, -7] + [3] * 37, [1000, -5, 9, 40, 3, 8, 7, 12])


def _tnet_bounded(r):
    w = [struct.unpack('<i', written(r, a, 4) or b'\0\0\0\0')[0]
         for a in [obj(0) + 0x24 + 4 * k for k in range(3)] + [obj(0) + o for o in TNET_COFF]]
    return w == [-1, -1, 3, 12, 0, 4, 17, 2, 4, 2, 6]


acase('CTorpedoNet::Serialize', 'sh3exe', 0x00410110, '?Serialize@CTorpedoNet@@UAEXPAUCMsgStream@MsgNet@@@Z', 'void',
      'GA-07', lambda: [_tnet(*TNET_OK), _tnet(*TNET_OK, writing=True)],
      trig([('slot type 99 / -7 and counts past the page\'s tables from the stream: types -1, counts clamped (12, 0, '
             '4, 17, 2, 4, 2, 6) (1.4b kept them: index past m_slotType users\' tables)', _tnet(*TNET_BAD),
             lambda r, o: returned(r) and _tnet_bounded(r) and not _tnet_bounded(o))]),
      'trigger: a received room configuration is bounded by the page\'s tables', module=MOD,
      own_reads=[(obj(0) + 0x24, obj(0) + 0xe4)])     # (ours re-reads the members to bound them; same values kept)


# --------------------------------------------------------------------------- A3-G1-43: the aft tubes' career store
FSO_K = 'imp:Kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
GI_AFTTUBES = obj(0x30) + 0x1d9db0      # CGameInfo::m_aftTubes[2] (m_foreResIntern follows)


def _iroom(fore, aft):
    """CPageTorpedo::InitRoom on obj(0) (no room yet: m_pTorpSys +0x848 0; m_slotType[39] +0x130: 3 everywhere):
    FindSubObjectByID answers the torpedo system obj(4) (tubes +0xac obj(5), stride 0x38); g_subAmmoCfg[0] is the boat
    (campaign 0 version 0) with fore / aft tubes and no reloads; game mode 0."""
    cfg = bytearray(12 * 0xa5c)
    for i in range(1, 12):
        cfg[i * 0xa5c:i * 0xa5c + 8] = P(9) + P(9)
    cfg[8:16] = P(fore) + P(aft)
    ov = {obj(0) + 0x130: P(3) * 39, obj(0) + 0x848: P(0), obj(0x20) + 0xd8: P(obj(0x21)),
          obj(0x21) + 0x7f8: P(obj(0x22)), obj(0x21) + 0x83c: P(obj(0x30)), obj(0x30) + 0x1d9d00: bytes(0x200),
          obj(0x30) + 0x1fead8: P(0), obj(4): bytes(0x200), obj(5): bytes(0x200)}
    ov[obj(4) + 0xac] = P(obj(5))
    return regs(ecx=obj(0)), [0] * 12, ov, {FSO_K: obj(4)}, \
        [G_PGAME + (P(obj(0x20)),), AMMOCFG + (bytes(cfg),), (0x005f603c, '?g_CampaignMode@@3HA', P(0)),
         (0x005f6040, '?g_subVersion@@3HA', P(0)), (0x005fd914, '?g_gameMode@@3HA', P(0))]


acase('CPageTorpedo::InitRoom', 'sh3exe', 0x0040c4b0, '?InitRoom@CPageTorpedo@@QAEXXZ', 'void', 'A3-G1-43',
      lambda pair: (name_func(pair, 0x0040ac20, '?UpdateRoom@CPageTorpedo@@QAEXXZ'),
                    name_func(pair, 0x0040c1e0, '?UpdateUpgrades@CPageTorpedo@@QAEXXZ'),
                    [_iroom(0, 2), _iroom(3, 0), _iroom(0, 1)])[-1],
      trig([('4 fore tubes and 1 aft tube: the aft tube\'s type goes to m_aftTubes[0] (1.4b: m_aftTubes[4], i.e. '
             'm_foreResIntern[2])', _iroom(4, 1), lambda r, o: returned(r) and
             written(r, GI_AFTTUBES, 4) == P(3) and written(r, GI_AFTTUBES + 16, 4) is None and
             written(o, GI_AFTTUBES + 16, 4) == P(3) and written(o, GI_AFTTUBES, 4) is None)]),
      'trigger: an aft tube\'s type is stored at its own index', module=MOD)


# --------------------------------------------------------------------------- SH3A-50: a man of 111..120 with no room in the quarters
MOVETOCAT = '?MoveToCategory@CPageBarracks@@QAE_NHH_N@Z'
MOVETOCAT_1 = bytes.fromhex('8B44240483F8010F94C00FB6C0C20C00')     # room in category 1 only


def _rcs(man=True):
    """CPageBarracks::ResetCrewState on obj(0): g_crew all absent except record 111 (when man); MoveToCategory finds
    room only in category 1 (the quarters 6 / 7 / 5 / 3 / 4 are full)."""
    __import__('emucheck').INTRINSICS[MOVETOCAT] = MOVETOCAT_1
    b = bytearray(140 * 0xe4)
    for i in range(140):
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    if man:
        b[111 * 0xe4 + 0x38:111 * 0xe4 + 0x3c] = P(5)
    return regs(ecx=obj(0)), [0] * 12, {obj(0): bytes(0x2000)}, {}, \
        [GCREW + (bytes(b),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(8)))]


RCS_OWN = []


def _rcs_own(pair):
    a = pair.new.by_name[G_PGAME[1]]
    RCS_OWN[:] = [(a, a + 4)]     # (ours loads g_pGame before the loop that needs it: codegen)


acase('CPageBarracks::ResetCrewState (SH3A-50)', 'sh3exe', 0x00435300, '?ResetCrewState@CPageBarracks@@QAEXXZ', 'void', 'SH3A-50',
      lambda pair: (name_func(pair, 0x00428140, MOVETOCAT), name_func(pair, 0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
                    name_func(pair, 0x004ca800, GETSTR), _rcs_own(pair), [_rcs(False)])[-1],
      then(trig([('man 111 fits none of the quarters 6 / 7 / 5 / 3 / 4 but category 1 has room: moved there, no '
                  '"no room" message (1.4b: message and the man deleted)', _rcs,
                  lambda r, o: returned(r) and not calls_to(r, 'ShowOK') and calls_to(o, 'ShowOK') and
                  len(calls_to(r, MOVETOCAT)) == 6 == len(calls_to(o, MOVETOCAT)) + 1)]),
           lambda: __import__('emucheck').INTRINSICS.pop(MOVETOCAT, None)),
      'trigger: a man of the deck team is moved to a post with room before he is deleted', module=MOD,
      own_reads=RCS_OWN)


# --------------------------------------------------------------------------- V-01: no flotilla left at the career date
def _ucad(year, month, day, fid=0x387):
    """UpdateCareerAfterDays at year-month-day: one flotilla (id 0x387, 1 Sep 1939 .. May 1945, one base) in the game
    info obj(0x30) (m_nbFlotilla +0x236350, the record +0x236358, stride 0x7800); m_flotList (+0x1fe9dc) [0x387],
    m_flotillaIdx (+0x1d9e3c) 0."""
    gi = obj(0x30)
    fl = bytearray(0x1600)     # gi + 0x236350 ..
    fl[0:4] = P(1)
    fl[8:12] = P(fid)
    for off, v in ((0x2377f4, 1939), (0x237828, 9), (0x237878, 1), (0x2378f4, 1945), (0x23791c, 5), (0x23787c, 750)):
        fl[off - 0x236350:off - 0x236350 + 4] = P(v)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9e3c: P(0),
          gi + 0x1fe9dc: P(fid) + P(M) * 7, gi + 0x236350: bytes(fl), gi + 0x1d9e40: bytes(0x10)}
    return regs(), [0] * 12, ov, {}, \
        [G_PGAME + (P(obj(0x20)),), (0x005f5fb4, '?g_startYear@@3HA', P(year)),
         (0x005f5fb8, '?g_startMonth@@3HA', P(month)), (0x005f5fbc, '?g_startDay@@3HA', P(day))]


acase('UpdateCareerAfterDays', 'sh3exe', 0x00442760, '?UpdateCareerAfterDays@@YAXXZ', 'void', 'V-01',
      lambda: [_ucad(1942, 1, 1), _ucad(1939, 9, 1), _ucad(1945, 5, 30)],     # (no flotilla: exit (noreturn) in 1.4b)
      trig([('15 July 1945, after the only flotilla ended: the boat stays with it (m_flotList[0] 0x387), no exit '
             '(1.4b: exit(0))', _ucad(1945, 7, 15), lambda r, o: returned(r) and not calls_to(r, 'exit') and
             calls_to(o, 'exit') and wint(r, obj(0x30) + 0x1fe9dc) == 0x387)]),
      'trigger: a career date past every flotilla keeps the flotilla instead of quitting the game', module=MOD,
      follow=[(None, '?StabLastFlotilla@@YAHH@Z')])


acase('UpdateCareerDate', 'sh3exe', 0x00442a80, '?UpdateCareerDate@@YAXXZ', 'void', 'V-01',
      lambda pair: (name_func(pair, 0x00442760, '?UpdateCareerAfterDays@@YAXXZ'),
                    [_ucad(1942, 1, 1, 0x386), _ucad(1945, 5, 31, 0x386)])[-1],
      trig([('15 July 1945: the selected flotilla (record 0, base 750 = the start location) has ended and no other '
             'is available: the list is kept, UpdateCareerAfterDays not called (1.4b cleared m_flotList and called '
             'it: exit(0))', _ucad(1945, 7, 15, 0x386), lambda r, o: returned(r) and
             not calls_to(r, 'UpdateCareerAfterDays') and calls_to(o, 'UpdateCareerAfterDays') and
             no_obj_writes(r, obj(0x30) + 0x1fe9dc, obj(0x30) + 0x1fe9fc) and
             written(o, obj(0x30) + 0x1fe9dc, 4) == P(M))]),
      'trigger: a career date past every flotilla keeps the flotilla list', module=MOD)


# --------------------------------------------------------------------------- SH3B-04: a replay that fails to start
RP_GET = '?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z'
RP_W = obj(0x2a)     # the mission writer (vtable obj(0x2b): Write slot 2)


def _rplay(n=1, wfail=False, cmd=1, id_=0x1b000002, type_=0):
    """CPageReplay::Message(0xaaaa0004, id_, 0) on obj(0): the list box +0x11c obj(1) (n items, sel 0), the entry
    obj(5) (dir +0xc, name +0x40c, type +0x50c 0); the multiplayer master (mp(): GetMode 1) whose state's GetWriter
    (slot 23) answers RP_W (Write answers wfail), Command answers cmd; g_pGame obj(0x30) -> sim obj(0x31) -> units
    obj(0x32); g_gameMode 1."""
    ov, rets = mp(mode=1, rets={slot(obj(0x27), 23): RP_W, slot(obj(0x2b), 2): int(wfail), slot(obj(0x27), 4): cmd,
                                RP_GET: obj(5), '?Load@SSaveDate@@QAE_NPBD@Z': 0})
    ov.update({obj(0) + 0x11c: P(obj(1)), obj(1) + 0x110: P(0), obj(1) + 0x124: P(n), obj(5) + 0xc: b'r\0',
               obj(5) + 0x40c: b'n\0', obj(5) + 0x50c: P(type_), RP_W: P(obj(0x2b)), obj(0x30) + 0xd8: P(obj(0x31)),
               obj(0x31) + 0x7ec: P(obj(0x32))})
    ov.update(fake_vtable(obj(0x2b), 4))
    return regs(ecx=obj(0)), [0xaaaa0004, id_, 0] + [0] * 9, ov, rets, \
        [G_PGAME + (P(obj(0x30)),), (0x005fd914, '?g_gameMode@@3HA', P(1))]


ours_va_gm = [0]


def _sethosts(r):
    return [c['args'][:1] for c in calls_to(r, slot(obj(0x25), 32))]


acase('CPageReplay::Message (SH3B-04)', 'sh3exe', 0x00470e10, '?Message@CPageReplay@@UAEHHII@Z', 'int', 'SH3B-04',
      lambda pair: (name_func(pair, 0x00471420, RP_GET), name_func(pair, 0x004aa340, '?Load@SSaveDate@@QAE_NPBD@Z'),
                    name_func(pair, 0x004aa220, '??0SSaveDate@@QAE@XZ'), name_func(pair, 0x004c4d80, '??1SSaveDate@@QAE@XZ'),
                    ours_va_gm.__setitem__(0, pair.new.by_name['?g_gameMode@@3HA']),
                    [_rplay(0), _rplay(0, id_=0x1b000001)])[-1],
      trig([('the mission file cannot be written (Write fails): the master back in its mode 1 (SetHost 2, then 1; '
             '1.4b left host mode 2)', _rplay(wfail=True), lambda r, o: returned(r) and
             _sethosts(r) == [[2], [1]] and _sethosts(o) == [[2]]),
            ('a career replay whose .dte cannot be read: host mode 1 again (1.4b: host 2)', _rplay(type_=1),
             lambda r, o: returned(r) and _sethosts(r) == [[2], [1]] and _sethosts(o) == [[2]]),
            ('the load command 0x65 fails: host mode 1 and g_gameMode 1 again (1.4b: host 2, game mode 4)',
             _rplay(cmd=0), lambda r, o: returned(r) and _sethosts(r) == [[2], [1]] and _sethosts(o) == [[2]] and
             written(r, ours_va_gm[0], 4) == P(1) and written(o, 0x005fd914, 4) == P(4))]),
      'trigger: a replay that fails to start leaves the master and the game mode as they were', module=MOD,
      follow=[(None, GMM)], pops={**MP_POPS, obj(0x2b) + 0x800 + 16 * 2: 8})


# --------------------------------------------------------------------------- A2-EXE-17: Start with no local player
NS_LOC, NS_GAME, NS_PEER = obj(0x2c), obj(0x2e), obj(0x29)
NS_SILENT = ((GRC, MP_CLS, 0), (slot(obj(0x21), 5), MP_INST, 12), (slot(obj(0x23), 3), MP_SESS, 12),
             (slot(obj(0x25), 9), NS_LOC, 0), (slot(obj(0x2d), 3), NS_GAME, 12))     # (key, answer, bytes popped)


def _nsstart_off():
    import emucheck
    for k, v, n in NS_SILENT + ((slot(obj(0x27), 14), 0, 0),):
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)


def _nsstart(local=True, ready=1, btn=obj(3)):
    """CPageNetSession::Message(button released, 0x52010023 Start, 0) on obj(0) (m_startButton +0x118 obj(3)): mp()'s
    session; its GetLocal (slot 9) NS_LOC (vtable obj(0x2d): Message slot 3 answers the game NS_GAME, vtable obj(0x2f):
    IsMaster slot 11 yes, StartGame 6); the state lists one player NS_PEER (id 4, ready) (GetPlayerCount 11,
    GetPlayer 12) and the local player MP_PLAYER (GetLocalPlayer 14) or none."""
    import emucheck
    # GetLocalPlayer and the GetLocalObject chain (inline in 1.4b, ours asks them once more for GB-04 / A2-EXE-17's
    # tests): silent intrinsics
    for k, v, n in NS_SILENT + ((slot(obj(0x27), 14), MP_PLAYER if local else 0, 0),):
        emucheck.INTRINSICS[k] = b'\xb8' + P(v) + (b'\xc2' + struct.pack('<H', n) if n else b'\xc3')
        emucheck.SILENT.add(k)
    ov, rets = mp(rets={slot(obj(0x25), 9): NS_LOC, slot(obj(0x2d), 3): NS_GAME, slot(obj(0x2f), 11): 1,
                        slot(obj(0x27), 11): 1, slot(obj(0x27), 12): NS_PEER})
    ov.update({NS_LOC: P(obj(0x2d)), NS_GAME: P(obj(0x2f)), NS_PEER + 0x22: bytes([ready]), NS_PEER + 0x2c: P(4),
               obj(0) + 0x118: P(btn), obj(0) + 0xb40: b'\x01', obj(0): P(obj(4))})
    for v in (0x2d, 0x2f, 4):
        ov.update(fake_vtable(obj(v), 40))
    return regs(ecx=obj(0)), [0xaaaa0004, 0x52010023, 0] + [0] * 9, ov, rets


acase('CPageNetSession::Message (A2-EXE-17)', 'sh3exe', 0x00483910, '?Message@CPageNetSession@@UAEHHII@Z', 'int',
      'A2-EXE-17', lambda pair: (name_func(pair, 0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
                                 name_func(pair, 0x004ca800, GETSTR),
                                 name_static(pair, 'NetSession::Message ""', 0x0051da7c,
                                             (0x00483910, None, pair.new.by_name['?Message@CPageNetSession@@UAEHHII@Z'])),
                                 [_nsstart(), _nsstart(ready=0)])[-1],
      then(trig([('Start with a peer in the roster and no local player record: no start, 0 (1.4b read the null local '
             'player\'s id)', lambda: _nsstart(False), lambda r, o: returned(r) and r['regs']['eax'] == 0 and
             not calls_to(r, slot(obj(0x2f), 6)) and o['outcome'] != 'return'),
                 ('Start on a page without its Start button (m_startButton null): the game starts, the button store '
                  'skipped (1.4b wrote through null)', lambda: _nsstart(btn=0), lambda r, o: returned(r) and
                  calls_to(r, slot(obj(0x2f), 6)) and o['outcome'] != 'return')]), _nsstart_off),
      'trigger: Start without a local player record does nothing', module=MOD,
      follow=[(None, '?GetLocalObjectF@@YAPAUsRuntimeInstance@@I@Z')],
      pops={**MP_POPS, obj(0x2d) + 0x800 + 16 * 3: 12, obj(0x2f) + 0x800 + 16 * 6: 8, obj(0x27) + 0x800 + 16 * 11: 4,
            obj(0x27) + 0x800 + 16 * 12: 8})


# --------------------------------------------------------------------------- GB-16: Kick looks the selection up by its key
def _nskick(found=True):
    """CPageNetSession::Message(button released, 0x52010005 Kick, 0): as _nsstart; the player model +0x130 obj(6)
    (rows +8 obj(7): row 0's item +4 the record obj(0x3a), id +0x2c 7; m_sel +0x18 0, m_selKey +0x1c 7); the state's
    FindPlayer(7) (slot 13) answers the record (found) or none (the player left: the record freed); the game's
    GetMasterId (slot 9) 1, Kick slot 18."""
    r = _nsstart()
    ov, rets = dict(r[2]), dict(r[3])
    ov.update({obj(0) + 0x130: P(obj(6)), obj(6) + 8: P(obj(7)) + P(obj(7) + 0x24) + P(obj(7) + 0x24),
               obj(6) + 0x18: P(0) + P(7), obj(7): P(0) + P(obj(0x3a)), obj(0x3a) + 0x2c: P(7)})
    rets.update({slot(obj(0x2f), 9): 1})
    import emucheck     # (FindPlayer: ours only (the fix's lookup), silent; ret 8)
    emucheck.INTRINSICS[slot(obj(0x27), 13)] = b'\xb8' + P(obj(0x3a) if found else 0) + b'\xc2\x08\x00'
    emucheck.SILENT.add(slot(obj(0x27), 13))
    return r[0], [0xaaaa0004, 0x52010005, 0] + [0] * 9, ov, rets


def _nskick_off():
    import emucheck
    _nsstart_off()
    emucheck.INTRINSICS.pop(slot(obj(0x27), 13), None)
    emucheck.SILENT.discard(slot(obj(0x27), 13))


def _kicks(r):
    return [c['args'][:1] for c in calls_to(r, slot(obj(0x2f), 18))]


acase('CPageNetSession::Message (GB-16)', 'sh3exe', 0x00483910, '?Message@CPageNetSession@@UAEHHII@Z', 'int',
      'GB-16', lambda: [_nskick()],
      then(trig([('Kick while the selected player has just left (FindPlayer by the selection\'s key finds none): no '
                  'kick (1.4b kicked the freed record\'s id)', lambda: _nskick(False),
                  lambda r, o: returned(r) and not _kicks(r) and _kicks(o) == [[7]])]), _nskick_off),
      'trigger: Kick acts on the player the selection\'s key finds, not on a freed record', module=MOD,
      follow=[(None, '?GetLocalObjectF@@YAPAUsRuntimeInstance@@I@Z'),
              (None, '?GetSelectedItem@?$TListModel@PAUCNetPlayerInfo@@@@QAEPAUCNetPlayerInfo@@XZ')],     # (inline in 1.4b)
      pops={**MP_POPS, obj(0x2f) + 0x800 + 16 * 18: 4},
      own_reads=[(obj(6) + 8, obj(6) + 0x20), (obj(7), obj(7) + 8), (obj(0x26), obj(0x26) + 4),
                 (obj(0x27) + 0x34, obj(0x27) + 0x38)])     # (1.4b's selected row, ours: the key and FindPlayer)


# --------------------------------------------------------------------------- MIS-23: a generated mission without a target frees its objects
GEN_ALLOC = obj(0x5f)      # the bump allocator's next block (blocks obj(0x60), obj(0x61), ...)
GEN_ALLOC_CODE = bytes.fromhex('A1') + P(GEN_ALLOC) + bytes.fromhex('8105') + P(GEN_ALLOC) + P(0x10000) + b'\xc3'
ADDMIN_KEYS = ['imp:%s!?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z' % d for d in ('SimData.dll', 'simdata.dll', 'SIMDATA.dll')]
ADDMIN_CODE = bytes.fromhex('8B442410C70000000000C3')     # *endDate = 0


def _gen_on(on):
    import emucheck
    ctors = ['imp:%s!%s' % (d, n) for d in ('SimData.dll', 'simdata.dll', 'missionengine.dll', 'MissionEngine.dll')
             for n in ('??0CMission@@QAE@XZ', '??0CMissionEngine@@QAE@XZ')]
    for k, code in [(ENGALLOC, GEN_ALLOC_CODE)] + [(k, ADDMIN_CODE) for k in ADDMIN_KEYS] + \
            [(k, b'\x8b\xc1\xc3') for k in ctors]:     # (the constructors answer this)
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _gen(enabled=1, file=obj(1)):
    """CMissionGenerator::Generate(file) on obj(0) (m_nEnabled +0x30, type +0x18 0, the terrain +0xb8 obj(2)): EngAlloc
    hands out obj(0x60), obj(0x61) (the mission, the engine: vtable obj(0x62), date / time +0x34 / +0x38 0) silently,
    AddMinutesToDateAndTime gives the end date 0; PickTargetGroup finds no target."""
    _gen_on(True)
    ov = {obj(0) + 0x30: P(enabled), obj(0) + 0x18: P(0), obj(0) + 0xb8: P(obj(2)), obj(1): b'm.mis\0',
          GEN_ALLOC: P(obj(0x60)), obj(0x60): P(obj(0x62)) + bytes(0x3c), obj(0x61): P(obj(0x62)) + bytes(0x3c)}
    ov.update(fake_vtable(obj(0x62), 4))
    return regs(ecx=obj(0)), [file] + [0] * 11, ov, {'?PickTargetGroup@CMissionGenerator@@QAEPAVCUnitGroup@@PAVCMission@@JJ@Z': 0}


acase('CMissionGenerator::Generate', 'sh3exe', 0x004be820, '?Generate@CMissionGenerator@@QAE_NPBD@Z', 'bool', 'MIS-23',
      lambda pair: (name_func(pair, 0x004bdc30, '?PickTargetGroup@CMissionGenerator@@QAEPAVCUnitGroup@@PAVCMission@@JJ@Z'),
                    [_gen(0), _gen(1, 0)])[-1],
      then(trig([('no target group within the 186 days: false, and the engine (destructor + EngFree) and the mission '
                  '(its deleting destructor, vtable slot 0 after Evolve\'s) freed (1.4b kept both)', _gen,
                  lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0 and calls_to(r, '??1CMissionEngine') and
                  len(calls_to(r, 'EngFree')) == 1 and len(calls_to(r, slot(obj(0x62), 0))) == 2 and
                  not calls_to(o, 'EngFree') and not calls_to(o, '??1CMissionEngine') and
                  len(calls_to(o, slot(obj(0x62), 0))) == 1)]), lambda: _gen_on(False)),
      'trigger: a generation that finds no target frees what it built', module=MOD,
      pops={obj(0x62) + 0x800: 4})


# --------------------------------------------------------------------------- SH3B-31: loading a torpedo into an empty slot
UB_GETAT = '?GetAt@?$TNodeList@UCUboatItem@@@@QAEPAUCUboatItem@@H@Z'
UB_ITEM_CTOR = '??0CUboatItem@@QAE@HHPAPAUsAutoList@@@Z'


def _ltorp(old):
    """CPageUboat::LoadTorpedo on obj(0): the list +0x62c obj(1) (vtable obj(2); m_sel +0x110 0), the torpedo page
    +0x634 obj(3) (info group +0x708 0 = external, slot +0x704 0; m_pExtTorp[0] +0x2c4 obj(4), its frame +0x100 = old),
    m_items +0x648 (one: GetAt answers obj(6), type +0xc 2, count +0x10 2), the equipment / marker buttons obj(5);
    Ask answers no; 1000 renown; the game info's torpedo types (+0x1feb3c, 0x18 each) free; EngAlloc obj(0x43)
    (silent), CUboatItem's constructor answers this."""
    import emucheck
    emucheck.INTRINSICS[UB_ITEM_CTOR] = b'\x8b\xc1\xc2\x0c\x00'
    _quiet_alloc(True, obj(0x43))
    ov = {obj(0): bytes(0x1000), obj(1): P(obj(2)), obj(1) + 0x110: P(0), obj(3) + 0x704: P(0) + P(0),
          obj(3) + 0x2c4: P(obj(4)), obj(4) + 0x100: P(old & M), obj(6): bytes(0xc) + P(2) + P(2),
          obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(obj(0x30)), obj(0x30) + 0x1feb3c: bytes(0x200)}
    ov.update(fake_vtable(obj(2), 48))
    b = bytearray(0x1000)
    b[0x62c:0x630] = P(obj(1))
    b[0x634:0x638] = P(obj(3))
    b[0x648:0x64c] = P(1)
    for k in range(8):
        b[0x690 + 4 * k:0x694 + 4 * k] = P(obj(5))
        b[0xa80 + 4 * k:0xa84 + 4 * k] = P(obj(5))
    ov[obj(0)] = bytes(b)
    # (GetAt is folded with CReplayList::Get in both builds: either name)
    return regs(ecx=obj(0)), [0] * 12, ov, {UB_GETAT: obj(6), '?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z': obj(6),
                                            '?Ask@CPageMessage@@QAEHPAD0H@Z': 0}, \
        [G_PGAME + (P(obj(0x20)),), (0x005f5fac, '?g_PlayerRenown@@3MA', P(f32_(1000.0)))]


def _ltorp_off():
    __import__('emucheck').INTRINSICS.pop(UB_ITEM_CTOR, None)
    _quiet_alloc(False)


acase('CPageUboat::LoadTorpedo', 'sh3exe', 0x0045b2c0, '?LoadTorpedo@CPageUboat@@QAEXXZ', 'void', 'SH3B-31',
      lambda pair: ([name_func(pair, va, n) for va, n in (
          (0x00471420, UB_GETAT), (0x00456f10, '?SetCount@?$TNodeList@UCUboatItem@@@@QAEPAUCUboatItem@@HH@Z'),
          (0x00456fb0, '?Remove@?$TNodeList@UCUboatItem@@@@QAEXH@Z'), (0x00456eb0, UB_ITEM_CTOR),
          (0x004b7950, '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z'), (0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
          (0x0043dd70, '?Ask@CPageMessage@@QAEHPAD0H@Z'), (0x004ca800, GETSTR))], [_ltorp(3)])[-1],
      then(trig([('a torpedo loaded into an empty slot frame (13): no list line / item for "type 13" (1.4b added one '
                  'from m_torpedoTypes[13], past the 10 types)', lambda: _ltorp(13), lambda r, o: returned(r) and
                  not calls_to(r, slot(obj(2), 39)) and calls_to(o, slot(obj(2), 39))),
                 ('a missing slot frame (-1): no line either', lambda: _ltorp(-1), lambda r, o: returned(r) and
                  not calls_to(r, slot(obj(2), 39)) and calls_to(o, slot(obj(2), 39)))]), _ltorp_off),
      'trigger: only a real torpedo type taken out of a tube goes back to the list', module=MOD,
      pops={obj(2) + 0x800 + 16 * k: n for k, n in ((35, 8), (37, 8), (39, 4), (40, 4))})


# --------------------------------------------------------------------------- UI-37: movietex's first frame: another controller without a file
MT_LIST = (0x10003078, '__imp_?globallist@sMaterial@@2PAU1@A')     # (the data import's IAT slot)
MT_INIT = 'movietex s_bInitTables'


def _mt_names(pair):
    name_static(pair, MT_INIT, 0x10005020, (0x10001c30, None, pair.new.by_name['?Action@movietex@@UAEXM@Z']))


def _mtex(name='a.avi', other=b'b.avi'):
    """movietex::Action(0) on obj(0) (target +0x2c = the material obj(2); file name +0x40 obj(1) = name; no frame
    source +0x78 / +0x7c; unit +0x84 0; play mode +0x54 0): sMaterial::globallist (the IAT slot points at obj(0x50))
    = obj(0x51), whose controllers (+0x24) FindByID answers the movietex obj(0x53) with the file name +0x40 `other`
    (None: no name), next (+4) = obj(2); a texture of the name exists (GetTexture answers 1)."""
    ov = {obj(0) + 0x2c: P(obj(2)), obj(0) + 0x40: P(obj(1)), obj(0) + 0x54: P(0), obj(0) + 0x78: P(0) * 4,
          obj(0) + 0x84: P(0) * 4, obj(1): name.encode() + b'\0', obj(2): bytes(0x60), obj(0x50): P(obj(0x51)),
          obj(0x51) + 4: P(obj(2)), obj(0x51) + 0x24: P(obj(0x52)), obj(0x53) + 0x40: P(obj(0x54) if other else 0),
          obj(0x53) + 0x84: P(0), obj(0x54): (other or b'') + b'\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(0x53),
                                             'imp:Kernel.dll!?GetTexture@sTextureManager@@QAEPAUsTexture@@PAD@Z': 1}, \
        [MT_LIST + (P(obj(0x50)),), (0x10005020, MT_INIT, b'\0')]     # (the tables built already)


acase('movietex::Action', 'movietex', 0x10001c30, '?Action@movietex@@UAEXM@Z', 'void', 'UI-37',
      lambda pair: (_mt_names(pair), [_mtex(), _mtex('c.bik')])[-1],
      trig([('an earlier material\'s movietex without a file name: skipped (1.4b: strcmp on its null name)',
             _mtex(other=None), lambda r, o: returned(r) and calls_to(r, 'GetTexture') and o['outcome'] != 'return'),
            ('a 600-character file name: copied into name[256] cut to 251 (1.4b: strcat past it over the frame)',
             _mtex('m' * 600), lambda r, o: returned(r) and calls_to(r, 'GetTexture') and o['outcome'] != 'return')]),
      'trigger: a nameless controller is no match; a long file name keeps to the buffer', module=MOD,
      pops={})


# --------------------------------------------------------------------------- MIS-69: a short read of a contact's platform names
RS_KEY = '?ReadStr@CNetStream@@QAE_NPAD@Z'
RS_CTR = obj(0x5e)


def _readstr(second_ok):
    """ReadStr: the first call reads "abc" (true); the second reads "xy" (second_ok) or nothing (false: the stream
    ran short)."""
    second = (bytes.fromhex('8B442404C70078790000B801000000C20400') if second_ok else
              bytes.fromhex('33C0C20400'))
    first = bytes.fromhex('8B442404C70061626300B801000000C20400')
    return (b'\xa1' + P(RS_CTR) + b'\xff\x05' + P(RS_CTR) + b'\x85\xc0\x75' + bytes([len(first)]) + first + second)


UC_SIDNET = [('imp:MessageNet.dll!??0SIDNet@MsgNet@@QAE@XZ', b'\x8b\xc1\xc3'),
             ('imp:MessageNet.dll!?SetNil@SIDNet@MsgNet@@QAEXXZ', bytes.fromhex('66C701FFFFC6410200C3')),
             ('imp:MessageNet.dll!?IsNil@SIDNet@MsgNet@@QAE_NXZ', bytes.fromhex('668339FF7409807902FF740332C0C3B001C3'))]


def _uc_off():
    import emucheck
    emucheck.INTRINSICS.pop(RS_KEY, None)
    for k, code in UC_SIDNET:
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)


def _uc_ser(second_ok=True):
    """sUnitContact::Serialize(stream obj(1), reading: +0x10 0) on obj(0): the CNetStream helpers are stubs but
    ReadStr (_readstr); g_pContactsMgr obj(3) with the platform list +0x68 obj(4) (Find answers obj(5))."""
    import emucheck
    emucheck.INTRINSICS[RS_KEY] = _readstr(second_ok)
    for k, code in UC_SIDNET:     # (1.4b's out-of-line SIDNet constructor / SetNil, inline in ours: silent)
        emucheck.INTRINSICS[k] = code
        emucheck.SILENT.add(k)
    ov = {obj(1): bytes(0x20), obj(0): bytes(0x120), obj(3) + 0x68: P(obj(4)), RS_CTR: P(0)}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {'?Find@CPlatformsInfo@@QAEPAUSPlatformInfo@@PBD@Z': obj(5)}, \
        [(0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(3)))]


def _uc_names(pair):
    for va, n in ((0x00485d50, '?Serialize@CNetStream@@QAE_NPAUSIDNet@MsgNet@@@Z'),
                  (0x004856b0, '?WriteBytes@CNetStream@@QAE_NPBXI@Z'), (0x004b36b0, '?ReadBytes@CNetStream@@QAE_NPAXI@Z'),
                  (0x00429230, '?WriteInt@CNetStream@@QAE_NI@Z'), (0x00409430, '?ReadInt@CNetStream@@QAE_NPAX@Z'),
                  (0x004100a0, '?SerializeUChar@CNetStream@@QAE_NPAE@Z'),
                  (0x00409660, '?WriteString@CNetStream@@QAE_NPBD@Z'), (0x004096f0, '?ReadString@CNetStream@@QAE_NPAD@Z'),
                  (0x00486390, RS_KEY), (0x004b52b0, '?Find@CPlatformsInfo@@QAEPAUSPlatformInfo@@PBD@Z')):
        name_func(pair, va, n)


def _finds(r):
    return len(calls_to(r, '?Find@CPlatformsInfo'))


acase('sUnitContact::Serialize', 'sh3exe', 0x004b3c10, '?Serialize@sUnitContact@@UAEXPAUCMsgStream@MsgNet@@@Z', 'void',
      'MIS-69', lambda pair: (_uc_names(pair), [_uc_ser()])[-1],
      then(trig([('the stream runs short at the display name (ReadStr false, nothing read): no platform for it '
                  '(m_pDisplayInfo +0x108 0; 1.4b looked the previous name "abc" up again)', lambda: _uc_ser(False),
                  lambda r, o: returned(r) and _finds(r) == 1 and _finds(o) == 2 and
                  written(r, obj(0) + 0x108, 4) == P(0) and written(o, obj(0) + 0x108, 4) == P(obj(5)))]),
           _uc_off),
      'trigger: a name the stream did not deliver is no name', module=MOD,
      # (TD-13: a load reads the samples through StabSerializeSamples whatever the switch; it and ReadBytes run for
      # real, so both sides read the sample block from the same empty stream)
      follow=[(0x004b36b0, '?ReadBytes@CNetStream@@QAE_NPAXI@Z'),
              (None, '?StabSerializeSamples@@YAXPAVCNetStream@@PAUContactSample@@@Z')],
      own_reads=[(a, a + 4) for a in (0x0051d76c, 0x0051d7b4, 0x0051d7d0)])     # (1.4b's SIDNet IAT slots)


# --------------------------------------------------------------------------- A2-EXE-16: loading a save whose date is unreadable
LC_GFWT = '?GetFileWriteTime@@YA_NPAXPADPAJ2@Z'
LC_STAB_EXISTS = '_StabFileExists'


def _gfwt(first_ok):
    """GetFileWriteTime(h, text, &date, &time): the first call (the selected save) fails (writes nothing) unless
    first_ok (date / time 5); later calls (the other saves) answer date / time 1."""
    ctr = obj(0x5d)
    ok = lambda v: bytes.fromhex('8B44240CC700') + P(v) + bytes.fromhex('8B442410C700') + P(v) + bytes.fromhex('B001C3')
    first = ok(5) if first_ok else bytes.fromhex('32C0C3')
    return b'\xa1' + P(ctr) + b'\xff\x05' + P(ctr) + b'\x85\xc0\x75' + bytes([len(first)]) + first + ok(1)


LC_PATHS = obj(0x5c)
LC_QUIET = [('imp:%s!%s' % (d, n), b'\xb8' + P(LC_PATHS) + b'\xc3') for d in ('filemanager.dll', 'FileManager.dll')
            for n in ('?GetUserPath@@YAPADXZ', '?GetPlayerPath@@YAPADXZ')] + \
           [('imp:%s!sprintf' % d, _sprintf_a(3)) for d in ('msvcr71.dll', 'MSVCR71.dll')] + \
           [('?GetSavedFilesPerPatrol@CGameInfo@@QAEXH@Z', b'\xc2\x04\x00')]


def _lcload(first_ok=False):
    """CPageLoadCareer::Message(0xaaaa0004, 0x17000005) on obj(0): the list +0x114 obj(1) (one item, m_sel 0), the
    entry (m_entries' Get answers obj(3)): patrol 0, type 3 (a save), save 0; career 0 (GetCurrentCareer 0), the game
    info obj(0x30) (m_curPatrol 1, m_patrols[0] obj(0x40): patrol 0 with the saves "a", "b"); Ask answers no; the
    multiplayer master's Command 0xc9 succeeds; GetFileWriteTime (_gfwt) silent and counted."""
    import emucheck
    emucheck.INTRINSICS[LC_GFWT] = _gfwt(first_ok)
    emucheck.SILENT.add(LC_GFWT)
    for k, code in [(LC_STAB_EXISTS, b'\xb0\x01\xc3')] + LC_QUIET:
        # (the paths, their sprintf and GetSavedFilesPerPatrol out of both traces: our SH3B-08 test of the save's
        # files before LoadCareer makes these calls once more)
        emucheck.INTRINSICS[k] = code
        emucheck.SILENT.add(k)
    mo, mr = mp(rets={slot(obj(0x27), 4): 1})
    ov = {obj(0) + 0x114: P(obj(1)), obj(1) + 0x110: P(0), obj(1) + 0x124: P(1),
          obj(3): bytes(0xc) + P(0) + P(3) + P(0), obj(0x5d): P(0),
          obj(0x32) + 0xd8: P(obj(0x31)), obj(0x31) + 0x83c: P(obj(0x30)),
          obj(0x30) + 0x1d9944: P(obj(0x40)), obj(0x30) + 0x1d9b00: P(1),
          obj(0x40) + 0x614c: b'a'.ljust(0x20, b'\0') + b'b'.ljust(0x20, b'\0'), obj(0x40) + 0x6dcc: P(2),
          LC_PATHS: b'u\0'}
    ov.update(mo)
    rets = {'?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z': obj(3), '?Ask@CPageMessage@@QAEHPAD0H@Z': 0,
            '?GetCurrentCareer@CGameInfo@@QAEHXZ': 0}
    rets.update(mr)
    return regs(ecx=obj(0)), [0xaaaa0004, 0x17000005, 0] + [0] * 9, ov, rets, [G_PGAME + (P(obj(0x32)),)]


def _lcload_off():
    import emucheck
    for k in [LC_GFWT, LC_STAB_EXISTS] + [k for k, _ in LC_QUIET]:
        emucheck.INTRINSICS.pop(k, None)
        emucheck.SILENT.discard(k)


acase('CPageLoadCareer::Message', 'sh3exe', 0x0046a400, '?Message@CPageLoadCareer@@UAEHHII@Z', 'int', 'A2-EXE-16',
      lambda pair: (name_func(pair, pair.orig.by_name['?InitBoat@CPageUboat@@QAEXXZ'], '?InitBoatLoaded@CPageUboat@@QAEXXZ'),
                    [_lcload(True)])[-1],
      then(trig([('the selected save\'s date unreadable (GetFileWriteTime false): it counts as the newest, no other '
                  'save of the patrol deleted (1.4b compared the uninitialised date1: here 0, so save "b" dated 1 was '
                  'deleted)', lambda: _lcload(False), lambda r, o: returned(r) and not calls_to(r, 'remove') and
                  not calls_to(r, 'DeleteSaveFiles') and calls_to(o, 'remove') and calls_to(o, 'DeleteSaveFiles'))]),
           _lcload_off),
      'trigger: an unreadable date of the save being loaded deletes nothing', module=MOD, pops=MP_POPS,
      follow=[(None, GMM)])


# --------------------------------------------------------------------------- A2-EXE-14: the class list's XXI line: the inline SetCampaign's price
SC_CTR = obj(0x5b)
SC_SPY = b'\xff\x05' + P(SC_CTR) + b'\xc3'      # (counts sprintf / vsprintf: 1.4b's price sprintf is our StabFmtCut's)


SC_STRSTR = bytes.fromhex('5657' '8B74240C' '8B7C2410' '8BC6' '8A0F' '84C9' '7410' '3808' '7504' '40' '47' 'EBF2'
                          '803E00' '7408' '46' 'EBE4' '8BC6' '5F5E' 'C3' '33C0' '5F5E' 'C3')     # (strstr, cdecl)


def _sc_on(on):
    import emucheck
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        k = 'imp:%s!strstr' % dll
        if on:
            emucheck.INTRINSICS[k] = SC_STRSTR
        else:
            emucheck.INTRINSICS.pop(k, None)
    for nm in ('sprintf', 'vsprintf'):
        for dll in ('msvcr71.dll', 'MSVCR71.dll'):
            k = 'imp:%s!%s' % (dll, nm)
            if on:
                emucheck.INTRINSICS[k] = SC_SPY
                emucheck.SILENT.add(k)
            else:
                emucheck.INTRINSICS.pop(k, None)
                emucheck.SILENT.discard(k)


def _sc(row=True, year=1943, item=0x700000a):
    """CPageUboat::Message(0xaaaa000e, 0x700000a, 0) on obj(0) (tab +0x638 0; the class list +0x62c obj(1), whose
    GetItem answers "XXI"; the info items obj(4), vtable obj(2)): the XXI boat's info box.
    g_subAmmoCfg: row 0 type 3 / version 0 (row: else type 9), years from 1939, renown 100 + k; g_startYear year;
    sprintf / vsprintf silent, counted at SC_CTR; strstr real."""
    _sc_on(True)
    cfg = bytearray(12 * 0xa5c)
    for i in range(12):
        cfg[i * 0xa5c:i * 0xa5c + 8] = P(3 if row and i == 0 else 9) + P(0)
        for k in range(10):
            cfg[i * 0xa5c + 0x28 + 4 * k:i * 0xa5c + 0x2c + 4 * k] = P(f32_(100.0 + k))
            cfg[i * 0xa5c + 0x84 + 4 * k:i * 0xa5c + 0x88 + 4 * k] = P(1939 + k)
    b = bytearray(0x1000)
    b[0x62c:0x634] = P(obj(1)) + P(obj(9))
    # (one item obj(4) for all of them: our CPageUboat has its info items 8 bytes further on than 1.4b's)
    for off in [0xa78] + list(range(0xbf0, 0xc20, 4)):
        b[off:off + 4] = P(obj(4))
    ov = {obj(0): bytes(b), obj(10): b'XXI\0', SC_CTR: P(0)}
    for o in (1, 4, 9):
        ov[obj(o)] = P(obj(2)) + bytes(0x38) + P(obj(2)) + bytes(0x200)     # (+0x3c: MenuItem's second vtable)
    ov.update(fake_vtable(obj(2), 128))
    return regs(ecx=obj(0)), [0xaaaa000e, item, obj(4)] + [0] * 9, ov, \
        {'?GetItem@MenuListBox@@QAEPADH@Z': obj(10), GETSTR: obj(11)}, \
        [AMMOCFG + (bytes(cfg),), STARTYEAR + (P(year),)]


SC_OWN = []     # (StabFmtNeed's jump table, found in _sc_n)
SC_CFG = [0]    # (our g_subAmmoCfg)


def _sc_n(pair):
    """our StabFmtCut (the copy Message calls) and its StabFmtNeed run for real."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    va = pair.new.by_name['?Message@CPageUboat@@UAEHHII@Z']
    b = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    calls = [int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'call' and i.op_str.startswith('0x')]
    k = [j for j, t in enumerate(calls) if '?StabFmtCut@@YAPADPADIPBD1IZZ' in pair.new.pe.names.get(t, ())][0]
    cut = _follow_ours_call(pair, va, k)
    need = _follow_ours_call(pair, cut, 0)
    md.detail = True
    b = pair.new.image_bytes[need - pair.new.lo:pair.new.extent(need) - pair.new.lo]
    SC_OWN[:] = [(obj(0) + 0xa70, obj(0) + 0xc30), (obj(11), obj(11) + 0x100)] + \
                [(a, a + 4) for a in ours(pair, '__imp__vsprintf')] + [(i.operands[0].mem.disp, i.operands[0].mem.disp + 0x100) for i in md.disasm(b, need)
                 if i.mnemonic == 'jmp' and i.operands[0].type == capstone.x86.X86_OP_MEM]
    SC_CFG[0] = pair.new.by_name[AMMOCFG[1]]
    # (normal: another item of the class list's tab, a message without the info box: the XXI path itself cannot be
    # compared whole, SH3B-35 moved CPageUboat's info items and m_classListSel 8 bytes on)
    return [_sc(item=0x700000b), _sc(row=False, item=0x700000b)]


acase('CPageUboat::Message', 'sh3exe', 0x004602e0, '?Message@CPageUboat@@UAEHHII@Z', 'int', 'A2-EXE-14',
      _sc_n,
      then(trig([('the XXI line without a [SUBMARINE_AMMO] row: no price (m_priceStr empty, one sprintf fewer; 1.4b printed '
                  'row 12\'s renown, past the 12 rows)', lambda: _sc(row=False), lambda r, o: returned(r) and
                  wint(r, SC_CTR) is not None and
                  wint(o, SC_CTR) == wint(r, SC_CTR) + 1 and written(r, obj(0) + 0xaac, 1) == b'\0'),
                 ('g_startYear 1950, eleven years after the row\'s first: the price of the last year (Renown9; 1.4b read '
                  'Renown11, past the 10)', lambda: _sc(year=1950), lambda r, o: returned(r) and
                  any(k[0] == SC_CFG[0] + 0x4c for k in r['reads']) and
                  not any(k[0] == SC_CFG[0] + 0x54 for k in r['reads']) and
                  any(k[0] == AMMOCFG[0] + 0x54 for k in o['reads'])),
                 ('the same in 1943 (Renown4) on both', lambda: _sc(), lambda r, o: returned(r) and
                  any(k[0] == SC_CFG[0] + 0x38 for k in r['reads']) and any(k[0] == AMMOCFG[0] + 0x38 for k in o['reads']))]),
           lambda: _sc_on(False)),
      'trigger: the class list\'s XXI line prices only a real row, in its 10 years', module=MOD, own_reads=SC_OWN)


# --------------------------------------------------------------------------- SH3A-36: CGameInfo::Init with NbFlotilla past the 8 button sets
GPI_KEYS = ['imp:%s!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z' % d for d in ('FileManager.dll', 'filemanager.dll')]


def _gpi(nb):
    """CIniFile::GetPrivateProfileIntA(sec, key, def): "NbFl..." answers nb, "MaxA..." 2 (SH3B-38 makes a 0 one),
    every other key 0."""
    return (b'\x8b\x44\x24\x08\x8b\x00' + b'\x3d' + b'NbFl' + b'\x75\x08\xb8' + P(nb) + b'\xc2\x0c\x00' +
            b'\x3d' + b'MaxA' + b'\x75\x08\xb8' + P(2) + b'\xc2\x0c\x00' + b'\x33\xc0\xc2\x0c\x00')


def _gi_init(nb=3):
    """CGameInfo::Init on obj(0x30) (zeroed: 0x240000 bytes): every ini value 0 but NbFlotilla nb."""
    import emucheck
    for k in GPI_KEYS:
        emucheck.INTRINSICS[k] = _gpi(nb)
    _quiet_alloc(True, obj(0x50))     # (EngAlloc's __LINE__ arguments differ)
    return regs(ecx=obj(0x30)), [0] * 12, {obj(0x30): bytes(0x240000)}, \
        {'imp:filemanager.dll!' + n: 0 for n in ('?GetPrivateProfileStringA@CIniFile@@UAE_NPBD00PADI@Z',
                                                 '?GetPrivateProfileYesNo@CIniFile@@UAE_NPBD0_N@Z')}


def _gi_off():
    import emucheck
    for k in GPI_KEYS:
        emucheck.INTRINSICS.pop(k, None)
    _quiet_alloc(False)


acase('CGameInfo::Init', 'sh3exe', 0x004f0c60, '?Init@CGameInfo@@QAEXXZ', 'void', 'SH3A-36',
      lambda pair: (name_static(pair, 'CGameInfo::Init ""', 0x0051da7c,
                                (0x004f0c60, None, pair.new.by_name['?Init@CGameInfo@@QAEXXZ'])), [_gi_init()])[-1],
      then(trig([('NbFlotilla=20: kept to the career page\'s 8 flotilla button sets (1.4b took 20: its flotilla loops '
                  'read and wrote m_flotillas[20], 10 entries)', lambda: _gi_init(20), lambda r, o: returned(r) and
                  wint(r, obj(0x30) + 0x236350) == 8 and wint(o, obj(0x30) + 0x236350) == 20)]), _gi_off),
      'trigger: the flotilla count from Flotilla.cfg is clamped to what the career page shows', module=MOD)


# --------------------------------------------------------------------------- A3-G1-31: an officer dropped onto another officer's post
CAMPMODE = (0x005f603c, '?g_CampaignMode@@3HA')


GCREW_OURS = [0]
GCU = '?GetCategoryUsed@CPageBarracks@@QAEHHPAH0@Z'
GCU_CODE = bytes.fromhex('8B44240CC70004000000' '8B442408C70001000000' '33C0C20C00')    # (*srcCat = 4, *used = 1)


def _bswap2(on=True):
    """CPageBarracks::Message(0xaaaa001d, crew figure 2, 0): crew member 15 (category 4: GetCategoryUsed) dropped
    onto compartment 5 (HitOfficer) on crew member 20 (HitCrew; id 7); the rest as _bswap."""
    import emucheck
    if on:
        emucheck.INTRINSICS[GCU] = GCU_CODE
    else:
        emucheck.INTRINSICS.pop(GCU, None)
    r, a, ov, rets, data = _bswap()
    b = bytearray(ov[obj(0)])
    for base, n in ((0x2108, 108), (0x22b8, 108), (0x2468, 108), (0x1300, 12)):     # (figures, rest marks, spec icons,
        for i in range(n):                                                         # skill bars)
            b[base + 4 * i:base + 4 + 4 * i] = P(obj(2))
    ov[obj(0)] = bytes(b)
    ov[obj(6)] = bytes(0xd8) + P(obj(7)) + bytes(0xf24)    # (g_pGame->m_sim->m_gameInfo obj(8))
    ov[obj(7) + 0x83c] = P(obj(8))
    crew = bytearray(data[2][2])
    crew[15 * 0xe4 + 0x38:15 * 0xe4 + 0x3c] = P(4)
    crew[20 * 0xe4 + 0x38:20 * 0xe4 + 0x3c] = P(7)
    data[2] = GCREW + (bytes(crew),)
    rets.update({'?HitCrew@CPageBarracks@@QAEHMMH@Z': 20})
    return r, [0xaaaa001d, 0x27700003, 0] + [0] * 9, ov, rets, data


def _bswap_on(pair, f):
    ro, rn = run2(pair, f, _bswap(), switches=['FixCrewSwapCompartment'])
    g = GCREW_OURS[0]
    return [('FixCrewSwapCompartment on: officer 3 (category 2) swapped with post 5\'s (category 3): the man who moves '
             'to post 3 is tagged with its category 2 (1.4b: %s, post 5\'s old record id 7: a wrong NrComp)'
             % wint(ro, GCREW[0] + 3 * 0xe4 + 0x38),
             returned(rn) and wint(rn, g + 3 * 0xe4 + 0x38) == 2 and wint(ro, GCREW[0] + 3 * 0xe4 + 0x38) == 7 and
             wint(rn, g + 5 * 0xe4 + 0x38) == 3 == wint(ro, GCREW[0] + 5 * 0xe4 + 0x38))] + _bswap2_on(pair, f)


def _bswap2_on(pair, f):
    ro, rn = run2(pair, f, _bswap2(), switches=['FixCrewSwapCompartment'])
    _bswap2(False)
    g = GCREW_OURS[0]
    return [('FixCrewSwapCompartment on: crew member 15 (category 4) swapped with member 20 of compartment 5: the man '
             'who comes back to slot 15 is tagged with category 4 (1.4b: %s, the target compartment 5)'
             % wint(ro, GCREW[0] + 15 * 0xe4 + 0x38),
             returned(rn) and wint(rn, g + 15 * 0xe4 + 0x38) == 4 and wint(ro, GCREW[0] + 15 * 0xe4 + 0x38) == 5)]


def _bswap(dst=5, dst_id=7):
    """CPageBarracks::Message(0xaaaa001d, officer icon 3, 0) on obj(0) (zeroed 0x2700 bytes: no compartment damage,
    the pool list obj(1) of size 0; dragging +0x1d34; the officer icons / post frames obj(2), vtable obj(3)): the
    focus obj(4) (vtable obj(5): IsKindOf slot 2 true); HitOfficer answers dst; g_crew zeroed but post 3's officer
    (id 2) and post dst's (id dst_id, or -1: empty); campaign mode 0; g_pGame obj(6) (zeroed: no game page)."""
    b = bytearray(0x2700)
    b[0x13f4:0x13f8] = P(obj(1))
    b[0x1d34] = 1
    for i in range(13):
        b[0x1358 + 4 * i:0x135c + 4 * i] = P(obj(2))
        b[0x1d38 + 4 * i:0x1d3c + 4 * i] = P(obj(2))
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    crew[3 * 0xe4 + 0x38:3 * 0xe4 + 0x3c] = P(2)
    crew[dst * 0xe4 + 0x38:dst * 0xe4 + 0x3c] = P(dst_id & M)
    ov = {obj(0): bytes(b), obj(1): bytes(0x200), obj(2): P(obj(3)) + bytes(0x200), obj(4): P(obj(5)),
          obj(6): bytes(0x1000)}
    ov.update(fake_vtable(obj(3), 40))
    ov.update(fake_vtable(obj(5), 8))
    return regs(ecx=obj(0)), [0xaaaa001d, 0x26550004, 0] + [0] * 9, ov, \
        {'?HitOfficer@CPageBarracks@@QAEH_N@Z': dst, slot(obj(5), 2): 1}, \
        [MENUFOCUS + (P(obj(4)),), MENUINPUT + (bytes(0x300),), GCREW + (bytes(crew),), CAMPMODE + (P(0),),
         G_PGAME + (P(obj(6)),)]


acase('CPageBarracks::Message', 'sh3exe', 0x0042f3e0, '?Message@CPageBarracks@@UAEHHII@Z', 'int', 'A3-G1-31',
      lambda pair: (GCREW_OURS.__setitem__(0, pair.new.by_name[GCREW[1]]), [_bswap(), _bswap(dst_id=-1), _bswap2()])[-1],
      _bswap_on,
      'trigger: a swapped officer carries his new post\'s category', module=MOD,
      switches=['FixCrewSwapCompartment'],
      follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")], pops={obj(5) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- SH3Sound: SonarTarget's sound (GE-29)
# SonarTarget: m_bFlag +0x44, m_pSound +0x88, m_bHeard +0x8c, m_bWasHeard +0x8d; ours only: m_SoundRef +0x98 (its
# ref +0xc0).  The sound obj(1): vtable obj(2) (Play slot 15, thiscall, 2 arguments), loop +0x242, play +0x243.
def _st(loop, heard, was, play=1, alive=True):
    """SonarTarget::Action after the first frame: this obj(0), m_pSound obj(1); ours' m_SoundRef.ref -> the cell
    obj(9) holding obj(1) (the sound alive) or 0 (the sound deleted: 1.4b's m_pSound still points at it)."""
    ov = {obj(0) + 0x44: b'\1', obj(0) + 0x88: P(obj(1)) + bytes([heard, was]), obj(0) + 0xc0: P(obj(9)),
          obj(9): P(obj(1) if alive else 0), obj(1): P(obj(2)), obj(1) + 0x242: bytes([loop, play])}
    ov.update(fake_vtable(obj(2), 20))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov


def _st_plays(r):
    return calls_to(r, slot(obj(2), 15))


ST_NORMAL = [(1, 1, 0), (1, 0, 1), (1, 1, 1), (1, 0, 0), (0, 1, 0, 1), (0, 1, 0, 0), (0, 0, 0, 1)]
acase('SonarTarget::Action', 'sh3sound', 0x10009030, '?Action@SonarTarget@@UAEXM@Z', 'void', 'GE-29',
      lambda: [_st(*s) for s in ST_NORMAL],
      trig([('a looping sound deleted (m_SoundRef 0) as the target becomes heard: no Play, m_pSound 0 (1.4b: Play '
             'through the freed sound)', _st(1, 1, 0, 1, False),
             lambda r, o: returned(r) and not _st_plays(r) and wint(r, obj(0) + 0x88) == 0 and len(_st_plays(o)) == 1),
            ('a one-shot sound deleted while heard: no Play and nothing written into it (1.4b: Play and a play '
             'flag store into the freed sound)', _st(0, 1, 0, 1, False),
             lambda r, o: returned(r) and not _st_plays(r) and no_obj_writes(r, obj(1), obj(1) + 0x1000) and
             len(_st_plays(o)) == 1),
            ('the sound alive: Play(heard, 1) as 1.4b', _st(1, 1, 0),
             lambda r, o: returned(r) and len(_st_plays(r)) == 1 and _st_plays(r)[0]['args'][:2] == [1, 1])]),
      'trigger: m_pSound is refreshed from m_SoundRef, 0 once the sound is deleted', module=MOD,
      pops={obj(2) + 0x800 + 16 * 15: 8}, own_reads=[(obj(0) + 0x88, obj(0) + 0x8c), (obj(0) + 0xc0, obj(0) + 0xc4),
                                                       (obj(9), obj(9) + 4)])


# --------------------------------------------------------------------------- sh3.exe: UpdateCareerStatus (SH3A-62)
from t7cases_fixb import _game     # noqa: E402
UCS_SYM = '?UpdateCareerStatus@@YAXXZ'
UCS_CUR = '?GetCurrentCareer@CGameInfo@@QAEHXZ'
UCS_POS = '?FormatPosition@@YAPADNN_N@Z'
UCS_STR = '?GetString@CMenuStrings@@UAEPADH@Z'
G_GAMEMODE = (0x005fd914, '?g_gameMode@@3HA')
UCS_RECS = obj(3)       # record -1 (the memory before the career's array: 1.4b reads it) at UCS_RECS, record 0 at +0x5d0


def _ucs(cur, crt_port=-1):
    """UpdateCareerStatus in a career (g_gameMode 1): CGameInfo (_game: obj(0x30)) m_curPatrol +0x1d9b00 = cur,
    m_patrols[0] +0x1d9944 = obj(1) (0x6dd8-byte records), m_careers[0] +0x1d9b28 = UCS_RECS + 0x5d0 (records
    -1 .. 1, each 0x5d0: departure long +0x170, lat +0x178, heading +0x180, port name +0x184), m_startLocation
    +0x1d9e48 = 5, m_crtPort +0x1d9e4c, the departure point +0x1d9e50 / +0x1d9e58 / +0x1d9e60 = (1.5, 2.5, 7).
    Record -1 holds (11, 22, 33): what 1.4b shows for a first-patrol save at sea; record cur - 1 (cur > 0) is
    (1.5, 2.5, 7), as LoadCareer copies it.  GetCurrentCareer answers 0, FormatPosition obj(4) ("POS"),
    GetString obj(5) ("x")."""
    rec = struct.pack('<dd', 11.0, 22.0) + struct.pack('<f', 33.0) + b'OLD\0'
    good = struct.pack('<dd', 1.5, 2.5) + struct.pack('<f', 7.0) + b'PRT\0'
    gi = {0x1d9b00: P(cur), 0x1d9944: P(obj(1)), 0x1d9b28: P(UCS_RECS + 0x5d0), 0x1d9ced: bytes(10),
          0x1d9e48: P(5) + P(crt_port & M) + struct.pack('<dd', 1.5, 2.5) + struct.pack('<f', 7.0)}
    ov, data = _game(gi)
    ov.update({obj(1): bytes(0x6dd8 * 2), UCS_RECS: bytes(0x5d0 * 3), UCS_RECS + 0x170: rec,
               UCS_RECS + 0x5d0 + 0x170: good if cur > 0 else bytes(len(good)), obj(4): b'POS\0', obj(5): b'x\0'})
    data = data + [(G_GAMEMODE[0], G_GAMEMODE[1], P(1))]
    return regs(), [0] * 12, ov, {UCS_CUR: 0, UCS_POS: obj(4), UCS_STR: obj(5)}, data


UCS_OWN = []     # (filled by _ucs_n: the sprintf / vsprintf IAT slots, StabFmtNeed's jump table)


def _ucs_fmt(on):
    """UI-12's StabFmtCut replaces 1.4b's sprintf here: sprintf (1.4b) and vsprintf (inside our StabFmtCut) both
    write 9 'A's, silenced, as CPagePatrolHist::FillPatrolList's case does; on False: restored."""
    _fph_on(9 if on else None)


def _ucs_n(pair):
    import capstone
    name_func(pair, 0x004e06d0, UCS_CUR)
    name_func(pair, 0x00448aa0, UCS_POS)
    name_func(pair, 0x004ca800, UCS_STR)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    va = pair.new.by_name[UCS_SYM]
    b = pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo]
    calls = [int(x.op_str, 16) for x in md.disasm(b, va) if x.mnemonic == 'call' and x.op_str.startswith('0x')]
    k = [n for n, t in enumerate(calls) if '?StabFmtCut@@YAPADPADIPBD1IZZ' in pair.new.pe.names.get(t, ())][0]
    cut = _follow_ours_call(pair, UCS_SYM, k)
    need = _follow_ours_call(pair, cut, 0)     # (its StabFmtNeed)
    md.detail = True
    b = pair.new.image_bytes[need - pair.new.lo:pair.new.extent(need) - pair.new.lo]
    # (1.4b's sprintf IAT slot; UI-12's StabSLen reads the argument strings on our side only: the boat names,
    # FormatPosition's and GetString's answers, the patrol area, the records' port names)
    gi = obj(0x30)
    UCS_OWN[:] = [(0x0051d70c, 0x0051d710), (obj(4), obj(6)), (gi + 0x1d9ced, gi + 0x1d9cf7),
                  (UCS_RECS, UCS_RECS + 0x5d0 * 3)] + [
        (a, a + 0x1400) for a in ours(pair, '?g_BoatNames@@3PAY14BAA@DA')] + [
        (a, a + 4) for nm in ('__imp__sprintf', '__imp__vsprintf') for a in ours(pair, nm)] + [
        (x.operands[0].mem.disp, x.operands[0].mem.disp + 0x100) for x in md.disasm(b, need)
        if x.mnemonic == 'jmp' and x.operands[0].type == capstone.x86.X86_OP_MEM]
    _ucs_fmt(True)
    return [_ucs(1), _ucs(2), _ucs(1, 3), _ucs(0, 3)]


def _ucs_pos(r):
    """FormatPosition's (long, lat) of the run."""
    c = calls_to(r, UCS_POS)
    return struct.unpack('<dd', struct.pack('<4I', *c[0]['args'][:4])) if c else None


acase('UpdateCareerStatus', 'sh3exe', 0x004412d0, UCS_SYM, 'void', 'SH3A-62', _ucs_n,
      then(trig([('a save at sea in the first patrol (cur 0, m_crtPort -1): the departure point of record 0 (1.4b: '
                  'record -1, before the array)', _ucs(0),
                  lambda r, o: returned(r) and _ucs_pos(r) == (1.5, 2.5) and _ucs_pos(o) == (11.0, 22.0)),
                 ('a save at sea in a later patrol: record cur - 1, as 1.4b', _ucs(1),
                  lambda r, o: returned(r) and _ucs_pos(r) == _ucs_pos(o) == (1.5, 2.5))]),
           lambda: _ucs_fmt(False)),
      'trigger: the description of a first-patrol save at sea reads record 0, not the memory before the array',
      module=MOD, follow=[(None, '?StabSLen@@YAIPBD000@Z')], own_reads=UCS_OWN)
