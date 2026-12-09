#include "StdAfx.h"  // PageCampaign.cpp -- the "Page Campaign" menu page (0x46c2f0-0x46d56f): the briefing of
// the next patrol of the career; the edit button lets the player change Patrols.cfg and
// Careers.cfg with Notepad.  TU and class names reconstructed.  Image: sh3.exe.
// Buttons: start patrol (0x18000002, -> "Page game" 0x6b000000), realism settings (0x18000004,
// -> "Page gameplay settings" 0x6e000000), back (0x1800001c, -> career hub).  The edit button
// (0x18000007) is hidden by SaveScrollOrigin: a developer test path left in the shipped code.
#include "PagesK_ext.h"
#include "PageCampaign.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
// The career object, read through the game every time
#define CAREER ((CCareer*)g_pGame->m_sim->m_gameInfo)
#include "../../Utils/GameplaySettings.h"

// FUNCTION: SH3 0x0046c2f0
CPageCampaign::CPageCampaign(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x18000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x04000000;
}

// FUNCTION: SH3 0x0046c340
void CPageCampaign::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1800001c, NULL, false);
    m_backHighlight = FindByID(0x1800001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_110 = FindByID(0x18000008, NULL, false);
    m_start = FindByID(0x18000002, NULL, false);
    m_edit = FindByID(0x18000007, NULL, false);
    m_desc = FindByID(0x18000003, NULL, false);
    m_desc->m_text = m_descText;
    m_descText[0] = 0;
    m_realism = FindByID(0x18000001, NULL, false);
    m_realismText[0] = 0;
    m_realism->m_text = m_realismText;
    m_2c68 = FindByID(0x18000004, NULL, false);
    m_date = FindByID(0x18000006, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    m_edit->m_state = 0;
    LinkMenuItemsH(3, true, m_start, m_2c68, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// Writes the start record of the coming patrol (UpdateCareerStatus) and shows its description.
// FUNCTION: SH3 0x0046c470
void CPageCampaign::UpdateDescription()
{
    UpdateCareerStatus();
    int cur = CAREER->m_curPatrol;
    int career = CAREER->GetCurrentCareer();
    strcpy(m_descText, CAREER->m_patrols[career][cur].m_desc);
}

// FUNCTION: SH3 0x0046c4d0
void CPageCampaign::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    m_start->m_fadeSpeed = 0;
    m_start->Show(false, 0, true);
}

// Scalar deleting destructor (the destructor is an empty inline one):
// FUNCTION: SH3 0x0046c510 CPageCampaign::`scalar deleting destructor'

// Starts the next patrol of the career: grows the patrol tables when they are full and
// fills in the new patrol's record.
// Used only by the edit (test) path below.  Like UpdatePortDate, the port stay moves the date
// on when fewer days than CCareer::m_1d9904 have been spent in port; the hull state starts at 100%.
// FUNCTION: SH3 0x0046c550 -- FITTED: int locals for the grown table sizes (codegen-recipes item 21) and the date/time arguments computed into locals before g_daysAtBase = 0 (the store follows the argument loads in the original)
void CPageCampaign::NewPatrol()
{   (void)&MenuStr;   // FITTED: no code; a PCH-inline reference that defers NewPatrol behind ??_G (sh3.exe order)
    CareerK()->m_curPatrol++;
    if (CareerK()->m_curPatrol >= CareerK()->m_nPatrols) {
        void* tmp[111];
        int i;
        for (i = 0; i < 111; i++)
            { int n = CareerK()->m_nPatrols + 25; tmp[i] = EngAlloc(n * sizeof(SPatrol), NULL, 0); }
        STAB_DO(for (i = 0; i < 111 && tmp[i]; i++) ; if (i < 111) { for (i = 0; i < 111; i++) { if (tmp[i]) EngFree(tmp[i]); } goto stabNoGrowP23; }) for (i = 0; i < 111; i++)   // SH3A-23: an allocation failed: keep the old tables
            memcpy(tmp[i], CareerK()->m_patrols[i], CareerK()->m_nPatrols * sizeof(SPatrol));
        for (i = 0; i < 111; i++)
            EngFree(CareerK()->m_patrols[i]);
        for (i = 0; i < 111; i++) {
            int n = CareerK()->m_nPatrols + 25; void* p = STAB_SEL(tmp[i], EngAlloc(n * sizeof(SPatrol), NULL, 0));   // SH3A-23: the grown copy becomes the table
            CareerK()->m_patrols[i] = (SPatrol*)p;
        }
        for (i = 0; i < 111; i++)
            STAB_ORIG(memcpy(CareerK()->m_patrols[i], tmp[i], CareerK()->m_nPatrols * sizeof(SPatrol)))
        for (i = 0; i < 111; i++)
            STAB_ORIG(EngFree(tmp[i]))
        CareerK()->m_nPatrols += 25;
    } STAB_DO(stabNoGrowP23: ;)   // SH3A-23
    if (CareerK()->m_curPatrol >= CareerK()->m_nCareerSlots) {
        void* tmp[111];
        int i;
        for (i = 0; i < 111; i++)
            { int n = STAB_SEL((CareerK()->m_nCareerSlots > CareerK()->m_nPatrols ? CareerK()->m_nCareerSlots : CareerK()->m_nPatrols), CareerK()->m_nPatrols) + 25; tmp[i] = EngAlloc(n * sizeof(SCareer), NULL, 0); }   // SH3A-23: room for the own count
        STAB_DO(for (i = 0; i < 111 && tmp[i]; i++) ; if (i < 111) { for (i = 0; i < 111; i++) { if (tmp[i]) EngFree(tmp[i]); } goto stabNoGrowC23; }) for (i = 0; i < 111; i++)   // SH3A-23
            memcpy(tmp[i], CareerK()->m_careers[i], CareerK()->m_nCareerSlots * sizeof(SCareer));
        for (i = 0; i < 111; i++)
            EngFree(CareerK()->m_careers[i]);
        for (i = 0; i < 111; i++) {
            int n = CareerK()->m_nPatrols + 25; void* p = STAB_SEL(tmp[i], EngAlloc(n * sizeof(SCareer), NULL, 0));   // SH3A-23
            CareerK()->m_careers[i] = (SCareer*)p;
        }
        for (i = 0; i < 111; i++)
            STAB_ORIG(memcpy(CareerK()->m_careers[i], tmp[i], CareerK()->m_nCareerSlots * sizeof(SCareer)))
        for (i = 0; i < 111; i++)
            STAB_ORIG(EngFree(tmp[i]))
        CareerK()->m_nCareerSlots += 25;
    } STAB_DO(stabNoGrowC23: ;)   // SH3A-23
    int career = CAREER->GetCurrentCareer();
    int idx = CAREER->m_curPatrol - 1;
    if (g_daysAtBase < CAREER->m_nbDaysInBase && CAREER->m_curPatrol != 0) {
        long date, time;
        long d0 = (CAREER->m_patrols[career][idx - 1].m_endYear * 100 + CAREER->m_patrols[career][idx - 1].m_endMonth) * 100
                                    + CAREER->m_patrols[career][idx - 1].m_endDay;
        long t0 = CAREER->m_patrols[career][idx - 1].m_endHour * 100 + CAREER->m_patrols[career][idx - 1].m_endMin;
        g_daysAtBase = 0;
        AddMinutesToDateAndTime(d0, t0, CAREER->m_nbDaysInBase * 1440, &date, &time);
        g_startYear = date / 10000;
        g_startMonth = (date - g_startYear * 10000) / 100;
        g_startDay = date - (g_startYear * 100 + g_startMonth) * 100;
        g_startHour = time / 100;
        g_startMinute = time - g_startHour * 100;
    }
    CAREER->m_patrols[career][idx].m_patrolNumber = idx;
    CAREER->m_patrols[career][idx].m_startYear = g_startYear;
    CAREER->m_patrols[career][idx].m_startMonth = g_startMonth;
    CAREER->m_patrols[career][idx].m_startDay = g_startDay;
    CAREER->m_patrols[career][idx].m_startHour = g_startHour;
    CAREER->m_patrols[career][idx].m_startMin = g_startMinute;
    SYSTEMTIME st;
    GetLocalTime(&st);
    CAREER->m_patrols[career][idx].m_realYear = st.wYear;
    CAREER->m_patrols[career][idx].m_realMonth = st.wMonth;
    CAREER->m_patrols[career][idx].m_realDay = st.wDay;
    CAREER->m_patrols[career][idx].m_realHour = st.wHour;
    CAREER->m_patrols[career][idx].m_realMin = st.wMinute;
    CAREER->m_patrols[career][idx].m_subType = g_CampaignMode;
    CAREER->m_patrols[career][idx].m_subVersion = g_subVersion;
    UpdateFlotillaBase();
    CAREER->m_patrols[career][idx].m_startLocation = CAREER->m_startLocation + 750;
    CAREER->m_patrols[career][idx].m_endLocation = CAREER->m_startLocation + 750;
    strcpy(CAREER->m_patrols[career][idx].m_subName, CAREER->m_subUnitName);
    CAREER->m_patrols[career][idx].m_flotilla = CAREER->m_flotList[CAREER->m_flotillaIdx];
    CAREER->m_patrols[career][idx].m_5f44 = 100.0f;
    CAREER->SavePatrolsSection(CAREER->m_curPatrol - 1, CAREER->GetCurrentCareer(), &g_patrolsIni, 0);
}

// Start patrol: writes the player submarine file; refused (string 0x79d) after 1945 and in 1945
// when month >= 5 and day >= 8 (the test is per field, so e.g. 3 June 1945 still passes).
// The crew counts are recounted and checked against the boat's limits (CheckCareerStart), the
// patrol start is saved, the per-patrol save folders of later patrols are deleted and the game
// page opens.  Edit (test path): opens Patrols.cfg in Notepad, waits, re-reads it and rebuilds
// the career from the edited patrol (date, renown, rank, crew, equipment), then the same for
// Careers.cfg.
STAB_SWITCH(FixLateWarQuit, 1)          // SH3A-10
// FUNCTION: SH3 0x0046cd10
int CPageCampaign::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Campaign", msg, id, p);
    WCHAR cmdBuf[MAX_PATH / 2] = {0};
    WCHAR dirBuf[MAX_PATH / 2] = {0};
    char* cmd = (char*)cmdBuf;
    char* dir = (char*)dirBuf;
    STARTUPINFO si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    char path[0x100];
    char buf[0x400];
    switch (msg) {
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0x1800001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x18000005 == 0)
            m_backHighlight->m_state = 0;
        break;
    case 0xaaaa0004:                    // BUTTON_RELEASED
        switch (id) {
        case 0x18000004:
            ((MenuPage*)GetGameObject(0x6e000000))->m_escPage = 0x18000000;
            Open(0x6e000000, 0);
            break;
        case 0x1800001c:
            Open(0x04000000, 0);
            break;
        case 0x18000007: {
            if (CAREER->m_281838) {
                CAREER->ReInitCareerFile(0);
                CAREER->SaveCareer(CAREER->m_curPatrol, true);
                CAREER->SaveAcademyResults();
                CAREER->m_281838 = false;
            }
            CAREER->ReInitPatrolsFile(0);
            NewPatrol();
            CAREER->m_1d9cec = true;
            strcat(cmd, "Notepad.exe ");
            GetCurrentDirectoryA(MAX_PATH, dir);
            sprintf(path, "\"%s\\data\\cfg\\Careers\\%s\\Patrols.cfg\"", GetUserPath(), g_PlayerName);
            strcat(cmd, path);
            CreateProcessA(NULL, cmd, NULL, NULL, FALSE, NORMAL_PRIORITY_CLASS, NULL, dir, &si, &pi);
            WaitForSingleObject(pi.hProcess, INFINITE);
            CAREER->ReInitPatrolsFile(0);
            int career = CAREER->GetCurrentCareer();
            int idx = CAREER->m_curPatrol - 1;
            g_startYear = CAREER->m_patrols[career][idx].m_endYear;
            g_startMonth = CAREER->m_patrols[career][idx].m_endMonth;
            g_startDay = CAREER->m_patrols[career][idx].m_endDay;
            g_startHour = CAREER->m_patrols[career][idx].m_endHour;
            g_startMinute = CAREER->m_patrols[career][idx].m_endMin;
            UpdateCareerDate();
            ReloadCareerState();
            CAREER->SaveCareer(CAREER->m_curPatrol - 1, true);
            CAREER->UpdateRenownForTest(g_pGame->m_sim);
            CAREER->SavePatrolsSection(CAREER->m_curPatrol - 1, CAREER->GetCurrentCareer(), &g_patrolsIni, 0);
            sprintf(path, "\"%s\\data\\cfg\\Careers\\%s\\Careers.cfg\"", GetUserPath(), g_PlayerName);
            cmd[0] = 0;
            strcat(cmd, "Notepad.exe ");
            strcat(cmd, path);
            CreateProcessA(NULL, cmd, NULL, NULL, FALSE, NORMAL_PRIORITY_CLASS, NULL, dir, &si, &pi);
            WaitForSingleObject(pi.hProcess, INFINITE);
            CAREER->LoadCareerEquipment();
            CAREER->ReInitCareerFile(0);
            ReloadCareerState();
            CAREER->ComputeCrewQualification();
            CAREER->ResetCareerEquipment();
            CAREER->EvolveCrewExperience();
            CAREER->SaveCareer(CAREER->m_curPatrol - 1, true);
            CAREER->m_crtPort = CAREER->m_patrols[career][idx].m_endLocation - 750;
            UpdateCareerRank();
            UpdateDescription();
            CAREER->EvolvePlayerRank(true);
            CAREER->m_1d9cf7 = true;
            break;
        }
        case 0x18000002:
            LoadPlayerSubmarine(true);
            // SH3A-10 (B, FixLateWarQuit): a real date comparison (before 8 May 1945); the per-field test let
            // e.g. 3 July 1945 through, and the flotilla search then quit the game (exit(0))
            if (STAB_FIX_SEL(FixLateWarQuit, g_startYear * 10000 + g_startMonth * 100 + g_startDay < 19450508,
                             g_startYear <= 1945 && (g_startYear != 1945 || g_startMonth < 5 || g_startDay < 8))) {
                PrepareCareerStart();
                ((CPageBarracks*)GetGameObject(0x67000000))->ResetCrewState();
                if (CheckCareerStart()) {
                    UpdateCareerDate();
                    SaveCareer();
                    for (int i = CAREER->m_curPatrol; i < CAREER->m_nPatrols; i++) {
                        sprintf(buf, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
                        CAREER->DeleteFolder(buf);
                    }
                    Open(0x6b000000, 0);
                }
            } else {
                g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x79d));
                // A3-SIDE-06 (FixLateWarQuit): a career that stands in port past the war's end (a 1.4b save docked on
                // 1-7 June 1945 with flotilla 7, or refit days up to 8 / 9 May) only got this box at every "Start
                // patrol" and was never closed.  Close it as the patrol end does (PageFinal.cpp: "Finished" and
                // "WarOver" of the last patrol's record, Careers.cfg) and show the career summary.
                if (STAB_FIX(FixLateWarQuit) && CAREER->m_curPatrol > 0) {
                    int career = CAREER->GetCurrentCareer();
                    int last = CAREER->m_curPatrol - 1;
                    // A3-REV-02: re-open Careers.cfg first, as PageFinal does before its SaveCareer.  ReInitCareerFile
                    // ends in ReadCareerFile, which reads "Finished" / "WarOver" back from the file, so the two flags
                    // are set after it (set before, they were read back as false and the career was not closed)
                    CAREER->ReInitCareerFile(NULL);
                    CAREER->m_careers[career][last].m_5c8 = true;
                    CAREER->m_careers[career][last].m_5c9 = true;
                    CAREER->SaveCareer(last, false);
                    ((MenuPage*)GetGameObject(0x9000000))->m_escPage = 0x63000000;
                    Open(0x9000000, 0);
                }
            }
            break;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// On opening: realism percentage (string 0x7b1), the career date and the patrol description.
// FUNCTION: SH3 0x0046d4a0
void CPageCampaign::ResetAlpha()
{
    (*(MenuItem**)((char*)FindGameObjectL(0x62000000) + 0x108))->m_state = 0;
    m_backHighlight->m_state = 0;
    char* fmt = g_MenuStrings.GetString(0x7b1);
    STAB_DO(StabFmtCut(m_realismText, sizeof(m_realismText), fmt, "d", 0, GetGameplaySettings()->GetCurrentRealismPercentage())) STAB_ORIG(sprintf(m_realismText, fmt, GetGameplaySettings()->GetCurrentRealismPercentage()))   // UI-12
    char* month = g_MenuStrings.GetString(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    UpdateDescription();
}

typedef char size_check_CPageCampaign[sizeof(CPageCampaign) == 0x2ca4 ? 1 : -1];
