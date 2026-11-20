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
class CTorpedo;
class CTDC {
public:
    char _pad_00[0x34];
    bool m_bManualSpeed;            // +0x34
    char _pad_35[0xa4 - 0x35];
    bool m_bLocked;                 // +0xa4

    bool IsTubeSelected(int t);                                                 // 0x4b60a0
    void SetTubeData(int i, int v);                                             // 0x4b6190
    bool IsTubeReady(int t);                                                    // 0x4b61e0
    bool IsTubeBusy(int t);                                                     // 0x4b6230
    int IsSternTube(int t);                                                     // 0x4b62a0
    CTorpedo* GetTorpedo(int t);                                                // 0x4b6310
    int GetTubeCount();                                                         // 0x4b6350
    int CountTorpedoes(int* counts);                                            // 0x4b6370
    bool SetLock(int mode);                                                     // 0x4b6d30
    bool SelectTube(int tube, bool exclusive);                                  // 0x4b6ff0
    void SetManualMode(bool manual);                                            // 0x4b7510
    bool IsManualSpeed() { return m_bManualSpeed; }
    bool IsLocked() { return m_bLocked; }
};

// ---- Mission (MisTargeting.cpp): the player's weapon/targeting object (0x28 bytes; CGame::m_e0, g_pSubWeapon).
struct SContactObject; struct CSubTargeting { CSubTargeting(SContactObject* player, SContactObject* scene, void* mission, void* p); ~CSubTargeting();   // 0x4b4bd0, 0x4b4c20
    CTDC* m_pTDC;                   // +0x00
    int GetTubeCount() { return m_pTDC ? m_pTDC->GetTubeCount() : 0; }
    char _04[0x24 - 0x04]; struct { char _pad[0x24]; MenuFont* font; }* m_pStations;   // +0x24 (CWeaponStations; Game.cpp sets the font)
};
extern CSubTargeting* g_pSubWeapon;                                             // 0x5546c4

// ---- the gui dials (Menu library, Gui/Dials.cpp 0x4a1080..; Reset 0x4a10d0, Update 0x4a2870).
#include "../../Menu/Gui/GuiDials.h"

// ---- PageGame.cpp area (worker C): ini value list parser.
char* ParseIntList(char** p, int* value);                                       // 0x4478f0
char* GetTorpedoName(int type);                                                 // 0x447870

// ---- Game.cpp: more file-local helpers (same declarations as worker F's).
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50
MenuPage* ShowGamePage(unsigned id, bool show, float delay);                     // 0x404400
void ShowNetError(int code);                                                     // 0x40a430 (NetSettings.h)

// CGame's virtual slots 27/28 (Game.h declares EnterGame/LeaveGame non-virtual; request).
struct CGameVirtG {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20(); virtual void _v21(); virtual void _v22(); virtual void _v23();
    virtual void _v24(); virtual void _v25(); virtual void _v26();
    virtual void EnterGame();                       // slot 27 (+0x6c) 0x4086c0
    virtual void LeaveGame();                       // slot 28 (+0x70) 0x408870
};
#define GameVirt() ((CGameVirtG*)g_pGame)

// CGameSim (sObject) slot 9 with one int argument.
struct CGameSimVirtG {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08();
    virtual void Slot9(int);                        // slot 9 (+0x24)
};

// The multiplayer master's slot 9 object (MPMaster.h GetLocal) and the 0xab0440ba interface
// found through it.
struct INetReadyG {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04();
    virtual bool IsReady();                         // slot 5 (+0x14)
};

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
