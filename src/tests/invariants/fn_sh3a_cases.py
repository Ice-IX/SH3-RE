r"""fn_sh3a_cases.py: the cases of run_fn_sh3a.py (one per function of the slice; see its docstring).

A case: {'id': functions-list id, 'sym': our decorated name, optional: 'ova' (the original's address when neither
the reports nor the source annotation give it), 'run' (our symbol of the 1.4b function actually run, for a helper
of ours checked through its caller), 'follow' ([(original address or None, our symbol)] executed for real),
'args' / 'ecx' (emucheck value classes), 'n' (inputs, default 12), 'gen' (a function of this module making the
inputs: [(regs, args, overlays[, stub returns[, image data]])]), 'ret' (emucheck return kind), 'min_equal',
'max_insns', 'pops', 'own_reads'}.
"""
import glob
import json
import os
import re
import struct

import t7emu
import check_dll

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
SRC3 = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
SEED = 3

obj, P, fbytes, ibytes = t7emu.obj, None, t7emu.fbytes, t7emu.ibytes


def P(v):
    return struct.pack('<I', v & 0xffffffff)


_REPORT = None
_ANNOT = None


def _reports():
    global _REPORT
    if _REPORT is None:
        _REPORT = {}
        for path, rep in check_dll.select_reports('sh3exe'):
            for f in rep['functions']:
                try:
                    va = int(f.get('address') or '', 16)
                except ValueError:
                    continue
                for n in [f.get('symbol')] + list(f.get('aliases') or []):
                    if n:
                        _REPORT.setdefault(n, va)
    return _REPORT


def _annotations():
    """{qualified name: [original address]} of the `// FUNCTION: SH3 0x...` annotations of our source."""
    global _ANNOT
    if _ANNOT is None:
        _ANNOT = {}
        ann = re.compile(r'^\s*// FUNCTION: SH3 0x([0-9a-fA-F]+)')
        defn = re.compile(r'([A-Za-z_~][\w:~]*)\s*\(')
        for p in glob.glob(os.path.join(SRC3, '**', '*.cpp'), recursive=True):
            lines = open(p, encoding='latin-1').read().splitlines()
            for i, l in enumerate(lines):
                m = ann.match(l)
                if not m:
                    continue
                for j in range(i + 1, min(i + 8, len(lines))):
                    t = lines[j].strip()
                    eq = re.match(r'//\s+=\s+([A-Za-z_~][\w:~]*)', t)
                    if eq:                      # `//   = Class::Name (header)`: a function defined elsewhere
                        _ANNOT.setdefault(eq.group(1), []).append(int(m.group(1), 16))
                        break
                    if ann.match(lines[j]):
                        break
                    if not t or t.startswith('//') or t.startswith('#') or t.startswith('STAB_'):
                        continue
                    d = defn.search(t)
                    if d:
                        _ANNOT.setdefault(d.group(1), []).append(int(m.group(1), 16))
                    break
    return _ANNOT


def original_address(c):
    if c.get('ova') is not None:
        return c['ova']
    sym = c.get('run') or c['sym']
    va = _reports().get(sym)
    if va is not None:
        return va
    m = re.match(r'\?([^@?]+(?:@[^@?]+)*?)@@', sym)
    qual = '::'.join(reversed(m.group(1).split('@'))) if m else c['id'].split('!', 1)[1]
    vas = _annotations().get(qual, [])
    return vas[0] if len(vas) == 1 else None


def inputs(pair, c):
    if c.get('gen'):
        return globals()[c['gen']](pair, c)
    return t7emu.random_cases(c.get('n', 8), seed=SEED, args_spec=c.get('args', ''), ecx_spec=c.get('ecx', ''))


def gen_deckaim(pair, c):
    """CGunCrewTask::ComputeDeckGunAim(range) with the deck gun's target kind (this+0x18) c['target']: 3 = an
    aircraft (AimDeckGunAtTarget), 1 = a ship (AimDeckGunAtTarget1); everything else generated."""
    out = []
    for regs, args, ov in t7emu.random_cases(c.get('n', 8), seed=SEED):
        ov = dict(ov)
        ov[obj(0) + 0x18] = P(c['target'])
        regs['ecx'] = obj(0)
        out.append((regs, args, ov))
    return out


CASES = [
    {'id': 'sh3!AddAngles', 'sym': '?AddAngles@@YAMMM@Z'},
    {'id': 'sh3!AimDeckGunAtTarget', 'sym': '?AimDeckGunAtTarget@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z',
     'run': '?ComputeDeckGunAim@CGunCrewTask@@QAEXM@Z', 'follow': [(None, '?AimDeckGunAtTarget@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z')],
     'gen': 'gen_deckaim', 'target': 3},     # (1.4b: inline in ComputeDeckGunAim, deck target 3)
    {'id': 'sh3!AimDeckGunAtTarget1', 'sym': '?AimDeckGunAtTarget1@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z',
     'run': '?ComputeDeckGunAim@CGunCrewTask@@QAEXM@Z', 'follow': [(None, '?AimDeckGunAtTarget1@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z')],
     'gen': 'gen_deckaim', 'target': 1},     # (1.4b: inline in ComputeDeckGunAim, deck target 1)
    {'id': 'sh3!AngleDiff', 'sym': '?AngleDiff@@YAMMM@Z'},
    {'id': 'sh3!AngleDifference', 'sym': '?AngleDifference@@YAMMM@Z'},
    {'id': 'sh3!AngleToVolume', 'sym': '?AngleToVolume@@YAHM@Z'},
    {'id': 'sh3!BearingTo', 'sym': '?BearingTo@@YAMPAVCEarthCoords@@M0@Z'},
    {'id': 'sh3!BezierPatch', 'sym': '?BezierPatch@@YAXPAM0H@Z'},
    {'id': 'sh3!BmpLineTo', 'sym': '?BmpLineTo@@YAXMMI@Z', 'known': [r'imp:msvcr71\.dll!sprintf'],
     'note': 'the debug message of a slanted line passes its distances as double (cleanup C8 step 6, 6400319b, the '
             'user\'s decision 2026-12-14: 1.4b passed ints to %.1f)'},
    {'id': 'sh3!BmpMoveTo', 'sym': '?BmpMoveTo@@YAXMMI@Z'},
    {'id': 'sh3!CAirStrikeSettings::Load', 'sym': '?Load@CAirStrikeSettings@@QAEXXZ'},
    {'id': 'sh3!CAttackMapView::CAttackMapView', 'sym': '??0CAttackMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CAttackMapView::DrawAttackView', 'sym': '?DrawAttackView@CAttackMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CAttackMapView::Project', 'sym': '?Project@CAttackMapView@@QAEXPAMMM@Z'},
    {'id': 'sh3!CAttackTask::Attack', 'sym': '?Attack@CAttackTask@@QAEXM@Z'},
    {'id': 'sh3!CAttackTask::CanAttack', 'sym': '?CanAttack@CAttackTask@@QAE_NXZ'},
    {'id': 'sh3!CAttackTask::Turn', 'sym': '?Turn@CAttackTask@@QAEXH@Z'},
    {'id': 'sh3!CContactsManager::Action', 'sym': '?Action@CContactsManager@@UAEXM@Z'},
    {'id': 'sh3!CContactsManager::FindNearest', 'sym': '?FindNearest@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMP6A_NH@Z@Z'},
    {'id': 'sh3!CContactsManager::FindNearestEx', 'sym': '?FindNearestEx@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMPAXP6A_NH@ZP6A_NPAU2@1@Z@Z'},
    {'id': 'sh3!CContactsManager::UpdateContact', 'sym': '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z'},
    {'id': 'sh3!CCrewFigure::DrawRank', 'sym': '?DrawRank@CCrewFigure@@QAEXHH@Z'},
    {'id': 'sh3!CDial::GetValue', 'sym': '?GetValue@CDial@@QAEMPAH@Z'},
    {'id': 'sh3!CDial::Init', 'sym': '?Init@CDial@@QAEXPADPAMHMMMMIM@Z'},
    {'id': 'sh3!CDial::SetAngle', 'sym': '?SetAngle@CDial@@QAEMPAMPAH_N@Z'},
    {'id': 'sh3!CDial::Update', 'sym': '?Update@CDial@@QAEXI_N@Z'},
    {'id': 'sh3!CEarthCoords::AngleTo', 'sym': '?AngleTo@CEarthCoords@@QAEMAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::DistanceTo', 'sym': '?DistanceTo@CEarthCoords@@QAENAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::FastDistanceTo', 'sym': '?FastDistanceTo@CEarthCoords@@QAEMAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::NormalizeCoords', 'sym': '?NormalizeCoords@CEarthCoords@@QAEXXZ'},
    {'id': 'sh3!CFontBase::ComputeLines', 'sym': '?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z'},
    {'id': 'sh3!CFontBase::DrawString', 'sym': '?DrawString@CFontBase@@UAEXPAUsCamera@@MMPADIMM_N@Z'},
    {'id': 'sh3!CFontBase::GetLineHeight', 'sym': '?GetLineHeight@CFontBase@@UAEHM@Z'},
    {'id': 'sh3!CFontBase::GetLinesFit', 'sym': '?GetLinesFit@CFontBase@@QAEHMM@Z'},
    {'id': 'sh3!CFontBase::GetTextWidth', 'sym': '?GetTextWidth@CFontBase@@QAEHPADM@Z'},
    {'id': 'sh3!CFontBase::GetWordWidth', 'sym': '?GetWordWidth@CFontBase@@QAEHPADM@Z'},
    {'id': 'sh3!CFontBase::Render', 'sym': '?Render@CFontBase@@UAEHPAUsCamera@@MMMMPADGIMM_NPAH3H@Z'},
    {'id': 'sh3!CGame::CreateControl', 'sym': '?CreateControl@CGame@@UAEPAVMenuItem@@HPAV2@PBDI@Z'},
    {'id': 'sh3!CGame::Update', 'sym': '?Update@CGame@@QAEXM_N@Z'},
    {'id': 'sh3!CGameInfo::ApplyAcademyBonus', 'sym': '?ApplyAcademyBonus@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::CheckContactDistance', 'sym': '?CheckContactDistance@CGameInfo@@QAE_NPAVCGameSim@@HPAH11@Z'},
    {'id': 'sh3!CGameInfo::CheckDamageReports', 'sym': '?CheckDamageReports@CGameInfo@@QAEXHHPAVCGameSim@@_N@Z'},
    {'id': 'sh3!CGameInfo::CheckDepthReports', 'sym': '?CheckDepthReports@CGameInfo@@QAEXPAVCGameSim@@M@Z'},
    {'id': 'sh3!CGameInfo::CheckHullReports', 'sym': '?CheckHullReports@CGameInfo@@QAEXHPAVCGameSim@@_N@Z'},
    {'id': 'sh3!CGameInfo::ComputeCrewQualification', 'sym': '?ComputeCrewQualification@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::EvolveCrewExperience', 'sym': '?EvolveCrewExperience@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::Init', 'sym': '?Init@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::IsPeriscopeDepth', 'sym': '?IsPeriscopeDepth@CGameInfo@@QAE_NPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::IsPlayerSubmerged', 'sym': '?IsPlayerSubmerged@CGameInfo@@QAEHPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::PlayerAwardMedals', 'sym': '?PlayerAwardMedals@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::UpdateExamScore', 'sym': '?UpdateExamScore@CGameInfo@@QAEXPAVCGameSim@@_N@Z'},
    {'id': 'sh3!CGameInfo::UpdateRenownForTest', 'sym': '?UpdateRenownForTest@CGameInfo@@QAEXPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::UpdateRenownInPatrol', 'sym': '?UpdateRenownInPatrol@CGameInfo@@QAEXPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::UpdateReports', 'sym': '?UpdateReports@CGameInfo@@QAEXPAHPAVCGameSim@@M@Z'},
    {'id': 'sh3!CGameInfoTorpedo::Action', 'sym': '?Action@CGameInfoTorpedo@@UAEXM@Z'},
    {'id': 'sh3!CGameInput::Update', 'sym': '?Update@CGameInput@@QAEXM@Z'},
    {'id': 'sh3!CGameSim::Action', 'sym': '?Action@CGameSim@@UAEXM@Z'},
    {'id': 'sh3!CGameSim::CGameSim', 'sym': '??0CGameSim@@QAE@P6APADH@Z@Z'},
    {'id': 'sh3!CGameSim::CreateUnitObject', 'sym': '?CreateUnitObject@CGameSim@@UAEPAUsObject@@PAVCUnit@@PAD@Z'},
    {'id': 'sh3!CGameSim::DrawMuseum', 'sym': '?DrawMuseum@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::LoadMuseumScene', 'sym': '?LoadMuseumScene@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::LoadScene', 'sym': '?LoadScene@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::RenderPostEffect', 'sym': '?RenderPostEffect@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::SetupSky', 'sym': '?SetupSky@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGroupComStatus::Action', 'sym': '?Action@CGroupComStatus@@UAEXM@Z'},
    {'id': 'sh3!CGuiDials::Action', 'sym': '?Action@CGuiDials@@QAEXM@Z'},
    {'id': 'sh3!CGunCrewTask::AAGunAim', 'sym': '?AAGunAim@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunCrewTask::AAGunFire', 'sym': '?AAGunFire@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunCrewTask::DeckGunAim', 'sym': '?DeckGunAim@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunCrewTask::DeckGunFire', 'sym': '?DeckGunFire@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunSight::Draw', 'sym': '?Draw@CGunSight@@QAEXPAX0@Z'},
    {'id': 'sh3!CGunSight::Init', 'sym': '?Init@CGunSight@@QAEXI@Z'},
    {'id': 'sh3!CLoadingPage::AddSegment', 'sym': '?AddSegment@CLoadingPage@@QAEXMMMM@Z'},
    {'id': 'sh3!CLoadingPage::Draw', 'sym': '?Draw@CLoadingPage@@UAEXPAX@Z'},
    {'id': 'sh3!CLoadingPage::LoadPath', 'sym': '?LoadPath@CLoadingPage@@QAEXPAD@Z'},
    {'id': 'sh3!CLoadingPage::Start', 'sym': '?Start@CLoadingPage@@QAEXPAD@Z'},
    {'id': 'sh3!CLoadingPage::UpdateProgress', 'sym': '?UpdateProgress@CLoadingPage@@QAE_NXZ'},
    {'id': 'sh3!CLocations::Load', 'sym': '?Load@CLocations@@QAEXPAD@Z'},
    {'id': 'sh3!CManGunsTask::Update', 'sym': '?Update@CManGunsTask@@UAEXM@Z'},
    {'id': 'sh3!CMapAngle::Draw', 'sym': '?Draw@CMapAngle@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMapGrid::AppendIrregularSquareA', 'sym': '?AppendIrregularSquareA@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendIrregularSquareBC', 'sym': '?AppendIrregularSquareBC@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAD', 'sym': '?AppendSubAD@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAEtoAG', 'sym': '?AppendSubAEtoAG@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAHAJ', 'sym': '?AppendSubAHAJ@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAKAM', 'sym': '?AppendSubAKAM@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAL', 'sym': '?AppendSubAL@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAN', 'sym': '?AppendSubAN@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubAO', 'sym': '?AppendSubAO@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubBF', 'sym': '?AppendSubBF@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubBG', 'sym': '?AppendSubBG@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubBH', 'sym': '?AppendSubBH@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCF', 'sym': '?AppendSubCF@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCG', 'sym': '?AppendSubCG@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCH', 'sym': '?AppendSubCH@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCJ', 'sym': '?AppendSubCJ@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCK', 'sym': '?AppendSubCK@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCN', 'sym': '?AppendSubCN@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubCO', 'sym': '?AppendSubCO@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::AppendSubSquare', 'sym': '?AppendSubSquare@CMapGrid@@QAEXHN@Z'},
    {'id': 'sh3!CMapGrid::Draw', 'sym': '?Draw@CMapGrid@@QAEXPAUsCamera@@MMMMMMMMHPAU_iobuf@@@Z'},
    {'id': 'sh3!CMapGrid::DrawLabelsAD', 'sym': '?DrawLabelsAD@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawRow', 'sym': '?DrawRow@CMapGrid@@QAEXHHMMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawRowNames', 'sym': '?DrawRowNames@CMapGrid@@QAEXHMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSquareAD', 'sym': '?DrawSquareAD@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAE', 'sym': '?DrawSquareAE@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAF', 'sym': '?DrawSquareAF@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAG', 'sym': '?DrawSquareAG@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAH', 'sym': '?DrawSquareAH@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAJ', 'sym': '?DrawSquareAJ@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAK', 'sym': '?DrawSquareAK@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAL', 'sym': '?DrawSquareAL@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAM', 'sym': '?DrawSquareAM@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAN', 'sym': '?DrawSquareAN@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareAO', 'sym': '?DrawSquareAO@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareBF', 'sym': '?DrawSquareBF@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareBG', 'sym': '?DrawSquareBG@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareBH', 'sym': '?DrawSquareBH@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCF', 'sym': '?DrawSquareCF@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCH', 'sym': '?DrawSquareCH@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCJ', 'sym': '?DrawSquareCJ@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCK', 'sym': '?DrawSquareCK@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCN', 'sym': '?DrawSquareCN@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareCO', 'sym': '?DrawSquareCO@CMapGrid@@QAEXXZ'},
    {'id': 'sh3!CMapGrid::DrawSquareLabels', 'sym': '?DrawSquareLabels@CMapGrid@@QAEXHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubGrid', 'sym': '?DrawSubGrid@CMapGrid@@QAEXHHHHHHMMMMHHHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabels6x5', 'sym': '?DrawSubLabels6x5@CMapGrid@@QAEXMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabels9', 'sym': '?DrawSubLabels9@CMapGrid@@QAEXMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x3', 'sym': '?DrawSubLabels9x3@CMapGrid@@QAEXMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x6', 'sym': '?DrawSubLabels9x6@CMapGrid@@QAEXMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x7', 'sym': '?DrawSubLabels9x7@CMapGrid@@QAEXMMM@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock2', 'sym': '?DrawSubLabelsBlock2@CMapGrid@@QAEXMMMHHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock3', 'sym': '?DrawSubLabelsBlock3@CMapGrid@@QAEXMMMHHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock4', 'sym': '?DrawSubLabelsBlock4@CMapGrid@@QAEXMMMHHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock5', 'sym': '?DrawSubLabelsBlock5@CMapGrid@@QAEXMMMHHH@Z'},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlockRight2', 'sym': '?DrawSubLabelsBlockRight2@CMapGrid@@QAEXMMMH@Z'},
    {'id': 'sh3!CMapGrid::GetName', 'sym': '?GetName@CMapGrid@@QAEPADNN@Z'},
    {'id': 'sh3!CMapMark::Draw', 'sym': '?Draw@CMapMark@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMapRange::Draw', 'sym': '?Draw@CMapRange@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMapRange::OnMove', 'sym': '?OnMove@CMapRange@@UAE_NNN@Z'},
    {'id': 'sh3!CMapRuler::Draw', 'sym': '?Draw@CMapRuler@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMapView::Action', 'sym': '?Action@CMapView@@UAEXM@Z'},
    {'id': 'sh3!CMapView::AddBitmap', 'sym': '?AddBitmap@CMapView@@QAEXPADMMMMMMMMHHHM@Z'},
    {'id': 'sh3!CMapView::AddMask', 'sym': '?AddMask@CMapView@@QAEXPAUsMaterial@@MMMMI@Z'},
    {'id': 'sh3!CMapView::CMapView', 'sym': '??0CMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CMapView::Center', 'sym': '?Center@CMapView@@UAEXNN_N0@Z'},
    {'id': 'sh3!CMapView::DrawCoarseGrid', 'sym': '?DrawCoarseGrid@CMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CMapView::DrawContacts', 'sym': '?DrawContacts@CMapView@@QAEXPAUsCamera@@_N@Z'},
    {'id': 'sh3!CMapView::DrawGrid', 'sym': '?DrawGrid@CMapView@@QAEXPAUsCamera@@MHMM@Z'},
    {'id': 'sh3!CMapView::DrawMarker', 'sym': '?DrawMarker@CMapView@@QAE_NPAUsCamera@@MMPAM_N@Z'},
    {'id': 'sh3!CMapView::DrawRuler', 'sym': '?DrawRuler@CMapView@@QAEXPAUsCamera@@JH@Z'},
    {'id': 'sh3!CMapView::DrawScale', 'sym': '?DrawScale@CMapView@@QAEXPAUsCamera@@J@Z'},
    {'id': 'sh3!CMapView::DrawSensorArcs', 'sym': '?DrawSensorArcs@CMapView@@QAEXPAUsCamera@@PAUsUnitContact@@MM@Z'},
    {'id': 'sh3!CMapView::DrawShape', 'sym': '?DrawShape@CMapView@@QAE_NPAUsCamera@@MMPADPAUsMaterial@@PAM3_N4@Z'},
    {'id': 'sh3!CMapView::DrawSymbol', 'sym': '?DrawSymbol@CMapView@@QAE_NPAUsCamera@@MMPAY0CA@DPAUsMaterial@@PAM3_N4@Z'},
    {'id': 'sh3!CMapView::DrawTerrain', 'sym': '?DrawTerrain@CMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CMapView::DrawTorpedoes', 'sym': '?DrawTorpedoes@CMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CMapView::DrawVector', 'sym': '?DrawVector@CMapView@@QAEXPAUsCamera@@MMMMPAMM@Z'},
    {'id': 'sh3!CMapView::LoadConfig', 'sym': '?LoadConfig@CMapView@@QAE_NPAVCIniFile@@H@Z'},
    {'id': 'sh3!CMapView::MapToScreenX', 'sym': '?MapToScreenX@CMapView@@UAEMN@Z'},
    {'id': 'sh3!CMapView::MapToScreenY', 'sym': '?MapToScreenY@CMapView@@UAEMN@Z'},
    {'id': 'sh3!CMapView::OnCommand', 'sym': '?OnCommand@CMapView@@UAEHII@Z'},
    {'id': 'sh3!CMapView::ScreenToMapX', 'sym': '?ScreenToMapX@CMapView@@UAEMM@Z'},
    {'id': 'sh3!CMapView::ScreenToMapY', 'sym': '?ScreenToMapY@CMapView@@UAEMM@Z'},
    {'id': 'sh3!CMapView::SetCursor', 'sym': '?SetCursor@CMapView@@UAEXPAM@Z'},
    {'id': 'sh3!CMapView::SetZoom', 'sym': '?SetZoom@CMapView@@UAEX_N@Z'},
    {'id': 'sh3!CMapView::UpdateLayers', 'sym': '?UpdateLayers@CMapView@@QAEXMMMM@Z'},
    {'id': 'sh3!CMapWaypoint::AddPattern', 'sym': '?AddPattern@CMapWaypoint@@QAEXHMM@Z'},
    {'id': 'sh3!CMapWaypoint::Draw', 'sym': '?Draw@CMapWaypoint@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMenu::Update', 'sym': '?Update@CMenu@@QAEXXZ'},
    {'id': 'sh3!CMenuAnimScroll::Action', 'sym': '?Action@CMenuAnimScroll@@UAEXM@Z'},
    {'id': 'sh3!CMenuAnimScroll::Draw', 'sym': '?Draw@CMenuAnimScroll@@UAEXPAX@Z'},
    {'id': 'sh3!CMenuInput::IsMouseOver', 'sym': '?IsMouseOver@CMenuInput@@QAE_NPAVMenuItem@@@Z'},
    {'id': 'sh3!CMenuInput::Update', 'sym': '?Update@CMenuInput@@QAEXM@Z'},
    {'id': 'sh3!CMenuMovie::Draw', 'sym': '?Draw@CMenuMovie@@UAEXPAX@Z'},
    {'id': 'sh3!CMenuProgressBar::Draw', 'sym': '?Draw@CMenuProgressBar@@UAEXPAX@Z'},
    {'id': 'sh3!CMenuTextImg::DrawPage', 'sym': '?DrawPage@CMenuTextImg@@QAEXPAXH@Z'},
    {'id': 'sh3!CMineFields::AddLine', 'sym': '?AddLine@CMineFields@@QAEXNNNNNNPAVCOrdnanceUnit@@@Z'},
    {'id': 'sh3!CMineItem::Place', 'sym': '?Place@CMineItem@@QAEXPAUsObject@@0HH@Z'},
    {'id': 'sh3!CMisSelection::Update', 'sym': '?Update@CMisSelection@@QAEXMM@Z'},
    {'id': 'sh3!CMisUnitsConfig::CreateAirStrike', 'sym': '?CreateAirStrike@CMisUnitsConfig@@QAEXPAVCTypeID@@HH0HVCEarthCoords@@1@Z'},
    {'id': 'sh3!CMisUnitsConfig::DistanceToPlayer', 'sym': '?DistanceToPlayer@CMisUnitsConfig@@QAENPAVCUnit@@@Z'},
    {'id': 'sh3!CMisUnitsConfig::IsInPlayerRange', 'sym': '?IsInPlayerRange@CMisUnitsConfig@@QAE_NPAVCMapZone@@@Z'},
    {'id': 'sh3!CMisUnitsConfig::OnContactReported', 'sym': '?OnContactReported@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::OnRadioMessageSent', 'sym': '?OnRadioMessageSent@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::RegisterKill', 'sym': '?RegisterKill@CMisUnitsConfig@@QAEXPAVCUnit@@H0H@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportGroup', 'sym': '?ReportGroup@CMisUnitsConfig@@QAEXPAVCUnitGroup@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportRandomGroup', 'sym': '?ReportRandomGroup@CMisUnitsConfig@@QAEXPAVCRandomUnitGroup@@HPAVCRandomUnitGroupInst@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportUnit', 'sym': '?ReportUnit@CMisUnitsConfig@@QAEXPAVCUnit@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::UpdateAirStrikeOdds', 'sym': '?UpdateAirStrikeOdds@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::UpdateAirStrikes', 'sym': '?UpdateAirStrikes@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::UpdateLogic', 'sym': '?UpdateLogic@CMisUnitsConfig@@QAEXM@Z'},
    {'id': 'sh3!CMisUnitsConfig::UpdatePatrolOrders', 'sym': '?UpdatePatrolOrders@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::UpdateRadioReports', 'sym': '?UpdateRadioReports@CMisUnitsConfig@@QAEXM@Z'},
    {'id': 'sh3!CMissionGenerator::AddEscorts', 'sym': '?AddEscorts@CMissionGenerator@@QAEXPAVCMission@@PAVCUnitGroup@@J@Z'},
    {'id': 'sh3!CMissionGenerator::AddPlayerSubs', 'sym': '?AddPlayerSubs@CMissionGenerator@@QAEXPAVCMission@@PAVCUnitGroup@@J@Z'},
    {'id': 'sh3!CMissionGenerator::Generate', 'sym': '?Generate@CMissionGenerator@@QAE_NPBD@Z'},
    {'id': 'sh3!CMissionGenerator::GetStartTime', 'sym': '?GetStartTime@CMissionGenerator@@QAEXPAH0@Z'},
    {'id': 'sh3!CMissionGenerator::IsInsideZone', 'sym': '?IsInsideZone@CMissionGenerator@@QAE_NVCEarthCoords@@V?$TVector@PAVCEarthCoords@@@@V?$TVector@PAVCAirGroup@@@@@Z'},
    {'id': 'sh3!CMissionGenerator::IsNearShallows', 'sym': '?IsNearShallows@CMissionGenerator@@QAE_NVCEarthCoords@@@Z'},
    {'id': 'sh3!CMissionGenerator::PickTargetGroup', 'sym': '?PickTargetGroup@CMissionGenerator@@QAEPAVCUnitGroup@@PAVCMission@@JJ@Z'},
    {'id': 'sh3!CMissionGenerator::PlaceNear', 'sym': '?PlaceNear@CMissionGenerator@@QAEXPAVCUnit@@MVCEarthCoords@@N@Z'},
    {'id': 'sh3!CNavMapView::CNavMapView', 'sym': '??0CNavMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CNavMapView::DrawUnits', 'sym': '?DrawUnits@CNavMapView@@QAEXPAUsCamera@@_N@Z'},
    {'id': 'sh3!CNetChat::Action', 'sym': '?Action@CNetChat@@UAEXM@Z'},
    {'id': 'sh3!CNetClassModel::Fill', 'sym': '?Fill@CNetClassModel@@QAEXXZ'},
    {'id': 'sh3!CNetItem::Place', 'sym': '?Place@CNetItem@@QAEXPAUsObject@@0HH@Z'},
    {'id': 'sh3!CNetResultsModel::Fill', 'sym': '?Fill@CNetResultsModel@@QAEXXZ'},
    {'id': 'sh3!CNetResultsModel::FormatRow', 'sym': '?FormatRow@CNetResultsModel@@UAEXPAUCResultEntry@@AAV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z'},
    {'id': 'sh3!CNets::Load', 'sym': '?Load@CNets@@QAEXPAVCMission@@@Z'},
    {'id': 'sh3!CPageAcademy::Message', 'sym': '?Message@CPageAcademy@@UAEHHII@Z'},
    {'id': 'sh3!CPageAcademy::StartExam', 'sym': '?StartExam@CPageAcademy@@QAE_NH@Z'},
    {'id': 'sh3!CPageAttackMap::Message', 'sym': '?Message@CPageAttackMap@@UAEHHII@Z'},
    {'id': 'sh3!CPageAttackMap::UpdateMarker', 'sym': '?UpdateMarker@CPageAttackMap@@QAEXXZ'},
    {'id': 'sh3!CPageAudioSettings::Message', 'sym': '?Message@CPageAudioSettings@@UAEHHII@Z'},
    {'id': 'sh3!CPageAwards::Message', 'sym': '?Message@CPageAwards@@UAEHHII@Z'},
    {'id': 'sh3!CPageBarracks::Action', 'sym': '?Action@CPageBarracks@@UAEXM@Z'},
    {'id': 'sh3!CPageBarracks::AddFatigue', 'sym': '?AddFatigue@CPageBarracks@@QAEXHH@Z'},
    {'id': 'sh3!CPageBarracks::AddFatigue2', 'sym': '?AddFatigue2@CPageBarracks@@QAEXHH_N0@Z'},
    {'id': 'sh3!CPageBarracks::BalanceSkills', 'sym': '?BalanceSkills@CPageBarracks@@QAEXPAH00PA_N@Z'},
    {'id': 'sh3!CPageBarracks::CPageBarracks', 'sym': '??0CPageBarracks@@QAE@PAVMenuItem@@PBD@Z'},
    {'id': 'sh3!CPageBarracks::CrewSkill', 'sym': '?CrewSkill@CPageBarracks@@QAEMHH@Z'},
    {'id': 'sh3!CPageBarracks::Decay', 'sym': '?Decay@CPageBarracks@@QAEXMPAM@Z'},
    {'id': 'sh3!CPageBarracks::DecayMorale', 'sym': '?DecayMorale@CPageBarracks@@QAEXMH@Z'},
    {'id': 'sh3!CPageBarracks::DecaySkill', 'sym': '?DecaySkill@CPageBarracks@@QAEXMHPAM@Z'},
    {'id': 'sh3!CPageBarracks::FatigueRate', 'sym': '?FatigueRate@CPageBarracks@@QAEMM@Z'},
    {'id': 'sh3!CPageBarracks::FormatHours', 'sym': '?FormatHours@CPageBarracks@@QAEXMPAD@Z'},
    {'id': 'sh3!CPageBarracks::FormatTime', 'sym': '?FormatTime@CPageBarracks@@QAEXMPAD@Z'},
    {'id': 'sh3!CPageBarracks::GetSkill', 'sym': '?GetSkill@CPageBarracks@@QAEMHPAM@Z'},
    {'id': 'sh3!CPageBarracks::HireFromPool', 'sym': '?HireFromPool@CPageBarracks@@QAEXHHH_N@Z'},
    {'id': 'sh3!CPageBarracks::HireOfficer', 'sym': '?HireOfficer@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::HitCrew', 'sym': '?HitCrew@CPageBarracks@@QAEHMMH@Z'},
    {'id': 'sh3!CPageBarracks::HitOfficer', 'sym': '?HitOfficer@CPageBarracks@@QAEH_N@Z'},
    {'id': 'sh3!CPageBarracks::LoadPoolFaces', 'sym': '?LoadPoolFaces@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::Message', 'sym': '?Message@CPageBarracks@@UAEHHII@Z'},
    {'id': 'sh3!CPageBarracks::PlaceCourse', 'sym': '?PlaceCourse@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::PlaceCrewSlots', 'sym': '?PlaceCrewSlots@CPageBarracks@@QAEXHHHMMHH_N@Z'},
    {'id': 'sh3!CPageBarracks::PlaceQualSlot', 'sym': '?PlaceQualSlot@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::RadioSkill', 'sym': '?RadioSkill@CPageBarracks@@QAEMH@Z'},
    {'id': 'sh3!CPageBarracks::RecoverCrew', 'sym': '?RecoverCrew@CPageBarracks@@QAEXMH@Z'},
    {'id': 'sh3!CPageBarracks::ReloadOfficerFaces', 'sym': '?ReloadOfficerFaces@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::ResetCrewState', 'sym': '?ResetCrewState@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::ResetCrewStats', 'sym': '?ResetCrewStats@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::SaveScrollOrigin', 'sym': '?SaveScrollOrigin@CPageBarracks@@UAEXXZ'},
    {'id': 'sh3!CPageBarracks::SetCampaignMode', 'sym': '?SetCampaignMode@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::SetPoolOrigin', 'sym': '?SetPoolOrigin@CPageBarracks@@QAEXMM@Z'},
    {'id': 'sh3!CPageBarracks::ShowCategoryInfo', 'sym': '?ShowCategoryInfo@CPageBarracks@@QAEXH_N@Z'},
    {'id': 'sh3!CPageBarracks::ShowCrewDetails', 'sym': '?ShowCrewDetails@CPageBarracks@@QAEXPAUSCrewRec@@H_N1@Z'},
    {'id': 'sh3!CPageBarracks::ShowCrewPage', 'sym': '?ShowCrewPage@CPageBarracks@@SAXXZ'},
    {'id': 'sh3!CPageBarracks::ShowItemGauge', 'sym': '?ShowItemGauge@CPageBarracks@@QAEXMHMMM@Z'},
    {'id': 'sh3!CPageBarracks::ShowPoolEntry', 'sym': '?ShowPoolEntry@CPageBarracks@@QAEXH_N@Z'},
    {'id': 'sh3!CPageBarracks::ShowWatchCrew', 'sym': '?ShowWatchCrew@CPageBarracks@@QAEX_N0@Z'},
    {'id': 'sh3!CPageBarracks::TickCategory', 'sym': '?TickCategory@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::TickRecovery', 'sym': '?TickRecovery@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::Train', 'sym': '?Train@CPageBarracks@@QAEXPAUSCrewRec@@HH@Z',
     'run': '?TrainCrew@CPageBarracks@@QAEXH_NHH@Z', 'follow': [(None, '?Train@CPageBarracks@@QAEXPAUSCrewRec@@HH@Z')],
     'args': 'i:0:300'},
    {'id': 'sh3!CPageBarracks::TrainItem', 'sym': '?TrainItem@CPageBarracks@@QAEXPAMHH0H@Z'},
    {'id': 'sh3!CPageBarracks::TrainOfficer', 'sym': '?TrainOfficer@CPageBarracks@@QAEXPAMH00@Z'},
    {'id': 'sh3!CPageBarracks::TrainSkill', 'sym': '?TrainSkill@CPageBarracks@@QAEXPAMH0@Z'},
    {'id': 'sh3!CPageBarracks::UpdateCategoryIcon', 'sym': '?UpdateCategoryIcon@CPageBarracks@@QAEXH@Z'},
    {'id': 'sh3!CPageBarracks::UpdateCompartment', 'sym': '?UpdateCompartment@CPageBarracks@@QAEXHPAMH0@Z'},
    {'id': 'sh3!CPageBarracks::UpdateCrew', 'sym': '?UpdateCrew@CPageBarracks@@QAEXM@Z'},
    {'id': 'sh3!CPageBarracks::UpdateItem', 'sym': '?UpdateItem@CPageBarracks@@QAEXPAVCSimAttached@@HHPAHHHMJJ@Z'},
    {'id': 'sh3!CPageBarracks::UpdateRestMark', 'sym': '?UpdateRestMark@CPageBarracks@@QAEXHM@Z'},
    {'id': 'sh3!CPageBarracks::UpdateWatch', 'sym': '?UpdateWatch@CPageBarracks@@QAEXH_N@Z'},
    {'id': 'sh3!CPageBinocular::Draw', 'sym': '?Draw@CPageBinocular@@UAEXPAX@Z'},
    {'id': 'sh3!CPageBinocular::DrawBearing', 'sym': '?DrawBearing@CPageBinocular@@QAEXPAX@Z'},
    {'id': 'sh3!CPageBinocular::DrawTargetMark', 'sym': '?DrawTargetMark@CPageBinocular@@QAEXPAUsCamera@@PAUsUnitContact@@MIHPAVMenuItem@@@Z', 'ova': 0x00475bb0},
    {'id': 'sh3!CPageCampaign::Message', 'sym': '?Message@CPageCampaign@@UAEHHII@Z'},
    {'id': 'sh3!CPageCaptainLog::Message', 'sym': '?Message@CPageCaptainLog@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerHist::Message', 'sym': '?Message@CPageCareerHist@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerMain::Message', 'sym': '?Message@CPageCareerMain@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerMenu::Action', 'sym': '?Action@CPageCareerMenu@@UAEXM@Z'},
    {'id': 'sh3!CPageCareerMenu::Message', 'sym': '?Message@CPageCareerMenu@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerNew::Message', 'sym': '?Message@CPageCareerNew@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerNew::ResetAlpha', 'sym': '?ResetAlpha@CPageCareerNew@@UAEXXZ'},
    {'id': 'sh3!CPageCredits::Message', 'sym': '?Message@CPageCredits@@UAEHHII@Z'},
    {'id': 'sh3!CPageDeckgun::Draw', 'sym': '?Draw@CPageDeckgun@@UAEXPAX@Z'},
    {'id': 'sh3!CPageDeckgun::DrawRangeScale', 'sym': '?DrawRangeScale@CPageDeckgun@@QAEXPAUsCamera@@MHMMMMHHHMMMM@Z'},
    {'id': 'sh3!CPageEffects::Action', 'sym': '?Action@CPageEffects@@UAEXM@Z'},
    {'id': 'sh3!CPageEffects::OnHit', 'sym': '?OnHit@CPageEffects@@UAE_NPAUSRayHit@@@Z'},
    {'id': 'sh3!CPageEffects::OnOpen', 'sym': '?OnOpen@CPageEffects@@UAEXXZ'},
    {'id': 'sh3!CPageEventCamera::Action', 'sym': '?Action@CPageEventCamera@@UAEXM@Z'},
    {'id': 'sh3!CPageEventCamera::SaveScrollOrigin', 'sym': '?SaveScrollOrigin@CPageEventCamera@@UAEXXZ'},
    {'id': 'sh3!CPageFore::Message', 'sym': '?Message@CPageFore@@UAEHHII@Z'},
    {'id': 'sh3!CPageFore::ResetAlpha', 'sym': '?ResetAlpha@CPageFore@@UAEXXZ'},
    {'id': 'sh3!CPageGame::Action', 'sym': '?Action@CPageGame@@UAEXM@Z'},
    {'id': 'sh3!CPageGameplaySettings::Message', 'sym': '?Message@CPageGameplaySettings@@UAEHHII@Z'},
    {'id': 'sh3!CPageLayout::Action', 'sym': '?Action@CPageLayout@@UAEXM@Z'},
    {'id': 'sh3!CPageLayout::Draw', 'sym': '?Draw@CPageLayout@@UAEXPAX@Z'},
    {'id': 'sh3!CPageLayout::HitButton', 'sym': '?HitButton@CPageLayout@@QAEIMM@Z'},
    {'id': 'sh3!CPageLayout::ShowHint', 'sym': '?ShowHint@CPageLayout@@QAEXH@Z'},
    {'id': 'sh3!CPageLayout::UpdateClock', 'sym': '?UpdateClock@CPageLayout@@QAEX_N@Z'},
    {'id': 'sh3!CPageLayout::UpdateCrewGroups', 'sym': '?UpdateCrewGroups@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLayout::UpdateCursor', 'sym': '?UpdateCursor@CPageLayout@@QAEXXZ'},
    {'id': 'sh3!CPageLayout::UpdateDials', 'sym': '?UpdateDials@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLayout::UpdateFlash', 'sym': '?UpdateFlash@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLayout::UpdateZoomMarks', 'sym': '?UpdateZoomMarks@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLoadCareer::Message', 'sym': '?Message@CPageLoadCareer@@UAEHHII@Z'},
    {'id': 'sh3!CPageLoadInMission::Message', 'sym': '?Message@CPageLoadInMission@@UAEHHII@Z'},
    {'id': 'sh3!CPageLoadMenu::UpdateBar', 'sym': '?UpdateBar@CPageLoadMenu@@QAE_NXZ'},
    {'id': 'sh3!CPageLogs::Message', 'sym': '?Message@CPageLogs@@UAEHHII@Z'},
    {'id': 'sh3!CPageMain::ResetAlpha', 'sym': '?ResetAlpha@CPageMain@@UAEXXZ'},
    {'id': 'sh3!CPageMessage::CPageMessage', 'sym': '??0CPageMessage@@QAE@PAVMenuItem@@PBD@Z'},
    {'id': 'sh3!CPageMissionOrder::DrawObjectiveStates', 'sym': '?DrawObjectiveStates@CPageMissionOrder@@QAEHHPAX@Z'},
    {'id': 'sh3!CPageMissionOrder::DrawObjectives', 'sym': '?DrawObjectives@CPageMissionOrder@@QAEHHPAX@Z'},
    {'id': 'sh3!CPageMissionOrder::DrawOrders', 'sym': '?DrawOrders@CPageMissionOrder@@QAEHHPAX@Z'},
    {'id': 'sh3!CPageMuseum::Message', 'sym': '?Message@CPageMuseum@@UAEHHII@Z'},
    {'id': 'sh3!CPageMuseum::ShowUnit', 'sym': '?ShowUnit@CPageMuseum@@QAEXXZ'},
    {'id': 'sh3!CPageMuseum::UpdateCursor', 'sym': '?UpdateCursor@CPageMuseum@@QAEXXZ'},
    {'id': 'sh3!CPageNavalAcademy::Message', 'sym': '?Message@CPageNavalAcademy@@UAEHHII@Z'},
    {'id': 'sh3!CPageNavigationMap::UpdateTips', 'sym': '?UpdateTips@CPageNavigationMap@@QAE_NMMM@Z'},
    {'id': 'sh3!CPageNetSync::Action', 'sym': '?Action@CPageNetSync@@UAEXM@Z'},
]
