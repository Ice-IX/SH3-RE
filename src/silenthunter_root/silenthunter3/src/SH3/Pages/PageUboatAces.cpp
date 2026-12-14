#include "StdAfx.h"  // PageUboatAces.cpp -- the "Page UboatAces" menu page (id 0x13000000, 0x464dd0-0x465840).
// TU and class names reconstructed.  Image: sh3.exe.
// The U-boat aces ranking of the logs page: the historical aces of data/cfg/UboatAces.cfg
// ([ITEM<n>]: Name and NbVal dated tonnage entries; CGameInfo::LoadAces) ranked by the tonnage they had sunk before the career date, then the player's
// own total (all patrols so far).  Tonnage is shown in thousands of tons (GRT * 0.001).
#include "PagesE_ext.h"   // not PagesD_ext.h: its <math.h> after the PCH compiles the PCH operators first (TU_MAP "PCH users, 2026-11-10")
#include "PageUboatAces.h"
extern int g_startYear, g_startMonth, g_startDay; extern char g_PlayerName[];   // PagesD_ext.h (0x5f5fb4..0x5f5fbc, 0x5f5f60)
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x00464dd0
CPageUboatAces::CPageUboatAces(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x13000000)
{
    m_textBuf[0] = 0;
    m_text2Buf[0] = 0;
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00464e30
void CPageUboatAces::SaveScrollOrigin()
{
    m_108 = FindByID(0x13000008, NULL, false);
    m_text = FindByID(0x13000002, NULL, false);
    m_text->m_text = m_textBuf;
    ColorToQuat(0xff, *(Quat*)m_text->m_tint, true);
    m_1110 = FindByID(0x13000004, NULL, false);
    m_1114 = FindByID(0x13000005, NULL, false);
    m_1114->m_state = 0;
    m_text2 = FindByID(0x13000006, NULL, false);
    m_text2->m_text = m_text2Buf;
    m_date = FindByID(0x13000003, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00464f00
int CPageUboatAces::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("UboatAcesMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x13000001 == 0) {
                m_1114->m_state = 0;
            } else if (id - 0x13000004 == 0) {
                m_1114->m_state = 1;
                float x, y;
                m_1110->GetAbsPos(&x, &y);
                m_1114->MoveTo(x - 2.0f, y + 2.0f, m_1110->m_w + 4.0f, m_1110->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x13000004 == 0)
                Open(0x6000000, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// The number of aces - 1 at career +0x1da488 (GameShared.h m_nAces).
inline int AcesLastUA() { return g_pGame->m_sim->m_gameInfo->m_nAces; }

// Takes the highest value (and its index) out of values[0..AcesLastUA()]; -1 when none is left.
// FUNCTION: SH3 0x00465060
void CPageUboatAces::TakeBest(float* values, float* best, int* index)
{
    *best = 0;
    for (int i = 0; i < AcesLastUA() + 1; i++) {
        if (*best < values[i]) {
            *best = values[i];
            *index = i;
        }
    }
    values[*index] = 0;
    if (*best == 0)
        *best = -1.0f;
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x004650f0 CPageUboatAces::`scalar deleting destructor'

// The aces tables of the career (data/cfg/UboatAces.cfg [ITEMn]): CGameInfo m_aceName .. m_aceTonnage (entry
// m_nAces of m_aceName is the player).
inline CGameInfo* AcesUA() { return g_pGame->m_sim->m_gameInfo; }

struct SAceRowUA {
    float tons;
    int ace;
};
// (UA_FL_PINS: a zero-trip-loop pin for VC7.1's register allocation; removed in cleanup C7)
// Sums each ace's entries dated before the career date, sorts by repeated TakeBest (aces with
// zero tonnage are left out), shows the best 15 (names and tonnage in two columns), pads to 17
// lines and adds the player's line, stored in the ace table's last slot.
// FUNCTION: SH3 0x00465130 -- pin pass: MATCH with UA_FL_PINS on the brace line; without it the patrol-sum unroll order and two sprintf register choices differ (48 bytes)
void CPageUboatAces::FillList()
{
    float tons[100];
    SAceRowUA rows[100];
    memset(tons, 0, sizeof(tons));
    int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
    int a, j;
    for (a = 0; a < STAB_SEL(StabClamp(AcesLastUA(), 0, 40), AcesLastUA()); a++) {   // SH3B-13: the ace tables hold 40
        for (j = 0; j < AcesUA()->m_aceNbVal[a]; j++) {
            if ((AcesUA()->m_aceDate[a][j] * 100 + AcesUA()->m_aceMonth[a][j]) * 100 + AcesUA()->m_aceDay[a][j] >= date)
                break;
            tons[a] += AcesUA()->m_aceTonnage[a][j];
        }
    }
    int n = 0;
    float best = 0;
    int index = 0;
    TakeBest(tons, &best, &index);
    while (best != -1.0f) {
        rows[n].tons = best;
        rows[n].ace = index;
        n++;
        TakeBest(tons, &best, &index);
    }
    if (n > 15)
        n = 15;
    int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
    int last = g_pGame->m_sim->m_gameInfo->m_curPatrol - 1;
    for (j = 0; j <= last; j++)
        tons[AcesLastUA()] += g_pGame->m_sim->m_gameInfo->m_patrols[career][j].m_tonnage;
    STAB_DO(if (AcesLastUA() >= 0 && AcesLastUA() < 40) strcpy(AcesUA()->m_aceName[AcesLastUA()], g_PlayerName)) STAB_ORIG(strcpy(AcesUA()->m_aceName[AcesLastUA()], g_PlayerName))   // SH3B-13: with Nb = 40 the player row went over m_count[]
    m_textBuf[0] = 0;
    m_text2Buf[0] = 0;
    if (n != 0) {
        sprintf(m_textBuf + strlen(m_textBuf), "%s\n\n", MenuStr(0x7b6));   // FITTED (order): the PCH inline MenuStr defers FillList past ??_G as in sh3.exe
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`%s\n\n`C0x00000000`", MenuStr(0x7b7));
    }
    int i;
    for (i = 0; i < n; i++) {
        sprintf(m_textBuf + strlen(m_textBuf), "%s\n", AcesUA()->m_aceName[rows[i].ace]);
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`%.3f\n`C0x00000000`", rows[i].tons * 0.001f);
    }
    for (i = n; i < 17; i++) {
        sprintf(m_textBuf + strlen(m_textBuf), "\n`C0x00000000`");
        sprintf(m_text2Buf + strlen(m_text2Buf), "\n`C0x00000000`");
    }
    sprintf(m_textBuf + strlen(m_textBuf), "%s", STAB_SEL(AcesLastUA() >= 0 && AcesLastUA() < 40 ? AcesUA()->m_aceName[AcesLastUA()] : g_PlayerName, AcesUA()->m_aceName[AcesLastUA()]));   // SH3B-13
    if (tons[AcesLastUA()] == 0)
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`0`C0x00000000`");
    else
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`%.3f`C0x00000000`", tons[AcesLastUA()] * 0.001f);
}

// FUNCTION: SH3 0x004657a0
void CPageUboatAces::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x13000000;
    int m = g_startMonth + 0x2b2;
    char* month = g_MenuStrings.GetString(m);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    FillList();
    (*(MenuItem**)((char*)FindGameObject(0x62000000) + 0x108))->m_state = 0;
    Show(true, 0, true);
}

// Identical to the Logs page's Refresh (ICF kept 0x456e50).
// FUNCTION: SH3 0x00456e50
void CPageUboatAces::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.2f, true);
}
