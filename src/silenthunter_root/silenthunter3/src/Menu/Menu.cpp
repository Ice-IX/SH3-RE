// Menu.cpp -- sh3.exe 0x4ad500-0x4ae04f (TU boundaries: Menu/TU_MAP.md).
// CMenu (g_pMenu): the binding of game commands (sh3commands ids) to the menu buttons of the
// in-game command bar, read from the "Commands" section of the menu cfg, and the per-frame
// colouring of those buttons by game state (CMenu::Update).  Also the lookups other code uses:
// which command a menu item sends, which menu page a command opens, which command "goes back".
// Every function here has a complete body (MenuStub.h is still included, unused).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "menucontrols.h"     // ../Menubase/ via /I
#include "MenuStub.h"

// sh3commands (SH3Commands.cpp); same declarations as SH3/_pending_game_decls.h.
class SH3Commands {
public:
    static const char* GetCommandName(int cmd);             // 0x50f2f0
    static int GetCommandID(const char* name);              // 0x50f1c0
};

extern void* g_p5449ac;                                     // 0x5449ac (Game.cpp) colour table

// ---- views used by CMenu::Update (owners: SH3/Game.h, SH3/GameShared.h, game/, Mission/)
class CGame;
extern CGame* g_pGame;                                      // 0x5449b0 (Game.cpp)
extern int g_gameMode;                                      // 0x5fd914 (gameinfo.cpp)
struct sUnitContact;
extern sUnitContact* g_pSourceContact;                      // 0x5547ec (MisSelection.cpp)
class CGameInfo {                                           // SH3/GameShared.h (CCareer)
public:
    bool IsFlagSet46a();                                    // 0x4e4180 (gameinfo.h: int; every caller tests al, bool requested)
    bool HasPendingFlags();                                 // 0x4e41a0 (gameinfo.h: int; every caller tests al, bool requested)
    char _pad_000[0x1da484];
    bool m_1da484;                                          // +0x1da484
    char _pad_1da485[0x1fea5c - 0x1da485];
    bool m_1fea5c;                                          // +0x1fea5c
};
struct SOfficerOrders { int m_00, m_04, m_08, m_0c, m_10; };
struct CAIOfficersSettings {                                // CGameSim+0x7f0 (SaveMsgs.cpp)
    char _pad_00[0x48];
    SOfficerOrders m_nav;           // +0x48
    SOfficerOrders m_weap;          // +0x5c
    char _pad_70[0x100 - 0x70];
    int m_100;                      // +0x100
    char _pad_104[0x110 - 0x104];
    int m_110;                      // +0x110
};
class CGameSim {                                            // SH3/GameShared.h
public:
    bool IsInRange(sObject *obj, bool career);              // 0x4d7670
    char _pad_000[0x7f0];
    CAIOfficersSettings *m_7f0;                             // +0x7f0
    char _pad_7f4[0x83c - 0x7f4];
    CGameInfo *m_career;                                    // +0x83c
};
int GetPlayerContactPlatform();                             // 0x4b27e0 (MisContacts.cpp)
class CRadioReports {
public:
    bool HasPendingReport();                                // 0x491a00
};
struct CMenuGameV {                                         // CGame (SH3/Game.h)
    char _pad_000[0xd8];
    CGameSim *m_sim;                                        // +0xd8
    char _pad_0dc[0xec - 0xdc];
    CRadioReports *m_ec;                                    // +0xec
};
#define GAME ((CMenuGameV *)g_pGame)
class CWeaponStations {                                     // Mission/MisFight.h
public:
    bool IsSelectedWeaponManned();                          // 0x4c04a0
    bool IsSelectedWeaponEnabled();                         // 0x4c0680 (MisFight.cpp; the caller tests al)
};
class CGunTargeting {                                       // Mission/MisUnitsConfig.h
public:
    bool IsAAGunManned();                                   // 0x4bc030 (MisUnitsConfig.cpp; the caller tests al)
    bool IsGunManned();                                     // 0x4bc060 (MisUnitsConfig.cpp; the caller tests al)
};
struct CSubTargeting {                                      // Mission/MisContacts.cpp
    char _pad_00[0x20];
    CGunTargeting *m_pGuns;                                 // +0x20
    CWeaponStations *m_pStations;                           // +0x24
    void *GetSelectionB();                                  // 0x4b4110
};
extern CSubTargeting *g_pSubWeapon;                         // 0x5546c4 (MisContacts.cpp)
struct SMenuLink { char _pad_00[4]; void *m_04; };
struct SMenuCount { char _pad_00[0xb0]; int m_b0; };
struct SMenuRatio { char _pad_00[0xb4]; float m_b4; };
struct SMenuSubV {                                          // the player sub (CSubTargeting::GetSelectionB)
    char _pad_000[0x300];
    char m_300[0x20];                                       // +0x300
    SMenuLink *m_320;                                       // +0x320
    char _pad_324[0x390 - 0x324];
    int m_390;                                              // +0x390
    int m_394;                                              // +0x394
    char _pad_398[0x47c - 0x398];
    float m_47c;                                            // +0x47c
    float m_480;                                            // +0x480
    char _pad_484[0x498 - 0x484];
    SMenuCount *m_498;                                      // +0x498
    char _pad_49c[0x4b4 - 0x49c];
    SMenuRatio *m_4b4;                                      // +0x4b4
};
// GameplaySettings / GetGameplaySettings: Utils/GameplaySettings.h (jmp thunk)

#define MENU_CMD_COUNT  0x12b
#define MENU_PAGE_COUNT 0x84

struct CMenuCmdPage {
    unsigned int page;
    int param;
};

// The menu command bindings (Commands section of the menu cfg).  Same decorated names as
// sh3commands/InOutCmd/MenuCmd_decls.h.
class CMenu
{
public:
    CMenu(CIniFile *ini);      // 0x4ae030
    ~CMenu();                  // 0x4ad500 (non-virtual)
    void Update();             // 0x4ad920

    void Init(CIniFile *ini);
    void SetCommandColor(int cmd, int color);
    void SetCommandsColor(int *cmds, int n, int color, int active, int activeColor);

    unsigned int m_cmdItem[MENU_CMD_COUNT];       // +0x000 menu item id of each command ("MnID")
    MenuControl *m_items[MENU_CMD_COUNT];         // +0x4ac the bound controls (found on the first Update)
    int m_goBack[MENU_CMD_COUNT];                 // +0x958 command that returns from this one ("GoBack")
    bool m_bound;                                 // +0xe04 m_items has been resolved
    CMenuCmdPage m_pages[MENU_PAGE_COUNT];        // +0xe08 page id + parameter a command opens ("Page", only commands < 0x84)
};

CMenu *g_pMenu;                                    // 0x554534

// FUNCTION: SH3 0x004ad500
CMenu::~CMenu()
{
    g_pMenu = 0;
}

// Reads [Commands] CommandsNb and the sections Cmd0..CmdN-1: Name (command name), MnID (hex menu item
// id), Page ("0xPAGE,param") and GoBack (command name).  Misconfigurations are reported through
// WriteMessage and skipped.
// FUNCTION: SH3 0x004ad510
void CMenu::Init(CIniFile *ini)
{
    char key[32];
    char msg[256];

    memset(m_cmdItem, 0, sizeof(m_cmdItem));
    memset(m_items, 0, sizeof(m_items));
    memset(m_goBack, 0, sizeof(m_goBack));
    memset(m_pages, 0, sizeof(m_pages));
    int n = ini->GetPrivateProfileInt("Commands", "CommandsNb", 0);
    for (int i = 0; i < n; i++) {
        sprintf(key, "Cmd%d", i);
        int cmd = SH3Commands::GetCommandID(ini->GetPrivateProfileStringPtr(key, "Name", "")) & 0xffff;
        unsigned int val = 0;
        if (!cmd)
            continue;
        val = 0;   // set again in front of each read (sh3.exe stores 0 twice through eax, 0x4ad5cc / 0x4ad5dd)
        char *s = ini->GetPrivateProfileStringPtr(key, "MnID", "");
        if (sscanf(s, "0x%X", &val))
            m_cmdItem[cmd] = val;
        val = 0;
        char *p = ini->GetPrivateProfileStringPtr(key, "Page", "");
        if (sscanf(p, "0x%X", &val)) {
            if ((unsigned int)cmd < MENU_PAGE_COUNT) {
                m_pages[cmd].page = val;
                while (*p && *p++ != ',')
                    ;
                m_pages[cmd].param = atoi(p);
            } else if (val) {
                sprintf(msg, "Command <%s> should not have a menu page!", SH3Commands::GetCommandName(cmd));
                if (WriteMessage)
                    WriteMessage(msg);
            }
        }
        val = 0;
        p = ini->GetPrivateProfileStringPtr(key, "GoBack", "");
        val = SH3Commands::GetCommandID(p);
        if (val) {
            if ((unsigned int)cmd < MENU_CMD_COUNT) {
                m_goBack[cmd] = val;
                continue;
            }
            sprintf(msg, "GoBack for <%s> command will be ignored!!", SH3Commands::GetCommandName(cmd));
            if (WriteMessage)       // the message is written out in this arm too (c2 merges the two copies
                WriteMessage(msg);  // after the registers are chosen: sprintf keeps ebx, the scratch picks are sh3.exe's)
            continue;
        } else {
            if (!*p)
                continue;
            sprintf(msg, "GoBack not found: <%s> at command <%s>!", p, SH3Commands::GetCommandName(cmd));
        }
        if (WriteMessage)
            WriteMessage(msg);
    }
}

// The command bound to a menu item id, 0 if none.
// FUNCTION: SH3 0x004ad770
int GetItemCommand(unsigned int itemID)
{
    if (!g_pMenu || !itemID)
        return 0;
    for (unsigned int i = 0; i < MENU_CMD_COUNT; i++)
        if (g_pMenu->m_cmdItem[i] == itemID)
            return i;
    return 0;
}

// The menu page a command opens (and its parameter).  The `&m_pages[cmd]' test is always true, so
// the error message is dead code (kept: it is in sh3.exe).
// FUNCTION: SH3 0x004ad7a0
unsigned int GetPageOfCommand(int cmd, int *param)
{
    char msg[256];
    if (g_pMenu && (unsigned int)cmd < MENU_PAGE_COUNT) {
        if (&g_pMenu->m_pages[cmd]) {
            *param = g_pMenu->m_pages[cmd].param;
            return g_pMenu->m_pages[cmd].page;
        }
        if (WriteMessage) {
            sprintf(msg, "Command <%s> doesn't have a menu page!", SH3Commands::GetCommandName(cmd));
            WriteMessage(msg);
        }
    }
    return 0;
}

// The "GoBack" command of a command (used to return from a station/camera to the previous one).
// FUNCTION: SH3 0x004ad830
int GetPrevCameraCommand(int cmd)
{
    if (g_pMenu && (unsigned int)cmd < MENU_CMD_COUNT) {
        int prev = g_pMenu->m_goBack[cmd];
        if (prev)
            return prev;
    }
    return 0;
}

// Colours a command's button from the game colour table (index 0 = unavailable, 1 = available,
// 3 = active/selected, as used by Update), keeping its alpha.  The index is also stored as the
// control's focusable flag, so an unavailable button cannot be clicked.
// FUNCTION: SH3 0x004ad860
void CMenu::SetCommandColor(int cmd, int color)
{
    MenuControl *item = m_items[cmd];
    if (item) {
        item->m_focusable = color;
        float alpha = item->m_tint[3];
        ColorToQuat(((unsigned int *)g_p5449ac)[color], *(Quat *)item->m_tint, true);
        item->m_tint[3] = alpha;
    }
}

// A group of mutually exclusive buttons: entry `active' gets activeColor, the others color.
// FUNCTION: SH3 0x004ad8b0
void CMenu::SetCommandsColor(int *cmds, int n, int color, int active, int activeColor)
{
    for (int i = 0; i < n; i++)
        SetCommandColor(cmds[i], i == active ? activeColor : color);
}

// Per frame (not in game mode 3): the first call binds the buttons; later calls recolour them from the
// player sub's state: emergency surface, decoys, propulsion / snorkel / silent running, the deck gun and
// flak gun standing orders (each group only while its career flag allows it and no contact is in
// range), the man-the-guns buttons, the weapons officer's identify / solution (off when gameplay
// switch 16 is set or no contact is selected), contact / patrol report, radar and hydrophone modes,
// range estimates and a few camera buttons.  The command ids are sh3commands' ECommand (Commands.h);
// the names are given next to each call.  Members of the sub/sim views are named by offset only.
// FUNCTION: SH3 0x004ad920
void CMenu::Update()
{
    CGameSim *sim = GAME->m_sim;
    if (g_gameMode == 3)
        return;
    if (!m_bound) {
        for (int i = 0; i < MENU_CMD_COUNT; i++) {
            unsigned int id = m_cmdItem[i];
            m_items[i] = 0;
            if (id) {
                MenuItem *it = ((MenuItem *)g_pGame)->FindByID(id, 0, true);
                if (it && it->IsKindOf(MCID_CONTROL))
                    m_items[i] = (MenuControl *)it;
            }
        }
        m_bound = true;
        return;
    }

    CSubTargeting *sub = g_pSubWeapon;
    SMenuSubV *own = (SMenuSubV *)sub->GetSelectionB();
    SetCommandColor(0xae, (sim->m_career->m_1da484 || own->m_480 / own->m_47c < 0.01f) ? 0 : 1);   // Emergency_surface: off below 1% of +0x47c
    SetCommandColor(0xac, (own->m_498 && own->m_498->m_b0 > 0) ? 1 : 0);   // Deploy_decoys: while decoys are left
    // Propulsion_standard / _recharge (0x87 / 0x88), Silent running on / off (0x8c / 0x8d),
    // Rise / Lower snorkel (0x89 / 0x8a: only with a snorkel, +0x4b4)

    int active = (own->m_390 == 2 || own->m_394 == 2) ? 1 : 0;
    int color = 1;
    if (own->m_320->m_04 != &own->m_300) {
        color = 0;
        active = 0;
    }
    {
        int cmds[] = { 0x87, 0x88 };
        SetCommandsColor(cmds, 2, color, active, 3);
    }
    {
        int cmds[] = { 0x8c, 0x8d };
        SetCommandsColor(cmds, 2, 1, !sim->m_career->m_1fea5c, 3);
    }

    active = -1;
    color = 0;
    int hiColor = 0;
    if (own->m_4b4) {
        color = 1;
        hiColor = 3;
        active = own->m_4b4->m_b4 == 1.0f ? 0 : 1;
    }
    {
        int cmds[] = { 0x89, 0x8a };
        SetCommandsColor(cmds, 2, color, active, hiColor);
    }

    // the officers orders: deck gun crew (CMD_DGuns_*: fire at will / hold fire, short / medium / long
    // range, aim at hull / weapons / waterline / command deck), then the flak crew (CMD_AAGuns_*)
    SOfficerOrders *orders = &sim->m_7f0->m_nav;
    int nav = 1;
    hiColor = 3;
    if (!sim->m_career->IsFlagSet46a() || sim->IsInRange((sObject *)GetPlayerContactPlatform(), false)) {
        hiColor = 0;
        nav = 0;
    }
    {
        int cmds[] = { 0xf6, 0xf7 };
        SetCommandsColor(cmds, 2, nav, orders->m_00, hiColor);
    }
    {
        int cmds[] = { 0xf8, 0xf9, 0xfa };
        SetCommandsColor(cmds, 3, nav, orders->m_04, hiColor);
    }
    {
        int cmds[] = { 0xfb, 0xfd, 0xfe, 0xfc };
        SetCommandsColor(cmds, 4, nav, orders->m_08, hiColor);
    }

    orders = &sim->m_7f0->m_weap;
    int weap = 1;
    hiColor = 3;
    if (!sim->m_career->HasPendingFlags() || sim->IsInRange((sObject *)GetPlayerContactPlatform(), false)) {
        hiColor = 0;
        weap = 0;
    }
    {
        int cmds[] = { 0x100, 0x101 };
        SetCommandsColor(cmds, 2, weap, orders->m_00, hiColor);
    }
    {
        int cmds[] = { 0x102, 0x103, 0x104 };
        SetCommandsColor(cmds, 3, weap, orders->m_04, hiColor);
    }
    {
        int cmds[] = { 0x105, 0x106, 0x107 };
        SetCommandsColor(cmds, 3, weap, orders->m_0c, hiColor);
    }
    {
        int cmds[] = { 0x108, 0x109 };
        SetCommandsColor(cmds, 2, weap, orders->m_10, hiColor);
    }
    SetCommandColor(0x10b, nav);                                // Man_the_deck_gun
    SetCommandColor(0x10c, weap);                               // Man_the_flak_gun
    SetCommandColor(0x10d, (nav == 1 && weap == 1) ? 1 : 0);    // Man_the_deck_and_flak_guns

    // WP_Identify_target / WP_Solution_to_target
    SetCommandColor(0xe9, (!GetGameplaySettings()->m_bSwitch[16] && g_pSourceContact) ? 1 : 0);
    SetCommandColor(0xea, (!GetGameplaySettings()->m_bSwitch[16] && g_pSourceContact) ? 1 : 0);

    int report = GAME->m_ec->HasPendingReport() ? 1 : 0;
    SetCommandColor(0x115, report);                             // Send_contact_report
    SetCommandColor(0x116, report);                             // Send_patrol_report

    // radar: one sweep / continuous sweep / turn off (0x117-0x119); the active mode is highlighted
    int c117, c118, c119;
    if (sub->m_pStations && sub->m_pStations->IsSelectedWeaponEnabled()) {
        c117 = 1;
        c118 = 1;
        c119 = 1;
        if (!sub->m_pStations->IsSelectedWeaponManned())
            c119 = 3;
        else if (sim->m_7f0->m_100 == 0x117)
            c117 = 3;
        else
            c118 = 3;
    } else {
        c117 = 0;
        c118 = 0;
        c119 = 0;
    }
    SetCommandColor(0x117, c117);
    SetCommandColor(0x118, c118);
    SetCommandColor(0x119, c119);

    // hydrophone: normal sweep / follow nearest sound contact / follow nearest warship (0x124-0x126),
    // then Estimate_range / Precise_range_to_contact (0x127 / 0x128)
    active = 0;
    color = 1;
    hiColor = 3;
    int cmds[] = { 0x124, 0x125, 0x126 };
    if (sub->m_pGuns && sub->m_pGuns->IsGunManned()) {
        for (unsigned int i = 1; i < 3; i++) {
            if (sim->m_7f0->m_110 == cmds[i]) {
                active = i;
                break;
            }
        }
    } else {
        hiColor = 0;
        color = 0;
    }
    SetCommandsColor(cmds, 3, color, active, hiColor);
    int aa = (sub->m_pGuns && sub->m_pGuns->IsAAGunManned()) ? 1 : 0;
    SetCommandColor(0x127, aa);
    SetCommandColor(0x128, aa);
    SetCommandColor(0x11, sim->m_career->m_1da484 != 0);                // Conning_deck_camera
    SetCommandColor(0x0a, GetGameplaySettings()->m_bSwitch[13] == 0);   // User_free_camera
    SetCommandColor(0x16, sim->m_career->m_1da484 ? nav : 0);           // Deckgun_camera
    SetCommandColor(0x1a, sim->m_career->m_1da484 ? weap : 0);          // Cycle_flak_cam
}

// FUNCTION: SH3 0x004ae030
CMenu::CMenu(CIniFile *ini)
{
    g_pMenu = this;
    Init(ini);
    m_bound = false;
}
