// PageTransfer.cpp -- the "Page Transfer" menu page (0x465b30-0x466b70): the flotillas of
// the current date and the transfer to one of them.  TU and class names reconstructed.
#include "PagesI_ext.h"
#include "PageFore.h"         // CPageFore (0x62000000): m_title
#include "PageTransfer.h"
#include "../../Stability/Stability.h"
#if defined(SH3MOD_ENABLED)                 // the mod API's career role (docs/modernization/MOD_API_STEP5_WORKPLAN.md G2)
#include "../../ModApi/ModHooks.h"
#include "../../ModApi/ModFilterHooks.h"
static __declspec(noinline) int ModCareerTransfer();
// CanTransfer: the owner's answer first (-1: the game decides)
#define CAREERMOD_TRANSFER()                if (SH3MOD_OWNED(SH3OV_CAREER)) { int careerModAllow = ModCareerTransfer(); if (careerModAllow >= 0) return careerModAllow != 0; }
#else                                       // VC7.1: the game's code only
#define CAREERMOD_TRANSFER()
#endif
// FUNCTION: SH3 0x00465b30
CPageTransfer::CPageTransfer(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x15000000)
{
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
    m_sel = -1;
}

// FUNCTION: SH3 0x00465b80
void CPageTransfer::SaveScrollOrigin()
{
    for (int i = 0; i < 8; i++) {
        m_buttons[i] = (MenuCheckBox*)FindByID(0x1500000b + i, NULL, false);
        m_icons[i] = (MenuStatBmpArray*)FindByID(0x15000003 + i, NULL, false);
        m_names[i][0] = 0;
        m_buttons[i]->m_text = m_names[i];
        m_marks[i] = FindByID(0x15000017 + i, NULL, false);
        m_marks[i]->m_state = 0;
        m_status[i] = FindByID(0x1500001f + i, NULL, false);
        m_statusText[i][0] = 0;
        m_status[i]->m_text = m_statusText[i];
    }
    m_transfer = (MenuControl*)FindByID(0x15000013, NULL, false);
    m_selText = FindByID(0x15000014, NULL, false);
    m_selName[0] = 0;
    m_selText->m_text = m_selName;
    m_backButton = FindByID(0x15000015, NULL, false);
    m_backHighlight = FindByID(0x15000016, NULL, false);
    m_backHighlight->m_state = 0;
    m_date = FindByID(0x15000027, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00465cc0
void CPageTransfer::Action(float dt)
{
    for (int i = 0; i < 8; i++)
        m_buttons[i]->m_focusable = 1;
    if (m_sel != -1) {
        m_buttons[m_sel]->m_checked = true;
        m_buttons[m_sel]->m_focusable = 3;
    }
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00465d60 CPageTransfer::`scalar deleting destructor'

// FUNCTION: SH3 0x00465da0
bool CPageTransfer::CanTransfer()
{
    if (g_gameMode != 1 && g_gameMode != 7)
        return false;
    CAREERMOD_TRANSFER()
    long date, time;
    AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay,
                            g_startHour * 100 + g_startMinute, 0x7620, &date, &time);
    if (date > 0x128ca8d) {
        g_pExitPrompt_r3->ShowOK(NULL, MenuStr(0x79d));
        return false;
    }
    if (g_PlayerRank == 13)
        return true;
    for (int m = 0; m < 9; m++)
        if (g_PlayerMedals[m] == 0x14f)
            return true;
    int c = CareerI()->GetCurrentCareer();
    if (CareerI()->m_curPatrol == 0) {
        g_pExitPrompt_r3->ShowOK(NULL, MenuStr(0x6f0));
        return false;
    }
    if (CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_careerNumber >= 0) {
        int cur = m_ids[CareerI()->m_flotillaIdx];
        for (int i = 0; i < CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_nbFlot; i++) {
            if (cur == CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_flotillas[i].m_flotilla) {
                if (CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_flotillas[i].m_nbPatrolsInFlotilla >= CareerI()->m_nbPatrolsInFlotilla)
                    return true;
                long d, tm;
                AddMinutesToDateAndTime((CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_flotillas[i].m_startYearInFlotilla * 100
                                         + CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_flotillas[i].m_startMonthInFlotilla) * 100
                                         + CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_flotillas[i].m_startDayInFlotilla,
                                        0, CareerI()->m_nbMonthsInFlotilla * 0xae60, &d, &tm);
                int y = d / 10000;
                int mo = (d - y * 10000) / 100;
                if (y < g_startYear)
                    return true;
                if (y == g_startYear) {
                    if (mo < g_startMonth)
                        return true;
                    if (mo == g_startMonth && d - (y * 100 + mo) * 100 <= g_startDay)
                        return true;
                }
            }
        }
    }
    return false;
}

// FUNCTION: SH3 0x00466080
void CPageTransfer::FillFlotillas()
{
    int stabSel = CareerI()->m_flotillaIdx;   // A2-EXE-07: the career's current flotilla, as UpdateCareerAfterDays takes it (m_ids[] is stale before the loop)
    int stabCur = CareerI()->m_flotList[(unsigned)stabSel < 10 ? stabSel : 0];
    for (int k = 0; k < 8; k++) {
        m_ids[k] = CareerI()->m_flotList[k];
        int n = 0;
        long date0, time;
        AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay,
                                g_startHour * 100 + g_startMinute, 0x9d80, &date0, &time);
        int date = date0;
        if (CareerI()->m_flotillaIdx == -1)
            CareerI()->m_flotillaIdx = 0;
        int cur = m_ids[CareerI()->m_flotillaIdx];
        for (int i = 0; i < CareerI()->m_nbFlotilla; i++) {
            int last = CareerI()->m_flotillas[i].m_nbBases - 1;
            int end = (CareerI()->m_flotillas[i].m_date1[last] * 100 + CareerI()->m_flotillas[i].m_month1[last]) * 100 + 0x1f;
            if (date >= (CareerI()->m_flotillas[i].m_date[0] * 100 + CareerI()->m_flotillas[i].m_month[0]) * 100 + 1 && date < end) {
                STAB_DO(if (n >= 8) continue) m_ids[n] = CareerI()->m_flotillas[i].m_flotilla;   // SH3B-20: m_ids[8] (a 9th active flotilla overwrote m_icons)
                if (cur == CareerI()->m_flotillas[i].m_flotilla)
                    CareerI()->m_flotillaIdx = n;
                n++;
            }
        }
        for (int j = n; j < STAB_SEL(StabClamp(CareerI()->m_nbFlotilla, 0, 8), CareerI()->m_nbFlotilla); j++)   // SH3B-20
            m_ids[j] = -1;
        if (m_ids[CareerI()->m_flotillaIdx] == -1) {
            CareerI()->m_flotillaIdx = 0;
            if (m_ids[CareerI()->m_flotillaIdx] == -1)
                { STAB_DO(m_ids[0] = stabCur) STAB_ORIG(exit(0)) }   // SH3B-21: no flotilla active at the date: keep the current one instead of quitting (A2-EXE-07: m_flotList[m_flotillaIdx], not the stale m_ids[] value)
        }
    }
    for (int i = 0; i < 8; i++) {
        if (m_ids[i] != -1) {
            m_names[i][0] = 0;   // the name is cleared in both arms
            STAB_DO(StabCopy(m_names[i], MenuStr(m_ids[i]) ? MenuStr(m_ids[i]) : "", sizeof(m_names[i]))) STAB_ORIG(strcpy(m_names[i], MenuStr(m_ids[i])))   // SH3B-52: a flotilla string id past the table (NULL); bounded to the row
            m_icons[i]->m_current = m_ids[i] - 0x386;
            m_marks[i]->m_state = 1;
            m_status[i]->m_state = 1;
            m_statusText[i][0] = 0;
            strcpy(m_statusText[i], MenuStr(0x5b));
            if (CareerI()->m_flotillaIdx == i && i != -1) {
                m_sel = i;
                m_status[i]->m_state = 0;
                m_selName[0] = 0;
                if (m_ids[m_sel] != -1)
                    { STAB_DO(StabCopy(m_selName, MenuStr(m_ids[m_sel]) ? MenuStr(m_ids[m_sel]) : "", sizeof(m_selName))) STAB_ORIG(strcpy(m_selName, MenuStr(m_ids[m_sel]))) }   // SH3B-52
            }
        } else {
            m_names[i][0] = 0;
            m_icons[i]->m_current = -1;
            m_marks[i]->m_state = 0;
            m_status[i]->m_state = 0;
        }
    }
}

// FUNCTION: SH3 0x00466440
void CPageTransfer::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_returnPage = 0x15000000;
    ((CPageFore*)g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0))->m_title->m_state = 0;
    m_transfer->m_focusable = 0;
    FillFlotillas();
    char* month = MenuStr(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    Show(true, 0.2f, true);
}

// FUNCTION: SH3 0x004664f0
intptr_t CPageTransfer::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("TransferMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x409)) {
            int i = id - 0x1500000b;
            if (i < 8 && i >= 0) {
                for (int k = 0; k < 8; k++)
                    m_buttons[k]->m_checked = false;
                if (m_sel != -1 && m_sel == i)
                    m_buttons[i]->m_checked = true;
                m_backHighlight->m_state = 0;
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x15000001 == 0)
                m_backHighlight->m_state = 0;
            else if (id - 0x15000015 == 0) {
                m_backHighlight->m_state = 1;
                float x, y;
                m_backButton->GetAbsPos(&x, &y);
                m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (id - 0x15000013 == 0) {
            if (STAB_SEL(CanTransfer() && m_sel != -1, CanTransfer())) {   // SH3B-22: CanTransfer (and its refusal box) first, as 1.4b; then no flotilla checked (m_sel -1 indexed m_ids[-1] and was saved as the career's flotilla)
                m_status[CareerI()->m_flotillaIdx]->m_state = 0;
                CareerI()->m_flotillaIdx = m_sel;
                UpdateFlotillaBase();
                if (m_sel != -1) {
                    m_statusText[m_sel][0] = 0;
                    strcpy(m_statusText[m_sel], MenuStr(0x5d));
                }
                AdvanceCareerDays(CareerI()->m_transferFlotilla);
                m_transfer->m_focusable = 0;
                CCareer* c = CareerI();
                int f = m_ids[c->m_flotillaIdx] - 0x386;
                int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
                for (int j = 0; j < c->m_flotillas[f].m_nbBases; j++) {
                    int end = (CareerI()->m_flotillas[f].m_date1[j] * 100 + CareerI()->m_flotillas[f].m_month1[j]) * 100 + 0x1f;   // `end' computed in front of the test
                    if (date >= (CareerI()->m_flotillas[f].m_date[0] * 100 + CareerI()->m_flotillas[f].m_month[0]) * 100 + 1 && date < end) {
                        CareerI()->m_crtPort = CareerI()->m_flotillas[f].m_base[j] - 0x2ee;
                        STAB_DO(CareerI()->m_departurePointLong = CareerI()->m_flotillas[f].m_departurePointLong[j]; CareerI()->m_departurePointLat = CareerI()->m_flotillas[f].m_departurePointLat[j]) STAB_ORIG(for (int k = 0; k < 2; k++)   // unrolled by c2: both stores go to m_departurePointLong, the index stays (idx * 10 + k) * 8 as in sh3.exe
                            CareerI()->m_departurePointLong = CareerI()->m_flotillas[f].m_departurePointLong[j * 10 + k])   // SH3B-23: longitude and latitude of the base's departure point (both went to m_1d9e50)
                        CareerI()->m_departurePointHeading = CareerI()->m_flotillas[f].m_heading[j];
                        int years = g_startYear - CareerI()->m_flotillas[f].m_date[0];
                        int r = (int)((Random32() * 2.3283064365386963e-10) * 5.0);   // the parentheses keep the two products (sh3.exe: fmul 2^-32, fmul 5.0); without them c1 folds the constants into 5 * 2^-32, which sh3.exe does not contain
                        strcpy(CareerI()->m_patrolArea,
                               CareerI()->m_flotillas[f].m_months[years][g_startMonth - 1][g_CampaignMode][r]);
                        break;
                    }
                }
            } else if (m_sel != -1) {
                m_statusText[m_sel][0] = 0;
                strcpy(m_statusText[m_sel], MenuStr(0x5c));
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407) && id - 0x15000015 == 0)
            Open(0x06000000, 0);
        break;
    case 0xaaaa0005:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x409)) {
            int i = id - 0x1500000b;
            if (i >= 0 && i < 8 && m_marks[i]->m_state == 1) {
                m_sel = m_buttons[i]->m_checked ? i : -1;
                if (m_sel != -1 && m_sel != CareerI()->m_flotillaIdx) {
                    m_statusText[m_sel][0] = 0;
                    m_status[m_sel]->m_state = 1;
                    strcpy(m_statusText[m_sel], MenuStr(0x5b));
                }
                m_selName[0] = 0;
                if (m_ids[i] != -1)
                    { STAB_DO(StabCopy(m_selName, MenuStr(m_ids[i]) ? MenuStr(m_ids[i]) : "", sizeof(m_selName))) STAB_ORIG(strcpy(m_selName, MenuStr(m_ids[i]))) }   // SH3B-52
                if (i != CareerI()->m_flotillaIdx)
                    m_transfer->m_focusable = 1;
                else
                    m_transfer->m_focusable = 0;
            }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Identical to CPageCareerHist::Refresh (ICF kept 0x48f060).
// FUNCTION: SH3 0x0048f060
void CPageTransfer::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
typedef char size_check_CPageTransfer[sizeof(void *) != 4 || sizeof(CPageTransfer) == 0x914 ? 1 : -1];

#if defined(SH3MOD_ENABLED)
// ---- the mod API's career role (5G G2): CanTransfer's owner (-1: the game decides)
static __declspec(noinline) int ModCareerTransfer()
{
    CCareer* gi = CareerI();
    SH3CareerTransfer t = { sizeof(t), gi->m_curPatrol, g_PlayerRank,
                            gi->m_flotillaIdx >= 0 && gi->m_flotillaIdx < 10 ? gi->m_flotList[gi->m_flotillaIdx] : 0 };
    sh3i32 allow = -1;
    if (SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_TRANSFER, &t, &allow) != SH3MOD_OK)
        return -1;
    return allow;
}
#endif
