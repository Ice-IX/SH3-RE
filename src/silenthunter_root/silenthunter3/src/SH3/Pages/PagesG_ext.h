// PagesG_ext.h -- declarations the page TUs of worker G (0x47f8b0-0x490820) need from code
// owned elsewhere.  Each block names its owner; move them to the owner's header once it
// exists (requests listed in TU_MAP_47f800-490820.md).  Only the .cpp files include this.
// (sh3.exe.)  Worker G's TUs are the TDC page and the multiplayer pages; the views declare
// only the members they use, at sh3.exe's offsets.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include "../../Utils/Utils.h"
#include "../../FileManager/FileManager.h"
#include "../../SimData/SimData.h"

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
bool IsTimeStopped();                                                            // 0x4028d0

// ---- sh3commands (SH3Commands.cpp)
bool SendCommand(int cmd, int p1, int p2, int p3);                              // 0x50fa20

// ---- Mission (MisEvTrigObj.h): the torpedo data computer; only what the TDC page calls.
#include "../../Mission/TDC.h"

// ---- Mission (MisTargeting.cpp): the player's weapon/targeting object (0x28 bytes; CGame::m_e0, g_pSubWeapon).
#include "../../Mission/SubTargeting.h"
#include "../../Mission/RadarStation.h"

// ---- the gui dials (Menu library, Gui/Dials.cpp 0x4a1080..; Reset 0x4a10d0, Update 0x4a2870).
#include "../../Menu/Gui/GuiDials.h"

// ---- PageGame.cpp area (worker C): ini value list parser.
char* ParseIntList(char** p, int* value);                                       // 0x4478f0
char* GetTorpedoName(int type);                                                 // 0x447870

// ---- Game.cpp: more file-local helpers (same declarations as worker F's).
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50
MenuPage* ShowGamePage(unsigned id, bool show, float delay);                     // 0x404400
void ShowNetError(int code);                                                     // 0x40a430 (NetSettings.h)

// (CGame::LeaveGame, CGameSim::Action and the client's IClientConnection (0xab0440ba): Game.h, game/GameSim.h,
// Multiplayer/Client.h.)
#include "../../Multiplayer/Client.h"

// ---- Game.cpp: the shared message box page.
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;                                          // 0x54499c

// The session state and its request objects: NetSettings.h INetState, CNetRequest.
inline INetState* NetStateG() { return GetNetState(); }

static inline sRuntimeInstance* FindGameObjectG(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// (INetGame slot 4 Logout, INetState slot 2 GetStatus: NetSettings.h)

// ---- 0x482460: CListBinder (PageNetSession TU)
#include "ListBinder.h"

// ---- Game.cpp: session helpers.  GetSessionState really returns the session's INetState
// (slot 15); Game.cpp types it int.
int GetSessionState(IMultiplayerSession* session);                              // 0x403f40
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
extern bool g_5449b4;                                                           // 0x5449b4 (owner unknown)
extern CIniFile g_MainCfg;                                                      // Main.cpp 0x544698; Connect gets m_szFileName (0x54469c)

// ---- menu item factories (TU at 0x4966d0.., owner unknown; same declarations as worker C's)
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex);        // 0x496790
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);         // 0x496930

// (IMultiplayerSession slots 10/11: MPMaster.h; INetGame slots 16/17: NetSettings.h)
