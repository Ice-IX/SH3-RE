"""t7cases_fixb_3.py: round 2 slice fix_b, part 3 of the remaining entries (run with run_t7_fixb.py; the helpers are
t7cases_fixb.py's)."""
import struct
from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real,
                          M, P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME)

MOD = 't7cases_fixb_3'


def calls_to(r, s):
    return [c for c in r['calls'] if any(s in x for x in c['callee'])]


# --------------------------------------------------------------------------- anim: MngExtAnim::Message (A2-CPK-08)
def _mea(names, anim):
    """this obj(0): m_ppNames +0x58 -> obj(1), m_nNames +0x5c; the controller obj(4) (vtable obj(5): IsKindOf slot 2
    answers 1), its m_pszAnimName +0x58 -> obj(6)."""
    ov = {obj(0) + 0x58: P(obj(1)) + P(len(names)), obj(4): P(obj(5)), obj(4) + 0x58: P(obj(6) if anim else 0),
          obj(6): (anim or b'') + b'\0'}
    ov[obj(1)] = b''.join(P(obj(8 + i)) for i in range(len(names)))
    for i, n in enumerate(names):
        ov[obj(8 + i)] = n + b'\0'
    ov.update(fake_vtable(obj(5), 4))
    return regs(ecx=obj(0)), [0x768c00f4, obj(4), 0] + [0] * 9, ov, {slot(obj(5), 2): 1}


def _mea_on(pair, f):
    """(our ExtAnimLink is 0x3c bytes, 1.4b's 0x10: the sAutoPointer member COL-96 added; the allocation itself
    differs, so the off / on runs are checked here, not by the byte differential)"""
    import emucheck
    out = []
    rg, args, ov, rets = _mea([b'Gun', b'Hatch'], b'Hatch')
    emucheck.RET_OF.update(rets)
    try:
        ro = pair.run_orig(f, rg, args, ov)
        roff = pair.run_new(f, rg, args, ov, [], False)
        ron = pair.run_new(f, rg, args, ov, [], True)
    finally:
        for n in rets:
            emucheck.RET_OF.pop(n, None)
    def link(r):
        return [c for c in r['calls'] if any('sAutoList@@QAE@PAPAU0@@Z' in x for x in c['callee'])]
    out.append(('Enabled=0: a named controller is linked as in 1.4b (sAutoList ctor on m_pLinks, no Assign; 1.4b: %d '
                'link, %d Assign)' % (len(link(ro)), len(calls_to(ro, 'Assign@sAutoPointer'))),
                returned(roff) and len(link(roff)) == len(link(ro)) == 1 and not calls_to(roff, 'Assign@sAutoPointer')))
    out.append(('Enabled=1: the link also follows the controller (sAutoPointer::Assign called once)',
                returned(ron) and len(link(ron)) == 1 and len(calls_to(ron, 'Assign@sAutoPointer')) == 1))
    return out


acase('MngExtAnim::Message (A2-CPK-08)', 'anim', 0x10002650, '?Message@MngExtAnim@@UAEHHII@Z', 'int', 'A2-CPK-08',
      lambda: [_mea([b'Gun'], b'Hatch'), _mea([b'Gun', b'Bow'], b'Hatch'), _mea([], b'x')], _mea_on,
      'Enabled=0: the link keeps a raw pointer as 1.4b (no sAutoPointer link into the controller: v1.3); Enabled=1 '
      '(COL-96): the link also follows the controller\'s lifetime', pops={obj(5) + 0x820: 4}, module=MOD,
      follow=[(None, '??0ExtAnimLink@@QAE@PAPAUsAutoList@@PAVExtAnimCtl@@@Z')])


# --------------------------------------------------------------------------- sh3.exe: the mission messages' receivers (MIS-26, MIS-08)
SIMDATA_IAT = (0x0051d850, '__imp_?ms_pstSimData@CSimData@@2PAV1@A')
GDIM = 'imp:MessageNet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'


def _simfind(found, typ=0x20001000, extra=None):
    """CSimData::ms_pstSimData (IAT -> obj(6) -> obj(1)) -> m_pIDManager +4 = obj(2) (vtable obj(3): FindObject
    slot 21 answers obj(4) or 0; the same manager is GetDefaultIDManager's); the object obj(4) (vtable obj(5):
    GetTypeID slot 0 answers typ)."""
    ov = {obj(6): P(obj(1)), obj(1) + 4: P(obj(2)), obj(2): P(obj(3)), obj(4): P(obj(5))}
    ov.update(fake_vtable(obj(3), 24))
    ov.update(fake_vtable(obj(5), 4))
    ov.update(extra or {})
    rets = {slot(obj(3), 21): obj(4) if found else 0, slot(obj(5), 0): typ, GDIM: obj(2)}
    return ov, rets, [SIMDATA_IAT + (P(obj(6)),)]


def _msg(found, typ=0x20001000, msg_fields=None, obj_fields=None):
    ov, rets, data = _simfind(found, typ, obj_fields)
    ov[obj(0)] = bytes(0x80)
    for off, b in (msg_fields or {}).items():
        ov[obj(0) + off] = b
    return regs(ecx=obj(0)), [obj(9)] + [0] * 11, ov, rets, data


MSG_POPS = {obj(3) + 0x800 + 16 * 21: 4}


def _no_obj_store(desc):
    return (desc, lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and
            not any(a < 0x1000 for a in r['writes']))


def msg_case(name, ova, sym, fix, normal, spec, trig_inputs, **kw):
    acase(name, 'sh3exe', ova, sym, 'bool', fix, normal,
          trig([(d, i, (lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 1 and
                         not any(a < 0x10000 for a in r['writes']))) for d, i in trig_inputs]),
          spec, pops=dict(list(MSG_POPS.items()) + list(kw.pop('pops_extra', {}).items())), module=MOD, **kw)


EV_F = {0x24: P(7), 0x28: b'\x01\x00'}
msg_case('CEventsStateISMsg::OnReceive', 0x004c5b50, '?OnReceive@CEventsStateISMsg@@UAE_NPAVIMessenger@MsgNet@@@Z',
         'MIS-26', lambda: [_msg(1, msg_fields=EV_F), _msg(1, msg_fields={0x24: P(7), 0x28: b'\x00\x01'})],
         'trigger: an event ID the receiver does not know: the message is consumed (true), nothing written',
         [('an unknown event ID (FindObject 0)', _msg(0, msg_fields=EV_F))])
RT_F = {0x24: P(7), 0x2c: struct.pack('<d', 120.0)}
msg_case('CUnitsReportTimeISMsg::OnReceive', 0x004c5ae0,
         '?OnReceive@CUnitsReportTimeISMsg@@UAE_NPAVIMessenger@MsgNet@@@Z', 'MIS-26',
         lambda pair: (name_func(pair, 0x004d6862, '?SetSecondsUntilReport@CUnitGroup@@QAEXN@Z'),
                       [_msg(1, t, RT_F) for t in (0x20001000, 0x20001001, 0x20001102, 0x20000000)])[1],
         'trigger: a unit / group / event ID the receiver does not know: consumed, nothing written',
         [('an unknown unit ID (FindObject 0)', _msg(0, 0x20001000, RT_F))])
UD_F = {0x24: P(7), 0x28: P(3)}
msg_case('C3DUnitsDataMsg::OnReceive', 0x004c5b80, '?OnReceive@C3DUnitsDataMsg@@UAE_NPAVIMessenger@MsgNet@@@Z',
         ('MIS-26', 'MIS-08'),
         lambda: [_msg(1, 0x20001000, UD_F), _msg(1, 0x20001001, UD_F, {obj(4) + 0x34: P(obj(7))}),
                  _msg(1, 0x20000000, UD_F)],
         'trigger: an unknown ID is consumed (MIS-26); a group without a leader is skipped (MIS-08)',
         [('an unknown ID (FindObject 0)', _msg(0, 0x20001000, UD_F)),
          ('a group without a leader (m_pLeader +0x34 NULL)', _msg(1, 0x20001001, UD_F, {obj(4) + 0x34: P(0)}))])
def _logic_msg(found):
    """the mission logic obj(4): every dword a pointer to the fake vtable obj(8) (its logbooks' Load / Save: stubs
    popping (file, flag)), except its own vtable obj(5)"""
    lg = {obj(4) + 4: P(obj(8)) * 0xfff}
    lg.update(fake_vtable(obj(8), 32))
    return _msg(found, msg_fields={6: P(9), 0x24: b'\x01\x00\x01\x00' + P(5) * 20}, obj_fields=lg)


for _n, _va, _s in (('OnReceive', 0x004c57e0, '?OnReceive@CMissLogicSaveMsg@@UAE_NPAVIMessenger@MsgNet@@@Z'),
                    ('OnSend', 0x004c5970, '?OnSend@CMissLogicSaveMsg@@UAE_NPAVIMessenger@MsgNet@@@Z')):
    msg_case('CMissLogicSaveMsg::' + _n, _va, _s, 'MIS-26',
             lambda: [_logic_msg(1)],
             'trigger: the mission logic ID unknown (GetDefaultIDManager()->FindObject 0): true, nothing written',
             [('an unknown mission logic ID', _logic_msg(0))], pops_extra={obj(8) + 0x800: 8, obj(8) + 0x810: 4})     # (CLogbook::Load(file, flag), Save(file))


def _muc(kind, found, group):
    """CMisUnitsConfig::HandleMessage(from obj(10): vtable obj(11), GetObjectType slot 1 = kind; m_unit +0x28): the
    unit obj(4) (m_pGroup +0x74 = obj(7) or 0); RemoveUnitFromGroup / ApplyGroupLeader stubs."""
    ov, rets, data = _simfind(found, 0x20001000, {obj(4) + 0x74: P(obj(7) if group else 0)})
    ov[obj(10)] = P(obj(11))
    ov[obj(10) + 0x28] = P(5)
    ov.update(fake_vtable(obj(11), 4))
    rets[slot(obj(11), 1)] = kind
    return regs(ecx=obj(0)), [obj(10)] + [0] * 11, ov, rets, data


def _muc_names(pair):
    name_func(pair, 0x004ba340, '?RemoveUnitFromGroup@CMisUnitsConfig@@QAEXPAVCUnit@@PAVCUnitGroup@@@Z')
    name_func(pair, 0x004b9e20, '?ApplyGroupLeader@CMisUnitsConfig@@QAEXPAVCUnit@@@Z')


acase('CMisUnitsConfig::HandleMessage (MIS-26: 0x74 / 0x75)', 'sh3exe', 0x004c7530,
      '?HandleMessage@CMisUnitsConfig@@UAE_NPAVIBaseObject@MsgNet@@@Z', 'bool', 'MIS-26',
      lambda pair: (_muc_names(pair), [_muc(k, f, 1) for k in (0x74, 0x75) for f in (0, 1)])[1],
      trig([('%s for a unit no longer in a group (m_pGroup NULL): not applied' % w, _muc(k, 1, 0),
             (lambda w: lambda r, o: returned(r) and not calls_to(r, w))(w))
            for k, w in ((0x74, 'RemoveUnitFromGroup'), (0x75, 'ApplyGroupLeader'))]),
      'trigger: detach / set-leader messages for a unit without a group are consumed without effect',
      pops=dict(list(MSG_POPS.items()) + [(obj(11) + 0x810, 0)]), module=MOD,
      follow=[(None, '?FindSimObject@@YAPAVCTypeID@@USIDNet@MsgNet@@@Z')])     # (inline in 1.4b)


# --------------------------------------------------------------------------- simdata: FilterByDate (MIS-08)
def _fbd(typ, leader=True, entry=19400101, exit_=19430101):
    """obj(0) (vtable obj(1): GetTypeID slot 0 = typ); a unit / group leader obj(2) (entry +0xa4, exit +0xac); a
    group's m_pLeader +0x34."""
    tgt = obj(0) if typ == 0x20001000 else obj(2)
    ov = {obj(0): P(obj(1)), obj(0) + 0x34: P(obj(2) if leader else 0), tgt + 0xa4: P(entry), tgt + 0xac: P(exit_)}
    ov.update(fake_vtable(obj(1), 2))
    return regs(), [obj(0), 19410101, 19420101] + [0] * 9, ov, {slot(obj(1), 0): typ}


acase('FilterByDate (MIS-08)', 'simdata', 0x10013a20, '?FilterByDate@@YA_NPAVCTypeID@@JJ@Z', 'bool', 'MIS-08',
      lambda: [_fbd(0x20001000), _fbd(0x20001001), _fbd(0x20001001, True, 19440101), _fbd(0x20001000, True, 1, 2)],
      trig([('a group without a leader: filtered out (false), no read through NULL', _fbd(0x20001001, False),
             lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0)]),
      'Enabled=1: a leaderless group is outside every date range', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: SPlatformInfo ctor (MIS-25)
def _spi(name, tex=0):
    """this obj(0); the platform obj(1): m_szFile +0x10 -> obj(2)"""
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, {obj(0): bytes(16), obj(1) + 0x10: P(obj(2)), obj(2): name + b'\0'},
            {'imp:FileManager.dll!?LoadTgaTexture@@YAPAUsTexture@@PADII0@Z': tex})


acase('SPlatformInfo::SPlatformInfo (MIS-25)', 'sh3exe', 0x004b5200, '??0SPlatformInfo@@QAE@PAVCPlatform@@@Z', 'void',
      'MIS-25', lambda: [_spi(b'NKLKatyusha'), _spi(b'x' * 247)],
      trig([('an icon name of 300 characters (the 256-byte buffer would overflow): no sprintf, no texture, no icon',
             _spi(b'x' * 300),
             lambda r, o: returned(r) and not calls_to(r, 'sprintf') and not calls_to(r, 'LoadTgaTexture') and
             wint(r, obj(0) + 4) == 0 and wint(r, obj(0) + 8) == 0)]),
      'Enabled=1: a platform file name longer than 247 characters gets no silhouette icon', module=MOD,
      own_reads=[(obj(2), obj(2) + 0x200)])     # (the length check reads the name)


# --------------------------------------------------------------------------- simdata: CUsedNamesMap::GetNextAvailableName (MIS-25)
GUAN = '?GetUnitAvailableName@CUsedNamesMap@@QAEXPAVCClassRoster@@PAD@Z'


def _gnan(disp, date=19410101):
    """the roster obj(1): appearance +0x10, disappearance +0x14, m_szDisplayName +0x18 -> obj(2); GetUnitAvailableName
    a stub (pops 8)"""
    return (regs(ecx=obj(0)), [obj(1), date] + [0] * 10,
            {obj(1) + 0x10: P(19390101) + P(19450101) + P(obj(2)), obj(2): disp + b'\0'})


def _gnan_on(pair, f):
    ro, r = run2(pair, f, _gnan(b'Type VIIC ' + b'x' * 600))
    co, c = calls_to(ro, 'GetUnitAvailableName'), calls_to(r, 'GetUnitAvailableName')
    so = co[0]['args'][1] if co and len(co[0]['args']) > 1 else None
    sn = c[0]['args'][1] if c and len(c[0]['args']) > 1 else None
    return [('a DisplayName of 610 characters: the name is built in a stack buffer, not in the 512-byte static '
             '(1.4b: into its static %s; ours: %s), and no name results' % (so and hex(so), sn and hex(sn)),
             returned(r) and len(c) == 1 and sn is not None and sn >= 0x00100000 and sn != so and
             r['regs']['eax'] == 0)]


acase('CUsedNamesMap::GetNextAvailableName (MIS-25)', 'simdata', 0x1000c9c0,
      '?GetNextAvailableName@CUsedNamesMap@@QAEPADPAVCClassRoster@@J@Z', 'ptr', 'MIS-25',
      lambda pair: (name_func(pair, 0x1000c860, GUAN),
                    name_static(pair, 's_szName@UnitNames', 0x100260c8,
                                pair.func(0x1000c9c0, '?GetNextAvailableName@CUsedNamesMap@@QAEPADPAVCClassRoster@@J@Z')),
                    [_gnan(b'Type VIIC'), _gnan(b'x' * 499), _gnan(b'Type VIIC', 19380101)])[2],
      _gnan_on, 'Enabled=1: a DisplayName longer than 499 characters cannot overflow the static name buffer',
      module=MOD, own_reads=[(obj(2), obj(2) + 0x400), (obj(1) + 0x18, obj(1) + 0x1c)])


# --------------------------------------------------------------------------- simdata: CCountry::LoadRoster (MIS-25)
def _lr(dir_):
    """dir obj(2); _findfirst answers -1 (no file)"""
    return (regs(ecx=obj(0)), [obj(2), obj(3)] + [0] * 10, {obj(2): dir_ + b'\0'},
            {'imp:msvcr71.dll!_findfirst': 0xffffffff})


acase('CCountry::LoadRoster (MIS-25)', 'simdata', 0x10012ef0, '?LoadRoster@CCountry@@AAEXPADPAV?$TVector@PAX@@@Z',
      'void', 'MIS-25', lambda: [_lr(b'data\\Roster\\German\\Sea'), _lr(b'd' * 249)],
      trig([('a folder of 260 characters (the 256-byte mask would overflow): nothing searched, nothing written',
             _lr(b'd' * 260), lambda r, o: returned(r) and not calls_to(r, '_findfirst') and
             not any(a >= 0x10000 for a in r['writes']) or False)]),
      'Enabled=1: a roster folder path too long for the 256-byte mask is skipped', module=MOD,
      own_reads=[(obj(2), obj(2) + 0x200)])


def _cl(name):
    """the country obj(0) (its unit lists inside); the country name obj(2); LoadRoster a stub"""
    return regs(ecx=obj(0)), [obj(2)] + [0] * 11, {obj(0): bytes(0x100), obj(2): name + b'\0'}


acase('CCountry::Load (MIS-25)', 'simdata', 0x10013160, '?Load@CCountry@@QAEXPAD@Z', 'void', 'MIS-25',
      lambda pair: (name_func(pair, 0x10012ef0, '?LoadRoster@CCountry@@AAEXPADPAV?$TVector@PAX@@@Z'),
                    [_cl(b'German'), _cl(b'g' * 200)])[1],
      trig([('a country name of 300 characters (the 256-byte folder paths would overflow): no roster loaded',
             _cl(b'g' * 300), lambda r, o: returned(r) and not r['calls'])]),
      'Enabled=1: a country whose roster folder paths do not fit 256 bytes is not loaded', module=MOD,
      own_reads=[(obj(2), obj(2) + 0x200)], pops={})


# --------------------------------------------------------------------------- sh3.exe: CPageIngameOptions (GB-15)
def _pio_names(pair):
    name_func(pair, 0x00409780, '?Save@CNetSettings@@QAEXXZ')
    name_func(pair, 0x004ce840, '?Message@MenuGroup@@UAEHHII@Z')


def _pio(names, torp, id_=0x3d030002):
    """this obj(0) (vtable obj(4)); m_showNames +0x108 -> obj(1), m_showNamesOnTorpedos +0x10c -> obj(2) (m_checked
    +0x100); g_pGame obj(3) (m_net.m_showPlayersNames +0x265 / m_showNamesOnTorpedos +0x266)"""
    ov = {obj(0): P(obj(4)), obj(0) + 0x108: P(obj(1) if names else 0) + P(obj(2) if torp else 0),
          obj(1) + 0x100: b'\x01', obj(2) + 0x100: b'\x01', obj(3) + 0x260: bytes(16)}
    ov.update(fake_vtable(obj(4), 32))
    return (regs(ecx=obj(0)), [0xaaaa0004, id_, 0] + [0] * 9, ov, {GRC: 0}, [G_PGAME + (P(obj(3)),)])


GRC = 'imp:Kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'     # (GetMultiplayerMaster's lookup)


acase('CPageIngameOptions::Message (GB-15)', 'sh3exe', 0x004730e0, '?Message@CPageIngameOptions@@UAEHHII@Z', 'int',
      'GB-15', lambda pair: (_pio_names(pair), [_pio(1, 1), _pio(1, 1, 0x3d030001), _pio(1, 1, 0x3d0000ff)])[1],
      trig([('OK with the "names on torpedoes" switch missing from the layout: the other switch is stored and saved',
             _pio(1, 0), lambda r, o: returned(r) and r['writes'].get(obj(3) + 0x265) == 1 and
             obj(3) + 0x266 not in r['writes'] and calls_to(r, 'Save@CNetSettings')),
            ('OK with both switches missing: saved unchanged', _pio(0, 0),
             lambda r, o: returned(r) and not ({obj(3) + 0x265, obj(3) + 0x266} & set(r['writes'])) and
             calls_to(r, 'Save@CNetSettings'))]),
      'Enabled=1: a layout without the multiplayer switches does not fault the OK button', module=MOD)


def _pio_ra(names, torp, mode=None):
    """mode: None = no master; else the master obj(5) (vtable obj(6), slot 5 -> obj(7)), its slot 3 -> obj(9)
    (vtable obj(10)) whose GetMode slot 31 answers mode"""
    rg, args, ov, rets, data = _pio(names, torp)
    ov[obj(1) + 0xd8] = P(7)
    ov[obj(2) + 0xd8] = P(7)
    if mode is not None:
        ov.update({obj(5): P(obj(6)), obj(7): P(obj(8)), obj(9): P(obj(10))})
        for k in (6, 8, 10):
            ov.update(fake_vtable(obj(k), 32))
        rets = {GRC: obj(5), slot(obj(6), 5): obj(7), slot(obj(8), 3): obj(9), slot(obj(10), 31): mode}
    return rg, [0] * 12, ov, rets, data


def _master_silent(on):
    """GetMultiplayerMaster's lookup (sRuntimeClass::GetRuntimeClass, then two getters of the session) as silent
    real code answering the fake master: with the fixes on, our ResetAlpha evaluates the lookup twice (STAB_SEL's
    GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode(), a pure getter: reported as a codegen-level
    difference); GetMode itself (slot 31) stays in the trace."""
    import emucheck
    code = {GRC: b'\xb8' + P(obj(5)) + b'\xc3', slot(obj(6), 5): b'\xb8' + P(obj(7)) + b'\xc2\x0c\x00',
            slot(obj(8), 3): b'\xb8' + P(obj(9)) + b'\xc2\x0c\x00'}
    for k, v in code.items():
        if on:
            emucheck.INTRINSICS[k] = v
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _pio_ra_on(pair, f):
    _master_silent(False)
    out = []
    ro, r = run2(pair, f, _pio_ra(1, 1))
    out.append(('no multiplayer master (GetMultiplayerMaster 0; 1.4b: %s): both switches off and not focusable'
                % ro['outcome'], returned(r) and wint(r, obj(1) + 0xd8) == 0 and wint(r, obj(2) + 0xd8) == 0 and
                r['writes'].get(obj(1) + 0x100) == 0 and calls_to(r, 'ResetAlpha@MenuPage')))
    for n, t in ((1, 0), (0, 1), (0, 0)):
        ro, r = run2(pair, f, _pio_ra(n, t))
        out.append(('a switch missing from the layout (names %d, torpedoes %d): page shown, switches untouched'
                    % (n, t), returned(r) and not any(obj(1) <= a < obj(3) for a in r['writes']) and
                    calls_to(r, 'ResetAlpha@MenuPage') and any(len(c['callee']) and
                                                               slot(obj(4), 13) in c['callee'] for c in r['calls'])))
    return out


acase('CPageIngameOptions::ResetAlpha (GB-14, GB-15)', 'sh3exe', 0x004731e0, '?ResetAlpha@CPageIngameOptions@@UAEXXZ',
      'void', ('GB-14', 'GB-15'),
      lambda pair: (name_func(pair, 0x004d4b50, '?ResetAlpha@MenuPage@@UAEXXZ'),
                    _master_silent(True), [_pio_ra(1, 1, 1), _pio_ra(1, 1, 0), _pio_ra(1, 1, 2)])[2], _pio_ra_on,
      'Enabled=1: no master or a layout without the switches opens the page without them', module=MOD,
      pops={obj(4) + 0x800 + 16 * 13: 12, obj(6) + 0x800 + 16 * 5: 12, obj(8) + 0x800 + 16 * 3: 12},
      follow=[(None, '?GetMultiplayerMaster@@YAPAUIMultiplayerSession@@XZ')])


# --------------------------------------------------------------------------- sh3.exe: CPageBinocular::ResetAlpha (GA-15)
def _pbin_names(pair):
    name_func(pair, 0x004d4b50, '?ResetAlpha@MenuPage@@UAEXXZ')
    name_func(pair, 0x00402b50, '?SendGameMessage@@YAPAUsRuntimeInstance@@IHIIPAH@Z')
    name_func(pair, 0x0050ed08, '?Sweep@FullHSweep@utl@@SAPAUsRuntimeInstance@@PAUsObject@@PAUsVirtual@@IH@Z')


def _pbin(dial, cross, labels=True):
    """this obj(0) (vtable obj(4): Show slot 13); m_dial +0x108 -> obj(1), m_cross +0x10c -> obj(2) (m_alpha +0x68);
    the gun labels +0x110 / +0x114 -> obj(5) / obj(6) (m_state +0x8c); g_pGame obj(3): m_sim +0xd8 -> obj(7),
    m_player +0x7f8"""
    ov = {obj(0): P(obj(4)), obj(0) + 0x108: P(obj(1) if dial else 0) + P(obj(2) if cross else 0) +
          P(obj(5) if labels else 0) + P(obj(6) if labels else 0), obj(1) + 0x68: P(9), obj(2) + 0x68: P(9),
          obj(5) + 0x8c: P(1), obj(6) + 0x8c: P(1), obj(3) + 0xd8: P(obj(7)), obj(7) + 0x7f8: P(obj(8))}
    ov.update(fake_vtable(obj(4), 16))
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(3)),)]


acase('CPageBinocular::ResetAlpha (GA-15)', 'sh3exe', 0x00475920, '?ResetAlpha@CPageBinocular@@UAEXXZ', 'void',
      'GA-15', lambda pair: (_pbin_names(pair), [_pbin(1, 1), _pbin(1, 1, False)])[1],
      trig([('%s missing from the layout: the other dial cleared, the page set up' % w, _pbin(d, c),
             (lambda d, c: lambda r, o: returned(r) and (wint(r, obj(1) + 0x68) == 0) == bool(d) and
              (wint(r, obj(2) + 0x68) == 0) == bool(c) and wint(r, obj(5) + 0x8c) == 0 and
              calls_to(r, 'Sweep@FullHSweep'))(d, c)) for w, d, c in (('the dial', 0, 1), ('the cross', 1, 0),
                                                                      ('dial and cross', 0, 0))]),
      'Enabled=1: a binocular layout without the dial / cross controls does not fault', module=MOD,
      pops={obj(4) + 0x800 + 16 * 13: 12})


# --------------------------------------------------------------------------- sh3.exe: CMenuTextImg::CountPages (SH3A-01)
def _ctp(msgs, lines=10):
    """this obj(0): m_font +0x40, m_h +0x88, m_pages +0xc8, m_list +0xd4 -> the first message; msgs: (valid, m_nC)
    as obj(10 + i) (next +4, m_nC +0xc; vtable obj(1): IsKindOf answers 1, obj(2): 0); GetLinesFit a stub = lines"""
    ov = {obj(0) + 0x40: P(obj(3)), obj(0) + 0x88: P(f32_(100.0)), obj(0) + 0xc8: P(77),
          obj(0) + 0xd4: P(obj(10) if msgs else 0)}
    for i, (valid, n) in enumerate(msgs):
        ov[obj(10 + i)] = P(obj(1) if valid else obj(2)) + P(obj(11 + i) if i + 1 < len(msgs) else 0) + P(0) + P(n)
    ov.update(fake_vtable(obj(1), 4))
    ov.update(fake_vtable(obj(2), 4))
    return regs(ecx=obj(0)), [0] * 12, ov, {slot(obj(1), 2): 1, slot(obj(2), 2): 0,
                                             '?GetLinesFit@CFontBase@@QAEHMM@Z': lines}


def _silent(code, on):
    """code {intrinsic key: x86 bytes}: run as silent real code (on) or removed again"""
    import emucheck
    for k, v in code.items():
        if on:
            emucheck.INTRINSICS[k] = v
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


# (our loop asks each message's IsKindOf twice, a pure query: the normal inputs keep it out of the trace)
CTP_ISKIND = {slot(obj(1), 2): b'\xb0\x01\xc2\x04\x00', slot(obj(2), 2): b'\x32\xc0\xc2\x04\x00'}


def _ctp_pages(want):
    return lambda r, o: returned(r) and wint(r, obj(0) + 0xc8) == want


acase('CMenuTextImg::CountPages (SH3A-01)', 'sh3exe', 0x004496a0, '?CountPages@CMenuTextImg@@QAEXXZ', 'void',
      'SH3A-01', lambda pair: (name_func(pair, 0x0050de00, '?GetLinesFit@CFontBase@@QAEHMM@Z'), _silent(CTP_ISKIND, True),
                               [_ctp([]), _ctp([(1, 2), (1, 3), (1, 4)]), _ctp([(1, 9)] * 3), _ctp([(1, 5)] * 5)])[2],
      lambda pair, f: (_silent(CTP_ISKIND, False), [])[1] + trig([('a message taller than the box (12 lines, 10 fit): a page of its own, the loop ends (1.4b: endless)',
             _ctp([(1, 2), (1, 12), (1, 1)]), _ctp_pages(3)),
            ('two invalid messages in a row, then a valid one: both skipped', _ctp([(1, 1), (0, 0), (0, 0), (1, 1)]),
             _ctp_pages(1)),
            ('an invalid last message: the list ends (1.4b: reads through its NULL next)', _ctp([(1, 1), (0, 0)]),
             _ctp_pages(1))])(pair, f),
      'Enabled=1: page counting ends for tall or invalid messages', pops={obj(1) + 0x820: 4, obj(2) + 0x820: 4},
      module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CMapLabelPoint ctor (UI-23)
from t7cases_fixb import SPRINTF, SPRINTF_PLAIN  # noqa: E402
from t7cases_fixb import _grow_alloc  # noqa: E402


MLP_OWN = []        # (own_reads: StabFmtNeed's switch table, found per build by _mlp_setup)


def _mlp_table(pair):
    """[(lo, hi)] of the jump table of our StabFmtNeed (jmp [reg*4 + table]: 0x54 bytes)."""
    import capstone
    va = pair.new.by_name['?StabFmtNeed@@YAIPBD0I@Z']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:pair.new.extent(va) - pair.new.lo], va):
        if i.mnemonic == 'jmp' and i.operands[0].type == capstone.x86.X86_OP_MEM and i.operands[0].mem.scale == 4:
            a = i.operands[0].mem.disp & 0xffffffff
            return [(a, a + 0x54)]
    raise SystemExit('t7cases_fixb_3: no jump table in StabFmtNeed')


def _mlp_setup(pair, silent=True):
    """sprintf runs as SPRINTF_PLAIN (the format copied, '%%' -> '%') on both sides; silent for the normal inputs
    (1.4b prints into m_label, ours into a stack buffer then copies: the same label)"""
    import emucheck
    name_func(pair, 0x004ab2b0, '??0CMapPoint@@QAE@PAPAUsAutoList@@NNM@Z')
    name_func(pair, 0x004ca800, '?GetString@CMenuStrings@@UAEPADH@Z')
    name_func(pair, 0x005296c4, '??_7CMapLabelPoint@@6B@')
    MLP_OWN[:] = _mlp_table(pair)
    # (1.4b's names end g_mapViews' range only at g_pMenu: g_mapToolCount named, not reached as g_mapViews + 184)
    pair.orig.pe.add_name(0x00554530, '?g_mapToolCount@@3HA')
    pair.orig.by_name.setdefault('?g_mapToolCount@@3HA', 0x00554530)
    emucheck.INTRINSICS[SPRINTF] = SPRINTF_PLAIN
    if silent:
        emucheck.SILENT.add(SPRINTF)
    else:
        emucheck.SILENT.discard(SPRINTF)


def _mlp_normal(pair):
    _mlp_setup(pair)
    return [_mlp(b'Mark %d'), _mlp(b''), _mlp(b'x' * 19)]


def _mlp(fmt):
    """this obj(0) (m_label +0x14, 0x14 bytes; obj(0) + 0x28 on: a guard); the menu string obj(5)"""
    return (regs(ecx=obj(0)), [obj(1)] + list(struct.unpack('<4I', struct.pack('<dd', 10.0, 20.0))) + [f32_(1.0)] +
            [0] * 6, {obj(0): bytes(0x40), obj(5): fmt + b'\0'},
            {'?GetString@CMenuStrings@@UAEPADH@Z': obj(5)}, [(0x00554530, '?g_mapToolCount@@3HA', P(4))])


def _mlp_trigger(pair, f):
    import emucheck
    _mlp_setup(pair, False)
    out = []
    try:
        for desc, fmt, want in (('a label format of 40 characters: the label cut to 19 + NUL inside m_label',
                                 b'Navigation mark number %d of the map', b'Navigation mark num\0'),
                                ('a format with "%s %s" (a bad translation): printed as plain text, no sprintf',
                                 b'%s%s', None)):
            ro, r = run2(pair, f, _mlp(fmt))
            lab = written(r, obj(0) + 0x14, 0x14)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(r) and no_obj_writes(r, obj(0) + 0x28,
                        obj(0) + 0x40) and (lab == want if want else not calls_to(r, 'sprintf'))))
    finally:
        emucheck.INTRINSICS.pop(SPRINTF, None)
        emucheck.SILENT.discard(SPRINTF)
    return out


acase('CMapLabelPoint::CMapLabelPoint (UI-23)', 'sh3exe', 0x004ac6d0,
      '??0CMapLabelPoint@@QAE@PAPAUsAutoList@@NNM@Z', 'ptr', 'UI-23',
      _mlp_normal, _mlp_trigger,
      'Enabled=1: the map label (20 bytes) is printed through a checked format and cut to fit', module=MOD,
      follow=[(None, '?StabFmtNeed@@YAIPBD0I@Z')], own_reads=MLP_OWN)     # (its switch table)


# --------------------------------------------------------------------------- sh3.exe: the crew's nearest-enemy picks (MIS-66)
def _sne_names(pair):
    name_func(pair, 0x004b3190, '?FindNearest@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMP6A_NH@Z@Z')
    name_func(pair, 0x004b8bf0, '?Selection_Set@@YAXPAUsUnitContact@@HH@Z')


def _sne(cmds, kind=1, mine=True):
    """this obj(0): m_pOwner +4 = obj(1) (m_pHandler +0x118 -> obj(2), m_sub +0x84 -> obj(3), target +0x2c);
    FindNearest answers the contact obj(4) (m_kind +0x11c); SH3Commands::s_pSH3Commands obj(5) (target +0x2c = the
    sim obj(6), m_player +0x7f8)"""
    ov = {obj(0) + 4: P(obj(1)), obj(1) + 0x118: P(obj(2)), obj(2) + 0x84: P(obj(3)),
          obj(3) + 0x2c: P(obj(7) if mine else obj(8)), obj(4) + 0x11c: P(kind), obj(5) + 0x2c: P(obj(6)),
          obj(6) + 0x7f8: P(obj(7))}
    return (regs(ecx=obj(0)), [obj(10)] + [0] * 11, ov,
            {'?FindNearest@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMP6A_NH@Z@Z': obj(4)},
            [(0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A', P(obj(9))),
             (0x006307b8, '?s_pSH3Commands@SH3Commands@@2PAV1@A', P(obj(5) if cmds else 0))])


for _n, _va, _s in (('CTargetTask::SelectNearestEnemy', 0x004c29b0, '?SelectNearestEnemy@CTargetTask@@QAEXP6A_NH@Z@Z'),
                    ('CGunCrewTask::SelectNearestEnemyForGuns', 0x004c2a30,
                     '?SelectNearestEnemyForGuns@CGunCrewTask@@QAEXP6A_NH@Z@Z')):
    acase(_n + ' (MIS-66)', 'sh3exe', _va, _s, 'void', 'MIS-66',
          lambda pair: (_sne_names(pair), [_sne(1), _sne(1, 0), _sne(1, 3), _sne(1, 2, False)])[1],
          trig([('no commands controller (no sim; 1.4b reads its player through NULL): nothing selected', _sne(0),
                 lambda r, o: returned(r) and not calls_to(r, 'Selection_Set'))]),
          'Enabled=1: without a sim the crew order selects nothing', module=MOD)


# --------------------------------------------------------------------------- sh3sound: SdMusic::~SdMusic (A2-CPK-07)
SLEEP = 'imp:kernel32.dll!Sleep'
WFSO = 'imp:kernel32.dll!WaitForSingleObject'


def _sdm(loaded, h=0, wait=0, states=0):
    """this obj(0): m_nStates +0x58, m_pStates +0x5c (obj(1): 0x4c-byte states), m_bLoaded +0x1a8, our m_StabLoad.h
    +0x1c4 (past 1.4b's object)"""
    ov = {obj(0): bytes(0x1d0), obj(0) + 0x58: P(states) + P(obj(1)), obj(0) + 0x1a8: bytes([loaded]),
          obj(0) + 0x1c4: P(h), obj(1): bytes(0x4c * max(states, 1))}
    return regs(ecx=obj(0)), [0] * 12, ov, {WFSO: wait}


def _sdm_sleeps(r):
    return len(calls_to(r, '!Sleep'))


def _sdm_dtor(pair):
    """SdMusic::~SdMusic, checked here (its normal inputs cannot pass the differential: our loop loads the
    WaitForSingleObject IAT slot at the raw address where 1.4b's loads Sleep's): Enabled=0 = 1.4b's wait (200 x
    15 ms for a load that never ends), Enabled=1 = the fix."""
    import emucheck
    f = pair.func(0x10003e30, '??1SdMusic@@UAE@XZ')
    name_func(pair, 0x1000bb30, '??_7SdMusic@@6B@')
    out = []
    for loaded in (1, 0):
        rg, args, ov, rets = _sdm(loaded)
        emucheck.RET_OF.update(rets)
        try:
            ro, roff = pair.run_orig(f, rg, args, ov), pair.run_new(f, rg, args, ov, [], False)
        finally:
            emucheck.RET_OF.pop(WFSO, None)
        out.append(('~SdMusic, Enabled=0, m_bLoaded %d: as 1.4b (%d sleeps, ours %d; EngFree of the states)' % (
            loaded, _sdm_sleeps(ro), _sdm_sleeps(roff)), returned(roff) and returned(ro) and
            _sdm_sleeps(ro) == _sdm_sleeps(roff) == (0 if loaded else 200) and not calls_to(roff, 'CloseHandle') and
            len(calls_to(ro, 'EngFree')) == len(calls_to(roff, 'EngFree'))))
    for desc, inp, want_sleeps, want_close in (
            ('a copy made during a load (no loader thread, m_bLoaded never set): no wait', _sdm(0), 0, False),
            ('a loader thread that has ended without setting m_bLoaded (handle signalled): no wait, handle closed',
             _sdm(0, 0x1234), 0, True),
            ('a loader still running: waits up to 2000 x 15 ms (1.4b: 200), then the handle is closed',
             _sdm(0, 0x1234, 0x102), 2000, True)):
        ro, r = run2(pair, f, inp)
        cl = calls_to(r, 'CloseHandle')
        out.append(('~SdMusic, Enabled=1: %s (1.4b: %d sleeps)' % (desc, _sdm_sleeps(ro)), returned(r) and
                    _sdm_sleeps(r) == want_sleeps and bool(cl) == want_close and
                    (not cl or cl[0]['args'][:1] == [0x1234])))
    return out


def _sdl(same):
    """SdMusic::StartLoad: this obj(0) loaded; one state obj(1) (m_nTracks +0x44 = 1, m_pTracks +0x48 -> obj(2):
    256-byte names); the current track obj(3) (waveName +0x140): the same name (no load) or another one"""
    rg, args, ov, rets = _sdm(1, 0, 0, 1)
    ov[obj(0) + 0x60] = P(obj(3))
    ov[obj(0) + 0x1ac] = P(0)
    ov[obj(1) + 0x44] = P(1) + P(obj(2))
    ov[obj(2)] = b'Track1.ogg\0'
    ov[obj(3) + 0x140] = (b'Track1.ogg' if same else b'Track2.ogg') + b'\0'
    rets['imp:kernel32.dll!CreateThread'] = 0x1234
    return rg, args, ov, rets


def _sdl_on(pair, f):
    out = []
    ro, r = run2(pair, f, _sdl(False))
    out.append(('StartLoad, Enabled=1: the loader thread\'s handle is kept in the object for the destructor (1.4b: '
                'closed, %d CloseHandle)' % len(calls_to(ro, 'CloseHandle')), returned(r) and
                calls_to(r, 'CreateThread') and not calls_to(r, 'CloseHandle') and wint(r, obj(0) + 0x1c4) == 0x1234))
    rg, args, ov, rets = _sdl(False)
    ov[obj(0) + 0x1c4] = P(0x777)
    ro, r = run2(pair, f, (rg, args, ov, rets))
    cl = calls_to(r, 'CloseHandle')
    out.append(('StartLoad, Enabled=1: a previous loader handle is closed when the new one is kept', returned(r) and
                len(cl) == 1 and cl[0]['args'][:1] == [0x777] and wint(r, obj(0) + 0x1c4) == 0x1234))
    return out + _sdm_dtor(pair)


acase('SdMusic::StartLoad + ~SdMusic (A2-CPK-07)', 'sh3sound', 0x10004540, '?StartLoad@SdMusic@@QAEXXZ', 'void',
      'A2-CPK-07', lambda: [_sdl(True)], _sdl_on,
      'Enabled=1: the music object keeps its loader thread\'s handle and the destructor does not wait for a loader '
      'that does not exist or has ended', module=MOD,
      own_reads=[(obj(0) + 0x58, obj(0) + 0x5c), (obj(1) + 0x44, obj(1) + 0x48)])     # (KRN-45's state checks)


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::SetCrewConfig (GB-08)
G_CAMPAIGN = (0x005f603c, '?g_CampaignMode@@3HA')
G_CREWIDX = (0x00541c60, '?g_crewConfigIdx@@3HA')


def _scc(mode, n=2):
    return regs(ecx=obj(0)), [n] + [0] * 11, {}, {}, [G_CAMPAIGN + (P(mode & M),), G_CREWIDX + (P(7),)]


def _scc_on(pair, f):
    out = []
    for mode in (4, -1):
        ro, r = run2(pair, f, _scc(mode))
        out.append(('g_CampaignMode %d (outside 0..3; 1.4b: %s, %d calls with an uninitialised path): nothing loaded, '
                    'the index kept' % (mode, ro['outcome'], len(ro['calls'])), returned(r) and not r['calls'] and
                    not written(r, pair.new.by_name[G_CREWIDX[1]], 4)))
    return out


acase('CGameInfo::SetCrewConfig (GB-08)', 'sh3exe', 0x004f8af0, '?SetCrewConfig@CGameInfo@@QAEXH@Z', 'void', 'GB-08',
      lambda pair: (name_func(pair, 0x004ef450, '?LoadCrewConfig@CGameInfo@@QAEXXZ'),
                    [_scc(m, n) for m in range(4) for n in (0, 3)])[1], _scc_on,
      'Enabled=1: a campaign mode outside 0..3 loads no crew configuration', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageUZO::ResetAlpha (GB-17)
def _uzo_names(pair):
    name_func(pair, 0x004ae0c0, '?ResetAlpha@CPeriscopePage@@UAEXXZ')
    name_func(pair, 0x004b4110, '?GetSelectionB@CSubTargeting@@QAEPAXXZ')
    name_func(pair, 0x0050ed08, '?Sweep@FullHSweep@utl@@SAPAUsRuntimeInstance@@PAUsObject@@PAUsVirtual@@IH@Z')


def _uzo(sw, sel=True, data=True):
    """this obj(0) (m_wetness +0x128); g_pSubWeapon obj(1) or NULL; GetSelectionB answers obj(2) (vtable obj(4):
    GetData slot 16 = obj(5)) or 0; g_pGame obj(3) (m_sim +0xd8 -> obj(6), m_player +0x7f8)"""
    ov = {obj(0) + 0x128: P(0x1111), obj(2): P(obj(4)), obj(3) + 0xd8: P(obj(6)), obj(6) + 0x7f8: P(obj(7))}
    ov.update(fake_vtable(obj(4), 20))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'?GetSelectionB@CSubTargeting@@QAEPAXXZ': obj(2) if sel else 0, slot(obj(4), 16): obj(5) if data else 0},
            [SUBWEAPON + (P(obj(1) if sw else 0),), G_PGAME + (P(obj(3)),)])


# (codegen: Kernel.h's inline sVirtual ctor / dtor of a dllimport class; 1.4b calls Kernel's exported copies here, our
# build inlines them (vtable stores only): kept out of the trace)
SVIRT = {'imp:Kernel.dll!??0sVirtual@@QAE@XZ': b'\x8b\xc1\xc3', 'imp:Kernel.dll!??1sVirtual@@UAE@XZ': b'\xc3'}
acase('CPageUZO::ResetAlpha (GB-17)', 'sh3exe', 0x004755f0, '?ResetAlpha@CPageUZO@@UAEXXZ', 'void', 'GB-17',
      lambda pair: (_uzo_names(pair), _silent(SVIRT, True), [_uzo(1), _uzo(1, False), _uzo(1, True, False)])[2],
      lambda pair, f: (_silent(SVIRT, False), [])[1] + trig([('no sub weapon (g_pSubWeapon NULL; 1.4b calls GetSelectionB on NULL): no wetness, the page set up',
             _uzo(0), lambda r, o: returned(r) and wint(r, obj(0) + 0x128) == 0 and
             not calls_to(r, 'GetSelectionB') and calls_to(r, 'Sweep@FullHSweep'))])(pair, f),
      'Enabled=1: the UZO page opens without a weapons controller', module=MOD,
      own_reads=[(0x0051d540, 0x0051d548)])     # (1.4b's IAT slots of the sVirtual ctor / dtor: the finding above)


# --------------------------------------------------------------------------- sh3.exe: CGame::AttachModel (SH3A-14)
def _am(dummy, model):
    """this obj(0): m_sim +0xd8 -> obj(4), m_equipmentLib +0xb4 -> obj(5), child +0x30 -> obj(6) (vtable obj(7):
    HierarchySweep slot 16 = the model obj(8) or 0); slots obj(1): slot 1 (0x64 bytes) object +0x2c -> obj(2)
    (vtable obj(3): HierarchySweep = the dummy obj(13) or 0); the model's Clone (vtable obj(9) slot 5) = obj(10), its
    parent +0x2c -> obj(11) (vtable obj(12): RemoveChild slot 12); the dummy's AddChild (vtable obj(14) slot 11)"""
    ov = {obj(0) + 0xd8: P(obj(4)), obj(4) + 0xb4: P(obj(5)), obj(5) + 0x30: P(obj(6)), obj(6): P(obj(7)),
          obj(1) + 0x64 + 0x2c: P(obj(2)), obj(2): P(obj(3)), obj(8): P(obj(9)), obj(10): bytes(0x70),
          obj(10) + 0x2c: P(obj(11)), obj(11): P(obj(12)), obj(13): P(obj(14)), obj(15): b'Dummy01\0',
          obj(16): b'Binocular\0'}
    for k in (3, 7, 9, 12, 14):
        ov.update(fake_vtable(obj(k), 20))
    return (regs(ecx=obj(0)), [1, obj(1), obj(15), obj(16)] + [0] * 8, ov,
            {slot(obj(3), 16): obj(13) if dummy else 0, slot(obj(7), 16): obj(8) if model else 0,
             slot(obj(9), 5): obj(10)})


AM_POPS = {obj(3) + 0x800 + 16 * 16: 12, obj(7) + 0x800 + 16 * 16: 12, obj(12) + 0x800 + 16 * 12: 12,
           obj(14) + 0x800 + 16 * 11: 4}
# (codegen, as SVIRT: 1.4b calls Kernel's sStdNameFinder ctor / dtor, our build inlines them)
NAMEF = {'imp:Kernel.dll!??0sStdNameFinder@@QAE@PAD@Z': b'\x8b\xc1\xc2\x04\x00',
         'imp:Kernel.dll!??1sStdNameFinder@@UAE@XZ': b'\xc3'}
AM_OWN = []     # (own_reads: 1.4b's IAT slots of the finder ctor / dtor, ours of its vtable: found by name, the
                # slot moves when our imports change)


def _am_normal(pair):
    AM_OWN[:] = [(0x0051d5d8, 0x0051d5dc), (0x0051d5e0, 0x0051d5e4)] + [
        (a, a + 4) for a, n in pair.new.pe.iat.items() if n.lower() == 'kernel.dll!??_7sstdnamefinder@@6b@']
    _silent(NAMEF, True)
    return [_am(1, 1), _am(1, 0), _am(0, 0)]


acase('CGame::AttachModel (SH3A-14)', 'sh3exe', 0x00403490, '?AttachModel@CGame@@QAEXHPAUCDummySlot@@PAD1@Z', 'void',
      'SH3A-14', _am_normal,
      lambda pair, f: (_silent(NAMEF, False), [])[1] + trig([('a body model without the dummy (HierarchySweep finds no dummy): nothing cloned or attached',
             _am(0, 1), lambda r, o: returned(r) and not any(slot(obj(9), 5) in c['callee'] or
                                                           slot(obj(14), 11) in c['callee'] for c in r['calls']))])(pair, f),
      'Enabled=1: a missing dummy leaves the model unattached', module=MOD, pops=AM_POPS,
      own_reads=AM_OWN)


# --------------------------------------------------------------------------- sh3.exe: CNetLobbyModel::FormatRow (GB-02)
GETSTR = '?GetString@CMenuStrings@@UAEPADH@Z'


def _nlr(realism, gtype, err=0):
    """the session obj(1): m_infoError +0x183, m_name +0 ..., m_players +0x184, m_maxPlayers +0x188, m_gameType
    +0x194, m_realism +0x198, m_ping +0x1a0; the string obj(2); GetString a stub (obj(5))"""
    ov = {obj(1): b'Wolfpack\0', obj(1) + 0x183: bytes([err]) + P(3) + P(8), obj(1) + 0x194: P(gtype & M) +
          P(realism & M), obj(1) + 0x1a0: P(55)}
    return regs(ecx=obj(0)), [obj(1), obj(2)] + [0] * 10, ov, {GETSTR: obj(5)}


STR_ASSIGN = {'imp:MSVCP71.dll!??4?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV01@PBD@Z':
              b'\x8b\xc1\xc2\x04\x00'}     # (std::string = const char*: thiscall, its pops unknown to the emulator)


def _nlr_assign(on):
    import emucheck
    for k, v in STR_ASSIGN.items():
        if on:
            emucheck.INTRINSICS[k] = v
        else:
            emucheck.INTRINSICS.pop(k, None)


def _nlr_on(pair, f):
    _nlr_assign(True)
    out = []
    for r_, t_, want in ((4, 0, (0x8fe, 0xbf5)), (-1, 2, (0x8fe, 0xbf5)), (2, 7, (0x900, 0xbf5))):
        ro, r = run2(pair, f, _nlr(r_, t_))
        ids = sorted(c['args'][0] for c in calls_to(r, 'GetString'))
        oids = [hex(c['args'][0]) for c in calls_to(ro, 'GetString')]
        out.append(('a host announcing realism %d / game type %d (tables of 4 / 2): the first entry used (1.4b asks '
                    'for strings %s)' % (r_, t_, ', '.join(oids)), returned(r) and ids == sorted(want)))
    _nlr_assign(False)
    return out


acase('CNetLobbyModel::FormatRow (GB-02)', 'sh3exe', 0x00482220,
      '?FormatRow@CNetLobbyModel@@UAEXPAUCNetSessionInfo@@AAV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z',
      'void', 'GB-02', lambda pair: (name_func(pair, 0x004ca800, GETSTR), _nlr_assign(True),
                                     [_nlr(r_, t_) for r_ in range(4) for t_ in range(2)] + [_nlr(9, 9, 1)])[2],
      _nlr_on, 'Enabled=1: a session row from a host with unknown preset / type indices shows the first names',
      module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::Action (MIS-59)
def _cma_names(pair):
    name_func(pair, 0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z')
    name_func(pair, 0x004b8650, '?Selection_OnContactRemoved@@YAXPAUsUnitContact@@@Z')


def _cma(closest, expire=True):
    """this obj(0): m_pClosest[5] +0x70 (slot `closest` -> the contact obj(2), the others obj(9)), m_fTimer +0x84
    (0.5; dt 1); the contact list g_pContactList -> obj(2) (vtable obj(3): the deleting dtor slot 0; m_bRemoved +0x110,
    first sample time +0x34 = 0, m_lifetime +0x124: 10 (expired at now = 1000) or 5000); g_pSim obj(1)"""
    cl = [obj(2) if k == closest else obj(9) for k in range(5)]
    ov = {obj(0) + 0x70: b''.join(P(x) for x in cl) + P(f32_(0.5)), obj(2): P(obj(3)) + P(0), obj(2) + 0x34: P(0),
          obj(2) + 0x110: b'\0', obj(2) + 0x124: P(10 if expire else 5000)}
    ov.update(fake_vtable(obj(3), 4))
    return (regs(ecx=obj(0)), [f32_(1.0)] + [0] * 11, ov, {'?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z': 1000},
            [(0x00554694, '?g_pContactList@@3PAUsUnitContact@@A', P(obj(2))),
             (0x0055469c, '?g_pSelectedContact@@3PAUsUnitContact@@A', P(obj(12))),
             (0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(1)))])


acase('CContactsManager::Action (MIS-59)', 'sh3exe', 0x004b2920, '?Action@CContactsManager@@UAEXM@Z', 'void', 'MIS-59',
      lambda pair: (_cma_names(pair), [_cma(-1), _cma(-1, False), _cma(2, False)])[1],
      trig([('an expired contact that is the closest new contact of class %d: the slot cleared with it (1.4b keeps '
             'the deleted pointer)' % k, _cma(k), (lambda k: lambda r, o: returned(r) and
                                                   wint(r, obj(0) + 0x70 + 4 * k) == 0 and
                                                   no_obj_writes(r, obj(0) + 0x70, obj(0) + 0x70 + 4 * k) and
                                                   no_obj_writes(r, obj(0) + 0x74 + 4 * k, obj(0) + 0x84))(k))
            for k in (0, 4)]),
      'Enabled=1: deleting an expired contact also clears the closest-contact slots that held it', module=MOD,
      pops={obj(3) + 0x800: 4}, own_zero_reads=True,
      own_reads=[(obj(0) + 0x70, obj(0) + 0x84), (0x0051daac, 0x0051dab0)])     # (1.4b's 0.0f constant: our compare has none)


# --------------------------------------------------------------------------- sh3.exe: CTerrainPal::Update (UI-36)
def _tp_names(pair):
    name_func(pair, 0x00517824, '__ftol2')
    name_func(pair, 0x005066c0, '?SetViewSize@CTerrainMaps@@QAEXHH@Z')
    name_func(pair, 0x00506700, '?Update@CTerrainMaps@@QAEXHH@Z')


def _tp(pal=True, maps=True):
    """this obj(0): m_material +0 -> obj(1) (textures[0] +0x50 -> obj(2): width +0x28 = 2, height +0x2c = 2, pixels
    +0x3c -> obj(3)), m_maps +4 -> obj(4) (m_buffer +0x9c -> obj(5), 2 x 2 bytes; m_bufW +0xa0 = 2), m_palette +8 ->
    obj(6) (768 bytes)"""
    ov = {obj(0): P(obj(1)) + P(obj(4) if maps else 0) + P(obj(6) if pal else 0), obj(1) + 0x50: P(obj(2)),
          obj(2) + 0x28: P(2) + P(2), obj(2) + 0x3c: P(obj(3)), obj(3): bytes(16), obj(4) + 0x9c: P(obj(5)) + P(2),
          obj(5): bytes([0, 1, 2, 255]), obj(6): bytes(range(256)) * 3}
    return regs(ecx=obj(0)), [f32_(v) for v in (0.0, 0.0, 100.0, 100.0, 2.0, 2.0)] + [0] * 6, ov


acase('CTerrainPal::Update (UI-36)', 'sh3exe', 0x004aff00, '?Update@CTerrainPal@@QAEXMMMMMM@Z', 'void', 'UI-36',
      lambda pair: (_tp_names(pair), [_tp(), _tp(True, False)])[1],
      trig([('no palette (Terrain.act missing or short: m_palette NULL; 1.4b colours from address 0): the texture '
             'left as it was', _tp(False), lambda r, o: returned(r) and no_obj_writes(r, obj(3), obj(3) + 16) and
             not calls_to(r, 'Update@CTerrainMaps'))]),
      'Enabled=1: the map terrain is not coloured without a full palette', module=MOD,
      own_reads=[(obj(0) + 8, obj(0) + 12)])


# --------------------------------------------------------------------------- simdata: CUsedNamesMap::FillFromMissionWithOrdnance (MIS-09)
FOUR = '?FindOrdnanceUnitRoster@CUnitsRoster@@QAEPAVCClassRoster@@PAVCOrdnanceUnit@@@Z'


def _ffo_names(pair):
    name_func(pair, 0x1000ca70, '?FillFromMission@CUsedNamesMap@@QAEXPAVCMission@@@Z')
    name_func(pair, 0x10012880, FOUR)
    name_func(pair, 0x1000baa0, '??0sNameInfo@@QAE@PAD0PAVCClassRoster@@W4EUnitType@@PAX@Z')
    ins = [n for n in pair.new.by_name if n.startswith('?insert@?$_Tree@V?$_Tmap_traits@JPAUsNameInfo@@')]
    name_func(pair, 0x1000c950, ins[0])


def _ffo(found, n=1):
    """this obj(0) (m_pMap +0 -> obj(9)); the mission obj(1): m_ordnance +0x2820 -> obj(2) (n units obj(3)),
    size +0x2824; the unit's name +0x44, type +0x38; FindOrdnanceUnitRoster answers obj(4) (class name +8) or 0;
    EngAlloc answers obj(5); CSimData::ms_pstSimData -> obj(6)"""
    ov = {obj(0): P(obj(9)), obj(1) + 0x2820: P(obj(2)) + P(n), obj(2): P(obj(3)) * n, obj(3) + 0x38: P(2),
          obj(3) + 0x44: P(obj(7)), obj(4) + 8: P(obj(8)), obj(5): bytes(0x20)}
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {FOUR: obj(4) if found else 0,
                                                       'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(5)},
            [(0x100262c8, '?ms_pstSimData@CSimData@@2PAV1@A', P(obj(6)))])


acase('CUsedNamesMap::FillFromMissionWithOrdnance (MIS-09)', 'simdata', 0x1000ccf0,
      '?FillFromMissionWithOrdnance@CUsedNamesMap@@QAEXPAVCMission@@@Z', 'void', 'MIS-09',
      lambda pair: (_ffo_names(pair), [_ffo(1), _ffo(1, 0), _ffo(1, 3)])[1],
      trig([('an ordnance unit of a class the roster does not know (FindOrdnanceUnitRoster 0; 1.4b reads its class '
             'name through NULL): skipped, nothing added', _ffo(0, 2),
             lambda r, o: returned(r) and len(calls_to(r, 'FindOrdnanceUnitRoster')) == 2 and
             not calls_to(r, 'EngAlloc') and not calls_to(r, 'insert@'))]),
      'Enabled=1: ordnance of an unknown class adds no used name', module=MOD,
      follow=[(None, '?AddUnit@CUnitNamesMap@@QAEXPAD0PAVCClassRoster@@W4EUnitType@@PAX@Z')])


# --------------------------------------------------------------------------- sh3.exe: GetFileWriteTime (SH3B-06)
GFT = 'imp:kernel32.dll!GetFileTime'


def _gfwt(ok, outs=True):
    """out obj(1) (64 bytes of 'x'), date obj(2), time obj(3) (both 0x55555555); GetFileTime answers ok"""
    ov = {obj(1): b'x' * 64, obj(2): P(0x55555555), obj(3): P(0x55555555)}
    return (regs(), [0x1234, obj(1), obj(2) if outs else 0, obj(3) if outs else 0] + [0] * 8, ov, {GFT: ok})


acase('GetFileWriteTime (SH3B-06)', 'sh3exe', 0x004415e0, '?GetFileWriteTime@@YA_NPAXPADPAJ2@Z', 'bool', 'SH3B-06',
      lambda pair: (name_func(pair, 0x004ca800, GETSTR), [_gfwt(1), _gfwt(1, False)])[1],
      trig([('no file time (GetFileTime fails; 1.4b leaves the outputs as they were): false, the text empty, date and '
             'time 0', _gfwt(0), lambda r, o: returned(r) and (r['regs']['eax'] & 0xff) == 0 and
             r['writes'].get(obj(1)) == 0 and wint(r, obj(2)) == 0 and wint(r, obj(3)) == 0),
            ('no file time, no date / time outputs: only the text emptied', _gfwt(0, False),
             lambda r, o: returned(r) and r['writes'].get(obj(1)) == 0 and no_obj_writes(r, obj(2), obj(4)))]),
      'Enabled=1: a failed file-time query leaves defined outputs', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::FormatReloadTime (GA-05)
def _frt(slot, comp=1.0):
    """this obj(0) (m_slotText[18][0x32] +0x370, our m_rowX[2] +0x910); g_pGame obj(1) -> m_sim +0xd8 -> obj(2) ->
    m_gameInfo +0x83c -> obj(3) (m_compState[type] +0x30 + 4 type, type 5)"""
    ov = {obj(1) + 0xd8: P(obj(2)), obj(2) + 0x83c: P(obj(3)), obj(3) + 0x30 + 20: P(f32_(comp))}
    return (regs(ecx=obj(0)), [f32_(0.5), f32_(600.0), 5, slot] + [0] * 8, ov, {}, [G_PGAME + (P(obj(1)),)])


def _frt_on(pair, f):
    out = []
    for slot, row in ((18, 0x910), (19, 0x942)):
        ro, r = run2(pair, f, _frt(slot))
        sp = calls_to(r, 'sprintf')
        osp = calls_to(ro, 'sprintf')
        out.append(('slot %d (a fore external container: 1.4b prints into this+0x%x, past m_slotText): the text goes '
                    'to its own row this+0x%x' % (slot, osp[0]['args'][0] - obj(0) if osp else 0, row),
                    returned(r) and len(sp) == 1 and sp[0]['args'][0] == obj(0) + row))
    return out


acase('CPageTorpedo::FormatReloadTime (GA-05)', 'sh3exe', 0x0040d9e0, '?FormatReloadTime@CPageTorpedo@@QAEXMMHH@Z',
      'void', 'GA-05', lambda pair: (name_func(pair, 0x00517824, '__ftol2'), [_frt(s) for s in (0, 5, 17)])[1],
      _frt_on, 'Enabled=1: the reload times of slots 18 / 19 are printed into their own rows', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageNetGameSettings::UpdateMission (GA-12)
def _num(name, dir_=b'data/Multiplayer/'):
    """this obj(0): m_list +0x108 -> obj(1) (items +0x10c -> obj(2), selection +0x110 = 0; item 0 -> obj(3) = name),
    m_dir +0x2920; g_pGame obj(4)"""
    ov = {obj(0) + 0x108: P(obj(1)), obj(1) + 0x10c: P(obj(2)) + P(0), obj(2): P(obj(3)), obj(3): name + b'\0',
          obj(0) + 0x2920: dir_ + b'\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {GETSTR: obj(5)}, [G_PGAME + (P(obj(4)),)]


acase('CPageNetGameSettings::UpdateMission (GA-12)', 'sh3exe', 0x00487560, '?UpdateMission@CPageNetGameSettings@@QAEXXZ',
      'void', 'GA-12', lambda pair: (name_func(pair, 0x004ca800, GETSTR), [_num(b'Convoy'), _num(b'x' * 100)])[1],
      trig([('a mission folder name of 140 characters (path[260] would overflow; 1.4b sprintf writes past it): the '
             'mission is not loaded', _num(b'y' * 140), lambda r, o: returned(r) and not r['calls'])]),
      'Enabled=1: a mission whose path does not fit MAX_PATH is not loaded', module=MOD,
      own_reads=[(obj(3), obj(3) + 0x100), (obj(0) + 0x2920, obj(0) + 0x2a20)])


# --------------------------------------------------------------------------- sh3.exe: MenuItem::HitTest (UI-32)
def _absposcode(x, y):
    """GetAbsPos(float *x, float *y) (thiscall): stores x, y"""
    return (b'\x8b\x44\x24\x04\xc7\x00' + P(f32_(x)) + b'\x8b\x44\x24\x08\xc7\x00' + P(f32_(y)) + b'\xc2\x08\x00')


HT_POS = {slot(obj(1), 15): _absposcode(100.0, 200.0), slot(obj(3), 15): _absposcode(500.0, 50.0)}


def _ht(focus, x, y, ell=0):
    """this obj(0) (vtable obj(1), GetAbsPos at (100, 200); m_w +0x84 = 40, m_h +0x88 = 20); g_MenuFocus_p3 = this
    or obj(2) (vtable obj(3), at (500, 50)); the angle out obj(4)"""
    ov = {obj(0): P(obj(1)), obj(0) + 0x84: P(f32_(40.0)) + P(f32_(20.0)), obj(2): P(obj(3)), obj(4): P(0)}
    ov.update(fake_vtable(obj(1), 20))
    ov.update(fake_vtable(obj(3), 20))
    return (regs(ecx=obj(0)), [obj(4), f32_(x), f32_(y), f32_(2.0), ell] + [0] * 7, ov, {},
            [(0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A', P(obj(0) if focus else obj(2)))])


def _ht_on(pair, f):
    import emucheck
    for k in HT_POS:
        emucheck.SILENT.discard(k)
    try:
        ro, r = run2(pair, f, _ht(0, 130.0, 195.0))
    finally:
        _silent(HT_POS, False)
    return [('the focus is another item (at 500, 50), the point inside this item (at 100, 200): a hit, by this '
             "item's own position (1.4b: the focus's, %d)" % (ro['regs']['eax'] & 0xff),
             returned(r) and (r['regs']['eax'] & 0xff) == 1 and any(slot(obj(1), 15) in c['callee'] for c in r['calls'])
             and not any(slot(obj(3), 15) in c['callee'] for c in r['calls']))]


_ht_wrap, _HT_OWN = own_global_reads(['?g_MenuFocus_p3@@3PAVMenuItem@@A'], [(0x00565554, 0x00565558)])
acase('MenuItem::HitTest (UI-32)', 'sh3exe', 0x004cb8f0, '?HitTest@MenuItem@@UAE_NPAMMMM_N@Z', 'bool', 'UI-32',
      _ht_wrap(lambda: (_silent(HT_POS, True), [_ht(1, 130.0, 195.0), _ht(1, 300.0, 300.0), _ht(1, 119.0, 195.0, 1),
                                        _ht(1, 101.0, 199.0, 1), _ht(1, 120.0, 190.0)])[1]), _ht_on,
      "Enabled=1: an item's hit test uses its own position", module=MOD,
      own_reads=_HT_OWN)     # (g_MenuFocus_p3 on both sides: read by 1.4b, by ours only with the fixes off)


# --------------------------------------------------------------------------- simdata: CWaypointList::Load (MIS-12)
def _wpl(nextwp):
    """this obj(0) (m_nCurWaypoint +0x14); the ini obj(1) (vtable obj(2): GetPrivateProfileInt slot 10 answers
    NextWP, SectionExists slot 3 answers 0: no waypoint sections); the section name obj(3)"""
    ov = {obj(0): bytes(0x20), obj(1): P(obj(2)), obj(3): b'Unit 1\0'}
    ov.update(fake_vtable(obj(2), 16))
    return regs(ecx=obj(0)), [obj(1), obj(3)] + [0] * 10, ov, {slot(obj(2), 10): nextwp & M, slot(obj(2), 3): 0}


acase('CWaypointList::Load (MIS-12)', 'simdata', 0x10004360, '?Load@CWaypointList@@UAEXPAXPAD@Z', 'void', 'MIS-12',
      lambda: [_wpl(0), _wpl(3), _wpl(1)],
      trig([('NextWP=%d in the mission file (1.4b keeps it: m_waypoints[%d] read later): the unit starts at waypoint 0'
             % (v, v), _wpl(v), (lambda r, o: returned(r) and wint(r, obj(0) + 0x14) == 0)) for v in (-1, -5)]),
      'Enabled=1: a negative NextWP loads as waypoint 0', module=MOD,
      pops={obj(2) + 0x800 + 16 * 10: 12, obj(2) + 0x800 + 16 * 3: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageTDC::UpdateMode (A2-EXE-15, GA-15)
def _tdcm(sw=True, tdc=True, lock=True, auto=0, manual=0, locked=1):
    """this obj(0) (vtable obj(1): FindByID slot 21 = obj(5)); m_lockLight[3] +0x138 = obj(6..8), m_lock +0x15c =
    obj(9), m_modeItem[2] +0x164 = obj(10), obj(11), m_mode +0x16c = 0, m_auto +0x170; g_pSubWeapon obj(2) ->
    m_pTDC +0 = obj(3) (manual speed +0x34, locked +0xa4)"""
    ov = {obj(0): P(obj(1)), obj(0) + 0x138: P(obj(6)) + P(obj(7)) + P(obj(8)), obj(0) + 0x15c: P(obj(9) if lock else 0),
          obj(0) + 0x164: P(obj(10)) + P(obj(11)) + P(0) + P(auto), obj(2): P(obj(3) if tdc else 0),
          obj(3) + 0x34: bytes([manual]), obj(3) + 0xa4: bytes([locked])}
    for k in range(5, 12):
        ov[obj(k) + 0x8c] = P(7) * 30
    ov.update(fake_vtable(obj(1), 24))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {slot(obj(1), 21): obj(5)}, [SUBWEAPON + (P(obj(2) if sw else 0),)]


acase('CPageTDC::UpdateMode (A2-EXE-15, GA-15)', 'sh3exe', 0x00480140, '?UpdateMode@CPageTDC@@QAEXM@Z', 'void',
      ('A2-EXE-15', 'GA-15'), lambda: [_tdcm(), _tdcm(auto=1), _tdcm(manual=1), _tdcm(locked=0)],
      trig([('no weapons controller (g_pSubWeapon NULL; 1.4b reads its TDC through NULL): nothing changed',
             _tdcm(False), lambda r, o: returned(r) and no_obj_writes(r, obj(0), obj(12))),
            ('a weapons controller without a TDC: nothing changed', _tdcm(True, False),
             lambda r, o: returned(r) and no_obj_writes(r, obj(0), obj(12))),
            ('a layout without the lock check box (m_lock NULL): the lamps still follow the lock', _tdcm(lock=False),
             lambda r, o: returned(r) and wint(r, obj(6) + 0x100) == 0 and wint(r, obj(8) + 0x100) == 0)]),
      'Enabled=1: the TDC page does not read a missing TDC or lock box', module=MOD,
      pops={obj(1) + 0x800 + 16 * 21: 12})


# --------------------------------------------------------------------------- statemachine: ~CStateMachineClass (MIS-47)
def _smc_names(pair):
    name_func(pair, 0x10004800, '??3@YAXPAX@Z')
    name_func(pair, 0x10001830, '??1IStateMachineClass@SME@@UAE@XZ')
    name_func(pair, 0x1000d1f0, '??_7CStateMachineClass@SME@@6B@')


def _smc(handle, states=0):
    """this obj(0): m_states +0x10..+0x18 (obj(2): states obj(4 + i), vtable obj(3), DeleteMe slot 1), m_ppHandle +0x24
    -> the cell obj(1) (= this) or NULL"""
    ov = {obj(0): bytes(0x30), obj(0) + 0x10: P(obj(2) if states else 0) * 2 if not states else
          P(obj(2)) + P(obj(2) + 4 * states) + P(obj(2) + 4 * states), obj(0) + 0x24: P(obj(1) if handle else 0),
          obj(1): P(obj(0)), obj(2): b''.join(P(obj(4 + i)) for i in range(states))}
    for i in range(states):
        ov[obj(4 + i)] = P(obj(3))
    ov.update(fake_vtable(obj(3), 4))
    return regs(ecx=obj(0)), [0] * 12, ov


def _smc_on(pair, f):
    """(the destructor's SEH frame reads fs:[0], which the emulator maps at address 0: the trigger's NULL_FAULT
    would fault it on both sides, so it runs with the low page mapped; the check does not rely on a NULL read)"""
    import emucheck
    _smc_names(pair)
    nf, emucheck.NULL_FAULT = emucheck.NULL_FAULT, False
    try:
        ro, r = run2(pair, f, _smc(1, 2))
    finally:
        emucheck.NULL_FAULT = nf
    return [('a class deleted while instances hold its cell: the cell set to NULL and kept (1.4b frees it: the '
             'instances read freed memory)',
             returned(r) and wint(r, obj(1)) == 0 and
             len(calls_to(r, '??3@YAXPAX@Z')) == 1 and     # (the states vector's buffer only)
             sum(1 for c in r['calls'] if slot(obj(3), 1) in c['callee']) == 2)]


acase('CStateMachineClass::~CStateMachineClass (MIS-47)', 'statemachine', 0x10002520,
      '??1CStateMachineClass@SME@@UAE@XZ', 'void', 'MIS-47',
      lambda pair: (_smc_names(pair), [_smc(0), _smc(0, 2)])[1], _smc_on,
      'Enabled=1: a deleted state machine class leaves its instances a NULL class cell', module=MOD,
      own_reads=[(obj(0) + 0x24, obj(0) + 0x28)])


# --------------------------------------------------------------------------- sh3.exe: CLogbook::Save (MIS-35)
def _lbs(kinds):
    """this obj(0): m_pFirst +0xc -> entries obj(10 + i) (next +4); an entry of kind 0 (text: vtable obj(1), GetClassID
    slot 1 answers 0; its text / title pointers -> obj(3)) or another kind (vtable obj(2): 7)"""
    ov = {obj(0) + 0xc: P(obj(10) if kinds else 0), obj(3): b'Log\0'}
    for i, k in enumerate(kinds):
        ov[obj(10 + i)] = P(obj(1) if k == 0 else obj(2)) + P(obj(11 + i) if i + 1 < len(kinds) else 0) + P(obj(3)) * 16
    ov.update(fake_vtable(obj(1), 4))
    ov.update(fake_vtable(obj(2), 4))
    return regs(ecx=obj(0)), [obj(4)] + [0] * 11, ov, {slot(obj(1), 1): 0, slot(obj(2), 1): 7}


acase('CLogbook::Save (MIS-35)', 'sh3exe', 0x004b7ca0, '?Save@CLogbook@@UAEXPBD@Z', 'void', 'MIS-35',
      lambda: [_lbs([]), _lbs([0]), _lbs([0, 0, 0])],
      trig([('an entry of a kind the log book cannot save (GetClassID 7, among text entries): skipped without a '
             'message box (1.4b: a modal "Don\'t know how to save" box per entry, hidden behind the game)',
             _lbs([0, 7, 0]), lambda r, o: returned(r) and not calls_to(r, 'MessageBox') and
             len(calls_to(r, 'SaveFileAs')) == 1)]),
      'Enabled=1: no MessageBox for an unknown log entry', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageCaptainLog::SaveScrollOrigin (UI-09)
# MenuEditBox::SetMaxLength(n) as the store 1.4b makes (m_maxLen +0x108 = n), silent: the normal inputs then compare
# everything else; the trigger runs it as a stub and checks that our page asks the edit box itself
CL_SETMAX = {slot(obj(6), 35): b'\x8b\x44\x24\x04\x89\x81\x08\x01\x00\x00\xc2\x04\x00'}


def _cls():
    """this obj(0) (vtable obj(1): FindByID slot 21 answers obj(5) for every id); obj(5): vtable obj(6) (SetMaxLength
    slot 35), its text part +0x3c (vtable obj(7): SetText slot 3)"""
    ov = {obj(0): P(obj(1)), obj(5): P(obj(6)) + bytes(0x200), obj(5) + 0x3c: P(obj(7))}
    for k in (1, 6, 7):
        ov.update(fake_vtable(obj(k), 40))
    return regs(ecx=obj(0)), [0] * 12, ov, {slot(obj(1), 21): obj(5)}


def _cls_on(pair, f):
    _silent(CL_SETMAX, False)
    ro, r = run2(pair, f, _cls())
    sm = [c for c in r['calls'] if slot(obj(6), 35) in c['callee']]
    return [('the edit box\'s length is set through its SetMaxLength(0x3f6) (the text buffer grows with it; 1.4b '
             'stores m_maxLen = %d only)' % (wint(ro, obj(5) + 0x108) or 0), returned(r) and len(sm) == 1 and
             sm[0]['args'][:1] == [0x3f6] and not written(r, obj(5) + 0x108, 4))]


acase('CPageCaptainLog::SaveScrollOrigin (UI-09)', 'sh3exe', 0x00475ea0, '?SaveScrollOrigin@CPageCaptainLog@@UAEXXZ',
      'void', 'UI-09', lambda: (_silent(CL_SETMAX, True), [_cls()])[1], _cls_on,
      'Enabled=1: the captain\'s log edit box gets its length through SetMaxLength', module=MOD,
      pops={obj(1) + 0x800 + 16 * 21: 12, obj(7) + 0x800 + 16 * 3: 4, obj(6) + 0x800 + 16 * 35: 4},
      own_reads=[(obj(5), obj(5) + 4), (obj(6) + 0x8c, obj(6) + 0x90)])     # (the virtual call's vtable reads)


# --------------------------------------------------------------------------- sh3.exe: CPageComMain::LoadSave (SH3A-29)
RBF = {'imp:FileManager.dll!?ReadBinaryFile@@YAPADPADPAH@Z':
       b'\x8b\x44\x24\x08\xc7\x00' + P(0x23) + b'\xb8' + P(obj(3)) + b'\xc3'}     # (data/user.dat: obj(3), 0x23 bytes)


def _cml(rec):
    """this obj(0): m_acc.m_name +0x108 (0x10), m_password +0x118 (0x11), then 0x40 guard bytes; user.dat = rec"""
    return regs(ecx=obj(0)), [0] + [0] * 11, {obj(0) + 0x100: b'\x77' * 0x80, obj(3): rec}


def _cml_setup(on):
    import emucheck
    _silent(RBF, False)
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        emucheck.INTRINSICS.pop('imp:%s!strcpy' % dll, None)
    if on:
        emucheck.INTRINSICS.update(RBF)
        crt_real(('strcpy',))


def _cml_on(pair, f):
    out = []
    try:
        ro, r = run2(pair, f, _cml(b'K' + b'A' * 0x10 + b'K' + b'B' * 0x11))
        out.append(('a user.dat whose name and password fields have no terminator (35 bytes of text): the name stays '
                    'in m_name[0x10], the password in m_password[0x11] (1.4b copies on past them: %d bytes written)'
                    % len([a for a in ro['writes'] if obj(0) + 0x100 <= a < obj(0) + 0x180]),
                    returned(r) and r['writes'].get(obj(0) + 0x108 + 15) == 0 and
                    r['writes'].get(obj(0) + 0x118 + 16) == 0 and no_obj_writes(r, obj(0) + 0x129, obj(0) + 0x180)))
    finally:
        _cml_setup(False)
    return out


acase('CPageComMain::LoadSave (SH3A-29)', 'sh3exe', 0x00488740, '?LoadSave@CPageComMain@@QAEX_N@Z', 'void', 'SH3A-29',
      lambda: (_cml_setup(True), [_cml(b'K' + b'Kapitan\0' + b'\0' * 8 + b'K' + b'secret\0' + b'\0' * 10)])[1],
      _cml_on, 'Enabled=1: a remembered login read from user.dat cannot overrun the name / password fields',
      module=MOD, follow=[(0x004884a0, '?DecodeField@@YAXPAD0@Z')])


# --------------------------------------------------------------------------- sh3.exe: CPageFinal::FillResults (A2-EXE-04)
# (GetString as silent real code answering obj(9) = "Completed": our length check asks for the result text again)
PF_GETSTR = {'?GetString@CMenuStrings@@UAEPADH@Z': b'\xb8' + P(obj(9)) + b'\xc2\x04\x00'}


def _pfr(objs):
    """this obj(0): m_resultText[2] +0x4324 -> obj(1), obj(2) (text part +0x3c: vtable obj(3), SetText slot 3;
    m_text +0x48 = 1), m_results[2][0xc8] +0x4338; g_pGame obj(4) -> m_sim +0xd8 -> obj(5) -> m_mission +0x7e4 ->
    obj(6): objectives +0x27f0 -> obj(7), count +0x27f4; objs: (type, name or None) as obj(10 + i) (name +0x14 ->
    obj(20 + i), type +0x1c, state +0x20 = 1)"""
    ov = {obj(0) + 0x4324: P(obj(1)) + P(obj(2)), obj(0) + 0x4338: b'\x55' * 0x190, obj(4) + 0xd8: P(obj(5)),
          obj(5) + 0x7e4: P(obj(6)), obj(6) + 0x27f0: P(obj(7)) + P(len(objs)),
          obj(7): b''.join(P(obj(10 + i)) for i in range(len(objs))), obj(9): b'Completed\0'}
    for k in (1, 2):
        ov[obj(k) + 0x3c] = P(obj(3)) + bytes(8) + P(1)
    for i, (t, name) in enumerate(objs):
        ov[obj(10 + i) + 0x14] = P(obj(20 + i) if name else 0) + bytes(4) + P(t) + P(1)
        if name:
            ov[obj(20 + i)] = name + b'\0'
    ov.update(fake_vtable(obj(3), 8))
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(4)),)]


def _pfr_on(pair, f):
    out = []
    for t in (0, 1):
        ro, r = run2(pair, f, _pfr([(t, b'Sink a tanker'), (t, None)]))
        out.append(('a %s objective without a name (m_szName NULL; 1.4b: sprintf prints "(null)"): listed, the length '
                    'check does not read address 0 (1.4b: %s)' % (('failed', 'completed')[t], ro['outcome']),
                    returned(r) and len(calls_to(r, 'sprintf')) == 2))
    _silent(PF_GETSTR, False)
    return out


acase('CPageFinal::FillResults (A2-EXE-04)', 'sh3exe', 0x00455df0, '?FillResults@CPageFinal@@QAEXXZ', 'void',
      'A2-EXE-04', lambda: (_silent(PF_GETSTR, True), [_pfr([]), _pfr([(0, b'Sink a tanker'), (1, b'Survive'),
                                                                        (2, b'Patrol grid')])])[1], _pfr_on,
      'Enabled=1: an objective without a name does not fault the results page', module=MOD,
      pops={obj(3) + 0x830: 4}, own_reads=[(obj(20), obj(23)), (obj(9), obj(9) + 0x10), (obj(0) + 0x4338,
                                                                                      obj(0) + 0x44c8)])


# --------------------------------------------------------------------------- sh3.exe: CPageLoadInMission::ScanSaves (SH3B-49)
FD_STATE, FD_LIST = obj(30), obj(31)     # (the fake directory: next index, count; entries of 0x118 bytes)
# strstr(h, n), cdecl, real (1.4b's test; silent, as our build with the fixes on compares the suffix instead)
STRSTR = bytes.fromhex('5657' '8B74240C' '8B7C2410' '33C9' '8A040F' '84C0' '7410' '3A040E' '7503' '41' 'EBF1'
                       '803E00' '7408' '46' 'EBE3' '8BC6' '5F5E' 'C3' '33C0' '5F5E' 'C3')


def _fd_step(ok):
    """one directory entry into fd (the second argument): answers ok (or -1 past the end)"""
    body = (b'\x69\xf0\x18\x01\x00\x00\x81\xc6' + P(FD_LIST) + b'\xff\x05' + P(FD_STATE) + b'\x8b\x7c\x24\x10\xb9' +
            P(70) + b'\xf3\xa5' + (b'\x33\xc0' if ok == 0 else b'\x6a\x01\x58') + b'\x5f\x5e\xc3')
    return (b'\x56\x57\xa1' + P(FD_STATE) + b'\x3b\x05' + P(FD_STATE + 4) + b'\x73' + bytes([len(body)]) + body +
            b'\x83\xc8\xff\x5f\x5e\xc3')


def _fd_code():
    code = {'_findfirst': b'\xc7\x05' + P(FD_STATE) + P(0) + _fd_step(1), '_findnext': _fd_step(0), 'strstr': STRSTR}
    out = dict(('imp:%s!%s' % (d, n), v) for n, v in code.items() for d in ('msvcr71.dll', 'MSVCR71.dll'))
    out['?StabCleanSaveLeftovers@@YAXXZ'] = b'\xc3'     # (another fix's sweep of leftovers: out of the trace here)
    return out


FD_SILENT = ['?StabCleanSaveLeftovers@@YAXXZ', 'imp:msvcr71.dll!strstr', 'imp:MSVCR71.dll!strstr']


def _fd_on(on):
    import emucheck
    for k, v in _fd_code().items():
        if on:
            emucheck.INTRINSICS[k] = v
        else:
            emucheck.INTRINSICS.pop(k, None)
    for k in FD_SILENT:
        (emucheck.SILENT.add if on else emucheck.SILENT.discard)(k)


def _lsv(files):
    """this obj(0): m_listBox +0x11c -> obj(1) (vtable obj(2): AddItem slot 39), m_entries +0x120 (count) / +0x124
    (head); the directory: files = [(name, attrib)]; EngAlloc answers 0 (no entry object)"""
    ov = {obj(0) + 0x11c: P(obj(1)) + P(0) + P(0), obj(1): P(obj(2)), obj(3): b'dir\0', FD_STATE: P(0) + P(len(files)),
          FD_LIST: b''.join(P(a) + bytes(16) + n + bytes(260 - len(n)) for n, a in files) or b'\0'}
    ov.update(fake_vtable(obj(2), 40))
    return regs(ecx=obj(0)), [obj(3)] + [0] * 11, ov, {'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': 0}


def _lsv_names(pair):
    name_func(pair, 0x004713d0, '??0CSaveEntry@@QAE@PBD0PAPAUsAutoList@@@Z')
    name_func(pair, 0x004b7950, '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z')


def _lsv_on(pair, f):
    import emucheck
    out = []
    for k in FD_SILENT:
        emucheck.SILENT.discard(k)
    try:
        for desc, files, want in (
                ('"Patrol.sav.bak" next to "Patrol.sav" (1.4b lists both: strstr)', [(b'Patrol.sav', 0),
                                                                                      (b'Patrol.sav.bak', 0)], 1),
                ("a save name of 259 characters (name[0x100] would overflow in 1.4b's strcpy): not listed",
                 [(b'x' * 255 + b'.sav', 0), (b'Ok.sav', 0)], 1),
                ('".sav" alone (no name): not listed', [(b'.sav', 0)], 0)):
            ro, r = run2(pair, f, _lsv(files))
            add = [c for c in r['calls'] if slot(obj(2), 39) in c['callee']]
            oadd = [c for c in ro['calls'] if slot(obj(2), 39) in c['callee']]
            out.append(('%s: %d listed (1.4b: %d, %s)' % (desc, want, len(oadd), ro['outcome']),
                        returned(r) and len(add) == want))
    finally:
        _fd_on(False)
    return out


_lsv_wrap, _LSV_OWN = own_global_reads(['__imp__strstr'], [(FD_LIST, FD_LIST + 0x1000), (0x0051d6ec, 0x0051d6f0)])
acase('CPageLoadInMission::ScanSaves (SH3B-49)', 'sh3exe', 0x004714d0, '?ScanSaves@CPageLoadInMission@@QAEXPBD@Z',
      'void', 'SH3B-49', _lsv_wrap(lambda pair: (_lsv_names(pair), _fd_on(True),
                                       [_lsv([]), _lsv([(b'.', 0x10), (b'..', 0x10), (b'A.sav', 0), (b'Sub', 0x10),
                                                        (b'notes.txt', 0), (b'Long patrol 1941.sav', 0)])])[2]),
      _lsv_on, 'Enabled=1: only names ending in .sav that fit the 256-byte buffer are listed', module=MOD,
      pops={obj(2) + 0x800 + 16 * 39: 4}, own_reads=_LSV_OWN)     # (the strstr IAT slots)


# --------------------------------------------------------------------------- sh3.exe: CPageNetSession::SendSettings (GB-04)
SS_MSGR = 'imp:MessageNet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'
SS_SESS, SS_STATE, SS_PLAYER = obj(0x24), obj(0x26), obj(0x28)


def _sset(type_, player=True):
    """this obj(0) (m_netID +0x10c); GetRuntimeClass("Multiplayer.Master") -> obj(0x20)
    (vtable obj(0x21): CreateInstance slot 5 -> obj(0x22), vtable obj(0x23): Message slot 3 -> the session SS_SESS,
    vtable obj(0x25): GetState slot 15 -> SS_STATE, vtable obj(0x27): GetLocalPlayer slot 14 -> SS_PLAYER or 0
    (m_id +0x2c = 3); the messenger obj(0x2a) (vtable obj(0x2b): Post slot 1)"""
    ov = {obj(0x20): P(obj(0x21)), obj(0x22): P(obj(0x23)), SS_SESS: P(obj(0x25)), SS_STATE: P(obj(0x27)),
          SS_PLAYER + 0x20: bytes(12) + P(3), obj(0x2a): P(obj(0x2b)), obj(0) + 0x10c: b'\x01\x02\x03\0'}
    for v in (0x21, 0x23, 0x25, 0x27, 0x2b):
        ov.update(fake_vtable(obj(v), 34))
    r = {GRC: obj(0x20), slot(obj(0x21), 5): obj(0x22), slot(obj(0x23), 3): SS_SESS, slot(obj(0x25), 15): SS_STATE,
         slot(obj(0x27), 14): SS_PLAYER if player else 0, SS_MSGR: obj(0x2a),
         '?GetMultiplayerState@@YAPAUINetState@@XZ': SS_STATE}     # (our out-of-line GetNetState; 1.4b inlines it)
    return regs(ecx=obj(0)), [type_] + [0] * 11, ov, r


def _sset_names(pair):
    name_func(pair, 0x00525624, '??_7CGameSettingsMessage@@6BIBaseObject@MsgNet@@@')
    name_func(pair, 0x005255b8, '??_7CGameSettingsMessage@@6BIMessage@MsgNet@@@')


def _sset_id(r):
    """the m_value (+0x2c) of the posted message (Post gets its IMessage part, +4)"""
    post = [c for c in r['calls'] if slot(obj(0x2b), 1) in c['callee']]
    return post and wint(r, post[0]['args'][0] + 0x28)


def _sset_on(pair, f):
    out = []
    for t in (2, 3):
        ro, r = run2(pair, f, _sset(t, False))
        out.append(('settings message type %d without a local player (GetLocalPlayer NULL): not sent, nothing read through '
                    'NULL (1.4b: %s)' % (t, ro['outcome']), returned(r) and not calls_to(r, 'GetDefaultMessenger')))
    ro, r = run2(pair, f, _sset(3))
    out.append(('type 3 with a local player: sent with its id, the player marked ready, as 1.4b',
                returned(r) and len(calls_to(r, 'GetDefaultMessenger')) == 1 and r['writes'].get(SS_PLAYER + 0x22) == 1
                and _sset_id(r) == 3 and _sset_id(ro) == 3))
    return out


acase('CPageNetSession::SendSettings (GB-04)', 'sh3exe', 0x00482f10, '?SendSettings@CPageNetSession@@QAEXH@Z',
      'void', 'GB-04', lambda pair: (_sset_names(pair), [_sset(0), _sset(1), _sset(4)])[1], _sset_on,
      'Enabled=1: no local player: the ready / player settings message is not sent', module=MOD,
      pops={obj(0x21) + 0x800 + 16 * 5: 12, obj(0x23) + 0x800 + 16 * 3: 12, obj(0x2b) + 0x800 + 16: 12})


# --------------------------------------------------------------------------- sh3.exe: CRadioReports::FormatContactReport (MIS-67)
OWNC3 = (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A')


def _fcr(own, target, fmt=True):
    """this obj(0); fmt obj(1), out obj(2); g_pSubWeapon obj(3) -> m_pSonarStation +0x20 -> obj(4) ->
    m_pReportContact +0x1c = target; g_pOwnContact = own"""
    ov = {obj(1): b'%s %d\0', obj(2): bytes(0x40), obj(3) + 0x20: P(obj(4)), obj(4) + 0x1c: P(target),
          obj(6): bytes(0x200)}
    return (regs(ecx=obj(0)), [obj(1) if fmt else 0, obj(2), obj(5), obj(5) + 4, obj(5) + 8, 0, 0] + [0] * 5, ov, {},
            [SUBWEAPON + (P(obj(3)),), OWNC3 + (P(own),)])


# (our build loads g_pOwnContact ahead of the Enabled test, also with the fixes off: a codegen-only read)
_fcr_wrap, _FCR_OWN = own_global_reads([OWNC3[1]], [])
acase('CRadioReports::FormatContactReport (MIS-67)', 'sh3exe', 0x00491d00,
      '?FormatContactReport@CRadioReports@@QAEPADPAD0PAH11_N2@Z', 'int', 'MIS-67',
      _fcr_wrap(lambda: [_fcr(obj(7), 0, False), _fcr(obj(7), 0)]),
      trig([('a report on a target before the first targeting update (g_pOwnContact NULL): 0, no report (1.4b reads '
             'the own position through NULL)', lambda: _fcr(0, obj(6)),
             lambda r, o: returned(r) and r['regs']['eax'] == 0 and not r['writes'])]),
      'Enabled=1: no own contact yet: no contact report text', module=MOD, own_reads=_FCR_OWN)


# --------------------------------------------------------------------------- sh3.exe: CGameSettingsMessage::Serialize (GB-01)
def _gsm(name, writing=False):
    """this obj(0) (the IMessage part: m_To +6, type +0x24, value +0x28); the stream obj(1) (buffer obj(2), size,
    pos, writing +0x10, error +0x18): a type-2 record of player 3 with the boat name `name`, side 1, ready 1;
    GetMultiplayerState -> the state SS_STATE (vtable obj(0x27): FindPlayer slot 13 -> SS_PLAYER: m_boatName +0x10
    "Old", m_side +0x20, m_ready +0x22, then guard bytes)"""
    rec = b'\x00\x07\x01' + P(2)[::-1] + P(3)[::-1] + bytes([len(name)]) + name + b'\x01\x01'
    ov = {obj(0): bytes(6) + b'\x00\x07\x01\0' + bytes(0x1a) + P(2) + P(3),
          obj(1): P(0) + P(obj(2)) + P(0x200) + P(0) + bytes([writing]) + bytes(7) + b'\0',
          obj(2): rec + bytes(0x200 - len(rec)), SS_STATE: P(obj(0x27)),
          SS_PLAYER: bytes(0x10) + b'Old\0' + bytes(12) + b'\0\0\0\0' + b'\x99' * 0x40,
          obj(0x20): P(obj(0x21)), obj(0x22): P(obj(0x23)), SS_SESS: P(obj(0x25))}
    for v in (0x21, 0x23, 0x25, 0x27):
        ov.update(fake_vtable(obj(v), 34))
    r = {GRC: obj(0x20), slot(obj(0x21), 5): obj(0x22), slot(obj(0x23), 3): SS_SESS, slot(obj(0x25), 15): SS_STATE,
         slot(obj(0x27), 13): SS_PLAYER}
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, r


# the stream helpers run for real on both sides (1.4b and our build split them differently: 1.4b's Read/Write
# pairs, our Serialize* wrappers and the out-of-line GetNetState)
GSM_ORIG = (0x483890, 0x4838d0, 0x409510, 0x409550, 0x429230, 0x409430, 0x409660, 0x4096f0)
GSM_OURS = ('?Serialize@CNetStream@@QAE_NPAUSIDNet@MsgNet@@@Z', '?SerializeByte@CNetStream@@QAE_NPAX@Z',
            '?WriteInt@CNetStream@@QAE_NI@Z', '?ReadInt@CNetStream@@QAE_NPAX@Z', '?WriteString@CNetStream@@QAE_NPBD@Z',
            '?ReadString@CNetStream@@QAE_NPAD@Z', '?GetMultiplayerState@@YAPAUINetState@@XZ',
            '?WriteByte@CNetStream@@QAE_NE@Z', '?ReadByte@CNetStream@@QAE_NPAX@Z')


def _gsm_follow(pair):
    import emucheck
    for a in GSM_ORIG:
        emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((a, pair.orig.extent(a)))
    for n in GSM_OURS:
        a = pair.new.by_name[n]
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append((a, pair.new.extent(a)))


def _gsm_on(pair, f):
    _gsm_follow(pair)
    ro, r = run2(pair, f, _gsm(b'U-' + b'9' * 38))
    return [('a player record whose boat name has 40 characters (m_boatName[0x10]): cut to 15 + the terminator, side '
             'and ready read as sent (1.4b writes %d bytes past the field)'
             % len([a for a in ro['writes'] if SS_PLAYER + 0x20 <= a < SS_PLAYER + 0x60]),
             returned(r) and r['writes'].get(SS_PLAYER + 0x1f) == 0 and r['writes'].get(SS_PLAYER + 0x20) == 1
             and r['writes'].get(SS_PLAYER + 0x22) == 1 and no_obj_writes(r, SS_PLAYER + 0x23, SS_PLAYER + 0x60))]


acase('CGameSettingsMessage::Serialize (GB-01)', 'sh3exe', 0x004836d0,
      '?Serialize@CGameSettingsMessage@@UAEXPAUCMsgStream@MsgNet@@@Z', 'void', 'GB-01',
      lambda pair: (_gsm_follow(pair), [_gsm(b'U-47'), _gsm(b'U-47', True)])[1], _gsm_on,
      'Enabled=1: a received boat name is cut to the 16-byte field', module=MOD,
      pops={obj(0x21) + 0x800 + 16 * 5: 12, obj(0x23) + 0x800 + 16 * 3: 12, obj(0x27) + 0x800 + 16 * 13: 8})


# --------------------------------------------------------------------------- SimData: CAirGroup::Load (MIS-04)
FPBN = '?FindPlatformByName@CPlatformsLibrary@@QAEPAVCPlatform@@PAD@Z'


def _agl(found, cls=b'Arado196'):
    """this obj(0) (m_squadrons +4.., m_nSquadrons +0x3c, m_fMaxRadius +0x40); the ini f obj(1) (vtable obj(2):
    GetPrivateProfileInt slot 10 -> 2, GetPrivateProfileStringPtr slot 8 -> obj(1) + 0x100 = cls: ten squadrons);
    FindPlatformByName -> obj(1) + 0x200 (m_fMaxRadius +0x70 = 9000) or 0; EngAlloc -> obj(0) + 0x400 (one squadron
    object for all ten); StrDup -> obj(1) + 0x180; ms_pstSimData -> obj(1) + 0x400 (the pages of obj(0..2) only:
    the run maps no other object page here)"""
    ov = {obj(0): bytes(0x48), obj(0) + 0x400: bytes(0x40), obj(1): P(obj(2)), obj(1) + 0x100: cls + b'\0',
          obj(1) + 0x180: cls + b'\0', obj(1) + 0x270: struct.pack('<f', 9000.0), obj(1) + 0x400: bytes(0x80)}
    ov.update(fake_vtable(obj(2), 12))
    return (regs(ecx=obj(0)), [obj(1), obj(1) + 0x80] + [0] * 10, ov,
            {slot(obj(2), 10): 2, slot(obj(2), 8): obj(1) + 0x100, FPBN: obj(1) + 0x200 if found else 0,
             '?StrDup@@YAPADPBD@Z': obj(1) + 0x180, 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(0) + 0x400},
            [(0x100262c8, '?ms_pstSimData@CSimData@@2PAV1@A', P(obj(1) + 0x400))])


def _agl_alloc():
    """EngAlloc a plain stub (a bump allocator left in INTRINSICS by another case is taken out)"""
    import emucheck
    emucheck.INTRINSICS.pop('imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', None)
    emucheck.SILENT.discard('imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')


def _agl_on(pair, f):
    ro, r = run2(pair, f, _agl(False))
    return [('ten squadrons of an aircraft class not in the platforms library: loaded, the group radius stays 0 '
             '(1.4b: %s)' % ro['outcome'], returned(r) and wint(r, obj(0) + 0x3c) == 10 and
             r['writes'].get(obj(0) + 0x40, 0) == 0)]


acase('CAirGroup::Load (MIS-04)', 'simdata', 0x10005c60, '?Load@CAirGroup@@UAEXPAXPAD@Z', 'void', 'MIS-04',
      lambda pair: (name_func(pair, 0x1000e6e0, FPBN), name_func(pair, 0x10001720, '?StrDup@@YAPADPBD@Z'),
                    name_func(pair, 0x1001a844, '??_7CAirSquadron@@6B@'), _agl_alloc(), [_agl(True)])[4], _agl_on,
      'Enabled=1: an air group of an unknown aircraft class loads with radius 0', module=MOD,
      pops={obj(2) + 0x800 + 16 * 10: 12, obj(2) + 0x800 + 16 * 8: 12})


# --------------------------------------------------------------------------- sh3.exe: CPageSetPlayerName::ListCareers (SH3B-15)
# (the fake directory of SH3B-49: _findfirst / _findnext as stubs over FD_LIST; _chdir answers 0)
def _lcr(files):
    """this obj(0): m_list +0x120 -> obj(1) (vtable obj(2): AddItem slot 39), m_names[100][0x32] +0x128; GetUserPath
    -> obj(3); the directory files = [(name, attrib)]; g_PlayerName as the image has it (empty)"""
    ov = {obj(0) + 0x120: P(obj(1)), obj(1): P(obj(2)), obj(3): b'C:/SH3\0', FD_STATE: P(0) + P(len(files)),
          FD_LIST: b''.join(P(a) + bytes(16) + n + bytes(260 - len(n)) for n, a in files) or b'\0'}
    ov.update(fake_vtable(obj(2), 40))
    return (regs(ecx=obj(0)), [0] * 12, ov, {'imp:FileManager.dll!?GetUserPath@@YAPADXZ': obj(3),
                                             'imp:msvcr71.dll!_chdir': 0, 'imp:msvcr71.dll!_getcwd': obj(4)})


def _lcr_on(pair, f):
    out = []
    try:
        ro, r = run2(pair, f, _lcr([]))
        out.append(('an empty career folder (_findfirst fails): the working directory is changed back on this exit too '
                    '(%d chdir calls, 1.4b %d: it stays in data/Cfg/Careers)' % (len(calls_to(r, 'chdir')),
                                                                                len(calls_to(ro, 'chdir'))),
                    returned(r) and r['regs']['eax'] == 0 and len(calls_to(r, 'chdir')) == len(calls_to(ro, 'chdir')) + 1
                    and calls_to(r, 'chdir')[-1]['args'][0] == calls_to(r, 'getcwd')[0]['args'][0]))
    finally:
        _fd_on(False)
    return out


acase('CPageSetPlayerName::ListCareers (SH3B-15)', 'sh3exe', 0x004527f0, '?ListCareers@CPageSetPlayerName@@QAEHXZ',
      'int', 'SH3B-15', lambda: (_fd_on(True), [_lcr([(b'.', 0x10), (b'..', 0x10), (b'Kapitan', 0x10),
                                                       (b'notes.txt', 0)])])[1], _lcr_on,
      'Enabled=1: the working directory is restored when the career folder is empty', module=MOD,
      pops={obj(2) + 0x800 + 16 * 39: 4}, own_reads=[(FD_LIST, FD_LIST + 0x1000)])


# --------------------------------------------------------------------------- sh3.exe: CGame::SetupSlot (SH3A-13)
SS_FIND = 'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
SS_DRAW = '?DrawRank@CCrewFigure@@QAEXHH@Z'


def _sslot(grade, medals):
    """CGame::SetupSlot(0, slots obj(1), types obj(5), active 0: no light, the insignia first cleared by
    DrawRank(-1, -1)): slot 0's object +0x2c -> obj(2) (subObjects +0x20 -> obj(3)); FindByID -> the figure obj(4);
    types[0] = 0 -> g_crew[0] (0x5f6238): id +0x38 = 7, grade +0x48, qual[0] +0x6c = 1, medal
    indices +0x7c (9), voice +0xcc; DrawRank a stub"""
    rec = bytearray(0xe4)
    rec[0x38:0x3c] = P(7)
    rec[0x48:0x4c] = P(grade & 0xffffffff)
    rec[0x6c:0x70] = P(1)
    for j in range(9):
        rec[0x7c + 4 * j:0x80 + 4 * j] = P((medals[j] if j < len(medals) else -1) & 0xffffffff)
    rec[0xcc:0xd0] = P(3)
    ov = {obj(1) + 0x2c: P(obj(2)), obj(2) + 0x20: P(obj(3)), obj(4): bytes(0x40), obj(5): P(0)}
    return (regs(ecx=obj(0)), [0, obj(1), obj(5), 0] + [0] * 8, ov, {SS_FIND: obj(4)},
            [(0x005f6238, '?g_crew@@3PAUSCrewRec@@A', bytes(rec))])


def _sslot_draws(r):
    return [tuple(c['args'][:2]) for c in r['calls'] if SS_DRAW in c['callee']]


def _sslot_on(pair, f):
    out = []
    for desc, grade, medals, want in (
            ('a crew record with badge indices 9 and -2 (crew file values): those badges are skipped, the others '
             'drawn', 4, [0, 9, -2, 3], [(M, M), (8, 1), (10, 1), (0, 0), (3, 0)]),
            ('a crew record with grade 12 (a 9-entry table): drawn as grade 0', 12, [], [(M, M), (9, 0)])):
        ro, r = run2(pair, f, _sslot(grade, medals))
        out.append(('%s (1.4b draws %s, %s)' % (desc, _sslot_draws(ro), ro['outcome']),
                    returned(r) and _sslot_draws(r) == want))
    return out


acase('CGame::SetupSlot (SH3A-13)', 'sh3exe', 0x00403580, '?SetupSlot@CGame@@QAEXHPAUCDummySlot@@PAH_N@Z', 'void',
      'SH3A-13', lambda pair: (name_func(pair, 0x005004d0, SS_DRAW), [_sslot(0, [0, 3, 8]), _sslot(8, [1, 4, 5, 6]),
                                                                       _sslot(5, [])])[1], _sslot_on,
      'Enabled=1: crew-file grade / badge values outside 0..8 are not used as table indices', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::FillEquipLists (SH3B-35)
GSI = '?GetStartInfo@CPageUboat@@QAEXPAH000@Z'
# GetStartInfo(&campaign, &version, &year, &month) as a silent stub: 2, 1, 1941, 6
GSI_CODE = b''.join(b'\x8b\x44\x24' + bytes([4 + 4 * i]) + b'\xc7\x00' + P(v) for i, v in enumerate((2, 1, 1941, 6))) + \
    b'\xc2\x10\x00'
FUN = '?FindUboatName@CPageUboat@@QAEHH@Z'
GI_EQ = 0x2029b0     # CCareer::m_equip[0] (0x3708 bytes a group: m_nb +0, m_nameIdx +8, m_year +0x58, m_month +0xa8,
#                      m_nbSub +0xf8, m_sub[j][k] +0x148, m_vers[j][k] +0x468)


def _fel(groups):
    """this obj(0): m_list +0x62c -> obj(1) (vtable obj(2): Clear slot 41, AddItemID slot 38), m_equipOffers[8]
    +0xbac (count, head); g_pGame obj(3) -> m_sim +0xd8 -> obj(4) -> m_gameInfo +0x83c -> obj(0x40); groups =
    {g: m_nb} with the one item of each: 0x4f0, January 1940, sub 2 (this campaign), every version"""
    gi = obj(0x40)
    ov = {obj(0) + 0x62c: P(obj(1)), obj(1): P(obj(2)), obj(0) + 0xba0: bytes(0x60), obj(4) + 0x83c: P(gi),
          obj(3) + 0xd8: P(obj(4))}
    for g in range(8):
        b = gi + GI_EQ + g * 0x3708
        n = groups.get(g, 0)
        ov[b] = P(n)
        if n:
            ov.update({b + 8: P(0x4f0), b + 0x58: P(1940), b + 0xa8: P(1), b + 0xf8: P(1), b + 0x148: P(2),
                       b + 0x468: P(M)})
    ov.update(fake_vtable(obj(2), 44))
    return (regs(ecx=obj(0)), [0] * 12, ov, {FUN: 0, 'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': 0},
            [G_PGAME + (P(obj(3)),)])


def _fel_on_(on):
    import emucheck
    if on:
        emucheck.INTRINSICS[GSI] = GSI_CODE
        emucheck.SILENT.add(GSI)
    else:
        emucheck.INTRINSICS.pop(GSI, None)
        emucheck.SILENT.discard(GSI)


def _fel_names(pair):
    name_func(pair, 0x00457f90, GSI)
    name_func(pair, 0x0045a2a0, FUN)
    name_func(pair, 0x0052206c, '??_7CUboatEquip@@6B@')
    _fel_on_(True)


def _fel_on(pair, f):
    try:
        ro, r = run2(pair, f, _fel({7: 1}))
        return [('the career data past the 7 [EQUIP] groups read as an 8th group with an item for this boat: no '
                 'offer made from it (1.4b: m_equipOffers[7] count %s, %s)' % (wint(ro, obj(0) + 0xbe4), ro['outcome']),
                 returned(r) and not written(r, obj(0) + 0xbe4, 4) and not any(
                     obj(0x40) + GI_EQ + 7 * 0x3708 <= a[0] < obj(0x40) + GI_EQ + 8 * 0x3708 for a in r["reads"]))]
    finally:
        _fel_on_(False)


acase('CPageUboat::FillEquipLists (SH3B-35)', 'sh3exe', 0x0045d0a0, '?FillEquipLists@CPageUboat@@QAEXXZ', 'void',
      'SH3B-35', lambda pair: (_fel_names(pair), [_fel({}), _fel({0: 1, 3: 1})])[1], _fel_on,
      'Enabled=1: only the 7 equipment groups of the career are read', module=MOD,
      pops={obj(2) + 0x800 + 16 * 38: 4},
      own_reads=[(obj(0x40) + GI_EQ + 7 * 0x3708, obj(0x40) + GI_EQ + 7 * 0x3708 + 4)])     # (1.4b's 8th m_nb)


# --------------------------------------------------------------------------- MissionEngine: CMissionEngine::EvolveRandomGroup (MIS-01)
MBD = 'imp:SimData.dll!?MinutesBetweenDates@@YAJJJJJ@Z'


def _erg(interval, last):
    """this obj(0) (m_nDate +0x34 = 19410601, m_nTime +0x38 = 1200, previous date / time +0x3c / +0x40 = 19410601 / 1100);
    the group obj(1): spawned +0x48, no instances (+0x6c), SpawnInterval +0x7c, m_nLastSpawn +0xa4, entry
    19410601 / 1000 (+0xa8 / +0xac), exit 19451231 / 0 (+0xb0 / +0xb4); MinutesBetweenDates answers 120"""
    ov = {obj(0) + 0x34: P(19410601) + P(1200) + P(19410601) + P(1100),
          obj(1) + 0x48: b'\x01' + bytes(0x6b), obj(1) + 0x7c: P(interval), obj(1) + 0xa4: P(last) + P(19410601) +
          P(1000) + P(19451231) + P(0)}
    return regs(ecx=obj(0)), [obj(1), 0, 0] + [0] * 9, ov, {MBD: 120}


acase('CMissionEngine::EvolveRandomGroup (MIS-01)', 'missionengine', 0x10001a90,
      '?EvolveRandomGroup@CMissionEngine@@AAEXPAVCRandomUnitGroup@@N@Z', 'void', 'MIS-01',
      lambda pair: (name_func(pair, 0x10002338, MBD), [_erg(30, 4), _erg(60, 2), _erg(-7, -17)])[1],
      trig([('a random group with SpawnInterval=0: evolved as interval 1 (1.4b: a division by zero)',
             lambda: _erg(0, 120),
             lambda r, o: returned(r) and wint(r, obj(1) + 0x7c) == 1 and not calls_to(r, 'EngAlloc'))]),
      'Enabled=1: a random group with spawn interval 0 does not divide by zero', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::ScanEmblems (SH3B-34, A3-G1-44)
STRRCHR = bytes.fromhex('56' '8B742408' '8A54240C' '33C0' '8A0E' '3ACA' '7502' '8BC6' '84C9' '7403' '46' 'EBF1' '5E' 'C3')
PLAYER_EXP = (0x005f5fa8, '?g_playerExperience@@3MA')
SE_GI = obj(0x200)       # the career (m_firstRankRenown +0x1d9d10, m_secondRankRenown +0x1d9d14, the flotilla index
SE_FLOT = 0x340          # +0x1d9e3c -> m_flotIdx[] +0x1fe9dc; its emblem at flot * 0x7800 - 0x1836c98)
SE_EMBLEM = SE_GI + SE_FLOT * 0x7800 - 0x1836c98


def _se_on(on):
    import emucheck
    _fd_on(on)
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        k = 'imp:%s!strrchr' % dll
        if on:
            emucheck.INTRINSICS[k] = STRRCHR
        else:
            emucheck.INTRINSICS.pop(k, None)
    if on:
        crt_real(('strcpy', 'strlen'))
    else:
        for dll in ('msvcr71.dll', 'MSVCR71.dll'):
            for n in ('strcpy', 'strlen'):
                emucheck.INTRINSICS.pop('imp:%s!%s' % (dll, n), None)


def _sem(renown, emblem, files=()):
    """this obj(0) (m_coatingOffers[2] count / head as the page has them); g_pGame obj(1) -> +0xd8 obj(2) ->
    m_gameInfo +0x83c = SE_GI (thresholds 100 / 500); g_playerExperience = renown; the flotilla emblem path `emblem`;
    the emblem folder files (the fake directory); CUboatEquip's constructor a stub"""
    ov = {obj(2) + 0x83c: P(SE_GI), obj(1) + 0xd8: P(obj(2)), SE_GI + 0x1d9d10: struct.pack('<ff', 100.0, 500.0),
          SE_GI + 0x1d9e3c: P(0), SE_GI + 0x1fe9dc: P(SE_FLOT), SE_EMBLEM: emblem + b'\0', FD_STATE: P(0) + P(len(files)),
          FD_LIST: b''.join(P(0) + bytes(16) + n + bytes(260 - len(n)) for n in files) or b'\0'}
    return (regs(ecx=obj(0)), [0] * 12, ov, {'imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(3)},
            [G_PGAME + (P(obj(1)),), PLAYER_EXP + (struct.pack('<f', renown),)])


def _sem_names(pair):
    name_func(pair, 0x00456ff0, '??0CUboatEquip@@QAE@PBDHPAPAUsAutoList@@@Z')
    name_func(pair, 0x004b7950, '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z')
    _se_on(True)


def _sem_on(pair, f):
    import emucheck
    out = []
    for k in FD_SILENT:
        emucheck.SILENT.discard(k)
    try:
        # (our page keeps m_equipOffers[7] as its own list (SH3B-35): m_coatingOffers[2] is at +0xbfc, 1.4b's at
        # +0xbf4, so the runs that list emblems are compared here by their constructor calls)
        ro, r = run2(pair, f, _sem(200.0, b'data/emblems/Flot1.tga'))
        n, no = (len([c for c in x['calls'] if 'CUboatEquip' in ' '.join(c['callee'])]) for x in (r, ro))
        out.append(('renown between the two thresholds: the flotilla emblem only, as 1.4b (%d)' % no,
                    returned(r) and returned(ro) and n == no == 1 and not calls_to(r, '_findfirst')))
        ro, r = run2(pair, f, _sem(200.0, b'Flot1.tga'))
        out.append(('a flotilla emblem path without "/" (a mod\'s flotilla line): one emblem listed, no fault (1.4b: %s)'
                    % ro['outcome'], returned(r) and len([c for c in r['calls'] if 'CUboatEquip' in
                                                          ' '.join(c['callee'])]) == 1))
        ro, r = run2(pair, f, _sem(900.0, b'data/emblems/Flot1.tga', (b'A.tga', b'B.tgax', b'C.tga')))
        n, no = (len([c for c in x['calls'] if 'CUboatEquip' in ' '.join(c['callee'])]) for x in (r, ro))
        out.append(('the emblem folder with "B.tgax" (a 5-character extension matched through its 8.3 alias): '
                    'skipped, %d emblems (1.4b %d)' % (n, no), returned(r) and n == 3))
        out.append(('the emblem folder search handle is closed after the scan (A3-G1-44: 1.4b %d _findclose)'
                    % len(calls_to(ro, '_findclose')), returned(r) and len(calls_to(r, '_findclose')) == 1))
    finally:
        _se_on(False)
    return out


acase('CPageUboat::ScanEmblems (SH3B-34, A3-G1-44)', 'sh3exe', 0x0045a320, '?ScanEmblems@CPageUboat@@QAEXXZ', 'void',
      ('SH3B-34', 'A3-G1-44'), lambda pair: (_sem_names(pair), [_sem(50.0, b'data/emblems/Flot1.tga')])[1], _sem_on,
      'Enabled=1: odd emblem names are skipped or cut, the search handle closed', module=MOD,
      own_reads=[(FD_LIST, FD_LIST + 0x1000)])


# --------------------------------------------------------------------------- sh3.exe: CPageAwards::ShowAwards (SH3A-28)
GCC = '?GetCurrentCareer@CGameInfo@@QAEHXZ'


def _saw(medals):
    """this obj(0): m_medals[6] +0x110 -> obj(1..6) (m_state +0x8c); in front of them +0xf8..+0x10c -> obj(7..12);
    g_pGame obj(13) -> +0xd8 obj(14) -> m_gameInfo +0x83c obj(15) (m_curPatrol +0x1d9b00 = 0: the medals as held);
    g_PlayerMedals = medals (1..5 only: 6+ would set a label)"""
    ov = {obj(0) + 0xf8: b''.join(P(obj(k)) for k in range(7, 13)) + b''.join(P(obj(k)) for k in range(1, 7)),
          obj(13) + 0xd8: P(obj(14)), obj(14) + 0x83c: P(obj(15)), obj(15) + 0x1d9b00: P(0)}
    for k in range(1, 13):
        ov[obj(k) + 0x8c] = P(7)
    med = [(medals[i] if i < len(medals) else -1) & 0xffffffff for i in range(10)]
    return (regs(ecx=obj(0)), [0] * 12, ov, {GCC: 0},
            [G_PGAME + (P(obj(13)),), (0x005f6014, '?g_PlayerMedals@@3PAHA', b''.join(P(v) for v in med))])


acase('CPageAwards::ShowAwards (SH3A-28)', 'sh3exe', 0x00464a60, '?ShowAwards@CPageAwards@@QAEXXZ', 'void', 'SH3A-28',
      lambda pair: (name_func(pair, 0x004e06d0, GCC), [_saw([]), _saw([1, 3, 5]), _saw([2, -1, 4])])[1],
      trig([('Careers.cfg medal values 0 and -3 (nothing indexes in front of m_medals): only medal 2 shown',
             lambda: _saw([0, 2, -3]),
             lambda r, o: returned(r) and wint(r, obj(2) + 0x8c) == 1 and
             not any(written(r, obj(k) + 0x8c, 4) for k in range(7, 13)))]),
      'Enabled=1: a medal value <= 0 does not write in front of the medal pictures', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageCareerMenu::ResetAlpha (A3-G1-06)
# sprintf as SPRINTF_PLAIN and GetString answering obj(9), both silent for the normal inputs (the fix prints the
# three date texts once more, the same texts when the shown date is the career date)
CM_GS_CODE = b'\xb8' + P(obj(9)) + b'\xc2\x04\x00'
CM_DAYS = ((0x005f5fbc, '?g_startDay@@3HA'), (0x005f5fb8, '?g_startMonth@@3HA'), (0x005f5fb4, '?g_startYear@@3HA'))


def _crm_silent(on):
    import emucheck
    for k, v in ((SPRINTF, SPRINTF_PLAIN), (GETSTR, CM_GS_CODE)):
        if on:
            emucheck.INTRINSICS[k] = v
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _crm(shown, start=(15, 6, 1941)):
    """this obj(0): m_day / m_month / m_year +0x4d0 = shown, texts: day +0x330, year +0x394, month +0x3f8, weekday
    +0x45c, summary +0x130; +0x108 / +0x110 -> obj(6) (vtable obj(7)); g_pGame obj(1): m_children +0x50 -> obj(2)
    (FindByID -> obj(3): +0x108 -> obj(4)), m_sim +0xd8 -> obj(5) -> m_gameInfo +0x83c -> obj(8); the career date
    `start`; GetDayOfWeek answers 3"""
    ov = {obj(0) + 0x108: P(obj(6)) + P(0) + P(obj(6)), obj(0) + 0x130: bytes(0x3a0),
          obj(0) + 0x4d0: b''.join(P(v) for v in shown), obj(6): P(obj(7)), obj(1) + 0x50: P(obj(2)),
          obj(1) + 0xd8: P(obj(5)), obj(3) + 0x108: P(obj(4)), obj(5) + 0x83c: P(obj(8)), obj(9): b'Juni\0'}
    ov.update(fake_vtable(obj(7), 16))
    return (regs(ecx=obj(0)), [0] * 12, ov,
            {'imp:Kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(3),
             'imp:SimData.dll!?GetDayOfWeek@@YAHHHH@Z': 3},
            [G_PGAME + (P(obj(1)),)] + [a + (P(v),) for a, v in zip(CM_DAYS, start)])


def _crm_names(pair):
    name_func(pair, 0x004d4b50, '?ResetAlpha@MenuPage@@UAEXXZ')
    name_func(pair, 0x004ca800, GETSTR)
    name_func(pair, 0x004d672a, 'imp:SimData.dll!?GetDayOfWeek@@YAHHHH@Z')
    _crm_silent(True)


# (the trigger's sprintf stores its first argument as a dword at the destination: the texts' last values readable)
SPRINTF_ARG = bytes.fromhex('8B442404' '8B4C240C' '8908' 'C3')


def _crm_on(pair, f):
    import emucheck
    emucheck.INTRINSICS[SPRINTF] = SPRINTF_ARG
    try:
        ro, r = run2(pair, f, _crm((1, 9, 1939)))
        return [('the shown date 1 Sep 1939 against the career date 15 Jun 1941: the day text ends with the day, the '
                 'month text with the month name, the year text with the year (1.4b: day text %s, year text %s)'
                 % (wint(ro, obj(0) + 0x330), wint(ro, obj(0) + 0x394)),
                 returned(r) and wint(r, obj(0) + 0x330) == 1 and wint(r, obj(0) + 0x394) == 1939 and
                 wint(r, obj(0) + 0x3f8) == obj(9))]
    finally:
        _crm_silent(False)


acase('CPageCareerMenu::ResetAlpha (A3-G1-06)', 'sh3exe', 0x004516c0, '?ResetAlpha@CPageCareerMenu@@UAEXXZ', 'void',
      'A3-G1-06', lambda pair: (_crm_names(pair), [_crm((15, 6, 1941)), _crm((3, 1, 1940), (3, 1, 1940))])[1], _crm_on,
      'Enabled=1: the day, month and year texts show the shown date', module=MOD,
      pops={obj(7) + 0x800 + 16 * 13: 0})


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::ReInitPatrolsFile (A3-G2-19)
RPF_NAMES = ((0x004dfdf0, '?CheckIndex@CGameInfo@@QAEXHHPBD@Z'), (0x004dfe60, '?ResetPatrol@CGameInfo@@QAEXHH@Z'),
             (0x004e7090, '?ReadPatrolsFile@CGameInfo@@QAEXH_N@Z'), (0x004eece0, '?ResetCareerRecord@CGameInfo@@QAEXHH@Z'))


def _rpf(player, exists):
    """this obj(0) (m_curPatrol +0x1d9b00 = 4, m_nPatrols +0x1d9b04 = 30, m_curCareer +0x1d9ce8 = 2); player obj(1) "Kapitan" or NULL;
    g_patrolsIni.FileExist answers exists, its GetPrivateProfileInt 2 (< m_nPatrols: no growth); GetUserPath obj(2)"""
    gi = obj(0)
    ov = {gi + 0x1d9b00: P(4) + P(30), gi + 0x1d9ce8: P(2), obj(1): b'Kapitan\0', obj(2): b'C:/SH3\0'}
    return (regs(ecx=gi), [obj(1) if player else 0] + [0] * 11, ov,
            {'imp:FileManager.dll!?FileExist@CIniFile@@QAE_NPBD@Z': exists,
             'imp:FileManager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': 2,
             'imp:FileManager.dll!?GetUserPath@@YAPADXZ': obj(2)})


def _rpf_resets(r):
    return [c['args'][:2] for c in r['calls'] if '?ResetPatrol@CGameInfo@@QAEXHH@Z' in c['callee']]


acase('CGameInfo::ReInitPatrolsFile (A3-G2-19)', 'sh3exe', 0x004f05c0, '?ReInitPatrolsFile@CGameInfo@@QAEXPBD@Z',
      'void', 'A3-G2-19', lambda pair: ([name_func(pair, a, n) for a, n in RPF_NAMES], [_rpf(1, 1), _rpf(0, 1),
                                                                                     _rpf(0, 0)])[1],
      trig([('the career-list scan of a named profile without Patrols.cfg: its patrol record 0 is reset as well as the '
             'career record (1.4b keeps what the slot held)', lambda: _rpf(1, 0),
             lambda r, o: returned(r) and _rpf_resets(r) == [[2, 0]] and not _rpf_resets(o))]),
      'Enabled=1: a named profile without Patrols.cfg gets a clean patrol record 0', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::GetUnitTexture (MIS-13)
def _gut(cargo_ext, kind=100):
    """unit obj(1) (m_eType +0x4c = kind, m_nCargoExt +0x64), key obj(2) "K", index out obj(3); g_pSim obj(4) ->
    m_simData +0x7e8 -> obj(5): m_cargo entries +0x34 -> obj(6) (2 entries obj(7), obj(8): link name +8 -> obj(9),
    cargo type +0x18), count +0x38"""
    ov = {obj(1) + 0x4c: P(kind), obj(1) + 0x64: P(cargo_ext & 0xffffffff), obj(2): b'K\0', obj(3): P(0x55),
          obj(4) + 0x7e8: P(obj(5)), obj(5) + 0x34: P(obj(6)) + P(2), obj(6) - 0x20: b'\x77' * 0x20,
          obj(6): P(obj(7)) + P(obj(8)), obj(7) + 8: P(obj(9)), obj(7) + 0x18: P(3), obj(8) + 8: P(obj(9)),
          obj(8) + 0x18: P(4)}
    return (regs(ecx=obj(0)), [obj(1), obj(2), obj(3)] + [0] * 9, ov, {},
            [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(4)))])


acase('CMisUnitsConfig::GetUnitTexture (MIS-13)', 'sh3exe', 0x004b9260,
      '?GetUnitTexture@CMisUnitsConfig@@QAEPADPAVCUnit@@PADPAH@Z', 'int', 'MIS-13',
      lambda: [_gut(0), _gut(1), _gut(2), _gut(0, 5)],
      trig([('a submarine with CargoExt -1 (no flotilla emblem): no emblem, index 0 (1.4b reads the entry in front of '
             'the table)', lambda: _gut(-1),
             lambda r, o: returned(r) and r['regs']['eax'] == 0 and wint(r, obj(3)) == 0)]),
      'Enabled=1: a negative flotilla emblem index gives no emblem', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageTransfer::FillFlotillas (A2-EXE-07, SH3B-21)
AMD = 'imp:SimData.dll!?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z'
AMD_CODE = (b'\x8b\x44\x24\x10\xc7\x00' + P(19410601) + b'\x8b\x44\x24\x14\xc7\x00' + P(1200) + b'\xc3')
TR_GI = obj(0x200)


def _ffl_silent(on):
    import emucheck
    for k, v in ((AMD, AMD_CODE), (GETSTR, CM_GS_CODE)):
        if on:
            emucheck.INTRINSICS[k] = v
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _ffl(end_year, idx=0):
    """this obj(0): m_ids[8] +0x108, m_icons / m_marks [8] +0x128 / +0x148, m_status [8] +0x72c (all -> obj(10));
    g_pGame obj(1) -> +0xd8 obj(2) -> m_gameInfo +0x83c -> TR_GI: m_flotillaIdx +0x1d9e3c = idx, m_flotList +0x1fe9dc
    (0x387, then -1), one flotilla (+0x236350): id 0x387 +0x236358, from September 1939 (+0x2377f4 / +0x237828) to May
    of end_year (one base: +0x237878, +0x2378f4 / +0x23791c); the date (AddMinutesToDateAndTime) 1 June 1941"""
    g = TR_GI
    ov = {obj(0) + 0x100: bytes(0x700), obj(0) + 0x128: P(obj(10)) * 16, obj(0) + 0x72c: P(obj(10)) * 8,
          obj(10): bytes(0x100), obj(1) + 0xd8: P(obj(2)), obj(2) + 0x83c: P(g), g + 0x1d9e3c: P(idx & 0xffffffff),
          g + 0x1fe9dc: P(0x387) + P(M) * 9, g + 0x236350: P(1) + P(0) + P(0x387), g + 0x2377f4: P(1939),
          g + 0x237828: P(9), g + 0x237878: P(1), g + 0x2378f4: P(end_year), g + 0x23791c: P(5), obj(9): b'1. Flottille\0'}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(1)),)]


def _ffl_on(pair, f):
    try:
        ro, r = run2(pair, f, _ffl(1940))
        return [('the only flotilla no longer active at the date (ended May 1940): the career keeps its current '
                 'flotilla 0x387 (1.4b: %s, exit(0))' % ro['outcome'],
                 returned(r) and wint(r, obj(0) + 0x108) == 0x387 and not calls_to(r, 'exit'))]
    finally:
        _ffl_silent(False)


acase('CPageTransfer::FillFlotillas (A2-EXE-07, SH3B-21)', 'sh3exe', 0x00466080, '?FillFlotillas@CPageTransfer@@QAEXXZ',
      'void', ('A2-EXE-07', 'SH3B-21'), lambda pair: (name_func(pair, 0x004d6700, AMD), name_func(pair, 0x004ca800, GETSTR),
                                                      _ffl_silent(True), [_ffl(1945), _ffl(1945, -1)])[3], _ffl_on,
      'Enabled=1: no active flotilla at the date keeps the current one instead of quitting', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageMuseum::ShowUnit (SH3B-17)
FPN = 'imp:SimData.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PADW4EUnitType@@@Z'
FPU = 'imp:SimData.dll!?FindPlatform@CPlatformsLibrary@@QAEPAVCPlatform@@PAVCUnit@@@Z'


def _msu(plat_type, units=(), found=True):
    """this obj(0): m_yearList +0x11c -> obj(4) (items +0x10c -> obj(11): "1941"), m_sides +0x128 -> obj(1) (side 0
    = obj(2): roster 0 +0x14 -> obj(12) = [obj(3)], size +0x18 = 1), m_curSide +0x12c, m_category +0x134, m_unit +0x138;
    the class obj(3) (name +8 -> obj(13), type +0xc = 2); FindPlatform -> obj(9) (m_eType +0xc = plat_type) or 0;
    g_pGame obj(5) -> m_sim +0xd8 -> obj(6): m_mission +0x7e4 -> obj(8) (units +0x27b0 / +0x27b4: units = [(type,
    commander)] as obj(20 + i)), m_simData +0x7e8 -> obj(7), m_units +0x7ec -> obj(10)"""
    ov = {obj(0) + 0x11c: P(obj(4)), obj(0) + 0x128: P(obj(1)) + P(0) + bytes(4) + P(0) + P(0), obj(1): P(obj(2)),
          obj(2) + 0x14: P(obj(12)) + P(1), obj(12): P(obj(3)), obj(3) + 8: P(obj(13)) + P(2), obj(13): b'Typ VIIC\0',
          obj(4) + 0x10c: P(obj(11)) + P(0), obj(11): P(obj(14)), obj(14): b'1941\0', obj(5) + 0xd8: P(obj(6)),
          obj(6) + 0x7e4: P(obj(8)) + P(obj(7)) + P(obj(10)), obj(8) + 0x27b0: P(obj(15)) + P(len(units)),
          obj(15): b''.join(P(obj(20 + i)) for i in range(len(units))) or b'\0', obj(9): bytes(0xc) + P(plat_type)}
    for i, (t, cmd) in enumerate(units):
        ov[obj(20 + i) + 0x4c] = P(t)
        ov[obj(20 + i) + 0x60] = P(cmd)
    return (regs(ecx=obj(0)), [0] * 12, ov, {FPN: obj(9) if found else 0, FPU: 0, 'imp:msvcr71.dll!atoi': 1941},
            [G_PGAME + (P(obj(5)),)])


acase('CPageMuseum::ShowUnit (SH3B-17)', 'sh3exe', 0x00467b40, '?ShowUnit@CPageMuseum@@QAEXXZ', 'void', 'SH3B-17',
      lambda: [_msu(400), _msu(999, [(2, 1)])],
      trig([('a class the platforms library does not have (FindPlatform NULL): nothing shown (1.4b reads its type '
             'through NULL)', lambda: _msu(2, found=False),
             lambda r, o: returned(r) and not calls_to(r, 'AddUnit') and not calls_to(r, '??0CUnit')),
            ('a ship class with no sea / air template unit in Museum.mis: nothing shown (1.4b copies a NULL unit)',
             lambda: _msu(2, [(300, 0)]), lambda r, o: returned(r) and not calls_to(r, 'AddUnit') and not calls_to(r, '??0CUnit')),
            ('a land class with no land template unit: nothing shown', lambda: _msu(301, [(2, 0)]),
             lambda r, o: returned(r) and not calls_to(r, 'AddUnit') and not calls_to(r, '??0CUnit'))]),
      'Enabled=1: a missing platform or template unit shows nothing', module=MOD,
      own_reads=[(obj(2) + 0x18, obj(2) + 0x1c)])     # (SH3B-16's roster size test, ours only)


# --------------------------------------------------------------------------- sh3.exe: MenuSlider::Action (UI-16)
MSA_NAMES = ((0x004ca350, '?AcceptsInput@CMenuInput@@QAE_NPAVMenuItem@@@Z'),
             (0x004ca400, '?SetModal@CMenuInput@@QAEXPAVMenuItem@@@Z'),
             (0x004ca420, '?RestoreModal@CMenuInput@@QAEXXZ'), (0x004ca440, '?ClearPressed@CMenuInput@@QAEXH@Z'),
             (0x004ca290, '?IsMouseOver@CMenuInput@@QAE_NPAVMenuItem@@@Z'))


def _msa(keys, vertical=1):
    """a focused slider this obj(0) (vtable obj(1); m_state +0x8c = 1, m_focusable +0xd8, m_value +0x100 = 5, m_max
    +0x104 = 10, m_vertical +0x108, m_barMats +0x118 -> obj(3) (none), m_parent +0x54 -> obj(2) (vtable obj(4)),
    ID +0xc = 0x77); g_MenuInput.m_pressed[] (+0) with keys down; AcceptsInput answers 0 (no mouse input)"""
    pressed = bytearray(0x40)
    for k in keys:
        pressed[k] = 1
    ov = {obj(0): P(obj(1)) + bytes(8) + P(0x77), obj(0) + 0x54: P(obj(2)), obj(0) + 0x8c: P(1),
          obj(0) + 0xd8: P(1), obj(0) + 0x100: P(5) + P(10) + bytes([vertical]), obj(0) + 0x118: P(obj(3)),
          obj(3): bytes(0x20), obj(2): P(obj(4))}
    for v in (1, 4):
        ov.update(fake_vtable(obj(v), 20))
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {MSA_NAMES[0][1]: 0},
            [(0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A', P(obj(0))),
             (0x00565560, '?g_MenuInput@@3VCMenuInput@@A', bytes(pressed))])


def _msa_cleared(r):
    return [c['args'][0] for c in r['calls'] if MSA_NAMES[3][1] in c['callee']]


_msa_wrap, _MSA_OWN = own_global_reads(['?g_MenuFocus_p3@@3PAVMenuItem@@A'], [(0x00565554, 0x00565558)])
acase('MenuSlider::Action (UI-16)', 'sh3exe', 0x004d10f0, '?Action@MenuSlider@@UAEXM@Z', 'void', 'UI-16',
      _msa_wrap(lambda pair: ([name_func(pair, a, n) for a, n in MSA_NAMES],
                              [_msa([]), _msa([0x26]), _msa([0x25], 0), _msa([0x27], 0)])[1]),
      trig([('Down pressed on a focused vertical slider: the value goes down and the Down key is cleared (1.4b clears '
             'Up and leaves Down set: the next frame steps again)', lambda: _msa([0x28]),
             lambda r, o: returned(r) and _msa_cleared(r) == [0x28] and _msa_cleared(o) == [0x26]
             and wint(r, obj(0) + 0x100) == 4)]),
      'Enabled=1: a vertical slider clears the Down key it handled', module=MOD,
      pops={obj(1) + 0x800 + 16 * 15: 8, obj(4) + 0x800 + 16 * 3: 12}, own_reads=_MSA_OWN)


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::RecoverCrew (A2-EXE-11, SH3A-40)
_RCC_NEW = {}     # our addresses of g_CrewRanges / g_crew (set by the normal inputs, which get the pair)


def _rcc_names(pair):
    for n in ('?g_CrewRanges@@3PAUCCrewRange@@A', '?g_crew@@3PAUSCrewRec@@A'):
        _RCC_NEW[n] = pair.new.by_name[n]


def _rcc(n, hps):
    """RecoverCrew(n, cat 9) of this obj(0): g_CrewRanges[9] = records 20 .. 20 + len(hps) (g_crew 0x5f6238, 0xe4 a
    record: id +0x38, grade +0x48, medal indices +0x7c (none), hit points +0xa0); cat 9's officer is not listed;
    damage control elsewhere (g_dcCategory -1); Random32 answers 0; TickRecovery runs for real on both sides"""
    recs = bytearray()
    for i, hp in enumerate(hps):
        r = bytearray(0xe4)
        r[0x38:0x3c] = P(30 + i)
        r[0x48:0x4c] = P(2)
        r[0x7c:0xa0] = P(M) * 9
        r[0xa0:0xa4] = struct.pack('<f', hp)
        recs += r
    return (regs(ecx=obj(0)), [f32_(n), 9] + [0] * 10, {obj(0): bytes(0x200)}, {'imp:Kernel.dll!?Random32@@YAIXZ': 0},
            [(0x0056e720 + 9 * 8, _RCC_NEW['?g_CrewRanges@@3PAUCCrewRange@@A'] + 9 * 8, P(20) + P(20 + len(hps))),
             (0x005f6238 + 20 * 0xe4, _RCC_NEW['?g_crew@@3PAUSCrewRec@@A'] + 20 * 0xe4, bytes(recs)),
             (0x00541c6c, '?g_dcCategory@@3HA', P(M))])


acase('CPageBarracks::RecoverCrew (A2-EXE-11, SH3A-40)', 'sh3exe', 0x00427bc0, '?RecoverCrew@CPageBarracks@@QAEXMH@Z',
      'void', ('A2-EXE-11', 'SH3A-40'),
      lambda pair: (_rcc_names(pair), [_rcc(2.0, [3.0, 2.0]), _rcc(1.5, [3.0, 2.0]), _rcc(1.0, [0.0])])[1],
      trig([('one crew member with 0.5 hit points and 3 hits to place: he takes one (-0.5, wounded), then nobody '
             'left with hit points >= 0: the distribution ends (1.4b loops forever)', lambda: _rcc(3.0, [0.5]),
             lambda r, o: returned(r) and written(r, _RCC_NEW['?g_crew@@3PAUSCrewRec@@A'] + 20 * 0xe4 + 0xa0, 4) ==
             struct.pack('<f', -0.5))]),
      'Enabled=1: hit points in (-1, 0) do not stall the casualty distribution', module=MOD,
      follow=[(0x00427af0, '?TickRecovery@CPageBarracks@@QAEXH@Z')])


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::Action (GA-06)
TP_NAMES = ((0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ'), (0x0040ac20, '?UpdateRoom@CPageTorpedo@@QAEXXZ'),
            (0x0040c1e0, '?UpdateUpgrades@CPageTorpedo@@QAEXXZ'))
FSO = 'imp:Kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _tpa(mode, version):
    """this obj(0) (m_state +0x8c = 0: the page closed; no torpedo room yet: m_pTorpSys +0x848 = 0, m_boatCfgIdx
    +0x8c4); g_pGame obj(1): +0xf0 -> the active page obj(2) (m_state 1), m_sim +0xd8 -> obj(3) (m_player +0x7f8 ->
    obj(4)); a network game (g_gameMode 4); g_subAmmoCfg[0] is the boat (campaign 1, version 0); the boat played is
    (mode, version); FindSubObjectByID answers the room obj(5); UpdateRoom / UpdateUpgrades stubs"""
    ov = {obj(0): bytes(0x900), obj(1) + 0xd8: P(obj(3)), obj(1) + 0xf0: P(obj(2)), obj(2) + 0x8c: P(1),
          obj(3) + 0x7f8: P(obj(4))}
    return (regs(ecx=obj(0)), [f32_(0.03)] + [0] * 11, ov, {FSO: obj(5)},
            [G_PGAME + (P(obj(1)),), (0x005fd914, '?g_gameMode@@3HA', P(4)),
             (0x005f603c, '?g_CampaignMode@@3HA', P(mode)), (0x005f6040, '?g_subVersion@@3HA', P(version)),
             (0x00566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', P(1) + P(0))])


acase('CPageTorpedo::Action (GA-06)', 'sh3exe', 0x0040de40, '?Action@CPageTorpedo@@UAEXM@Z', 'void', 'GA-06',
      lambda pair: ([name_func(pair, a, n) for a, n in TP_NAMES], [_tpa(1, 0)])[1],
      trig([('a network game with a boat that has no [SUBMARINE_AMMO] entry: no room bound (m_pTorpSys 0, tried again '
             'next frame), no UpdateRoom on entry 12 (1.4b binds it and reads g_subAmmoCfg[12])', lambda: _tpa(3, 2),
             lambda r, o: returned(r) and not calls_to(r, 'UpdateRoom') and calls_to(o, 'UpdateRoom')
             and wint(r, obj(0) + 0x848) == 0 and wint(o, obj(0) + 0x8c4) == 12)]),
      'a boat without a torpedo-room entry gets no room in a network game (C9b: always)', module=MOD,
      follow=[(0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ')])


# --------------------------------------------------------------------------- sh3.exe: CPageUboatAces::FillList (SH3B-13)
UA_GI = obj(0x200)


def _ual(naces):
    """this obj(0) (the two text buffers); g_pGame obj(1) -> m_sim +0xd8 -> obj(2) -> m_gameInfo +0x83c = UA_GI:
    m_nAces +0x1da488 = naces, m_aceName[40][0x100] +0x1da48c, m_aceNbVal[40] +0x1dcc8c (all 0: no tonnage),
    m_curPatrol +0x1d9b00 = 0; g_PlayerName "Kapitan"; TakeBest runs for real; GetString answers obj(9);
    sprintf as SPRINTF_PLAIN"""
    ov = {obj(0): bytes(0x4000), obj(2) + 0x83c: P(UA_GI), obj(1) + 0xd8: P(obj(2)), UA_GI + 0x1d9b00: P(0),
          UA_GI + 0x1da488: P(naces) + bytes(0x2800) + bytes(0xa0), obj(9): b'Asse\0'}
    return (regs(ecx=obj(0)), [0] * 12, ov, {GETSTR: obj(9), GCC: 0},
            [G_PGAME + (P(obj(1)),), (0x005f5f60, '?g_PlayerName@@3PADA', b'Kapitan\0')])


def _ual_setup(pair):
    import emucheck
    name_func(pair, 0x004ca800, GETSTR)
    name_func(pair, 0x004e06d0, GCC)
    emucheck.INTRINSICS[SPRINTF] = SPRINTF_PLAIN


def _ual_on(pair, f):
    import emucheck
    try:
        ro, r = run2(pair, f, _ual(40))
        return [('40 aces in UboatAces.cfg (the tables hold 40): the player row is not written past m_aceName '
                 '(1.4b writes "Kapitan" over m_aceNbVal[0..]: %s)' % written(ro, UA_GI + 0x1dcc8c, 8),
                 returned(r) and not written(r, UA_GI + 0x1dcc8c, 8))]
    finally:
        emucheck.INTRINSICS.pop(SPRINTF, None)


acase('CPageUboatAces::FillList (SH3B-13)', 'sh3exe', 0x00465130, '?FillList@CPageUboatAces@@QAEXXZ', 'void',
      'SH3B-13', lambda pair: (_ual_setup(pair), [_ual(0), _ual(3), _ual(39)])[1], _ual_on,
      'Enabled=1: 40 aces do not push the player row past the ace tables', module=MOD,
      follow=[(0x00465060, '?TakeBest@CPageUboatAces@@QAEXPAM0PAH@Z')])


# --------------------------------------------------------------------------- sh3.exe: CPageFinal::ResetAlpha (SH3A-06)
def _direct_calls3(side, va):
    import capstone
    b = side.image_bytes[va - side.lo:side.extent(va) - side.lo]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    # (a call target outside the image is a switch jump table after the last ret decoded as code: skipped)
    return [t for t in (int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'call' and i.op_str.startswith('0x'))
            if side.lo <= t < side.hi]


def name_callees3(pair, ova, sym, skip=()):
    """1.4b's direct callees of ova get our names, pairwise in first-call order (ours without skip)."""
    names = {}
    for n, a in pair.new.by_name.items():
        names.setdefault(a, n)
    uniq = lambda xs: [x for i, x in enumerate(xs) if x not in xs[:i]]
    mine = uniq([a for a in _direct_calls3(pair.new, pair.new.by_name[sym]) if names.get(a) not in skip])
    theirs = uniq(_direct_calls3(pair.orig, ova))
    assert len(mine) == len(theirs), (sym, [names.get(a) for a in mine], [hex(a) for a in theirs])
    for o, n in zip(theirs, mine):
        if n in names:
            name_func(pair, o, names[n])


# the community-patch hooks of our image (pass-through with the patches off) as silent intrinsics
PF_HOOKS = {'?SurrenderFinalText@hooks@cp@@YAPBDHPBD@Z': bytes.fromhex('8B442408C3'),
            '?FinalHeadingText@hooks@cp@@YAPBDPBD@Z': bytes.fromhex('8B442404C3'),
            '?UTankerDockFound@hooks@cp@@YAXPBD@Z': b'\xc3', '?UTankerDockCheck@hooks@cp@@YAXPBD@Z': b'\xc3',
            # (and FormatStats, silent: its bool argument goes as a byte, 1.4b's upper bytes are register garbage)
            '?FormatStats@CPageFinal@@QAEXPADPAVCGameSim@@_N0@Z': b'\xc2\x10\x00'}
PF_SKIP = tuple(k for k in PF_HOOKS if 'hooks@cp' in k) + ('?StabSLen@@YAIPBD000@Z', '?FindNearbyBase@@YAPAVCUnit@@PAV1@PAVCMission@@HHM@Z')
PF_GI = obj(0x200)


def _pfa_hooks(on):
    import emucheck
    for k, v in PF_HOOKS.items():
        if on:
            emucheck.INTRINSICS[k] = v
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


def _pfa(state, mode=1):
    """this obj(0): every field -> obj(5) (a generic menu item: vtable obj(1)); g_pGame obj(2): every field -> obj(3)
    (m_sim; m_barracks ...), obj(3): every field -> PF_GI (m_gameInfo, m_units, m_mission); m_reportState +0x1fea58
    = state; g_gameMode = mode (1: career); GetString answers obj(9); the callees stubs"""
    ov = {obj(0): P(obj(1)) + P(obj(5)) * 0x1400, obj(5): P(obj(1)) + bytes(0x200), obj(2): P(obj(3)) * 0x400,
          obj(3): P(PF_GI) * 0x400, PF_GI + 0x1fea58: P(state), obj(9): b'Ende\0'}
    ov.update(fake_vtable(obj(1), 40))
    return (regs(ecx=obj(0)), [0] * 12, ov, {GETSTR: obj(9)},
            [G_PGAME + (P(obj(2)),), (0x005fd914, '?g_gameMode@@3HA', P(mode))])


def _pfa_ids(r):
    return [c['args'][0] for c in r['calls'] if GETSTR in c['callee']]


def _pfa_on(pair, f):
    try:
        out = []
        for st in (0x60, 0x40):
            ro, r = run2(pair, f, _pfa(st))
            out.append(('a career end state 0x%x from a damaged save: the title is string 0x239 (1.4b asks for '
                        'string %s: titles[%d] past the 8-entry table)' % (st, _pfa_ids(ro)[:1], st - 0x4e) if st > 0x4d else
                        'state 0x40 (below the titles, career): no title, as 1.4b', returned(r) and
                        (_pfa_ids(r)[:1] == [0x239] if st > 0x4d else _pfa_ids(r)[:1] == _pfa_ids(ro)[:1])))
        ro, r = run2(pair, f, _pfa(0x10, 0))
        out.append(('a single mission ending with state 0x10 (below the table): the title is string 0x239 (1.4b asks '
                    'for string %s: titles[%d])' % (_pfa_ids(ro)[:1], 0x10 - 0x4e),
                    returned(r) and _pfa_ids(r)[:1] == [0x239]))
        return out
    finally:
        _pfa_hooks(False)


acase('CPageFinal::ResetAlpha (SH3A-06)', 'sh3exe', 0x00455f60, '?ResetAlpha@CPageFinal@@UAEXXZ', 'void', 'SH3A-06',
      lambda pair: (name_callees3(pair, 0x00455f60, '?ResetAlpha@CPageFinal@@UAEXXZ', PF_SKIP), _pfa_hooks(True),
                    [_pfa(0x4e), _pfa(0x52), _pfa(0x55)])[2], _pfa_on,
      'Enabled=1: an end state past the title table gets the generic title', module=MOD)


# --------------------------------------------------------------------------- Kernel: sObject::Load (A3-SIDE-13, KRN-05)
KRN_HEAP = obj(30)       # (malloc: a bump allocator from obj(31); _msize answers 0x10)
KRN_MALLOC = (b'\xa1' + P(KRN_HEAP) + b'\x8b\x4c\x24\x04\x83\xc1\x0f\x83\xe1\xf0\x01\x0d' + P(KRN_HEAP) + b'\xc3')


def _sol_crt(on):
    import emucheck
    for dll in ('msvcr71.dll', 'MSVCR71.dll'):
        for n, v in (('malloc', KRN_MALLOC), ('_msize', b'\xb8\x10\x00\x00\x00\xc3')):
            k = 'imp:%s!%s' % (dll, n)
            if on:
                emucheck.INTRINSICS[k] = v
                emucheck.SILENT.add(k)
            else:
                emucheck.INTRINSICS.pop(k, None)
                emucheck.SILENT.discard(k)


def _sol(ncolors, nvert=4, colors=0):
    """this obj(0) (geometry +0x28 -> obj(1): numVertices +0x28, numFaces +0x2c = 1, numMaterials +0x34, faceFlags
    +0x58 -> obj(2) = [0], materials +0x5c = 0, vertexColors +0x64 = colors, flags +0xa5 = 0); the chunk obj(3): ids,
    flags, position, rotation, one material obj(4), then ncolors colours 0x11223300 + i; malloc a bump allocator"""
    chunk = (P(0x1234) + P(0x5678) + bytes(0x10) + b'\x00\x01' + bytes(12) + struct.pack('<3f', 0.5, 0.25, 0.125) + P(1) + P(obj(4)) + P(0) +
             P(ncolors) + b''.join(P(0x00332211 + i) for i in range(ncolors)))
    ov = {obj(0): bytes(0x100), obj(0) + 0x28: P(obj(1)), obj(1): bytes(0x28) + P(nvert) + P(1) + bytes(0x28) +
          P(obj(2)) + P(0) + P(0) + P(colors) + bytes(0x50), obj(2): P(0), obj(3): chunk, obj(4): bytes(0x40),
          KRN_HEAP: P(obj(31)), obj(31): bytes(0x100), obj(5): bytes(0x40)}
    return regs(ecx=obj(0)), [obj(3), len(chunk)] + [0] * 10, ov


def _sol_cols(r):
    c = wint(r, obj(1) + 0x64) or 0
    return [(wint(r, c + 4 * i) or 0) & 0xffffffff for i in range(4)]


def _sol_then(t):
    def run(pair, f):
        try:
            return t(pair, f)
        finally:
            _sol_crt(False)
    return run


acase('sObject::Load (A3-SIDE-13, KRN-05)', 'kernel', 0x10009600, '?Load@sObject@@UAEHPADH@Z', 'int',
      ('A3-SIDE-13', 'KRN-05'),
      lambda pair: (name_func(pair, 0x1000dac0, '?CreateStrips@sGeometry@@QAEPAEXZ'), _sol_crt(True),
                    [_sol(4), _sol(4, 4, obj(5)), _sol(0)])[2],
      _sol_then(trig([('a geometry chunk with 2 colours for 4 vertices and no colour array yet: the 2 colours, the '
                        'other two opaque white, nothing read past the chunk (1.4b reads 4 from the chunk)',
                        lambda: _sol(2), lambda r, o: returned(r) and
                        _sol_cols(r) == [0xff223300, 0xff223300, 0xffffffff, 0xffffffff])]),
                 ),
      'Enabled=1: a short colour list fills only its colours, the rest of a new array opaque white', module=MOD,
      follow=[(0x1000a320, '?Rotate@Transform3D@@QAEXIMH@Z'), (0x1000a930, '?MatrixProduct@@YAXAAY122M00@Z'),
              (None, '?InitTransform@@YAXAAUTransform3D@@_N1@Z'), (None, '?Init@Transform3D@@QAEX_N0@Z'),
              (None, '?EngAlloc@@YAPAXIPBDH@Z')])


# --------------------------------------------------------------------------- sh3.exe: CPageCampaign::Message (A3-REV-02)
PC_GI = obj(0x200)
PC_MSG = '?Message@CPageCampaign@@UAEHHII@Z'


def _pcm(year, month, day, patrol):
    """"Start patrol" (BUTTON_RELEASED 0x18000002) on this obj(0) (the page: every field 0); g_pGame obj(1) ->
    m_sim +0xd8 obj(2) -> m_gameInfo +0x83c PC_GI (m_curPatrol +0x1d9b00 = patrol, m_careers[0] +0x1d9b28 -> the
    0x5d0-byte patrol records obj(8): Finished +0x5c8, WarOver +0x5c9); the career date year-month-day;
    GetGameObject answers obj(6); g_pExitPrompt_r3 obj(7); GetString obj(9); every callee a stub"""
    ov = {obj(0): bytes(0x400), obj(1) + 0xd8: P(obj(2)), obj(2) + 0x83c: P(PC_GI), PC_GI + 0x1d9b00: P(patrol),
          PC_GI + 0x1d9b28: P(obj(8)), obj(8): bytes(0x1800),
          obj(6): bytes(0x400), obj(7): bytes(0x400), obj(9): b'Krieg\0'}
    return (regs(ecx=obj(0)), [0xaaaa0004, 0x18000002, 0] + [0] * 9, ov,
            {'?GetGameObject@@YAPAUsRuntimeInstance@@I@Z': obj(6), GETSTR: obj(9), GCC: 0, '?CheckCareerStart@@YA_NXZ': 0},
            [G_PGAME + (P(obj(1)),), (0x005f5fb4, '?g_startYear@@3HA', P(year)),
             (0x005f5fb8, '?g_startMonth@@3HA', P(month)), (0x005f5fbc, '?g_startDay@@3HA', P(day)),
             (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))])


def _pcm_order(r):
    keep = ('ReInitCareerFile', 'SaveCareer@CGameInfo', 'Open@MenuPage', 'ShowOK')
    return [n.split('@')[0][1:] for c in r['calls'] for n in sorted(c['callee'])[:1] if any(k in n for k in keep)]


def _pcm_on(pair, f):
    ro, r = run2(pair, f, _pcm(1945, 6, 10, 3), switches=('FixLateWarQuit',))
    ro2, r2 = run2(pair, f, _pcm(1945, 6, 10, 0), switches=('FixLateWarQuit',))
    return [('FixLateWarQuit on, a career in port on 10 June 1945 (past the war, 3 patrols done), "Start patrol": the '
             'box, then Careers.cfg re-opened BEFORE the closing SaveCareer(2) of the last patrol, its Finished / '
             'WarOver set, then the summary (1.4b only shows the box: %s)' % _pcm_order(ro), returned(r) and _pcm_order(ro) == ['ShowOK'] and
             _pcm_order(r) == ['ShowOK', 'ReInitCareerFile', 'SaveCareer', 'Open'] and
             [(c['args'][0], c['args'][1] & 0xff) for c in r['calls'] if 'SaveCareer@CGameInfo' in sorted(c['callee'])[0]] == [(2, 0)]
             and written(r, obj(8) + 2 * 0x5d0 + 0x5c8, 2) == b'\x01\x01'),
            ('FixLateWarQuit on, the same with no patrol done: only the box, as 1.4b',
             returned(r2) and _pcm_order(r2) == _pcm_order(ro2) == ['ShowOK'])]


acase('CPageCampaign::Message (A3-REV-02)', 'sh3exe', 0x0046cd10, PC_MSG, 'int', 'A3-REV-02',
      lambda pair: (name_callees3(pair, 0x0046cd10, PC_MSG), [_pcm(1943, 3, 1, 2), _pcm(1945, 6, 10, 0)])[1],
      _pcm_on,
      'FixLateWarQuit on: a career past the war is closed, the file re-read before the flags are set', module=MOD)


# --------------------------------------------------------------------------- sh3.exe: CPageShell::Action (A2-EXE-13)
SHL_GI = obj(0x200)


def _shl(gun_id):
    """this obj(0) (m_state 1, the menu items +0x108..+0x170 and the stock buttons +0x270 -> obj(5) (vtable obj(1)),
    m_roomCfgIdx 0, m_pBoat +0x284 obj(10), every box size m_gunTotals[i].m_max 100); g_pGame obj(2): +0xf0 the
    active page obj(3), m_sim +0xd8 obj(4) -> m_gameInfo SHL_GI; the boat's m_pWeapons +0x2bc -> three nodes
    obj(11 + 3 k) -> gun obj(12 + 3 k) (+0x2c its target obj(13 + 3 k): name +0x1c "Gun<k>", controllers +0x20 ->
    obj(20 + k), a shell value: IsKindOf true, mount type +0x40): a mount-0 gun of id gun_id ([Z01]), a mount-4 gun
    id 3 ([S02]) and a mount-5 gun id 4 ([S03]) (the last two write m_stocks[4] / [5] on both sides: Enabled
    resets them, SH3B-39); each gun's rounds 10/20/30/40 (_stricmp: equal, a stub answering 0); g_shellSlots[0]
    16"""
    this = bytearray(0x600)
    this[0x8c:0x90] = P(1)
    for o in list(range(0x108, 0x170, 4)) + list(range(0x270, 0x280, 4)):
        this[o:o + 4] = P(obj(5))
    this[0x284:0x288] = P(obj(10))
    this[0x310:0x314] = P(0xffffffff)     # ("m_stocks[6]", m_gunTotals[0]'s fifth word: SH3B-39 reads -1)
    for i in range(11):
        this[0x300 + 0x1c * i + 0x18:0x300 + 0x1c * i + 0x1c] = P(100)
    ov = {obj(0): bytes(this), obj(5): P(obj(1)) + bytes(0x100), obj(2) + 0xd8: P(obj(4)), obj(2) + 0xf0: P(obj(3)),
          obj(3) + 0x8c: P(1), obj(4) + 0x83c: P(SHL_GI), obj(10) + 0x2bc: P(obj(11))}
    for k, (mount, gid) in enumerate(((0, gun_id), (4, 3), (5, 4))):
        gun = bytearray(0x200)
        gun[0x2c:0x30] = P(obj(13 + 3 * k))
        for j in range(4):
            gun[0x138 + 4 * (2 * j + 1):0x13c + 4 * (2 * j + 1)] = P(10 * (j + 1))
        ov[obj(11 + 3 * k)] = P(0) + P(obj(14 + 3 * k) if k < 2 else 0) + P(0) + P(obj(12 + 3 * k))
        ov[obj(12 + 3 * k)] = bytes(gun)
        ov[obj(13 + 3 * k)] = bytes(0x1c) + P(obj(30 + k)) + P(obj(20 + k)) + bytes(0x20)
        ov[obj(30 + k)] = b'Gun%d\0' % k
        ov[obj(20 + k)] = P(obj(40)) + bytes(0x3c) + P(mount)
        ov[SHL_GI + 0x1ffaf0 + 0x440 * (mount + 1)] = P(1) + P(0) + P(gid) + bytes(0x4c) + b'Gun%d\0' % k
    ov.update(fake_vtable(obj(1), 40))
    ov.update(fake_vtable(obj(40), 8))
    return (regs(ecx=obj(0)), [f32_(0.03)] + [0] * 11, ov, {slot(obj(40), 2): 1, 'imp:msvcr71.dll!_stricmp': 0},
            [G_PGAME + (P(obj(2)),), (0x00566a3c, '?g_shellSlots@@3PAHA', P(16))])


acase('CPageShell::Action (A2-EXE-13)', 'sh3exe', 0x004119a0, '?Action@CPageShell@@UAEXM@Z', 'void', 'A2-EXE-13',
      lambda pair: (name_func(pair, 0x004107c0, '?FindShellValue@@YAHPAUsObject@@@Z'), [_shl(0), _shl(3)])[1],
      trig([('a mod\'s [Z01] gun with Idx 11 (the totals hold 11 ids): its rounds are not added past m_gunTotals '
             '(1.4b adds them into m_infoText)', lambda: _shl(11),
             lambda r, o: returned(r) and not written(r, obj(0) + 0x434, 0x10) and written(o, obj(0) + 0x434, 0x10))]),
      'Enabled=1: a gun id past the totals table adds nothing', module=MOD,
      follow=[(0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ')],
      pops={obj(40) + 0x800 + 16 * 2: 4, obj(1) + 0x800 + 16 * 15: 8})     # (IsKindOf(id), GetAbsPos(&x, &y))


# --------------------------------------------------------------------------- sh3.exe: CPageLoadCareer::FillList (SH3B-05)
LC_GI = obj(0x200)
LC_SYM = '?FillList@CPageLoadCareer@@QAEXXZ'
LC_PAT = obj(0x240)      # (the career's SPatrol records, 0x6dd8 each)
LC_THIS = obj(0x100)     # (the page: 0x146600 bytes)


def _lcf(patrol, nsaves):
    """this LC_THIS (0x146600 bytes: the list +0x114 -> obj(5), vtable obj(1)); g_pGame obj(2) -> m_sim +0xd8 obj(3)
    -> m_gameInfo LC_GI (m_curPatrol +0x1d9b00 = patrol; m_patrols[0] +0x1d9944 -> LC_PAT, record `patrol`
    m_nSaves +0x6dcc = nsaves; m_careers[0] +0x1d9b28 -> obj(8), not finished); Patrols_0.cfg exists with the
    section (the CIniFile calls answer 1); GetListTail answers obj(7); EngAlloc the bump allocator of t7cases_fixb (heap pointer obj(20) -> obj(21));
    every other callee a stub"""
    ov = {LC_THIS: P(obj(1)) + bytes(0x146600), LC_THIS + 0x114: P(obj(5)), obj(20): P(obj(21)), obj(21): bytes(0x8000), obj(5): P(obj(1)) + bytes(0x200),
          obj(2) + 0xd8: P(obj(3)), obj(3) + 0x83c: P(LC_GI), LC_GI + 0x1d9b00: P(patrol),
          LC_GI + 0x1d9944: P(LC_PAT), LC_GI + 0x1d9b28: P(obj(8)), obj(8): bytes(0x5d0 * (patrol + 1)),
          LC_PAT: bytes(0x6dd8 * (patrol + 1)), LC_PAT + 0x6dd8 * patrol + 0x6dcc: P(nsaves), obj(7): bytes(0x40),
          obj(9): b'Text\0'}
    ov.update(fake_vtable(obj(1), 40))
    rets = {GETSTR: obj(9), GCC: 0, '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z': obj(7),
            'imp:filemanager.dll!?FileExist@CIniFile@@QAE_NPBD@Z': 1, 'imp:filemanager.dll!?SectionExists@CIniFile@@UAE_NPBD@Z': 1,
            'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': 1, 'imp:kernel32.dll!CreateFileA': 0x40,
            'imp:filemanager.dll!?GetUserPath@@YAPADXZ': obj(9), 'imp:filemanager.dll!?CreateIniData@CIniFile@@QAE_NPBD@Z': 1}
    return (regs(ecx=LC_THIS), [0] * 12, ov, rets, [G_PGAME + (P(obj(2)),)])


def _lcf_count(r):
    return sum(1 for c in r['calls'] if any('CreateFileA' in n for n in c['callee']))


acase('CPageLoadCareer::FillList (SH3B-05)', 'sh3exe', 0x004693e0, LC_SYM, 'void', 'SH3B-05',
      lambda pair: (name_callees3(pair, 0x004693e0, LC_SYM), name_func(pair, 0x005230f8, '??_7CCareerEntry@@6B@'),
                    _grow_alloc(), [_lcf(3, 2), _lcf(0, 1)])[3],
      trig([('patrol 99 in progress with 51 saves (m_saveLines holds 100 x 50): the 51st save is not listed, nothing '
             'written past m_saveLines (1.4b opens and formats all 51, the last into the page\'s fields after the '
             'array)', lambda: _lcf(99, 51),
             lambda r, o: returned(r) and _lcf_count(o) == 51 and _lcf_count(r) == 50 and
             not written(r, LC_THIS + 0xc918 + 5000 * 0x100, 4))]),
      'Enabled=1: at most 50 saves per patrol row of m_saveLines', module=MOD,
      pops={obj(1) + 0x800 + 16 * 39: 4})     # (MenuListBox::AddItem(text))


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::ReadPatrolsFile (A3-G2-17)
RPD_SYM = '?ReadPatrolsFile@CGameInfo@@QAEXH_N@Z'
RPD_INTS = 'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z'
RPD_VT = obj(50)         # (the two CIniFile objects' vtable: our STAB_SEL(g_patrolsIni, g_subIni_8) call is virtual)



def _rpd_setup(pair):
    """1.4b's CheckIndex named; the community-patch hook a silent no-op"""
    import emucheck
    name_func(pair, 0x004dfdf0, '?CheckIndex@CGameInfo@@QAEXHHPBD@Z')
    hook = [n for n in pair.new.by_name if 'GridPatrolRead@hooks@cp' in n]
    for k in hook:
        emucheck.INTRINSICS[k] = b'\xc3'
        emucheck.SILENT.add(k)


def _rpd(count):
    """this obj(0) = the CGameInfo (m_curCareer +0x1d9ce8 = 0, m_patrols[0] +0x1d9944 -> obj(0x240): count SPatrol
    records of 0x6dd8); every CIniFile read a stub answering 0 (both objects' vtable RPD_VT); CheckIndex a stub"""
    ov = {obj(0) + 0x1d9944: P(obj(0x240)), obj(0) + 0x1d9ce8: P(0), obj(0x240): bytes(0x6dd8 * max(count, 1))}
    ov.update(fake_vtable(RPD_VT, 24))
    return (regs(ecx=obj(0)), [count, 1] + [0] * 10, ov, {RPD_INTS: 0},
            [(0x005fdde8, '?g_patrolsIni@@3VCIniFile@@A', P(RPD_VT)), (0x005fdf18, '?g_subIni_8@@3VCIniFile@@A', P(RPD_VT))])


def _rpd_inis(r, va):
    """1.4b's GetPrivateProfileInt import calls on the CIniFile va"""
    return sum(1 for c in r['calls'] if RPD_INTS in c['callee'] and c.get('ecx') == va)


def _rpd_on(pair, f):
    ro, r = run2(pair, f, _rpd(2))
    sub, pat = pair.new.by_name['?g_subIni_8@@3VCIniFile@@A'], pair.new.by_name['?g_patrolsIni@@3VCIniFile@@A']
    virt = sum(1 for c in r['calls'] if slot(RPD_VT, 10) in c['callee'])
    reads = {a[0] for a in r['reads']}
    return [('two patrols read: NbDaysInBase through g_patrolsIni (Patrols.cfg) like its neighbours, not the '
             'submarine file g_subIni_8 (our call is virtual: 2 calls through the vtable read from g_patrolsIni, '
             'g_subIni_8 never read; 1.4b calls GetPrivateProfileInt on g_subIni_8 %d times)' % _rpd_inis(ro, 0x005fdf18),
             returned(r) and _rpd_inis(ro, 0x005fdf18) == 2 and virt == 2 and pat in reads and sub not in reads and
             _rpd_inis(r, pat) == _rpd_inis(ro, 0x005fdde8))]


acase('CGameInfo::ReadPatrolsFile (A3-G2-17)', 'sh3exe', 0x004e7090, RPD_SYM, 'void', 'A3-G2-17',
      lambda pair: (_rpd_setup(pair), [_rpd(0)])[1],
      _rpd_on, 'Enabled=1: NbDaysInBase is read from Patrols.cfg (every patrol read differs: normal = no patrol; '
      'off: also no patrol, our STAB_SEL of the two CIniFile objects is a virtual call where 1.4b calls the import)',
      module=MOD, off=lambda pair: (_rpd_setup(pair), [_rpd(0)])[1],
      pops={RPD_VT + 0x800 + 16 * 10: 12})



# --------------------------------------------------------------------------- sh3.exe: CPageLoadCareer::Message (SH3B-09)
LM_SYM = '?Message@CPageLoadCareer@@UAEHHII@Z'
LM_DEL = '?DeleteFiles@CGameInfo@@QAEXPBD0@Z'


def _lcm_names(pair):
    """1.4b's callees named pairwise with ours up to GetGameObject (the first 20 distinct direct callees match;
    later ours has the Stability-only _StabFileExists and the load path differs)"""
    names = {}
    for n, a in pair.new.by_name.items():
        names.setdefault(a, n)
    uniq = lambda xs: [x for i, x in enumerate(xs) if x not in xs[:i]]
    mine = uniq(_direct_calls3(pair.new, pair.new.by_name[LM_SYM]))[:20]
    theirs = uniq(_direct_calls3(pair.orig, 0x0046a400))[:20]
    for o, n in zip(theirs, mine):
        if n in names:
            name_func(pair, o, names[n])


def _lcm(patrol, cur):
    """"Delete" (BUTTON_RELEASED 0x17000002) on this LC_THIS (m_list +0x114 -> obj(5): m_sel +0x110 = 1, m_numItems
    +0x124 = 3, vtable obj(1)); the selected entry obj(6) (CReplayList::Get answers it): a completed patrol
    (m_type 0) number `patrol`; g_pGame obj(2) -> m_sim +0xd8 obj(3) -> m_gameInfo obj(4) (m_curPatrol +0x1d9b00 =
    cur); the warning box answers 0 (go on); every other callee a stub"""
    ov = {LC_THIS: P(obj(1)) + bytes(0x146600), LC_THIS + 0x114: P(obj(5)), obj(5): P(obj(1)) + bytes(0x200),
          obj(5) + 0x110: P(1), obj(5) + 0x124: P(3), obj(6): P(obj(1)) + bytes(8) + P(patrol) + P(0) + P(0xffffffff),
          obj(2) + 0xd8: P(obj(3)), obj(3) + 0x83c: P(obj(0x200)), obj(0x200) + 0x1d9b00: P(cur), obj(9): b'Text\0'}
    ov.update(fake_vtable(obj(1), 60))
    return (regs(ecx=LC_THIS), [0xaaaa0004, 0x17000002, 0] + [0] * 9, ov,
            {'?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z': obj(6), '?Ask@CPageMessage@@QAEHPAD0H@Z': 0, GETSTR: obj(9),
             GCC: 0}, [G_PGAME + (P(obj(2)),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))])


def _lcm_dels(r):
    return sum(1 for c in r['calls'] if LM_DEL in c['callee'])


def _lcm_on(pair, f):
    ro, r = run2(pair, f, _lcm(1, 5))
    return [('deleting from completed patrol 2 (index 1) with patrol 6 in progress: the folders of patrols 3..6 '
             '(indices 2..5) are cleared, the last completed and the unfinished one included (1.4b: %d of them, '
             'indices 2..3)' % _lcm_dels(ro), returned(r) and _lcm_dels(ro) == 2 and _lcm_dels(r) == 4)]


acase('CPageLoadCareer::Message (SH3B-09)', 'sh3exe', 0x0046a400, LM_SYM, 'int', 'SH3B-09',
      lambda pair: (_lcm_names(pair), [_lcm(3, 3), _lcm(4, 2)])[1], _lcm_on,
      'Enabled=1: a delete clears every later patrol folder (normal: the unfinished patrol right after the selected one)',
      module=MOD, off=lambda pair: (_lcm_names(pair), [_lcm(1, 5), _lcm(3, 4), _lcm(3, 3)])[1],
      pops={obj(1) + 0x800 + 16 * 40: 4})     # (MenuListBox::RemoveItem(k))
