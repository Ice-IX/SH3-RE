// MenuCmd_decls.h -- sh3.exe-side declarations used by MenuCmd (menu/page
// command handler).  Only as far as MenuCmd observes them; names are
// descriptive (the matcher binds calls by address).
#ifndef SH3COMMANDS_MENUCMD_DECLS_H
#define SH3COMMANDS_MENUCMD_DECLS_H

#include "../_pending_engine_decls.h"

// A menu page / interface object (sRefTarget-like; only the slots used here).
class MenuPage      // menubase/menucontrols.h
{ public:
    virtual void _v00();
    virtual void _v01();
    virtual void _v02();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);   // slot 3
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20(); virtual void _v21(); virtual void _v22(); virtual void _v23();
    virtual void Refresh();                                           // slot 24 (+0x60, MenuItem::Refresh; sh3.exe 0x50fc1c)

    bool IsActive();                                                  // 0x4cebd0
};

// Event camera page (page id 0x23000000; SH3/Pages/PageEventCamera.h CPageEventCamera, by its names).
struct CEventCamPage : public MenuPage
{
    char       _pad_0x004[0x108];
    MenuPage *m_camera;       // +0x10C  the "EventCamera" runtime object
    int        m_110;          // +0x110  its answer to the init message -0x60
    char       _pad_0x114[0x11];
    bool       m_bMainView;    // +0x125  the event is shown in the main view
    bool       m_active;       // +0x126  the camera is showing an event
};

// Recognition manual object (page id 0x25000000).
struct CRecognitionManual
{
    char _pad_0x000[0x8c];
    int  m_open;               // +0x8C
};

// The menu system (one instance, g_pMenu; the ctor sets the global itself).
class CMenu
{
public:
    CMenu(CIniFile *ini);      // 0x4ae030
    ~CMenu();                  // 0x4ad500 (non-virtual)
    void Update();             // 0x4ad920

    char _data[0x1228];
};
extern CMenu *g_pMenu;         // 0x554534

class CMenuInput               // menubase menuruntime.h
{
public:
    bool ShowSystemCursor(bool show);  // 0x4ca090
};
extern CMenuInput g_MenuInput;  // 0x565560 (object, menumanagers.cpp)

// Views of CGameInfo (game/gameinfo.h), CGameSim (game/GameSim.h) and CPageBarracks (SH3/Pages/PageBarracks.h),
// by their names.  SH3/Game.h replaces the CGame view once the SH3Commands and GameShared.h CGameInfo hubs are done.
struct CPlayerSub     // CGameInfo
{
    char _pad_0x000[0x1fea5c];
    bool m_bSilentRunning;     // +0x1FEA5C
};
struct CSubSystems    // CGameSim
{
    char        _pad_0x000[0x83c];
    CPlayerSub *m_gameInfo;    // +0x83C
};
struct CDepthControl  // CPageBarracks
{
    char _pad_0x000[0x3f8];
    int  m_3f8;                // +0x3F8  pending surface / dive transfer
};

class CGame
{
public:
    char             _pad_0x000[0x50];
    sRuntimeInstance *m_children;      // +0x50  (MenuItem)
    char             _pad_0x054[0x84];
    CSubSystems      *m_sim;           // +0xD8
    char             _pad_0x0dc[0x24];
    CDepthControl    *m_barracks;      // +0x100

    void ManStation(int station, bool man);    // 0x403c30 (bool: the original tail-jumps with a byte argument)
};
extern CGame *g_pGame;         // 0x5449b0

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
