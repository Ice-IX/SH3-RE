// PageFinal.cpp -- the "Page final" menu page (mission results, 0x454e20-0x4565f0).
// TU and class names reconstructed.  The first three functions precede the constructor.
// Image: sh3.exe.  The end-of-mission / end-of-patrol page.  The outcome is CCareer::m_1fea58:
// 0x4d is a normal end (patrol finished, objectives met), values above 0x4d are the other end
// states (their titles are the titles[] table of ResetAlpha, index state - 0x4e).  Buttons:
// 0x20000003 returns to the game (command 12), 0x20000004 ends the mission / patrol.  In single
// missions and academy exams the page lists the failed and the completed objectives.
#include "PagesD_ext.h"
#include "PagesF_ext.h"
#include "PageFinal.h"
#include "../GameShared.h"
#include "PageBarracks.h"
#include "PagePatrolHist.h"
#include "../../FileManager/FileManager.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP4)
#include "../../CommunityPatches/CPHsieCrew.h"
#define CP_FINAL_HEADING()                  m_4334->m_text = (char*)cp::hooks::FinalHeadingText(m_4334->m_text);
#define CP_FINAL_DOCK_FOUND(name)           cp::hooks::UTankerDockFound(name);
#define CP_FINAL_DOCK_CHECK(text)           cp::hooks::UTankerDockCheck(text);
#define CP_FINAL_CREW_BEGIN(h, w, d)        int cpH = h, cpW = w, cpD = d; cp::hooks::SurrenderFinalCrew(&cpH, &cpW, &cpD);
#define CP_FINAL_CREW_H(h)                  cpH
#define CP_FINAL_CREW_W(w)                  cpW
#define CP_FINAL_CREW_D(d)                  cpD
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_FINAL_TITLE(id, text)            text
#define CP_FINAL_CONTINUE()
#define CP_FINAL_HEADING()
#define CP_FINAL_DOCK_FOUND(name)
#define CP_FINAL_DOCK_CHECK(text)
#define CP_FINAL_CREW_BEGIN(h, w, d)
#define CP_FINAL_CREW_H(h)                  h
#define CP_FINAL_CREW_W(w)                  w
#define CP_FINAL_CREW_D(d)                  d
#endif
#include "../../Stability/Stability.h"   // (in front of #line 15: no line moves)
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#line 15

// The objectives of the running mission (CGameSim+0x7e4; layout from sh3.exe).
struct CObjectiveD {
    char _pad_0[0x14];
    char* m_name;                       // +0x14
    int _18;
    int m_state;                        // +0x1c  0 failed, 1 done
    int m_result;                       // +0x20  string index - 0x243
};
struct CMissionObjectivesD {
    int m_0;
    int m_4;                            // +0x04  1: no time stop
    char _pad_8[0x27f0 - 8];
    CObjectiveD** m_items;              // +0x27f0
    int m_count;                        // +0x27f4
};
inline CMissionObjectivesD* Objectives()
{
    return *(CMissionObjectivesD**)((char*)g_pGame->m_sim + 0x7e4);
}

// The mission state (CGameSim+0x7ec) as this page reads it (layout from sh3.exe).
struct CMissionStateF {
    char _pad_0[0x14];
    int m_14, m_18;                     // +0x14  date, time
    char _pad_1c[0x6c - 0x1c];
    int m_6c, m_70, m_74;               // +0x6c
    int m_78, m_7c, m_80;               // +0x78  crew grades (0x440180)
    char _pad_84[0x88 - 0x84];
    int m_88;                           // +0x88  the player unit
    char _pad_8c[0x27b8 - 0x8c];
    CLogbook m_log;                     // +0x27b8  the patrol log (Log_%d.cfg)
    char _pad_27c8[0x2800 - 0x27c8];
    int m_2800, m_2804, m_2808, m_280c, m_2810, m_2814;   // +0x2800
};
inline CMissionStateF* MissionStateF(CGameSim* sim)
{
    return (CMissionStateF*)sim->m_7ec;
}

// CareerUtils.cpp (bool, as CareerUtils.h; every caller tests al).
bool IsCampaignOver();                          // 0x43deb0
void CountCrewGrades(int* a, int* b, int* c);   // 0x440180

// Career helpers (gameinfo.cpp; owner: the SH3 coordinator): CGameInfo and SCareer in ../GameShared.h.
// The radio reports object CRadioReports (OnPatrolEnd 0x490db0): PagesF_ext.h.
extern bool g_examPassed[5];                                                         // 0x5fd328
extern int g_startHour;                                                              // 0x5f5fc0
extern int g_startMinute;                                                            // 0x5f5fc4
void ReloadCareerState();                                                            // 0x43eca0
void UpdateCareerRank();                                                             // 0x440f10
void StartNewPatrol();                                                              // 0x4434a0
void SaveCareer();                                                                   // 0x4416c0
STAB_SWITCH(FixLateWarQuit, 1)          // SH3A-10
STAB_SWITCH(FixFlotillaBaseDocking, 0)  // SH3A-35
STAB_SWITCH(FixSaveExitFlag, 1)         // A3-G1-01
// A3-G1-01 (B, FixSaveExitFlag): the "Save and exit" flag m_1da37c (PageSaveInGame.cpp) counts only for the end
// state its QuitGame sets (0x4d); with a worse state (the boat was lost: 0x4e and up) the flag is a stale one from
// an earlier click and the patrol end / career end runs as in a fresh session.
#define SAVE_AND_QUIT() (g_pGame->m_sim->m_career->m_1da37c \
    && !(STAB_FIX(FixSaveExitFlag) && g_pGame->m_sim->m_career->m_1fea58 > 0x4d))
// SH3A-10 (B, FixLateWarQuit): a real date comparison (from 8 May 1945 on); the original tests month and
// day separately, so 1-7 June/July 1945 were not "war over".
#define WAR_OVER() (STAB_FIX(FixLateWarQuit) \
    ? (g_startYear * 10000 + g_startMonth * 100 + g_startDay >= 19450508) \
    : (g_startYear > 1945 || (g_startYear == 1945 && g_startMonth >= 5 && g_startDay >= 8)))




// FUNCTION: SH3 0x00454e20
void CPageFinal::SaveScrollOrigin()
{
    m_title = FindByID(0x20000005, NULL, false);
    m_subtitle = FindByID(0x20000008, NULL, false);
    for (int i = 0; i < 2; i++) {
        m_lines[i] = FindByID(0x20000001 + i, NULL, false);
        m_resultText[i] = FindByID(0x27d50001 + i, NULL, false);
        m_resultText[i]->m_text = NULL;
        m_432c[i] = FindByID(0x20000006 + i, NULL, false);
        m_buttons[i] = FindByID(0x20000003 + i, NULL, false);
        ((MenuButton*)m_buttons[i])->m_124 = 13;
    }
    m_4334 = FindByID(0x20000010, NULL, false);
    m_lines[1]->m_format = 2;
    m_lines[1]->m_text = NULL;
    m_4120 = FindByID(0x20000020, NULL, false);
    m_4120->m_format = 2;
    m_4120->m_text = NULL;
    m_44cc[0] = 0;
    m_buttons[1]->m_text = m_44cc;
    LinkMenuItemsH(2, true, m_buttons[0], m_buttons[1]);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00454f50
void CPageFinal::Refresh()
{
    CCareer* career = g_pGame->m_sim->m_career;
    ((CGameInfo*)career)->UpdateReports(&career->m_1fea58, (CGameSimView*)g_pGame->m_sim, 11.0f);
    MenuPage::Refresh();
    Show(false, 0, true);
    m_state = 0;
    Back();
    ShowGamePage(0x3f000000, true, 0);
    if (SH3Commands::IsContextActive("Final"))
        SH3Commands::PopContext();
    StopTime(false, false);
}

// FUNCTION: SH3 0x00454fd0
void CPageFinal::Action(float dt)
{
    if (m_state == 1) {
        MenuPage::Action(dt);
        if (SH3Commands::IsContextActive("Pause"))
            SH3Commands::PopContext();
        if (Objectives()->m_4 != 1 && m_timeStopFrames > 0)
            StopTime(--m_timeStopFrames == 0, false);
    }
}

// FUNCTION: SH3 0x00455040
CPageFinal::CPageFinal(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x20000000)
{
    m_closeOnFadeOut = true;
    for (int k = 0; k < 2; k++) {
        *(int*)m_text[k] = 0;
        m_results[k][0] = 0;
    }
    m_4124[0] = 0;
    if (g_5449b4)
        return;
    m_title = CreateMenuTextLarge(this, 0x20000005, -1);
    m_title->MoveTo(50.0f, 673.0f, 800.0f, 38.0f, 0);
    m_title->m_format = 4;
    ColorToQuat(0xdd5800ff, *(Quat*)m_title->m_tint, true);
    m_subtitle = CreateMenuTextA(this, 0x20000008, -1);
    m_subtitle->MoveTo(50.0f, 635.0f, 800.0f, 20.0f, 0);
    m_subtitle->m_format = 4;
    ColorToQuat(0xffffffff, *(Quat*)m_subtitle->m_tint, true);
    CreateMenuButtonRow(this, 2, m_buttons, 0x20000003, 0x23f, 530.0f, 62.0f, 250.0f, 0, 0, 0);
    for (int i = 0; i < 2; i++) {
        m_lines[i] = CreateMenuTextA(this, 0x20000001 + i, -1);
        m_lines[i]->MoveTo((float)(50 + i * 430), (float)(i ? 325 : 340), (float)(i ? 90 : 520), 300.0f, 0);
        ColorToQuat(0xffffffff, *(Quat*)m_lines[i]->m_tint, true);
        m_lines[i]->m_text = NULL;
        m_buttons[i]->m_format = 4;
        ((MenuButton*)m_buttons[i])->m_sounds[2] = 0xdd5800ff;
        ((MenuButton*)m_buttons[i])->m_sounds[3] = 0xdd5800ff;
        ((MenuButton*)m_buttons[i])->m_124 = 13;
        m_432c[i] = CreateMenuTextOrange(this, 0x20000006 + i, 0x241 + i);
        m_432c[i]->MoveTo(50.0f, (float)(603 - i * 115), 520.0f, 24.0f, 0);
        m_resultText[i] = CreateMenuScrollText(this, 0x27d50001 + i, "");
        m_resultText[i]->m_text = NULL;
        m_resultText[i]->MoveTo(50.0f, (float)(580 - i * 115), 520.0f, 85.0f, 0);
    }
    LinkMenuItemsH(2, true, m_buttons[0], m_buttons[1]);
    m_lines[1]->m_format = 2;
    m_4334 = CreateMenuTextOrange(this, 0x20000010, 0x248);
    m_4334->MoveTo(50.0f, 370.0f, 520.0f, 24.0f, 0);
    m_4120 = CreateMenuTextA(this, 0x20000020, -1);
    m_4120->MoveTo(275.0f, 235.0f, 295.0f, 32.0f, 0);
    ColorToQuat(0xffffffff, *(Quat*)m_4120->m_tint, true);
    m_4120->m_text = NULL;
    MenuStaticBmp* back = new MenuStaticBmp(this, NULL, 0x200000f0);
    back->SetBitmap(0, "data\\menu\\data\\scrollt_b.tga", 1, 9, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    back->m_frame = 4;
    back->MoveTo(20.0f, 748.0f, 984.0f, 728.0f, 0);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00455440 CPageFinal::`scalar deleting destructor'

// "End patrol" in a career (unless the player chose save-and-quit, m_1da37c) -- the patrol end:
//  1. the damage state is checked, the patrol log is saved to Log_<patrol>.cfg, crew
//     qualifications, the patrol renown (UpdateRenownInPatrol) and crew experience are updated
//     and the patrol is closed (StartNewPatrol: medals, promotions, Patrols.cfg);
//  2. docking: a friendly base within 25000 (FindNearbyBase; presumably metres) that is the
//     flotilla's base keeps the home base; any other friendly base becomes the new departure
//     point (m_base = -1, port name of that base); with no base in range the boat is brought home
//     below 100% realism, while at 100% realism the career ends (SCareer "Finished");
//  3. the career ends as well (-> "Page CareerHist") when the end state is worse than 0x4d (boat
//     lost etc.), the patrol renown is below basic.cfg [RENOWN] EndCampaign, or the war is over (WAR_OVER, which
//     also sets "WarOver");
//  4. the career record is rebuilt (ReloadCareerState), a new patrol area picked, the player's
//     rank evolved, the simulation clock set to the career date and the next patrol start saved.
// In an academy exam the score of the course is updated (the flak course scores differently) and
// the academy results saved.
// FUNCTION: SH3 0x00455480
int CPageFinal::Message(int msg, unsigned int id, unsigned int p)
{
    if (msg == BUTTON_RELEASED) {
        int course;
        switch (id) {
        case 0x20000004:
            g_pRadioReports->OnPatrolEnd(g_pGame->m_sim);
            if (g_gameMode == 1 || g_gameMode == 7) {
                if (SAVE_AND_QUIT()) {   // A3-G1-01
                    g_pGame->m_7a0 = 0x63000000;
                    g_pGame->LeaveGame();
                    break;
                }
                bool unused = false;
                g_pGame->m_sim->m_career->CheckDamageStatus(&g_pGame->m_sim->m_career->m_1fea58, (CGameSimView*)g_pGame->m_sim,
                    g_pGame->m_sim->m_career->IsPlayerAtSurface((CGameSimView*)g_pGame->m_sim), &unused);
                int patrol = g_pGame->m_sim->m_career->m_curPatrol;
                int cur = g_pGame->m_sim->m_career->GetCurrentCareer();
                if (g_pGame->m_sim->m_career->m_281838) {
                    g_pGame->m_sim->m_career->ReInitCareerFile(NULL);
                    g_pGame->m_sim->m_career->SaveCareer(g_pGame->m_sim->m_career->m_curPatrol, true);
                    g_pGame->m_sim->m_career->SaveAcademyResults();
                    g_pGame->m_sim->m_career->m_281838 = false;
                }
                g_pGame->m_sim->m_career->ReInitPatrolsFile(NULL);
                g_pGame->m_sim->m_career->m_curPatrol = patrol;
                g_pGame->m_7a0 = 0x8000000;
                char path[0x100];
                STAB_DO(char big[0x400]; sprintf(big, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName, g_pGame->m_sim->m_career->m_curPatrol); MissionStateF(g_pGame->m_sim)->m_log.Save(big)) STAB_ORIG(sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName,
                        g_pGame->m_sim->m_career->m_curPatrol))   // SH3A-18: the path built in 0x400 bytes
                STAB_ORIG(MissionStateF(g_pGame->m_sim)->m_log.Save(path))
                g_pGame->m_sim->m_career->ComputeCrewQualification();
                g_pGame->m_sim->m_career->m_1d9cec = true;
                g_pGame->m_sim->m_career->UpdateRenownInPatrol((CGameSimView*)g_pGame->m_sim);
                g_pGame->m_sim->m_career->EvolveCrewExperience();
                StartNewPatrol();
                g_pGame->m_sim->m_career->m_1d9e40 = g_pGame->m_sim->m_career->m_curPatrol - 1;
                ((CPagePatrolHist*)GetGameObject(0x8000000))->m_patrols->m_sel = g_pGame->m_sim->m_career->m_1d9e40;
                CBaseUnitD* base = FindNearbyBase(MissionStateF(g_pGame->m_sim)->m_88, g_pGame->m_sim->m_7e4,
                                                  MissionStateF(g_pGame->m_sim)->m_14,
                                                  MissionStateF(g_pGame->m_sim)->m_18, 25000.0f);
#define REC (g_pGame->m_sim->m_career->m_careers[cur][patrol])
                if (base) {
                    bool found = false;
                    for (int i = 0; i < 10; i++) {
                        int id = g_pGame->m_sim->m_career->m_1d9e48 + 0x2ee;
                        // SH3A-35 (B, FixFlotillaBaseDocking): any base of the flotilla's list counts as
                        // home (the original compared the current home base ten times; i was unused)
                        if (STAB_FIX(FixFlotillaBaseDocking)) {
                            CCareer* fc = g_pGame->m_sim->m_career;
                            int fl = fc->m_flotList[fc->m_flotSel] - 0x386;
                            if (i < fc->m_flotillas[fl].m_nPeriods && fc->m_flotillas[fl].m_bases[i] > 0
                                && g_MenuStrings.GetString(fc->m_flotillas[fl].m_bases[i])   // A2-B-06: a base id without a menu string is no match
                                && !strcmpi(base->m_name, g_MenuStrings.GetString(fc->m_flotillas[fl].m_bases[i]))) {
                                found = true;
                                break;
                            }
                        }
                        if (!strcmpi(base->m_name, g_MenuStrings.GetString(id))) {
                            found = true;
                            break;
                        }
                    }
                    if (found) {
                        REC.m_16c = g_pGame->m_sim->m_career->m_1d9e48;
                        g_pGame->m_sim->m_career->m_base = REC.m_16c;
                    } else {
                    REC.m_170 = base->m_x;
                    g_pGame->m_sim->m_career->m_1d9e50 = REC.m_170;
                    REC.m_178 = base->m_y;
                    g_pGame->m_sim->m_career->m_departurePointLat = REC.m_178;
                    REC.m_180 = base->m_heading;
                    g_pGame->m_sim->m_career->m_1d9e60 = REC.m_180;
                    REC.m_16c = -1;
                    g_pGame->m_sim->m_career->m_base = -1;
                    strcpy(REC.m_portName, base->m_name);
                    }
                } else if (GetGameplaySettings()->GetCurrentRealismPercentage() < 100) {
                    REC.m_16c = g_pGame->m_sim->m_career->m_1d9e48;
                    g_pGame->m_sim->m_career->m_base = REC.m_16c;
                } else {
                    REC.m_5c8 = true;
                }
                if (g_pGame->m_sim->m_career->m_1fea58 > 0x4d
                    || g_pGame->m_sim->m_career->m_patrols[cur][patrol].m_renown < g_pGame->m_sim->m_career->m_endCampaign
                    || WAR_OVER()) {
                    g_pGame->m_7a0 = 0x9000000;
                    ((MenuPage*)g_pGame->m_children->sRuntimeInstance::FindByID(0x9000000, 0, 0))->m_escPage = 0x63000000;
                    REC.m_5c8 = true;
                    if (WAR_OVER())
                        REC.m_5c9 = true;
                }
#undef REC
                if (SAVE_AND_QUIT())   // A3-G1-01
                    g_pGame->m_7a0 = 0x63000000;
                ReloadCareerState();
                UpdateCareerRank();
                g_pGame->m_sim->m_career->EvolvePlayerRank(true);
                g_pGame->m_sim->m_career->m_1d9cf7 = true;
                if (g_gameMode == 7)
                    g_gameMode = 1;
                SYSTEMTIME* st = (SYSTEMTIME*)g_pGame->m_sim->m_time;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wYear = (WORD)g_startYear;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wMonth = (WORD)g_startMonth;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wDay = (WORD)g_startDay;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wHour = (WORD)g_startHour;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wMinute = (WORD)g_startMinute;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wSecond = 0;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wMilliseconds = 0;
                ((SYSTEMTIME*)g_pGame->m_sim->m_time)->wDayOfWeek = 0;
                FILETIME ft;
                SystemTimeToFileTime((SYSTEMTIME*)g_pGame->m_sim->m_time, &ft);
                FileTimeToSystemTime(&ft, (SYSTEMTIME*)g_pGame->m_sim->m_time);
                SaveCareer();
            } else if (g_gameMode == 2 && g_examPassed[course = g_pGame->m_sim->m_career->m_academyCourse]) {
                switch (course) {
                case 0:
                case 1:
                case 3:
                case 4:
                    g_pGame->m_sim->m_career->UpdateExamScore((CGameSimView*)g_pGame->m_sim, true);
                    break;
                case 2:
                    g_pGame->m_sim->m_career->UpdateExamScore((CGameSimView*)g_pGame->m_sim, false);
                    break;
                }
                g_pGame->m_sim->m_career->EvolvePlayerRank(false);
                g_pGame->m_sim->m_career->SaveAcademyResults();
                goto leave;
            }
        leave:
            g_pGame->LeaveGame();
            break;
        case 0x20000003: CP_FINAL_CONTINUE()
            if (SH3Commands::IsContextActive("Final"))
                SH3Commands::PopContext();
            SH3Commands::PostCommand(12, 0, 0, 0);
            g_pGame->m_sim->m_career->m_1feaca = true;
            break;
        }
    }
    return MenuGroup::Message(msg, id, p);
}

// The statistics column: with `sunk' the heading 0x246 into buf and the crew line (format 0x201,
// six counters of the mission state, the last three the crew counts by health) into out;
// otherwise the six result counters at mission state +0x2800 (format 0x247).
// FUNCTION: SH3 0x00455d30
void CPageFinal::FormatStats(char* buf, CGameSim* sim, bool sunk, char* out)
{
    char* fmt;
    if (sunk) {
        // UI-12: buf is m_text[i] (0x2000 bytes), out m_4124 (0x200), the one caller's buffers (ResetAlpha)
        STAB_DO(StabFmtCut(buf, 0x2000, g_MenuStrings.GetString(0x246), "", 0)) STAB_ORIG(sprintf(buf, g_MenuStrings.GetString(0x246))) CP_FINAL_CREW_BEGIN(MissionStateF(sim)->m_78, MissionStateF(sim)->m_7c, MissionStateF(sim)->m_80)
        fmt = g_MenuStrings.GetString(0x201);
        if (StabOn())   // UI-12
            StabFmtCut(out, 0x200, fmt, "dddddd", 0, MissionStateF(sim)->m_6c, MissionStateF(sim)->m_70, MissionStateF(sim)->m_74,
                       CP_FINAL_CREW_H(MissionStateF(sim)->m_78), CP_FINAL_CREW_W(MissionStateF(sim)->m_7c), CP_FINAL_CREW_D(MissionStateF(sim)->m_80));
        else
        sprintf(out, fmt, MissionStateF(sim)->m_6c, MissionStateF(sim)->m_70, MissionStateF(sim)->m_74,
                CP_FINAL_CREW_H(MissionStateF(sim)->m_78), CP_FINAL_CREW_W(MissionStateF(sim)->m_7c), CP_FINAL_CREW_D(MissionStateF(sim)->m_80));
        return;
    }
    fmt = g_MenuStrings.GetString(0x247);
    if (StabOn())   // UI-12
        StabFmtCut(buf, 0x2000, fmt, "dddddd", 0, MissionStateF(sim)->m_2804, MissionStateF(sim)->m_2808, MissionStateF(sim)->m_2800,
                   MissionStateF(sim)->m_2810, MissionStateF(sim)->m_2814, MissionStateF(sim)->m_280c);
    else
    sprintf(buf, fmt, MissionStateF(sim)->m_2804, MissionStateF(sim)->m_2808, MissionStateF(sim)->m_2800,
            MissionStateF(sim)->m_2810, MissionStateF(sim)->m_2814, MissionStateF(sim)->m_280c);
}

// "<objective> -> <result>" lines: failed objectives (state 0) in the first box, completed
// (state 1) in the second.
// FUNCTION: SH3 0x00455df0
void CPageFinal::FillResults()
{
    int k;
    for (k = 0; k < 2; k++)
        m_results[k][0] = 0;
    for (int i = 0; i < Objectives()->m_count; i++) {
        CObjectiveD* o = Objectives()->m_items[i];
        if (STAB_SEL(o->m_state == 0 && m_results[0] + strlen(m_results[0]) + (o->m_name ? strlen(o->m_name) : 6) + (MenuStr(o->m_result + 0x243) ? strlen(MenuStr(o->m_result + 0x243)) : 6) + 6 <= (char*)this + sizeof(*this), o->m_state == 0)) {   // SH3A-05: a line that would pass the end of the page object is dropped (in-object spills as before); A2-EXE-04: a NULL name counts as "(null)", as sprintf prints it
            sprintf(m_results[0] + strlen(m_results[0]), "%s -> %s\n", o->m_name,
                    MenuStr(o->m_result + 0x243));
            m_resultText[0]->SetText(m_results[0]);
        }
        if (STAB_SEL(o->m_state == 1 && m_results[1] + strlen(m_results[1]) + (o->m_name ? strlen(o->m_name) : 6) + (MenuStr(o->m_result + 0x243) ? strlen(MenuStr(o->m_result + 0x243)) : 6) + 6 <= (char*)this + sizeof(*this), o->m_state == 1)) {   // SH3A-05; A2-EXE-04: a NULL name counts as "(null)", as sprintf prints it
            sprintf(m_results[1] + strlen(m_results[1]), "%s -> %s\n", o->m_name,
                    MenuStr(o->m_result + 0x243));
            m_resultText[1]->SetText(m_results[1]);
        }
    }
    if (!m_resultText[0]->m_text)
        m_resultText[0]->SetText("");
    if (!m_resultText[1]->m_text)
        m_resultText[1]->SetText("");
}

inline CCareer* CareerF()
{
    return g_pGame->m_sim->m_career;
}

// Opening the page: single missions / academy show the objectives and the outcome title; in a
// career a normal end shows "dock at <base>" (string 0x97) when a friendly base is within 25000,
// else the "return to base" (below 100% realism) or "end patrol" text; abnormal ends show their
// title.  The page then freezes the game view (time stopped two frames later, "Final" context).
// FUNCTION: SH3 0x00455f60 (the end state read into an int in both branches; the title's string id is a local behind an assertion, `__assume` in release: FITTED text, codegen-recipes item 160 -- the id stays a colourer variable, so the titles[] load is no rotation pick, and it is one more register value in the block that decides the 0x98 strcpy's dl / ecx)
void CPageFinal::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_MenuInput.RestoreModal();
    m_4120->m_text = m_4124;
    m_lines[0]->m_text = m_text[0];
    m_lines[1]->m_text = m_text[1];
    int titles[8];
    titles[0] = 0x230;
    titles[1] = 0x231;
    titles[2] = 0x230;
    titles[3] = 0x231;
    titles[4] = 0x19e;
    titles[5] = 0x232;
    titles[6] = 0x233;
    if (IsCampaignOver())
        titles[7] = g_pGame->m_sim->m_career->Get1fea8c() ? 0x238 : 0x222;
    else
        titles[7] = 0x239;
    int i;
    if (g_gameMode == 0 || g_gameMode == 6 || g_gameMode == 2) {
        FillResults();
        int st = g_pGame->m_sim->m_career->m_1fea58;
        if (st == 0x4d) {
            m_subtitle->MenuText::SetText(g_MenuStrings.GetString(0x223));
            m_buttons[0]->m_state = 1;
        } else {
            int id = STAB_SEL(st < 0x4e || st > 0x55 ? 0x239 : titles[st - 0x4e], titles[st - 0x4e]); __assume(id);   // SH3A-06: an end state from a damaged save
            m_subtitle->MenuText::SetText(CP_FINAL_TITLE(id, g_MenuStrings.GetString(id)));
            m_buttons[0]->m_state = 0;
        }
        m_title->m_state = 1;
        m_subtitle->m_state = 1;
        for (i = 0; i < 2; i++) {
            m_resultText[i]->m_state = 1;
            m_432c[i]->m_state = 1;
            m_lines[i]->MoveTo((float)(50 + i * 430), (float)(i ? 325 : 340), (float)(i ? 90 : 520), 300.0f, 0);
        }
        m_4120->MoveTo(275.0f, 235.0f, 295.0f, 32.0f, 0);
        m_4334->MoveTo(50.0f, 370.0f, 520.0f, 24.0f, 0);
        strcpy(m_44cc, g_MenuStrings.GetString(0x240));
    } else if (g_gameMode == 1 || g_gameMode == 7) {
        for (i = 0; i < 2; i++) {
            m_resultText[i]->m_state = 0;
            m_432c[i]->m_state = 0;
            m_lines[i]->MoveTo((float)(50 + i * 430), (float)(i ? 525 : 540), (float)(i ? 90 : 520), 300.0f, 0);
        }
        m_4120->MoveTo(275.0f, 435.0f, 295.0f, 32.0f, 0);
        m_4334->MoveTo(50.0f, 570.0f, 520.0f, 24.0f, 0);
        int st = g_pGame->m_sim->m_career->m_1fea58;
        if (st > 0x4d) {
            int id = STAB_SEL(st > 0x55 ? 0x239 : titles[st - 0x4e], titles[st - 0x4e]); __assume(id);   // SH3A-06
            m_subtitle->MenuText::SetText(CP_FINAL_TITLE(id, g_MenuStrings.GetString(id)));
            g_pGame->m_sim->m_career->m_1da35c = false;
            m_title->m_state = 1;
            m_subtitle->m_state = 1;
            m_buttons[0]->m_state = 0;
            strcpy(m_44cc, g_MenuStrings.GetString(0x98));
        } else {
            m_buttons[0]->m_state = 1;
            m_title->m_state = 0;
            m_subtitle->m_state = 0;
            CGameSim* sim = g_pGame->m_sim;
            CMissionStateF* s = MissionStateF(sim);
            CBaseUnitD* base = FindNearbyBase(s->m_88, sim->m_7e4, s->m_14, s->m_18, 25000.0f);
            if (base) {
                char* fmt = g_MenuStrings.GetString(0x97);
                STAB_DO(StabFmtCut(m_44cc, sizeof(m_44cc), fmt, "s", StabSLen(base->m_name), base->m_name)) STAB_ORIG(sprintf(m_44cc, fmt, base->m_name)) CP_FINAL_DOCK_FOUND(base->m_name)   // UI-12
                g_pGame->m_sim->m_career->m_1da35c = true;
            } else {
                if (GetGameplaySettings()->GetCurrentRealismPercentage() < 100)
                    strcpy(m_44cc, g_MenuStrings.GetString(0x240));
                else
                    strcpy(m_44cc, g_MenuStrings.GetString(0x98));
                g_pGame->m_sim->m_career->m_1da35c = false;
            }
        }
        if (SAVE_AND_QUIT())   // A3-G1-01
            strcpy(m_44cc, g_MenuStrings.GetString(0xaf));
    }
    int state = g_pGame->m_sim->m_career->m_1fea58;
    if (state != 0x52 && state != 0x4d && state != 0x55)
        ((CPageBarracks*)g_pGame->m_100)->RefreshAll();
    CMissionStateF* st = MissionStateF(g_pGame->m_sim);
    CountCrewGrades(&st->m_78, &st->m_7c, &st->m_80); CP_FINAL_DOCK_CHECK(m_44cc) CP_FINAL_HEADING()
    for (i = 0; i < 2; i++)
        FormatStats(m_text[i], g_pGame->m_sim, !i, m_4124);
    Show(true, 0, true);
    GetTimeComprManager()->vf06(1, 1.0f);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0, 0);
    SendGameMessage(0x3f000000, 0xaaaa1003, 0x100, 0, 0);
    SendGameMessage(0x3f000000, 0xaaaa1003, 0x200, 0, 0);
    EnterContext("Final");
    m_timeStopFrames = 2;
    ShowGamePage(0x3f000000, false, 0);
    SendGameMessage(0x22000000, 0xaaaa0022, 2, 1, 0);
}
