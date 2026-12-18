#include "StdAfx.h"  // PageNetGameSettings.cpp -- the "Page net game settings" menu page (id 0x58000000).
// TU name reconstructed; code 0x487350-0x4879df, .rdata 0x525b68-0x525c43.  Part of sh3.exe.
// A multiplayer mission is a folder <dir>/<name>/ holding <name>.mis; <dir> comes from
// data/cfg/Localization.cfg [MultiMissions] <language number>.
#include "PagesL_ext.h"
#include "PageNetGameSettings.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
typedef char size_check_CPageNetGameSettings[sizeof(void *) != 4 || sizeof(CPageNetGameSettings) == 0x2a24 ? 1 : -1];

// Fills the list with the subfolder names of m_dir (one per mission).
// FUNCTION: SH3 0x00487350
void CPageNetGameSettings::ScanDir(MenuListBox* list)
{
    _finddata_t fd;
    char pattern[1024];
    sprintf(pattern, "%s*", m_dir);
    if (!list)
        return;
    list->Clear();
    intptr_t h = _findfirst(pattern, &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, ".."))
            list->AddItem(fd.name);
    } while (!_findnext(h, &fd));
    _findclose(h);
}

// FUNCTION: SH3 0x00487430
CPageNetGameSettings::CPageNetGameSettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x58000000)
{
    m_list = 0;
    m_briefing[0] = 0;
    m_players[0] = 0;
    m_humanPlayers = 0;
    m_closeOnFadeOut = true;
    m_escPage = 0x57000000;
}

// FUNCTION: SH3 0x00487490
void CPageNetGameSettings::SaveScrollOrigin()
{
    m_list = (MenuListBox*)FindByID(0x58000007, 0, 0);
    STAB_DO(if (MenuItem* t = FindByID(0x58000006, 0, 0)) t->SetText(m_briefing)) STAB_ORIG(FindByID(0x58000006, 0, 0)->SetText(m_briefing))   // GA-15
    STAB_DO(if (MenuItem* t = FindByID(0x58000004, 0, 0)) t->SetText(m_players)) STAB_ORIG(FindByID(0x58000004, 0, 0)->SetText(m_players))   // GA-15
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004874f0
void CPageNetGameSettings::Refresh()
{
    if (m_list)
        m_list->Clear();
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x00487520 CPageNetGameSettings::`scalar deleting destructor'

// Loads the selected mission file to show its briefing (also kept, at most 999 characters, as
// the briefing sent to the clients) and its number of human player slots.
// FUNCTION: SH3 0x00487560
void CPageNetGameSettings::UpdateMission()
{
    if (!m_list)
        return;
    char path[MAX_PATH];
    STAB_DO(const char* s = ((CListBoxH*)m_list)->SelText(); if (!s || strlen(m_dir) + 2 * strlen(s) + 6 > sizeof(path)) return) sprintf(path, "%s%s/%s.mis", m_dir, ((CListBoxH*)m_list)->SelText(), ((CListBoxH*)m_list)->SelText());   // GA-12: the mission path must fit path[MAX_PATH]
    CMission mission;
    mission.Deserialize(path);
    strncpy(g_pGame->m_net.m_text.m_text, mission.m_szBriefing, 999);
    strncpy(m_briefing, mission.m_szBriefing, 10000);
    m_humanPlayers = mission.GetNumberOfHumanPlayers();
    char* label = g_MenuStrings.GetString(0xbee);
    sprintf(m_players, "%s %d", label, m_humanPlayers);
}

// Selection change: remember the index, show the mission.  0x58000019 clears the briefing;
// 0x58000003 (OK): if the mission has fewer human slots than the session's maximum players, the
// player is asked to accept the lower maximum; the .mis file is then copied to
// <data path>/themap.map (Multiplayer.act sends it to the clients, Multiplayer/PageNetSession.cpp),
// its name stored in CNetSettings::m_missionFile and the session created; Page NetSession opens on any
// non-zero result of StartNetGame (its error codes are non-zero too; Page net mission settings
// tests for 666).
// FUNCTION: SH3 0x00487680
intptr_t CPageNetGameSettings::Message(int msg, uintptr_t a, uintptr_t b)
{
    int size;
    char text[1024];
    char path[1024];
    char mapPath[1024];
    switch (msg) {
    case LISTBOX_CURRENT_SELECTION_CHANGED:
        if (a == 0x58000007) {
            g_pGame->m_net.m_text.m_missionIdx = b;
            UpdateMission();
        }
        break;
    case BUTTON_RELEASED:
        switch (a) {
        case 0x5800001c:
            Open(m_escPage, 0);
            break;
        case 0x58000019: {
            CNetText& t = g_pGame->m_net.m_text;
            t.m_missionIdx = 0;
            t.m_text[0] = 0;
            t.m_unused_3f0 = false;
            break;
        }
        case 0x58000003: {
            if (m_humanPlayers < atoi(g_pGame->m_net.m_maxPlayers)) {
                char* fmt = g_MenuStrings.GetString(0xceb);
                STAB_DO(StabFmtCut(text, sizeof(text), fmt, "d", 0, m_humanPlayers)) STAB_ORIG(sprintf(text, fmt, m_humanPlayers))   // UI-12
                if (g_pExitPrompt_r3->Ask("", text, 0) == 1)
                    return 0;
                itoa(STAB_SEL(m_humanPlayers > 0 ? m_humanPlayers : 1, m_humanPlayers), g_pGame->m_net.m_maxPlayers, 10);   // GA-13: not a 0-player session   // the old CRT name (oldnames.lib)
            }
            STAB_DO(const char* s = ((CListBoxH*)m_list)->SelText(); if (!s || strlen(m_dir) + 2 * strlen(s) + 6 > sizeof(path)) { g_pExitPrompt_r3->ShowOK(g_MenuStrings.GetString(0xbc2), g_MenuStrings.GetString(0xcb7)); break; }) sprintf(path, "%s%s/%s.mis", m_dir, ((CListBoxH*)m_list)->SelText(), ((CListBoxH*)m_list)->SelText());   // GA-12: path[1024]
            size = 0;
            char* data = ReadBinaryFile(path, &size);
            if (!data) {
                STAB_DO(StabFmtCut(text, sizeof(text), g_MenuStrings.GetString(0xc14), "s", StabSLen(path), path)) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(0xc14), path))   // UI-12
                g_pExitPrompt_r3->ShowOK(g_MenuStrings.GetString(0xbc2), text);
                break;
            }
            sprintf(mapPath, "%s/%s", GetDataPath(), "themap.map");
            STAB_DO(if (!WriteBinaryFile(mapPath, data, size, false)) { EngFree(data); StabFmtCut(text, sizeof(text), g_MenuStrings.GetString(0xc14), "s", StabSLen(mapPath), mapPath); g_pExitPrompt_r3->ShowOK(g_MenuStrings.GetString(0xbc2), text); break; }) STAB_ORIG(WriteBinaryFile(mapPath, data, size, false))   // GA-13: no game start without the map file
            EngFree(data);
            strncpy(g_pGame->m_net.m_missionFile, ((CListBoxH*)m_list)->GetSelText(), sizeof(g_pGame->m_net.m_missionFile)); STAB_DO(g_pGame->m_net.m_missionFile[0x103] = 0)   // GA-12: terminated
            if (StartNetGame())
                Open(0x52000000, 0);
            break;
        }
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// Page opened: finds the mission folder of the current language and lists its missions.
// FUNCTION: SH3 0x00487920
void CPageNetGameSettings::ResetAlpha()
{
    int lang = GetLanguage(0);
    m_dir[0] = 0;
    CIniFile ini("data/cfg/Localization.cfg", false);
    char key[20];
    itoa(lang, key, 10);   // old CRT name, as above
    ini.GetPrivateProfileString("MultiMissions", key, "Data/MultiMissions/English/", m_dir, 0x104);
    if (m_list) {
        ScanDir(m_list);
        m_list->SetSelection(g_pGame->m_net.m_text.m_missionIdx);
        UpdateMission();
    }
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// Folded (ICF) with CPageFore::Action (0x476980): the vftable slot 9 points there.
void CPageNetGameSettings::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}
