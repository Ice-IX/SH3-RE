#include "StdAfx.h"  // PageCareerHist.cpp -- the "Page CareerHist" menu page (id 0x09000000, 0x463970-0x464800).
// TU and class names reconstructed.  Image: sh3.exe.
// The career summary of the logs page: player, rank, status (career ended / war over), renown,
// patrol count, first and last patrol dates, last flotilla and location, boat, equipment, crew
// losses, the flotillas served in, and the ships sunk per class.  Also shown when a finished
// career is continued or loaded (escape target set by the caller).
#include "PagesE_ext.h"   // not PagesD_ext.h
#include "PageCareerHist.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // A2-B-01: the summary text bounded (StabFmtCut, StabCat)

// FUNCTION: SH3 0x00463970
CPageCareerHist::CPageCareerHist(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x09000000)
{
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
    m_textBuf[0] = 0;
}

// FUNCTION: SH3 0x004639c0
void CPageCareerHist::SaveScrollOrigin()
{
    m_108 = FindByID(0x09000008, NULL, false);
    m_text = FindByID(0x09000002, NULL, false);
    m_text->m_text = m_textBuf;
    m_backButton = FindByID(0x09000004, NULL, false);
    m_backHighlight = FindByID(0x09000005, NULL, false);
    m_backHighlight->m_state = 0;
    m_date = FindByID(0x09000003, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00463a60
int CPageCareerHist::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("CareerHistMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x9000001 == 0) {
                m_backHighlight->m_state = 0;
            } else if (id - 0x9000004 == 0) {
                m_backHighlight->m_state = 1;
                float x, y;
                m_backButton->GetAbsPos(&x, &y);
                m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x9000004 == 0)
                Open(m_escPage, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00463bc0 CPageCareerHist::`scalar deleting destructor'

extern char g_BoatNames[][5][0x100];        // 0x53d2d8 (campaign, version): "SSTypeIIA"...
extern int g_startYear, g_startMonth, g_startDay;   // 0x5f5fb4.. (gameinfo)

#define CH_GIC (g_pGame->m_sim->m_gameInfo)
#define CH_LINE "`T30`%s`T160``C0xDC6E00FF`%d\n`C0x00000000`"
// The sunk-ship counts are read from m_careers[last][i] (i: the flotilla loop's final index), as in
// sh3.exe; the rest of the text uses the career's last record m_careers[career][last].
// SH3A-08 (B, FixCareerSummaryShips): the counts of the career's last record m_careers[career][last].
STAB_SWITCH(FixCareerSummaryShips, 1) STAB_SWITCH(FixCareerStatusText, 1)   // CAREER-STATUS: the status line
#define CH_SHIPS (STAB_FIX(FixCareerSummaryShips) ? CH_GIC->m_careers[career][last] : CH_GIC->m_careers[last][i])
// A2-B-01: SH3A-08 shows every class a long career sank; with the fixes on each line is appended cut to
// ships[0x400] (the same text whenever it fits); off: the original sprintf at dst
#define CH_SHIP(dst, id, n) { STAB_DO(char chLine[0x400]; StabFmtCut(chLine, sizeof chLine, CH_LINE, "sd", StabSLen(MenuStr(id)), MenuStr(id), n); StabCat(ships, sizeof ships, "", chLine)) STAB_ORIG(sprintf(dst, CH_LINE, MenuStr(id), n)) }

// Builds the text of the career: player, status, dates, flotillas, boat and the sunk ships.
// The data is the career record of the last patrol (ReloadCareerState's running totals).  Two
// quirks of the original are kept: the status sprintf calls have an empty format, so the status
// text stays empty, and the sunk-ship counts come from m_careers[last][i] (see CH_SHIPS).
// FUNCTION: SH3 0x00463c00
void CPageCareerHist::FillText()
{
    char ships[0x400];
    char name[0x100];
    char status[0x100];
    char flot[0x200];
    m_textBuf[0] = 0;
    if (CH_GIC->m_curPatrol <= 0)
        return;
    int last = CH_GIC->m_curPatrol - 1;
    int career = CH_GIC->GetCurrentCareer();
    if (CH_GIC->m_careers[career][last].m_careerNumber < 0)
        return;
    flot[0] = 0;
    int i = 0;
    for (i = 0; i < CH_GIC->m_careers[career][last].m_nbFlot; i++) {
        char* s;
        if (CH_GIC->m_careers[career][last].m_nbFlot == 1)
            s = MenuStr(CH_GIC->m_flotillas[CH_GIC->m_flotList[CH_GIC->m_flotillaIdx] - 902].m_flotilla);
        else
            s = MenuStr(CH_GIC->m_careers[career][last].m_flotillas[i].m_flotilla);
        STAB_DO(char chLine[0x200]; StabFmtCut(chLine, sizeof chLine, "`T160``C0xDC6E00FF`%s\n`C0x00000000`", "s", StabSLen(s), s); StabCat(flot, sizeof flot, "", chLine))   // A2-B-01: cut to flot[0x200]
        STAB_ORIG(sprintf(flot + strlen(flot), "`T160``C0xDC6E00FF`%s\n`C0x00000000`", s))
    }
    status[0] = 0;
    if (CH_GIC->m_careers[career][last].m_finished == true) {
        sprintf(status, STAB_FIX_SEL(FixCareerStatusText, "%s", ""), MenuStr(0x99));    // CAREER-STATUS: 1.4b formats with "": the line stays empty
        if (CH_GIC->m_careers[career][last].m_warOver)
            sprintf(status, STAB_FIX_SEL(FixCareerStatusText, "%s", ""), MenuStr(0x79d));
    }
    ships[0] = 0;
    if (CH_SHIPS.m_battleShipSunk)
        CH_SHIP(ships, 0x64d, CH_SHIPS.m_battleShipSunk)   // A2-B-01
    if (CH_SHIPS.m_battleCruiserSunk)
        CH_SHIP(ships + strlen(ships), 0x64e, CH_SHIPS.m_battleCruiserSunk)
    if (CH_SHIPS.m_aircraftCarrierSunk)
        CH_SHIP(ships + strlen(ships), 0x64f, CH_SHIPS.m_aircraftCarrierSunk)
    if (CH_SHIPS.m_escortCarrierSunk)
        CH_SHIP(ships + strlen(ships), 0x650, CH_SHIPS.m_escortCarrierSunk)
    if (CH_SHIPS.m_heavyCruiserSunk)
        CH_SHIP(ships + strlen(ships), 0x651, CH_SHIPS.m_heavyCruiserSunk)
    if (CH_SHIPS.m_lightCruiserSunk)
        CH_SHIP(ships + strlen(ships), 0x652, CH_SHIPS.m_lightCruiserSunk)
    if (CH_SHIPS.m_auxiliaryCruiserSunk)
        CH_SHIP(ships + strlen(ships), 0x653, CH_SHIPS.m_auxiliaryCruiserSunk)
    if (CH_SHIPS.m_destroyerSunk)
        CH_SHIP(ships + strlen(ships), 0x654, CH_SHIPS.m_destroyerSunk)
    if (CH_SHIPS.m_destroyerEscortSunk)
        CH_SHIP(ships + strlen(ships), 0x655, CH_SHIPS.m_destroyerEscortSunk)
    if (CH_SHIPS.m_frigateSunk)
        CH_SHIP(ships + strlen(ships), 0x656, CH_SHIPS.m_frigateSunk)
    if (CH_SHIPS.m_mineLayingShipSunk)
        CH_SHIP(ships + strlen(ships), 0x657, CH_SHIPS.m_mineLayingShipSunk)
    if (CH_SHIPS.m_mineSweeperSunk)
        CH_SHIP(ships + strlen(ships), 0x658, CH_SHIPS.m_mineSweeperSunk)
    if (CH_SHIPS.m_corvetteSunk)
        CH_SHIP(ships + strlen(ships), 0x659, CH_SHIPS.m_corvetteSunk)
    if (CH_SHIPS.m_patrolCraftSunk)
        CH_SHIP(ships + strlen(ships), 0x65a, CH_SHIPS.m_patrolCraftSunk)
    if (!strcmpi(CH_GIC->m_e0[0], "NULL")) {
        sprintf(name, "%s", MenuStr(0xc92));
    } else {
        STAB_DO(const char* p1 = strrchr(CH_GIC->m_e0[0], '/'); const char* p2 = strrchr(CH_GIC->m_e0[0], 0x5c); const char* p = p1 ? p1 : p2; sprintf(name, "%s", p ? p + 1 : CH_GIC->m_e0[0])) STAB_ORIG(sprintf(name, "%s", strrchr(CH_GIC->m_e0[0], '/') + 1))   // SH3A-07: an emblem path without '/' (then after the last '\\', else the whole path)
        STAB_DO(if (strlen(name) >= 4) name[strlen(name) - 4] = 0) STAB_ORIG(name[strlen(name) - 4] = 0)   // SH3A-07: a name shorter than 4 characters
    }
    
#define CH_FMT \
            "%s`T160``C0xDC6E00FF`%s %s\n`C0x00000000``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%.02f\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d/%d/%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d/%d/%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%d\n`C0x00000000`" \
            "%s`T160``C0xDC6E00FF`%s\n`C0x00000000`" \
            "%s"
#define CH_ARGS \
            MenuStr(0x662), CH_GIC->m_careers[career][last].m_name, MenuStr(CH_GIC->m_careers[career][last].m_rank + 0xa0), status, \
            MenuStr(0x663), CH_GIC->m_careers[career][last].m_renown, \
            MenuStr(0x664), CH_GIC->m_careers[career][last].m_patrols, \
            MenuStr(0x665), CH_GIC->m_careers[career][last].m_startCrtDate[0], CH_GIC->m_careers[career][last].m_startCrtDate[1], CH_GIC->m_careers[career][last].m_startCrtDate[2], \
            MenuStr(0x666), CH_GIC->m_careers[career][last].m_startCrtDate[3], CH_GIC->m_careers[career][last].m_startCrtDate[4], CH_GIC->m_careers[career][last].m_startCrtDate[5], \
            MenuStr(0x667), MenuStr(CH_GIC->m_careers[career][last].m_crtFlotilla), \
            MenuStr(0x668), MenuStr(CH_GIC->m_careers[career][last].m_crtBase), \
            MenuStr(0x669), g_BoatNames[CH_GIC->m_careers[career][last].m_subType][CH_GIC->m_careers[career][last].m_subVersion] + 6, \
            MenuStr(0x66a), name, \
            MenuStr(0x66b), CH_GIC->m_careers[career][last].m_offDead, \
            MenuStr(0x66c), CH_GIC->m_careers[career][last].m_poDead, \
            MenuStr(0x66d), CH_GIC->m_careers[career][last].m_seamenDead, \
            MenuStr(0x66e), flot, \
            ships
    // A2-B-01: the whole text cut to m_textBuf[0x400] (the fields behind it are control pointers); the same
    // text whenever it fits.  slen: the longest of the string arguments
    if (StabOn()) {
        const char* chStr[] = { MenuStr(0x662), CH_GIC->m_careers[career][last].m_name, MenuStr(CH_GIC->m_careers[career][last].m_rank + 0xa0), status,
                                MenuStr(0x663), MenuStr(0x664), MenuStr(0x665), MenuStr(0x666), MenuStr(0x667), MenuStr(CH_GIC->m_careers[career][last].m_crtFlotilla),
                                MenuStr(0x668), MenuStr(CH_GIC->m_careers[career][last].m_crtBase), MenuStr(0x669),
                                g_BoatNames[CH_GIC->m_careers[career][last].m_subType][CH_GIC->m_careers[career][last].m_subVersion] + 6,
                                MenuStr(0x66a), name, MenuStr(0x66b), MenuStr(0x66c), MenuStr(0x66d), MenuStr(0x66e), flot, ships };
        unsigned int chSlen = 0;
        for (int k = 0; k < (int)(sizeof chStr / sizeof chStr[0]); k++) {
            unsigned int len = StabSLen(chStr[k]);
            if (len > chSlen)
                chSlen = len;
        }
        StabFmtCut(m_textBuf, sizeof m_textBuf, CH_FMT, "sssssfsdsdddsdddsssssssssdsdsdsss", chSlen, CH_ARGS);
    } else
        sprintf(m_textBuf, CH_FMT, CH_ARGS);
#undef CH_FMT
#undef CH_ARGS
}
#undef CH_GIC
#undef CH_LINE
#undef CH_SHIPS

// FUNCTION: SH3 0x00464770
void CPageCareerHist::ResetAlpha()
{
    MenuPage::ResetAlpha();
    FillText();
    char* month = g_MenuStrings.GetString(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    (*(MenuItem**)((char*)FindGameObject(0x62000000) + 0x108))->m_state = 0;
    Show(true, 0, true);
}

// Identical to a function at 0x48f060 (ICF kept that copy).
// FUNCTION: SH3 0x0048f060
void CPageCareerHist::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
