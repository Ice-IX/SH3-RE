// PagesC_ext.h -- declarations the TUs of worker C (0x43d330-0x4532d0) need from code
// owned elsewhere.  Each block names its owner; move them to the owner's header once it
// exists (requests listed in TU_MAP_43d800-453000.md).  (sh3.exe; the "worker" letters name
// the reconstruction work packages that split the page code by address range.)
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../Utils/Utils.h"
#include "../_pending_game_decls.h"
#include "../Game.h"
#include "../GameShared.h"
#include "../Timer.h"

// ---- Main.cpp (owner: SH3 agent)
bool DoFrame();                                                                  // 0x401c10

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
extern CMenuFontList* g_pMenuFonts;                                              // 0x544998
extern float g_frameTime_q5;                                                     // 0x5449a0

// ---- owner unknown (byte referenced by Game.cpp and most page constructors)
extern bool g_5449b4;                   // 0x5449b4  true when the menus were built from the menu ini (CGame::LoadMenus); the pages then skip creating their own default controls

// ---- menubase: MenuButton's bitmap setter is folded (ICF) with MenuEditBox::SetPartBitmap
// (0x4d1820, same body).  Request: declare it on MenuButton in menucontrols.h.
inline void SetButtonBitmap(MenuButton* b, int i, char* file, unsigned int texFlags, unsigned int texFormat,
                            float u0, float v0, float u1, float v1)
{
    b->SetPartBitmap(i, file, texFlags, texFormat, u0, v0, u1, v1);   // MenuButton::SetPartBitmap (menucontrols.h)
}

// ---- sh3commands (SH3Commands.cpp)
bool SendCommand(int cmd, int p1, int p2, int p3);                              // 0x50fa20

// ---- the simulation front end (CGameSim, g_pGame->m_sim) and its career, seen with the
// fields these TUs use (Game.cpp declares the same objects with other fields).
// (the career: ../GameShared.h CCareer)
inline CCareer* CareerC() { return (CCareer*)g_pGame->m_sim->m_gameInfo; }
struct CSimUnitC {                      // CGameSim::m_7f8 as the event camera sees it
    char _pad_0[0x94];
    float m_94;                         // +0x94
};
// The simulation front end: CGameSim (../GameShared.h; m_7f8 is seen as CSimUnitC here).
inline CGameSim* SimC() { return g_pGame->m_sim; }

// ---- menu item factories (TU at 0x4966d0.., owner unknown; same declarations as worker D's)
MenuItem* CreateMenuButton(MenuItem* parent, unsigned id, int strIndex);         // 0x4966d0
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex);        // 0x496790
MenuItem* CreateMenuEditBox(MenuItem* parent, unsigned id, char* text);          // 0x496cb0
MenuListBox* CreateMenuListBox(MenuItem* parent, unsigned id, int lines);        // 0x497280
MenuItem* CreateMenuText(MenuItem* parent, unsigned id, char* text);             // 0x4968c0
MenuItem* CreateMenuTextC(MenuItem* parent, unsigned id, char* text);            // 0x496850
// Creates a column of `count` buttons (ids id, id+1, ...) into items[]; returns the height used.
float CreateMenuButtonColumn(MenuItem* parent, int count, MenuItem** items, unsigned id, int strIndex,
                             float x, float y, float w, float dx, float dy, float delay);   // 0x496dc0 (Menu/MenuCtlFactory.cpp)
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);         // 0x496930
MenuRadio* CreateMenuTabRadio(MenuItem* parent, unsigned id, int strIndex, int group);   // 0x496430 ("tab13.tga")
MenuItem* CreateMenuTextA(MenuItem* parent, unsigned id, int strIndex);          // 0x496a10 (static text, colour 0xfcf7a1ff)
MenuItem* CreateMenuTextB(MenuItem* parent, unsigned id, int strIndex);          // 0x496bd0 (static text, colour 0xcdbeb4ff)

// ---- player data (other TUs, owners unknown; worker D declares the first two the same way)
extern char g_PlayerName[];             // 0x5f5f60
extern int g_PlayerRank;                // 0x5f5fa4
extern float g_PlayerRenown;            // 0x5f5fac
extern int g_startYear;                 // 0x5f5fb4
extern int g_startMonth;                // 0x5f5fb8
extern int g_startDay;                  // 0x5f5fbc

// ---- SimData.dll
#include "../../SimData/SimData.h"

// Finds an object of the game's menu tree (inline copy of Game.cpp's helper).
inline sRuntimeInstance* FindGameObjectC(unsigned id)    // not static: no unreferenced local copy per object
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}
// The title bar of the fore page (0x62000000) found with FindGameObjectC.
#include "PageFore.h"   // CPageFore (0x62000000): m_title, m_scroll
inline MenuItem* ForeTitle(sRuntimeInstance* page) { return ((CPageFore*)page)->m_title; }

// ---- Utils.dll GameplaySettings seen with the fields sh3.exe reads (Utils.h does not name them yet)
struct GameplaySettingsC {
    int m_switch[0x11];                 // +0x00  realism switches, one per check box 0x6e020001..
    char _pad_44[0x88 - 0x44];
    bool m_locked[0x11];                // +0x88
};
inline GameplaySettingsC* GameplayC() { return (GameplaySettingsC*)GetGameplaySettings(); }

// ---- the message box (PageMessage.h), Game.cpp's g_pExitPrompt_r3
class CPageMessage;
extern CPageMessage* g_pExitPrompt_r3;  // 0x54499c (Game.cpp)
#define g_pMessageBox g_pExitPrompt_r3
