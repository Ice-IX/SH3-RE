// Game.h -- the game's top-level object (menu runtime + simulation front end), sh3.exe.
// Implemented in Game.cpp (0x402890-0x4093b1, see TU_MAP.md).  CGame derives from the
// menu library's MenuItem (base ctor 0x4cc920 with (0, "Menu", 0)) plus a second base at
// +0xc8 (vptr 0x51de64).  Until the menubase headers use Kernel.h, the base part is
// declared here as padding; names are reconstructed.
#pragma once

#include <windows.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "menucontrols.h"         // MenuItem (../Menubase/, found through /I)

// Objects the game holds that sh3.exe only calls through their vtables.  Slot numbers
// are proven by the calls; the names are placeholders until the classes are known.
class CGameSim;
struct IGamePanel {             // CGame::m_panel (+0xdc), class with ctor 0x50fa50 (sh3commands)
    // constructed as SH3Commands (_pending_game_decls.h; ctor 0x50fa50, sh3commands/SH3Commands.cpp)
    virtual ~IGamePanel(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual void Show();                                // slot 11 (+0x2c)
    virtual void Hide();                                // slot 12 (+0x30)
    virtual void Attach(CGameSim* sim, int, int);       // slot 13 (+0x34)
    char _pad_04[0x3c - 4];
    bool m_visible;             // +0x3c
    char _pad_3d[0x6dc - 0x3d];
};

// The member object at CGame+0x10c (net game settings); its constructor 0x403ee0 is
// emitted in Game.cpp.
#include "Pages/NetSettings.h"
struct ISoundList {             // "Sound.SoundList" runtime instance
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void Pause();                               // slot 16 (+0x40)
    virtual void Resume();                              // slot 17 (+0x44)
};
struct ICameraManager {         // "CameraManager" runtime instance, CGame::m_cameraManager
    virtual void _v00(); virtual void _v01(); virtual void _v02();
    virtual int Query(unsigned id, int a, int b);       // slot 3 (+0x0c)  0xce48e025: float bits
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual void Activate();                            // slot 11 (+0x2c)
    virtual void Release();                             // slot 12 (+0x30)
    virtual void _v13(); virtual void _v14(); virtual void _v15(); virtual void _v16();
    virtual void _v17(); virtual void _v18();
    virtual void SetFreeCamera(int);                    // slot 19 (+0x4c)
};

class CGameSim;                 // CGame::m_sim (+0xd8): the simulation front end
struct CDummySlot;

// Something that can be asked to provide a slot's dummy (slot 16 of its vtable).
struct ISlotRequester {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void Request(class CGame* game, int kind, int);    // slot 16 (+0x40)
};

// The game's pause/resume interface (second base; abstract vtable 0x51de64).
class IGamePause {
public:
    virtual void Pause() = 0;
    virtual void Resume() = 0;
};

// vtable 0x51ef68 (MenuItem part; MenuMaterials 0x51ef5c, MenuText 0x51ef40, IGamePause 0x51ef38).
class CGame : public MenuItem, public IGamePause {
public:
    CGame(unsigned width, unsigned height, HWND hWnd);     // 0x408d50
    virtual ~CGame();                                      // 0x4083e0 (??_G 0x4092a0)

    // MenuItem / sRefTarget overrides
    virtual unsigned int GetClassID();                     // 0x402890  0x404
    virtual bool IsKindOf(unsigned int id);                // 0x408620
    virtual int Message(int msg, unsigned int p1, unsigned int p2);   // 0x4032c0 (attach to dummies)
    virtual void Action(float dt);                         // 0x4040f0
    virtual MenuItem* CloneItem(MenuItem* parent);         // 0x408590  (returns NULL)
    // IGamePause
    virtual void Pause();                                  // 0x403d40
    virtual void Resume();                                 // 0x403d90
    // new virtuals, in vtable order (slots 27..36, checked against vtable 0x51ef68)
    virtual void EnterGame();                              // slot 27 (+0x6c) 0x4086c0
    virtual void LeaveGame();                              // slot 28 (+0x70) 0x408870
    virtual void SetShowFrames(bool show);                 // slot 29 (+0x74) 0x4085b0
    virtual bool GetShowFrames();                          // slot 30 (+0x78) 0x4085a0
    virtual bool SaveMenuIni();                            // slot 31 (+0x7c) 0x402d10
    virtual class CMenuFontList* GetFonts();               // slot 32 (+0x80) 0x4028c0
    virtual MenuItem* CreateControl(int type, MenuItem* parent, const char* name, unsigned int id);   // slot 33 (+0x84) 0x405b80
    virtual int GetScrollSpeed();                          // slot 34 (+0x88) 0x403c50
    virtual void SetScrollSpeed(int value);                // slot 35 (+0x8c) 0x403c60
    virtual void* Get5449ac();                             // slot 36 (+0x90) 0x4085c0

    bool TakeRestartRequest();                             // 0x402a30
    bool CanClose();                                       // 0x402d70
    static void ResetObjects();                            // 0x402d90
    void RenderMenus();                                    // 0x402960
    int LoadFonts(bool defaults);                          // 0x402e20
    void ManStation(int station, bool man);                    // 0x403c30
    void CreateCameraManager();                            // 0x403c70
    void ReleaseCameraManager();                           // 0x403cf0
    void HidePanel();                                      // 0x403d10
    void AttachToSlots(sRefTarget* obj, int count, CDummySlot* slots, char (*names)[35]);   // 0x403020
    bool RequestSlot(int index, CDummySlot* slots, ISlotRequester* requester, int, int mode, bool flag);  // 0x4033c0
    void DetachSlot(int index, CDummySlot* slots);         // 0x403450
    void AttachModel(int index, CDummySlot* slots, char* dummyName, char* modelName);   // 0x403490
    void DeleteSlotObjects(int count, CDummySlot* slots);  // 0x403540
    void SetupSlot(int index, CDummySlot* slots, int* types, bool active);  // 0x403580
    void SetupAllSlots();                                  // 0x403780
    void OnSlotEvent(int index, CDummySlot* slots, ISlotRequester* requester, int, int* types, int event);  // 0x403820
    void DetachSlotCH(int index);                          // 0x403940
    void DetachSlotRA(int index);                          // 0x403990
    void DetachSlotUZO(int index);                         // 0x4039e0
    void ClearSlots();                                     // 0x403a80
    void DetachAllSlots();                                 // 0x403b30
    void DeleteAllSlotObjects();                           // 0x4069c0
    void HandleEscape();                                   // 0x404480
    void LoadAllSlotModels();                              // 0x408b90
    void LoadSlotModels(int count, CDummySlot* slots, sObject* library, char (*names)[35], bool attached,
                        int* types, bool keep);                             // 0x406b70
    void AttachSlotModel(int index, CDummySlot* slots, sObject* library, char (*names)[35], int, int* types, bool,
                         bool);                            // 0x406530
    void LoadSlotModel(int, int kind);                     // 0x406a70
    void ReturnToGame(const char* context);                // 0x406f10
    void SetupSlots(bool attach);                          // 0x406da0
    void InitMenus();                                      // 0x408650
    bool LoadMenus();                                      // 0x4047b0
    void Activate(bool active);                            // 0x409330
    void Update(float dt, bool render);                    // 0x408a40
    int Idle();                                            // 0x4092c0
    void StartTimer();

    // The pointers below are owned by CGame (created in the ctor or EnterGame, deleted in the
    // dtor or LeaveGame); the cached page pointers m_pageGame.. are children of the menu tree.
    sRuntimeInstance* m_label;          // +0xcc  "Label" runtime instance
    sRefTarget* m_sound;                // +0xd0  "SHSound" runtime instance
    sRuntimeInstance* m_multiplayer;    // +0xd4  "Multiplayer.Master" runtime instance
    CGameSim* m_sim;                    // +0xd8  (0x94c bytes) the simulation: scene, camera, career/game info
    IGamePanel* m_panel;                // +0xdc  the in-game command panel (SH3Commands)
    struct CSubTargeting* m_e0;         // +0xe0 (Mission/MisTargeting.cpp; Pages/PagesG_ext.h)
    ICameraManager* m_cameraManager;    // +0xe4
    class CPlatformsInfo* m_platforms;  // +0xe8  (Mission/PlatformsInfo.h's class key)
    class CRadioReports* m_ec;                 // +0xec
    sRuntimeInstance* m_pageGame;       // +0xf0  0x6b000000
    sRuntimeInstance* m_pageMain;       // +0xf4  0x63000000
    sRuntimeInstance* m_page20;         // +0xf8  0x20000000
    sRuntimeInstance* m_page54;         // +0xfc  0x54000000
    class CPageBarracks* m_barracks;    // +0x100 0x67000000 "Page barracks"
    sRuntimeInstance* m_page31;         // +0x104 0x31000000
    class CPageStatus* m_page2a;        // +0x108 0x2a000000 "Page status" (Pages/PageStatus.h)
    CNetSettings m_net;                 // +0x10c
    unsigned m_width;                   // +0x65c
    unsigned m_height;                  // +0x660
    bool m_664;                         // +0x664  Escape already handled while the key is held
    char _pad_665[3];
    HWND m_hWnd;                        // +0x668
    int m_66c;                          // +0x66c  id of the background Win32 timer (0: none)
    CIniFile m_menuIni;                 // +0x670  data/menu/menu_%d_%d.ini
    int m_79c;                          // +0x79c  result of the per-frame Tex.Eval()
    unsigned m_7a0;                     // +0x7a0  0x63000000 (page id) the page LeaveGame returns to; the career pages set it
    bool m_7a4;                         // +0x7a4  flag of the last slot request (passed to CGameSim::IsInRange)
};

extern CGame* g_pGame;      // 0x5449b0

void RequestQuit();         // 0x402a60
