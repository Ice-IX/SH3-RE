// PageBarracks_ext.h -- declarations PageBarracks.cpp needs from code owned elsewhere.
// Owned by worker B (0x41fe00-0x43d800).  Each block names its owner; move the
// declarations to the owner's header once it exists (see TU_MAP_41fe00-43d800.md).
// Image: sh3.exe.  Most crew globals here are views of g_CrewData (CrewData.h) through the
// #defines at the end; their game meaning is noted in CrewData.h and PageBarracks.cpp.
#pragma once
#include "../GameShared.h"
#include "../CrewData.h"      // CCrewRange, CFloat6, CCrewMode, CCrewData g_CrewData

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
extern int g_CampaignMode;                              // 0x5f603c
// Dummy slot tables (Game.cpp, type CDummySlot declared there); 0x435b30 uses UZO elements.

// ---- crew records: SCrewRec / g_crew are in ../GameShared.h (SH3 coordinator).

// First/last crew record index per crew category (12 categories; CCrewRange in ../GameShared.h).  Owner unknown.
extern CCrewRange g_CrewRanges[12];                     // 0x56e720
extern int g_541c6c;                                    // 0x541c6c  (.data)  category the damage control team works in (-1: none)
extern int g_5fd30c;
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
struct SBoatComp { char _pad_0[0x3c]; int m_3c; char _pad_40[4]; };     // +0x3c crew capacity
struct SPlayerBoat { char _pad_0[0x30]; SBoatComp* m_comps; };
struct CSubTargeting {
    void* GetSelectionA();                  // 0x4b4100
    void* GetSelectionB();                  // 0x4b4110 (the view; +0x348 float)
};
extern CSubTargeting* g_pSubWeapon;         // 0x5546c4 (MisContacts.cpp)
// Crew slot positions per campaign mode (gameinfo.cpp names; the live table 0x5fd6b0 lies in g_CrewData).
struct SSlotPos { int x, y; };
extern SSlotPos g_crewSlotPosDefault[4][12];                // 0x541ad8 (.data)
extern SSlotPos g_crewSlotPos[4][12];                       // 0x5fd6b0 (.bss, gameinfo.cpp's object; fableL17: was a view into g_CrewData.  Every MATCH function is byte-identical with the real object; the DIFF Message 0x42f3e0 changes one register byte at +0x55fc, 18237 differing bytes before and after)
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
// Pages/MenuMovie.h (worker owning MenuMovie.cpp): not included (its PagesC_ext.h clashes with
// _pending_game_decls.h); construction-only view of the "Progress bar" control (0xfc bytes).
class CMenuProgressBar : public MenuStaticBmp {
public:
    CMenuProgressBar(MenuItem* parent, const char* name, unsigned int id, float r0, float g0, float b0,
                     float r1, float g1, float b1, float value, bool horizontal, bool dir, const char* text,
                     float tr, float tg, float tb, int border);   // 0x449fe0
    char _pad_d4[0xfc - 0xd4];
};
#endif

// A crew record: SCrewRec (../GameShared.h; the former CCrewRec view).  g_Crew is g_crew.
#define g_Crew g_crew

// The recruit pools (two, selected by g_CrewPoolSel), 0x6bd0 bytes each.  Owner unknown (.bss).
struct CCrewPool {
    int m_0;                    // +0x00  officer candidates e[0..31]
    int nA;                     // +0x04  entries e[32..]  (petty officers, at most 30)
    int nB;                     // +0x08  entries e[62..]  (seamen, at most 59)
    SCrewRec e[121];            // +0x0c
};
extern CCrewPool g_CrewPools[2];                        // 0x56f320
extern int g_CrewPoolSel;                               // 0x5fd918

// Per-grade float tables (.data/.bss, owner unknown; CFloat6 in ../GameShared.h).
extern CFloat6 g_56ef10[];                              // 0x56ef10
extern float g_56f148[9];                               // 0x56f148
extern float g_56f16c[9];                               // 0x56f16c
extern float g_56f190[9];                               // 0x56f190
extern float g_56f1d8[9];                               // 0x56f1d8
extern float g_56f1fc[9];                               // 0x56f1fc
extern float g_56f220[9];                               // 0x56f220
extern int g_56f030[13];                                // 0x56f030
extern float g_56f064[13];                              // 0x56f064
extern float g_56f098[13];                              // 0x56f098
extern float g_56f0cc[13];                              // 0x56f0cc
extern float g_56f244[9];                               // 0x56f244
extern float g_56f1b4[9];                               // 0x56f1b4
extern float g_56f268[9];                               // 0x56f268
extern float g_56f28c[9];                               // 0x56f28c
extern float g_56f2b0[9];                               // 0x56f2b0
extern float g_56f2d4[9];                               // 0x56f2d4

// The career fields used here are in ../GameShared.h (CGameInfo = CCareer).
inline CCareer* CareerB() { return g_pGame->m_sim->m_career; }
// career +0x281830: the player's unit (SUnitSim*); not in the shared CCareer layout.
struct SUnitSim;
inline SUnitSim* CareerUnitB() { return *(SUnitSim**)((char*)CareerB() + 0x281830); }
// Mission (Logging.cpp area), defined there.
void SetComponentsFlag0(SUnitSim* u);       // 0x4b8120
void ClearComponentsFlag0(SUnitSim* u);     // 0x4b8160
void SetComponentsFlag1(SUnitSim* u);       // 0x4b81e0
void ClearComponentsFlag1(SUnitSim* u);     // 0x4b8220

struct CBarracksItem { char _pad_0[0xa4]; float* m_a4; };   // see 0x42a3e0 / 0x435b30
extern float g_itemTrainTime[];                         // 0x5470e8  per special type (.bss, used only by PageBarracks): repair work accumulators

// ---- SimData.dll (jump thunk, not dllimport).
void GetDateTimeFromSystemTime(_SYSTEMTIME* st, long* date, long* time);
inline _SYSTEMTIME* SimTime() { return (_SYSTEMTIME*)((char*)g_pGame->m_sim + 0x82c); }
// ---- game/gameinfo (CGameInfo = the career object, CGameSim+0x83c).
inline CGameInfo* CareerInfo() { return g_pGame->m_sim->m_career; }
// ---- Mission/Logging (CLogText 0x28 bytes; the patrol log at CGameSim::m_7ec + 0x27e8).
// (CLogText, CLogbook: ../GameShared.h)
inline CLogbook* PatrolLog() { return (CLogbook*)((char*)g_pGame->m_sim->m_7ec + 0x27e8); }

// Global helpers of this TU (called from other TUs too).
float RandomFloat(float lo, float hi);                  // 0x417ee0
int RandomInt(int n);                                   // 0x417f30

// Officer face names (0x100 bytes each, "Off011", ...), .data, owner unknown.
extern char g_OfficerFaces[][256];                      // 0x53e6d8
extern int g_5fcdfc;
extern int g_5fd310;                                    // 0x5fd310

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

// Per-submarine-type crew limits (CCrewMode) and the crew data object g_CrewData: ../GameShared.h.
#define g_CrewRanges g_CrewData.ranges
#define g_5f5fac g_CrewData.f_5f5fac
#define g_5fd860 g_CrewData.f_5fd860
#define g_56ef10 g_CrewData.f_56ef10
#define g_56f030 g_CrewData.i_56f030
#define g_56f064 g_CrewData.f_56f064
#define g_56f098 g_CrewData.f_56f098
#define g_56f0cc g_CrewData.f_56f0cc
#define g_CampaignMode g_CrewData.campaignMode
#define g_crew g_CrewData.recs
#define g_5fcdfc g_CrewData.i_5fcdfc
#define g_5fce00 g_CrewData.i_5fce00
#define g_5fce04 g_CrewData.i_5fce04
#define g_5fd30c g_CrewData.i_5fd30c
#define g_5fd310 g_CrewData.i_5fd310
// 0x5fd6b4 is a separate object, not part of g_CrewData: UpdateCrewRanges 0x41b390 loads it
// above stores to g_CrewRanges (no aliasing), while the ranges do alias the crew records
// (DismissTemporary 0x42e3d0 reloads .last after record stores).  Unified name from CareerUtils.cpp.
struct CCrewQuota { struct { int count; int _4; } cat[12]; };
#define g_CrewQuota ((CCrewQuota*)&g_crewSlotPos[0][0].y)   // 0x5fd6b4.  FITTED (link name, fableL17): a view of gameinfo.cpp's g_crewSlotPos (0x5fd6b0) from its first .y on, still an object apart from g_CrewData for cl's alias analysis (the note above holds); the original source presumably read g_crewSlotPos[mode][k].y
#define g_CrewLimits ((CCrewRange*)g_CrewQuota)
#define g_CrewPoolSel g_CrewData.poolSel
#define g_56f148 g_CrewData.f_56f148
#define g_56f16c g_CrewData.f_56f16c
#define g_56f100 g_CrewData.f_56f100
#define g_56f124 g_CrewData.f_56f124
#define g_56f190 g_CrewData.f_56f190
#define g_56f1b4 g_CrewData.f_56f1b4
#define g_56f1d8 g_CrewData.f_56f1d8
#define g_56f1fc g_CrewData.f_56f1fc
#define g_56f220 g_CrewData.f_56f220
#define g_56f244 g_CrewData.f_56f244
#define g_56f268 g_CrewData.f_56f268
#define g_56f28c g_CrewData.f_56f28c
#define g_56f2b0 g_CrewData.f_56f2b0
#define g_56f2d4 g_CrewData.f_56f2d4
#define g_56f2f8 g_CrewData.f_56f2f8
#undef g_Crew
#define g_Crew g_CrewData.recs
#endif
