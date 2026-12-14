// PageBarracks_ext.h -- declarations PageBarracks.cpp needs from code owned elsewhere.
// Owned by worker B (0x41fe00-0x43d800).  Each block names its owner; move the
// declarations to the owner's header once it exists (see TU_MAP_41fe00-43d800.md).
// Image: sh3.exe.  The crew globals are gameinfo.cpp's (game/gameinfo_decls.h, CrewData.h); their game
// meaning is noted there and in PageBarracks.cpp.
#pragma once
#include "../GameShared.h"
#include "../CrewData.h"      // CCrewRange, g_CrewRanges, CCrewQuota, CCrewPool, SSlotPos

#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "../../Kernel/Kernel.h"
#include "../../Utils/Utils.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#include "../Game.h"

// ---- PageMessage.h (owner: worker C).  Not included: its PagesC_ext.h clashes with
// _pending_game_decls.h; only the members used here are declared.
#include "PageMessage.h"

// ---- CNetStream (WriteInt 0x429230 is defined in this TU) comes from Pages/NetSettings.h via Game.h.

// ---- Game.cpp (owner: SH3/Game.cpp).  The message box is CPageMessage (worker C);
extern CPageMessage* g_pExitPrompt_r3;                  // 0x54499c
inline CPageMessage* MessageBoxPage() { return g_pExitPrompt_r3; }
// ---- owner unknown (0x495b80, cdecl): writes the messenger's queue to a save file.
int SaveMessages(MsgNet::IMessenger* messenger, const char* file, const char* name);   // 0x495b80 (Menu/SaveMsgs.cpp; returns 1)
// Dummy slot tables (Game.cpp, type CDummySlot declared there); 0x435b30 uses UZO elements.

// ---- crew records: SCrewRec / g_crew are in ../GameShared.h (SH3 coordinator).

// First/last crew record index per crew category (12 categories; CCrewRange in ../GameShared.h).  Owner unknown.
extern int g_541c6c;                                    // 0x541c6c  (.data)  category the damage control team works in (-1: none)
extern char g_566960[];                                 // 0x566960  item -> special type (.bss)
extern int g_5fce00;                                    // 0x5fce00  temporary crew count, grade > 2  (the petty officer count on board, by its uses)
extern int g_5fce04;                                    // 0x5fce04  temporary crew count, grade <= 2  (the seaman count on board)
extern CCrewRange g_CrewLimits[];                      // 0x5fd6b4  [mode * 12 + cat].first: maximum                                    // 0x5fd30c

// ---- CGameSim / CCareer (the game info at +0x83c): ../GameShared.h.

// ---- Mission (MisContacts.cpp): the player's targeting object; GetSelectionA (0x4b4100,
// ICF-folded) returns the player's boat, whose +0x30 is the compartment array (0x44 each).
// Only PageBarracks.cpp sees this view (other TUs include PagesG_ext.h's CSubTargeting).
#ifdef SH3_PAGEBARRACKS_TU
// Used by Message (0x42f3e0); owners: Game.cpp (0x4028d0, 0x403ed0), gameinfo (0x4e15f0).
bool IsTimeStopped();                       // 0x4028d0
char* GetMenuString(int id);                // 0x403ed0
void SaveCrewTemplate(const char* name);    // 0x4e15f0
#include "../../SH3Collisions/SH3ZonesProps.h"   // CZonesProps (the player boat's zones), CZoneType
#include "../../Mission/SubTargeting.h"
// Crew slot positions per campaign mode (gameinfo.cpp names).
extern SSlotPos g_crewSlotPosDefault[4][12];                // 0x541ad8 (.data)
extern SSlotPos g_crewSlotPos[4][12];                       // 0x5fd6b0 (.bss, gameinfo.cpp's object; fableL17: was a view into the former CrewData overlay.  Every MATCH function is byte-identical with the real object; the DIFF Message 0x42f3e0 changes one register byte at +0x55fc, 18237 differing bytes before and after)
// Crew name tables (.data, still blob; probably this TU's own .data).  Names invented: no
// unified names exist yet.  Used by the name generator 0x412890 (via the ctor) and 0x41e830.
extern char g_CrewSurnamesA[][30];          // 0x53bbb0 "Akermann", ...
extern char g_CrewSurnamesB[][30];          // 0x53bec0 "Altmeier", ...
extern char g_CrewSurnamesC[][30];          // 0x53c118 "Abel", ...
extern char g_CrewFirstNames[][20];         // 0x53c408 "Albert", ...
// ---- used by the constructor 0x41fee0.
extern bool g_5449b4;                       // 0x5449b4 (Game.cpp: the menus come from the menu ini)
extern CMenuFontList* g_pMenuFonts;         // 0x544998 (Game.cpp)
// Menu/MenuCtlFactory.cpp (owner: Menu).
MenuItem* CreateMenuTextA(MenuItem* parent, unsigned id, int strIndex);         // 0x496a10
MenuItem* CreateMenuTextA4(MenuItem* parent, unsigned id, int strIndex);        // 0x496b60
MenuItem* CreateMenuTextA13(MenuItem* parent, unsigned id, int strIndex);       // 0x496a80
MenuItem* CreateMenuTextC(MenuItem* parent, unsigned id, char* text);           // 0x496850
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);        // 0x496930
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex);       // 0x496790
MenuButton* CreateMenuBitmapButton(MenuItem* parent, unsigned id, char* name);  // 0x496580
MenuRadio* CreateMenuRadioRow(MenuItem* parent, unsigned id, int strIndex, int group, char* file, int row);   // 0x496260
MenuCheckBox* CreateMenuCheckBox(MenuItem* parent, unsigned id, int strIndex, int p7);    // 0x4960b0
MenuItem* CreateMenuScrollTextB(MenuItem* parent, unsigned id, char* text);     // 0x497190
#include "MenuMovie.h"                // CMenuProgressBar ("Progress bar", 0xfc bytes)
#endif

// A crew record: SCrewRec (../GameShared.h; the former CCrewRec view).

// The recruit pools: CCrewPool, g_CrewPools (../CrewData.h).


// The career fields used here are in ../GameShared.h (CGameInfo = CCareer).
inline CCareer* CareerB() { return g_pGame->m_sim->m_gameInfo; }
// career +0x281830: the player's unit (SH3Sim's unit_Ship / unit_Submarine controller); not in the shared CCareer layout.
class unit_Ship;
inline unit_Ship* CareerUnitB() { return (unit_Ship*)CareerB()->m_281830; }
// Mission (Logging.cpp area), defined there.
void SetComponentsFlag0(unit_Ship* u);       // 0x4b8120
void ClearComponentsFlag0(unit_Ship* u);     // 0x4b8160
void SetComponentsFlag1(unit_Ship* u);       // 0x4b81e0
void ClearComponentsFlag1(unit_Ship* u);     // 0x4b8220

extern float g_itemTrainTime[];                         // 0x5470e8  per special type (.bss, used only by PageBarracks): repair work accumulators

// ---- SimData.dll (jump thunk, not dllimport).
void GetDateTimeFromSystemTime(_SYSTEMTIME* st, long* date, long* time);
// The game time (CGameSim::m_time).  Not "SimTime": Sensors.cpp has an inline of that name with another body (g_pSim).
inline _SYSTEMTIME* GameSimTime() { return &g_pGame->m_sim->m_time; }
// ---- game/gameinfo (CGameInfo = the career object, CGameSim+0x83c).
inline CGameInfo* CareerInfo() { return g_pGame->m_sim->m_gameInfo; }
// ---- Mission/Logging (CLogText 0x28 bytes; the patrol log at CGameSim::m_7ec + 0x27e8).
// (CLogText, CLogbook: ../GameShared.h)
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig::m_log3
inline CLogbook* PatrolLog() { return &g_pGame->m_sim->m_units->m_log3; }

// Global helpers of this TU (called from other TUs too).
float RandomFloat(float lo, float hi);                  // 0x417ee0
int RandomInt(int n);                                   // 0x417f30

// Officer face names (0x100 bytes each, "Off011", ...), .data, owner unknown.
extern char g_OfficerFaces[][256];                      // 0x53e6d8
extern int g_5fcdfc;

extern bool g_547080;                                   // 0x547080  watch officers swapped (.data, owner unknown; set while the engine crews are in the diesel room, SwapWatch)
// Crew record index of each dummy slot: Game.cpp's equipment type tables (.data; fableL4: the definer's names).
extern int g_TypesCH[6];                                // 0x53b3ac  CH slots
extern int g_TypesRA[2];                                // 0x53b410  RA slots
extern int g_TypesUZO12[12];                            // 0x53bb44  UZO slots                                    // 0x5fcdfc

#ifdef SH3_PAGEBARRACKS_TU
// The float form of the MessageNet stream helpers (NetStream.h CNetStream), as CPageNetObject::Serialize (0x42b060)
// uses it: the value is passed by value and written as its four bytes.  TU-only.
class CBarracksStream : public CNetStream {
public:
    bool WriteFloat(float v) { return WriteInt(*(unsigned int*)&v); }
    bool ReadFloat(float* v) { return ReadInt(v); }
    void SerializeFloat(float* v)
    {
        if (writing)
            WriteFloat(*v);
        else
            ReadFloat(v);
    }
};

// The crew globals are gameinfo.cpp's (declared in ../../game/gameinfo_decls.h and ../CrewData.h).
// 0x5fd6b4 was kept apart from the former CrewData overlay: UpdateCrewRanges 0x41b390 loads it
// above stores to g_CrewRanges (no aliasing), while the ranges do alias the crew records
// (DismissTemporary 0x42e3d0 reloads .last after record stores).  Unified name from CareerUtils.cpp.
#define g_CrewQuota ((CCrewQuota*)&g_crewSlotPos[0][0].y)   // 0x5fd6b4.  FITTED (link name, fableL17): a view of gameinfo.cpp's g_crewSlotPos (0x5fd6b0) from its first .y on, kept apart from the former CrewData overlay for cl's alias analysis (the note above holds); the original source presumably read g_crewSlotPos[mode][k].y
#define g_CrewLimits ((CCrewRange*)g_CrewQuota)
#endif
