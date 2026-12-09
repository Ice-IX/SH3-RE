#include "StdAfx.h"  // PageSaveInGame.cpp -- the "Page SaveInGame" menu page (0x46f190-0x4708bf): saving the
// running game under a name (save directory of the career or SingleMissions, Replays).  TU and class names reconstructed.
#include "../../Stability/Stability.h"
#include "../../Stability/StabFile.h"      // A3-FIX-01: the save set (StabSaveSetUsesTmp, StabDiscardSaveSet)
#include "PagesK_ext.h"
#include "PageSaveInGame.h"
#include "CareerUtils.h"
#include "../MPMaster.h"
#include <io.h>
#include <direct.h>
class CMisUnitsConfig { public: bool AreObjectivesComplete(); char _pad[0x30]; bool m_b30; };   // CGameSim::m_units (Mission/MisUnitsConfig.h view; AreObjectivesComplete 0x4b5d20 in MisEvTrigObj.cpp; +0x30 objectives complete)
// Characters allowed in a save name (.rdata 0x523830).
const char g_SaveNameChars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789 _-"
    "\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb"
    "\xc7\xe4\xf6\xfc\xe0\xe1\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf";

// FUNCTION: SH3 0x0046f190
CPageSaveInGame::CPageSaveInGame(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1a000000)
{
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x0046f1d0
void CPageSaveInGame::SaveScrollOrigin()
{
    for (int i = 0; i < 5; i++) {
        m_slots[i] = (MenuButton*)FindByID(0x1a010001 + i, NULL, true);
        if (m_slots[i])
            m_slots[i]->m_124 = 13;
    }
    LinkMenuItemsV(5, true, m_slots[0], m_slots[1], m_slots[2], m_slots[3], m_slots[4]);
    m_12c = FindByID(0x1a020000, NULL, false);
    m_edit = (MenuEditBox*)FindByID(0x1a020008, NULL, false);
    m_edit->SetText("");
    m_edit->m_100 = (int)g_SaveNameChars;
    MenuItem::SetFocus(m_edit, true);
    m_edit->m_110 = false;
    m_edit->m_maxLen = 10;
    m_list = (MenuListBox*)FindByID(0x1a02000a, NULL, false);
    m_128 = FindByID(0x1a02000c, NULL, false);
    m_120 = (MenuButton*)FindByID(0x1a020009, NULL, false);
    m_120->m_124 = 13;
    m_934 = -1;
    m_name[0] = 0;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0046f320
int CPageSaveInGame::ScanDir(const char* dir, const char* ext)
{
    int n = 0;
    char pattern[MAX_PATH];
    char base[0x100];
    _finddata_t fd;
    strcpy(pattern, dir);
    strcat(pattern, "\\*.");
    strcat(pattern, ext);
    long h = _findfirst(pattern, &fd);
    if (h == -1)
        return 0;
    do {
        if (!(fd.attrib & _A_SUBDIR) && fd.name[0] != '.') {
            char* dot = strrchr(fd.name, '.'); STAB_DO(if (n >= 50) break; if (dot && dot - fd.name >= 0x100) continue)   // SH3B-01: m_names[50][0x100] is the object's last member (the 51st save was written past it); a 256+ character base name overran base
            if (!dot)
                base[0] = 0;
            else {
                strncpy(base, fd.name, dot - fd.name);
                base[dot - fd.name] = 0;
            }
            strcpy(m_names[n], base);
            m_list->AddItem(m_names[n]);
            n++;
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    return n;
}

// FUNCTION: SH3 0x0046f4c0
void CPageSaveInGame::FillList(const char* ext)
{
    m_list->Clear();
    if ((g_gameMode == 1 || g_gameMode == 7) && !strcmp(ext, "sav")) {
        int cur = CareerK()->m_curPatrol;
        int career = CareerK()->GetCurrentCareer();
        CareerK()->GetSavedFilesPerPatrol(cur);
        for (int i = 0; i < CareerK()->m_patrols[career][cur].m_nSaves; i++)
            m_list->AddItem(CareerK()->m_patrols[career][cur].m_saves[i]);
        if (m_934 == 2 || m_934 == 1 || m_934 == 3)
            m_120->SetTextID(0x5ab);
        else if (m_934 == 0)
            m_120->SetTextID(0x5aa);
    } else {
        char dir[MAX_PATH];
        if (!strcmp(ext, "sav"))
            sprintf(dir, "%s\\SingleMissions", GetDataPath());
        else
            sprintf(dir, "%s\\Replays", GetDataPath());
        ScanDir(dir, ext);
        if (m_934 == 2 || m_934 == 1 || m_934 == 3)
            m_120->SetTextID(0x5ab);
        else if (m_934 == 0)
            m_120->SetTextID(0x5aa);
    }
    m_list->SetSelection(m_list->m_numItems - 1);
}

// FUNCTION: SH3 0x0046f6c0
void CPageSaveInGame::SetupDirs()
{
    WCHAR curBuf[MAX_PATH / 2] = {0};
    char* cur = (char*)curBuf;
    GetCurrentDirectoryA(MAX_PATH, cur);
    if (g_gameMode != 1 && g_gameMode != 7) {
        sprintf(m_saveDir, "%s/SingleMissions", GetDataPath());
        if (_chdir(m_saveDir) == -1) {
            _mkdir(m_saveDir);
            _chdir(m_saveDir);
        }
    } else {
        sprintf(m_saveDir, "%s/%d", GetPlayerPath(), ((CCareer*)g_pGame->m_sim->m_gameInfo)->m_curPatrol);
        if (_chdir(m_saveDir) == -1) {
            _mkdir(m_saveDir);
            _chdir(m_saveDir);
        }
    }
    _chdir(cur);
    sprintf(m_replayDir, "%s/Replays", GetDataPath());
    if (_chdir(m_replayDir) == -1) {
        _mkdir(m_replayDir);
        _chdir(m_replayDir);
    }
    _chdir(cur);
}

// FUNCTION: SH3 0x0046f7d0
void CPageSaveInGame::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    m_state = 0;
    Back();
    m_edit->SetText("");
    if (SH3Commands::IsContextActive("ModalMsg"))
        SH3Commands::PopContext();
    StopTime(false, false);
}

// FUNCTION: SH3 0x0046f830
// (byte-identical; sh3match reports a reloc error only because it binds the referenced inline
// MenuPage::Action copy to one of the STUB addresses)
void CPageSaveInGame::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1) {
        if (SH3Commands::IsContextActive("Pause"))
            SH3Commands::PopContext();
        g_MenuInput.ShowSystemCursor(false);
    }
}

// Scalar deleting destructor (the destructor is an empty inline one; deferred under /Yu: it waits for the PCH operator delete):
// FUNCTION: SH3 0x0046f880 CPageSaveInGame::`scalar deleting destructor'

// FUNCTION: SH3 0x0046f8c0
void CPageSaveInGame::QuitGame()
{
    m_12c->m_state = 0;
    ShowGamePage(0x3d000000, false, 0.0f);
    if (g_gameMode == 1 || g_gameMode == 7) {
        g_pGame->m_sim->m_gameInfo->m_1fea58 = 0x4d;
    } else {
        ShowCursor(FALSE);
        bool over = g_pGame->m_sim->m_gameInfo->m_1da484;
        if (!over && ((bool (*)())IsCampaignOver)())
            over = true;
        g_pGame->m_sim->m_units->m_b30 = g_pGame->m_sim->m_units->AreObjectivesComplete();
        bool patrolOver = g_pGame->m_sim->m_gameInfo->Get1fea8c();
        char text[256];
        if (over) {
            if (patrolOver) {
                char* s = g_MenuStrings.GetString(0x236);
                sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
            } else if (!g_pGame->m_sim->m_units->m_b30) {
                char* s = g_MenuStrings.GetString(0x221);
                sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
            } else {
                sprintf(text, "%s", g_MenuStrings.GetString(0x66));
            }
        } else {
            char* s = g_MenuStrings.GetString(0x237);
            sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
        }
        CGame::ResetObjects();
        if (g_pExitPrompt_r3->Ask(0, text, 1) == 1)
            return;
        StopTime(false, false);
        if (over && g_pGame->m_sim->m_units->m_b30 && !patrolOver) {
            g_pGame->m_sim->m_gameInfo->m_1fea58 = 0x4d;
            g_pGame->m_sim->m_gameInfo->m_1feaca = false;
        } else {
            g_pGame->m_sim->m_gameInfo->m_1fea58 = 0x55;
        }
        ((char*)g_pGame->m_pageGame)[0x10c] = 0;
    }
    Refresh();
    if (SH3Commands::IsContextActive("ModalMsg"))
        SH3Commands::PopContext();
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        SendCommand(0x1c, 0, 0, 0);
    else
        SendCommand(0x1b, 0, 0, 0);
}

// FUNCTION: SH3 0x0046fb70
void CPageSaveInGame::FindSave(int* idx)
{
    int i;
    for (i = 0; i < m_list->m_numItems; i++) {
        if (!strcmpi(((CListBoxH*)m_list)->ItemAt(i), m_name)) {   // FITTED PCH inline (ItemAt, MenuStr below): defers FindSave..ShowDeleteResult past ??_G as in sh3.exe; same code
            m_list->m_sel = i;
            *idx = i;
            break;
        }
    }
    *idx = i;
}

// FUNCTION: SH3 0x0046fc00
void CPageSaveInGame::LoadCrew(const char* file)
{
    int idx;
    FindSave(&idx);
    if (idx < m_list->m_numItems) {
        CareerK()->LoadCrewFile(0, file);
        g_pGame->m_barracks->ReloadOfficerFaces();
    }
}

// FUNCTION: SH3 0x0046fc60
int CPageSaveInGame::AddName(int askID)
{
    char buf[MAX_PATH];
    int i;
    for (i = 0; i < m_list->m_numItems; i++) {
        sprintf(buf, "%s", m_list->m_items && m_list->m_items[i] ? m_list->m_items[i] : "");
        if (!strcmpi(buf, m_name)) {
            if (g_pExitPrompt_r3->Ask(0, MenuStr(askID), 1) == 1)
                return 0;
            break;
        }
    }
    if (i == m_list->m_numItems) {
        m_list->AddItem(m_name);
        m_list->m_sel = m_list->m_numItems - 1;
    }
    return 1;
}

// FUNCTION: SH3 0x0046fd60
void CPageSaveInGame::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_MenuInput.RestoreModal();
    Show(true, 0, true);
    StopTime(true, false);
    SetupDirs();
    m_slots[2]->m_focusable = 1;
    if (g_gameMode != 1 && g_gameMode != 7) {
        m_slots[3]->m_state = 0;
    } else {
        m_slots[3]->m_state = 1;
        bool over = g_pGame->m_sim->m_gameInfo->m_1da484;
        if (!over && ((bool (*)())IsCampaignOver)())
            over = true;
        bool patrolOver = g_pGame->m_sim->m_gameInfo->Get1fea8c();
        if (over && !patrolOver)
            m_slots[2]->m_focusable = 1;
        else
            m_slots[2]->m_focusable = 0;
    }
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        m_slots[0]->m_state = 0;
    else
        m_slots[0]->m_state = 1;
    if (!SH3Commands::IsContextActive("ModalMsg")) {
        EnterContext("ModalMsg");
        m_12c->m_state = 0;
    } else {
        m_12c->m_state = 0;
    }
}

// FUNCTION: SH3 0x0046fed0
int CPageSaveInGame::SaveReplay(bool msf)
{
    SSaveArgsK args;
    char path[0x800];
    args.dir = m_replayDir;
    args.name = m_name;
    STAB_RETV(!GetMultiplayerMaster(), 0) INetState* st = GetMultiplayerMaster()->GetState();   // SH3A-15: no Multiplayer.Master (act not loaded): not saved
    if (msf) {
        sprintf(path, "%s/%s.msf", args.dir, args.name);
        if (st->GetWriter()->Write(g_LastMission, path))
            return 0;
    }
    return st->Command(0x130, &args);
}

// A3-FIX-01 (A): the two files of an in-mission save that this page writes before the save command, the crew
// file crew_config_<name>.cfg and (single missions) <name>.msf, belong to the save set of StabFile.h.  With the
// fixes on they are written as <file>.sh3tmp, and the commit in Multiplayer.act's CPageModeC::Load puts them in
// place together with the .sav / .isf / .psc / .rsf, the map file and the message lists, or none of them: a
// refused, failed or rolled-back save leaves the old save whole (the original, and the first form of A2-MP-01,
// replaced these files although the save failed, so the old .sav was loaded with the later crew state).
// A normal save's files are the same bytes as before.  Off (or a path too long for the temporary names,
// StabSaveSetUsesTmp): written in place as the original does.
static bool s_stabSetTmp = false;       // the save being written uses the temporary names

// Before the first file of a save is written.  A3-FIX-02: 0 = an interrupted commit of this name could not be
// finished (a .sh3bak is left): the save must not begin.  Otherwise the leftovers of an earlier save of the name
// are gone.
static int StabSideBegin(const char* dir, const char* name)
{
    s_stabSetTmp = StabSaveSetUsesTmp(dir, name) != 0;
    if (s_stabSetTmp && !StabDiscardSaveSet(dir, name)) {
        s_stabSetTmp = false;
        return 0;
    }
    return 1;
}

// The crew file.  CGameInfo::SaveCrewFile reads the existing file and sets its keys in it (CreateIniData), so
// the temporary starts as a copy of the old file: the result is byte for byte what the write in place gives.
static void StabSideCrew(const char* crew)
{
    char tmp[0x400 + 8];
    if (!s_stabSetTmp) {
        CareerK()->SaveCrewFile(0, crew);
        return;
    }
    sprintf(tmp, "%s" STAB_TMP_SUFFIX, crew);
    StabCopyFile(crew, tmp);
    CareerK()->SaveCrewFile(0, tmp);
}

// After the save command (or when the save stops before it).  Failed: every temporary of the set goes, the old
// files stay.  Saved: nothing is left to do with this build's Multiplayer.act (StabFinishSideFiles).
static void StabSideEnd(const char* dir, const char* name, bool saved)
{
    if (!s_stabSetTmp)
        return;
    s_stabSetTmp = false;
    if (saved)
        StabFinishSideFiles(dir, name);
    else
        StabDiscardSaveSet(dir, name);
}

// FUNCTION: SH3 0x0046ffa0
int CPageSaveInGame::SaveGame(bool msf)
{
    SSaveArgsK args;
    char path[0x800];
    args.dir = m_saveDir;
    args.name = m_name;
    STAB_DO(if (!GetMultiplayerMaster()) { StabSideEnd(args.dir, args.name, false); return 0; }) INetState* st = GetMultiplayerMaster()->GetState();   // SH3A-15: no Multiplayer.Master (act not loaded): not saved
    if (msf) {
        sprintf(path, s_stabSetTmp ? "%s/%s.msf" STAB_TMP_SUFFIX : "%s/%s.msf", args.dir, args.name);   // A3-FIX-01
        if (st->GetWriter()->Write(g_LastMission, path)) {
            StabSideEnd(args.dir, args.name, false);    // A3-FIX-01
            return 0;
        }
    }
    bool saved = st->Command(0x12f, &args);
    StabSideEnd(args.dir, args.name, saved);            // A3-FIX-01
    return saved;
}

// FUNCTION: SH3 0x00470070
void CPageSaveInGame::ShowSaveResult(int ok)
{
    g_pExitPrompt_r3->ShowOK("", !ok ? MenuStr(0xbcf) : MenuStr(0xbce));
}

// FUNCTION: SH3 0x004700b0
void CPageSaveInGame::ShowDeleteResult(int ok)
{
    g_pExitPrompt_r3->ShowOK("", !ok ? MenuStr(0xbd1) : MenuStr(0xbd0));
}

// A3-G1-01 (B, FixSaveExitFlag): "Save and exit" (0x1a010004) sets CCareer::m_1da37c on the click, before any
// name or save; nothing but "Exit patrol" cleared it, so a later death was shown as "Exit To Menu" and did not
// end the patrol or the career (PageFinal.cpp), and a refused overwrite or a failed save still left the game.
// With the fix the other buttons of this page clear the flag, and "Save and exit" only leaves after a save.
STAB_SWITCH(FixSaveExitFlag, 1)         // A3-G1-01
static int s_stabCareerSave = 0;        // result of the last SaveCareerGame: 0 saved, 1 overwrite refused, 2 not saved

// FUNCTION: SH3 0x004700f0
void CPageSaveInGame::SaveCareerGame(const char* crew)
{
    int cur = CareerK()->m_curPatrol;
    int career = CareerK()->GetCurrentCareer();
    int i;
    s_stabCareerSave = 2;   // A3-G1-01: until the save command succeeded
    for (i = 0; i < m_list->m_numItems; i++) {
        char buf[0x20];
        sprintf(buf, "%s", m_list->m_items && m_list->m_items[i] ? m_list->m_items[i] : "");
        if (!strcmpi(buf, m_name)) {
            if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x7a6), 1) == 1) {
                s_stabCareerSave = 1;   // A3-G1-01: overwrite refused
                return;
            }
            break;
        }
    }
    STAB_DO(if (i == m_list->m_numItems && i >= 100) { g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xbcf)); return; })   // GW-SaveCareerGame: a patrol holds 100 saves (m_saves)
    if (!StabSideBegin(m_saveDir, m_name)) {    // A3-FIX-02: an unfinished commit of this name cannot be finished: no save
        g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xbcf));
        return;
    }
    StabSideCrew(crew);                         // A3-FIX-01 (off: CareerK()->SaveCrewFile(0, crew), the original)
    if (i == m_list->m_numItems) {
        m_list->AddItem(m_name);
        strcpy(CareerK()->m_patrols[career][cur].m_saves[i], m_name);
        CareerK()->m_patrols[career][cur].m_nSaves++;
        m_list->m_sel = m_list->m_numItems - 1;
    }
    {
        SSaveArgsK args;
        args.dir = m_saveDir;
        args.name = m_name;
        INetState* st = STAB_SEL(GetMultiplayerMaster() ? GetMultiplayerMaster()->GetState() : 0, GetMultiplayerMaster()->GetState());   // SH3A-15: no Multiplayer.Master (act not loaded): not saved
        bool saved = STAB_SEL(st != 0, true) && st->Command(0x12f, &args) != 0;   // SH3A-15
        StabSideEnd(m_saveDir, m_name, saved);      // A3-FIX-01
        s_stabCareerSave = saved ? 0 : 2;   // A3-G1-01
        g_pExitPrompt_r3->ShowOK("", !saved ? g_MenuStrings.GetString(0xbcf) : g_MenuStrings.GetString(0xbce));
    }
}

STAB_SWITCH(CareerReplayPlayback, 0)    // SH3B-03
// FUNCTION: SH3 0x00470310 (the replay arm of case 3 leaves the switch with its own `break`: sh3.exe keeps that copy of the m_12c tail)
int CPageSaveInGame::Message(int msg, unsigned int id, unsigned int p)
{
    char crew[0x400];
    char buf[0x400];
    CareerK()->GetCurrentCareer();
    switch (msg) {
    case BUTTON_RELEASED:
        switch (id) {
        case 0x1a010001:
            if (STAB_FIX(FixSaveExitFlag)) CareerK()->m_1da37c = false;   // A3-G1-01
            m_edit->m_editing = false;
            m_934 = 1;
            m_edit->SetText("");
            m_edit->SetText("");
            MenuItem::SetFocus(m_edit, true);
            FillList("sav");
            m_12c->m_state = 1;
            ShowGamePage(0x3d000000, false, 0.0f);
            break;
        case 0x1a010002:
            if (STAB_FIX(FixSaveExitFlag)) CareerK()->m_1da37c = false;   // A3-G1-01
            Refresh();
            break;
        case 0x1a010003:
            CareerK()->m_1da37c = false;
            QuitGame();
            break;
        case 0x1a010004:
            m_edit->m_editing = false;
            m_934 = 2;
            CareerK()->m_1da37c = true;
            m_12c->m_state = 1;
            FillList("sav");
            ShowGamePage(0x3d000000, false, 0.0f);
            break;
        case 0x1a010005:
            if (STAB_FIX(FixSaveExitFlag)) CareerK()->m_1da37c = false;   // A3-G1-01
            ShowGamePage(0x3d000000, true, 0.0f);
            m_12c->m_state = 0;
            break;
        case 0x1a020009: {
            strcpy(m_name, m_edit->m_text);
            int len = strlen(m_name);
            if (len != 0) {
                sprintf(crew, "%s\\crew_config_%s.cfg", m_saveDir, m_name);
                switch (m_934) {
                case 3:
                    if (!AddName(0x7ff))
                        return MenuGroup::Message(msg, id, p);
                    if (g_gameMode != 1 && g_gameMode != 7) {
                        ShowDeleteResult(SaveReplay(true));
                        m_12c->m_state = 0; break;
                    } else {
                        int cur = CareerK()->m_curPatrol;
                        int career = CareerK()->GetCurrentCareer();
                        SSaveDate date;
                        date.m_year = CareerK()->m_patrols[career][cur].m_startYear;
                        date.m_month = CareerK()->m_patrols[career][cur].m_startMonth;
                        date.m_day = CareerK()->m_patrols[career][cur].m_startDay;
                        date.m_hour = CareerK()->m_patrols[career][cur].m_startHour;
                        date.m_minute = CareerK()->m_patrols[career][cur].m_startMin;
                        // SH3B-03 (B, CareerReplayPlayback): the start-date file next to the replay (<data>/Replays),
                        // where the Replays page looks; the original wrote it into the patrol's save folder
                        sprintf(buf, "%s/%s.dte", STAB_FIX(CareerReplayPlayback) ? m_replayDir : m_saveDir, m_name);
                        date.Save(buf);
                        ShowDeleteResult(SaveReplay(false));
                        m_12c->m_state = 0;
                    }
                    break;
                case 0:
                    LoadCrew(crew);
                    m_12c->m_state = 0;
                    break;
                case 1:
                case 2:
                    if (g_gameMode != 1 && g_gameMode != 7) {
                        if (!AddName(0x7a6))
                            return MenuGroup::Message(msg, id, p);
                        if (!StabSideBegin(m_saveDir, m_name))      // A3-FIX-02: see SaveCareerGame
                            ShowSaveResult(0);
                        else {
                            StabSideCrew(crew);                     // A3-FIX-01 (off: SaveCrewFile(0, crew), the original)
                            ShowSaveResult(SaveGame(true));
                        }
                    } else {
                        SaveCareerGame(crew);
                        // A3-G1-01 (B, FixSaveExitFlag): "Save and exit" without a save does not leave: after a
                        // refused overwrite the name panel stays (as AddName's refusal above), after a failed
                        // save the panel closes as before and the game goes on
                        if (m_934 == 2 && s_stabCareerSave != 0 && STAB_FIX(FixSaveExitFlag)) {
                            if (s_stabCareerSave == 1)
                                return MenuGroup::Message(msg, id, p);
                            CareerK()->m_1da37c = false;
                            m_12c->m_state = 0;
                            break;
                        }
                    }
                    m_12c->m_state = 0;
                    if (m_934 == 2)
                        QuitGame();
                    break;
                }
            } else {
                g_pExitPrompt_r3->ShowOK(0, g_MenuStrings.GetString(0x6c2));
                MenuItem::SetFocus(m_edit, true);
            }
            break;
        }
        }
        break;
    case LISTBOX_CURRENT_SELECTION_CHANGED:
        if (id - 0x1a02000a == 0) {
            strcpy(m_name, m_list->GetItem(m_list->m_sel));
            m_edit->SetText(m_name);
        }
        break;
    case EDITBOX_BEGINEDIT:
        if (id == 0x1a020008)
            m_930 = true;
        break;
    case EDITBOX_ENDEDIT:
        if (id == 0x1a020008 && m_930) {
            char text[0x20];
            strcpy(text, m_edit->m_text);
            int len = strlen(text);
            if (len == 0) {
                MenuItem::SetFocus(m_edit, true);
                g_pExitPrompt_r3->ShowOK(0, g_MenuStrings.GetString(0x6c2));
            } else {
                m_930 = false;
            }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

typedef char size_check_CPageSaveInGame[sizeof(CPageSaveInGame) == 0x3c38 ? 1 : -1];
