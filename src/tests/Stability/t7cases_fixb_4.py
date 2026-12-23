"""t7cases_fixb_4.py: round 2 slice fix_b, the round-1 switch reasons re-evaluated (category B switches whose
status row was a group reason: "menu page handler", "simulation code of a running mission", "career bookkeeping
over the save files").  Run with run_t7_fixb.py (FIXB_PART=4 for this part alone); the helpers are
t7cases_fixb.py's and the other parts'."""
import struct
from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (_cleanup, _game, acase, trig, run2, no_obj_writes, name_func, name_static, ours, own_global_reads, crt_real,
                          M, P, regs, obj, fake_vtable, slot, returned, wint, written, f32_, SUBWEAPON, G_PGAME, CASES)

MOD = 't7cases_fixb_4'


def name_func(pair, ova, sym):
    """t7cases_fixb.name_func, and the callee's cached names dropped (emucheck fixes a callee's names at its first
    call: a name added by a later case would not count)."""
    pair.orig.pe.add_name(ova, sym)
    pair.orig.by_name.setdefault(sym, ova)
    pair.orig._ident.pop(ova, None)



def bcase(name, image, ova, sym, ret, switch, entry, off, on, spec, **kw):
    """a category B switch case: off (Enabled=0 and the switch off) = 1.4b on the inputs, teeth with the switch on,
    the switch reached, and the on checks (the GAMEPLAY_FIXES.md text)."""
    c = {'name': name, 'image': image, 'ova': ova, 'sym': sym, 'ret': ret,
         'switches': [switch] if isinstance(switch, str) else list(switch), 'entry': entry, 'off': off, 'on': on,
         'spec': spec, 'module': MOD}
    c.update(kw)
    CASES.append(c)


def on_runs(pair, f, inputs, switches):
    """our runs (Enabled=1, the switches on) of inputs (regs, args, ov[, rets[, data]])."""
    out = []
    for inp in inputs:
        out.append(run2(pair, f, inp, switches))
    return out


# --------------------------------------------------------------------------- sh3.exe: CPageCampaign::Message (FixLateWarQuit, A3-SIDE-06)
import t7cases_fixb_3 as P3  # noqa: E402


def _lwq_off(pair):
    P3.name_callees3(pair, 0x0046cd10, P3.PC_MSG)
    return [P3._pcm(1943, 3, 1, 2), P3._pcm(1945, 6, 10, 0), P3._pcm(1945, 6, 10, 3), P3._pcm(1945, 5, 8, 1)]


bcase('CPageCampaign::Message (FixLateWarQuit)', 'sh3exe', 0x0046cd10, P3.PC_MSG, 'int', 'FixLateWarQuit',
      'A3-SIDE-06', _lwq_off, P3._pcm_on,
      'a career in port past the war\'s end is closed on "Start patrol": the last patrol saved as finished with the '
      'war over, then the career summary (1.4b shows only the message box)',
      partial='CPageCampaign::Message only; the WAR_OVER() test of CPageFinal is the same switch, not run')


# --------------------------------------------------------------------------- sh3.exe: AdvanceCareerDays (FixRefusedPortDays, SH3A-34)
import t7cases_fixb_2 as P2  # noqa: E402
ADDMIN = 'imp:SimData.dll!?AddMinutesToDateAndTime@@YAXJJJPAJ0@Z'
CAREER_DATE = [(0x005f5fb4, '?g_startYear@@3HA'), (0x005f5fb8, '?g_startMonth@@3HA'), (0x005f5fbc, '?g_startDay@@3HA'),
               (0x005f5fc0, '?g_startHour@@3HA'), (0x005f5fc4, '?g_startMinute@@3HA'),
               (0x005f5fc8, '?g_daysAtBase@@3HA')]


def _addmin_code():
    """AddMinutesToDateAndTime answering the date / time stored at obj(9) / obj(9) + 4."""
    return bytes.fromhex('8b442410' '8b0d' + P(obj(9)).hex() + '8908' '8b442414' '8b0d' + P(obj(9) + 4).hex() + '8908'
                         'c3')


def _acd(days, new_date, base=10):
    import emucheck
    emucheck.INTRINSICS[ADDMIN] = _addmin_code()
    ov = {obj(9): P(new_date) + P(1230), obj(7): bytes(0x40)}
    data = [(va, nm, P(v)) for (va, nm), v in zip(CAREER_DATE, (1945, 4, 20, 8, 0, base))] + [
        (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))]
    return regs(), [days] + [0] * 11, ov, {}, data


def name_globals(pair, pairs):
    for va, nm in pairs:
        name_func(pair, va, nm)


def _acd_off(pair):
    name_globals(pair, CAREER_DATE)
    P3.name_callees3(pair, 0x00445a60, '?AdvanceCareerDays@@YAXH@Z')
    return [_acd(5, 19450425), _acd(30, 19450520), _acd(19, 19450510, 3), _acd(0, 19450420)]


def _acd_on(pair, f):
    out = []
    a = ours(pair, '?g_daysAtBase@@3HA')[0]
    for days, date, want, what in ((30, 19450520, 10, 'refused (past 9 May 1945): g_daysAtBase stays 10'),
                                   (5, 19450425, 15, 'accepted: g_daysAtBase 10 + 5')):
        ro, r = run2(pair, f, _acd(days, date), ('FixRefusedPortDays',))
        got = wint(r, a)
        out.append(('%d days, %s (got %s; 1.4b %s)' % (days, what, 10 if got is None else got, wint(ro, a)),
                    returned(r) and (10 if got is None else got) == want))
    return out


bcase('AdvanceCareerDays', 'sh3exe', 0x00445a60, '?AdvanceCareerDays@@YAXH@Z', 'void', 'FixRefusedPortDays', 'SH3A-34',
      _acd_off, _cleanup(_acd_on, [ADDMIN]),
      'refit days refused because the war has ended are not counted as days spent in port')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::RecoverCrew (FixDamageControlCasualties, SH3A-39)
import t7cases_fixb_1 as P1  # noqa: E402
SLOTPOS = (0x005fd6b0, '?g_crewSlotPos@@3PAY0M@USSlotPos@@A')
CMODE = (0x005f603c, '?g_CampaignMode@@3HA')
RCV_TICK = '?TickRecovery@CPageBarracks@@QAEXH@Z'


def _dcc(team, n=4.0, dc_here=True, quota=4):
    """RecoverCrew(n, 4) on obj(0): category 4 empty, damage control there (g_dcCategory 4) or not; its team
    g_CrewRanges[11] = 107 .. 107 + quota (g_crewSlotPos[0][11].y = quota), the records in team present and fit;
    TickRecovery a compared stub (its record argument shows who is in the casualty list)."""
    b = bytearray(140 * 0xe4)
    for i in range(140):
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for i in team:
        b[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(5)
        b[i * 0xe4 + 0xa0:i * 0xe4 + 0xa4] = P(f32_(1.0))
    rg = bytearray(96)
    rg[4 * 8:4 * 8 + 8] = P(13) + P(13)
    rg[11 * 8:11 * 8 + 8] = P(107) + P(107 + quota)
    sp = bytearray(0x60)
    sp[0x5c:0x60] = P(quota)
    return regs(ecx=obj(0)), [f32_(n), 4] + [0] * 10, {}, {}, [
        P1.GCREW + (bytes(b),), P1.GCREWRANGES + (bytes(rg),), P1.DCCAT + (P(4 if dc_here else M),),
        SLOTPOS + (bytes(sp),), CMODE + (P(0),)]


DCC_SETS = [((107, 108, 109, 110), 4.0), ((109, 110), 4.0), ((107, 108, 109, 110), 4.0, False), ((107,), 2.0),
            ((107, 108, 109, 110, 111, 112), 6.0, True, 6)]


def _dcc_off(pair):
    name_globals(pair, [SLOTPOS, CMODE])
    name_func(pair, 0x0042a750, RCV_TICK)
    return [_dcc(*s) for s in DCC_SETS]


def _ticked(r):
    return sorted({c['args'][0] for c in r['calls'] if RCV_TICK in c['callee'] and c['args']})


def _dcc_on(pair, f):
    name_globals(pair, [SLOTPOS, CMODE])
    name_func(pair, 0x0042a750, RCV_TICK)
    ro, r = run2(pair, f, _dcc((107, 108, 109, 110)), ('FixDamageControlCasualties',))
    return [('damage control (records 107..110) in the category: all four can be hurt (ticked %s; 1.4b %s, from 0x6d)'
             % (_ticked(r), _ticked(ro)), returned(r) and _ticked(r) == [107, 108, 109, 110])]


bcase('CPageBarracks::RecoverCrew (FixDamageControlCasualties)', 'sh3exe', 0x00427bc0,
      '?RecoverCrew@CPageBarracks@@QAEXMH@Z', 'void', 'FixDamageControlCasualties', 'SH3A-39', _dcc_off, _dcc_on,
      'the first two damage control men can be hurt in their compartment: the casualty list takes the whole team',
      partial='RecoverCrew; UpdateCompartment\'s team loop (the same records) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::SwapCrew (FixSwapCrewCategory, SH3A-42)
GCU = '?GetCategoryUsed@CPageBarracks@@QAEHHPAH0@Z'
GCU_CODE = bytes.fromhex('8b442404' '8b54240c' '83f85e' '7c08' 'c7020b000000' 'eb06' 'c70203000000' 'c20c00')


def _swp(a, b, wounded_a, b_present=True):
    """SwapCrew(a, b, 9) on obj(0); GetCategoryUsed(slot) answers category 11 (damage control) for slots 94 and up,
    else 3 (an intrinsic); record a wounded (m_healthStatus +0x58 1) or fit, b present or empty."""
    import emucheck
    emucheck.INTRINSICS[GCU] = GCU_CODE
    c = bytearray(140 * 0xe4)
    for i in range(140):
        c[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    c[a * 0xe4 + 0x38:a * 0xe4 + 0x3c] = P(40)
    c[a * 0xe4 + 0x58:a * 0xe4 + 0x5c] = P(1 if wounded_a else 0)
    if b_present:
        c[b * 0xe4 + 0x38:b * 0xe4 + 0x3c] = P(41)
    return regs(ecx=obj(0)), [a, b, 9] + [0] * 9, {}, {}, [P1.GCREW + (bytes(c),)]


SWP_SETS = [(20, 100, 1), (20, 100, 0), (20, 107, 1), (20, 50, 1), (20, 100, 1, False), (30, 95, 0)]


def _swp_off(pair):
    name_func(pair, 0x417f60, GCU)
    return [_swp(*s) for s in SWP_SETS]


def _swp_on(pair, f):
    name_func(pair, 0x417f60, GCU)
    out = []
    crew = ours(pair, P1.GCREW[1])[0]
    for a, b, want, what in ((20, 100, True, 'record 100 (slot 87, not damage control): the wounded man is swapped'),
                             (20, 107, False, 'record 107 (slot 94, damage control): a wounded man is refused')):
        ro, r = run2(pair, f, _swp(a, b, 1), ('FixSwapCrewCategory',))
        moved = wint(r, crew + b * 0xe4 + 0x38) is not None
        out.append(('%s (swapped: %s, 1.4b: %s)' % (what, moved, wint(ro, crew + b * 0xe4 + 0x38) is not None),
                    returned(r) and moved == want and (r['regs']['eax'] & 0xff) == int(want)))
    return out


bcase('CPageBarracks::SwapCrew', 'sh3exe', 0x00419420, '?SwapCrew@CPageBarracks@@QAE_NHHH@Z', 'void',     # (1.4b returned nothing: its al is garbage)
      'FixSwapCrewCategory', 'SH3A-42', _swp_off, _cleanup(_swp_on, [GCU]),
      'the "no wounded in damage control" test applies to the damage control posts (the slot, not the record index)',
      partial='SwapCrew; BalanceTake\'s use of its result not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateRestMark (FixRestMarkMorale, A3-G1-16)
CREW_TABLES = [(0x0056f148, '?g_crewMoraleMin@@3PAMA', [0.1 + 0.05 * k for k in range(9)]),
               (0x0056f16c, '?g_crewMoraleMax@@3PAMA', [0.6 + 0.05 * k for k in range(9)]),
               (0x0056f1b4, '?g_crewFatigueMax@@3PAMA', [10.0 + k for k in range(9)])]


def _rmk(i, grade, morale, fatigue):
    """UpdateRestMark(i) on obj(0): record i (grade +0x48, morale +0x50, fatigue +0x54, no medals); the rest mark of
    an officer (i < 13: this +0x138c + 4 i) or a slot (this +0x13c0 + 4 (i - 13)) -> obj(1)."""
    c = bytearray(140 * 0xe4)
    r = i * 0xe4
    c[r + 0x48:r + 0x4c] = P(grade)
    c[r + 0x50:r + 0x58] = struct.pack('<2f', morale, fatigue)
    ov = {obj(0) + 0x138c + 4 * i: P(obj(1)), obj(0) + 0x13c0 + 4 * (i - 13) if i >= 13 else obj(0) + 0x1500: P(obj(1)),
          obj(1): bytes(0x100)}
    return regs(ecx=obj(0)), [i, 0] + [0] * 10, ov, {}, [P1.GCREW + (bytes(c),), G_PGAME + (P(obj(2)),)] + [
        (va, s, struct.pack('<9f', *v)) for va, s, v in CREW_TABLES]


RMK_SETS = [(5, 4, m, f) for m in (0.2, 0.33, 0.45, 0.6, 0.9) for f in (1.0, 12.9)] + [(20, 0, 0.12, 0.0), (20, 8, 0.6, 0.0)]


def _rmk_off(pair):
    name_globals(pair, [(va, s) for va, s, v in CREW_TABLES])
    return [_rmk(*s) for s in RMK_SETS]


def _rmk_on(pair, f):
    name_globals(pair, [(va, s) for va, s, v in CREW_TABLES])
    crew = ours(pair, P1.GCREW[1])[0]
    out = []
    for morale, want in ((0.45, 0), (0.32, 1), (0.2, 1)):
        ro, r = run2(pair, f, _rmk(5, 4, morale, 1.0), ('FixRestMarkMorale',))
        got = written(r, crew + 5 * 0xe4 + 0xac, 1)
        out.append(('grade 4 (morale floor 0.3, so the mark below 0.33), morale %g: needs rest = %s (1.4b %s)' % (
            morale, got and got[0], (written(ro, crew + 5 * 0xe4 + 0xac, 1) or b'?')[0]),
            returned(r) and got == bytes([want])))
    return out


bcase('CPageBarracks::UpdateRestMark', 'sh3exe', 0x0041bea0, '?UpdateRestMark@CPageBarracks@@QAEXHM@Z', 'void',
      'FixRestMarkMorale', 'A3-G1-16', _rmk_off, _rmk_on,
      'the "needs rest" mark appears when morale falls below the grade\'s floor plus a tenth (not the range width)')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::RefreshCrewIfDue (FixWoundedCounter, A3-G1-15)
WOUNDED = (0x005fd30c, '?g_crewWoundedCount@@3HA')


def _rcd(status, hp, present=True):
    """RefreshCrewIfDue(20) on obj(0) (m_nWounded +0x130 = 3): record 20 with m_healthStatus +0x58 and hit points
    +0xa0; RefreshCrew a compared stub."""
    c = bytearray(140 * 0xe4)
    for i in range(140):
        c[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    r = 20 * 0xe4
    if present:
        c[r + 0x38:r + 0x3c] = P(7)
    c[r + 0x58:r + 0x5c] = P(status)
    c[r + 0xa0:r + 0xa4] = struct.pack('<f', hp)
    return regs(ecx=obj(0)), [20] + [0] * 11, {obj(0) + 0x130: P(3)}, {}, [P1.GCREW + (bytes(c),), WOUNDED + (P(3),)]


RCD_SETS = [(s, h) for s in (0, 1, 2) for h in (-2.0, -0.5, 0.0, 0.5, 30.0)] + [(1, 5.0, False)]


def _rcd_names(pair):
    name_globals(pair, [WOUNDED])
    P3.name_callees3(pair, 0x0041da30, '?RefreshCrewIfDue@CPageBarracks@@QAEXH@Z')


def _rcd_off(pair):
    _rcd_names(pair)
    return [_rcd(*s) for s in RCD_SETS]


def _rcd_on(pair, f):
    _rcd_names(pair)
    out = []
    for status, hp, want_w, want_lost, what in (
            (1, 12.0, 2, True, 'a wounded man (kind 1) healing at 12 hit points: lost and the wounded count 3 -> 2'),
            (0, 0.0, 3, True, 'a fit man at 0 hit points: lost, the wounded count unchanged'),
            (2, 5.0, 3, False, 'already lost (kind 2): nothing')):
        ro, r = run2(pair, f, _rcd(status, hp), ('FixWoundedCounter',))
        w = wint(r, obj(0) + 0x130)
        lost = any('RefreshCrew@' in n for c in r['calls'] for n in c['callee'])
        out.append(('%s (count %s, RefreshCrew %s)' % (what, w, lost),
                    returned(r) and (3 if w is None else w) == want_w and lost == want_lost))
    return out


bcase('CPageBarracks::RefreshCrewIfDue', 'sh3exe', 0x0041da30, '?RefreshCrewIfDue@CPageBarracks@@QAEXH@Z', 'void',
      'FixWoundedCounter', 'A3-G1-15', _rcd_off, _rcd_on,
      'a wounded man who is lost leaves the wounded counter whatever his health (the test is his kind, not 0 hit points)',
      partial='RefreshCrewIfDue; the same test in RefreshAll / UpdateCompartment not run')


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::FillItemList (FixTorpedoStockLines, A3-G1-37)
FIL_VT = obj(5)


def _fil(types):
    """FillItemList on obj(0): m_items (+0x648 count, +0x64c head) the nodes obj(10 + k) (next +4, the torpedo type
    m_str +0xc, count +0x10 = 3 + k); m_list +0x62c obj(4) (vtable FIL_VT: AddItem slot 39 stub); the line
    buffers this +0x224 + 0x32 b; GetString answers obj(9)."""
    ov = {obj(0) + 0x648: P(len(types)) + P(obj(10) if types else 0), obj(0) + 0x62c: P(obj(4)),
          obj(4): P(FIL_VT) + bytes(0x200), obj(9): b'G7e\0'}
    ov.update(fake_vtable(FIL_VT, 48))
    for k, t in enumerate(types):
        ov[obj(10 + k)] = P(0) + P(obj(11 + k) if k + 1 < len(types) else 0) + P(0) + P(t) + P(3 + k)
    return regs(ecx=obj(0)), [0] * 12, ov, {P1.GETSTR: obj(9)}


FIL_SETS = [[], [0], [0, 1, 2], [4, 1], [3, 0, 7, 2], [12, 1], [0x20, 1]]


def _fil_lines(r):
    return [(c['args'][0] - obj(0) - 0x224) // 0x32 for c in r['calls'] if slot(FIL_VT, 39) in c['callee']]


def _fil_on(pair, f):
    out = []
    for types, want, what in (([4, 1], [4, 1], 'types 4 and 1: rows use the type\'s line buffers 4 and 1'),
                              ([0, 1, 2], [0, 1, 2], 'types 0, 1, 2 in order: buffers 0, 1, 2 (as 1.4b)'),
                              ([0x20, 1], [0, 1], 'a type number past the 16 buffers (0x20): the row index, as 1.4b')):
        ro, r = run2(pair, f, _fil(types), ('FixTorpedoStockLines',))
        out.append(('%s (got %s; 1.4b %s)' % (what, _fil_lines(r), _fil_lines(ro)), returned(r) and _fil_lines(r) == want))
    return out


bcase('CPageUboat::FillItemList', 'sh3exe', 0x0045c9b0, '?FillItemList@CPageUboat@@QAEXXZ', 'void',
      'FixTorpedoStockLines', 'A3-G1-37', lambda pair: [_fil(t) for t in FIL_SETS], _fil_on,
      'each torpedo stock row is printed in its torpedo type\'s line buffer (the one LoadTorpedo / FillTorpedoStock '
      'update), not the row\'s', pops={FIL_VT + 0x800 + 16 * 39: 4})


# --------------------------------------------------------------------------- sh3controllers: SelfColor::BeforeRender (FixIndicatorLamps, COL-93)
SC_BR = '?BeforeRender@SelfColor@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z'


def _scb(v, n=3, init=1, draw=1):
    """BeforeRender(cam, tr, draw) on the lamp obj(0): m_bInit +0x40, m_pVariable +0x48 -> obj(6) = v, m_nColors
    +0x4c = n, m_pColors +0x50 -> obj(7) (0x18 each: strength +0x10 = 10 + k, packed +0x14 = 0x100 + k, the
    entries past n read 0x7700 + k / 77 + k); target +0x2c obj(1) -> geometry +0x28 obj(2) -> materials +0x5c
    obj(3) -> [0] obj(4) (selfColor +0x40, strength +0x4c)."""
    cols = b''.join(bytes(0x10) + P(f32_(10.0 + k if k < n else 77.0 + k)) + P(0x100 + k if k < n else 0x7700 + k)
                    for k in range(8))
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: bytes([init]) + bytes(7) + P(obj(6)) + P(n) + P(obj(7)),
          obj(1) + 0x28: P(obj(2)), obj(2) + 0x5c: P(obj(3)), obj(3): P(obj(4)), obj(4): bytes(0x60),
          obj(6): struct.pack('<i', v), obj(7) - 0x30: bytes(0x30) + cols}
    return regs(ecx=obj(0)), [0, 0, draw] + [0] * 9, ov


SCB_SETS = [(0,), (2,), (1, 3, 0), (1, 3, 1, 0), (3,), (5,), (-1,), (4, 2)]


def _scb_on(pair, f):
    out = []
    for v, want, what in ((1, 0x101, 'value 1 of 3 entries: entry 1, as 1.4b'),
                          (5, 0x102, 'value 5 past the 3 entries: the last entry (1.4b read past the list)'),
                          (-1, 0x100, 'value -1: the first entry')):
        ro, r = run2(pair, f, _scb(v), ('FixIndicatorLamps',))
        out.append(('%s (colour %s; 1.4b %s)' % (what, hex(wint(r, obj(4) + 0x40) or 0), hex(wint(ro, obj(4) + 0x40) or 0)),
                    returned(r) and wint(r, obj(4) + 0x40) == want and wint(r, obj(4) + 0x4c) == f32_(10.0 + want - 0x100)))
    return out


bcase('SelfColor::BeforeRender', 'sh3controllers', 0x1000ec60, SC_BR, 'bool', 'FixIndicatorLamps', 'COL-93',
      lambda pair: [_scb(*s) for s in SCB_SETS], _scb_on,
      'an indicator lamp value without a colour entry takes the nearest entry (no read past the list)',
      partial='BeforeRender; ReleaseVariables (the table kept until the last lamp goes) not run')


# --------------------------------------------------------------------------- sh3.exe: CPeriscopeView::UpdateDisplay (PeriscopeNameLength, UI-34)
PV_UD = '?UpdateDisplay@CPeriscopeView@@QAEXM_N@Z'
GDN = 'imp:SimData.dll!?GetDisplayName@@YAPADPADW4EUnitType@@@Z'
PV_GLOBALS = [(0x005547ec, '?g_pSourceContact@@3PAUsUnitContact@@A'), (0x005546c8, '?g_bRealismRecognition@@3_NA')]


def _pvu(name, contact=True, editing=0):
    """UpdateDisplay(dt, active 1) on obj(0) (m_texts[0] +0xdc, m_editing +0x1c4); g_pSubWeapon obj(1) -> m_pTDC
    obj(2) (every observed value unset 0xd01502f9); g_pGame obj(3) without a camera manager (+0xe4 0); the source
    contact obj(4) (m_pDisplayInfo +0x118 -> obj(5) -> the platform obj(6)); GetDisplayName answers obj(9) = name;
    sprintf / SetObsBearing / GetString stubs."""
    ov = {obj(0) + 0x1c4: P(editing), obj(1): P(obj(2)), obj(2): P(0xd01502f9) * 0x60, obj(3): bytes(0x100),
          obj(4) + 0x114: P(obj(7)) + P(obj(5)), obj(5): P(obj(6)), obj(6): bytes(0x20), obj(9): name + b'\0'}
    return regs(ecx=obj(0)), [f32_(0.1), 1] + [0] * 10, ov, {GDN: obj(9), P1.GETSTR: obj(8)}, [
        SUBWEAPON + (P(obj(1)),), G_PGAME + (P(obj(3)),), (PV_GLOBALS[0] + (P(obj(4) if contact else 0),)),
        PV_GLOBALS[1] + (b'\0',)]


def _pvu_off(pair):
    name_globals(pair, PV_GLOBALS)
    # (1.4b's CSubTargeting::SetObsBearing / SetObservedBearing are `mov ecx, [ecx]; jmp CTDC::...` tail calls
    # without a `ret n` of their own: the stub pops the float argument as the CTDC method does)
    pair.orig.callee_pop(0x004b4510)
    pair.orig._pop[0x004b4510] = pair.orig._pop[0x004b4520] = 4
    P3.name_callees3(pair, 0x004b1000, PV_UD)
    return [_pvu(b'Hog Islander'), _pvu(b'Q' * 40), _pvu(b'x', False), _pvu(b'C3 Cargo', True, 2)]


def _pvu_names(r):
    return [c['args'][:4] for c in r['calls'] if 'sprintf' in ''.join(c['callee']) and c['args'][0] == obj(0) + 0xdc]


def _pvu_on(pair, f):
    _pvu_off(pair)
    ro, r = run2(pair, f, _pvu(b'Q' * 40), ('PeriscopeNameLength',))
    got = _pvu_names(r)
    return [('a 40-character class name: printed into m_texts[0] with the precision 31 (sizeof - 1), not unbounded '
             '(sprintf %s; 1.4b %s)' % ([[hex(x) for x in a] for a in got], [[hex(x) for x in a] for a in _pvu_names(ro)]),
             returned(r) and len(got) == 1 and got[0][2] == 31 and got[0][3] == obj(9) and len(_pvu_names(ro)[0]) and
             _pvu_names(ro)[0][2] == obj(9))]


bcase('CPeriscopeView::UpdateDisplay', 'sh3exe', 0x004b1000, PV_UD, 'void', 'PeriscopeNameLength', 'UI-34',
      _pvu_off, _pvu_on,
      'the contact name in the periscope data box is cut at 31 characters (no spill into the next texts)')


# --------------------------------------------------------------------------- sh3.exe: CMapView::DrawGrid (FixMapGridDarkLines, A3-G2-15)
from t7emu import fbytes  # noqa: E402
MDG_GCP = '?g_cp@@3UCommunityPatchOptions@@A'
MDG_TYCHO = 0x400     # g_cp.tycho.mapScaleLineColors[4] (CommunityPatches.h)


def _mdg_in(pair, left, rng=1000.0, sx=5.0):
    """(as t7cases_fixa_gcd's map view) CMapView obj(0): vtable obj(3), every slot `fldz; ret 8` (MapToScreenX / Y);
    screen rect (0, 600, 800, 0), map rect (left, 10000, 10000, 0); DrawGrid(cam obj(2), rng, 20 px, sx, sx); ours
    reads the Tycho grid colours (their defaults = 1.4b's constants)."""
    ov = {obj(0): P(obj(3)), obj(0) + 0x38: fbytes(0, 600, 800, 0, left, 10000, 10000, 0)}
    tab = b''
    for i in range(24):
        tab += P(obj(3) + 0x100 + 0x40 * i)
        ov[obj(3) + 0x100 + 0x40 * i] = b'\xd9\xee\xc2\x08\x00'
    ov[obj(3)] = tab
    pair.follow_code([(obj(3) + 0x100, obj(3) + 0x100 + 0x40 * 24)])
    g = pair.new.by_name[MDG_GCP] + MDG_TYCHO
    return regs(ecx=obj(0)), [obj(2), f32_(rng), 20, f32_(sx), f32_(sx)] + [0] * 7, ov, {}, \
        [(None, g, P(0x11111177) * 2 + P(0x11111133) * 2)]


def _mdg_cols(r):
    return [c['args'][2] for c in r['calls'] if any('MoveTo2D' in n for n in c['callee'])]


def _mdg_off(pair):
    g = pair.new.by_name[MDG_GCP] + MDG_TYCHO
    next(c for c in CASES if c['name'] == 'CMapView::DrawGrid (FixMapGridDarkLines)')['own_reads'] = [(g, g + 0x20)]
    return [_mdg_in(pair, l, r, s) for l, r, s in ((0.0, 1000.0, 5.0), (3500.0, 1000.0, 5.0), (7000.0, 500.0, 4.0),
                                                   (2000.0, 1000.0, 1.0), (1234.0, 250.0, 3.0))]


def _mdg_on(pair, f):
    ro, r = run2(pair, f, _mdg_in(pair, 3500.0), ('FixMapGridDarkLines',))
    dark = [i for i, c in enumerate(_mdg_cols(r)[:7]) if c == 0x11111177]
    dark_o = [i for i, c in enumerate(_mdg_cols(ro)[:7]) if c == 0x11111177]
    return [('the map scrolled to 3500 m, a line every 1000 m, every 5th dark: the first vertical lines (3000 m, '
             '4000 m, ...) only 5000 m dark, the multiple of 5 km (lines %s; 1.4b %s, counted from the frame '
             'edge)' % (dark, dark_o), returned(r) and dark == [2])]


bcase('CMapView::DrawGrid (FixMapGridDarkLines)', 'sh3exe', 0x004a4620, '?DrawGrid@CMapView@@QAEXPAUsCamera@@MHMM@Z',
      'void', 'FixMapGridDarkLines', 'A3-G2-15', _mdg_off, _mdg_on,
      'the dark vertical lines of the navigation map grid stay on the map\'s multiples of the cell (no sliding while '
      'scrolling)')


# --------------------------------------------------------------------------- sh3sim: CSimCannonNet::OnNetMessage (FixNetMultiBarrelShots, SIM-101)
CNM_SYM = '?OnNetMessage@CSimCannonNet@@UAEHPAVCSimMsg@@@Z'
CNM_SHOOT = '?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z'
CNM_LOG = obj(20)
GETMSGR_SIM = 'imp:MessageNet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'


def _cnm_shoot():
    """Shoot as a logger: (barrel eax, the direction pointer d) appended to CNM_LOG (count at +0), answers NULL.
    1.4b's Shoot takes the barrel in eax and the cannon elsewhere (type, d, speed, first on the stack, ret 16);
    ours pushes the cannon first (ret 20): told apart by the first stack argument (the cannon obj(1) or not)."""
    L = P(CNM_LOG)
    def body(darg, pop):
        return (b'\x8b\x0d' + L + b'\x8b\x54\x24' + bytes([darg]) + b'\x89\x04\xcd' + P(CNM_LOG + 4) +
                b'\x89\x14\xcd' + P(CNM_LOG + 8) + b'\x41\x89\x0d' + L + b'\x33\xc0\xc2' + struct.pack('<H', pop))
    ours = body(12, 20)
    return b'\x81\x7c\x24\x04' + P(obj(1)) + b'\x75' + bytes([len(ours)]) + ours + body(8, 16)


def _cnm(mask, typ=0x973):
    """OnNetMessage(msg obj(2)) on obj(0): msg's vtable obj(3) (slot 1 GetObjectType answers typ); m_pCtl +0x80
    the cannon obj(1) (tracer wait +0x1b8 0); m_Fire: ammo type +0x10c 2, barrel mask +0x10d, speed +0x110,
    the directions +0x114 (12 bytes per barrel); the messenger obj(4) (GetTime a stub)."""
    ov = {obj(0) + 0x80: P(obj(1)), obj(0) + 0x10c: bytes([2, mask, 0, 0]) + P(f32_(400.0)) +
          b''.join(struct.pack('<3f', i, 10.0 + i, 20.0 + i) for i in range(8)),
          obj(1): bytes(0x200), obj(2): P(obj(3)), obj(4): P(obj(5)), CNM_LOG: bytes(0x80)}
    ov.update(fake_vtable(obj(3), 4))
    ov.update(fake_vtable(obj(5), 12))
    return regs(ecx=obj(0)), [obj(2)] + [0] * 11, ov, {slot(obj(3), 1): typ, GETMSGR_SIM: obj(4)}


def _cnm_setup(pair):
    import emucheck
    name_func(pair, 0x1000dd10, CNM_SHOOT)
    emucheck.INTRINSICS[CNM_SHOOT] = _cnm_shoot()
    emucheck.SILENT.add(CNM_SHOOT)


def _cnm_off(pair):
    _cnm_setup(pair)
    return [_cnm(m) for m in (0x01, 0x03, 0x04, 0x05, 0xff, 0x80, 0x00)] + [_cnm(0x05, 0x972)]


def _cnm_log(r):
    n = wint(r, CNM_LOG) or 0
    return [(wint(r, CNM_LOG + 4 + 8 * k), (wint(r, CNM_LOG + 8 + 8 * k) - obj(0) - 0x114) // 12) for k in range(n)]


def _cnm_on(pair, f):
    _cnm_setup(pair)
    out = []
    for mask, want, what in ((0x04, [(2, 2)], 'barrel 2 alone: its own direction slot 2 (1.4b read slot 0)'),
                             (0x05, [(0, 0), (2, 2)], 'barrels 0 and 2: slots 0 and 2'),
                             (0x03, [(0, 0), (1, 1)], 'barrels 0 and 1: slots 0 and 1, as 1.4b')):
        ro, r = run2(pair, f, _cnm(mask), ('FixNetMultiBarrelShots',))
        out.append(('%s ((barrel, slot) %s; 1.4b %s)' % (what, _cnm_log(r), _cnm_log(ro)), returned(r) and _cnm_log(r) == want))
    return out


bcase('CSimCannonNet::OnNetMessage', 'sh3sim', 0x10029f00, CNM_SYM, 'int', 'FixNetMultiBarrelShots', 'SIM-101',
      _cnm_off, _cleanup(_cnm_on, [CNM_SHOOT]),
      'a multiplayer slave fires each barrel of a salvo with that barrel\'s own direction (the sender\'s sparse slots)',
      pops={obj(3) + 0x800 + 16: 0, obj(5) + 0x800 + 16 * 7: 0})


# --------------------------------------------------------------------------- sh3.exe: CPageGameplaySettings::Action (FixRealismEscape, A3-G1-08)
GPS_SYM = '?Action@CPageGameplaySettings@@UAEXM@Z'
GPS_MPA = '?Action@MenuPage@@UAEXM@Z'
GPS_LOAD = 'LoadCurrentSettings@GameplaySettings'
GPS_MI = '?g_MenuInput@@3VCMenuInput@@A'
GPS_FOCUS = (0x00565554, '?g_MenuFocus_p3@@3PAVMenuItem@@A')


def _gps(pair, esc, esc_page=True, focus=0):
    """Action(dt) on the open page obj(0) (m_state +0x8c 1, m_escPage +0xf0 obj(6) or 0; vtable obj(1): FindByID
    slot 21 answers the tip obj(2), its MenuText part +0x3c -> vtable obj(3)); g_MenuFocus_p3 = focus; ours only:
    g_MenuInput.m_released[VK_ESCAPE] (1.4b's page does not read it) = esc; GetGameplaySettings answers obj(4)."""
    ov = {obj(0): P(obj(1)), obj(0) + 0x8c: P(1), obj(0) + 0xf0: P(obj(6) if esc_page else 0),
          obj(2) + 0x3c: P(obj(3)), obj(7) + 0xc: P(0x6e020005)}
    ov.update(fake_vtable(obj(1), 32))
    ov.update(fake_vtable(obj(3), 4))
    mi = pair.new.by_name[GPS_MI] + 0x11b
    return regs(ecx=obj(0)), [f32_(0.05)] + [0] * 11, ov, {slot(obj(1), 21): obj(2)}, [
        GPS_FOCUS + (P(focus),), (None, mi, bytes([esc]))]


def _gps_off(pair):
    name_globals(pair, [GPS_FOCUS])
    return [_gps(pair, e, p, fo) for e in (0, 1) for p in (True, False) for fo in (0, obj(7))]


def _gps_on(pair, f):
    """MenuPage::Action an intrinsic in our run that takes the Escape way (clears the released flag, as it does
    when it opens m_escPage)."""
    import emucheck
    name_globals(pair, [GPS_FOCUS])
    mi = pair.new.by_name[GPS_MI] + 0x11b
    out = []
    for esc, taken, want, what in ((1, True, True, 'Escape taken by MenuPage::Action: the unconfirmed settings '
                                    'discarded (LoadCurrentSettings)'),
                                   (1, False, False, 'Escape held but not taken: nothing discarded'),
                                   (0, False, False, 'no Escape: nothing discarded')):
        if taken:
            emucheck.INTRINSICS[GPS_MPA] = b'\xc6\x05' + P(mi) + b'\x00\xc2\x04\x00'
        else:
            emucheck.INTRINSICS.pop(GPS_MPA, None)
        ro, r = run2(pair, f, _gps(pair, esc), ('FixRealismEscape',))
        got = any(GPS_LOAD in n for c in r['calls'] for n in c['callee'])
        out.append(('%s (LoadCurrentSettings %s; 1.4b %s)' % (what, got, any(GPS_LOAD in n for c in ro['calls'] for n in c['callee'])),
                    returned(r) and got == want))
    return out


bcase('CPageGameplaySettings::Action', 'sh3exe', 0x00452190, GPS_SYM, 'void', 'FixRealismEscape', 'A3-G1-08',
      _gps_off, _cleanup(_gps_on, [GPS_MPA]),
      'leaving the realism settings with Escape discards the unconfirmed changes, as "Back" does',
      pops={obj(1) + 0x800 + 16 * 21: 12, obj(3) + 0x800 + 16 * 2: 4})


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::ReportUnit (FixSunkShipsReturn, AI-02)
RU_SYM = '?ReportUnit@CMisUnitsConfig@@QAEXPAVCUnit@@K@Z'
RU_UPD = '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z'
RU_GLOBALS = [(0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A')]
RU_CS = (0x00554aa0, '?g_ContactSettings@@3VCContactSettings@@A')


def _ru(typ, flags):
    """ReportUnit(unit obj(1), 1234) on obj(0): g_pContactsMgr obj(5); the display ranges 50 / 60 km (the stubbed
    DistanceToPlayer answers -8 .. 8 m: in range); the unit's type +0x4c, flags +0xc0 (bit 0: booked as sunk)."""
    ov = {obj(1) + 0x4c: P(typ) + bytes(12) + P(1), obj(1) + 0x78: P(f32_(90.0)) + P(f32_(7.0)), obj(1) + 0xc0: P(flags)}
    return regs(ecx=obj(0)), [obj(1), 1234] + [0] * 10, ov, {}, [
        RU_GLOBALS[0] + (P(obj(5)),), RU_CS + (struct.pack('<2f', 50.0, 60.0),)]


def _ru_names(pair):
    name_globals(pair, RU_GLOBALS)
    name_func(pair, 0x004b9c20, '?DistanceToPlayer@CMisUnitsConfig@@QAENPAVCUnit@@@Z')
    name_func(pair, 0x004b3710, RU_UPD)


def _ru_off(pair):
    _ru_names(pair)
    return [_ru(t, fl) for t in (3, 20) for fl in (0, 1, 2, 3)]


def _ru_on(pair, f):
    _ru_names(pair)
    out = []
    for fl, want, what in ((1, False, 'a unit booked as sunk (flag 1): no radio contact report'),
                           (0, True, 'a living unit: reported (0x40), as 1.4b'),
                           (2, True, 'another flag: reported, as 1.4b')):
        ro, r = run2(pair, f, _ru(3, fl), ('FixSunkShipsReturn',))
        got = any(RU_UPD in c['callee'] for c in r['calls'])
        out.append(('%s (reported %s; 1.4b %s)' % (what, got, any(RU_UPD in c['callee'] for c in ro['calls'])),
                    returned(r) and got == want))
    return out


bcase('CMisUnitsConfig::ReportUnit', 'sh3exe', 0x004c9130, RU_SYM, 'void', 'FixSunkShipsReturn', 'AI-02', _ru_off,
      _ru_on, 'a ship booked as sunk is no longer reported as a radio contact',
      partial='ReportUnit; ReportGroup / OnWaypointReached / the clone checks of MisUnits.cpp (the same flag) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageLayout::UpdateClock (FixHudClockDate, A3-G1-46)
UC_SYM = '?UpdateClock@CPageLayout@@QAEX_N@Z'
UC_FD = '?FormatDate@@YAPADGGGPAD@Z'
UC_OWN = (0x00554698, '?g_pOwnContact@@3PAUsUnitContact@@A')
CEIL = 'imp:msvcr71.dll!ceil'
# ceil(double), cdecl, the result in st0: frndint with the rounding control set to "up"
CEIL_CODE = bytes.fromhex('83ec04' 'd93c24' '668b0424' '80e4f3' '80cc08' '6689442402' 'd96c2402' 'dd442408' 'd9fc'
                          'd92c24' '83c404' 'c3')


def _uc(y, mo, d, h, x, own=True):
    """UpdateClock(force 1) on obj(0) (m_szClock +0x5cc); g_pGame obj(1) -> m_sim +0xd8 obj(2): m_time +0x82c the
    SYSTEMTIME y-mo-d h:17; g_pOwnContact obj(3) (world x +0x40 = x: one hour per 1.8e6 east) or none; ceil runs
    for real; FormatDate / GetString / sprintf stubs."""
    ov = {obj(1) + 0xd8: P(obj(2)), obj(2) + 0x82c: struct.pack('<8H', y, mo, 0, d, h, 17, 0, 0),
          obj(3) + 0x40: struct.pack('<d', x), obj(0) + 0x5cc: bytes(0x80)}
    return regs(ecx=obj(0)), [1] + [0] * 11, ov, {P1.GETSTR: obj(9)}, [
        G_PGAME + (P(obj(1)),), UC_OWN + (P(obj(3) if own else 0),)]


UC_SETS = [(1943, 5, 10, 12, 0.0), (1943, 5, 10, 22, 5.4e6), (1943, 5, 31, 23, 3.6e6), (1943, 12, 31, 23, 1.8e6),
           (1943, 5, 10, 1, -5.4e6), (1944, 3, 1, 0, -1.8e6), (1943, 1, 1, 0, -3.6e6), (1943, 5, 10, 12, 0.0, False)]


def _uc_setup(pair):
    import emucheck
    name_globals(pair, [UC_OWN])
    name_func(pair, 0x00448c30, UC_FD)
    emucheck.INTRINSICS[CEIL] = CEIL_CODE
    emucheck.SILENT.add(CEIL)


def _uc_date(r):
    c = [c['args'][:3] for c in r['calls'] if UC_FD in c['callee']]
    return tuple(a & 0xffff for a in c[0]) if c else None


def _uc_on(pair, f):
    _uc_setup(pair)
    out = []
    for inp, want, what in (((1943, 5, 31, 23, 3.6e6), (1, 6, 1943), '31 May 23:17, two hours east: 1 June'),
                            ((1943, 12, 31, 23, 1.8e6), (1, 1, 1944), '31 December 23:17, one hour east: 1 January 1944'),
                            ((1944, 3, 1, 0, -1.8e6), (29, 2, 1944), '1 March 1944 0:17, one hour west: 29 February (leap year)'),
                            ((1943, 1, 1, 0, -3.6e6), (31, 12, 1942), '1 January 1943, two hours west: 31 December 1942'),
                            ((1943, 5, 10, 12, 0.0), (10, 5, 1943), 'noon at x 0: the same day, as 1.4b')):
        ro, r = run2(pair, f, _uc(*inp), ('FixHudClockDate',))
        out.append(('%s (FormatDate %s; 1.4b %s)' % (what, _uc_date(r), _uc_date(ro)), returned(r) and _uc_date(r) == want))
    return out


bcase('CPageLayout::UpdateClock', 'sh3exe', 0x0047d160, UC_SYM, 'void', 'FixHudClockDate', 'A3-G1-46',
      lambda pair: (_uc_setup(pair), [_uc(*s) for s in UC_SETS])[1], _cleanup(_uc_on, [CEIL]),
      'the HUD clock\'s date follows the local hour across midnight (month and year ends, leap years)',
      follow=[(None, '?StabDaysInMonth@@YAHHH@Z')])


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::InitBoat (KeepPrePatrolPurchases, A3-G1-38)
IB_SYM = '?InitBoat@CPageUboat@@QAEXXZ'
IB_GI = obj(0x200)
IB_LOADED = [0]            # ours: PageUboat.cpp's static s_stabBoatLoaded (set by InitBoatLoaded, the LoadCareer path;
IB_OWN = []                # its address found per build by _ib_setup)
IB_GLOBALS = [(0x005f6040, '?g_subVersion@@3HA'), CMODE]
IB_RESETS = ('ResetCrewSlots@CPageUboat', 'ResetEquipDefaults@CPageUboat', 'ResetGuns@CPageUboat')


def _ib(patrol, loaded):
    """InitBoat on obj(0) (the slot / equipment / picture pointers +0x660.. -> obj(5)); g_pGame obj(1) -> m_sim
    +0xd8 obj(2) -> m_gameInfo +0x83c IB_GI (m_curPatrol +0x1d9b00); type VIIB (g_CampaignMode 0, g_subVersion
    1); ours: s_stabBoatLoaded = loaded; every member called a stub."""
    ov = {obj(0) + 0x660: P(obj(5)) * 0x40, obj(5): bytes(0x200), obj(1) + 0xd8: P(obj(2)), obj(2) + 0x83c: P(IB_GI),
          IB_GI + 0x1d9b00: P(patrol), IB_GI + 0x1d9e64: P(2), IB_GI + 0x236328: bytes(0x40)}
    return regs(ecx=obj(0)), [0] * 12, ov, {}, [G_PGAME + (P(obj(1)),), IB_GLOBALS[0] + (P(1),), IB_GLOBALS[1] + (P(0),),
                                                (None, IB_LOADED[0], bytes([loaded]))]


def _ib_setup(pair):
    from t7cases_fixb_1 import unnamed_static
    IB_LOADED[0] = unnamed_static(pair, '?InitBoatLoaded@CPageUboat@@QAEXXZ')
    IB_OWN[:] = [(IB_LOADED[0], IB_LOADED[0] + 1)]
    name_globals(pair, IB_GLOBALS)
    P3.name_callees3(pair, 0x0045f1f0, IB_SYM)


def _ib_resets(r):
    return [k.split('@')[0] for k in IB_RESETS if any(k in n for c in r['calls'] for n in c['callee'])]


def _ib_on(pair, f):
    _ib_setup(pair)
    out = []
    for patrol, loaded, want, what in ((0, 1, [], 'before patrol 1, the page set up after a LoadCareer: the bought '
                                                   'equipment, guns and crew stations kept'),
                                       (0, 0, ['ResetCrewSlots', 'ResetEquipDefaults', 'ResetGuns'],
                                        'before patrol 1, a new career (not a reload): reset to the year\'s defaults, '
                                        'as 1.4b'),
                                       (2, 1, [], 'after patrol 1: nothing reset, as 1.4b')):
        ro, r = run2(pair, f, _ib(patrol, loaded), ('KeepPrePatrolPurchases',))
        out.append(('%s (resets %s; 1.4b %s)' % (what, _ib_resets(r), _ib_resets(ro)), returned(r) and _ib_resets(r) == want))
    return out


bcase('CPageUboat::InitBoat', 'sh3exe', 0x0045f1f0, IB_SYM, 'void', 'KeepPrePatrolPurchases', 'A3-G1-38',
      lambda pair: (_ib_setup(pair), [_ib(p, l) for p in (0, 1, -1) for l in (0, 1)])[1], _ib_on,
      'purchases made before the first patrol survive reloading the career (no reset to the year\'s defaults)',
      own_reads=IB_OWN,
      partial='InitBoat with s_stabBoatLoaded as InitBoatLoaded sets it; the LoadCareer callers not run')


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::FillTypeList (TowerListHighlight, SH3B-27)
FTL_SYM = '?FillTypeList@CPageUboat@@QAEXXZ'
FTL_GSI_CODE = bytes.fromhex('8b442404c70000000000' '8b442408c70000000000' '8b44240cc700' + P(1941).hex() +
                             '8b442410c70006000000' 'c21000')     # GetStartInfo: campaign 0, version 0, June 1941
FTL_VT = obj(4)


def _ftl(towers, fitted, nothing_bought=1, patrol=0):
    """FillTypeList on obj(0) (m_list +0x62c obj(3), vtable FTL_VT: AddItemID slot 38, SetSelection slot 43;
    m_bNothingBought +0x658); the career (t7cases_fixb's _game, CGameInfo obj(0x30)): m_coningTower +0x1d9e64 =
    fitted, m_curPatrol +0x1d9b00, the 13 tower types +0x1fec2c (0xdc each: idx, year, month 1, one boat
    VIIB (0, 0)) from towers [(idx, year)]; g_subAmmoCfg[0]'s year rows: type 100 + row (part 1's table)."""
    t = bytearray(13 * 0xdc)
    for i in range(13):
        t[i * 0xdc + 4:i * 0xdc + 8] = P(3000)
    for i, (idx, year) in enumerate(towers):
        t[i * 0xdc:i * 0xdc + 0x18] = P(idx) + P(year) + P(1) + P(1) + P(0) + P(0)
    ov, data = _game({0x1d9e64: P(fitted), 0x1d9b00: P(patrol), 0x1fec2c: bytes(t), 0x1fea08: bytes(0x40)})
    ov.update({obj(0) + 0x62c: P(obj(3)), obj(0) + 0x658: bytes([nothing_bought]), obj(3): P(FTL_VT)})
    ov.update(fake_vtable(FTL_VT, 48))
    return regs(ecx=obj(0)), [0] * 12, ov, {P1.FINDROOMCFG: 0}, data + [P1._ammocfg()]


def _ftl_setup(pair):
    import emucheck
    name_func(pair, 0x00457f90, P1.GETSTARTINFO)
    name_func(pair, 0x00458280, P1.FINDROOMCFG)
    emucheck.INTRINSICS[P1.GETSTARTINFO] = FTL_GSI_CODE
    emucheck.SILENT.add(P1.GETSTARTINFO)


FTL_SETS = [([(100, 1939), (101, 1940), (102, 1941)], 100), ([(100, 1939), (101, 1940)], 101),
            ([(100, 1939), (101, 1940)], 101, 0), ([(100, 1939), (101, 1940)], 100, 1, 2), ([(103, 1941)], 103)]


def _ftl_sel(r):
    return [c['args'][0] for c in r['calls'] if slot(FTL_VT, 43) in c['callee']]


def _ftl_on(pair, f):
    _ftl_setup(pair)
    out = []
    for towers, fitted, want, what in (
            ([(100, 1939), (101, 1940), (102, 1941)], 100, [0],
             'a new career with the 1939 tower 100 fitted: only its line 0 highlighted (1.4b also each tower that is '
             'its own year\'s default)'),
            ([(100, 1939), (101, 1940)], 101, [1], 'tower 101 fitted: line 1 only')):
        ro, r = run2(pair, f, _ftl(towers, fitted), ('TowerListHighlight',))
        out.append(('%s (SetSelection %s; 1.4b %s)' % (what, _ftl_sel(r), _ftl_sel(ro)), returned(r) and _ftl_sel(r) == want))
    return out


bcase('CPageUboat::FillTypeList', 'sh3exe', 0x00458370, FTL_SYM, 'void', 'TowerListHighlight', 'SH3B-27',
      lambda pair: (_ftl_setup(pair), [_ftl(*s) for s in FTL_SETS])[1], _cleanup(_ftl_on, [P1.GETSTARTINFO]),
      'at the start of a career the conning tower list highlights the fitted tower',
      pops={FTL_VT + 0x800 + 16 * 38: 4, FTL_VT + 0x800 + 16 * 43: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::InstallEquip (EmblemRenownCheck, SH3B-30)
IE_SYM = '?InstallEquip@CPageUboat@@QAEXXZ'
IE_GETAT = '?GetAt@?$TNodeList@UCUboatEquip@@@@QAEPAUCUboatEquip@@H@Z'
RENOWN = (0x005f5fac, '?g_PlayerRenown@@3MA')
def _ie_getat_only(pair):
    """1.4b's 0x471420 (TNodeList::GetAt, shared by every node list) named IE_GETAT only: other cases give it their
    list's GetAt name (t7cases_fixb_1 LoadTorpedo: UB_GETAT) and the first call fixes the names."""
    pair.orig.pe.names[0x00471420] = {IE_GETAT}
    pair.orig.pe._sorted = None
    pair.orig._ident.pop(0x00471420, None)      # (emucheck caches a callee's names at its first call)


IE_CALLS = [(0x0045ab60, '?MatchTypeName@CPageUboat@@QAEXPAH@Z'), (0x00471420, IE_GETAT),
            (0x0043dd70, '?Ask@CPageMessage@@QAEHPAD0H@Z'), (0x0043dd20, '?ShowOK@CPageMessage@@QAEXPAD0@Z'),
            (0x004ca800, P1.GETSTR), (0x00459740, '?ShowEmblem@CPageUboat@@QAEXH@Z'),
            (0x00445a60, '?AdvanceCareerDays@@YAXH@Z')]


def _ie(g, renown, cost=100.0, typ=1, have=0):
    """InstallEquip on obj(0): m_list +0x62c obj(1) (m_sel +0x110 = g), m_list2 +0x630 obj(2) (m_sel 0); the
    offers of group g (this +0xbe4 + 8 g: count 3); GetAt answers the item obj(6) (m_type +0x54 = typ, name +0xc
    "Wolf"); the career (CGameInfo obj(0x30)): the installed item m_1d9eb8[g] = have, the emblem price
    +0x22c598 and the coating prices m_special[g] = cost; g_PlayerRenown = renown; Ask answers 0 (yes); the
    page's item pointers +0x640.. -> obj(5)."""
    sp = struct.pack('<f', cost)
    ov, data = _game({0x1d9eb8: P(have) * 4, 0x22c598: sp, 0x1d9ec8: bytes(0x40)})
    ov.update({obj(0) + 0x62c: P(obj(1)) + P(obj(2)), obj(0) + 0x640: P(obj(5)) * 0x168,
               obj(0) + 0xbe4: b''.join(P(3) + P(0) for _ in range(4)), obj(1) + 0x110: P(g), obj(2) + 0x110: P(0),
               obj(6) + 0xc: b'Wolf\0', obj(6) + 0x54: P(typ), obj(5): bytes(0x200)})
    return regs(ecx=obj(0)), [0] * 12, ov, {IE_GETAT: obj(6), IE_CALLS[2][1]: 0}, data + [
        RENOWN + (struct.pack('<f', renown),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))]


def _ie_setup(pair):
    """(SH3B-35 moved our m_coatingOffers 8 bytes on, +0xbec: GetAt is a silent intrinsic answering obj(6), its
    `this` not compared, and the offer counts read on either side are own_reads)"""
    import emucheck
    name_globals(pair, [RENOWN])
    _ie_getat_only(pair)
    for va, n in IE_CALLS:
        name_func(pair, va, n)
    emucheck.INTRINSICS[IE_GETAT] = b'\xb8' + P(obj(6)) + b'\xc2\x04\x00'
    emucheck.SILENT.add(IE_GETAT)


def _ie_shown(r):
    return any('ShowEmblem' in n for c in r['calls'] for n in c['callee'])


def _ie_on(pair, f):
    _ie_setup(pair)
    out = []
    for renown, want, what in ((50.0, False, 'renown 50 for a 100 emblem: refused before the emblem is set and shown '
                                'and the career\'s emblem path untouched'),
                               (150.0, True, 'renown 150: the emblem set, shown and paid, as 1.4b')):
        ro, r = run2(pair, f, _ie(2, renown), ('EmblemRenownCheck',))
        path = any(c['args'][:1] == [obj(0x30) + 0x1d9ec8] for c in r['calls'] if 'sprintf' in ''.join(c['callee']))
        out.append(('%s (ShowEmblem %s, path printed %s; 1.4b %s)' % (what, _ie_shown(r), path, _ie_shown(ro)),
                    returned(r) and _ie_shown(r) == want and path == want))
    return out


bcase('CPageUboat::InstallEquip', 'sh3exe', 0x0045afb0, IE_SYM, 'void', 'EmblemRenownCheck', 'SH3B-30',
      lambda pair: (_ie_setup(pair), [_ie(g, r) for g in (0, 2) for r in (50.0, 150.0)] + [_ie(2, 150.0, 100.0, 1, 1)])[1],
      _cleanup(_ie_on, [IE_GETAT]),
      'an emblem the player cannot pay for is not set (1.4b set and showed it, then refused the purchase)',
      own_reads=[(obj(0) + 0xbe4, obj(0) + 0xc04)])


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::InstallGun (FlakPairRenownCheck, SH3B-29)
IG_SYM = '?InstallGun@CPageUboat@@QAEXXZ'
IG_FSS = '?FindSelectedSlot@CPageUboat@@QAEHXZ'


def _ig(slot, renown, guns3=-1, cost=60.0, cls=2):
    """InstallGun on obj(0): m_list +0x62c obj(1) (m_sel +0x110 = gun class cls), m_list2 +0x630 obj(2) (m_sel 0);
    the class's offers (this +0x678 + 8 cls: count 2); GetAt answers the gun obj(6) (type +0x54 = 5);
    FindSelectedSlot answers slot; the career (CGameInfo obj(0x30)): m_guns[0..6] +0x1d9e68 (all -1, [3] = guns3),
    gun 5's price m_ammoTypes[5] +0x1ff92c + 5 * 0x20 = cost; g_PlayerRenown = renown; Ask answers 0 (yes)."""
    guns = [M] * 7
    guns[3] = guns3 & M
    ov, data = _game({0x1d9e68: b''.join(P(g) for g in guns), 0x1ff92c + 5 * 0x20: struct.pack('<f', cost),
                      0x1ffaf4: bytes(0x2000)})
    ov.update({obj(0) + 0x62c: P(obj(1)) + P(obj(2)), obj(0) + 0x65c: P(obj(5)) * 7, obj(0) + 0x678: (P(2) + P(0)) * 3,
               obj(0) + 0x690: P(obj(5)) * 8, obj(0) + 0xa80: P(obj(5)) * 8, obj(1) + 0x110: P(cls), obj(2) + 0x110: P(0),
               obj(6) + 0x54: P(5), obj(5): bytes(0x200)})
    return regs(ecx=obj(0)), [0] * 12, ov, {IE_GETAT: obj(6), IG_FSS: slot & M, IE_CALLS[2][1]: 0}, data + [
        RENOWN + (struct.pack('<f', renown),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7))),
        CMODE + (P(0),)]


def _ig_setup(pair):
    name_globals(pair, [RENOWN, CMODE])
    _ie_getat_only(pair)
    for va, n in IE_CALLS + [(0x00457420, IG_FSS), (0x0045a960, '?MatchClassName@CPageUboat@@QAEXPAH@Z')]:
        name_func(pair, va, n)
    P3.name_callees3(pair, 0x0045ac10, IG_SYM)


def _ig_bought(r):
    return wint(r, obj(0x30) + 0x1d9e68 + 8) == 5


def _ig_on(pair, f):
    _ig_setup(pair)
    out = []
    for renown, g3, want, what in ((100.0, -1, False, 'a 60-renown flak gun for slot 2 (paired with slot 3) with 100 renown: '
                                    'refused (two guns cost 120)'),
                                   (130.0, -1, True, '130 renown: bought for both slots, as 1.4b'),
                                   (100.0, -100, True, 'no slot 3 on this tower (-100): one gun, 100 renown is enough, as 1.4b')):
        ro, r = run2(pair, f, _ig(2, renown, g3), ('FlakPairRenownCheck',))
        out.append(('%s (bought %s; 1.4b %s)' % (what, _ig_bought(r), _ig_bought(ro)), returned(r) and _ig_bought(r) == want))
    return out


bcase('CPageUboat::InstallGun', 'sh3exe', 0x0045ac10, IG_SYM, 'void', 'FlakPairRenownCheck', 'SH3B-29',
      lambda pair: (_ig_setup(pair), [_ig(s, r, g3) for s in (2, 4) for r in (50.0, 100.0, 130.0) for g3 in (-1, -100)])[1],
      _ig_on, 'a flak gun paired onto slots 2 and 3 is refused unless the player can pay for both')


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::BuyEquip (SnorkelRefitTime, SH3B-32)
BE_SYM = '?BuyEquip@CPageUboat@@QAEXXZ'
BE_EQ = 0x2029b0        # CGameInfo m_equip[g] (0x3708 each): m_daysSpent +4, m_nameIdx[0] +8, m_renown[] +0x788
STRCMP = 'imp:msvcr71.dll!strcmp'
STRCMP_CODE = bytes.fromhex('8b4c24048b54240833c08a018a2238e0750a84c07406414241ebeeeb0119c0' '1bc0' '83c801' '84c0' 'c3')


def _be_items(names):
    """the group-0 offers: the items are the list nodes obj(20 + k) (next +4, name +0xc, type +0x54 = 10 + k)"""
    ov = {}
    for k, n in enumerate(names):
        ov[obj(20 + k)] = P(0) + P(obj(21 + k) if k + 1 < len(names) else 0)
        ov[obj(20 + k) + 0xc] = n + b'\0'
        ov[obj(20 + k) + 0x54] = P(10 + k)
    return ov


def _be(g, names, renown=100.0):
    """BuyEquip on obj(0): m_list +0x62c obj(1) (m_sel +0x110 = g), m_list2 +0x630 obj(2) (m_sel 0); m_equipOffers[0]
    +0xbac (count, head -> the nodes of _be_items); Ask answers 0 (yes); GetString answers "Schnorchel" (0x4ee and
    every id); GetAt (group g != 7) answers the first item; the career: m_upgrades +0x1d9e90 all -1, every group's
    m_nameIdx[0] 10, its prices 5, m_daysSpent 3 + g (group 7, past the 7 groups: 99); g_PlayerRenown = renown."""
    gi = {0x1d9e90: P(M) * 8}
    for k in range(8):
        gi[BE_EQ + k * 0x3708 + 4] = P(99 if k == 7 else 3 + k) + P(10)
        gi[BE_EQ + k * 0x3708 + 0x788] = struct.pack('<4f', 5, 5, 5, 5)
    ov, data = _game(gi)
    ov.update({obj(0) + 0x62c: P(obj(1)) + P(obj(2)), obj(0) + 0xbac: P(len(names)) + P(obj(20)) + (P(3) + P(0)) * 7,
               obj(0) + 0xbf4: bytes(0x40),
               obj(1) + 0x110: P(g), obj(2) + 0x110: P(0), obj(9): b'Schnorchel\0'})
    ov.update(_be_items(names))
    return regs(ecx=obj(0)), [0] * 12, ov, {IE_GETAT: obj(20), IE_CALLS[2][1]: 0, P1.GETSTR: obj(9)}, data + [
        RENOWN + (struct.pack('<f', renown),), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A', P(obj(7)))]


BE_NAMES = [b'Radar', b'Schnorchel', b'Other']


def _be_setup(pair):
    import emucheck
    name_globals(pair, [RENOWN])
    _ie_getat_only(pair)
    for va, n in IE_CALLS + [(0x0045aab0, '?MatchUboatName@CPageUboat@@QAEXPAH@Z'),
                             (0x00457e50, '?SetEquip@CPageUboat@@QAEXHPAUCUboatEquip@@@Z'),
                             (0x0045df60, '?FillEquipGroup@CPageUboat@@QAEXH@Z')]:
        name_func(pair, va, n)
    emucheck.INTRINSICS[STRCMP] = STRCMP_CODE
    emucheck.SILENT.add(STRCMP)


def _be_bought(r):
    se = [c['args'][:2] for c in r['calls'] if any('SetEquip@CPageUboat' in n for n in c['callee'])]
    days = [c['args'][0] for c in r['calls'] if any('AdvanceCareerDays' in n for n in c['callee'])]
    return (se[0][0], (se[0][1] - obj(20)) // (obj(21) - obj(20)) if se[0][1] else None) if se else None, days


def _be_on(pair, f):
    _be_setup(pair)
    out = []
    for g, names, want, what in ((7, BE_NAMES, ((7, 1), [3]), 'the snorkel (group 7) bought: the snorkel item found by '
                                  'name (item 1), the refit days of group 0 (3; 1.4b: item 2 and group "7"\'s days)'),
                                 (7, [b'Radar', b'Other', b'Schnorchel'], ((7, 2), [3]), 'the snorkel as item 2: the '
                                  'same item as 1.4b, group 0\'s days'),
                                 (2, BE_NAMES, ((2, 0), [5]), 'group 2: unchanged (its own days 5)')):
        ro, r = run2(pair, f, _be(g, names), ('SnorkelRefitTime',))
        out.append(('%s (SetEquip / days %s; 1.4b %s)' % (what, _be_bought(r), _be_bought(ro)), returned(r) and _be_bought(r) == want))
    return out


bcase('CPageUboat::BuyEquip', 'sh3exe', 0x0045e380, BE_SYM, 'void', 'SnorkelRefitTime', 'SH3B-32',
      # (off: refused purchases only; a purchase clears m_bTowerBought, which SH3B-35 moved 8 bytes on in our page)
      lambda pair: (_be_setup(pair), [_be(g, n, 1.0) for g in (7, 2, 0) for n in (BE_NAMES, [b'A', b'B', b'C'])])[1],
      _cleanup(_be_on, [STRCMP]),
      'the snorkel purchase takes the snorkel item and the refit days of group 0, where it lives (1.4b: the third '
      'item and a read past the 7 groups)',
      follow=[(None, '?Get@?$TNodeList@UCUboatEquip@@@@QAEPAUCUboatEquip@@H@Z')])     # (inline in 1.4b)


# --------------------------------------------------------------------------- sh3.exe: CPeriscopeView::DrawTargetMarker (FixScopeTargetPointer, A3-G2-14)
DTM_SYM = '?DrawTargetMarker@CPeriscopeView@@QAEXPAX@Z'
DTM_VIT = 'imp:Kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z'
DTM_PTV = 'imp:Kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z'
DTM_DRAW = '?DrawMarker@@YAXPAUsCamera@@MMMIH_N@Z'
# VectorInverseTransform(v, m, t): v = the 3 floats at obj(12); ProjectToViewport(out, v): out = obj(13)[0..1],
# answers the byte at obj(13) + 8
DTM_VIT_CODE = bytes.fromhex('8b442404' '8b0d') + P(obj(12)) + bytes.fromhex('8908' '8b0d') + P(obj(12) + 4) + \
    bytes.fromhex('894804' '8b0d') + P(obj(12) + 8) + bytes.fromhex('894808' 'c3')
DTM_PTV_CODE = bytes.fromhex('8b442404' '8b0d') + P(obj(13)) + bytes.fromhex('8908' '8b0d') + P(obj(13) + 4) + \
    bytes.fromhex('894804' '0fb605') + P(obj(13) + 8) + bytes.fromhex('c20800')


DTM_MOD = ('?Mod_ViewEnterLayout@@YAXPAX@Z', '?Mod_UiResume@@YAXPAX@Z')


def _dtm(v, out, ok, angle=20.0):
    """DrawTargetMarker(cam obj(10)) on the view obj(0) (viewport centre m_cx +4 = 500, half width m_hw +8 = 300,
    m_cy +0xc 300, m_hh +0x10 200: the viewport 200 .. 800 of the screen); g_pSubWeapon obj(1) -> TDC obj(2) (fire
    angle +0x9c); the source contact obj(4) (m_pSubObj +0xf8 obj(5) -> +0x2c obj(6) -> +0x28 obj(7)); the camera
    manager g_pGame obj(3) +0xe4 obj(8) (vtable obj(9), Query slot 3 a stub); the contact in camera space v, its
    projection out (relative to the viewport) and whether it projects (ok)."""
    ov = {obj(0) + 4: struct.pack('<4f', 500, 300, 300, 200), obj(1): P(obj(2)), obj(2) + 0x9c: struct.pack('<f', angle),
          obj(4) + 0xf8: P(obj(5)), obj(5) + 0x2c: P(obj(6)), obj(6) + 0x28: P(obj(7)), obj(3) + 0xe4: P(obj(8)),
          obj(8): P(obj(9)), obj(12): struct.pack('<3f', *v), obj(13): struct.pack('<2f', *out) + bytes([ok])}
    ov.update(fake_vtable(obj(9), 8))
    return regs(ecx=obj(0)), [obj(10)] + [0] * 11, ov, {}, [
        SUBWEAPON + (P(obj(1)),), G_PGAME + (P(obj(3)),), PV_GLOBALS[0] + (P(obj(4)),), PV_GLOBALS[1] + (b'\0',)]


def _dtm_setup(pair):
    import emucheck
    name_globals(pair, PV_GLOBALS)
    name_func(pair, 0x00446c50, DTM_DRAW)
    name_func(pair, 0x004b0e70, '?Sign@@YAHM@Z')
    emucheck.INTRINSICS[DTM_VIT] = DTM_VIT_CODE
    emucheck.INTRINSICS[DTM_PTV] = DTM_PTV_CODE
    emucheck.SILENT.update((DTM_VIT, DTM_PTV))
    for k in DTM_MOD:       # (our build's mod hooks around the camera's layout: no-ops)
        emucheck.INTRINSICS[k] = b'\xc3'
        emucheck.SILENT.add(k)


DTM_SETS = [((1, 2, 3), (300, 150), 1), ((1, 2, 3), (300, 250), 1), ((5, -3, 1), (0, 0), 0), ((-5, 3, 1), (0, 0), 0),
            ((1, 1, 1), (100, 50), 1), ((1, 1, 1), (700, 50), 1), ((1, 1, 1), (900, 50), 1), ((1, 1, 1), (-50, 50), 1)]


def _dtm_draw(r):
    c = [c['args'] for c in r['calls'] if DTM_DRAW in c['callee']]
    return (round(struct.unpack('<f', P(c[0][1]))[0], 1), c[0][5]) if c else None


def _dtm_on(pair, f):
    _dtm_setup(pair)
    out = []
    for inp, want, what in ((((5, -3, 1), (0, 0), 0), (801.0, 1), 'a contact behind the scope, to the right (camera x +5, '
                              'y -3): the pointer at the right edge, pointing right (1.4b took the side from y)'),
                             (((1, 1, 1), (100, 50), 1), (300.0, 3), 'a contact in view at 100 px of the viewport (which '
                              'starts at x 200): the marker on it (1.4b compared with the absolute edge: a left pointer)'),
                             (((1, 1, 1), (700, 50), 1), (801.0, 1), 'a contact past the right edge (700 of 600 px): the '
                              'right pointer at the right edge + 1 (1.4b drew it in view at 900)'),
                             (((1, 1, 1), (-50, 50), 1), (199.0, 0), 'past the left edge: the left pointer at the left '
                              'edge - 1, as 1.4b')):
        ro, r = run2(pair, f, _dtm(*inp), ('FixScopeTargetPointer',))
        out.append(('%s ((x, dir) %s; 1.4b %s)' % (what, _dtm_draw(r), _dtm_draw(ro)), returned(r) and _dtm_draw(r) == want))
    return out


bcase('CPeriscopeView::DrawTargetMarker', 'sh3exe', 0x004b14c0, DTM_SYM, 'void', 'FixScopeTargetPointer', 'A3-G2-14',
      lambda pair: (_dtm_setup(pair), [_dtm(*s) for s in DTM_SETS])[1], _cleanup(_dtm_on, [DTM_VIT, DTM_PTV] + list(DTM_MOD)),
      'the periscope\'s target pointer takes the contact\'s side and the viewport edges correctly (also for a '
      'viewport that does not start at x 0)',
      pops={obj(9) + 0x800 + 16 * 3: 12}, follow=[(0x004b0e70, '?Sign@@YAHM@Z')])


# --------------------------------------------------------------------------- sh3controllers: WaterReflection::AfterRender (FixReflectionClipRestore, COL-78)
WR_SYM = '?AfterRender@WaterReflection@@UAEXPAUsCamera@@PAUTransform3D@@_N@Z'
WR_STATE = (0x1001f9a0, '?g_nWaterState@@3IA')


def _wr(state, n=3, saved=None):
    """AfterRender(cam, tr, 1) on the controller obj(0): target +0x2c obj(1) -> geometry +0x28 obj(2) (numMaterials
    +0x34 = n, materials +0x5c -> obj(3): obj(10 + i), alpha test +0xa7 = 1, textures[2] +0x58 = 0x77); ours only:
    m_pSaved +0x70 -> obj(4) [(texture, alpha test)] (saved by BeforeRender) and m_nSaved +0x74; g_nWaterState."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(1) + 0x28: P(obj(2)), obj(2) + 0x34: P(n), obj(2) + 0x5c: P(obj(3)),
          obj(3): b''.join(P(obj(10 + i)) for i in range(n))}
    for i in range(n):
        ov[obj(10 + i) + 0x58] = P(0x77)
        ov[obj(10 + i) + 0xa7] = b'\x01'
    if saved is not None:
        ov[obj(0) + 0x70] = P(obj(4)) + P(len(saved)) + b'\x01'
        ov[obj(4)] = b''.join(P(t) + bytes([a, 0, 0, 0]) for t, a in saved)
    return regs(ecx=obj(0)), [obj(5), obj(6), 1] + [0] * 9, ov, {}, [WR_STATE + (P(state),)]


def _wr_mats(r):
    return [(wint(r, obj(10 + i) + 0x58), (written(r, obj(10 + i) + 0xa7, 1) or b'?')[0]) for i in range(3)]


def _wr_on(pair, f):
    name_globals(pair, [WR_STATE])
    ro, r = run2(pair, f, _wr(2, 3, [(0, 0), (obj(7), 1), (0, 1)]), ('FixReflectionClipRestore',))
    ro2, r2 = run2(pair, f, _wr(2, 3, None), ('FixReflectionClipRestore',))
    return [('material 1 had the ClipPlane texture (and alpha test) in stage 2 before BeforeRender: given back; '
             'materials 0 and 2 cleared as 1.4b (%s; 1.4b %s)' % (_wr_mats(r), _wr_mats(ro)),
             returned(r) and _wr_mats(r) == [(0, 0), (obj(7), 1), (0, 0)] and wint(r, obj(0) + 0x78) is None and
             (written(r, obj(0) + 0x78, 1) == b'\x00')),
            ('nothing saved (no BeforeRender): every material cleared, as 1.4b (%s)' % _wr_mats(r2),
             returned(r2) and _wr_mats(r2) == _wr_mats(ro2) == [(0, 0)] * 3)]


bcase('WaterReflection::AfterRender', 'sh3controllers', 0x10013380, WR_SYM, 'void', 'FixReflectionClipRestore', 'COL-78',
      lambda pair: (name_globals(pair, [WR_STATE]), [_wr(s, n) for s in (0, 1, 2, 3) for n in (0, 3)])[1], _wr_on,
      'a material whose reflection stage held a ClipPlane texture gets it back after the reflection pass',
      partial='AfterRender with BeforeRender\'s saved stage-2 list given; BeforeRender (which saves it) not run')


# --------------------------------------------------------------------------- kernel: PresentFrame (FixDeviceResetRetry, KRN-70)
def name_by_lockstep(pair, ova, sym, nbytes):
    """1.4b's statics of ova get our names: the two functions' first nbytes, instruction by instruction (the same
    code up to its addresses), each absolute address operand (memory or immediate) in our image's data paired with
    1.4b's (by our symbol containing it, 1.4b's base = its address - the same offset)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True

    def ops(side, va):
        b = side.image_bytes[va - side.lo:va - side.lo + nbytes]
        out = []
        for i in md.disasm(b, va):
            vals = []
            for op in i.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                    vals.append(op.mem.disp & 0xffffffff)
                elif op.type == capstone.x86.X86_OP_IMM:
                    vals.append(op.imm & 0xffffffff)
            out.append((i.mnemonic, vals))
        return out
    for (mo, vo), (mn, vn) in zip(ops(pair.orig, ova), ops(pair.new, pair.new.by_name[sym])):
        if mo != mn or len(vo) != len(vn):
            break
        for a, b in zip(vo, vn):
            if a != b and pair.new.in_image(b) and pair.orig.in_image(a):
                names, d = pair.new.pe.containing(b)
                if names and not any(n.startswith('?') and n.endswith('Z') for n in names):     # (data, not code)
                    name_func(pair, a - d, sorted(names)[0])


PF_SYM = '?PresentFrame@@YAIXZ'
PF_DEV = (0x100775a4, '?pD3DDevice@@3PAUIDirect3DDevice9@@A')
PF_TCL = obj(20)        # TestCooperativeLevel's answers: count, then the values
PF_TICK = obj(21)
GETTICK = 'imp:KERNEL32.dll!GetTickCount'
DEVLOST, NOTRESET, INTERNAL = 0x88760868, 0x88760869, 0x88760827


def _pf(tcl, reset=0, in_scene=0):
    """PresentFrame: pD3DDevice obj(1), its vtable obj(2) (TestCooperativeLevel slot 3: code at obj(3) answering
    tcl[0], tcl[1], ... then the last again; Present slot 17 and EndScene slot 42 stubs); ResetDevice answers
    reset; GetMessageA 1, PeekMessageA 0 (no message); GetTickCount +4 s per call (ours, the fix's retries)."""
    seq = list(tcl) + [tcl[-1]] * 40
    code = b'\x8b\x0d' + P(PF_TCL) + b'\x8b\x04\x8d' + P(PF_TCL + 4) + b'\x41\x89\x0d' + P(PF_TCL) + b'\xc2\x04\x00'
    vt = bytearray(fake_vtable(obj(2), 64)[obj(2)])
    vt[12:16] = P(obj(3))
    ov = {obj(1): P(obj(2)), obj(2): bytes(vt), obj(3): code, PF_TCL: P(0) + b''.join(P(v) for v in seq),
          PF_TICK: P(1000000)}
    return regs(), [0] * 12, ov, {'?ResetDevice@@YAHXZ': reset, 'imp:USER32.dll!GetMessageA': 1,
                                  'imp:USER32.dll!PeekMessageA': 0}, [PF_DEV + (P(obj(1)),)]


def _pf_setup(pair):
    import emucheck
    name_by_lockstep(pair, 0x100115c0, PF_SYM, 0xd0)
    name_globals(pair, [PF_DEV])
    name_func(pair, 0x10011350, '?ResetDevice@@YAHXZ')
    pair.follow_code([(obj(3), obj(3) + 0x40)])
    emucheck.INTRINSICS[GETTICK] = b'\xa1' + P(PF_TICK) + b'\x05' + P(4000) + b'\xa3' + P(PF_TICK) + b'\xc3'
    emucheck.SILENT.add(GETTICK)


PF_SETS = [([0], 0), ([DEVLOST, DEVLOST, 0], 0), ([NOTRESET], 0), ([NOTRESET], 2), ([INTERNAL], 0),
           ([DEVLOST, NOTRESET], 2), ([0], 0, 1)]


def _pf_on(pair, f):
    _pf_setup(pair)
    out = []
    for inp, want, what in ((([NOTRESET], 0), 3, 'the device cannot be reset (every Reset fails): retried for 10 s, then 3 '
                              '(the game closes normally; 1.4b returned 0 and ran on with a broken device)'),
                             (([NOTRESET, NOTRESET, 0], 0), 1, 'the device recovers by itself during the retries: 1'),
                             (([INTERNAL], 0), 3, 'D3DERR_DRIVERINTERNALERROR: 3 at once'),
                             (([NOTRESET], 2), 2, 'a successful reset: 2, the refresh, as 1.4b'),
                             (([DEVLOST, DEVLOST, 0], 0), 1, 'lost, then back: 1, as 1.4b')):
        ro, r = run2(pair, f, _pf(*inp), ('FixDeviceResetRetry',))
        out.append(('%s (returns %s; 1.4b %s)' % (what, r.get('ret', r['regs']['eax']) if r.get('outcome') == 'return' else r['outcome'],
                                                  ro['regs']['eax'] if ro.get('outcome') == 'return' else ro['outcome']),
                    returned(r) and r['regs']['eax'] == want))
    return out


bcase('PresentFrame', 'kernel', 0x100115c0, PF_SYM, 'int', 'FixDeviceResetRetry', 'KRN-70',
      lambda pair: (_pf_setup(pair), [_pf(*s) for s in PF_SETS])[1], _cleanup(_pf_on, [GETTICK]),
      'a Direct3D device that cannot be reset is retried for 10 s, then the frame returns 3 (the game closes); a '
      'WM_QUIT while lost ends the wait',
      follow=[(None, '?RecoverDevice@@YAIXZ')],
      pops={obj(2) + 0x800 + 16 * 17: 20, obj(2) + 0x800 + 16 * 42: 4}, partial='PresentFrame / RecoverDevice; WinMain\'s handling of 3 not run')


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::IsAreaVisible (FixShallowWaterLookAhead, MIS-73)
IAV_SYM = '?IsAreaVisible@CSubTargeting@@QAE_NPAUsUnitContact@@M@Z'
FASTSIN, FASTCOS = 'imp:Kernel.dll!?fastsin@@YAMM@Z', 'imp:Kernel.dll!?fastcos@@YAMM@Z'
IAV_LOG = obj(30)


def _iav_corners():
    """GetCorners(x, z, &h0..&h3) (thiscall, 32 bytes of arguments): (x, z) appended to IAV_LOG (count at +0, the
    doubles from +8, 16 bytes each), every height -1000 m (deep water: the scan goes on to its end)."""
    L = IAV_LOG
    code = (b'\x8b\x0d' + P(L) + b'\x8b\xd1\xc1\xe2\x04' + b'\xdd\x44\x24\x04' + b'\xdd\x9a' + P(L + 8) +
            b'\xdd\x44\x24\x0c' + b'\xdd\x9a' + P(L + 16) + b'\x41\x89\x0d' + P(L))
    for off in (0x14, 0x18, 0x1c, 0x20):
        code += b'\x8b\x44\x24' + bytes([off]) + b'\xc7\x00' + P(f32_(-1000.0))
    return code + b'\xc2\x20\x00'


def _iav(heading, vel, rng=100.0, y=-30.0):
    """IsAreaVisible(contact obj(5), rng) on obj(0): m_pScene +0xc obj(1) -> tiles +8 obj(2) (vtable obj(3): GetCorners
    slot 2 the logger at obj(4)); the contact at x 1000, z 2000, depth y, heading +0x64, velocity m_dir +0x58."""
    vt = bytearray(fake_vtable(obj(3), 8)[obj(3)])
    vt[8:12] = P(obj(4))
    ov = {obj(0) + 0xc: P(obj(1)), obj(1) + 8: P(obj(2)), obj(2): P(obj(3)), obj(3): bytes(vt), obj(4): _iav_corners(),
          obj(5) + 0x40: struct.pack('<ddf', 1000.0, 2000.0, y), obj(5) + 0x58: struct.pack('<4f', *vel, heading),
          IAV_LOG: bytes(0x400)}
    return regs(ecx=obj(0)), [obj(5), f32_(rng)] + [0] * 10, ov


def _iav_setup(pair):
    import emucheck
    pair.follow_code([(obj(4), obj(4) + 0x80)])
    emucheck.INTRINSICS[FASTSIN] = bytes.fromhex('d9442404d9fec3')
    emucheck.INTRINSICS[FASTCOS] = bytes.fromhex('d9442404d9ffc3')
    emucheck.SILENT.update((FASTSIN, FASTCOS))


def _iav_pts(r):
    n = wint(r, IAV_LOG) or 0
    pts = []
    for k in range(n):
        x = written(r, IAV_LOG + 8 + 16 * k, 8)
        z = written(r, IAV_LOG + 16 + 16 * k, 8)
        pts.append((round(struct.unpack('<d', x)[0]), round(struct.unpack('<d', z)[0])) if x and z else None)
    return pts


IAV_SETS = [(90.0, (5.0, 0.0, 0.0)), (0.0, (0.0, 0.0, 5.0)), (180.0, (0.0, 0.0, -5.0)), (45.0, (3.0, 0.0, 3.0)),
            (270.0, (-8.0, 0.0, 0.0), 50.0)]


def _iav_on(pair, f):
    _iav_setup(pair)
    out = []
    for inp, want, what in (((90.0, (5.0, 0.0, 0.0)), [(1000 + 200 * k, 2000) for k in range(4)],
                             'heading east at 5 m/s, 100 s: the bottom sampled east, 0 .. 600 m (1.4b: west, 0 .. 200 m, '
                             'from the northward speed 0)'),
                            ((180.0, (0.0, 0.0, -5.0)), [(1000, 2000 - 200 * k) for k in range(4)],
                             'heading south at 5 m/s: sampled south, 0 .. 600 m')):
        ro, r = run2(pair, f, _iav(*inp), ('FixShallowWaterLookAhead',))
        out.append(('%s (%s; 1.4b %s)' % (what, _iav_pts(r), _iav_pts(ro)), returned(r) and _iav_pts(r) == want))
    return out


bcase('CSubTargeting::IsAreaVisible', 'sh3exe', 0x004b49e0, IAV_SYM, 'bool', 'FixShallowWaterLookAhead', 'MIS-73',
      lambda pair: (_iav_setup(pair), [_iav(*s) for s in IAV_SETS])[1], _cleanup(_iav_on, [FASTSIN, FASTCOS]),
      'the shallow-water test looks ahead along the contact\'s heading, as far as its speed reaches in the given time')


# --------------------------------------------------------------------------- sh3.exe: CMisUnitsConfig::SetupGroup (FixAIAfterLoad, AI-01)
SG_SYM = '?SetupGroup@CMisUnitsConfig@@QAEXPAVCUnitGroup@@@Z'
SG_SWEEP = 'Sweep@FullHSweep@utl'
SG_GRC = 'imp:Kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'


def _sg(mode, n=3):
    """SetupGroup(group obj(1)) on obj(0) (m_pPlayerUnit +0x88 = obj(6)): the group's units +0x28 -> obj(2) (count
    +0x2c = n): obj(5 + k) (m_pObject +0xbc = obj(15 + k)), the leader +0x34 obj(5); ours: "Multiplayer.Master"
    (GetRuntimeClass answers obj(10) -> slot 5 obj(11) -> slot 3 obj(12) -> GetMode slot 31 = mode); SetupUnit, CopyWPOnAllUnits and utl::FullHSweep::Sweep stubs."""
    ov = {obj(0) + 0x88: P(obj(6)), obj(1) + 0x28: P(obj(2)) + P(n) + P(0) + P(obj(5)),
          obj(2): b''.join(P(obj(5 + k)) for k in range(n)), obj(10): P(obj(20)), obj(11): P(obj(21)), obj(12): P(obj(22))}
    for k in range(n):
        ov[obj(5 + k) + 0xbc] = P(obj(15 + k))
    for v in (20, 21, 22):
        ov.update(fake_vtable(obj(v), 32))
    return regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {SG_GRC: obj(10), slot(obj(20), 5): obj(11),
                                                       slot(obj(21), 3): obj(12), slot(obj(22), 31): mode}


def _sg_setup(pair):
    name_func(pair, 0x004ba530, '?SetupUnit@CMisUnitsConfig@@QAEXPAVCUnit@@@Z')


def _sg_swept(r):
    return [(c['args'][0] - obj(15)) // (obj(16) - obj(15)) for c in r['calls'] if any(SG_SWEEP in n for n in c['callee'])]


def _sg_on(pair, f):
    _sg_setup(pair)
    out = []
    for mode, n, want, what in ((3, 3, [2], 'a save loading (mode 3), three ships (the leader, the player\'s, one more): '
                                 'the third asked to shift its copied waypoints again (SIMMSG_AI_RESHIFT)'),
                                (3, 5, [2, 3, 4], 'five ships: the three followers'),
                                (2, 3, [], 'a server (mode 2), not loading: nothing, as 1.4b')):
        ro, r = run2(pair, f, _sg(mode, n), ('FixAIAfterLoad',))
        out.append(('%s (swept %s)' % (what, _sg_swept(r)), returned(r) and _sg_swept(r) == want))
    return out


bcase('CMisUnitsConfig::SetupGroup', 'sh3exe', 0x004ba610, SG_SYM, 'void', 'FixAIAfterLoad', 'AI-01',
      lambda pair: (_sg_setup(pair), [_sg(m, n) for m in (3, 2) for n in (0, 1, 3)])[1], _sg_on,
      'after loading a save, the escort ships shift their copied waypoints again (they sailed in one line)',
      pops={obj(20) + 0x800 + 16 * 5: 12, obj(21) + 0x800 + 16 * 3: 12},
      partial='SetupGroup (the message sent); cmdr_AIShip::Init / Message (SH3Sim, the reshift itself) not run')


# --------------------------------------------------------------------------- sh3.exe: CSubTargeting::PickContact (FixGunLockKeepsType, MIS-62)
PC2_SYM = '?PickContact@CSubTargeting@@QAEPAVCUnit@@PAUsCamera@@_N1@Z'
PC2_GLOBALS = [(0x00554a88, '?g_pSim@@3PAVCGameSim@@A'), (0x00554a8c, '?g_StartDate@@3U_SYSTEMTIME@@A'),
               (0x005547e8, '?g_pHighlighted@@3PAUsUnitContact@@A'), RU_GLOBALS[0]]
PC2_CALLS = [(0x00467360, '?IsOrdnanceType@@YA_NH@Z'), (0x004b3fe0, '?RayBoxDistance@@YAMPAM00@Z'),
             (0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z'), (0x004b3710, RU_UPD)]


def _pc2(typ, side, track=1):
    """PickContact(cam obj(10), track, normalize 1) on obj(0): m_pSelection +4 obj(1) -> m_pView +4 obj(2) (vtable
    obj(3): Get45988 slot 20 answers the list element obj(4): its unit commander +0xc obj(5) (m_pRecord +0xa4 the
    unit obj(6), motion +0x84 obj(7)), no next); the unit: type +0x4c, class / name / country +0x54 / +0x58 / +0x50
    ("Typ" / "Nam" / "Ger"), side +0x5c, m_pObject +0xbc obj(8) (geometry +0x28 obj(9)); the camera 10 m up
    (world.t +0x90); RayBoxDistance a stub (some distance), IsOrdnanceType 0; g_pSim obj(11), g_pContactsMgr
    obj(12)."""
    ov = {obj(0) + 4: P(obj(1)), obj(1) + 4: P(obj(2)), obj(2): P(obj(3)), obj(4) + 4: P(0) + bytes(4) + P(obj(5)),
          obj(5) + 0x84: P(obj(7)), obj(5) + 0xa4: P(obj(6)), obj(6) + 0x4c: P(typ) + P(obj(13) + 2) + P(obj(13)) +
          P(obj(13) + 1) + P(side), obj(6) + 0x78: P(f32_(90.0)) + P(f32_(12.0)), obj(6) + 0xbc: P(obj(8)),
          obj(13): b'GTypNam\0', obj(8) + 0x28: P(obj(9)), obj(10) + 0x90: struct.pack('<3f', 5.0, 10.0, 7.0)}
    ov.update(fake_vtable(obj(3), 32))
    return regs(ecx=obj(0)), [obj(10), track, 1] + [0] * 9, ov, {slot(obj(3), 20): obj(4), PC2_CALLS[0][1]: 0}, [
        PC2_GLOBALS[0] + (P(obj(11)),), PC2_GLOBALS[3] + (P(obj(12)),)]


def _pc2_setup(pair):
    name_globals(pair, PC2_GLOBALS)
    for va, n in PC2_CALLS:
        name_func(pair, va, n)


def _pc2_ts(r):
    c = [c['args'] for c in r['calls'] if RU_UPD in c['callee']]
    return (c[0][7] & M, c[0][8] & M) if c else None


def _pc2_on(pair, f):
    _pc2_setup(pair)
    out = []
    for typ, side, what in ((301, 1, 'an aircraft (type 301, side 1) locked through the view: reported with its type '
                             'and side (1.4b: -1 / -1 as identified, so the aircraft went to the deck gun)'),
                            (5, 2, 'a ship (type 5, side 2): type 5, side 2')):
        ro, r = run2(pair, f, _pc2(typ, side), ('FixGunLockKeepsType',))
        out.append(('%s (%s; 1.4b %s)' % (what, _pc2_ts(r), _pc2_ts(ro)), returned(r) and _pc2_ts(r) == (typ, side)))
    return out


bcase('CSubTargeting::PickContact', 'sh3exe', 0x004b4ce0, PC2_SYM, 'ptr', 'FixGunLockKeepsType', 'MIS-62',
      lambda pair: (_pc2_setup(pair), [_pc2(t, s, tr) for t, s in ((301, 1), (5, 2), (0x69, 0)) for tr in (0, 1)])[1],
      _pc2_on, 'a contact locked through the gun view keeps its type and side (an aircraft stays with the AA guns)',
      pops={obj(3) + 0x800 + 16 * 20: 0})


# --------------------------------------------------------------------------- sh3sim: cmdr_AIFight::Engage (FixStarShellFlareCheck, SIM-07)
EN_SYM = '?Engage@cmdr_AIFight@@QAE_NPAMMM@Z'
EN_SIMMAN = (0x1004497c, '?s_pSimMan@CSimController@@2PAV_SimMan@@A')
EN_VIT = 'imp:Kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z'


def _en(aim, lights, timer=0.0):
    """Engage(pos, 1 s, 300 m) on the commander obj(0) (both builds: pos in eax, `this` on the stack): the timer
    +0xf4, the unit m_Link.m_pTarget +0x84 obj(5), m_pArmament +0xd8 obj(4) (no weapons); s_pSimMan obj(1): the
    lights +0x60 (count), +0x90 + 0x44 i -> obj(10 + i) (vtable obj(3): GetClassID slot 1 answers 0xf, a flare;
    world x +0x90, z +0x98 in tenths of the aim point's metres); pos obj(6) = aim (x, 0, z) metres."""
    ov = {obj(0) + 0x84: P(obj(5)), obj(0) + 0xd8: P(obj(4)), obj(0) + 0xf4: struct.pack('<f', timer),
          obj(4): bytes(0x10), obj(1) + 0x60: P(len(lights)), obj(6): struct.pack('<3f', aim[0], 0.0, aim[1])}
    ov[obj(1) + 0x90] = b''.join(P(obj(10 + i)) + bytes(0x40) for i in range(len(lights)))
    for i, (x, z) in enumerate(lights):
        ov[obj(10 + i)] = P(obj(3))
        ov[obj(10 + i) + 0x90] = struct.pack('<3f', x, 0.0, z)
    ov.update(fake_vtable(obj(3), 4))
    return regs(eax=obj(6)), [obj(0), f32_(1.0), f32_(300.0)] + [0] * 9, ov, {slot(obj(3), 1): 0xf}, [
        EN_SIMMAN + (P(obj(1)),)]


EN_SETS = [((10000.0, 50000.0), [(1000.0, 5000.0)]), ((10000.0, 50000.0), [(5000.0, 5000.0)]),
           ((10000.0, 50000.0), []), ((10000.0, 50000.0), [(9000.0, 9000.0)]), ((0.0, 0.0), [(0.0, 0.0)]),
           ((10000.0, 50000.0), [(1000.0, 5000.0)], 2.0)]


def _en_setup(pair):
    name_globals(pair, [EN_SIMMAN])
    name_func(pair, 0x10008420, '?SimWrap@@YAXPAMMM@Z')


def _en_aimed(r):
    return any('VectorInverseTransform' in n for c in r['calls'] for n in c['callee'])


def _en_on(pair, f):
    _en_setup(pair)
    out = []
    for inp, want, what in ((((10000.0, 50000.0), [(1000.0, 5000.0)]), False, 'a flare burning right over the aim point '
                              '(1 km east, 5 km north): no star shell (1.4b compared x with the flare\'s z and fired)'),
                             (((10000.0, 50000.0), [(5000.0, 5000.0)]), True, 'a flare 4 km west of the aim point: '
                              'the gun is looked for, as 1.4b'),
                             (((10000.0, 50000.0), []), True, 'no flare: the gun is looked for, as 1.4b')):
        ro, r = run2(pair, f, _en(*inp), ('FixStarShellFlareCheck',))
        out.append(('%s (aimed %s; 1.4b %s)' % (what, _en_aimed(r), _en_aimed(ro)), returned(r) and _en_aimed(r) == want))
    return out


bcase('cmdr_AIFight::Engage', 'sh3sim', 0x10018af0, EN_SYM, 'bool', 'FixStarShellFlareCheck', 'SIM-07',
      lambda pair: (_en_setup(pair), [_en(*s) for s in EN_SETS])[1], _en_on,
      'an escort fires no star shell while a flare burns within about 1 km of the aim point',
      pops={obj(3) + 0x800 + 16: 0})


# --------------------------------------------------------------------------- sh3.exe: CGunCrewTask::DeckGunAim (FixGunCrewFriendlyTargets, MIS-61)
DGA_SYM = '?DeckGunAim@CGunCrewTask@@QAEXXZ'
DGA_FIND = '?FindNearestEx@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMPAXP6A_NH@ZP6A_NPAU2@1@Z@Z'
DGA_CAN = '?CanDeckGunsAim@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z'
DGA_ENEMY = '?CanDeckGunsAimEnemy@@YA_NPAUsUnitContact@@PAX@Z'
DGA_GLOBALS = [(0x005547f4, '?g_pDeckTarget@@3PAUsUnitContact@@A'), RU_GLOBALS[0],
               (0x0053d0e4, '?ms_cannonSelectionRange@CCrewAIConfig@@2MA')]
# FindNearestEx (thiscall, 7 arguments) offering one candidate, the contact obj(31), to the accept callback (the 7th
# argument, cdecl (contact, context = the 5th)): answers it when accepted, else NULL
DGA_FIND_CODE = (bytes.fromhex('8b44241c' 'ff742414' '68') + P(obj(31)) + bytes.fromhex('ffd0' '83c408' '84c0' '7408' 'b8') +
                 P(obj(31)) + bytes.fromhex('c21c00' '33c0' 'c21c00'))


def _dga(side, enemy=2):
    """DeckGunAim on the task obj(0): no deck target (g_pDeckTarget 0, m_nDeckTarget +8 0, mode +0x10 0); m_pOwner +4
    obj(1) (the enemy side +0x124 = enemy); g_pContactsMgr obj(12); the candidate contact obj(31) of side +0x108."""
    ov = {obj(0) + 4: P(obj(1)) + P(0) + bytes(4) + P(0), obj(1) + 0x124: P(enemy), obj(31) + 0x108: P(side)}
    return regs(ecx=obj(0)), [0] * 12, ov, {DGA_CAN: 1}, [DGA_GLOBALS[0] + (P(0),), DGA_GLOBALS[1] + (P(obj(12)),),
                                                         DGA_GLOBALS[2] + (P(f32_(5000.0)),)]


def _dga_setup(pair):
    name_globals(pair, DGA_GLOBALS)
    name_func(pair, 0x004b3270, DGA_FIND)
    name_func(pair, 0x004b8bf0, '?Selection_Set@@YAXPAUsUnitContact@@HH@Z')
    name_func(pair, 0x004c2f20, DGA_CAN)


def _dga_found(r):
    return any('Selection_Set' in n for c in r['calls'] for n in c['callee'])


def _dga_on(pair, f):
    """FindNearestEx offers the candidate to the accept callback our build passes (run for real: CanDeckGunsAimEnemy,
    whose CanDeckGunsAim answers 1)."""
    import emucheck
    _dga_setup(pair)
    emucheck.INTRINSICS[DGA_FIND] = DGA_FIND_CODE
    out = []
    for side, want, what in ((1, False, 'a friendly ship (side 1, the crew fights side 2): not taken as the deck gun\'s '
                              'target'), (0, False, 'a neutral (side 0): not taken'),
                             (2, True, 'an enemy (side 2): taken')):
        ro, r = run2(pair, f, _dga(side), ('FixGunCrewFriendlyTargets',))
        out.append(('%s (taken %s)' % (what, _dga_found(r)), returned(r) and _dga_found(r) == want))
    return out


bcase('CGunCrewTask::DeckGunAim', 'sh3exe', 0x004c2fb0, DGA_SYM, 'void', 'FixGunCrewFriendlyTargets', 'MIS-61',
      lambda pair: (_dga_setup(pair), [_dga(s) for s in (0, 1, 2)])[1], _cleanup(_dga_on, [DGA_FIND]),
      'the deck gun crew\'s "fire at will" picks only contacts of the side it fights',
      follow=[(None, DGA_ENEMY)],
      partial='DeckGunAim (the accept filter run for real); AAGunAim\'s filters (the same side test) not run')


# --------------------------------------------------------------------------- sh3sound: SdDetect::Action (FixSonarPingRanking, GE-08)
SD_SYM = '?Action@SdDetect@@UAEXM@Z'
SD_GLOBALS = [(0x1000f9b0, '?g_pDetectList@@3PAUsAutoList@@A'), (0x1000f964, '?g_nAmbientEnv@@3HA')]


def _sdd(others, active=1, dist=500.0):
    """Action(0.1) on the initialised SdDetect obj(0) (target +0x2c, m_bInit +0x40, m_pSonar +0x48 obj(5), m_pPlatform
    +0x4c obj(2), m_fTimer +0x50 50, the escort's own values +0x54..+0x64); the platform: its target point +0xfc
    obj(4) (the player's unit obj(8) -> parent the player obj(7) = m_pGame +0x48 obj(6) +0x7f8; range +0xa0 = dist,
    speed +0x70 3, flags +0x14: active (bit 3)), m_pArmament +0xd8 obj(3) (sonar [3] +0x18 = obj(5), range +0xb4
    3000 m); g_pDetectList: this, then the other SdDetects obj(10 + k) (others: [(m_bInit, m_nCount, active,
    dist)])."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: b'\x01' + bytes(7) + P(obj(5)) + P(obj(2)) + P(f32_(50.0)),
          obj(2) + 0x48: P(obj(6)), obj(2) + 0xd8: P(obj(3)), obj(2) + 0xfc: P(obj(4)), obj(3) + 0x18: P(obj(5)),
          obj(5) + 0xb4: P(f32_(3000.0)), obj(6) + 0x7f8: P(obj(7)), obj(8) + 0x2c: P(obj(7)),
          obj(4) + 0x14: P(8 if active else 0), obj(4) + 0x4c: P(obj(8)), obj(4) + 0x70: P(f32_(3.0)),
          obj(4) + 0xa0: P(f32_(dist)), obj(20): P(0) + P(obj(21) if others else 0) + bytes(4) + P(obj(0))}
    for k, (init, cnt, act, d) in enumerate(others):
        ov[obj(21 + k)] = P(0) + P(obj(22 + k) if k + 1 < len(others) else 0) + bytes(4) + P(obj(10 + k))
        ov[obj(10 + k) + 0x40] = bytes([init]) + bytes(0x17) + P(f32_(d)) + P(f32_(3.0)) + bytes([act, 0, 0, 0]) + \
            struct.pack('<i', cnt)
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {}, [SD_GLOBALS[0] + (P(obj(20)),), SD_GLOBALS[1] + (P(0),)]


SD_SETS = [[], [(1, -1, 1, 100.0), (1, -1, 1, 200.0)], [(1, 0, 1, 100.0)], [(0, 3, 1, 100.0), (1, 2, 0, 50.0)],
           [(1, 0, 1, 900.0), (1, 1, 1, 100.0), (1, -1, 1, 50.0)]]


def _sdd_on(pair, f):
    name_globals(pair, SD_GLOBALS)
    out = []
    for others, want, what in (([(1, -1, 1, 100.0), (1, -1, 1, 200.0)], 0, 'two nearer escorts that stopped tracking the '
                                 'player (m_nCount -1): not ranked, this pinger is heard (count 0; 1.4b 2: silent)'),
                                ([(1, 0, 1, 100.0), (1, 1, 1, 200.0)], 2, 'two nearer tracking escorts: ranked, as 1.4b'),
                                ([(0, 0, 1, 100.0)], 0, 'a nearer one not set up yet (m_bInit 0): not ranked')):
        ro, r = run2(pair, f, _sdd(others), ('FixSonarPingRanking',))
        got = wint(r, obj(0) + 0x64)
        out.append(('%s (count %s; 1.4b %s)' % (what, got, wint(ro, obj(0) + 0x64)), returned(r) and got == want))
    return out


bcase('SdDetect::Action', 'sh3sound', 0x100031c0, SD_SYM, 'void', 'FixSonarPingRanking', 'GE-08',
      lambda pair: (name_globals(pair, SD_GLOBALS), [_sdd(o) for o in SD_SETS])[1], _sdd_on,
      'only escorts that are tracking the player this frame compete for the one sonar ping heard')


# --------------------------------------------------------------------------- sh3.exe: SoundCmd::ExecuteCmd (FixCrashDiveAlarm, A3-G2-21)
SC_SYM = '?ExecuteCmd@SoundCmd@@QAEHHM@Z'
SC_SELB = '?GetSelectionB@CSubTargeting@@QAEPAXXZ'


def _scmd(depth, crash=70.0, cmd=173):
    """ExecuteCmd(cmd, 0) on obj(0): g_pGame obj(1) -> m_sound +0xd0 obj(2) (vtable obj(3): Message slot 3 a stub);
    ours (StabCrashDiveRefused, run for real): g_pSubWeapon obj(4), GetSelectionB answers the boat obj(5) at
    `depth` m (GC height +0x180 0, y +0xb4 = -depth), g_pOwnContact obj(6) -> +0x114 obj(7) -> the platform obj(8)
    (crash depth +0x7c)."""
    ov = {obj(1) + 0xd0: P(obj(2)), obj(2): P(obj(3)), obj(5) + 0xb4: P(f32_(-depth)), obj(5) + 0x180: P(0),
          obj(6) + 0x114: P(obj(7)), obj(7): P(obj(8)), obj(8) + 0x7c: P(f32_(crash))}
    ov.update(fake_vtable(obj(3), 8))
    return regs(ecx=obj(0)), [cmd, 0] + [0] * 10, ov, {SC_SELB: obj(5)}, [
        G_PGAME + (P(obj(1)),), SUBWEAPON + (P(obj(4)),), UC_OWN + (P(obj(6)),)]


def _scmd_alarm(r):
    return any(slot(obj(3), 3) in c['callee'] and c['args'][:1] == [0x64] for c in r['calls'])


def _scmd_on(pair, f):
    out = []
    for depth, want, what in ((90.0, False, 'crash dive ordered at 90 m (below the crash depth 70 m: SubCmd ignores the '
                               'order): no alarm (1.4b rang it)'), (20.0, True, 'at 20 m: the alarm, as 1.4b')):
        ro, r = run2(pair, f, _scmd(depth), ('FixCrashDiveAlarm',))
        out.append(('%s (alarm %s; 1.4b %s)' % (what, _scmd_alarm(r), _scmd_alarm(ro)), returned(r) and _scmd_alarm(r) == want))
    return out


bcase('SoundCmd::ExecuteCmd', 'sh3exe', 0x005147f0, SC_SYM, 'int', 'FixCrashDiveAlarm', 'A3-G2-21',
      lambda pair: [_scmd(d) for d in (20.0, 90.0)] + [_scmd(90.0, 70.0, 174)], _scmd_on,
      'no dive alarm for a crash dive order that SubCmd ignores (the boat already below the crash depth)',
      follow=[(None, '?StabCrashDiveRefused@@YA_NXZ')], pops={obj(3) + 0x800 + 16 * 3: 12})


# --------------------------------------------------------------------------- sh3sound: SdShipCtl::Action (FixSinkingShipHydrophone, GE-07)
SSC_SYM = '?Action@SdShipCtl@@UAEXM@Z'
SSC_CREATE = '?CreateController@@YAPAUsRuntimeInstance@@PADPAPAU1@PAX_NII@Z'


def _ssc(prop_sound=True, hydro_sound=True, y=-1.0):
    """Action(0.1) on the SdShipCtl obj(0) the frame its ship sinks (target +0x2c obj(1), world y +0x94 = y; m_bFlag
    +0x44 set, m_bSinking +0x88 0, no other sounds, no engine): m_pHydro +0x70 obj(2) (its loop +0x88 obj(4)),
    m_pHydroProp +0x74 obj(3) (its "hyd_propeller" loop +0x88 obj(5)); every object its own vtable (obj(2) obj(10),
    obj(3) obj(11), obj(4) obj(8), obj(5) obj(9): slot 0 the deleting destructor, slot 3 Message); the new
    "SonarTarget" CreateController answers is obj(12) (no sound yet).  Ours only (GE-29): each SonarTarget's
    m_SoundRef.ref +0xc0 -> a cell holding its sound (obj(13) for obj(2), obj(14) for obj(3), obj(15) = 0 for the
    new obj(12)); SonarTarget::Sound() is followed."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x44: b'\x01', obj(0) + 0x58: bytes(0x14), obj(0) + 0x6c: P(0) +
          P(obj(2)) + P(obj(3)), obj(0) + 0x88: b'\x00', obj(1) + 0x94: P(f32_(y)),
          obj(2): P(obj(10)), obj(2) + 0x88: P(obj(4) if hydro_sound else 0), obj(3): P(obj(11)),
          obj(3) + 0x88: P(obj(5) if prop_sound else 0), obj(4): P(obj(8)), obj(5): P(obj(9)), obj(12) + 0x88: P(0),
          obj(2) + 0xc0: P(obj(13)), obj(3) + 0xc0: P(obj(14)), obj(12) + 0xc0: P(obj(15)),
          obj(13): P(obj(4) if hydro_sound else 0), obj(14): P(obj(5) if prop_sound else 0), obj(15): P(0)}
    for v in (8, 9, 10, 11):
        ov.update(fake_vtable(obj(v), 8))
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {SSC_CREATE: obj(12)}


SSC_POPS = {}
for _v in (8, 9, 10, 11):
    SSC_POPS[obj(_v) + 0x800] = 4
    SSC_POPS[obj(_v) + 0x800 + 16 * 3] = 12


def _ssc_setup(pair):
    name_func(pair, 0x10003d10, SSC_CREATE)


def _ssc_prop(r):
    callees = [n for c in r['calls'] for n in c['callee']]
    return slot(obj(9), 3) in callees, slot(obj(9), 0) in callees


def _ssc_on(pair, f):
    _ssc_setup(pair)
    out = []
    ro, r = run2(pair, f, _ssc(), ('FixSinkingShipHydrophone',))
    out.append(('the ship sinks while its propeller is on the hydrophone: the "hyd_propeller" loop is stopped and '
                'deleted (stopped, deleted %s; 1.4b %s: left looping)' % (_ssc_prop(r), _ssc_prop(ro)),
                returned(r) and _ssc_prop(r) == (True, True)))
    hc = [n for c in r['calls'] for n in c['callee']]
    out.append(('the hydrophone loop is stopped before it is deleted (%s)' % (slot(obj(8), 3) in hc),
                slot(obj(8), 3) in hc and slot(obj(8), 0) in hc))
    return out


bcase('SdShipCtl::Action', 'sh3sound', 0x10005c90, SSC_SYM, 'void', 'FixSinkingShipHydrophone', 'GE-07',
      lambda pair: (_ssc_setup(pair), [_ssc(), _ssc(False), _ssc(True, False)])[1], _ssc_on,
      'a sinking ship\'s hydrophone loops are stopped and deleted (the propeller loop no longer plays on)',
      pops=SSC_POPS, follow=[(None, '?Sound@SonarTarget@@QAEPAVSoundSourceCtl@@XZ')],     # (GE-29: ours only)
      own_reads=[(obj(v) + 0x88, obj(v) + 0x8c) for v in (2, 3, 12)] +
      [(obj(v) + 0xc0, obj(v) + 0xc4) for v in (2, 3, 12)] + [(obj(13), obj(16))])


# --------------------------------------------------------------------------- sh3.exe: CSensorsCtl::Detect (FixSensorDivisions MP-25, FixSensorArcWrap MP-26)
DET_SYM = '?Detect@CSensorsCtl@@QAEXPAVCSimUnit@@PAUsUnitContact@@PAVCUnit@@PAVcmdr_AIFight@@KM@Z'
DET_NORM = 'imp:Kernel.dll!?Normalize@@YAMAAY02M0@Z'
DET_BRG = '?BearingTo@@YAMPAVCEarthCoords@@M0@Z'
DET_ELV = '?ElevationTo@@YAMPAVCEarthCoords@@M0@Z'
DET_PRM = '?GetSensorParams@@YAPAUSSensorParams@@H@Z'
DET_GRP = '?GetTargetClassGroup@@YAHH@Z'
DET_GLOBALS = [(0x00631110, '?g_fSensorLight@@3MA'), (0x005439d4, '?g_fSensorMoon@@3MA')]


def _fret(v, pop=0):
    """code answering the float v (st0), ret pop."""
    return b'\x68' + P(f32_(v)) + b'\xd9\x04\x24\x58' + (b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3')


DET_CODE = obj(31)          # obj(5)'s GetLight (thiscall, 1 argument): 0.0, the chance gone (one look decided)


def _det(elev=(0.0, 360.0), brg=(0.0, 360.0), fog=0.0, light=500.0, moon=2000.0):
    """Detect(obj(5), no contact, obj(6), no holder, 100, 1 s) on CSensorsCtl obj(0) (m_pSub +0x254 obj(1), own
    +0x130 obj(2)); the target 1 km away (Normalize answers 1000), bearing and elevation 0 (BearingTo/ElevationTo
    answer 0); one sensor, [0] (m_sensors +0x40 + 0x2c i, Get = *(+0x28)), obj(10): visual (type 1), manned, on,
    range 5 km, no sweep arc, period 1 s, at 10 m (0..100), one elevation sector obj(11) and one bearing sector
    obj(12) (Min, Max degrees); its Sensors.cfg entry obj(13) (fog factor +4, light factor +8 1, waves +0xc 0); the
    target's hull box -1..1 m; g_fSensorLight / g_fSensorMoon (the clear / full-fog distances).  Reaching obj(5)'s
    GetLight (vtable obj(30) slot 38, answering 0) = the sensor passed every gate up to the light factor."""
    ov = {obj(0) + 0x254: P(obj(1)) + P(obj(3)) + P(f32_(0.0)) + P(f32_(1.0)), obj(1) + 0xb0: bytes(12),
          obj(1) + 0x130: P(obj(2)), obj(0) + 0x1f8: b'\x01' + bytes(9),
          obj(0) + 0x204: P(f32_(1.0)) + bytes(36) + bytes(40), obj(14): P(0) + P(obj(10)),
          obj(5): P(obj(30)), obj(5) + 0x2c: P(obj(7)), obj(5) + 0x94: bytes(4), obj(5) + 0xac: bytes(4),
          obj(5) + 0xb0: struct.pack('<3f', 1000.0, 0.0, 0.0), obj(5) + 0x124: P(f32_(5.0)) + bytes(4) + P(f32_(50.0)),
          obj(7) + 0x28: P(obj(8)), obj(7) + 0x60: P(f32_(0.0)), obj(8) + 0x74: P(f32_(-1.0)), obj(8) + 0x80: P(f32_(1.0)),
          obj(6) + 0x4c: P(1), obj(6) + 0x60: P(0),
          obj(10) + 0x48: P(1) + b'\x01\x00\x00\x00' + struct.pack('<4f', 0.0, 5000.0, 0.0, 100.0),
          obj(10) + 0x70: struct.pack('<2f', 1.0, 0.0), obj(10) + 0x80: P(f32_(10.0)), obj(10) + 0x98: P(2),
          obj(10) + 0x9c: P(obj(12)) + P(1) + P(obj(11)) + P(1), obj(11): struct.pack('<2f', *elev),
          obj(12): struct.pack('<2f', *brg), obj(13): struct.pack('<4f', 0.0, fog, 1.0, 0.0),
          DET_CODE: _fret(0.0, 4)}
    for i in range(10):
        ov[obj(0) + 0x68 + 0x2c * i] = P(obj(14) + (4 if i == 0 else 0))
    ov.update(fake_vtable(obj(30), 40))
    ov[obj(30) + 4 * 38] = P(DET_CODE)
    return (regs(ecx=obj(0)), [obj(5), 0, obj(6), 0, 100, f32_(1.0)] + [0] * 6, ov,
            {slot(obj(30), 2): 0, DET_PRM: obj(13), DET_GRP: 0},
            [DET_GLOBALS[0] + (P(f32_(light)),), DET_GLOBALS[1] + (P(f32_(moon)),)])


def _det_setup(pair):
    import emucheck
    name_globals(pair, DET_GLOBALS)
    for va, sym in ((0x00490a10, DET_BRG), (0x004c0730, DET_ELV), (0x00519ce0, DET_PRM), (0x004a5080, DET_GRP),
                    (0x00490860, '?IsAngleOutside@@YA_NMMM@Z'), (0x00490890, '?IsAngleBetween@@YA_NMMM@Z'),
                    (0x004c0700, '?Clamp@@YAMMMM@Z')):
        name_func(pair, va, sym)
    pair.follow_code([(DET_CODE, DET_CODE + 0x10)])
    for k, code in ((DET_NORM, _fret(1000.0)), (DET_BRG, _fret(0.0)), (DET_ELV, _fret(0.0)),
                    (GET_AP, b'\x8b\x41\x28\x8b\x00\xc3')):
        emucheck.INTRINSICS[k] = code
        emucheck.SILENT.add(k)


GET_AP = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'
DET_SETS = [{}, {'elev': (340.0, 20.0)}, {'brg': (340.0, 20.0)}, {'elev': (10.0, 20.0)}, {'brg': (300.0, 20.0)},
            {'fog': 1.0, 'moon': 400.0}, {'fog': 1.0}, {'fog': 1.0, 'light': 2000.0, 'moon': 400.0}]


def _det_looked(r):
    return (obj(30) + 0x98, 4) in r['reads']     # (GetLight's vtable entry read: the call to our code)


def _det_on(pair, f):
    _det_setup(pair)
    out = []
    for kw, want, what in (({'elev': (340.0, 20.0)}, True, 'MP-26: an elevation sector written 340..20 and the target at 0: '
                             'inside, the sensor looks'),
                            ({'brg': (340.0, 20.0)}, True, 'MP-26: a bearing sector 340..20, the target dead ahead: '
                             'inside, the sensor looks'),
                            ({'brg': (10.0, 20.0)}, False, 'MP-26: a bearing sector 10..20, the target at 0: outside'),
                            ({}, True, 'a 0..360 sector: the sensor looks, as 1.4b'),
                            ({'fog': 1.0, 'moon': 400.0}, False, 'MP-25: full fog at 400 m with the clear distance 500 m '
                             '(full fog at or below the clear distance), the target 1 km away: not seen (1.4b\'s fog '
                             'term turned positive above 1 and the sensor looked)'),
                            ({'fog': 1.0}, True, 'MP-25: the clear distance 500 m, full fog at 2 km, the target 1 km: '
                             'the fog term as 1.4b, the sensor looks')):
        ro, r = run2(pair, f, _det(**kw), ('FixSensorDivisions', 'FixSensorArcWrap'))
        out.append(('%s (looks %s; 1.4b %s)' % (what, _det_looked(r), _det_looked(ro)), returned(r) and _det_looked(r) == want))
    return out


bcase('CSensorsCtl::Detect', 'sh3exe', 0x00518700, DET_SYM, 'void', ['FixSensorDivisions', 'FixSensorArcWrap'], 'MP-25',
      lambda pair: (_det_setup(pair), [_det(**k) for k in DET_SETS])[1],
      _cleanup(_det_on, [DET_NORM, DET_BRG, DET_ELV, GET_AP]),
      'MP-25: full fog at or below the clear distance makes the clear distance a hard edge; MP-26: sensor sectors '
      'written from > to are read round the dial',
      follow=[(0x00490860, '?IsAngleOutside@@YA_NMMM@Z'), (0x00490890, '?IsAngleBetween@@YA_NMMM@Z'),
              (0x004c0700, '?Clamp@@YAMMMM@Z')],
      own_reads=[(0x0051d5e4, 0x0051d5e8)], pops={obj(30) + 0x800 + 16 * 2: 4}, sw_entry={'FixSensorArcWrap': 'MP-26'},
      partial='the fog term and the sector tests; MP-25\'s zero-width clamp (an infinity in 1.4b that ends in the '
              'same "not seen") not run')


# --------------------------------------------------------------------------- envsim: SEnvMgr::Animate (FixEnvDateAfterLoad, GC-16)
def _eda(date=19430517, mode3=1, netdt=1):
    """SEnvMgr::Animate(0.1) the first frame after an in-mission load (t7cases_fixa_col._anim's set-up: the received
    weather applied, m_bNetWeather +0x4D8 1, m_bMaster +0x4DB 0) with m_bMPMode3 +0x4DC = mode3, the save's date
    message m_nNetDate +0x4D0 = date, m_bNetDateTime +0x4DA = netdt; the mission's date (m_date +0xC) 1939-09-01,
    m_fTime +8 3600, m_fUpdateTime +0x78 60."""
    n = obj(0) + 0x410
    ov = {obj(0) + 0x60: bytes(4), obj(0) + 0x388: P(obj(2)), obj(0) + 0x390: P(obj(3)), obj(0) + 0x394: P(obj(1)),
          obj(0) + 0x4d0: P(date) + P(0) + bytes([1, 0, netdt, 0, mode3, 0, 0, 0]),
          obj(0) + 8: P(f32_(3600.0)) + P(1939) + P(9) + P(1), obj(0) + 0x78: P(f32_(60.0)),
          n + 0x74: P(1), n + 0x80: P(1), n + 0x90: P(1) + P(1), n + 0xa0: P(1) + P(1)}
    return regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov


def _eda_on(pair, f):
    out = []
    for kw, want, what in (({}, (1943, 5, 17), 'loaded in mission (session mode 3) from a save of 17 May 1943: the '
                             'date is the save\'s'),
                            ({'date': 19431345}, (1939, 9, 1), 'a saved date that is no calendar date (month 13): '
                             'ignored, the mission\'s date stays'),
                            ({'mode3': 0}, (1939, 9, 1), 'a multiplayer client (not mode 3): not touched')):
        ro, r = run2(pair, f, _eda(**kw), ('FixEnvDateAfterLoad',))
        got = tuple(wint(r, obj(0) + 0xc + 4 * i) or (1939, 9, 1)[i] for i in range(3))
        old = tuple(wint(ro, obj(0) + 0xc + 4 * i) or (1939, 9, 1)[i] for i in range(3))
        out.append(('%s (%d-%02d-%02d; 1.4b %d-%02d-%02d)' % ((what,) + got + old), returned(r) and got == want))
    return out


_EDA_OWN = []


def _eda_off(pair):
    """The off inputs; own_reads is the community patches' gate g_cpEnvSim (CPEnvSim.h), found by its name: its
    address follows our image's layout."""
    a = ours(pair, '?g_cpEnvSim@@3UCPEnvSimGate@@A')[0]
    _EDA_OWN[:] = [(a, a + 0x1c)]
    return [_eda(), _eda(19431345), _eda(mode3=0), _eda(netdt=0)]


bcase('SEnvMgr::Animate (FixEnvDateAfterLoad)', 'envsim', 0x1000d8c0, '?Animate@SEnvMgr@@QAEXM@Z', 'void',
      'FixEnvDateAfterLoad', 'GC-16',
      _eda_off, _eda_on,
      'after an in-mission load the environment takes the saved year, month and day (not only the time of day)',
      own_reads=_EDA_OWN,
      partial='the date taken over; the sky update put back by one period is not run on to the next frame')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::Message, medals (FixWoundedBadge A3-G1-28, FixMedalHighlight SH3A-57)
BM_SYM = '?Message@CPageBarracks@@UAEHHII@Z'
BM_GI = obj(0x60)           # g_pGame->m_sim->m_gameInfo (m_medalsInPatrol +0x1feadc)
BM_GLOBALS = [(0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A')]
BM_ASK = '?Ask@CPageMessage@@QAEHPAD0H@Z'


def _bmedal(k, owned=(), wounded=1, patrols=1):
    """CPageBarracks::Message(0xaaaa001d, medal slot 0x67000612 + k, 0) (t7cases_fixb_1._bswap's page: the medal k
    dropped at (600, 200) on the selected officer post 2 (m_nSelOfficer +0x133c 2, petty / seaman -1)); his record
    g_crew[2]: patrols, WasWounded, MedalsInx (+0x7c) -1 but the indices in owned, Medal%d (+0xd1) all set;
    m_medalsInPatrol[k] 2; the prompt (g_pExitPrompt_r3 obj(9)) Ask answers 0 (yes)."""
    r, a, ov, rets, data = P1._bswap()
    b = bytearray(ov[obj(0)])
    b[0x133c:0x1348] = P(2) + P(M) + P(M)
    for base, n in ((0x1120, 9), (0x122c, 7), (0x1248, 7)):
        for i in range(n):
            b[base + 4 * i:base + 4 + 4 * i] = P(obj(2))
    ov[obj(0)] = bytes(b)
    ov[obj(6)] = bytes(0xd8) + P(obj(7))
    ov[obj(7) + 0x83c] = P(BM_GI)
    ov[BM_GI + 0x1feadc] = P(2) * 7
    ov[BM_GI + 0x1d9930] = P(f32_(10.0))
    crew = bytearray(data[2][2])
    rec = 2 * 0xe4
    crew[rec + 0x40:rec + 0x44] = P(patrols)
    crew[rec + 0x5c] = wounded
    for i in range(9):
        crew[rec + 0x7c + 4 * i:rec + 0x80 + 4 * i] = P(i if i in owned else M)
        crew[rec + 0xd1 + i] = 1
    data[2] = P1.GCREW + (bytes(crew),)
    data = [d for d in data if d[0] != P1.MENUINPUT[0]] + [P1.MENUINPUT + (bytes(0xac4) + P(600) + P(200),),
                                                            BM_GLOBALS[0] + (P(obj(9)),)]
    rets.update({BM_ASK: 0, '?GetCurrentCareer@CGameInfo@@QAEHXZ': 0})
    return r, [0xaaaa001d, 0x67000612 + k, 0] + [0] * 9, ov, rets, data


BM_SETS = [(6, (6,)), (6, ()), (6, (8,)), (6, (6, 8)), (3, (2,)), (3, (2, 3)), (4, ()), (0, ())]


def _bm_setup(pair):
    GCREW_OURS4[0] = pair.new.by_name[P1.GCREW[1]]
    name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ')
    name_func(pair, 0x0043dd70, BM_ASK)


GCREW_OURS4 = [0]


def _bm_on(pair, f):
    _bm_setup(pair)
    g = GCREW_OURS4[0] + 2 * 0xe4
    go = P1.GCREW[0] + 2 * 0xe4
    out = []
    ro, r = run2(pair, f, _bmedal(6, (6,)), ('FixWoundedBadge', 'FixMedalHighlight'))
    out.append(('A3-G1-28: the wounded badge (slot 6) dropped on a wounded man who holds medal 4 (MedalsInx[6]): '
                'awarded, MedalsInx[8] = 8 (%s; 1.4b %s: "already awarded")' % (wint(r, g + 0x7c + 32), wint(ro, go + 0x7c + 32)),
                returned(r) and wint(r, g + 0x7c + 32) == 8))
    ro, r = run2(pair, f, _bmedal(6, (8,)), ('FixWoundedBadge', 'FixMedalHighlight'))
    out.append(('A3-G1-28: the badge he holds already: refused, as 1.4b (%s)' % wint(r, g + 0x7c + 32),
                returned(r) and wint(r, g + 0x7c + 32) is None))
    ro, r = run2(pair, f, _bmedal(3, (2,)), ('FixWoundedBadge', 'FixMedalHighlight'))
    wr = [r['writes'].get(g + 0xd1 + i) for i in range(9)]
    out.append(('SH3A-57: medal 3 awarded: its own Medal3 flag cleared (no longer open), Medal5 left (1.4b cleared '
                'Medal5 and left Medal3 open) (Medal3 %s, Medal5 %s)' % (wr[3], wr[5]),
                returned(r) and wr[3] == 0 and wr[5] is None))
    ro, r = run2(pair, f, _bmedal(1, (0,)), ('FixWoundedBadge', 'FixMedalHighlight'))
    wr = [r['writes'].get(g + 0xd1 + i) for i in range(9)]
    out.append(('SH3A-57: medal 1 awarded: Medal1 cleared, Medal2 opened (as 1.4b) (Medal1 %s, Medal2 %s)' % (wr[1], wr[2]),
                returned(r) and wr[1] == 0 and wr[2] == 1))
    return out


bcase('CPageBarracks::Message (medals)', 'sh3exe', 0x0042f3e0, BM_SYM, 'int', ['FixWoundedBadge', 'FixMedalHighlight'],
      'A3-G1-28', lambda pair: (_bm_setup(pair), [_bmedal(*s) for s in BM_SETS])[1], _bm_on,
      'A3-G1-28: a medal or badge is refused only when its own slot holds it; SH3A-57: the medal awarded is no '
      'longer marked open', sw_entry={'FixMedalHighlight': 'SH3A-57'},
      follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")], pops={obj(5) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 14: 20},
      partial='the medal drop; FixWoundedBadge\'s ResetCrewState site not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::Message, promotion (FixPromotedOfficerPost, SH3A-56)
BP_GLOBALS = [(0x0056f2f8, '?g_crewExperience@@3PAMA'), (0x005fcdfc, '?g_nOfficers@@3HA'),
              (0x005fce00, '?g_nPettyOfficers@@3HA'), (0x005fd330, '?g_submarineCfg@@3PAUSSubmarineCfg@@A'), SLOTPOS]


def _bprom(exp=1000.0, slot_x=1):
    """CPageBarracks::Message(0xaaaa001d, the promotion button 0x67000640, 0) (_bmedal's page) with petty officer
    slot 5 selected (m_nSelPetty +0x1340 5: g_crew[18], grade 5, NrComp 7, Prom set, experience exp); officer posts
    0..3 taken (_bswap's post 3), post 4 free (MapRankIndex(4) = 2: g_crewSlotPos[0][2].x = slot_x); 3 officers of at most 10, 5
    petty officers (at least 1); g_crewExperience[6] 100."""
    r, a, ov, rets, data = _bmedal(0)
    b = bytearray(ov[obj(0)])
    b[0x133c:0x1348] = P(M) + P(5) + P(M)
    for i in range(108):
        b[0x2108 + 4 * i:0x210c + 4 * i] = P(obj(2))
    ov[obj(0)] = bytes(b)
    gi = next(i for i, d in enumerate(data) if d[0] == P1.GCREW[0])
    crew = bytearray(data[gi][2])
    for i in range(3):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(i)
    rec = 18 * 0xe4
    crew[rec + 0x38:rec + 0x3c] = P(7)
    crew[rec + 0x40:rec + 0x4c] = P(1) + P(5) + P(5)
    crew[rec + 0x60:rec + 0x64] = P(f32_(exp))
    crew[rec + 0xd0] = 1
    data[gi] = P1.GCREW + (bytes(crew),)
    sp = bytearray(0x60)
    sp[2 * 8:2 * 8 + 4] = P(slot_x)
    cfg = bytearray(0x40)
    cfg[4:8] = P(10)
    cfg[0xc:0x10] = P(1)
    data += [BP_GLOBALS[0] + (b''.join(P(f32_(v)) for v in (0, 10, 20, 30, 40, 50, 100, 200, 300)),),
             BP_GLOBALS[1] + (P(3),), BP_GLOBALS[2] + (P(5),), BP_GLOBALS[3] + (bytes(cfg),),
             SLOTPOS + (bytes(sp),)]
    return r, [0xaaaa001d, 0x67000640, 0] + [0] * 9, ov, rets, data


def _bp_on(pair, f):
    _bm_setup(pair)
    g = GCREW_OURS4[0] + 4 * 0xe4
    go = P1.GCREW[0] + 4 * 0xe4
    ro, r = run2(pair, f, _bprom(), ('FixPromotedOfficerPost',))
    return [('petty officer (NrComp 7) promoted into the free officer post 4: tagged with the post\'s compartment '
             'MapRankIndex(4) = 2 and no promotion mark (NrComp %s, Prom %s; 1.4b NrComp %s, Prom %s)'
             % (wint(r, g + 0x38), r['writes'].get(g + 0xd0), wint(ro, go + 0x38), ro['writes'].get(go + 0xd0)),
             returned(r) and wint(r, g + 0x38) == 2 and r['writes'].get(g + 0xd0) == 0)]


bcase('CPageBarracks::Message (promotion)', 'sh3exe', 0x0042f3e0, BM_SYM, 'int', 'FixPromotedOfficerPost', 'SH3A-56',
      lambda pair: (_bm_setup(pair), name_globals(pair, BP_GLOBALS), [_bprom(), _bprom(50.0), _bprom(slot_x=0)])[2],
      _bp_on, 'a petty officer promoted to officer gets the post\'s compartment tag and loses the promotion mark',
      follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")], pops={obj(5) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::Message, officer drop (FixOfficerDropCompartment, SH3A-53)
BM_SHOWOK = '?ShowOK@CPageMessage@@QAEXPAD0@Z'


def _bodrop(dst=5, dmg=(), dst_id=7):
    """t7cases_fixb_1._bswap (officer 3 dropped on post dst) with the compartment damage m_fCompDamage (page
    +0x140) 1.0 at the categories in dmg; g_pExitPrompt_r3 obj(9)."""
    r, a, ov, rets, data = P1._bswap(dst, dst_id)
    b = bytearray(ov[obj(0)])
    for c in dmg:
        b[0x140 + 4 * c:0x144 + 4 * c] = P(f32_(1.0))
    ov[obj(0)] = bytes(b)
    return r, a, ov, rets, data + [BM_GLOBALS[0] + (P(obj(9)),)]


def _bod_refused(r):
    return any(BM_SHOWOK in c['callee'] for c in r['calls'])


def _bod_on(pair, f):
    name_func(pair, 0x0043dd20, BM_SHOWOK)
    out = []
    for kw, want, what in (({'dmg': (3,)}, True, 'officer dropped on post 5, whose compartment (MapRankIndex(5) = 3) is '
                             'destroyed: refused ("compartment destroyed")'),
                            ({'dmg': (5,)}, False, 'post 5 with category 5 (not its compartment) destroyed: the swap '
                             'goes ahead'),
                            ({}, False, 'nothing destroyed: the swap, as 1.4b')):
        ro, r = run2(pair, f, _bodrop(**kw), ('FixOfficerDropCompartment',))
        out.append(('%s (refused %s; 1.4b %s)' % (what, _bod_refused(r), _bod_refused(ro)),
                    returned(r) and _bod_refused(r) == want))
    return out


bcase('CPageBarracks::Message (officer drop)', 'sh3exe', 0x0042f3e0, BM_SYM, 'int', 'FixOfficerDropCompartment', 'SH3A-53',
      lambda pair: (name_func(pair, 0x0043dd20, BM_SHOWOK), [_bodrop(dmg=d) for d in ((), (3,), (5,), (2,))])[1],
      _bod_on, 'an officer dropped on a post is refused when that post\'s compartment (not the category of the same '
      'number) is destroyed', follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z"), (0x00418600, '?GetOfficerSlot@CPageBarracks@@QAEHH@Z')],
      pops={obj(5) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::Message, bridge double click (FixBridgeDoubleClick, A3-G1-29)
BB_CALLS = [(0x004028d0, '?IsTimeStopped@@YA_NXZ'), (0x004183c0, '?CountCategory@CPageBarracks@@QAEHH@Z'),
            (0x00419320, '?FindFreeSlot@CPageBarracks@@QAEHH@Z'), (0x00417f60, P1.GCU), (0x0043dd20, BM_SHOWOK)]


def _bbridge(k=9, count=1, cat=0):
    """CPageBarracks::Message(0xaaaa001f, crew slot 0x27700001 + k, 0) (a double click on crew slot k; _bswap's
    page and focus) with the bridge (category 0) checked (m_nCheckedCat +0x261c = cat); the man's category 4
    (GetCategoryUsed: t7cases_fixb_1.GCU_CODE); CountCategory answers count for every category; the crew figures
    obj(2) (m_current 0); IsTimeStopped 0; the career (_bmedal's) not surfaced."""
    r, a, ov, rets, data = _bmedal(0)
    b = bytearray(ov[obj(0)])
    for i in range(108):
        b[0x2108 + 4 * i:0x210c + 4 * i] = P(obj(2))
    b[0x261c:0x2620] = P(cat & M)
    ov[obj(0)] = bytes(b)
    rets.update({'?IsTimeStopped@@YA_NXZ': 0, '?CountCategory@CPageBarracks@@QAEHH@Z': count,
                 '?FindFreeSlot@CPageBarracks@@QAEHH@Z': M})
    return r, [0xaaaa001f, 0x27700001 + k, 0] + [0] * 9, ov, rets, data


def _bb_setup(pair):
    import emucheck
    for va, sym in BB_CALLS:
        name_func(pair, va, sym)
    emucheck.INTRINSICS[P1.GCU] = P1.GCU_CODE


def _bb_went_on(r):
    return any(BM_SHOWOK in c['callee'] or '?FindFreeSlot@CPageBarracks@@QAEHH@Z' in c['callee'] for c in r['calls'])


def _bb_on(pair, f):
    _bb_setup(pair)
    out = []
    for kw, want, what in (({'k': 9}, False, 'crew slot 9 (a man of category 4, not the AA gun crew) double-clicked '
                             'to the bridge while one AA gunner and one deck gunner are out: refused (1.4b took the '
                             'slot number 9 for the category and let him go)'),
                            ({'k': 9, 'count': 0}, True, 'no gunner out: he goes, as 1.4b'),
                            ({'k': 20}, False, 'slot 20 with gunners out: refused, as 1.4b')):
        ro, r = run2(pair, f, _bbridge(**kw), ('FixBridgeDoubleClick',))
        out.append(('%s (goes on %s; 1.4b %s)' % (what, _bb_went_on(r), _bb_went_on(ro)), returned(r) and _bb_went_on(r) == want))
    return out


bcase('CPageBarracks::Message (bridge double click)', 'sh3exe', 0x0042f3e0, BM_SYM, 'int', 'FixBridgeDoubleClick',
      'A3-G1-29', lambda pair: (_bb_setup(pair), [_bbridge(9), _bbridge(10), _bbridge(9, 0), _bbridge(20), _bbridge(9, 2)])[1],
      _cleanup(_bb_on, [P1.GCU]),
      'a crew member double-clicked to the bridge is judged by his own category and the gun crews\' counts (not by '
      'his slot number)', follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")],
      pops={obj(5) + 0x800 + 16 * 2: 4, obj(3) + 0x800 + 16 * 14: 20})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::ReturnOfficer (FixReturnOfficerFull, SH3A-44)
RO_SYM = '?ReturnOfficer@CPageBarracks@@QAEXXZ'
RO_POOLS = [(0x0056f320, '?g_CrewPools@@3PAUCCrewPool@@A'), (0x005fd918, '?g_CrewPoolSel@@3HA')]


def _retoff(npool):
    """ReturnOfficer on obj(0) (zeroed 0x2700 bytes): officer post 3 selected (m_nSelOfficer +0x133c), npool
    officer candidates in the pool (m_nPoolOfficers +0x134c; pool 0's list empty), the post frames +0x1d38 and the
    pool icons +0x614 obj(2); g_crew[3] an officer (NrComp 2, grade 6); g_pExitPrompt_r3 obj(9)."""
    b = bytearray(0x2700)
    b[0x133c:0x1340] = P(3)
    b[0x134c:0x1350] = P(npool)
    for base, n in ((0x1d38, 13), (0x614, 32)):
        for i in range(n):
            b[base + 4 * i:base + 4 + 4 * i] = P(obj(2))
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    crew[3 * 0xe4 + 0x38:3 * 0xe4 + 0x3c] = P(2)
    crew[3 * 0xe4 + 0x48:3 * 0xe4 + 0x4c] = P(6)
    return regs(ecx=obj(0)), [0] * 12, {obj(0): bytes(b), obj(2): bytes(0x100)}, {}, [
        P1.GCREW + (bytes(crew),), RO_POOLS[0] + (bytes(0x10),), RO_POOLS[1] + (P(0),), BM_GLOBALS[0] + (P(obj(9)),)]


def _ro_on(pair, f):
    _bm_setup(pair)
    name_func(pair, 0x0043dd20, BM_SHOWOK)
    g = GCREW_OURS4[0] + 3 * 0xe4 + 0x38
    out = []
    for n, want, what in ((32, None, 'the pool holds 32 officer candidates already: refused, the officer stays at his '
                           'post (NrComp kept)'), (31, M, 'room for one more: he leaves his post (NrComp -1), as 1.4b')):
        ro, r = run2(pair, f, _retoff(n), ('FixReturnOfficerFull',))
        out.append(('%s (NrComp written %s; 1.4b %s)' % (what, wint(r, g), wint(ro, P1.GCREW[0] + 3 * 0xe4 + 0x38)),
                    returned(r) and (wint(r, g) & M if wint(r, g) is not None else None) == want))
    return out


bcase('CPageBarracks::ReturnOfficer', 'sh3exe', 0x00426300, RO_SYM, 'void', 'FixReturnOfficerFull', 'SH3A-44',
      lambda pair: (name_globals(pair, RO_POOLS), name_func(pair, 0x0043dd20, BM_SHOWOK), [_retoff(32), _retoff(40)])[2],
      _ro_on, 'an officer is not taken off his post when the pool cannot take him (32 candidates)')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::MoveToCareer (FixDismissToPool, SH3A-43)
MC_SYM = '?MoveToCareer@CPageBarracks@@QAEXH@Z'
MC_CALLS = [(0x00412e60, '?FindCareerCrew@CPageBarracks@@QAEHH_N@Z'), (0x00425f30, '?SetQualification@CPageBarracks@@QAEXHH@Z'),
            (0x0041c310, '?GetSkill@CPageBarracks@@QAEMHPAM@Z'), (0x00417f60, P1.GCU), (0x0043dd20, BM_SHOWOK)]
MC_GLOBALS = RO_POOLS + [(0x005fce00, '?g_nPettyOfficers@@3HA'), (0x005fce04, '?g_nSeamen@@3HA')]


def _mcar(grade, pos, na=2, nb=3):
    """MoveToCareer(5) on obj(0) (zeroed; crew figures +0x2108 and skill bars +0x1300 obj(2)): g_crew[18] of grade
    `grade` (petty officer >= 3 -> list A, else list B); FindCareerCrew answers pos (-1: ranks below everybody);
    pool 0 with nA / nB entries (the entries numbered by their NrComp: e[i].id = 1000 + i); category 4
    (GetCategoryUsed: t7cases_fixb_1.GCU_CODE); g_pGame -> m_gameInfo obj(0x60)."""
    b = bytearray(0x2700)
    for base, n in ((0x2108, 108), (0x1300, 12)):
        for i in range(n):
            b[base + 4 * i:base + 4 + 4 * i] = P(obj(2))
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    crew[18 * 0xe4 + 0x38:18 * 0xe4 + 0x3c] = P(4)
    crew[18 * 0xe4 + 0x48:18 * 0xe4 + 0x4c] = P(grade)
    pool = bytearray(0xc + 121 * 0xe4)
    pool[0:0xc] = P(4) + P(na) + P(nb)
    for i in range(121):
        pool[0xc + i * 0xe4 + 0x38:0xc + i * 0xe4 + 0x3c] = P(1000 + i)
    ov = {obj(0): bytes(b), obj(2): bytes(0x100), obj(6): bytes(0xd8) + P(obj(7)), obj(7) + 0x83c: P(BM_GI)}
    return regs(ecx=obj(0)), [5] + [0] * 11, ov, {'?FindCareerCrew@CPageBarracks@@QAEHH_N@Z': pos & M}, [
        P1.GCREW + (bytes(crew),), RO_POOLS[0] + (bytes(pool),), RO_POOLS[1] + (P(0),), MC_GLOBALS[2] + (P(5),),
        MC_GLOBALS[3] + (P(9),), BM_GLOBALS[0] + (P(obj(9)),), G_PGAME + (P(obj(6)),)]


def _mc_setup(pair):
    import emucheck
    name_globals(pair, MC_GLOBALS)
    for va, sym in MC_CALLS:
        name_func(pair, va, sym)
    emucheck.INTRINSICS[P1.GCU] = P1.GCU_CODE


def _mc_on(pair, f):
    _mc_setup(pair)
    pools = ours(pair, RO_POOLS[0][1])[0]
    out = []
    for grade, na, nb, slot_new, slot_old, what in ((4, 2, 3, 32 + 2, 31, 'a petty officer who ranks below everybody '
                                                     '(FindCareerCrew -1) on list A of 2: stored at the end, e[34] (1.4b '
                                                     'copied officer candidate e[31] over e[32] and stored him at e[31])'),
                                                    (1, 2, 3, 62 + 3, 61, 'a seaman on list B of 3: stored at the end, e[65] '
                                                     '(1.4b overwrote e[61], list A\'s last place)')):
        ro, r = run2(pair, f, _mcar(grade, -1, na, nb), ('FixDismissToPool',))
        a_new = pools + 0xc + slot_new * 0xe4 + 0x38
        a_old = pools + 0xc + slot_old * 0xe4 + 0x38
        oo = RO_POOLS[0][0] + 0xc + slot_old * 0xe4 + 0x38
        out.append(('%s (e[%d] NrComp %s, e[%d] %s; 1.4b e[%d] %s)' % (what, slot_new, wint(r, a_new), slot_old,
                                                                     wint(r, a_old), slot_old, wint(ro, oo)),
                    returned(r) and wint(r, a_new) == -1 and wint(r, a_old) is None))
    ro, r = run2(pair, f, _mcar(4, 1), ('FixDismissToPool',))
    out.append(('a petty officer ranked second (pos 1): stored at e[33], the rest shifted, as 1.4b (%s)'
                % wint(r, pools + 0xc + 33 * 0xe4 + 0x38), returned(r) and wint(r, pools + 0xc + 33 * 0xe4 + 0x38) == -1))
    return out


bcase('CPageBarracks::MoveToCareer', 'sh3exe', 0x00426010, MC_SYM, 'void', 'FixDismissToPool', 'SH3A-43',
      lambda pair: (_mc_setup(pair), [_mcar(4, -1), _mcar(1, -1), _mcar(4, 1), _mcar(1, 0), _mcar(4, -1, 30)])[1],
      _cleanup(_mc_on, [P1.GCU]),
      'a man dismissed to the pool who ranks below everybody goes to the end of his list (no overwrite of another '
      'list\'s entry)')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::HireFromPoolAsk (FixHireOfficerPost A3-G1-23, FixFreeHiring SH3A-55)
HP_SYM = '?HireFromPoolAsk@CPageBarracks@@QAEXH_N@Z'
HP_CALLS = [(0x004180c0, '?ShowPoolPage@CPageBarracks@@QAEXH@Z'), (0x00428480, '?UpdateRankSkill@CPageBarracks@@QAEXH@Z'),
            (0x00427420, '?HitOfficer@CPageBarracks@@QAEH_N@Z'), (0x004268d0, '?HireOfficer@CPageBarracks@@QAEXH@Z'),
            (0x0043dd20, BM_SHOWOK), (0x0043dd70, BM_ASK)]
HP_GLOBALS = RO_POOLS + [BP_GLOBALS[1], BP_GLOBALS[3], SLOTPOS, CMODE, RENOWN]


def _hpool(taken=(0, 8, 9), shown=(5,), renown=100.0, cost=50.0, officer=1):
    """HireFromPoolAsk(0, officer) on obj(0) (zeroed): the officer post icons +0x1358 obj(20 + i) (m_state +0x8c 1
    for the posts in `taken`); g_crewSlotPos[0][MapRankIndex(i)].x set for the posts in shown and 0, 8, 9; 3
    officers of at most 10; the player's renown, the candidate e[0]'s renown cost; Ask answers 0 (yes)."""
    b = bytearray(0x2700)
    for i in range(13):
        b[0x1358 + 4 * i:0x135c + 4 * i] = P(obj(20 + i))
    ov = {obj(0): bytes(b)}
    for i in range(13):
        ov[obj(20 + i) + 0x8c] = P(1 if i in taken else 0)
    sp = bytearray(0x60)
    for i in tuple(shown) + (0, 8, 9):
        r = (0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11)[i]
        sp[8 * r:8 * r + 4] = P(1)
    cfg = bytearray(0x40)
    cfg[4:8] = P(10)
    pool = bytearray(0xc + 0xe4)
    pool[0:4] = P(4)
    pool[0xc + 0x3c:0xc + 0x40] = P(f32_(cost))
    return regs(ecx=obj(0)), [0, officer] + [0] * 10, ov, {BM_ASK: 0, '?HitOfficer@CPageBarracks@@QAEH_N@Z': 5}, [
        RO_POOLS[0] + (bytes(pool),), RO_POOLS[1] + (P(0),), BP_GLOBALS[1] + (P(3),), BP_GLOBALS[3] + (bytes(cfg),),
        SLOTPOS + (bytes(sp),), CMODE + (P(0),), RENOWN + (P(f32_(renown)),), BM_GLOBALS[0] + (P(obj(9)),)]


def _hp_setup(pair):
    g = ours(pair, RO_POOLS[1][1])[0]      # (ours reads g_CrewPoolSel ahead of the switch test, a hoisted load)
    next(c for c in CASES if c['name'] == 'CPageBarracks::HireFromPoolAsk')['own_reads'] = [(g, g + 4), (0x005fd918, 0x005fd91c)]
    name_globals(pair, HP_GLOBALS)
    for va, sym in HP_CALLS:
        name_func(pair, va, sym)


def _hp_hired(r):
    c = [c for c in r['calls'] if '?HireOfficer@CPageBarracks@@QAEXH@Z' in c['callee']]
    return c[0]['args'][0] if c else None


def _hp_on(pair, f):
    _hp_setup(pair)
    sw = ('FixHireOfficerPost', 'FixFreeHiring')
    out = []
    for kw, want, what in (({}, 5, 'A3-G1-23: "hire" with posts 0, 8 and 9 taken and post 5 free (shown by the boat '
                             'class): he is hired into post 5 (1.4b: nothing)'),
                            ({'taken': (8,)}, 9, 'A3-G1-23: post 8 taken, 9 free: post 9, as 1.4b'),
                            ({'shown': ()}, None, 'A3-G1-23: posts 0, 8, 9 taken and no other post shown by the boat '
                             'class: nothing'),
                            ({'taken': (), 'renown': 0.0}, None, 'SH3A-55: renown 0, a candidate costing 50: refused '
                             '("not enough renown"; 1.4b hired him for free)'),
                            ({'taken': (), 'renown': -20.0, 'cost': 0.0}, 8, 'SH3A-55: renown -20, a candidate costing '
                             'nothing: hired (A2-B-02)'),
                            ({'taken': (), 'renown': 100.0}, 8, 'SH3A-55: renown 100, cost 50: hired, as 1.4b')):
        ro, r = run2(pair, f, _hpool(**kw), sw)
        out.append(('%s (HireOfficer(%s); 1.4b %s)' % (what, _hp_hired(r), _hp_hired(ro)), returned(r) and _hp_hired(r) == want))
    return out


bcase('CPageBarracks::HireFromPoolAsk', 'sh3exe', 0x0042c770, HP_SYM, 'void', ['FixHireOfficerPost', 'FixFreeHiring'],
      'A3-G1-23', lambda pair: (_hp_setup(pair), [_hpool(), _hpool(taken=(8,)), _hpool(shown=()), _hpool(taken=(), renown=0.0),
                                                  _hpool(taken=(), renown=-20.0, cost=0.0), _hpool(officer=0)])[1],
      _hp_on, 'A3-G1-23: "hire" takes any free officer post the boat class shows; SH3A-55: renown 0 or below no longer '
      'hires for free (a recruit that costs nothing stays free)', sw_entry={'FixFreeHiring': 'SH3A-55'},
      follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")],
      partial='HireFromPoolAsk; FixFreeHiring\'s two HireCrewAsk sites (the same test on the petty officer / seaman '
              'lists) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::BalanceTake (FixWatchPlanFlakCheck, SH3A-41)
BT_SYM = '?BalanceTake@CPageBarracks@@QAEXPAH00_N0PA_N@Z'
BT_CALLS = [(0x00419420, '?SwapCrew@CPageBarracks@@QAE_NHHH@Z'), (0x00418e30, '?GetSpecialType@CPageBarracks@@QAEHH@Z')]


def _btake(cats, reported=1):
    """BalanceTake(cats obj(1), counts obj(2), targets obj(3), low 1, t obj(4), changed obj(5)) on obj(0) (zeroed: no
    compartment damage): the target category 4 (g_CrewRanges 20..23) with a wounded man at 20; the source
    categories cats (5: 23..26 empty, 10: the flak crew 30..33 with a fit seaman at 30); the career (g_pGame ->
    m_gameInfo obj(0x60)): m_reported[3] (+0x1da481, the flak gun's "reported") = reported; GetSpecialType answers
    0; SwapCrew answers 1."""
    rg = bytearray(96)
    for c, (lo, hi) in {4: (20, 23), 5: (23, 26), 10: (30, 33)}.items():
        rg[8 * c:8 * c + 8] = P(lo) + P(hi)
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    crew[20 * 0xe4 + 0x38:20 * 0xe4 + 0x3c] = P(4)
    crew[20 * 0xe4 + 0x58:20 * 0xe4 + 0x5c] = P(1)
    crew[30 * 0xe4 + 0x38:30 * 0xe4 + 0x3c] = P(10)
    crew[30 * 0xe4 + 0x48:30 * 0xe4 + 0x4c] = P(1)
    cl = list(cats) + [-1] * (12 - len(cats))
    ov = {obj(0): bytes(0x2700), obj(1): b''.join(P(c & M) for c in cl), obj(2): bytes(48),
          obj(3): P(4) + P(M) * 11, obj(4): bytes(48), obj(5): b'\x00', obj(6): bytes(0xd8) + P(obj(7)),
          obj(7) + 0x83c: P(BM_GI), BM_GI + 0x1da47e: bytes(6)}
    ov[BM_GI + 0x1da481] = bytes([reported])
    return regs(ecx=obj(0)), [obj(1), obj(2), obj(3), 1, obj(4), obj(5)] + [0] * 6, ov, {
        '?SwapCrew@CPageBarracks@@QAE_NHHH@Z': 1, '?GetSpecialType@CPageBarracks@@QAEHH@Z': 0}, [
        P1.GCREW + (bytes(crew),), P1.GCREWRANGES + (bytes(rg),), G_PGAME + (P(obj(6)),)]


def _bt_setup(pair):
    for va, sym in BT_CALLS:
        name_func(pair, va, sym)


def _bt_swapped(r):
    return [c['args'][:2] for c in r['calls'] if '?SwapCrew@CPageBarracks@@QAE_NHHH@Z' in c['callee']]


def _bt_on(pair, f):
    _bt_setup(pair)
    out = []
    for cats, rep, want, what in (((5, 10), 1, [], 'the flak crew (source category 10) asked for after an empty '
                                   'category 5, the flak gun\'s men already reported: none taken (1.4b tested cats[k] = '
                                   '5 and took him)'),
                                  ((5, 10), 0, [[20, 30]], 'not reported: the flak seaman relieves the wounded man, as '
                                   '1.4b'),
                                  ((10,), 1, [], 'category 10 first, reported: none taken, as 1.4b')):
        ro, r = run2(pair, f, _btake(cats, rep), ('FixWatchPlanFlakCheck',))
        out.append(('%s (swaps %s; 1.4b %s)' % (what, _bt_swapped(r), _bt_swapped(ro)), returned(r) and _bt_swapped(r) == want))
    return out


bcase('CPageBarracks::BalanceTake', 'sh3exe', 0x00428eb0, BT_SYM, 'void', 'FixWatchPlanFlakCheck', 'SH3A-41',
      lambda pair: (_bt_setup(pair), [_btake((5, 10)), _btake((5, 10), 0), _btake((10,)), _btake((10, 5)), _btake((5,))])[1],
      _bt_on, 'the watch plans test the "reported" flag of the flak crew they take men from (the source category)')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateWatch (FixWoundedToBunks, SH3A-52)
UW_SYM = '?UpdateWatch@CPageBarracks@@QAEXH_N@Z'
UW_TC = 'imp:Utils.dll!?GetTimeCompr@@YAMW4E_TimeCompr@@@Z'
UW_RR = '?RebalanceRecovering@CPageBarracks@@QAEXPAH00@Z'
UW_TC_CODE = (bytes.fromhex('837c240412' '7509') + b'\x68' + P(f32_(8.0)) + bytes.fromhex('d90424' '58' 'c3') +
              b'\x68' + P(f32_(1.0)) + bytes.fromhex('d90424' '58' 'c3'))     # GetTimeCompr: 8 for 0x12, else 1
# RebalanceRecovering(cats, counts, targets) (thiscall): copies counts[12] to obj(40)
UW_RR_CODE = (bytes.fromhex('56' '57' '8b742410' 'bf') + P(obj(40)) + bytes.fromhex('b90c000000' 'f3a5' '5f' '5e' 'c20c00'))


def _uwatch():
    """UpdateWatch(0, 0) on obj(0) (zeroed: last day / time 0) with the game time at the last update (g_pGame obj(6)
    -> m_sim obj(7): hours, seconds 0; m_gameInfo obj(0x60)): only the tail runs, the time compression above the
    watch tick's (GetTimeCompr 8 for 0x12, 1 for 4); the crew: categories 0..11 at 10 i .. 10 i + 3, men in
    category c: c % 4."""
    rg = bytearray(96)
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for c in range(12):
        rg[8 * c:8 * c + 8] = P(10 * c) + P(10 * c + 3)
        for j in range(c % 4):
            crew[(10 * c + j) * 0xe4 + 0x38:(10 * c + j) * 0xe4 + 0x3c] = P(c)
    ov = {obj(0): bytes(0x2700), obj(6): bytes(0xd8) + P(obj(7)), obj(7) + 0x824: bytes(8), obj(7) + 0x83c: P(BM_GI)}
    return regs(ecx=obj(0)), [0, 0] + [0] * 10, ov, {}, [
        P1.GCREW + (bytes(crew),), P1.GCREWRANGES + (bytes(rg),), G_PGAME + (P(obj(6)),), CMODE + (P(0),)]


def _uw_setup(pair):
    import emucheck
    name_globals(pair, [CMODE])
    name_func(pair, 0x0042dd50, UW_RR)
    emucheck.INTRINSICS[UW_TC] = UW_TC_CODE
    emucheck.SILENT.add(UW_TC)


def _uw_on(pair, f):
    import emucheck
    _uw_setup(pair)
    emucheck.INTRINSICS[UW_RR] = UW_RR_CODE
    ro, r = run2(pair, f, _uwatch(), ('FixWoundedToBunks',))
    got = [wint(r, obj(40) + 4 * c) for c in range(12)]
    return [('the watch tick moves the wounded to the bunks with counts[] filled: each category\'s crew count (%s)'
             % got, returned(r) and got == [c % 4 for c in range(12)])]


bcase('CPageBarracks::UpdateWatch', 'sh3exe', 0x00436f40, UW_SYM, 'void', 'FixWoundedToBunks', 'SH3A-52',
      lambda pair: (_uw_setup(pair), [_uwatch()])[1], _cleanup(_uw_on, [UW_TC, UW_RR]),
      'the wounded are moved to the bunks with the categories\' real crew counts (1.4b passed an unfilled array)',
      partial='UpdateWatch\'s tail (the time compression above the watch tick); RebalanceRecovering a stub (on: a '
              'copy of the counts it is given)')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::DistributeSailors (FixDiveOfficerPost, A3-G1-22)
DS_SYM = '?DistributeSailors@CPageBarracks@@QAEXXZ'
DS_CALLS = [(0x00428710, '?FillOfficer@CPageBarracks@@QAE_NHH@Z'), (0x00428140, '?MoveToCategory@CPageBarracks@@QAE_NHH_N@Z'),
            (0x00429940, '?RefreshCategory@CPageBarracks@@QAEXH@Z'), (0x0042cd40, '?ApplySkill@CPageBarracks@@QAEXH_N@Z')]


def _dsail(dmg=(6,), free=(8, 9)):
    """DistributeSailors on obj(0) (zeroed, no drag; post frames +0x1d38 obj(2)): the bridge officer g_crew[0]
    present, the posts in `free` empty (the others taken, the crew 13.. empty); the compartments in dmg destroyed
    (m_fCompDamage, page +0x140, 1.0)."""
    b = bytearray(0x2700)
    for i in range(13):
        b[0x1d38 + 4 * i:0x1d3c + 4 * i] = P(obj(2))
    for c in dmg:
        b[0x140 + 4 * c:0x144 + 4 * c] = P(f32_(1.0))
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M if i >= 13 or i in free else i)
    return regs(ecx=obj(0)), [0] * 12, {obj(0): bytes(b), obj(2): bytes(0x100)}, {}, [P1.GCREW + (bytes(crew),)]


def _ds_setup(pair):
    for va, sym in DS_CALLS:
        name_func(pair, va, sym)


def _ds_post(r):
    c = [c['args'][:2] for c in r['calls'] if DS_CALLS[0][1] in c['callee']]
    return c[0][1] if c else None


def _ds_on(pair, f):
    _ds_setup(pair)
    out = []
    for kw, want, what in (({}, 9, 'diving with posts 8 and 9 free and post 8\'s compartment (6) destroyed: the bridge '
                             'officer goes to post 9 (1.4b: post 8, which AssignOfficer refuses at every dive)'),
                            ({'dmg': ()}, 8, 'nothing destroyed: post 8, as 1.4b'),
                            ({'free': (8,)}, None, 'only post 8 free, destroyed: he stays')):
        ro, r = run2(pair, f, _dsail(**kw), ('FixDiveOfficerPost',))
        out.append(('%s (FillOfficer post %s; 1.4b %s)' % (what, _ds_post(r), _ds_post(ro)), returned(r) and _ds_post(r) == want))
    return out


bcase('CPageBarracks::DistributeSailors', 'sh3exe', 0x0042d350, DS_SYM, 'void', 'FixDiveOfficerPost', 'A3-G1-22',
      lambda pair: (_ds_setup(pair), [_dsail(), _dsail(()), _dsail(free=(8,)), _dsail((7,))])[1], _ds_on,
      'diving, the bridge officer skips free posts whose compartment is destroyed',
      follow=[(0x0043def0, "?MapRankIndex@@YAHH@Z")])


# --------------------------------------------------------------------------- sh3.exe: MarkPromotions (FixPromotionMarks, SH3A-25)
MP_GLOBALS = [BP_GLOBALS[0], BP_GLOBALS[1], BP_GLOBALS[2], (0x005fce04, '?g_nSeamen@@3HA'), BP_GLOBALS[3], CMODE,
              P1.GCREWRANGES]


def _mprom(seamen=10, po=3, min_sea=5, min_po=1, min_off=2, max_po=10, grades=(2, 5)):
    """MarkPromotions: category 4 (g_CrewRanges 20..20 + n) with one man per grade in grades (patrols 1,
    experience 1000 over g_crewExperience 0, 10, .. 80); g_nSeamen / g_nPettyOfficers / g_nOfficers 3;
    g_submarineCfg[0] NrMinOff, NrMaxOff 10, NrMaxPO, NrMinPO, NrMinSeamen."""
    crew = bytearray(121 * 0xe4)
    for i in range(121):
        crew[i * 0xe4 + 0x38:i * 0xe4 + 0x3c] = P(M)
    for n, g in enumerate(grades):
        r = (20 + n) * 0xe4
        crew[r + 0x38:r + 0x3c] = P(4)
        crew[r + 0x40:r + 0x44] = P(1)
        crew[r + 0x48:r + 0x4c] = P(g)
        crew[r + 0x60:r + 0x64] = P(f32_(1000.0))
    rg = bytearray(96)
    rg[32:40] = P(20) + P(20 + len(grades))
    cfg = bytearray(0x40)
    cfg[0:0x18] = P(min_off) + P(10) + P(max_po) + P(min_po) + P(30) + P(min_sea)
    return regs(), [0] * 12, {}, {}, [
        P1.GCREW + (bytes(crew),), MP_GLOBALS[0] + (b''.join(P(f32_(10.0 * i)) for i in range(9)),),
        MP_GLOBALS[1] + (P(3),), MP_GLOBALS[2] + (P(po),), MP_GLOBALS[3] + (P(seamen),), MP_GLOBALS[4] + (bytes(cfg),),
        CMODE + (P(0),), P1.GCREWRANGES + (bytes(rg),)]


def _mp_marked(r, base):
    return [r['writes'].get(base + (20 + n) * 0xe4 + 0xd0) for n in range(2)]


def _mp_on(pair, f):
    _bm_setup(pair)
    g = GCREW_OURS4[0]
    out = []
    for kw, want, what in (({}, [1, 1], 'a seaman (grade 2) with 10 seamen over a minimum of 5, and a petty officer '
                             '(grade 5) with 3 over a minimum of 1: both marked for promotion (1.4b: neither, its '
                             'minimum tests inverted and the petty officer\'s against NrMinOff)'),
                            ({'seamen': 5, 'po': 1}, [None, None], 'the boat at its minimum of seamen (5) and of petty '
                             'officers (1): neither marked'),
                            ({'max_po': 3}, [None, 1], 'no room for another petty officer (NrMaxPO 3): the seaman not '
                             'marked, as 1.4b')):
        ro, r = run2(pair, f, _mprom(**kw), ('FixPromotionMarks',))
        out.append(('%s (Prom %s; 1.4b %s)' % (what, _mp_marked(r, g), _mp_marked(ro, P1.GCREW[0])),
                    returned(r) and _mp_marked(r, g) == want))
    return out


bcase('MarkPromotions', 'sh3exe', 0x0043ea60, '?MarkPromotions@@YAHXZ', 'int', 'FixPromotionMarks', 'SH3A-25',
      lambda pair: (name_globals(pair, MP_GLOBALS), [_mprom(), _mprom(5, 1), _mprom(max_po=3), _mprom(4, 4, 6, 5, 3)])[1],
      _mp_on, 'promotion marks: a seaman qualifies with enough seamen left over NrMinSeamen, a petty officer with '
      'enough petty officers left over NrMinPO',
      partial='MarkPromotions; ShowQualPage\'s figure marks (the same tests) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::LoadOfficerFaces (FixBarracksDisplay, SH3A-48)
LOF_SYM = '?LoadOfficerFaces@CPageBarracks@@QAEXXZ'
LOF_SBC = '?SetBitmapChecked@MenuControl@@QAEXHPADIIIMMMM@Z'


def _lof(face):
    """LoadOfficerFaces on obj(0) (the portrait control +0x1160 obj(1)): no pool candidates (pool 0); every officer
    record g_crew[0..12] with face Index (+0x34) `face`."""
    crew = bytearray(121 * 0xe4)
    for i in range(13):
        crew[i * 0xe4 + 0x34:i * 0xe4 + 0x38] = P(face)
    return regs(ecx=obj(0)), [0] * 12, {obj(0) + 0x1160: P(obj(1))}, {}, [
        P1.GCREW + (bytes(crew),), RO_POOLS[0] + (P(0),), RO_POOLS[1] + (P(0),)]


def _lof_frames(r):
    return sorted({c['args'][0] for c in r['calls'] if LOF_SBC in c['callee']})


def _lof_on(pair, f):
    out = []
    for face, what in ((47, 'officer face 47: frame 47 (1.4b 79, past the 77 frames: blank)'),
                       (5, 'officer face 5: frame 5, the same picture as pool frame 5 (1.4b 37, pool face 37\'s frame)')):
        ro, r = run2(pair, f, _lof(face), ('FixBarracksDisplay',))
        out.append(('%s (frames %s; 1.4b %s)' % (what, _lof_frames(r), _lof_frames(ro)), returned(r) and _lof_frames(r) == [face]))
    return out


bcase('CPageBarracks::LoadOfficerFaces', 'sh3exe', 0x00413710, LOF_SYM, 'void', 'FixBarracksDisplay', 'SH3A-48',
      lambda pair: (name_globals(pair, RO_POOLS + [(0x0053e6d8, '?g_OfficerFaces@@3PAY0BAA@DA')]), [_lof(5), _lof(30)])[1],
      _lof_on, 'the officers\' portraits use the face\'s own frame (as the pool candidates do)',
      partial='LoadOfficerFaces; HireOfficer\'s and the details view\'s frame, and BuildQualPage\'s fitted-equipment '
              'picture (the same switch) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageCareerHist::FillText (FixCareerSummaryShips SH3A-08, FixCareerStatusText)
CH_FT = '?FillText@CPageCareerHist@@QAEXXZ'
CH_LOG, CH_CUR = obj(0x51), obj(0x51) + 0x100
# sprintf (cdecl): appends its format's first byte to the log at CH_LOG (cursor at CH_CUR), writes nothing else
CH_SPRINTF = (bytes.fromhex('8B442408' '8B0D') + P(CH_CUR) + bytes.fromhex('8A10' '8811' '41' '890D') + P(CH_CUR) +
              b'\xc3')
CH_KEYS = ['imp:%s!sprintf' % d for d in ('msvcr71.dll', 'MSVCR71.dll')]


def _chft(finished=1, war_over=0, ships=(3, 0, 0)):
    """FillText on obj(0) (m_textBuf +0x110) for career 0 (GetCurrentCareer) after its first patrol (m_curPatrol
    1: last = 0): its records m_careers[0] obj(0x41) (0x5d0 bytes each): record 0 with 2 flotillas (NbFlot +0x5c),
    Finished +0x5c8, WarOver +0x5c9; the battleships sunk (+0x4c) of records 0, 1, 2 = ships; MenuStr answers
    obj(5); sprintf logs its formats' first bytes."""
    gi = obj(0x30)
    recs = bytearray(0x5d0 * 3)
    for n, s in enumerate(ships):
        recs[0x5d0 * n + 0x4c:0x5d0 * n + 0x50] = P(s)
    recs[0x5c:0x60] = P(2)
    recs[0x5c8] = finished
    recs[0x5c9] = war_over
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9a00: bytes(0x600),
          gi + 0x1d9b00: P(1), gi + 0x1d9b28: P(obj(0x41)), obj(0x41): bytes(recs), obj(0): bytes(0x600),
          obj(5): b'x\0', CH_LOG: bytes(0x100), CH_CUR: P(CH_LOG)}
    return (regs(ecx=obj(0)), [0] * 12, ov, {'?GetCurrentCareer@CGameInfo@@QAEHXZ': 0, P1.GETSTR: obj(5)},
            [G_PGAME + (P(obj(0x20)),)])


def _ch_setup(pair):
    import emucheck
    name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ')
    for k in CH_KEYS:
        emucheck.INTRINSICS[k] = CH_SPRINTF
        emucheck.SILENT.add(k)


def _ch_ids(r):
    return [c['args'][0] for c in r['calls'] if P1.GETSTR in c['callee']]


def _ch_fmts(r):
    return bytes(r['writes'].get(CH_LOG + i, 0xff) for i in range(16)).rstrip(b'\xff')


def _ch_on(pair, f):
    _ch_setup(pair)
    sw = ('FixCareerSummaryShips', 'FixCareerStatusText')
    out = []
    ro, r = run2(pair, f, _chft(), sw)
    out.append(('SH3A-08: a career whose last record sank 3 battleships (records 1, 2: none): the battleship line '
                '(string 0x64d) is shown (asked %s; 1.4b %s: it read record 2, the flotilla loop\'s index)'
                % (0x64d in _ch_ids(r), 0x64d in _ch_ids(ro)), returned(r) and 0x64d in _ch_ids(r)))
    out.append(('CAREER-STATUS: a finished career: the status line is formatted with "%%s" (string 0x99) (formats '
                '%r; 1.4b %r: an empty format, the line stays empty)' % (_ch_fmts(r), _ch_fmts(ro)),
                returned(r) and _ch_fmts(r)[:1] == b'%' and 0x99 in _ch_ids(r)))
    ro, r = run2(pair, f, _chft(1, 1), sw)
    out.append(('CAREER-STATUS: finished with the war over: "%%s" twice (0x99, then 0x79d) (formats %r)' % _ch_fmts(r),
                returned(r) and _ch_fmts(r)[:2] == b'%%' and 0x79d in _ch_ids(r)))
    return out


bcase('CPageCareerHist::FillText', 'sh3exe', 0x00463c00, CH_FT, 'void', ['FixCareerSummaryShips', 'FixCareerStatusText'],
      'SH3A-08', lambda pair: (_ch_setup(pair), [_chft(), _chft(0), _chft(1, 1, (0, 0, 2)), _chft(0, 0, (1, 1, 1))])[1],
      _cleanup(_ch_on, CH_KEYS),
      'SH3A-08: the career summary counts the career\'s last record\'s sunk ships; CAREER-STATUS: the status line of a '
      'finished career is shown', sw_entry={'FixCareerStatusText': 'CAREER-STATUS'},
      partial='FillText; FixCareerStatusText\'s CGameInfo key ("WarOver") not run')


# --------------------------------------------------------------------------- sh3.exe: ReloadCareerState (FixCareerFlotillaList, SH3A-09)
RCS_GLOBALS = [(0x005f5f60, '?g_PlayerName@@3PADA'), (0x005f5fa4, '?g_PlayerRank@@3HA'), RENOWN,
               (0x005f5fa8, '?g_playerExperience@@3MA'), CMODE, (0x005f6040, '?g_subVersion@@3HA')]
RCS_CALLS = [(0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ'), (0x0043e580, '?StoreTubeConfig@@YAXXZ'),
             (0x004e86a0, '?PlayerAwardMedals@CGameInfo@@QAEXXZ'), (0x004f0250, '?SaveCareer@CGameInfo@@QAEXH_N@Z')]


def _rcs(flots):
    """ReloadCareerState for career 0 (GetCurrentCareer) after len(flots) patrols (m_curPatrol +0x1d9b00): the
    patrol records m_patrols[0] (+0x1d9944) obj(0x42) (0x6dd8 bytes each, Flotilla +0x5f3c = flots[i]); the career
    records m_careers[0] obj(0x41) (0x5d0 bytes each); the emblem paths m_e0 empty; strcpy real."""
    gi = obj(0x30)
    n = len(flots)
    pats = bytearray(0x6dd8 * n)
    for i, fl in enumerate(flots):
        pats[0x6dd8 * i + 0x5f3c:0x6dd8 * i + 0x5f40] = P(fl)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9900: bytes(0x700), gi + 0x1d9b00: P(n),
          gi + 0x1d9944: P(obj(0x42)), gi + 0x1d9b28: P(obj(0x41)), obj(0x41): bytes(0x5d0 * n), obj(0x42): bytes(pats)}
    return (regs(), [0] * 12, ov, {'?GetCurrentCareer@CGameInfo@@QAEHXZ': 0},
            [G_PGAME + (P(obj(0x20)),), RCS_GLOBALS[0] + (b'Kaleun\0',)])


def _rcs_setup(pair):
    name_globals(pair, RCS_GLOBALS)
    for va, sym in RCS_CALLS:
        name_func(pair, va, sym)
    crt_real(('strcpy',))


def _rcs_on(pair, f):
    _rcs_setup(pair)
    out = []
    for flots, want, what in (((905, 905, 0), 2, 'patrols in flotillas 905, 905, 0: two flotillas listed (1.4b: one, its '
                               'scan read the cleared entry 1, 0, as a match)'),
                              ((905, 906, 905), 2, 'flotillas 905, 906, 905: two, as 1.4b')):
        ro, r = run2(pair, f, _rcs(flots), ('FixCareerFlotillaList',))
        last = obj(0x41) + 0x5d0 * (len(flots) - 1) + 0x5c
        out.append(('%s (NbFlot %s; 1.4b %s)' % (what, wint(r, last), wint(ro, last)), returned(r) and wint(r, last) == want))
    return out


bcase('ReloadCareerState', 'sh3exe', 0x0043eca0, '?ReloadCareerState@@YAXXZ', 'void', 'FixCareerFlotillaList', 'SH3A-09',
      lambda pair: (_rcs_setup(pair), [_rcs((905, 905, 0)), _rcs((905, 906, 905)), _rcs((0,)), _rcs((905, 0, 0, 906))])[1],
      _cleanup(_rcs_on, ['imp:msvcr71.dll!strcpy', 'imp:MSVCR71.dll!strcpy']),
      'the career\'s flotilla list scans only the entries found so far')


# --------------------------------------------------------------------------- sh3.exe: LoadPlayerSubmarine (FixRadarModelLookup SH3A-21, FixDepartureBaseLookup SH3A-19)
LPS_FCS = '?FindCrewSlotForQual@@YAXPAH0H@Z'
# FindCrewSlotForQual(comp, slot, qual) (cdecl): the radar operator's station (qual 6) found (0, 0), any other -1
LPS_FCS_CODE = bytes.fromhex('8B44240C' '83F806' '7515' '8B442404' 'C70000000000' '8B442408' 'C70000000000' 'C3'
                             '8B442404' 'C700FFFFFFFF' '8B442408' 'C700FFFFFFFF' 'C3')
LPS_GLOBALS = [CMODE, (0x005f6040, '?g_subVersion@@3HA'), (0x005fd914, '?g_gameMode@@3HA')]


def _lps(radar_sub=(7, 8), mode=1, base_listed=False, dep=(10.5, 52.25)):
    """LoadPlayerSubmarine(0) with the career (g_pGame -> m_gameInfo obj(0x30), zeroed) of boat type 2: the radar
    upgrade 0x4fb (m_upgrades[4] +0x1d9ea0) whose entry m_equip[4].m_sub[0] (+0x2029b0 + 4 * 0x3708 + 0x148) lists
    the types radar_sub; the radar station present (FindCrewSlotForQual); g_gameMode mode; the career's flotilla
    m_flotList[0] (+0x1fe9dc) 0x386 -> m_flotillas[0] (+0x236358: one base, Base 753 or, base_listed, 755), the home
    base m_startLocation (+0x1d9e48) 5, CrtPort 0, the stored departure point (+0x1d9e50) dep."""
    gi = obj(0x30)
    eq4 = gi + 0x2029b0 + 4 * 0x3708
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9900: bytes(0x41500),
          gi + 0x236358: bytes(0x7800)}
    ov[gi + 0x1d9e3c] = P(0) + bytes(8) + P(5) + P(0) + struct.pack('<2d', *dep) + P(f32_(90.0))
    ov[gi + 0x1d9ea0] = P(0x4fb)
    ov[gi + 0x1fe9dc] = P(0x386)
    ov[eq4 + 0x148] = P(radar_sub[0]) + P(radar_sub[1])
    ov[gi + 0x236358 + 0x1520] = P(1) + P(755 if base_listed else 753)
    return regs(), [0] * 12, ov, {LPS_FCS: 0}, [G_PGAME + (P(obj(0x20)),), CMODE + (P(2),), LPS_GLOBALS[1] + (P(0),),
                                                 LPS_GLOBALS[2] + (P(mode),)]


def _lps_setup(pair):
    import emucheck
    name_globals(pair, LPS_GLOBALS)
    name_func(pair, 0x0043df60, LPS_FCS)
    emucheck.INTRINSICS[LPS_FCS] = LPS_FCS_CODE
    emucheck.SILENT.add(LPS_FCS)


def _lps_n(r, what):
    return sum(1 for c in r['calls'] for n in c['callee'] if what in n)


def _lps_on(pair, f):
    _lps_setup(pair)
    sw = ('FixRadarModelLookup', 'FixDepartureBaseLookup')
    out = []
    ro, r = run2(pair, f, _lps((7, 8), 0), sw)
    ro2, r2 = run2(pair, f, _lps((2, 8), 0), sw)
    out.append(('SH3A-21: a radar whose entry does not list the boat type: no R01 model written (%d strings; listed: %d; '
                '1.4b %d: the entry\'s third name)' % (_lps_n(r, 'SetPrivateProfileString'), _lps_n(r2, 'SetPrivateProfileString'),
                                                       _lps_n(ro, 'SetPrivateProfileString')),
                returned(r) and _lps_n(r, 'SetPrivateProfileString') == _lps_n(r2, 'SetPrivateProfileString') - 1 ==
                _lps_n(ro, 'SetPrivateProfileString') - 1))
    ro, r = run2(pair, f, _lps(), sw)
    out.append(('SH3A-19: the home base not in the flotilla\'s base list: the stored departure point written back, no '
                'mission lookup (points %d, missions %d; 1.4b points %d from an unset slot, missions %d)'
                % (_lps_n(r, 'SetPrivateProfileDouble'), _lps_n(r, 'Deserialize'), _lps_n(ro, 'SetPrivateProfileDouble'),
                   _lps_n(ro, 'Deserialize')),
                returned(r) and _lps_n(r, 'SetPrivateProfileDouble') == 2 and _lps_n(r, 'Deserialize') == 0))
    ro, r = run2(pair, f, _lps(dep=(0.0, 0.0)), sw)
    out.append(('A2-B-03: the same with no departure point ever set (0 / 0): nothing written, the file keeps its last '
                '(points %d)' % _lps_n(r, 'SetPrivateProfileDouble'), returned(r) and _lps_n(r, 'SetPrivateProfileDouble') == 0))
    return out


bcase('LoadPlayerSubmarine', 'sh3exe', 0x00444e80, '?LoadPlayerSubmarine@@YAX_N@Z', 'void',
      ['FixRadarModelLookup', 'FixDepartureBaseLookup'], 'SH3A-21',
      lambda pair: (_lps_setup(pair), [_lps(), _lps((2, 8)), _lps(mode=0), _lps(base_listed=True), _lps(dep=(0.0, 0.0))])[1],
      _cleanup(_lps_on, [LPS_FCS]), 'SH3A-21: no radar model for a boat type its entry does not list; SH3A-19: a home '
      'base missing from the flotilla\'s list keeps the stored departure point', sw_entry={'FixDepartureBaseLookup': 'SH3A-19'},
      partial='LoadPlayerSubmarine; FixDepartureBaseLookup\'s UpdateCareerRank site not run')


# --------------------------------------------------------------------------- sh3.exe: UpdateCareerAfterDays (FixFlotillaLastDay, A3-G1-09)
def _ucad(day=31, month=7):
    """UpdateCareerAfterDays at the career date 1941-month-day (g_startYear..): the career (g_pGame -> m_gameInfo
    obj(0x30)) with flotilla 0x386 selected (m_flotillaIdx +0x1d9e3c 0, m_flotList +0x1fe9dc [0x386, 0x387]); two
    flotillas (m_nbFlotilla +0x236350, m_flotillas +0x236358, 0x7800 bytes each, one period each): 0x386 from
    1939-01 to 1941-07, 0x387 from 1941-01 to 1945-05."""
    gi = obj(0x30)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9e3c: P(0),
          gi + 0x1fe9dc: P(0x386) + P(0x387) + P(M) * 8, gi + 0x236350: P(2)}
    for f, (fid, d0, m0, d1, m1) in enumerate(((0x386, 1939, 1, 1941, 7), (0x387, 1941, 1, 1945, 5))):
        b = gi + 0x236358 + 0x7800 * f
        ov[b] = P(fid)
        ov[b + 0x1520] = P(1)
        ov[b + 0x149c] = P(d0)
        ov[b + 0x14d0] = P(m0)
        ov[b + 0x159c] = P(d1)
        ov[b + 0x15c4] = P(m1)
    return regs(), [0] * 12, ov, {}, [G_PGAME + (P(obj(0x20)),), CAREER_DATE[0] + (P(1941),),
                                     CAREER_DATE[1] + (P(month),), CAREER_DATE[2] + (P(day),)]


def _ucad_on(pair, f):
    name_globals(pair, CAREER_DATE[:3])
    gi = obj(0x30)
    out = []
    for kw, want, what in (({}, (0x386, 0x387, 0), 'on 31 July 1941, the last day of flotilla 0x386: it is still listed '
                             'and stays selected (1.4b dropped it a day early: list [0x387], the boat moved without the '
                             'transfer message)'),
                            ({'day': 30}, (0x386, 0x387, 0), 'on 30 July: both, as 1.4b')):
        ro, r = run2(pair, f, _ucad(**kw), ('FixFlotillaLastDay',))
        got = (wint(r, gi + 0x1fe9dc), wint(r, gi + 0x1fe9e0), wint(r, gi + 0x1d9e3c))
        old = (wint(ro, gi + 0x1fe9dc), wint(ro, gi + 0x1fe9e0), wint(ro, gi + 0x1d9e3c))
        out.append(('%s (list %s; 1.4b %s)' % (what, got, old), returned(r) and got == want))
    return out


bcase('UpdateCareerAfterDays', 'sh3exe', 0x00442760, '?UpdateCareerAfterDays@@YAXXZ', 'void', 'FixFlotillaLastDay',
      'A3-G1-09', lambda pair: (name_globals(pair, CAREER_DATE[:3]), [_ucad(), _ucad(30), _ucad(1, 8), _ucad(31, 5)])[1],
      _ucad_on, 'a flotilla is available to the last day (31) of its last month',
      partial='UpdateCareerAfterDays; UpdateAvailableFlotillas (the same test) not run')


# --------------------------------------------------------------------------- sh3.exe: CMsgList::Save (FixSavedCrewReports, SIM-208)
MS_GA = '?GetActive@CMsgList@@QAEPAUCMsgRecord@@PAVCGameSim@@H@Z'
MS_INT = 'imp:filemanager.dll!?SetPrivateProfileInt@CIniFile@@UAE_NPBD0H0@Z'
# GetActive(sim, idx) (thiscall): the record obj(10) + 0x40 idx (MsgId 100 + idx)
MS_GA_CODE = bytes.fromhex('8B442408' 'C1E006' '05') + P(obj(10)) + b'\xc2\x08\x00'


def _msave(n=3):
    """CMsgList::Save("x", 0) on obj(0x20)'s list: g_pGame obj(0x20) -> m_sim obj(0x21) -> m_gameInfo obj(0x30),
    m_msgLists[0] (+0xa4) with n reports (m_count +4), all still active (GetActive: record idx)."""
    gi = obj(0x30)
    recs = bytearray(0x40 * 4)
    for i in range(4):
        recs[0x40 * i + 0xc:0x40 * i + 0x1c] = P(100 + i) + P(f32_(1.0)) + P(f32_(60.0)) + P(0)
    return regs(ecx=gi + 0xa4), [obj(5), 0] + [0] * 10, {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi),
                                                       gi + 0xa4: P(0) + P(n) + P(0), obj(10): bytes(recs),
                                                       obj(5): b'x\0'}, {}, [G_PGAME + (P(obj(0x20)),)]


def _ms_setup(pair):
    import emucheck
    name_func(pair, 0x004dba50, MS_GA)
    emucheck.INTRINSICS[MS_GA] = MS_GA_CODE


def _ms_ids(r):
    return [c['args'][2] for c in r['calls'] if MS_INT in c['callee'] and len(c['args']) > 2 and
            100 <= c['args'][2] < 104]      # (the MsgId keys)


def _ms_on(pair, f):
    _ms_setup(pair)
    ro, r = run2(pair, f, _msave(), ('FixSavedCrewReports',))
    return [('three queued crew reports: all three saved (MsgId %s; 1.4b %s: the first one three times)'
             % (_ms_ids(r), _ms_ids(ro)), returned(r) and _ms_ids(r) == [100, 101, 102])]


bcase('CMsgList::Save', 'sh3exe', 0x004dbae0, '?Save@CMsgList@@UAEXPBDH@Z', 'void', 'FixSavedCrewReports', 'SIM-208',
      lambda pair: (_ms_setup(pair), [_msave(), _msave(1), _msave(0)])[1], _cleanup(_ms_on, [MS_GA]),
      'every queued crew report is saved (in order, sections numbered 0, 1, 2...)',
      partial='Save with every report active; a report that times out during the save not run')


# --------------------------------------------------------------------------- sh3.exe: CPageCareerNew::Message (FixNewCareerCancel, A3-G1-03)
CN_GLOBALS = [(0x005f5fa8, '?g_playerExperience@@3MA'), (0x005f5fa4, '?g_PlayerRank@@3HA'), CAREER_DATE[5],
              BM_GLOBALS[0]]


def _cnew(patrols=2, answer=1):
    """CPageCareerNew::Message(0xaaaa0004, "New career" 0x3000001, 0) on obj(0): the current career (g_pGame ->
    m_gameInfo obj(0x30)) with `patrols` patrols (m_curPatrol +0x1d9b00), 7 days in base; the player's experience
    55, rank 3, g_daysAtBase 2; the confirmation (g_pExitPrompt_r3 obj(9)) answers `answer` (1: No)."""
    gi = obj(0x30)
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9b00: P(patrols), gi + 0x1d9904: P(7)}
    return regs(ecx=obj(0)), [0xaaaa0004, 0x3000001, 0] + [0] * 9, ov, {BM_ASK: answer}, [
        G_PGAME + (P(obj(0x20)),), CN_GLOBALS[0] + (P(f32_(55.0)),), CN_GLOBALS[1] + (P(3),), CN_GLOBALS[2] + (P(2),),
        CN_GLOBALS[3] + (P(obj(9)),)]


def _cn_setup(pair):
    name_globals(pair, CN_GLOBALS)
    name_func(pair, 0x0043dd70, BM_ASK)


def _cn_on(pair, f):
    _cn_setup(pair)
    xp, rank = ours(pair, CN_GLOBALS[0][1])[0], ours(pair, CN_GLOBALS[1][1])[0]
    out = []
    for kw, want, what in (({}, (None, None), '"New career", then "No": experience and rank untouched (1.4b zeroed the '
                             'experience and set rank 10 before asking)'),
                            ({'answer': 0}, (0, 10), '"Yes": experience 0, rank 10, as 1.4b'),
                            ({'patrols': 0}, (0, 10), 'no patrol yet (no question): reset, as 1.4b')):
        ro, r = run2(pair, f, _cnew(**kw), ('FixNewCareerCancel',))
        got = (wint(r, xp), wint(r, rank))
        out.append(('%s (experience, rank %s; 1.4b %s)' % (what, got, (wint(ro, CN_GLOBALS[0][0]), wint(ro, CN_GLOBALS[1][0]))),
                    returned(r) and got == want))
    return out


bcase('CPageCareerNew::Message', 'sh3exe', 0x00450920, '?Message@CPageCareerNew@@UAEHHII@Z', 'int', 'FixNewCareerCancel',
      'A3-G1-03', lambda pair: (_cn_setup(pair), [_cnew(), _cnew(answer=0), _cnew(0)])[1], _cn_on,
      'a "New career" cancelled at the confirmation leaves the career\'s experience, rank and emblem as they were',
      partial='CPageCareerNew::Message; LoadCareer\'s mode-1 experience restore (part b) not run')


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::LoadCareerList (FixProfileScanKeepsRank, A3-G2-18)
LCL_GLOBALS = [(0x005f5fa4, '?g_PlayerRank@@3HA'), (0x005f6014, '?g_PlayerMedals@@3PAHA'), (0x005f5f60, '?g_PlayerName@@3PADA')]
LCL_RETS = {'imp:%s!%s' % (d, n): v for d in ('msvcr71.dll', 'MSVCR71.dll')
            for n, v in (('_findfirst', 1), ('_findnext', M), ('strcmp', 0), ('_chdir', 0), ('_getcwd', 0))}


def _lcl():
    """LoadCareerList on the career obj(0x30) (zeroed): the careers folder holds only "." / ".." (_findfirst a
    handle, strcmp 0, _findnext -1): no profile to scan; the player's rank 4 (g_PlayerRank), medals 7."""
    return regs(ecx=obj(0x30)), [0] * 12, {obj(0x30) + 0x1d9900: bytes(0x700)}, dict(LCL_RETS), [
        LCL_GLOBALS[0] + (P(4),), LCL_GLOBALS[1] + (P(7) * 10,), LCL_GLOBALS[2] + (b'Kaleun\0',)]


def _lcl_setup(pair):
    g = ours(pair, LCL_GLOBALS[0][1])[0]      # (ours saves the rank before the scan, also with the switch off)
    next(c for c in CASES if c['name'] == 'CGameInfo::LoadCareerList')['own_reads'] = [(g, g + 4)]
    name_globals(pair, LCL_GLOBALS)


def _lcl_on(pair, f):
    name_globals(pair, LCL_GLOBALS)
    rk, md = ours(pair, LCL_GLOBALS[0][1])[0], ours(pair, LCL_GLOBALS[1][1])[0]
    ro, r = run2(pair, f, _lcl(), ('FixProfileScanKeepsRank',))
    medals = [wint(r, md + 4 * i) for i in range(10)]
    return [('after the profile scan the player\'s own rank is put back (4) and the medals start as none (-1) before '
             'his own files are read (rank %s, medals %s; 1.4b wrote neither: the last scanned profile\'s stayed)'
             % (wint(r, rk), medals[:3]), returned(r) and wint(r, rk) == 4 and medals == [-1] * 10)]


bcase('CGameInfo::LoadCareerList', 'sh3exe', 0x004f0920, '?LoadCareerList@CGameInfo@@QAEXXZ', 'void',
      'FixProfileScanKeepsRank', 'A3-G2-18', lambda pair: (_lcl_setup(pair), [_lcl()])[1], _lcl_on,
      'the career list scan keeps the player\'s rank and does not carry other profiles\' medals over',
      partial='an empty careers folder; the other profiles\' ReInitCareerFile (which changes the rank) a stub')


# --------------------------------------------------------------------------- sh3.exe: CMapWaypoint::Save (FixSaveKeepsCourse, A3-G2-13)
MW_CALLS = [(0x004acc40, '?Attach@CMapWaypoint@@QAEXPAUsUnitContact@@@Z'),
            (0x004ac9c0, '?DropReached@CMapWaypoint@@QAE_NPAVCUnit@@@Z'), (0x004ab520, '?Save@CMapTool@@UAEXPAVCIniFile@@@Z')]


def _mwsave(points=1, unit=True):
    """CMapWaypoint::Save(ini obj(9)) on obj(0): m_contact +0x40 -> obj(1) = the player's contact obj(2) (m_pSubObj
    +0xf8 obj(3) -> m_unit +0x28 obj(4), or none); m_points +0x24 as the memory has it."""
    return regs(ecx=obj(0)), [obj(9)] + [0] * 11, {obj(0) + 0x40: P(obj(1)), obj(1): P(obj(2)),
                                                    obj(2) + 0xf8: P(obj(3) if unit else 0), obj(3) + 0x28: P(obj(4))}, {}


def _mw_setup(pair):
    for va, sym in MW_CALLS:
        name_func(pair, va, sym)


def _mw_calls(r):
    return [n.split('@')[0][1:] for c in r['calls'] for n in c['callee'] if n in [s for _, s in MW_CALLS]]


def _mw_on(pair, f):
    _mw_setup(pair)
    ro, r = run2(pair, f, _mwsave(), ('FixSaveKeepsCourse',))
    return [('saving the course: the tool is attached to the player\'s unit first (as the first map draw does), then '
             'DropReached and the save (%s; 1.4b %s)' % (_mw_calls(r), _mw_calls(ro)),
             returned(r) and _mw_calls(r)[:1] == ['Attach'] and _mw_calls(ro)[:1] != ['Attach'])]


bcase('CMapWaypoint::Save', 'sh3exe', 0x004ace40, '?Save@CMapWaypoint@@UAEXPAVCIniFile@@@Z', 'void', 'FixSaveKeepsCourse',
      'A3-G2-13', lambda pair: (_mw_setup(pair), [_mwsave(), _mwsave(unit=False)])[1], _mw_on,
      'a saved course is attached to the player\'s unit before the save (no lost course, no dropped first waypoint)',
      own_reads=[(obj(0) + 0x24, obj(0) + 0x28)],     # (ours tests m_points under the master switch's guard first)
      partial='Save\'s calls; Attach and DropReached stubs')


# --------------------------------------------------------------------------- sh3.exe: CPagePatrolHist::ShowPatrol (FixPatrolReportRank, A3-G1-05)
PH_RANK = 0x148     # SCareer::m_rank


def _phrank(rec_rank=11, promoted=1):
    """CPagePatrolHist::ShowPatrol(0) on obj(0) (t7cases_fixb_1._phist's set-up without its CRT intrinsics: career 0,
    one patrol, the patrol record obj(0x40) (promoted +0x6dd0), the career record obj(0x41) (Rank +0x148 = rec_rank,
    emblem "NULL": _strcmpi 0)); the player's rank now (g_PlayerRank) 5."""
    gi = obj(0x30)
    rec = bytearray(0x5d0)
    rec[PH_RANK:PH_RANK + 4] = P(rec_rank)
    pat = bytearray(0x6dd8)
    pat[0x6dd0] = promoted
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9b00: P(1), gi + 0x1d9944: P(obj(0x40)),
          gi + 0x1d9b28: P(obj(0x41)), obj(0x40): bytes(pat), obj(0x41): bytes(rec)}
    return regs(ecx=obj(0)), [0] * 12, ov, {'?GetCurrentCareer@CGameInfo@@QAEHXZ': 0, 'imp:msvcr71.dll!_strcmpi': 0,
                                           P1.GETSTR: obj(5)}, [G_PGAME + (P(obj(0x20)),), RCS_GLOBALS[1] + (P(5),)]


def _ph_setup(pair):
    import emucheck
    for k in CH_KEYS:       # (sprintf a silent no-op: the formats are .rdata literals the images place apart)
        emucheck.INTRINSICS[k] = b'\xc3'
        emucheck.SILENT.add(k)
    name_func(pair, 0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ')
    name_globals(pair, [RCS_GLOBALS[1]])


def _ph_ranks(r):
    return [c['args'][0] - 0xa0 for c in r['calls'] if P1.GETSTR in c['callee'] and 0xa0 <= c['args'][0] <= 0xb0]


def _ph_on(pair, f):
    _ph_setup(pair)
    out = []
    for kw, want, what in (({}, [11], 'a patrol whose promotion gave rank 11, the player now rank 5: the report shows '
                             'rank 11'), ({'rec_rank': 3}, [5], 'a record rank outside 10..13: the rank now, as 1.4b')):
        ro, r = run2(pair, f, _phrank(**kw), ('FixPatrolReportRank',))
        out.append(('%s (rank strings %s; 1.4b %s)' % (what, _ph_ranks(r), _ph_ranks(ro)), returned(r) and _ph_ranks(r) == want))
    return out


bcase('CPagePatrolHist::ShowPatrol (FixPatrolReportRank)', 'sh3exe', 0x00462500, '?ShowPatrol@CPagePatrolHist@@QAEXH@Z',
      'void', 'FixPatrolReportRank', 'A3-G1-05',
      lambda pair: (_ph_setup(pair), [_phrank(), _phrank(3), _phrank(12, 0)])[1], _cleanup(_ph_on, CH_KEYS),
      'a patrol report shows the rank that patrol\'s promotion gave, not the rank the player has now')


# --------------------------------------------------------------------------- sh3.exe: CPageCareerMain::Message (FixStartYearBoatType, A3-G1-04)
CM_CALLS = [(0x0044ed30, '?UpdateSubType@CPageCareerMain@@QAEXXZ'), (0x0044ee70, '?HideDuplicateFlotillas@CPageCareerMain@@QAEXXZ'),
            (0x0044f700, '?UpdateFlotillas@CPageCareerMain@@QAEX_N@Z'), (0x0044fce0, '?UpdateBase@CPageCareerMain@@QAEXXZ')]


def _cmyear(year=3):
    """CPageCareerMain::Message(0xaaaa000e, year list 0x64000009, year) on obj(0): the flotilla list m_flotillaList
    (+0x234) obj(1) with a fake vtable (Clear); the career via g_pGame obj(0x20) -> obj(0x21) -> obj(0x30)."""
    ov = {obj(0) + 0x234: P(obj(1)), obj(1): P(obj(5)), obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(obj(0x30))}
    ov.update(fake_vtable(obj(5), 0x40))
    return regs(ecx=obj(0)), [0xaaaa000e, 0x64000009, year] + [0] * 9, ov, {}, [G_PGAME + (P(obj(0x20)),)]


def _cm_setup(pair):
    for va, sym in CM_CALLS:
        name_func(pair, va, sym)


def _cm_calls(r):
    return [n.split('@')[0][1:] for c in r['calls'] for n in c['callee'] if n in [s for _, s in CM_CALLS]]


def _cm_on(pair, f):
    _cm_setup(pair)
    ro, r = run2(pair, f, _cmyear(), ('FixStartYearBoatType',))
    want = ['UpdateFlotillas', 'UpdateBase', 'UpdateSubType', 'HideDuplicateFlotillas']
    return [('another start year: the boat type is taken after the new year\'s flotilla list is built (%s; 1.4b %s: '
             'from the previous year\'s list)' % (_cm_calls(r), _cm_calls(ro)), returned(r) and _cm_calls(r) == want)]


bcase('CPageCareerMain::Message (start year)', 'sh3exe', 0x0044fe50, '?Message@CPageCareerMain@@UAEHHII@Z', 'int',
      'FixStartYearBoatType', 'A3-G1-04', lambda pair: (_cm_setup(pair), [_cmyear(), _cmyear(0)])[1], _cm_on,
      'the boat type of a new career follows the chosen year\'s flotilla list',
      partial='the page\'s calls; UpdateSubType / UpdateFlotillas / UpdateBase stubs')


# --------------------------------------------------------------------------- sh3.exe: CPageCareerMain::Message (FixCareerStartEntry, SH3A-22)
CS_CALLS = CM_CALLS + [(0x004e2350, '?DeleteCareerFiles@CGameInfo@@QAEX_N@Z'), (0x004e24a0, '?DeleteCareersCfg@CGameInfo@@QAEXXZ'),
                       (0x004e24e0, '?RemovePlayerFolder@CGameInfo@@QAEXXZ'), (0x00445b60, '?SetCampaignDate@@YAXH@Z'),
                       (0x004028a0, '?GetGameObject@@YAPAUsRuntimeInstance@@I@Z'), (0x0040ac20, '?UpdateRoom@CPageTorpedo@@QAEXXZ'),
                       (0x0045f1f0, '?InitBoat@CPageUboat@@QAEXXZ'), (0x0045c7f0, '?PickBoatName@CPageUboat@@QAEXXZ'),
                       (0x00440b20, '?GetYearPeriod@@YAHXZ'), (0x004f8af0, '?SetCrewConfig@CGameInfo@@QAEXH@Z'),
                       (0x00440900, '?PrepareCareerStart@@YAXXZ'), (0x004f8d70, '?NewCareerSlot@CGameInfo@@QAEXPAH@Z'),
                       (0x004e2590, '?ApplyAcademyBonus@CGameInfo@@QAEXXZ'), (0x00451650, '?SyncDate@CPageCareerMenu@@QAEXXZ'),
                       (0x004ceb80, '?Open@MenuPage@@QAEXIM@Z')]
CS_GLOBALS = CAREER_DATE[:3] + [RENOWN, (0x005f5f60, '?g_PlayerName@@3PADA'), (0x005fd920, '?g_nbCareer@@3HA'),
                                (0x005f5fa8, '?g_playerExperience@@3MA')]


def _cstart(year_idx=3):
    """CPageCareerMain::Message(0xaaaa0004, "Start" 0x64000005, 0) on obj(0): player "K", one career (g_nbCareer,
    m_curCareer +0x1d9ce8 0), experience 55; the chosen year 1939 + year_idx (m_yearIdx +0x1d9e44); flotilla 0x386
    (m_flotList +0x1fe9dc, m_flotillaIdx 0) with the starting entries 1939-9, 1941-3, 1942-6 (no 1940; m_date
    +0x149c, m_month +0x14d0, PlayerStartRenown +0x14f8 100/200/300); GetGameObject answers obj(0x50)."""
    gi, fl = obj(0x30), obj(0x30) + 0x236358
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9ce8: P(0), gi + 0x1d9e44: P(year_idx),
          gi + 0x1d9e3c: P(0), gi + 0x1fe9dc: P(0x386), fl: bytes(0x1600), obj(0x50): bytes(0x900)}
    ov[fl + 0xc] = P(3)
    ov[fl + 0x149c] = P(1939) + P(1941) + P(1942)
    ov[fl + 0x14d0] = P(9) + P(3) + P(6)
    ov[fl + 0x14f8] = P(f32_(100.0)) + P(f32_(200.0)) + P(f32_(300.0))
    return regs(ecx=obj(0)), [0xaaaa0004, 0x64000005, 0] + [0] * 9, ov, {CS_CALLS[8][1]: obj(0x50), CS_CALLS[12][1]: 1}, [
        G_PGAME + (P(obj(0x20)),), CS_GLOBALS[4] + (b'K\0',), CS_GLOBALS[5] + (P(1),), CS_GLOBALS[6] + (P(f32_(55.0)),)]


def _cs_setup(pair):
    for va, sym in CS_CALLS:
        name_func(pair, va, sym)
    name_globals(pair, CS_GLOBALS)


def _cs_on(pair, f):
    _cs_setup(pair)
    y, m = ours(pair, CS_GLOBALS[0][1])[0], ours(pair, CS_GLOBALS[1][1])[0]
    rn = ours(pair, RENOWN[1])[0]
    out = []
    for yi, want, what in ((3, (1942, 6, 300.0), 'start in 1942 with a flotilla whose entries skip 1940: the 1942 entry '
                            '(June 1942, renown 300)'),
                           (2, (1941, 3, 200.0), 'start in 1941: the 1941 entry'),
                           (0, (1939, 9, 100.0), 'start in 1939: the first entry, as 1.4b')):
        ro, r = run2(pair, f, _cstart(yi), ('FixCareerStartEntry',))
        got = (wint(r, y), wint(r, m), wfloat(r, rn))
        old = (wint(ro, CS_GLOBALS[0][0]), wint(ro, CS_GLOBALS[1][0]), wfloat(ro, RENOWN[0]))
        out.append(('%s (date, renown %s; 1.4b %s)' % (what, got, old), returned(r) and got == want))
    return out


bcase('CPageCareerMain::Message (start)', 'sh3exe', 0x0044fe50, '?Message@CPageCareerMain@@UAEHHII@Z', 'int',
      'FixCareerStartEntry', 'SH3A-22', lambda pair: (_cs_setup(pair), [_cstart(3), _cstart(2), _cstart(0)])[1], _cs_on,
      'a new career starts from the flotilla\'s entry for the chosen year (date and starting renown)',
      partial='the page\'s "Start"; the career set-up calls stubs')


# --------------------------------------------------------------------------- sh3.exe: CPageFinal::ResetAlpha (FixSaveExitFlag, A3-G1-01)
PFQ_FNB = '?FindNearbyBase@@YAPAUCBaseUnitD@@HPAUCMissionObjectives@@HHM@Z'     # (1.4b's map name)


def _pfq(state, quit=1):
    """t7cases_fixb_3._pfa (career end page, g_gameMode 1) with the "Save and exit" flag m_quitAfterSave
    (+0x1da37c) = quit and the end state `state' (0x4d: the state QuitGame sets; 0x52: the boat was lost)."""
    regs_, args, ov, rets, data = P3._pfa(state)
    ov[P3.PF_GI + 0x1da37c] = bytes([quit, 0, 0, 0])
    return regs_, args, ov, rets, data


def _pfq_on(pair, f):
    try:
        out = []
        for st, want, what in ((0x52, False, 'the boat lost after an earlier "Save and exit" click: the page does not '
                                'offer "exit" (string 0xaf)'), (0x4d, True, 'state 0x4d (QuitGame\'s): "exit", as 1.4b')):
            ro, r = run2(pair, f, _pfq(st), ('FixSaveExitFlag',))
            out.append(('%s (0xaf asked: %s; 1.4b %s)' % (what, 0xaf in P3._pfa_ids(r), 0xaf in P3._pfa_ids(ro)),
                        returned(r) and (0xaf in P3._pfa_ids(r)) == want))
        return out
    finally:
        P3._pfa_hooks(False)


bcase('CPageFinal::ResetAlpha (FixSaveExitFlag)', 'sh3exe', 0x00455f60, '?ResetAlpha@CPageFinal@@UAEXXZ', 'void',
      'FixSaveExitFlag', 'A3-G1-01',
      lambda pair: (P3.name_callees3(pair, 0x00455f60, '?ResetAlpha@CPageFinal@@UAEXXZ', P3.PF_SKIP), P3._pfa_hooks(True),
                    name_func(pair, pair.orig.by_name[PFQ_FNB], '?FindNearbyBase@@YAPAVCUnit@@PAV1@PAVCMission@@HHM@Z'),
                    [_pfq(0x52), _pfq(0x52, 0)])[3], _pfq_on,     # (0x4d: FindNearbyBase, named differently by other cases)
      'a stale "Save and exit" flag does not turn a lost boat\'s end page into the exit',
      partial='ResetAlpha; CPageFinal::Message\'s patrol / career end (SAVE_AND_QUIT) and PageSaveInGame\'s resets not run')


# --------------------------------------------------------------------------- sh3.exe: CPageNetSession::UpdateInfo (FixNetMissionLine, GB-12)
def _uinfo12(stype=0, mfile=b''):
    """t7cases_fixb_1._uinfo (options 0) with the session type m_3c (+0x3c of g_pGame->m_net) and the mission file
    name m_45 (+0x45; empty: a generated mission)."""
    regs_, args, ov, rets, data = P1._uinfo(0, 0, 0)
    ov[obj(1) + 0x10c + 0x3c] = bytes([stype])
    ov[obj(1) + 0x10c + 0x45] = mfile + b'\0'
    return regs_, args, ov, rets, data


def _un_on(pair, f):
    out = []
    for kw, want, what in (({}, True, 'a client (session type not sent: 0) in a generated mission (no file name): the '
                            'mission line says "Generated" (string 3062)'),
                           ({'mfile': b'Conv'}, False, 'a named mission: its file name, as 1.4b')):
        ro, r = run2(pair, f, _uinfo12(**kw), ('FixNetMissionLine',))
        out.append(('%s (3062 asked: %s; 1.4b %s)' % (what, 3062 in P1._getstr_args(r), 3062 in P1._getstr_args(ro)),
                    returned(r) and (3062 in P1._getstr_args(r)) == want))
    return out


bcase('CPageNetSession::UpdateInfo (FixNetMissionLine)', 'sh3exe', 0x004827c0, '?UpdateInfo@CPageNetSession@@QAEX_N@Z',
      'void', 'FixNetMissionLine', 'GB-12',
      lambda pair: (name_func(pair, 0x004ca800, P1.GETSTR), [_uinfo12(), _uinfo12(1), _uinfo12(0, b'Conv')])[1], _un_on,
      'the session text shows the sent mission file name, or "Generated" (the same on host and clients)')


# --------------------------------------------------------------------------- sh3.exe: CPageReplay::Message (CareerReplayPlayback, SH3B-03)
RPC_CNT = obj(0x60)
RPC_KEYS = ['_StabFileExists']
# ours' StabFileExists: the first call answers 0 (no <name>.msf), the next ones 1 (<name>.dte is there)
RPC_FOPEN = b'\xff\x05' + P(RPC_CNT) + b'\xa1' + P(RPC_CNT) + b'\x48\xc3'
RPC_LOAD = '?Load@SSaveDate@@QAE_NPBD@Z'


def _rpc_setup(pair):
    g = pair.new.by_name['?g_gameMode@@3HA']      # (ours keeps the game mode for SH3B-04's restore, also when off)
    next(c for c in CASES if c['name'] == 'CPageReplay::Message (CareerReplayPlayback)')['own_reads'] = [(g, g + 4)]
    name_func(pair, 0x00471420, P1.RP_GET)
    name_func(pair, 0x004aa340, RPC_LOAD)
    name_func(pair, 0x004aa220, '??0SSaveDate@@QAE@XZ')
    name_func(pair, 0x004c4d80, '??1SSaveDate@@QAE@XZ')


def _rpc_case():
    regs_, args, ov, rets, data = P1._rplay(type_=0)
    ov[RPC_CNT] = P(0)
    return regs_, args, ov, rets, data


def _rpc_on(pair, f):
    import emucheck
    for k in RPC_KEYS:
        emucheck.INTRINSICS[k] = RPC_FOPEN
    ro, r = run2(pair, f, _rpc_case(), ('CareerReplayPlayback',))
    ld = lambda x: len(P1.calls_to(x, RPC_LOAD))
    return [('playing a replay listed as a mission replay (type 0) without its .msf but with the .dte a career save '
             'writes next to it: played as a career replay (the start date read: %d; 1.4b %d)' % (ld(r), ld(ro)),
             ld(r) == 1 and ld(ro) == 0)]


bcase('CPageReplay::Message (CareerReplayPlayback)', 'sh3exe', 0x00470e10, '?Message@CPageReplay@@UAEHHII@Z', 'int',
      'CareerReplayPlayback', 'SH3B-03', lambda pair: (_rpc_setup(pair), [_rpc_case(), P1._rplay(0)])[1],
      _cleanup(_rpc_on, RPC_KEYS), 'a replay saved during a career plays as a career replay',
      partial='CPageReplay::Message; PageSaveInGame\'s .dte path (m_replayDir) not run', follow=[(None, P1.GMM)],
      pops={**P1.MP_POPS, obj(0x2b) + 0x800 + 16 * 2: 8})


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::ResetGuns (TowerDefaultGuns, SH3B-28)
def _rguns(tower=7, z01=5):
    """CPageUboat::ResetGuns on obj(0): FindRoomCfg answers entry 2 of g_subAmmoCfg (Year0 1940, the year's default
    tower Z01 = z01, guns 90..95), GetStartInfo 1940; the career (g_pGame -> obj(0x30)) has tower `tower'
    (m_coningTower +0x1d9e64); the tower table m_coningTypes (+0x1fec2c, 0xdc each) gives tower k the guns
    10k..10k+5 (+0xb4)."""
    gi = obj(0x30)
    cfg = bytearray(3 * 0xa5c)
    cfg[2 * 0xa5c + 0x84:2 * 0xa5c + 0x88] = P(1940)
    cfg[2 * 0xa5c + 0x7b4:2 * 0xa5c + 0x7b4 + 28] = b''.join(P(v) for v in [z01] + list(range(90, 96)))
    ov = {obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9e64: P(tower)}
    for k in range(13):
        ov[gi + 0x1fec2c + 0xdc * k + 0xb4] = b''.join(P(10 * k + j) for j in range(6))
    return regs(ecx=obj(0)), [0] * 12, ov, {P1.FINDROOMCFG: 2}, [G_PGAME + (P(obj(0x20)),), P1.AMMOCFG + (bytes(cfg),)]


def _rg_setup(pair):
    import emucheck
    name_func(pair, 0x00458280, P1.FINDROOMCFG)
    name_func(pair, 0x00458ec0, '?UpdateGun@CPageUboat@@QAEXH@Z')
    name_func(pair, 0x00457f90, P2.RCS_START)
    emucheck.INTRINSICS[P2.RCS_START] = P2.RCS_START_CODE


def _rg_on(pair, f):
    _rg_setup(pair)
    gi = obj(0x30)
    out = []
    for kw, want, what in (({}, [70, 71, 72, 73, 74, 75], 'a boat with tower 7, not the year\'s default: tower 7\'s '
                             'guns (1.4b: the guns of tower 2, the g_subAmmoCfg entry number)'),
                            ({'tower': 5}, list(range(90, 96)), 'the year\'s default tower: the year\'s guns, as 1.4b')):
        ro, r = run2(pair, f, _rguns(**kw), ('TowerDefaultGuns',))
        got = [wint(r, gi + 0x1d9e68 + 4 * i) for i in range(1, 7)]
        out.append(('%s (%s; 1.4b %s)' % (what, got, [wint(ro, gi + 0x1d9e68 + 4 * i) for i in range(1, 7)]),
                    returned(r) and got == want))
    return out


bcase('CPageUboat::ResetGuns', 'sh3exe', 0x0045d7c0, '?ResetGuns@CPageUboat@@QAEXXZ', 'void', 'TowerDefaultGuns',
      'SH3B-28', lambda pair: (_rg_setup(pair), [_rguns(), _rguns(5), _rguns(0)])[1], _cleanup(_rg_on, [P2.RCS_START]),
      'the default guns of a boat whose tower is not the year\'s default come from its own tower',
      partial='ResetGuns; the second site (0x45e6a0) not run')


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::Message (FixTorpedoStockReroll, A3-G1-36)
TS_SYM = '?Message@CPageUboat@@UAEHHII@Z'
TS_FILL = '?FillTorpedoStock@CPageUboat@@QAEXXZ'
TS_KEY = [0]        # (our s_stabStockKey: the three dwords FillTorpedoStock writes)


def _tstab(key=False):
    """CPageUboat::Message(0xaaaa0007, tab 3 button 0x7000005, 0) on obj(0): every member of the page -> obj(4) (one
    menu item / the torpedo page: every field -> obj(4), vtable obj(2)); so the info items SH3B-35 moved 8 bytes
    on are the same item on both sides (their reads are exempt); the career (g_pGame -> obj(0x30)) in patrol 3,
    flotilla 0x386 (m_flotList[0]); GetStartInfo 1940-1; key: our s_stabStockKey holds this stay (3, 0x386, 1940*12+1)."""
    gi = obj(0x30)
    ov = {obj(0): P(obj(2)) + P(obj(4)) * 0x3ff, obj(4): P(obj(2)) + P(obj(4)) * 0x3ff, obj(0x20) + 0xd8: P(obj(0x21)),
          obj(0x21) + 0x83c: P(gi), gi + 0x1d9b00: P(3), gi + 0x1d9e3c: P(0), gi + 0x1fe9dc: P(0x386)}
    ov.update(fake_vtable(obj(2), 80))
    data = [G_PGAME + (P(obj(0x20)),)]
    if key:     # (1.4b has no such static: its copy goes to the same address, which its tab 3 does not read)
        data.append((TS_KEY[0], TS_KEY[0], P(3) + P(0x386) + P(1940 * 12 + 1)))
    return regs(ecx=obj(0)), [0xaaaa0007, 0x7000005, 0] + [0] * 9, ov, {}, data


def _ts_setup(pair):
    import emucheck
    P3.name_callees3(pair, 0x004602e0, TS_SYM, (P2.RCS_START, '?StabDoubleClickConsumed@@YAXXZ', None))
    name_func(pair, 0x00457f90, P2.RCS_START)
    emucheck.INTRINSICS[P2.RCS_START] = P2.RCS_START_CODE
    emucheck.SILENT.add(P2.RCS_START)       # (ours asks for the date in tab 3 also with the switch off)
    ops = pair.mem_operands(TS_FILL)
    TS_KEY[0] = min(a for a in ops if a + 4 in ops and a + 8 in ops)
    c = next(c for c in CASES if c['name'] == 'CPageUboat::Message (FixTorpedoStockReroll)')
    c['own_reads'] = [(obj(0) + 0xbac, obj(0) + 0xc50 + 8), (obj(4) + 0xbac, obj(4) + 0xc50 + 8)]


def _ts_on(pair, f):
    _ts_setup(pair)
    n = lambda x: len(P1.calls_to(x, TS_FILL))
    ro, r = run2(pair, f, _tstab(True), ('FixTorpedoStockReroll',))
    r2 = run2(pair, f, _tstab(), ('FixTorpedoStockReroll',))[1]
    return [('the torpedo tab opened again in the same stay (patrol, flotilla, month): the stock is not drawn again '
             '(FillTorpedoStock %d; 1.4b %d: a new draw at every click)' % (n(r), n(ro)), returned(r) and n(r) == 0 and n(ro) == 1),
            ('the first opening in a stay: drawn (%d)' % n(r2), returned(r2) and n(r2) == 1)]


bcase('CPageUboat::Message (FixTorpedoStockReroll)', 'sh3exe', 0x004602e0, TS_SYM, 'int', 'FixTorpedoStockReroll',
      'A3-G1-36', lambda pair: (_ts_setup(pair), [_tstab()])[1],
      P1.then(_cleanup(_ts_on, [P2.RCS_START]), lambda: __import__('emucheck').SILENT.discard(P2.RCS_START)),
      'the torpedo stock of the boat page is drawn once per stay in port, not at every opening of the tab',
      partial='the tab-3 opening; FillTorpedoStock a stub')


# --------------------------------------------------------------------------- CRT intrinsics that other cases also set
_SAVED = {}


def _set_kept(codes):
    """INTRINSICS / SILENT for codes {key: code}, silent; the state before is kept for _restore_kept (other cases set
    some of these CRT keys for good, e.g. crt_real's strlen)."""
    import emucheck
    for k, code in codes.items():
        _SAVED.setdefault(k, (emucheck.INTRINSICS.get(k), k in emucheck.SILENT))
        emucheck.INTRINSICS[k] = code
        emucheck.SILENT.add(k)


def _restore_kept(fn, keys):
    def run(pair, f):
        import emucheck
        try:
            return fn(pair, f)
        finally:
            for k in keys:
                if k in _SAVED:
                    code, sil = _SAVED.pop(k)
                    if code is None:
                        emucheck.INTRINSICS.pop(k, None)
                    else:
                        emucheck.INTRINSICS[k] = code
                    (emucheck.SILENT.add if sil else emucheck.SILENT.discard)(k)
    return run


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::Message (BoatInfoVariant, SH3B-33)
BV_SETC = '?SetCampaign@CPageUboat@@QAEXHH@Z'


def _bvar(name=b'VIIC/41'):
    """CPageUboat::Message(0xaaaa000e, the class list 0x700000a, line obj(4)) in tab 0 (m_curTab +0x638): _tstab's
    page (every member -> obj(4)); the line index is obj(4) too, so m_classListSel (+0xc08 in 1.4b, +0xc10 in
    ours: SH3B-35) is set to the value it already has on both sides; GetItem answers `name'."""
    regs_, args, ov, rets, data = _tstab()
    ov[obj(0) + 0x638] = P(0)
    ov[obj(10)] = name + b'\0'
    return regs_, [0xaaaa000e, 0x700000a, obj(4)] + [0] * 9, ov, {'?GetItem@MenuListBox@@QAEPADH@Z': obj(10)}, data


BV_STRNCMP = bytes.fromhex('5657' '8B74240C' '8B7C2410' '8B4C2414' '85C9' '740F' '8A06' '3A07' '750E' '84C0' '7405'
                           '464749' 'EBED' '33C0' '5F5E' 'C3' '1BC0' '83C801' '5F5E' 'C3')     # (strncmp, cdecl)
BV_KEYS = {'imp:%s!%s' % (d, n): code for d in ('msvcr71.dll', 'MSVCR71.dll')
           for n, code in (('strstr', P1.SC_STRSTR), ('strncmp', BV_STRNCMP))}


def _bv_setup(pair):
    _set_kept(BV_KEYS)
    P3.name_callees3(pair, 0x004602e0, TS_SYM, (P2.RCS_START, '?StabDoubleClickConsumed@@YAXXZ', None))
    c = next(c for c in CASES if c['name'] == 'CPageUboat::Message (BoatInfoVariant)')
    c['own_reads'] = [(obj(0) + 0xbac, obj(0) + 0xc50 + 8), (obj(4) + 0xbac, obj(4) + 0xc50 + 8)]


def _bv_ver(r):
    return [c['args'][1] for c in P1.calls_to(r, BV_SETC)]


def _bv_on(pair, f):
    _bv_setup(pair)
    out = []
    for nm, want, what in ((b'VIIC/41', [2], 'the VIIC/41 line: the VIIC/41\'s data (version 2)'),
                           (b'VIIC/42', [3], 'the VIIC/42 line: version 3'), (b'VIIC', [1], 'the VIIC line: version 1, as 1.4b')):
        ro, r = run2(pair, f, _bvar(nm), ('BoatInfoVariant',))
        out.append(('%s (SetCampaign version %s; 1.4b %s)' % (what, _bv_ver(r), _bv_ver(ro)), returned(r) and _bv_ver(r)[-1:] == want))
    return out


bcase('CPageUboat::Message (BoatInfoVariant)', 'sh3exe', 0x004602e0, TS_SYM, 'int', 'BoatInfoVariant', 'SH3B-33',
      lambda pair: (_bv_setup(pair), [_bvar(), _bvar(b'VIIC'), _bvar(b'VIIB')])[1],
      _restore_kept(_bv_on, list(BV_KEYS)),
      'the boat info of the VIIC/41 and VIIC/42 lines shows their own data')


# --------------------------------------------------------------------------- sh3.exe: CPageUboat::Message (FixCoatingDisplay, A3-G1-41)
def _bcoat(installed=7, emblem=0):
    """CPageUboat::Message(0xaaaa000e, the list 0x700000a, 0) in tab 5 (m_curTab +0x638): _tstab's page, the class
    list m_list (+0x62c) obj(6) with line 0 selected (m_sel +0x110); coating group 0 offers obj(7) (type 3) and
    obj(8) (type 7): the list {2, obj(7)} at +0xbe4 and +0xbec (1.4b's m_coatingOffers[0] / ours: SH3B-35), the
    other bytes as _tstab has them; the career's installed coating m_1d9eb8[0] (+0x1d9eb8) = installed, the emblem
    index m_1d9eb8[2] = emblem."""
    regs_, args, ov, rets, data = _tstab()
    gi = obj(0x30)
    b = bytearray(ov[obj(0)])
    b[0x638:0x63c] = P(5)
    b[0x62c:0x630] = P(obj(6))
    b[0xbe4:0xbf4] = (P(2) + P(obj(7))) * 2
    ov[obj(0)] = bytes(b)
    ov[obj(6)] = P(obj(2)) + bytes(0x10c) + P(0)
    ov[obj(7)] = P(obj(2)) + P(obj(8)) + bytes(0x4c) + P(3)
    ov[obj(8)] = P(obj(2)) + P(0) + bytes(0x4c) + P(installed)
    ov[gi + 0x1d9eb8] = P(installed) + P(0) + P(emblem) + P(0)
    return regs_, [0xaaaa000e, 0x700000a, 0] + [0] * 9, ov, rets, data


CO_SEL = slot(obj(2), 43)    # (MenuListBox::SetSelection, virtual: m_list2 is obj(4), vtable obj(2))


def _co_setup(pair):
    P3.name_callees3(pair, 0x004602e0, TS_SYM, (P2.RCS_START, '?StabDoubleClickConsumed@@YAXXZ', None))
    c = next(c for c in CASES if c['name'] == 'CPageUboat::Message (FixCoatingDisplay)')
    c['own_reads'] = [(obj(0) + 0xbac, obj(0) + 0xc50 + 8), (obj(4) + 0xbac, obj(4) + 0xc50 + 8)]


def _co_sel(r):
    return [c['args'][0] for c in P1.calls_to(r, CO_SEL)]


def _co_on(pair, f):
    _co_setup(pair)
    ro, r = run2(pair, f, _bcoat(), ('FixCoatingDisplay',))
    return [('the installed coating (type 7, the second row) is the row selected (SetSelection %s; 1.4b %s: the row of '
             'the emblem index)' % (_co_sel(r), _co_sel(ro)), returned(r) and _co_sel(r)[-1:] == [1])]


bcase('CPageUboat::Message (FixCoatingDisplay)', 'sh3exe', 0x004602e0, TS_SYM, 'int', 'FixCoatingDisplay', 'A3-G1-41',
      lambda pair: (_co_setup(pair), [_bcoat(), _bcoat(3)])[1], _co_on,
      'the coating list selects the installed coating',
      follow=[(0x00471420, '?Get@CReplayList@@QAEPAUCReplayEntry@@H@Z')],     # (TNodeList::GetAt, folded with it)
      pops={obj(2) + 0x800 + 16 * 39: 4, obj(2) + 0x800 + 16 * 41: 0, obj(2) + 0x800 + 16 * 43: 4})   # AddItem, Clear, SetSelection


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::UpdateRoom (ExtraReservesCaption, SH3B-37)
UR_SYM = '?UpdateRoom@CPageTorpedo@@QAEXXZ'


def _uroom(extra=1):
    """CPageTorpedo::UpdateRoom on obj(0) (every member -> obj(4), vtable obj(2); the counts zero; m_builtCfgIdx
    +0x8c8 5: the room is rebuilt for entry 0): g_subAmmoCfg[0] the boat (type / version 0 = g_CampaignMode /
    g_subVersion), every count 0 but ForeResExtra (+0x18) = extra; the group captions [5] (+0x224) obj(5) and the
    one after them (+0x228, m_pExtFrame[0]) obj(6); the career obj(0x30) zero."""
    b = bytearray(P(obj(2)) + P(obj(4)) * 0x3ff)
    b[0xc4:0xf0] = bytes(0x2c)          # (m_roomCounts .. the tube counts)
    b[0x224:0x22c] = P(obj(5)) + P(obj(6))
    b[0x8c0:0x8d0] = P(0) + P(0) + P(5) + P(0)
    cfg = bytearray(12 * 0xa5c)
    for i in range(1, 12):
        cfg[i * 0xa5c:i * 0xa5c + 8] = P(9) + P(9)
    cfg[0x18:0x1c] = P(extra)
    ov = {obj(0): bytes(b), obj(4): P(obj(2)) + bytes(0x200), obj(5): P(obj(2)) + bytes(0x200),
          obj(6): P(obj(2)) + bytes(0x200), obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(obj(0x30)),
          obj(0x30) + 0x1cc000: bytes(0x6b000)}
    ov.update(fake_vtable(obj(2), 80))
    return regs(ecx=obj(0)), [0] * 12, ov, {}, \
        [G_PGAME + (P(obj(0x20)),), P1.AMMOCFG + (bytes(cfg),), (0x005f603c, '?g_CampaignMode@@3HA', P(0)),
         (0x005f6040, '?g_subVersion@@3HA', P(0)), (0x005f5fb4, '?g_startYear@@3HA', P(1940)),
         (0x005fd914, '?g_gameMode@@3HA', P(0))]


def _ur_on(pair, f):
    ro, r = run2(pair, f, _uroom(), ('ExtraReservesCaption',))
    st = lambda x, o: x['writes'].get(obj(o) + UR_STATE)
    return [('a boat with extra reserves: their caption is shown (caption [5] state %s; 1.4b %s: the write went to '
             'm_pExtFrame[0] instead)' % (st(r, 5), st(ro, 5)), returned(r) and st(r, 5) == 1 and st(ro, 5) is None)]


UR_STATE = 0x8c     # MenuItem::m_state


bcase('CPageTorpedo::UpdateRoom', 'sh3exe', 0x0040ac20, UR_SYM, 'void', 'ExtraReservesCaption', 'SH3B-37',
      lambda pair: [_uroom(), _uroom(0)], _ur_on, 'the "extra reserves" caption is shown for a boat that has them')


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::Action (DamagedRoomTubeIcons, GA-04)
def _tpdmg(fore=4, rc1=10, dmg=0.9):
    """CPageTorpedo::Action(0.03) on obj(0) (open: m_state +0x8c 1), in game (g_pGame obj(1) +0xf0 -> the game page
    obj(2), active), surfaced (m_bSurfaced +0x1da484 of the career obj(0x30)); the room m_pTorpSys (+0x848) obj(5):
    master (+0x50), no tubes / slots / places, both rooms' damage (+0xc8 / +0xe8 -> obj(6)) = dmg; the page:
    m_roomCounts[1] (+0x1d0) rc1, m_nAftTubes (+0x1e8) 1, m_nForeTubes (+0x1ec) fore, m_slotType (+0x130) [22] 0 /
    [35] 5, the fore slots m_pForeTorp (+0x2f4) obj(7), the aft m_pAftTorp (+0x350) obj(8); UpdateTubes a stub,
    IsTimeStopped yes."""
    b = bytearray(0x900)
    b[0x8c:0x90] = P(1)
    b[0x1d0:0x1d4] = P(rc1)
    b[0x1e8:0x1f0] = P(1) + P(fore)
    b[0x130 + 4 * 35:0x134 + 4 * 35] = P(5)
    b[0x2f4:0x2f4 + 4 * 23] = P(obj(7)) * 23
    b[0x350:0x360] = P(obj(8)) * 4
    b[0x848:0x84c] = P(obj(5))
    b[0x204:0x208] = P(obj(9))
    ts = bytearray(0x14c)
    ts[0x50] = 1
    ts[0xc8:0xcc] = P(obj(6))
    ts[0xe8:0xec] = P(obj(6))
    ov = {obj(0): bytes(b), obj(5): bytes(ts), obj(6): P(f32_(dmg)), obj(1) + 0xd8: P(obj(3)), obj(1) + 0xf0: P(obj(2)),
          obj(2) + 0x8c: P(1), obj(3) + 0x83c: P(obj(0x30)), obj(0x30) + 0x1da484: b'\x01', obj(9) + 0x8c: P(0)}
    return (regs(ecx=obj(0)), [f32_(0.03)] + [0] * 11, ov, {'?IsTimeStopped@@YA_NXZ': 1},
            [G_PGAME + (P(obj(1)),), (0x005fd914, '?g_gameMode@@3HA', P(1))])


def _td_setup(pair):
    for a, n in P3.TP_NAMES + ((0x0040c400, '?UpdateTubes@CPageTorpedo@@QAEXM@Z'), (0x00402f50, '?IsTimeStopped@@YA_NXZ')):
        name_func(pair, a, n)


def _td_on(pair, f):
    _td_setup(pair)
    ro, r = run2(pair, f, _tpdmg(), ('DamagedRoomTubeIcons',))
    fw, aw = wint(r, obj(7) + 0x100), wint(r, obj(8) + 0x100)
    return [('a VII (4 fore tubes, m_roomCounts[1] 10) with both rooms damaged: the fore tube icons marked (%s; 1.4b %s: '
             'the loop bounded by 10 never ran) and the aft tube\'s icon from its own slot type (%s; 1.4b %s)'
             % (fw, wint(ro, obj(7) + 0x100), aw, wint(ro, obj(8) + 0x100)),
             returned(r) and fw is not None and wint(ro, obj(7) + 0x100) is None and aw == 12 and wint(ro, obj(8) + 0x100) == 11)]


bcase('CPageTorpedo::Action (DamagedRoomTubeIcons)', 'sh3exe', 0x0040de40, '?Action@CPageTorpedo@@UAEXM@Z', 'void',
      'DamagedRoomTubeIcons', 'GA-04', lambda pair: (_td_setup(pair), [_tpdmg(), _tpdmg(dmg=0.2), _tpdmg(6, 23)])[1],
      _td_on, 'a damaged torpedo room marks its own tubes\' icons', follow=[(0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ')])


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::Message (PortTorpedoSwapRecord, GA-02)
TM_SYM = '?Message@CPageTorpedo@@UAEHHII@Z'
TM_NAMES = ((0x0040d0a0, '?HomeHitReserve@CPageTorpedo@@QAEHMMHH@Z'), (0x0040d140, '?HomeHitTube@CPageTorpedo@@QAEHMMHH@Z'),
            (0x0040d350, '?ReturnTube@CPageTorpedo@@QAEXXZ'), (0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ'))


def _tswap(src=0, dst=2, group=0, drag=1, tube=None, reserve=M):
    """CPageTorpedo::Message(drop 0xaaaa001d, the rack item 0x40030011 + src, 0) on obj(0) in port (g_pGame obj(1)
    +0xf0 no game page): a drag in progress (m_bDragging +0x6f4) of m_dragIdx (+0x6f8) drag in group m_dragGroup
    (+0x6fc); the focus g_MenuFocus_p3 obj(3) a bitmap array (IsKindOf, slot 2 of vtable obj(2): yes); HomeHitReserve
    answers `reserve', HomeHitTube `tube' (default: dst); the rack items m_pExtTorp[i] (+0x2c4) obj(0x40 + i) shown
    (m_state +0x8c), frame m_current (+0x100) 3 + i; the info items obj(4)."""
    b = bytearray(0x900)
    b[0x204:0x210] = P(obj(4)) * 3
    b[0x2c4:0x2c4 + 48] = b''.join(P(obj(0x40 + i)) for i in range(12))
    b[0x360:0x368] = P(obj(4)) * 2
    b[0x1dc:0x1e8] = P(2) + P(0) + P(4)       # (m_nAftInternal, -, m_nAftExternal)
    b[0x6f4:0x700] = P(1) + P(drag) + P(group)
    ov = {obj(0): bytes(b), obj(4): bytes(0x200), obj(3): P(obj(2)), obj(1) + 0xf0: P(0)}
    for i in range(12):
        ov[obj(0x40 + i)] = P(obj(2)) + bytes(0x88) + P(1) + bytes(0x70) + P(3 + i)
    ov.update(fake_vtable(obj(2), 8))
    return (regs(ecx=obj(0)), [0xaaaa001d, 0x40030011 + src, 0] + [0] * 9, ov,
            {TM_NAMES[0][1]: reserve, TM_NAMES[1][1]: dst if tube is None else tube, slot(obj(2), 2): 1},
            [G_PGAME + (P(obj(1)),), P1.MENUFOCUS + (P(obj(3)),), P1.MENUINPUT + (bytes(0x40),)])


def _tsw_setup(pair):
    for a, n in TM_NAMES:
        name_func(pair, a, n)
    name_globals(pair, [P1.MENUFOCUS, P1.MENUINPUT])


def _st(r, i):
    return wint(r, obj(0) + 0x130 + 4 * i)


def _tsw_on(pair, f):
    _tsw_setup(pair)
    ro, r = run2(pair, f, _tswap(), ('PortTorpedoSwapRecord',))
    return [('in port, aft rack torpedo 0 dropped on aft rack place 2: the swap is recorded in their own slot types '
             '(m_slotType[0] %s, [2] %s; 1.4b wrote [12] %s, [14] %s: fore-room records)' % (_st(r, 0), _st(r, 2), _st(ro, 12), _st(ro, 14)),
             returned(r) and (_st(r, 0), _st(r, 2)) == (5, 3) and _st(r, 12) is None and _st(ro, 12) == 5)]


bcase('CPageTorpedo::Message (PortTorpedoSwapRecord)', 'sh3exe', 0x0040e610, TM_SYM, 'int', 'PortTorpedoSwapRecord',
      'GA-02', lambda pair: (_tsw_setup(pair), [_tswap(), _tswap(1, 3)])[1], _tsw_on,
      'a swap of two rack torpedoes in port is recorded in their own slot types',
      partial='the aft-rack swap (HomeHitTube); the other GA02_IDX sites the same expression',
      pops={obj(2) + 0x800 + 16 * 2: 4}, follow=[(0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ')])


# --------------------------------------------------------------------------- sh3.exe: CPageTorpedo::Message (AftReloadDragSlot GA-03, FixPortDropSelection A3-G1-40)
TM_SHOW = '?ShowInfo@CPageTorpedo@@QAEXPAVMenuItem@@PAVMenuStatBmpArray@@H@Z'
TM_HRA = '?HitReserveAt@CPageTorpedo@@QAEHMMHH@Z'
TM_RELOAD = slot(obj(6), 30)        # wpn_SubTorpedoSys::ReloadTube (+0x78)


def _taft(drag=3, hit=0, cur=13):
    """CPageTorpedo::Message(drop 0xaaaa001d, aft item 0x40050011 + drag, 0) at sea (g_pGame obj(1) +0xf0 -> the
    game page obj(9), active): _tswap's page with an aft reserve torpedo m_dragIdx = drag (group 2, not a tube:
    m_bDragTube +0x700 0) dragged; m_nAftInternal 2, m_nAftTubes (+0x1e8) 1, m_nForeTubes (+0x1ec) 4; the aft items
    m_pAftTorp[i] (+0x350) obj(0x50 + i) (tube 0's frame m_current = cur); HitReserveAt answers hit; the room
    m_pTorpSys (+0x848) obj(5), vtable obj(6)."""
    regs_, args, ov, rets, data = _tswap(group=2, drag=drag)
    b = bytearray(ov[obj(0)])
    b[0x1e8:0x1f0] = P(1) + P(4)
    b[0x350:0x360] = b''.join(P(obj(0x50 + i)) for i in range(4))
    b[0x700] = 0
    b[0x848:0x84c] = P(obj(5))
    ov[obj(0)] = bytes(b)
    for i in range(4):
        ov[obj(0x50 + i)] = P(obj(2)) + bytes(0x88) + P(1) + bytes(0x70) + P(cur if i == 0 else 3)
    ov[obj(5)] = P(obj(6))
    ov[obj(1) + 0xf0] = P(obj(9))
    ov[obj(9) + 0x8c] = P(1)
    ov.update(fake_vtable(obj(6), 40))
    rets[TM_HRA] = hit
    return regs_, [0xaaaa001d, 0x40050011 + drag] + args[2:], ov, rets, data


def _taft_setup(pair):
    _tsw_setup(pair)
    name_func(pair, 0x0040d1e0, TM_HRA)
    name_func(pair, 0x0040e490, TM_SHOW)


def _taft_on(pair, f):
    _taft_setup(pair)
    hra = lambda x: [c['args'][3] for c in P1.calls_to(x, TM_HRA)]
    rl = lambda x: [c['args'][:2] for c in P1.calls_to(x, TM_RELOAD)]
    ro, r = run2(pair, f, _taft(), ('AftReloadDragSlot',))
    out = [('at sea, the aft reserve torpedo 1 (m_pAftTorp[3]) dragged onto the empty aft tube 0: the tube test runs over '
            'the aft tubes (last %s; 1.4b %s: the aft room\'s size) and tube 0 is loaded with that torpedo (ReloadTube %s; '
            '1.4b %s: the aft slot numbered like the tube)' % (hra(r), hra(ro), rl(r), rl(ro)),
            returned(r) and hra(r) == [1] and rl(r) == [[4, 1]] and rl(ro) == [[4, 0]])]
    sh = lambda x: [c['args'][1] for c in P1.calls_to(x, TM_SHOW)]
    ro, r = run2(pair, f, _tswap(), ('FixPortDropSelection',))
    out.append(('in port, a rack torpedo dropped: its slot framed and shown (ShowInfo %s; 1.4b %s) and made the '
                'selection (m_infoSlot %s, m_infoGroup %s)' % ([hex(x) for x in sh(r)], sh(ro), wint(r, obj(0) + 0x704),
                                                                  wint(r, obj(0) + 0x708)),
                returned(r) and obj(0x41) in sh(r) and obj(0x41) not in sh(ro) and wint(r, obj(0) + 0x704) == 1 and
                wint(r, obj(0) + 0x708) == 0))
    return out


bcase('CPageTorpedo::Message (AftReloadDragSlot, FixPortDropSelection)', 'sh3exe', 0x0040e610, TM_SYM, 'int',
      ('AftReloadDragSlot', 'FixPortDropSelection'), 'GA-03',
      lambda pair: (_taft_setup(pair), [_taft(), _taft(2), _taft(cur=3), _tswap(), _tswap(1, 3)])[1], _taft_on,
      'an aft reserve torpedo dragged onto an aft tube at sea loads that torpedo; a drop in port selects the dropped slot',
      sw_entry={'FixPortDropSelection': 'A3-G1-40'}, partial='the aft reserve drag at sea and a rack drop in port',
      pops={obj(2) + 0x800 + 16 * 2: 4, obj(6) + 0x800 + 16 * 30: 8}, follow=[(0x004cebd0, '?IsActive@MenuPage@@QAE_NXZ')])


# --------------------------------------------------------------------------- sh3.exe: CPageLayout::OpenCrewMenu (AutoEngageDefault, GA-01)
OC_SYM = '?OpenCrewMenu@CPageLayout@@QAE_NPAUsUnitContact@@@Z'
OC_EV = '?OnCrewEvent@CPageLayout@@QAEXH@Z'
OC_LOG = obj(8)
# OnCrewEvent(what) (thiscall): logs m_nCrewMenuUnit (+0x5c8), the target of the engage order, at OC_LOG
OC_EV_CODE = b'\x8b\x81\xc8\x05\x00\x00\xa3' + P(OC_LOG) + b'\xc2\x04\x00'


def _ocm(auto=2):
    """CPageLayout::OpenCrewMenu(unit obj(3): category 1 (GetUnitCategory), not removed (+0x110)) on obj(0) (the crew
    menu box +0x5bc obj(4) closed, m_nCrewMenuUnit +0x5c8 0); the player out of range (IsInRange no), surfaced
    (m_bSurfaced +0x1da484 of the career obj(0x30)), career game; the career flags allow orders (IsFlagSet46a yes,
    IsGauge9Full no); the gameplay settings obj(7): m_nAutoTargeting[1] (+0xa4) = auto."""
    ov = {obj(0) + 0x5bc: P(obj(4)) + bytes(8) + P(0), obj(4) + 0x8c: P(0), obj(3) + 0xfc: P(0), obj(3) + 0x110: b'\0',
          obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(obj(0x30)), obj(0x30) + 0x1da484: b'\x01',
          obj(7) + 0xa0: P(0) + P(auto) + P(0) * 3, OC_LOG: P(M)}
    rets = {'?IsInRange@CGameSim@@QAE_NPAUsObject@@_N@Z': 0, '?GetUnitCategory@@YAHH@Z': 1,
            '?IsFlagSet46a@CGameInfo@@QAE_NXZ': 1, '?IsGauge9Full@CGameInfo@@QAE_NXZ': 0,
            '?GetGameplaySettings@@YAPAUGameplaySettings@@XZ': obj(7), '?GetPlayerContactPlatform@@YAHXZ': obj(9)}
    return regs(ecx=obj(0)), [obj(3)] + [0] * 11, ov, rets, [G_PGAME + (P(obj(0x20)),), (0x005fd914, '?g_gameMode@@3HA', P(1)),
                                                        P1.MENUINPUT + (bytes(0xae8),)]


def _oc_setup(pair):
    import emucheck
    P3.name_callees3(pair, 0x0047db50, OC_SYM)
    name_globals(pair, [P1.MENUINPUT])
    emucheck.INTRINSICS[OC_EV] = OC_EV_CODE


def _oc_on(pair, f):
    _oc_setup(pair)
    ro, r = run2(pair, f, _ocm(), ('AutoEngageDefault',))
    return [('a contact of a category with an "always" order: the order is given with this contact as its target '
             '(m_nCrewMenuUnit at OnCrewEvent %s; 1.4b %s: no target, the gun crew got no order)'
             % (hex(wint(r, OC_LOG) or 0), wint(ro, OC_LOG)), returned(r) and wint(r, OC_LOG) == obj(3) and wint(ro, OC_LOG) == 0)]


bcase('CPageLayout::OpenCrewMenu', 'sh3exe', 0x0047db50, OC_SYM, 'bool', 'AutoEngageDefault', 'GA-01',
      lambda pair: (_oc_setup(pair), [_ocm(), _ocm(0)])[1], _cleanup(_oc_on, [OC_EV]),
      'the "always" crew order of a contact\'s category is given with that contact as the target')


# --------------------------------------------------------------------------- sh3.exe: CSubTypeList::Fill (MissionBoatPreselect, UI-39)
SF_SYM = '?Fill@CSubTypeList@@QAEXPAVCSubTypeListCtl@@PAVCMission@@@Z'
SF_SEL = slot(obj(2), 43)       # CSubTypeListCtl::SetSelection
# sprintf (cdecl) with %s and %d only, for real
SF_SPRINTF = bytes.fromhex('565753' '8B7C2410' '8B742414' '8D5C2418' 'AC' '3C25' '7535' 'AC' '3C73' '750F' '8B13' '83C304'
                           '8A02' '84C0' '74EB' 'AA' '42' 'EBF6' '8B03' '83C304' '33C9' '33D2' '6A0A' 'F73424' '83C404'
                           '80C230' '52' '41' '85C0' '75ED' '58' 'AA' '49' '75FB' 'EBC6' 'AA' '84C0' '75C1' '5B5F5E' '33C0' 'C3')
SF_STRCMP = bytes.fromhex('5657' '8B74240C' '8B7C2410' '8A06' '3A07' '750D' '84C0' '7404' '4647' 'EBF2' '33C0' '5F5E' 'C3'
                          '1BC0' '83C801' '5F5E' 'C3')      # (_stricmp: the names are of one case)
SF_KEYS = {'imp:%s!%s' % (d, n): code for d in ('msvcr71.dll', 'MSVCR71.dll')
           for n, code in (('sprintf', SF_SPRINTF), ('_stricmp', SF_STRCMP), ('strncmp', BV_STRNCMP),
                           ('strlen', CRT_CODE['strlen']), ('??2@YAPAXI@Z', P3.KRN_MALLOC))}


SF_FPU = ['?FindPlayerUnit@CMission@@QAEPAVCUnit@@XZ'] + ['imp:%s!?FindPlayerUnit@CMission@@QAEPAVCUnit@@XZ' % d
                                                       for d in ('simdata.dll', 'SimData.dll', 'SIMDATA.dll')]


def _sfill(cls=b'SSTypeVIIC'):
    """CSubTypeList::Fill(list obj(1) (vtable obj(2): AddString 39, Clear 41, SetSelection 43), mission obj(3)) on the
    empty list obj(0): the mission's start year 1945 (+0x2790), its player unit (FindPlayerUnit) obj(4) of class `cls'
    (+0x54) named "U" (+0x58); every boat type's first year (g_subAmmoCfg[j].m_year[0]) 1945: one entry per type;
    new a bump allocator (obj(31) on)."""
    cfg = bytearray(12 * 0xa5c)
    for j in range(12):
        cfg[j * 0xa5c + 0x84:j * 0xa5c + 0x88] = P(1945)
    ov = {obj(0): bytes(0x10), obj(1): P(obj(2)), obj(3) + 0x2790: P(1945), obj(4) + 0x54: P(obj(5)) + P(obj(6)),
          obj(5): cls + b'\0', obj(6): b'U\0', P3.KRN_HEAP: P(obj(31))}
    ov.update(fake_vtable(obj(2), 48))
    return regs(ecx=obj(0)), [obj(1), obj(3)] + [0] * 10, ov, {k: obj(4) for k in SF_FPU}, \
        [P1.AMMOCFG + (bytes(cfg),)]


def _sf_setup(pair):
    import emucheck
    name_func(pair, 0x004d6724, '?FindPlayerUnit@CMission@@QAEPAVCUnit@@XZ')
    name_func(pair, 0x004b7950, '?GetListTail@@YAPAPAUsAutoList@@PAPAU1@@Z')
    name_func(pair, 0x00529408, '??_7CSubTypeItem@@6B@')     # (the new items' vtable)
    _set_kept(SF_KEYS)


def _sf_sel(r):
    return [c['args'][0] for c in P1.calls_to(r, SF_SEL)]


def _sf_on(pair, f):
    _sf_setup(pair)
    out = []
    for cls, want, what in ((b'SSTypeVIIC', [3], 'a mission with a VIIC: the VIIC line is selected'),
                            (b'SSTypeVIIC/42', [5], 'a VIIC/42: its line'), (b'SSTypeIIA', [0], 'an IIA: its line')):
        ro, r = run2(pair, f, _sfill(cls), ('MissionBoatPreselect',))
        out.append(('%s (SetSelection %s; 1.4b %s)' % (what, _sf_sel(r), _sf_sel(ro)), returned(r) and _sf_sel(r)[-1:] == want))
    return out


bcase('CSubTypeList::Fill', 'sh3exe', 0x004a9d50, SF_SYM, 'void', 'MissionBoatPreselect', 'UI-39',
      lambda pair: (_sf_setup(pair), [_sfill(), _sfill(b'SSTypeIXD2'), _sfill(b'SSTypeXXI')])[1],
      _restore_kept(_sf_on, list(SF_KEYS)),
      'the mission\'s boat type is the line selected in the boat list',
      pops={obj(2) + 0x800 + 16 * 39: 4, obj(2) + 0x800 + 16 * 41: 0, obj(2) + 0x800 + 16 * 43: 4})


# --------------------------------------------------------------------------- sh3.exe: CPageLoadCareer::Message (FixWarOverCareerInfo A3-G1-02, DeleteWarningText SH3B-10)
LCM_SYM = '?Message@CPageLoadCareer@@UAEHHII@Z'
LCM_NAMES = ((0x00468c40, '?UpdateInfo@CPageLoadCareer@@QAEXXZ'), (0x00471420, P1.RP_GET),
             (0x004e06d0, '?GetCurrentCareer@CGameInfo@@QAEHXZ'), (0x0043dd70, BM_ASK),
             (0x004ce840, '?Message@MenuGroup@@UAEHHII@Z'), (0x004ca800, P1.GETSTR))
LCM_MEDALS = (0x005f6014, '?g_PlayerMedals@@3PAHA')


def _lcm(msg=0xaaaa000e, id_=0x1700000a, etype=6, patrol=1, sel=1, nitems=3):
    """CPageLoadCareer::Message(msg, id_, 0) on obj(0): the list m_list (+0x114) obj(1) (m_sel +0x110 sel, m_numItems
    +0x124 nitems); the selected entry (m_entries.Get) obj(5): patrol (+0xc), type etype (+0x10: 6 war over); career 0
    (GetCurrentCareer), its record of that patrol obj(0x40) (m_careers[0] +0x1d9b28) with the medals 1..10 (+0x420);
    the confirmation (g_pExitPrompt_r3 obj(9)) answers 1 (No)."""
    gi = obj(0x30)
    rec = bytearray(0x5d0 * 3)
    for m in range(10):
        rec[0x5d0 * patrol + 0x420 + 4 * m:0x5d0 * patrol + 0x424 + 4 * m] = P(m + 1)
    ov = {obj(0) + 0x114: P(obj(1)), obj(1) + 0x110: P(sel), obj(1) + 0x124: P(nitems), obj(5) + 0xc: P(patrol) + P(etype),
          obj(0x20) + 0xd8: P(obj(0x21)), obj(0x21) + 0x83c: P(gi), gi + 0x1d9b28: P(obj(0x40)), obj(0x40): bytes(rec)}
    return regs(ecx=obj(0)), [msg, id_, 0] + [0] * 9, ov, {P1.RP_GET: obj(5), '?GetCurrentCareer@CGameInfo@@QAEHXZ': 0,
                                                            BM_ASK: 1, P1.GETSTR: obj(6)}, \
        [G_PGAME + (P(obj(0x20)),), LCM_MEDALS + (P(M) * 10,), BM_GLOBALS[0] + (P(obj(9)),)]


def _lcm_setup(pair):
    for a, n in LCM_NAMES:
        name_func(pair, a, n)
    name_globals(pair, [LCM_MEDALS, BM_GLOBALS[0]])


def _lcm_on(pair, f):
    _lcm_setup(pair)
    md = ours(pair, LCM_MEDALS[1])[0]
    ro, r = run2(pair, f, _lcm(), ('FixWarOverCareerInfo',))
    got = [wint(r, md + 4 * m) for m in range(10)]
    out = [('a "war over" line selected: its medals are shown (g_PlayerMedals %s; 1.4b %s: as an unfinished line, not '
            'set)' % (got[:3], wint(ro, LCM_MEDALS[0])), returned(r) and got == list(range(1, 11)) and wint(ro, LCM_MEDALS[0]) is None)]
    ws = lambda x: [c['args'][0] for c in P1.calls_to(x, P1.GETSTR)]
    for kw, want, what in (({'patrol': 0, 'sel': 2}, 0x7a7, 'deleting the last line (patrol 0, line 2 of 3): the plain '
                            'warning (0x7a7)'), ({'patrol': 5, 'sel': 0}, 0x6f2, 'deleting line 0 of 3 (patrol 5): the '
                                                                                  'strong warning (0x6f2)')):
        ro, r = run2(pair, f, _lcm(0xaaaa0004, 0x17000002, 1, **kw), ('DeleteWarningText',))
        out.append(('%s (%s; 1.4b %s)' % (what, [hex(x) for x in ws(r)], [hex(x) for x in ws(ro)]),
                    returned(r) and ws(r) == [want]))
    return out


bcase('CPageLoadCareer::Message (FixWarOverCareerInfo, DeleteWarningText)', 'sh3exe', 0x0046a400, LCM_SYM, 'int',
      ('FixWarOverCareerInfo', 'DeleteWarningText'), 'A3-G1-02',
      lambda pair: (_lcm_setup(pair), [_lcm(), _lcm(etype=1), _lcm(0xaaaa0004, 0x17000002, 1, 0, 2),
                                       _lcm(0xaaaa0004, 0x17000002, 1, 5, 0)])[1], _lcm_on,
      'a "war over" career line shows its medals; the strong delete warning only when later lines go too',
      sw_entry={'DeleteWarningText': 'SH3B-10'},
      partial='Message\'s list selection and delete question; ShowInfo\'s LC_FINISHED site not run')


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateCompartment (FixAftRoomCasualties, A3-G1-21)
def _ucat(cat=8):
    """t7cases_fixb_2._ucm (damage rising 0 -> 0.5 in zone type 1) in crew category `cat' (8: the aft torpedo room)."""
    regs_, args, ov, rets, data = P2._ucm()
    return regs_, args[:2] + [cat] + args[3:], ov, rets, data


def _uca_on(pair, f):
    n = lambda x: len(P1.calls_to(x, 'RecoverCrew'))
    try:
        ro, r = run2(pair, f, _ucat(), ('FixAftRoomCasualties',))
        return [('a hit in the aft torpedo room (category 8): casualties as in the other enclosed rooms (RecoverCrew %d; '
                 '1.4b %d: no arm matched)' % (n(r), n(ro)), returned(r) and n(r) == 1 and n(ro) == 0)]
    finally:
        P2._ucm_intr(False)


bcase('CPageBarracks::UpdateCompartment (FixAftRoomCasualties)', 'sh3exe', 0x0042a770, P2.UCM_SYM, 'void',
      'FixAftRoomCasualties', 'A3-G1-21', lambda pair: (P2._ucm_normal(pair), [_ucat(), _ucat(3)])[1], _uca_on,
      'damage in the aft torpedo room causes casualties like the other enclosed compartments')


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::SaveCareerSection (FixPortTorpedoLoadout, A3-G1-39)
SCS_SYM = '?SaveCareerSection@CGameInfo@@QAEXHHPAVCIniFile@@@Z'
SCS_STR = slot(obj(8), 9)      # CIniFile::SetPrivateProfileString (virtual, +0x24; the ini is a pointer here)


def _scs(idx=1, flag=0):
    """CGameInfo::SaveCareerSection(idx, flag, ini obj(9)) on the career obj(0x30): current patrol 1 (m_curPatrol
    +0x1d9b00), career 0 (m_curCareer +0x1d9ce8), its records obj(0x40) (m_careers[0] +0x1d9b28) zero."""
    gi = obj(0x30)
    ov = {gi + 0x1d9b00: P(1), gi + 0x1d9ce8: P(0), gi + 0x1d9b28: P(obj(0x40)), obj(0x40): bytes(0x5d0 * 3),
          obj(9): P(obj(8))}
    ov.update(fake_vtable(obj(8), 24))
    return regs(ecx=gi), [idx, flag, obj(9)] + [0] * 9, ov, {}


def _scs_setup(pair):
    name_func(pair, 0x004dfdf0, '?CheckIndex@CGameInfo@@QAEXHHPBD@Z')
    # (ours reads a few of its key-name constants once more (an inlined copy); its read-only data, by our side only)
    c = next(c for c in CASES if c['name'] == 'CGameInfo::SaveCareerSection')
    iat = max(a for n, a in pair.new.by_name.items() if n.startswith('__imp_')) + 4     # (the IAT: compared as such)
    c['own_reads'] = [(max(va, iat), va + vs) for n, va, vs, ch, rp, rn in pair.new.pe.sections
                      if not ch & 0x80000000 and not ch & 0x20000000 and va + vs > iat]


def _scs_on(pair, f):
    n = lambda x: len(P1.calls_to(x, SCS_STR))
    out = []
    for kw, d, what in (({}, 1, 'the working file\'s record of the current patrol: the port arrangement key '
                         '"PortTorpedoLoadout" is written ("0": none made)'),
                        ({'flag': 1}, 0, 'another file (flag 1): not written'), ({'idx': 0}, 0, 'another patrol: not written')):
        ro, r = run2(pair, f, _scs(**kw), ('FixPortTorpedoLoadout',))
        out.append(('%s (SetPrivateProfileString %d; 1.4b %d)' % (what, n(r), n(ro)), returned(r) and n(r) == n(ro) + d))
    return out


bcase('CGameInfo::SaveCareerSection', 'sh3exe', 0x004e4940, SCS_SYM, 'void', 'FixPortTorpedoLoadout', 'A3-G1-39',
      lambda pair: (_scs_setup(pair), [_scs(), _scs(0), _scs(1, 1)])[1],
      _scs_on, 'the torpedo arrangement made in port is saved with the current patrol\'s record',
      partial='SaveCareerSection with no arrangement (StabPortLoadoutGet false); LoadCareer\'s read and the torpedo '
              'page\'s restore not run', pops={obj(8) + 0x800 + 16 * i: 16 for i in (9, 11, 13, 15, 19)})


# --------------------------------------------------------------------------- sh3.exe: CPageBarracks::UpdateCrew (FixDuplicateItemRepair, SH3A-59)
# Our TrainItem / TryTrainItem take a fifth parameter `item' (SH3A-59; -1: the vanilla path, the one passed with the
# switch off): t7emu.off_check leaves it out of the comparison where it is -1 (fix_args), all else is compared.
DIR_TRY = '?TryTrainItem@CPageBarracks@@QAEXPAMHH0H@Z'
DIR_TRAIN = '?TrainItem@CPageBarracks@@QAEXPAMHH0H@Z'
DIR_ZONE, DIR_LINK = 5, 7       # the damage zone's type (compartment 0) and its links' type (equipment 2)


def _dir(levels=(0.0, 0.0), link_type=DIR_LINK):
    """the barracks page obj(0) (0x3800 bytes of pointers to the blank menu item obj(6), vtable obj(7): every
    "logged" flag set; m_pPlayerShip +0x288c obj(10), no weapons); g_FullSelNodes -> the node obj(11) (m_pPoint
    +0x14 obj(14): m_pLinks +8 obj(16), m_nLinks +0xc, zone +0x10 obj(15) of type DIR_ZONE, all levels 0); the
    links obj(17 + i) (zone +0x10 obj(20) of link_type, m_fLevel +0x14 levels[i]); g_zoneGaugeIdx[DIR_ZONE] 0 and
    g_itemEquipIdx[link_type] 2 (else -1): the second link of equipment 2 is the remapped unit 0x12."""
    pg = bytearray(P(obj(6)) * (0x3800 // 4))
    pg[0x288c:0x2890] = P(obj(10))
    ov = {obj(0): bytes(pg), obj(6): P(obj(7)) + bytes(0x3fc), obj(10): bytes(0x300), obj(11): bytes(0x18),
          obj(11) + 0x14: P(obj(14)), obj(14): bytes(0x68), obj(14) + 8: P(obj(16)) + P(len(levels)) + P(obj(15)),
          obj(15): bytes(8) + P(DIR_ZONE), obj(20): bytes(8) + P(link_type),
          obj(16): b''.join(P(obj(17 + i)) for i in range(len(levels)))}
    for i, lv in enumerate(levels):
        ov[obj(17 + i)] = bytes(0x10) + P(obj(20)) + struct.pack('<f', lv) + bytes(0x50)
    ov.update(fake_vtable(obj(7), 40))
    g, data = _game({0: bytes(0x100), 0x1da43c: bytes(0x100)})
    ov.update(g)
    zg = bytearray(b'\xff' * 200)
    zg[DIR_ZONE] = 0
    eq = bytearray(b'\xff' * 200)
    eq[link_type] = 2
    return (regs(ecx=obj(0)), [f32_(0.1)] + [0] * 11, ov, {},
            data + [(0x005547d4, '?g_FullSelNodes@@3PAUsAutoList@@A', P(obj(11))),
                    (P2.UCR_GAUGE, '?g_zoneGaugeIdx@@3PADA', bytes(zg)), (0x00566960, '?g_itemEquipIdx@@3PADA', bytes(eq))]
            + [(va, sym, d) for va, sym, d in DIR_DATA])


DIR_DATA = ((0x005f603c, '?g_CampaignMode@@3HA', P(1)), (0x00541c6c, '?g_dcCategory@@3HA', P(2)),
            (0x005470e8, '?g_itemTrainTime@@3PAMA', bytes(52 * 4)),
            (0x0054708c, '?g_officerTrainTime@@3PAMA', bytes(11 * 4)),
            (0x005fd860, '?g_gaugeRecord2@@3PAMA', bytes(0x2c * 4)))


def _dir_off(pair):
    P2._ucr_normal(pair)
    for va, sym in ((0x0042a2d0, DIR_TRY), (0x00429d70, '?SetGauge2@CPageBarracks@@QAEXMH@Z'),
                    (0x00429cc0, '?SetGauge@CPageBarracks@@QAEXHM@Z'), (0x0041e480, '?SetItemColor@CPageBarracks@@QAEXH_NM@Z'),
                    (0x0041dfe0, '?GetItemLogInfo@CPageBarracks@@QAEXHPAH0@Z'),
                    (0x0042a020, '?TryTrainOfficer@CPageBarracks@@QAEXPAMH00@Z'),
                    (0x004d66f4, '?GetDateTimeFromSystemTime@@YAXPAU_SYSTEMTIME@@PAJ1@Z')):
        name_func(pair, va, sym)
    for va, sym, d in DIR_DATA:
        name_func(pair, va, sym)
    return [_dir(), _dir((0.5, 0.5)), _dir((0.0,)), _dir((0.0, 0.25), 9)]


def _dir_items(r):
    return [c['args'][4] if len(c['args']) > 4 else None for c in P1.calls_to(r, 'TryTrainItem')]


def _dir_on(pair, f):
    out = []
    for lv in ((0.0, 0.0), (0.5, 0.5)):
        ro, r = run2(pair, f, _dir(lv), ('FixDuplicateItemRepair',))
        out.append(('two units of equipment 2 (levels %s): the second (remapped 0x12) repairs its own slot: '
                    'TryTrainItem(..., item) %s (switch off: -1, -1)' % (lv, _dir_items(r)),
                    returned(r) and _dir_items(r) == [M, 0x12]))
    ro, r = run2(pair, f, _dir((0.0,)), ('FixDuplicateItemRepair',))
    out.append(('one unit: the vanilla path (item -1: %s)' % _dir_items(r), returned(r) and _dir_items(r) == [M]))
    # TrainItem with the remapped unit (k = link type 7, equipment 2; item 0x12): its own g_gaugeRecord2 slot, and at
    # 0 its own name (MenuStr(0x12 + 0x1c3)) in the "repaired" entry
    ti = pair.func(0x0042a130, DIR_TRAIN)
    gr2 = pair.new.by_name['?g_gaugeRecord2@@3PAMA']
    for lv in (0.5, 0.0):
        rg, args, ov, rets, data = _dir()
        ov.update({obj(30): struct.pack('<f', lv), obj(31): struct.pack('<f', 1.0)})
        ro, r = run2(pair, ti, (rg, [obj(30), DIR_LINK, 0, obj(31), 0x12] + [0] * 7, ov, rets, data),
                     ('FixDuplicateItemRepair',))
        names = [c['args'][0] for c in P1.calls_to(r, 'GetString')]
        ok = returned(r) and written(r, gr2 + 0x12 * 4) == struct.pack('<f', lv) and written(r, gr2 + 8) is None
        if lv == 0.0:
            ok = ok and 0x12 + 0x1c3 in names and 2 + 0x1c3 not in names
        out.append(('TrainItem of the second unit (item 0x12), damage %g: g_gaugeRecord2[0x12] set, [2] (the first '
                    'unit\'s) untouched%s' % (lv, ', the "repaired" entry names unit 0x12 (strings %s)' % [hex(x) for x in names]
                                              if lv == 0.0 else ''), ok))
    return out


bcase('CPageBarracks::UpdateCrew (FixDuplicateItemRepair)', 'sh3exe', 0x00435b30, P2.UCR_SYM, 'void',
      'FixDuplicateItemRepair', 'SH3A-59', _dir_off, _dir_on,
      'the second of two identical units (0x12 / 0x14) is repaired in its own slot and logged under its own name',
      fix_args=[('TryTrainItem', 4, M)], pops={obj(7) + 0x800 + 16 * i: 0 for i in range(40)})


# --------------------------------------------------------------------------- sh3.exe: CPageFinal::Message (FixFlotillaBaseDocking, SH3A-35)
PFM_SYM = '?Message@CPageFinal@@UAEHHII@Z'
PFM_GI = obj(0x200)
PFM_STR = obj(0x50)     # GetString(id): PFM_STR + (id & 0xff) * 0x20
PFM_GETSTR = bytes.fromhex('8B442404' '25FF000000' 'C1E005') + b'\x05' + P(PFM_STR) + b'\xc2\x04\x00'
PFM_KEYS = dict([(P1.GETSTR, PFM_GETSTR)] + [('imp:%s!_strcmpi' % d, SF_STRCMP) for d in ('msvcr71.dll', 'MSVCR71.dll')])
PFM_NAMES = []
PFM_BASES = {0x2f1: b'Kiel', 0x2f2: b'Wilhelmshaven', 0x2f3: b'Lorient'}


def _pfm(name=b'Wilhelmshaven', nb=2):
    """"End patrol" (BUTTON_RELEASED 0x20000004) in a career (g_gameMode 1) on the page obj(0): g_pGame obj(1) ->
    m_sim +0xd8 obj(2) (m_units +0x7ec obj(3), m_mission +0x7e4) -> m_gameInfo +0x83c PFM_GI (m_curPatrol 1,
    career 0 (GetCurrentCareer), its patrol records m_careers[0] -> obj(8), m_patrols[0] -> obj(9); the home base
    m_startLocation 3 (string 0x2f1 "Kiel"); the flotilla m_flotList[m_flotillaIdx 0] 0x386 -> m_flotillas[0] with nb
    bases 0x2f1, 0x2f2 "Wilhelmshaven"); FindNearbyBase answers the base obj(5) named name (m_pszName +0x58; X +8,
    Z +0x10, heading +0x78) or none; GetGameObject the patrol history page obj(6) (m_patrols +0x1518 obj(7));
    GetString / _strcmpi as code; every other callee a stub."""
    gi = PFM_GI
    ov = {obj(0): bytes(0x400), obj(1): P(obj(12)) + bytes(0xfc), obj(1) + 0xd8: P(obj(2)), obj(2): bytes(0x900),
          obj(2) + 0x83c: P(gi), obj(2) + 0x7ec: P(obj(3)), obj(3): P(obj(13)) * 0xa00,
          gi + 0x1d9900: bytes(0x800), gi + 0x1d9b00: P(1), gi + 0x1d9944: P(obj(9)), gi + 0x1d9b28: P(obj(8)),
          gi + 0x1d9d18: bytes(4), gi + 0x1d9e3c: P(0) + bytes(8) + P(3) + bytes(0x40), gi + 0x1fe9dc: P(0x386) + P(M),
          gi + 0x1fea58: P(0), gi + 0x237878: P(nb) + P(0x2f1) + P(0x2f2) + bytes(0x20), gi + 0x1da37c: bytes(4),
          gi + 0x281838: bytes(4),
          obj(8): bytes(0x5d0 * 2), obj(9): bytes(0x6dd8 * 2), obj(6): P(obj(7)) * 0x600, obj(7): bytes(0x200),
          obj(5): bytes(0x80), obj(5) + 8: struct.pack('<dd', 10.5, 54.25), obj(5) + 0x58: P(obj(4)),
          obj(5) + 0x78: struct.pack('<f', 270.0), obj(4): (name or b'') + b'\0',
          PFM_STR: bytes(0x2000)}
    for i, t in PFM_BASES.items():
        ov[PFM_STR + (i & 0xff) * 0x20] = t + b'\0'
    ov.update(fake_vtable(obj(12), 64))
    ov.update(fake_vtable(obj(13), 64))
    return (regs(ecx=obj(0)), [0xaaaa0004, 0x20000004, 0] + [0] * 9, ov,
            {'?GetGameObject@@YAPAUsRuntimeInstance@@I@Z': obj(6), P3.GCC: 0,
             **{n: obj(5) if name is not None else 0 for n in ['?FindNearbyBase@@YAPAVCUnit@@PAV1@PAVCMission@@HHM@Z'] + PFM_NAMES}},
            [G_PGAME + (P(obj(1)),), (0x005fd914, '?g_gameMode@@3HA', P(1)), (0x005f5fb4, '?g_startYear@@3HA', P(1942)),
             (0x005f5fb8, '?g_startMonth@@3HA', P(6)), (0x005f5fbc, '?g_startDay@@3HA', P(1))])


def _pfm_setup(pair):
    P3.name_callees3(pair, 0x00455480, PFM_SYM, ('?UTankerContinueMission@hooks@cp@@YAXXZ',))
    for va, sym in ((0x005fd914, '?g_gameMode@@3HA'), (0x00566058, '?g_MenuStrings@@3VCMenuStrings@@A')):
        name_func(pair, va, sym)
    _set_kept(PFM_KEYS)
    # (FindNearbyBase answered under 1.4b's own name for it as well)
    PFM_NAMES[:] = sorted(n for n in pair.orig.identity(0x00444ca0) if '(' not in n and 'FindNearbyBase' in n)
    return [_pfm(), _pfm(b'Kiel'), _pfm(b'Lorient'), _pfm(None), _pfm(b'Wilhelmshaven', 1)]


def _pfm_port(r):
    """(CrtPort of the patrol record, of the career) as our run left them (None: not written)."""
    a, b = written(r, obj(8) + 0x5d0 + 0x16c), written(r, PFM_GI + 0x1d9e4c)
    return tuple(None if x is None else struct.unpack('<i', x)[0] for x in (a, b))


def _pfm_on(pair, f):
    out = []
    for name, nb, home, what in ((b'Wilhelmshaven', 2, True, 'another base of the flotilla\'s list: home'),
                                 (b'Kiel', 2, True, 'the home base: home, as 1.4b'),
                                 (b'Lorient', 2, False, 'a base outside the flotilla: a foreign port, as 1.4b'),
                                 (b'Wilhelmshaven', 1, False, 'a base past the flotilla\'s NbBases: a foreign port')):
        ro, r = run2(pair, f, _pfm(name, nb), ('FixFlotillaBaseDocking',))
        want = (3, 3) if home else (-1, -1)
        out.append(('docked at %s (%s): CrtPort %s (1.4b %s)%s' % (
            name.decode(), what, _pfm_port(r), _pfm_port(ro),
            '' if home else ', the port name written'), returned(r) and _pfm_port(r) == want and
            (home or written(r, obj(8) + 0x5d0 + 0x184, len(name) + 1) == name + b'\0')))
    return out


bcase('CPageFinal::Message (FixFlotillaBaseDocking)', 'sh3exe', 0x00455480, PFM_SYM, 'int', 'FixFlotillaBaseDocking',
      'SH3A-35', _pfm_setup, _restore_kept(_pfm_on, list(PFM_KEYS)),
      'docking at any base of the flotilla\'s list counts as returning home (CrtPort the home base); other bases stay '
      'foreign ports', pops={obj(13) + 0x800 + 16: 4})     # (the patrol log's Save(path), m_log0 +0x27b8)


# --------------------------------------------------------------------------- sh3.exe: CGame::LoadMenus (FixMenuBarDir, SH3A-33)
# menu.ini (CGame::m_menuIni +0x670) and the page's own File= ini share the fake CIniFile vtable LM_INI_VT, its
# getters as code: "Type" answers 0x403 (a page with File=), 0x40f (a progress bar, read from the page's ini), -1
# in turn; "GroupsNo" 1; "File" the page file; "Saved" yes; "Dir" true in the page's ini, false in menu.ini; any
# other key its default.  EngAlloc is a silent bump allocator over LM_HEAP (each object's first dword the fake
# menu item vtable LM_ITEM_VT: IsKindOf(0x40f) true); the constructors answer their object.
# (The page's ini gets sh3's own copy of CIniFile's vtable, ??_SCIniFile@@6B@, after the imported constructor: its
# getters then go through the imports, the same code under the import names.)
LM_SYM = '?LoadMenus@CGame@@QAE_NXZ'
LM_GAME, LM_GAME_VT, LM_INI_VT, LM_ITEM_VT = obj(0), obj(1), obj(2), obj(3)
LM_MENU_INI = LM_GAME + 0x670
LM_CNT, LM_TYPES, LM_FILE, LM_HP, LM_HEAP = obj(4), obj(4) + 0x10, obj(5), obj(6), obj(7)
LM_BAR = obj(4) + 0x40     # (the bar constructor's this)
LM_ALLOC = ('imp:Kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z')
LM_BUMP = bytes.fromhex('a1' + P(LM_HP).hex() + '8b4c2404' '83c10f' '83e1f0' '010d' + P(LM_HP).hex() + 'c3')
LM_INT = (bytes.fromhex('8B542408' '66813A5479' '7516') + b'\x8b\x15' + P(LM_CNT) + b'\x8b\x04\x95' + P(LM_TYPES) +
          b'\xff\x05' + P(LM_CNT) + bytes.fromhex('C20C00' '66813A4772' '7508' 'B801000000' 'C20C00' '8B44240C' 'C20C00'))
LM_STRPTR = bytes.fromhex('8B542408' '66813A4669' '7508') + b'\xb8' + P(LM_FILE) + bytes.fromhex('C20C00' '8B44240C' 'C20C00')
LM_YESNO = bytes.fromhex('8B542408' '66813A5361' '7508' 'B801000000' 'C20C00' '33C0' 'C20C00')
LM_BOOL = bytes.fromhex('8B542408' '66813A4469' '750E' '33C0') + b'\x81\xf9' + P(LM_MENU_INI) + \
    bytes.fromhex('0F95C0' 'C20C00' '33C0' 'C20C00')
LM_ISKIND = bytes.fromhex('8B442404' '3D0F040000' '0F94C0' 'C20400')
LM_CTORS = ('??0MenuPage@@QAE@PAVMenuItem@@PBDI@Z', '??0CMenuProgressBar@@QAE@PAVMenuItem@@PBDIMMMMMMM_N21MMMH@Z')
LM_INI_CTOR = 'imp:filemanager.dll!??0CIniFile@@QAE@PBD_N@Z'
LM_IMP = 'imp:filemanager.dll!?%s'     # (the ini getters called directly, through the import)
LM_KEYS = {}
LM_KEY_NAMES = [slot(LM_INI_VT, i) for i in (8, 10, 16, 18)] + [slot(LM_ITEM_VT, 2), LM_INI_CTOR, '?Mod_MenuIniFallback@@YAHPADIIH@Z'] + \
    [LM_IMP % n for n in ('GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z', 'GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z', 'GetPrivateProfileYesNo@CIniFile@@UAE_NPBD0_N@Z', 'GetPrivateProfileBool@CIniFile@@UAE_NPBD0_N@Z')] + \
    list(LM_ALLOC) + list(LM_CTORS)


def _lm(types=(0x403, 0x40f)):
    """CGame obj(0) (vtable LM_GAME_VT: FindByID +0x54 none, Reset, Get/SetScrollSpeed; m_menuIni +0x670 with
    LM_INI_VT); "Type" answers types, then -1; g_pMenuFonts none."""
    ov = {LM_GAME: P(LM_GAME_VT) + bytes(0x6fc), LM_MENU_INI: P(LM_INI_VT), LM_CNT: P(0),
          LM_TYPES: b''.join(P(t) for t in types) + P(M), LM_BAR: P(0), LM_FILE: b'data/menu/page_x.ini\0', LM_HP: P(LM_HEAP),
          LM_HEAP: P(LM_ITEM_VT) * 0x1000}
    for vt, n in ((LM_GAME_VT, 40), (LM_INI_VT, 24), (LM_ITEM_VT, 40)):
        ov.update(fake_vtable(vt, n))
    return (regs(ecx=LM_GAME), [0] * 12, ov, {slot(LM_GAME_VT, 21): 0, '?Find@CMenuRuntimeClass@@SAPAV1@I@Z': 0},
            [(0x00544998, '?g_pMenuFonts@@3PAVCMenuFontList@@A', P(0))])


def _lm_setup(pair):
    P3.name_callees3(pair, 0x004047b0, LM_SYM, ('?Mod_MenuIniFallback@@YAHPADIIH@Z',))
    for va, sym in ((0x00544998, '?g_pMenuFonts@@3PAVCMenuFontList@@A'), (0x0054499c, '?g_pExitPrompt_r3@@3PAVCPageMessage@@A'),
                    (0x005449ac, '?g_cmdStateColors@@3PAXA'), (0x005449b4, '?g_bMenusFromIni@@3_NA'),
                    (0x0051da7c, '??_C@_00CNPNBAHC@?$AA@'), (0x0051e578, '??_SCIniFile@@6B@')):
        name_func(pair, va, sym)
    keys = {slot(LM_INI_VT, 10): LM_INT, slot(LM_INI_VT, 8): LM_STRPTR, slot(LM_INI_VT, 16): LM_YESNO,
            slot(LM_INI_VT, 18): LM_BOOL, slot(LM_ITEM_VT, 2): LM_ISKIND,
            LM_IMP % 'GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': LM_INT,
            LM_IMP % 'GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z': LM_STRPTR,
            LM_IMP % 'GetPrivateProfileYesNo@CIniFile@@UAE_NPBD0_N@Z': LM_YESNO,
            LM_IMP % 'GetPrivateProfileBool@CIniFile@@UAE_NPBD0_N@Z': LM_BOOL,
            LM_INI_CTOR: b'\xc7\x01' + P(LM_INI_VT) + bytes.fromhex('8BC1C20800'),
            '?Mod_MenuIniFallback@@YAHPADIIH@Z': bytes.fromhex('8B442410C3')}     # (ours only: the menu file's size)
    for k in LM_ALLOC:
        keys[k] = LM_BUMP
    for c in LM_CTORS:
        pop = pair.new.callee_pop(pair.new.by_name[c])
        assert pop == pair.orig.callee_pop(pair.orig.by_name[c]), c
        keys[c] = (b'\x89\x0d' + P(LM_BAR) if 'Progress' in c else b'') + b'\x8b\xc1\xc2' + struct.pack('<H', pop)
    LM_KEYS.clear()
    LM_KEYS.update(keys)
    _set_kept(keys)
    return [_lm(), _lm((0x40f,)), _lm((0x403, 0x40f, 0x40f)), _lm(())]


def _lm_on(pair, f):
    out = []
    for types, want, what in (((0x403, 0x40f), 1, 'a bar in a page\'s own file (its Dir=true)'),
                              ((0x40f,), 0, 'a bar in menu.ini (its Dir=false), as 1.4b')):
        ro, r = run2(pair, f, _lm(types), ('FixMenuBarDir',))
        d = lambda x: (lambda b: b and written(x, struct.unpack('<I', b)[0] + 0xf1, 1))(written(x, LM_BAR, 4))
        out.append(('%s: the bar\'s m_dir %r (1.4b %r)' % (what, d(r), d(ro)), returned(r) and d(r) == bytes([want])))
    return out


bcase('CGame::LoadMenus (FixMenuBarDir)', 'sh3exe', 0x004047b0, LM_SYM, 'int', 'FixMenuBarDir', 'SH3A-33', _lm_setup,
      _restore_kept(_lm_on, LM_KEY_NAMES),
      'a progress bar in a page\'s own file takes Dir from that file (1.4b: from menu.ini)',
      pops=dict([(LM_INI_VT + 0x800 + 16 * i, p) for i, p in ((0, 4), (7, 0x14), (9, 0x10), (12, 0xc))] +
                [(LM_ITEM_VT + 0x800 + 16 * i, p) for i, p in ((0, 4), (14, 0x14), (21, 0xc))] +
                [(LM_GAME_VT + 0x800 + 16 * i, p) for i, p in ((2, 4), (21, 0xc), (35, 4))]))


# --------------------------------------------------------------------------- SH3Sim: cmdr_AIShip::ReportContact (FixAswWaitAndListen, SIM-08)
# The escort obj(0) (cmdr_AIShip, with orders: no waypoint leg) gets a confirmed submarine contact p obj(1) (kind 1,
# m_nC 2); its formation (ship obj(2) -> unit obj(3) -> group obj(4)) has two free escorts A obj(10) and B obj(11)
# (units obj(12) / obj(13), kind 2, no group); no group of its own leads.  SimAIShipNearest answers A, B, A, B, ...
# (code: 1.4b's copy takes the list in eax, pos in ecx, &d in edi and pops its maxD; ours is cdecl); Random32 (in
# the inlined SimRandomI) answers one value, so every role draws its weight's share of it and the last one wins: the hunt (1) with the switch off, the hunt with a
# waiting leader (2) with it on.  Kernel's sAutoList code runs for real (run_fn_sim.CASE_IMPORTS); operator new is
# a bump allocator over obj(30).., the escorts' NewPoint (slot 28) answers the point obj(20).
RC_SYM = '?ReportContact@cmdr_AIShip@@UAE_NH@Z'
RC_CNT, RC_TBL, RC_HP, RC_HEAP = obj(5), obj(5) + 0x10, obj(6), obj(30)
RC_VT = obj(7)          # the escorts' vtable (fake)
RC_RET14 = (0x1001ade5, 0x1001af54, 0x1001aff6, 0x1001b080)     # 1.4b's SimAIShipNearest call sites
RC_NEAREST = (b'\x8b\x15' + P(RC_CNT) + b'\x8b\x04\x95' + P(RC_TBL) + b'\xff\x05' + P(RC_CNT) + b'\x8b\x14\x24' +
              b''.join(b'\x81\xfa' + P(a) + b'\x74' + bytes([8 * (len(RC_RET14) - 1 - i) + 1]) for i, a in enumerate(RC_RET14)) +
              b'\xc3' + b'\xc2\x04\x00')
RC_RAND = 'imp:kernel.dll!?Random32@@YAIXZ'     # (SimRandomI, inlined: lo + (hi - lo) * Random32() / ...)
RC_BUMP = bytes.fromhex('a1' + P(RC_HP).hex() + '8b4c2404' '83c10f' '83e1f0' '010d' + P(RC_HP).hex() + 'c3')
RC_NAMES = ((0x10001230, '?ToScene@CSimController@@QAEXPAMPAVCEarthCoords@@@Z'), (0x100192e0, '??0CAIShipGo@@QAE@XZ'),
            (0x1001bc20, '?SimAIShipAppend@@YAXPAVcmdr_AIShip@@PAUsAutoList@@@Z'),
            (0x1001aa60, '?SimAIShipNearest@@YAPAVcmdr_AIShip@@PAUSSimAutoList@@PAM1M@Z'),
            (0x100190d0, '?Unfollow@cmdr_AIShip@@QAEXXZ'), (0x1001bd40, '?SimAIShipCenter@@YAXPAVcmdr_AIShip@@PAM@Z'),
            (0x1001bc50, '?SimAIShipBox@@YAXPAVcmdr_AIShip@@PAM@Z'), (0x10019130, '?Merge@CAIShipGroup@@QAEXPAVCAIPoint@@@Z'),
            (0x10016950, '??0CAIPoint@@QAE@PAPAUsAutoList@@@Z'), (0x10016a50, '?CopyFrom@CAIPoint@@QAEAAV1@PAV1@@Z'))
RC_KEYS = {}
_RC_KEY_NAMES = ['imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z', 'imp:kernel.dll!?Remove@sAutoList@@QAEXXZ',
                 'imp:kernel.dll!??1sAutoList@@UAE@XZ', 'imp:kernel.dll!??0sAutoList@@QAE@PAPAU0@@Z',
                 '?SimAIShipNearest@@YAPAVcmdr_AIShip@@PAUSSimAutoList@@PAM1M@Z'] + \
    ['imp:%s!??2@YAPAXI@Z' % d for d in ('msvcr71.dll', 'MSVCR71.dll')] + \
    ['imp:%s!?EngAlloc@@YAPAXIPBDH@Z' % d for d in ('kernel.dll', 'Kernel.dll')]


def _rc_keys():
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'invariants'))
    import run_fn_sim
    keys = dict(run_fn_sim.CASE_IMPORTS)
    keys['?SimAIShipNearest@@YAPAVcmdr_AIShip@@PAUSSimAutoList@@PAM1M@Z'] = RC_NEAREST
    for d in ('msvcr71.dll', 'MSVCR71.dll'):
        keys['imp:%s!??2@YAPAXI@Z' % d] = RC_BUMP
    for d in ('kernel.dll', 'Kernel.dll'):
        keys['imp:%s!?EngAlloc@@YAPAXIPBDH@Z' % d] = RC_BUMP
    return keys


def _rc(confirmed=2, n=2):
    """the escort obj(0) and the contact obj(1) (m_nC confirmed); n free escorts of the formation (A, B)."""
    me = bytearray(0x200)
    me[0xa4:0xa8] = P(obj(8))                    # m_pRecord: no group
    me[0xa8:0xac] = P(2)
    me[0xbc:0xc0] = struct.pack('<f', 0.5)       # m_fSkill
    me[0xf8:0xfc] = P(obj(2))                    # m_nShip
    me[0x14c:0x150] = P(obj(9))                  # m_pOrders: some
    me[0x15c:0x160] = P(obj(0))
    ov = {obj(0): bytes(me), obj(8): bytes(0x100), obj(9): bytes(0x40),
          obj(1): bytes(0x1c) + P(1) + bytes(0x80), obj(1) + 0xc: P(confirmed),
          obj(1) + 0x74: struct.pack('<3f', 100.0, -50.0, 2000.0),
          obj(2): bytes(0x140), obj(2) + 0x130: P(obj(3)), obj(3): bytes(0x80), obj(3) + 0x74: P(obj(4)),
          obj(4): bytes(0x40), obj(4) + 0x28: P(obj(14)) + P(n), obj(14): b''.join(P(obj(12 + i)) for i in range(n)),
          RC_CNT: P(0), RC_TBL: (P(obj(10)) + P(obj(11))) * 8, RC_HP: P(RC_HEAP), RC_HEAP: bytes(0x4000),
          obj(20): bytes(0xa8), obj(20) + 0xc: P(5), obj(21): bytes(0x1000), obj(21) + 0xdac: struct.pack('<f', 1.0)}
    for i in range(n):
        c = bytearray(0x200)
        c[0:4] = P(RC_VT)
        c[0xa8:0xac] = P(2)
        c[0xbc:0xc0] = struct.pack('<f', 0.5)
        c[0x15c:0x160] = P(obj(10 + i))
        ov[obj(10 + i)] = bytes(c)
        ov[obj(12 + i)] = bytes(4) + P(obj(10 + i)) + bytes(0x80)
    ov.update(fake_vtable(RC_VT, 40))
    return (regs(ecx=obj(0)), [obj(1)] + [0] * 11, ov, {slot(RC_VT, 28): obj(20), RC_RAND: 0x40000000},
            [(0x1004497c, '?s_pSimMan@CSimController@@2PAV_SimMan@@A', P(obj(21)))])


def _rc_setup(pair):
    # (and the vtables the inlined constructors store; 1.4b's 0x10036c5c is a copy of its CSimLink vftable that
    # ours folded, as in run_fn_sim.DATA_ALIASES)
    for va, sym in RC_NAMES + ((0x1004497c, '?s_pSimMan@CSimController@@2PAV_SimMan@@A'),
                               (0x10036c48, '??_7CAIShipTurn@@6B@'), (0x10036c5c, '??_7CSimLink@@6B@'),
                               (0x10036c0c, '??_7CAIShipZig@@6B@')):
        name_func(pair, va, sym)
    RC_KEYS.clear()
    RC_KEYS.update(_rc_keys())
    _set_kept(RC_KEYS)
    return [_rc(), _rc(1), _rc(2, 1)]


def _rc_type(r):
    """the new group's m_nType (+0xc) as our run left it: the group our escorts now follow (+0x164)."""
    g = written(r, obj(10) + 0x164, 4)
    return g and struct.unpack('<i', written(r, struct.unpack('<I', g)[0] + 0xc, 4) or P(M))[0]


def _rc_on(pair, f):
    ro, r = run2(pair, f, _rc(), ('FixAswWaitAndListen',))
    out = [('two free escorts, a confirmed contact, hunt and wait-and-listen both possible (Random32 answering one '
            'value: the last role drawn wins): the wait-and-listen group (type %s; 1.4b %s: its weight zeroed, the hunt)' % (
                _rc_type(r), _rc_type(ro)), returned(r) and _rc_type(r) == 2 and _rc_type(ro) == 1)]
    ro, r = run2(pair, f, _rc(2, 1), ('FixAswWaitAndListen',))
    out.append(('one free escort: no wait-and-listen group (type %s, as 1.4b %s)' % (_rc_type(r), _rc_type(ro)),
                returned(r) and _rc_type(r) == _rc_type(ro) != 2))
    return out


bcase('cmdr_AIShip::ReportContact (FixAswWaitAndListen)', 'sh3sim', 0x1001aae0, RC_SYM, 'bool', 'FixAswWaitAndListen',
      'SIM-08', _rc_setup, _restore_kept(_rc_on, _RC_KEY_NAMES),
      'with two or more escorts on a firm contact the wait-and-listen group (one ship holds station, the others '
      'run in) can be chosen; it was never chosen',
      follow=[(0x10019320, '??_GSSimAutoList@@UAEPAXI@Z'), (None, '?SimAIShipJoin@@YAXPAVcmdr_AIShip@@PAVCAIShipGroup@@@Z'),
              (None, '?SimAIShipTurnAway@@YAXPAVcmdr_AIShip@@0@Z')],
      pops={RC_VT + 0x800 + 16 * 28: 0})

