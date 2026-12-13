// PageTorpedo_ext.h -- declarations PageTorpedo.cpp / PageShell.cpp need from code owned
// elsewhere (worker A).  Each block names its owner.  (sh3.exe; the views below only
// declare the members these pages touch.)
#pragma once

// ---- Mission: the player's TDC.
#include "../../Mission/SubTargeting.h"

// ---- Game.cpp / simulation: CGameSim and the career (CCareer = game/gameinfo.h CGameInfo: m_compState,
// m_tubeCounts, m_coningTower, m_guns, m_1da484) come through ../GameShared.h.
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

// ---- the page 0x3f000000 (CPageLayout): its m_174 is the open crew menu / room page.
#include "PageLayout.h"

// ---- the torpedo room of the simulation: the player's wpn_SubTorpedoSys (SUBTORPEDOSYS_CLASSID), its tubes
// (STorpTube), fore / aft rooms (STorpBank) and external reserves (STorpPair); the torpedoes are amun_Torpedo
// (m_nType: the slot picture's frame).  Its slots: vf26 start a reserve transfer, vf27 stop one (-1, -1: all),
// vf29 automatic reload, vf30 load a tube, vf31 unload a tube.
#include "../../Sim/SubTorpedoSys.h"
#include "../../Sim/Torpedo.h"

// ---- the barracks page 0x67000000: CPageBarracks::m_2660 (the conning tower picture) places the strips.
#include "PageBarracks.h"


// ---- the game object 0x07000000 (CPageTorpedo::m_1fc; owner: worker D, 0x45a7d0).
class CPageUboat { public:              // PageUboat.h (the game object 0x07000000)
    void ShowTorpedo(int type);             // 0x45a7d0
};

// ---- Game.cpp: the menu fonts.
extern CMenuFontList* g_pMenuFonts;         // 0x544998

// ---- Game.cpp
MenuPage* ShowGamePage(unsigned id, bool show, float delay);    // 0x404400
