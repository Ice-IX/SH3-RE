#define KERNEL_DEFER_OPERATORS  // PageCareerMenu.cpp -- "Page career menu" (id 0x04000000). TU name reconstructed; code 0x451110-0x451c7f, .rdata 0x521778-0x5218cb. FITTED (emission order, the GroupComStatus device): EngOperators.h after the class headers, so ??_GCPageCareerMenu waits for ??3 and heads the end phase as in sh3.exe
__declspec(dllimport) inline void* __cdecl operator new(unsigned int size, char const* file, int line); inline void PCM_Late();   // FITTED (emission order): the placement new used by header inlines before EngOperators.h; PCM_Late is an empty inline defined on the last line (ResetAlpha, Refresh and Action follow ??_G in the end phase)
#include "PageCareerMenu.h"
#include "PageMessage.h"
#include "../../Stability/Stability.h"
#include "../../Kernel/EngOperators.h"
// Image: sh3.exe.  The career hub shown in port between patrols: a calendar (day, month, year,
// weekday) that counts up to the career date after time passed in port, the captain's summary
// (name, rank, renown, boat, flotilla), and six entries: U-boat (0x07000000), barracks
// (0x67000000), logs (0x06000000), start patrol (via the patrol briefing "Page Campaign",
// 0x18000000, after writing the player submarine file), settings (0x05000000) and main menu
// (0x63000000).  U-boat and logs are disabled before the first patrol has a base (m_base == -1).
// FUNCTION: SH3 0x00451110
CPageCareerMenu::CPageCareerMenu(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x04000000)
{
    m_closeOnFadeOut = true;
    m_day = 1;
    m_escPage = 0x03000000;
    m_timer = 0;
    m_month = 9;
    m_year = 1939;
}

// FUNCTION: SH3 0x00451180
void CPageCareerMenu::SaveScrollOrigin()
{
    for (int i = 0; i < 6; i++) {
        m_items[i] = (MenuStatBmpArray*)FindByID(0x4000001 + i, 0, 0);
        m_items[i]->m_current = -1;
    }
    m_dayItem = FindByID(0x400000d, 0, 0);
    m_dayText[0] = 0;
    m_dayItem->m_text = m_dayText;
    m_yearItem = FindByID(0x400000e, 0, 0);
    m_yearText[0] = 0;
    m_yearItem->m_text = m_yearText;
    m_monthItem = FindByID(0x400000f, 0, 0);
    m_monthText[0] = 0;
    m_monthItem->m_text = m_monthText;
    m_weekdayItem = FindByID(0x4000010, 0, 0);
    m_weekdayText[0] = 0;
    m_weekdayItem->m_text = m_weekdayText;
    m_4c0 = FindByID(0x4000008, 0, 0);
    m_4c4 = FindByID(0x400000a, 0, 0);
    m_text[0] = 0;
    m_4c4->m_text = m_text;
    m_back = FindByID(0x400000b, 0, 0);
    m_highlight = FindByID(0x400000c, 0, 0);
    m_highlight->m_state = 0;
    MenuGroup::SaveScrollOrigin();
}

// Focus moves the highlight between the six entries and the back button; a release opens the
// page of the entry (the barracks get this page as their escape target).
// FUNCTION: SH3 0x004512c0
int CPageCareerMenu::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("CareerMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            int i = id - 0x4000001;
            if (i >= 0 && i < 6) {
                m_items[i]->m_current = 0;
                int j;
                for (j = 0; j < i; j++)
                    m_items[j]->m_current = -1;
                for (j = i + 1; j < 6; j++)
                    m_items[j]->m_current = -1;
                m_highlight->m_state = 0;
            } else if (id - 0x4000007 == 0) {
                m_items[0]->m_current = -1;
                m_items[1]->m_current = -1;
                m_items[2]->m_current = -1;
                m_items[3]->m_current = -1;
                m_items[4]->m_current = -1;
                m_items[5]->m_current = -1;
                m_highlight->m_state = 0;
            } else if (id - 0x400000b == 0) {
                m_highlight->m_state = 1;
                float x, y;
                m_back->GetAbsPos(&x, &y);
                m_highlight->MoveTo(x - 2.0f, y + 2.0f, m_back->m_w + 4.0f, m_back->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            switch (id) {
            case 0x4000001:
                Open(0x7000000, 0);
                break;
            case 0x4000002:
                CareerC()->m_1fea64 = false;
                ((MenuPage*)GetGameObject(0x67000000))->m_escPage = 0x4000000;
                Open(0x67000000, 0);
                break;
            case 0x4000003:
                Open(0x6000000, 0);
                break;
            case 0x4000004:
                LoadPlayerSubmarine(false);
                Open(0x18000000, 0);
                break;
            case 0x4000005:
                Open(0x5000000, 0);
                break;
            case 0x4000006:
                Open(0x63000000, 0);
                break;
            default:
                if (id - 0x400000b == 0)
                    Open(0x3000000, 0);
                break;
            }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Makes the shown calendar date the career date (no animation).
// FUNCTION: SH3 0x00451650
void CPageCareerMenu::SyncDate()
{
    m_day = g_startDay;
    m_month = g_startMonth;
    m_year = g_startYear;
}

// FUNCTION: SH3 0x00451680 CPageCareerMenu::`scalar deleting destructor'

extern int g_CampaignMode;                  // 0x5f603c
extern int g_subVersion;                    // 0x5f6040
extern char g_BoatNames[][5][0x100];        // 0x53d2d8 (campaign, version): "SSTypeIIA"...

// Shows the date and the player's summary.  (When the shown date differs from the career
// date, the month and year strings are written into the day text: kept as in the original.)
// FUNCTION: SH3 0x004516c0
void CPageCareerMenu::ResetAlpha()
{ PCM_Late();   // FITTED: emission order (no code)
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x04000000;
    PageItem108(g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0))->m_state = 0;
    if (m_day != g_startDay)
        sprintf(m_dayText, "%d", m_day);
    else
        sprintf(m_dayText, "%d", g_startDay);
    if (m_month != g_startMonth)
        sprintf(m_dayText, "%d", m_month);
    else
    {
        int m = g_startMonth + 0x2b2;
        sprintf(m_monthText, "%s", g_MenuStrings.GetString(m));
    }
    if (m_year != g_startYear)
        sprintf(m_dayText, "%d", m_year);
    else
        sprintf(m_yearText, "%d", g_startYear);
    // A3-G1-06 (A): the month and year arms above print into the day text; with the fixes on the three texts
    // show the animation's own date, as Action writes them on its next tick
    if (StabOn()) {
        sprintf(m_dayText, "%d", m_day);
        if (m_month >= 1 && m_month <= 12)
            sprintf(m_monthText, "%s", g_MenuStrings.GetString(m_month + 0x2b2));
        sprintf(m_yearText, "%d", m_year);
    }
    if (m_day == g_startDay && m_month == g_startMonth && m_year == g_startYear)
        sprintf(m_weekdayText, "%s", g_MenuStrings.GetString(GetDayOfWeek(g_startYear, g_startMonth, g_startDay) + 0x578));
    else
        sprintf(m_weekdayText, "%s", g_MenuStrings.GetString(GetDayOfWeek(m_year, m_month, m_day) + 0x578));
    int flot = CareerC()->m_flotList[CareerC()->m_flotSel];
    char* s0f = g_MenuStrings.GetString(0xf);
    char* s33 = g_MenuStrings.GetString(0x33);
    char* s31 = g_MenuStrings.GetString(0x31);
    char* rank = g_MenuStrings.GetString(g_PlayerRank + 0xa0);
    char* s0e = g_MenuStrings.GetString(0xe);
    char* s200 = g_MenuStrings.GetString(200);
    sprintf(m_text,
            "%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%.02f\n\n"
            "`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n",
            s200, g_PlayerName, s0e, rank, s31, g_PlayerRenown, s33, &g_BoatNames[g_CampaignMode][g_subVersion][6],
            s0f, g_MenuStrings.GetString(flot));
    if (CareerC()->m_base == -1) {
        ((MenuControl*)m_items[0])->m_focusable = 0;
        ((MenuControl*)m_items[2])->m_focusable = 0;
    } else {
        ((MenuControl*)m_items[0])->m_focusable = 1;
        ((MenuControl*)m_items[2])->m_focusable = 1;
    }
    Show(true, 0, true);
}

// Leaving the page: coming from "career new" / main menu with no patrol made yet, the player is
// asked first (string 0x7b5) and may stay.  Otherwise the patrol start record is saved
// (SaveCareer) and the date animation flag is set for the next visit.
// FUNCTION: SH3 0x00451970
void CPageCareerMenu::Refresh()
{ PCM_Late();   // FITTED: emission order (no code)
    if ((m_prevPage == 0x3000000 || m_prevPage == 0x63000000) && CareerC()->m_curPatrol == 0
        && g_pMessageBox->Ask(0, g_MenuStrings.GetString(0x7b5), 1) == 1)
        return;
    MenuPage::Refresh();
    Show(false, 0.001f, true);
    CareerC()->m_1d9cf7 = true;
    SaveCareer();
}

// The calendar animation: while CCareer::m_1d9cf7 is set, the shown date advances one day every
// 0.1 s (no leap years in the month table) until it reaches the career date; otherwise it shows
// the career date directly.  Weekday names are menu strings 0x578 + day of week, months 0x2b2 + m.
STAB_SWITCH(FixCalendarLeapDay, 1)      // SH3A-11
// FUNCTION: SH3 0x00451a00
void CPageCareerMenu::Action(float dt)
{ PCM_Late();   // FITTED: emission order (no code)
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    if (!CareerC()->m_1d9cf7) {
        m_day = g_startDay;
        m_month = g_startMonth;
        m_year = g_startYear;
        sprintf(m_dayText, "%d", m_day);
        sprintf(m_monthText, "%s", MenuStr(m_month + 0x2b2));
        sprintf(m_yearText, "%d", m_year);
        sprintf(m_weekdayText, "%s", g_MenuStrings.GetString(GetDayOfWeek(m_year, m_month, m_day) + 0x578));
        return;
    }
    m_timer += dt;
    if (m_timer < 0.1f)
        return;
    m_timer = 0;
    int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    // SH3A-11 (B, FixCalendarLeapDay): February has 29 days in a leap year (the animation never reached
    // 29 February and cycled 1-28 February forever)
    if (STAB_FIX(FixCalendarLeapDay) && m_year % 4 == 0 && (m_year % 100 != 0 || m_year % 400 == 0))
        days[1] = 29;
    if (m_day != g_startDay || m_month < g_startMonth || m_month != g_startMonth || m_year != g_startYear) {   // FITTED: the month is compared twice (sh3.exe keeps g_startMonth in edx: a two-use web; c2 folds `jl L; jne L` to `jne L`)
        if (m_day < days[m_month - 1])
            m_day++;
        else
            m_day = 1;
    }
    if (m_day == 1 && (m_month != g_startMonth || m_year != g_startYear)) {
        if (++m_month == 13)
            m_month = 1;
    }
    if (m_day == 1 && m_month == 1 && m_year != g_startYear)
        m_year++;
    sprintf(m_dayText, "%d", m_day);
    sprintf(m_monthText, "%s", MenuStr(m_month + 0x2b2));
    sprintf(m_yearText, "%d", m_year);
    sprintf(m_weekdayText, "%s", g_MenuStrings.GetString(GetDayOfWeek(m_year, m_month, m_day) + 0x578));
}
inline void PCM_Late() {}   // FITTED (emission order; no code): the late inline of ResetAlpha, Refresh and Action
