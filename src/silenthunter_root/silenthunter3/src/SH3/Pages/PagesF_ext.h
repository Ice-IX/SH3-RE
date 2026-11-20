// PagesF_ext.h -- declarations the page TUs of worker F (0x473850-0x47f8b0) need from code
// owned elsewhere.  Each block names its owner; move them to the owner's header once it
// exists (requests listed in TU_MAP_473d00-47f800.md).
// (sh3.exe.)  Worker F's pages are the in-game stations: maps, periscopes / UZO / binoculars,
// exterior / interior views, gun pages, recognition manual, plus several log / help pages.
// The views below declare only the members these pages use; offsets are sh3.exe's.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include "../../Utils/Utils.h"

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
bool IsTimeStopped();                                                            // 0x4028d0
bool IsPageActive(unsigned id);                                                  // 0x402b00
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
char* GetMenuString(int id);                                                     // 0x403ed0
void StopTime(bool stop, bool force);                                            // 0x403f90
MenuPage* ShowGamePage(unsigned id, bool show, float delay);                     // 0x404400
extern bool g_b5449a8_y9;                                                        // 0x5449a8  (when set the gun pages skip their menu controls)
extern bool g_bQuitGame;                                                         // 0x5449a9

// CGame::m_cameraManager seen with the slot the pages use (Game.h names it _v03).
struct ICameraManagerF {
    virtual void _v00(); virtual void _v01(); virtual void _v02();
    virtual int Query(unsigned id, int a, int b);                               // slot 3 (+0x0c)
};
inline ICameraManagerF* CameraManager() { return (ICameraManagerF*)g_pGame->m_cameraManager; }

// ---- sh3commands (SH3Commands.cpp)
bool SendCommand(int cmd, int p1, int p2, int p3);                              // 0x50fa20
// static SH3Commands::GetCommandName (requested for _pending_game_decls.h); same call code.
// SH3Commands::GetCommandName(int cmd)                                          // 0x50f2f0
// SH3Commands::GetCommandID(name)                                                // 0x50f1c0

// ---- the external view's unit picker (class at 0x4a2a00-0x4a3200, owner unknown).
struct CViewUnit {
    char _pad_00[0x2c];
    int m_2c;                       // +0x2c
    char _pad_30[0x44 - 0x30];
    char m_name[0x24];              // +0x44
    bool m_68;                      // +0x68
};
class CUnitPicker {
public:
    CViewUnit* m_selected;          // +0x00
    int m_4;                        // +0x04
    CViewUnit* Pick(sCamera* cam, int x, int y, bool flag);                     // 0x4a2ec0
    static void SetTarget(int unit);                                            // 0x4a2a30
    void Reset();                                                               // 0x4a2c60
    void Update(float dt);                                                      // 0x4a2c70
    bool IsSelectable(CViewUnit* u);                                            // 0x4a2d00
    bool IsDragging();                                                          // 0x4a2d50
    void Draw(void* cam);                                                       // 0x4a3100
};
extern CUnitPicker* g_pUnitPicker;                                              // 0x5543e4

// ---- Mission (MisContacts.cpp): the player's weapon/targeting object.
class CTorpedo { public:            // Mission MisEvTrigObj.h
    char _pad_00[0xa8];
    int m_type;                     // +0xa8  string id - 0x3d4
};
class CTDC {
public:
    int IsSternTube(int t);                                                     // 0x4b62a0
    CTorpedo* GetTorpedo(int t);                                                // 0x4b6310
    int GetTubeCount();                                                         // 0x4b6350
};
struct CSubTargeting {
    CTDC* m_pTDC;                   // +0x00
    bool LockTDC(); void* GetSelectionB();                                      // 0x4b4750, 0x4b4110
    struct sUnitContact* FindContactInView(struct SCamera* cam, bool normalize);  // 0x4b4530
};
extern CSubTargeting* g_pSubWeapon;                                             // 0x5546c4

// Something reached through g_pSubWeapon->GetSelectionB() (slot 16 gives its data).
struct ISelection {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual char* GetData();                                                    // slot 16 (+0x40)
};

// ---- PageGame.cpp (worker C): sweep callback, vtable 0x52122c.  The constructor is
// inlined at these call sites.  Shared with Mission/MisUnits.cpp (ShowUnitObject).
#include "../MessageFinder.h"
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// ---- Mission (MisSelection.cpp): the contacts selected for the guns, the highlighted one.
struct CVec3 { float v[3]; };
struct CContactGeom { char _pad_00[0x90]; float m_pos[3]; };                    // +0x90
struct CContactObj { char _pad_00[0x28]; CContactGeom* m_geom; };               // +0x28
struct CContactView { char _pad_00[0x2c]; CContactObj* m_obj; };                // +0x2c
struct SGunContact {
    char _pad_00[0xf8];
    CContactView* m_view;           // +0xf8
};
struct sUnitContact;
#include "../../Mission/GunTargets.h"   // g_pDeckTarget 0x5547f4, g_pAAGunTarget 0x5547f8 (MisSelection.cpp)
// (the two gun targets: one declaration for MisSelection, MisFight and the pages)
extern sUnitContact* g_pHighlighted;                                            // 0x5547e8

// ---- menu utilities TU (0x446480-0x448d4f): DrawCross, DrawMarker, DrawDial... in MenuUtils.h
#include "MenuUtils.h"

// ---- font.cpp (MenuFont, outside menubase): the members the console uses.
class CFontBase {
public:
    virtual ~CFontBase();
    virtual void _v1();
    virtual int DrawText(void* cam, float x, float y, float w, float h, char* text,
                         unsigned short format, unsigned int color, float sx, float sy,
                         int a, int* totalLines, int* visibleLines, int firstLine);    // slot 2
    int GetLinesFit(float h, float scale);                                  // 0x50de00
    int ComputeLines(float x, float y, float w, float h, char* text, unsigned short format,
                   float sx, float sy);                                         // 0x50e280
};

// ---- the navigation / attack map view (map TU 0x4a3880-0x4ab000, owner unknown).
class CMapTools {
public:
    int SetTool(int a, int tool);                                               // 0x4aac30 (returns m_cur; Menu/NavMap.cpp)
    void Clear();                                                               // 0x4aafc0
};
class CMapView {
public:
    virtual void _v00();
    virtual char* GetName();                                    // slot 1
    virtual int GetCommand();                                   // slot 2
    virtual void Reset();                                       // slot 3
    virtual void Action(float dt);                              // slot 4
    virtual void Draw(void* cam);                               // slot 5
    virtual void Release();                                     // slot 6
    virtual void ResetView();                                   // slot 7
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual void Show();                                        // slot 11
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void Track(float x, float y, int flags);            // slot 20
    virtual void _v21(); virtual void _v22();
    virtual void Zoom(bool in, bool wrap, bool b);          // slot 23 (Menu/NavMap.cpp 0x4a39b0)
    virtual void SetZoom(bool in);                              // slot 24
    virtual long GetRange();                                    // slot 25
    float GetCursorX();                                                         // 0x4a5960
    float GetCursorY();                                                         // 0x4a5980
    char _pad_04[0x2c - 4];
    int m_width;                    // +0x2c
    char _pad_30[0xe0 - 0x30];
    CMapTools* m_tools;             // +0xe0
    bool m_e4;                      // +0xe4
};
CMapView* GetMapView(int id);                                                   // 0x4a3880
extern sMaterial* g_pMapBackground[9];                                          // 0x554440

// ---- sh3commands / menu system: the command bound to a menu item.
int GetItemCommand(unsigned int itemID);                                        // 0x4ad770

// ---- the player's boat (0x554698, MisContacts.cpp's g_pOwnContact).
struct sUnitContactF { char _pad_00[0x64]; float m_heading; };                // +0x64  degrees
extern sUnitContact* g_pOwnContact;                                            // 0x554698

// ---- Mission (MisUnitsConfig.cpp): the gun targeting at g_pSubWeapon + 0x20.
class CGunTargeting {
public:
    char _pad_00[0x14];
    int m_14;                       // +0x14  target
    char _pad_18[0x20 - 0x18];
    int m_class;                    // +0x20  1, 2: target class
    bool IsActive();                                                            // 0x4bbd80
    float GetElevation(bool* busy);                                             // 0x4bbdf0
    void NextClass();                                                           // 0x4bbf10
    void ReportTarget();                                                        // 0x4bbf30
};
inline CGunTargeting* GunTargeting() { return *(CGunTargeting**)((char*)g_pSubWeapon + 0x20); }

// ---- interior compartments: the map views (Menu library, NavMap.cpp).
extern int g_nMapViews;                                                         // 0x554474
extern CMapView** g_mapViews;                                                   // 0x554478
// SH3Commands::s_pSH3Commands                                                   // 0x6307b8 (Mission)
extern Quat g_White;                                                            // 0x53cbc0 {1,1,1,1}

// ---- menu utilities TU (0x446480-0x448d4f / 0x449xxx, worker C): log text pages.
struct CLogMessage; void LayoutLogText(CLogMessage* list, MenuItem* item, int* stamp, int value, char* buffer);   // 0x4497b0
void CountLogPages(int* pages, CLogMessage* list, MenuItem* item);              // 0x449850
void DrawLogText(void* cam, int page, int pages, MenuItem* item, CLogMessage* list, char* buffer);   // 0x4498c0

// ---- the radio reports (0x491000-0x493000; menu texts 4030/4031 "Send Status/Contact Report").
class CRadioReports {
public:
    void OnPatrolEnd(CGameSim* sim);                                            // 0x490db0
    void SendPatrolReport(CGameSim* sim);                                       // 0x491020
    bool HasPendingReport();                                                    // 0x491a00
    void SendContactReport(CGameSim* sim);                                      // 0x492a30
};
extern CRadioReports* g_pRadioReports;                                          // 0x55408c (PageNetClassament.cpp)

// ---- mission log message lists (CGameSim::m_7ec + 0x27c8 / 0x27d8, Mission).
struct CLogMessage {
    virtual void _v0(); virtual void _v1();
    virtual bool IsValid(int);                      // slot 2
    CLogMessage* m_next;            // +0x04
    char _pad_08[0x14 - 0x08];
    char* m_text;                   // +0x14
    char* m_title;                  // +0x18
};
// The two lists are CLogbook objects (../GameShared.h, Mission/Logging.h): m_nCount +0x04,
// m_pFirst +0x0c, GetEntry 0x4b7e20 (Logging.cpp).  Their entries are read through the
// CLogMessage view above (CLogText fields; the casts are code-neutral).  The former CLogList
// view bound its Get(int) to 0x4b7e20 as well, a second symbol for Logging's GetEntry that
// nothing defines once Logging.obj is linked as a full member.


