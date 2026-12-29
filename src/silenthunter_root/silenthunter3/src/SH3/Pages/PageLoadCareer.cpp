// PageLoadCareer.cpp -- the "Page Load_Career" menu page (0x468670-0x46bc20): the patrols
// and the saved games of the current career, loading and deleting them.  TU and class
// names reconstructed.  Image: sh3.exe.
// The list holds one line per list entry (CCareerEntry, kept in m_entries in list order):
// entry type m_type = 0 a completed patrol (back in port), 2 the patrol that ended the career
// (SCareer "Finished"), 6 the same when the war is over ("WarOver"), 1 a patrol in progress
// (a section of Patrols_0.cfg) and 3 a save game of a patrol (m_saveIdx = index of the save).
// Buttons: load (0x17000005), delete (0x17000002: the entry and everything after it),
// awards (0x17000007, -> "Page Awards") and patrol log (0x17000001, -> "Page captain log").
// Save games live in <user>/data/Cfg/Careers/<player>/<patrol>/<name>.sav with a
// crew_config_<name>.cfg beside them.
#include "PagesI_ext.h"
#include "PageFore.h"         // CPageFore (0x62000000): m_title
#include "PageLoadCareer.h"
#include "../../ModApi/ModHooks.h"           // the mods' save data (MOD_API_STEP1_WORKPLAN.md WP5): empty unless SH3MOD_ENABLED
#include "CareerUtils.h"
#include "../MPMaster.h"
#include "PageUboat.h"
extern char g_BoatNames[4][5][0x100];      // 0x53d2d8 (game/gameinfo.cpp): "SSTypeIIA" ..; the boat names are shown without "SSType"
sAutoList** GetListTail(sAutoList** pp);   // 0x4b7950 (Mission/Logging.cpp)
bool GetFileWriteTime(HANDLE file, char* out, long* date, long* time);  // 0x4415e0 (CareerUtils.cpp)
#include "../../Stability/Stability.h"
STAB_SWITCH(FixWarOverCareerInfo, 1)    // A3-G1-02
STAB_SWITCH(CheckBrokenFiles, 1)        // BROKEN-FILES: a cut crew file refuses the load (the load error)
bool StabCrewFileOk(const char* file, const char* action);    // game/gameinfo.cpp (BROKEN-FILES)
// A3-G1-02 (B, FixWarOverCareerInfo): list type 6 (finished, war over) is a finished patrol record like 0 and 2;
// the three tests below sent it to the "patrol in progress" arm (start values, no patrol report, old medals)
#define LC_FINISHED(t) ((t) == 0 || (t) == 2 || STAB_FIX(FixWarOverCareerInfo) && (t) == 6)
// FUNCTION: SH3 0x00468670
CPageLoadCareer::CPageLoadCareer(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x17000000)
{
    m_escPage = 0x03000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x004686d0
void CPageLoadCareer::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1700001c, NULL, false);
    m_backHighlight = FindByID(0x1700001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_pageName = FindByID(0x17000008, NULL, false);
    m_list = (MenuListBox*)FindByID(0x1700000a, NULL, false);
    m_loadSaveButton = (MenuButton*)FindByID(0x17000005, NULL, false);
    m_loadSaveButton->m_stateFrame2[0] += 2;
    m_loadSaveButton->m_stateFrame2[1] += 2;
    m_loadSaveButton->m_stateFrame2[2] += 2;
    m_loadSaveButton->m_stateFrame2[3] += 2;
    m_info = FindByID(0x1700000c, NULL, false);
    m_infoText[0] = 0;
    m_info->m_text = m_infoText;
    m_awardsButton = (MenuControl*)FindByID(0x17000007, NULL, false);
    m_logButton = (MenuControl*)FindByID(0x17000001, NULL, false);
    m_load = (MenuButton*)FindByID(0x17000002, NULL, false);
    m_load->m_stateFrame2[0] += 2;
    m_load->m_stateFrame2[1] += 2;
    m_load->m_stateFrame2[2] += 2;
    m_load->m_stateFrame2[3] += 2;
    m_date = FindByID(0x17000003, NULL, false);
    m_dateText[0] = 0;
    m_date->m_text = m_dateText;
    m_date->m_state = 0;
    LinkMenuItemsH(2, true, m_awardsButton, m_logButton);
    LinkMenuItemsH(2, true, m_load, m_loadSaveButton);
    LinkMenuItemsV(3, true, m_awardsButton, m_load, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// Removes the records from..to-1 of the career from the career files.
// FUNCTION: SH3 0x004688b0
void CPageLoadCareer::DeletePatrolRecords(int career, int from, int to)
{
    char buf[0x400];
    for (int i = from; i < to; i++) {
        CareerFiles()->ResetPatrol(career, i);
        CareerFiles()->ResetCareerRecord(career, i);
        sprintf(buf, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
        g_careersIni.Destroy();
        g_careersIni.CreateIniData(buf);
        sprintf(buf, "CAREER %03d", i);
        g_careersIni.DeleteSection(buf);
        g_careersIni.SaveFile(true);
        g_careersIni.Destroy();
        sprintf(buf, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
        g_patrolsIni.Destroy();
        g_patrolsIni.CreateIniData(buf);
        sprintf(buf, "PATROL %03d", i);
        g_patrolsIni.DeleteSection(buf);
        g_patrolsIni.SetPrivateProfileInt("INIT", "Patrols", CareerFiles()->m_curPatrol, NULL);
        g_patrolsIni.SaveFile(true);
        g_patrolsIni.Destroy();
        sprintf(buf, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
        g_careers0Ini_0j.Destroy();
        g_careers0Ini_0j.CreateIniData(buf);
        sprintf(buf, "CAREER %03d", i);
        g_careers0Ini_0j.DeleteSection(buf);
        g_careers0Ini_0j.SaveFile(true);
        g_careers0Ini_0j.Destroy();
        sprintf(buf, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
        g_subIni_8.Destroy();
        g_subIni_8.CreateIniData(buf);
        sprintf(buf, "PATROL %03d", i);
        g_subIni_8.DeleteSection(buf);
        g_subIni_8.SaveFile(true);
        g_subIni_8.Destroy();
    }
}

// Deletes the patrol folders from..m_nPatrols-1 of the player.
// FUNCTION: SH3 0x00468b00
void CPageLoadCareer::DeletePatrolFolders(int from)
{
    char dir[0x400];
    for (int i = from; i < CareerFiles()->m_nPatrols; i++) {
        sprintf(dir, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
        CareerFiles()->DeleteFolder(dir);
    }
}

// FUNCTION: SH3 0x00468ba0
void CPageLoadCareer::Refresh()
{
    m_list->Clear();
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x00468bd0 CCareerEntry::`scalar deleting destructor'

// FUNCTION: SH3 0x00468c00 CPageLoadCareer::`scalar deleting destructor'

// The summary text format (.rdata 0x523110).
#define LOADCAREER_INFO_FORMAT \
    " `T30`%s`T230``C0xDC6E00FF`%s %s`T480``C0x00000000`%s`T700``C0xDC6E00FF`%s\n" \
    "`C0x00000000` `T30`%s`T230``C0xDC6E00FF`%s %d,%d`T480``C0x00000000`%s`T700``C0xDC6E00FF`%s %d,%d\n" \
    "`C0x00000000` `T30`%s`T230``C0xDC6E00FF`%s`T480``C0x00000000`%s`T700``C0xDC6E00FF`%s\n" \
    "`C0x00000000` `T30`%s`T230``C0xDC6E00FF`%s`T480``C0x00000000`%s`T700``C0xDC6E00FF`%s\n" \
    "`C0x00000000` `T30`%s`T230``C0xDC6E00FF`%d`T480``C0x00000000`%s`T700``C0xDC6E00FF`%d\n" \
    "`C0x00000000` `T30`%s`T230``C0xDC6E00FF`%.02f`T480``C0x00000000`%s`T700``C0xDC6E00FF`%.02f\n" \
    "`C0x00000000`"

// Fills the summary panel for the selected entry: name / rank, status, start and end date, boat
// name and type, flotilla, location, patrol number, ships sunk, renown and tonnage.  A patrol in
// progress is read from Patrols_0.cfg (its end date shows the start date again, kills 0), a
// completed one from the career tables; only completed ones enable awards / patrol log.
// FUNCTION: SH3 0x00468c40
void CPageLoadCareer::UpdateInfo()
{
    char path[0x400];
    char section[36];
    int career = CareerI()->GetCurrentCareer();
    int sel = m_list->m_sel;
    if (sel >= m_entries.m_count || !m_entries.m_count)
        return;
    sAutoList* e = m_entries.m_head;
    int i;
    for (i = 0; i < sel && e; i++)
        e = e->next;
    if (i != sel || !e)
        return;
    int idx = ((CCareerEntry*)e)->m_patrol;
    if (!LC_FINISHED(((CCareerEntry*)e)->m_type)) {   // A3-G1-02
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
        g_subIni_8.Destroy();
        g_subIni_8.CreateIniData(path);
        if (!g_subIni_8.FileExist(path))
            return;
        sprintf(section, "PATROL %03d", idx);
        g_subIni_8.GetPrivateProfileString(section, "SubName", "", g_pGame->m_sim->m_gameInfo->m_subUnitName, 9);
        char* sRenown = MenuStr(0x6ab);
        char* sKills = MenuStr(0x6af);
        char* sPatrols = MenuStr(0x6aa);
        char* location = MenuStr(g_subIni_8.GetPrivateProfileInt(section, "StartLocation", 0));
        char* sLocation = MenuStr(0x6ae);
        char* flotilla = MenuStr(g_subIni_8.GetPrivateProfileInt(section, "Flotilla", 0));
        char* sFlotilla = MenuStr(0x6a9);
        char* sType = MenuStr(0x6ad);
        char* sSub = MenuStr(0x6ba);
        char* endMonth = MenuStr(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
        char* sEnd = MenuStr(0x643);
        char* startMonth = MenuStr(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
        char* sStart = MenuStr(0x641);
        char* status = MenuStr(((CCareerEntry*)e)->m_type + 0x6b5);
        char* sStatus = MenuStr(0x6ac);
        char* rank = MenuStr(g_PlayerRank + 0xa0);
        char* sName = MenuStr(0x6a8);
        sprintf(m_infoText, LOADCAREER_INFO_FORMAT,
                sName, g_PlayerName, rank, sStatus, status,
                sStart, startMonth, g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0),
                sEnd, endMonth, g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0),
                sSub, g_pGame->m_sim->m_gameInfo->m_subUnitName, sType, g_BoatNames[g_CampaignMode][g_subVersion] + 6,
                sFlotilla, flotilla, sLocation, location,
                sPatrols, idx, sKills, 0,
                sRenown, (double)g_subIni_8.GetPrivateProfileFloat(section, "DeltaRenown", 0),
                MenuStr(0x6b0), 0.0);
        m_awardsButton->m_focusable = 0;
        m_logButton->m_focusable = 0;
        g_subIni_8.Destroy();
    } else {
        int status;
        if (g_pGame->m_sim->m_gameInfo->m_careers[career][idx].m_finished)
            status = g_pGame->m_sim->m_gameInfo->m_careers[career][idx].m_warOver ? 6 : 2;
        else
            status = 0;
        char* sTonnage = MenuStr(0x6b0);
        char* sRenown = MenuStr(0x6ab);
        char* sKills = MenuStr(0x6af);
        char* sPatrols = MenuStr(0x6aa);
        char* location = MenuStr(g_pGame->m_sim->m_gameInfo->m_patrols[career][idx].m_endLocation);
        char* sLocation = MenuStr(0x6ae);
        char* flotilla = MenuStr(g_pGame->m_sim->m_gameInfo->m_patrols[career][idx].m_flotilla);
        char* sFlotilla = MenuStr(0x6a9);
        char* sType = MenuStr(0x6ad);
        char* sSub = MenuStr(0x6ba);
        char* endMonth = MenuStr(g_pGame->m_sim->m_gameInfo->m_patrols[career][idx].m_endMonth + 0x2b2);
        char* sEnd = MenuStr(0x643);
        char* startMonth = MenuStr(g_pGame->m_sim->m_gameInfo->m_patrols[career][idx].m_startMonth + 0x2b2);
        char* sStart = MenuStr(0x641);
        char* sStat = MenuStr(status + 0x6b5);
        char* sStatus = MenuStr(0x6ac);
        char* rank = MenuStr(g_pGame->m_sim->m_gameInfo->m_careers[career][idx].m_rank + 0xa0);
        char* sName = MenuStr(0x6a8);
        SPatrol* pat = &g_pGame->m_sim->m_gameInfo->m_patrols[career][idx];
        sprintf(m_infoText, LOADCAREER_INFO_FORMAT,
                sName, g_pGame->m_sim->m_gameInfo->m_careers[career]->m_name, rank, sStatus, sStat,
                sStart, startMonth, pat->m_startDay, pat->m_startYear,
                sEnd, endMonth, pat->m_endDay, pat->m_endYear,
                sSub, pat->m_subName, sType, g_BoatNames[pat->m_subType][pat->m_subVersion] + 6,
                sFlotilla, flotilla, sLocation, location,
                sPatrols, g_pGame->m_sim->m_gameInfo->m_careers[career][idx].m_patrols, sKills, pat->m_kills,
                sRenown, (double)g_pGame->m_sim->m_gameInfo->m_careers[career][idx].m_renown, sTonnage, (double)pat->m_tonnage);
        m_awardsButton->m_focusable = 1;
        m_logButton->m_focusable = 1;
    }
}

// The list entry type of a patrol record: 0 normal, 2 / 6 (m_finished / m_warOver).
inline int PatrolStatus(SCareer* rec)
{
    return rec->m_finished ? (rec->m_warOver != 0) * 4 + 2 : 0;
}

#define LOADCAREER_LINE_FORMAT " `T30`%s`T230`%s %d: %s %d, %d`T480`%s`T685`%s %d, %d, %02d:%02d"
#define LOADCAREER_SAVE_FORMAT " `T30`%s`T230`%s %d: %s %d, %d`T480`%s (%s)`T685`%s"

// Builds the list: for every patrol made, the in-progress record of Patrols_0.cfg (if present)
// with its save games, then the completed patrol record; finally the current patrol in progress
// and its saves, unless the career is finished.  The medals of the selected patrol are loaded
// into g_PlayerMedals for the awards page.
// FUNCTION: SH3 0x004693e0
void CPageLoadCareer::FillList()
{
    char section[32];
    char date[0x100];
    char path[0x400];
    char file[0x400];
    int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
    m_entries.Clear();
    int i;
    for (i = 0; i < g_pGame->m_sim->m_gameInfo->m_curPatrol; i++) {
        m_patrolLines[i][0] = 0;
        m_curLines[i][0] = 0;
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
        g_subIni_8.Destroy();
        g_subIni_8.CreateIniData(path);
        if (g_subIni_8.FileExist(path)) {
            sprintf(section, "PATROL %03d", i);
            char* realMonth = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "RealMonth", 0) + 0x2b2);
            char* sReal = g_MenuStrings.GetString(0x6b6);
            char* startMonth = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
            char* sPatrol; if ((int)(intptr_t)realMonth < 0 || (int)(intptr_t)realMonth > 0x7fff) sPatrol = g_MenuStrings.GetString(0x6b9); else sPatrol = g_MenuStrings.GetString(0x6b9);  // both arms read 0x6b9 (identical arms, as sh3.exe)
            sprintf(m_curLines[i], LOADCAREER_LINE_FORMAT, g_pGame->m_sim->m_gameInfo->m_careers[career]->m_name, sPatrol, i + 1,
                    startMonth, g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                    g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0), sReal, realMonth,
                    g_subIni_8.GetPrivateProfileInt(section, "RealDay", 0),
                    g_subIni_8.GetPrivateProfileInt(section, "RealYear", 0),
                    g_subIni_8.GetPrivateProfileInt(section, "RealHour", 0),
                    g_subIni_8.GetPrivateProfileInt(section, "RealMin", 0));
            CCareerEntry* e = new CCareerEntry(i, 1, -1);
            m_entries.Add((CReplayEntry*)e);

            m_list->AddItem(m_curLines[i]);
            g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(i);
            for (int j = 0; j < g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_nSaves; j++) {
                STAB_DO(if (i * 50 + j >= 100 * 50) break) m_saveLines[i][j][0] = 0;   // SH3B-05: past m_saveLines[100][50] (patrol 99, 51+ saves: m_loadSaveButton and the control pointers)
                sprintf(file, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, i,
                        g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_saves[j]);
                HANDLE h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                       FILE_ATTRIBUTE_NORMAL, NULL);
                GetFileWriteTime(h, date, 0, 0);
                char* sSave = g_MenuStrings.GetString(0x6b8);
                char* month = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
                char* sPat = g_MenuStrings.GetString(0x6b9);
                sprintf(m_saveLines[i][j], LOADCAREER_SAVE_FORMAT, g_pGame->m_sim->m_gameInfo->m_careers[career]->m_name, sPat, i + 1,
                        month, g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                        g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0), sSave,
                        g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_saves[j], date);
                m_list->AddItem(m_saveLines[i][j]);
                CCareerEntry* s = new CCareerEntry(i, 3, j);
                m_entries.Add((CReplayEntry*)s);

                CloseHandle(h);
            }
        }
        g_subIni_8.Destroy();
        int status = PatrolStatus(&g_pGame->m_sim->m_gameInfo->m_careers[career][i]);
        char* realMonth = g_MenuStrings.GetString(g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_realMonth + 0x2b2);
        char* sStatus = g_MenuStrings.GetString(status + 0x6b5);
        char* endMonth = g_MenuStrings.GetString(g_pGame->m_sim->m_gameInfo->m_patrols[career][i].m_endMonth + 0x2b2);
        char* sPatrol = g_MenuStrings.GetString(0x6b9);
        SPatrol* pat = &g_pGame->m_sim->m_gameInfo->m_patrols[career][i];
        sprintf(m_patrolLines[i], LOADCAREER_LINE_FORMAT, g_pGame->m_sim->m_gameInfo->m_careers[career]->m_name, sPatrol, i + 1,
                endMonth, pat->m_endDay, pat->m_endYear, sStatus, realMonth, pat->m_realDay, pat->m_realYear,
                pat->m_realHour, pat->m_realMin);
        CCareerEntry* e = new CCareerEntry(i, PatrolStatus(&g_pGame->m_sim->m_gameInfo->m_careers[career][i]), -1);
        m_entries.Add((CReplayEntry*)e);

        m_list->AddItem(m_patrolLines[i]);
    }
    int sel;
    if (g_pGame->m_sim->m_gameInfo->m_curPatrol != 0) {
        m_list->SetSelection(g_pGame->m_sim->m_gameInfo->m_curPatrol - 1);
        sel = m_list->m_sel;
    } else {
        m_list->m_sel = 0;
        sel = 0;
    }
    for (int m = 0; m < 10; m++)
        g_PlayerMedals[m] = g_pGame->m_sim->m_gameInfo->m_careers[career][sel].m_medals[m];
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
    g_subIni_8.Destroy();
    g_subIni_8.CreateIniData(path);
    if (g_subIni_8.FileExist(path)) {
        sprintf(section, "PATROL %03d", g_pGame->m_sim->m_gameInfo->m_curPatrol);
        if (g_subIni_8.SectionExists(section)) {
            int cur = g_pGame->m_sim->m_gameInfo->m_curPatrol;
            int last = cur != 0 ? cur - 1 : 0;
            SCareer* rec = g_pGame->m_sim->m_gameInfo->m_careers[career];
            if (!rec[last].m_finished) {
                char* name = cur != 0 ? rec->m_name : g_PlayerName;
                char* realMonth = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "RealMonth", 0) + 0x2b2);
                char* sReal = g_MenuStrings.GetString(0x6b6);
                char* startMonth = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
                char* sPatrol = g_MenuStrings.GetString(0x6b9);
                int n = g_pGame->m_sim->m_gameInfo->m_curPatrol;
                sprintf(m_curLines[n], LOADCAREER_LINE_FORMAT, name, sPatrol, n + 1, startMonth,
                        g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                        g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0), sReal, realMonth,
                        g_subIni_8.GetPrivateProfileInt(section, "RealDay", 0),
                        g_subIni_8.GetPrivateProfileInt(section, "RealYear", 0),
                        g_subIni_8.GetPrivateProfileInt(section, "RealHour", 0),
                        g_subIni_8.GetPrivateProfileInt(section, "RealMin", 0));
                m_list->AddItem(m_curLines[g_pGame->m_sim->m_gameInfo->m_curPatrol]);
                CCareerEntry* e = new CCareerEntry(g_pGame->m_sim->m_gameInfo->m_curPatrol, 1, -1);
                m_entries.Add((CReplayEntry*)e);

                if (g_pGame->m_sim->m_gameInfo->m_curPatrol >= 0) {
                    g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(cur);
                    for (int j = 0; j < g_pGame->m_sim->m_gameInfo->m_patrols[career][cur].m_nSaves; j++) {
                        STAB_DO(if (cur * 50 + j >= 100 * 50) break) m_saveLines[cur][j][0] = 0;   // SH3B-05
                        sprintf(file, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, cur,
                                g_pGame->m_sim->m_gameInfo->m_patrols[career][cur].m_saves[j]);
                        HANDLE h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                               FILE_ATTRIBUTE_NORMAL, NULL);
                        GetFileWriteTime(h, date, 0, 0);
                        char* pname = g_pGame->m_sim->m_gameInfo->m_curPatrol != 0 ? g_pGame->m_sim->m_gameInfo->m_careers[career]->m_name : g_PlayerName;
                        char* sSave = g_MenuStrings.GetString(0x6b8);
                        char* month = g_MenuStrings.GetString(g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0) + 0x2b2);
                        char* sPat = g_MenuStrings.GetString(0x6b9);
                        sprintf(m_saveLines[cur][j], LOADCAREER_SAVE_FORMAT, pname, sPat, cur + 1, month,
                                g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0),
                                g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0), sSave,
                                g_pGame->m_sim->m_gameInfo->m_patrols[career][cur].m_saves[j], date);
                        m_list->AddItem(m_saveLines[cur][j]);
                        CCareerEntry* s = new CCareerEntry(cur, 3, j);
                        m_entries.Add((CReplayEntry*)s);

                        CloseHandle(h);
                    }
                }
            }
        }
    }
}

// FUNCTION: SH3 0x0046a2f0
void CPageLoadCareer::ResetAlpha()
{
    ((CPageFore*)FindGameObjectI(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    FillList();
    m_list->SetSelection(m_list->m_numItems - 1);
    UpdateInfo();
    m_load->m_focusable = 1;
    m_loadSaveButton->m_focusable = 1;
    char* month = g_MenuStrings.GetString(g_startMonth + 0x2b2);
    sprintf(m_dateText, "%s %d, %d", month, g_startDay, g_startYear);
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}


// FUNCTION: SH3 0x0046a3d0
void CPageLoadCareer::ShowLoadError()
{
    g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xbd2));
}

// The arguments of the net state command 0xc9 (load a career save).
struct SLoadSaveArgs {
    char* dir;
    char* name;
};

#define LC_SAVE(c, k) CareerI()->m_patrols[c][e->m_patrol].m_saves[k]

// Delete: after confirmation, an in-progress patrol or save (types 1 / 3) is removed together with
// the later patrols' records and files (the first entry deletes the whole career); a completed
// patrol (types 0 / 2 / 6, not the first entry) rolls the career back to it, rewriting the
// [INIT] counts of Careers.cfg / Patrols.cfg / Careers_0.cfg / Patrols_0.cfg.  Deleting a save also
// removes the newer saves of that patrol.
// Load: a save game (type 3) reloads the career at that patrol, its crew file, and asks the
// multiplayer/state master (command 0xc9) to load the .sav, then opens "Page game"; newer saves of
// that patrol are deleted.  A completed patrol returns to port at that patrol (the career history
// page for a finished career, type 6 refused with a message).
// FUNCTION: SH3 0x0046a400 (Message: load / delete patrols and saves; the delete-patrol test is `m_sel >= 1')
STAB_SWITCH(DeleteWarningText, 1)       // SH3B-10
intptr_t CPageLoadCareer::Message(int msg, uintptr_t id, uintptr_t p)
{
    char ini[0x400];
    char date[0x100];
    char dirA[MAX_PATH];
    char path[0x400];
    char sav[0x400];
    char dirB[MAX_PATH];
    char mpDir[0x800];
    TraceMenuMessage("LoadCareer", msg, id, p);
    switch (msg) {
    case 0xaaaa000e:
        if (id - 0x1700000a == 0) {
            UpdateInfo();
            int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
            CCareerEntry* e = (CCareerEntry*)m_entries.Get(m_list->m_sel);
            int k = e->m_patrol;
            if (LC_FINISHED(e->m_type)) {   // A3-G1-02
                for (int m = 0; m < 10; m++)
                    g_PlayerMedals[m] = g_pGame->m_sim->m_gameInfo->m_careers[career][k].m_medals[m];
            }
        }
        break;
    case 0xaaaa0004:
        switch (id) {
        case 0x1700001c:
            Open(0x3000000, 0);
            break;
        case 0x17000002:
            if (m_list->m_numItems != 0) {
                int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
                MenuListBox* list = m_list;
                CCareerEntry* e = (CCareerEntry*)m_entries.Get(list->m_sel);
                // SH3B-10 (B, DeleteWarningText): the strong warning only when there is a line after the selected
                // one (the delete removes every later line); the original compared the patrol number with the
                // line count, so it was shown for almost every line
                if (STAB_FIX_SEL(DeleteWarningText, list->m_sel < list->m_numItems - 1, e->m_patrol < list->m_numItems - 1)) {
                    if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x6f2), 1) == 1)
                        return MenuGroup::Message(0xaaaa0004, id, p);
                } else {
                    if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x7a7), 1) == 1)
                        return MenuGroup::Message(0xaaaa0004, id, p);
                }
                if (e->m_type != 0 && e->m_type != 2 && e->m_type != 6) {
                    if (e->m_type == 1 || e->m_type == 3) {
                        if (m_list->m_sel == 0) {
                            g_pGame->m_sim->m_gameInfo->DeleteCurrentCareer((int)(intptr_t)g_PlayerName, true);
                            m_entries.Remove(m_list->m_sel);
                            m_infoText[0] = 0;
                            m_list->Clear();
                            m_load->m_focusable = 0;
                            m_loadSaveButton->m_focusable = 0;
                        } else {
                            int type = e->m_type;
                            int i = e->m_patrol;
                            if (type != 3) {
                                for (; i < g_pGame->m_sim->m_gameInfo->m_curPatrol; i++) {
                                    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
                                    g_pGame->m_sim->m_gameInfo->DeleteFiles(path, 0);
                                }
                            } else {
                                long date1, time1;
                                sprintf(sav, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, i,
                                        LC_SAVE(career, e->m_saveIdx));
                                HANDLE h = CreateFileA(sav, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                                       FILE_ATTRIBUTE_NORMAL, NULL);
                                STAB_DO(if (!GetFileWriteTime(h, date, &date1, &time1)) { date1 = 0x7fffffff; time1 = 0x7fffffff; }) STAB_ORIG(GetFileWriteTime(h, date, &date1, &time1))   // SH3B-06: the selected save's date unreadable: no other save counts as newer
                                CloseHandle(h);
                                g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol);
                                for (int j = 0; j < g_pGame->m_sim->m_gameInfo->m_patrols[career][e->m_patrol].m_nSaves; j++) {
                                    SPatrol* pp = CareerI()->m_patrols[career]; if (strcmp(pp[e->m_patrol].m_saves[e->m_saveIdx], pp[e->m_patrol].m_saves[j]) != 0) {
                                        long date2, time2;
                                        sprintf(sav, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName,
                                                e->m_patrol, LC_SAVE(career, j));
                                        HANDLE h2 = CreateFileA(sav, GENERIC_READ, FILE_SHARE_READ, NULL,
                                                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                                        STAB_DO(if (!GetFileWriteTime(h2, date, &date2, &time2)) { date2 = -1; time2 = -1; }) STAB_ORIG(GetFileWriteTime(h2, date, &date2, &time2))   // SH3B-06: an unreadable date is never newer (was uninitialised)
                                        CloseHandle(h2);
                                        if (date2 > date1 || (date2 == date1 && time2 >= time1)) {
                                            sprintf(path, "%s\\%d\\crew_config_%s.cfg", GetPlayerPath(), e->m_patrol,
                                                    LC_SAVE(career, j));
                                            remove(path);
                                            sprintf(dirB, "%s\\%d", GetPlayerPath(), e->m_patrol);
                                            DeleteSaveFiles(dirB, LC_SAVE(career, j));
                                        }
                                    }
                                }
                                sprintf(path, "%s\\%d\\crew_config_%s.cfg", GetPlayerPath(), e->m_patrol,
                                        LC_SAVE(career, e->m_saveIdx));
                                remove(path);
                                sprintf(dirA, "%s\\%d", GetPlayerPath(), e->m_patrol);
                                DeleteSaveFiles(dirA, LC_SAVE(career, e->m_saveIdx));
                                DeletePatrolFolders(g_pGame->m_sim->m_gameInfo->m_curPatrol == 0 ? 1 : g_pGame->m_sim->m_gameInfo->m_curPatrol + 1);
                            }
                            m_list->m_sel--;
                            UpdateInfo();
                            int n = m_list->m_numItems;
                            int prev = g_pGame->m_sim->m_gameInfo->m_curPatrol;
                            g_pGame->m_sim->m_gameInfo->m_curPatrol = e->m_patrol;
                            g_pGame->m_sim->m_gameInfo->ResetPatrol(career, prev);
                            g_pGame->m_sim->m_gameInfo->ResetCareerRecord(career, prev);
                            if (e->m_type != 3) {
                                sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
                                g_careers0Ini_0j.Destroy();
                                g_careers0Ini_0j.CreateIniData(ini);
                                sprintf(ini, "CAREER %03d", prev);
                                g_careers0Ini_0j.DeleteSection(ini);
                                g_careers0Ini_0j.SaveFile(true);
                                g_careers0Ini_0j.Destroy();
                                sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
                                g_subIni_8.Destroy();
                                g_subIni_8.CreateIniData(ini);
                                sprintf(ini, "PATROL %03d", prev);
                                g_subIni_8.DeleteSection(ini);
                                g_subIni_8.SaveFile(true);
                                g_subIni_8.Destroy();
                            }
                            for (int k = n - 1; k > m_list->m_sel; k--) {
                                m_list->RemoveItem(k);
                                m_entries.Remove(m_list->m_sel + 1);
                            }
                            if (type != 3) {
                                DeletePatrolRecords(career, g_pGame->m_sim->m_gameInfo->m_curPatrol, prev);
                            } else {
                                DeletePatrolRecords(career, g_pGame->m_sim->m_gameInfo->m_curPatrol + 1, prev + 1);
                                m_entries.Remove(m_list->m_sel + 1);
                            }
                        }
                    }
                } else if (m_list->m_sel >= 1) {
                    for (int i = e->m_patrol + 1; i < STAB_SEL(g_pGame->m_sim->m_gameInfo->m_curPatrol + 1, g_pGame->m_sim->m_gameInfo->m_curPatrol - 1); i++) {   // SH3B-09: the folders of the last completed and the unfinished patrol too
                        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
                        g_pGame->m_sim->m_gameInfo->DeleteFiles(path, 0);
                    }
                    if (e->m_type == 3) {
                        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, e->m_patrol);
                        g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol);
                        g_pGame->m_sim->m_gameInfo->DeleteFiles(path, LC_SAVE(career, e->m_saveIdx));
                    }
                    int prev = g_pGame->m_sim->m_gameInfo->m_curPatrol;
                    g_pGame->m_sim->m_gameInfo->m_curPatrol = e->m_patrol;
                    m_list->m_sel--;
                    UpdateInfo();
                    for (int k = m_list->m_numItems - 1; k > m_list->m_sel; k--) {
                        if (e->m_type == 3) {
                            CCareerEntry* f = (CCareerEntry*)m_entries.Get(k);
                            if (f->m_type == 3 && e->m_patrol == f->m_patrol)
                                continue;
                            m_list->RemoveItem(k);
                            m_entries.Remove(m_list->m_sel + 1);
                        } else {
                            // Remove in both arms: the original keeps two RemoveItem(k) copies (the k push is
                            // not hoisted above the branch) and shares only the Remove call.
                            m_list->RemoveItem(k);
                            m_entries.Remove(m_list->m_sel + 1);
                        }
                    }
                    int cur = g_pGame->m_sim->m_gameInfo->m_curPatrol;
                    g_pGame->m_sim->m_gameInfo->ResetPatrol(career, cur);
                    g_pGame->m_sim->m_gameInfo->ResetCareerRecord(career, cur);
                    sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
                    g_careersIni.Destroy();
                    g_careersIni.CreateIniData(ini);
                    sprintf(ini, "CAREER %03d", cur);
                    g_careersIni.DeleteSection(ini);
                    g_careersIni.SetPrivateProfileInt("INIT", "Careers", g_pGame->m_sim->m_gameInfo->m_curPatrol, NULL);
                    g_careersIni.SaveFile(true);
                    g_careersIni.Destroy();
                    sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
                    g_patrolsIni.Destroy();
                    g_patrolsIni.CreateIniData(ini);
                    sprintf(ini, "PATROL %03d", cur);
                    g_patrolsIni.DeleteSection(ini);
                    g_patrolsIni.SetPrivateProfileInt("INIT", "Patrols", g_pGame->m_sim->m_gameInfo->m_curPatrol, NULL);
                    g_patrolsIni.SaveFile(true);
                    g_patrolsIni.Destroy();
                    sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
                    g_careers0Ini_0j.Destroy();
                    g_careers0Ini_0j.CreateIniData(ini);
                    g_careers0Ini_0j.SetPrivateProfileInt("INIT", "Careers", g_pGame->m_sim->m_gameInfo->m_curPatrol, NULL);
                    g_careers0Ini_0j.SaveFile(true);
                    g_careers0Ini_0j.Destroy();
                    sprintf(ini, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
                    g_subIni_8.Destroy();
                    g_subIni_8.CreateIniData(ini);
                    g_subIni_8.SetPrivateProfileInt("INIT", "Patrols", g_pGame->m_sim->m_gameInfo->m_curPatrol, NULL);
                    g_subIni_8.SaveFile(true);
                    g_subIni_8.Destroy();
                    DeletePatrolRecords(career, g_pGame->m_sim->m_gameInfo->m_curPatrol + 1, prev + 1);
                }
            }
            break;
        case 0x17000007:
            if (m_list->m_numItems != 0) {
                ((MenuPage*)GetGameObject(0x12000000))->m_escPage = 0x17000000;
                Open(0x12000000, 0);
            }
            break;
        case 0x17000001: {
            MenuListBox* list = m_list;
            if (list->m_numItems != 0) {
                CCareerEntry* e = (CCareerEntry*)m_entries.Get(list->m_sel);
                if (LC_FINISHED(e->m_type)) {   // A3-G1-02
                    g_pGame->m_sim->m_gameInfo->m_selPatrol = e->m_patrol;
                    ((MenuPage*)GetGameObject(0x35000000))->m_escPage = 0x17000000;
                    Open(0x35000000, 0);
                }
            }
            break;
        }
        case 0x17000005:
            if (m_list->m_numItems != 0) {
                int career = g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
                CCareer* c = g_pGame->m_sim->m_gameInfo;
                int last = c->m_curPatrol - 1;
                CCareerEntry* e = (CCareerEntry*)m_entries.Get(m_list->m_sel);
                if (e->m_type != 0 && e->m_type != 2) {
                    c->m_bAnimateCalendar = 0;
                    if (e->m_type == 6) {
                        g_pExitPrompt_r3->ShowOK(0, g_MenuStrings.GetString(0x7a5));
                        break;
                    }
                    if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x5e), 1) == 1)
                        return MenuGroup::Message(0xaaaa0004, id, p);
                    if (STAB_FIX(CheckBrokenFiles) && (e->m_type == 1 || e->m_type == 3)) {   // BROKEN-FILES: the crew file
                        char t[0x400];                                  // the load takes, checked before LoadCareer changes
                        if (e->m_type == 3) {                           // anything: an in-mission save's crew_config
                            g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol);
                            sprintf(t, "%s/%d/crew_config_%s.cfg", GetPlayerPath(), e->m_patrol, LC_SAVE(career, e->m_saveIdx));
                        } else                                          // a patrol start: LoadCareer mode 1 reads this
                            sprintf(t, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d0.cfg", GetUserPath(), g_PlayerName, e->m_patrol);
                        if (!StabCrewFileOk(t, "the load is refused (the game's load error)")) {
                            ShowLoadError();
                            break;
                        }
                    }
                    STAB_DO(if (e->m_type == 3) { char t[0x400]; g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol); sprintf(t, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, e->m_patrol, LC_SAVE(career, e->m_saveIdx)); int ok = StabFileExists(t); if (ok) { sprintf(t, "%s/%d/crew_config_%s.cfg", GetPlayerPath(), e->m_patrol, LC_SAVE(career, e->m_saveIdx)); ok = StabFileExists(t); } if (!ok) { ShowLoadError(); break; } }) g_pGame->m_sim->m_gameInfo->LoadCareer(e->m_patrol, e->m_type);   // SH3B-08: the save's files checked before LoadCareer rolls the career back (it deletes the later patrol folders)
                    ((CPageUboat*)GetGameObject(0x7000000))->InitBoatLoaded();   // A3-G1-38: InitBoat, without the pre-patrol resets when KeepPrePatrolPurchases is on
                    if (e->m_type == 3) {
                        long date1, time1;
                        SLoadSaveArgs args;
                        g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol);
                        sprintf(sav, "%s\\%d\\crew_config_%s.cfg", GetPlayerPath(), e->m_patrol,
                                LC_SAVE(career, e->m_saveIdx));
                        g_pGame->m_sim->m_gameInfo->LoadCrewFile(0, sav);
                        g_gameMode = 7;
                        IMaster* mp = GetMultiplayerMaster(); STAB_DO(if (!mp) { ShowLoadError(); break; })   // SH3A-15: no Multiplayer.Master (act not loaded): the load error, as a failed command 0xc9
                        sprintf(mpDir, "%s/%d", GetPlayerPath(), e->m_patrol);
                        args.dir = mpDir;
                        args.name = LC_SAVE(career, e->m_saveIdx);
                        mp->SetMode(3);
                        if (!mp->GetCurrentPage()->Command(0xc9, (intptr_t)&args)) {
                            ShowLoadError();
                            break;
                        }
                        SH3MOD_SAVE_LOADING(args.dir, args.name)    // the mods' save data (ModHooks.h)
                        g_gameMode = 7;
                        sprintf(path, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, e->m_patrol,
                                LC_SAVE(career, e->m_saveIdx));
                        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                               FILE_ATTRIBUTE_NORMAL, NULL);
                        STAB_DO(if (!GetFileWriteTime(h, date, &date1, &time1)) { date1 = 0x7fffffff; time1 = 0x7fffffff; }) STAB_ORIG(GetFileWriteTime(h, date, &date1, &time1))   // A2-EXE-16: as the delete arm: an unreadable date of the selected save makes no other save newer (SH3B-06 zeroes it)
                        CloseHandle(h);
                        for (int j = 0; j < g_pGame->m_sim->m_gameInfo->m_patrols[career][e->m_patrol].m_nSaves; j++) {
                            SPatrol* pp = CareerI()->m_patrols[career]; if (strcmp(pp[e->m_patrol].m_saves[e->m_saveIdx], pp[e->m_patrol].m_saves[j]) != 0) {
                                long date2, time2;
                                sprintf(path, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName,
                                        e->m_patrol, LC_SAVE(career, j));
                                HANDLE h2 = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                                        FILE_ATTRIBUTE_NORMAL, NULL);
                                STAB_DO(if (!GetFileWriteTime(h2, date, &date2, &time2)) { date2 = -1; time2 = -1; }) STAB_ORIG(GetFileWriteTime(h2, date, &date2, &time2))   // SH3B-06
                                CloseHandle(h2);
                                if (date2 > date1 || (date2 == date1 && time2 > time1)) {
                                    sprintf(sav, "%s\\%d\\crew_config_%s.cfg", GetPlayerPath(), e->m_patrol,
                                            LC_SAVE(career, j));
                                    remove(sav);
                                    sprintf(dirA, "%s\\%d", GetPlayerPath(), e->m_patrol);
                                    DeleteSaveFiles(dirA, LC_SAVE(career, j));
                                }
                            }
                        }
                        DeletePatrolFolders(g_pGame->m_sim->m_gameInfo->m_curPatrol + 1);
                        Open(0x6b000000, 0);
                        break;
                    }
                } else {
                    c->m_bAnimateCalendar = 0;
                    if (g_pGame->m_sim->m_gameInfo->m_careers[career][e->m_patrol].m_finished) {
                        g_pExitPrompt_r3->ShowOK(0, g_MenuStrings.GetString(0x85));
                        g_pGame->m_sim->m_gameInfo->SetDatesForCareer(e->m_patrol, 0);
                        ((CPageUboat*)GetGameObject(0x7000000))->InitBoat();
                        Open(0x9000000, 0);
                        break;
                    }
                    if (last == e->m_patrol && !PatrolsFileExists()) {
                        g_pExitPrompt_r3->ShowOK(0, g_MenuStrings.GetString(0x84));
                        g_pGame->m_sim->m_gameInfo->SetDatesForCareer(e->m_patrol, 0);
                        ((CPageUboat*)GetGameObject(0x7000000))->InitBoat();
                        Open(0x4000000, 0);
                        break;
                    }
                    if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x5e), 1) == 1)
                        return MenuGroup::Message(0xaaaa0004, id, p);
                    g_pGame->m_sim->m_gameInfo->SetDatesForCareer(e->m_patrol, 0);
                    g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(e->m_patrol);
                    ((CPageUboat*)GetGameObject(0x7000000))->InitBoat();
                }
                DeletePatrolFolders(g_pGame->m_sim->m_gameInfo->m_curPatrol);
                Open(0x4000000, 0);
            }
            break;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x1700001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x17000020 == 0) {
            m_backHighlight->m_state = 0;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}
typedef char size_check_CPageLoadCareer[sizeof(void *) != 4 || sizeof(CPageLoadCareer) == 0x14656c ? 1 : -1];
