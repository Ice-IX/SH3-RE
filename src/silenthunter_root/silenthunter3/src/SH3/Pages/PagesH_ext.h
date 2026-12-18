// PagesH_ext.h -- declarations the net lobby/session/sync TUs (0x480f70-0x48644f)
// need from code owned elsewhere.  Copied from PagesG_ext.h / PagesF_ext.h where they exist
// (each block names its owner).  Only the .cpp files include this.  Part of sh3.exe.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include "ListModel.h"

// ---- Game.cpp: file-local helpers (same declarations as workers F/G).
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
intptr_t GetSessionState(IMultiplayerSession* session);                              // 0x403f40
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
extern bool g_bMenusFromIni;                                                           // 0x5449b4 (owner unknown)

// ---- Game.cpp: the shared message box page.
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;                                          // 0x54499c

// ---- Game.cpp: the menu fonts.
extern CMenuFontList* g_pMenuFonts;                                             // 0x544998

// ---- menu item factories (TU at 0x4966d0.., owner unknown)
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex);        // 0x496790
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);         // 0x496930

#include "NetSessionInfo.h"   // CNetSessionInfo: a session of the lobby list

// The session state and its request objects: NetSettings.h INetState, CNetRequest.
#define NetStateH() GetNetState()

static inline sRuntimeInstance* FindGameObjectH(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}
