// PagesK_ext.h -- declarations the page TUs of worker K (Effects, Campaign, Academy,
// SaveInGame; 0x46bc20-0x4708bf) need from code owned elsewhere.  Each block names its
// owner; move them to the owner's header once it exists (requests in TU_MAP_46bc20-4708bf.md).
// Image: sh3.exe (header only).
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../../Utils/Utils.h"
#include "menuruntime.h"            // ../Menubase/ via /I

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
bool IsTimeStopped();                                                            // 0x4028d0

class CGameEventListener;

// ---- the effects page's views of engine objects (fields seen in sh3.exe)
// What a controller answers to message 0x95bc8d4: its list of game event listeners.
struct IGameEventSourceK {
    virtual void vf0();
    virtual void AddListener(CGameEventListener* l);        // [1]
    virtual void RemoveListener(CGameEventListener* l);     // [2]
};
// The emitter found under the event's object (class 0x368b14fe).
struct CEffectEmitterK {
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6(); virtual void v7();
    virtual void v8();
    virtual float GetLevel(float dist, int a, int b);      // [9]
    char _pad_04[0x28 - 4];
    float m_28;                                             // +0x28
};
// The event passed to CPageEffects::OnEvent.
struct SGameEventK {
    float m_pos[3];                                         // +0x00
    char _pad_0c[0x44 - 0x0c];
    sObject* m_44;                                          // +0x44
};
// CGameSim's fade fields
struct CEffectsSimK {
    char _pad_0[0x900];
    int m_900;                                              // +0x900  fade mode (2)
    float m_904;                                            // +0x904  fade level
};

// ---- player / game data (gameinfo.cpp and other TUs; names as in PagesI_ext.h)
extern char g_PlayerName[];             // 0x5f5f60
extern int g_PlayerRank;                // 0x5f5fa4
extern int g_startYear;                 // 0x5f5fb4  current game date
extern int g_startMonth;                // 0x5f5fb8
extern int g_startDay;                  // 0x5f5fbc
extern int g_startHour;                 // 0x5f5fc0
extern int g_startMinute; struct SCareerMedals; extern SCareerMedals g_5f5fc8;   // 0x5f5fc4; 0x5f5fc8 (game/gameinfo.cpp: the days in base, then the awarded medals, one object)
#define g_daysAtBase (*(int *)&g_5f5fc8)    // 0x5f5fc8  (name invented) days already spent in port
extern int g_CampaignMode;              // 0x5f603c
extern int g_subVersion;              // 0x5f6040
extern int g_gameMode;                  // 0x5fd914
#include "../../FileManager/FileManager.h"
extern CIniFile g_patrolsIni;           // 0x5fdde8  <player>\Patrols.cfg (gameinfo.cpp)
extern CIniFile g_playerSubIni_7;       // 0x5fed58  (gameinfo.cpp)
extern CIniFile g_MainCfg;              // 0x544698  (Main.cpp)
extern char g_customMission[];          // 0x5fd208  (gameinfo.cpp)
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;  // 0x54499c (Game.cpp)

// ---- SimData.dll
void AddMinutesToDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);

// ---- worker C's range: career utilities (names invented unless known)
void UpdateCareerStatus();              // 0x4412d0
void UpdateFlotillaBase();              // 0x443060  sets the base of the selected flotilla
void LoadPlayerSubmarine(bool);         // 0x444e80
void SaveCareer();                      // 0x4416c0
void PrepareCareerStart();              // 0x440900
bool CheckCareerStart();                // 0x4447f0
void UpdateCareerDate();                // 0x442a80
void ReloadCareerState();               // 0x43eca0
void UpdateCareerRank();                // 0x440f10
class CPageBarracks { public:           // the barracks page 0x67000000 (also CGame::m_100): the two members of PageBarracks.h's class these pages call, under the definer's names (was the view CPage67K: Prepare / ReloadCrew, two alias names of the exact-array link; fableL7)
    void ResetCrewState();              // 0x435300
    void ReloadOfficerFaces();          // 0x435950
};
#include "../_pending_game_decls.h"     // SH3Commands
void StopTime(bool stop, bool force);   // 0x403f90 (Game.cpp)
MenuPage* ShowGamePage(unsigned id, bool show, float delay);    // 0x404400 (Game.cpp)
bool SendCommand(int cmd, int p1, int p2, int p3);              // 0x50fa20 (sh3commands)

// ---- the career object (game/gameinfo.h's CGameInfo at CGameSim+0x83c): CCareer, SPatrol,
// SCareer, SGunCfg and CLogbook: game/gameinfo.h (through ../GameShared.h).
inline CCareer* CareerK()
{
    return (CCareer*)g_pGame->m_sim->m_gameInfo;
}
// Note: CareerK() and the written-out cast ((CCareer*)g_pGame->m_sim->m_gameInfo) do not
// compile alike (CSE / register choice); PageCampaign.cpp's CAREER macro and
// PageSaveInGame.cpp's SetupDirs need the written-out form.

// Finds an object of the game's menu tree (inline copy of Game.cpp's helper).
static inline sRuntimeInstance* FindGameObjectK(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// ---- the multiplayer master's game state (GetMultiplayerMaster()->GetState()): NetSettings.h
// INetState (slot 4 Command, slot 23 GetWriter).
struct SSaveArgsK { char* dir; char* name; };
extern char g_LastMission[];            // 0x5fce08  path of the last mission file

// ---- a date record written next to a career save (Menu/MapTools.cpp 0x4aa220..)
#include "../../Menu/SaveDate.h"

// ---- naval academy (gameinfo.cpp data)
extern float g_AcademyResults[5];       // 0x5fd314  exam score (-1.0: not taken)
extern bool g_examPassed[5];            // 0x5fd328  (academy: video instead of the mission)
// CMisUnitsConfig (CGameSim::m_7ec) as the academy/museum pages see it
struct CMisUnitsConfigK {
    char _pad_0[0x2c18];
    int m_2c18[4];                      // +0x2c18
};

// Inline copy of the list item getter (the noinline MenuListBox::GetItem is 0x4529c0).
inline char* ListItemK(MenuListBox* l, int i)
{
    return l->m_items && l->m_items[i] ? l->m_items[i] : "";
}
