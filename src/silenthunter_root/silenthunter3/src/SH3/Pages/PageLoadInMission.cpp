#include "StdAfx.h"  // PageLoadInMission.cpp -- the "Page LoadInMission" menu page (0x471220-0x471ad0): the saved
// single missions (*.sav under <user>/data/Cfg/SingleMissions).  The page has the layout of
// CPageReplay (its Refresh is folded with CPageReplay::Refresh).  TU name reconstructed.
// Image: sh3.exe.  Loading restores the crew file (crew_config_<name>.cfg), rebuilds the mission
// from <name>.msf into <data>/mission.mis, asks the game state to load the save (command 0xc9)
// and starts "Page game" with g_gameMode 6 (a loaded single mission; 7 is a loaded career save).
// The list entries (CSaveEntry) keep directory and base name of each save.
#include "PagesE_ext.h"
#include "PageReplay.h"
#include "../../ModApi/ModHooks.h"           // the mods' save data (MOD_API_STEP1_WORKPLAN.md WP5): empty unless SH3MOD_ENABLED
#include <io.h>
#include <direct.h>
#include "../../FileManager/FileManager.h"
#include "../MPMaster.h"
#include "../../Stability/Stability.h"
#include "../../Stability/StabFile.h"   // StabCleanSaveLeftovers
STAB_SWITCH(CheckBrokenFiles, 1)        // BROKEN-FILES: a cut crew file refuses the load (the load error)
bool StabCrewFileOk(const char* file, const char* action);    // game/gameinfo.cpp (BROKEN-FILES)
extern char g_LastMission[];                // 0x5fce08  path of the last mission file
extern int g_gameMode;                      // 0x5fd914
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;      // 0x54499c (Game.cpp)

sAutoList** GetListTail(sAutoList** pp);   // 0x4b7950 (Mission/Logging.cpp)

// One saved mission.
struct CSaveEntry : public sAutoList {
    CSaveEntry(const char* dir, const char* name, sAutoList** list);
    virtual ~CSaveEntry() {} virtual unsigned int GetClassID() { return 0xffffffff; } virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }   // vftable 0x523b40 slots 1/2: folded 0x4b7940 / 0x456ee0, as CReplayEntry (PageReplay.h)
    char m_dir[0x400];              // +0x00c
    char m_name[0x100];             // +0x40c
};

class CPageLoadInMission : public MenuPage {
public:
    CPageLoadInMission(MenuItem* parent, const char* name);
    virtual ~CPageLoadInMission() {}
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void ScanSaves(const char* dir);
    void LoadList();
    void ShowLoadError();

    MenuItem* m_backButton;         // +0x108  0x1c00001c
    MenuItem* m_backHighlight;      // +0x10c  0x1c00001d
    MenuItem* m_pageName;           // +0x110  0x1c000008  "LOAD"; looked up only
    MenuButton* m_load;             // +0x114  0x1c000002
    MenuButton* m_delete;           // +0x118  0x1c000001
    MenuListBox* m_listBox;         // +0x11c  0x1c000004
    CReplayList m_entries;          // +0x120
};

// FUNCTION: SH3 0x00471220
CPageLoadInMission::CPageLoadInMission(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1c000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x1f000000;
}

// FUNCTION: SH3 0x00471280
void CPageLoadInMission::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1c00001c, NULL, false);
    m_backHighlight = FindByID(0x1c00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_pageName = FindByID(0x1c000008, NULL, false);
    m_load = (MenuButton*)FindByID(0x1c000002, NULL, false);
    m_load->m_hotKey = 13;
    m_load->m_stateFrame2[0] += 2;
    m_load->m_stateFrame2[1] += 2;
    m_load->m_stateFrame2[2] += 2;
    m_load->m_stateFrame2[3] += 2;
    m_delete = (MenuButton*)FindByID(0x1c000001, NULL, false);
    m_delete->m_stateFrame2[0] += 2;
    m_delete->m_stateFrame2[1] += 2;
    m_delete->m_stateFrame2[2] += 2;
    m_delete->m_stateFrame2[3] += 2;
    m_delete->m_hotKey = 13;
    m_listBox = (MenuListBox*)FindByID(0x1c000004, NULL, false);
    m_listBox->m_state = 0;
    LinkMenuItemsH(3, true, m_load, m_delete, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004713d0
CSaveEntry::CSaveEntry(const char* dir, const char* name, sAutoList** list)
    : sAutoList(list)
{
    strcpy(m_dir, dir);
    strcpy(m_name, name);
}

// FUNCTION: SH3 0x00471420
CReplayEntry* CReplayList::Get(int i)
{
    if (i < m_count && m_count) {
        int j = 0;
        sAutoList* p = m_head;
        while (j < i && p) {
            p = p->next;
            j++;
        }
        return j == i ? (CReplayEntry*)p : NULL;
    }
    return NULL;
}
void CReplayList::Remove(int i) { if (i >= m_count || !m_count) return; CReplayEntry* n = m_head; int k = 0; while (k < i && n) { n = (CReplayEntry*)n->next; k++; } if (k != i) return; delete n; m_count--; }   // the list's Remove (PageLoadCareer / this page; sh3.exe: folded into 0x456fb0, PageUboat's instance)
// FUNCTION: SH3 0x00471460 CSaveEntry::`scalar deleting destructor'

// FUNCTION: SH3 0x00471490 CPageLoadInMission::`scalar deleting destructor'

// FUNCTION: SH3 0x004714d0
void CPageLoadInMission::ScanSaves(const char* dir)
{
    _finddata_t fd;
    char name[0x100];
    STAB_DO(StabCleanSaveLeftovers())     // the leftovers of an interrupted save are not listed as saves (StabFile.h)
    intptr_t h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if (strcmp(fd.name, ".") && strcmp(fd.name, "..") && !(fd.attrib & _A_SUBDIR)
            && STAB_SEL(strlen(fd.name) > 4 && strlen(fd.name) < sizeof(name) && !strcmp(fd.name + strlen(fd.name) - 4, ".sav") ? fd.name : (char*)0, strstr(fd.name, ".sav"))) {   // SH3B-49: only names ending in ".sav" ("x.sav.bak" was listed), and only names that fit name[0x100]
            strcpy(name, fd.name);
            name[strlen(name) - 4] = 0;
            m_listBox->AddItem(name);
            CSaveEntry* e = new CSaveEntry(dir, name, NULL);
            e->Link(GetListTail((sAutoList**)&m_entries.m_head));
            m_entries.m_count++;
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// FUNCTION: SH3 0x00471640
void CPageLoadInMission::LoadList()
{
    char cwd[MAX_PATH];
    char path[0x400];
    getcwd(cwd, MAX_PATH);
    sprintf(path, "%s/data/Cfg/SingleMissions", GetUserPath());
    if (_chdir(path) != -1) {
        ScanSaves(path);
        _chdir(cwd);
    }
}

// FUNCTION: SH3 0x004716b0
void CPageLoadInMission::ResetAlpha()
{
    ((CPageFore*)FindGameObject(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    MenuPage::ResetAlpha();
    LoadList();
    if (m_listBox->m_numItems)
        m_listBox->m_state = 1;
    Show(true, 0, true);
}

// Identical to CPageLoadCareer::ShowLoadError (ICF kept 0x46a3d0).
// FUNCTION: SH3 0x0046a3d0
void CPageLoadInMission::ShowLoadError()
{
    g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xbd2));
}

// The arguments of the game state's command 0xc9 (load a saved game): directory and name (Multiplayer/SavePaths.h).
#include "../../Multiplayer/SavePaths.h"

// Load / delete a saved mission, back to the single mission menu.
// FUNCTION: SH3 0x00471730
intptr_t CPageLoadInMission::Message(int msg, uintptr_t id, uintptr_t p)
{
    char crew[0x400];
    char crew2[0x400];
    char path[0x800];
    TraceMenuMessage("LoadInMission", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:
        switch (id) {
        case 0x1c000001:
            if (m_listBox->m_numItems) {
                if (g_pExitPrompt_r3->Ask(NULL, MenuStr(0x7a7), 1) == 1)
                    return MenuGroup::Message(0xaaaa0004, 0x1c000001, p);
                CSaveEntry* e = (CSaveEntry*)m_entries.Get(m_listBox->m_sel);
                sprintf(crew2, "%s\\crew_config_%s.cfg", e->m_dir, e->m_name);
                remove(crew2);
                g_pGame->m_sim->m_gameInfo->DeleteFiles(e->m_dir, e->m_name);
                m_listBox->RemoveItem(m_listBox->m_sel);
                m_entries.Remove(m_listBox->m_sel);
                int sel = m_listBox->m_sel;
                if (sel >= m_listBox->m_numItems)
                    sel--;
                if (sel < 0)
                    sel = 0;
                m_listBox->SetSelection(sel);
            }
            break;
        case 0x1c000002:
            if (m_listBox->m_numItems) {
                CSaveEntry* e = (CSaveEntry*)m_entries.Get(m_listBox->m_sel);
                sprintf(crew, "%s\\crew_config_%s.cfg", e->m_dir, e->m_name);
                if (STAB_FIX(CheckBrokenFiles) && !StabCrewFileOk(crew, "the load is refused (the game's load error)")) {
                    ShowLoadError();    // BROKEN-FILES: before anything is loaded
                    break;
                }
                g_pGame->m_sim->m_gameInfo->LoadCrewFile(0, crew);
                IMaster* mp = GetMultiplayerMaster(); STAB_DO(if (!mp) { ShowLoadError(); break; })   // SH3A-15: no Multiplayer.Master (act not loaded): the load error, as a failed command 0xc9
                SSavePaths args;
                args.m_pPath = e->m_dir;
                args.m_pFile = e->m_name;
                mp->SetMode(3);
                IPage* st = mp->GetCurrentPage();
                sprintf(path, "%s/%s.msf", args.m_pPath, args.m_pFile);
                IReplayConverter* w = st->GetConverter();
                sprintf(g_LastMission, "%s/mission.mis", GetDataPath());
                if (w->ConvertFile(path, g_LastMission)) {
                    ShowLoadError();
                    break;
                }
                if (!st->Command(0xc9, (intptr_t)&args)) {
                    ShowLoadError();
                    break;
                }
                SH3MOD_SAVE_LOADING(args.m_pPath, args.m_pFile)    // the mods' save data (ModHooks.h)
                g_gameMode = 6;
                Open(0x6b000000, 0);
            }
            break;
        case 0x1c00001c:
            Open(0x1f000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x1c00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x1c000005 == 0) {
            m_backHighlight->m_state = 0;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Refresh is CPageReplay::Refresh's code (0x470d90, identical COMDAT folded by the linker).
void CPageLoadInMission::Refresh()
{
    MenuPage::Refresh();
    m_listBox->Clear();
    m_entries.Clear();
    Show(false, 0.1f, true);
    m_load->m_fadeSpeed = 0;
    m_load->Show(false, 0, true);
}
ENG_X64(MenuItem* CPageLoadInMission_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageLoadInMission(parent, name); })   // D11: the x64 factory (MenuPages.h)
