#include "StdAfx.h"  // PagePatrolHist.cpp -- the "Page PatrolHist" menu page (id 0x08000000, 0x462340-0x463970).
// TU and class names reconstructed.  Image: sh3.exe.
// The patrol report of the logs page: a list of the career's patrols (0x08000003) and the report
// text of the selected one (0x08000002); the log button (0x08000007) opens that patrol's captain
// log ("Page captain log", 0x35000000).  Escape / back return to "Page Logs".
#include "PagesE_ext.h"
#include "PagePatrolHist.h"
extern int g_startYear, g_startMonth, g_startDay;   // PagesD_ext.h (0x5f5fb4..0x5f5fbc)
#include "../../Stability/Stability.h"
STAB_SWITCH(FixPatrolReportRank, 1)     // A3-G1-05
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
// FUNCTION: SH3 0x00462340
CPagePatrolHist::CPagePatrolHist(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x08000000)
{
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
    m_textBuf[0] = 0;
}

// FUNCTION: SH3 0x00462390
void CPagePatrolHist::SaveScrollOrigin()
{
    m_pageName = FindByID(0x08000008, NULL, false);
    m_text = FindByID(0x08000002, NULL, false);
    m_text->m_text = m_textBuf;
    m_patrols = (MenuListBox*)FindByID(0x08000003, NULL, false);
    m_backButton = FindByID(0x08000004, NULL, false);
    m_backHighlight = FindByID(0x08000005, NULL, false);
    m_backHighlight->m_state = 0;
    m_captainLogButton = (MenuControl*)FindByID(0x08000007, NULL, false);
    m_date = FindByID(0x08000006, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    LinkMenuItemsH(2, true, m_captainLogButton, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00462470
void CPagePatrolHist::Refresh()
{
    m_textBuf[0] = 0;
    m_captainLogButton->m_focusable = 0;
    m_patrols->Clear();
    MenuPage::Refresh();
    Show(false, 0.2f, true);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x004624c0 CPagePatrolHist::`scalar deleting destructor'

extern char g_BoatNames[][5][0x100];        // 0x53d2d8 (campaign, version): "SSTypeIIA"...

#define PH_PAT (g_pGame->m_sim->m_gameInfo->m_patrols[career][index])
#define PH_REC(i) (g_pGame->m_sim->m_gameInfo->m_careers[career][i])
#define PH_LINE "`T30`%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
#define PH_MEDAL1 "%s\n`T3``C0xDC6E00FF`%s`C0x00000000`"
#define PH_MEDAL "\n`T3``C0xDC6E00FF`%s`C0x00000000`"

// Builds the text of one patrol: dates, places, boat, tonnage, losses, sunk ships per class,
// promotions and the medals received during the patrol.
// Ship classes are SPatrol::m_warShipsSunkByClass[0..13] (shown from the biggest class down, only the non-zero
// ones); the crew lines are PlanesDownNb and the dead per class (m_planesDownAndCasualties[0..3]), then the hull
// state in percent (m_hullIntegrity) and the patrol renown.  A medal is "received this patrol" when the
// career record holds it (m_medals[k] > 0) and the previous patrol's record does not (< 0); its
// name is menu string 0x6c6 + id for ids >= 6 and 0x7c3 + id below.  The equipment line shows the
// E01 equipment's file name without its extension, or string 0xc92 for none.
// FUNCTION: SH3 0x00462500
void CPagePatrolHist::ShowPatrol(int index)
{
    char medals[0x800];
    char ships[0x2000];
    char name[0x800];
    char promo[0x800];
    char sunk[0x2000];
    int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
    if (g_pGame->m_sim->m_gameInfo->m_curPatrol <= 0)
        return;
    if (index < 0 || PH_PAT.m_patrolNumber < 0)
        return;
    m_textBuf[0] = 0;
    ships[0] = 0;
    if (PH_PAT.m_warShipsSunkByClass[11])
        sprintf(ships, PH_LINE, MenuStr(0x64d), PH_PAT.m_warShipsSunkByClass[11]);
    if (PH_PAT.m_warShipsSunkByClass[10])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x64e), PH_PAT.m_warShipsSunkByClass[10]);
    if (PH_PAT.m_warShipsSunkByClass[9])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x64f), PH_PAT.m_warShipsSunkByClass[9]);
    if (PH_PAT.m_warShipsSunkByClass[8])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x650), PH_PAT.m_warShipsSunkByClass[8]);
    if (PH_PAT.m_warShipsSunkByClass[7])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x651), PH_PAT.m_warShipsSunkByClass[7]);
    if (PH_PAT.m_warShipsSunkByClass[6])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x652), PH_PAT.m_warShipsSunkByClass[6]);
    if (PH_PAT.m_warShipsSunkByClass[13])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x653), PH_PAT.m_warShipsSunkByClass[13]);
    if (PH_PAT.m_warShipsSunkByClass[4])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x654), PH_PAT.m_warShipsSunkByClass[4]);
    if (PH_PAT.m_warShipsSunkByClass[3])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x655), PH_PAT.m_warShipsSunkByClass[3]);
    if (PH_PAT.m_warShipsSunkByClass[2])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x656), PH_PAT.m_warShipsSunkByClass[2]);
    if (PH_PAT.m_warShipsSunkByClass[12])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x657), PH_PAT.m_warShipsSunkByClass[12]);
    if (PH_PAT.m_warShipsSunkByClass[5])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x658), PH_PAT.m_warShipsSunkByClass[5]);
    if (PH_PAT.m_warShipsSunkByClass[1])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x659), PH_PAT.m_warShipsSunkByClass[1]);
    if (PH_PAT.m_warShipsSunkByClass[0])
        sprintf(ships + strlen(ships), PH_LINE, MenuStr(0x65a), PH_PAT.m_warShipsSunkByClass[0]);
    sunk[0] = 0;
    if (ships[0])
        sprintf(sunk, "%s\n%s", MenuStr(0x64c), ships);
    promo[0] = 0;
    if (PH_PAT.m_promotionsNb)
        sprintf(promo + strlen(promo), "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`", MenuStr(0x7a3),
                MenuStr(0x6d6));
    if (PH_PAT.m_nbMedals[0] + PH_PAT.m_nbMedals[1] + PH_PAT.m_nbMedals[2] + PH_PAT.m_nbMedals[3] + PH_PAT.m_nbMedals[4] +
        PH_PAT.m_nbMedals[5] + PH_PAT.m_nbMedals[6])
        sprintf(promo + strlen(promo), "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`", MenuStr(0x7a3),
                MenuStr(0x6d7));
    medals[0] = 0;
    for (int k = 0; k < 10; k++) {
        if (index == 0) {

            if (PH_REC(index).m_medals[k] >= 6) {
                if (!medals[0])
                    sprintf(medals + strlen(medals), PH_MEDAL1, MenuStr(0x7a1),
                            MenuStr(PH_REC(index).m_medals[k] + 0x6c6));
                else
                    sprintf(medals + strlen(medals), PH_MEDAL, MenuStr(PH_REC(index).m_medals[k] + 0x6c6));
            } else if (PH_REC(index).m_medals[k] > 0) {
                if (!medals[0])
                    sprintf(medals + strlen(medals), PH_MEDAL1, MenuStr(0x7a1),
                            MenuStr(PH_REC(index).m_medals[k] + 0x7c3));
                else
                    sprintf(medals + strlen(medals), PH_MEDAL, MenuStr(PH_REC(index).m_medals[k] + 0x7c3));
            }
        } else {

            if (PH_REC(index).m_medals[k] >= 6) {
                if (PH_REC(index - 1).m_medals[k] < 0) {
                    if (!medals[0])
                        sprintf(medals + strlen(medals), PH_MEDAL1, MenuStr(0x7a1),
                                MenuStr(PH_REC(index).m_medals[k] + 0x6c6));
                    else
                        sprintf(medals + strlen(medals), PH_MEDAL, MenuStr(PH_REC(index).m_medals[k] + 0x6c6));
                }
            } else if (PH_REC(index).m_medals[k] > 0) {
                if (PH_REC(index - 1).m_medals[k] < 0) {
                    if (!medals[0])
                        sprintf(medals + strlen(medals), PH_MEDAL1, MenuStr(0x7a1),
                                MenuStr(PH_REC(index).m_medals[k] + 0x7c3));
                    else
                        sprintf(medals + strlen(medals), PH_MEDAL, MenuStr(PH_REC(index).m_medals[k] + 0x7c3));
                }
            }
        }
    }
    sprintf(medals + strlen(medals), "\n");
    if (PH_PAT.m_changedRank) {

        // A3-G1-05 (B, FixPatrolReportRank): the rank this patrol's promotion gave (EvolvePlayerRank stores it in
        // the patrol's career record), not the rank the player has now
        int rank05 = g_PlayerRank;
        if (STAB_FIX(FixPatrolReportRank) && PH_REC(index).m_rank >= 10 && PH_REC(index).m_rank <= 13)
            rank05 = PH_REC(index).m_rank;
        sprintf(medals + strlen(medals), "`T20`%s`T160``C0xDC6E00FF`%s\n`C0x00000000`", MenuStr(0x7a2),
                MenuStr(rank05 + 0xa0));
    }
    if (!strcmpi(PH_REC(index).m_e0[0], "NULL")) {
        sprintf(name, "%s", MenuStr(0xc92));
    } else {
        STAB_DO(const char* p1 = strrchr(PH_REC(index).m_e0[0], '/'); const char* p2 = strrchr(PH_REC(index).m_e0[0], 0x5c); const char* p = p1 ? p1 : p2; sprintf(name, "%s", p ? p + 1 : PH_REC(index).m_e0[0])) STAB_ORIG(sprintf(name, "%s", strrchr(PH_REC(index).m_e0[0], '/') + 1))   // SH3B-11 / SH3A-07: an emblem path without '/'
        STAB_DO(if (strlen(name) >= 4) name[strlen(name) - 4] = 0) STAB_ORIG(name[strlen(name) - 4] = 0)   // SH3B-11: a name shorter than 4 characters
    }
    sprintf(m_textBuf,
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d/%d/%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d/%d/%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%.02f\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%.02f\n`C0x00000000`"
            "%s%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%.02f\n`C0x00000000`"
            "%s`T160``C0xDC6E00FF`%.02f\n`C0x00000000`"
            "\n%s%s",
            MenuStr(0x640), PH_PAT.m_patrolNumber + 1,
            MenuStr(0x641), PH_PAT.m_startMonth, PH_PAT.m_startDay, PH_PAT.m_startYear,
            MenuStr(0x642), MenuStr(PH_PAT.m_startLocation),
            MenuStr(0x643), PH_PAT.m_endMonth, PH_PAT.m_endDay, PH_PAT.m_endYear,
            MenuStr(0x644), MenuStr(PH_PAT.m_endLocation),
            MenuStr(0x645), g_BoatNames[PH_PAT.m_subType][PH_PAT.m_subVersion] + 6,
            MenuStr(0x646), MenuStr(PH_PAT.m_flotilla),
            MenuStr(0x647), name,
            MenuStr(0x648), PH_PAT.m_merchantShipsSunkNb,
            MenuStr(0x649), PH_PAT.m_merchantTonnageSunk,
            MenuStr(0x64a), PH_PAT.m_warShipsSunkNb,
            MenuStr(0x64b), PH_PAT.m_warshipTonnageSunk,
            sunk, MenuStr(0x65b), PH_PAT.m_planesDownAndCasualties[0],
            MenuStr(0x65c), PH_PAT.m_planesDownAndCasualties[1],
            MenuStr(0x65d), PH_PAT.m_planesDownAndCasualties[2],
            MenuStr(0x65e), PH_PAT.m_planesDownAndCasualties[3],
            MenuStr(0x660), PH_PAT.m_hullIntegrity,
            MenuStr(0x661), PH_PAT.m_renown,
            medals, promo);
    m_captainLogButton->m_focusable = 1;
}
#undef PH_PAT
#undef PH_REC
#undef PH_LINE
#undef PH_MEDAL1
#undef PH_MEDAL

// FUNCTION: SH3 0x00463550
int CPagePatrolHist::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("PatrolHistMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x8000001 == 0) {
                m_backHighlight->m_state = 0;
            } else if (id - 0x8000004 == 0) {
                m_backHighlight->m_state = 1;
                float x, y;
                m_backButton->GetAbsPos(&x, &y);
                m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x8000004 == 0)
                Open(0x6000000, 0);
        } else if (id - 0x8000007 == 0) {
            g_pGame->m_sim->m_gameInfo->m_selPatrol = m_patrols->m_sel;
            ((MenuPage*)FindGameObject(0x35000000))->m_escPage = 0x8000000;
            Open(0x35000000, 0);
        }
        break;
    case 0xaaaa000e:
        if (id - 0x8000003 == 0)
            ShowPatrol(m_patrols->m_sel);
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// One line per patrol made; the selection CCareer::m_selPatrol is kept between visits (clamped to
// the last patrol).
// FUNCTION: SH3 0x00463760
void CPagePatrolHist::FillPatrolList()
{
    char buf[28];
    int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
    for (int i = 0; i < g_pGame->m_sim->m_gameInfo->m_curPatrol; i++) {
        char* fmt = MenuStr(0x5f);
        STAB_DO(StabFmtCut(buf, sizeof(buf), fmt ? fmt : "%d", "d", 0, g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_patrolNumber + 1))   // UI-12: a checked format; SH3B-12: the localised label cut to buf[28]
        STAB_ORIG(sprintf(buf, fmt, g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_patrolNumber + 1))   // A2-EXE-01: the original (was inside the comment above)
        m_patrols->AddItem(buf);
    }
    if (g_pGame->m_sim->m_gameInfo->m_curPatrol)
        m_patrols->m_state = 1;
    else
        m_patrols->m_state = 0;
    if (g_pGame->m_sim->m_gameInfo->m_selPatrol >= m_patrols->m_numItems || g_pGame->m_sim->m_gameInfo->m_selPatrol == -1)
        g_pGame->m_sim->m_gameInfo->m_selPatrol = m_patrols->m_numItems - 1;
    m_patrols->m_sel = g_pGame->m_sim->m_gameInfo->m_selPatrol;
    m_patrols->SetSelection(m_patrols->m_sel);
}

// FUNCTION: SH3 0x004638c0
void CPagePatrolHist::ResetAlpha()
{
    MenuPage::ResetAlpha();
    m_captainLogButton->m_focusable = 0;
    FillPatrolList();
    ShowPatrol(m_patrols->m_sel);
    char* month = g_MenuStrings.GetString(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    ((CPageFore*)FindGameObject(0x62000000))->m_title->m_state = 0;
    Show(true, 0.2f, true);
}
