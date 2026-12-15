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
