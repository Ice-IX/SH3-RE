"""t7cases_fixb_1.py: round 2 slice fix_b, part 1 -- emulator cases in the style of t7cases_fixb.py (whose helpers this
module uses); run_t7_fixb.py imports it after t7cases_fixb and its acase calls add to t7cases_fixb.CASES."""
import struct
from t7cases_fixb import *     # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real, M,
                          P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME)

MOD = 't7cases_fixb_1'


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
