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

// The aces tables of the career (data/cfg/UboatAces.cfg [ITEMn]), career +0x1da48c; layout from 0x465130.
struct SAcesUA {
    char m_name[40][0x100];         // +0x1da48c  (entry m_nAces is the player)
    int m_count[40];                // +0x1dcc8c  entries per ace
    int m_year[40][100];            // +0x1dcd2c
    int m_month[40][100];           // +0x1e0bac
    int m_day[40][100];             // +0x1e4a2c
    float m_tons[40][100];          // +0x1e88ac
};
inline SAcesUA* AcesUA() { return (SAcesUA*)((char*)g_pGame->m_sim->m_gameInfo + 0x1da48c); }

struct SAceRowUA {
    float tons;
    int ace;
};
#define UA_FL_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; zp1 < 0; zp1++) ; for (int zp2 = 0; zp2 < 0; zp2++) ; for (int zp3 = 0; zp3 < 0; zp3++) ; for (int zp4 = 0; zp4 < 0; zp4++) ; for (int zp5 = 0; zp5 < 0; zp5++) ; for (int zp6 = 0; zp6 < 0; zp6++) ; for (int zp7 = 0; zp7 < 0; zp7++) ; for (int zp8 = 0; zp8 < 0; zp8++) ; for (int zp9 = 0; zp9 < 0; zp9++) ; for (int zp10 = 0; zp10 < 0; zp10++) ; for (int zp11 = 0; zp11 < 0; zp11++) ; for (int zp12 = 0; zp12 < 0; zp12++) ; for (int zp13 = 0; zp13 < 0; zp13++) ; for (int zp14 = 0; zp14 < 0; zp14++) ; for (int zp15 = 0; zp15 < 0; zp15++) ; for (int zp16 = 0; zp16 < 0; zp16++) ; for (int zp17 = 0; zp17 < 0; zp17++) ; for (int zp18 = 0; zp18 < 0; zp18++) ; for (int zp19 = 0; zp19 < 0; zp19++) ; for (int zp20 = 0; zp20 < 0; zp20++) ; for (int zp21 = 0; zp21 < 0; zp21++) ; for (int zp22 = 0; zp22 < 0; zp22++) ; for (int zp23 = 0; zp23 < 0; zp23++) ; for (int zp24 = 0; zp24 < 0; zp24++) ; for (int zp25 = 0; zp25 < 0; zp25++) ; for (int zp26 = 0; zp26 < 0; zp26++) ; for (int zp27 = 0; zp27 < 0; zp27++) ; for (int zp28 = 0; zp28 < 0; zp28++) ; for (int zp29 = 0; zp29 < 0; zp29++) ; for (int zp30 = 0; zp30 < 0; zp30++) ; for (int zp31 = 0; zp31 < 0; zp31++) ; for (int zp32 = 0; zp32 < 0; zp32++) ; for (int zp33 = 0; zp33 < 0; zp33++) ; for (int zp34 = 0; zp34 < 0; zp34++) ; for (int zp35 = 0; zp35 < 0; zp35++) ; for (int zp36 = 0; zp36 < 0; zp36++) ; for (int zp37 = 0; zp37 < 0; zp37++) ; for (int zp38 = 0; zp38 < 0; zp38++) ; for (int zp39 = 0; zp39 < 0; zp39++) ; for (int zp40 = 0; zp40 < 0; zp40++) ; for (int zp41 = 0; zp41 < 0; zp41++) ; for (int zp42 = 0; zp42 < 0; zp42++) ; for (int zp43 = 0; zp43 < 0; zp43++) ; for (int zp44 = 0; zp44 < 0; zp44++) ; for (int zp45 = 0; zp45 < 0; zp45++) ; for (int zp46 = 0; zp46 < 0; zp46++) ; for (int zp47 = 0; zp47 < 0; zp47++) ; for (int zp48 = 0; zp48 < 0; zp48++) ; for (int zp49 = 0; zp49 < 0; zp49++) ; for (int zp50 = 0; zp50 < 0; zp50++) ; for (int zp51 = 0; zp51 < 0; zp51++) ; for (int zp52 = 0; zp52 < 0; zp52++) ; for (int zp53 = 0; zp53 < 0; zp53++) ; for (int zp54 = 0; zp54 < 0; zp54++) ; for (int zp55 = 0; zp55 < 0; zp55++) ; for (int zp56 = 0; zp56 < 0; zp56++) ; for (int zp57 = 0; zp57 < 0; zp57++) ; for (int zp58 = 0; zp58 < 0; zp58++) ; for (int zp59 = 0; zp59 < 0; zp59++) ; for (int zp60 = 0; zp60 < 0; zp60++) ; for (int zp61 = 0; zp61 < 0; zp61++) ; for (int zp62 = 0; zp62 < 0; zp62++) ; for (int zp63 = 0; zp63 < 0; zp63++) ;  // FITTED (pin pass): 64 zero-trip loops, each its own local: the IL-local count that FillList's register and operand-order ties read (codegen-recipes items 92, 94); no code
// Sums each ace's entries dated before the career date, sorts by repeated TakeBest (aces with
// zero tonnage are left out), shows the best 15 (names and tonnage in two columns), pads to 17
// lines and adds the player's line, stored in the ace table's last slot.
// FUNCTION: SH3 0x00465130 -- pin pass: MATCH with UA_FL_PINS on the brace line; without it the patrol-sum unroll order and two sprintf register choices differ (48 bytes)
void CPageUboatAces::FillList()
{ UA_FL_PINS 
    float tons[100];
    SAceRowUA rows[100];
    memset(tons, 0, sizeof(tons));
    int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
    int a, j;
    for (a = 0; a < STAB_SEL(StabClamp(AcesLastUA(), 0, 40), AcesLastUA()); a++) {   // SH3B-13: the ace tables hold 40
        for (j = 0; j < AcesUA()->m_count[a]; j++) {
            if ((AcesUA()->m_year[a][j] * 100 + AcesUA()->m_month[a][j]) * 100 + AcesUA()->m_day[a][j] >= date)
                break;
            tons[a] += AcesUA()->m_tons[a][j];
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
    STAB_DO(if (AcesLastUA() >= 0 && AcesLastUA() < 40) strcpy(AcesUA()->m_name[AcesLastUA()], g_PlayerName)) STAB_ORIG(strcpy(AcesUA()->m_name[AcesLastUA()], g_PlayerName))   // SH3B-13: with Nb = 40 the player row went over m_count[]
    m_textBuf[0] = 0;
    m_text2Buf[0] = 0;
    if (n != 0) {
        sprintf(m_textBuf + strlen(m_textBuf), "%s\n\n", MenuStr(0x7b6));   // FITTED (order): the PCH inline MenuStr defers FillList past ??_G as in sh3.exe
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`%s\n\n`C0x00000000`", MenuStr(0x7b7));
    }
    int i;
    for (i = 0; i < n; i++) {
        sprintf(m_textBuf + strlen(m_textBuf), "%s\n", AcesUA()->m_name[rows[i].ace]);
        sprintf(m_text2Buf + strlen(m_text2Buf), "`C0xDC6E00FF`%.3f\n`C0x00000000`", rows[i].tons * 0.001f);
    }
    for (i = n; i < 17; i++) {
        sprintf(m_textBuf + strlen(m_textBuf), "\n`C0x00000000`");
        sprintf(m_text2Buf + strlen(m_text2Buf), "\n`C0x00000000`");
    }
    sprintf(m_textBuf + strlen(m_textBuf), "%s", STAB_SEL(AcesLastUA() >= 0 && AcesLastUA() < 40 ? AcesUA()->m_name[AcesLastUA()] : g_PlayerName, AcesUA()->m_name[AcesLastUA()]));   // SH3B-13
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
