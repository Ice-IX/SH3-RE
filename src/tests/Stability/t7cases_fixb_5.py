"""t7cases_fixb_5.py: round 2 slice fix_b, part 5 -- the T7 emulator cases of the sh3.exe fixes read in review on
2026-12-19 (SH3A-63 / SH3A-64, UI-49, MIS-78, MIS-79; A4-CPK-01: our community-patch code, an on-only case).  The
method and helpers: t7cases_fixb.py; run by run_t7_fixb.py, which imports every t7cases_fixb_*.py part."""
import struct

from t7cases_fixb import *  # noqa: F401,F403
from t7cases_fixb import (acase, trig, run2, name_func, own_global_reads, M, P, regs, obj, fake_vtable, slot,
                          returned, wint, written, SUBWEAPON, CASES)
from t7cases_fixb_2 import _gct, _gct_normal, _gct_intr, _line_alloc, GCT_SYM

MOD = 't7cases_fixb_5'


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


def _intr(table, on):
    """table: {name: code}: silent intrinsics on (or removed)."""
    import emucheck
    for k, code in table.items():
        if on:
            emucheck.INTRINSICS[k] = code
            emucheck.SILENT.add(k)
        else:
            emucheck.INTRINSICS.pop(k, None)
            emucheck.SILENT.discard(k)


# --------------------------------------------------------------------------- sh3.exe: CGameInfo::CGameInfo (SH3A-63, SH3A-64)
# The members the constructor never set in 1.4b (CGameInfo obj(0x30), our headers' offsets): m_crtPort +0x1d9e4c, the
# departure point +0x1d9e50 (long, double), +0x1d9e58 (lat, double), +0x1d9e60 (heading, float), m_quitAfterSave
# +0x1da37c, m_crewFlags[22..65] +0x1da43c + 22, m_careerChangePending +0x281838.  The SH3A-23 case's inputs (_gct:
# the object zeroed) with these bytes as page heap leaves a new block: 0xC0.
GI = obj(0x30)
GI_UNINIT = ((0x1d9e4c, 4, 'm_crtPort'), (0x1d9e50, 8, 'm_departurePointLong'), (0x1d9e58, 8, 'm_departurePointLat'),
             (0x1d9e60, 4, 'm_departurePointHeading'), (0x1da37c, 1, 'm_quitAfterSave'),
             (0x1da43c + 22, 0x42 - 22, 'm_crewFlags[22..65]'), (0x281838, 1, 'm_careerChangePending'))
GI_OWN = [(0x0051d7b4, 0x0051d7b8)] + [(GI + o, GI + o + n) for o, n, _ in GI_UNINIT]


def _gct_heap(patrols=2, careers=2):
    """_gct with the never-set members filled with 0xC0 (a page-heap block)."""
    rg, a, ov, rets, data = _gct(patrols, careers)
    ov = dict(ov)
    for blob_at in (GI + 0x1d9000, GI + 0x281000):
        b = bytearray(ov[blob_at])
        for o, n, _ in GI_UNINIT:
            if blob_at <= GI + o < blob_at + len(b):
                b[GI + o - blob_at:GI + o - blob_at + n] = b'\xc0' * n
        ov[blob_at] = bytes(b)
    return rg, a, ov, rets, data


def _gct_heap_off(pair):
    return _gct_normal(pair) + [_gct_heap(), _gct_heap(1, 3)]


def _gct_heap_trigger(pair, f):
    out = []
    try:
        ro, r = run2(pair, f, _gct_heap())
        for o, n, what in GI_UNINIT:
            got, orig = written(r, GI + o, n), written(ro, GI + o, n)
            out.append(('%s on a page-heap block (0xC0 bytes): set to 0 (1.4b: not written, %s)' % (
                what, 'the 0xC0 bytes stay' if orig is None else orig.hex()),
                returned(r) and got == bytes(n) and orig is None))
    finally:
        _gct_intr(False)
    return out


acase('CGameInfo::CGameInfo (SH3A-63 / SH3A-64)', 'sh3exe', 0x004fdda0, GCT_SYM, 'void', ('SH3A-63', 'SH3A-64'),
      _gct_normal, _gct_heap_trigger,
      'trigger: a CGameInfo block holding garbage (page heap\'s 0xC0): the departure point, m_crtPort, '
      'm_quitAfterSave, m_crewFlags[22..65] and m_careerChangePending start at 0',
      module=MOD, off=_gct_heap_off, own_reads=GI_OWN)


# --------------------------------------------------------------------------- sh3.exe: CRadioReports::ShowRadioMessage (UI-49)
SRM_SYM = '?ShowRadioMessage@CRadioReports@@QAEXPAVCGameSim@@PAVCLogbook@@PAD_N22@Z'
SRM_GETSTR = '?GetString@CMenuStrings@@UAEPADH@Z'
ENGFREE = 'imp:kernel.dll!?EngFree@@YAXPAX@Z'
SRM_GSFN = obj(0x2f) + 0x800      # the sim's string getter (CGameSim +0x948): a stub
# 1.4b's sprintf: copies its format (the second argument) to the destination (the first)
SRM_SPRINTF = b'\x8b\x44\x24\x04\x8b\x4c\x24\x08\x8a\x11\x88\x10\x40\x41\x84\xd2\x75\xf6\xc3'
# ours' StabFmt (UI-12; whole-program register convention: the destination in edi, the format in esi): the same copy
SRM_STABFMT = b'\x56\x57\x8a\x06\x88\x07\x46\x47\x84\xc0\x75\xf6\x5f\x5e\x89\xf8\xc3'
SRM_INTR = {'imp:msvcr71.dll!sprintf': SRM_SPRINTF, '?StabFmt@@YAPADPADIPBD1IZZ': SRM_STABFMT,
            '?StabSLen@@YAIPBD000@Z': b'\x33\xc0\xc3', ENGFREE: b'\xc3'}


def _srm_intr(on):
    """the formatters (1.4b sprintf, ours StabFmt / StabSLen: UI-12, always on with Enabled=1) as silent copies of
    their format; the allocators (_line_alloc: obj(0x40)) and EngFree silent: UI-12's reallocation of the buffer is
    one EngFree / EngAlloc more on our side."""
    _line_alloc(on)
    _intr(SRM_INTR, on)


def _srm(player, frm=True):
    """ShowRadioMessage(sim obj(0x20), logbook obj(0x22), text obj(0x23), sound 1, from obj(0x24) or NULL, title
    obj(0x24)): sim +0x7ec the units config obj(0x21) (+0x88 the player's unit obj(0x25) or NULL), the getter +0x948;
    every format a plain text (the getter's obj(0x26), GetString's obj(0x27))."""
    ov = {obj(0x20): bytes(0x950), obj(0x20) + 0x7ec: P(obj(0x21)), obj(0x20) + 0x948: P(SRM_GSFN),
          obj(0x21): bytes(0x100), obj(0x21) + 0x88: P(obj(0x25) if player else 0), obj(0x25): bytes(0x100),
          obj(0x22): bytes(0x40), obj(0x23): b'Convoy sighted\0', obj(0x24): b'BdU\0', obj(0x26): b'RADIO\0',
          obj(0x27): b'LOGLINE\0', obj(0x40): bytes(0x800)}
    rets = {'indirect:0x%08x' % SRM_GSFN: obj(0x26), SRM_GETSTR: obj(0x27)}
    return (regs(ecx=obj(0x2e)), [obj(0x20), obj(0x22), obj(0x23), 1, obj(0x24) if frm else 0, obj(0x24)] + [0] * 6,
            ov, rets)


def _srm_normal(pair):
    name_func(pair, 0x004ca800, SRM_GETSTR)
    name_func(pair, 0x004efb40, '?PostLogMessage@CGameInfo@@QAEXPBDHPAVCGameSim@@H_NPAH@Z')     # (1.4b: CGameSimView *)
    _srm_intr(True)
    return [_srm(True), _srm(True, False)]


def _srm_off(pair):
    return _srm_normal(pair) + [_srm(False)]


def _srm_trigger(pair, f):
    import emucheck
    emucheck.INTRINSICS.pop(ENGFREE, None)      # (EngFree a plain stub: its calls are traced)
    emucheck.SILENT.discard(ENGFREE)
    ro, r = run2(pair, f, _srm(False))
    rp, rpn = run2(pair, f, _srm(True))
    return [('no player unit: the text buffer (obj(0x40)) is freed, nothing else is called (1.4b: allocated and lost)',
             returned(r) and [c['args'][:1] for c in calls_to(r, 'EngFree')] == [[obj(0x40)]] and
             not calls_to(ro, 'EngFree') and not calls_to(r, 'AddEntry')),
            ('a player unit: the buffer is freed once at the end, as 1.4b (ours 2 EngFree: UI-12\'s reallocation and '
             'the end; 1.4b 1)', returned(rpn) and len(calls_to(rpn, 'EngFree')) == 2 and
             len(calls_to(rp, 'EngFree')) == 1)]


acase('CRadioReports::ShowRadioMessage', 'sh3exe', 0x004917d0, SRM_SYM, 'void', 'UI-49', _srm_normal,
      then(_srm_trigger, lambda: _srm_intr(False)),
      'trigger: a radio message with no player unit frees its text buffer', module=MOD, off=_srm_off,
      own_reads=[(obj(0x23), obj(0x23) + 0x10), (obj(0x24), obj(0x24) + 8)])     # (UI-12's StabSLen reads)


# --------------------------------------------------------------------------- sh3.exe: CContactsManager::ForgetUnit (MIS-78)
FGU_SYM = '?ForgetUnit@CContactsManager@@QAEXPAVCTypeID@@@Z'
CLIST = (0x00554694, '?g_pContactList@@3PAUsUnitContact@@A')
SELCT = (0x0055469c, '?g_pSelectedContact@@3PAUsUnitContact@@A')
UNIT, OTHER = obj(1), obj(7)


def _fgu(subw=True, station=True, target=OTHER, contact=True):
    """ForgetUnit(UNIT obj(1)) on the manager obj(0): the contact list obj(2) -> obj(3) (m_pUnit +0xf4: obj(3) holds
    UNIT when `contact`), the selected contact obj(3); g_pSubWeapon obj(5) (or NULL), its m_pSonarStation +0x20 obj(6)
    (or NULL) whose m_pTarget +0x14 is `target`."""
    ov = {obj(2): P(0) + P(obj(3)), obj(2) + 0xf4: P(obj(8)) + P(obj(9)), obj(3): P(0) + P(0),
          obj(3) + 0xf4: P(UNIT if contact else obj(8)) + P(obj(9)),
          obj(5): bytes(0x20) + P(obj(6) if station else 0), obj(6): bytes(0x14) + P(target) + bytes(0x10)}
    data = [CLIST + (P(obj(2)),), SELCT + (P(obj(3)),), SUBWEAPON + (P(obj(5) if subw else 0),)]
    return regs(ecx=obj(0)), [UNIT] + [0] * 11, ov, {}, data


def _fgu_inputs(pair):
    name_func(pair, 0x004b8650, '?Selection_OnContactRemoved@@YAXPAUsUnitContact@@@Z')
    return [_fgu(), _fgu(subw=False), _fgu(station=False), _fgu(target=0), _fgu(contact=False)]


def _fgu_off(pair):
    return _fgu_inputs(pair) + [_fgu(target=UNIT), _fgu(target=UNIT, contact=False)]


_fgu_wrap, _fgu_own = own_global_reads([SUBWEAPON[1]], [(SUBWEAPON[0], SUBWEAPON[0] + 4), (obj(5) + 0x20, obj(5) + 0x24),
                                                        (obj(6) + 0x14, obj(6) + 0x18)])

acase('CContactsManager::ForgetUnit', 'sh3exe', 0x004b2ad0, FGU_SYM, 'void', 'MIS-78', _fgu_wrap(_fgu_inputs),
      trig([('the hydrophone station\'s target is the unit forgotten: m_pTarget cleared, the contact forgotten as 1.4b '
             '(1.4b keeps the pointer to the deleted unit)', _fgu(target=UNIT),
             lambda r, o: returned(r) and wint(r, obj(6) + 0x14) == 0 and wint(o, obj(6) + 0x14) is None and
             wint(r, obj(3) + 0xf4) == 0 and len(calls_to(r, 'Selection_OnContactRemoved')) == 1),
            ('the same with no contact of the unit: m_pTarget cleared (1.4b: kept)', _fgu(target=UNIT, contact=False),
             lambda r, o: returned(r) and wint(r, obj(6) + 0x14) == 0 and wint(o, obj(6) + 0x14) is None),
            ('another unit locked: m_pTarget kept', _fgu(target=OTHER),
             lambda r, o: returned(r) and wint(r, obj(6) + 0x14) is None)]),
      'trigger: forgetting the hydrophone station\'s target unit clears m_pTarget', module=MOD,
      off=_fgu_wrap(_fgu_off), own_reads=_fgu_own)


# --------------------------------------------------------------------------- sh3.exe: CSonarStation::UpdateTarget (MIS-79)
UPT_SYM = '?UpdateTarget@CSonarStation@@QAEXXZ'
SONVT = obj(2)
CMGR = (0x005546a0, '?g_pContactsMgr@@3PAUCContactsManager@@A')
GSIM = (0x00554a88, '?g_pSim@@3PAVCGameSim@@A')
FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
UPT_NAMES = ((0x004b83b0, '?SecondsBetween@@YAKPAU_SYSTEMTIME@@0@Z'),
             (0x004b2a40, '?FindContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@@Z'),
             (0x004b3710, '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z'))
UPT_LIST = obj(6)       # g_pSonarList (GetTargets): CListLink obj(6) (next +4 obj(16), m_pOwner +0xc obj(7)), obj(16) (owner obj(14))
UPT_UNIT = obj(11)
UPT_DEAD = obj(13)      # a freed SonarTarget (no longer in the list) whose memory still names the target's object


def _upt_intr(on):
    """SonarCtl::GetTargets (virtual, slot 18): silent code answering UPT_LIST (with MIS-79 ours asks once more)."""
    _intr({slot(SONVT, 18): b'\xb8' + P(UPT_LIST) + b'\xc3'}, on)


def _upt(best, contact=False, cur=0):
    """UpdateTarget on the station obj(0) (m_pSonar +0 obj(1), m_pSensors +4 obj(3) (the hydrophone sensor on:
    +0x1f8), m_nHydrophone +8 = 0, m_bActive +0x10, m_pTarget +0x14 = cur); the sonar obj(1) (vtable SONVT,
    m_pBest +0x74 = best); the list's targets obj(7) (target +0x2c obj(8)) and obj(14) (target obj(15)), both
    objects' subObjects +0x20 obj(9); FindByID answers
    the unit instance obj(10) (m_unit +0x28 UPT_UNIT: m_pObject +0xbc obj(8)); FindContact answers the contact obj(12)
    (type 5: a surface ship) or NULL."""
    ov = {obj(0): P(obj(1)) + P(obj(3)) + P(0) + P(M) + b'\x01\0\0\0' + P(cur) + P(0) + P(0) + P(7) + bytes(8),
          obj(1): P(SONVT) + bytes(0x70) + P(best) + b'\x00\0\0\0', obj(3) + 0x1f8: b'\x01' + bytes(9),
          UPT_LIST: P(0) + P(obj(16)) + P(0) + P(obj(7)), obj(16): P(0) + P(0) + P(0) + P(obj(14)),
          obj(7) + 0x2c: P(obj(8)), obj(8) + 0x20: P(obj(9)), obj(15) + 0x20: P(obj(9)),
          obj(10) + 0x28: P(UPT_UNIT), UPT_UNIT + 0xbc: P(obj(8)), UPT_DEAD + 0x2c: P(obj(8)),
          obj(14) + 0x2c: P(obj(15)), obj(12): bytes(0x110), obj(12) + 0xfc: P(5), obj(4): bytes(0x20),
          obj(5) + 0x82c: bytes(0x10)}
    ov.update(fake_vtable(SONVT, 24))
    rets = {FINDBYID: obj(10), UPT_NAMES[1][1]: obj(12) if contact else 0, UPT_NAMES[0][1]: 1000}
    data = [CMGR + (P(obj(4)),), GSIM + (P(obj(5)),)]
    return regs(ecx=obj(0)), [0] * 12, ov, rets, data


def _upt_normal(pair):
    for va, sym in UPT_NAMES:
        name_func(pair, va, sym)
    _upt_intr(True)
    return [_upt(obj(7)), _upt(obj(7), True), _upt(0, True, UPT_UNIT), _upt(obj(14), True)]


def _upt_off(pair):
    return _upt_normal(pair) + [_upt(UPT_DEAD, True), _upt(UPT_DEAD, False, UPT_UNIT)]


acase('CSonarStation::UpdateTarget', 'sh3exe', 0x004bc120, UPT_SYM, 'void', 'MIS-79', _upt_normal,
      then(trig([('m_pBest a target freed after SonarCtl::Action (not in g_pSonarList) whose memory still names the '
                  'list target\'s object: nothing locked, m_pTarget 0 (1.4b reads it and locks the unit)',
                  _upt(UPT_DEAD, True),
                  lambda r, o: returned(r) and wint(r, obj(0) + 0x14) == 0 and wint(r, obj(0) + 0x18) == 0 and
                  wint(o, obj(0) + 0x14) == UPT_UNIT),
                 ('m_pBest the live list target: locked as 1.4b', _upt(obj(7), True),
                  lambda r, o: returned(r) and wint(r, obj(0) + 0x14) == wint(o, obj(0) + 0x14) == UPT_UNIT and
                  wint(r, obj(0) + 0x18) == obj(12))]),
           lambda: _upt_intr(False)),
      'trigger: a freed m_pBest (not in g_pSonarList) is not read; nothing is locked', module=MOD,
      off=_upt_off, own_reads=[(UPT_DEAD + 0x2c, UPT_DEAD + 0x30)])


# --------------------------------------------------------------------------- sh3.exe: cp::hooks::RequestNewGrid (A4-CPK-01, ours)
# On-only ('ova': None, run_t7_fixb.run_case): Stiebler 4C's grid request is our community-patch code (no 1.4b
# function); A4-CPK-01's EngFree has no switch (a fix of ours).  The calls are stubs: Depth 0.0, MissionUnits the
# units config obj(1) (m_bGridReached +0x31, m_bGridDone +0x32, m_pszPatrolArea +0x64), PlayerSub the boat obj(2),
# GridRequestOf 2923 (granted), GridDenyOf 0, PickGridOf "CF98" (obj(3)), EngAlloc obj(4).
RNG_SYM = '?RequestNewGrid@hooks@cp@@YAXXZ'
RNG_ALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def _rng_enable(pair):
    """our address of g_cp.stiebler.changePatrolGrid: the operand of the function's first test (mov al, [imm32])."""
    import capstone
    va = pair.new.by_name[RNG_SYM]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for i in md.disasm(pair.new.image_bytes[va - pair.new.lo:va - pair.new.lo + 0x20], va):
        if i.mnemonic == 'mov' and i.operands[1].type == capstone.x86.X86_OP_MEM and i.operands[1].mem.base == 0:
            return i.operands[1].mem.disp & 0xffffffff
    raise SystemExit('RequestNewGrid: no first test')


def _rng_on(pair, f):
    import emucheck
    en = _rng_enable(pair)
    out = []
    rets = {'?MissionUnits@stiebler@cp@@YAPAXXZ': obj(1), '?PlayerSub@core@cp@@YAPAVunit_Submarine@@XZ': obj(2),
            '?GridRequestOf@stiebler@cp@@YAH_N0NNM0@Z': 2923, '?GridDenyOf@stiebler@cp@@YA_NIM@Z': 0,
            '?PickGridOf@stiebler@cp@@YAPBDPBDI_N1@Z': obj(3), RNG_ALLOC: obj(4)}
    # (an allocator intrinsic an earlier case of the list left in place is put aside: EngAlloc / EngFree traced here)
    aside = {k: emucheck.INTRINSICS.pop(k) for k in list(emucheck.INTRINSICS) if 'engalloc' in k.lower() or
             'engfree' in k.lower()}
    silent = {k for k in emucheck.SILENT if 'engalloc' in k.lower() or 'engfree' in k.lower()}
    emucheck.SILENT.difference_update(silent)
    emucheck.INTRINSICS['?Depth@core@cp@@YAMXZ'] = b'\xd9\xee\xc3'      # fldz: at the surface
    emucheck.RET_OF.update(rets)
    try:
        for cur, what in ((b'BE3', 'a 3-character order (an EngAlloc\'d string)'), (None, 'no order'),
                          (b'BE34', 'a 4-character order')):
            ov = {obj(1): bytes(0x31) + b'\x01\x01' + bytes(0x31) + P(obj(5) if cur else 0), obj(2): bytes(0x400),
                  obj(3): b'CF98\0', obj(4): b'\xee' * 8}
            if cur:
                ov[obj(5)] = cur + b'\0'
            pair.data = [(None, en, b'\x01'), (None, '?g_pGuiDials@@3PAUCGuiDials@@A', P(obj(9)))]
            try:
                r = pair.run_new(f, regs(), [0] * 12, ov, enabled=True)
            finally:
                pair.data = []
            frees = [c['args'][:1] for c in calls_to(r, 'EngFree')]
            allocs = calls_to(r, 'EngAlloc')
            if cur is not None and len(cur) >= 4:
                ok = not allocs and not frees and written(r, obj(5), 4) == b'CF98'
                want = 'written in place, nothing allocated or freed'
            else:
                ok = (len(allocs) == 1 and wint(r, obj(1) + 0x64) == obj(4) and written(r, obj(4), 5) == b'CF98\0' and
                      frees == ([[obj(5)]] if cur else []))
                want = 'a new 5-byte "CF98" installed%s' % (', the old string freed (EngFree)' if cur else
                                                           ', nothing freed')
            out.append(('[Stiebler] ChangePatrolGrid, a granted request, %s: %s' % (what, want),
                        returned(r) and ok and written(r, obj(1) + 0x31, 2) == b'\0\0'))
    finally:
        emucheck.INTRINSICS.pop('?Depth@core@cp@@YAMXZ', None)
        emucheck.INTRINSICS.update(aside)
        emucheck.SILENT.update(silent)
        for n in rets:
            emucheck.RET_OF.pop(n, None)
    return out


CASES.append({'name': 'cp::hooks::RequestNewGrid', 'image': 'sh3exe', 'ova': None, 'sym': RNG_SYM, 'ret': 'void',
              'switches': [], 'entry': 'A4-CPK-01', 'on': _rng_on, 'module': MOD,
              'spec': 'a patrol order shorter than 4 characters is replaced by a new string and the old one freed '
                      '(A4-CPK-01); a longer one is overwritten in place'})
