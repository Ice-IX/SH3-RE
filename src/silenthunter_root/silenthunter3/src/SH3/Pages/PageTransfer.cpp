// PageTransfer.cpp -- the "Page Transfer" menu page (0x465b30-0x466b70): the flotillas of
// the current date and the transfer to one of them.  TU and class names reconstructed.
#include "PagesI_ext.h"
#include "PageTransfer.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#else                                       // the reference build: the original tokens (no include: it renumbers cl's local labels)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 6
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
    if (CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_000 >= 0) {
        int cur = m_ids[CareerI()->m_flotSel];
        for (int i = 0; i < CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_nTransfers; i++) {
            if (cur == CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_transfers[i].m_flotilla) {
                if (CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_transfers[i].m_patrols >= CareerI()->m_1d9908)
                    return true;
                long d, tm;
                AddMinutesToDateAndTime((CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_transfers[i].m_year * 100
                                         + CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_transfers[i].m_month) * 100
                                         + CareerI()->m_careers[c][CareerI()->m_curPatrol - 1].m_transfers[i].m_day,
                                        0, CareerI()->m_1d990c * 0xae60, &d, &tm);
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

// FUNCTION: SH3 0x00466080 (`end' before the test and the fill counter j, UpdateCareerAfterDays' forms; the name cleared in both arms of the second loop: the hoisted store was the fact behind "the cached zero" of the earlier records)
void CPageTransfer::FillFlotillas()
{
    for (int k = 0; k < 8; k++) {
        m_ids[k] = CareerI()->m_flotList[k];
        int n = 0;
        long date0, time;
        AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay,
                                g_startHour * 100 + g_startMinute, 0x9d80, &date0, &time);
        int date = date0;
        if (CareerI()->m_flotSel == -1)
            CareerI()->m_flotSel = 0;
        int cur = m_ids[CareerI()->m_flotSel];
        for (int i = 0; i < CareerI()->m_nFlotillas; i++) {
            int last = CareerI()->m_flotillas[i].m_nPeriods - 1;
            int end = (CareerI()->m_flotillas[i].m_endYear[last] * 100 + CareerI()->m_flotillas[i].m_endMonth[last]) * 100 + 0x1f;
            if (date >= (CareerI()->m_flotillas[i].m_startYear * 100 + CareerI()->m_flotillas[i].m_startMonth) * 100 + 1 && date < end) {
                STAB_DO(if (n >= 8) continue) m_ids[n] = CareerI()->m_flotillas[i].m_id;   // SH3B-20: m_ids[8] (a 9th active flotilla overwrote m_icons)
                if (cur == CareerI()->m_flotillas[i].m_id)
                    CareerI()->m_flotSel = n;
                n++;
            }
        }
        for (int j = n; j < STAB_SEL(StabClamp(CareerI()->m_nFlotillas, 0, 8), CareerI()->m_nFlotillas); j++)   // SH3B-20
            m_ids[j] = -1;
        if (m_ids[CareerI()->m_flotSel] == -1) {
            CareerI()->m_flotSel = 0;
            if (m_ids[CareerI()->m_flotSel] == -1)
                { STAB_DO(m_ids[0] = cur) STAB_ORIG(exit(0)) }   // SH3B-21: no flotilla active at the date: keep the current one instead of quitting
        }
    }
    for (int i = 0; i < 8; i++) {
        if (m_ids[i] != -1) {
            m_names[i][0] = 0;   // the name is cleared in BOTH arms: c2 hoists the common store between `cmp' and `je' (sh3.exe 0x466305) and the test's load serves the argument
            STAB_DO(StabCopy(m_names[i], MenuStr(m_ids[i]) ? MenuStr(m_ids[i]) : "", sizeof(m_names[i]))) STAB_ORIG(strcpy(m_names[i], MenuStr(m_ids[i])))   // SH3B-52: a flotilla string id past the table (NULL); bounded to the row
            m_icons[i]->m_current = m_ids[i] - 0x386;
            m_marks[i]->m_state = 1;
            m_status[i]->m_state = 1;
            m_statusText[i][0] = 0;
            strcpy(m_statusText[i], MenuStr(0x5b));
            if (CareerI()->m_flotSel == i && i != -1) {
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
    g_pGame->m_7a0 = 0x15000000;
    (*(MenuItem**)((char*)g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0) + 0x108))->m_state = 0;
    m_transfer->m_focusable = 0;
    FillFlotillas();
    char* month = MenuStr(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    Show(true, 0.2f, true);
}

// STUB: SH3 0x004664f0 -- msg/id registers differ and the common return is placed after case 0xaaaa0004; the flotilla loop of case 0xaaaa0004 is sh3.exe's instruction for instruction since fableX10 (the second career walk: `end' as a local in front of the test, item 194 A; 1645 of 1656 bytes); left: msg in esi / id in ebp, the zero of case 0xaaaa0004 in esi, the shared return behind case 0xaaaa0002 (no single node force)
int CPageTransfer::Message(int msg, unsigned int id, unsigned int p)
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
            if (STAB_SEL(m_sel != -1 && CanTransfer(), CanTransfer())) {   // SH3B-22: no flotilla checked (m_sel -1 indexed m_ids[-1] and was saved as the career's flotilla)
                m_status[CareerI()->m_flotSel]->m_state = 0;
                CareerI()->m_flotSel = m_sel;
                UpdateFlotillaBase();
                if (m_sel != -1) {
                    m_statusText[m_sel][0] = 0;
                    strcpy(m_statusText[m_sel], MenuStr(0x5d));
                }
                AdvanceCareerDays(CareerI()->m_1d9900);
                m_transfer->m_focusable = 0;
                CCareer* c = CareerI();
                int f = m_ids[c->m_flotSel] - 0x386;
                int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
                for (int j = 0; j < c->m_flotillas[f].m_nPeriods; j++) {
                    int end = (CareerI()->m_flotillas[f].m_endYear[j] * 100 + CareerI()->m_flotillas[f].m_endMonth[j]) * 100 + 0x1f;   // `end' in front of the test: one career walk for both halves, hoisted in front of the loop (sh3.exe 0x4667c7; item 194 A, as FillFlotillas)
                    if (date >= (CareerI()->m_flotillas[f].m_startYear * 100 + CareerI()->m_flotillas[f].m_startMonth) * 100 + 1 && date < end) {
                        CareerI()->m_base = CareerI()->m_flotillas[f].m_bases[j] - 0x2ee;
                        STAB_DO(CareerI()->m_1d9e50 = CareerI()->m_flotillas[f].m_departurePointLong[j]; CareerI()->m_departurePointLat = CareerI()->m_flotillas[f].m_departurePointLat[j]) STAB_ORIG(for (int k = 0; k < 2; k++)   // unrolled by c2: both stores go to m_1d9e50, the index stays (idx * 10 + k) * 8 as in sh3.exe
                            CareerI()->m_1d9e50 = CareerI()->m_flotillas[f].m_departurePoint[j][k])   // SH3B-23: longitude and latitude of the base's departure point (both went to m_1d9e50)
                        CareerI()->m_1d9e60 = CareerI()->m_flotillas[f].m_1690[j];
                        int years = g_startYear - CareerI()->m_flotillas[f].m_startYear;
                        int volatile r = (int)((Random32() * 2.3283064365386963e-10) * 5.0);   // the parentheses keep the two products (sh3.exe: fmul 2^-32, fmul 5.0); without them c1 folds the constants into 5 * 2^-32, which sh3.exe does not contain; FITTED: length device: r volatile (stored and re-read, 1645 -> 1656 = sh3.exe)
                        strcpy(CareerI()->m_baseName,
                               CareerI()->m_flotillas[f].m_names[years][g_startMonth][g_CampaignMode][r]);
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
                if (m_sel != -1 && m_sel != CareerI()->m_flotSel) {
                    m_statusText[m_sel][0] = 0;
                    m_status[m_sel]->m_state = 1;
                    strcpy(m_statusText[m_sel], MenuStr(0x5b));
                }
                m_selName[0] = 0;
                if (m_ids[i] != -1)
                    { STAB_DO(StabCopy(m_selName, MenuStr(m_ids[i]) ? MenuStr(m_ids[i]) : "", sizeof(m_selName))) STAB_ORIG(strcpy(m_selName, MenuStr(m_ids[i]))) }   // SH3B-52
                if (i != CareerI()->m_flotSel)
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
typedef char size_check_CPageTransfer[sizeof(CPageTransfer) == 0x914 ? 1 : -1];
