#include "StdAfx.h"  // PageNetMissionSettings.cpp -- the "Page net mission settings" menu page (id 0x59000000).
// TU name reconstructed; code 0x4879e0-0x4881af, .rdata 0x525c44-0x525db7.  Part of sh3.exe.
// While the page is open, the generator's month and year hold list indexes (month 0..11, year
// - 1939); they are converted back to 1-based month and real year around Generate.
#include "PagesL_ext.h"
#include "ListBinder.h"
#include "PageStatus.h"
#include "PageNetMissionSettings.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked

typedef char size_check_CPageNetMissionSettings[sizeof(void *) != 4 || sizeof(CPageNetMissionSettings) == 0x1c8 ? 1 : -1];

// Menu string ids of each list box's choices (the binder shows entry [value]).
static const int s_offOn[2] = { 0xb, 0xa };
static const int s_timeOfDay[4] = { 0xc81, 0xc82, 0xc83, 0xc84 };
static const int s_seaState[3] = { 0xc86, 0xc87, 0xc88 };
static const int s_missionType[3] = { 0xc8a, 0xc8b, 0xc8c };
static const int s_escort[4] = { 0xc8e, 0xc8f, 0xc90, 0xc8c };
static const int s_traffic[5] = { 0xc92, 0xc8e, 0xc8f, 0xc90, 0xc8c };
static const int s_24[3] = { 0xc94, 0xc95, 0xc96 };
static const int s_weather[3] = { 0xc92, 0xc98, 0xc99 };
static const int s_distance[3] = { 0xc9b, 0xc9c, 0xc9d };
static const int s_months[12] = { 0x2b3, 0x2b4, 0x2b5, 0x2b6, 0x2b7, 0x2b8, 0x2b9, 0x2ba, 0x2bb, 0x2bc, 0x2bd, 0x2be };
static const int s_years[6] = { 0xca5, 0xca6, 0xca7, 0xca8, 0xca9, 0xcaa };

// FUNCTION: SH3 0x004879e0
CPageNetMissionSettings::CPageNetMissionSettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x59000000)
{
    m_gen.m_nMonth--;
    m_gen.m_nYear -= 1939;
    m_defaultFocus = 0x59000023;
    m_escPage = 0x57000000;
    m_closeOnFadeOut = true;
    m_generate = 0;
}

// OK (0x59000023) requests the generation (done in Action); 0x59000019 restores the defaults.
// FUNCTION: SH3 0x00487a60
intptr_t CPageNetMissionSettings::Message(int msg, uintptr_t a, uintptr_t b)
{
    if (msg == BUTTON_RELEASED) {
        switch (a) {
        case 0x59000023:
            m_generate = 1;
            break;
        case 0x5900001c:
            Open(m_escPage, 0);
            break;
        case 0x59000019:
            m_gen.SetDefaults();
            m_gen.m_nMonth--;
            m_gen.m_nYear -= 1939;
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00487b10
void CPageNetMissionSettings::ResetAlpha()
{
    m_generate = 0;
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x00487b40 CPageNetMissionSettings::`scalar deleting destructor'

// Binds each horizontal list box to its generator field (CListBinder writes the chosen index).
// FUNCTION: SH3 0x00487b80
void CPageNetMissionSettings::SaveScrollOrigin()
{
    MenuItem* item = FindByID(0x59000002, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_years, 6, (char*)&m_gen.m_nYear);
    item = FindByID(0x59000018, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_months, 12, (char*)&m_gen.m_nMonth);
    item = FindByID(0x59000011, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_timeOfDay, 4, (char*)&m_gen.m_nTimeOfDay);
    item = FindByID(0x59000003, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_seaState, 3, (char*)&m_gen.m_nSeaState);
    item = FindByID(0x59000005, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_weather, 3, (char*)&m_gen.m_nWeather);
    item = FindByID(0x5900000a, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_missionType, 3, (char*)&m_gen.m_nMissionType);
    item = FindByID(0x5900000c, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_escort, 4, (char*)&m_gen.m_nEscort);
    item = FindByID(0x5900000d, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_traffic, 5, (char*)&m_gen.m_nTraffic);
    item = FindByID(0x5900000e, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_24, 3, (char*)&m_gen.m_nEscortExperience);
    item = FindByID(0x5900000f, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_offOn, 2, (char*)&m_gen.m_bInAirCover);
    item = FindByID(0x59000010, 0, 0);
    if (item)
        new CListBinder((MenuHorizListBox*)item, s_distance, 3, (char*)&m_gen.m_nDistance);
    MenuGroup::SaveScrollOrigin();
}

// The generated mission's briefing: menu format string 0xc01 filled with the chosen settings
// (called while month is 1-based and year real).
// FUNCTION: SH3 0x00487e20
void CPageNetMissionSettings::FormatBriefing(CMissionGenerator* gen, char* out)
{
    int onOff = s_offOn[gen->m_bInAirCover];
    int i24 = s_24[gen->m_nEscortExperience];
    char* s24 = MenuStr(i24);
    int itr = s_traffic[gen->m_nTraffic];
    char* traffic = MenuStr(itr);
    int ies = s_escort[gen->m_nEscort];
    char* escort = MenuStr(ies);
    int ity = s_missionType[gen->m_nMissionType];
    char* type = MenuStr(ity);
    int iwe = s_weather[gen->m_nWeather];
    char* weather = MenuStr(iwe);
    int ise = s_seaState[gen->m_nSeaState];
    char* sea = MenuStr(ise);
    int ito = s_timeOfDay[gen->m_nTimeOfDay];
    char* tod = MenuStr(ito);
    int imo = s_months[gen->m_nMonth - 1];
    char* month = MenuStr(imo);
    char* fmt = MenuStr(0xc01);
    if (StabOn()) {   // UI-12: out is the one caller's briefing[0x2000] (OnFrame)
        char* oo_ = MenuStr(onOff);
        unsigned int sl_ = StabSLen(month, tod, sea, weather), s2_ = StabSLen(type, escort, traffic, s24);
        if (s2_ > sl_)
            sl_ = s2_;
        if (StabSLen(oo_) > sl_)
            sl_ = StabSLen(oo_);
        StabFmtCut(out, 0x2000, fmt, "dsssssssss", sl_, (int)gen->m_nYear, month, tod, sea, weather, type, escort, traffic, s24, oo_);
        return;
    }
    sprintf(out, fmt, gen->m_nYear, month, tod, sea, weather, type, escort, traffic, s24,
            MenuStr(onOff));
}

// Generation, a frame after the request so the status text (0xcb1) is drawn: the mission is
// written to <data path>/themap.map, its [Mission] Briefing set to FormatBriefing's text (also the
// briefing sent to the clients), and the session is created (Page NetSession on success).
// Every frame the date is kept inside the allowed range: from September of the first year
// (1939) to October of the sixth (1944).
// FUNCTION: SH3 0x00487f60
void CPageNetMissionSettings::Action(float dt)
{
    MenuPage::Action(dt);
    switch (m_generate) {
    case 1:
        g_pGame->m_page2a->SetStatusTextID(0xcb1);
        m_generate = 2;
        break;
    case 2:
        if (m_state == 1) {
            m_gen.m_nMonth++;
            m_gen.m_nYear += 1939;
            m_gen.m_nEnabled = atoi(g_pGame->m_net.m_maxPlayers) < 8 ? atoi(g_pGame->m_net.m_maxPlayers) : 8;
            if (m_gen.m_nEnabled <= 0)
                m_gen.m_nEnabled = 8;
            char path[1024];
            sprintf(path, "%s/%s", GetDataPath(), "themap.map");
            bool ok = m_gen.Generate(path);
            if (ok) {
                char briefing[0x2000];
                FormatBriefing(&m_gen, briefing);
                CIniFile ini(path, false);
                ini.SetPrivateProfileString("Mission", "Briefing", briefing, 0);
                ini.SaveFile(true);
                strncpy(g_pGame->m_net.m_text.m_text, briefing, 999);
            }
            m_gen.m_nMonth--;
            m_gen.m_nYear -= 1939;
            g_pGame->m_page2a->Close();
            g_pGame->m_net.m_missionFile[0] = 0;
            if (!ok) {
                g_pExitPrompt_r3->ShowOK("", MenuStr(0xcd1));
                m_generate = 0;
                break;
            }
            if (StartNetGame() == 666)
                Open(0x52000000, 0);
        }
        m_generate = 0;
        break;
    }
    if (m_gen.m_nYear == 0 && m_gen.m_nMonth < 8)
        m_gen.m_nMonth = 8;
    if (m_gen.m_nYear == 5 && m_gen.m_nMonth > 9)
        m_gen.m_nMonth = 9;
}

// ICF-folded with CPageCareerHist::Refresh (0x48f060).
void CPageNetMissionSettings::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
