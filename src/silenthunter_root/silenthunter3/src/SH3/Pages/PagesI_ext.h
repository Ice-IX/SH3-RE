// PagesI_ext.h -- declarations the page TUs of worker I (Transfer, Museum, LoadCareer;
// 0x465b30-0x46bc1f) need from code owned elsewhere.  Each block names its owner; move them
// to the owner's header once it exists (requests listed in TU_MAP_465b30-46bc1f.md).
// Image: sh3.exe (header only; the views below are partial layouts of objects owned by
// game/gameinfo.cpp, Mission/ and SimData.dll, with only the fields these pages touch).
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../Game.h"
#include "../GameShared.h"
#include "menuruntime.h"            // ../Menubase/ via /I

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;  // 0x54499c (Game.cpp)

// ---- worker C's range (owners: the TUs at 0x443060 / 0x445a60; names invented)
void UpdateFlotillaBase();              // 0x443060  sets the base of the selected flotilla
void AdvanceCareerDays(int days);             // 0x445a60  moves the game date by days

// ---- SimData.dll (AddMinutesToDateAndTime, GetDisplayName, ...; called through thunks)
// (SimData.h is not included: its SimExternalData.h defines the unit-type inlines this
// museum TU emits out of line with another body form; see PageMuseum.cpp)
#include "../../SimData/SimData.h"   // EUnitType; the museum's CPlatform / CUnit / CMission
void AddMinutesToDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);
char* GetDisplayName(char* name, EUnitType type);
#include "../../FileManager/FileManager.h"
#include "../../Utils/Utils.h"

// ---- Kernel.dll
__declspec(dllimport) unsigned int Random32();

// ---- player / game data (gameinfo.cpp and other TUs; names from worker D / gameinfo.cpp)
extern int g_gameMode;                  // 0x5fd914  0 single mission, 1 career, 2 academy exam, 6 loaded single-mission save, 7 loaded career save
extern int g_PlayerRank;                // 0x5f5fa4
extern char g_PlayerName[];             // 0x5f5f60
extern int g_startYear;                 // 0x5f5fb4  current game date
extern int g_startMonth;                // 0x5f5fb8
extern int g_startDay;                  // 0x5f5fbc
extern int g_startHour;                 // 0x5f5fc0
extern int g_startMinute;               // 0x5f5fc4
extern int g_PlayerMedals[10];          // 0x5f6014
extern int g_CampaignMode;              // 0x5f603c

// ---- the career object (gameinfo.cpp's CGameInfo at CGameSim+0x83c): CCareer, SPatrol,
// SCareer, SFlotilla are in ../GameShared.h.
inline CCareer* CareerI()
{
    return *(CCareer**)((char*)g_pGame->m_sim + 0x83c);
}

// ---- the museum's view of the simulation (CGameSim, GameShared.h, seen with these fields)
struct SMuseumUnit {
    char _pad_0[8];
    char* m_name;                       // +0x08
    int m_type;                         // +0x0c  EUnitType
    int m_date;                         // +0x10  yyyymmdd
    char _pad_14[0x1c - 0x14];
    struct { char _pad[0x10]; char* m_log; }* m_1c;    // +0x1c  .m_log: base name of the description
};
struct SMuseumList {
    int _0;
    SMuseumUnit** m_items;              // +0x04
    int m_count;                        // +0x08
    int _c;
};
struct SMuseumSide {
    char _pad_0[8];
    char* m_name;                       // +0x08
    int _c;
    SMuseumList m_lists[3];             // +0x10  ships/submarines, aircraft, ...
};
struct CMuseumSides {
    char _pad_0[0x9c];
    SMuseumSide** m_items;              // +0x9c
    int m_count;                        // +0xa0
};
struct CMuseumUnitState {               // CGameSim::m_7e4 units
    char _pad_0[0x48];
    bool m_48;                          // +0x48
    char _pad_49[0x60 - 0x49];
    int m_60;                           // +0x60
};
struct CMuseumUnits {
    char _pad_0[0x27b0];
    CMuseumUnitState** m_items;         // +0x27b0
    int m_count;                        // +0x27b4
};
class CMisUnitsConfig { public:         // Mission/MisUnitsConfig.h
    void ReleaseUnit(class CUnit* unit);        // 0x4ba650
    void SetupUnit(class CUnit* unit);          // 0x4ba530
    char _pad_0[0x2c18];
    int m_2c18[4];                      // +0x2c18
};
struct CMuseumSim : public sObject {    // CGameSim (its methods: ../GameShared.h)
    char _pad[0x7e4 - sizeof(sObject)];
    CMuseumUnits* m_7e4;                // +0x7e4
    CMuseumSides* m_7e8;                // +0x7e8
    CMisUnitsConfig*    m_7ec;          // +0x7ec
    char _pad_7f0[0x7f8 - 0x7f0];
    struct CLibrary { char _pad[0xa0]; sRuntimeInstance* m_a0; }* m_7f8;   // +0x7f8
};
inline CMuseumSim* SimI() { return (CMuseumSim*)g_pGame->m_sim; }

// CGame::m_e0's class (Mission/MisTargeting.cpp: ctor 0x4b4bd0, dtor 0x4b4c20)
#include "../../Mission/SubTargeting.h"

// ---- Game.cpp (file-local there)
MenuPage* ShowGamePage(unsigned id, bool show, float delay);                     // 0x404400
// CGame members that Game.cpp declares as free functions (the callers pass g_pGame in ecx)
struct CGameI {
    void GetObj40000000_40c4b0();       // 0x402a70 (void as Game.cpp defines them: no caller reads eax)
    void GetObj40000000_40abb0();       // 0x402aa0
    void GetObj01000000_411190();       // 0x402ad0
};
inline CGameI* GameI() { return (CGameI*)g_pGame; }

// Finds an object of the game's menu tree (inline copy of Game.cpp's helper).
static inline sRuntimeInstance* FindGameObjectI(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// ---- the museum description file (0x5472f0; a dynamically initialised CIniFile in the
// museum TU's .bss, kept extern until its initializer is reconstructed)
extern CIniFile g_MuseumIni;

// MenuListBox::GetItem's body as an inline (menucontrols.h declares GetItem noinline because
// most of the game calls 0x4529c0; these TUs inline it).
inline char* ListItem(MenuListBox* list, int i)
{
    return list->m_items && list->m_items[i] ? list->m_items[i] : "";
}

// ---- the museum's 3D view setup (owners: the "Page loading" TU 0x492f20.., worker G?;
// Game.cpp; gameinfo; names invented)
class CLoadingPage {                    // "Page loading" (0x7238 bytes)
public:
    CLoadingPage(CGame* parent, const char* name);      // 0x493160
    virtual ~CLoadingPage();
    void Start(char* mission);          // 0x493ce0
    void Finish();                      // 0x492f20
    char _pad[0x7238 - 4];
};
struct CContactsManager {               // Mission/MisContacts.h (0x90 bytes, ctor 0x4b2e80)
    CContactsManager(sRuntimeInstance** list, struct SOwner* owner, class CPlatformsInfo* platforms);
    char _pad[0x90];
};
extern char g_LastMission[];            // 0x5fce08
extern int g_subVersion;              // 0x5f6040
void SetCampaignDate(int a);            // 0x445b60
void ResetCampaignState();              // 0x4445d0

// ---- career files (gameinfo.cpp globals and members; CCareerI views CGameInfo)
extern CIniFile g_patrolsIni;           // 0x5fdde8  <player>\Patrols.cfg
extern CIniFile g_subIni_8;             // 0x5fdf18  Patrols_0.cfg
extern CIniFile g_careersIni;           // 0x5fe048  <player>\Careers.cfg
extern CIniFile g_careers0Ini_0j;       // 0x5fe178  Careers_0.cfg
// (CGameInfo = CCareer: ../GameShared.h)
inline CCareer* CareerFiles()
{
    return *(CCareer**)((char*)g_pGame->m_sim + 0x83c);
}
