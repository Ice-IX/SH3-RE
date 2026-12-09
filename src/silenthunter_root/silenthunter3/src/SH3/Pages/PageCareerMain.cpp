// PageCareerMain.cpp -- "Page career main" (id 0x64000000): new-career settings.
// TU name reconstructed; code 0x44eaf0-0x45078f, .rdata 0x52158c-0x5216b7.  Image: sh3.exe.
// The player types the captain's name, picks the start year (list 0x64000009, years from
// CCareer::m_flotillasByYear) and a flotilla of that year (list 0x64000012); the map shows each
// flotilla with its base, laid out from data/menu/cfg/menu/flotillas.cfg.  The flotilla decides
// the boat type and version (UpdateSubType) and the base (UpdateBase).  "Start" (0x64000005)
// creates the career; "Back" (0x64000007) returns to "Page career new" (0x03000000).
// ORDINAL PIN (not original source; decomp-guide.md "Ordinal pins"; emits nothing): Message 0x44fe50's tie depends only on the ordinals of g_MenuStrings (menubase.h) and its 2 literals, so they are declared/pinned here, before all headers; header edits cannot move it. Typedef count window (2026-11-04): 59..42 mod 64; 18 = middle. TU_MAP_43d800-453000.md.
typedef int CmOrdPin0,CmOrdPin1,CmOrdPin2,CmOrdPin3,CmOrdPin4,CmOrdPin5,CmOrdPin6,CmOrdPin7,CmOrdPin8,CmOrdPin9,CmOrdPin10,CmOrdPin11,CmOrdPin12,CmOrdPin13,CmOrdPin14,CmOrdPin15,CmOrdPin16,CmOrdPin17; class CMenuStrings; extern CMenuStrings g_MenuStrings; inline void CmLiteralPin(const char** p) { p[0] = "CareerMain"; p[1] = "%s: %s"; }
#include "PageCareerMain.h"
#include "../../Stability/Stability.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#define MOD_LH(v)                           v
#endif
#line 11

// Re-binds the controls by item id after the page was created from the menu ini; the name edit
// box's int at +0x108 is set to 0x11 (presumably its length limit; the field is not named yet).
// FUNCTION: SH3 0x0044eaf0
void CPageCareerMain::SaveScrollOrigin()
{
    int i;
    for (i = 0; i < 5; i++) {
        m_buttons[i] = FindByID(0x64000001 + i, 0, false);
        if (i < 4)
            ((MenuControl*)m_buttons[i])->m_focusable = 0;
    }
    m_nameEdit = (MenuEditBox*)FindByID(0x64000006, 0, false);
    m_nameEdit->SetText(g_PlayerName);
    *(int*)((char*)m_nameEdit + 0x108) = 0x11;
    *((char*)m_nameEdit + 0x110) = 0;
    m_nameEdit->m_state = 0;
    m_list234 = (MenuListBox*)FindByID(0x64000012, 0, false);
    m_list238 = (MenuListBox*)FindByID(0x64000009, 0, false);
    m_list23c = (MenuListBox*)FindByID(0x64000013, 0, false);
    m_list23c->m_state = 0;
    m_240 = FindByID(0x64000007, 0, false);
    m_244 = FindByID(0x6400000a, 0, false);
    m_244->m_state = 0;
    m_2a8 = FindByID(0x6400000b, 0, false);
    m_2ac = FindByID(0x6400000c, 0, false);
    for (i = 0; i < 3; i++)
        m_248[i] = FindByID(0x6400000d + i, 0, false);
    for (i = 3; i < 8; i++)
        m_248[i] = FindByID(0x64000011 + i, 0, false);
    for (i = 0; i < 8; i++) {
        m_268[i] = FindByID(0x64000019 + i, 0, false);
        ((MenuControl*)m_268[i])->m_focusable = 0;
        m_288[i] = FindByID(0x64000021 + i, 0, false);
        ((MenuControl*)m_288[i])->m_focusable = 0;
        m_2b0[i] = FindByID(0x64000029 + i, 0, false);
    }
    m_108 = FindByID(0x64000005, 0, false);
    *(int*)((char*)m_108 + 0x124) = 0xd;
    m_buttons[0]->m_state = 0;
    m_buttons[3]->m_state = 0;
    m_name = FindByID(0x64000010, 0, false);
    LinkMenuItemsH(2, true, m_108, m_240);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0044ed20
void CPageCareerMain::OnOpen()
{
    MenuPage::OnOpen();
}

extern int g_CampaignMode;                  // 0x5f603c (game/gameinfo.cpp)
extern int g_subVersion;                    // 0x5f6040

// The boat type and version of the new career: CGameInfo::m_subType (+0x1cca2c) and
// m_subVersion (+0x1cca30) in game/gameinfo.h.
#define CareerSubType(c) ((c)->m_subType)
#define CareerSubVersion(c) ((c)->m_subVersion)

// FUNCTION: SH3 0x0044ed30
// Picks the selected flotilla's boat for the start year and makes it the current boat.
// (TypeSub / VersionSub of the flotilla's entry for that year become g_CampaignMode / g_subVersion.)
void CPageCareerMain::UpdateSubType()
{
    int i;
    int year = g_pGame->m_sim->m_gameInfo->m_yearIdx + 1939;
    for (i = 0; i < g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_nbDate; i++)
        if (g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_date[i] == year)
            break;
    CareerSubType(g_pGame->m_sim->m_gameInfo) =
        g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_subs[i].m_typeSub;
    g_CampaignMode = CareerSubType(g_pGame->m_sim->m_gameInfo);
    CareerSubVersion(g_pGame->m_sim->m_gameInfo) =
        g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_subs[i].m_versionSub;
    g_subVersion = CareerSubVersion(g_pGame->m_sim->m_gameInfo);
}

// Hides the flotilla buttons that repeat the selected one's name.
// (The selected flotilla is the visible base button drawn in the highlight colour 0xdd5800ff,
// which PlaceFlotilla keeps in the control's first sound/colour slot.)
// FUNCTION: SH3 0x0044ee70
void CPageCareerMain::HideDuplicateFlotillas()
{
    int sel;
    for (sel = 0; sel < 10; sel++) {
        if (g_pGame->m_sim->m_gameInfo->m_flotList[sel] != -1 &&
            m_288[g_pGame->m_sim->m_gameInfo->m_flotList[sel] - 0x386]->m_state == 1 &&
            ((MenuControl*)m_288[g_pGame->m_sim->m_gameInfo->m_flotList[sel] - 0x386])->m_sounds[0] == 0xdd5800ff)
            break;
    }
    if (sel != 10) {
        for (int i = 0; i < 10; i++) {
            int id = g_pGame->m_sim->m_gameInfo->m_flotList[i];
            if (id != -1 && m_288[id - 0x386]->m_state == 1 && sel != i &&
                !strcmpi(m_288[g_pGame->m_sim->m_gameInfo->m_flotList[i] - 0x386]->m_text,
                         m_288[g_pGame->m_sim->m_gameInfo->m_flotList[sel] - 0x386]->m_text)) {
                m_288[g_pGame->m_sim->m_gameInfo->m_flotList[i] - 0x386]->m_state = 0;
                m_248[g_pGame->m_sim->m_gameInfo->m_flotList[i] - 0x386]->m_state = 0;
            }
        }
    }
}

// Places a flotilla's button (FLOT%d / PosFlot%d) and, for a base, the base button, bitmap
// and submarine (PosBase%d, PosBitmap%d, PosSubm%d) from flotillas.cfg.
// FUNCTION: SH3 0x0044f060
void CPageCareerMain::PlaceFlotilla(int id, CIniFile* ini, int base)
{
    if (id != -1) {
        char section[12];
        float pos[4];
        char key[20];
        sprintf(section, "FLOT%d", id);
        sprintf(key, "PosFlot%d", base);
        char* str = ini->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        int idx = id - 0x386;
        m_268[idx]->m_state = 1;
        m_268[idx]->SetTextID(id);
        int width = ((MenuFontMetrics*)m_268[idx]->m_font)->GetTextWidth(m_268[idx]->m_text, 1.0f) - 30;
        m_268[idx]->MoveTo(pos[0], pos[1], (float)width, pos[3], 0);
        if (idx == g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386) {
            ((MenuControl*)m_268[idx])->m_sounds[0] = 0xdd5800ff;
            ((MenuControl*)m_288[idx])->m_sounds[0] = 0xdd5800ff;
            ColorToQuat(0xdd5800ff, *(Quat*)m_248[idx]->m_tint, true);
        } else {
            ((MenuControl*)m_268[idx])->m_sounds[0] = 0xffffffff;
            ((MenuControl*)m_288[idx])->m_sounds[0] = 0xffffffff;
            ColorToQuat(0xffffffff, *(Quat*)m_248[idx]->m_tint, true);
        }
        if (base != -1) {
            sprintf(key, "PosBase%d", base);
            str = ini->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_288[idx]->m_state = 1;
            m_288[idx]->SetTextID(g_pGame->m_sim->m_gameInfo->m_flotillas[idx].m_base[base]);
            width = FontOf(m_288[idx])->GetTextWidth(m_288[idx]->m_text, 1.0f) + 8;
            m_288[idx]->MoveTo(pos[0], pos[1], (float)width, pos[3], 0);
            sprintf(key, "PosBitmap%d", base);
            str = ini->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_248[idx]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            m_248[idx]->m_state = 1;
            sprintf(key, "PosSubm%d", base);
            str = ini->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_2b0[idx]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            m_2b0[idx]->m_state = 1;
        }
    }
}

// FUNCTION: SH3 0x0044f3d0
void CPageCareerMain::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    for (int i = 0; i < 5; i++) {
        m_buttons[i]->m_fadeSpeed = 0;
        m_buttons[i]->Show(false, 0, true);
    }
}

// FUNCTION: SH3 0x0044f420
CPageCareerMain::CPageCareerMain(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x64000000)
{
    m_escPage = 0x03000000;
    m_closeOnFadeOut = true;
    if (g_5449b4)
        return;
    CreateMenuButtonColumn(this, 5, m_buttons, 0x64000001, 0xc8, 80.0f, 446.0f, 413.0f, 0, 0, 0);
    m_buttons[0]->m_format = 4;
    m_buttons[1]->m_format = 4;
    m_buttons[2]->m_format = 4;
    m_buttons[3]->m_format = 4;
    m_buttons[4]->m_format = 4;
    m_name = CreateMenuText(this, 0x64000010, "");
    m_name->MoveTo(0, 760.0f, 456.0f, 30.0f, 0);
    m_rank = CreateMenuTextID(this, 0x64000011, 0x82);
    m_rank->MoveTo(893.0f, 755.0f, 131.0f, 32.0f, 0);
    ColorToQuat(0xe26522ff, *(Quat*)m_rank->m_tint, true);
    m_nameEdit = (MenuEditBox*)CreateMenuEditBox(this, 0x64000006, "");
    m_nameEdit->MoveTo(502.0f, 446.0f, 250.0f, 40.0f, 0);
    m_nameEdit->SetText(g_PlayerName);
    m_list234 = CreateMenuListBox(this, 0x64000012, 10);
    m_list234->MoveTo(502.0f, 406.0f, 325.0f, 32.0f, 0);
    m_list238 = CreateMenuListBox(this, 0x64000009, 10);
    m_list238->MoveTo(502.0f, 372.0f, 325.0f, 32.0f, 0);
    m_list23c = CreateMenuListBox(this, 0x64000013, 10);
    m_list23c->MoveTo(502.0f, 338.0f, 325.0f, 32.0f, 0);
    for (int i = 0; i < 3; i++)
        m_list23c->AddItemID(0x3ca + i);
    MenuStaticBmp* back = new MenuStaticBmp(this, NULL, 0x64000008);
    back->SetBitmap(0, "data\\menu\\data\\career00.tga", 1, 9, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    back->MoveTo(0, MOD_LH(768.0f), MOD_LW(1024.0f), MOD_LH(768.0f), 0);   // (modernization build: the layout size)
}

// FUNCTION: SH3 0x0044f6c0 CPageCareerMain::`scalar deleting destructor'

// The career's flotilla count at +0x236354 (game/gameinfo.h m_nbFlotilla2; m_nbFlotilla is +0x236350).
inline int& FlotCountCM(CCareer* c) { return c->m_nbFlotilla2; }

// Lists the flotillas of the start year and places their buttons and bases (flotillas.cfg).
// FUNCTION: SH3 0x0044f700
void CPageCareerMain::UpdateFlotillas(bool fill)
{
    int i;
    for (i = 0; i < 10; i++)
        g_pGame->m_sim->m_gameInfo->m_flotList[i] = -1;
    for (i = 0; i < 8; i++) {
        m_268[i]->m_state = 0;
        m_288[i]->m_state = 0;
        m_248[i]->m_state = 0;
        m_2b0[i]->m_state = 0;
    }
    CIniFile ini(NULL, false);
    char path[100];
    sprintf(path, "data/menu/cfg/menu/flotillas.cfg");
    ini.CreateIniData(path);
    if (g_pGame->m_sim->m_gameInfo->m_yearIdx == -1)
        g_pGame->m_sim->m_gameInfo->m_yearIdx = 0;
    if (g_pGame->m_sim->m_gameInfo->m_flotillaIdx == -1)
        g_pGame->m_sim->m_gameInfo->m_flotillaIdx = 0;
    int n = 0;
    for (int f = 0; f < FlotCountCM(g_pGame->m_sim->m_gameInfo); f++) {
        for (int d = 0; d < g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_nbStartingDate; d++) {
            if (g_pGame->m_sim->m_gameInfo->m_yearIdx == g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_date[d] - 1939) {
                if (fill)
                    m_list234->AddItemID(g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_flotilla);
                g_pGame->m_sim->m_gameInfo->m_flotList[n] = g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_flotilla;
                int date = (g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_date[d] * 100 +
                            g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_month[d]) * 100 + 1;
                for (int k = 0; k < g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_nbBases; k++) {
                    int s = (g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_date0[k] * 100 + g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_month0[k]) * 100 + 1;
                    int e = (g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_date1[k] * 100 + g_pGame->m_sim->m_gameInfo->m_flotillas[f].m_month1[k]) * 100 + 31;
                    if (s <= date && date <= e) {
                        PlaceFlotilla(g_pGame->m_sim->m_gameInfo->m_flotList[n++], &ini, k);
                        // (n++ in the argument: sh3.exe increments n after the call)
                        g_pGame->m_sim->m_gameInfo->m_startLocation = k;
                        break;
                    }
                }
            }
        }
    }
    m_2a8->SetText(MenuStr(g_pGame->m_sim->m_gameInfo->m_yearIdx + 0x104));
    m_2ac->SetText(MenuStr(
        g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x278));
}

// The base of the selected flotilla for the start date (career +0x1d9e48, base string - 750).
// FUNCTION: SH3 0x0044fce0
void CPageCareerMain::UpdateBase()
{
    int flot = CareerC()->m_flotList[CareerC()->m_flotillaIdx] - 0x386;
    int d;
    for (d = 0; d < CareerC()->m_flotillas[flot].m_nbStartingDate; d++)
        if (CareerC()->m_yearIdx == CareerC()->m_flotillas[flot].m_date[d] - 1939)
            break;
    int date = (CareerC()->m_flotillas[flot].m_date[d] * 100 + CareerC()->m_flotillas[flot].m_month[d]) * 100 + 1;
    for (int k = 0; k < CareerC()->m_flotillas[flot].m_nbBases; k++) {
        int s = (CareerC()->m_flotillas[flot].m_date0[k] * 100 + CareerC()->m_flotillas[flot].m_month0[k]) * 100 + 1;
        int e = (CareerC()->m_flotillas[flot].m_date1[k] * 100 + CareerC()->m_flotillas[flot].m_month1[k]) * 100 + 31;
        if (s <= date && date <= e) {
            CareerC()->m_startLocation = CareerC()->m_flotillas[flot].m_base[k] - 750;
            return;
        }
    }
}

#include "PageTorpedo.h"
#include "PageUboat.h"
#include "PageCareerMenu.h"
#include "CareerUtils.h"

// The CGameInfo methods called below (DeleteCareerFiles 0x4e2350, DeleteCareersCfg 0x4e24a0,
// RemovePlayerFolder 0x4e24e0, ApplyAcademyBonus 0x4e2590, NewCareerSlot 0x4f8d70) and the
// fields SFlotilla::m_playerStartRenown (+0x14f8) / CGameInfo::m_flotillasByYear (+0x281358)
// are declared in ../GameShared.h (game/gameinfo.h names).
//
//
//
//
//
//
//
//
extern int g_nbCareer;                      // 0x5fd920 (game/gameinfo.cpp)
//
//
//
//
//

// "Start" (0x64000005, only with a name): deletes the old files of this player name, sets the
// career date to the 1st of the flotilla's start month in the chosen year, loads the year's boat
// and equipment (SetCampaignDate), resets the torpedo room and the boat page (new boat name),
// sets up the crew for the war period, takes a career slot, and gives the player the flotilla's
// starting renown (PlayerStartRenown of the year) plus the academy bonus; then opens "Page career
// menu".  Selection changes re-filter the flotillas and the base; the name edit box sets the
// player name (and the current player folder).
STAB_SWITCH(FixCareerStartEntry, 1)     // SH3A-22
STAB_SWITCH(FixStartYearBoatType, 1)    // A3-G1-04
// FUNCTION: SH3 0x0044fe50
int CPageCareerMain::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("CareerMain", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:
        switch (id) {
        case 0x64000005: {
            if (strlen(g_PlayerName) == 0)
                break;
            g_pGame->m_sim->m_gameInfo->DeleteCareerFiles(true);
            g_pGame->m_sim->m_gameInfo->DeleteCareersCfg();
            g_pGame->m_sim->m_gameInfo->RemovePlayerFolder();
            g_startYear = g_pGame->m_sim->m_gameInfo->m_yearIdx + 1939;
            g_startDay = 1;
            int y = g_startYear - g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_date[0];
            // SH3A-22 (B, FixCareerStartEntry): the starting entry whose year is the chosen one (the one the menu
            // offered, as UpdateBase finds it), not "year - first starting year" (wrong when the dates skip a year)
            if (STAB_FIX(FixCareerStartEntry)) {
                SFlotillaCfg& sf = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386];
                for (int d = 0; d < sf.m_nbStartingDate && d < 10; d++)
                    if (sf.m_date[d] == g_startYear) {
                        y = d;
                        break;
                    }
            }
            g_startMonth = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_month[y];
            g_startYear = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_date[y];
            g_pGame->m_sim->m_gameInfo->m_crtPort = 0;
            SetCampaignDate(0);
            CPageTorpedo* torp = (CPageTorpedo*)GetGameObject(0x40000000);
            torp->UpdateRoom();
            torp->m_8c8 = -1;
            CPageUboat* uboat = (CPageUboat*)GetGameObject(0x7000000);
            uboat->InitBoat();
            uboat->PickBoatName();
            g_pGame->m_sim->m_gameInfo->SetCrewConfig(GetYearPeriod());
            PrepareCareerStart();
            if (g_nbCareer)
                g_pGame->m_sim->m_gameInfo->NewCareerSlot(&g_pGame->m_sim->m_gameInfo->m_curCareer);
            if (!g_nbCareer) {
                g_nbCareer++;
                g_pGame->m_sim->m_gameInfo->m_curPatrol = 0;
                g_pGame->m_sim->m_gameInfo->m_281838 = true;
            }
            g_PlayerRenown = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_playerStartRenown[y];
            g_pGame->m_sim->m_gameInfo->ApplyAcademyBonus();
            if (g_playerExperience == 0.0f)
                g_playerExperience = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_playerStartRenown[y];
            if (g_pGame->m_sim->m_gameInfo->m_curCareer == -1) {
                for (int i = 0; i < g_nbCareer; i++) {
                    if (!strcmpi(g_PlayerName, g_pGame->m_sim->m_gameInfo->m_careers[i]->m_name)) {
                        g_pGame->m_sim->m_gameInfo->m_curCareer = i;
                        break;
                    }
                }
                g_playerExperience = g_pGame->m_sim->m_gameInfo->m_flotillas[g_pGame->m_sim->m_gameInfo->m_flotList[g_pGame->m_sim->m_gameInfo->m_flotillaIdx] - 0x386].m_playerStartRenown[y];
            }
            ((CPageCareerMenu*)GetGameObject(0x4000000))->SyncDate();
            Open(0x4000000, 0);
            break;
        }
        case 0x64000007:
            Open(0x3000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x64000007 == 0) {
            float x, y;
            m_244->m_state = 1;
            m_240->GetAbsPos(&x, &y);
            m_244->MoveTo(x - 2.0f, y + 2.0f, m_240->m_w + 4.0f, m_240->m_h + 4.0f, 0);
        } else if (id - 0x64000008 == 0) {
            m_244->m_state = 0;
        } else if (id - 0x64000031 == 0) {
            m_244->m_state = 0;
        }
        break;
    case 0xaaaa000e:
        switch (id) {
        case 0x64000009:
            g_pGame->m_sim->m_gameInfo->m_yearIdx = p;
            m_list234->Clear();
            g_pGame->m_sim->m_gameInfo->m_flotillaIdx = 0;
            // A3-G1-04 (B, FixStartYearBoatType): the boat type from the new year's flotilla list, in ResetAlpha's
            // order (it was read from the previous year's list: GWX's 1945 list starts with another flotilla)
            if (!STAB_FIX(FixStartYearBoatType))
                UpdateSubType();
            UpdateFlotillas(true);
            UpdateBase();
            if (STAB_FIX(FixStartYearBoatType))
                UpdateSubType();
            HideDuplicateFlotillas();
            break;
        case 0x64000012:
            g_pGame->m_sim->m_gameInfo->m_flotillaIdx = p;
            if (p < (unsigned int)m_list234->m_numItems) {
                UpdateSubType();
                UpdateFlotillas(false);
                UpdateBase();
                HideDuplicateFlotillas();
            }
            break;
        }
        break;
    case 0xaaaa0008:
        if (id == 0x64000006) {
            m_nameEdited = true;
            strcpy(m_title, m_nameEdit->m_text);
            if (strlen(m_title) != 0)
                strcpy(g_PlayerName, m_title);
            else
                strcpy(m_title, g_PlayerName);
            int rank = g_PlayerRank + 0xa0;
            sprintf(m_title, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
            m_name->MenuText::SetText(m_title);
            SetCurrentPlayer(g_PlayerName);
        }
        break;
    case 0xaaaa0009:
        if (id == 0x64000006 && m_nameEdited) {
            int rank = g_PlayerRank + 0xa0;
            sprintf(m_title, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
            if (strlen(m_title) == 0) {
                MenuItem::SetFocus(m_nameEdit, true);
            } else {
                strcpy(g_PlayerName, m_nameEdit->m_text);
                MenuItem::SetFocus(m_nameEdit, true);
                m_nameEdited = false;
            }
        }
        break;
    }
    return MenuPage::Message(msg, id, p);
}

// On (re)opening: fills the year list, selects the first year and flotilla and focuses the name box.
// FUNCTION: SH3 0x00450510
void CPageCareerMain::ResetAlpha()
{
    MenuPage::ResetAlpha();
    ((MenuControl*)m_buttons[1])->m_focusable = 0;
    ((MenuControl*)m_buttons[2])->m_focusable = 0;
    ((MenuControl*)m_buttons[3])->m_focusable = 0;
    m_244->m_state = 0;
    m_nameEdit->SetText(g_PlayerName);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_title, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_name->MenuText::SetText(m_title);
    MenuItem::SetFocus(m_nameEdit, true);
    m_nameEdited = false;
    m_list234->Clear();
    m_list238->Clear();
    m_list238->m_state = 1;
    m_list234->m_state = 1;
    for (int i = 0; i < 10; i++) {
        if (g_pGame->m_sim->m_gameInfo->m_flotillasByYear[i][0] != -1) {
            char year[5];
            itoa(g_pGame->m_sim->m_gameInfo->m_flotillasByYear[i][0], year, 10);   // the old CRT name (oldnames.lib): sh3.exe loads `_itoa' first at MapGrid.obj (IAT load order, sh3exe-link.md fableL8)
            m_list238->AddItem(year);
        }
    }
    g_pGame->m_sim->m_gameInfo->m_yearIdx = 0;
    m_list238->SetSelection(g_pGame->m_sim->m_gameInfo->m_yearIdx);
    g_pGame->m_sim->m_gameInfo->m_flotillaIdx = 0;
    UpdateFlotillas(true);
    UpdateBase();
    UpdateSubType();
    m_list234->SetSelection(g_pGame->m_sim->m_gameInfo->m_flotillaIdx);
    PageItem108(FindGameObjectC(0x62000000))->m_state = 0;
    g_pGame->m_sim->m_gameInfo->m_1d9cec = false;
    HideDuplicateFlotillas();
    ((MenuPage*)FindGameObjectC(0x9000000))->m_escPage = 0x6000000;
    Show(true, 0.1f, true);
    for (int j = 0; j < 5; j++)
        m_buttons[j]->Show(true, 0, true);
}
