// PagesH_ext.h -- declarations the net lobby/session/sync TUs of worker H (0x480f70-0x48644f)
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
int GetSessionState(IMultiplayerSession* session);                              // 0x403f40
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
extern bool g_5449b4;                                                           // 0x5449b4 (owner unknown)

// ---- Game.cpp: the shared message box page.
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;                                          // 0x54499c

// ---- Game.cpp: the menu fonts.
extern CMenuFontList* g_pMenuFonts;                                             // 0x544998

// ---- menu item factories (TU at 0x4966d0.., owner unknown; same declarations as worker C's)
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex);        // 0x496790
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);         // 0x496930

// A session of the LAN/Ubi.com lobby list (INetState::GetSession).
struct CNetSessionInfo {
    char m_name[0x122];         // +0x000  session name
    char m_password[0x61];      // +0x122
    bool m_infoError;           // +0x183  the session's description could not be read
    int m_players;              // +0x184
    int m_maxPlayers;           // +0x188
    int _18c;                   // +0x18c
    bool m_inProgress;          // +0x190  the game has started: cannot be joined (error 5009)
    bool m_locked;              // +0x191  needs a password
    int m_gameType;             // +0x194  session type (CNetSettings::m_3c)
    int m_198;                  // +0x198  realism preset (CNetSettings::m_40[0])
    int _19c;                   // +0x19c
    unsigned int m_ping;        // +0x1a0
    int m_id;                   // +0x1a4  key of the list model
};

// The session state and its request objects: NetSettings.h INetState, CNetRequest.
#define NetStateH() GetNetState()

static inline sRuntimeInstance* FindGameObjectH(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}
