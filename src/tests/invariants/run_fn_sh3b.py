r"""run_fn_sh3b.py: functions-list entries of sh3.exe (TEST_PLAN.md T3 / T4, round 2 slice "sh3b": the ids from
sh3!CPageNetSync::IsOutOfRangeA on) checked against the emulated ORIGINAL 1.4b sh3.exe.

Usage: python run_fn_sh3b.py [--exe SH3EXE] [--only NAME,...] [--cases N] [--seed S] [--vs2022]

 1. Builds OUR sh3.exe with the original toolchain (VC7.1, re/tools/build_exe.py --no-icon) into build\fn_sh3b,
    unless --exe names an existing build.
 2. EMU_SPECS (the differential, "equals 1.4b"): for each function, N input sets (registers, 12 stack arguments and
    the lazily generated memory of re/tools/emucheck.py, classes per argument as emucheck --args) are run through the
    original's copy of the function (sh3.exe.vanilla, the address from the reconstruction's reports) and through
    ours, every [Stability] / community-patch switch at 0 (Stability/t7emu.py's off check); compared: the return
    value, callee-saved registers, every byte written outside the stack, the memory read, the call trace with its
    arguments (emucheck.compare).  A function passes when no case differs and at least one returned on both sides.
    Callees are not run (emucheck stubs them), so each spec checks the function's own code; our own hooks
    (Modernization, the community patches' TUs: OWN_OBJECTS) run for real on our side, with their statics 0 they
    return the vanilla value.  Representation-only differences are put in the original's terms first
    (normalize(): a renamed callee, a string literal pooled elsewhere, a member block our layout moved).
 3. OWN_TESTS (status `test`): our additions with no 1.4b counterpart (hooks, fix helpers) run alone against their
    specification: off = the vanilla value / no effect, on = the documented result.
 4. INVARIANTS: properties of the pure helpers (an angle wrapped into its range, a random number inside its
    bounds, ...), evaluated on the emulated original AND on ours for every case (TEST_PLAN "Calibration": a
    violation by the original fails the run), each with a teeth check (a known-bad formula, computed here from the
    same inputs, must violate the property in at least half the cases).

--vs2022: the emulator compares the x87 code of the VC7.1 build with the original's; the VS2022 image (SSE2, other
inlining) is not comparable call by call, so this mode only says so and passes (VS2022 against VC7.1 is run_diff's
job).  run_all.py runs this runner as a "both" row (once).  Exit status 0 = every spec and invariant passed.
"""
import argparse
import math
import os
import random
import re
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'Stability'))
import t7emu  # noqa: E402  (thistree first)
import emucheck  # noqa: E402
import toolpaths  # noqa: E402
import dll_recipes  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
OUT = os.path.join(HERE, 'build', 'fn_sh3b')
VANILLA_EXE = os.path.join(toolpaths.VANILLA, 'sh3.exe.vanilla')


GUARD_US = 120000000
WALL_HITS = [0]          # runs stopped by the guard (not by --max-insns): such a case fails


def _guard_emu_start():
    """A wall-clock guard on each emulation (GUARD_US): a `rep stos` / `rep movs` with a generated count of ~1e9 is one
    instruction for emucheck's --max-insns, and maps and writes gigabytes; a loop over generated memory maps a page
    per step.  Outcomes are decided by deterministic limits only: instructions (--max-insns), memory accesses
    (emucheck.MAX_ACCESSES: a long `rep` string instruction) and pages of generated memory (MAX_PAGES).  The guard is
    a safety net (120 s, more for a spec with a larger budget), far above them.  A case it stops is run once more
    (a paused machine); stopped again, it counts as a failure ('guard fired')."""
    import unicorn
    orig = unicorn.Uc.emu_start
    if getattr(orig, '_fn_sh3b', False):
        return

    def emu_start(self, begin, until, timeout=0, count=0):
        t = time.time()
        try:
            return orig(self, begin, until, timeout or GUARD_US, count)
        finally:
            if not timeout and time.time() - t >= GUARD_US * 0.9e-6:
                WALL_HITS[0] += 1
    emu_start._fn_sh3b = True
    unicorn.Uc.emu_start = emu_start


_guard_emu_start()


def _decorated_import_pop():
    """Imports of the game DLLs (Kernel.dll, ...) are sized by emucheck from our builds of those DLLs (--dlls);
    this runner builds only sh3.exe, so a callee-pop import (thiscall / stdcall C++ name) is sized from its
    decorated name instead (its stack argument dwords)."""
    orig = emucheck.import_pop
    if getattr(orig, '_fn_sh3b', False):
        return

    def import_pop(key):
        pop = orig(key)
        if pop is None:
            name = key.partition('!')[2]
            conv = emucheck.name_info(name)[1]
            ad = emucheck.argdwords(name)
            if conv in ('thiscall', 'stdcall') and ad and ad[1]:
                pop = 4 * ad[0]
                emucheck._IMPORT_POP_CACHE[key] = pop
        return pop
    import_pop._fn_sh3b = True
    emucheck.import_pop = import_pop


_decorated_import_pop()

# id -> (our decorated name, emucheck --args classes, --ecx class, options).  The first element is what
# re/tools/test_coverage.py reads (it marks the entry `differential`, where = invariants/run_fn_sh3b.py).
# options: 'ova' (the original's address, from our FUNCTION annotation, where the reports name the function
# otherwise), 'cases' (default --cases), 'fpcw', 'regs' (fixed registers), 'overlays' (fixed bytes: a dict or
# f(case, rng) -> dict), 'follow' ([(original address, our symbol)] run for real on both sides), 'shift'
# ([(lo, hi, delta)]: our members lo..hi of `this` moved by delta, 'base' names another base: an argument index),
# 'ret' (the return kind, default from the decorated name), 'ftol'.
# CPageUboat from m_coatingOffers (+0xbe4) to the end (0xc50) is 8 bytes further on in ours (SH3B-35, PageUboat.h);
# InstallEquip: MatchTypeName(int *i) as code, *i = 1 (mov eax, [esp + 4]; mov [eax], 1; ret 4): a stub leaves *i
# as the stack's leftovers, an index far outside m_coatingOffers[3]
MATCH_TYPE_1 = '8B442404' 'C70001000000' 'C20400'
UBOAT = {'shift': [(0xbe4, 0xc50, 8)]}
# g_pGame (0x5449b0) at a generated object, an access to the zero page a fault (see 'null_fault')
GAME_SET = (0x5449b0, '?g_pGame@@3PAVCGame@@A', 0x3e5c0000)
NULL_SAFE = {'null_fault': True, 'sets': [GAME_SET]}
# g_subAmmoCfg[12] (0x566a70, 0xa5c bytes each) with a record for every boat version of type 1 (VII, records 0..3)
# type 0 (II, 4..5), type 2 (IX, 6..9) and type 3 (XXI, 10): the image's zeros match no boat, which since SH3A-20 (always on, FIX_STATUS.md) ends
# SwitchCampaign where 1.4b read past the table
AMMO_SETS = [(0x566a70, '?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', struct.pack('<ii', t, v), 0xa5c * r)
             for r, (t, v) in enumerate([(1, 0), (1, 1), (1, 2), (1, 3), (0, 0), (0, 1), (2, 0), (2, 1), (2, 2), (2, 3), (3, 0)])]
# SwitchCampaign: the list line "IXB" (MenuListBox::GetItem's stub return; strstr's stub finds every type in it, so
# the VII, II, IX and XXI arms all run: versions 1, 1, 0, 0) and the menu string "%d"
SWITCH_CAMPAIGN = dict(UBOAT, sets=AMMO_SETS,
                       ret_of={'?GetString@CMenuStrings@@UAEPADH@Z': 0x3e7f0000, '?GetItem@MenuListBox@@QAEPADH@Z': 0x3e7f0010},
                       overlays={0x3e7f0000: b'%d\0', 0x3e7f0010: b'IXB\0'})
# a menu string: "%d" at a fixed generated address (CMenuStrings::GetString's stub return)
MENU_STR = {'ret_of': {'?GetString@CMenuStrings@@UAEPADH@Z': 0x3e7f0000}, 'overlays': {0x3e7f0000: b'%d\0'}}

# the FFT buffers, unnamed in the original's reports (SeaFFT.cpp's address comments; 16-aligned in ours, so a
# translation from a neighbouring name would be off by 8)
SEA_STATICS = [(0x62f590, '?g_seaTmp0_g7@@3PAUSeaComplex@@A'), (0x62f790, '?g_seaTmp1_m2@@3PAUSeaComplex@@A'),
               (0x62f990, '?g_seaTwiddle_p0@@3PAUSeaComplex@@A'), (0x62fb90, '?g_seaBitRev_x5@@3PAIA'),
               (0x541cb0, '?g_seaFFT@@3P6AXHPAUSeaComplex@@@ZA'), (0x541cb4, '?g_seaFFTInv@@3P6AXHPAUSeaComplex@@@ZA'),
               (0x541cb8, '?g_seaFFT2D@@3P6AXHPAUSeaComplex@@P6AXH0@Z@ZA')]

# sCamera::ProjectToViewport(out, p) as code: out = (200, 150), returns true (mov eax, [esp + 4]; mov [eax], 200.0;
# mov [eax + 4], 150.0; mov eax, 1; ret 8): a stub leaves out as the stack's leftovers, which differ by frame layout
PROJECT_200_150 = '8B442404' 'C70000004843' 'C7400400001643' 'B801000000' 'C20800'

# A crew task whose unit's target is the player's (CGunCrewTask::SelectTargetInSights, CTargetTask::
# SelectAttackTarget: this->m_pOwner (+4) ->m_pHandler (+0x118) ->m_sub (+0x84) ->target (+0x2c) ==
# SH3Commands::s_pSH3Commands->target (+0x2c) ->m_player (+0x7f8)), so the code past that test runs; the rest is
# generated.
def _pk(v):
    return struct.pack('<I', v)


CREW_ON_PLAYER = {
    'regs': {'ecx': 0x3e500000},
    'sets': [(0x6307b8, '?s_pSH3Commands@SH3Commands@@2PAV1@A', 0x3e560000)],
    'overlays': {0x3e500004: _pk(0x3e510000), 0x3e510118: _pk(0x3e520000), 0x3e520084: _pk(0x3e530000),
                 0x3e53002c: _pk(0x3e540000), 0x3e56002c: _pk(0x3e570000), 0x3e5707f8: _pk(0x3e540000)},
}

# g_pGame -> m_sim (+0xd8) -> m_gameInfo (+0x83c) with m_nAces (+0x1da488) = 6 and every ace's m_aceNbVal
# (+0x1dcc8c) = 3, m_curPatrol (+0x1d9b00) = 5 (generated counts index the 40-entry tables out of range: 1.4b's
# SH3B-13 overrun, a stab fix; or loop for ever)
ACES_UA = {'sets': [GAME_SET], 'insns': 400000,
           'overlays': dict([(0x3e5c00d8, _pk(0x3e5d0000)), (0x3e5d083c, _pk(0x3e600000)), (0x3e600000 + 0x1da488, _pk(6)),
                            (0x3e600000 + 0x1d9b00, _pk(5))]
                            + [(0x3e600000 + 0x1dcc8c + 4 * k, _pk(3)) for k in range(41)])}

# the conning tower layout .cfg of CPageShell / CPageTorpedo::LoadLayout: the imported CIniFile constructor gives
# the object a fake vtable (0x3e7e0000, slot k at 0x3e7d0000 + 16 k, stubs) whose EntryExists (5) says yes,
# GetPrivateProfileStringPtr (8) gives "1,2,3,4" and GetPrivateProfileInt (10) 2 (Nb, GunIdx: a generated count
# loops for ever); g_pGame -> m_sim -> m_gameInfo with m_guns[1..6] = 2 (the gun slots are found)
INI_CTOR = 'C7010000' '7E3E' '89C8' 'C20800'          # mov [ecx], 0x3e7e0000; mov eax, ecx; ret 8
LAYOUT_CFG = {'sets': [GAME_SET], 'insns': 400000, 'intrinsics': {'imp:filemanager.dll!??0CIniFile@@QAE@PBD_N@Z': INI_CTOR},
              'overlays': {0x3e7f0000: b'1,2,3,4\0', 0x3e7e0000: b''.join(_pk(0x3e7d0000 + 16 * k) for k in range(21)),
                           0x3e5c00d8: _pk(0x3e5d0000), 0x3e5d083c: _pk(0x3e600000),
                           0x3e600000 + 0x1d9e6c: _pk(2) * 6},
              'ret_of': {'indirect:0x3e7d0050': 1, 'indirect:0x3e7d0080': 0x3e7f0000, 'indirect:0x3e7d00a0': 2}}

# CSubTargeting::Update: this->m_pSelection (+4) ->m_pView (+4) whose vtable slot 17 (Get44980, a fake stub) gives a
# list of two floating objects (next +4: the second's 0; their controllers generated): a generated list never ends
SUB_TARGETING = {'regs': {'ecx': 0x3e500000}, 'ret_of': {'indirect:0x3e7d0110': 0x3e540000},
                 'overlays': {0x3e500004: _pk(0x3e510000), 0x3e510004: _pk(0x3e520000), 0x3e520000: _pk(0x3e530000),
                              0x3e530044: _pk(0x3e7d0110), 0x3e540004: _pk(0x3e540100), 0x3e540104: _pk(0)}}

# SetCampaignDate: g_pGame -> m_sim -> m_gameInfo whose compartment tables (m_comps[4][15], +0x1cca84, 0x370 each)
# have 3 slots each, compartment c of type c (generated counts loop for ever)
CAMPAIGN_COMPS = {'sets': [GAME_SET], 'insns': 400000,
                  'overlays': dict([(0x3e5c00d8, _pk(0x3e5d0000)), (0x3e5d083c, _pk(0x3e600000))] +
                                   [(0x3e600000 + 0x1cca84 + 0x370 * (m * 15 + c), _pk(c)) for m in range(4) for c in range(15)] +
                                   [(0x3e600000 + 0x1cca84 + 0x370 * (m * 15 + c) + 0x330, _pk(3)) for m in range(4) for c in range(15)])}

# Bounded generated inputs (a loop over a generated count or list never ends: the case ran to the instruction
# limit on both sides).  _per_case: a spec's overlays as f(case, rng), the union of fixed dicts and functions
# f(case) -> dict; _list: a linked list per case of counts[case % len] nodes at base + stride i, `head' pointing at
# the first (0 for none), node i's +nxt at the next (the last 0), their other members generated; _k: per case
# values[case % len] at addr.
def _per_case(*parts):
    def ov(c, rng):
        out = {}
        for p in parts:
            out.update(p(c) if callable(p) else p)
        return out
    return ov


def _list(head, counts, base, stride=0x100, nxt=4):
    def f(c):
        n = counts[c % len(counts)]
        out = {head: _pk(base if n else 0)}
        for i in range(n):
            out[base + stride * i + nxt] = _pk(base + stride * (i + 1) if i + 1 < n else 0)
        return out
    return f


def _k(addr, values, pack=None):
    return lambda c: {addr: (pack or (lambda v: _pk(v & 0xffffffff)))(values[c % len(values)])}


def _ret_from(addr, pop):
    """an intrinsic returning the dword at addr (a per-case overlay): mov eax, [addr]; ret pop."""
    return 'A1' + _pk(addr).hex() + 'C2' + struct.pack('<H', pop).hex()


# GetDateTimeFromSystemTime(st, &date, &time) as code: *date = 19410615, *time = 1230 (cdecl)
DATE_TIME_OUT = '8B442408C700B72E2801' '8B44240CC700CE040000' 'C3'
# Random32() as code: an LCG whose state is the dword at 0x3e7f0000 (a per-case overlay)
RANDOM32_LCG = 'A100007F3E' '69C0FD430300' '05C39E2600' 'A300007F3E' 'C3'
INI_INT = 'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z'


def _mission_units(c):
    n = [129, 0, 1, 2071, 75, 12, 300, 3][c % 8]
    out = {0x3e5027b0: _pk(0x3e540000), 0x3e5027b4: _pk(n), 0x3e540000: b''.join(_pk(0x3e600000 + 0x100 * i) for i in range(n))}
    for i in range(n):
        out[0x3e60004c + 0x100 * i] = _pk(0x197 if i % 3 == 0 else 0x196)
        out[0x3e60005c + 0x100 * i] = _pk(1 + (i // 3) % 2)
    # the groups (+0x27a4 count, +0x27a0 array; each +0x2c units, +0x28 array): 10 (Campaign_SCR.mis [Group n])
    # of up to 32 units (Campaign_RND.mis's largest random group), 0, 1 and 33 about them
    g = [3, 0, 1, 10, 2, 1, 4, 2][c % 8]
    sizes = [[2, 32, 0], [], [33], [1, 2, 3, 4, 5, 6, 7, 8, 9, 10], [0, 1], [32], [5, 5, 5, 5], [3, 33]][c % 8]
    out[0x3e5027a0] = _pk(0x3e548000)
    out[0x3e5027a4] = _pk(g)
    out[0x3e548000] = b''.join(_pk(0x3e550000 + 0x100 * j) for j in range(g))
    for j in range(g):
        out[0x3e550028 + 0x100 * j] = struct.pack('<II', 0x3e560000 + 0x100 * j, sizes[j])
        out[0x3e560000 + 0x100 * j] = b''.join(_pk(0x3e600000 + 0x100 * ((7 * j + k) % max(n, 1)) if n else 0x3e580000)
                                               for k in range(sizes[j]))
    return out


EMU_SPECS = {
    'sh3!CPageNetSync::IsOutOfRangeA': ('?IsOutOfRangeA@CPageNetSync@@QAE_NXZ', '', '', {}),
    'sh3!CPageNetSync::IsOutOfRangeB': ('?IsOutOfRangeB@CPageNetSync@@QAE_NXZ', '', '', {}),
    'sh3!CPagePatrolHist::Message': ('?Message@CPagePatrolHist@@UAEHHII@Z', '', '', {}),
    'sh3!CPagePersFiles::Message': ('?Message@CPagePersFiles@@UAEHHII@Z', '', '', {}),
    'sh3!CPageRadioMessages::Message': ('?Message@CPageRadioMessages@@UAEHHII@Z', '', '', {}),
    'sh3!CPageRecognitionManual::DrawScale': ('?DrawScale@CPageRecognitionManual@@QAEXPAUsCamera@@MMMMHH@Z', 'p,f:0:800,f:0:600,f:50:400,f:10:40,i:2:10,i:1:100', '', {}),
    # the compartments item (this +0x13c) with 0 .. 20 children (+0x50, next +4: the loops 0x4796d3 and 0x479750),
    # about the 14 compartments it names (Name1 .. Name14, 0x4797ff); a generated list never ended
    'sh3!CPageRecognitionManual::LayoutCompartments': ('?LayoutCompartments@CPageRecognitionManual@@QAEXPAVCIniFile@@@Z', '', '', {
        'regs': {'ecx': 0x3e500000},
        'overlays': _per_case({0x3e50013c: _pk(0x3e510000)}, _list(0x3e510050, [3, 0, 1, 14, 15, 5, 20, 14], 0x3e520000))}),
    'sh3!CPageRecognitionManual::Message': ('?Message@CPageRecognitionManual@@UAEHHII@Z', '', '', {}),
    'sh3!CPageRecognitionManual::ShowClass': ('?ShowClass@CPageRecognitionManual@@QAE_NPAVCPlatform@@@Z', '', '', {'ova': 0x00479eb0}),
    'sh3!CPageReplay::Message': ('?Message@CPageReplay@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSelMission::Message': ('?Message@CPageSelMission@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSelMission::ResetAlpha': ('?ResetAlpha@CPageSelMission@@UAEXXZ', '', '', dict(NULL_SAFE, cases=24)),
    'sh3!CPageSetPlayerName::Message': ('?Message@CPageSetPlayerName@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSetPlayerName::ResetAlpha': ('?ResetAlpha@CPageSetPlayerName@@UAEXXZ', '', '', dict(NULL_SAFE, cases=24)),
    'sh3!CPageSettings::Message': ('?Message@CPageSettings@@UAEHHII@Z', '', '', {}),
    # the languages of data/cfg/Localization.cfg ([NbLang] Nb, 0x453aaf: the loop 0x453ac0 runs that often): 2 in
    # the shipped file, 0, 1, 3 at the edges; a generated count never ended
    'sh3!CPageSettings::ResetAlpha': ('?ResetAlpha@CPageSettings@@UAEXXZ', '', '', dict(NULL_SAFE, cases=24, intrinsics={INI_INT: _ret_from(0x3e7f0000, 0xc)},
                                                                                     overlays=_per_case(_k(0x3e7f0000, [2, 2, 0, 1, 2, 3])))),
    'sh3!CPageSettingsMenu::Message': ('?Message@CPageSettingsMenu@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSettingsMenu::ResetAlpha': ('?ResetAlpha@CPageSettingsMenu@@UAEXXZ', '', '', {}),
    'sh3!CPageShell::Action': ('?Action@CPageShell@@UAEXM@Z', '', '', {}),
    'sh3!CPageShell::LoadLayout': ('?LoadLayout@CPageShell@@QAEXXZ', '', '', LAYOUT_CFG),
    'sh3!CPageShell::ShowInfo': ('?ShowInfo@CPageShell@@QAEXPAVMenuStatBmpArray@@H_NHHH@Z', '', '', {}),
    'sh3!CPageSingleMission::Message': ('?Message@CPageSingleMission@@UAEHHII@Z', '', '', {}),
    'sh3!CPageTorpedo::FormatReloadTime': ('?FormatReloadTime@CPageTorpedo@@QAEXMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HitReserve': ('?HitReserve@CPageTorpedo@@QAE_NMM@Z', '', '', {}),
    # the aft torpedo pictures (+0x350, 4 of them: the next member at +0x360), from 0 to the aft positions (the
    # only caller 0x40eb4d passes 0 and +0x1dc): 0 .. 4, 5 just past; generated bounds ran ~1e9 slots
    'sh3!CPageTorpedo::HitReserveAt': ('?HitReserveAt@CPageTorpedo@@QAEHMMHH@Z', '', '', {'arg_values': {2: [0], 3: [2, 0, 1, 4, 2, 5, 3, 1]}}),
    'sh3!CPageTorpedo::HitSlot': ('?HitSlot@CPageTorpedo@@QAEHMMHH_N@Z', '', '', {}),
    # the fore torpedo pictures (+0x2f4, 23 of them up to +0x350), the tubes from 17 to 17 + the fore tubes (the
    # only caller 0x40f8ce): 17 .. 23, 24 just past; generated bounds ran ~1e9 slots
    'sh3!CPageTorpedo::HitSlotAt': ('?HitSlotAt@CPageTorpedo@@QAEHMMHH@Z', '', '', {'arg_values': {2: [17], 3: [21, 17, 23, 18, 22, 19, 24, 20]}}),
    'sh3!CPageTorpedo::HitTube': ('?HitTube@CPageTorpedo@@QAE_NMM@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitReserve': ('?HomeHitReserve@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitSlot': ('?HomeHitSlot@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitTube': ('?HomeHitTube@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitTubeAft': ('?HomeHitTubeAft@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::LoadLayout': ('?LoadLayout@CPageTorpedo@@QAEXXZ', '', '', LAYOUT_CFG),
    'sh3!CPageTorpedo::Message': ('?Message@CPageTorpedo@@UAEHHII@Z', '', '', {}),
    'sh3!CPageTorpedo::ReturnSlot': ('?ReturnSlot@CPageTorpedo@@QAEXXZ', '', '', {}),
    'sh3!CPageTorpedo::ShowDragAt': ('?ShowDragAt@CPageTorpedo@@QAEXHPAVMenuItem@@@Z', '', '', {}),
    'sh3!CPageTorpedo::ShowInfo': ('?ShowInfo@CPageTorpedo@@QAEXPAVMenuItem@@PAVMenuStatBmpArray@@H@Z', '', '', {}),
    'sh3!CPageTorpedo::UpdateSlot': ('?UpdateSlot@CPageTorpedo@@QAEXHHHH_NMMHHPAVMenuStatBmpArray@@00PAVamun_Torpedo@@@Z', '', '', {'ova': 0x0040dc00}),
    'sh3!CPageTransfer::Message': ('?Message@CPageTransfer@@UAEHHII@Z', '', '', {}),
    'sh3!CPageUZO::Action': ('?Action@CPageUZO@@UAEXM@Z', '', '', {}),
    'sh3!CPageUZO::SaveScrollOrigin': ('?SaveScrollOrigin@CPageUZO@@UAEXXZ', '', '', {}),
    'sh3!CPageUboat::BuyBoat': ('?BuyBoat@CPageUboat@@QAEXXZ', '', '', UBOAT),
    'sh3!CPageUboat::BuyEquip': ('?BuyEquip@CPageUboat@@QAEXXZ', '', '', UBOAT),
    'sh3!CPageUboat::DrawSlots': ('?DrawSlots@CPageUboat@@QAEXPAX@Z', '', '', {}),
    'sh3!CPageUboat::FillTorpedoStock': ('?FillTorpedoStock@CPageUboat@@QAEXXZ', '', '', dict(UBOAT, regs={'ecx': 0x3e500000}, overlays={0x3e50064c: b'\0\0\0\0', 0x3e7f0000: b'%d\0'}, ret_of=MENU_STR['ret_of'], new_data=[(1, 12)])),
    'sh3!CPageUboat::InstallEquip': ('?InstallEquip@CPageUboat@@QAEXXZ', '', '', dict(UBOAT, intrinsics={'?MatchTypeName@CPageUboat@@QAEXPAH@Z': MATCH_TYPE_1})),
    'sh3!CPageUboat::InstallGun': ('?InstallGun@CPageUboat@@QAEXXZ', '', '', {}),
    # the page's loadout list (+0x648 count, +0x64c the first node, next +4; walked by Get 0x471420 for each entry
    # in the loop 0x45b560): 0 .. 14 entries, one per torpedo type (types -1 .. 13: GA-07's clamp of the slot
    # types), 15 past; a generated count never ended.  The list box (+0x62c) selects an entry (+0x110: -1 none),
    # the torpedo page (+0x634) a slot (+0x704: 1) of group 0 .. 2 (+0x708: external, fore, aft; 0x45b31d)
    'sh3!CPageUboat::LoadTorpedo': ('?LoadTorpedo@CPageUboat@@QAEXXZ', '', '', {
        'regs': {'ecx': 0x3e500000},
        'overlays': _per_case({0x3e50062c: _pk(0x3e530000), 0x3e500634: _pk(0x3e540000), 0x3e540704: _pk(1)},
                              _k(0x3e530110, [1, -1, 0, 13, 4, 14, 1, 7]), _k(0x3e540708, [0, 1, 2, 1, 2, 0, 1, 2]),
                              _k(0x3e500648, [3, 0, 1, 14, 5, 15, 2, 8]), _list(0x3e50064c, [3, 0, 1, 14, 5, 15, 2, 8], 0x3e520000))}),
    'sh3!CPageUboat::Message': ('?Message@CPageUboat@@UAEHHII@Z', '', '', {}),
    # the class roster FindClassRosterByName gives (a stub: given as 0x3e580000) with its boats (+0x2c / +0x30, the
    # loop 0x45c8a6): the shipped data/Roster/German/Submarine/*.cfg have 7 (IIA) .. 570 (VIIC) [Unit n]; 0, 1, 571
    # at the edges; a generated count never ended
    'sh3!CPageUboat::PickBoatName': ('?PickBoatName@CPageUboat@@QAEXXZ', '', '', {
        'ret_of': {'imp:simdata.dll!?FindClassRosterByName@CCountry@@QAEPAVCClassRoster@@PAD@Z': 0x3e580000},
        'overlays': _per_case(_k(0x3e580030, [7, 0, 1, 570, 119, 571, 25, 88]))}),
    'sh3!CPageUboat::ShowBoatType': ('?ShowBoatType@CPageUboat@@QAEXHHH@Z', '', '', dict(UBOAT, **MENU_STR)),
    'sh3!CPageUboat::ShowGun': ('?ShowGun@CPageUboat@@QAEXH@Z', '', '', UBOAT),
    'sh3!CPageUboat::ShowTorpedo': ('?ShowTorpedo@CPageUboat@@QAEXH@Z', '', '', UBOAT),
    'sh3!CPageUboat::SwitchCampaign': ('?SwitchCampaign@CPageUboat@@QAEXH@Z', '', '', SWITCH_CAMPAIGN),
    'sh3!CPageUboatAces::FillList': ('?FillList@CPageUboatAces@@QAEXXZ', '', '', dict(ACES_UA, follow=[(0x465060, '?TakeBest@CPageUboatAces@@QAEXPAM0PAH@Z')])),
    'sh3!CPageUboatAces::Message': ('?Message@CPageUboatAces@@UAEHHII@Z', '', '', {}),
    'sh3!CPageUboatUpgr::Message': ('?Message@CPageUboatUpgr@@UAEHHII@Z', '', '', {}),
    'sh3!CPageVideosettings::Message': ('?Message@CPageVideosettings@@UAEHHII@Z', '', '', {}),
    'sh3!CPageVideosettings::ResetAlpha': ('?ResetAlpha@CPageVideosettings@@UAEXXZ', '', '', dict(NULL_SAFE, cases=24)),
    'sh3!CPeriscopeKeys::Action': ('?Action@CPeriscopeKeys@@QAEXM@Z', '', '', {}),
    'sh3!CPeriscopeKeys::Draw': ('?Draw@CPeriscopeKeys@@QAEXPAX@Z', '', '', {}),
    'sh3!CPeriscopeKeys::IsActive': ('?IsActive@CPeriscopeKeys@@QAE_NXZ', '', '', {}),
    'sh3!CPeriscopeKeys::SaveScrollOrigin': ('?SaveScrollOrigin@CPeriscopeKeys@@QAEXXZ', '', '', {}),
    'sh3!CPeriscopePage::DrawBack': ('?DrawBack@CPeriscopePage@@UAEXPAX@Z', '', '', {}),
    'sh3!CPeriscopePage::OnButton': ('?OnButton@CPeriscopePage@@QAEXI@Z', '', '', {}),
    'sh3!CPeriscopeView::CanRaise': ('?CanRaise@CPeriscopeView@@QAE_NXZ', '', '', {}),
    'sh3!CPeriscopeView::CanZoomOut': ('?CanZoomOut@CPeriscopeView@@QAE_NXZ', '', '', {}),
    'sh3!CPeriscopeView::DrawCompass': ('?DrawCompass@CPeriscopeView@@QAEXPAXMPAUQuat@@@Z', '', '', {}),
    'sh3!CPeriscopeView::DrawScale': ('?DrawScale@CPeriscopeView@@QAEXPAXPAUQuat@@@Z', '', '', {'cp': [1.0, 1.0, 1.0, 1.0, 1.0, 2.0, 1.0]}),
    'sh3!CPeriscopeView::DrawTargetMarker': ('?DrawTargetMarker@CPeriscopeView@@QAEXPAX@Z', '', '', {}),
    'sh3!CPeriscopeView::UpdateDisplay': ('?UpdateDisplay@CPeriscopeView@@QAEXM_N@Z', '', '', {}),
    'sh3!CPeriscopeView::UpdateTicks': ('?UpdateTicks@CPeriscopeView@@QAEXPAXM@Z', '', '', {}),
    'sh3!CPeriscopeView::UpdateViewport': ('?UpdateViewport@CPeriscopeView@@QAEXPAX@Z', '', '', {}),
    'sh3!CRadarStation::DetectContact': ('?DetectContact@CRadarStation@@QAE_NPAVCSensorData@@PAUsController@@PAUsUnitContact@@PAVCUnit@@PAM4@Z', '', '', {'ova': 0x004c07a0}),
    # the scheduled messages (+0x1c / +0x20, the loop 0x4c8e43 .. 0x4c8f93): the shipped campaign's messages_en.txt
    # has 59; 0, 1, 60 at the edges; a generated count never ended
    'sh3!CRadioMessageList::Update': ('?Update@CRadioMessageList@@QAEXHHJJ@Z', '', '', {
        'regs': {'ecx': 0x3e500000}, 'overlays': _per_case(_k(0x3e500020, [5, 0, 1, 59, 60, 10, 30, 2]))}),
    # g_pGame -> m_sim (+0xd8) whose string function (+0x948, a cdecl pointer: each call cleaned up by the caller's
    # later add esp, which the call-site rule took for the callee's pop, so the stack went astray in 2 cases) is a
    # fixed stub popping nothing, giving the text "Contact"; GetDateTimeFromSystemTime fills its out parameters
    # (date 19410615, time 1230: a stub leaves them as the stack's leftovers, which differ by frame)
    'sh3!CRadioReports::AddContact': ('?AddContact@CRadioReports@@QAEXPAUsUnitContact@@@Z', '', '', {
        'sets': [GAME_SET], 'pops': {0x3e7d0200: 0}, 'ret_of': {'indirect:0x3e7d0200': 0x3e7f0000},
        'intrinsics': {'imp:simdata.dll!?GetDateTimeFromSystemTime@@YAXPAU_SYSTEMTIME@@PAJ1@Z': DATE_TIME_OUT},
        'overlays': {0x3e5c00d8: _pk(0x3e5d0000), 0x3e5d0948: _pk(0x3e7d0200), 0x3e7f0000: b'Contact\0'}}),
    'sh3!CRadioReports::FormatContactReport': ('?FormatContactReport@CRadioReports@@QAEPADPAD0PAH11_N2@Z', '', '', {'new_reads': ['?g_pOwnContact@@3PAUsUnitContact@@A', '?g_pSubWeapon@@3PAUCSubTargeting@@A']}),
    'sh3!CSceneLoader::Answer': ('?Answer@CSceneLoader@@UAEHHHH@Z', '', '', {}),
    # the foam grid is a fixed 64 x 64 (0x5052c9 / 0x505315, 0x30c a row): a full update runs ~440 k instructions,
    # past the default limit (3 of 8 cases timed out): the limit 600 k
    'sh3!CSeaFoam::Update': ('?Update@CSeaFoam@@QAEXPAUsGeometry@@M_NM@Z', '', '', {'ova': 0x00505240, 'insns': 600000}),
    'sh3!CSeaWaves::Gauss': ('?Gauss@CSeaWaves@@QAEMXZ', '', '', {}),
    'sh3!CSeaWaves::Init': ('?Init@CSeaWaves@@UAEXXZ', '', '', {'insns': 3000000, 'cases': 3, 'statics': SEA_STATICS}),
    'sh3!CSeaWaves::Update': ('?Update@CSeaWaves@@QAEXM@Z', 'f:0:1', '', {'insns': 3000000, 'cases': 3, 'statics': SEA_STATICS, 'regs': {'ecx': 0x3e500000}, 'overlays': {0x3e500004: struct.pack('<ff', 3.0, 20.0), 0x3e500098: struct.pack('<f', 1.0)}}),
    # the units the scene's object (+0x254) gives (its virtual +0x50, a fake slot returning the first of a list,
    # next +4, walked by the loop 0x519880 .. 0x5199f9): 0 .. 300, about a mission's units (UpdateAirStrikes'
    # lists start at 256, 0x4bf57c); a generated list never ended
    'sh3!CSensorsCtl::UpdateOmniscient': ('?UpdateOmniscient@CSensorsCtl@@QAEXXZ', '', '', {
        'seed': 2, 'regs': {'ecx': 0x3e500000},
        'intrinsics': {'indirect:0x3e7d0140': _ret_from(0x3e7f0000, 0)},
        'overlays': _per_case({0x3e500254: _pk(0x3e510000), 0x3e510000: _pk(0x3e7e0000), 0x3e7e0050: _pk(0x3e7d0140)},
                              _list(0x3e7f0000, [5, 0, 1, 60, 150, 300, 20, 2], 0x3e540000))}),
    'sh3!CSonarStation::FindSensors': ('?FindSensors@CSonarStation@@QAEXXZ', '', '', {'ova': 0x4bc090, 'follow': [(0x4bbd90, None)]}),
    'sh3!CSonarStation::SetActive': ('?SetActive@CSonarStation@@QAEX_N@Z', '', '', {'ova': 0x004bbd90}),
    'sh3!CSpeedTask::Execute': ('?Execute@CSpeedTask@@QAEXM_N@Z', '', '', {}),
    'sh3!CSubTargeting::IsAreaVisible': ('?IsAreaVisible@CSubTargeting@@QAE_NPAUsUnitContact@@M@Z', '', '', {'seed': 2}),
    'sh3!CSubTargeting::Update': ('?Update@CSubTargeting@@QAEXM@Z', 'f:0:1', '', dict(SUB_TARGETING, follow=[(None, '?UpdateTDC@CSubTargeting@@QAEX_N@Z')])),
    'sh3!CSunHalo::Render': ('?Render@CSunHalo@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CSunHalo::Update': ('?Update@CSunHalo@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CTDC::CTDC': ('??0CTDC@@QAE@PAVwpn_SubTorpedoSys@@@Z', '', '', {'ova': 0x004b77d0}),
    'sh3!CTDC::Observe': ('?Observe@CTDC@@QAEXPAUsUnitContact@@0_N1@Z', '', '', {'ova': 0x004b7600}),
    'sh3!CTDC::SelectTubeKey': ('?SelectTubeKey@CTDC@@QAEXH@Z', '', '', {}),
    'sh3!CTDC::Solve': ('?Solve@CTDC@@QAE_N_N@Z', '', '', {}),
    'sh3!CTerrain::IsFlat': ('?IsFlat@CTerrain@@QAE_NHHHM@Z', '', '', {}),
    'sh3!CTerrain::Update': ('?Update@CTerrain@@QAEXM@Z', 'f:0:7200', '', {'regs': {'ecx': 0x3e500000}, 'overlays': {0x3e500004: _pk(49), 0x3e500068: _pk(8640) + _pk(4320)}, 'insns': 1000000}),
    # the maps of Data/Terrain/TerMaps.cfg (Map1 4320 x 2160 at 10000 m a pixel, Map2 21600 x 10800 at 2000: +4,
    # +8, +0x1c) read into the only buffer, 1024 x 1024 (CTerrainMaps 0x509002), at their zoom levels (40000 ..
    # 500); the region (left, top, right, bottom: 1 / 120000 degree, 0x5060d4 / 0x50611a) at most 64 pixels
    # across, at the map's west and north edges, and empty.  A real view (CTerrainMaps::Update 0x506700: the view
    # size SetViewSize 0x4aff4f gives, hundreds of pixels square, up to the buffer's 1 MB) passes the emulator's
    # 256 KB write limit: that class is left out (the status row says so).  Generated sizes ran ~1e9 samples
    'sh3!CTerrainMap::ReadRaw': ('?ReadRaw@CTerrainMap@@QAE_NPADHHHHHHHPAH1@Z', '', '', {
        'regs': {'ecx': 0x3e500000}, 'insns': 400000,
        'arg_values': {1: [1024], 2: [1024],
                       3: [-320000, -320000, -64000, -21700000, 100000, -20000, -320000, -320000],
                       4: [320000, 320000, 64000, 320000, 320000, 20000, 10900000, 320000],
                       5: [320000, 320000, 64000, -21300000, 100000, 20000, 320000, 320000],
                       6: [-320000, -320000, -64000, -320000, -320000, -20000, 10500000, -320000],
                       7: [40000, 10000, 4000, 40000, 40000, 500, 20000, 20000]},
        'overlays': _per_case(_k(0x3e500004, [4320, 4320, 21600, 4320, 4320, 21600, 4320, 4320]),
                              _k(0x3e500008, [2160, 2160, 10800, 2160, 2160, 10800, 2160, 2160]),
                              _k(0x3e50001c, [10000, 10000, 2000, 10000, 10000, 2000, 10000, 10000]))}),
    'sh3!CTerrainPal::Update': ('?Update@CTerrainPal@@QAEXMMMMMM@Z', '', '', {}),
    'sh3!CTerrainSector::AddForestObjects': ('?AddForestObjects@CTerrainSector@@QAEXXZ', '', '', {}),
    'sh3!CTerrainSector::CTerrainSector': ('??0CTerrainSector@@QAE@PAVCTerrain@@@Z', '', '', {'insns': 1500000, 'cases': 3}),
    'sh3!CTerrainSector::PlaceLocations': ('?PlaceLocations@CTerrainSector@@QAEXXZ', '', '', {}),
    'sh3!CTerrainSector::Render': ('?Render@CTerrainSector@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', '', '', {}),
    # the grid size: the only caller (0x50a95c / 0x50a965) passes 25 (26 x 26 vertices); 0, 1, 3 (the short
    # path below 4 a row), 24 and 26 at the edges; a generated size ran ~1e18 vertices
    'sh3!CTerrainSector::UpdateHeights': ('?UpdateHeights@CTerrainSector@@QAEXH@Z', '', '', {'arg_values': {0: [25, 0, 3, 25, 24, 26, 1, 25]}}),
    # the grid size: the only caller (0x50a95c / 0x50a965) passes 25 (26 x 26 vertices); 0, 1, 3 (the short
    # path below 4 a row), 24 and 26 at the edges; a generated size ran ~1e18 vertices
    # (26 x 26 normals run ~120 k instructions: the limit 300 k)
    'sh3!CTerrainSector::UpdateNormals': ('?UpdateNormals@CTerrainSector@@QAEXH@Z', '', '', {'arg_values': {0: [25, 0, 3, 25, 24, 26, 1, 25]}, 'insns': 300000}),
    # tiles of 601 x 601 samples (+0x10 / +0x14: the constructor's 0x259, 0x50743c) at 85 N (a band 3 .. 50 deep
    # in each column, 0x5075de) and south of it (nothing done): the tile's latitude (+0x10) 85, 84, 0, -90.  North
    # of 85 the whole tile is rewritten (601 x 601 bytes, ~9 M instructions: past the emulator's 256 KB write
    # limit), so that class is left out (the status row says so).  Generated sizes and latitudes ran ~1e9 samples.
    # A band runs up to ~500 k instructions: the limit 800 k
    'sh3!CTerrainTiles::AddPolarIce': ('?AddPolarIce@CTerrainTiles@@QAEXPAUCTerrainTile@@@Z', '', '', {
        'regs': {'ecx': 0x3e500000}, 'insns': 800000,
        'arg_values': {0: [0x3e510000]},
        'overlays': _per_case({0x3e500010: _pk(601) + _pk(601)}, _k(0x3e510010, [85, 84, 0, 85, -90, 85, 84, 85]))}),
    'sh3!CTerrainTiles::GetHeight': ('?GetHeight@CTerrainTiles@@UAEMNN@Z', '', '', {}),
    'sh3!CTerrainTypes::GetType': ('?GetType@CTerrainTypes@@QAEEHH@Z', '', '', {}),
    'sh3!CTextCursor::ParseTag': ('?ParseTag@CTextCursor@@QAEHXZ', '', '', {}),
    'sh3!CThickLine::Continue': ('?Continue@CThickLine@@QAEPAPAUsPoint@@MMM@Z', '', '', {}),
    # the angle step: the only callers (DrawArc 0x4a7c84, DrawCircle 0x4a8049) pass 0.0872665 (5 degrees); 10
    # and 2.5 degrees about it, the arc's ends -pi .. pi (atan2's, 0x4a7c99) and one reversed.  A step of 0 loops
    # for ever in 1.4b (not a caller's), left out; generated steps (~1e-20) never ended
    'sh3!CThickLine::DrawArc': ('?DrawArc@CThickLine@@QAEXPAUsCamera@@MMMMMM@Z', '', '', {'arg_values': {
        4: ['f:-1.5', 'f:0', 'f:-3.14159', 'f:2', 'f:0.5', 'f:-0.3', 'f:-3.14159', 'f:1'],
        5: ['f:1.5', 'f:3.14159', 'f:3.14159', 'f:-2', 'f:0.5', 'f:0.4', 'f:0', 'f:2.5'],
        6: ['f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.174533', 'f:0.0436332', 'f:0.0872665']}}),
    'sh3!CThickLine::DrawCircle': ('?DrawCircle@CThickLine@@QAEXPAUsCamera@@MMMM@Z', '', '', {'arg_values': {
        4: ['f:0.0872665', 'f:0.0872665', 'f:0.174533', 'f:0.0436332', 'f:0.0872665', 'f:1', 'f:0.0872665', 'f:3']}}),
    'sh3!CThickLine::Init': ('?Init@CThickLine@@QAEXMMMMMM@Z', '', '', {}),
    'sh3!CThickLine::Segment': ('?Segment@CThickLine@@QAEPAPAUsPoint@@MMMMMM@Z', '', '', {}),
    'sh3!CTimer::CTimer': ('??0CTimer@@QAE@XZ', '', '', {}),
    'sh3!CTimer::GetSeconds': ('?GetSeconds@CTimer@@UAEMH@Z', '', '', {}),
    'sh3!CUboatStateAction::Execute': ('?Execute@CUboatStateAction@@UAE_NPAXPAD@Z', '', '', {}),
    'sh3!CUboatStateAction::IsBaseFar': ('?IsBaseFar@CUboatStateAction@@QAE_NN@Z', '', '', {}),
    'sh3!CUnitPicker::DrawName': ('?DrawName@CUnitPicker@@QAEXPAXMMMM@Z', '', '', {}),
    'sh3!CUnitPicker::Update': ('?Update@CUnitPicker@@QAEXM@Z', '', '', {}),
    # the sea (+0xb4) with CSeaWaves::SetDefaults' values (0x504720: tile factors 4 / 4, bump tiling 27 / 33,
    # scroll speed 5, wind 10 m/s along (0.7, 0, 0.7); wind 0 and 20 in two) and the bump offsets (+0x344 / +0x348)
    # inside the -1 .. 1 the wrap loops 0x501f88 .. 0x501fd3 keep them in, at and just past the edges; frame times
    # 0 .. 1 s.  A generated offset (1e9) never wraps: x + 1 == x past 2^24, so 1.4b loops for ever, left out
    'sh3!CWaterObject::Action': ('?Action@CWaterObject@@UAEXM@Z', '', '', {
        'regs': {'ecx': 0x3e500000},
        'arg_values': {0: ['f:0.033', 'f:0.016', 'f:0.1', 'f:1', 'f:0.033', 'f:0', 'f:0.5', 'f:0.033']},
        'overlays': _per_case({0x3e5000c4: struct.pack('<ff', 4.0, 0.0) + struct.pack('<f', 4.0),
                               0x3e5000d4: struct.pack('<ff', 27.0, 33.0), 0x3e500120: struct.pack('<f', 5.0),
                               0x3e500140: struct.pack('<fff', 0.7, 0.0, 0.7)},
                              _k(0x3e500128, [10.0, 10.0, 0.0, 20.0, 10.0, 10.0, 10.0, 10.0], pack=lambda v: struct.pack('<f', v)),
                              _k(0x3e500344, [(0.2, -0.3), (1.0, -1.0), (-0.99, 0.99), (0.0, 0.0), (1.5, -1.5),
                                              (0.5, 0.5), (-1.0, 1.0), (0.9, -0.9)], pack=lambda v: struct.pack('<ff', *v)))}),
    'sh3!CWaterObject::CWaterObject': ('??0CWaterObject@@QAE@PAUsObject@@PAPAUsRuntimeInstance@@@Z', '', '', {'insns': 1500000, 'cases': 3}),
    'sh3!CWaterObject::ComputeHorizon': ('?ComputeHorizon@CWaterObject@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CWaterObject::GetHeight': ('?GetHeight@CWaterObject@@UAEMMM@Z', '', '', {}),
    # the tiles drawn each way around the camera (+0x334, the loops 0x5035c0 / 0x5035e0 over -n .. n): Reset's 4
    # (0x50183e), 0 .. 8 about it; a generated count never ended
    'sh3!CWaterObject::Render': ('?Render@CWaterObject@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', '', '', {
        'regs': {'ecx': 0x3e500000}, 'overlays': _per_case(_k(0x3e500334, [4, 0, 1, 4, 8, 2, 6, 4]))}),
    # the clipped horizon polygon's points (+0x4ec, the loop 0x503283): 0 .. 32, the size of its array (+0x36c, 32
    # x 12 bytes up to the count), 33 just past; a generated count never ended
    'sh3!CWaterObject::RenderHorizon': ('?RenderHorizon@CWaterObject@@QAEXPAUsCamera@@@Z', '', '', {
        'regs': {'ecx': 0x3e500000}, 'overlays': _per_case(_k(0x3e5004ec, [5, 0, 1, 32, 33, 4, 12, 3]))}),
    'sh3!CWaterObject::RenderReflection': ('?RenderReflection@CWaterObject@@QAEXPAUsTexture@@PAUsCamera@@@Z', '', '', {}),
    'sh3!CWaterObject::RenderTile': ('?RenderTile@CWaterObject@@QAEXPAUsCamera@@HHM@Z', '', '', {}),
    'sh3!CWaterObject::SetupShaders': ('?SetupShaders@CWaterObject@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CameraCmd::DoCommand': ('?DoCommand@CameraCmd@@QAEHHH@Z', '', '', {}),
    'sh3!CameraCmd::SendZoomed': ('?SendZoomed@CameraCmd@@QAEHIII@Z', '', '', {}),
    'sh3!CanAAGunsAim': ('?CanAAGunsAim@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z', '', '', {'ova': 0x004c3190}),
    'sh3!CanDeckGunsAim': ('?CanDeckGunsAim@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z', '', '', {'ova': 0x004c2f20}),
    # the unit's guns (arg 0 +0x2bc, next +4, the loop 0x4c2374 .. 0x4c239d): 0 .. 43, the most equipment slots
    # of a shipped ship (data/Sea/NBB_Nelson/NBB_Nelson.eqp), 44 just past; a generated list never ended
    'sh3!CheckGunTarget': ('?CheckGunTarget@@YA_NPAUsController@@PAUsUnitContact@@HPAH@Z', '', '', {
        'arg_values': {0: [0x3e500000]}, 'overlays': _per_case(_list(0x3e5002bc, [3, 0, 1, 43, 44, 12, 6, 2], 0x3e520000))}),
    'sh3!ContactSample::GetRenderPos': ('?GetRenderPos@ContactSample@@QAEXPAM@Z', '', '', {}),
    # the button count (arg 1, the loop 0x4807a5 .. 0x480811): the only caller (0x4808b9) passes 3; 0, 1, 2, 4 about
    # it; a generated count never ended
    'sh3!CreateButtonColumn': ('?CreateButtonColumn@@YAXPAVMenuItem@@HPAPAV1@IHMMMMM@Z', '', '', {'arg_values': {1: [3, 0, 1, 3, 4, 2, 3, 3]}}),
    # the button count (arg 1): the two callers pass 10 (0x44b215) and 5 (0x44f492); 0, 1, 2, 11 about them; a
    # generated count never ended
    'sh3!CreateMenuButtonColumn': ('?CreateMenuButtonColumn@@YAMPAVMenuItem@@HPAPAV1@IHMMMMMM@Z', '', '', {'arg_values': {1: [10, 5, 0, 1, 11, 10, 5, 2]}}),
    # the button count (arg 1): the only caller (0x45518a) passes 2; 0, 1, 3 about it; a generated count never ended
    'sh3!CreateMenuButtonRow': ('?CreateMenuButtonRow@@YAMPAVMenuItem@@HPAPAV1@IHMMMMMM@Z', '', '', {'arg_values': {1: [2, 0, 1, 3, 2, 2, 1, 2]}}),
    'sh3!CreateMenuRadioRow': ('?CreateMenuRadioRow@@YAPAVMenuRadio@@PAVMenuItem@@IHHPADH@Z', '', '', {}),
    # the key count (arg 1): every caller (0x496e98, 0x496ecc, 0x497014, ..) passes 4 with a table of 4 keys
    # (0x53cca8 / 0x53cce8, 16 bytes each); 0, 1, 2, 3, 5 about it; a generated count wrote ~1e9 keys
    'sh3!CreateMoveController': ('?CreateMoveController@@YAPAUsVectorController@@PAY03MHMMMH@Z', '', '', {'arg_values': {1: [4, 0, 1, 4, 5, 2, 3, 4]}}),
    'sh3!DialExp': ('?DialExp@@YAMMM@Z', '', '', {}),
    'sh3!DialLog': ('?DialLog@@YAMMM@Z', '', '', {}),
    'sh3!DoFrame': ('?DoFrame@@YA_NXZ', '', '', {'ret_of': {'imp:user32.dll!PeekMessageA': 0}, 'follow': [(None, '?StabInputFrameStart@@YAXXZ')], 'new_writes': [r'\?s_frame@\?A0x[0-9a-f]+@@3IA$']}),
    # the angle step: the only caller (0x4ac223) passes 0.0872665 (5 degrees) with a radius of 10 and the arc's
    # ends about -pi .. pi; 10 and 2.5 degrees about it, one arc reversed.  A step of 0 loops for ever in 1.4b
    # (not a caller's), left out; generated steps never ended
    'sh3!DrawArcLine': ('?DrawArcLine@@YAXPAUsCamera@@MMMMMIM@Z', '', '', {'arg_values': {
        3: ['f:10'], 4: ['f:-1.5', 'f:0', 'f:-3.14159', 'f:2', 'f:0.5', 'f:-0.3', 'f:-3.14159', 'f:1'],
        5: ['f:1.5', 'f:3.14159', 'f:3.14159', 'f:-2', 'f:0.5', 'f:0.4', 'f:0', 'f:2.5'],
        7: ['f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.0872665', 'f:0.174533', 'f:0.0436332', 'f:0.0872665']}}),
    'sh3!DrawArrow': ('?DrawArrow@@YAXPAUsCamera@@MMMMIM@Z', '', '', {}),
    'sh3!DrawBitmapCentered': ('?DrawBitmapCentered@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawBitmapNineSlice': ('?DrawBitmapNineSlice@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawBitmapOpening': ('?DrawBitmapOpening@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMMM@Z', '', '', {}),
    'sh3!DrawBitmapRotated': ('?DrawBitmapRotated@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawBitmapStretched': ('?DrawBitmapStretched@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawBitmapThreeSlice': ('?DrawBitmapThreeSlice@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    # the angle step: the only caller (0x4abde3) passes 0.0872665 (5 degrees); 10 and 2.5 degrees, 1 and 3
    # radians about it.  A step of 0 loops for ever in 1.4b (not a caller's), left out; generated steps never ended
    'sh3!DrawCircle': ('?DrawCircle@@YAXPAUsCamera@@MMMIM@Z', '', '', {'arg_values': {
        5: ['f:0.0872665', 'f:0.0872665', 'f:0.174533', 'f:0.0436332', 'f:0.0872665', 'f:1', 'f:0.0872665', 'f:3']}}),
    # menu string 0x7fe, copied into a 32-byte stack buffer (0x4489a7), is "N/A" in data/Menu/en_menu.txt (2046=):
    # a generated text overran the buffer and the return address (2 cases ran into generated code)
    'sh3!DrawClock': ('?DrawClock@@YAXPAUsCamera@@HMMII@Z', '', '', {'ret_of': {'?GetString@CMenuStrings@@UAEPADH@Z': 0x3e7f0000},
                                                                     'overlays': {0x3e7f0000: b'N/A\0'}}),
    'sh3!DrawCross': ('?DrawCross@@YAXPAUsCamera@@MMMMI@Z', '', '', {}),
    'sh3!DrawCrossMark': ('?DrawCrossMark@@YAXPAUsCamera@@MMMI_N@Z', '', '', {}),
    'sh3!DrawDial': ('?DrawDial@@YAXPAUsCamera@@PAVMenuItem@@MMM@Z', '', '', {}),
    'sh3!DrawDiamond': ('?DrawDiamond@@YAXPAUsCamera@@MMMI@Z', '', '', {}),
    'sh3!DrawFlag': ('?DrawFlag@@YAXPAUsCamera@@MMMMI@Z', '', '', {}),
    'sh3!DrawGridLabel': ('?DrawGridLabel@@YAXPADMM@Z', '', '', {'cp': [0x111111ff]}),
    'sh3!DrawGridLabel2': ('?DrawGridLabel2@@YAXPADMM@Z', '', '', {'cp': [0x333333aa]}),
    'sh3!DrawGridLine': ('?DrawGridLine@@YAXMMMM@Z', '', '', {}),
    'sh3!DrawLabel': ('?DrawLabel@@YAXPAUsCamera@@PADMMII@Z', '', '', {}),
    'sh3!DrawLogText': ('?DrawLogText@@YAXPAXHHPAVMenuItem@@PAVCLogText@@PAD@Z', '', '', {'ova': 0x004498c0}),
    'sh3!DrawMarker': ('?DrawMarker@@YAXPAUsCamera@@MMMIH_N@Z', '', '', {}),
    'sh3!DrawMenuBitmap': ('?DrawMenuBitmap@@YAXPAUsCamera@@PAUsMaterial@@IMMMMMMMMMMPAMM@Z', '', '', {}),
    'sh3!DrawPlayerName': ('?DrawPlayerName@@YAXPAUsCamera@@PAUsController@@PAVCUnit@@IM@Z', '', '', {'ova': 0x44c860, 'intrinsics': {'imp:kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z': PROJECT_200_150}}),
    'sh3!DrawRotatedSprite': ('?DrawRotatedSprite@@YAXPAUsCamera@@PAUsMaterial@@MMMMPAUQuat@@@Z', '', '', {}),
    # the label: the grid's callers format "%d%d" (0x528b70, DrawSubLabels9 0x49bb99) into it, two digits; the
    # function copies it behind a 2-character prefix into a 32-byte stack buffer (0x4976c0 .. 0x49773a), so 29
    # characters is the edge; longer texts overrun 1.4b's stack (a generated text did: the return address was
    # overwritten), left out
    'sh3!DrawSquareLabel': ('?DrawSquareLabel@@YAXPADMM@Z', '', '', {'cp': [0x333333aa], 'arg_values': {0: [0x3e7f0000]},
        'overlays': _per_case(_k(0x3e7f0000, [b'11\0', b'99\0', b'5\0', b'\0', b'1' * 29 + b'\0', b'36\0', b'1234567\0', b'47\0'],
                                 pack=lambda b: b))}),
    'sh3!DrawValue': ('?DrawValue@@YAXPAUsCamera@@MMMIIPADH@Z', '', '', {}),
    'sh3!Ease': ('?Ease@@YAMM@Z', 'f:0:1', '', {}),
    'sh3!EditLocations': ('?EditLocations@@YA_NPAUsCamera@@PAVCTerrainSector@@@Z', '', '', {}),
    'sh3!ElevationTo': ('?ElevationTo@@YAMPAVCEarthCoords@@M0@Z', '', '', {}),
    'sh3!EncodeField': ('?EncodeField@@YAXPAD0@Z', '', '', {}),
    'sh3!FastDistance': ('?CheckContactDistance@CGameInfo@@QAE_NPAVCGameSim@@HPAH11@Z', '', '', {'ova': 0x4e2070, 'follow': [(None, '?FastDistance@@YAMPBM0@Z')], 'reach': ['?FastDistance@@YAMPBM0@Z'], 'sets': [(0x5547ec, '?g_pSourceContact@@3PAUsUnitContact@@A', 0x3e400000)]}),
    'sh3!FindContactInSector': ('?FindContactInSector@@YA_NPAUsRefTarget@@MMM@Z', '', '', {}),
    # the mission's units (+0x27b4 count, +0x27b0 array, the loop 0x444cd3 .. 0x444d64): 0 .. 2071, the units of
    # the shipped campaign (data/Campaigns/Campaign: Campaign_LND.mis 129 + Campaign_SCR.mis 1942), every third a
    # naval base (Type=407, 0x197: 75 in Campaign_LND.mis), half on the unit's side (+0x5c); a generated count never ended
    'sh3!FindNearbyBase': ('?FindNearbyBase@@YAPAVCUnit@@PAV1@PAVCMission@@HHM@Z', '', '', {'ova': 0x00444ca0,
        'arg_values': {0: [0x3e580000], 1: [0x3e500000]}, 'overlays': _per_case({0x3e58005c: _pk(1)}, _mission_units)}),
    'sh3!FindStep': ('?FindStep@@YAHMPAVCSubmarine@@@Z', '', '', {'ova': 0x004b8400}),
    'sh3!FormatPosition': ('?FormatPosition@@YAPADNN_N@Z', '', '', {}),
    'sh3!GetCompassName': ('?GetCompassName@@YAPADM@Z', '', '', {}),
    'sh3!GetDieselMaxSpeed': ('?GetDieselMaxSpeed@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b7fb0}),
    'sh3!GetGridName': ('?GetGridName@@YAPADPAVCEarthCoords@@_N@Z', '', '', {}),
    'sh3!GetMapSquare': ('?GetMapSquare@@YAXNNPAH000PAM1@Z', '', '', {}),
    'sh3!GetMotorMaxSpeed': ('?GetMotorMaxSpeed@@YAMPAVunit_Submarine@@@Z', '', '', {'ova': 0x004b7fe0}),
    'sh3!GetObjectHeading': ('?GetObjectHeading@@YAMPAUsController@@@Z', '', '', {'ova': 0x004b7f40}),
    'sh3!GetPlayerPos': ('?GetPlayerPos@@YAXPAVCGameSim@@PAH1@Z', '', '', {}),
    'sh3!GetSideColor': ('?GetSideColor@@YAPAUSMapColor@@HM@Z', '', '', {}),
    'sh3!GetSpeedKnots': ('?GetSpeedKnots@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b7f90}),
    'sh3!GetUnitColor': ('?GetUnitColor@@YAPAUSMapColor@@HM@Z', '', '', {}),
    'sh3!GetUnitDepth': ('?GetUnitDepth@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b8010}),
    'sh3!InitSeaFFT': ('?InitSeaFFT@@YAHXZ', '', '', {'insns': 400000, 'statics': SEA_STATICS}),
    'sh3!IsAircraftApproaching': ('?IsAircraftApproaching@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z', '', '', {'ova': 0x4c3220, 'follow': [(None, '?AnyGunCanAim@@YA_NPAUSSimAutoList@@HM@Z')]}),
    'sh3!IsAngleBetween': ('?IsAngleBetween@@YA_NMMM@Z', '', '', {}),
    'sh3!IsBowAspect': ('?IsBowAspect@@YA_NPAVCEarthCoords@@PAM0M@Z', '', '', {}),
    'sh3!IsInRange': ('?IsInRange@@YA_NPAUsController@@PAUsUnitContact@@M@Z', '', '', {'ova': 0x4c23e0}),
    'sh3!IsPlayerHullAboveWater': ('?IsPlayerHullAboveWater@@YA_NXZ', '', '', {'ova': 0x0043deb0}),
    'sh3!IsSternAspect': ('?IsSternAspect@@YA_NPAVCEarthCoords@@PAM0M@Z', '', '', {}),
    # the bound keys (+0x48, 12-byte entries at +0x44, the loop 0x516592 .. 0x516657): at most MaxKeyCommandsNb, 170
    # in data/Cfg/Commands_en.cfg [Commands]; 0, 1, 169, 171 about it; a generated count never ended
    'sh3!KeyCmd::Update': ('?Update@KeyCmd@@UAEXXZ', '', '', {'regs': {'ecx': 0x3e500000},
        'overlays': _per_case({0x3e500044: _pk(0x3e540000)}, _k(0x3e500048, [40, 0, 1, 170, 169, 171, 12, 88]))}),
    'sh3!LerpVector': ('?LerpVector@@YAXPAM00M@Z', '', '', {}),
    'sh3!MenuButton::Draw': ('?Draw@MenuButton@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuCheckBox::Draw': ('?Draw@MenuCheckBox@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuCmd::HandleCommand': ('?HandleCommand@MenuCmd@@QAEHHHH@Z', '', '', {}),
    'sh3!MenuControl::Navigate': ('?Navigate@MenuControl@@QAEXXZ', '', '', {}),
    'sh3!MenuEditBox::Draw': ('?Draw@MenuEditBox@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuGroup::IsMouseInside': ('?IsMouseInside@MenuGroup@@QAE_NXZ', '', '', {}),
    'sh3!MenuGroup::UpdateScroll': ('?UpdateScroll@MenuGroup@@QAEXM@Z', '', '', {}),
    'sh3!MenuHorizListBox::Action': ('?Action@MenuHorizListBox@@UAEXM@Z', '', '', {}),
    'sh3!MenuHorizListBox::Draw': ('?Draw@MenuHorizListBox@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuItem::Action': ('?Action@MenuItem@@UAEXM@Z', '', '', {}),
    'sh3!MenuItem::DrawFrame': ('?DrawFrame@MenuItem@@UAEXPAXIHH@Z', '', '', {}),
    # the parent chain (+0x54, the loop 0x4cb820 .. 0x4cb833) ends at the menu tree's root (a null parent): 0 .. 8
    # levels; a generated chain ran into a cycle (a parent its own ancestor), which no tree has
    'sh3!MenuItem::GetAbsPos': ('?GetAbsPos@MenuItem@@UAEXPAM0@Z', '', '', {'regs': {'ecx': 0x3e500000},
        'overlays': _per_case(_list(0x3e500054, [2, 0, 1, 3, 8, 2, 4, 1], 0x3e510000, nxt=0x54))}),
    'sh3!MenuItem::HitTest': ('?HitTest@MenuItem@@UAE_NPAMMMM_N@Z', '', '', {}),
    'sh3!MenuItem::MoveTo': ('?MoveTo@MenuItem@@UAEXMMMMM@Z', '', '', {}),
    # the callers pass slot 0 or 1 and a controller CreateMoveController made with 4 keys (+0x4c, the loop
    # 0x4cc863 offsets each); 0, 1, 2, 5 keys about it; a generated count wrote ~1e9 keys
    'sh3!MenuItem::SetAnimation': ('?SetAnimation@MenuItem@@QAEXHPAUsKeyController@@M@Z', '', '', {
        'arg_values': {0: [0, 1, 0, 1, 0, 1, 1, 0], 1: [0x3e540000]}, 'overlays': _per_case(_k(0x3e54004c, [4, 0, 1, 4, 5, 2, 4, 4]))}),
    'sh3!MenuItem::SetFocus': ('?SetFocus@MenuItem@@SAXPAV1@_N@Z', '', '', {'imp_data': {'Kernel.dll!?Input@sInput@@2PAU1@A': 0x3e5a0000}}),
    'sh3!MenuItem::SetParent': ('?SetParent@MenuItem@@UAE_NPAV1@_N@Z', '', '', {}),
    'sh3!MenuItem::Show': ('?Show@MenuItem@@UAEX_NM0@Z', '', '', {}),
    'sh3!MenuLabel::GetTipAlpha': ('?GetTipAlpha@MenuLabel@@QAEMXZ', '', '', {}),
    'sh3!MenuLabel::GetWidth': ('?GetWidth@MenuLabel@@QAEMXZ', '', '', {}),
    'sh3!MenuLabel::Layout': ('?Layout@MenuLabel@@QAEXXZ', '', '', {}),
    'sh3!MenuLabel::Place': ('?Place@MenuLabel@@QAEXMM@Z', '', '', {}),
    'sh3!MenuListBox::Action': ('?Action@MenuListBox@@UAEXM@Z', '', '', {}),
    'sh3!MenuListBox::Draw': ('?Draw@MenuListBox@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuPage::Action': ('?Action@MenuPage@@UAEXM@Z', '', '', {}),
    'sh3!MenuScrollText::Action': ('?Action@MenuScrollText@@UAEXM@Z', '', '', {}),
    'sh3!MenuScrollText::Draw': ('?Draw@MenuScrollText@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuSlider::Action': ('?Action@MenuSlider@@UAEXM@Z', '', '', {}),
    'sh3!MenuSlider::Draw': ('?Draw@MenuSlider@@UAEXPAX@Z', '', '', {}),
    # the parent's children (+0x54 -> +0x50, next +4), walked by FindByID (class 0x407) at 0x4cf114 / 0x4cf152: a
    # finite list of 0 .. 11 items (CreateMenuButtonColumn's callers make groups of up to 10, 0x44b215), every one
    # taken as a match (FindByID as code: the instance itself, ret 0xc); the stub's generated returns never ended.
    # The hot key (+0x108) indexes g_MenuInput's 256-entry pressed / released arrays (0x565560 / 0x565660, a DIK
    # scan code): 0 (none) .. 0xff; a generated key indexed generated memory at different addresses on the two
    # sides.  Every key pressed, the odd ones released too
    'sh3!MenuStatBmpArray::Action': ('?Action@MenuStatBmpArray@@UAEXM@Z', '', '', {'regs': {'ecx': 0x3e500000},
        'intrinsics': {'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': '89C8C20C00'},
        'sets': [(0x565560, '?g_MenuInput@@3VCMenuInput@@A', b'\1' * 0x100),
                 (0x565560, '?g_MenuInput@@3VCMenuInput@@A', bytes(i & 1 for i in range(0x100)), 0x100)],
        'overlays': _per_case({0x3e500054: _pk(0x3e510000)}, _list(0x3e510050, [3, 0, 1, 10, 11, 2, 5, 4], 0x3e520000),
                              _k(0x3e500108, [0x1c, 0x39, 0x1c, 0, 0xff, 0x01, 0x1c, 0x02]))}),
    'sh3!MenuStatBmpArray::Draw': ('?Draw@MenuStatBmpArray@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuStaticBmp::Action': ('?Action@MenuStaticBmp@@UAEXM@Z', '', '', {}),
    'sh3!MenuStaticBmp::Draw': ('?Draw@MenuStaticBmp@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuTimerController::Action': ('?Action@MenuTimerController@@UAEXM@Z', '', '', {}),
    'sh3!MisCmd::AnnounceWeather': ('?AnnounceWeather@MisCmd@@QAEXHMHHHH@Z', '', '', {}),
    'sh3!MisCmd::CheckSpeed': ('?CheckSpeed@MisCmd@@QAEXXZ', '', '', {}),
    'sh3!MisCmd::CheckWeather': ('?CheckWeather@MisCmd@@QAEXXZ', '', '', {}),
    'sh3!MisCmd::FindNearestContact': ('?FindNearestContact@MisCmd@@QAEPAUsUnitContact@@IP6A_NH@Z@Z', '', '', {}),
    'sh3!MisCmd::ReportContact': ('?ReportContact@MisCmd@@QAEXPAUsUnitContact@@HHH_N1@Z', '', '', {}),
    'sh3!OrdersQueue::PeekOrder': ('?PeekOrder@OrdersQueue@@SA_NPADPAXPAH22@Z', '', '', {}),
    'sh3!OrdersQueue::PopOrder': ('?PopOrder@OrdersQueue@@SAHHPAH@Z', '', '', {}),
    # the head set goes by value (0x7fb4 bytes, arguments 1 .. 0x1fed), so the pool and the out-pointers are
    # arguments 0x1fee .. 0x1ff6: the generated 12 did not reach them, and the pool pointer was the stack's leftovers.
    # The set: 3 / 4 nations (data/Crew/Head/OFF, POS: Head01..03 / Head01..04) of 1 .. 2 heads; the pool's count
    # (+0x3c8, the loops 0x41eb60 ..): 0 .. 121, the size of its arrays (SHeadPool: 121 nations, 121 heads).  An
    # empty pool (count 0) refills it through 0x412ae0 (FillHeadPool)
    'sh3!PickCrewHead': ('?PickCrewHead@@YAX_NUSHeadSet@@PAUSHeadPool@@PAH333PA_N33@Z', '', '', {'ova': 0x0041eb40,
        'arg_values': {1: [3, 4], 2: [1, 2, 2], 3: [2, 1], 4: [1], 5: [2], 0x1fee: [0x3e540000],
                       **{0x1fef + k: [0x3e7f0000 + 0x10 * k] for k in range(8)}},
        'overlays': _per_case(_k(0x3e5403c8, [10, 2, 1, 121, 0, 5, 120, 3]))}),
    # Random32 as code (an LCG in generated memory, the same on both sides): the stub's one value never changed the
    # surname, so a figure using it looped for ever (0x41ea10 .. restarts at figure 0).  The figures (0x5c bytes,
    # surname +0): n 0 .. 31, the callers' figures so far (ShowCrewPage's f[32], f[n] written); surnames of 17 of
    # the 19 (the 19.0 at 0x41ea32) about the picked one; unique 0 / 2 as the callers (0x41f1ee, 0x41fccd).  If the
    # first n figures use all 19 surnames, 1.4b loops for ever: left out
    'sh3!PickFigureName': ('?PickFigureName@@YAXPAUSBarracksFigure@@PAH1HH@Z', '', '', {
        'intrinsics': {'imp:kernel.dll!?Random32@@YAIXZ': RANDOM32_LCG},
        'arg_values': {0: [0x3e500000], 1: [0x3e7f0010], 2: [0x3e7f0020], 3: [5, 0, 1, 31, 18, 3, 10, 2], 4: [0, 2, 0, 2, 2, 0, 2, 1]},
        'overlays': _per_case(lambda c: {0x3e500000 + 0x5c * i: _pk(i * 7 % 17) for i in range(32)},
                              _k(0x3e7f0010, [0, 7, 3, 14, 18, 16, 5, 12]), _k(0x3e7f0000, [1, 2, 3, 4, 5, 6, 7, 8]))}),
    'sh3!RandomFigureFrame': ('?RandomFigureFrame@@YAXPAUSBarracksFigure@@PAHH1@Z', '', '', {}),
    'sh3!RandomFloat': ('?RandomFloat@@YAMMM@Z', '', '', {}),
    'sh3!RandomInt': ('?RandomInt@@YAHH@Z', '', '', {}),
    'sh3!RayBoxDistance': ('?RayBoxDistance@@YAMPAM00@Z', '', '', {}),
    'sh3!RelativeBearing': ('?RelativeBearing@@YAMPAVCEarthCoords@@M0@Z', '', '', {}),
    # g_pGame -> m_sim -> m_gameInfo with the patrols done (+0x1d9b00, the loops 0x43ed.. and 0x43f960 over them):
    # 0 .. 50, inside the patrol tables (25 at the start, growing by 25: StartNewPatrol 0x4434e3), 15 where 1.4b's
    # flotilla scan starts to run past its 10 entries (SH3A-09), 24 / 25 / 26 about the first growth; a generated
    # count never ended
    'sh3!ReloadCareerState': ('?ReloadCareerState@@YAXXZ', '', '', {'sets': [GAME_SET], 'insns': 400000,
        'overlays': _per_case({0x3e5c00d8: _pk(0x3e5d0000), 0x3e5d083c: _pk(0x3e600000)},
                              _k(0x3e600000 + 0x1d9b00, [3, 0, 1, 25, 24, 15, 50, 26]))}),
    'sh3!ResetCampaignState': ('?ResetCampaignState@@YAXXZ', '', '', {}),
    'sh3!SH3Commands::Action': ('?Action@SH3Commands@@UAEXM@Z', '', '', {}),
    # the waypoints the list's Load (+8, virtual +4, a stub) leaves (+0x14 count, +0x10 array, the loop 0x4ac4b0 ..
    # 0x4ac4d7): data/Menu/Patterns/Pattern1..3.mis have 8, 5 and 10 ([Unit 1.Waypoint n]); 0, 1, 2, 11 about
    # them; a generated count never ended
    'sh3!SWaypointPattern::Load': ('?Load@SWaypointPattern@@QAEXPBD@Z', '', '', {'regs': {'ecx': 0x3e500000},
        'overlays': _per_case({0x3e500010: b''.join(_pk(0x3e600000 + 0x100 * i) for i in range(11))},
                              _k(0x3e500014, [8, 5, 10, 0, 1, 2, 11, 8]))}),
    'sh3!SeaFFT': ('?SeaFFT@@YAXHPAUSeaComplex@@@Z', 'i:2:16,p', '', {'statics': SEA_STATICS}),
    'sh3!SeaFFTInv': ('?SeaFFTInv@@YAXHPAUSeaComplex@@@Z', 'i:2:16,p', '', {'statics': SEA_STATICS}),
    'sh3!SeaFFTInv_SSE': ('?SeaFFTInv_SSE@@YAXHPAUSeaComplex@@@Z', 'k:16,k:0x3e000000', '', {'statics': SEA_STATICS}),
    'sh3!SeaFFT_SSE': ('?SeaFFT_SSE@@YAXHPAUSeaComplex@@@Z', 'k:16,k:0x3e000000', '', {'statics': SEA_STATICS}),
    'sh3!SelectAttack': ('?SelectAttackTarget@CTargetTask@@QAEXXZ', '', '', {'ova': 0x4c4490, 'follow': [(None, '?SelectAttack@@YAXPAVCTargetTask@@PAVCCrewAI@@HAAPAUsUnitContact@@AAM@Z')], 'reach': ['?SelectAttack@@YAXPAVCTargetTask@@PAVCCrewAI@@HAAPAUsUnitContact@@AAM@Z'], 'new_reads': ['?g_pSubWeapon@@3PAUCSubTargeting@@A'], **dict(CREW_ON_PLAYER, sets=CREW_ON_PLAYER['sets'] + [(0x554694, '?g_pContactList@@3PAUsUnitContact@@A', 0x3e580000)],
        # the contact list (g_pContactList, next +4, the loop 0x4c4570 .. 0x4c46a7): 1 .. 300 contacts, about a
        # mission's units (UpdateAirStrikes' lists start at 256, 0x4bf57c); a generated list never ended
        overlays=_per_case(CREW_ON_PLAYER['overlays'], _list(0x3e7ff000, [4, 1, 2, 300, 40, 12, 100, 7], 0x3e580000, stride=0x400)))}),
    'sh3!SelectInSights': ('?SelectTargetInSights@CGunCrewTask@@QAEXXZ', '', '', {'ova': 0x4c2ab0, 'follow': [(None, '?SelectInSights@@YAXPAVCGunCrewTask@@PAVCCrewAI@@PAVunit_Ship@@@Z')], 'reach': ['?SelectInSights@@YAXPAVCGunCrewTask@@PAVCCrewAI@@PAVunit_Ship@@@Z'], **CREW_ON_PLAYER}),
    'sh3!Selection_GetWorldPos': ('?Selection_GetWorldPos@@YA_NPAVCEarthCoords@@@Z', '', '', {}),
    'sh3!SetCampaignDate': ('?SetCampaignDate@@YAXH@Z', 'i:0:1', '', dict(CAMPAIGN_COMPS, new_reads=[('?g_subAmmoCfg@@3PAUSSubAmmoCfg@@A', 0x24)])),
    'sh3!SoundCmd::ExecuteCmd': ('?ExecuteCmd@SoundCmd@@QAEHHM@Z', '', '', {}),
    'sh3!SplitDegrees': ('?SplitDegrees@@YAXMPAH00@Z', '', '', {}),
    # g_pGame -> m_sim -> m_gameInfo with the patrol (+0x1d9b00, incremented first) and the patrol tables' size
    # (+0x1d9b04: 25 at the start, growing by 25, 0x4434e3 .. 0x443509): patrols 0 .. 49 inside 25 / 50, the
    # last before a growth (23 of 25, 48 of 50).  Growing copies 111 tables of n x 0x6dd8 bytes (0x443563): with
    # n >= 1 over 3 MB, past the write limit, so the grown class is left out but for n = 0 (no copy; 111 x 25
    # ResetPatrol / ResetCareerRecord calls, limit raised for those)
    'sh3!StartNewPatrol': ('?StartNewPatrol@@YAXXZ', '', '', {'sets': [GAME_SET], 'insns': 400000,
        'overlays': _per_case({0x3e5c00d8: _pk(0x3e5d0000), 0x3e5d083c: _pk(0x3e600000)},
                              _k(0x3e600000 + 0x1d9b00, [(0, 25), (5, 25), (-1, 0), (23, 25), (30, 50), (10, 25), (48, 50), (0, 50)],
                                 pack=lambda v: struct.pack('<ii', *v)))}),
    'sh3!SubCmd::ExecuteCmd': ('?ExecuteCmd@SubCmd@@QAEHHHHH@Z', '', '', {}),
    'sh3!SubCmd::FireTorpedo': ('?FireTorpedo@SubCmd@@QAE_NXZ', '', '', {}),
    # the contact's unit (+0xf8 -> +0x28) with its waypoints (+0x2c count, +0x28 array, the loop 0x511620 ..): the
    # shipped campaign's longest route has 61 (Campaign_RND.mis RndGroup .Waypoint 0 .. 60; Campaign_SCR.mis 23);
    # 0, 1, 62 about them; a generated count never ended
    'sh3!SubCmd::GetRouteInfo': ('?GetRouteInfo@SubCmd@@QAE_NPAUsUnitContact@@PAN1@Z', '', '', {'ova': 0x005115c0,
        'arg_values': {0: [0x3e500000]},
        'overlays': _per_case({0x3e5000f8: _pk(0x3e510000), 0x3e510028: _pk(0x3e520000), 0x3e520028: _pk(0x3e540000),
                               0x3e540000: b''.join(_pk(0x3e600000 + 0x100 * i) for i in range(62))},
                              _k(0x3e52002c, [5, 0, 1, 61, 62, 23, 12, 2]))}),
    'sh3!SubCmd::ReportDepthUnderKeel': ('?ReportDepthUnderKeel@SubCmd@@QAEMXZ', '', '', {}),
    'sh3!SubCmd::ReportRangeToCourseEnd': ('?ReportRangeToCourseEnd@SubCmd@@QAEXXZ', '', '', {}),
    'sh3!SubCmd::ReportTargetRange': ('?ReportTargetRange@SubCmd@@QAEX_N0@Z', '', '', {}),
    'sh3!SubCmd::ReportTimeToCourseEnd': ('?ReportTimeToCourseEnd@SubCmd@@QAEXXZ', '', '', {}),
    'sh3!SubCmd::ReportTimeToTurn': ('?ReportTimeToTurn@SubCmd@@QAEXXZ', '', '', {}),
    'sh3!SubCmd::SelectTubes': ('?SelectTubes@SubCmd@@QAEX_NH@Z', '', '', {}),
    'sh3!SubCmd::Update': ('?Update@SubCmd@@UAEXXZ', '', '', {}),
    'sh3!TransformPoint': ('?TransformPoint@@YAXPAMPAUTransform3D@@0@Z', '', '', {}),
    'sh3!UpdateCareerRank': ('?UpdateCareerRank@@YAXXZ', '', '', {}),
    'sh3!UpdateMenuTooltip': ('?UpdateMenuTooltip@@YAXMPAVMenuControl@@MM@Z', '', '', {}),
    'sh3!UpdatePortDate': ('?UpdatePortDate@@YAXXZ', '', '', {}),
    'sh3!VecAdd': ('?VecAdd@@YAXPAM00@Z', '', '', {}),
    'sh3!VecScale': ('?VecScale@@YAXPAM0M@Z', '', '', {}),
    'sh3!VecSub': ('?VecSub@@YAXPAM00@Z', '', '', {}),
    'sh3!VoiceCmd::Update': ('?Update@VoiceCmd@@UAEXXZ', '', '', {}),
    'sh3!VolumeToAngle': ('?VolumeToAngle@@YAMH@Z', '', '', {}),
    'sh3!WrapAngle': ('?WrapAngle@@YAMM@Z', '', '', {}),
    'sh3!WrapMapPosition': ('?WrapMapPosition@@YAHMMMMPAN0@Z', '', '', {}),
    'sh3!sUnitContact::DistanceTo': ('?DistanceTo@sUnitContact@@QAEMPAVCEarthCoords@@@Z', '', '', {}),
}


def log(msg):
    print(msg)
    sys.stdout.flush()


def build(exe_path):
    if exe_path:
        return exe_path
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    d = os.path.join(OUT, 'exe')
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_exe.py'), d, '--no-icon', '--jobs', '2'],
                       capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_exe.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    return os.path.join(d, 'sh3.exe')


# Our objects whose functions run for real on our side (they are not in 1.4b): the modernization's hooks
# (Modernization.obj: with the module unconfigured, as the zero statics of the image say, each returns its vanilla
# argument or does nothing), the community patches' hook TUs (every option 0: the vanilla value) and the state
# dump's command log (StateDump.obj: CmdLogOn() is false with the log unconfigured) and [Debug] LoadTimeLog's
# hooks (LoadTimeHooks.obj: g_sh3LtOn is 0 with the log off, DoFrame's LT_FRAME tests it).  Stubbing them
# instead would give a generated return value and shift every later callee's generated return value.
OWN_OBJECTS = re.compile(r'^(Modernization|ModCalc|CP\w+|CommunityPatches|StateDump|LoadTimeHooks)\.obj$', re.I)

# callee names of the original's reports that are the same function under our (renamed) name
CALLEE_ALIASES = {
    # renamed in our source after the reports were written (the same original address in our FUNCTION annotation)
    '?ReportTarget@CGunTargeting@@QAEXXZ': '?ReportTarget@CSonarStation@@QAEXXZ',     # 0x4bbf30
    '?SetTubesSpeed@CTDC@@QAEX_NH@Z': '?SetTubeDoors@CTDC@@QAEX_NH@Z',              # 0x4b6d90
    '?Update@CGunTargeting@@QAEXM@Z': '?Update@CSonarStation@@QAEXM@Z',             # 0x4bc2b0
    '?Update@CWeaponStations@@QAEXM@Z': '?Update@CRadarStation@@QAEXM@Z',           # 0x4c11f0
    'code:0x0051760c': '_atexit',       # the original's CRT atexit (unnamed; push [esp+4]; call _onexit; ...)
    '?SetTextIDEx@MenuText@@UAEXHPAVMenuFont@@H@Z': '?SetTextIDEx@MenuText@@UAEXHPAVCFont@@H@Z',
    '?SetSlotText@CPageTorpedo@@QAEXPAVMenuStatBmpArray@@HHH_N11PAUCTorpSlotInfo@@@Z':
        '?SetSlotText@CPageTorpedo@@QAEXPAVMenuStatBmpArray@@HHH_N11PAVamun_Torpedo@@@Z',
}


def install_leaf_imports(pair):
    """Trivial accessors of the game DLLs (sAutoPointer::Get = **(this + 0x28), ...) are inline in our headers but
    imported calls in 1.4b.  Each import of sh3.exe whose body in the ORIGINAL DLL is a leaf (no call, no jump out,
    no absolute address but an exported variable's, at most 32 bytes up to its ret) runs that body for real on both sides and is left out of
    the call traces (emucheck INTRINSICS / SILENT): its reads are still compared, and the inlined copy of ours
    must read the same.  Returns the names."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    data_names = {}
    dlls = {}
    for r in dll_recipes.RECIPES.values():
        if r.get('original') and os.path.isfile(r['original']):
            dlls[r['dll'].lower()] = r['original']
    pes = {}
    out = []
    names = set(pair.orig.pe.iat.values()) | set(pair.new.pe.iat.values())
    for key in sorted(names):
        dll, _, name = key.partition('!')
        path = dlls.get(dll.lower())
        if not path:
            continue
        if path not in pes:
            pes[path] = emucheck.check_dll.PE(path)
        pe = pes[path]
        hit = next((va for n, (o, va) in pe.exports.items() if n == name), None)
        if hit is None or not pe.is_code(hit):
            continue
        code = pe.read(hit, 32) or b''
        body, ok = b'', False
        if pe not in data_names:
            data_names[pe] = {va: n for n, (o, va) in pe.exports.items() if not pe.is_code(va)}
        for i in md.disasm(code, hit):
            if i.mnemonic in ('call', 'int3') or i.mnemonic.startswith('j'):
                break
            b = bytearray(code[i.address - hit:i.address - hit + i.size])
            # an exported variable of the DLL ([abs32] operand): our inline copy reaches it through the import, at
            # its fake import target; the original's body is moved there too
            bad = False
            for op in i.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                    dn = data_names[pe].get(op.mem.disp & 0xffffffff)
                    if dn is None:
                        bad = True
                    else:
                        b[i.disp_offset:i.disp_offset + 4] = struct.pack('<I', emucheck.imp_target('%s!%s' % (dll, dn)))
                elif op.type == capstone.x86.X86_OP_IMM and pe.base <= (op.imm & 0xffffffff) < pe.base + 0x10000000:
                    bad = True
            if bad:
                break
            body += bytes(b)
            if i.mnemonic == 'ret':
                ok = True
                break
        if ok:
            k = 'imp:%s!%s' % (dll.lower(), name)
            emucheck.INTRINSICS[k] = body
            emucheck.SILENT.add(k)
            out.append(k)
    return out


def _abs_operands(ins, side):
    """The image addresses an instruction names: immediates and memory displacements inside the side's image."""
    from capstone import x86 as CX
    out = []
    for op in ins.operands:
        v = None
        if op.type == CX.X86_OP_IMM:
            v = op.imm & 0xffffffff
        elif op.type == CX.X86_OP_MEM and op.mem.base == 0:
            v = op.mem.disp & 0xffffffff
        if v is not None and side.in_image(v) and ins.mnemonic not in ('call', 'jmp') and \
                not ins.mnemonic.startswith('j'):
            out.append(v)
    return out


def _refs_span(pair, lo, hi, dlo, dhi):
    """(first, last) address of our instructions in lo..hi that name an address in dlo..dhi."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    hits = [i.address for i in md.disasm(pair.new.pe.read(lo, hi - lo) or b'', lo)
            if any(dlo <= v < dhi for v in _abs_operands(i, pair.new))]
    return (min(hits), max(hits)) if hits else (0, -1)


def _shape(ins):
    return ins.mnemonic + ' ' + re.sub(r'0x[0-9a-f]+', 'N', ins.op_str)


def align_statics(pair, f):
    """Name the original's unnamed statics and code addresses (function-local statics, their guard bits, the
    atexit destructor thunks, unnamed tables) after ours: the two functions' instruction streams are aligned
    (difflib on the instruction shapes, numbers left out) and every image address the original's instruction
    uses that does not translate to the address ours uses at the same place is given our name (or a common
    st_<original address> when ours is unnamed too).  Only exact instruction matches pair; returns the count."""
    import capstone
    import difflib
    done = pair.__dict__.setdefault('_aligned', set())
    if f[0] in done:
        return 0
    done.add(f[0])
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    io = list(md.disasm(pair.orig.pe.read(f[0], f[1] - f[0]) or b'', f[0]))
    inn = list(md.disasm(pair.new.pe.read(f[2], f[3] - f[2]) or b'', f[2]))
    sm = difflib.SequenceMatcher(None, [_shape(i) for i in io], [_shape(i) for i in inn], autojunk=False)
    sv = set(pair.enabled_vars).union(*pair.switch_vars.values()) if pair.switch_vars else set(pair.enabled_vars)
    n = 0
    for a, b, size in sm.get_matching_blocks():
        for k in range(size):
            vo, vn = _abs_operands(io[a + k], pair.orig), _abs_operands(inn[b + k], pair.new)
            if len(vo) != len(vn):
                continue
            for x, y in zip(vo, vn):
                if pair.t.orig_to_new(x) == y or y in sv or any(lo <= y < hi for lo, hi in pair.new_only):
                    continue        # (our switch variables and our additions have no counterpart)
                # our name when it names y alone; else a common st_<original address> (an ambiguous name such as
                # a TU's _$E2, which the original's reports also infer, translated to another TU's)
                names = [nm for nm in sorted(pair.new.pe.names.get(y) or ()) if pair.new.by_name.get(nm) == y]
                name = names[0] if names else 'st_%08x' % x
                # a name the reports give x that our map has too (not an ambiguous _$ / $ one) is kept: a
                # misaligned pair of same-shape loads (our code has stability reads the original lacks) named the
                # original's g_subVersion and g_CampaignMode g_pGame in ReloadCareerState / StartNewPatrol
                if any(nm != name and nm in pair.new.by_name and not nm.startswith(('_$', '$'))
                       for nm in pair.orig.pe.names.get(x) or ()):
                    continue
                if not names:
                    pair.new.pe.names[y] = {name}
                    pair.new.pe._sorted = None
                    pair.new.by_name[name] = y
                pair.orig.pe.names[x] = {name}         # (replaces a misleading inferred name)
                pair.orig.pe._sorted = None
                pair.orig.by_name[name] = x
                n += 1
    return n


_SITE_POPS = {}


def _call_pop(side, ins):
    """Callee-pop bytes of a direct call / an import call (0 when unknown)."""
    op = ins.op_str
    if op.startswith('0x'):
        t = int(op, 16)
        if side.in_image(t):
            b = side.pe.read(t, 6) or b''
            if len(b) == 6 and b[:2] == b'\xff\x25':        # an import thunk
                key = side.pe.iat.get(struct.unpack('<I', b[2:])[0])
                return (emucheck.import_pop(key) or 0) if key else 0
            return side.callee_pop(t) or 0
        return 0
    m = re.fullmatch(r'dword ptr \[(0x[0-9a-f]+)\]', op)
    if m:
        key = side.pe.iat.get(int(m.group(1), 16))
        if key:
            if key.lower().startswith('msvcr'):
                return 0
            return emucheck.import_pop(key) or 0
    return None                         # indirect


_SAVED = ('ebx', 'esi', 'edi', 'ebp')


def _prologue_level(side, start, md):
    """esp between statements relative to the entry: the prologue's register saves (push ebx / esi / edi / ebp, push
    ecx as a local slot) and local allocation (sub esp, N), with the register moves VC interleaves; and the set of
    registers it saves (a frame pointer's push ebp included: it is popped at the end like a saved register)."""
    esp, regs = 0, set()
    for i in _disasm(side, start, 64):
        mn, op = i.mnemonic, i.op_str
        if mn == 'push' and op in regs:
            break                           # (a saved register pushed again: an argument)
        if mn == 'push' and op in _SAVED + ('ecx',):
            esp -= 4
            regs.add(op)
        elif mn == 'sub' and op.startswith('esp, '):
            try:
                esp -= int(op[5:], 0)
            except ValueError:
                break
        elif (mn == 'mov' and op == 'ebp, esp') or (mn == 'and' and op.startswith('esp, ')):
            pass                            # (a frame pointer, the stack aligned: the levels stay relative)
        elif mn == 'mov' and re.fullmatch(r'e(?:[a-d]x|[sd]i|bp), (?:e(?:[a-d]x|[sd]i|bp)|dword ptr \[e[sb]p \+ 0x[0-9a-f]+\])', op):
            pass                            # (mov esi, ecx / mov eax, [esp + N] between the saves)
        elif mn in ('mov', 'test', 'xor', 'cmp', 'lea') and re.fullmatch(r'e(?:[a-d]x|[sd]i), .*', op) and \
                'esp' not in op.split(',')[0]:
            pass                            # (a stab flag / argument loaded and tested before the frame is complete)
        elif mn in ('fld', 'fild', 'fldz', 'fld1'):
            pass                            # (an x87 argument loaded before the locals are allocated)
        else:
            break
    return esp, regs - {'ecx'}


_DISASM = {}


def _disasm(side, va, n):
    """[capstone instructions] of the n image bytes at va (md.disasm of side.pe.read(va, n), cached: indirect_pop and
    its helpers decode the same caller many times)."""
    key = (side.pe, va, n)
    out = _DISASM.get(key)
    if out is None:
        import capstone
        md = _DISASM.get('md')
        if md is None:
            md = _DISASM['md'] = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        out = _DISASM[key] = list(md.disasm(side.pe.read(va, n) or b'', va))
    return out


def _body_level(side, start, md):
    """esp between statements relative to the entry, from the function's first epilogue (pops and add esp, N
    before its ret: the saved registers and the locals); None for a frame-pointer epilogue (mov esp, ebp)."""
    ins = []
    for i in _disasm(side, start, 0x8000):
        ins.append(i)
        if i.mnemonic == 'ret' or i.mnemonic == 'int3':
            break
    if not ins or ins[-1].mnemonic != 'ret':
        return None, set()
    # (the epilogue proper starts at the last branch target: pops before it belong to one path, the late saves;
    # an add esp, N right after a call is that call's argument cleanup)
    targets = set()
    for i in _disasm(side, start, 0x8000):
        if i.mnemonic == 'int3':
            break
        if i.mnemonic.startswith('j') and i.op_str.startswith('0x'):
            targets.add(int(i.op_str, 16))
    n, regs = 0, set()
    body = ins[:-1]
    for k, i in reversed(list(enumerate(body))):
        if i.mnemonic == 'add' and i.op_str.startswith('esp, ') and k and body[k - 1].mnemonic == 'call':
            break
        if i.mnemonic == 'pop':
            n += 4
            regs.add(i.op_str)
        elif i.mnemonic == 'add' and i.op_str.startswith('esp, '):
            try:
                n += int(i.op_str[5:], 0)
            except ValueError:
                return None, set()
        elif i.mnemonic == 'mov' and i.op_str == 'esp, ebp' or i.mnemonic == 'leave':
            return None, set()
        else:
            break
        if i.address in targets:
            break
    return -n, regs


def _caller_cleans(side, md, at, nbytes):
    """An `add esp, N` after a call that removes its argument bytes (N >= them + the bytes pushed since), before
    a branch: a cdecl call (through a register or a pointer) whose arguments the caller removes, possibly after
    further cdecl calls (VC merges the cleanup of consecutive sprintf calls)."""
    pushed = 0
    for k, i in enumerate(_disasm(side, at, 96)):
        if k > 24:
            break
        if i.mnemonic == 'add' and i.op_str.startswith('esp, '):
            try:
                return int(i.op_str[5:], 0) >= nbytes + pushed
            except ValueError:
                return False
        if i.mnemonic == 'push':
            pushed += 4
        elif i.mnemonic == 'pop' or i.mnemonic == 'ret' or i.mnemonic.startswith('j') or \
                (i.mnemonic == 'sub' and i.op_str.startswith('esp, ')):
            return False
        elif i.mnemonic == 'call':
            p_ = _call_pop(side, i)
            if p_:                          # (a callee that pops: its pushes are gone)
                pushed -= p_
    return False


def indirect_pop(side, ret_addr):
    """Callee-pop bytes of an indirect call (a virtual method, a function pointer) whose target is a generated
    address, from the call site (emucheck.INDIRECT_POP; emucheck alone assumes 0, which leaves a thiscall
    method's arguments on the stack and sends the caller's epilogue to a generated address).  The caller is
    walked from its entry tracking esp (push / pop, sub / add esp, the callees' own pops, branch targets taking
    the esp of their jump): MSVC keeps esp at one level between statements, so the call's arguments are the
    bytes below that level (the level after the prologue); a caller `add esp, N` right after the call means the
    caller cleans up (0).  None when the call site is not found."""
    key = (side.label, ret_addr)
    if key in _SITE_POPS:
        return _SITE_POPS[key]
    import capstone
    pop = None
    names, d = side.pe.containing(ret_addr)
    start = ret_addr - d
    if names and side.pe.is_code(start) and d < 0x8000:
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        ins = list(_disasm(side, start, d + 16))
        esp, at = 0, {}
        base, epi = _prologue_level(side, start, md)
        lazy = []
        # registers saved late: popped somewhere in the function but not saved by its prologue
        late = set()
        whole = _disasm(side, start, 0x8000)
        for k2, i2 in enumerate(whole):
            if i2.mnemonic == 'int3' and k2 and whole[k2 - 1].mnemonic == 'ret':
                break
            if i2.mnemonic == 'pop' and i2.op_str in _SAVED:
                late.add(i2.op_str)
        late -= epi
        for k, i in enumerate(ins):
            if i.address in at:                 # (a branch target: the state of its first jump)
                esp, base, lazy = at[i.address][0], at[i.address][1], list(at[i.address][2])
            if i.address + i.size == ret_addr and i.mnemonic == 'call':
                if base is not None and base - esp >= 0:
                    pop = 0 if _caller_cleans(side, md, ret_addr, base - esp) else base - esp
                break
            mn, op = i.mnemonic, i.op_str
            nx = ins[k + 1] if k + 1 < len(ins) else None
            if mn == 'push' and base is not None and op in _SAVED and op not in epi and op not in lazy and (
                    op in late or (nx is not None and nx.mnemonic in ('mov', 'lea', 'xor') and
                                   nx.op_str.startswith(op + ','))):
                base -= 4                       # a callee-saved register saved late (VC: push edi; mov edi, ..)
                lazy.append(op)
                esp -= 4
            elif mn == 'pop' and op in lazy:
                lazy.remove(op)
                base += 4
                esp += 4
            elif mn == 'push':
                esp -= 4
            elif mn == 'pop':
                esp += 4
            elif mn in ('sub', 'add') and op.startswith('esp, '):
                try:
                    v = int(op[5:], 0)
                    esp += -v if mn == 'sub' else v
                except ValueError:
                    pass
            elif mn == 'call':
                p_ = _call_pop(side, i)
                if p_ is None:
                    p_ = base - esp if base is not None and base > esp else 0
                    if p_ and _caller_cleans(side, md, i.address + i.size, p_):
                        p_ = 0
                esp += p_
            elif mn.startswith('j') and op.startswith('0x'):
                at.setdefault(int(op, 16), (esp, base, tuple(lazy)))
            elif mn == 'ret':
                pass                            # (the next instruction is a branch target, or dead)
    _SITE_POPS[key] = pop
    return pop


emucheck.INDIRECT_POP = indirect_pop


_DECL = re.compile(r'^[A-Za-z_][^;/(]*?\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*(?:=[^;]*)?;\s*//\s*(0x[0-9a-fA-F]{6})\b')


def source_statics(pair):
    """Name the original's statics its reports leave unnamed from our source's address comments: a global
    definition `T name[..] = ..;   // 0x53d224` gives the original's 0x53d224 our ?name@@3.. symbol (only where
    the name is unique in our map and the original's address is data without a name of its own).  Without it a
    read of such a static translates from the nearest named neighbour, which is off by our layout's alignment.
    Returns the count."""
    if getattr(pair, '_source_statics', None) is not None:
        return pair._source_statics
    globs = {}
    for nm in pair.new.by_name:
        m = re.match(r'\?(\w+)@@3', nm)
        if m:
            globs.setdefault(m.group(1), []).append(nm)
    n = 0
    root = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
    for dp, _, fs in os.walk(root):
        for fn in fs:
            if not fn.endswith('.cpp'):
                continue
            for line in open(os.path.join(dp, fn), encoding='latin-1'):
                m = _DECL.match(line)
                if not m or len(globs.get(m.group(1), ())) != 1:
                    continue
                va = int(m.group(2), 16)
                nm = globs[m.group(1)][0]
                if not pair.orig.in_image(va) or pair.orig.pe.is_code(va) or pair.orig.pe.names.get(va):
                    continue
                pair.orig.pe.names[va] = {nm}
                pair.orig.pe._sorted = None
                pair.orig.by_name[nm] = va
                n += 1
    pair._source_statics = n
    return n


def own_data(pair):
    """Our objects' data (OWN_OBJECTS' statics, the option struct g_cp): [(lo, hi)].  Their reads by our side have
    no counterpart in 1.4b (an option, the command log's counters) and are not compared."""
    if getattr(pair, '_own_data', None) is None:
        syms = []
        for line in open(pair.map_path, errors='replace'):
            m = re.match(r'\s*000[2-9]:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s+(?:\S+:)?(\S+)\s*$', line)
            if m:
                syms.append((int(m.group(2), 16), bool(OWN_OBJECTS.match(m.group(3)))))
        syms.sort()
        # (up to the next symbol of the map)
        pair._own_data = [(va, syms[i + 1][0] if i + 1 < len(syms) else va + 4)
                          for i, (va, own) in enumerate(syms) if own]
    return pair._own_data


_MERGED = {}


def _in_ranges(x, ranges):
    """any(lo <= x < hi for lo, hi in ranges), by bisection in the merged ranges (cached per list object)."""
    import bisect
    m = _MERGED.get(id(ranges))
    if m is None or m[0] is not ranges:
        iv = []
        for lo, hi in sorted(r for r in ranges if r[0] < r[1]):
            if iv and lo <= iv[-1][1]:
                iv[-1][1] = max(iv[-1][1], hi)
            else:
                iv.append([lo, hi])
        m = _MERGED[id(ranges)] = (ranges, [v[0] for v in iv], [v[1] for v in iv])
    i = bisect.bisect_right(m[1], x) - 1
    return i >= 0 and x < m[2][i]


def own_ranges(pair):
    if getattr(pair, '_own_ranges', None) is None:
        out = []
        for line in open(pair.map_path, errors='replace'):
            m = re.match(r'\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:\S+:)?(\S+)\s*$', line)
            if m and OWN_OBJECTS.match(m.group(3)):
                va = int(m.group(2), 16)
                out.append((va, pair.new.extent(va)))
        pair._own_ranges = out
    return pair._own_ranges


def _cstr(side, va, n=256):
    if not side.in_image(va):
        return None
    b = side.pe.read(va, n) or b''
    z = b.find(b'\0')
    return b[:z] if z >= 0 else None


def _qualified(n):
    m = re.match(r'(\?[^@]+@(?:[^@]+@)*)@', n or '')
    return m.group(1) if m and n.startswith('?') else None


def _thunk_import(side, va):
    """The import an import thunk (jmp dword ptr [IAT slot]) jumps to, else None."""
    b = side.pe.read(va, 6) or b''
    if len(b) == 6 and b[:2] == b'\xff\x25':
        return side.pe.iat.get(struct.unpack('<I', b[2:])[0])
    return None


def _same_table(pair, va_o, va_n, slots=4):
    """True when the tables' slots are the same functions (by name, or the same import behind a thunk) up to the
    first slot that is code on neither side; at least one slot."""
    n = 0
    for k in range(slots):
        so, sn = pair.orig.pe.u32(va_o + 4 * k), pair.new.pe.u32(va_n + 4 * k)
        co = so is not None and pair.orig.pe.is_code(so)
        cn = sn is not None and pair.new.pe.is_code(sn)
        if not co and not cn:
            break
        if not (co and cn):
            return False
        io, inn = _thunk_import(pair.orig, so), _thunk_import(pair.new, sn)
        if io or inn:
            if not io or not inn or io.lower() != inn.lower():
                return False
        elif pair.t.orig_to_new(so) != sn:
            return False
        n += 1
    return n > 0


def _is_data_import(key):
    """dll!decorated: a variable (MSVC: '?name@scope@@' then 2 / 3 storage class)"""
    name = key.split('!', 1)[1]
    m = re.match(r'\?[^@]+@(?:[^@]+@)*@([23])', name)
    return bool(m)


def _byte_params(name):
    """Indexes of the bool / char parameters of a decorated member or free function (only their low byte is the
    value: VC passes the rest of the register as it is), or () when the name is not understood."""
    m = re.match(r'\?[^@]+@(?:[^@]+@)*@(?:[A-Z][A-Z]?E?|Y[AG])', name)
    if not m:
        return ()
    rest, out, k, ret = name[m.end():], [], 0, True
    def one(t):                         # -> (length of one type, is a byte), or (0, False)
        if t[:2] == '_N':
            return 2, True
        if t[:1] in 'DE':
            return 1, True
        if t[:1] in 'CFGHIJKMNOX':
            return 1, False
        if t[:1] in 'PQA' and len(t) > 1 and t[1] in 'ABCD':
            n, _ = one(t[2:])
            return (2 + n, False) if n else (0, False)
        if t[:1] in 'UVW' :
            e = t.find('@@')
            return (e + 2, False) if e > 0 else (0, False)
        if t[:2] == 'W4':
            e = t.find('@@')
            return (e + 2, False) if e > 0 else (0, False)
        return 0, False
    refs = []                           # (the back-references 0..9: the multi-character parameter types)
    while rest and rest[0] != '@' and rest[:1] != 'Z':
        if rest[0].isdigit():
            if int(rest[0]) >= len(refs):
                return ()
            n, byte = 1, refs[int(rest[0])]
        else:
            n, byte = one(rest)
            if n > 1 and not ret:
                refs.append(byte)
        if not n:
            return ()
        if not ret:
            if byte:
                out.append(k)
            k += 1
        ret = False
        rest = rest[n:]
    return tuple(out)


def normalize(pair, ra, rb, opts, base):
    """Our results put in the original's terms where only the representation differs (see EMU_SPECS options)."""
    # the IAT slot read of a leaf import's call (install_leaf_imports; inline on our side)
    for r_, side in ((ra, pair.orig), (rb, pair.new)):
        for k in [k for k in r_['reads'] if k[0] in side.pe.iat and
                  'imp:%s!%s' % (side.pe.iat[k[0]].split('!', 1)[0].lower(), side.pe.iat[k[0]].split('!', 1)[1]) in emucheck.SILENT]:
            del r_['reads'][k]
    # Kernel's Transform3D(bool init) (byte +0x30 = 0, Init(1, 1) when init) is inline in our header and an import
    # in 1.4b: the original's call becomes the Init call ours makes, or nothing
    ctor = 'imp:kernel.dll!??0Transform3D@@QAE@_N@Z'
    calls = []
    for c in ra['calls']:
        if ctor in c['callee']:
            if not (c['args'] and c['args'][0] & 0xff):
                continue
            c = dict(c, callee={'imp:kernel.dll!?Init@Transform3D@@QAEX_N0@Z'}, args=[1, 1] + list(c['args'][2:]))
        calls.append(c)
    if len(calls) != len(ra['calls']) or any(ctor not in c['callee'] for c in calls):
        for r_, side, nm in ((ra, pair.orig, '??0Transform3D@@QAE@_N@Z'), (rb, pair.new, '?Init@Transform3D@@QAEX_N0@Z')):
            for k in [k for k in r_['reads'] if side.pe.iat.get(k[0], '').endswith('!' + nm)]:
                del r_['reads'][k]
    ra['calls'][:] = calls
    # the IAT slot of an imported variable read by our side only: an inline accessor of ours (a Kernel setter
    # such as sMaterial::SetGlobalPixelShader), whose writes are compared (install_leaf_imports)
    orig_iat = {pair.orig.pe.iat[k[0]].lower() for k in ra['reads'] if k[0] in pair.orig.pe.iat}
    for k in [k for k in rb['reads'] if k[0] in pair.new.pe.iat and pair.new.pe.iat[k[0]].lower() not in orig_iat and
              _is_data_import(pair.new.pe.iat[k[0]])]:
        del rb['reads'][k]
    for c in ra['calls']:
        for n in list(c['callee']):
            if n in CALLEE_ALIASES:
                c['callee'] = set(c['callee']) | {CALLEE_ALIASES[n]}
    # a callee whose parameter types we renamed (the reports' names are 1.4b-era: SUnitSim -> unit_Ship, MenuFont
    # -> CFont, ...): the same qualified name at the same place of the trace is the same function
    for x, y in zip(ra['calls'], rb['calls']):
        if not set(x['callee']) & set(y['callee']):
            qx = {_qualified(n) for n in x['callee']} - {None}
            if qx & {_qualified(n) for n in y['callee']}:
                x['callee'] = set(x['callee']) | set(y['callee'])
        # a bool / char argument: its low byte
        for n in set(x['callee']) & set(y['callee']):
            for j in _byte_params(n):
                if j < len(x['args']) and j < len(y['args']) and (x['args'][j] ^ y['args'][j]) & 0xff == 0:
                    x['args'][j] = y['args'][j] = x['args'][j] & 0xff
        # EngAlloc(size, __FILE__, __LINE__): the debug file / line of the allocation, not behaviour
        if any('?EngAlloc@@' in n for n in y['callee']):
            for j in (1, 2):
                if j < len(x['args']) and j < len(y['args']):
                    x['args'][j] = y['args'][j] = 0x57530000 + j
    # a stored vtable pointer: the same table when its first slots are the same functions (the original's
    # vftables are unnamed, so emucheck cannot translate the pointer by name)
    for a in sorted({k & ~3 for k in ra['writes'] if isinstance(k, int)}):
        b = pair.t.orig_to_new(a) if pair.orig.in_image(a) else a     # (a static of the image: our address)
        if b is None or not all(a + i in ra['writes'] and b + i in rb['writes'] for i in range(4)):
            continue
        xa = struct.unpack('<I', bytes(ra['writes'][a + i] for i in range(4)))[0]
        xb = struct.unpack('<I', bytes(rb['writes'][b + i] for i in range(4)))[0]
        # (a vtable, or a code pointer such as a function pointer variable)
        if xa != xb and pair.orig.in_image(xa) and pair.new.in_image(xb) and (
                _same_table(pair, xa, xb) or (pair.orig.pe.is_code(xa) and pair.t.orig_to_new(xa) == xb)):
            for i in range(4):
                ra['writes'][a + i] = rb['writes'][b + i]
    # string arguments: a literal our linker pooled elsewhere (the same text) is the same argument
    # (in the counted arguments and in the stack window emucheck compares for a callee of unknown argument count)
    for x, y in zip(ra['calls'], rb['calls']):
        xs = [v for v in (x['args'], x.get('stack')) if v is not None]
        ys = [v for v in (y['args'], y.get('stack')) if v is not None]
        for j in range(max(len(v) for v in xs + ys)):
            u = next((v[j] for v in xs if j < len(v)), None)
            w = next((v[j] for v in ys if j < len(v)), None)
            if u is not None and u == w and pair.orig.in_image(u) and pair.t.orig_to_new(u) != u:
                # the same raw value inside both images' ranges: generated data passed on (the same symbol has
                # different addresses in the two images, so it is no image address)
                for v in xs + ys:
                    if j < len(v):
                        v[j] = 0x57530000 + j
            elif u is not None and w is not None and u != w:
                su, sw = _cstr(pair.orig, u), _cstr(pair.new, w)
                if su is not None and su == sw:
                    for v in xs + ys:
                        if j < len(v):
                            v[j] = 0x57520000 + j     # (a value outside both images)
    # a member block moved by our layout (SH3B-35 and the like): 'shift': [(lo, hi, delta)] relative to `base`
    for lo, hi, d in opts.get('shift', ()):
        a0, a1 = base + lo + d, base + hi + d

        def mv(a):
            return a - d if a0 <= a < a1 else a
        rb['writes'] = {mv(a): v for a, v in rb['writes'].items()}
        rb['reads'] = {(mv(k[0]),) + tuple(k[1:]): v for k, v in rb['reads'].items()}
        for y in rb['calls']:              # (a member of the block as a callee's this / argument)
            if 'ecx' in y:
                y['ecx'] = mv(y['ecx'])
            y['args'] = [mv(v) for v in y['args']]


def mirror(seed, case, ov, base, shifts):
    """Overlay for our side: the generated bytes of each shifted block copied to its place in our layout."""
    out = dict(ov)
    for lo, hi, d in shifts:
        a, b = base + lo, base + hi
        saved = dict(emucheck.OVERLAYS)
        emucheck.OVERLAYS.clear()
        emucheck.OVERLAYS.update(ov)
        try:
            data = bytearray()
            p = a & ~(emucheck.PAGE - 1)
            while p < b:
                data += emucheck.page_content(seed, case, p, 'mixed')
                p += emucheck.PAGE
        finally:
            emucheck.OVERLAYS.clear()
            emucheck.OVERLAYS.update(saved)
        off = a - (a & ~(emucheck.PAGE - 1))
        out[a + d] = bytes(data[off:off + (b - a)])
    return out


def differential(pair, fid, spec, ncases, seed):
    sym, args, ecx, opts = spec
    ova = opts.get('ova') or pair.orig.by_name.get(sym)     # 'ova': the FUNCTION annotation of our source
    if ova is None:
        return False, 'no original address for %s' % sym
    f = pair.func(ova, sym)
    source_statics(pair)
    for va, nm in opts.get('statics', ()):     # 'statics': [(original address, our symbol)] the reports leave unnamed
        y = pair.new.by_name[nm]
        pair.orig.pe.names[va] = {nm}
        pair.orig.pe._sorted = None
        pair.orig.by_name[nm] = va
    align_statics(pair, f)
    pair.opts['fpcw'] = opts.get('fpcw', 0x027f)
    pair.opts['max_insns'] = opts.get('insns', 50000)
    global GUARD_US
    guard = GUARD_US
    GUARD_US = max(guard, opts.get('insns', 0) * 400)     # (about 25 k instructions a second under the hooks: 10 x)
    emucheck.MAX_ACCESSES = max(1 << 21, opts.get('insns', 0) * 8)
    emucheck.MAX_PAGES = 1 << 11                            # (8 MB of generated memory: a loop walking generated
                                                            # pointers maps a page per step, ~5 ms each)
    pair.opts['pops'] = dict(opts.get('pops', {}))
    pair.follow([(o, s) for o, s in opts.get('follow', ()) if s is not None])
    for o, s in opts.get('follow', ()):
        if s is None:       # (the original's only: a function ours has inline)
            emucheck.FOLLOW_RANGES.setdefault(pair.orig.label, []).append((o, pair.orig.extent(o)))
    for r in own_ranges(pair):
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append(r)
    # 'seed': another seed for this spec (seed 1 generating a pointer into a code section, whose bytes differ
    # between the two images)
    seed = opts.get('seed', seed)
    cases = t7emu.random_cases(opts.get('cases', ncases), seed, args, ecx, opts.get('overlays'), opts.get('regs'))
    # 'arg_values': {argument index: [one value per case, cycled]} a value argument from the original's callers or
    # clamps (an int; a float as 'f:X'), so that a loop it bounds ends as in the game
    for ai, vals in opts.get('arg_values', {}).items():
        for i, (_, a, _) in enumerate(cases):
            v = vals[i % len(vals)]
            a.extend([0] * (ai + 1 - len(a)))     # an argument past the generated 12 (a by-value struct before it: 0s)
            a[ai] = struct.unpack('<I', struct.pack('<f', float(v[2:])))[0] if isinstance(v, str) else v & 0xffffffff
    ret = opts.get('ret', emucheck.name_info(sym)[0])
    emucheck.STAB_OFF = True
    emucheck.NEW_ONLY_RANGES[:] = pair.new_only
    sv = set(pair.enabled_vars).union(*pair.switch_vars.values()) if pair.switch_vars else set(pair.enabled_vars)
    res = {'equal': 0, 'different': 0, 'fault': 0, 'timeout': 0, 'guard': 0}
    examples = []
    # 'reach': our functions (followed, the code under test inside a caller's differential) that must run in at
    # least one case (a read by their code), so that the comparison covers them
    reach_rng = [(pair.new.by_name[n], pair.new.extent(pair.new.by_name[n])) for n in opts.get('reach', ())]
    reached = 0
    base_new = pair.base_new
    base_orig = pair.orig.image_bytes
    if opts.get('sets'):
        # 'sets': [(original address, our symbol, value)] a static's initial value on both sides (a pointer into
        # generated memory where the image has 0, so the code behind the null test runs)
        bo, bn = bytearray(base_orig), bytearray(base_new)
        for e in opts['sets']:          # (va, name, value) or (va, name, value, offset); value int or bytes
            va, nm, v = e[:3]
            off = e[3] if len(e) > 3 else 0
            b = v if isinstance(v, bytes) else struct.pack('<I', v & 0xffffffff)
            bo[va + off - pair.orig.lo:va + off - pair.orig.lo + len(b)] = b
            y = pair.new.by_name[nm] + off
            bn[y - pair.new.lo:y - pair.new.lo + len(b)] = b
        pair.orig.image_bytes, base_new_set = bytes(bo), bytes(bn)
        pair.base_new = base_new_set
    # 'imp_data': {kernel.dll!name: value} an imported variable's value (0 in the emulator: e.g. sInput::Input,
    # which the original dereferences unchecked and our null-checking code would skip)
    # 'intrinsics': {callee: x86 code} a callee run as the given code on both sides (e.g. one that fills an out
    # parameter the function reads afterwards: a stub leaves it as the stack's leftovers, which differ by frame)
    saved_intr = dict(emucheck.INTRINSICS)
    # 'ret_of': {callee: eax} a stub's return value (e.g. a menu string: a generated pointer would make sprintf
    # format generated bytes)
    saved_ret = dict(emucheck.RET_OF)
    # 'null_fault': an access to the first 64 KB faults (a generated 0 used as a pointer or a vtable slot of 2: the
    # zero page would otherwise be generated memory both sides write and execute differently)
    saved_null = emucheck.NULL_FAULT
    emucheck.NULL_FAULT = opts.get('null_fault', saved_null)
    emucheck.RET_OF.update(opts.get('ret_of', {}))
    for k, v in opts.get('intrinsics', {}).items():
        emucheck.INTRINSICS[k] = bytes.fromhex(v)
    emucheck.IMP_DATA.clear()
    for k, v in opts.get('imp_data', {}).items():
        emucheck.IMP_DATA[k] = struct.pack('<I', v)
    if opts.get('cp'):
        # 'cp': the 1.4b values of the community patch options the function reads (g_cp is filled from the
        # option table's vanilla column at start-up; in the image it is 0): in the order of the g_cp fields the
        # function reads (by address); an int or a float
        lo = pair.new.by_name['?g_cp@@3UCommunityPatchOptions@@A']
        ops = []
        for va in pair.mem_operands(sym, 0x1000):
            if lo <= va < lo + 0x4000 and va not in ops:
                ops.append(va)
        ops.sort()
        buf = bytearray(pair.base_new)
        for va, v in zip(ops, opts['cp']):
            b = struct.pack('<f', v) if isinstance(v, float) else struct.pack('<I', v & 0xffffffff)
            buf[va - pair.new.lo:va - pair.new.lo + 4] = b
        pair.base_new = bytes(buf)
    for i, (regs, a, ov) in enumerate(cases):
        base = regs['ecx'] if opts.get('base', 'ecx') == 'ecx' else a[opts['base']]
        WALL_HITS[0] = 0
        ra = pair.run_orig(f, regs, a, ov, seed=seed, case=i)
        ovn = mirror(seed, i, ov, base, opts['shift']) if opts.get('shift') else ov
        rb = pair.run_new(f, regs, a, ovn, seed=seed, case=i)
        if not WALL_HITS[0] and (ra['outcome'] == 'timeout') != (rb['outcome'] == 'timeout'):
            # one side at the instruction limit: the two builds' instruction counts differ (a long loop over
            # generated counts ends just past the limit on one side); the case again with 8 times the limit
            lim, g0 = pair.opts['max_insns'], GUARD_US
            pair.opts['max_insns'] = lim * 8
            GUARD_US = g0 * 8
            try:
                ra = pair.run_orig(f, regs, a, ov, seed=seed, case=i)
                rb = pair.run_new(f, regs, a, ovn, seed=seed, case=i)
            finally:
                pair.opts['max_insns'] = lim
                GUARD_US = g0
        if WALL_HITS[0]:                # (once more: the machine paused, or a real runaway)
            WALL_HITS[0] = 0
            ra = pair.run_orig(f, regs, a, ov, seed=seed, case=i)
            rb = pair.run_new(f, regs, a, ovn, seed=seed, case=i)
        if WALL_HITS[0]:
            res['guard'] += 1
            continue
        if reach_rng and any(lo <= pc < hi for pc in (rb.get('read_pcs') or {}).values() for lo, hi in reach_rng):
            reached += 1
        for r_, side in ((ra, pair.orig), (rb, pair.new)):
            keep = {a: v for a, v in r_['writes'].items() if isinstance(a, int) and side.in_image(a)}
            pair._drop_noop_writes(r_, side)
            # a dword of the image's data with a byte changed stays whole (a code pointer's unchanged high bytes
            # would be dropped on one side only: the two images' initial values differ)
            for a, v in keep.items():
                if any((a & ~3) + i in r_['writes'] for i in range(4)):
                    r_['writes'][a] = v
        od = own_data(pair)
        # 'new_data': [(k, size)] our bookkeeping statics (written whatever the switches, read only with a fix on): their
        # writes, and the new-only reads of the statement that fills them, are not compared
        for k_op, size in opts.get('new_data', ()):        # (the k-th absolute operand of ours, its size: a
            y = pair.mem_operands(sym, 0x1000)[k_op]       # TU-static the map does not list)
            ext = y + size
            for a in [a for a in rb['writes'] if isinstance(a, int) and y <= a < ext]:
                del rb['writes'][a]
            lo_pc, hi_pc = _refs_span(pair, f[2], f[3], y, ext)
            pcs = rb.get('read_pcs') or {}
            lo_pc -= 0x18                   # (with the loads of the statement's first value)
            seen = {(pair.t.orig_to_new(q[0]) if isinstance(q[0], int) and pair.orig.in_image(q[0]) else q[0])
                    for q in ra['reads']}
            for k in [k for k in rb['reads'] if k[0] not in seen and lo_pc <= pcs.get(k, -1) <= hi_pc]:
                del rb['reads'][k]
        # 'new_writes': our own objects' statics (OWN_OBJECTS: the [Debug] StateDump frame counter, ...) our side writes
        # whatever the options: no counterpart in 1.4b, not compared
        for nm in opts.get('new_writes', ()):              # (a regex of the decorated name: anonymous-namespace
            y = pair.new.by_name[_sym_like(pair, nm)]       # hashes differ by build path)
            hi = next(h for lo, h in od if lo == y)
            for a in [a for a in rb['writes'] if isinstance(a, int) and y <= a < hi]:
                del rb['writes'][a]
        # 'new_reads': statics our code loads earlier than the original (codegen: a load hoisted above a test),
        # so it reads them in cases where the original returns first; a read only, not compared
        for nm in opts.get('new_reads', ()):        # (a name, or (name, offset))
            y = pair.new.by_name[nm] if isinstance(nm, str) else pair.new.by_name[nm[0]] + nm[1]
            for k in [k for k in rb['reads'] if k[0] == y and k not in ra['reads'] and
                      not any(pair.t.orig_to_new(q[0]) == y for q in ra['reads'] if isinstance(q[0], int))]:
                del rb['reads'][k]
        for k in [k for k in rb['reads'] if k[0] in sv or
                  (isinstance(k[0], int) and _in_ranges(k[0], od))]:
            del rb['reads'][k]
        normalize(pair, ra, rb, opts, base)
        diffs, _ = emucheck.compare(pair.t, ra, rb, ret, opts.get('ftol', 0.0))
        if diffs:
            res['different'] += 1
            if len(examples) < 3:
                examples.append('case %d: %s' % (i, ' | '.join(diffs)[:600]))
        elif ra['outcome'] == 'timeout':
            res['timeout'] += 1
        elif ra['outcome'] != 'return':
            res['fault'] += 1
        else:
            res['equal'] += 1
    GUARD_US = guard
    emucheck.MAX_ACCESSES = emucheck.MAX_PAGES = None
    pair.base_new = base_new
    pair.orig.image_bytes = base_orig
    emucheck.IMP_DATA.clear()
    emucheck.INTRINSICS.clear()
    emucheck.INTRINSICS.update(saved_intr)
    emucheck.RET_OF.clear()
    emucheck.RET_OF.update(saved_ret)
    emucheck.NULL_FAULT = saved_null
    # compared: the cases whose results were compared (equal or different); both faulted / both at the instruction
    # limit agree in outcome but compare no results.  A spec with no equal case, a guard stop, or an input both sides
    # stopped at a limit (its generated inputs need bounding: every input must run to its ret) fails.
    ok = (res['different'] == 0 and res['guard'] == 0 and res['equal'] > 0 and res['timeout'] == 0
          and (not reach_rng or reached > 0))
    text = '%d cases, %d compared: %d equal, %d different; %d both faulted, %d both timed out' % (
        len(cases), res['equal'] + res['different'], res['equal'], res['different'], res['fault'], res['timeout'])
    if res['guard']:
        text += '; guard fired in %d (a failure)' % res['guard']
    if res['timeout']:
        text += ' (a failure: inputs that never return)'
    if reach_rng:
        text += ', %s reached in %d' % ('/'.join(opts['reach']), reached)
    if examples:
        text += '\n       ' + '\n       '.join(examples)
    return ok, text


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--exe', help='our VC7.1 sh3.exe (build_exe.py)')
    ap.add_argument('--only', help='comma list of id prefixes (without sh3!)')
    ap.add_argument('--cases', type=int, default=8)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--vs2022', action='store_true')
    a = ap.parse_args(argv)
    if a.vs2022:
        log('run_fn_sh3b --vs2022: the emulator differential compares the VC7.1 build with the original; nothing to '
            'run for VS2022 (its equivalence with VC7.1 is src/tests/diff\'s run_diff)')
        return 0
    specs = sorted(EMU_SPECS.items())
    invs = [(k, 'invariant', v) for k, v in sorted(INVARIANTS.items())] + \
        [(k, 'test', v) for k, v in sorted(OWN_TESTS.items())]
    if a.only:
        keys = [k.strip() for k in a.only.split(',') if k.strip()]
        specs = [s for s in specs if any(s[0][4:].startswith(k) for k in keys)]
        invs = [s for s in invs if any(s[0][4:].startswith(k) for k in keys)]
    t0 = time.time()
    exe = build(a.exe)
    log('sh3.exe: %s (%.0f s)' % (exe, time.time() - t0))
    pair = t7emu.Pair('sh3exe', VANILLA_EXE, exe, dll_dirs=[os.path.dirname(exe)])
    pair.map_path = os.path.splitext(exe)[0] + '.map'
    leaves = install_leaf_imports(pair)
    log('leaf imports run for real (inline in our headers): %d' % len(leaves))
    pair.opts['max_insns'] = 50000
    failed = 0
    try:
        for fid, spec in specs:
            try:
                ok, text = differential(pair, fid, spec, a.cases, a.seed)
            except (SystemExit, Exception) as e:
                ok, text = False, 'setup / run: %s: %s' % (type(e).__name__, e)
            log('%s %-44s %s' % ('ok  ' if ok else 'FAIL', fid, text))
            failed += not ok
        for fid, kind, inv in invs:
            try:
                res = inv(pair, a.cases, a.seed)
            except (SystemExit, Exception) as e:
                res = [('setup / run: %s: %s' % (type(e).__name__, e), False)]
            if not res:
                res = [('no check ran', False)]
            for desc, ok in res:
                log('%s %-44s %s: %s' % ('ok  ' if ok else 'FAIL', fid, kind, desc))
                failed += not ok
    finally:
        pair.close()
    log('run_fn_sh3b: %d differentials, %d invariant / test sets, %d failed (%.0f s)' % (
        len(specs), len(invs), failed, time.time() - t0))
    return 1 if failed else 0


# ------------------------------------------------------------------ helpers of the invariants and tests
ZREGS = {'eax': 0, 'ecx': 0, 'edx': 0, 'ebx': 0, 'esi': 0, 'edi': 0, 'ebp': 0}
OBJ = t7emu.obj


def f32(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


def fbits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def u32(v):
    return struct.pack('<I', v & 0xffffffff)


def run_ours(pair, sym, args=(), ecx=0, ov=None, data=(), case=0, regs=None):
    """Our function alone (no original), every [Stability] / option static 0 unless `data` sets it:
    data = [(address, bytes)] written into our image for this run."""
    nva = pair.new.by_name[sym]
    f = (None, None, nva, pair.new.extent(nva))
    emucheck.FOLLOW_RANGES.clear()
    for r in own_ranges(pair):
        if r[0] != nva:
            emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append(r)
    pair.opts['fpcw'] = 0x027f
    pair.data = [(None, a, b) for a, b in data]
    try:
        regs = dict(ZREGS, ecx=ecx, **(regs or {}))
        args = list(args) + [0] * (12 - len(args))
        return pair.run_new(f, regs, args, ov or {}, case=case)
    finally:
        pair.data = ()


def run_orig(pair, ova, args=(), ecx=0, ov=None, case=0):
    emucheck.FOLLOW_RANGES.clear()
    pair.opts['fpcw'] = 0x027f
    regs = dict(ZREGS, ecx=ecx)
    args = list(args) + [0] * (12 - len(args))
    return pair._emulate(pair.orig, ova, pair.orig.extent(ova), regs, args, 1, case, ov or {})


def returned(r):
    return r['outcome'] == 'return'


def outside_writes(pair, r, side=None):
    """The bytes written outside the stack, without our own no-op writes."""
    pair._drop_noop_writes(r, side or pair.new)
    return r['writes']


def callee_names(r):
    return [sorted(c['callee'])[0] for c in r['calls']]


def st0(r):
    return r['st0']


def operand(pair, sym, k):
    """The k-th absolute memory operand of our function sym (an option static's address)."""
    return pair.mem_operands(sym)[k]


def noop_test(sym, args_list, what):
    """Off = 1.4b for a hook or debug entry of ours: with every option / switch static 0 (the state without the
    feature) the function returns without writing memory or calling anything."""
    def test(pair, ncases, seed):
        out = []
        for args in args_list:
            r = run_ours(pair, '?' + sym if not sym.startswith('?') else sym, args)
            w, c = outside_writes(pair, r), callee_names(r)
            out.append(('%s, args %s: returns, no write, no call' % (what, ['0x%x' % x for x in args]),
                        returned(r) and not w and not c))
        return out
    return test


def identity_test(sym, values, what):
    """Off = 1.4b for a float hook of ours: with the feature off it returns its vanilla argument, bit for bit."""
    def test(pair, ncases, seed):
        out = []
        for v in values:
            r = run_ours(pair, sym, [fbits(v)])
            out.append(('%s: f(%r) = %r' % (what, v, st0(r)), returned(r) and f32(st0(r)) == f32(v)
                        and not outside_writes(pair, r)))
        return out
    return test


OWN_TESTS = {}


# -- community-patch hooks (cp::hooks): off = the vanilla value
def _t_watch_officer_range(pair, ncases, seed):
    sym = '?WatchOfficerRange@hooks@cp@@YAMM_N@Z'
    opt = operand(pair, sym, 0)        # g_cp.hsie.woRangeInaccuracy
    out = []
    for h in (12.0, 43.0, 131.5, 0.0):
        for km in (0, 1):
            r = run_ours(pair, sym, [fbits(h), km])
            want = h * f32(0.1) if km else h * 100.0
            out.append(('option off: (%g, %s) = %r (1.4b: hundreds x 0.1f km / x 100 m)' % (h, bool(km), st0(r)),
                        returned(r) and st0(r) == want))
    for h, want in ((45.0, 0.0), (250.0, 50.0)):
        r = run_ours(pair, sym, [fbits(h), 1], data=[(opt, b'\1')])
        out.append(('option on: (%g, km) = %r: hsie::WatchOfficerRangeOf (H.sie rounding, as test_cp_hsie_sensors '
                    'TestRanges)' % (h, st0(r)), returned(r) and st0(r) == want))
    return out


def _t_mouse_scale(pair, ncases, seed):
    sym = '?MouseScale@hooks@cp@@YAMM@Z'
    opt = operand(pair, sym, 0)        # g_cp.tycho.mouseSlowdown
    v = 1.0 / 600.0
    out = []
    for n, want in ((0.0, f32(v)), (1.0, f32(v)), (0.5, f32(v)), (2.0, f32(v) / 2.0), (4.0, f32(v) / 4.0)):
        r = run_ours(pair, sym, [fbits(v)], data=[(opt, struct.pack('<f', n))])
        out.append(('mouse_slowdown %g: %r (vanilla / n above 1, else vanilla)' % (n, st0(r)),
                    returned(r) and st0(r) == want))
    return out


def _t_sensor_night_fog(pair, ncases, seed):
    sym = '?SensorNightFog@hooks@cp@@YAMM@Z'
    out = []
    for v in (0.0, 1500.0, 12345.5, 30000.0):
        r = run_ours(pair, sym, [fbits(v)])
        out.append(('night_vision off (NightFogFactor run, 1.0): fog end %g unchanged' % v,
                    returned(r) and f32(st0(r)) == f32(v) and not callee_names(r)))
    return out


OWN_TESTS.update({
    'sh3!cp::hooks::WatchOfficerRange': _t_watch_officer_range,
    'sh3!cp::hooks::MouseScale': _t_mouse_scale,
    'sh3!cp::hooks::SensorNightFog': _t_sensor_night_fog,
    'sh3!cp::hooks::HsieDieselDamage': noop_test('HsieDieselDamage@hooks@cp@@YAXXZ', [[]],
                                                 'hsie.diesel_damage off'),
    'sh3!cp::hooks::StieblerCmdSceneFrame': noop_test('StieblerCmdSceneFrame@hooks@cp@@YAXM@Z',
                                                      [[fbits(1.0)], [fbits(60.0)]], 'stiebler.surrender off'),
    'sh3!cp::hooks::SurrenderPatrolReport': noop_test('SurrenderPatrolReport@hooks@cp@@YAXPAD@Z',
                                                      [[OBJ(0)], [0]], 'stiebler.surrender off'),
})


# -- the BdU-answer tests of H.sie's radio (CPHsieRadio.cpp, anonymous namespace)
def _sym_like(pair, pat):
    return next(n for n in pair.new.by_name if re.match(pat, n))


def _t_fuel_low(pair, ncases, seed):
    sym = _sym_like(pair, r'\?FuelLow@\?A0x[0-9a-f]+@@YA_NXZ$')
    dials = operand(pair, sym, 0)      # g_pGuiDials
    out = []
    r = run_ours(pair, sym)
    out.append(('no g_pGuiDials: not low', returned(r) and r['regs']['eax'] & 0xff == 0))
    sub = OBJ(1)
    for left, cap, want in ((99.9, 300.0, 1), (100.0, 300.0, 0), (0.0, 300.0, 1), (299.0, 300.0, 0),
                            (float('nan'), 300.0, 1), (5.0, 0.0, 0)):
        ov = {OBJ(0) + 4: u32(sub), sub + 0x358: struct.pack('<dd', cap, left)}
        r = run_ours(pair, sym, ov=ov, data=[(dials, u32(OBJ(0)))])
        out.append(('fuel %g of %g: low = %d (below 1/3 of the tank or NaN)' % (left, cap, want),
                    returned(r) and r['regs']['eax'] & 0xff == want))
    ov = {OBJ(0) + 4: u32(0)}
    r = run_ours(pair, sym, ov=ov, data=[(dials, u32(OBJ(0)))])
    out.append(('no boat: not low', returned(r) and r['regs']['eax'] & 0xff == 0))
    return out


def _t_hull_low(pair, ncases, seed):
    sym = _sym_like(pair, r'\?HullLow@\?A0x[0-9a-f]+@@YA_NPAX@Z$')
    out = []
    r = run_ours(pair, sym, [0])
    out.append(('no sim: not low', returned(r) and r['regs']['eax'] & 0xff == 0))
    r = run_ours(pair, sym, [OBJ(0)], ov={OBJ(0) + 0x7f8: u32(0)})
    out.append(('no player unit: not low', returned(r) and r['regs']['eax'] & 0xff == 0))
    hull = OBJ(2)
    find = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
    for maxhp, hp, want in ((40.0, 100.0, 1), (50.0, 100.0, 0), (100.0, 100.0, 0), (1.0, 0.0, 0)):
        emucheck.RET_OF[find] = hull
        try:
            r = run_ours(pair, sym, [OBJ(0)], ov={OBJ(0) + 0x7f8: u32(OBJ(1)), hull + 0xb4: struct.pack('<ff', hp, maxhp)})
        finally:
            emucheck.RET_OF.pop(find, None)
        out.append(('hull value %g / %g: low = %d (the ratio below 0.5, NaN low)' % (maxhp, hp, want),
                    returned(r) and r['regs']['eax'] & 0xff == want))
    emucheck.RET_OF[find] = 0
    try:
        r = run_ours(pair, sym, [OBJ(0)], ov={OBJ(0) + 0x7f8: u32(OBJ(1))})
    finally:
        emucheck.RET_OF.pop(find, None)
    out.append(('no hull controller: not low', returned(r) and r['regs']['eax'] & 0xff == 0))
    return out


OWN_TESTS.update({'sh3!{anon}::FuelLow': _t_fuel_low, 'sh3!{anon}::HullLow': _t_hull_low})


# -- the modernization's hooks (Modernization.cpp): unconfigured (the image's zero statics) = 1.4b
OWN_TESTS.update({
    'sh3!Mod_MenuIniW': identity_test('?Mod_MenuIniW@@YAMM@Z', (1024.0, 800.0, 1920.0), 'unconfigured'),
    'sh3!Mod_MenuIniH': identity_test('?Mod_MenuIniH@@YAMM@Z', (768.0, 600.0, 1080.0), 'unconfigured'),
    'sh3!Mod_UiNative': noop_test('Mod_UiNative@@YAXPAX@Z', [[OBJ(0)], [0]], 'not started'),
    'sh3!Mod_ViewEnterLayout': noop_test('Mod_ViewEnterLayout@@YAXPAX@Z', [[OBJ(0)], [0]], 'no view active'),
    'sh3!Mod_AfterDevice': noop_test('Mod_AfterDevice@@YAXPAUHWND__@@@Z', [[OBJ(0)], [0]], 'not configured'),
})


def _t_render_target_aspect(pair, ncases, seed):
    r = run_ours(pair, '?Mod_RenderTargetAspect@@YAMXZ')
    return [('no view active: 1.0 (the vanilla aspect factor)', returned(r) and st0(r) == 1.0)]


OWN_TESTS['sh3!Mod_RenderTargetAspect'] = _t_render_target_aspect


# -- helpers of our stability fixes and the StateDump switch
def _t_port_renown(pair, ncases, seed):
    sym = '?StabPortRenown@@YAHM@Z'
    out = []
    for v, want in ((2.4, 2), (2.5, 3), (-2.5, -3), (-2.4, -2), (0.0, 0), (123456.7, 123457), (float('nan'), 0),
                    (2e9, 0), (-2e9, 0), (float('inf'), 0)):
        r = run_ours(pair, sym, [fbits(v)])
        got = struct.unpack('<i', u32(r['regs']['eax']))[0]
        out.append(('renown %r -> %d (half away from zero; outside +-1e9 / NaN: 0)' % (v, want),
                    returned(r) and got == want))
    return out


def _t_crash_dive_refused(pair, ncases, seed):
    r = run_ours(pair, '?StabCrashDiveRefused@@YA_NXZ')
    return [('no g_pSubWeapon: false (no boat: the dive alarm as 1.4b)', returned(r) and r['regs']['eax'] & 0xff == 0)]


OWN_TESTS.update({
    'sh3!StabPortRenown': _t_port_renown,
    'sh3!StabCrashDiveRefused': _t_crash_dive_refused,
    'sh3!StateDumpScene': noop_test('StateDumpScene@@YAXPAXM@Z', [[OBJ(0), fbits(0.04)], [0, fbits(1.0)]],
                                    'StateDump off ([Debug] StateDump unset)'),
})


# -- crew helpers of CPageBarracks (PageBarracks.cpp; no function of their own in 1.4b)
def _career_ov(career):
    """g_pGame -> +0xd8 (the sim) -> +0x83c (the career block) = career."""
    return {OBJ(5) + 0xd8: u32(OBJ(6)), OBJ(6) + 0x83c: u32(career)}


def _t_medal_hp_bonus(pair, ncases, seed):
    sym = '?MedalHpBonus@@YAMABUSCrewRec@@@Z'
    game = pair.new.by_name['?g_pGame@@3PAVCGame@@A']
    rec, career = OBJ(0), OBJ(7)
    out = []
    for m1, m6, want in ((1, 6, 0.5 + 0.25), (1, 0, 0.5), (0, 6, 0.25), (0, 0, 0.0), (2, 5, 0.0)):
        ov = dict(_career_ov(career))
        ov.update({rec + 0x80: u32(m1), rec + 0x94: u32(m6), career + 0x1d9930: struct.pack('<ff', 0.25, 0.5)})
        r = run_ours(pair, sym, [rec], ov=ov, data=[(game, u32(OBJ(5)))])
        out.append(('medal list[1] = %d, list[6] = %d: bonus %g (m_hpStep1stClass for the first, m_hpStep for the '
                    'second, SH3A-54)' % (m1, m6, want), returned(r) and st0(r) == want))
    return out


def _t_clamp_fatigue(pair, ncases, seed):
    sym = '?ClampFatigue@@YAXPAUSCrewRec@@@Z'
    table, game = pair.new.by_name['?g_crewFatigueMax@@3PAMA'], pair.new.by_name['?g_pGame@@3PAVCGame@@A']
    rec, career = OBJ(0), OBJ(7)
    rng = random.Random(seed)
    out = []
    bad = 0
    n = max(ncases, 40)
    for i in range(n):
        grade = rng.randint(0, 3)
        mx = f32(rng.uniform(0.2, 2.0))
        dec = f32(rng.uniform(0.0, 0.5))
        fat = f32(rng.uniform(0.0, 2.5))
        i8, i2, i3 = rng.choice((8, 0)), rng.choice((2, 0, 0, 0)), rng.choice((3, 0, 0, 0))
        ov = dict(_career_ov(career))
        ov.update({rec + 0x48: u32(grade), rec + 0x54: struct.pack('<f', fat), rec + 0x84: u32(i2),
                   rec + 0x88: u32(i3), rec + 0x9c: u32(i8), career + 0x1d9910: struct.pack('<f', dec)})
        r = run_ours(pair, sym, [rec], ov=ov, data=[(game, u32(OBJ(5))), (table + 4 * grade, struct.pack('<f', mx))],
                     case=i)
        hi = mx * (1.0 - dec) if i8 == 8 else mx
        want = fat
        if i2 == 2 or i3 == 3:
            want, hi = 0.0, 0.0
        if want > hi:
            want = f32(hi)
        got = t7emu.wfloat(r, rec + 0x54)
        if got is None:
            got = fat
        bad += not (returned(r) and got == want)
    out.append(('%d records: fatigue clamped to the grade maximum (x (1 - m_decreaseFatigueMax) with list[8] == 8), '
                '0 with list[2] == 2 or list[3] == 3, else unchanged; %d wrong' % (n, bad), bad == 0))
    return out


OWN_TESTS.update({'sh3!MedalHpBonus': _t_medal_hp_bonus, 'sh3!ClampFatigue': _t_clamp_fatigue})


def _t_can_attack_stab(pair, ncases, seed):
    """MIS-77's CanAttackStab(u) (the fixes on) against 1.4b's CAttackTask::CanAttack (0x4c1480, this->m_pOwner
    (+4) ->m_pHandler (+0x118) ->m_sub (+0x84) = u) on the same generated submarine (m_nRecs +0x324 = 1..6, the
    record array +0x320, m_Motors.m_pPropDamage +0x37c, the rudders +0x2d4 / +0x2d8; every pointer valid): the
    same answer.  Then the fix's own cases: m_nRecs 0 (1.4b: 1/0 -> NaN, every test false -> attack allowed) and a
    record without a propeller damage pointer (1.4b reads through 0) both allow the attack without a fault."""
    sym = '?CanAttackStab@@YA_NPAVunit_Submarine@@@Z'      # (a static function: VC passes u in edx)
    this, owner, handler, u = OBJ(0), OBJ(1), OBJ(2), OBJ(3)
    chain = {this + 4: u32(owner), owner + 0x118: u32(handler), handler + 0x84: u32(u)}
    out = []
    n = max(ncases, 24)
    same, allowed = 0, 0
    for i in range(n):
        ov = dict(chain)
        ov[u + 0x324] = u32(1 + i % 6)
        ro = run_orig(pair, 0x4c1480, ecx=this, ov=ov, case=i)
        rn = run_ours(pair, sym, ov=ov, case=i, regs={'edx': u})
        if returned(ro) and returned(rn) and (ro['regs']['eax'] & 0xff) == (rn['regs']['eax'] & 0xff):
            same += 1
            allowed += ro['regs']['eax'] & 0xff
    out.append(('%d generated submarines (1..6 propellers): CanAttackStab = 1.4b CanAttack in %d (attack allowed in '
                '%d)' % (n, same, allowed), same == n and 0 < allowed < n))
    ov = dict(chain)
    ov[u + 0x324] = u32(0)
    rn = run_ours(pair, sym, ov=ov, regs={'edx': u})
    ro = run_orig(pair, 0x4c1480, ecx=this, ov=ov)
    out.append(('m_nRecs 0: allowed (1.4b %s, al %d)' % (ro['outcome'], ro['regs']['eax'] & 0xff),
                returned(rn) and rn['regs']['eax'] & 0xff == 1 and returned(ro) and ro['regs']['eax'] & 0xff == 1))
    ov = dict(chain)
    ov[u + 0x324] = u32(1)
    ov[OBJ(4)] = u32(0)                                 # m_pPropDamage[0] = 0
    ov[u + 0x37c] = u32(OBJ(4))
    rn = run_ours(pair, sym, ov=ov, regs={'edx': u})
    out.append(('a record without its propeller damage pointer: skipped, returns', returned(rn)))
    return out


OWN_TESTS.update({'sh3!CanAttackStab': _t_can_attack_stab})


def _dump_lines(pair, r):
    """The [Debug] StateDump lines a run of ours printed (fprintf / fputc are stubs: read from their arguments):
    [(key suffix, format, [values])], and the characters of each quoted string (Esc: fputc, the escape fprintf)."""
    out, suffix, text = [], None, None
    for c in r['calls']:
        n = sorted(c['callee'])[0]
        st = c.get('stack') or c['args']
        if n.endswith('!_snprintf') and len(st) > 4 and st[1] == 0xff:       # K(prefix, name): name is the 5th
            suffix = (_cstr(pair.new, st[4]) or b'').decode('latin-1')
        elif n.endswith('!fprintf') and len(st) > 1:
            fmt = (_cstr(pair.new, st[1]) or b'').decode('latin-1')
            if fmt == '\\%c' and text is not None:
                text += '\\' + chr(st[2] & 0xff)
            else:
                out.append([suffix, fmt, list(st[3:6])])
                text = '' if fmt == '%s s ' else None
        elif n.endswith('!fputc') and st:
            ch = chr(st[0] & 0xff)
            if text is not None:
                if ch == '\n':
                    out[-1][2] = text[1:-1]         # (without the quotes)
                    text = None
                else:
                    text += ch
    return out


def _t_dump_unit(pair, ncases, seed):
    """[Debug] StateDump's unit writer DumpUnit::operator()(u, kind, a, b) (our tool, no counterpart in 1.4b): the
    key prefix kind + a (+ '.' b when b >= 0); a missing unit writes 'present' false only; a unit writes its name /
    class / country quoted and escaped, type, side, commander, player (u == this->player), flags, spawned, in3d,
    grouped, waypoint, rec.x (double) and rec.y (float) bits from the record's fields, and 'obj' false then stops
    when the unit has no 3d object."""
    sym = _sym_like(pair, r'\?\?RDumpUnit@\?A0x[0-9a-f]+@@QAEXPB(X|VCUnit@@)PBDHH@Z$')   # (the namespace hash: per build; u was a
    # const void * before C12 phase 2, a const CUnit * since)
    this, u, kind, s = OBJ(0), OBJ(1), OBJ(2), OBJ(3)
    out = []
    r = run_ours(pair, sym, [0, kind, 5, 0xffffffff], ecx=this, ov={this: u32(u), kind: b'L\0'})
    pre = [c for c in r['calls'] if sorted(c['callee'])[0].endswith('!_snprintf')][:1]
    st = (pre[0].get('stack') or pre[0]['args']) if pre else []
    lines = _dump_lines(pair, r)
    out.append(('no unit (L, 5, -1): prefix "%%s%%d" of L / 5, one line %s' % lines,
                returned(r) and len(st) > 4 and _cstr(pair.new, st[2]) == b'%s%d' and st[3] == kind and st[4] == 5 and
                lines == [['present', '%s b %d\n', lines[0][2] if lines else None]] and lines[0][2][0] == 0))
    r = run_ours(pair, sym, [0, kind, 5, 2], ecx=this, ov={this: u32(u), kind: b'L\0'})
    pre = [c for c in r['calls'] if sorted(c['callee'])[0].endswith('!_snprintf')][:1]
    st = (pre[0].get('stack') or pre[0]['args']) if pre else []
    out.append(('b = 2: prefix "%s%d.%d" of L / 5 / 2',
                returned(r) and len(st) > 5 and _cstr(pair.new, st[2]) == b'%s%d.%d' and st[4] == 5 and st[5] == 2))
    ov = {u + 0x4c: u32(7), u + 0x5c: u32(2), u + 0x60: u32(-3), u + 0xc0: u32(0xdeadbeef), u + 0x48: b'\x01',
          u + 0xb6: b'\x00', u + 0xbc: u32(0), kind: b'L\0', u + 0x74: u32(0), u + 0x34: u32(4),
          u + 0x08: struct.pack('<d', 1234.5), u + 0x18: struct.pack('<f', 1.5),
          u + 0x58: u32(s), u + 0x54: u32(s + 0x10), u + 0x50: u32(s + 0x20),
          s: b'U-47\0', s + 0x10: b'VIIB\0', s + 0x20: b'DE"\0'}
    for player in (u, OBJ(5)):
        r = run_ours(pair, sym, [u, kind, 5, 0xffffffff], ecx=this, ov={**ov, this: u32(player)})
        lines = _dump_lines(pair, r)
        got = {k: (f, v) for k, f, v in lines}
        keys = [k for k, f, v in lines]
        want = ['name', 'class', 'country', 'type', 'side', 'commander', 'player', 'flags', 'spawned', 'in3d',
                'grouped', 'waypoints', 'waypoint', 'rec.x', 'rec.z', 'rec.y', 'rec.heading', 'rec.speed', 'obj']
        val = lambda k: got.get(k, ('', [None]))[1]
        ok = (returned(r) and keys == want and val('name') == 'U-47' and val('class') == 'VIIB' and
              val('country') == 'DE\\"' and val('type')[0] == 7 and val('side')[0] == 2 and
              val('commander')[0] == 0xfffffffd and val('player')[0] == (1 if player == u else 0) and
              val('flags')[0] == 0xdeadbeef and val('spawned')[0] == 1 and val('in3d')[0] == 0 and
              val('grouped')[0] == 0 and val('waypoint')[0] == 4 and
              struct.pack('<II', *val('rec.x')[:2]) == struct.pack('<d', 1234.5) and
              val('rec.y')[2] == 0x3fc00000 and val('obj')[0] == 0 and
              got['type'][0] == '%s i %ld\n' and got['flags'][0] == '%s u 0x%08lx\n')
        out.append(('a unit without a 3d object (player %s): %d lines, fields as set, the quote escaped' %
                    ('it' if player == u else 'another', len(lines)), ok))
    return out


OWN_TESTS.update({'sh3!{anon}::DumpUnit::operator()': _t_dump_unit})


# ------------------------------------------------------------------ invariants
INVARIANTS = {}


if __name__ == '__main__':
    sys.exit(main())
