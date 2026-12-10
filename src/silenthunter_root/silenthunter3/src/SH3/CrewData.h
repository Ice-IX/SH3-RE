// CrewData.h -- the crew data object g_CrewData, shared by PageBarracks.cpp (through PageBarracks_ext.h, hence also
// PageUboat/PageFinal) and CareerUtils.cpp.  A companion of GameShared.h (SCrewRec), kept out of it on purpose: the
// Pages PCH (StdAfx.h) includes GameShared.h, and any new declaration there flips the equal-weight frame-slot ties of
// the /Yu users PageNavalAcademy 0x466d20 and PageVideosettings 0x471cd0 (codegen-recipes item 105; measured pb22).
#pragma once
#include "GameShared.h"

// The crew data 0x56e720-0x5fd91b (owner unknown) as ONE object: sh3.exe reloads the campaign mode, the
// crew counters and the category ranges after stores to crew records (PageBarracks DismissTemporary 0x42e3d0,
// CareerUtils 0x440430 / 0x43ea60), so to cl's alias analysis they are fields of one struct.  PageBarracks_ext.h
// and CareerUtils.cpp map their global names onto g_CrewData by #define (CareerUtils keeps g_CrewRanges and
// the quota table 0x5fd6b4 as separate objects; see there).  The recruit pools 0x56f320 are a separate
// object too (g_CrewPools, PageBarracks_ext.h; ReturnOfficer 0x426300), hence only a pad here.
// Image: sh3.exe.  The per-grade tables below are indexed by crew grade 0..8 (0..2 seamen, 3..5
// petty officers, 6..8 officers); their roles are named where PageBarracks.cpp shows them (see
// docs/mechanics/crew-barracks.md).  They are read from data/cfg/basic.cfg by the career loader
// (game/gameinfo.cpp; its names in game/gameinfo_decls.h are given in quotes below).
struct CCrewRange { int first; int last; };     // first/last crew record index of a category (12)
struct CFloat6 { float v[6]; };
// Crew limits of one submarine type (0xe0 bytes; the first fields of game/gameinfo_decls.h's SSubmarineCfg,
// basic.cfg [SUBMARINE%d]; ShowQualPage 0x41b510 and PrepareCareerStart compare them).
struct CCrewMode {
    int m_nrMinOff;             // +0x00 "NrMinOff"
    int m_nrMaxOff;             // +0x04 "NrMaxOff"
    int m_nrMaxPO;              // +0x08 "NrMaxPO"
    int m_nrMinPO;              // +0x0c "NrMinPO"
    int m_nrMaxSeamen;          // +0x10 "NrMaxSeamen"
    int m_nrMinSeamen;          // +0x14 "NrMinSeamen"
    char _pad_18[0xc8];
};
struct CCrewData {
    CCrewRange ranges[12];  // 0x56e720
    char _pad_7f0[0x790];
    CFloat6 f_56ef10[12];  // 0x56ef10  per category: [FATIGUE_COEF] Regular/Specific/BadWeather factors (v[0..5]; AddFatigue, AddFatigue2)
    int i_56f030[13];  // 0x56f030  [COMPARTMENT] "NumberOfCrew%d": the crew size threshold row j is for
    float f_56f064[13];  // 0x56f064  "Interval1_%d": summed effectiveness for skill level 0.33 (below: 0)
    float f_56f098[13];  // 0x56f098  "Interval2_%d": for level 0.66
    float f_56f0cc[13];  // 0x56f0cc  "Interval3_%d": for level 1 (also the divisor of the skill fraction)
    float f_56f100[9];  // 0x56f100  "MoraleStep": daily morale recovery per grade (0x41e2e0)
    float f_56f124[9];  // 0x56f124  "FatigueStep": fatigue recovery per grade while off watch (ShowWatchCrew 0x418980)
    float f_56f148[9];  // 0x56f148  "MoraleMin"
    float f_56f16c[9];  // 0x56f16c  "MoraleMax" (start value)
    float f_56f190[9];  // 0x56f190  "FatigueMin" (start value)
    float f_56f1b4[9];  // 0x56f1b4  "FatigueMax"
    float f_56f1d8[9];  // 0x56f1d8  "CoefMorale": effectiveness floor at morale 0 (CrewSkill)
    float f_56f1fc[9];  // 0x56f1fc  "CoefFatigue": effectiveness left at fatigue 1 (CrewSkill)
    float f_56f220[9];  // 0x56f220  "QualEffect": specialisation bonus factor
    float f_56f244[9];  // 0x56f244  "Hp": full health (m_a0; one hit costs 1)
    float f_56f268[9];  // 0x56f268  "Wounded": morale change per newly wounded crew member (Train)
    float f_56f28c[9];  // 0x56f28c  "Dead": morale change per newly lost crew member
    float f_56f2b0[9];  // 0x56f2b0  "SunkShips": morale change per ship sunk
    float f_56f2d4[9];  // 0x56f2d4  "TorpedoImpact": morale change per torpedo hit
    float f_56f2f8[10];  // 0x56f2f8  "Experience": experience needed for grade [g] (promotion thresholds, [CREW_%d] "Experience")
    char _pools_56f320[2 * 0x6bd0];  // 0x56f320  the recruit pools: a separate object (see above)
    char _pad_e3a0[0x794ec];
    float f_5f5fac;  // 0x5f5fac  the player's renown (spent on hiring, PageBarracks HireFromPool)
    char _pad_87890[0x8c];
    int campaignMode;  // 0x5f603c  nation / campaign index
    char _pad_87b18[0x1f8];
    SCrewRec recs[121];  // 0x5f6238  g_crew
    int i_5fcdfc;  // 0x5fcdfc  officers (gameinfo)
    int i_5fce00;  // 0x5fce00  petty officers
    int i_5fce04;  // 0x5fce04  seamen
    char _pad_8ebec[0x504];
    int i_5fd30c;  // 0x5fd30c  wounded crew count (copy of the barracks page's counter)
    int i_5fd310;  // 0x5fd310  lost crew count (copy of the barracks page's counter)
    char _pad_8ef94[0x1c];
    CCrewMode modes[4];  // 0x5fd330  per submarine type
    char _pad_8f2d0[4];
    CCrewRange limits[48];  // 0x5fd6b4
    char _pad_8f1f8[0x2c];
    float f_5fd860[44];  // 0x5fd860  per crew record (indexed up to 43: PageBarracks; SH3A-61, was [16])
    char _pad_8f180[0x8];
    int poolSel;  // 0x5fd918  which of the two recruit pools is in use
};
#if _MSC_VER >= 1900   // VS2022: one name. The VC7.1 build's alias filler (recipe.json "aliases") binds g_CrewData to
// gameinfo.cpp's g_CrewRanges, the first of the globals this struct lays over (in their declaration order); here the
// view is formed from that address (the function is tokenized before PageBarracks_ext.h #defines g_CrewRanges)
extern CCrewRange g_CrewRanges[12];
inline CCrewData& SH3CrewDataView() { return *reinterpret_cast<CCrewData*>(g_CrewRanges); }
#define g_CrewData (SH3CrewDataView())
#else
extern CCrewData g_CrewData;    // 0x56e720
#endif

// The crew panel slot positions per crew mode (gameinfo.cpp's object 0x5fd6b0; defaults 0x541ad8).  The pages
// read the .y column from 0x5fd6b4 on as the crew quotas (CCrewQuota, PageBarracks_ext.h's g_CrewQuota).
struct SSlotPos { int x, y; };
extern SSlotPos g_crewSlotPos[4][12];           // 0x5fd6b0
struct CCrewQuota { struct { int count; int _4; } cat[12]; };

// The recruit pools (selected by g_CrewPoolSel, PageBarracks), 0x6bd0 bytes each.  Defined in gameinfo.cpp: the
// original's .bss from 0x56f320 to g_PlayerName 0x5f5f60 holds 552000 bytes, twenty pools; [0] and [1] are used.
struct CCrewPool {
    int m_0;                    // +0x00  officer candidates e[0..31]
    int nA;                     // +0x04  entries e[32..]  (petty officers, at most 30)
    int nB;                     // +0x08  entries e[62..]  (seamen, at most 59)
    SCrewRec e[121];            // +0x0c
};
extern CCrewPool g_CrewPools[20];                       // 0x56f320
