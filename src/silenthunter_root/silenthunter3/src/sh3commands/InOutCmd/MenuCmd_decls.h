// MenuCmd_decls.h -- sh3.exe-side declarations used by MenuCmd (menu/page
// command handler).  Only as far as MenuCmd observes them; names are
// descriptive (the matcher binds calls by address).
#ifndef SH3COMMANDS_MENUCMD_DECLS_H
#define SH3COMMANDS_MENUCMD_DECLS_H

#include "../_pending_engine_decls.h"

// The game and its pages: CGame (m_children, m_sim, m_barracks, ManStation), the menubase classes (MenuPage,
// CMenuInput g_MenuInput), the event camera page (page id 0x23000000), the simulation and the barracks page.
#include "../../SH3/Game.h"                     // CGame, g_pGame 0x5449b0; menubase (MenuPage, CMenuInput)
#include "../../SH3/Pages/PageEventCamera.h"    // CPageEventCamera
#include "../../game/gameinfo.h"                // CGameInfo (m_bSilentRunning), CGameSim
#include "../../SH3/Pages/PageBarracks.h"       // CPageBarracks::m_3f8

// Recognition manual object (page id 0x25000000; SH3/Pages/PageRecognitionManual.cpp CPageRecognitionManual, no header).
struct CRecognitionManual
{
    char _pad_0x000[0x8c];
    int  m_open;               // +0x8C
};

// The menu system (one instance, g_pMenu; the ctor sets the global itself; Menu/Menu.cpp CMenu, no header).
class CMenu
{
public:
    CMenu(CIniFile *ini);      // 0x4ae030
    ~CMenu();                  // 0x4ad500 (non-virtual)
    void Update();             // 0x4ad920

    char _data[0x1228];
};
extern CMenu *g_pMenu;         // 0x554534


// The player's own contact (g_pOwnContact); its platform is the boat's CSubmarine.
#include "../../Mission/MisContacts.h"
#include "../../Mission/PlatformsInfo.h"

#include "../../Menu/RadioReports.h"
extern CRadioReports *g_pRadioReports;   // 0x55408c

// sh3.exe free functions (cdecl).
sRuntimeInstance *SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int *result);  // 0x402b50
bool IsPageActive(unsigned int id);                              // 0x402b00
sRuntimeInstance *GetGameObject(unsigned int id);                    // 0x4028a0
bool IsTimeStopped();                                            // 0x4028d0 (Game.cpp)
void StopTime(bool stop, bool force);                            // 0x403f90 (Game.cpp)
void IncreaseTimeCompression();                                  // 0x404010
void ReduceTimeCompression();                                    // 0x404080
void NormalTimeCompression();                                    // 0x402900
class MenuPage; MenuPage *ShowGamePage(unsigned int id, bool show, float delay);      // 0x404400
unsigned int GetPageOfCommand(int cmd, int *param);              // 0x4ad7a0
int GetPrevCameraCommand(int cmd);                               // 0x4ad830
void BroadcastMenuCommand(unsigned int msg, int cmd);            // 0x4a38c0

// GameplaySettings / GetGameplaySettings (Utils.dll jmp thunk,
// ?GetGameplaySettings@@YAPAUGameplaySettings@@XZ) come from Utils.h, whose
// layout is not recovered yet (+0x00..+0x8F is padding).  Field accessors for
// the members MenuCmd reads:
#define GPS_FIELD(gs, type, off) (*(type *)((char *)(gs) + (off)))
#define GPS_NO_EXTERNAL_CAMS(gs) GPS_FIELD(gs, int, 0x34)     // +0x34 "no external cameras" realism switch

#endif
