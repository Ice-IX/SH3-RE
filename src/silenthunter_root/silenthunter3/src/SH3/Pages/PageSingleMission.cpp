#include "StdAfx.h"  // PageSingleMission.cpp -- the "Page single mission" menu page (0x4543d0-0x454e20).
// TU and class names reconstructed.  Image: sh3.exe.
// Single missions (id 0x66000000): one folder per mission under the language's mission root
// (data/cfg/Localization.cfg [SingleMissions], default data/SingleMissions/English/), each with
// <folder>/<folder>.mis.  The page shows the briefing, the player boat choices of the mission
// (class / year, with the war period name 0x1ad + period) and the realism percentage.  Start
// (0x66000002) sets up boat, equipment and crew of the chosen year and opens "Page game" with
// g_gameMode 0; 0x6600000b opens the realism settings, 0x66000007 the 0x1c000000 page.
#include <io.h>
#include "PagesE_ext.h"
#include "PageSingleMission.h"
#include "PageReplay.h"
#include "CareerUtils.h"
#include "../../SimData/SimData.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#else                                       // the reference build: the original tokens (no include: it renumbers cl's local labels)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 16
extern char g_LastMission[];            // 0x5fce08  path of the last mission file
extern int g_startYear, g_gameMode;     // 0x5f5fb4, 0x5fd914 (PagesE_ext.h has no declaration)

bool s_bFirst = false;                  // 0x5472e8  FITTED external linkage (codegen-recipes item 51: a static cannot alias this, so cl sank pop edi above the m_desc store)
bool s_bLoaded = false;                 // 0x5472e9  FITTED external linkage (item 51); both `= false` FITTED: under /Yu the uninitialised .bss hash walk put s_bLoaded first, the explicit-zero group keeps definition order

// FUNCTION: SH3 0x004543d0
CPageSingleMission::CPageSingleMission(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x66000000)
{
    m_desc[0] = 0;
    m_path[0] = 0;
    m_escPage = 0x1f000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00454430
void CPageSingleMission::SaveScrollOrigin()
{
    m_start = FindByID(0x66000002, NULL, false);
    ((MenuButton*)m_start)->m_124 = 13;
    m_281c = FindByID(0x66000007, NULL, false);
    m_281c->m_state = 0;
    m_descText = FindByID(0x66000003, NULL, false);
    m_folders = (MenuListBox*)FindByID(0x66000004, NULL, false);
    m_2824 = FindByID(0x66000001, NULL, false);
    m_units = (MenuListBox*)FindByID(0x66000006, NULL, false);
    m_units->m_state = 1;
    m_descText->m_text = m_desc;
    m_desc[0] = 0;
    m_path[0] = 0;
    m_folders->Clear();
    m_backButton = FindByID(0x6600001c, NULL, false);
    m_backHighlight = FindByID(0x6600001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_2840 = FindByID(0x66000009, NULL, false);
    m_realism = FindByID(0x6600000a, NULL, false);
    m_realismText[0] = 0;
    m_realism->m_text = m_realismText;
    m_287c = FindByID(0x6600000b, NULL, false);
    LinkMenuItemsH(3, true, m_start, m_287c, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// Selects the folder of the last mission played (g_LastMission), else the first one.
// FUNCTION: SH3 0x004545b0
void CPageSingleMission::SelectLastFolder()
{
    char folder[260] = "";
    char* p = strstr(g_LastMission, m_path);
    if (p) {
        p += strlen(m_path);
        char* end = strchr(p, '/');
        if (end || (end = strchr(p, '\\')) != NULL) {
            strncpy(folder, p, end - p);
            folder[end - p] = 0;
            m_folders->SelectItem(folder);
            return;
        }
    }
    m_folders->SetSelection(0);
}

// FUNCTION: SH3 0x00454670
void CPageSingleMission::FillFolderList()
{
    _finddata_t fd;
    char pattern[1024];
    sprintf(pattern, "%s*", m_path);
    long h = _findfirst(pattern, &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, ".."))
            m_folders->AddItem(fd.name);
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// FUNCTION: SH3 0x00454730
void CPageSingleMission::Refresh()
{
    MenuPage::Refresh();
    m_folders->Clear();
    m_folders->m_state = 0;
    m_units->Clear();
    m_units->m_state = 0;
    Show(false, 0.1f, true);
    m_start->m_fadeSpeed = 0;
    m_start->Show(false, 0, true);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x004547b0 CPageSingleMission::`scalar deleting destructor'

// One entry of m_unitList (the player units of the mission, filled by LoadMission).
struct SMisUnitEntry {
    char _pad_0[0xc];
    int m_cfg;                      // +0x0c  index into g_subAmmoCfg
    int m_year;                     // +0x10
    char m_name[1];                 // +0x14  unit name
};

class CSubTypeListCtl;
struct CSubTypeList {                   // Menu/MapTools.cpp
    void Fill(CSubTypeListCtl* list, CMission* mission);   // 0x4a9d50
};

// The text of item i of a list box: LoadMission reads it through PagesL_ext.h's CListBoxH::ItemAt
// (inline; MenuListBox::GetItem is noinline). FITTED: a PCH inline, so LoadMission is compiled in the
// end phase after ??_G as in sh3.exe (cl-emission-order.md "??_G and late callees"); ResetAlpha uses
// FindGameObjectL for the same reason. Same code as the former TU-local helper.


// Reads the selected mission file: briefing text and the list of player units.
// FUNCTION: SH3 0x004547f0
void CPageSingleMission::LoadMission()
{
    char path[MAX_PATH];
    MenuListBox* l = m_folders;
    int s = l->m_sel;
    sprintf(path, "%s%s/%s.mis", m_path, ((CListBoxH*)l)->ItemAt(s), ((CListBoxH*)l)->ItemAt(s));
    m_desc[0] = 0;
    CMission mission;
    mission.Deserialize(path);
    strncpy(m_desc, mission.m_szBriefing, 10000);
    if (m_units->m_state) {
        ((CSubTypeList*)&m_unitList)->Fill((CSubTypeListCtl*)m_units, &mission);
        SMisUnitEntry* e = (SMisUnitEntry*)((CReplayList*)&m_unitList)->Get(m_units->m_sel); STAB_RET(!e)   // SH3B-50: no selectable player unit
        int t = GetYearPeriod(e->m_year, e->m_cfg);
        m_2840->SetTextID(t + 0x1ad);
    }
}

extern int g_CampaignMode;                  // 0x5f603c
extern int g_subVersion;                    // 0x5f6040

// FUNCTION: SH3 0x00454900
int CPageSingleMission::Message(int msg, unsigned int id, unsigned int p)
{
    switch (msg) {
    case 0xaaaa0002:
        if (id - 0x6600001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x66000001 == 0) {
            m_backHighlight->m_state = 0;
        } else if (id - 0x66000005 == 0) {
            m_backHighlight->m_state = 0;
        }
        break;
    case 0xaaaa0004:
        if (id - 0x66000002 == 0) {
            if (m_folders->m_numItems) {
                char path[MAX_PATH];
                char err[0x200];
                sprintf(path, "%s%s/%s.mis", m_path, m_folders->GetItem(m_folders->m_sel),
                        m_folders->GetItem(m_folders->m_sel));
                FILE* f = fopen(path, "rt");
                if (!f) {
                    sprintf(err, "Mission File %s not found", path);
                    break;
                }
                fclose(f);
                strcpy(g_LastMission, path);
                if (m_units->m_state == 1 && m_units->m_sel != -1) {
                    SMisUnitEntry* e = (SMisUnitEntry*)((CReplayList*)&m_unitList)->Get(m_units->m_sel);
                    g_CampaignMode = g_subAmmoCfg[e->m_cfg].m_type;
                    g_subVersion = g_subAmmoCfg[e->m_cfg].m_version;
                    g_startYear = e->m_year;
                    strcpy(g_pGame->m_sim->m_career->m_subName, e->m_name);
                    SetCampaignDate(0);
                    g_pGame->m_sim->m_career->SetCrewConfig(GetYearPeriod());
                    PrepareCareerStart();
                    if (CheckCareerStart()) {
                        g_gameMode = 0;
                        Open(0x6b000000, 0);
                    }
                }
            }
        } else if (id - 0x6600001c == 0) {
            Open(0x1f000000, 0);
        } else if (id - 0x66000007 == 0) {
            Open(0x1c000000, 0);
        } else if (id - 0x6600000b == 0) {
            ((MenuPage*)GetGameObject(0x6e000000))->m_escPage = 0x66000000;
            Open(0x6e000000, 0);
        }
        break;
    case 0xaaaa000e:
        if (id - 0x66000006 != 0) {
            LoadMission();
        } else {
            SMisUnitEntry* e = (SMisUnitEntry*)((CReplayList*)&m_unitList)->Get(m_units->m_sel); STAB_DO(if (!e) break)   // SH3B-50
            int t = GetYearPeriod(e->m_year, e->m_cfg);
            m_2840->SetTextID(t + 0x1ad);
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00454c60 -- MATCH once s_bFirst/s_bLoaded have external linkage (item 51)
void CPageSingleMission::ResetAlpha()
{
    m_folders->Clear();
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    m_backHighlight->m_state = 0;
    m_folders->m_state = 1;
    m_units->m_state = 1;
    char* fmt = g_MenuStrings.GetString(0x7b1);
    sprintf(m_realismText, fmt, GetGameplaySettings()->GetCurrentRealismPercentage());
    (*(MenuItem**)((char*)FindGameObjectL(0x62000000) + 0x108))->m_state = 0;
    m_desc[0] = 0;
    s_bFirst = false;
    s_bLoaded = false;
}

// The mission folders are scanned lazily on the second frame the page is drawn (the first
// frame only sets s_bFirst), so the page appears before the disk scan.
// FUNCTION: SH3 0x00454d20
void CPageSingleMission::Draw(void* cam)
{
    if (m_state != 1)
        return;
    MenuGroup::Draw(cam);
    if (!s_bFirst) {
        s_bFirst = true;
        return;
    }
    if (s_bLoaded)
        return;
    s_bLoaded = true;
    int lang = GetLanguage(0);
    m_path[0] = 0;
    CIniFile ini("data/cfg/Localization.cfg", false);
    char key[20];
    itoa(lang, key, 10);   // the old CRT name (oldnames.lib): sh3.exe loads `_itoa' first at MapGrid.obj (IAT load order, sh3exe-link.md fableL8)
    ini.GetPrivateProfileString("SingleMissions", key, "data/SingleMissions/English/", m_path, 0x104);
    FillFolderList();
    if (m_folders->m_numItems) {
        m_folders->SetSelection(0);
        SelectLastFolder();
        LoadMission();
    }
}
