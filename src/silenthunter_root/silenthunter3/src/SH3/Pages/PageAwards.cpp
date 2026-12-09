#include "StdAfx.h"  // PageAwards.cpp -- the "Page Awards" menu page (id 0x12000000, 0x464800-0x464dd0).
// TU and class names reconstructed.  Image: sh3.exe.
// The player's medals: six medal pictures (0x12000003..8).  Medal ids 1..5 have a fixed picture
// each (picture id - 1); ids >= 6 share the sixth picture, whose frame (id - 6) and label (menu
// string 0x6c6 + id) select the decoration.  Escape returns to the logs page unless the caller
// set another target (the load page does).
#include "PagesE_ext.h"   // not PagesD_ext.h: its <math.h> after the PCH compiles the PCH operators first (TU_MAP "PCH users, 2026-11-10")
#include "PageAwards.h"
#include "../../Stability/Stability.h"

// FUNCTION: SH3 0x00464800
CPageAwards::CPageAwards(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x12000000)
{
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00464850
void CPageAwards::SaveScrollOrigin()
{
    m_108 = FindByID(0x12000009, NULL, false);
    m_128 = FindByID(0x1200000a, NULL, false);
    m_12c = FindByID(0x1200000b, NULL, false);
    m_12c->m_state = 0;
    m_date = FindByID(0x1200000c, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    for (int i = 0; i < 6; i++)
        m_medals[i] = FindByID(0x12000003 + i, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// Focus on the back button (0x1200000a) moves the highlight frame onto it; releasing it closes.
// FUNCTION: SH3 0x00464900
int CPageAwards::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("AwardsMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x12000001 == 0) {
                m_12c->m_state = 0;
            } else if (id - 0x1200000a == 0) {
                m_12c->m_state = 1;
                float x, y;
                m_128->GetAbsPos(&x, &y);
                m_12c->MoveTo(x - 2.0f, y + 2.0f, m_128->m_w + 4.0f, m_128->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x1200000a == 0)
                Open(m_escPage, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

extern int g_startYear, g_startMonth, g_startDay;
extern int g_PlayerMedals[10];          // 0x5f6014 (gameinfo)

// Shows the medals held at the end of the current patrol: g_PlayerMedals is temporarily filled
// with the medals of every career record up to the current patrol (later ones override), used
// for the pictures, then restored.
// FUNCTION: SH3 0x00464a60
void CPageAwards::ShowAwards()
{
    m_medals[0]->m_state = 0;
    m_medals[1]->m_state = 0;
    m_medals[2]->m_state = 0;
    m_medals[3]->m_state = 0;
    m_medals[4]->m_state = 0;
    m_medals[5]->m_state = 0;
    int saved[10];
    int k;
    for (k = 0; k < 10; k++)
        saved[k] = g_PlayerMedals[k];
    int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
    int n = g_pGame->m_sim->m_gameInfo->m_curPatrol;
    for (int pa = 0; pa < n; pa++) {
        for (k = 0; k < 10; k++) {
            if (g_pGame->m_sim->m_gameInfo->m_careers[career][pa].m_medals[k] != -1)
                g_PlayerMedals[k] = g_pGame->m_sim->m_gameInfo->m_careers[career][pa].m_medals[k];
        }
    }
    for (k = 0; k < 10; k++) {
        if (g_PlayerMedals[k] != -1) {
            if (g_PlayerMedals[k] >= 6) {
                m_medals[5]->m_state = 1;
                ((MenuStatBmpArray*)m_medals[5])->m_current = g_PlayerMedals[k] - 6;
                ((MenuControl*)m_medals[5])->SetLabelString(g_PlayerMedals[k] + 0x6c6);
            } else {
                STAB_DO(if (g_PlayerMedals[k] >= 1 && m_medals[g_PlayerMedals[k] - 1]) m_medals[g_PlayerMedals[k] - 1]->m_state = 1) STAB_ORIG(m_medals[g_PlayerMedals[k] - 1]->m_state = 1)   // SH3A-28: a medal value <= 0 from Careers.cfg indexed in front of m_medals
            }
        }
    }
    for (k = 0; k < 10; k++)
        g_PlayerMedals[k] = saved[k];
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00464cf0 CPageAwards::`scalar deleting destructor'

// FUNCTION: SH3 0x00464d30
void CPageAwards::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x12000000;
    ShowAwards();
    int m = g_startMonth + 0x2b2;
    char* month = g_MenuStrings.GetString(m);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    (*(MenuItem**)((char*)FindGameObjectL(0x62000000) + 0x108))->m_state = 0;   // the PCH inline: defers ResetAlpha behind ??_G as in sh3.exe
    Show(true, 0.2f, true);
}

// Identical to the Logs page's Refresh (ICF kept 0x456e50).
// FUNCTION: SH3 0x00456e50
void CPageAwards::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.2f, true);
}
