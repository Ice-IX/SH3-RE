// PagesD_ext.h -- declarations the page TUs of worker D (0x4532d0-0x465b30) need from code
// owned elsewhere.  Each block names its owner; move them to the owner's header once it
// exists (requests listed in TU_MAP_453000-465a00.md).  (sh3.exe.)
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "../../Utils/Utils.h"
#include "../Game.h"
#include "../GameShared.h"
#include "menuruntime.h"            // ../Menubase/ via /I

// ---- sh3commands (SH3Commands) and the menu notification ids
#include "../_pending_game_decls.h"

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
void StopTime(bool stop, bool force);                                            // 0x403f90
MenuPage* ShowGamePage(unsigned id, bool show, float delay);                     // 0x404400
void SetTextLanguage(int lang);                                                  // 0x440cb0
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;  // 0x54499c (Game.cpp)

// Finds an object of the game's menu tree (inline copy of Game.cpp's helper).
static inline sRuntimeInstance* FindGameObject(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// ---- owner unknown (byte referenced by Game.cpp and most page constructors)
extern bool g_5449b4;                   // 0x5449b4  menus built from the menu ini (see PagesC_ext.h)

// ---- menu item factories (TU at 0x4966d0.., owner unknown)
MenuItem* CreateMenuButton(MenuItem* parent, unsigned id, int strIndex);         // 0x4966d0
MenuItem* CreateMenuText(MenuItem* parent, unsigned id, char* text);             // 0x4968c0
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);         // 0x496930
MenuItem* CreateMenuTitle(MenuItem* parent, unsigned id, int format);            // 0x496c40
MenuItem* CreateMenuTextLarge(MenuItem* parent, unsigned id, int strIndex);      // 0x4969a0 (font 3, 0xcdbeb4ff)
MenuItem* CreateMenuTextA(MenuItem* parent, unsigned id, int strIndex);          // 0x496a10 (0xfcf7a1ff)
MenuItem* CreateMenuTextOrange(MenuItem* parent, unsigned id, int strIndex);     // 0x496af0 (font 0, 0xdd5800ff)
MenuItem* CreateMenuScrollText(MenuItem* parent, unsigned id, char* text);       // 0x4970a0 (MenuScrollText)
// Creates a row of `count` buttons (ids id, id+1, ...) into items[]; returns the width used.
float CreateMenuButtonRow(MenuItem* parent, int count, MenuItem** items, unsigned id, int strIndex,
                          float x, float y, float w, float a, float b, float c);  // 0x496f30

// ---- CareerUtils.cpp (0x43deb0-0x44647f; see CareerUtils.h)
// Returns the unit (+0x58: its name string) of a friendly base within `range` of the
// player's position, or NULL.
struct CBaseUnitD {
    char _pad_0[8];
    double m_x, m_y;                    // +0x08
    char _pad_18[0x58 - 0x18];
    char* m_name;                       // +0x58
    char _pad_5c[0x78 - 0x5c];
    int m_heading;                      // +0x78
};
CBaseUnitD* FindNearbyBase(int player, struct CMissionObjectives* objs, int date, int time,
                           float range);                                 // 0x444ca0
extern int g_gameMode;                  // 0x5fd914
// Game.cpp
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50

// ---- player data (other TUs, owners unknown)
extern int g_PlayerRank;                // 0x5f5fa4
extern char g_PlayerName[];             // 0x5f5f60
extern int g_startYear;                 // 0x5f5fb4 (names from game/gameinfo.cpp; worker C calls them g_Player*)
extern int g_startMonth;                // 0x5f5fb8
extern int g_startDay;                  // 0x5f5fbc
