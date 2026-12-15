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


GUARD_US = 3000000
WALL_HITS = [0]          # runs stopped by the guard (not by --max-insns): such a case is not compared


def _guard_emu_start():
    """A wall-clock guard on each emulation (GUARD_US): a `rep stos` / `rep movs` with a generated count of ~1e9 is one
    instruction for emucheck's --max-insns, and maps and writes gigabytes; a loop over generated memory maps a page
    per step.  Where the guard stops a run, the time decided the outcome, not the code: the case is not compared
    (counted as `stopped`); the deterministic limit is --max-insns."""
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
EMU_SPECS = {
    'sh3!CPageNetSync::IsOutOfRangeA': ('?IsOutOfRangeA@CPageNetSync@@QAE_NXZ', '', '', {}),
    'sh3!CPageNetSync::IsOutOfRangeB': ('?IsOutOfRangeB@CPageNetSync@@QAE_NXZ', '', '', {}),
    'sh3!CPagePatrolHist::Message': ('?Message@CPagePatrolHist@@UAEHHII@Z', '', '', {}),
    'sh3!CPagePersFiles::Message': ('?Message@CPagePersFiles@@UAEHHII@Z', '', '', {}),
    'sh3!CPageRadioMessages::Message': ('?Message@CPageRadioMessages@@UAEHHII@Z', '', '', {}),
    'sh3!CPageRecognitionManual::LayoutCompartments': ('?LayoutCompartments@CPageRecognitionManual@@QAEXPAVCIniFile@@@Z', '', '', {}),
    'sh3!CPageRecognitionManual::Message': ('?Message@CPageRecognitionManual@@UAEHHII@Z', '', '', {}),
    'sh3!CPageReplay::Message': ('?Message@CPageReplay@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSelMission::Message': ('?Message@CPageSelMission@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSetPlayerName::Message': ('?Message@CPageSetPlayerName@@UAEHHII@Z', '', '', {}),
    'sh3!CPageSettingsMenu::Message': ('?Message@CPageSettingsMenu@@UAEHHII@Z', '', '', {}),
    'sh3!CPageShell::Action': ('?Action@CPageShell@@UAEXM@Z', '', '', {}),
    'sh3!CPageSingleMission::Message': ('?Message@CPageSingleMission@@UAEHHII@Z', '', '', {}),
    'sh3!CPageTorpedo::FormatReloadTime': ('?FormatReloadTime@CPageTorpedo@@QAEXMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HitReserveAt': ('?HitReserveAt@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HitSlot': ('?HitSlot@CPageTorpedo@@QAEHMMHH_N@Z', '', '', {}),
    'sh3!CPageTorpedo::HitSlotAt': ('?HitSlotAt@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HitTube': ('?HitTube@CPageTorpedo@@QAE_NMM@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitReserve': ('?HomeHitReserve@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitSlot': ('?HomeHitSlot@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitTube': ('?HomeHitTube@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::HomeHitTubeAft': ('?HomeHitTubeAft@CPageTorpedo@@QAEHMMHH@Z', '', '', {}),
    'sh3!CPageTorpedo::Message': ('?Message@CPageTorpedo@@UAEHHII@Z', '', '', {}),
    'sh3!CPageTorpedo::ReturnSlot': ('?ReturnSlot@CPageTorpedo@@QAEXXZ', '', '', {}),
    'sh3!CPageTorpedo::ShowDragAt': ('?ShowDragAt@CPageTorpedo@@QAEXHPAVMenuItem@@@Z', '', '', {}),
    'sh3!CPageTransfer::Message': ('?Message@CPageTransfer@@UAEHHII@Z', '', '', {}),
    'sh3!CPageUZO::Action': ('?Action@CPageUZO@@UAEXM@Z', '', '', {}),
    'sh3!CPageUZO::SaveScrollOrigin': ('?SaveScrollOrigin@CPageUZO@@UAEXXZ', '', '', {}),
    'sh3!CPageUboat::DrawSlots': ('?DrawSlots@CPageUboat@@QAEXPAX@Z', '', '', {}),
    'sh3!CPageUboat::InstallGun': ('?InstallGun@CPageUboat@@QAEXXZ', '', '', {}),
    'sh3!CPageUboat::Message': ('?Message@CPageUboat@@UAEHHII@Z', '', '', {}),
    'sh3!CPageUboatAces::Message': ('?Message@CPageUboatAces@@UAEHHII@Z', '', '', {}),
    'sh3!CPageUboatUpgr::Message': ('?Message@CPageUboatUpgr@@UAEHHII@Z', '', '', {}),
    'sh3!CPeriscopeKeys::Action': ('?Action@CPeriscopeKeys@@QAEXM@Z', '', '', {}),
    'sh3!CPeriscopeKeys::IsActive': ('?IsActive@CPeriscopeKeys@@QAE_NXZ', '', '', {}),
    'sh3!CPeriscopeKeys::SaveScrollOrigin': ('?SaveScrollOrigin@CPeriscopeKeys@@QAEXXZ', '', '', {}),
    'sh3!CPeriscopePage::DrawBack': ('?DrawBack@CPeriscopePage@@UAEXPAX@Z', '', '', {}),
    'sh3!CPeriscopePage::OnButton': ('?OnButton@CPeriscopePage@@QAEXI@Z', '', '', {}),
    'sh3!CPeriscopeView::CanZoomOut': ('?CanZoomOut@CPeriscopeView@@QAE_NXZ', '', '', {}),
    'sh3!CPeriscopeView::DrawCompass': ('?DrawCompass@CPeriscopeView@@QAEXPAXMPAUQuat@@@Z', '', '', {}),
    'sh3!CPeriscopeView::DrawTargetMarker': ('?DrawTargetMarker@CPeriscopeView@@QAEXPAX@Z', '', '', {}),
    'sh3!CPeriscopeView::UpdateDisplay': ('?UpdateDisplay@CPeriscopeView@@QAEXM_N@Z', '', '', {}),
    'sh3!CRadarStation::DetectContact': ('?DetectContact@CRadarStation@@QAE_NPAVCSensorData@@PAUsController@@PAUsUnitContact@@PAVCUnit@@PAM4@Z', '', '', {'ova': 0x004c07a0}),
    'sh3!CRadioMessageList::Update': ('?Update@CRadioMessageList@@QAEXHHJJ@Z', '', '', {}),
    'sh3!CSeaFoam::Update': ('?Update@CSeaFoam@@QAEXPAUsGeometry@@M_NM@Z', '', '', {'ova': 0x00505240}),
    'sh3!CSeaWaves::Gauss': ('?Gauss@CSeaWaves@@QAEMXZ', '', '', {}),
    'sh3!CSunHalo::Render': ('?Render@CSunHalo@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CSunHalo::Update': ('?Update@CSunHalo@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CTDC::SelectTubeKey': ('?SelectTubeKey@CTDC@@QAEXH@Z', '', '', {}),
    'sh3!CTerrain::IsFlat': ('?IsFlat@CTerrain@@QAE_NHHHM@Z', '', '', {}),
    'sh3!CTerrainMap::ReadRaw': ('?ReadRaw@CTerrainMap@@QAE_NPADHHHHHHHPAH1@Z', '', '', {}),
    'sh3!CTerrainPal::Update': ('?Update@CTerrainPal@@QAEXMMMMMM@Z', '', '', {}),
    'sh3!CTerrainSector::AddForestObjects': ('?AddForestObjects@CTerrainSector@@QAEXXZ', '', '', {}),
    'sh3!CTerrainSector::PlaceLocations': ('?PlaceLocations@CTerrainSector@@QAEXXZ', '', '', {}),
    'sh3!CTerrainSector::UpdateHeights': ('?UpdateHeights@CTerrainSector@@QAEXH@Z', '', '', {}),
    'sh3!CTerrainSector::UpdateNormals': ('?UpdateNormals@CTerrainSector@@QAEXH@Z', '', '', {}),
    'sh3!CTerrainTiles::AddPolarIce': ('?AddPolarIce@CTerrainTiles@@QAEXPAUCTerrainTile@@@Z', '', '', {}),
    'sh3!CTerrainTiles::GetHeight': ('?GetHeight@CTerrainTiles@@UAEMNN@Z', '', '', {}),
    'sh3!CTerrainTypes::GetType': ('?GetType@CTerrainTypes@@QAEEHH@Z', '', '', {}),
    'sh3!CTextCursor::ParseTag': ('?ParseTag@CTextCursor@@QAEHXZ', '', '', {}),
    'sh3!CThickLine::Continue': ('?Continue@CThickLine@@QAEPAPAUsPoint@@MMM@Z', '', '', {}),
    'sh3!CThickLine::Init': ('?Init@CThickLine@@QAEXMMMMMM@Z', '', '', {}),
    'sh3!CThickLine::Segment': ('?Segment@CThickLine@@QAEPAPAUsPoint@@MMMMMM@Z', '', '', {}),
    'sh3!CTimer::GetSeconds': ('?GetSeconds@CTimer@@UAEMH@Z', '', '', {}),
    'sh3!CUboatStateAction::Execute': ('?Execute@CUboatStateAction@@UAE_NPAXPAD@Z', '', '', {}),
    'sh3!CUboatStateAction::IsBaseFar': ('?IsBaseFar@CUboatStateAction@@QAE_NN@Z', '', '', {}),
    'sh3!CUnitPicker::DrawName': ('?DrawName@CUnitPicker@@QAEXPAXMMMM@Z', '', '', {}),
    'sh3!CUnitPicker::Update': ('?Update@CUnitPicker@@QAEXM@Z', '', '', {}),
    'sh3!CWaterObject::ComputeHorizon': ('?ComputeHorizon@CWaterObject@@QAEXPAUsCamera@@@Z', '', '', {}),
    'sh3!CWaterObject::GetHeight': ('?GetHeight@CWaterObject@@UAEMMM@Z', '', '', {}),
    'sh3!CameraCmd::DoCommand': ('?DoCommand@CameraCmd@@QAEHHH@Z', '', '', {}),
    'sh3!CameraCmd::SendZoomed': ('?SendZoomed@CameraCmd@@QAEHIII@Z', '', '', {}),
    'sh3!CanAAGunsAim': ('?CanAAGunsAim@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z', '', '', {'ova': 0x004c3190}),
    'sh3!CanDeckGunsAim': ('?CanDeckGunsAim@@YA_NPAUsUnitContact@@PAVCGunCrewTask@@@Z', '', '', {'ova': 0x004c2f20}),
    'sh3!ContactSample::GetRenderPos': ('?GetRenderPos@ContactSample@@QAEXPAM@Z', '', '', {}),
    'sh3!CreateMenuButtonRow': ('?CreateMenuButtonRow@@YAMPAVMenuItem@@HPAPAV1@IHMMMMMM@Z', '', '', {}),
    'sh3!DialExp': ('?DialExp@@YAMMM@Z', '', '', {}),
    'sh3!DialLog': ('?DialLog@@YAMMM@Z', '', '', {}),
    'sh3!DrawBitmapNineSlice': ('?DrawBitmapNineSlice@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawBitmapOpening': ('?DrawBitmapOpening@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMMM@Z', '', '', {}),
    'sh3!DrawBitmapThreeSlice': ('?DrawBitmapThreeSlice@@YAXPAUsCamera@@PAUsMaterial@@MMMMMMMMPAM@Z', '', '', {}),
    'sh3!DrawClock': ('?DrawClock@@YAXPAUsCamera@@HMMII@Z', '', '', {}),
    'sh3!DrawDial': ('?DrawDial@@YAXPAUsCamera@@PAVMenuItem@@MMM@Z', '', '', {}),
    'sh3!DrawGridLine': ('?DrawGridLine@@YAXMMMM@Z', '', '', {}),
    'sh3!DrawLabel': ('?DrawLabel@@YAXPAUsCamera@@PADMMII@Z', '', '', {}),
    'sh3!DrawLogText': ('?DrawLogText@@YAXPAXHHPAVMenuItem@@PAVCLogText@@PAD@Z', '', '', {'ova': 0x004498c0}),
    'sh3!DrawMenuBitmap': ('?DrawMenuBitmap@@YAXPAUsCamera@@PAUsMaterial@@IMMMMMMMMMMPAMM@Z', '', '', {}),
    'sh3!EditLocations': ('?EditLocations@@YA_NPAUsCamera@@PAVCTerrainSector@@@Z', '', '', {}),
    'sh3!ElevationTo': ('?ElevationTo@@YAMPAVCEarthCoords@@M0@Z', '', '', {}),
    'sh3!FindContactInSector': ('?FindContactInSector@@YA_NPAUsRefTarget@@MMM@Z', '', '', {}),
    'sh3!FindNearbyBase': ('?FindNearbyBase@@YAPAVCUnit@@PAV1@PAVCMission@@HHM@Z', '', '', {'ova': 0x00444ca0}),
    'sh3!FindStep': ('?FindStep@@YAHMPAVCSubmarine@@@Z', '', '', {'ova': 0x004b8400}),
    'sh3!GetCompassName': ('?GetCompassName@@YAPADM@Z', '', '', {}),
    'sh3!GetDieselMaxSpeed': ('?GetDieselMaxSpeed@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b7fb0}),
    'sh3!GetMapSquare': ('?GetMapSquare@@YAXNNPAH000PAM1@Z', '', '', {}),
    'sh3!GetMotorMaxSpeed': ('?GetMotorMaxSpeed@@YAMPAVunit_Submarine@@@Z', '', '', {'ova': 0x004b7fe0}),
    'sh3!GetPlayerPos': ('?GetPlayerPos@@YAXPAVCGameSim@@PAH1@Z', '', '', {}),
    'sh3!GetSideColor': ('?GetSideColor@@YAPAUSMapColor@@HM@Z', '', '', {}),
    'sh3!GetSpeedKnots': ('?GetSpeedKnots@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b7f90}),
    'sh3!GetUnitColor': ('?GetUnitColor@@YAPAUSMapColor@@HM@Z', '', '', {}),
    'sh3!GetUnitDepth': ('?GetUnitDepth@@YAMPAVunit_Ship@@@Z', '', '', {'ova': 0x004b8010}),
    'sh3!IsAngleBetween': ('?IsAngleBetween@@YA_NMMM@Z', '', '', {}),
    'sh3!IsBowAspect': ('?IsBowAspect@@YA_NPAVCEarthCoords@@PAM0M@Z', '', '', {}),
    'sh3!IsPlayerHullAboveWater': ('?IsPlayerHullAboveWater@@YA_NXZ', '', '', {'ova': 0x0043deb0}),
    'sh3!IsSternAspect': ('?IsSternAspect@@YA_NPAVCEarthCoords@@PAM0M@Z', '', '', {}),
    'sh3!KeyCmd::Update': ('?Update@KeyCmd@@UAEXXZ', '', '', {}),
    'sh3!LerpVector': ('?LerpVector@@YAXPAM00M@Z', '', '', {}),
    'sh3!MenuButton::Draw': ('?Draw@MenuButton@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuGroup::IsMouseInside': ('?IsMouseInside@MenuGroup@@QAE_NXZ', '', '', {}),
    'sh3!MenuGroup::UpdateScroll': ('?UpdateScroll@MenuGroup@@QAEXM@Z', '', '', {}),
    'sh3!MenuHorizListBox::Action': ('?Action@MenuHorizListBox@@UAEXM@Z', '', '', {}),
    'sh3!MenuHorizListBox::Draw': ('?Draw@MenuHorizListBox@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuItem::GetAbsPos': ('?GetAbsPos@MenuItem@@UAEXPAM0@Z', '', '', {}),
    'sh3!MenuItem::MoveTo': ('?MoveTo@MenuItem@@UAEXMMMMM@Z', '', '', {}),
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
    'sh3!MenuStatBmpArray::Action': ('?Action@MenuStatBmpArray@@UAEXM@Z', '', '', {}),
    'sh3!MenuStatBmpArray::Draw': ('?Draw@MenuStatBmpArray@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuStaticBmp::Action': ('?Action@MenuStaticBmp@@UAEXM@Z', '', '', {}),
    'sh3!MenuStaticBmp::Draw': ('?Draw@MenuStaticBmp@@UAEXPAX@Z', '', '', {}),
    'sh3!MenuTimerController::Action': ('?Action@MenuTimerController@@UAEXM@Z', '', '', {}),
    'sh3!MisCmd::CheckSpeed': ('?CheckSpeed@MisCmd@@QAEXXZ', '', '', {}),
    'sh3!MisCmd::CheckWeather': ('?CheckWeather@MisCmd@@QAEXXZ', '', '', {}),
    'sh3!MisCmd::FindNearestContact': ('?FindNearestContact@MisCmd@@QAEPAUsUnitContact@@IP6A_NH@Z@Z', '', '', {}),
    'sh3!OrdersQueue::PeekOrder': ('?PeekOrder@OrdersQueue@@SA_NPADPAXPAH22@Z', '', '', {}),
    'sh3!OrdersQueue::PopOrder': ('?PopOrder@OrdersQueue@@SAHHPAH@Z', '', '', {}),
    'sh3!PickCrewHead': ('?PickCrewHead@@YAX_NUSHeadSet@@PAUSHeadPool@@PAH333PA_N33@Z', '', '', {'ova': 0x0041eb40}),
    'sh3!PickFigureName': ('?PickFigureName@@YAXPAUSBarracksFigure@@PAH1HH@Z', '', '', {}),
    'sh3!RandomFigureFrame': ('?RandomFigureFrame@@YAXPAUSBarracksFigure@@PAHH1@Z', '', '', {}),
    'sh3!RandomFloat': ('?RandomFloat@@YAMMM@Z', '', '', {}),
    'sh3!RandomInt': ('?RandomInt@@YAHH@Z', '', '', {}),
    'sh3!RayBoxDistance': ('?RayBoxDistance@@YAMPAM00@Z', '', '', {}),
    'sh3!RelativeBearing': ('?RelativeBearing@@YAMPAVCEarthCoords@@M0@Z', '', '', {}),
    'sh3!ReloadCareerState': ('?ReloadCareerState@@YAXXZ', '', '', {}),
    'sh3!Selection_GetWorldPos': ('?Selection_GetWorldPos@@YA_NPAVCEarthCoords@@@Z', '', '', {}),
    'sh3!SoundCmd::ExecuteCmd': ('?ExecuteCmd@SoundCmd@@QAEHHM@Z', '', '', {}),
    'sh3!SplitDegrees': ('?SplitDegrees@@YAXMPAH00@Z', '', '', {}),
    'sh3!StartNewPatrol': ('?StartNewPatrol@@YAXXZ', '', '', {}),
    'sh3!SubCmd::ExecuteCmd': ('?ExecuteCmd@SubCmd@@QAEHHHHH@Z', '', '', {}),
    'sh3!SubCmd::FireTorpedo': ('?FireTorpedo@SubCmd@@QAE_NXZ', '', '', {}),
    'sh3!SubCmd::GetRouteInfo': ('?GetRouteInfo@SubCmd@@QAE_NPAUsUnitContact@@PAN1@Z', '', '', {'ova': 0x005115c0}),
    'sh3!SubCmd::ReportDepthUnderKeel': ('?ReportDepthUnderKeel@SubCmd@@QAEMXZ', '', '', {}),
    'sh3!SubCmd::ReportTimeToTurn': ('?ReportTimeToTurn@SubCmd@@QAEXXZ', '', '', {}),
    'sh3!SubCmd::Update': ('?Update@SubCmd@@UAEXXZ', '', '', {}),
    'sh3!TransformPoint': ('?TransformPoint@@YAXPAMPAUTransform3D@@0@Z', '', '', {}),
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
# argument or does nothing) and the community patches' hook TUs (every option 0: the vanilla value).  Stubbing them
# instead would give a generated return value and shift every later callee's generated return value.
OWN_OBJECTS = re.compile(r'^(Modernization|ModCalc|CP\w+|CommunityPatches)\.obj$', re.I)

# callee names of the original's reports that are the same function under our (renamed) name
CALLEE_ALIASES = {
    '?SetTextIDEx@MenuText@@UAEXHPAVMenuFont@@H@Z': '?SetTextIDEx@MenuText@@UAEXHPAVCFont@@H@Z',
    '?SetSlotText@CPageTorpedo@@QAEXPAVMenuStatBmpArray@@HHH_N11PAUCTorpSlotInfo@@@Z':
        '?SetSlotText@CPageTorpedo@@QAEXPAVMenuStatBmpArray@@HHH_N11PAVamun_Torpedo@@@Z',
}


def install_leaf_imports(pair):
    """Trivial accessors of the game DLLs (sAutoPointer::Get = **(this + 0x28), ...) are inline in our headers but
    imported calls in 1.4b.  Each import of sh3.exe whose body in the ORIGINAL DLL is a leaf (no call, no jump out,
    no absolute address, at most 32 bytes up to its ret) runs that body for real on both sides and is left out of
    the call traces (emucheck INTRINSICS / SILENT): its reads are still compared, and the inlined copy of ours
    must read the same.  Returns the names."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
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
        for i in md.disasm(code, hit):
            if i.mnemonic in ('call', 'int3') or i.mnemonic.startswith('j') or \
                    any(hit <= 0 or (pe.base <= int(x, 16) < pe.base + 0x10000000)
                        for x in re.findall(r'0x[0-9a-f]{5,8}', i.op_str)):
                break
            body += code[i.address - hit:i.address - hit + i.size]
            if i.mnemonic == 'ret':
                ok = True
                break
        if ok:
            k = 'imp:%s!%s' % (dll.lower(), name)
            emucheck.INTRINSICS[k] = body
            emucheck.SILENT.add(k)
            out.append(k)
    return out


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


def normalize(pair, ra, rb, opts, base):
    """Our results put in the original's terms where only the representation differs (see EMU_SPECS options)."""
    # the IAT slot read of a leaf import's call (install_leaf_imports; inline on our side)
    for r_, side in ((ra, pair.orig), (rb, pair.new)):
        for k in [k for k in r_['reads'] if k[0] in side.pe.iat and
                  'imp:%s!%s' % (side.pe.iat[k[0]].split('!', 1)[0].lower(), side.pe.iat[k[0]].split('!', 1)[1]) in emucheck.SILENT]:
            del r_['reads'][k]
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
        # EngAlloc(size, __FILE__, __LINE__): the debug file / line of the allocation, not behaviour
        if any('?EngAlloc@@' in n for n in y['callee']):
            for j in (1, 2):
                if j < len(x['args']) and j < len(y['args']):
                    x['args'][j] = y['args'][j] = 0x57530000 + j
    # a stored vtable pointer: the same table when its first slots are the same functions (the original's
    # vftables are unnamed, so emucheck cannot translate the pointer by name)
    for a in sorted({k & ~3 for k in ra['writes'] if isinstance(k, int)}):
        if not all(a + i in ra['writes'] and a + i in rb['writes'] for i in range(4)):
            continue
        xa = struct.unpack('<I', bytes(ra['writes'][a + i] for i in range(4)))[0]
        xb = struct.unpack('<I', bytes(rb['writes'][a + i] for i in range(4)))[0]
        if xa != xb and pair.orig.in_image(xa) and pair.new.in_image(xb) and _same_table(pair, xa, xb):
            for i in range(4):
                ra['writes'][a + i] = rb['writes'][a + i]
    # string arguments: a literal our linker pooled elsewhere (the same text) is the same argument
    for x, y in zip(ra['calls'], rb['calls']):
        for j in range(min(len(x['args']), len(y['args']))):
            u, w = x['args'][j], y['args'][j]
            if u != w:
                su, sw = _cstr(pair.orig, u), _cstr(pair.new, w)
                if su is not None and su == sw:
                    x['args'][j] = y['args'][j] = 0x57520000 + j     # (a value outside both images)
    # a member block moved by our layout (SH3B-35 and the like): 'shift': [(lo, hi, delta)] relative to `base`
    for lo, hi, d in opts.get('shift', ()):
        a0, a1 = base + lo + d, base + hi + d

        def mv(a):
            return a - d if a0 <= a < a1 else a
        rb['writes'] = {mv(a): v for a, v in rb['writes'].items()}
        rb['reads'] = {(mv(k[0]),) + tuple(k[1:]): v for k, v in rb['reads'].items()}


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
    pair.opts['fpcw'] = opts.get('fpcw', 0x027f)
    pair.opts['pops'] = dict(opts.get('pops', {}))
    pair.follow([(o, s) for o, s in opts.get('follow', ())])
    for r in own_ranges(pair):
        emucheck.FOLLOW_RANGES.setdefault(pair.new.label, []).append(r)
    cases = t7emu.random_cases(opts.get('cases', ncases), seed, args, ecx, opts.get('overlays'), opts.get('regs'))
    ret = opts.get('ret', emucheck.name_info(sym)[0])
    emucheck.STAB_OFF = True
    emucheck.NEW_ONLY_RANGES[:] = pair.new_only
    sv = set(pair.enabled_vars).union(*pair.switch_vars.values()) if pair.switch_vars else set(pair.enabled_vars)
    res = {'equal': 0, 'different': 0, 'fault': 0, 'timeout': 0, 'stopped': 0}
    examples = []
    for i, (regs, a, ov) in enumerate(cases):
        base = regs['ecx'] if opts.get('base', 'ecx') == 'ecx' else a[opts['base']]
        WALL_HITS[0] = 0
        ra = pair.run_orig(f, regs, a, ov, seed=seed, case=i)
        ovn = mirror(seed, i, ov, base, opts['shift']) if opts.get('shift') else ov
        rb = pair.run_new(f, regs, a, ovn, seed=seed, case=i)
        if WALL_HITS[0]:
            res['stopped'] += 1
            continue
        for r_, side in ((ra, pair.orig), (rb, pair.new)):
            pair._drop_noop_writes(r_, side)
        for k in [k for k in rb['reads'] if k[0] in sv]:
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
    ok = res['different'] == 0 and res['equal'] > 0
    text = '%d cases: %d equal, %d both faulted, %d both timed out, %d different' % (
        len(cases), res['equal'], res['fault'], res['timeout'], res['different'])
    if res['stopped']:
        text += ', %d stopped by the guard' % res['stopped']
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


def run_ours(pair, sym, args=(), ecx=0, ov=None, data=(), case=0):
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
        regs = dict(ZREGS, ecx=ecx)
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


# ------------------------------------------------------------------ invariants
INVARIANTS = {}


if __name__ == '__main__':
    sys.exit(main())
