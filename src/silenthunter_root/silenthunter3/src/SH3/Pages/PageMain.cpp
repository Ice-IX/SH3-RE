#include "StdAfx.h"  // PageMain.cpp -- "Page main" (id 0x63000000).
// TU name reconstructed; code 0x44b1b0-0x44bf2f, .rdata 0x521090-0x52122b.
#include "PageMain.h"
#include "../MPMaster.h"
#include "CareerUtils.h"
#include "PageMessage.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP4)
#include "../../CommunityPatches/CPHsieCrew.h"
#else                                       // the byte-identical build: nothing (no include: it takes a $L number)
#define CP_MAIN_VERSION(buf)
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#line 7
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
// FUNCTION: SH3 0x0044b1b0
CPageMain::CPageMain(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x63000000)
{
    m_closeOnFadeOut = true;
    if (g_5449b4)
        return;
    CreateMenuButtonColumn(this, 10, m_buttons, 0x63000001, 1, 70.0f, 526.0f, 400.0f, 0, 0, 0);
    m_buttons[0]->m_format = 4;
    m_buttons[1]->m_format = 4;
    m_buttons[2]->m_format = 4;
    m_buttons[3]->m_format = 4;
    m_buttons[4]->m_format = 4;
    m_buttons[5]->m_format = 4;
    m_buttons[6]->m_format = 4;
    m_buttons[7]->m_format = 4;
    m_buttons[8]->m_format = 4;
    m_buttons[9]->m_format = 4;
    LinkMenuItemsV(4, true, m_buttons[0], m_buttons[2], m_buttons[3], m_buttons[6]);
    ((MenuControl*)m_buttons[4])->m_focusable = 0;
    ((MenuControl*)m_buttons[5])->m_focusable = 0;
    m_name = CreateMenuText(this, 0x63000012, "");
    m_name->MoveTo(0, 760.0f, 456.0f, 30.0f, 0);
    m_loading = CreateMenuTextC(this, 0x63000014, "(loading last single or multi mission selected!)");
    m_loading->MoveTo(314.0f, 517.0f, 196.0f, 32.0f, 0);
    ColorToQuat(0xb9bbbbff, *(Quat*)m_loading->m_tint, true);
    m_rank = CreateMenuTextID(this, 0x63000013, 0xd2);
    m_rank->MoveTo(840.0f, 755.0f, 181.0f, 32.0f, 0);
    ColorToQuat(0xe26522ff, *(Quat*)m_rank->m_tint, true);
}

// FUNCTION: SH3 0x0044b3a0
void CPageMain::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    for (int i = 0; i < 10; i++) {
        if (m_buttons[i]) {
            m_buttons[i]->m_fadeSpeed = 0;
            m_buttons[i]->Show(false, 0, true);
        }
    }
    m_loading->Show(false, 0, true);
}

// FUNCTION: SH3 0x0044b400 CPageMain::`scalar deleting destructor'

// The version of sh3.exe from its version resource.
// FUNCTION: SH3 0x0044b440
static bool GetExeVersion(VS_FIXEDFILEINFO* info)
{
    char path[MAX_PATH] = "";
    int n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (n >= MAX_PATH)
        return false;
    DWORD handle;
    DWORD size = GetFileVersionInfoSizeA(path, &handle);
    if (!size)
        return false;
    char* data = new char[size];
    VS_FIXEDFILEINFO* fixed;
    UINT len;
    if (!GetFileVersionInfoA(path, handle, size, data))
        return false;
    if (!VerQueryValueA(data, "\\", (void**)&fixed, &len))
        return false;
    *info = *fixed;
    delete[] data;
    return true;
}

// FUNCTION: SH3 0x0044b500
void CPageMain::SaveScrollOrigin()
{
    m_back = FindByID(0x6300001c, 0, 0);
    m_highlight = FindByID(0x6300001d, 0, 0);
    m_highlight->m_state = 0;
    m_back->m_state = 0;
    for (int i = 0; i < 10; i++) {
        m_buttons[i] = FindByID(0x63000001 + i, 0, 1);
        if (m_buttons[i])
            ((MenuButton*)m_buttons[i])->m_124 = 13;
    }
    LinkMenuItemsV(7, true, m_buttons[1], m_buttons[2], m_buttons[3], m_buttons[4], m_buttons[5],
                   m_buttons[6], m_buttons[8], m_buttons[9]);
    m_buttons[0]->m_state = 0;
    m_name = FindByID(0x63000012, 0, 0);
    m_loading = FindByID(0x63000014, 0, 0);
    m_loading->m_state = 0;
    m_rank = FindByID(0x63000013, 0, 0);
    m_version[0] = 0;
    MenuItem* version = FindByID(0x63000070, 0, 1);
    if (version) {
        VS_FIXEDFILEINFO fi;
        if (GetExeVersion(&fi)) {
            char* format = g_MenuStrings.GetString(0xd5);
            STAB_DO(StabFmtCut(m_version, sizeof(m_version), format, "dd", 0, (int)HIWORD(fi.dwFileVersionMS), (int)LOWORD(fi.dwFileVersionMS))) STAB_ORIG(sprintf(m_version, format, HIWORD(fi.dwFileVersionMS), LOWORD(fi.dwFileVersionMS))) CP_MAIN_VERSION(m_version)   // UI-12
        }
        version->SetText(m_version);
    }
    MenuGroup::SaveScrollOrigin();
}






extern int g_gameMode;                  // 0x5fd914
extern int g_CampaignMode;              // 0x5f603c (game/gameinfo.cpp)
extern int g_subVersion;                // 0x5f6040
extern char g_LastMission[];            // 0x5fce08

// The career/menu page reached through 0x66000000 (+0x282c: an item made visible here).
struct CPage66View { char _pad_0[0x282c]; MenuItem* m_282c; };

// The main menu buttons (BUTTON_RELEASED):
//   0x63000001 quick start of the last mission (g_LastMission; the boat type of its player
//              unit sets g_CampaignMode / g_subVersion: Type II = 0, VII = 1, IX = 2, XXI = 3,
//              the version within the type second), straight into the game page;
//   0x63000002 naval academy (0x0b000000);   0x63000003 career (g_gameMode 1, player name page);
//   0x63000004 single mission (0x1f000000);  0x63000005 multiplayer (host, 0x50000000);
//   0x63000006 museum (g_gameMode 3, 0x0c000000);  0x63000007 settings (0x6c000000);
//   0x63000008 replays (0x1b000000);  0x63000009 quit (asks first);  0x6300000a credits.
// FUNCTION: SH3 0x0044b680
int CPageMain::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Main", msg, id, p);
    IMultiplayerSession* mp = GetMultiplayerMaster();
    if (msg == 0xaaaa0004) {
        switch (id) {
        case 0x63000003:
            STAB_DO(if (mp) mp->SetHost(0)) STAB_ORIG(mp->SetHost(0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            g_gameMode = 1;
            Open(0x65000000, 0);
            break;
        case 0x63000002:
            STAB_DO(if (mp) mp->SetHost(0)) STAB_ORIG(mp->SetHost(0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            Open(0xb000000, 0);
            break;
        case 0x63000005:
            STAB_DO(if (mp) mp->SetHost(1)) STAB_ORIG(mp->SetHost(1))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            g_gameMode = 0;
            Open(0x50000000, 0);
            break;
        case 0x63000006:
            STAB_DO(if (mp) mp->SetHost(0)) STAB_ORIG(mp->SetHost(0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            g_gameMode = 3;
            Open(0xc000000, 0);
            break;
        case 0x6300000a:
            g_gameMode = 0;
            Open(0x1e000000, 0);
            break;
        case 0x63000009:
            if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(0x7a8), 1) == 1)
                return MenuGroup::Message(0xaaaa0004, id, p);
            PostMessageA(g_pGame->m_hWnd, WM_CLOSE, 0, 0);
            break;
        case 0x63000001: {
            // quick mission: the last mission file, with the campaign boat taken from its player unit
            g_gameMode = 0;
            char buf[512];
            sprintf(buf, "%s", g_LastMission);
            {
                CMission mission;
                mission.Deserialize(buf);
                int year = mission.m_nStartYear;
                int types[11][2] = {
                    { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 },
                    { 2, 0 }, { 2, 1 }, { 2, 2 }, { 2, 3 }, { 3, 0 }
                };
                char names[11][20] = {
                    "SSTypeIIA", "SSTypeIID", "SSTypeVIIB", "SSTypeVIIC", "SSTypeVIIC41", "SSTypeVIIC42",
                    "SSTypeIXB", "SSTypeIXC", "SSTypeIXC40", "SSTypeIXD2", "SSTypeXXI"
                };
                CUnit* unit = mission.FindPlayerUnit();
                if (unit) {
                    for (int i = 0; i < 11; i++) {
                        if (!strcmp(unit->m_pszClass, names[i])) {
                            g_CampaignMode = types[i][0];
                            g_subVersion = types[i][1];
                        }
                    }
                }
                g_startYear = year;
            }
            SetCampaignDate(0);
            STAB_DO(if (GetMultiplayerMaster()) GetMultiplayerMaster()->SetHost(0)) STAB_ORIG(GetMultiplayerMaster()->SetHost(0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            g_pGame->m_sim->m_gameInfo->SetCrewConfig(GetYearPeriod());
            PrepareCareerStart();
            if (CheckCareerStart()) {
                FILE* f = fopen(g_LastMission, "rt");
                if (!f) {
                    sprintf(buf, "Mission File %s not found", g_LastMission);
                    MessageBoxA(NULL, buf, "", MB_ICONHAND);
                } else {
                    fclose(f);
                    Open(0x6b000000, 0);
                }
            }
            break;
        }
        case 0x63000007:
            Open(0x6c000000, 0);
            break;
        case 0x63000008:
            Open(0x1b000000, 0);
            break;
        case 0x63000004:
            STAB_DO(if (mp) mp->SetHost(0)) STAB_ORIG(mp->SetHost(0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            g_gameMode = 0;
            Open(0x1f000000, 0);
            ((CPage66View*)g_pGame->m_children->sRuntimeInstance::FindByID(0x66000000, 0, 0))->m_282c->m_state = 1;
            break;
        }
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x0044bdc0 (title-bar width: one expression, the font read for each call)
// Slides the title bar of the background page (0x62000000) in, and shows the player's rank
// and name (a default name when none is set).
void CPageMain::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x63000000;
    MenuPage* game = (MenuPage*)g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0);
    MenuItem** title = (MenuItem**)((char*)game + 0x108);
    (*title)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    (*title)->m_state = 1;
    g_gameMode = 0;
    m_highlight->m_state = 0;
    MenuItem* t = *title;
    *(int*)((char*)game + 0x10c) = 0;
    float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text, 1.0f)
                      - ((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + 1, 1.0f));
    (*title)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    if (!g_PlayerName[0])
        { STAB_DO(StabCopy(g_PlayerName, MenuStr(0x60) ? MenuStr(0x60) : "", 0x31)) STAB_ORIG(strcpy(g_PlayerName, MenuStr(0x60))) }   // SH3B-52: string 0x60 missing (NULL); g_PlayerName is 0x31 bytes
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_nameText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_name->MenuText::SetText(m_nameText);
    Show(true, 0, true);
}
