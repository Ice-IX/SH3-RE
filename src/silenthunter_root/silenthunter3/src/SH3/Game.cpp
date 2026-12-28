// Game.cpp -- CGame, the game's top-level menu-runtime object, and its helpers (sh3.exe).
// CGame is the root of the menu tree (every menu page is one of its children), owns the
// simulation front end (CGameSim), the command panel (SH3Commands), the sound and multiplayer
// runtime instances, and runs one frame per CGame::Update (called from Main.cpp's DoFrame).
// It also places the 3D crew figures at the DMY_Soclu_* dummies of the boat models (the
// "dummy slots" below) and registers every menu page class (the registry at the end).
// TU name reconstructed (no __FILE__ of its own; it includes ../Menubase/menuruntime.h
// and simdata\SimExternalData.h).  Code 0x402890-0x4093b1, see TU_MAP.md.
// Work in progress: functions not annotated below are not reconstructed yet, and the
// TU's own globals are still declared extern (their .bss/.data layout is pending).
#include <windows.h>
#include <conio.h>
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "../Utils/Utils.h"
#include "../FileManager/FileManager.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#include "_pending_game_decls.h"
#include "Timer.h"
#include "input.h"
#include "Game.h"
#include "MPMaster.h"
#include "../ModApi/ModHooks.h"   // the mod API events (MOD_API_STEP1_WORKPLAN.md WP2): empty macros unless SH3MOD_ENABLED
#include "MenuPages.h"
#include "../Stability/Stability.h"
#include "GameShared.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP7)
#include "../CommunityPatches/CPStieblerCmd.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_ENTER_GAME()
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_MENU_BEGIN(cam)
#define MOD_MENU_CURSOR(cam)
#define MOD_MENU_END(cam)
#define MOD_MENU_INI_PATH(path, w, h)       sprintf(path, "data/menu/menu_%d_%d.ini", w, h)
#endif
extern const char s_szMenuEditor[]; extern const char s_MenuTypeNames_51dca8[20][16];   // defined with the other section names below (the constructor group stands in front of them)
// The crew figure of a slot's model (id 0x78d85a4c): game/ConfigureMan.h CCrewFigure (SetLight 0x5003a0,
// DrawRank 0x5004d0, m_index).
#include "../game/ConfigureMan.h"
// The menu loader's SH3 controls: CMenuMovie (m_file), CMenuProgressBar (m_rgb, m_horizontal, m_dir, m_charText).
#include "Pages/MenuMovie.h"
#include "Pages/PageGame.h"     // CPageGame (m_pageGame)

// Equipment definitions (another TU, 0xe4 bytes each).
extern SCrewRec g_crew[];   // 0x5f6238
extern int g_CampaignMode;      // 0x5f603c
extern int g_subVersion;      // 0x5f6040

// Slot tables of this TU (layout pending).
extern CDummySlot g_SlotsCH_im[6];         // 0x5462b8
extern CDummySlot g_SlotsRA_cn[2];         // 0x546510
extern CDummySlot g_SlotsUZO12_p[12];     // 0x5465d8
extern CDummySlot g_SlotsUZO14[14];     // 0x546a88
// Dummy names and equipment types per slot (.data 0x53b2d8-0x53bbab; the names are ours).
// Each slot is a place where a 3D crew figure stands: a dummy node (DMY_Soclu_*) of a boat
// model, the figure attached to it, and a fixed crew record (g_TypesXX[i] indexes g_crew, the
// CREW_MEMBER_%d records: id -1 = nobody, head/face/uniform model indices, rank insignia).
// Three tables:
//   CH   the control room (6 places; the suffixes CH, N, WP, HF, HA, PM are the model's names),
//   RA   the radio room (RA radio operator, SN sonar/hydrophone operator),
//   UZO  the bridge and the upper deck: the UZO / watch officer place, four lookout places
//        (POS_NW/NE/SW/SE), the deck gun and flak crews.  Boat type 8 has 14 such places
//        (more flak positions), every other boat 12.
// The *R* name variants (DMY_Soclu_UZOR, POSR_..) are used instead when CGameSim::IsInRange
// is true for the player's platform; the figures then get the alternate uniform set (index 21)
// and the second binocular dummy.  What that condition means in game terms is not established.
char g_NamesCH[6][35] = {
    "DMY_Soclu_CH",
    "DMY_Soclu_N",
    "DMY_Soclu_WP",
    "DMY_Soclu_HF",
    "DMY_Soclu_HA",
    "DMY_Soclu_PM"
};
int g_TypesCH[6] = { 2, 3, 4, 30, 31, 32 };
char g_NamesRA[2][35] = {
    "DMY_Soclu_RA",
    "DMY_Soclu_SN"
};
int g_TypesRA[2] = { 29, 28 };
char g_NamesUZO12[12][35] = {
    "DMY_Soclu_UZO",
    "DMY_Soclu_POS_NW",
    "DMY_Soclu_POS_NE",
    "DMY_Soclu_POS_SW",
    "DMY_Soclu_POS_SE",
    "DMY_Soclu01_88mm_UDeck_Gun_High",
    "DMY_Soclu02_88mm_UDeck_Gun_High",
    "DMY_Soclu03_88mm_UDeck_Gun_High",
    "DMY_Soclu_20mmTwin_UFlak_High",
    "DMY_Soclu_20mmTwin_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High"
};
char g_NamesUZOR12[12][35] = {
    "DMY_Soclu_UZOR",
    "DMY_Soclu_POSR_NW",
    "DMY_Soclu_POSR_NE",
    "DMY_Soclu_POSR_SW",
    "DMY_Soclu_POSR_SE",
    "DMY_Soclu01_88mm_UDeck_Gun_High",
    "DMY_Soclu02_88mm_UDeck_Gun_High",
    "DMY_Soclu03_88mm_UDeck_Gun_High",
    "DMY_Soclu_20mmTwin_UFlak_High",
    "DMY_Soclu_20mmTwin_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High"
};
char g_NamesUZO14[14][35] = {
    "DMY_Soclu_UZO",
    "DMY_Soclu_POS_NW",
    "DMY_Soclu_POS_NE",
    "DMY_Soclu_POS_SW",
    "DMY_Soclu_POS_SE",
    "DMY_Soclu01_88mm_UDeck_Gun_High",
    "DMY_Soclu02_88mm_UDeck_Gun_High",
    "DMY_Soclu03_88mm_UDeck_Gun_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High"
};
char g_NamesUZOR14[14][35] = {
    "DMY_Soclu_UZOR",
    "DMY_Soclu_POSR_NW",
    "DMY_Soclu_POSR_NE",
    "DMY_Soclu_POSR_SW",
    "DMY_Soclu_POSR_SE",
    "DMY_Soclu01_88mm_UDeck_Gun_High",
    "DMY_Soclu02_88mm_UDeck_Gun_High",
    "DMY_Soclu03_88mm_UDeck_Gun_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High",
    "DMY_Soclu01_37mmM_UFlak_High",
    "DMY_Soclu02_37mmM_UFlak_High"
};
int g_TypesUZO12[12] = { 0, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23 };
int g_TypesUZO14[14] = { 0, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25 };

// .bss of this TU, in address order.  (The name suffixes _r3, ... are left over from reproducing
// the original layout.)
CMenuFontList* g_pMenuFonts;            // 0x544998
CPageMessage* g_pExitPrompt_r3;         // 0x54499c  the message box page
float g_frameTime_q5;                   // 0x5449a0  dt of the last CGame::Update
sRenderController* g_pOverlay_e2;       // 0x5449a4 full-screen overlay (exclusive while running)
bool g_b5449a8_y9;                      // 0x5449a8
bool g_bQuitGame;                       // 0x5449a9
void* g_cmdStateColors;                        // 0x5449ac
CGame* g_pGame;                         // 0x5449b0
bool g_bMenusFromIni;                          // 0x5449b4  the menus come from the menu ini
extern bool g_bSceneDirty;   // 0x566644 (game/scene_decls.h)
extern int g_gameMode;                    // 0x5fd914  game mode
bool IsPlayerHullAboveWater();                  // 0x43deb0 (bool: every caller tests al, e.g. 0x4045f1)

// From other TUs (names reconstructed).
extern CIniFile g_MainCfg;              // Main.cpp, 0x544698
extern int g_soundSMUnused;             // 0x5540a0 (Menu/SoundSM.cpp)
extern bool g_Music;                   // 0x541c5a
#include "../Mission/MisContacts.h"     // CContactsManager
#include "../Mission/PlatformsInfo.h"   // CPlatformsInfo
#include "../Mission/MisUnitsConfig.h"     // CMisUnitsConfig (CGameSim::m_units)
// CGame::m_targeting is the player's CSubTargeting (Mission/MisTargeting.cpp: 0x28 bytes, ctor 0x4b4bd0, dtor 0x4b4c20),
// declared in Pages/PagesG_ext.h (seen through MenuPages.h) with the station object at +0x24 whose font EnterGame sets.
void ReleaseRanks();                    // 0x500ba0 (game/ConfigureMan.cpp)
void SavePlayerSettings();              // 0x4e1270 (game/gameinfo.cpp)
// CRadioReports (ctor 0x490810; weather/radio reports): Menu/RadioReports.h, through MisUnitsConfig.h
void SetTextLanguage(int lang);         // 0x440cb0
bool InitRanks(const char* dir);        // 0x500a50 (game/ConfigureMan.cpp)
char* GetMenuString(int id);
extern bool g_bActivated;               // Main.cpp, 0x543c1a
void CALLBACK GameTimerProc(HWND hWnd, UINT msg, UINT_PTR id, DWORD time);   // 0x408c90
#include "../Stability/StateDump.h"   // [Debug] CommandLog
#include "../Menu/PageLoading.h"   // CPageLoadMenu: the page shown while the menus load (ctor 0x493670)

// Finds an object of the game's menu tree by ID (NULL without a game).
static inline sRuntimeInstance* FindGameObject(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// The sound list of the simulation, NULL if there is none.
static inline ISoundList* GetSoundList()
{
    sRuntimeClass* cls = sRuntimeClass::GetRuntimeClass("Sound.SoundList");
    return cls ? (ISoundList*)cls->CreateInstance(NULL, 0, 0) : NULL;
}

// CGame's constructor runs once, from WinMain after the first frame: it optionally starts the
// menu editor ([DEVELOPING] MenuEditor in main.cfg), loads the menu fonts, shows the loading
// page, creates the simulation (CGameSim), applies the text / voice / keyboard languages of
// main.cfg [SETTINGS], creates the command panel, the multiplayer master and the sound system,
// builds the menu tree (InitMenus) and caches the pages it uses directly (m_pageGame ..).
// Scalar deleting destructor, emitted with CGame's vtable by the constructor below:
// FUNCTION: SH3 0x004092a0 CGame::`scalar deleting destructor'

// FUNCTION: SH3 0x00408d50
CGame::CGame(unsigned width, unsigned height, HWND hWnd)
    : MenuItem(NULL, s_MenuTypeNames_51dca8[4], 0)   // the type name of a menu (sh3.exe reads 0x51dce8, the table's "Menu")
{
    g_pGame = this;
    g_soundSMUnused = 0;
    m_sound = NULL;
    m_pageGame = NULL;
    m_returnPage = 0x63000000;
    if (g_MainCfg.GetPrivateProfileYesNo("DEVELOPING", "MenuEditor", false)) {
        sRuntimeClass* editor = sRuntimeClass::GetRuntimeClass("MenuEdit");
        if (editor && MessageBoxA(hWnd, "Do you want to activate menu editor?", s_szMenuEditor,
                                  MB_YESNO | MB_ICONQUESTION) == IDYES)
            g_pOverlay_e2 = (sRenderController*)editor->CreateInstance(NULL, (uintptr_t)this, (uintptr_t)hWnd);
        if (g_pOverlay_e2)
            g_pOverlay_e2->running = false;
    }
    g_pMenuFonts = new CMenuFontList;
    LoadFonts(true);
    MenuItem* loading = new CPageLoadMenu(this, "Page Load Menu");
    Show(true, 0, true);
    m_label = sRuntimeClass::Create("Label", NULL, 0, 0);
    m_sim = new CGameSim(GetMenuString);
    m_width = width;
    m_height = height;
    m_hWnd = hWnd;
    m_timerId = 0;
    int lang = g_MainCfg.GetPrivateProfileInt("SETTINGS", "TextsLanguage", 0);
    SetLanguage(0, lang);
    SetTextLanguage(lang);
    SetLanguage(1, g_MainCfg.GetPrivateProfileInt("SETTINGS", "VoicesLanguage", 0));
    SetLanguage(2, g_MainCfg.GetPrivateProfileInt("SETTINGS", "KeybLanguage", 0));
    m_panel = new SH3Commands(0);
    m_panel->Assign(m_sim, 0, 0);
    m_multiplayer = sRuntimeClass::Create("Multiplayer.Master", NULL, (uintptr_t)m_sim, 0);
    m_sound = (sRefTarget*)sRuntimeClass::Create("SHSound", &m_sim->subObjects,
                                              (uintptr_t)m_sim, 0);
    if (m_sound) {
        m_sound->Message(2, (uintptr_t)&g_MainCfg, 0);
        m_sound->Message(-1, 0, 0);
        g_MenuEventSink = (sVirtual*)m_sound->Message(4, 0, 0);
    }
    InitMenus();
    MenuItem* page = (MenuItem*)FindGameObject(0xf0000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    page = (MenuItem*)FindGameObject(0x60000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    page = (MenuItem*)FindGameObject(0x62000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    ShowCursor(FALSE);
    g_MenuShowCursor_i4 = false;
    MenuPage* main = (MenuPage*)FindGameObject(0x63000000);
    if (main && main->IsKindOf(0x403))
        main->m_delay = 0.1f;
    m_escapeHeld = false;
    m_texEval = 0;
    m_targeting = 0;
    m_cameraManager = NULL;
    m_platforms = new CPlatformsInfo((CSimData*)m_sim->m_simData);
    m_radioReports = new CRadioReports;
    sCamera::EnableDepthTest(false);
    m_pageGame = FindGameObject(0x6b000000);
    m_pageMain = FindGameObject(0x63000000);
    m_page20 = FindGameObject(0x20000000);
    m_page54 = FindGameObject(0x54000000);
    m_barracks = (CPageBarracks*)FindGameObject(0x67000000);
    m_page31 = FindGameObject(0x31000000);
    m_page2a = (CPageStatus*)FindGameObject(0x2a000000);
    InitRanks("Data/Crew/Body/Body01");
    if (g_MenuEventSink) {
        g_MenuEventSink->Message(0xf2024d29, g_Music, 0);
        if (g_MenuEventSink && !g_pOverlay_e2)
            g_MenuEventSink->Message(1000, 0, 1);
    }
    delete loading;
    GetTimeComprManager()->AddListener((intptr_t)(IGamePause*)this);   // registers the pause interface
}

// End of a frame (WinMain's loop): presents the back buffer.  While the window is in the
// background a 16 ms Win32 timer (GameTimerProc) keeps the game updating; here it is pushed
// far into the future (100 s) so that it does not fire while frames run normally.  WinMain
// calls RequestQuit when this returns 2 (the engine's BufferSwap result).
// FUNCTION: SH3 0x004092c0
int CGame::Idle()
{
    if (!g_bActivated)
        StartTimer();
    int result = BufferSwap();
    if (m_timerId)
        SetTimer(m_hWnd, m_timerId, 100000, GameTimerProc);
    return result;
}

// WM_ACTIVATEAPP: the sound system is told when the game gets the focus back; losing the
// focus starts the background timer, getting it back stops it.
// FUNCTION: SH3 0x00409330
void CGame::Activate(bool active)
{
    if (active && m_sound)
        m_sound->Message(3, 0, 0);
    if (!active)
        StartTimer();
    else if (m_timerId) {
        KillTimer(m_hWnd, m_timerId);
        m_timerId = 0;
    }
}

// Shutdown (WM_CLOSE): saves the player settings and the academy results, the menu ini if the
// menu editor ran, and deletes everything the constructor created.
// FUNCTION: SH3 0x004083e0
CGame::~CGame()
{
    if (m_timerId)
        KillTimer(m_hWnd, m_timerId);
    GetTimeComprManager()->RemoveListener((intptr_t)(IGamePause*)this);
    if (m_sound)
        delete m_sound;
    m_sound = NULL;
    ReleaseRanks();
    DeleteAllSlotObjects();
    SavePlayerSettings();
    g_pGame->m_sim->m_gameInfo->SaveAcademyResults();
    if (g_pOverlay_e2) {
        delete g_pOverlay_e2;
        g_pOverlay_e2 = NULL;
        m_menuIni.SaveFile(false);
    }
    m_cameraManager = NULL;
    if (m_panel)
        delete m_panel;
    m_panel = NULL;
    if (m_targeting)
        delete m_targeting;
    m_targeting = NULL;
    if (m_platforms)
        delete m_platforms;
    m_platforms = NULL;
    if (m_radioReports)
        delete m_radioReports;
    m_radioReports = NULL;
    if (m_sim)
        delete m_sim;
    m_sim = NULL;
    if (m_label)
        delete m_label;
    m_label = NULL;
    m_multiplayer = NULL;
    delete g_pMenuFonts;
    g_pMenuFonts = NULL;
    g_MenuInput.ReleaseCursors();
    delete g_cmdStateColors;
    g_cmdStateColors = NULL;
}

// FUNCTION: SH3 0x00408590
MenuItem* CGame::CloneItem(MenuItem*)
{
    return 0;
}

// FUNCTION: SH3 0x004085a0
bool CGame::GetShowFrames()
{
    return g_MenuShowFrames_z0;
}

// FUNCTION: SH3 0x004085b0
void CGame::SetShowFrames(bool show)
{
    g_MenuShowFrames_z0 = show;
}

// FUNCTION: SH3 0x004085c0
void* CGame::GetCmdStateColors()
{
    return g_cmdStateColors;
}

// FUNCTION: SH3 0x00408620
inline bool CGame::IsKindOf(unsigned int id)
{
    return id == 0x404 || id == 0x400 || sRefTarget::IsKindOf(id);
}

// Loads the menus from the menu ini (0x4047b0); otherwise creates every registered page.
// FUNCTION: SH3 0x00408650
void CGame::InitMenus()
{
    if (LoadMenus()) {
        if (!g_pOverlay_e2)
            m_menuIni.Destroy();
        return;
    }
    if (!g_pOverlay_e2)
        m_menuIni.Destroy();
    for (CMenuRuntimeClass* cls = g_MenuFirstClass_f1; cls; cls = (CMenuRuntimeClass*)cls->next)
        cls->Create(this, NULL);
    g_pExitPrompt_r3 = (CPageMessage*)FindByID(0x10000000, NULL, false);
}

// While the game is in the background a timer keeps the simulation running.
inline void CGame::StartTimer()
{
    if (m_timerId)
        SetTimer(m_hWnd, m_timerId, 16, GameTimerProc);
    else
        m_timerId = SetTimer(m_hWnd, 1, 16, GameTimerProc);
}

// Switches from the menus into the 3D game: hides the background / foreground pages, places
// the crew figures, creates the player's targeting object (CSubTargeting), the camera manager
// and the contacts manager, enters the "Game" command context and tells every page (OnOpen).
// FUNCTION: SH3 0x004086c0
void CGame::EnterGame()
{
    MenuItem* page = (MenuItem*)FindGameObject(0xf0000000);
    if (page && page->IsKindOf(0x403))
        page->Refresh();
    page = (MenuItem*)FindGameObject(0x60000000);
    if (page && page->IsKindOf(0x403))
        page->Refresh();
    page = (MenuItem*)FindGameObject(0x62000000);
    if (page && page->IsKindOf(0x403))
        page->Refresh();
    CP_ENTER_GAME() SetupSlots(true);   // (community-patch build: Stiebler's per-mission reset, where ClearSlots runs)
    ((CGameInput*)sInput::Input)->ShowMouse(true, 0, 0);
    ShowCursor(FALSE);
    m_targeting = new CSubTargeting((sRefTarget*)m_sim, (sObject*)m_sim->m_player, m_sim->m_units, m_sim->m_terrain);
    if (g_pMenuFonts && m_targeting->m_pRadarStation)
        m_targeting->m_pRadarStation->m_pFont = (IRadarFont*)g_pMenuFonts->GetFont(15);   // the radar screen's font (RadarStation.h)
    CreateCameraManager();
    ReturnToGame("Game");
    new CContactsManager((sRuntimeInstance**)&m_sim->controllers, &m_sim->m_time, m_platforms);
    g_b5449a8_y9 = false;
    for (MenuItem* child = m_children; child; child = (MenuItem*)child->next)
        if (child->IsKindOf(0x402))
            ((MenuGroup*)child)->OnOpen();
}

// Back from the 3D game to the menus: the reverse of EnterGame (figures removed, panel hidden,
// camera manager and targeting released, every page told through OnClose); the page m_returnPage
// (default the main menu) is shown after a 0.1 s delay.
// FUNCTION: SH3 0x00408870
void CGame::LeaveGame()
{
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, g_gameMode, GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1)
    ((MenuItem*)m_pageGame)->Refresh();
    MenuItem* page = (MenuItem*)FindGameObject(0xf0000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    page = (MenuItem*)FindGameObject(0x60000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    page = (MenuItem*)FindGameObject(0x62000000);
    if (page && page->IsKindOf(0x403))
        page->ResetAlpha();
    MenuPage* back = (MenuPage*)FindGameObject(m_returnPage);
    if (back && back->IsKindOf(0x403))
        back->m_delay = 0.1f;
    DetachAllSlots();
    m_sim->m_gameInfo->ReleaseIDs();
    if (m_sound)
        m_sound->Message(1, 0, 0);
    SH3Commands::PopContext();
    if (m_panel && m_panel->running)
        m_panel->Stop();
    if (m_cameraManager)
        m_cameraManager->Release();
    m_cameraManager = NULL;
    delete m_targeting;
    m_targeting = NULL;
    sRuntimeInstance* obj = m_sim->FindSubObjectByID(0, 0x82347230, 0);
    if (obj)
        delete obj;
    g_b5449a8_y9 = false;
    for (MenuItem* child = m_children; child; child = (MenuItem*)child->next)
        if (child->IsKindOf(0x402))
            ((MenuGroup*)child)->OnClose();
}

// Runs one frame of the game: simulation, multiplayer, messages, and (if render) the menus.
// dt is the frame time in seconds (DoFrame clamps it to 1/6 s).  g_Timer's channel bits
// measure the phases (2: update, 4: render).  The multiplayer master runs 32 sub-steps of
// dt * time compression / 32 per frame.  Without `render` (background timer) nothing is drawn.
// FUNCTION: SH3 0x00408a40
void CGame::Update(float dt, bool render)
{
    g_Timer.Update(g_Timer.m_running | 2);
    g_frameTime_q5 = dt;
    if (m_sound)
        m_sound->Action(dt);
    Action(dt);
    if (m_multiplayer) {
        // 32 network sub-steps per frame
        float t = GetTimeCompr((E_TimeCompr)0x12) * dt * (1.0f / 32.0f);
        ((sRefTarget*)m_multiplayer)->Action(t);
        for (int i = 1; i < 32; i++)
            ((sRefTarget*)m_multiplayer)->Action(t);
    }
    MsgNet::GetDefaultMessenger()->Update();
    for (sMaterial* mat = sMaterial::globallist; mat; mat = (sMaterial*)mat->next) {
        mat->Action(dt);
        mat->used = false;
    }
    SH3MOD_EV_FRAME(dt, GetTimeCompr((E_TimeCompr)0x12), GetTimeCompr((E_TimeCompr)0x12) == GetTimeCompr((E_TimeCompr)0), g_bActivated)
    if (!render) {
        g_Timer.Update(g_Timer.m_running & ~2);
        return;
    }
    g_Timer.Update(g_Timer.m_running & ~2 | 4);
    m_texEval = Tex.Eval();
    Tex.InitEval();
    RenderMenus();
    g_Timer.Update(g_Timer.m_running & ~4);
    if (!g_pExitPrompt_r3 || !g_pExitPrompt_r3->m_running)
        HandleEscape();
}

// Brings every crew figure up to date with the current crew assignment (after the barracks
// page changed it); `keep` = true: the figures stay attached where they are.
// FUNCTION: SH3 0x00408b90
void CGame::LoadAllSlotModels()
{
    LoadSlotModels(6, g_SlotsCH_im, m_sim->m_controlRoom, g_NamesCH, 0, g_TypesCH, true);
    LoadSlotModels(2, g_SlotsRA_cn, m_sim->m_radioRoom, g_NamesRA, 1, g_TypesRA, true);
    if (m_sim->m_gameInfo->m_coningTower == 8)
        LoadSlotModels(14, g_SlotsUZO14, m_sim->m_player,
                       m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false) ? g_NamesUZOR14 : g_NamesUZO14, 0, g_TypesUZO14, true);
    else
        LoadSlotModels(12, g_SlotsUZO12_p, m_sim->m_player,
                       m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false) ? g_NamesUZOR12 : g_NamesUZO12, 0, g_TypesUZO12, true);
}

// Keeps the game running while the window is in the background.
// FUNCTION: SH3 0x00408c90
void CALLBACK GameTimerProc(HWND, UINT, UINT_PTR id, DWORD)
{
    if (g_bActivated || id != g_pGame->m_timerId)
        return;
    g_Timer.Update(0);
    float dt = g_Timer.GetSeconds(0);
    g_Timer.Reset();
    g_Timer.Update(1);
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;
    else if (dt > 1.0f / 6.0f)
        dt = 1.0f / 6.0f;
    g_pGame->Update(dt, false);
}

// FUNCTION: SH3 0x00402890
unsigned int CGame::GetClassID()
{
    return 0x404;
}

// FUNCTION: SH3 0x004028a0
sRuntimeInstance* GetGameObject(unsigned id)
{
    if (g_pGame)
        return g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0);
    return NULL;
}

// FUNCTION: SH3 0x004028c0
CMenuFontList* CGame::GetFonts()
{
    return g_pMenuFonts;
}

// Time compression helpers used by the pages.  E_TimeCompr 0x12 is the current setting
// and 0 the "stopped" entry, as far as the comparisons show.
// FUNCTION: SH3 0x004028d0
bool IsTimeStopped()
{
    return GetTimeCompr((E_TimeCompr)0x12) == GetTimeCompr((E_TimeCompr)0);
}

// FUNCTION: SH3 0x00402900
void NormalTimeCompression()
{
    if (SH3Commands::IsContextActive("Pause"))
        SH3Commands::PopContext();
    GetTimeComprManager()->DoCommand(1, 1.0f);
}

// FUNCTION: SH3 0x00402930
void PauseSounds()
{
    ISoundList* sounds = GetSoundList();
    if (sounds)
        sounds->Pause();
}

// Draws the menus (and the overlay) with the simulation's camera.
// FUNCTION: SH3 0x00402960
void CGame::RenderMenus()
{
    if (sCamera::activeCamera != &m_sim->m_camera)
        m_sim->m_camera.SetActive();
    if (CmdTraceOn()) {     // [Debug] CommandLog: the pages shown this frame
        char line[1024];
        int n = _snprintf(line, sizeof(line) - 1, "render overlay=%d cam=%d pages:", g_pOverlay_e2 ? (int)g_pOverlay_e2->running : -1,
                          m_cameraManager ? m_cameraManager->Query(0xce48e00a, 0, 0) : -9);
        for (MenuItem* c = m_children; c && n > 0 && n < (int)sizeof(line) - 40; c = (MenuItem*)c->next)
            if (c->m_state)
                n += _snprintf(line + n, sizeof(line) - 1 - n, " %08x/%d/%.2f/%.2f", c->ID[0], c->m_state, c->m_alpha, ((MenuPage*)c)->m_delay);
        line[sizeof(line) - 1] = 0;
        CmdLog("%s", line);
        sCamera* c = sCamera::camlist;
        if (c) {
            CmdLog("camera %p sim=%p active=%p view=%g,%g,%g,%g px=%d,%d,%d,%d near=%g far=%g sx=%g sy=%g asp=%g proj=%g,%g,%g,%g c=%g,%g pix=%g,%g",
                   c, &m_sim->m_camera, sCamera::activeCamera, c->viewLeft, c->viewTop, c->viewRight, c->viewBottom, c->viewportLeft,
                   c->viewportTop, c->viewportRight, c->viewportBottom, c->zNear, c->zFar, c->scaleX, c->scaleY, c->aspect, c->projX,
                   c->projY, c->projZ, c->projZOffset, c->centerX, c->centerY, c->pixelX, c->pixelY);
            CmdLog("camera planes %g,%g,%g,%g %g,%g,%g,%g %g,%g,%g,%g %g,%g,%g,%g %g,%g,%g,%g %g,%g,%g,%g pos=%g,%g,%g faces=%d objects=%d",
                   c->planes[0].x, c->planes[0].y, c->planes[0].z, c->planes[0].w, c->planes[1].x, c->planes[1].y, c->planes[1].z,
                   c->planes[1].w, c->planes[2].x, c->planes[2].y, c->planes[2].z, c->planes[2].w, c->planes[3].x, c->planes[3].y,
                   c->planes[3].z, c->planes[3].w, c->planes[4].x, c->planes[4].y, c->planes[4].z, c->planes[4].w, c->planes[5].x,
                   c->planes[5].y, c->planes[5].z, c->planes[5].w, c->world.t[0], c->world.t[1], c->world.t[2], sCamera::FrameFaces,
                   sCamera::FrameObjects);
        }
    }
    if (g_pOverlay_e2) {
        if (g_pOverlay_e2->running)
            m_sim->m_camera.ClearViewport(3, 0, 0);
        g_pOverlay_e2->BeforeRender(&m_sim->m_camera, NULL, false);
        if (g_pOverlay_e2->running)
            return;
    }
    MOD_MENU_BEGIN(&m_sim->m_camera) MenuItem::Draw(&m_sim->m_camera);   // (modernization build: the UI transform on the menu camera)
    if (m_sound)
        m_sound->Message(0, 0, 0);
    // the mods' HUD layer in the interface layout: the menu camera's UI mapping first, as for the cursor below (the
    // menus' own 3D views may have left it in screen space)
    if (SH3MOD_LISTENING(SH3EV_RENDER)) { MOD_MENU_CURSOR(&m_sim->m_camera) }
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, (int)m_width, (int)m_height)
    MOD_MENU_CURSOR(&m_sim->m_camera) g_MenuInput.DrawCursor(&m_sim->m_camera); MOD_MENU_END(&m_sim->m_camera)
    SH3MOD_EV_RENDER(SH3RL_TOP, m_sim->m_camera.viewportRight - m_sim->m_camera.viewportLeft, m_sim->m_camera.viewportBottom - m_sim->m_camera.viewportTop)
}

// Reads and clears the simulation's restart request (set when a mission/scene must be
// reloaded); WinMain skips the Idle/quit test of that frame.
// FUNCTION: SH3 0x00402a30
bool CGame::TakeRestartRequest()
{
    if (!m_sim)
        return false;
    bool requested = m_sim->m_bRestartRequested;
    m_sim->m_bRestartRequested = false;
    return requested;
}

// Does not quit (the name is historical): sets two refresh flags, original 0x402a60 `mov al,1; mov [0x566644],al; mov [0x5449a9],al; ret`.  0x5449a9 is read once, by the interior page's Action (0x474fac: a forced refresh of that page); 0x566644 by the scene / game page / terrain (0x44c726, 0x44c79f, 0x4d7190, 0x50a9f2: one update while time is stopped).  No exit path tests either (KRN-70).
// FUNCTION: SH3 0x00402a60
void RequestQuit()
{
    g_bSceneDirty = true;
    g_bQuitGame = true;
}
// The pages call these three CGame members (they do not use `this`).
// FUNCTION: SH3 0x00402a70
void CGame::InitTorpedoRoom()
{
    ((CPageTorpedo*)FindGameObject(0x40000000))->InitRoom();
}

// FUNCTION: SH3 0x00402aa0
void CGame::ResetTorpedoDrag()
{
    ((CPageTorpedo*)FindGameObject(0x40000000))->ResetDrag();
}
// The shell room page (id 0x01000000, MenuPages.h -> Pages/PageShell.h): CPageShell::InitGuns 0x411190.
// FUNCTION: SH3 0x00402ad0
void CGame::InitShellGuns()
{
    ((CPageShell*)FindGameObject(0x01000000))->InitGuns();
}

// Is the menu page with this ID active?
// FUNCTION: SH3 0x00402b00
bool IsPageActive(unsigned id)
{
    sRuntimeInstance* obj = FindGameObject(id);
    return obj && obj->IsKindOf(0x403) && ((MenuPage*)obj)->IsActive();


}

// Sends a message to a game object; returns the object (NULL if not found).
// FUNCTION: SH3 0x00402b50
sRuntimeInstance* SendGameMessage(unsigned id, int msg, uintptr_t p1, uintptr_t p2, int* result)
{
    int r; STAB_DO(r = 0)   // SH3A-32: *result was stack garbage when the object is missing
    sRuntimeInstance* obj = FindGameObject(id);
    if (obj)
        r = obj->Message(msg, p1, p2);
    if (CmdLogOn())
        CmdLog("gamemsg id=%08x msg=%08x p=%x,%x obj=%p r=%x", id, msg, p1, p2, obj, obj ? r : 0);
    if (result)
        *result = r;
    return obj;
}

#define MSG_NAME(m) case m: return #m;

// The names of the menu notifications (_pending_game_decls.h MenuNotification), for the
// console trace below; these strings are where the original enumerator names come from.
// FUNCTION: SH3 0x00402bb0
static const char* MenuMessageName(int msg)
{
    switch (msg) {
    MSG_NAME(FOCUS_LOST)
    MSG_NAME(FOCUS_RECEIVED)
    MSG_NAME(BUTTON_PRESSED)
    MSG_NAME(BUTTON_RELEASED)
    MSG_NAME(BUTTON_CHECKED)
    MSG_NAME(SLIDER_UPDATE)
    MSG_NAME(RADIOBUTTON_CHECKED)
    MSG_NAME(EDITBOX_BEGINEDIT)
    MSG_NAME(EDITBOX_ENDEDIT)
    MSG_NAME(EDITBOX_CANCELEDIT)
    MSG_NAME(LISTBOX_ENTERING_SELECTION_CYCLE)
    MSG_NAME(LISTBOX_SELECTION_VALIDATED)
    MSG_NAME(LISTBOX_SELECTION_CANCELED)
    MSG_NAME(LISTBOX_CURRENT_SELECTION_CHANGED)
    MSG_NAME(TRIGGER_SELECT)
    MSG_NAME(TRIGGER_CANCEL)
    MSG_NAME(TRIGGER_KEY_UP)
    MSG_NAME(TRIGGER_KEY_DOWN)
    MSG_NAME(START_FADE_IN)
    MSG_NAME(END_FADE_IN)
    MSG_NAME(START_FADE_OUT)
    MSG_NAME(END_FADE_OUT)
    MSG_NAME(START_IN_ANIMATION_CONTROL)
    MSG_NAME(START_OUT_ANIMATION_CONTROL)
    MSG_NAME(END_ANIMATION_CONTROL)
    MSG_NAME(START_TRANSLATION)
    MSG_NAME(END_TRANSLATION)
    }
    return "UNKNOWN";
}

// Menu editor: writes the menu tree back to data/menu/menu_<w>_<h>.ini (clears read-only first).
// FUNCTION: SH3 0x00402d10
bool CGame::SaveMenuIni()
{
    char* file = m_menuIni.m_szFileName;
    SetFileAttributesA(file, GetFileAttributesA(file) & ~FILE_ATTRIBUTE_READONLY);
    return m_menuIni.SaveFile(true);
}

// Console trace of a menu notification.
// FUNCTION: SH3 0x00402d40
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2)
{
    cprintf(".msg<%s>: %#x=%s (%#x, %#x)\n", who, msg, MenuMessageName(msg), p1, p2);
}

// WM_CLOSE: if the message box page is up, it is dismissed instead and the window stays open.
// FUNCTION: SH3 0x00402d70
bool CGame::CanClose()
{
    if (g_pExitPrompt_r3 && g_pExitPrompt_r3->m_running) {
        g_pExitPrompt_r3->m_done = true;
        return false;
    }
    return true;
}

// Notifies the barracks and torpedo pages (pause, exit prompt): each sends itself message
// 0xaaaa001d when it has an operation in progress (in the barracks: an item being dragged),
// which ends that operation.
// FUNCTION: SH3 0x00402d90
void CGame::ResetObjects()
{
    CPageBarracks* obj67 = (CPageBarracks*)FindGameObject(0x67000000);
    if (obj67)
        obj67->Notify();
    CPageTorpedo* obj40 = (CPageTorpedo*)FindGameObject(0x40000000);
    if (obj40)
        obj40->Notify();
}

// Saves the scroll origin of every group (class 0x402) of a menu tree.
// FUNCTION: SH3 0x00402de0
inline void SaveScrollOrigins(MenuItem* item)
{
    if (item->IsKindOf(0x402))
        ((MenuGroup*)item)->SaveScrollOrigin();
    for (MenuItem* child = item->m_children; child; child = (MenuItem*)child->next)
        SaveScrollOrigins(child);
}

// Section names of the menu ini ([Fonts] Fonts=n, Font0..): the TU's .rdata 0x51dc48-0x51dde8 (nothing references the int table).
extern const char s_szMenuEditor[] = "Menu Editor"; static const char s_szFontsSection[] = "Fonts"; extern const char s_szMainGroups[] = "Main groups and pages"; extern const char s_szSettings[] = "Settings"; extern const int s_netOptionStrIds[10] = { 3061, 3062, 2302, 2303, 2304, 2305, 3243, 3244, 3245, 0 };   // 0x51dc48, 0x51dc54, 0x51dc5c, 0x51dc74, 0x51dc80

// Loads the menu fonts: the built-in list, or the [Fonts] list of the menu ini.
// FUNCTION: SH3 0x00402e20
int CGame::LoadFonts(bool defaults)
{
    if (!g_pMenuFonts)
        return 0;
    if (defaults) {
        g_pMenuFonts->Alloc(18);
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPHunt26.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/cond14.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPHunt38.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPHunt12.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPHunt15.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPSmall.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPPencil12.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/TStatus.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPAnke24.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPArhi24.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/ShellsNr.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPFeed18.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPCond18.tga");
        g_pMenuFonts->Add("DATA/Menu/Fonts/FPCond12.tga");
        return 18;
    }
    CIniFile* ini = &m_menuIni;
    int count = ini->GetPrivateProfileInt(s_szFontsSection, "Fonts", 0);
    if (!count)
        return 0;
    g_pMenuFonts->Free();
    g_pMenuFonts->Alloc(count);
    for (int i = 0; i < count; i++) {
        char key[16];
        sprintf(key, "Font%d", i);
        char file[260];
        ini->GetPrivateProfileString(s_szFontsSection, key, "", file, sizeof(file));
        g_pMenuFonts->Add(file);
    }
    return count;
}

// ---------------------------------------------------------------- dummy slots
// Weapon/equipment models attached to DMY_Soclu_* dummies of the boat model.
inline void Game_SlotsRequest() { CDummySlot s[2]; }   // never called, no code
// Attaches `obj` to the slots whose dummy name prefixes the object's name.
// FUNCTION: SH3 0x00403020
void CGame::AttachToSlots(sRefTarget* obj, int count, CDummySlot* slots, char (*names)[35])
{
    if (!obj)
        { WriteMessage("NO OBJECT!!!\n"); STAB_DO(return) }   // SH3A-14
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        for (int i = 0; i < count; i++) {
            if (strncmp(obj->name, names[i], strlen(names[i])) == 0) {
                if (count == 14) {
                    // three slots share each of the dummies 8 and 9
                    if (i == 8) {
                        if (!slots[8].dummy.Get()) { slots[8].dummy.Assign(obj, 0, 0, 0); return; }
                        if (!slots[10].dummy.Get()) { slots[10].dummy.Assign(obj, 0, 0, 0); return; }
                        if (!slots[12].dummy.Get()) { slots[12].dummy.Assign(obj, 0, 0, 0); return; }
                        continue;
                    }
                    if (i == 9) {
                        if (!slots[9].dummy.Get()) { slots[9].dummy.Assign(obj, 0, 0, 0); return; }
                        if (!slots[11].dummy.Get()) { slots[11].dummy.Assign(obj, 0, 0, 0); return; }
                        if (!slots[13].dummy.Get()) { slots[13].dummy.Assign(obj, 0, 0, 0); return; }
                        continue;
                    }
                }
                if (i < 8)
                    slots[i].dummy.Assign(obj, 0, 0, 0);
            }
        }
    } else {
        for (int i = 0; i < count; i++) {
            if (strncmp(obj->name, names[i], strlen(names[i])) == 0) {
                if (m_sim->m_gameInfo->m_coningTower == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
                    if (count == 12 && i >= 10) {
                        if (i == 10) {
                            if (!slots[9].dummy.Get()) { slots[9].dummy.Assign(obj, 0, 0, 0); return; }  // slot i - 1 (0x40320d)
                        } else if (i == 11) {
                            if (!slots[10].dummy.Get()) { slots[10].dummy.Assign(obj, 0, 0, 0); return; }
                        }
                        continue;
                    }
                    if (i < 9)
                        slots[i].dummy.Assign(obj, 0, 0, 0);
                } else if (count == 12 && i == 8) {
                    if (!slots[8].dummy.Get()) { slots[8].dummy.Assign(obj, 0, 0, 0); return; }
                    if (!slots[9].dummy.Get()) slots[9].dummy.Assign(obj, 0, 0, 0);  // no return (0x4032a3 -> 0x403251)
                } else  // logic fix: no i < 9 test on this path (0x403273/0x40327d -> 0x40324a)
                    slots[i].dummy.Assign(obj, 0, 0, 0);
            }
        }
    }
}

// CGame's message handler: the simulation sends each loaded model object here (kind 0: a
// control room object, 1: a radio room object, 2: a bridge / deck object) so that its
// DMY_Soclu_* dummies get bound to the matching slot table.
// FUNCTION: SH3 0x004032c0
intptr_t CGame::Message(int kind, uintptr_t obj, uintptr_t)
{
    switch (kind) {
    case 0:
        AttachToSlots((sRefTarget*)obj, 6, g_SlotsCH_im, g_NamesCH);
        break;
    case 1:
        AttachToSlots((sRefTarget*)obj, 2, g_SlotsRA_cn, g_NamesRA);
        break;
    case 2:
        if (m_sim->m_gameInfo->m_coningTower == 8)
            AttachToSlots((sRefTarget*)obj, 14, g_SlotsUZO14, m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), m_bSlotRangeCareer) ? g_NamesUZOR14 : g_NamesUZO14);
        else
            AttachToSlots((sRefTarget*)obj, 12, g_SlotsUZO12_p, m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), m_bSlotRangeCareer) ? g_NamesUZOR12 : g_NamesUZO12);
        break;
    }
    return 0;
}

// Makes sure the slot has its dummy: if not bound yet, the model library (`requester`) is
// asked to deliver its objects (which come back through Message above).  True if bound.
// FUNCTION: SH3 0x004033c0
bool CGame::RequestSlot(int index, CDummySlot* slots, ISlotRequester* requester, intptr_t, int mode, bool flag)
{
    m_bSlotRangeCareer = flag;
    if (slots[index].dummy.Get())
        return true;
    switch (mode) {
    case 0:
        requester->Request(this, 1, 1);
        break;
    case 1:
        requester->Request(this, 2, 1);
        break;
    case 3:
        requester->Request(this, 0, 1);
        break;
    }
    return slots[index].dummy.Get() ? true : false;
}

// Removes and deletes the figure of one slot (the dummy binding stays).
// FUNCTION: SH3 0x00403450
void CGame::DetachSlot(int index, CDummySlot* slots)
{
    if (slots[index].object) {
        if (slots[index].object->parent)
            slots[index].object->parent->RemoveChild(slots[index].object, false, true);
        slots[index].object->DeleteMe();
        slots[index].object = NULL;
        slots[index].model[0] = 0;
    }
}

// Clones the model `modelName` of the boat's model library under the dummy `dummyName`
// of the slot's object.
// FUNCTION: SH3 0x00403490
void CGame::AttachModel(int index, CDummySlot* slots, char* dummyName, char* modelName)
{
    sStdNameFinder dummyFinder(dummyName);
    sObject* dummy = slots[index].object->HierarchySweep(&dummyFinder, 0, 3);
    sStdNameFinder modelFinder(modelName);
    sObject* model = m_sim->m_equipmentLib->child->HierarchySweep(&modelFinder, 0, 2);
    if (STAB_SEL(model && dummy, model)) {   // SH3A-14: a body model without the binocular dummy
        sObject* copy = (sObject*)model->Clone();
        copy->parent->RemoveChild(copy, false, false);
        copy->local.Init(true, true);
        copy->local.flag = true;
        dummy->AddChild(copy);
    }
}

// FUNCTION: SH3 0x00403540
void CGame::DeleteSlotObjects(int count, CDummySlot* slots)
{
    for (int i = 0; i < count; i++) {
        if (slots[i].object) {
            if (slots[i].object->parent)
                slots[i].object->parent->RemoveChild(slots[i].object, false, false);
            slots[i].object->DeleteMe();
        }
    }
}

// Dresses the figure of a slot: interior lighting (not for the bridge figures), and the rank
// and qualification insignia of its crew record (grade 0..8 picks a rank badge, list[4..12]
// the qualification badges); with `active` false the insignia are removed.
// FUNCTION: SH3 0x00403580
void CGame::SetupSlot(int index, CDummySlot* slots, int* types, bool active)
{
    sRuntimeInstance* light = NULL;
    if (STAB_SEL(active && slots[index].dummy.Get(), active))   // SH3A-14
        light = slots[index].dummy.Get()->subObjects->FindByID(0, 0x3ea579e4, 0);
    sObject* obj = slots[index].object;
    if (!obj)
        return;
    CCrewFigure* ctl = (CCrewFigure*)obj->subObjects->FindByID(0, 0x78d85a4c, 0);
    if (!ctl)
        return;
    if (light && active) {
        if (types == g_TypesUZO14 || types == g_TypesUZO12)
            ctl->SetLight(NULL);
        else
            ctl->SetLight((ConfigureBumpMap*)light);
    }
    if (g_crew[types[index]].id == -1)
        return;
    if (!active)
        ctl->DrawRank(-1, -1);
    else
        ctl->m_index = g_crew[types[index]].m_voice;
    int mode = g_crew[types[index]].m_grade; STAB_DO(if (mode < 0 || mode > 8) mode = 0)
    int modes[9][2] = { { 9, 0 }, { 9, 1 }, { 9, 2 }, { 8, 0 }, { 8, 1 }, { 8, 2 }, { 7, 0 }, { 7, 1 }, { 7, 2 } };
    int a = modes[mode][0];
    ctl->DrawRank(a, modes[mode][1]);
    if (a == 8)
        ctl->DrawRank(10, g_crew[types[index]].m_qual[0]);
    for (int j = 0; j < 9; j++) {
        int part = g_crew[types[index]].m_medalIdx[j];
        if (STAB_SEL(part < 0 || part > 8, part == -1))   // SH3A-13: crew-file grade / badge values index 9-entry stack tables
            continue;
        int map[9] = { 0, 1, 2, 3, 3, 3, 4, 5, 6 };
        int arg = part == 3 || part == 4 || part == 5 ? part - 3 : 0;
        ctl->DrawRank(map[part], arg);
    }
}

// FUNCTION: SH3 0x00403780
void CGame::SetupAllSlots()
{
    int i;
    for (i = 0; i < 6; i++)
        SetupSlot(i, g_SlotsCH_im, g_TypesCH, false);
    for (i = 0; i < 2; i++)
        SetupSlot(i, g_SlotsRA_cn, g_TypesRA, false);
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        for (i = 0; i < 14; i++)
            SetupSlot(i, g_SlotsUZO14, g_TypesUZO14, false);
    } else {
        for (i = 0; i < 12; i++)
            SetupSlot(i, g_SlotsUZO12_p, g_TypesUZO12, false);
    }
}

// Re-attaches an existing figure to its (re-requested) dummy; `event` is the slot table's size
// (6 control room, 2 radio room, 12/14 bridge) and selects what to request.
// FUNCTION: SH3 0x00403820
void CGame::OnSlotEvent(int index, CDummySlot* slots, ISlotRequester* requester, intptr_t, int* types, int event)
{
    if (!requester)
        return;
    switch (event) {
    case 6:
        m_bSlotRangeCareer = false;
        if (!slots[index].dummy.Get()) {
            requester->Request(this, 0, 1);
            if (!slots[index].dummy.Get())
                return;
        }
        break;
    case 2:
        m_bSlotRangeCareer = false;
        if (!slots[index].dummy.Get()) {
            requester->Request(this, 1, 1);
            if (!slots[index].dummy.Get())
                return;
        }
        break;
    case 12:
    case 14:
        m_bSlotRangeCareer = false;
        if (!slots[index].dummy.Get()) {
            requester->Request(this, 2, 1);
            if (!slots[index].dummy.Get())
                return;
        }
        break;
    }
    if (slots[index].object) {
        ((sObject*)slots[index].dummy.Get())->AddChild(slots[index].object);
        slots[index].object->refcount++;
        SetupSlot(index, slots, types, true);
    }
}

// FUNCTION: SH3 0x00403940
void CGame::DetachSlotCH(int index)
{
    if (g_SlotsCH_im[index].object) {
        if (g_SlotsCH_im[index].object->parent)
            g_SlotsCH_im[index].object->parent->RemoveChild(g_SlotsCH_im[index].object, false, true);
        g_SlotsCH_im[index].object->DeleteMe();
        g_SlotsCH_im[index].object = NULL;
        g_SlotsCH_im[index].model[0] = 0;
    }
}

// FUNCTION: SH3 0x00403990
void CGame::DetachSlotRA(int index)
{
    if (g_SlotsRA_cn[index].object) {
        if (g_SlotsRA_cn[index].object->parent)
            g_SlotsRA_cn[index].object->parent->RemoveChild(g_SlotsRA_cn[index].object, false, true);
        g_SlotsRA_cn[index].object->DeleteMe();
        g_SlotsRA_cn[index].object = NULL;
        g_SlotsRA_cn[index].model[0] = 0;
    }
}

// FUNCTION: SH3 0x004039e0
void CGame::DetachSlotUZO(int index)
{
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        if (g_SlotsUZO14[index].object) {
            if (g_SlotsUZO14[index].object->parent)
                g_SlotsUZO14[index].object->parent->RemoveChild(g_SlotsUZO14[index].object, false, true);
            g_SlotsUZO14[index].object->DeleteMe();
            g_SlotsUZO14[index].object = NULL;
            g_SlotsUZO14[index].model[0] = 0;
        }
    } else {
        if (g_SlotsUZO12_p[index].object) {
            if (g_SlotsUZO12_p[index].object->parent)
                g_SlotsUZO12_p[index].object->parent->RemoveChild(g_SlotsUZO12_p[index].object, false, true);
            g_SlotsUZO12_p[index].object->DeleteMe();
            g_SlotsUZO12_p[index].object = NULL;
            g_SlotsUZO12_p[index].model[0] = 0;
        }
    }
}

// FUNCTION: SH3 0x00403a80
void CGame::ClearSlots()
{
    int i;
    for (i = 0; i < 6; i++) {
        g_SlotsCH_im[i].dummy.Assign(NULL, NULL, NULL, 0);
        g_SlotsCH_im[i].object = NULL;
        g_SlotsCH_im[i].model[0] = 0;
    }
    for (i = 0; i < 2; i++) {
        g_SlotsRA_cn[i].dummy.Assign(NULL, NULL, NULL, 0);
        g_SlotsRA_cn[i].object = NULL;
        g_SlotsRA_cn[i].model[0] = 0;
    }
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        for (i = 0; i < 14; i++) {
            g_SlotsUZO14[i].dummy.Assign(NULL, NULL, NULL, 0);
            g_SlotsUZO14[i].object = NULL;
            g_SlotsUZO14[i].model[0] = 0;
        }
    } else {
        for (i = 0; i < 12; i++) {
            g_SlotsUZO12_p[i].dummy.Assign(NULL, NULL, NULL, 0);
            g_SlotsUZO12_p[i].object = NULL;
            g_SlotsUZO12_p[i].model[0] = 0;
        }
    }
}

// FUNCTION: SH3 0x00403b30
void CGame::DetachAllSlots()
{
    int i;
    for (i = 0; i < 6; i++) {
        if (g_SlotsCH_im[i].object) {
            if (g_SlotsCH_im[i].object->parent)
                g_SlotsCH_im[i].object->parent->RemoveChild(g_SlotsCH_im[i].object, false, true);
            g_SlotsCH_im[i].object->DeleteMe();
            g_SlotsCH_im[i].object = NULL;
            g_SlotsCH_im[i].model[0] = 0;
        }
    }
    for (i = 0; i < 2; i++) {
        if (g_SlotsRA_cn[i].object) {
            if (g_SlotsRA_cn[i].object->parent)
                g_SlotsRA_cn[i].object->parent->RemoveChild(g_SlotsRA_cn[i].object, false, true);
            g_SlotsRA_cn[i].object->DeleteMe();
            g_SlotsRA_cn[i].object = NULL;
            g_SlotsRA_cn[i].model[0] = 0;
        }
    }
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        for (i = 0; i < 14; i++) {
            if (g_SlotsUZO14[i].object) {
                if (g_SlotsUZO14[i].object->parent)
                    g_SlotsUZO14[i].object->parent->RemoveChild(g_SlotsUZO14[i].object, false, true);
                g_SlotsUZO14[i].object->DeleteMe();
                g_SlotsUZO14[i].object = NULL;
                g_SlotsUZO14[i].model[0] = 0;
            }
        }
    } else {
        for (i = 0; i < 12; i++) {
            if (g_SlotsUZO12_p[i].object) {
                if (g_SlotsUZO12_p[i].object->parent)
                    g_SlotsUZO12_p[i].object->parent->RemoveChild(g_SlotsUZO12_p[i].object, false, true);
                g_SlotsUZO12_p[i].object->DeleteMe();
                g_SlotsUZO12_p[i].object = NULL;
                g_SlotsUZO12_p[i].model[0] = 0;
            }
        }
    }
}

// Forwarded to the barracks page (CPageBarracks::ClickCategory): man / unman a station.
// FUNCTION: SH3 0x00403c30
void CGame::ManStation(int a, bool b)
{
    if (m_barracks)
        m_barracks->ClickCategory(a, b);
}

// FUNCTION: SH3 0x00403c50
int CGame::GetScrollSpeed()
{
    return g_MenuScrollSpeed;
}

// FUNCTION: SH3 0x00403c60
void CGame::SetScrollSpeed(int value)
{
    g_MenuScrollSpeed = value;
}

// The in-game camera system (CameraManager runtime class).  The gameplay settings word at +0x38
// is the NoStabilizeView realism switch (Utils/GameplaySettings.h m_bSwitch[14]); while it is
// off, camera manager slot 19 is called with 1 (named SetFreeCamera here; the slot's real
// meaning, presumably the view stabilisation, is not confirmed).
// FUNCTION: SH3 0x00403c70
void CGame::CreateCameraManager()
{
    m_cameraManager = (ICameraManager*)sCamera::camlist->FindSubObjectByID(0, 0x2e3ddbb1, 0);
    if (!m_cameraManager)
        m_cameraManager = (ICameraManager*)sRuntimeClass::Create("CameraManager", NULL, (uintptr_t)m_sim,
                                                                 (uintptr_t)m_sim->m_equipmentLib);
    if (m_cameraManager) {
        m_cameraManager->Activate();
        if (GetGameplaySettings()->m_bSwitch[14] == 0)          // NoStabilizeView
            m_cameraManager->SetFreeCamera(1);
    }
}

// FUNCTION: SH3 0x00403cf0
void CGame::ReleaseCameraManager()
{
    if (m_cameraManager)
        m_cameraManager->Release();
    m_cameraManager = NULL;
}

// FUNCTION: SH3 0x00403d10
void CGame::HidePanel()
{
    SH3Commands::PopContext();
    if (m_panel && m_panel->running)
        m_panel->Stop();
}

// IGamePause (registered with the time compression manager): pausing enters the "Pause"
// command context and pauses all sounds; Resume undoes both.
// FUNCTION: SH3 0x00403d40
void CGame::Pause()
{
    ResetObjects();
    if (!SH3Commands::IsContextActive("Pause"))
        EnterContext("Pause");
    ISoundList* sounds = GetSoundList();
    if (sounds)
        sounds->Pause();
}

// FUNCTION: SH3 0x00403d90
void CGame::Resume()
{
    if (SH3Commands::IsContextActive("Pause"))
        SH3Commands::PopContext();
    ISoundList* sounds = GetSoundList();
    if (sounds)
        sounds->Resume();
}

// Out-of-line copies of menuruntime.h inlines (callers CreateControl 0x405b80, LoadMenus 0x4047b0):
// FUNCTION: SH3 0x00403e50 CMenuFontList::GetFont (menuruntime.h)
// FUNCTION: SH3 0x00403e70 CMenuFontList::FindFont (menuruntime.h)

// Out-of-line copy of Kernel.h's inline operator new(size_t) kept by the linker:
// FUNCTION: SH3 0x00403de0 operator new (../Kernel/Kernel.h)

// Compiler-generated `vector constructor iterator' (??_H) for the TU's object arrays; the linker
// keeps this copy (ICF folds the identical ones of later objects into it):
// FUNCTION: SH3 0x00402ff0 `vector constructor iterator'

// Out-of-line copy of simdata\SimExternalData.h's inline StrDup (caller LoadMenus 0x4047b0):
// FUNCTION: SH3 0x00403e00 StrDup (simdata/SimExternalData.h)

// CMenuRuntimeClass's scalar deleting destructor (menuruntime.h; vtable 0x51e300):
// FUNCTION: SH3 0x004083b0 CMenuRuntimeClass::`scalar deleting destructor'

// MenuItem's inline virtuals (menubase.h), first emitted here with CGame's vtable; the linker
// folds (/OPT:ICF) every later copy into these:
// FUNCTION: SH3 0x004085d0 MenuItem::GetInput
// FUNCTION: SH3 0x004085e0 MenuItem::GetStrings
// FUNCTION: SH3 0x004085f0 MenuItem::ResetAlpha
// FUNCTION: SH3 0x00408600 MenuItem::Reset

// CNetSettings ctor, the inline in Pages/NetSettings.h, first emitted here (CGame ctor):
// FUNCTION: SH3 0x00403ee0 CNetSettings::CNetSettings (Pages/NetSettings.h)

// FUNCTION: SH3 0x00403ed0
char* GetMenuString(int id)
{
    return g_MenuStrings.GetString(id);
}

// FUNCTION: SH3 0x00403f40
intptr_t GetSessionState(IMultiplayerSession* session)
{
    if (!session) {
        session = GetMultiplayerMaster();
        if (!session)
            return 0;
    }
    return (intptr_t)session->GetState();
}

// Stops (or restarts) the simulation time; in a multiplayer game only when forced.
// FUNCTION: SH3 0x00403f90
void StopTime(bool stop, bool force)
{
    if (!g_pGame->m_sim)
        return;
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (session && session->GetMode() == 1 && !force)
        return;
    GetTimeComprManager()->DoCommand(!stop, 1.0f);
}

// Time compression up / down (codes 16 / 17 of the time compression manager); disabled in a
// multiplayer session of mode 1 (as StopTime without `force`).
// FUNCTION: SH3 0x00404010
void IncreaseTimeCompression()
{
    if (!g_pGame->m_sim)
        return;
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (session && session->GetMode() == 1)
        return;
    GetTimeComprManager()->DoCommand(16, 1.0f);
}

// FUNCTION: SH3 0x00404080
void ReduceTimeCompression()
{
    if (!g_pGame->m_sim)
        return;
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (session && session->GetMode() == 1)
        return;
    GetTimeComprManager()->DoCommand(17, 1.0f);
}

// The state object of the multiplayer session (slot 2: its kind, 5 = in game, 9 = joining).
// (its state object: Pages/NetSettings.h INetState; slot 2 GetStatus)

inline INetState* GetMultiplayerState()
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (!session) return NULL;
    return session->GetState();
}

// The menu half of a frame (called by Update): menu input, the menu editor overlay if it
// runs, the menus themselves (MenuItem::Action over the whole tree, the tooltip), focus /
// hover bookkeeping, the menu camera.  While the exit prompt is up the menus are frozen,
// except during a network join (status 9) and the net session page in game (status 5).
// The time compression manager gets setting 14 while the navigation map page (0x31000000)
// is active, else 4 (meaning of the two values not established).  Keypad '.' toggles
// g_b5449a8_y9 (purpose unknown).
#ifdef SH3MOD_ENABLED
// 5H H2 (ModHooks.h SH3MOD_TC_CAUSE): one of the game's time compression causes, as SH3F_TC_CAUSE and SH3OV_TC_POLICY's
// Cause see it; the cause Maximum (14) and the community patch's "no drop" (0x80) pass, as during a save's replay and
// in multiplayer.  0 the game's call, 1 none (the cause lifted), 2 *limit (SetTimeCompr's mode 18).
__declspec(noinline) int ModTcCause(int cause, int site, sh3u32 unit, float* limit)
{
    if (cause < 0 || cause >= 14 || sh3mod::g_replaying || sh3mod::g_multiplayer)
        return 0;
    float game = 1.0f, compression = 1.0f, maximum = 1.0f;     // (the manager's, read by the host)
    sh3mod::TcCauseState(cause, &game, &compression, &maximum);
    SH3CtxTcCause c = { sizeof(c), cause, site, unit, game, compression, maximum };
    float l = game;
    if (sh3mod::g_filterCount[SH3F_TC_CAUSE]) {
        float v = sh3mod::FilterF32(SH3F_TC_CAUSE, &c, game);
        if (v == 0.0f || v >= 1.0f)        // (0 stops time; NaN, below 0 and slow motion are ignored)
            l = v;
    }
    if (sh3mod::g_roleOwned[SH3OV_TC_POLICY]) {
        float a = l;
        if (sh3mod::OverrideCall(SH3OV_TC_POLICY, SH3MOD_TCP_CAUSE, &c, &a) == SH3MOD_OK && (a == 0.0f || a >= 1.0f))
            l = a;
    }
    if (sh3mod::g_eventHandlers[SH3EV_TC_CHANGED])
        sh3mod::TcRecord(cause, site, unit, l);
    if (l == game)
        return 0;
    *limit = l;
    return l >= maximum ? 1 : 2;
}
#endif

// FUNCTION: SH3 0x004040f0
void CGame::Action(float dt)
{
    GetTimeComprManager()->SetFrameTime(*(int*)&dt);
    g_MenuInputFree = true;
    g_MenuInput.Update(dt);
    if (g_pOverlay_e2) {
        g_pOverlay_e2->Action(dt);
        if (g_pOverlay_e2->running)
            return;
    }
    // while a network session is being joined the menus keep running
    bool joining;
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1) &&   // SH3A-15
        GetMultiplayerState()->GetStatus() == 9)
        joining = true;
    else
        joining = false;
    if (g_pExitPrompt_r3) {
        if (g_pExitPrompt_r3->m_running && STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1) &&   // SH3A-15
            GetMultiplayerState()->GetStatus() == 5) {
            sRefTarget* net = (sRefTarget*)GetGameObject(0x52000000);
            if (net)
                net->Action(dt);
        }
        if (g_pExitPrompt_r3 && !g_pExitPrompt_r3->m_running && m_panel && m_panel->running)
            m_panel->Action(dt);
    }
    if ((g_pExitPrompt_r3 && !g_pExitPrompt_r3->m_running) || joining) {
        MenuItem::Action(dt);
        MenuControl* focus = g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x401) ? (MenuControl*)g_MenuFocus_p3 : NULL;
        UpdateMenuTooltip(dt, focus, (float)g_MenuInput.m_mouseX, (float)g_MenuInput.m_mouseY);
        g_MenuInput.ClearKeys();
        CGameInput* input = (CGameInput*)sInput::Input;
        input->m_charTail = 0;
        input->m_charHead = 0;
    }
    // A3-G1-10 (B, FixFastSecondClick; input.cpp): a horizontal list under the mouse takes this frame's double
    // click as a click on its arrows itself (MenuHorizListBox::Action), so no left press is made of it
    if (sInput::Input->keys[6] != 0.0f) {
        MenuItem* over = g_MenuHover_m5 ? g_MenuHover_m5 : g_MenuFocus_p3;
        if (over && over->IsKindOf(0x411))   // MCID_HORIZ_LIST (menubase.h)
            StabDoubleClickConsumed();
    }
    MenuItem::SetFocus(g_MenuHover_m5, false);
    if (!g_MenuInput.m_lButton && !g_MenuInput.m_rButton)
        g_MenuHover_m5 = NULL;
    GetTimeComprManager()->SetTimeCompr(((MenuPage*)m_page31)->IsActive() ? 14 : 4, 1.0f);
    SH3MOD_TIME_CAPS()   // the mods' time compression caps, as one more cause (ModHooks.h)
    SH3MOD_TC_FRAME(((MenuPage*)m_page31)->IsActive())   // SH3OV_TC_POLICY's cap of this frame (5H H2)
    SH3MOD_UNITS_FRAME()   // the mods' unit controls of units that sank or left end (ModHooks.h)
    m_sim->m_camera.Action(dt);
    sInput* in = sInput::Input;
    if (in->keys[VK_DECIMAL] > in->prevKeys[VK_DECIMAL] && in->keys[VK_CONTROL] == 0.0f &&
        in->keys[VK_CONTROL] == 0.0f)
        g_b5449a8_y9 = !g_b5449a8_y9;
    g_bQuitGame = false;
}

// Finds a menu page of the game; shows it (fade-in delay, or full alpha) or refreshes it.
// FUNCTION: SH3 0x00404400
MenuPage* ShowGamePage(unsigned id, bool show, float delay)
{
    MenuPage* page = (MenuPage*)FindGameObject(id);
    if (!page || !page->IsKindOf(0x403))
        return NULL;
    if (!show) {
        page->Refresh();
        return page;
    }
    if (delay != 0.0f) {
        page->m_delay = delay;
        return page;
    }
    page->ResetAlpha();
    return page;
}

// The Escape key: back to the game, the exit prompt, or quitting from the main menu.
// In game: in game modes 0, 1, 6 and 7 Escape toggles the save page (0x1a000000); otherwise it
// asks whether to end the patrol (the question depends on whether the campaign is over, the
// objectives are complete and the patrol is over) and on "yes" stores the patrol state the
// game continues with (0x4d or 0x55 in CGameInfo::m_reportState) and leaves the game page.
// On the main menu (0x63000000) it asks for confirmation and closes the window.
// FUNCTION: SH3 0x00404480
void CGame::HandleEscape()
{
    if (sInput::Input->keys[VK_ESCAPE] == 0.0f) {
        m_escapeHeld = false;
        return;
    }
    if (m_escapeHeld)
        return;
    m_escapeHeld = true;
    if (m_page20 && ((MenuPage*)m_page20)->IsActive())
        return;
    if (m_page54 && ((MenuPage*)m_page54)->IsActive())
        return;
    if (m_pageGame && ((MenuPage*)m_pageGame)->IsActive()) {
        if (g_gameMode == 1 || g_gameMode == 0 || g_gameMode == 7 || g_gameMode == 6) {
            if (IsPageActive(0x1a000000)) ShowGamePage(0x1a000000, false, 0.0f); else ShowGamePage(0x1a000000, true, 0.0f);
        } else if (g_pExitPrompt_r3->m_done == 1) {
            ShowCursor(FALSE);
            bool over = m_sim->m_gameInfo->m_bSurfaced;
            if (!over && IsPlayerHullAboveWater())
                over = true;
            m_sim->m_units->m_bObjectivesDone = m_sim->m_units->AreObjectivesComplete();
            bool detected = m_sim->m_gameInfo->IsPlayerDetected();
            char text[256];
            if (over) {
                if (detected) {
                    char* s = g_MenuStrings.GetString(0x236);
                    sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
                } else if (!m_sim->m_units->m_bObjectivesDone) {
                    char* s = g_MenuStrings.GetString(0x221);
                    sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
                } else {
                    sprintf(text, "%s", g_MenuStrings.GetString(0x66));
                }
            } else {
                char* s = g_MenuStrings.GetString(0x237);
                sprintf(text, "%s %s", s, g_MenuStrings.GetString(0x66));
            }
            ResetObjects();
            if (g_pExitPrompt_r3->Ask(0, text, 1) == 1)
                return;
            StopTime(false, false);
            if (over && m_sim->m_units->m_bObjectivesDone && !detected) {
                m_sim->m_gameInfo->m_reportState = 0x4d;
                m_sim->m_gameInfo->m_bContinueAfterFinal = false;
            } else {
                m_sim->m_gameInfo->m_reportState = 0x55;
            }
            ((CPageGame*)m_pageGame)->m_endCmdSent = false;
            return;
        }
    }
    if (g_pExitPrompt_r3 && g_pExitPrompt_r3->m_running) {
        g_pExitPrompt_r3->m_done = true;
        return;
    }
    if (m_pageMain && ((MenuPage*)m_pageMain)->IsActive()) {
        if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x7a8), 1) == 1)
            return;
        PostMessageA(m_hWnd, WM_CLOSE, 0, 0);
    }
}

// The page's own ini file ([Page] File=...): items after the page are read from it.  A plain
// CIniFile: sh3.exe's vtable 0x51e578 is FileManager's class's local vftable `??_SCIniFile', the one
// PageLoading's, InitRanks' and SH3Commands::SetLanguage's `new CIniFile' store too.
//
// FUNCTION: SH3 0x00405b60 CIniFile::`scalar deleting destructor'

// Default item names per class ID 0x400..0x413 (this TU's own copy at 0x51dca8: "Menu item",
// "Menu focus itm", ..., "Anim Scroll", 16 chars each).
extern const char s_MenuTypeNames_51dca8[20][16] = { "Menu item", "Menu focus itm", "Menu group", "Menu page", "Menu", "Static text", "Static bmp", "Stat bmp array", "Button", "Check box", "Slider", "Edit box", "Radio", "List box", "Movie", "Progress bar", "Scroll text", "Horiz list box", "Text Img", "Anim Scroll" };   // 0x51dca8: this TU's copy (MenuMovie.cpp has its own at 0x520af8, menucontrols.cpp at 0x52cb58)

void LoadMenuKeySettings(CIniFile* ini);       // 0x446480 (menu utilities TU)

// Builds the menu tree from data/menu/menu_<w>_<h>.ini (written by the menu editor).
// Returns false when the ini lacks [Menu Editor] Saved=Yes (InitMenus then creates the
// registered pages without layout).  Format, as read here:
//   [Fonts] Fonts=n, Font0..: the font files (else the built-in list of LoadFonts);
//   [Settings] SlidingSpeed (group scroll speed), CmdStatesColors (4 hex colours);
//   [Main groups and pages] GroupsNo=n, 1..n = a two-character group code XY;
//   [GXY I1], [GXY I2], ...: one item per section until Type is missing: Type (menu class ID
//   0x400..0x413), Name, ItemID, ParentID (hex), Pos (x,y,w,h), Color, Materials / Mat k /
//   Crop k / MatFlags / MatColor / TexFmt / Display (bitmaps), Text, Font, TextFlags, and
//   per-class keys (check box, progress bar, bitmap array, slider, list box, tooltip, movie,
//   edit box).  A page (0x403) with File=... has its items read from that file instead.
// Page and group IDs come from the registered page classes (CMenuRuntimeClass::Find); a page
// ID nobody registered becomes a plain MenuPage with a "not implemented" warning.
// FUNCTION: SH3 0x004047b0
STAB_SWITCH(FixMenuBarDir, 1)           // SH3A-33
bool CGame::LoadMenus()
{
    char path[256];
    MOD_MENU_INI_PATH(path, m_width, m_height);   // sprintf(path, "data/menu/menu_%d_%d.ini", m_width, m_height) (modernization build: falls back to menu_1024_768.ini)
    CIniFile* menuIni = &m_menuIni;
    menuIni->CreateIniData(path);
    if (!menuIni->GetPrivateProfileYesNo(s_szMenuEditor, "Saved", false))
        return false;
    g_bMenusFromIni = true;
    LoadFonts(false);
    bool fontIndex = menuIni->GetPrivateProfileInt(s_szFontsSection, "Fonts", -1) > 0;
    SetScrollSpeed(menuIni->GetPrivateProfileInt(s_szSettings, "SlidingSpeed", GetScrollSpeed()));
    g_cmdStateColors = new int[4];
    for (int c = 0; c < 4; c++)
        ((int*)g_cmdStateColors)[c] = -1;
    sscanf(menuIni->GetPrivateProfileStringPtr(s_szSettings, "CmdStatesColors", ""), "0x%X,0x%X,0x%X,0x%X",
           &((int*)g_cmdStateColors)[0], &((int*)g_cmdStateColors)[1], &((int*)g_cmdStateColors)[2], &((int*)g_cmdStateColors)[3]);
    int groups = menuIni->GetPrivateProfileInt(s_szMainGroups, "GroupsNo", 0);
    for (int g = 0; g < groups; g++) {
        char num[16];
        sprintf(num, "%d", g + 1);
        char* group = menuIni->GetPrivateProfileStringPtr(s_szMainGroups, num, "00");
        char section[256];
        int index = 1;
        sprintf(section, "G%c%c I%d", group[0], group[1], index);
        CIniFile* ini = menuIni;
        int type = ini->GetPrivateProfileInt(section, "Type", -1);
        if (type != -1) {
        do {
            if (type >= 0x400 && type < 0x414) {
                char name[256];
                char buf[256];
                char key[256];
                unsigned int id, parentID;
                ini->GetPrivateProfileString(section, "Name", s_MenuTypeNames_51dca8[type - 0x400], name, 0x100);
                ini->GetPrivateProfileString(section, "ItemID", "0x00000000", buf, 0x100);
                sscanf(buf, "0x%X", &id);
                ini->GetPrivateProfileString(section, "ParentID", "0x00000000", buf, 0x100);
                sscanf(buf, "0x%X", &parentID);
                MenuItem* parent = FindByID(parentID, NULL, false);
                MenuItem* item = NULL;
                switch (type) {
                case 0x402:
                case 0x403: {
                    MenuItem* node;
                    CMenuRuntimeClass* cls = CMenuRuntimeClass::Find(id);
                    if (cls)
                        node = cls->Create(parent, name);
                    else if (type == 0x403) {
                        MenuPage* page = new MenuPage(parent, name, id);
                        page->m_warnings = ini->GetPrivateProfileYesNo(section, "Warnings", true);
                        if (page->m_warnings) {
                            char msg[512];
                            sprintf(msg, "There is a new (not implemented) page: <%s> !", name);
                            MessageBoxA(NULL, msg, "Warning", MB_ICONEXCLAMATION);
                        }
                        node = page;
                    } else
                        node = new MenuGroup(parent, name, id);
                    if (node) {
                        float pos[4];
                        sprintf(key, "Pos");
                        char* str = ini->GetPrivateProfileStringPtr(section, key, "");
                        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
                        node->MoveTo(pos[0], pos[1], pos[2], pos[3], 0.0f);
                        if (type == 0x403) {
                            MenuPage* page = (MenuPage*)node;
                            page->m_flags = ini->GetPrivateProfileInt(section, "LoadingMode", 1);
                            char* file = ini->GetPrivateProfileStringPtr(section, "File", "");
                            if (file && *file) {
                                page->m_data = StrDup(file);
                                ini = new CIniFile((char*)page->m_data, false);
                            }
                        } else {
                            ((MenuGroup*)node)->m_scroll[0].range =
                                ini->GetPrivateProfileFloat(section, "HorizSlide", 0.0f);
                            ((MenuGroup*)node)->m_scroll[1].range =
                                ini->GetPrivateProfileFloat(section, "VertSlide", 0.0f);
                        }
                    }
                    break;
                }
                case 0x406:
                    item = new MenuStaticBmp(parent, name, id);
                    break;
                case 0x407:
                    item = new MenuStatBmpArray(parent, name, id, 0, false, 1, 0, true, false, 0, 0.0f, 0, true,
                                                false);
                    break;
                case 0x405:
                    item = new MenuStaticText(parent, name, id);
                    break;
                case 0x408:
                    item = new MenuButton(parent, name, id, 1, 0, 3);
                    break;
                case 0x409:
                    item = new MenuCheckBox(parent, name, id, 1, false, 2, 0, false);
                    break;
                case 0x40a:
                    item = new MenuSlider(parent, name, id, 1, 0, 2, false);
                    break;
                case 0x40b:
                    item = new MenuEditBox(parent, name, id, 1, 0x20,
                        (intptr_t)"ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789 &+-=_().,;:'\"!?/%%"
                             "\xb0@\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xc7\xe4\xf6\xfc\xe0\xe1"
                             "\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf", true);
                    break;
                case 0x40c:
                    item = new MenuRadio(parent, name, id, 1, false, 0, 2, 1);
                    break;
                case 0x40d:
                    item = new MenuListBox(parent, name, id, 1,
                                           ini->GetPrivateProfileInt(section, "MaxNumItems", 0),
                                           ini->GetPrivateProfileInt(section, "VisibleItems", 0),
                                           ini->GetPrivateProfileInt(section, "AllocationType", 0),
                                           ini->GetPrivateProfileInt(section, "AllocationParameter", 0), false);
                    break;
                case 0x411:
                    item = new MenuHorizListBox(parent, name, id, 1,
                                                ini->GetPrivateProfileInt(section, "MaxNumItems", 0),
                                                ini->GetPrivateProfileInt(section, "AllocationType", 0),
                                                ini->GetPrivateProfileInt(section, "AllocationParameter", 0));
                    break;
                case 0x40e:
                    item = new CMenuMovie(parent, name, id);
                    break;
                case 0x40f:
                    item = new CMenuProgressBar(parent, name, id, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f,
                                                0.0f, "M", 0, 0, 0, 1);
                    break;
                case 0x412:
                    item = new CMenuTextImg(parent, name, id);
                    break;
                case 0x410:
                    item = new MenuScrollText(parent, name, id);
                    break;
                case 0x413:
                    item = new CMenuAnimScroll(parent, name, id);
                    break;
                }
                if (item) {
                    float pos[4];
                    sprintf(key, "Pos");
                    char* str = ini->GetPrivateProfileStringPtr(section, key, "");
                        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
                    item->MoveTo(pos[0], pos[1], pos[2], pos[3], 0.0f);
                    unsigned int color;
                    ini->GetPrivateProfileString(section, "Color", "0xFFFFFFFE", buf, 0x100);
                    sscanf(buf, "0x%X", &color);
                    ColorToQuat(color, *(Quat*)item->m_tint, true);
                    int mats = ini->GetPrivateProfileInt(section, "Materials", 0);
                    if (mats) {
                        unsigned int matFlags, matColor, texFmt;
                        item->m_frame = ini->GetPrivateProfileInt(section, "Display", 0);
                        ini->GetPrivateProfileString(section, "MatFlags", "0x00000000", buf, 0x100);
                        sscanf(buf, "0x%X", &matFlags);
                        ini->GetPrivateProfileString(section, "MatColor", "0xFFFFFFFE", buf, 0x100);
                        sscanf(buf, "0x%X", &matColor);
                        ini->GetPrivateProfileString(section, "TexFmt", "0x00000000", buf, 0x100);
                        sscanf(buf, "0x%X", &texFmt);
                        for (int m = mats - 1; m >= 0; m--) {
                            float uv[4];
                            sprintf(key, "Mat %d", m);
                            ini->GetPrivateProfileString(section, key, "", buf, 0x100);
                            sprintf(key, "Crop %d", m);
                            char* crop = ini->GetPrivateProfileStringPtr(section, key, "0,0,1,1");
                            sscanf(crop, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
                            item->SetBitmap(m, buf, matFlags, texFmt, matColor, uv[0], uv[1], uv[2], uv[3]);
                        }
                    }
                    int text = ini->GetPrivateProfileInt(section, "Text", -1);
                    if (g_pMenuFonts) {
                        int font;
                        if (fontIndex)
                            font = ini->GetPrivateProfileInt(section, "Font", -1);
                        else
                            font = g_pMenuFonts->FindFont(ini->GetPrivateProfileStringPtr(section, "Font", ""));
                        CFont* f;
                        if (font >= 0 && (f = g_pMenuFonts->GetFont(font)) != NULL) {
                            unsigned int flags;
                            sscanf(ini->GetPrivateProfileStringPtr(section, "TextFlags", "0x00000000"), "0x%X",
                                   &flags);
                            item->SetTextIDEx(text, f, flags);
                        }
                    }
                    if (item->IsKindOf(0x409)) {
                        MenuCheckBox* check = (MenuCheckBox*)item;
                        ini->GetPrivateProfileString(section, "TextPosFlags", "0x00000000", buf, 0x100);
                        sscanf(buf, "0x%X", &check->m_textPosFlags);
                        sprintf(key, "TextOffsetY");
                        char* offsets = ini->GetPrivateProfileStringPtr(section, key, "0,0,0,0");
                        sscanf(offsets, "%d,%d,%d,%d", &check->m_frameA[0], &check->m_frameA[1], &check->m_frameA[2], &check->m_frameA[3]);
                        check->m_checkBoxWidth = ini->GetPrivateProfileInt(section, "CheckBoxWidth", 0);
                    }
                    if (item->IsKindOf(0x40f)) {
                        CMenuProgressBar* bar = (CMenuProgressBar*)item;
                        unsigned int rgb1;
                        Quat q;
                        sprintf(key, "RGB");
                        char* rgb = ini->GetPrivateProfileStringPtr(section, key, "0x00000000, 0x00000000");
                        sscanf(rgb, "0x%X, 0x%X", &color, &rgb1);
                        ColorToQuat(color, q, true);
                        bar->m_rgb[0][0] = q.x;
                        bar->m_rgb[0][1] = q.y;
                        bar->m_rgb[0][2] = q.z;
                        ColorToQuat(rgb1, q, true);
                        bar->m_rgb[1][0] = q.x;
                        bar->m_rgb[1][1] = q.y;
                        bar->m_rgb[1][2] = q.z;
                        bar->m_horizontal = ini->GetPrivateProfileBool(section, "Horizontal", false);
                        // SH3A-33 (B, FixMenuBarDir): Dir from the bar's own file, like every other key (the original
                        // read the main menu ini, so a page file's Dir=true was ignored)
                        bar->m_dir = (STAB_FIX(FixMenuBarDir) ? ini : &m_menuIni)->GetPrivateProfileBool(section, "Dir", false);
                        ini->GetPrivateProfileString(section, "CharText", "", bar->m_charText, 0x19);
                    }
                    if (item->IsKindOf(0x413)) {
                    }
                    if (item->IsKindOf(0x412)) {
                    }
                    if (item->IsKindOf(0x407)) {
                        MenuStatBmpArray* arr = (MenuStatBmpArray*)item;
                        arr->m_draggable = ini->GetPrivateProfileBool(section, "Drag", false);
                        arr->m_focusable = ini->GetPrivateProfileInt(section, "BmpState", 0);
                        arr->m_anyFocus = ini->GetPrivateProfileBool(section, "NeedFocus", false);
                        arr->m_noCycle = ini->GetPrivateProfileBool(section, "SelOne", false);
                        arr->m_group = ini->GetPrivateProfileInt(section, "IdGroup", 0);
                    }
                    if (item->IsKindOf(0x40a)) {
                        MenuSlider* slider = (MenuSlider*)item;
                        slider->m_value = ini->GetPrivateProfileInt(section, "SliderValue", 0);
                        slider->m_max = ini->GetPrivateProfileInt(section, "SliderNumSteps", 0);
                        slider->m_vertical = ini->GetPrivateProfileBool(section, "Vertical", false);
                    }
                    if (item->IsKindOf(0x40d) || item->IsKindOf(0x411)) {
                        MenuListBox* list = (MenuListBox*)item;
                        for (int i = 0; i < ini->GetPrivateProfileInt(section, "NumItems", 0); i++) {
                            char textKey[32];
                            sprintf(textKey, "TextID%d", i);
                            int str = ini->GetPrivateProfileInt(section, textKey, -1);
                            if (str < 0)
                                str = 0;
                            list->AddItem(g_MenuStrings.GetString(str));
                        }
                    }
                    if (item->IsKindOf(0x401)) {
                        MenuControl* control = (MenuControl*)item;
                        ini->GetPrivateProfileString(section, "StatesColors", "", buf, 0x100);
                        if (buf[0])
                            sscanf(buf, "0x%X, 0x%X, 0x%X, 0x%X", &control->m_sounds[0], &control->m_sounds[1],
                                   &control->m_sounds[2], &control->m_sounds[3]);
                        int tip = ini->GetPrivateProfileInt(section, "ToolTipText", 0);
                        if (tip > 0 && g_pMenuFonts) {
                            control->SetLabelString(tip);
                            unsigned int left = 0, right = 0;
                            unsigned char flags = 0;
                            sscanf(ini->GetPrivateProfileStringPtr(section, "ToolTipBox", "0x0,0x0"), "0x%X, 0x%X",
                                   &left, &right);
                            if (!left) {
                                right = 0x11000001;
                                left = 0x11000002;
                                flags = 3;
                            }
                            control->SetLabelItems(left ? FindByID(left, this, true) : NULL,
                                                   right ? FindByID(right, this, true) : NULL);
                            control->SetLabelFlags(flags);
                            MenuItem* tips = (MenuItem*)FindGameObject(0x11000000);
                            if (tips)
                                tips->ResetAlpha();
                        }
                    }
                    if (item->IsKindOf(0x40e)) {
                        char* file = ((CMenuMovie*)item)->m_file;
                        ini->GetPrivateProfileString(section, "MovieName", "", file, 0x100);
                        ((CMenuMovie*)item)->Load(0, file, 0, 0, -0x40);
                    }
                    if (item->IsKindOf(0x40b))
                        ((MenuEditBox*)item)->SetMaxLength(ini->GetPrivateProfileInt(section, "TextMaxLen", 0x20));
                }
            }
            index++;
            sprintf(section, "G%c%c I%d", group[0], group[1], index);
            type = ini->GetPrivateProfileInt(section, "Type", -1);
        } while (type != -1);
        menuIni = &m_menuIni; if (ini != menuIni)
            delete ini;
        }
    }
    if (!groups) {
        MessageBoxA(NULL, "Menu.ini file corrupt or inexistent!", "Warning", MB_ICONEXCLAMATION);
        return true;
    }
    SaveScrollOrigins(this);
    Reset();
    LoadMenuKeySettings(&m_menuIni);
    g_pExitPrompt_r3 = (CPageMessage*)FindByID(0x10000000, NULL, false);
    MenuItem* tips = FindByID(0x11000000, NULL, false);
    if (tips)
        for (MenuItem* child = tips->m_children; child; child = (MenuItem*)child->next)
            child->m_state = 0;
    return true;
}

// The menu control factory (CGame vtable slot 33): creates a control of the given class with
// placeholder bitmaps, fonts and texts, white, at the parent's bottom left.  Used by the menu
// editor/loader for items whose class has no data yet.
// FUNCTION: SH3 0x00405b80
MenuItem* CGame::CreateControl(int type, MenuItem* parent, const char* name, unsigned int id)
{
    char file[] = "DATA/Menu/Data/Dummy.tga";
    if (!parent)
        return NULL;
    MenuItem* item = NULL;
    switch (type) {
    case 0x403:
        return new MenuPage(parent, name, id);
    case 0x402:
        item = new MenuGroup(parent, name, id);
        break;
    case 0x405: {
        MenuStaticText* text = new MenuStaticText(parent, name, id);
        text->SetTextIDEx(0, GetFonts()->GetFont(0), 5);
        item = text;
        break;
    }
    case 0x406: {
        MenuStaticBmp* bmp = new MenuStaticBmp(parent, name, id);
        bmp->SetBitmap(0, file, 1, 9, (unsigned int)-2, 0.0f, 0.0f, 1.0f, 1.0f);
        item = bmp;
        break;
    }
    case 0x407: {
        MenuStatBmpArray* arr = new MenuStatBmpArray(parent, name, id, 10, false, 1, 0, true, false, 0, 0.0f,
                                                     0, true, false);
        for (int i = 0; i < 10; i++)
            arr->SetBitmap(i, file, 1, 9, (unsigned int)-2, 0.0f, 0.0f, 1.0f, 1.0f);
        item = arr;
        break;
    }
    case 0x408: {
        MenuButton* button = new MenuButton(parent, name, id, 1, 0, 3);
        for (int i = 0; i < 4; i++)
            button->SetBitmap(i, file, 1, 9, (unsigned int)-2, 0.0f, 0.0f, 1.0f, 1.0f);
        button->m_font = g_pMenuFonts->GetFont(1);
        button->SetTextID(0);
        item = button;
        break;
    }
    case 0x409: {
        MenuCheckBox* check = new MenuCheckBox(parent, name, id, 1, false, 2, 0, false);
        int i;
        for (i = 0; i < 4; i++)
            check->SetStateBitmap(i, false, file, 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        for (i = 0; i < 4; i++)
            check->SetStateBitmap(i, true, file, 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        check->SetTextIDEx2(0, g_pMenuFonts->GetFont(0), 0, 2, 0x20);
        check->m_frameA[0] = 8;
        check->m_frameA[1] = 8;
        check->m_frameA[2] = 8;
        check->m_frameA[3] = 8;
        check->SetCheck(false, 2, 0x20);
        check->m_sounds[0] = 0xcdbeb4ff;
        check->m_sounds[3] = 0xcdbeb4ff;
        check->m_sounds[2] = 0xcdbeb4ff;
        check->m_sounds[1] = 0xcdbeb4ff;
        item = check;
        break;
    }
    case 0x40a: {
        MenuSlider* slider = new MenuSlider(parent, name, id, 1, 0, 2, false);
        slider->SetKnobBitmap(0, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetKnobBitmap(1, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetKnobBitmap(2, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetKnobBitmap(3, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetBarBitmap(0, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetBarBitmap(1, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetBarBitmap(2, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        slider->SetBarBitmap(3, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
        item = slider;
        break;
    }
    case 0x40b: {
        MenuEditBox* edit = new MenuEditBox(parent, name, id, 1, 0x20,
            (intptr_t)"ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789 &+-=_().,;:'\"!?/%%"
                 "\xb0@\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xc7\xe4\xf6\xfc\xe0\xe1"
                 "\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf", true);
        for (int i = 0; i < 4; i++)
            edit->SetPartBitmap(i, file, 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        item = edit;
        break;
    }
    case 0x40c: {
        MenuRadio* radio = new MenuRadio(parent, name, id, 1, false, 0, 2, 1);
        int i;
        for (i = 0; i < 4; i++)
            radio->SetStateBitmap(i, true, file, 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        for (i = 0; i < 4; i++)
            radio->SetStateBitmap(i, false, file, 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        radio->SetTextIDEx2(0, g_pMenuFonts->GetFont(0), 0, 2, 0x20);
        radio->m_sounds[0] = 0xcdbeb4ff;
        radio->m_sounds[3] = 0xcdbeb4ff;
        radio->m_sounds[2] = 0xcdbeb4ff;
        radio->m_sounds[1] = 0xcdbeb4ff;
        radio->m_group = 0;
        item = radio;
        break;
    }
    case 0x410: {
        MenuScrollText* scroll = new MenuScrollText(parent, name, id);
        scroll->m_font = g_pMenuFonts->GetFont(1);
        scroll->SetText(NULL);
        scroll->SetArrowBitmap(1, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        scroll->SetArrowBitmap(2, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        scroll->SetArrowBitmap(0, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        scroll->SetArrowBitmap(3, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
        scroll->SetBarBitmaps("DATA/Menu/Data/scarr.tga", 1, 9);
        item = scroll;
        break;
    }
    case 0x40f: {
        CMenuProgressBar* bar = new CMenuProgressBar(parent, name, id, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f,
                                                     1.0f, 0.0f, 0.0f, "M", 0, 0, 0, 1);
        bar->SetText("?");
        item = bar;
        break;
    }
    case 0x412:
        item = new CMenuTextImg(parent, name, id);
        break;
    case 0x40d:
    case 0x411: {
        MenuListBox* list;
        if (type == 0x40d)
            list = new MenuListBox(parent, name, id, 1, 0x14, 5, 2, 0, false);
        else
            list = new MenuHorizListBox(parent, name, id, 1, 0x14, 0, 0);
        int i;
        for (i = 0; i < 4; i++)
            list->SetBackBitmap(i, file, 1, 9);
        for (i = 0; i < 4; i++)
            list->SetItemBitmap(i, file, 1, 9);
        for (i = 0; i < 4; i++)
            list->SetScrollBitmap(i, file, 1, 9);
        list->m_maxItems = 6;
        list->m_visible = 2;
        list->m_focusable = 1;
        list->AddItem("text1");
        list->AddItem("text2");
        list->AddItem("text3");
        list->AddItem("text4");
        list->AddItem("text5");
        item = list;
        break;
    }
    case 0x40e:
        item = new CMenuMovie(parent, name, id);
        break;
    case 0x413:
        item = new CMenuAnimScroll(parent, name, id);
        break;
    default:
        break;
    }
    if (item) {
        ColorToQuat(0xfffffffe, *(Quat*)item->m_tint, true);
        item->MoveTo(0.0f, 200.0f - parent->m_h, 200.0f, 200.0f, 0.0f);
    }
    return item;
}

// Creates the crew model of slot `index` and attaches it to the slot's dummy.
// FUNCTION: SH3 0x00406530
void CGame::AttachSlotModel(int index, CDummySlot* slots, sObject* library, char (*name)[35], int mode,
                            int* types, bool officer, bool flag)
{
    if (!library)
        return;
    int special = 0;
    if (mode == 1) {
        if (m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), flag))
            special = 1;
        if (slots[index].dummy.Get() && strcmp(slots[index].dummy.Get()->name, *name) != 0)
            slots[index].dummy.Assign(NULL, NULL, NULL, 0);
    }
    if (!RequestSlot(index, slots, (ISlotRequester*)library, (intptr_t)name, mode, flag))
        return;
    if (slots[index].object)
        return;
    if (g_crew[types[index]].id == -1 || g_crew[types[index]].m_healthStatus == 2)
        return;
    if (mode == 1 && index > 5 && g_CampaignMode == 3)
        return;
    int head = g_crew[types[index]].m_head;
    char* hands;
    char* body;
    int extra;
    if (index < mode) {
        // The model-0 call takes its three conditional arguments in place (evaluated right to left:
        // hands, body, extra): the nested ?: of the model-1 arm without the lookout and officer cases.
        slots[index].object = m_sim->CreateFigure(
            m_sim->m_gameInfo->m_headSets[0].m_headDat[head],
            m_sim->m_gameInfo->m_headSets[0].m_headTga[head][g_crew[types[index]].m_headTga],
            m_sim->m_gameInfo->m_headSets[0].m_dat[special],
            m_sim->m_gameInfo->m_headSets[0].m_tga[special][special == 1 ? 0 : g_crew[types[index]].m_bodyTga],
            special == 1 ? m_sim->m_gameInfo->m_headSets[0].m_casketDat[1]
                : g_crew[types[index]].m_hasHelmet ? m_sim->m_gameInfo->m_headSets[0].m_helmetDat[head] : NULL,
            special == 1 ? m_sim->m_gameInfo->m_headSets[0].m_casketTga[1]
                : g_crew[types[index]].m_hasHelmet ? m_sim->m_gameInfo->m_headSets[0].m_helmetTga[head] : NULL);
    } else {
        if (mode == 1 && index >= 5)
            hands = m_sim->m_gameInfo->m_headSets[1].m_casketTga[0];
        else if (mode == 1 && special == 1)
            hands = m_sim->m_gameInfo->m_headSets[1].m_casketTga[1];
        else
            hands = officer ? m_sim->m_gameInfo->m_headSets[1].m_hphonesTga[head] : g_crew[types[index]].m_hasHelmet ? m_sim->m_gameInfo->m_headSets[1].m_helmetTga[head] : NULL;
        if (mode == 1 && index >= 5)
            body = m_sim->m_gameInfo->m_headSets[1].m_casketDat[0];
        else if (mode == 1 && special == 1)
            body = m_sim->m_gameInfo->m_headSets[1].m_casketDat[1];
        else
            body = officer ? m_sim->m_gameInfo->m_headSets[1].m_hphonesDat[head] : g_crew[types[index]].m_hasHelmet ? m_sim->m_gameInfo->m_headSets[1].m_helmetDat[head] : NULL;
        extra = special == 1 ? 0 : g_crew[types[index]].m_bodyTga;
        slots[index].object = m_sim->CreateFigure(m_sim->m_gameInfo->m_headSets[1].m_headDat[head], m_sim->m_gameInfo->m_headSets[1].m_headTga[head][g_crew[types[index]].m_headTga],
                                                     m_sim->m_gameInfo->m_headSets[1].m_dat[special], m_sim->m_gameInfo->m_headSets[1].m_tga[special][extra], body, hands);   // logic fix: body then hands as in the model-0 call (sh3.exe shares one call at 0x40690e: uniforms/bodies 5th, coats/hands 6th)
    }
    STAB_RET(!slots[index].object) slots[index].object->local.Init(true, true);   // SIM-217/SH3A-14: CreateFigure returns 0 without the body model: skip the slot
    slots[index].object->local.flag = true;
    ((sObject*)slots[index].dummy.Get())->AddChild(slots[index].object);
    slots[index].object->refcount++;
    SetupSlot(index, slots, types, true);
    strcpy(slots[index].model, g_crew[types[index]].name);
    if (mode == 1 && index < 5)
        AttachModel(index, slots, special == 1 ? "<DMY_Binocular02>" : "<DMY_Binocular01>", "Binocular01");
}

// FUNCTION: SH3 0x004069c0
void CGame::DeleteAllSlotObjects()
{
    int i;
    for (i = 0; i < 6; i++) {
        if (g_SlotsCH_im[i].object) {
            if (g_SlotsCH_im[i].object->parent)
                g_SlotsCH_im[i].object->parent->RemoveChild(g_SlotsCH_im[i].object, false, false);
            g_SlotsCH_im[i].object->DeleteMe();
        }
    }
    for (i = 0; i < 2; i++) {
        if (g_SlotsRA_cn[i].object) {
            if (g_SlotsRA_cn[i].object->parent)
                g_SlotsRA_cn[i].object->parent->RemoveChild(g_SlotsRA_cn[i].object, false, false);
            g_SlotsRA_cn[i].object->DeleteMe();
        }
    }
    if (m_sim->m_gameInfo->m_coningTower == 8)
        DeleteSlotObjects(14, g_SlotsUZO14);
    else
        DeleteSlotObjects(12, g_SlotsUZO12_p);
}

// FUNCTION: SH3 0x00406a70
void CGame::LoadSlotModel(int, int kind)
{
    if (kind != 0) {
        if (kind > 1 && kind <= 4)
            AttachSlotModel(kind - 2, g_SlotsCH_im, m_sim->m_controlRoom, g_NamesCH + (kind - 2), 3, g_TypesCH, 0, 0);
    } else if (m_sim->m_gameInfo->m_coningTower == 8) {
        AttachSlotModel(0, g_SlotsUZO14, m_sim->m_player,
                        m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false) ? g_NamesUZOR14 : g_NamesUZO14, 1, g_TypesUZO14, 0, 0);
    } else {
        AttachSlotModel(0, g_SlotsUZO12_p, m_sim->m_player,
                        m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false) ? g_NamesUZOR12 : g_NamesUZO12, 1, g_TypesUZO12, 0, 0);
    }
}

// Re-attaches the slot models after the equipment changed.
// FUNCTION: SH3 0x00406b70
void CGame::LoadSlotModels(int count, CDummySlot* slots, sObject* library, char (*names)[35], bool attached,
                           int* types, bool keep)
{
    if (!library)
        return;
    for (int i = 0; i < count; i++) {
        if (slots[i].object) {
            if (!keep)
                OnSlotEvent(i, slots, (ISlotRequester*)library, (intptr_t)&names[i], types, count);
            if (g_crew[types[i]].id == -1 || g_crew[types[i]].m_healthStatus == 2) {
                if (slots[i].object) {
                    if (slots[i].object->parent)
                        slots[i].object->parent->RemoveChild(slots[i].object, false, true);
                    slots[i].object->DeleteMe();
                    slots[i].object = NULL;
                    slots[i].model[0] = '\0';
                }
                int which;
                char* name = names[i];
                if (*(int*)(name + 8) == 'HC_u')
                    which = 0;
                else if (*(int*)(name + 7) == 'N_ul')
                    which = 1;
                else if (*(int*)(name + 8) == 'PW_u')
                    which = 2;
                else if (*(int*)(name + 8) == 'AR_u')
                    which = 3;
                else if (*(int*)(name + 8) == 'NS_u')
                    which = 4;
                else if (*(int*)(name + 9) == 'OZU_')
                    which = 5;
                else
                    continue;
                m_sim->m_gameInfo->m_msgLists[which].RemoveAll();
            } else if (strcmp(slots[i].model, g_crew[types[i]].name) != 0) {
                DetachSlot(i, slots);
                AttachSlotModel(i, slots, library, &names[i], attached ? 0 : (count == 6 ? 3 : 1), types, attached, 0);
            }
        } else {
            if (g_crew[types[i]].id != -1 && g_crew[types[i]].m_healthStatus != 2)
                AttachSlotModel(i, slots, library, &names[i], attached ? 0 : (count == 6 ? 3 : 1), types, attached, 0);
        }
    }
}

// Attaches the models of all slots (or only clears them).
// FUNCTION: SH3 0x00406da0
void CGame::SetupSlots(bool attach)
{
    ClearSlots();
    int i;
    for (i = 0; i < 6; i++)
        AttachSlotModel(i, g_SlotsCH_im, m_sim->m_controlRoom, &g_NamesCH[i], 3, g_TypesCH, 0, attach);
    for (i = 0; i < 2; i++)
        AttachSlotModel(i, g_SlotsRA_cn, m_sim->m_radioRoom, &g_NamesRA[i], 0, g_TypesRA, 1, attach);
    if (m_sim->m_gameInfo->m_coningTower == 8) {
        for (i = 0; i < 14; i++)
            AttachSlotModel(i, g_SlotsUZO14, m_sim->m_player,
                            m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), attach) ? &g_NamesUZOR14[i] : &g_NamesUZO14[i], 1,
                            g_TypesUZO14, 0, attach);
    } else {
        for (i = 0; i < 12; i++)
            AttachSlotModel(i, g_SlotsUZO12_p, m_sim->m_player,
                            m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), attach) ? &g_NamesUZOR12[i] : &g_NamesUZO12[i], 1,
                            g_TypesUZO12, 0, attach);
    }
}

// Back from a menu page into the game: normal time (single player), the command panel shown,
// the command context `context` entered (e.g. "Game"), sounds resumed.
// FUNCTION: SH3 0x00406f10
void CGame::ReturnToGame(const char* context)
{
    if (g_pGame->m_sim) {
        IMultiplayerSession* session = GetMultiplayerMaster();
        if (!session || session->GetMode() != 1)
            GetTimeComprManager()->DoCommand(1, 1.0f);
    }
    if (m_panel && !m_panel->running)
        m_panel->Reset();
    EnterContext(context);
    Resume();
}

// Game.obj's tail: the Serialize virtuals of Pages/NetSettings.h as vftable-only inlines (both
// vftables are emitted here, through the inlined CNetSettings ctor).
// FUNCTION: SH3 0x004093c0 CNetText::Serialize
// FUNCTION: SH3 0x00409430 CNetStream::ReadInt
// FUNCTION: SH3 0x00409490 CNetStream::SerializeBytes
// FUNCTION: SH3 0x00409510 CNetStream::WriteByte
// FUNCTION: SH3 0x00409550 CNetStream::ReadByte
// FUNCTION: SH3 0x00409590 CNetSettings::Serialize
// FUNCTION: SH3 0x00409660 CNetStream::WriteString
// FUNCTION: SH3 0x004096f0 CNetStream::ReadString
inline bool CNetText::Serialize(CNetStream* s)
{
    unsigned int n = strlen(m_text) + 1, len = n;
    if (s->writing) s->WriteInt(n); else s->ReadInt(&len);
    STAB_DO(if (!s->writing) { unsigned int full = len; if (len > sizeof(m_text)) len = sizeof(m_text); bool ok = s->SerializeBytes(m_text, len); if (ok && full > len) { if (full - len > s->size - s->pos) { s->error = true; ok = false; } else s->pos += full - len; } if (len < sizeof(m_text)) m_text[len] = 0; m_text[sizeof(m_text) - 1] = 0; return ok; }) return s->SerializeBytes(m_text, len);   // SH3A-03: the peer's length bounded by m_text[1000], the text terminated; A2-EXE-20: the rest of an over-long text skipped (or the error the full read would set)
}
inline bool CNetSettings::Serialize(CNetStream* s)
{
    s->SerializeByte(&m_options[0]);
    s->SerializeByte(&m_options[1]);
    s->SerializeByte(&m_options[2]);
    s->SerializeByte(&m_options[3]);
    s->SerializeByte(&m_options[4]);
    return s->SerializeString(m_missionFile);   // GB-03: the host's option bytes are kept as sent (m_options[4] goes to the sim); their table lookups are bounded at the uses (UpdateInfo, StartGame)
}

// ---------------------------------------------------------------- menu page registry
// One TMenuRuntimeClass<T> per page; the factories (Create) are emitted in this order.
// Each static object adds itself (page ID, default name) to the menu runtime's class list
// (g_MenuFirstClass_f1) before WinMain runs.  CGame::LoadMenus creates a page when the menu
// ini names its ID; without a menu ini CGame::InitMenus creates every registered page.  The
// page ID's top byte identifies the page; its controls use IDs page | n (e.g. 0x12000003).
// The objects themselves (0x5449b8.., 0x50 bytes each) and their initializers (0x51a2b0..)
// are not annotated yet: their .bss order depends on the (unknown) variable names.
// FUNCTION: SH3 0x00406fb0 TMenuRuntimeClass<CPageBackground>::Create
// FUNCTION: SH3 0x0051a2b0 dynamic initializer
// FUNCTION: SH3 0x0051be90 atexit destructor
static TMenuRuntimeClass<CPageBackground> s_rcPageBackground(0xf0000000U, "Page background");
// FUNCTION: SH3 0x00406ff0 TMenuRuntimeClass<CPageForeground>::Create
// FUNCTION: SH3 0x0051a2e0 dynamic initializer
// FUNCTION: SH3 0x0051beb0 atexit destructor
static TMenuRuntimeClass<CPageForeground> s_rcPageForeground_1(0x60000000U, "Page foreground");
// FUNCTION: SH3 0x00407030 TMenuRuntimeClass<CPageMain>::Create
// FUNCTION: SH3 0x0051a310 dynamic initializer
// FUNCTION: SH3 0x0051bed0 atexit destructor
static TMenuRuntimeClass<CPageMain> s_rcPageMain(0x63000000U, "Page main");
// FUNCTION: SH3 0x00407070 TMenuRuntimeClass<CPageGame>::Create
// FUNCTION: SH3 0x0051a340 dynamic initializer
// FUNCTION: SH3 0x0051bef0 atexit destructor
static TMenuRuntimeClass<CPageGame> s_rcPageGame_0i(0x6b000000U, "Page game");
// FUNCTION: SH3 0x004070b0 TMenuRuntimeClass<CPageEventCamera>::Create
// FUNCTION: SH3 0x0051a370 dynamic initializer
// FUNCTION: SH3 0x0051bf10 atexit destructor
static TMenuRuntimeClass<CPageEventCamera> s_rcPageEventCamera(0x23000000U, "Page event camera");
// FUNCTION: SH3 0x004070f0 TMenuRuntimeClass<CPageCareer>::Create
// FUNCTION: SH3 0x0051a3a0 dynamic initializer
// FUNCTION: SH3 0x0051bf30 atexit destructor
static TMenuRuntimeClass<CPageCareer> s_rcPageCareer(0x69000000U, "Page career");
// FUNCTION: SH3 0x00407130 TMenuRuntimeClass<CPageCareerMain>::Create
// FUNCTION: SH3 0x0051a3d0 dynamic initializer
// FUNCTION: SH3 0x0051bf50 atexit destructor
static TMenuRuntimeClass<CPageCareerMain> s_rcPageCareerMain(0x64000000U, "Page career main");
// FUNCTION: SH3 0x00407170 TMenuRuntimeClass<CPageCareerNew>::Create
// FUNCTION: SH3 0x0051a400 dynamic initializer
// FUNCTION: SH3 0x0051bf70 atexit destructor
static TMenuRuntimeClass<CPageCareerNew> s_rcPageCareerNew_8(0x03000000U, "Page career new");
// FUNCTION: SH3 0x004071b0 TMenuRuntimeClass<CPageCareerMenu>::Create
// FUNCTION: SH3 0x0051a430 dynamic initializer
// FUNCTION: SH3 0x0051bf90 atexit destructor
static TMenuRuntimeClass<CPageCareerMenu> s_rcPageCareerMenu_e(0x04000000U, "Page career menu");
// FUNCTION: SH3 0x004071f0 TMenuRuntimeClass<CPageSettingsMenu>::Create
// FUNCTION: SH3 0x0051a460 dynamic initializer
// FUNCTION: SH3 0x0051bfb0 atexit destructor
static TMenuRuntimeClass<CPageSettingsMenu> s_rcPageSettingsMenu_e(0x05000000U, "Page settings menu");
// FUNCTION: SH3 0x00407230 TMenuRuntimeClass<CPageGameplaySettings>::Create
// FUNCTION: SH3 0x0051a490 dynamic initializer
// FUNCTION: SH3 0x0051bfd0 atexit destructor
static TMenuRuntimeClass<CPageGameplaySettings> s_rcPageGameplaySettings_4(0x6e000000U, "Page gameplay settings");
// FUNCTION: SH3 0x00407270 TMenuRuntimeClass<CPageSetPlayerName>::Create
// FUNCTION: SH3 0x0051a4c0 dynamic initializer
// FUNCTION: SH3 0x0051bff0 atexit destructor
static TMenuRuntimeClass<CPageSetPlayerName> s_rcPageSetPlayerName(0x65000000U, "Page SetPlayerName");
// FUNCTION: SH3 0x004072b0 TMenuRuntimeClass<CPageMessage>::Create
// FUNCTION: SH3 0x0051a4f0 dynamic initializer
// FUNCTION: SH3 0x0051c010 atexit destructor
static TMenuRuntimeClass<CPageMessage> s_rcPageMessage_2(0x10000000U, "Page message");
// FUNCTION: SH3 0x004072f0 TMenuRuntimeClass<CPageBarracks>::Create
// FUNCTION: SH3 0x0051a520 dynamic initializer
// FUNCTION: SH3 0x0051c030 atexit destructor
static TMenuRuntimeClass<CPageBarracks> s_rcPageBarracks_j(0x67000000U, "Page barracks");
// FUNCTION: SH3 0x00407330 TMenuRuntimeClass<CPageSettings>::Create
// FUNCTION: SH3 0x0051a550 dynamic initializer
// FUNCTION: SH3 0x0051c050 atexit destructor
static TMenuRuntimeClass<CPageSettings> s_rcPageSettings_s(0x6c000000U, "Page settings");
// FUNCTION: SH3 0x00407370 TMenuRuntimeClass<CPageAudioSettings>::Create
// FUNCTION: SH3 0x0051a580 dynamic initializer
// FUNCTION: SH3 0x0051c070 atexit destructor
static TMenuRuntimeClass<CPageAudioSettings> s_rcPageAudioSettings(0x6d000000U, "Page audio settings");
// FUNCTION: SH3 0x004073b0 TMenuRuntimeClass<CPageSingleMission>::Create
// FUNCTION: SH3 0x0051a5b0 dynamic initializer
// FUNCTION: SH3 0x0051c090 atexit destructor
static TMenuRuntimeClass<CPageSingleMission> s_rcPageSingleMission_rp(0x66000000U, "Page single mission");
// FUNCTION: SH3 0x004073f0 TMenuRuntimeClass<CPageFinal>::Create
// FUNCTION: SH3 0x0051a5e0 dynamic initializer
// FUNCTION: SH3 0x0051c0b0 atexit destructor
static TMenuRuntimeClass<CPageFinal> s_rcPageFinal_cx(0x20000000U, "Page final");
// FUNCTION: SH3 0x00407430 TMenuRuntimeClass<CPageFore>::Create
// FUNCTION: SH3 0x0051a610 dynamic initializer
// FUNCTION: SH3 0x0051c0d0 atexit destructor
static TMenuRuntimeClass<CPageFore> s_rcPageFore_8(0x62000000U, "Page fore");
// FUNCTION: SH3 0x00407470 TMenuRuntimeClass<CPageLogs>::Create
// FUNCTION: SH3 0x0051a640 dynamic initializer
// FUNCTION: SH3 0x0051c0f0 atexit destructor
static TMenuRuntimeClass<CPageLogs> s_rcPageLogs_9g(0x06000000U, "Page Logs");
// FUNCTION: SH3 0x004074b0 TMenuRuntimeClass<CPageUboat>::Create
// FUNCTION: SH3 0x0051a670 dynamic initializer
// FUNCTION: SH3 0x0051c110 atexit destructor
static TMenuRuntimeClass<CPageUboat> s_rcPageUboat_a0(0x07000000U, "Page uboat");
// FUNCTION: SH3 0x004074f0 TMenuRuntimeClass<CPagePatrolHist>::Create
// FUNCTION: SH3 0x0051a6a0 dynamic initializer
// FUNCTION: SH3 0x0051c130 atexit destructor
static TMenuRuntimeClass<CPagePatrolHist> s_rcPagePatrolHist_mc(0x08000000U, "Page PatrolHist");
// FUNCTION: SH3 0x00407530 TMenuRuntimeClass<CPageCareerHist>::Create
// FUNCTION: SH3 0x0051a6d0 dynamic initializer
// FUNCTION: SH3 0x0051c150 atexit destructor
static TMenuRuntimeClass<CPageCareerHist> s_rcPageCareerHist_ut(0x09000000U, "Page CareerHist");
// FUNCTION: SH3 0x00407570 TMenuRuntimeClass<CPageAwards>::Create
// FUNCTION: SH3 0x0051a700 dynamic initializer
// FUNCTION: SH3 0x0051c170 atexit destructor
static TMenuRuntimeClass<CPageAwards> s_rcPageAwards_3c(0x12000000U, "Page Awards");
// FUNCTION: SH3 0x004075b0 TMenuRuntimeClass<CPageUboatAces>::Create
// FUNCTION: SH3 0x0051a730 dynamic initializer
// FUNCTION: SH3 0x0051c190 atexit destructor
static TMenuRuntimeClass<CPageUboatAces> s_rcPageUboatAces_my(0x13000000U, "Page UboatAces");
// FUNCTION: SH3 0x004075f0 TMenuRuntimeClass<CPagePersFiles>::Create
// FUNCTION: SH3 0x0051a760 dynamic initializer
// FUNCTION: SH3 0x0051c1b0 atexit destructor
static TMenuRuntimeClass<CPagePersFiles> s_rcPagePersFiles_dh(0x14000000U, "Page PersFiles");
// FUNCTION: SH3 0x00407630 TMenuRuntimeClass<CPageTransfer>::Create
// FUNCTION: SH3 0x0051a790 dynamic initializer
// FUNCTION: SH3 0x0051c1d0 atexit destructor
static TMenuRuntimeClass<CPageTransfer> s_rcPageTransfer_do(0x15000000U, "Page Transfer");
// FUNCTION: SH3 0x00407670 TMenuRuntimeClass<CPageNavalAcademy>::Create
// FUNCTION: SH3 0x0051a7c0 dynamic initializer
// FUNCTION: SH3 0x0051c1f0 atexit destructor
static TMenuRuntimeClass<CPageNavalAcademy> s_rcPageNavalAcademy_2x(0x0b000000U, "Page Naval_Academy");
// FUNCTION: SH3 0x004076b0 TMenuRuntimeClass<CPageMuseum>::Create
// FUNCTION: SH3 0x0051a7f0 dynamic initializer
// FUNCTION: SH3 0x0051c210 atexit destructor
static TMenuRuntimeClass<CPageMuseum> s_rcPageMuseum_4d(0x0c000000U, "Page Museum");
// FUNCTION: SH3 0x004076f0 TMenuRuntimeClass<CPageLoadCareer>::Create
// FUNCTION: SH3 0x0051a820 dynamic initializer
// FUNCTION: SH3 0x0051c230 atexit destructor
static TMenuRuntimeClass<CPageLoadCareer> s_rcPageLoadCareer_5y(0x17000000U, "Page Load_Career");
// FUNCTION: SH3 0x00407730 TMenuRuntimeClass<CPageEffects>::Create
// FUNCTION: SH3 0x0051a850 dynamic initializer
// FUNCTION: SH3 0x0051c250 atexit destructor
static TMenuRuntimeClass<CPageEffects> s_rcPageEffects_fm(0x02000000U, "Page Effects");
// FUNCTION: SH3 0x00407770 TMenuRuntimeClass<CPageCampaign>::Create
// FUNCTION: SH3 0x0051a880 dynamic initializer
// FUNCTION: SH3 0x0051c270 atexit destructor
static TMenuRuntimeClass<CPageCampaign> s_rcPageCampaign_h6(0x18000000U, "Page Campaign");
// FUNCTION: SH3 0x004077b0 TMenuRuntimeClass<CPageAcademy>::Create
// FUNCTION: SH3 0x0051a8b0 dynamic initializer
// FUNCTION: SH3 0x0051c290 atexit destructor
static TMenuRuntimeClass<CPageAcademy> s_rcPageAcademy_6c(0x19000000U, "Page Academy");
// FUNCTION: SH3 0x004077f0 TMenuRuntimeClass<CPageSaveInGame>::Create
// FUNCTION: SH3 0x0051a8e0 dynamic initializer
// FUNCTION: SH3 0x0051c2b0 atexit destructor
static TMenuRuntimeClass<CPageSaveInGame> s_rcPageSaveInGame_q1(0x1a000000U, "Page SaveInGame");
// FUNCTION: SH3 0x00407830 TMenuRuntimeClass<CPageReplay>::Create
// FUNCTION: SH3 0x0051a910 dynamic initializer
// FUNCTION: SH3 0x0051c2d0 atexit destructor
static TMenuRuntimeClass<CPageReplay> s_rcPageReplay_md(0x1b000000U, "Page Replay");
// FUNCTION: SH3 0x00407870 TMenuRuntimeClass<CPageLoadInMission>::Create
// FUNCTION: SH3 0x0051a940 dynamic initializer
// FUNCTION: SH3 0x0051c2f0 atexit destructor
static TMenuRuntimeClass<CPageLoadInMission> s_rcPageLoadInMission_59(0x1c000000U, "Page LoadInMission");
// FUNCTION: SH3 0x004078b0 TMenuRuntimeClass<CPageVideosettings>::Create
// FUNCTION: SH3 0x0051a970 dynamic initializer
// FUNCTION: SH3 0x0051c310 atexit destructor
static TMenuRuntimeClass<CPageVideosettings> s_rcPageVideosettings_a(0x1d000000U, "Page Videosettings");
// FUNCTION: SH3 0x004078f0 TMenuRuntimeClass<CPageCredits>::Create
// FUNCTION: SH3 0x0051a9a0 dynamic initializer
// FUNCTION: SH3 0x0051c330 atexit destructor
static TMenuRuntimeClass<CPageCredits> s_rcPageCredits_cf(0x1e000000U, "Page credits");
// FUNCTION: SH3 0x00407930 TMenuRuntimeClass<CPageSelMission>::Create
// FUNCTION: SH3 0x0051a9d0 dynamic initializer
// FUNCTION: SH3 0x0051c350 atexit destructor
static TMenuRuntimeClass<CPageSelMission> s_rcPageSelMission_a(0x1f000000U, "Page sel mission");
// FUNCTION: SH3 0x00407970 TMenuRuntimeClass<CPageUboatUpgr>::Create
// FUNCTION: SH3 0x0051aa00 dynamic initializer
// FUNCTION: SH3 0x0051c370 atexit destructor
static TMenuRuntimeClass<CPageUboatUpgr> s_rcPageUboatUpgr(0x2f000000U, "Page UboatUpgr");
// FUNCTION: SH3 0x004079b0 TMenuRuntimeClass<CPageIngameOptions>::Create
// FUNCTION: SH3 0x0051aa30 dynamic initializer
// FUNCTION: SH3 0x0051c390 atexit destructor
static TMenuRuntimeClass<CPageIngameOptions> s_rcPageIngameOptions_1u(0x3d000000U, "Page ingame options");
// FUNCTION: SH3 0x004079f0 TMenuRuntimeClass<CPageHelp>::Create
// FUNCTION: SH3 0x0051aa60 dynamic initializer
// FUNCTION: SH3 0x0051c3b0 atexit destructor
static TMenuRuntimeClass<CPageHelp> s_rcPageHelp_x(0x22000000U, "Page help");
// FUNCTION: SH3 0x00407a30 TMenuRuntimeClass<CPageNavigationMap>::Create
// FUNCTION: SH3 0x0051aa90 dynamic initializer
// FUNCTION: SH3 0x0051c3d0 atexit destructor
static TMenuRuntimeClass<CPageNavigationMap> s_rcPageNavigationMap(0x31000000U, "Page navigation map");
// FUNCTION: SH3 0x00407a70 TMenuRuntimeClass<CPageAttackMap>::Create
// FUNCTION: SH3 0x0051aac0 dynamic initializer
// FUNCTION: SH3 0x0051c3f0 atexit destructor
static TMenuRuntimeClass<CPageAttackMap> s_rcPageAttackMap_z2(0x32000000U, "Page attack map");
// FUNCTION: SH3 0x00407ab0 TMenuRuntimeClass<CPageInterior>::Create
// FUNCTION: SH3 0x0051aaf0 dynamic initializer
// FUNCTION: SH3 0x0051c410 atexit destructor
static TMenuRuntimeClass<CPageInterior> s_rcPageInterior_6t(0x33000000U, "Page interior");
// FUNCTION: SH3 0x00407af0 TMenuRuntimeClass<CPageExterior>::Create
// FUNCTION: SH3 0x0051ab20 dynamic initializer
// FUNCTION: SH3 0x0051c430 atexit destructor
static TMenuRuntimeClass<CPageExterior> s_rcPageExterior_bf(0x34000000U, "Page exterior");
// FUNCTION: SH3 0x00407b30 TMenuRuntimeClass<CPageAttackPeriscope>::Create
// FUNCTION: SH3 0x0051ab50 dynamic initializer
// FUNCTION: SH3 0x0051c450 atexit destructor
static TMenuRuntimeClass<CPageAttackPeriscope> s_rcPageAttackPeriscope_rc(0x26000000U, "Page attack periscope");
// FUNCTION: SH3 0x00407b70 TMenuRuntimeClass<CPageObsPeriscope>::Create
// FUNCTION: SH3 0x0051ab80 dynamic initializer
// FUNCTION: SH3 0x0051c470 atexit destructor
static TMenuRuntimeClass<CPageObsPeriscope> s_rcPageObsPeriscope_kr(0x2b000000U, "Page obs periscope");
// FUNCTION: SH3 0x00407bb0 TMenuRuntimeClass<CPageUZO>::Create
// FUNCTION: SH3 0x0051abb0 dynamic initializer
// FUNCTION: SH3 0x0051c490 atexit destructor
static TMenuRuntimeClass<CPageUZO> s_rcPageUZO_es(0x28000000U, "Page UZO");
// FUNCTION: SH3 0x00407bf0 TMenuRuntimeClass<CPageBinocular>::Create
// FUNCTION: SH3 0x0051abe0 dynamic initializer
// FUNCTION: SH3 0x0051c4b0 atexit destructor
static TMenuRuntimeClass<CPageBinocular> s_rcPageBinocular_35(0x27000000U, "Page binocular");
// FUNCTION: SH3 0x00407c30 TMenuRuntimeClass<CPageCaptainLog>::Create
// FUNCTION: SH3 0x0051ac10 dynamic initializer
// FUNCTION: SH3 0x0051c4d0 atexit destructor
static TMenuRuntimeClass<CPageCaptainLog> s_rcPageCaptainLog_s4(0x35000000U, "Page captain log");
// FUNCTION: SH3 0x00407c70 TMenuRuntimeClass<CPageMissionOrder>::Create
// FUNCTION: SH3 0x0051ac40 dynamic initializer
// FUNCTION: SH3 0x0051c4f0 atexit destructor
static TMenuRuntimeClass<CPageMissionOrder> s_rcPageMissionOrder_h4(0x36000000U, "Page mission order");
// FUNCTION: SH3 0x00407cb0 TMenuRuntimeClass<CPageRadioMessages>::Create
// FUNCTION: SH3 0x0051ac70 dynamic initializer
// FUNCTION: SH3 0x0051c510 atexit destructor
static TMenuRuntimeClass<CPageRadioMessages> s_rcPageRadioMessages_vh(0x37000000U, "Page radio messages");
// FUNCTION: SH3 0x00407cf0 TMenuRuntimeClass<CPageDeckgun>::Create
// FUNCTION: SH3 0x0051aca0 dynamic initializer
// FUNCTION: SH3 0x0051c530 atexit destructor
static TMenuRuntimeClass<CPageDeckgun> s_rcPageDeckgun_00(0x38000000U, "Page deckgun");
// FUNCTION: SH3 0x00407d30 TMenuRuntimeClass<CPage37mmGun>::Create
// FUNCTION: SH3 0x0051acd0 dynamic initializer
// FUNCTION: SH3 0x0051c550 atexit destructor
static TMenuRuntimeClass<CPage37mmGun> s_rcPage37mmGun_4x(0x39000000U, "Page 37mm gun");
// FUNCTION: SH3 0x00407d70 TMenuRuntimeClass<CPage20mmGun>::Create
// FUNCTION: SH3 0x0051ad00 dynamic initializer
// FUNCTION: SH3 0x0051c570 atexit destructor
static TMenuRuntimeClass<CPage20mmGun> s_rcPage20mmGun_8k(0x3a000000U, "Page 20mm gun");
// FUNCTION: SH3 0x00407db0 TMenuRuntimeClass<CPageConsole>::Create
// FUNCTION: SH3 0x0051ad30 dynamic initializer
// FUNCTION: SH3 0x0051c590 atexit destructor
static TMenuRuntimeClass<CPageConsole> s_rcPageConsole_y(0x21000000U, "Page Console");
// FUNCTION: SH3 0x00407df0 TMenuRuntimeClass<CPageRecognitionManual>::Create
// FUNCTION: SH3 0x0051ad60 dynamic initializer
// FUNCTION: SH3 0x0051c5b0 atexit destructor
static TMenuRuntimeClass<CPageRecognitionManual> s_rcPageRecognitionManual_y(0x25000000U, "Page recognition manual");
// FUNCTION: SH3 0x00407e30 TMenuRuntimeClass<CPageGuiEventCamera>::Create
// FUNCTION: SH3 0x0051ad90 dynamic initializer
// FUNCTION: SH3 0x0051c5d0 atexit destructor
static TMenuRuntimeClass<CPageGuiEventCamera> s_rcPageGuiEventCamera_ab(0x24000000U, "Page gui event camera");
// FUNCTION: SH3 0x00407e70 TMenuRuntimeClass<CPageLayout>::Create
// FUNCTION: SH3 0x0051adc0 dynamic initializer
// FUNCTION: SH3 0x0051c5f0 atexit destructor
static TMenuRuntimeClass<CPageLayout> s_rcPageLayout(0x3f000000U, "Page layout");
// FUNCTION: SH3 0x00407eb0 TMenuRuntimeClass<CPageTorpedo>::Create
// FUNCTION: SH3 0x0051adf0 dynamic initializer
// FUNCTION: SH3 0x0051c610 atexit destructor
static TMenuRuntimeClass<CPageTorpedo> s_rcPageTorpedo_hb(0x40000000U, "Page torpedo");
// FUNCTION: SH3 0x00407ef0 TMenuRuntimeClass<CPageShell>::Create
// FUNCTION: SH3 0x0051ae20 dynamic initializer
// FUNCTION: SH3 0x0051c630 atexit destructor
static TMenuRuntimeClass<CPageShell> s_rcPageShell_o0(0x01000000U, "Page shell");
// FUNCTION: SH3 0x00407f30 TMenuRuntimeClass<CPageTDC>::Create
// FUNCTION: SH3 0x0051ae50 dynamic initializer
// FUNCTION: SH3 0x0051c650 atexit destructor
static TMenuRuntimeClass<CPageTDC> s_rcPageTDC_lw(0x3b000000U, "Page TDC");
// FUNCTION: SH3 0x00407f70 TMenuRuntimeClass<CPageGuiReplay>::Create
// FUNCTION: SH3 0x0051ae80 dynamic initializer
// FUNCTION: SH3 0x0051c670 atexit destructor
static TMenuRuntimeClass<CPageGuiReplay> s_rcPageGuiReplay_28(0x5f000000U, "Page Gui Replay");
// FUNCTION: SH3 0x00407fb0 TMenuRuntimeClass<CPageStatus>::Create
// FUNCTION: SH3 0x0051aeb0 dynamic initializer
// FUNCTION: SH3 0x0051c690 atexit destructor
static TMenuRuntimeClass<CPageStatus> s_rcPageStatus_lu(0x2a000000U, "Page status");
// FUNCTION: SH3 0x00407ff0 TMenuRuntimeClass<CPageNetMain>::Create
// FUNCTION: SH3 0x0051aee0 dynamic initializer
// FUNCTION: SH3 0x0051c6b0 atexit destructor
static TMenuRuntimeClass<CPageNetMain> s_rcPageNetMain_eh(0x50000000U, "Page NetMain");
// FUNCTION: SH3 0x00408030 TMenuRuntimeClass<CPageNetLobby>::Create
// FUNCTION: SH3 0x0051af10 dynamic initializer
// FUNCTION: SH3 0x0051c6d0 atexit destructor
static TMenuRuntimeClass<CPageNetLobby> s_rcPageNetLobby_92(0x51000000U, "Page NetLobby");
// FUNCTION: SH3 0x00408070 TMenuRuntimeClass<CPageNetSession>::Create
// FUNCTION: SH3 0x0051af40 dynamic initializer
// FUNCTION: SH3 0x0051c6f0 atexit destructor
static TMenuRuntimeClass<CPageNetSession> s_rcPageNetSession_eb(0x52000000U, "Page NetSession");
// FUNCTION: SH3 0x004080b0 TMenuRuntimeClass<CPageNetSync>::Create
// FUNCTION: SH3 0x0051af70 dynamic initializer
// FUNCTION: SH3 0x0051c710 atexit destructor
static TMenuRuntimeClass<CPageNetSync> s_rcPageNetSync_q5(0x53000000U, "Page net sync");
// FUNCTION: SH3 0x004080f0 TMenuRuntimeClass<CPageNetFinal>::Create
// FUNCTION: SH3 0x0051afa0 dynamic initializer
// FUNCTION: SH3 0x0051c730 atexit destructor
static TMenuRuntimeClass<CPageNetFinal> s_rcPageNetFinal_c1(0x54000000U, "Page net final");
// FUNCTION: SH3 0x00408130 TMenuRuntimeClass<CPageSpectator>::Create
// FUNCTION: SH3 0x0051afd0 dynamic initializer
// FUNCTION: SH3 0x0051c750 atexit destructor
static TMenuRuntimeClass<CPageSpectator> s_rcPageSpectator_am(0x55000000U, "Page Spectator");
// FUNCTION: SH3 0x00408170 TMenuRuntimeClass<CPageNetLogin>::Create
// FUNCTION: SH3 0x0051b000 dynamic initializer
// FUNCTION: SH3 0x0051c770 atexit destructor
static TMenuRuntimeClass<CPageNetLogin> s_rcPageNetLogin_gg(0x56000000U, "Page net login");
// FUNCTION: SH3 0x004081b0 TMenuRuntimeClass<CPageNetSessionSettings>::Create
// FUNCTION: SH3 0x0051b030 dynamic initializer
// FUNCTION: SH3 0x0051c790 atexit destructor
static TMenuRuntimeClass<CPageNetSessionSettings> s_rcPageNetSessionSettings_m0(0x57000000U, "Page net session settings");
// FUNCTION: SH3 0x004081f0 TMenuRuntimeClass<CPageNetGameSettings>::Create
// FUNCTION: SH3 0x0051b060 dynamic initializer
// FUNCTION: SH3 0x0051c7b0 atexit destructor
static TMenuRuntimeClass<CPageNetGameSettings> s_rcPageNetGameSettings_zj(0x58000000U, "Page net game settings");
// FUNCTION: SH3 0x00408230 TMenuRuntimeClass<CPageNetMissionSettings>::Create
// FUNCTION: SH3 0x0051b090 dynamic initializer
// FUNCTION: SH3 0x0051c7d0 atexit destructor
static TMenuRuntimeClass<CPageNetMissionSettings> s_rcPageNetMissionSettings_ce(0x59000000U, "Page net mission settings");
// FUNCTION: SH3 0x00408270 TMenuRuntimeClass<CPageComMain>::Create
// FUNCTION: SH3 0x0051b0c0 dynamic initializer
// FUNCTION: SH3 0x0051c7f0 atexit destructor
static TMenuRuntimeClass<CPageComMain> s_rcPageComMain_f2(0x29000000U, "Page com main");
// FUNCTION: SH3 0x004082b0 TMenuRuntimeClass<CPageComLobby>::Create
// FUNCTION: SH3 0x0051b0f0 dynamic initializer
// FUNCTION: SH3 0x0051c810 atexit destructor
static TMenuRuntimeClass<CPageComLobby> s_rcPageComLobby_k2(0x2c000000U, "Page ComLobby");
// FUNCTION: SH3 0x004082f0 TMenuRuntimeClass<CGroupComStatus>::Create
// FUNCTION: SH3 0x0051b120 dynamic initializer
// FUNCTION: SH3 0x0051c830 atexit destructor
static TMenuRuntimeClass<CGroupComStatus> s_rcGroupComStatus_do(0x3c000000U, "Group com status");
// FUNCTION: SH3 0x00408330 TMenuRuntimeClass<CPageNetResults>::Create
// FUNCTION: SH3 0x0051b150 dynamic initializer
// FUNCTION: SH3 0x0051c850 atexit destructor
static TMenuRuntimeClass<CPageNetResults> s_rcPageNetResults_0l(0x2d000000U, "Page net results");
// FUNCTION: SH3 0x00408370 TMenuRuntimeClass<CPageNetClassament>::Create
// FUNCTION: SH3 0x0051b180 dynamic initializer
// FUNCTION: SH3 0x0051c870 atexit destructor
static TMenuRuntimeClass<CPageNetClassament> s_rcPageNetClassament_xs(0x2e000000U, "Page net classament");

// The dummy-slot tables (initializers 0x51b1b0..; defined after the page registry: the
// initializers run in definition order).
// FUNCTION: SH3 0x0051b1b0 dynamic initializer
// FUNCTION: SH3 0x0051be60 atexit destructor
CDummySlot g_SlotsCH_im[6];          // 0x5462b8
// FUNCTION: SH3 0x0051b1e0 dynamic initializer
// FUNCTION: SH3 0x0051bdd0 atexit destructor
CDummySlot g_SlotsRA_cn[2];          // 0x546510
// FUNCTION: SH3 0x0051b210 dynamic initializer
// FUNCTION: SH3 0x0051be00 atexit destructor
CDummySlot g_SlotsUZO12_p[12];      // 0x5465d8
// FUNCTION: SH3 0x0051b240 dynamic initializer
// FUNCTION: SH3 0x0051be30 atexit destructor
CDummySlot g_SlotsUZO14[14];        // 0x546a88
