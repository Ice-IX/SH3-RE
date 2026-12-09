#include "StdAfx.h"  // PageCareerNew.cpp -- "Page career new" (id 0x03000000).
// TU name reconstructed; code 0x450790-0x45110f, .rdata 0x5216b8-0x521777.
// Message (0x450920) and ResetAlpha (0x450de0) call the CCareer methods of
// gameinfo.cpp (0x4e02c0, 0x4e06d0, 0x4efe80, 0x4f02c0, 0x4f05c0, 0x4f8b90, 0x4f8d70, 0x4f8f80).
// Image: sh3.exe.  The career entry page for the selected player name: "New career"
// (0x3000001, -> "Page career main"), "Load" (0x3000002, -> "Page Load_Career" 0x17000000) and
// "Continue" (0x3000005, back to the career hub in port).  Back goes to "Page SetPlayerName".
#include "PageCareerNew.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#include "../../Stability/Stability.h"
STAB_SWITCH(FixNewCareerCancel, 1)      // A3-G1-03
#line 9

// FUNCTION: SH3 0x00450790
CPageCareerNew::CPageCareerNew(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x03000000)
{
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x004507e0
void CPageCareerNew::SaveScrollOrigin()
{
    m_back = FindByID(0x300001c, 0, 0);
    m_highlight = FindByID(0x300001d, 0, 0);
    m_highlight->m_state = 0;
    for (int i = 0; i < 2; i++) {
        m_buttons[i] = (MenuButton*)FindByID(0x3000001 + i, 0, 0);
        m_buttons[i]->m_124 = 13;
    }
    m_110 = (MenuButton*)FindByID(0x3000005, 0, 0);
    m_110->m_124 = 13;
    m_110->m_state = 0;
    m_title = FindByID(0x3000003, 0, 0);
    m_21c = FindByID(0x3000004, 0, 0);
    LinkMenuItemsV(4, true, m_buttons[0], m_buttons[1], m_110, m_back);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004508e0 CPageCareerNew::`scalar deleting destructor'

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30).
void CPageCareerNew::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}

#include "PageMessage.h"
#include "PageUboat.h"

extern CIniFile g_subIni_8; struct SCareerMedals; extern SCareerMedals g_5f5fc8;   // 0x5fdf18  Patrols_0.cfg (game/gameinfo.cpp); 0x5f5fc8 (gameinfo.cpp: the days in base, then the awarded medals, one object)
#define g_daysAtBase (*(int *)&g_5f5fc8)    // 0x5f5fc8

// New career: resets the days in port, experience and rank (rank 10) and, if this player already
// has patrols, asks before deleting that career.  Continue: when the current patrol has a section
// in Patrols_0.cfg (a patrol in progress) it is loaded (mode 3 with save games, else 1) and the
// hub opens; otherwise the career dates are restored from the last patrol, and a finished career
// (SCareer::m_5c8 "Finished") goes to the career history page with a message instead.
// FUNCTION: SH3 0x00450920
int CPageCareerNew::Message(int msg, unsigned int id, unsigned int p)
{
    char section[36];
    char path[0x400];
    TraceMenuMessage("CareerNew", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:
        switch (id) {
        case 0x3000001: {
            // A3-G1-03 (B, FixNewCareerCancel): the resets after the confirmation (a "No" kept the zero experience,
            // rank 10 and the "NULL" emblem, and SaveCareer then wrote them into the current career's record)
            if (!STAB_FIX(FixNewCareerCancel)) {
            g_daysAtBase = CareerC()->m_nbDaysInBase;
            g_playerExperience = 0;
            g_PlayerRank = 10;
            strcpy(CareerC()->m_e0[0], "NULL");
            }
            int last = CareerC()->m_curPatrol - 1;
            if (last >= 0) {
                if (g_pMessageBox->Ask(0, MenuStr(0x20), 1) == 1)
                    break;
                if (STAB_FIX(FixNewCareerCancel)) {
                    g_daysAtBase = CareerC()->m_nbDaysInBase;
                    g_playerExperience = 0;
                    g_PlayerRank = 10;
                    strcpy(CareerC()->m_e0[0], "NULL");
                }
                CareerC()->DeleteCurrentCareer((int)g_PlayerName, true);
            } else if (STAB_FIX(FixNewCareerCancel)) {
                g_daysAtBase = CareerC()->m_nbDaysInBase;
                g_playerExperience = 0;
                g_PlayerRank = 10;
                strcpy(CareerC()->m_e0[0], "NULL");
            }
            Open(0x64000000, 0);
            break;
        }
        case 0x3000002:
            Open(0x17000000, 0);
            break;
        case 0x3000005: {
            int career = CareerC()->GetCurrentCareer();
            int patrol = CareerC()->m_curPatrol;
            if (patrol < 0) {
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x382));
                break;
            }
            sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
            g_subIni_8.Destroy();
            g_subIni_8.CreateIniData(path);
            if (g_subIni_8.FileExist(path)) {
                sprintf(section, "PATROL %03d", CareerC()->m_curPatrol);
                if (g_subIni_8.SectionExists(section)) {
                    CareerC()->GetSavedFilesPerPatrol(CareerC()->m_curPatrol);
                    int saves = CareerC()->m_patrols[career][CareerC()->m_curPatrol].m_nSaves;
                    g_pGame->m_sim->m_gameInfo->LoadCareer(g_pGame->m_sim->m_gameInfo->m_curPatrol, saves > 0 ? 3 : 1);
                    // A3-G1-03 (B, FixNewCareerCancel): LoadCareer mode 1 restores rank, emblem and renown but not the
                    // experience; the record just read from Careers_0.cfg has it (SaveCareer wrote it with this section)
                    if (saves <= 0 && STAB_FIX(FixNewCareerCancel))
                        g_playerExperience = CareerC()->m_careers[career][CareerC()->m_curPatrol].m_experience;
                    ((CPageUboat*)GetGameObject(0x7000000))->InitBoatLoaded();   // A3-G1-38: InitBoat, without the pre-patrol resets when KeepPrePatrolPurchases is on
                    g_subIni_8.Destroy();
                    Open(0x4000000, 0);
                    break;
                }
            }
            CareerC()->m_1d9cec = true;
            CareerC()->m_1d9cf7 = false;
            if (CareerC()->m_careers[career][patrol - 1].m_5c8) {
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x85));
                CareerC()->SetDatesForCareer(patrol - 1, 0);
                ((MenuPage*)GetGameObject(0x9000000))->m_escPage = 0x63000000;
                ((CPageUboat*)GetGameObject(0x7000000))->InitBoat();
                Open(0x9000000, 0);
            } else {
                CareerC()->SetDatesForCareer(patrol - 1, 0);
                ((CPageUboat*)GetGameObject(0x7000000))->InitBoat();
                Open(0x4000000, 0);
            }
            break;
        }
        case 0x300001c:
            Open(0x65000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x300001c == 0) {
            float x, y;
            m_highlight->m_state = 1;
            m_back->GetAbsPos(&x, &y);
            m_highlight->MoveTo(x - 2.0f, y + 2.0f, m_back->m_w + 4.0f, m_back->m_h + 4.0f, 0);
        } else if (id - 0x3000020 == 0) {
            m_highlight->m_state = 0;
        }
        break;
    }
    return MenuPage::Message(msg, id, p);
}

// FindCareerSlot 0x4f8b90 / NewCareerSlot 0x4f8d70: CGameInfo methods (../GameShared.h,
// game/gameinfo.h names).
//
//
//
//
//
extern int g_nbCareer;                      // 0x5fd920 (game/gameinfo.cpp)

// On opening: slides in the title bar of "Page fore", loads the academy results, finds (or makes)
// the career slot of the player and re-reads the patrol / career files; "Load" is enabled when
// there are patrols or save games, "Continue" when there is a patrol, the career is not finished
// and no save game exists for the current patrol.
// FUNCTION: SH3 0x00450de0 (title-bar width: one expression, the font read for each call)
void CPageCareerNew::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x3000000;
    m_highlight->m_state = 0;
    sRuntimeInstance* fg = FindGameObjectL(0x62000000);
    PageItem108(fg)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    PageItem108(fg)->m_state = 1;
    MenuItem* bar = PageItem108(fg);
    *(int*)((char*)fg + 0x10c) = 0;
    float w = (float)(((MenuFontMetrics*)bar->m_font)->GetTextWidth(bar->m_text, 1.0f)
                      - ((MenuFontMetrics*)bar->m_font)->GetTextWidth(bar->m_text + 1, 1.0f));
    PageItem108(fg)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_title->MenuText::SetText(m_titleText);
    CareerC()->LoadAcademyResults();
    CareerC()->FindCareerSlot(&CareerC()->m_curCareer);
    if (CareerC()->m_curCareer == g_nbCareer && g_nbCareer != 0)
        CareerC()->NewCareerSlot(&CareerC()->m_curCareer);
    CareerC()->ReInitPatrolsFile(g_PlayerName);
    CareerC()->ReInitCareerFile(g_PlayerName);
    int career = CareerC()->GetCurrentCareer();
    int last = CareerC()->m_curPatrol - 1;
    if (last < 0) {
        ((MenuControl*)m_buttons[1])->m_focusable = 0;
        ((MenuControl*)m_110)->m_focusable = 0;
        CareerC()->GetSavedFilesPerPatrol(0);
        if (CareerC()->m_patrols[career][0].m_nSaves != 0)
            ((MenuControl*)m_buttons[1])->m_focusable = 1;
    } else {
        ((MenuControl*)m_buttons[1])->m_focusable = 1;
        ((MenuControl*)m_110)->m_focusable = 1;
        if (CareerC()->m_careers[career][last].m_5c8)
            ((MenuControl*)m_110)->m_focusable = 0;
        CareerC()->GetSavedFilesPerPatrol(CareerC()->m_curPatrol);
        if (CareerC()->m_patrols[career][CareerC()->m_curPatrol].m_nSaves > 0)
            ((MenuControl*)m_110)->m_focusable = 0;
    }
    Show(true, 0, true);
}
