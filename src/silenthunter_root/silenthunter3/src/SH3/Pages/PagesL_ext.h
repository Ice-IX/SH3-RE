// PagesL_ext.h -- declarations the net game/mission settings and Ubi.com pages of worker L
// (0x487350-0x48d1cf) need from code owned elsewhere.  Copied from PagesG_ext.h /
// PagesH_ext.h (each block names its owner).  Only the .cpp files include this.  Part of sh3.exe.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <io.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include "../../Utils/Utils.h"
#include "../../FileManager/FileManager.h"
#include "../../SimData/SimData.h"

// ---- Game.cpp: the shared message box page.
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;                                          // 0x54499c

// ---- Game.cpp: file-local helpers (same declarations as workers F/G/H).
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
int GetSessionState(IMultiplayerSession* session);                              // 0x403f40

inline sRuntimeInstance* FindGameObjectL(unsigned id)     // not static: no unreferenced local copy per object
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}
inline void ReadMissionDate(CIniFile* mis, int* year, int* month) { char section[16]; sprintf(section, "Mission"); *year = mis->GetPrivateProfileInt(section, "Year", 0); *month = mis->GetPrivateProfileInt(section, "Month", 0); }   // FITTED (tc2 pass): only PageAcademy references it (dead code): its literals are Academy's pooled "Month"/"Year"/"Mission"
// The session state and its request objects: NetSettings.h INetState, CNetRequest.

// ---- PageNetSession.cpp (worker H): the text of a list box's selected item.
struct CListBoxH : public MenuListBox {
    char* ItemAt(int i) { return m_items && m_items[i] ? m_items[i] : ""; }
    char* GetSelText();                                                         // 0x4825c0
    char* SelText() { return ItemAt(m_sel); }
};
