// PageMuseum.cpp -- the "Page Museum" menu page (0x467000-0x468670): the units of each side
// with a 3D view and a description (data/Cfg/.../<unit>_xx.log).  TU and class names
// reconstructed.  Image: sh3.exe.
// The museum loads its own 3D scene (Setup3DView: campaign 0 / 1939 as the player boat setup,
// the museum scene of the simulation, a camera manager).  The lists select side (0xc000006),
// category (0xc000001, four names: strings 0x59b..0x59e), class (0xc00000a) and year (0xc000003,
// from the unit's in-service year to 1945); the selected unit is shown in the view (0xc000009) and
// its description read from the unit's "<log>_en|_ge|_fr.log" file ([MUSEUM] Text).
// Unit type ranges (EUnitType) used here: 0..13 and 100..104 (side list 0, two categories),
// 200..203 (list 1), 300..306 (list 2), 400..408.  The predicate names below (IsSubmarineType for
// 100..104, IsAirType for 200..203, ...) are reconstructions; game/gameinfo.cpp's renown code reads
// 0..13 as warships, 100..104 as merchants and counts 300..306 as aircraft -- which naming is right
// is not settled.
#include "PagesI_ext.h"
#include "PageMuseum.h"
CIniFile g_MuseumIni;   // 0x5472f0 (.bss 0x130): $E 0x51b2a0 = CIniFile(0, false) + atexit(0x51c8a0), XCU 0x53b178
// FUNCTION: SH3 0x00467000
CPageMuseum::CPageMuseum(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x0c000000)
{
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
    m_sides = NULL;
    m_curSide = 0;
    m_nSides = 0;
    m_category = 0;
    m_unit = 0;
    m_scene = NULL;
    m_subs = true;
}
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x00467080
void CPageMuseum::SaveScrollOrigin()
{
    m_backButton = FindByID(0xc00001c, NULL, false);
    m_backHighlight = FindByID(0xc00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_110 = FindByID(0xc000008, NULL, false);
    m_categories = (MenuListBox*)FindByID(0xc000001, NULL, false);
    m_classes = (MenuListBox*)FindByID(0xc00000a, NULL, false);
    m_yearList = (MenuListBox*)FindByID(0xc000003, NULL, false);
    m_sideList = (MenuListBox*)FindByID(0xc000006, NULL, false);
    m_descText = FindByID(0xc000021, NULL, false);
    m_desc[0] = 0;
    m_descText->m_text = m_desc;
    MenuGroup::SaveScrollOrigin();
}

// Leaving the museum: menu background pages back on, the museum scene's camera manager and
// objects released.
// FUNCTION: SH3 0x00467150
void CPageMuseum::Refresh()
{
    if (g_MenuEventSink)
        g_MenuEventSink->Message(1000, 0, 1);
    if (g_pGame->m_sound)
        g_pGame->m_sound->Message(1, 0, 0);
    MenuPage::Refresh();
    m_categories->Clear();
    m_curSide = 0;
    m_nSides = 0;
    m_category = 0;
    m_unit = 0;
    m_sideList->Clear();
    m_classes->Clear();
    m_yearList->Clear();
    ShowGamePage(0xf0000000, true, 0);
    ShowGamePage(0x60000000, true, 0);
    ShowGamePage(0x62000000, true, 0);
    g_pGame->HidePanel();
    g_pGame->ReleaseCameraManager();
    sRuntimeInstance* o = g_pGame->m_sim->FindSubObjectByID(0, 0x82347230, 0);
    if (o)
        delete o;
    GameI()->GetObj40000000_40abb0();
    g_MenuInput.ShowSystemCursor(false);
    Show(false, 0.0001f, true);
}

// A camera as the museum's Draw sees it (slot 17).
struct CMuseumCamera {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3();
    virtual void _v4(); virtual void _v5(); virtual void _v6(); virtual void _v7();
    virtual void _v8(); virtual void _v9(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16();
    virtual void Flush();                               // slot 17 (+0x44)
};

// Draws the menu, then the museum scene through the camera manager.
// FUNCTION: SH3 0x00467270
void CPageMuseum::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        if (g_pGame->m_cameraManager) {
            g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0);
            g_pGame->m_sim->DrawMuseum();
            g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0);
            ((CMuseumCamera*)cam)->Flush();
        }
    }
}

// Unit type ranges (EUnitType): the out-of-line copies of SimData/SimExternalData.h's inlines
// (this TU emits them first; other TUs call these copies).  All five use the if-form here.
// FUNCTION: SH3 0x004672e0
bool IsSubmarineType(int type)
{
    if (type >= 100 && type <= 104)
        return true;
    return false;
}

// FUNCTION: SH3 0x00467300
bool IsSurfaceType(int type)
{
    if (type >= 0 && type <= 13)
        return true;
    return false;
}

// FUNCTION: SH3 0x00467320
bool IsAirType(int type)
{
    if (type >= 200 && type <= 203)
        return true;
    return false;
}

// FUNCTION: SH3 0x00467340
bool IsLandType(int type)
{
    if (type >= 300 && type <= 306)
        return true;
    return false;
}

// FUNCTION: SH3 0x00467360
bool IsOrdnanceType(int type)
{
    if (type >= 400 && type <= 408)
        return true;
    return false;
}

// Maps the selected category name to the unit list index: 0 for strings 0x59c (types 100..104,
// m_subs false) and 0x59d (types 0..13, m_subs true), 1 for 0x59b (200..203), 2 for 0x59e (300..306).
// FUNCTION: SH3 0x00467380
int CPageMuseum::GetCategory(int index)
{
    char name[20];
    STAB_DO(const char* nm = ListItem(m_categories, m_categories->m_sel); if (!nm) nm = ""; m_subs = false; if (!strcmpi(nm, g_MenuStrings.GetString(0x59b))) return 1; if (!strcmpi(nm, g_MenuStrings.GetString(0x59c))) { m_subs = false; return 0; } if (!strcmpi(nm, g_MenuStrings.GetString(0x59d))) { m_subs = true; return 0; } return strcmpi(nm, g_MenuStrings.GetString(0x59e)) ? 0 : 2) STAB_ORIG(strcpy(name, ListItem(m_categories, m_categories->m_sel)))   // SH3B-19: the item compared in place (a 20+ character translation overran name[20])
    m_subs = false;
    if (!strcmpi(name, g_MenuStrings.GetString(0x59b)))
        return 1;
    if (!strcmpi(name, g_MenuStrings.GetString(0x59c))) {
        m_subs = false;
        return 0;
    }
    if (!strcmpi(name, g_MenuStrings.GetString(0x59d))) {
        m_subs = true;
        return 0;
    }
    return strcmpi(name, g_MenuStrings.GetString(0x59e)) ? 0 : 2;
}

// The sides (nations) of the simulation's unit library, except "Environmental".
// FUNCTION: SH3 0x00467480 -- the original's lea edx,[eax*4] needs the count in an int local first (FITTED, codegen-recipes item 21)
void CPageMuseum::LoadSides()
{
    CMuseumSides* sides = SimI()->m_7e8;
    int n = sides->m_count; STAB_DO(if (m_sides) EngFree(m_sides)) m_sides = (SMuseumSide**)EngAlloc(n * sizeof(SMuseumSide*), 0, 0);   // SH3B-18: the previous visit's table freed
    for (int i = 0; i < sides->m_count; i++) {
        SMuseumSide* side = sides->m_items[i];
        if (strcmpi(side->m_name, "Environmental")) {
            m_sideList->AddItem(side->m_name);
            m_sides[m_nSides] = side;
            m_nSides++;
        }
    }
}

// The categories the side has units of (side lists [0] types 0..13 / 100..104, [1] 200..203,
// [2] 300..306); m_subs follows the first category added.
// FUNCTION: SH3 0x00467520
void CPageMuseum::FillCategories()
{
    bool subs = false;
    bool ships = false;
    bool ground = false;
    bool air = false;
    SMuseumList* list = &m_sides[m_curSide]->m_lists[0];
    for (int i = 0; i < list->m_count; i++) {
        int type = list->m_items[i]->m_type;
        if (type >= 0 && type <= 13 && !subs) {
            if (m_categories->m_numItems == 0)
                m_subs = true;
            m_categories->AddItemID(0x59d);
            subs = true;
        } else if (type >= 100 && type <= 104 && !ships) {
            if (m_categories->m_numItems == 0)
                m_subs = false;
            m_categories->AddItemID(0x59c);
            ships = true;
        }
    }
    list = &m_sides[m_curSide]->m_lists[1];
    for (int i = 0; i < list->m_count; i++) {
        int type = list->m_items[i]->m_type;
        if (type >= 200 && type <= 203 && !air) {
            if (m_categories->m_numItems == 0)
                m_subs = false;
            m_categories->AddItemID(0x59b);
            air = true;
        }
    }
    list = &m_sides[m_curSide]->m_lists[2];
    for (int i = 0; i < list->m_count; i++) {
        int type = list->m_items[i]->m_type;
        if (type >= 300 && type <= 306 && !ground) {
            if (m_categories->m_numItems == 0)
                m_subs = false;
            m_categories->AddItemID(0x59e);
            ground = true;
        }
    }
}

// Loads the description of the selected class: the unit's log file in the current language
// (0 English, 1 German, 2 French), key [MUSEUM] Text.
// FUNCTION: SH3 0x004676c0 -- each arm has its own copy of the lookup and load, as FillClasses (cl cross-jumps the tails)
void CPageMuseum::LoadDescription()
{
    char file[0x100];
    SMuseumList* list = &m_sides[m_curSide]->m_lists[m_category];
    for (int i = 0; i < list->m_count; i++) {
        switch (m_category) {
        case 0:
            if (list->m_items[i]->m_type >= 0 && list->m_items[i]->m_type <= 13 && m_subs) {
                if (!strcmpi(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type), ListItem(m_classes, m_classes->m_sel))) {
                    switch (GetLanguage(0)) {
                    case 0: sprintf(file, "%s_en.log", list->m_items[i]->m_1c->m_log); break;
                    case 1: sprintf(file, "%s_ge.log", list->m_items[i]->m_1c->m_log); break;
                    case 2: sprintf(file, "%s_fr.log", list->m_items[i]->m_1c->m_log); break; }
                    g_MuseumIni.Destroy(); g_MuseumIni.CreateIniData(file);
                }
            } else if (list->m_items[i]->m_type >= 100 && list->m_items[i]->m_type <= 104 && !m_subs) {
                if (!strcmpi(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type), ListItem(m_classes, m_classes->m_sel))) {
                    switch (GetLanguage(0)) {
                    case 0: sprintf(file, "%s_en.log", list->m_items[i]->m_1c->m_log); break;
                    case 1: sprintf(file, "%s_ge.log", list->m_items[i]->m_1c->m_log); break;
                    case 2: sprintf(file, "%s_fr.log", list->m_items[i]->m_1c->m_log); break; }
                    g_MuseumIni.Destroy(); g_MuseumIni.CreateIniData(file);
                }
            }
            break;
        case 1:
            if (list->m_items[i]->m_type >= 200 && list->m_items[i]->m_type <= 203) {
                if (!strcmpi(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type), ListItem(m_classes, m_classes->m_sel))) {
                    switch (GetLanguage(0)) {
                    case 0: sprintf(file, "%s_en.log", list->m_items[i]->m_1c->m_log); break;
                    case 1: sprintf(file, "%s_ge.log", list->m_items[i]->m_1c->m_log); break;
                    case 2: sprintf(file, "%s_fr.log", list->m_items[i]->m_1c->m_log); break; }
                    g_MuseumIni.Destroy(); g_MuseumIni.CreateIniData(file);
                }
            }
            break;
        case 2:
            if (list->m_items[i]->m_type >= 300 && list->m_items[i]->m_type <= 306) {
                if (!strcmpi(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type), ListItem(m_classes, m_classes->m_sel))) {
                    switch (GetLanguage(0)) {
                    case 0: sprintf(file, "%s_en.log", list->m_items[i]->m_1c->m_log); break;
                    case 1: sprintf(file, "%s_ge.log", list->m_items[i]->m_1c->m_log); break;
                    case 2: sprintf(file, "%s_fr.log", list->m_items[i]->m_1c->m_log); break; }
                    g_MuseumIni.Destroy(); g_MuseumIni.CreateIniData(file);
                }
            } break;
        }
    }
    g_MuseumIni.GetPrivateProfileString("MUSEUM", "Text", "", m_desc, 0x5fff);
}

// Lists the classes (display names) of the selected side and category; the first is the unit shown.
// FUNCTION: SH3 0x00467900 -- case 0 is an if/else-if with its own copy of the body per arm (cl cross-jumps only the AddItem tail)
void CPageMuseum::FillClasses()
{
    SMuseumList* list = &m_sides[m_curSide]->m_lists[m_category];
    for (int i = 0; i < list->m_count; i++) {
        switch (m_category) {
        case 0:
            if (list->m_items[i]->m_type >= 0 && list->m_items[i]->m_type <= 13 && m_subs) {
                if (m_classes->m_numItems == 0) m_unit = i;
                m_classes->AddItem(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type));
            } else if (list->m_items[i]->m_type >= 100 && list->m_items[i]->m_type <= 104 && !m_subs) {
                if (m_classes->m_numItems == 0) m_unit = i;
                m_classes->AddItem(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type)); }
            break;
        case 1:
            if (list->m_items[i]->m_type >= 200 && list->m_items[i]->m_type <= 203) {
                if (m_classes->m_numItems == 0)
                    m_unit = i;
                m_classes->AddItem(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type));
            }
            break;
        case 2:
            if (list->m_items[i]->m_type >= 300 && list->m_items[i]->m_type <= 306) {
                if (m_classes->m_numItems == 0)
                    m_unit = i;
                m_classes->AddItem(GetDisplayName(list->m_items[i]->m_name, (EUnitType)list->m_items[i]->m_type));
            }
            break;
        }
    }
}

// Finds the unit index (m_unit) of the class selected in the list.
// FUNCTION: SH3 0x00467a70 -- case 0 as an if/else-if with a body per arm, as FillClasses (the list/index registers follow)
void CPageMuseum::SelectClass()
{
    SMuseumList* list = &m_sides[m_curSide]->m_lists[m_category];
    int n = 0;
    for (int i = 0; i < list->m_count; i++) {
        switch (m_category) {
        case 0:
            if (list->m_items[i]->m_type >= 0 && list->m_items[i]->m_type <= 13 && m_subs) {
                if (m_classes->m_sel == n) m_unit = i;
                n++;
            } else if (list->m_items[i]->m_type >= 100 && list->m_items[i]->m_type <= 104 && !m_subs) {
                if (m_classes->m_sel == n) m_unit = i;
                n++; }
            break;
        case 1:
            if (list->m_items[i]->m_type >= 200 && list->m_items[i]->m_type <= 203) {
                if (m_classes->m_sel == n)
                    m_unit = i;
                n++;
            }
            break;
        case 2:
            if (list->m_items[i]->m_type >= 300 && list->m_items[i]->m_type <= 306) {
                if (m_classes->m_sel == n)
                    m_unit = i;
                n++;
            }
            break;
        }
    }
}

// ---- SimData.dll views for ShowUnit (SimData.h is not included here, see PagesI_ext.h; called
// through the 0x4d67xx thunks, so plain declarations)
class CPlatform {
public:
    char _pad_0[8];
    char* m_szClassName;                // +0x08
    long m_eType;                       // +0x0c
    char* m_szFile;                     // +0x10
    float m_fMaxSpeed;                  // +0x14
};
class CUnit;
class CPlatformsLibrary {
public:
    CPlatform* FindPlatform(char* name, EUnitType type);       // 0x4d6754
    CPlatform* FindPlatform(CUnit* unit);                       // 0x4d674e
};
class CMission {
public:
    void AddUnit(CUnit* unit);                                  // 0x4d6742
};
struct SWaypointMU {
    char _pad_0[0x18];
    float m_alt;                        // +0x18
};
class CUnit {                           // SimData.h CUnit (0xc8 bytes), the fields ShowUnit sets
public:
    CUnit(CUnit* src);                                          // 0x4d6748
    char _pad_0[0x18];
    float m_alt;                        // +0x18  (CMapPos)
    char _pad_1c[0x28 - 0x1c];
    SWaypointMU** m_waypoints;          // +0x28
    int m_nWaypoints;                   // +0x2c
    char _pad_30[0x4c - 0x30];
    long m_eType;                       // +0x4c
    char* m_pszCountry;                 // +0x50
    char* m_pszClass;                   // +0x54
    char _pad_58[0x60 - 0x58];
    long m_nCommander;                  // +0x60
    char _pad_64[0x6c - 0x64];
    long m_nDate;                       // +0x6c
    char _pad_70[0x7c - 0x70];
    float m_fSpeed;                     // +0x7c
    char _pad_80[0xb6 - 0x80];
    bool m_bPersistent;                 // +0xb6
    char _pad_b7[0xbc - 0xb7];
    sRefTarget* m_pObject;              // +0xbc
    char _pad_c0[0xc8 - 0xc0];
};
// The mission's unit sink (Mission/MisUnitsConfig.h CMisUnitsConfig virtuals; slot 11).
struct IMuseumUnitSink {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual void ResetUnitObject(CUnit* unit);                  // slot 11 (+0x2c) 0x4ba4d0
};
bool SendCommand(int cmd, int a, int b, int c);                 // 0x50fa20 (sh3commands)

// simdata\SimExternalData.h's inline StrDup (its EngAlloc __FILE__/__LINE__, line 112).
inline char* StrDupMU(char const* s)
{
    if (!s)
        return 0;
    char* p = (char*)EngAlloc(strlen(s) + 1, "e:\\ubi_projects\\silenthunter_root\\silenthunter3\\src\\simdata\\SimExternalData.h", 112);
    strcpy(p, s);
    return p;
}

inline bool IsSeaMU(int t) { if (t >= 0 && t <= 105) return true; return false; }
inline bool IsAirMU(int t) { if (t >= 200 && t <= 203) return true; return false; }
inline bool IsLandMU(int t) { if (t >= 300 && t <= 306) return true; return false; }
inline bool IsOrdMU(int t) { if (t >= 400 && t <= 408) return true; return false; } inline sRuntimeInstance* FindGameObjectMU(unsigned id) { return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL; }   // FITTED: PagesI_ext.h's FindGameObjectI is `static inline` and leaves a local COMDAT in the object span (codegen-recipes item 95)

// Shows the selected unit: replaces the unit on display by a copy of a template unit of the
// mission (ship/submarine or aircraft), set up for the selected class and year, then steps it.
// FUNCTION: SH3 0x00467b40
void CPageMuseum::ShowUnit()
{
    CMuseumSides* lib = SimI()->m_7e8;
    SMuseumSide* side = m_sides[m_curSide]; STAB_RET(m_unit < 0 || m_unit >= side->m_lists[m_category].m_count)   // SH3B-16: a side without units in the selected list
    SMuseumUnit* unit = side->m_lists[m_category].m_items[m_unit];
    int date = atoi(ListItem(m_yearList, m_yearList->m_sel)) * 10000 + 601;
    CPlatformsLibrary* platforms = (CPlatformsLibrary*)((char*)lib + 0x40);
    CPlatform* plat = platforms->FindPlatform(unit->m_name, (EUnitType)unit->m_type);
    CMisUnitsConfig* cfg = SimI()->m_7ec;
    int i;
    for (i = 0; i < SimI()->m_7e4->m_count; i++) {
        CUnit* u = (CUnit*)SimI()->m_7e4->m_items[i];
        platforms->FindPlatform(u);
        if (!u->m_nCommander && u->m_bPersistent == true) {
            CUnit* x = (CUnit*)SimI()->m_7e4->m_items[i];
            if (x)
                ((IMuseumUnitSink*)cfg)->ResetUnitObject(x);
            break;
        }
    }
    STAB_RET(!plat) int t = plat->m_eType;   // SH3B-17: platform not found
    if (IsOrdMU(t))
        return;
    CUnit* air = NULL;
    CUnit* sea = NULL;
    for (i = 0; i < SimI()->m_7e4->m_count; i++) {
        CUnit* u = (CUnit*)SimI()->m_7e4->m_items[i];
        if (u->m_nCommander)
            continue;
        if (IsSeaMU(u->m_eType) || IsAirMU(u->m_eType))
            sea = u;
        else if (IsLandMU(u->m_eType))
            air = u;
    }
    CUnit* nu;
    if (IsSeaMU(t) || IsAirMU(t)) {
        STAB_RET(!sea) nu = new CUnit(sea);   // SH3B-17: no sea/air template unit in Museum.mis
    } else if (IsLandMU(t)) {
        STAB_RET(!air) nu = new CUnit(air);   // SH3B-17: no land template unit
    } else
        return;
    if (!nu)
        return;
    ((CMission*)SimI()->m_7e4)->AddUnit(nu);
    EngFree(nu->m_pszClass);
    nu->m_pszClass = StrDupMU(unit->m_name);
    EngFree(nu->m_pszCountry);
    nu->m_pszCountry = StrDupMU(side->m_name);
    nu->m_eType = unit->m_type;
    nu->m_fSpeed = plat->m_fMaxSpeed * 0.4f;
    nu->m_nDate = date;
    float alt = 0;
    if (IsLandMU(nu->m_eType)) {
        nu->m_fSpeed = plat->m_fMaxSpeed;
        alt = 130.0f;
    } else if (IsSeaMU(nu->m_eType)) {
        alt = 0;
    } else if (IsAirMU(nu->m_eType)) {
        alt = -40.0f;
    }
    nu->m_alt = alt;
    for (int k = 0; k < nu->m_nWaypoints; k++)
        nu->m_waypoints[k]->m_alt = alt;
    cfg->SetupUnit(nu);
    SendCommand(0x44, (int)nu->m_pObject, 0, 0);
    if (g_pGame->m_panel && g_pGame->m_panel->m_visible)
        ((sRefTarget*)g_pGame->m_panel)->Action(0.016666668f);
    g_pGame->m_sim->Action(0.016666668f);
    for (int n = 100; n; n--)
        nu->m_pObject->Action(0.016666668f);
}

// Loads the museum scene behind a loading page: campaign 0, version 0, year 1939 for the boat
// setup, the museum scene, the game's camera manager and a contacts manager.
// FUNCTION: SH3 0x00467f30
void CPageMuseum::Setup3DView()
{
    CLoadingPage* loading = new CLoadingPage(g_pGame, "Page loading");
    if (loading)
        loading->Start(g_LastMission);
    g_CampaignMode = 0;
    g_subVersion = 0;
    g_startYear = 1939;
    SetCampaignDate(0);
    g_pGame->m_sim->LoadMuseumScene();
    GameI()->GetObj40000000_40c4b0();
    if (g_pGame->m_sound)
        g_pGame->m_sound->Action(0);
    g_pGame->m_sim->Action(0);
    ResetCampaignState();
    GameI()->GetObj01000000_411190();
    g_pGame->CreateCameraManager();
    g_pGame->ReturnToGame("Museum");
    new CContactsManager((sRuntimeInstance**)((char*)g_pGame->m_sim + 0x24), (SOwner*)((char*)g_pGame->m_sim + 0x82c), g_pGame->m_platforms);
    if (loading) {
        loading->Finish();
        delete loading;
    }
}

// Years from the unit's date (yyyymmdd, at least 1939) to 1945.
// FUNCTION: SH3 0x00468060
void CPageMuseum::FillYears()
{
    STAB_RET(m_unit < 0 || m_unit >= m_sides[m_curSide]->m_lists[m_category].m_count) int year = m_sides[m_curSide]->m_lists[m_category].m_items[m_unit]->m_date / 10000;   // SH3B-16
    if (year < 1939)
        year = 1939;
    for (int i = 0; year <= 1945; year++, i++) {
        sprintf(m_yearText[i], "%d", year);
        m_yearList->AddItem(m_yearText[i]);
    }
}

// Opening the museum: hides the menu background, loads the scene, fills the lists for the first
// side and releases every scene unit except the one on display.
// FUNCTION: SH3 0x004680f0
void CPageMuseum::ResetAlpha()
{
    int* s = SimI()->m_7ec->m_2c18;
    s[3] = 0;
    s[0] = 1;
    s[2] = 0;
    s[1] = 0;
    if (g_MenuEventSink)
        g_MenuEventSink->Message(1000, 0, 0);
    (*(MenuItem**)((char*)FindGameObjectMU(0x62000000) + 0x108))->m_state = 0;
    m_backHighlight->m_state = 0;
    ShowGamePage(0xf0000000, false, 0);
    ShowGamePage(0x60000000, false, 0);
    ShowGamePage(0x62000000, false, 0);
    Setup3DView();
    CMuseumSim::CLibrary* lib = SimI()->m_7f8;
    if (lib) {
        sRuntimeInstance* o = lib->m_a0->FindByID(0, 0x3b180ecd, 3);
        if (o)
            *((bool*)o + 0x3c) = false;
    }
    LoadSides();
    m_curSide = 0;
    FillCategories();
    FillClasses();
    FillYears();
    LoadDescription();
    for (int i = 0; i < SimI()->m_7e4->m_count; i++) {
        CMuseumUnitState* u = SimI()->m_7e4->m_items[i];
        if (u->m_60 != 1) {
            SimI()->m_7ec->ReleaseUnit((CUnit*)u);
            u->m_48 = false;
        }
    }
    MenuItem* view = FindByID(0xc000009, NULL, false);
    if (view)
        view->m_tint[3] = 0;
    ShowUnit();
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// The system mouse cursor is shown only while it is over the 3D view.
// FUNCTION: SH3 0x00468280
void CPageMuseum::UpdateCursor()
{
    if (g_MenuInput.HasEvent(0)) {
        MenuItem* view = FindByID(0xc000009, NULL, false);
        if (view && view->m_state) {
            if (g_MenuInput.IsSystemCursorVisible()) {
                g_MenuInput.ShowSystemCursor(false);
                return;
            }
            float x, y;
            view->GetAbsPos(&x, &y);
            float mx = (float)g_MenuInput.m_mouseX;
            float my = (float)g_MenuInput.m_mouseY;
            if (x <= mx && mx <= x + view->m_w && y - view->m_h <= my && my <= y)
                g_MenuInput.ShowSystemCursor(true);
        }
    }
}

// FUNCTION: SH3 0x00468360
CPageMuseum::~CPageMuseum()
{
    if (m_sides)
        EngFree(m_sides);
    if (CSubTargeting* p = m_scene)    // FITTED: the `delete m_scene` spelled out (same code); a delete-expression makes c1xx generate ??_GCSubTargeting after this IL, deferring the dtor past Action
        p->CSubTargeting::~CSubTargeting(), operator delete(p);
    m_scene = NULL;
}

// FUNCTION: SH3 0x004683c0 -- every handled case breaks to the one MenuGroup::Message return
int CPageMuseum::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Museum", msg, id, p);
    switch (msg) {
    case 0xaaaa000e:                    // selection changed
        switch (id) {
        case 0xc000006:
            m_curSide = m_sideList->m_sel;
            m_category = 0;
            m_unit = 0;
            m_categories->Clear();
            m_classes->Clear();
            m_yearList->Clear();
            FillCategories();
            FillClasses();
            FillYears();
            LoadDescription();
            ShowUnit();
            break;
        case 0xc000001:
            m_category = GetCategory(m_categories->m_sel);
            m_unit = 0;
            m_classes->Clear();
            m_yearList->Clear();
            FillClasses();
            FillYears();
            LoadDescription();
            ShowUnit();
            break;
        case 0xc00000a:
            SelectClass();
            m_yearList->Clear();
            FillYears();
            LoadDescription();
            ShowUnit();
            break;
        case 0xc000003:
            ShowUnit();
            break;
        }
        break;
    case 0xaaaa0004:                    // BUTTON_RELEASED
        if (id == 0xc00001c) {
            Open(0x63000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0xc00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            break;
        } else if (id - 0xc000020 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// The museum scene runs its own simulation step every frame.
// FUNCTION: SH3 0x00468610
void CPageMuseum::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1) {
        GetTimeComprManager()->vf11();
        g_pGame->m_sim->Action(dt);
        UpdateCursor();
    }
}

// FUNCTION: SH3 0x00468650 CPageMuseum::`scalar deleting destructor'
