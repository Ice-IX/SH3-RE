// PageTorpedo_ext.h -- declarations PageTorpedo.cpp / PageShell.cpp need from code owned
// elsewhere (worker A).  Each block names its owner.  (sh3.exe; the views below only
// declare the members these pages touch.)
#pragma once

// ---- Mission (MisEvTrigObj.cpp / MisContacts.cpp): the player's TDC.
class CTDC {
public:
    bool IsTubeReady(int t);                // 0x4b61e0
    bool IsTubeBusy(int t);                 // 0x4b6230 (MisEvTrigObj.cpp)
    int GetTubeCount();                     // 0x4b6350
};
struct CSubTargeting {
    CTDC* m_pTDC;                           // +0x00
};
extern CSubTargeting* g_pSubWeapon;         // 0x5546c4 (MisContacts.cpp)

// ---- Game.cpp / simulation: CGameSim and the career (CCareer: m_30, m_fwdUpgrades,
// m_aftUpgrades, m_boatType, m_guns, m_1da484) are in ../GameShared.h.
#include "../GameShared.h"

extern int g_gameMode;                      // 0x5fd914
bool IsTimeStopped();                       // 0x4028d0 (Game.cpp)
extern int g_CampaignMode;                  // 0x5f603c
extern int g_subVersion;                  // 0x5f6040
extern int g_startYear;                     // 0x5f5fb4 (game/gameinfo.cpp)

// ---- the torpedo room configuration per boat type: SSubAmmoCfg g_subAmmoCfg (../GameShared.h).
// The shell page's ammunition defaults and slot counts are two arrays of game/gameinfo.cpp (gameinfo_decls.h); the
// g_<address> names are this page's views of their elements (fableL4: the names bind to the defining objects).
extern int g_maxAmmoPerSlot[4];             // 0x566a2c  [SUBMARINE_AMMOLIMITS%d] "MaxAmmoPerSlot"
extern int g_shellSlots[12];                // 0x566a3c  [SUBMARINE_AMMO%d] "ShellSlots": first unused shell slot per room config
#define g_566a2c g_maxAmmoPerSlot[0]        // 0x566a2c
#define g_566a30 g_maxAmmoPerSlot[1]        // 0x566a30
#define g_566a34 g_maxAmmoPerSlot[2]        // 0x566a34
#define g_566a38 g_maxAmmoPerSlot[3]        // 0x566a38
#define g_566a3c g_shellSlots               // 0x566a3c

// ---- the page 0x3f000000 (owner unknown): holds the torpedo page at +0x174.
struct CPage3f : public MenuPage {
    char _pad_108[0x174 - 0x108];
    MenuItem* m_174;                        // +0x174
};

// ---- the torpedo room of the simulation (sub-object 0x372026e5 of the model library
// CGameSim::m_7f8; owner unknown).
struct CTorpTube {                          // 0x38 bytes
    void* m_torp;                           // +0x00
    char _pad_04[0x14 - 0x04];
    float m_14;                             // +0x14  > 0: reloading  (CPageTorpedo::Action shows tubes with
                                            //        m_14 > 0 as fore tubes, the others as aft tubes)
    char _pad_18[0x28 - 0x18];
    float m_28;                             // +0x28  reload time left
    bool m_2c;                              // +0x2c  loaded
    char _pad_2d[0x38 - 0x2d];
};
struct CTorpGroup {                         // 0x20 bytes: 0 fore, 1 aft  (internal reload positions)
    int m_count;                            // +0x00  positions
    void** m_torps;                         // +0x04  torpedo per position (NULL empty)
    float m_scale;                          // +0x08  tube reload duration (scales the remaining fraction)
    float m_0c;                             // +0x0c  container transfer duration (same use)
    int _10;
    float* m_14;                            // +0x14
    char _pad_18[8];
};
struct CTorpRack {                          // 0x0c bytes  external containers: 0 fore, 1 aft
    int m_count;                            // +0x00
    void** m_torps;                         // +0x04
    float* m_times;                         // +0x08  remaining transfer fraction per container
};
struct CTorpRoom {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64();
    virtual void LoadFromRack(int rack, int idx);   // +0x68  (Message 0x40e610: rack 0 fore, 1 aft)
    virtual void Update(int a, int b);      // +0x6c
    virtual void _v70();
    virtual void SetAutoReload(bool on);    // +0x74  (the check box 0x40000007)
    virtual void LoadTube(int tube, int slot);  // +0x78
    virtual void UnloadTube(int tube);      // +0x7c
    char _pad_04[0x50 - 0x04];
    bool m_50;                              // +0x50
    char _pad_51[0xac - 0x51];
    CTorpTube* m_tubes;                     // +0xac
    int m_nTubes;                           // +0xb0
    CTorpGroup m_groups[2];                 // +0xb4
    CTorpRack m_racks[2];                   // +0xf4
};

// ---- the barracks page 0x67000000 (owner: worker O, PageBarracks.h): +0x2660 the conning
// tower picture.
struct CBarracksView {
    char _pad_0[0x2660];
    MenuItem* m_2660;                       // +0x2660
};

// A torpedo slot of the simulation (owner unknown): +0xa8 its frame.
struct CTorpSlotInfo {
    char _pad_0[0xa8];
    int m_frame;                            // +0xa8
};

// ---- the game object 0x07000000 (CPageTorpedo::m_1fc; owner: worker D, 0x45a7d0).
class CPageUboat { public:              // PageUboat.h (the game object 0x07000000)
    void ShowTorpedo(int type);             // 0x45a7d0
};

// ---- Game.cpp: the menu fonts.
extern CMenuFontList* g_pMenuFonts;         // 0x544998

// ---- Game.cpp
MenuPage* ShowGamePage(unsigned id, bool show, float delay);    // 0x404400
