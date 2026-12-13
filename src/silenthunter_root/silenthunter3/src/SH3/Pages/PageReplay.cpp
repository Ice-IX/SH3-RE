#include "StdAfx.h"  // PageReplay.cpp -- the "Page Replay" menu page (0x4708c0-0x471220).
// TU name reconstructed.
#include "PagesE_ext.h"
#include "PageReplay.h"
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig::m_net
#include <io.h>
#include "../../FileManager/FileManager.h"
#include "../../SimData/SimData.h"
#include "../../Menu/SaveDate.h"
#include "../MPMaster.h"
#include "../../Stability/Stability.h"
extern char g_LastMission[];                // 0x5fce08  path of the last mission file
extern int g_startYear, g_startMonth, g_startDay, g_startHour, g_startMinute;   // 0x5f5fb4..0x5f5fc4
extern int g_gameMode;                      // 0x5fd914
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;      // 0x54499c (Game.cpp)

sAutoList** GetListTail(sAutoList** pp);   // 0x4b7950 (Mission/Logging.cpp)

// FUNCTION: SH3 0x004708c0
// (CReplayList::~CReplayList, inline in PageReplay.h)

// FUNCTION: SH3 0x004708e0
CPageReplay::CPageReplay(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1b000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x63000000;
}

// FUNCTION: SH3 0x00470940
void CPageReplay::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1b00001c, NULL, false);
    m_backHighlight = FindByID(0x1b00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_110 = FindByID(0x1b000008, NULL, false);
    m_play = (MenuButton*)FindByID(0x1b000002, NULL, false);
    m_play->m_124 = 13;
    m_listBox = (MenuListBox*)FindByID(0x1b000004, NULL, false);
    m_listBox->m_state = 0;
    m_delete = (MenuButton*)FindByID(0x1b000001, NULL, false);
    m_delete->m_124 = 13;
    LinkMenuItemsH(3, true, m_play, m_delete, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00470a20
CReplayEntry::CReplayEntry(const char* dir, const char* name, int type, sAutoList** list)
    : sAutoList(list)
{
    strcpy(m_dir, dir);
    strcpy(m_name, name);
    m_type = type;
}

// FUNCTION: SH3 0x00470a70 CReplayEntry::`scalar deleting destructor'

// FUNCTION: SH3 0x00470aa0 CPageReplay::`scalar deleting destructor'

// Adds the *.rep files of dir (and of its subdirectories, depth levels deep; -1: all).
// (The one search pattern "*.rep" is used for both, so only subdirectories whose names match
// it are entered, as in sh3.exe.)
// FUNCTION: SH3 0x00470ae0
void CPageReplay::ScanDir(const char* dir, int depth, int type)
{
    _finddata_t fd;
    char name[MAX_PATH];
    char sub[MAX_PATH];
    char pattern[MAX_PATH];
    sprintf(pattern, "%s/*.rep", dir);
    long h = _findfirst(pattern, &fd);
    if (h == -1)
        return;
    do {
        if (fd.name[0] == '.')
            continue;
        if (fd.attrib & _A_SUBDIR) {
            if (depth == -1) {
                sprintf(sub, "%s/%s", dir, fd.name);
                ScanDir(sub, -1, type);
            } else if (depth) {
                sprintf(sub, "%s/%s", dir, fd.name);
                ScanDir(sub, depth - 1, type);
            }
        } else {
            char* dot = strrchr(fd.name, '.');
            if (!dot)
                name[0] = 0;
            else {
                strncpy(name, fd.name, dot - fd.name);
                name[dot - fd.name] = 0;
            }
            m_listBox->AddItem(name);
            CReplayEntry* e = new CReplayEntry(dir, name, type, NULL);
            e->Link(GetListTail((sAutoList**)&m_entries.m_head));
            m_entries.m_count++;
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// FUNCTION: SH3 0x00470cb0
void CPageReplay::LoadList()
{
    char path[MAX_PATH];
    STAB_DO(m_entries.Clear()) m_listBox->Clear();   // SH3B-02: the rescan appended to the old entries (after a delete, rows named other replays)
    sprintf(path, "%s/Replays", GetDataPath());
    ScanDir(path, 0, 0);
    ScanDir(GetPlayerPath(), 1, 1);
    if (m_listBox->m_numItems)
        m_listBox->m_state = 1;
}

// FUNCTION: SH3 0x00470d30
void CPageReplay::ResetAlpha()
{
    (*(MenuItem**)((char*)FindGameObject(0x62000000) + 0x108))->m_state = 0;
    m_backHighlight->m_state = 0;
    MenuPage::ResetAlpha();
    LoadList();
    Show(true, 0, true);
}

// FUNCTION: SH3 0x00470d90
void CPageReplay::Refresh()
{
    MenuPage::Refresh(); (void)&MenuStr;   // FITTED (no code): defers Refresh behind ??_G as in sh3.exe (TU_MAP "PCH users, 2026-11-10")
    m_listBox->Clear();
    m_entries.Clear();
    Show(false, 0.1f, true);
    m_play->m_fadeSpeed = 0;
    m_play->Show(false, 0, true);
}

// The arguments of the game state's "load" command 0x65: the save directory, the save name and
// the mission state's load buffer (CMissionState +0x2c18).
struct SLoadArgsR {
    char* dir;
    char* name;
    void* state;
};

// Play / delete a replay, back to the previous page.
// Playing: the multiplayer master is put in mode 2 (replay) and the game state is told to load
// the replay (command 0x65 with the directory, the name and the mission state buffer).  A
// replay of the player directory (type 1) takes its start date from <name>.dte and runs as
// game mode 5; one of <data>/Replays (type 0) first has its <name>.msf written out as
// <data>/mission.mis (the start date is then read from that mission) and runs as game mode 4.
// Then the game page is opened.
STAB_SWITCH(CareerReplayPlayback, 0)    // SH3B-03
// FUNCTION: SH3 0x00470e10
int CPageReplay::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Replay", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:
        switch (id) {
        case 0x1b000001:
            if (m_listBox->m_numItems) {
                if (g_pExitPrompt_r3->Ask(NULL, MenuStr(0x7b4), 1) == 1)
                    return MenuGroup::Message(0xaaaa0004, 0x1b000001, p);
                CReplayEntry* e = m_entries.Get(m_listBox->m_sel);
                DeleteSaveFiles(e->m_dir, e->m_name);
                LoadList();
            }
            break;
        case 0x1b000002:
            if (m_listBox->m_numItems) {
                CReplayEntry* e = m_entries.Get(m_listBox->m_sel);
                IMultiplayerSession* mp = GetMultiplayerMaster(); STAB_DO(if (!mp) break)   // SH3A-15: no Multiplayer.Master (act not loaded): no replay, as a failed play
                SLoadArgsR args;
                args.dir = e->m_dir;
                args.name = e->m_name;
                args.state = (char*)&g_pGame->m_sim->m_units->m_net;
                // SH3B-04: a failed Play left the master in replay host mode 2 and g_gameMode at 4 / 5; the previous
                // values are put back on the three failure paths.  A Play that starts: unchanged.
                int stabHost = StabOn() ? mp->GetMode() : 0, stabGameMode = g_gameMode;
                mp->SetHost(2);
                INetState* st = mp->GetState();
                char path[0x800];
                // SH3B-03 (B, CareerReplayPlayback): a replay of <data>/Replays without <name>.msf but with a
                // <name>.dte next to it was saved during a career (PageSaveInGame): play it as a career replay
                // (type 1: the start date from the .dte, game mode 5).
                int type = e->m_type;
                if (type == 0 && STAB_FIX(CareerReplayPlayback)) {
                    sprintf(path, "%s/%s.msf", args.dir, args.name);
                    if (!StabFileExists(path)) {
                        sprintf(path, "%s/%s.dte", args.dir, args.name);
                        if (StabFileExists(path))
                            type = 1;
                    }
                }
                if (type == 1) {
                    SSaveDate date;
                    sprintf(path, "%s/%s.dte", args.dir, args.name);
                    if (!date.Load(path)) {
                        STAB_DO(mp->SetHost(stabHost))   // SH3B-04
                        break;
                    }
                    g_startYear = date.m_year;
                    g_startMonth = date.m_month;
                    g_startDay = date.m_day;
                    g_startHour = date.m_hour;
                    g_startMinute = date.m_minute;
                    g_gameMode = 5;
                } else {
                    sprintf(path, "%s/%s.msf", args.dir, args.name);
                    IMissionWriter* w = st->GetWriter();
                    sprintf(g_LastMission, "%s/mission.mis", GetDataPath());
                    if (w->Write(path, g_LastMission)) {
                        STAB_DO(mp->SetHost(stabHost))   // SH3B-04
                        break;
                    }
                    g_gameMode = 4;
                }
                if (StabOn() && !st->Command(0x65, &args)) {   // SH3B-04: the load command failed
                    mp->SetHost(stabHost);
                    g_gameMode = stabGameMode;
                } else if (StabOn() || st->Command(0x65, &args)) {
                    if (type != 1) {   // SH3B-03: type (e->m_type unless a career replay)
                        CMission mission;
                        mission.Deserialize(g_LastMission);
                        g_startYear = mission.m_nStartYear;
                        g_startMonth = mission.m_nStartMonth;
                        g_startDay = mission.m_nStartDay;
                        g_startHour = mission.m_nStartHour;
                        g_startMinute = mission.m_nStartMinute;
                    }
                    Open(0x6b000000, 0);
                }
            }
            break;
        case 0x1b00001c:
            Open(0x63000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x1b00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x1b000005 == 0) {
            m_backHighlight->m_state = 0;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}
