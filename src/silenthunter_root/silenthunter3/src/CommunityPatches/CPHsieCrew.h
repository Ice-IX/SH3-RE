// CPHsieCrew.h -- H.sie V16B1 crew / career features (work package WP4, docs/community-patches/PLAN.md and
// WP4.md): hsie.realistic_repair, hsie.oxygen_supply, hsie.move_1wo_to_bridge, hsie.u_tanker,
// hsie.version_string, and the hook macros of WP4's host files (SH3/Pages/PageBarracks.cpp, CareerUtils.cpp,
// PageFinal.cpp, PageMain.cpp).
//
// Include it only under `#ifdef CP_ENABLED` (the #include trap, WP3.md): each host defines the vanilla form
// of the macros it uses in its `#else` branch (the vanilla tokens, or nothing) and restores its line
// numbering with `#line`.
//
// Two parts: the pure computations (CPHsieCrewCalc.cpp, unit-tested in src/tests/CommunityPatches/
// test_cp_crew.cpp) and the hook entry points (CPHsieCrew.cpp), which test their options.
#ifndef CPHSIECREW_H
#define CPHSIECREW_H

#ifdef CP_ENABLED
#include "CPHooks.h"
#include "CommunityPatches.h"

// ---------------------------------------------------------------- the CP form of the host macros
// PageBarracks.cpp
// (The two float hooks test their options inline: with them off no call is made while the float is live, so the
// value is the original's; docs/stability/FLOAT_RESTORE.md.)
#define CP_BARRACKS_ITEM_HOURS(f, t, buf)   (g_cp.hsie.realisticRepair ? (cp::hooks::BarracksRepairHours(t, buf) || (f(t, buf), true)) : (f(t, buf), true))
#define CP_BARRACKS_REPAIR_DECAY(f, dt, p)  (cp::hooks::BarracksRepairItem(p), f(dt, p), cp::hooks::BarracksRepairItem(0))
#define CP_BARRACKS_DECAY_STEP(step, v)     ((g_cp.hsie.oxygenSupply || g_cp.hsie.realisticRepair) ? cp::hooks::BarracksDecayStep(step, v) : (step))
#define CP_BARRACKS_O2_TICK(air, mode, crew) if (!cp::hooks::BarracksOxygenTick(air, mode, crew))
#define CP_BARRACKS_O2_SURFACED()           if (!cp::hooks::BarracksOxygenSurfaced())
// CareerUtils.cpp
#define CP_CAREER_COUNT_GRADES()            cp::hooks::UTankerClearDock();
#define CP_CAREER_NULL_GRID(baseName)       if (!cp::hooks::NullGridName(baseName))
// PageFinal.cpp
#define CP_FINAL_TITLE(id, text)            ((char*)cp::hooks::SurrenderFinalText(id, text))
#define CP_FINAL_CONTINUE()                 cp::hooks::UTankerContinueMission();
// PageMain.cpp
#define CP_MAIN_VERSION(buf)                cp::hooks::MainVersionLabel(buf, sizeof(buf));

namespace cp
{
// ---------------------------------------------------------------- pure (CPHsieCrewCalc.cpp)
namespace crew
{
// hsie.realistic_repair, CPageBarracks::FormatHours of a repair item: t (seconds at the repair rate) times
// the factor, rounded as vanilla (s = (int)(t + 0.5), h = (int)(s / 3600)), shown as "(h + 1):00".
int   RepairHoursOf(float t, float factor);
void  FormatRepairHoursOf(float t, float factor, char* buf);
// hsie.realistic_repair, CPageBarracks::Decay of a repair item: the per-call step divided by the factor.
float RepairStepOf(float step, float factor);

// hsie.oxygen_supply.  Tables by j = 3 - g_CampaignMode (Type XXI, IX, VII, II).
struct O2State {
    float deficit;                  // renewable-air deficit (saved: HsieSaved::o2RenewableDeficit)
    float lastPercent;              // last reported O2 percent (g_cps.hsie.o2LastPercent)
    int   bottledLatch;             // "using oxygen supply" reported (g_cps.hsie.o2BottledLatch)
    int   activity;                 // activity level 0..3 (g_cps.hsie.o2Activity)
};
// One UpdateWatch tick under water (vanilla: limited O2 on, level < 1).  *air is the career air counter
// (m_1fea60: bottled O2 used, 0..1).  Returns the message to report (0 none, 4815 "Oxygen: %02.0f
// Percent." with *pct, 4817 "Oxygen too low. Using oxygen supply."); *resetTC = the time compression
// must drop to 1.  Returns -1 (nothing done) for a boat class outside 0..3.
int   OxygenTickOf(O2State* s, float* air, int mode, int crew, float renewableFactor, float bottledFactor,
                   float* pct, bool* resetTC);
// The surfaced (or air unlimited) tick: returns 4816 "Oxygen back to normal: 21 Percent." or 0.
int   OxygenSurfacedOf(O2State* s);
// The activity feed (per second, and the repair raise in Decay): the level raised to at least the value.
int   O2ActivityRaiseOf(int level, int atLeast);
// The per-second feed: internal reload running -> 2, not silent running -> 1.
int   O2ActivityFeedOf(int level, bool internalReloadRunning, bool silentRunning);

// hsie.move_1wo_to_bridge.  The zone H.sie tests: the second damage-zone node's zone unless it lies 0x1000
// or more bytes from the first one's (the distance through cdq / xor, unsigned).
const void* Move1WOZoneOf(const void* zone1, const void* zone2);
// The officer post to move to the bridge post (record 0): 8, then 9, -1 = none.  transition = the bridge
// button went from 0 to 1 this second; id0 / id8 / id9 = the records' ids (-1 empty).
int   Move1WOSourceOf(bool transition, int id0, int id8, int id9, float zoneDamage, float maxDamage);

// hsie.u_tanker.
// The refusal message (4833 type II / XXI, 4832 repeated docking, 4831 weather), 0 = dock.
int    UTankerRefusalOf(int mode, int today, int lastDay, int minDays, int fog, int wind);
double UTankerFuelOf(double fuel, double fuelMax, float fraction);
float  UTankerStoreOf(float cur, float max, unsigned rnd16);    // + (rnd16 + 5) % of max, clamped
// Puts torp into the first empty slots of slots[0..3], at most n; returns the number put.
int    UTankerLoadOf(void** slots, void* torp, int n);
// Where SH3Sim's g_apSimTorpedoes[0] is: the address our SH3Sim publishes (CPLiveState::sh3simTorpedoes),
// else 0 (the Steam SH3Sim).
void** UTankerTorpedoesOf(void** sh3simTorpedoes);
// H.sie's detection on the final page's dock text (English / German), and the language-independent one
// on the base name (FixUTankerDockText).
// bounded (A2-CPK-09: KRN-62 behind [Stability] Enabled): the prefix test stops at text's terminator; false = the
// v1.3 memcmp
bool   UTankerDockTextOf(const char* text, bool bounded = true);
bool   UTankerBaseNameOf(const char* name);

// hsie.version_string: label replaces buf (when not empty), then " " + suffix is appended (when not
// empty), within size bytes.
void   VersionLabelOf(char* buf, int size, const char* label, const char* suffix);
} // namespace crew

// ---------------------------------------------------------------- hook entry points (CPHsieCrew.cpp)
namespace hooks
{
// PageBarracks.cpp
bool  BarracksRepairHours(float t, char* buf);  // ShowCategoryInfo's item line: true = formatted (realistic repair)
void  BarracksRepairItem(float* p);             // TrainItem: the item whose Decay follows (0 = none)
float BarracksDecayStep(float step, float* v);  // Decay: the step to subtract (O2 activity raise, repair factor)
bool  BarracksOxygenTick(float* air, int mode, int crew);  // UpdateWatch under water: true = done (skip vanilla)
bool  BarracksOxygenSurfaced();                 // UpdateWatch surfaced: true = done (skip the vanilla reset)
// CareerUtils.cpp / PageFinal.cpp (hsie.u_tanker)
void  UTankerClearDock();                       // every CountCrewGrades
void  UTankerDockFound(const char* baseName);  // ResetAlpha: the base the dock text (string 0x97) names
void  UTankerDockCheck(const char* dockText);  // ResetAlpha, after its CountCrewGrades (dockText = m_44cc)
void  UTankerContinueMission();                 // CPageFinal::Message, "Continue mission"
// PageFinal.cpp (stiebler.surrender, WP7's texts): the heading item's text to show; current = its text now
const char* FinalHeadingText(const char* current);
// PageMain.cpp (hsie.version_string)
void  MainVersionLabel(char* buf, int size);
} // namespace hooks
} // namespace cp
#endif

#endif
