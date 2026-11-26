// CPHsieCrew.cpp -- H.sie V16B1 crew / career features (work package WP4, docs/community-patches/PLAN.md
// section 2, docs/community-patches/WP4.md): hsie.realistic_repair, hsie.oxygen_supply (with its dispatcher
// feed), hsie.move_1wo_to_bridge, hsie.u_tanker, hsie.version_string; and the surrender heading helper of
// the final page (WP7's text through CPHooks.h).
//
// Credits: H.sie (V16B1 hardcode fixes; the oxygen idea is LGN1's).  Re-implemented from the documented
// logic (docs/community-patches/INVENTORY.md "H.sie A" / "H.sie C"); no patch code is copied.  The pure parts
// are in CPHsieCrewCalc.cpp.
#ifdef CP_ENABLED
#include <string.h>
#include "../Utils/Utils.h"                 // GetTimeComprManager (via cp::core::TimeCompr)
#include "CommunityPatches.h"
#include "GwxCompat.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPHsieCrew.h"

// ---- game objects read here (declared as in the game's own headers; members through views at the
// offsets those headers give, since game/scene.h and the page headers are not used in this project)
class CGame;
extern CGame* g_pGame;                      // 0x5449b0 (SH3/Game.h)
class CGameSim;
extern CGameSim* g_pSim;                    // 0x554a88 (Mission/MisUnitsConfig.h)
struct SCrewRec;
extern SCrewRec g_crew[];                   // 0x5f6238 (SH3/GameShared.h; 0xe4 bytes each)
extern int g_CampaignMode;                  // 0x5f603c (game/gameinfo_decls.h)
struct CSubTargeting;
extern CSubTargeting* g_pSubWeapon;         // 0x5546c4 (Mission/MisTargeting.cpp)
struct sAutoList;
extern sAutoList* g_FullSelNodes;           // 0x5547d4 (Mission/MisSelection.cpp; read as SZoneNode)
class InOutCmd;
class SH3Commands                           // sh3commands/SH3Commands.h (only the member used here)
{
public:
    static InOutCmd* s_pCmdList;            // 0x6307bc
};
class CMenuStrings { public: virtual char* GetString(int i); };   // menubase/menuruntime.h
extern CMenuStrings g_MenuStrings;          // 0x566058 (menubase.cpp)
class MenuCmd                               // sh3commands/InOutCmd/MenuCmd.h (only the member used here)
{
public:
    int HandleCommand(int cmd, int p1, int p2);     // 0x50fef0
};

namespace
{
template <class T> inline T& At(const void* p, unsigned off) { return *(T*)((char*)p + off); }

const unsigned kCrewRec = 0xe4;             // sizeof(SCrewRec)
inline char* CrewRec(int i) { return (char*)g_crew + i * kCrewRec; }
inline int& CrewId(int i) { return At<int>(CrewRec(i), 0x38); }      // SCrewRec::id (-1 empty)

// CGame::m_sim (+0xd8) -> CGameSim::m_career (+0x83c), as the patch reads them
void* Career()
{
    if (!g_pGame)
        return 0;
    void* sim = At<void*>(g_pGame, 0xd8);
    return sim ? At<void*>(sim, 0x83c) : 0;
}

// WP4's own state (POD, static initialisation): the repair item whose Decay call runs now (H.sie told it
// apart by the caller's ebx), and the final page heading's texts.
float* s_repairItem;
const char* s_dockBase;                     // the base the final page's dock text names (hsie.u_tanker)
const char* s_headingVanilla;
const char* s_headingShown;

cp::crew::O2State LoadO2()
{
    cp::crew::O2State s;
    s.deficit = cp::core::Saved()->o2RenewableDeficit;
    s.lastPercent = g_cps.hsie.o2LastPercent;
    s.bottledLatch = g_cps.hsie.o2BottledLatch;
    s.activity = g_cps.hsie.o2Activity;
    return s;
}

void StoreO2(const cp::crew::O2State& s)
{
    cp::core::Saved()->o2RenewableDeficit = s.deficit;
    g_cps.hsie.o2LastPercent = s.lastPercent;
    g_cps.hsie.o2BottledLatch = s.bottledLatch;
    g_cps.hsie.o2Activity = s.activity;
}
}

namespace cp
{
namespace hooks
{

// ===================================================================== hsie.realistic_repair
// H.sie V16B1: Realistic Repair Times.  The repair time of an item on the damage page (ShowCategoryInfo's
// item line), FormatHours cave 0x633156 / 0x63317b: scaled by the factor, shown as whole hours + 1.
bool BarracksRepairHours(float t, char* buf)
{
    if (!g_cp.hsie.realisticRepair)
        return false;
    crew::FormatRepairHoursOf(t, g_cp.hsie.repairFactor, buf);
    return true;
}

void BarracksRepairItem(float* p)
{
    s_repairItem = p;
}

// CPageBarracks::Decay at `*v -= step` (cave 0x63311f): H.sie V16B1 Oxygen supply's activity raise (any
// Decay that applies: repairs and officer training -> level 3) and Realistic Repair's slower repair of the
// item TrainItem passes (cave 0x633132).
float BarracksDecayStep(float step, float* v)
{
    if (g_cp.hsie.oxygenSupply)
        g_cps.hsie.o2Activity = crew::O2ActivityRaiseOf(g_cps.hsie.o2Activity, 3);
    if (g_cp.hsie.realisticRepair && v && v == s_repairItem)
        return crew::RepairStepOf(step, g_cp.hsie.repairFactor);
    return step;
}

// ===================================================================== hsie.oxygen_supply
// H.sie V16B1: Oxygen supply Fix, the UpdateWatch tick under water (cave 0x6332dd).  The renewable-air
// deficit is kept in saved crew record 1 ("Renown"), as H.sie does (GWX save compatibility).
bool BarracksOxygenTick(float* air, int mode, int crew)
{
    if (!g_cp.hsie.oxygenSupply)
        return false;
    crew::O2State s = LoadO2();
    float pct;
    bool resetTC;
    int msg = crew::OxygenTickOf(&s, air, mode, crew, g_cp.hsie.o2RenewableFactor, g_cp.hsie.o2BottledFactor,
                                 &pct, &resetTC);
    if (msg < 0)
        return false;                       // boat class outside 0..3: the vanilla switch (adds nothing)
    StoreO2(s);
    if (msg == 4817) {
        core::Report(0, 4817, 0.0f);        // "Oxygen too low. Using oxygen supply."
        if (resetTC && GetTimeComprManager())
            core::TimeCompr()->compr = 1.0f;
    } else if (msg == 4815)
        core::Report(0, 4815, pct);         // "Oxygen: %02.0f Percent."
    return true;
}

// The surfaced / air-unlimited branch (cave 0x633414): the renewable air is restored, the bottled air used
// (career m_1fea60) stays (H.sie: the bottles are not refilled during the patrol).
bool BarracksOxygenSurfaced()
{
    if (!g_cp.hsie.oxygenSupply)
        return false;
    crew::O2State s = LoadO2();
    int msg = crew::OxygenSurfacedOf(&s);
    StoreO2(s);
    if (msg)
        core::Report(0, 4816, 21.0f);       // "Oxygen back to normal: 21 Percent."
    return true;
}

// The activity feed of the per-second dispatcher (0x6357a3).  H.sie runs it without a switch; its only
// consumer is the oxygen tick, so it runs with OxygenSupply.
void HsieOxygenFeed()
{
    if (!g_cp.hsie.oxygenSupply)
        return;
    void* career = Career();
    bool silent = career && At<unsigned char>(career, 0x1fea5c) == 1;   // CGameInfo::m_1fea5c silent running
    g_cps.hsie.o2Activity = crew::O2ActivityFeedOf(g_cps.hsie.o2Activity, g_cps.hsie.intReloadNow == 1, silent);
}

// ===================================================================== hsie.move_1wo_to_bridge
// H.sie V16B1: Move 1WO to bridge (dispatcher 0x635294).  When the bridge officer button turns on (the boat
// surfaced: ShowOfficerButtons(true)) and the bridge post is empty, the officer of crew-quarters post 8 (or
// 9) moves there, unless the zone H.sie takes for the conning tower is damaged 0.9 or more; an open crew page
// is refreshed.  Missing objects (where the patch would fault) skip the step.
void HsieMove1WOToBridge()
{
    if (!g_cp.hsie.move1WOToBridge || !g_pGame)
        return;
    void* barracks = At<void*>(g_pGame, 0x100);                     // CGame::m_100, page 0x67000000
    void* button = barracks ? At<void*>(barracks, 0x1d38) : 0;     // CPageBarracks::m_1d38[0]
    if (!button)
        return;
    unsigned char cur = At<unsigned char>(button, 0x8c);           // MenuItem::m_state, low byte
    unsigned char prev = g_cps.hsie.bridgePrev;
    g_cps.hsie.bridgePrev = cur;
    bool transition = cur == 1 && prev == 0;
    if (!transition || CrewId(0) != -1)
        return;
    void* n1 = g_FullSelNodes;                                      // SZoneNode: +4 next, +0x14 zone
    void* n2 = n1 ? At<void*>(n1, 4) : 0;
    if (!n2)
        return;
    const void* zone = crew::Move1WOZoneOf(At<void*>(n1, 0x14), At<void*>(n2, 0x14));
    if (!zone)
        return;
    int src = crew::Move1WOSourceOf(transition, CrewId(0), CrewId(8), CrewId(9), At<float>(zone, 0x14), 0.9f);
    if (src < 0)
        return;
    memcpy(CrewRec(0), CrewRec(src), kCrewRec);
    CrewId(src) = -1;
    CrewId(0) = 0;                          // id = category: 0 the bridge
    // the patch takes the first command handler as the MenuCmd; refresh the crew page when it is shown
    MenuCmd* mc = (MenuCmd*)SH3Commands::s_pCmdList;
    if (mc && At<int>(mc, 0x50) == 0x30) {  // m_curCmd == CMD_Crew_control
        mc->HandleCommand(0x40024, 0, 0);   // CMDF_VOICE | CMD_Navigation_2D_map
        mc->HandleCommand(0x40030, 0, 0);   // CMDF_VOICE | CMD_Crew_control
    }
}

// ===================================================================== hsie.u_tanker
// H.sie V16B1: U-Tanker Fix.  The dock latch: cleared by every CountCrewGrades (cave 0x633743), set by the
// final page's call when its dock text names a "U-..." base.
void UTankerClearDock()
{
    g_cps.hsie.uTankerDockLatch = 0;
}

// CPageFinal::ResetAlpha, where the dock text is formatted from the base FindNearbyBase found.
void UTankerDockFound(const char* baseName)
{
    s_dockBase = baseName;
}

// CPageFinal::ResetAlpha after its CountCrewGrades: dockText = the button text (m_44cc).  H.sie compares it
// with the English / German dock text; with FixUTankerDockText the base's own name is tested (any language),
// as long as the button still shows the dock text (the save-and-quit text replaces it).
void UTankerDockCheck(const char* dockText)
{
    const char* base = s_dockBase;
    s_dockBase = 0;
    g_cps.hsie.uTankerDockLatch = 0;
    if (!g_cp.hsie.uTankerResupply)
        return;
    bool dock = g_cp.hsie.fixUTankerDockText
        ? base && dockText && strstr(dockText, base) && crew::UTankerBaseNameOf(base)
        : crew::UTankerDockTextOf(dockText);
    if (dock)
        g_cps.hsie.uTankerDockLatch = 1;
}

// "Continue mission" on the final page (cave 0x6335a1): the resupply, or the reason it is refused.
void UTankerContinueMission()
{
    if (g_cps.hsie.uTankerDockLatch == 1 && g_cp.hsie.uTankerResupply) {
        HsieSaved* saved = core::Saved();
        // TEMPORARY (GWX-DLL compatibility): the fog and the rounded wind are the values the weather snapshot
        // writes into CP_SHARED for GWX's SH3Sim; remove when our own SH3Sim implements its features; see
        // docs/community-patches/PLAN.md
        int refusal = crew::UTankerRefusalOf(g_CampaignMode, core::DayNumber(), saved->uTankerLastDockDay,
                                             g_cp.hsie.uTankerMinDays, CP_SHARED.missionFog, CP_SHARED.windSpeed);
        void* sub = core::PlayerSub();
        if (refusal)
            core::Report(0, refusal, 0.0f);
        else if (sub) {
            // fuel (Submarine +0x360 current, +0x358 capacity; the Dials fuel gauge)
            At<double>(sub, 0x360) = crew::UTankerFuelOf(At<double>(sub, 0x360), At<double>(sub, 0x358),
                                                         g_cp.hsie.uTankerFuelFraction);
            // the second store (g_pSim loader +0xc4 -> +0x2240 -> +0x24 -> +0x4c: max +0xb4, current +0xb8)
            void* o = g_pSim ? At<void*>(g_pSim, 0xc4) : 0;
            o = o ? At<void*>(o, 0x2240) : 0;
            o = o ? At<void*>(o, 0x24) : 0;
            o = o ? At<void*>(o, 0x4c) : 0;
            unsigned r16 = core::Random(16);
            if (o)
                At<float>(o, 0xb8) = crew::UTankerStoreOf(At<float>(o, 0xb8), At<float>(o, 0xb4), r16);
            // torpedoes into the empty slots of the 4-slot store (g_pSubWeapon->[0] +0x2c -> +0xb8)
            int added = 0;
            void* w = g_pSubWeapon ? At<void*>(g_pSubWeapon, 0) : 0;
            w = w ? At<void*>(w, 0x2c) : 0;
            void** slots = w ? At<void**>(w, 0xb8) : 0;
            // The torpedo object is SH3Sim's g_apSimTorpedoes[0]: our SH3Sim publishes its address in
            // CP_SHARED.sh3simTorpedoes; TEMPORARY (GWX-DLL compatibility): GWX's SH3Sim writes its base into
            // CP_SHARED.sh3simBase instead (+ 0x45998).  Neither (the Steam SH3Sim) = no torpedoes.
            void** torps = crew::UTankerTorpedoesOf(CP_SHARED.sh3simTorpedoes, CP_SHARED.sh3simBase);
            if (torps) {
                void* torp = *torps;
                int n = g_cp.hsie.uTankerMaxTorpedoes > 0 ? (int)core::Random(g_cp.hsie.uTankerMaxTorpedoes) + 1 : 0;
                if (slots && torp)
                    added = crew::UTankerLoadOf(slots, torp, n);
            }
            saved->uTankerLastDockDay = core::DayNumber();
            core::Report(0, 4830, (float)added);   // "Repairs and refuelling at U-Tanker finished. %1.0f Torpedoes loaded."
        }
    }
    g_cps.hsie.uTankerDockLatch = 0;
}

// ===================================================================== final page heading (WP7's text)
// stiebler.surrender changes the final page's heading (menu string 584); the item keeps a text pointer, so
// the text the game set (the vanilla one) is remembered and WP7's choice shown in its place.
// (While our text is shown, the vanilla one is taken afresh as menu string 584, the item's text from
// CreateMenuTextOrange: a pointer kept from an earlier patrol end would dangle after a language change,
// which reloads the menu strings and remaps only the items that show one of them.)
const char* FinalHeadingText(const char* current)
{
    if (!s_headingVanilla || current != s_headingShown)
        s_headingVanilla = current;
    else if (const char* fresh = g_MenuStrings.GetString(584))
        s_headingVanilla = fresh;
    s_headingShown = SurrenderFinalText(584, s_headingVanilla);
    return s_headingShown;
}

// ===================================================================== hsie.version_string
// H.sie V16B1 showed "v 1.6B1" in the main menu (cave 0x633000); here VersionLabel replaces the game's text
// and VersionLabelSuffix is appended (PLAN.md coordinator decision).  Only when GetExeVersion succeeded.
void MainVersionLabel(char* buf, int size)
{
    crew::VersionLabelOf(buf, size, g_cp.hsie.versionLabel, g_cp.hsie.versionLabelSuffix);
}

// WP4's per-scene state (H.sie zeroed the oxygen / bridge / dock fields at LoadScene; they are g_cps.hsie
// fields, which SceneLoad already cleared).
void CrewOnSceneLoad()
{
    s_repairItem = 0;
}

} // namespace hooks
} // namespace cp
#endif
