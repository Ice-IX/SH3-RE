// PageBarracks.cpp -- the "Page barracks" menu page (id 0x67000000): crew pool, officers, qualifications and promotions.  TU name reconstructed;
// code 0x412890-0x43d32f.
// Image: sh3.exe.  The page is both the in-port barracks (recruit pool, hiring, courses, medals, promotions)
// and the in-game crew management screen: it owns the per-tick crew simulation (fatigue, morale, the
// compartment skill levels that the simulation reads back through the career object, damage-control
// repairs).  docs/mechanics/crew-barracks.md describes the mechanics for readers who skip the code.
//
// Vocabulary used in the comments below (inferred from the code; see the mechanics doc for the evidence):
//  * crew records g_crew[121] (SCrewRec, GameShared.h): records 0..12 are the officer posts, 13..120 the
//    crew slots; a record is empty when id == -1, otherwise id holds its category (station).
//  * category ("cat", 0..11): a station / compartment with its own record range g_CrewRanges[cat]
//    (bridge, engine rooms, torpedo rooms, quarters 6 and 7, deck gun 9, flak 10, damage control 11).
//  * grade 0..8: 0..2 seamen, 3..5 petty officers, 6..8 officers.
//  * m_morale and m_fatigue are 0..1 fractions; kind 0 = fit for duty, kind 1 / 2 = wounded
//    (the "HealthStatus" field; exact meaning of 1 and 2 not confirmed).
//  * "watch": the crew of a category; officers are attached to categories through OfficerSlot().
// Many members and functions keep their address names (m_<offset>, g_<address>): their meaning is
// only noted where the code shows it.
#define PAGEBARRACKS_DTOR virtual ~CPageBarracks(); static void operator delete(void* p) { ::operator delete(p); }   // the destructor out of class (defined after the crew-name generator); the class operator delete (::operator delete's code)
#define SH3_PAGEBARRACKS_TU
#include "PageBarracks.h"
#include "PageFore.h"         // CPageFore (0x62000000): m_title
bool g_bDieselsInUse = false; int g_crewSkillsLoaded = 0; static bool s_bSortByWatch = false;   // 0x547088  crew sorted by watch (file static: the original's stores are not ordered against member loads; ext.h's extern of 0x547088 is unused); 0x547080 / 0x547084 (no user known) in front of it: the object's .bss in address order
#include "CareerUtils.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP4)
#include "../../CommunityPatches/CPHsieCrew.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_BARRACKS_ITEM_HOURS(f, t, buf)   f(t, buf)
#define CP_BARRACKS_REPAIR_DECAY(f, dt, p)  f(dt, p)
#define CP_BARRACKS_DECAY_STEP(step, v)     step
#define CP_BARRACKS_O2_TICK(air, mode, crew)
#define CP_BARRACKS_O2_SURFACED()
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#define MOD_LH(v)                           v
#endif
#include "../../Stability/Stability.h"
#if defined(SH3MOD_ENABLED)                 // the mod API's crew role and events (docs/modernization/MOD_API_STEP5_WORKPLAN.md G1)
#include "../../ModApi/ModHooks.h"
#include "../../ModApi/ModFilterHooks.h"
#include "../../ModApi/ModTunableTable.h"  // SH3TUN_CREW_TICK_SECONDS (5G G1)
static __declspec(noinline) float ModCrewLevel(int cat, float level, float* value, float sum, int j);
static __declspec(noinline) bool ModCrewCasualties(CPageBarracks* page, float n, int cat, const int* list, int count);
static __declspec(noinline) float ModCrewRepair(int kind, int cat, int item, float damage, float strength);
static __declspec(noinline) float ModCrewHeal(int i, int cat, float full, float gain);
static __declspec(noinline) void ModCrewTick(CPageBarracks* page);
static __declspec(noinline) void ModCrewCasualty(int i, int state);
static __declspec(noinline) void ModCrewRepaired(int kind, int cat, int item);
static __declspec(noinline) float ModCrewFatigue(int i, int cat, int resting, float change);
static __declspec(noinline) void ModCrewMorale(CPageBarracks* page, SCrewRec* r, float before, int a, int c);
static __declspec(noinline) float ModCrewRepairTime(int kind, int cat, int item, float damage, float strength, int shown);
// GetSkill's level (lvl) and *value: the owner's Efficiency, then SH3F_CREW_EFFICIENCY on the strength
#define CREWMOD_LEVEL(lvl)                          ((SH3MOD_OWNED(SH3OV_CREW) || SH3MOD_FILTERING(SH3F_CREW_EFFICIENCY)) ? ModCrewLevel(cat, lvl, value, sum, j) : (lvl))
// (part 3) SH3F_CREW_FATIGUE: a working man's gain (AddFatigue2) and a resting man's step (ShowWatchCrew, subtracted)
#define CREWMOD_FATIGUE(i, cat, add)                (SH3MOD_FILTERING(SH3F_CREW_FATIGUE) ? ModCrewFatigue(i, cat, 0, add) : (add))
#define CREWMOD_REST(i, cat, step)                  (SH3MOD_FILTERING(SH3F_CREW_FATIGUE) ? -ModCrewFatigue(i, cat, 1, -(step)) : (step))
// SH3F_CREW_MORALE: Train's change (the morale before it kept only while the filter is used)
#define CREWMOD_MORALE_START()                      float crewModMorale0 = SH3MOD_FILTERING(SH3F_CREW_MORALE) ? r->m_morale : 0.0f;
#define CREWMOD_MORALE(a, c)                        if (SH3MOD_FILTERING(SH3F_CREW_MORALE)) ModCrewMorale(this, r, crewModMorale0, a, c);
// SH3F_REPAIR_TIME: the damage view's time (t: the game's)
#define CREWMOD_SHOWN_TIME(kind, cat, item, dmg, s, t) (SH3MOD_FILTERING(SH3F_REPAIR_TIME) ? (t) * ModCrewRepairTime(kind, cat, item, dmg, s, 1) : (t))
// the tunable Crew.TickSeconds: the watch tick's period
#define CREWMOD_TICK_SECONDS                        ((float)SH3MOD_TUNED(SH3TUN_CREW_TICK_SECONDS, 600.0))
// RecoverCrew: the owner's Casualties before the game's share-out (false: the game's loop runs untouched)
#define CREWMOD_CASUALTIES(n, cat, list, count)     if (SH3MOD_OWNED(SH3OV_CREW) && ModCrewCasualties(this, n, cat, list, count)) return;
// a repair's strength (expr: the game's): the owner's Repair, then SH3F_REPAIR_TIME (the strength divided by it)
#define CREWMOD_REPAIR(kind, cat, item, dmg, expr)  ((SH3MOD_OWNED(SH3OV_CREW) || SH3MOD_FILTERING(SH3F_REPAIR_TIME)) ? ModCrewRepair(kind, cat, item, dmg, (expr)) : (expr))
#define CREWMOD_REPAIR_S(kind, cat, item, dmg, s)   if (SH3MOD_OWNED(SH3OV_CREW) || SH3MOD_FILTERING(SH3F_REPAIR_TIME)) s = ModCrewRepair(kind, cat, item, dmg, s);
// a wounded member's healing (the game's 1): the owner's Heal
#define CREWMOD_HEAL(i, cat, gain)                  (SH3MOD_OWNED(SH3OV_CREW) ? ModCrewHeal(i, cat, PB_FULL_HP(crew[i]), gain) : (gain))
#define CREWMOD_TICK()                              if (SH3MOD_OWNED(SH3OV_CREW) || SH3MOD_LISTENING(SH3EV_CREW_TICK)) ModCrewTick(this);
#define CREWMOD_CASUALTY(i, state)                  if (SH3MOD_LISTENING(SH3EV_CREW_CASUALTY)) ModCrewCasualty(i, state);
#define CREWMOD_REPAIRED(kind, cat, item)           if (SH3MOD_LISTENING(SH3EV_REPAIRED)) ModCrewRepaired(kind, cat, item);
#else                                       // VC7.1: the game's values
#define CREWMOD_LEVEL(lvl)                          (lvl)
#define CREWMOD_CASUALTIES(n, cat, list, count)
#define CREWMOD_REPAIR(kind, cat, item, dmg, expr)  (expr)
#define CREWMOD_REPAIR_S(kind, cat, item, dmg, s)
#define CREWMOD_HEAL(i, cat, gain)                  (gain)
#define CREWMOD_TICK()
#define CREWMOD_CASUALTY(i, state)
#define CREWMOD_REPAIRED(kind, cat, item)
#define CREWMOD_FATIGUE(i, cat, add)                (add)
#define CREWMOD_REST(i, cat, step)                  (step)
#define CREWMOD_MORALE_START()
#define CREWMOD_MORALE(a, c)
#define CREWMOD_SHOWN_TIME(kind, cat, item, dmg, s, t) (t)
#define CREWMOD_TICK_SECONDS                        600.0f
#endif
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#include "../../Sim/Submarine.h"        // unit_Ship / unit_Submarine (the player boat: CareerUnitB, GetSelectionB)
#include "../../Mission/MisUnitsConfig.h"  // CMisUnitsConfig (CGameSim::m_units)
#include "PageEventCamera.h"             // CPageEventCamera (m_bShowInset)
#include "../../Sim/Cannon.h"            // wpn_Cannon (the player boat's guns: UpdateCrew)
#include "../../Mission/MisSelection.h"  // SelNode, g_FullSelNodes (the damage zones: UpdateCrew)
#include "../../SH3Collisions/SH3ZonesCtrl.h"   // CZoneState
// Category B switches of this page (docs/stability/GAMEPLAY_FIXES.md)
STAB_SWITCH(FixPromotionMarks, 1)            // SH3A-25
STAB_SWITCH(FixDamageControlCasualties, 0)   // SH3A-39
STAB_SWITCH(FixWatchPlanFlakCheck, 1)        // SH3A-41
STAB_SWITCH(FixSwapCrewCategory, 1)          // SH3A-42
STAB_SWITCH(FixDismissToPool, 1)             // SH3A-43
STAB_SWITCH(FixReturnOfficerFull, 1)         // SH3A-44
STAB_SWITCH(FixBarracksDisplay, 1)           // SH3A-48
STAB_SWITCH(FixWoundedToBunks, 1)            // SH3A-52
STAB_SWITCH(FixOfficerDropCompartment, 1)    // SH3A-53
STAB_SWITCH(FixMedalHitPoints, 1)            // SH3A-54
STAB_SWITCH(FixFreeHiring, 1)                // SH3A-55
STAB_SWITCH(FixPromotedOfficerPost, 1)       // SH3A-56
STAB_SWITCH(FixMedalHighlight, 1)            // SH3A-57
STAB_SWITCH(FixDuplicateItemRepair, 1)       // SH3A-59
STAB_SWITCH(FixPoolListBounds, 1)            // SH3A-47 (new, '?' entry)
STAB_SWITCH(FixCrewSwapCompartment, 1)       // A3-G1-31 (B since 2026-11-30); audit3 (docs/stability/audit3/fixes_sh3.md)
STAB_SWITCH(FixWoundedCounter, 1)            // A3-G1-15
STAB_SWITCH(FixRestMarkMorale, 1)            // A3-G1-16
STAB_SWITCH(FixAftRoomCasualties, 1)         // A3-G1-21
STAB_SWITCH(FixDiveOfficerPost, 1)           // A3-G1-22
STAB_SWITCH(FixHireOfficerPost, 1)           // A3-G1-23
STAB_SWITCH(FixWoundedBadge, 1)              // A3-G1-27, A3-G1-28
STAB_SWITCH(FixBridgeDoubleClick, 1)         // A3-G1-29
void StabDoubleClickConsumed();              // A3-G1-10 (SH3/input.cpp)


// Career fields not in the shared CCareer layout (offset access).


// SH3A-48 (B, FixBarracksDisplay): the portrait control m_pPortrait (77 frames) holds pool candidates at
// frame = face and officers at face + 32, so pool faces 32..51 and officer faces 0..19 shared frames
// (wrong portrait) and officer faces 45..51 fell past frame 76 (blank).  Both load the same picture
// (ofaces/<face>.tga), so with the fix the officers use frame = face too.
#define PB_OFFICER_FACE_FRAME(face) (STAB_FIX(FixBarracksDisplay) ? (face) : (face) + 32)

// SH3A-47: the pool list views scroll an origin m_nPoolScroll[list] of up to n - 3 and touch 12 (PoolPageUp:
// 21) rows from it.  (B, FixPoolListBounds) the officer icons m_pPoolOfficerIcons[32] end at 31: indices 32.. are
// m_pPoolEntryMarks[0..] (the grade badges), whose state / frame / position the views changed.  (A, StabOn) the
// record reads of the hidden rows past list B ran past e[120] (into the next pool, or past g_CrewPools
// for pool 1); they stay in the array (the values only feed hidden controls).
#define PB_POOL_ICON_OK(j) (!STAB_FIX(FixPoolListBounds) || (j) < 32)
#define PB_POOL_REC(i) STAB_SEL(StabClamp((i), 0, 120), (i))

// SH3A-54 (B, FixMedalHitPoints): the hit point bonus of the two medals the award adds to m_hitPoints
// (Message: k == 1 -> list[5] == 1, +0x1d9934; k == 4 -> list[10] == 6, +0x1d9930), recomputed from
// the medals held, so nothing new is stored (crew-file format unchanged).
inline float MedalHpBonus(const SCrewRec& r)
{
    float b = 0.0f;
    if (r.m_medalIdx[1] == 1)
        b += CareerB()->m_hpStep1stClass;
    if (r.m_medalIdx[6] == 6)
        b += CareerB()->m_hpStep;
    return b;
}
// The full hit points of a man: the grade's value (g_crewHp), plus his medal bonus with the fix.
#define PB_FULL_HP(r) (g_crewHp[(r).m_grade] + (STAB_FIX(FixMedalHitPoints) ? MedalHpBonus(r) : 0.0f))
// A wounded man is fit again at his full value: `==' in the original (never for non-integer values).
#define PB_HEALED(r) (STAB_FIX(FixMedalHitPoints) ? (r).m_hitPoints >= PB_FULL_HP(r) : (r).m_hitPoints == g_crewHp[(r).m_grade])

inline SCrewRec& CrewRef(int i) { return g_crew[i]; }
inline SCrewRec* CrewPtr(int i) { return &g_crew[i]; }

// Officer slot (g_crew index) of a crew category, -1 for none.
inline int OfficerSlot(int cat)
{
    if (cat <= 2)
        return cat;
    if (cat < 9)
        return cat + 2;
    if (cat == 9 || cat == 10)
        return 0;
    if (cat == 11)
        return 11;
    return -1;
}

// (the head tables are CGameInfo's SHeadSets m_headSets[0] officers / [1] crew, the pools of used (nation,
// head) pairs its SHeadPools m_usedHeads[0] crew / [1] recruits: game/gameinfo.h)
// An animated crew figure of the barracks scene (0x5c bytes; the ctor's tables): the attributes of a
// new recruit, copied field by field into its pool record (GenerateCrew; the record field in brackets).
// +0x3c..+0x58 are PickCrewHead's outputs.
struct SBarracksFigure {
    int m_nSurname;             // +0x00  surname (g_CrewSurnames* index)
    int m_nFirstName;           // +0x04  first name (g_CrewFirstNames index)
    int m_nGrade;               // +0x08  grade (g_crewHp index; also the rank)
    int m_c;
    float m_fMorale;            // +0x10
    float m_fFatigue;           // +0x14
    int m_nQual0;               // +0x18  m_nQual0..m_nQual2: specialisations (m_qual[], m_nQuals of them)
    int m_nQual1;               // +0x1c
    int m_nQual2;               // +0x20
    int m_nQuals;               // +0x24  (m_nQual)
    int m_nSpecial;             // +0x28  (m_special, officer pool only)
    int m_nPatrols;             // +0x2c
    float m_fHitPoints;         // +0x30
    float m_fRenown;            // +0x34
    int m_nExp;                 // +0x38  experience
    int m_nHead;                // +0x3c  (m_head: the head set's nation)
    int m_nHeadTga;             // +0x40  (m_headTga: the head within it)
    int m_nBody;                // +0x44
    int m_nBodyTga;             // +0x48
    bool m_bHasHelmet;          // +0x4c
    int m_nHelmet;              // +0x50
    int m_nHelmetTga;           // +0x54
    int m_nVoice;               // +0x58
};

// Appends a (nation, head) pair to a pool.  (name invented)
inline void AddUsedHead(SHeadPool* p, int nation, int head)
{
    p->m_nation[p->m_n] = nation;
    p->m_head[p->m_n] = head;
    p->m_n++;
}

// The officers' head set of the career.
inline SHeadSet* OfficerHeads() { return &CareerB()->m_headSets[0]; }

// Fills recruit pool records start..start+n-1 from the figures: name, the face index (type 2)
// and the attributes; registers the name pair as used (crew list for type 2, recruits else).
// (name invented)
// FUNCTION: SH3 0x00412890
void GenerateCrew(int n, int start, int type, SBarracksFigure* f, char (*first)[20], char (*last)[30])
{
    CCrewPool* pool = &g_CrewPools[g_CrewPoolSel];
    CCareer* c = CareerB();
    for (int i = 0; i < n; i++) {
#define r (&pool->e[start + i])
        SBarracksFigure* g = &f[i];
        sprintf(r->name, "%s %s", first[g->m_nFirstName], last[g->m_nSurname]);
        if (type == 2) {
            r->m_index = 0;
            for (int k = 0; k < g->m_nHead; k++)
                r->m_index += OfficerHeads()->m_nHeadTga[k] * OfficerHeads()->m_nTga[0] * 2;
            r->m_index += (g->m_bHasHelmet != 0) + (OfficerHeads()->m_nTga[0] * g->m_nHeadTga + g->m_nBodyTga) * 2;
            AddUsedHead(&c->m_usedHeads[0], g->m_nHead, g->m_nHeadTga);
        } else {
            AddUsedHead(&c->m_usedHeads[1], g->m_nHead, g->m_nHeadTga);
        }
        r->m_type = type;
        r->m_grade = g->m_nGrade;
        r->m_head = g->m_nHead;
        r->m_headTga = g->m_nHeadTga;
        r->m_body = g->m_nBody;
        r->m_bodyTga = g->m_nBodyTga;
        r->m_hasHelmet = g->m_bHasHelmet;
        r->m_helmet = g->m_nHelmet;
        r->m_helmetTga = g->m_nHelmetTga;
        r->m_voice = g->m_nVoice;
        r->m_renown = g->m_fRenown;
        r->m_patrols = g->m_nPatrols;
        r->m_morale = g->m_fMorale;
        r->m_fatigue = g->m_fFatigue;
        r->m_healthStatus = 0;
        r->m_hitPoints = g->m_fHitPoints;
        r->m_exp = (float)g->m_nExp;
        r->m_rank = g->m_nGrade;
        if (type == 0) {
            r->m_nQual = 0;
            r->m_special = -1;
        } else {
            r->m_nQual = g->m_nQuals;
            for (int k = 0; k < g->m_nQuals; k++)
                r->m_qual[k] = (&g->m_nQual0)[k];
            if (type == 2)
                r->m_special = g->m_nSpecial;
            else
                r->m_special = -1;
        }
        for (int k = 0; k < 9; k++)
            r->m_medalIdx[k] = -1;
    }
}
#undef r

// Fills the pool with every (nation, head) pair of the head set.  (name invented)
// FUNCTION: SH3 0x00412ae0
void FillHeadPool(SHeadSet t, SHeadPool* pool)
{
    memset(pool, 0xff, sizeof(SHeadPool));
    pool->m_n = 0;
    for (int i = 0; i < t.m_nNations; i++) {
        for (int j = 0; j < t.m_nHeadTga[i]; j++) {
            STAB_RET(pool->m_n >= 121)   // A3-G1-18 (A): the pool has 121 pairs, the head tables allow 200
            pool->m_nation[pool->m_n] = i;
            pool->m_head[pool->m_n] = j;
            pool->m_n++;
        }
    }
}

// Removes the pairs of `used` from the pool (marks them -1).  (name invented)
// FUNCTION: SH3 0x00412b60
void RemoveUsedHeads(SHeadPool used, SHeadPool* pool)
{
    for (int i = 0; i < used.m_n; i++) {
        for (int j = 0; j < pool->m_n; j++) {
            if (pool->m_nation[j] == used.m_nation[i] && pool->m_head[j] == used.m_head[i]) {
                pool->m_nation[j] = -1;
                pool->m_head[j] = -1;
            }
        }
    }
}

// Builds the pool of free heads for the crew (mode 0) or the recruits (mode 1, 2): all pairs
// minus the ones in use on board and in the career's used-head pools.  (name invented)
// FUNCTION: SH3 0x00412bd0
void BuildHeadPool(SHeadPool* out, int mode)
{
    SHeadPool pool;
    if (mode == 0) FillHeadPool(CareerB()->m_headSets[0], &pool);   // a call per arm
    else FillHeadPool(CareerB()->m_headSets[1], &pool);
    for (int i = mode != 0 ? 13 : 0; i < (mode != 0 ? 121 : 13); i++) {
        SCrewRec* r = &g_crew[i];
        if (r->id != -1 || r->m_healthStatus == 2) {
            for (int k = 0; k < pool.m_n; k++) {
                if (pool.m_nation[k] == r->m_head && pool.m_head[k] == r->m_headTga) {
                    pool.m_nation[k] = -1;
                    pool.m_head[k] = -1;
                }
            }
        }
    }

    if (mode == 0) { CCareer* c = CareerB();
        RemoveUsedHeads(c->m_usedHeads[0], &pool);
        c->m_usedHeads[0].m_n = 0;
    } else { CCareer* c = CareerB();
        RemoveUsedHeads(c->m_usedHeads[1], &pool);
        if (mode == 2)
            c->m_usedHeads[1].m_n = 0;
    }
    int n = 0;
    memset(out, 0xff, sizeof(SHeadPool));
    for (int k = 0; k < pool.m_n; k++) {
        if (pool.m_nation[k] != -1 && pool.m_head[k] != -1) {
            out->m_nation[n] = pool.m_nation[k];
            out->m_head[n] = pool.m_head[k];
            n++;
        }
    }
    out->m_n = n;
}
// Where a crew member (career crew record idx + 13) would be listed in the recruit pool: the
// first pool entry (list A for petty officers when `pool`, else list B for seamen) ranked below
// it (lower grade, or same grade and no more renown); -1 when it goes to the end.
inline CPageNetObject::CPageNetObject() : MsgNet::CMessage(true) {}   CPageBarracks::~CPageBarracks() {}   // defined here, after BuildHeadPool; the destructor (0x412e00) out of class here (PAGEBARRACKS_DTOR)
// FUNCTION: SH3 0x00412e60
int CPageBarracks::FindCareerCrew(int idx, bool pool)
{
    SCrewRec* c = &g_crew[idx + 13];
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int i = 0;
    if (pool) {
        for (i = 0; i < p->nA; i++) {
            SCrewRec* e = &p->e[32 + i];
            if (e->m_grade < c->m_grade)
                return i;
            if (e->m_grade == c->m_grade && e->m_renown <= c->m_renown)
                return i;
        }
    } else {
        for (i = 0; i < p->nB; i++) {
            SCrewRec* e = &p->e[62 + i];
            if (e->m_grade < c->m_grade)
                return i;
            if (e->m_grade == c->m_grade && e->m_renown <= c->m_renown)
                return i;
        }
    }
    return -1;
}

// Sets the range of the pool scroll slider (m_pPoolSlider) for a list of b entries (three visible).
// FUNCTION: SH3 0x00412f20
void CPageBarracks::UpdateRank(int a, int b)
{
    if (a < 6)
        m_pPoolSlider->m_value = b - 3;
    else
        m_pPoolSlider->m_value = b - a / 2 - 3;
    m_pPoolSlider->m_max = b - 3;
    m_nPoolScrollMax = b - 3;
    m_pPoolSlider->m_value = m_pPoolSlider->m_max - m_pPoolSlider->m_value;
    m_pPoolPageUp->m_focusable = 1;
    m_pPoolPageDown->m_focusable = 1;
    m_pPoolSlider->m_focusable = 1;
}

// Shows or hides the controls (check box, frame, label, skill bar) of the bridge category 0,
// the flak category 10 and, on boats with a deck gun (campaign modes 1 and 2), the deck gun
// category 9 (the deck stations; see RebalanceAll for the crew they lose on diving).
// FUNCTION: SH3 0x00412fc0
void CPageBarracks::ShowOfficerButtons(bool on)
{
    m_pStationChecks[0]->m_state = 0;
    m_pCategoryFrames[0]->m_state = 0;
    m_pCategoryIcons[0]->m_state = 0;
    m_pSkillBars[0]->m_state = 0;
    m_pStationChecks[9]->m_state = 0;
    m_pCategoryFrames[9]->m_state = 0;
    m_pCategoryIcons[9]->m_state = 0;
    m_pSkillBars[9]->m_state = 0;
    m_pStationChecks[10]->m_state = 0;
    m_pCategoryFrames[10]->m_state = 0;
    m_pCategoryIcons[10]->m_state = 0;
    m_pSkillBars[10]->m_state = 0;
    int k;
    if (g_CampaignMode == 0 || g_CampaignMode == 3)
        k = 0;
    else
        k = 9;
    m_pSkillBars[0]->m_state = m_pCategoryIcons[0]->m_state = m_pCategoryFrames[0]->m_state = m_pStationChecks[0]->m_state = on ? 1 : 0;
    if (on)
        m_pStationChecks[0]->m_focusable = 1;
    m_pSkillBars[k]->m_state = m_pCategoryIcons[k]->m_state = m_pCategoryFrames[k]->m_state = m_pStationChecks[k]->m_state = on ? 1 : 0;
    if (on)
        m_pStationChecks[k]->m_focusable = 1;
    m_pSkillBars[10]->m_state = m_pCategoryIcons[10]->m_state = m_pCategoryFrames[10]->m_state = m_pStationChecks[10]->m_state = on ? 1 : 0;
    if (on)
        m_pStationChecks[10]->m_focusable = 1;
    m_pOfficerPostFrames[0]->m_state = on ? 1 : 0;
}

// Lays out the crew slot icons from..to of a category (row at x, y; 19 pixels apart) and
// stores their positions in m_fSlotX/m_fSlotY.  (name invented)
// FUNCTION: SH3 0x004131e0
void CPageBarracks::PlaceCrewSlots(int cat, int from, int to, float x, float y, int base, int scale, bool flag)
{
    for (int j = from; j < to; j++) {
        float px = (float)((j - from) * 19) + x;
        m_fSlotX[cat][j] = px + 7.0f;
        m_fPostBoxW[g_CampaignMode * 13] = 40.0f;
        if (flag)
            m_fSlotX[cat][j] = m_fPostBoxW[g_CampaignMode * 13] + m_fSlotX[cat][j];
        if (cat == 1) {
            if (g_CampaignMode != 2) m_fSlotX[1][j] -= 1.0f; else m_fSlotX[1][j] = px; }
        m_fSlotY[cat][j] = from == 0 ? y - 8.0f : y - 5.0f;
        if (cat == 2 || cat == 0 || cat == 11) {
            m_fSlotY[cat][j] = y - 5.0f;
            if (cat == 11 && g_CampaignMode == 3)
                m_fSlotX[11][j] -= 30.0f;
        }
        m_pSlotSpecIcons[base + j]->MoveTo(m_fSlotX[cat][j] + 8.0f,
                                 m_fSlotY[cat][j] - 1.0f / (float)scale * m_fCatBoxH[cat + g_CampaignMode * 12] + 22.0f, 16.0f, 16.0f, 0.0f);
        m_pSlotFigures[base + j]->MoveTo(m_fSlotX[cat][j], m_fSlotY[cat][j], 16.0f, 40.0f, 0.0f);
        m_pSlotRestMarks[base + j]->MoveTo(m_fSlotX[cat][j] + 16.0f - 5.0f, m_fSlotY[cat][j], 6.0f, 20.0f, 0.0f);
    }
}

// Shows the slot icons of category cat: its used range, minus the slots a boat class lacks
// (campaign modes 0 and 3 have no aft torpedo room 8 and no deck gun 9), and hides the rest
// of the category's maximum capacity cap[cat].
// FUNCTION: SH3 0x004133e0
void CPageBarracks::ShowCategorySlots(int cat)
{
    int cap[12] = { 4, 2, 3, 10, 10, 14, 16, 16, 8, 3, 4, 12 };
    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
        m_pSlotFigures[i - 13]->m_state = 1;
    if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (cat == 8 || cat == 9)) {

        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].first + (cat == 8 ? 8 : 3); i++) {
            m_pSlotFigures[i - 13]->m_state = 0;
            m_pSlotSpecIcons[i - 13]->m_state = 0;
            m_pSlotRestMarks[i - 13]->m_state = 0;
        }
    }
    int c = cap[cat];
    for (i = g_CrewRanges[cat].last; i < g_CrewRanges[cat].first + c; i++) {
        m_pSlotSpecIcons[i - 13]->m_state = 0;
        m_pSlotFigures[i - 13]->m_state = 0;
        m_pSlotRestMarks[i - 13]->m_state = 0;
    }
    if (cat == 10) {
        for (i = g_CrewRanges[10].first + cap[10]; i < g_CrewRanges[10].first + cap[10] + 2; i++) {
            m_pSlotSpecIcons[i - 13]->m_state = 0;
            m_pSlotFigures[i - 13]->m_state = 0;
            m_pSlotRestMarks[i - 13]->m_state = 0;
        }
    }
}

// Loads the small face pictures (ofaces/<face>_0.tga, seven frames) of the officer candidates
// in the selected recruit pool; m_nPoolFace[] keeps their face index.
// FUNCTION: SH3 0x004135a0
void CPageBarracks::LoadPoolFaces()
{
    char buf[256];
    int n = g_CrewPools[g_CrewPoolSel].nOfficers;
    int i;
    for (i = 0; i < n; i++) {
        m_pPoolOfficerIcons[i]->m_state = n < 12;
        m_nPoolFace[i] = g_CrewPools[g_CrewPoolSel].e[i].m_index;
        for (int j = 0; j < 7; j++) {
            sprintf(buf, "DATA/Menu/Data/ofaces/%s_0.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_nPoolFace[i], 0, 51), m_nPoolFace[i])]);   // SH3A-46: a face index from the crew file outside g_OfficerFaces[52]
            m_pPoolOfficerIcons[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, j * 0.125f, 0.0f, 0.125f, 0.625f);
        }
        m_pPoolOfficerIcons[i]->m_current = 0;
    }
    for (i = n; i < 32; i++)
        m_pPoolOfficerIcons[i]->m_state = 0;
    m_nPoolOfficers = n;
    m_nOfficers = g_nOfficers;
}

// Loads the large face pictures (ofaces/<face>.tga) into the portrait control m_pPortrait: frames
// 0..31 for the pool's officer candidates, 32 + face for the 13 officers on board.
// FUNCTION: SH3 0x00413710
void CPageBarracks::LoadOfficerFaces()
{
    char buf[256];
    int n = g_CrewPools[g_CrewPoolSel].nOfficers;
    int i;
    for (i = 0; i < n; i++) {
        sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_nPoolFace[i], 0, 51), m_nPoolFace[i])]);   // SH3A-46
        m_pPortrait->SetBitmapChecked(m_nPoolFace[i], buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);
    }
    for (i = 0; i < 13; i++) {
        m_nOfficerFace[i] = g_crew[i].m_index;
        sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_nOfficerFace[i], 0, 51), m_nOfficerFace[i])]);   // SH3A-46 (empty posts keep their last Index)
        m_pPortrait->SetBitmapChecked(PB_OFFICER_FACE_FRAME(m_nOfficerFace[i]), buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);   // SH3A-48
    }
}

// Resets the frames of the 12 visible pool list entries and hides the unused ones.
// FUNCTION: SH3 0x00413800
void CPageBarracks::ResetPoolList()
{
    int nA = g_CrewPools[g_CrewPoolSel].nA;
    int n = g_CrewPools[g_CrewPoolSel].nOfficers;
    m_pPoolCrewIcons[0]->m_current = 0;
    int i;
    for (i = 1; i < nA; i++) {
        if (i >= 12)
            break;
        m_pPoolCrewIcons[i]->m_current = 0;
    }
    for (i = n; i < 12; i++) {
        m_pPoolCrewIcons[i]->m_state = 0;
        m_pPoolSpecIcons[i]->m_state = 0;
        m_pPoolGradeBadges[i]->m_state = 0;
    }
}

static inline int PbSel(bool b, int x, int y) { if (b) return x; return y; } // stands for an unknown inline
// Lays out the conning-tower picture of the barracks from conning_barracks_<boat>.cfg: the
// emblem, the tower, the installed guns (M01..S03) and the radar / radar warning receiver.
// (name from the declaration; same file and layout code as CPageShell::LoadLayout)
// FUNCTION: SH3 0x00413890 (the file name is 100 bytes; the RWR block reads into its own 256-byte buffer)
void CPageBarracks::BuildCrewPage()
{
    CIniFile ini;
    CIniFile* cfg = &ini;
    char key[10];   // PozEmblem + NUL; the frame packer's density order puts key below k as in sh3.exe
    char section[32];
    char file[100]; char buf2[256];
    char buf[256];
    float pos[4], uv[4], gpos[4], guv[4];
    float x, y;
    sprintf(file, "data/menu/cfg/game/conning_barracks_%d.cfg", CareerB()->m_coningTower);
    cfg->CreateIniData(file);
    sprintf(section, "CT");
    sprintf(key, "PozEmblem");
    char* str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g", &x, &y);
    m_pEmblem->MoveTo(x, y, 10.0f, 10.0f, 0);
    m_pEmblem->Free();
    m_pEmblem->Alloc(1);
    if (strcmp(CareerB()->m_e0[0], "NULL"))
        m_pEmblem->SetBitmapChecked(0, CareerB()->m_e0[0], 0x40, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
    sprintf(key, "Pos");
    str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    m_pTowerAndGuns[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    m_pTowerAndGuns[0]->Free();
    m_pTowerAndGuns[0]->Alloc(1);
    int m;
    for (m = 0; m < 1; m++) {
        sprintf(key, "Mat %d", m);
        cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", m);
        str = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*str == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else {
            sscanf(str, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        }
        m_pTowerAndGuns[0]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    int i, k;
    for (i = 0; i < 3; i++)
        CareerB()->m_reported[i + 3] = true;
    char names[7][5] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
    int j, n, v;
    for (k = 1; k < 7; k++) {
        m_pTowerAndGuns[k]->m_state = 0;
        if (CareerB()->m_coningTower == 12)
            continue;
        sprintf(section, names[k]);
        sprintf(key, "Nb");
        n = cfg->GetPrivateProfileInt(section, key, PbSel(true, -1, 0));
        for (j = 0; j < n; j++) {
            sprintf(key, "GunIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if ((v = cfg->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_guns[k])
                continue;
            // gpos/guv are shared with the two radar blocks below (one frame object each in
            // sh3.exe); the CT emblem (x, y), Pos and Mat reads have their own.
            m_pTowerAndGuns[k]->m_state = 1;
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            m_pTowerAndGuns[k]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            m_pTowerAndGuns[k]->Free();
            m_pTowerAndGuns[k]->Alloc(1);
            for (m = 0; m < 1; m++) {
                sprintf(key, "Mat%d %d", j, m);
                cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop%d %d", j, m);
                str = cfg->GetPrivateProfileStringPtr(section, key, "");
                if (*str == 0) {
                    guv[0] = 0;
                    guv[1] = 0;
                    guv[2] = 1.0f;
                    guv[3] = 1.0f;
                } else {
                    sscanf(str, "%g,%g,%g,%g", &guv[0], &guv[1], &guv[2], &guv[3]);
                }
                m_pTowerAndGuns[k]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            }
            switch (k) {
            case 3:
            case 5:
                CareerB()->m_reported[4] = false;
                break;
            case 4:
                CareerB()->m_reported[5] = false;
                break;
            case 2:
            case 6:
                CareerB()->m_reported[3] = false;
                break;
            }
        }
    }
    // i/k (the loop counters above) receive the radar operator's compartment and slot
    m_pEquipPics[5]->m_state = 0;
    FindCrewSlotForQual(&i, &k, 3);
    if (i != -1 && k != -1) {
        sprintf(section, "RadarAntenna");
        n = cfg->GetPrivateProfileInt(section, "Nb", -1);
        for (j = 0; j < n; j++) {
            sprintf(key, "NameIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if ((v = cfg->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_upgrades[4])
                continue;
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            m_pEquipPics[5]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            m_pEquipPics[5]->Free();
            m_pEquipPics[5]->Alloc(1);
            sprintf(key, "Mat%d %d", j, 0);
            cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop%d %d", j, 0);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            if (*str == 0) {
                guv[0] = 0;
                guv[1] = 0;
                guv[2] = 1.0f;
                guv[3] = 1.0f;
            } else {
                sscanf(str, "%g,%g,%g,%g", &guv[0], &guv[1], &guv[2], &guv[3]);
            }
            m_pEquipPics[5]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            m_pEquipPics[5]->m_state = 1;
        }
    }
    m_pEquipPics[6]->m_state = 0;
    FindCrewSlotForQual(&i, &k, 0x28);
    if (i != -1 && k != -1) {
        sprintf(section, "RadarWarningReceiver");
        n = cfg->GetPrivateProfileInt(section, "Nb", -1);
        for (j = 0; j < n; j++) {
            sprintf(key, "NameIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if ((v = cfg->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_upgrades[5])
                continue;
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            m_pEquipPics[6]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            m_pEquipPics[6]->Free();
            m_pEquipPics[6]->Alloc(1);
            sprintf(key, "Mat%d 0", j);
            cfg->GetPrivateProfileString(section, key, "", buf2, 0xff);
            sprintf(key, "Crop%d 0", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            if (*str == 0) {
                guv[0] = 0;
                guv[1] = 0;
                guv[2] = 1.0f;
                guv[3] = 1.0f;
            } else {
                sscanf(str, "%g,%g,%g,%g", &guv[0], &guv[1], &guv[2], &guv[3]);
            }
            m_pEquipPics[6]->SetBitmapChecked(0, buf2, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            m_pEquipPics[6]->m_state = 1;
        }
    }
}

// Spelling aid (not original source): the "CropN" read of a material, default (0, 0, 1, 1).
#define PB_READ_UV(str, uv) \
    if (*str == 0) { uv[0] = 0; uv[1] = 0; uv[2] = 1.0f; uv[3] = 1.0f; } \
    else sscanf(str, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3])

// Lays out the damage / qualification view: the compartment pictures and icons (ID%d, ICON%d,
// FL%d, SUBS%d, CLK_DAM%d, ...) from damage_<campaign mode>.cfg and the installed equipment
// pictures (radar, RWR, guns) from conning_barracks_<boat>.cfg.  (name from the declaration)
// FUNCTION: SH3 0x00414450
void CPageBarracks::BuildQualPage()
{
    CIniFile dmgIni;
    CIniFile* dmg = &dmgIni;
    char section[32];
    char key[16];
    char file[100];
    char file2[99];
    char buf[256];
    char buf2[256];
    // pos/uv are declared per block, and the snorkel and each sensor iteration have their own comp:
    // the original frame has one object per block; key/section sizes from the frame
    char* str;
    int i, j, m, n, cnt, v;
    sprintf(file, "data/menu/cfg/game/damage_%d.cfg", g_CampaignMode);
    dmg->CreateIniData(file);
    CIniFile ctIni;
    CIniFile* ct = &ctIni;
    sprintf(file2, "data/menu/cfg/game/conning_barracks_%d.cfg", CareerB()->m_coningTower);
    ct->CreateIniData(file2);

    // compartment pictures shown from the conning tower file
    int ids[3] = { 0, 9, 10 };
    for (i = 0; i < 3; i++) { float pos[4];
        int id = ids[i];
        sprintf(section, "ID%d", id);
        sprintf(key, "Pos");
        str = ct->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pDamageGauges[id]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pDamageGauges[id]->Free();
        m_pDamageGauges[id]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            ct->GetPrivateProfileString(section, key, "", buf2, 0xff);
            sprintf(key, "Crop %d", m);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_pDamageGauges[id]->SetBitmapChecked(m, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
        sprintf(section, "ICON%d", id);
        sprintf(key, "Pos");
        str = ct->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pDamageIcons[ids[i]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pDamageIcons[id]->Free();
        m_pDamageIcons[id]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            ct->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_pDamageIcons[id]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }

    // the conning tower subsystems (SUBS0..3) and the guns (SUBS24, 26..28)
    m_pItemPictures[0]->m_state = 0;
    m_pItemPictures[1]->m_state = 0;
    m_pItemPictures[2]->m_state = 0;
    int subs[8] = { 0, 1, 2, 3, 0x18, 0x1a, 0x1b, 0x1c };
    m_pItemPictures[3]->m_state = 0;
    for (i = 0; i < 4; i++) {
        int id = subs[i];
        sprintf(section, "SUBS%d", id);
        if (i != 3) { float pos[4];
            sprintf(key, "Pos");
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_pItemPictures[id]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            cnt = ct->GetPrivateProfileInt(section, "Materials", -1);
            m_pItemPictures[id]->Free();
            m_pItemPictures[id]->Alloc(cnt);
            m_pItemPictures[id]->m_state = 1;
            for (m = 0; m < cnt; m++) { float uv[4];
                sprintf(key, "Mat %d", m);
                ct->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop %d", m);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_pItemPictures[id])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            }
        } else {
            int n = ct->GetPrivateProfileInt(section, "Nb", -1);
            for (j = 0; j < n; j++) { float pos[4]; float uv[4];
                sprintf(key, "NameIdx%d", j);
                if (!ct->EntryExists(section, key))
                    continue;
                if ((v = ct->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_upgrades[4])
                    continue;
                sprintf(key, "Pos%d", j);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
                m_pItemPictures[3]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
                m_pItemPictures[3]->Free();
                m_pItemPictures[3]->Alloc(1);
                sprintf(key, "Mat%d %d", j, 0);
                ct->GetPrivateProfileString(section, key, "", buf2, 0xff);
                sprintf(key, "Crop%d %d", j, 0);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_pItemPictures[3])->SetBitmapChecked(0, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
                m_pItemPictures[3]->m_state = 1;
            }
        }
    }
    // radar warning receiver (SUBS40)
    m_pItemPictures[0x28]->m_state = 0;
    sprintf(section, "SUBS%d", 0x28);
    n = ct->GetPrivateProfileInt(section, "Nb", -1);
    for (j = 0; j < n; j++) {
        sprintf(key, "NameIdx%d", j);
        if (ct->EntryExists(section, key)
            && (v = ct->GetPrivateProfileInt(section, key, -1)) == CareerB()->m_upgrades[5]) { float pos[4]; float uv[4];
            sprintf(key, "Pos%d", j);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_pItemPictures[0x28]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            cnt = ct->GetPrivateProfileInt(section, "Materials", -1);
            m_pItemPictures[0x28]->Free();
            m_pItemPictures[0x28]->Alloc(cnt);
            sprintf(key, "Mat%d 0", j);
            ct->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop%d 0", j);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            ((MenuControl*)m_pItemPictures[0x28])->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            if (STAB_FIX(FixBarracksDisplay))   // SH3A-48: shown only for the fitted equipment
                m_pItemPictures[0x28]->m_state = 1;
        }
        if (!STAB_FIX(FixBarracksDisplay))   // SH3A-48 (B, FixBarracksDisplay): was shown whenever the file lists any entry
        m_pItemPictures[0x28]->m_state = 1;
    }
    // installed guns; an empty mount (-100) takes the next of the extra mounts
    CCareer* c = CareerB();
    int gun[4];
    gun[0] = c->m_guns[1];
    gun[1] = c->m_guns[2];
    gun[2] = c->m_guns[3];
    gun[3] = c->m_guns[4];
    int extra = 0;
    if (STAB_FIX(FixBarracksDisplay)) {
        // SH3A-48 (B, FixBarracksDisplay): with the deck gun and both flak mounts empty the indices ran to
        // m_guns[6] / [7] (past the six mounts: padding, a stray gun picture); no extra mount left = none
        for (int g = 0; g < 4; g++)
            if (gun[g] == -100)
                gun[g] = 4 + extra < 6 ? c->m_guns[4 + extra++ + 1] : -100;
    } else {
    if (c->m_guns[1] == -100)
        gun[0] = c->m_guns[4 + extra++ + 1];
    if (c->m_guns[2] == -100)
        gun[1] = c->m_guns[4 + extra++ + 1];
    if (c->m_guns[3] == -100)
        gun[2] = c->m_guns[4 + extra++ + 1];
    if (gun[3] == -100)
        gun[3] = c->m_guns[4 + extra + 1];
    }
    for (i = 0; i < 4; i++) {
        int id = subs[i + 4];
        sprintf(section, "SUBS%d", id);
        int n = ct->GetPrivateProfileInt(section, "Nb", -1);
        for (j = 0; j < n; j++) { float pos[4];
            sprintf(key, "GunIdx%d", j);
            if (!ct->EntryExists(section, key))
                continue;
            if (ct->GetPrivateProfileInt(section, key, -1) != gun[i])
                continue;
            sprintf(key, "Pos%d", j);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_pItemPictures[subs[i + 4]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            sprintf(key, "Materials%d", j);
            cnt = ct->GetPrivateProfileInt(section, key, -1);
            m_pItemPictures[id]->Free();
            m_pItemPictures[id]->Alloc(cnt);
            for (m = 0; m < cnt; m++) { float uv[4];
                sprintf(key, "Mat%d %d", j, m);
                ct->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop%d %d", j, m);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_pItemPictures[id])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            }
        }
    }

    // compartments 1..8 and their icons from the damage file
    for (i = 1; i < 9; i++) { float pos[4];
        sprintf(section, "ID%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pDamageGauges[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pDamageGauges[i]->Free();
        m_pDamageGauges[i]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_pDamageGauges[i]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
        sprintf(section, "ICON%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pDamageIcons[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pDamageIcons[i]->Free();
        m_pDamageIcons[i]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf2, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_pDamageIcons[i]->SetBitmapChecked(m, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }
    // flooding pictures FL0..7 (m_pDamageGauges[11..18])
    for (i = 0; i < 8; i++) { float pos[4]; float uv[4];
        sprintf(section, "FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pDamageGauges[11 + i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pDamageGauges[11 + i]->Free();
        m_pDamageGauges[11 + i]->Alloc(1);
        sprintf(key, "Mat %d", 0);
        dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", 0);
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        PB_READ_UV(str, uv);
        m_pDamageGauges[11 + i]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    // the other subsystems (all but the conning tower ones and the upgrade ones below)
    for (i = 0; i < 44; i++) { float pos[4];
        if (i == 0 || i == 1 || i == 2 || i == 3 || i == 0x18 || i == 0x1a || i == 0x1b || i == 0x1c
            || i == 4 || i == 0x2b || i == 0x29 || i == 6 || i == 0x28 || i == 0x2a)
            continue;
        sprintf(section, "SUBS%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pItemPictures[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        int cnt = dmg->GetPrivateProfileInt(section, "Materials", -1);
        m_pItemPictures[i]->Free();
        m_pItemPictures[i]->Alloc(cnt);
        for (m = 0; m < cnt; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            ((MenuControl*)m_pItemPictures[i])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }
    // upgradeable subsystems: picture chosen by the installed upgrade
    {
        int sub[5] = { 4, 0x2b, 0x29, 6, 0x2a };
        int upg[5] = { 2, 2, 3, 4, 6 };
        for (i = 0; i < 5; i++) {
            m_pItemPictures[sub[i]]->m_state = 0;
            sprintf(section, "SUBS%d", sub[i]);
            n = dmg->GetPrivateProfileInt(section, "Nb", -1);
            for (j = 0; j < n; j++) {
                sprintf(key, "NameIdx%d", j);
                if (dmg->EntryExists(section, key)
                    && (v = dmg->GetPrivateProfileInt(section, key, -1)) == CareerB()->m_upgrades[upg[i]]) { float pos[4]; float uv[4];
                    sprintf(key, "Pos%d", j);
                    str = dmg->GetPrivateProfileStringPtr(section, key, "");
                    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
                    m_pItemPictures[sub[i]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
                    int cnt = dmg->GetPrivateProfileInt(section, "Materials", -1);
                    m_pItemPictures[sub[i]]->Free();
                    m_pItemPictures[sub[i]]->Alloc(cnt);
                    sprintf(key, "Mat%d 0", j);
                    dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
                    sprintf(key, "Crop%d 0", j);
                    str = dmg->GetPrivateProfileStringPtr(section, key, "");
                    PB_READ_UV(str, uv);
                    ((MenuControl*)m_pItemPictures[sub[i]])->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
                    if (STAB_FIX(FixBarracksDisplay))   // SH3A-48: shown only for the fitted equipment
                        m_pItemPictures[sub[i]]->m_state = 1;
                }
                if (!STAB_FIX(FixBarracksDisplay))   // SH3A-48 (B, FixBarracksDisplay): was shown whenever the file lists any entry (hydrophone, sonar, radar, decoy on boats without them)
                m_pItemPictures[sub[i]]->m_state = 1;
            }
        }
    }
    // damage / flooding click areas and icons
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "CLK_DAM%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pPumpTimeTexts[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "ICON_DAM%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pPumpTimeIcons[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "CLK_FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pSinkTimeTexts[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "ICON_FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pSinkTimeIcons[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    // compartments 8 and 9 exist only outside campaign modes 0 and 3
    if (g_CampaignMode == 0 || g_CampaignMode == 3) {
        m_pDamageGauges[9]->m_state = 0;
        m_pDamageIcons[9]->m_state = 0;
        m_pDamageGauges[8]->m_state = 0;
        m_pDamageIcons[8]->m_state = 0;
    } else {
        m_pDamageGauges[9]->m_state = 1;
        m_pDamageIcons[9]->m_state = 1;
        m_pDamageGauges[8]->m_state = 1;
        m_pDamageIcons[8]->m_state = 1;
    }
    // snorkel
    int comp; { int slot;
    m_pEquipPics[0]->m_state = 0;
    FindCrewSlotForQual(&comp, &slot, 0x19);
    if (comp != -1 && slot != -1 && CareerB()->m_upgrades[7] != -1) { float pos[4]; float uv[4];
        sprintf(section, "Snorkel");
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_pEquipPics[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_pEquipPics[0]->Free();
        m_pEquipPics[0]->Alloc(1);
        sprintf(key, "Mat %d", 0);
        dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", 0);
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        PB_READ_UV(str, uv);
        m_pEquipPics[0]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        m_pEquipPics[0]->m_state = 1;
    } }
    // sensor / decoy pictures (m_pEquipPics[1..5]), shown when a crew member can operate them
    char names[5][30] = { "Hydrophone", "Hydrophone_Rec", "SONAR", "Radar", "Decoy_Launcher" };
    int sub[5] = { 4, 0x2b, 0x29, 6, 0x2a };
    int upg[5] = { 2, 2, 3, 4, 6 };
    for (int i = 0; i < 5; i++) { int comp, slot;
        (&m_pEquipPics[1])[i]->m_state = 0;
        FindCrewSlotForQual(&comp, &slot, sub[i]);
        if (comp == -1 || slot == -1)
            continue;
        sprintf(section, names[i]);
        int n = dmg->GetPrivateProfileInt(section, "Nb", -1);
        for (j = 0; j < n; j++) { float pos[4]; float uv[4];
            sprintf(key, "NameIdx%d", j);
            if (!dmg->EntryExists(section, key))
                continue;
            if ((v = dmg->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_upgrades[upg[i]])
                continue;
            sprintf(key, "Pos%d", j);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            (&m_pEquipPics[1])[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            (&m_pEquipPics[1])[i]->Free();
            (&m_pEquipPics[1])[i]->Alloc(1);
            sprintf(key, "Mat%d 0", j);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop%d 0", j);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            (&m_pEquipPics[1])[i]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            (&m_pEquipPics[1])[i]->m_state = 1;
        }
    }
}

// Lays out the controls of the crew view relative to (x, y).  (name from the declaration)
// FUNCTION: SH3 0x00416750
void CPageBarracks::SetPoolOrigin(float x, float y)
{
    m_pHealthStatus->MoveTo(x + 49.0f, y - 85.0f, 64.0f, 64.0f, 0.0f);
    float pos[6][2] = {
        { x + 250.0f, y - 99.0f }, { -1.0f, -1.0f }, { x + 190.0f, y - 108.0f },
        { x, y - 77.0f }, { x + 313.0f, y - 185.0f }, { x, y - 180.0f }
    };
    int i;
    for (i = 0; i < 6; i++)
        m_pCrewCaptions[i]->MoveTo(pos[i][0], pos[i][1], 150.0f, 20.0f, 0.0f);
    for (i = 0; i < 3; i++) {
        m_pSpecTexts[i]->MoveTo(x + 273.0f, y - 125.0f - (float)(i * 20), 180.0f, 20.0f, 0.0f);
        m_pSpecIcons[i]->MoveTo(x + 250.0f, y - 121.0f - (float)(i * 20), 22.0f, 22.0f, 0.0f);
    }
    float x2 = x + 129.0f;
    m_pMoraleLabel->MoveTo(x2, y - 99.0f, 180.0f, 20.0f, 0.0f);
    m_pFatigueLabel->MoveTo(x2, y - 124.0f, 180.0f, 20.0f, 0.0f);
    m_pHitPointsLabel->MoveTo(x2, y - 151.0f, 180.0f, 20.0f, 0.0f);
    m_pExpBarItem->MoveTo(x, y - 186.0f, 180.0f, 20.0f, 0.0f);
    m_pHitPointsBar->MoveTo(x2, y - 166.0f, 80.0f, 4.0f, 0.0f);
    m_pExpBar->MoveTo(x, y - 195.0f, 210.0f, 4.0f, 0.0f);
    m_pMoraleBar->MoveTo(x2, y - 115.0f, 80.0f, 4.0f, 0.0f);
    m_pFatigueBar->MoveTo(x2, y - 139.0f, 80.0f, 4.0f, 0.0f);
    float yb = y - 49.0f;
    for (i = 0; i < 9; i++) {
        m_fQualIconX[i] = (float)((i + 2) * 32) + x + 220.0f;
        m_fQualIconY[i] = yb;
        if (i == 4 || i == 5) {
            m_fQualIconX[i] = m_fQualIconX[3];
            m_fQualIconY[i] = yb;
        } else if (i == 6) {
            m_fQualIconX[6] = x + 220.0f;
            m_fQualIconY[6] = yb - 22.0f;
        } else if (i > 6) {
            m_fQualIconX[i] = i == 8 ? x + 220.0f : x + 252.0f;
            m_fQualIconY[i] = yb;
        }
        m_pQualIcons[i]->MoveTo(m_fQualIconX[i], m_fQualIconY[i], (float)(i == 6 ? 64 : 32), 32.0f, 0.0f);
    }
    m_pNameText->MoveTo(x, y - 37.0f, 175.0f, 20.0f, 0.0f);
    m_pGradeText->MoveTo(x, y - 57.0f, 175.0f, 20.0f, 0.0f);
    float x3 = x + 150.0f;
    m_pExpText->m_format = 0;
    m_pExpText->MoveTo(x3, y - 180.0f, 50.0f, 20.0f, 0.0f);
    m_pExpText->m_state = 0;
    m_pPatrolsText->MoveTo(x3, y - 77.0f, 50.0f, 20.0f, 0.0f);
    m_pPatrolsText->m_format = 0;
    m_pRenownText->MoveTo(x + 403.0f, y - 185.0f, 50.0f, 20.0f, 0.0f);
    m_pRenownText->m_format = 0;
    m_pWasWoundedText->MoveTo(658.0f, 95.0f, 350.0f, 20.0f, 0.0f);
    m_pCrewExtraText->MoveTo(x + 260.0f, y - 109.0f, 154.0f, 20.0f, 0.0f);
    m_pPortrait->MoveTo(x, y - 97.0f, 64.0f, 80.0f, 0.0f);
    float y2 = y - 143.0f;
    m_pOfficerGradeBadge->MoveTo(x + 68.0f, y2, 12.0f, 32.0f, 0.0f);
    m_pCrewFigure->MoveTo(x, y - 96.0f, 32.0f, 128.0f, 0.0f);
    m_pCrewGradeBadge->MoveTo(x + 24.0f, y2, 15.0f, 32.0f, 0.0f);
}

// Enables the pool slider for a list of a entries (scroll list b) when more than three are
// listed, else disables it.
// FUNCTION: SH3 0x00416d10
void CPageBarracks::SetSlider(int a, int b)
{
    if (a > 3) {
        UpdateRank(0, a);
        m_pPoolSlider->m_value = (a - 4) / 3 - m_nPoolScroll[b] / 3 + 1;
        return;
    }
    m_pPoolPageUp->m_focusable = 0;
    m_pPoolPageDown->m_focusable = 0;
    m_pPoolSlider->m_value = 0;
    m_pPoolSlider->m_max = 1;
    m_pPoolSlider->m_focusable = 0;
}

// Shows the pool list of a recruit group (0: crew, 1: officers, 2: petty officers) with
// the three entries from the group's scroll position.  (name from the declaration)
// FUNCTION: SH3 0x00416db0
void CPageBarracks::ShowPoolPos(int mode)
{
    int sel = g_CrewPoolSel;
    int n0 = g_CrewPools[sel].nOfficers;
    int nA = g_CrewPools[sel].nA;
    int nB = g_CrewPools[sel].nB;
    int i;
    int j;
    switch (mode) {
    case 0:
        for (j = 0; j < 12; j++) {
            m_pPoolCrewIcons[j]->m_state = 0;
            m_pPoolSpecIcons[j]->m_state = 0;
            m_pPoolGradeBadges[j]->m_state = 0;
        }
        if (m_nSelPoolPetty != -1)
            m_pPoolCrewIcons[m_nSelPoolPetty]->m_current = 0;
        if (m_nSelPoolSeaman != -1)
            m_pPoolCrewIcons[m_nSelPoolSeaman]->m_current = 2;
        SetSlider(g_CrewPools[g_CrewPoolSel].nOfficers, 0);
        for (i = 0; i < 3; i++) {
            SCrewRec* r = &g_CrewPools[sel].e[m_nPoolScroll[0] + i];
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", r->name, (double)r->m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[0] + i < n0;
            m_pPoolViewItems[i]->SetTextID(g_CrewPools[sel].e[m_nPoolScroll[0] + i].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[0] + i < n0;
        }
        break;
    case 1:
        for (j = 0; j < 32; j++) {
            m_pPoolOfficerIcons[j]->m_state = 0;
            m_pPoolOfficerIcons[j]->m_current = 0;
        }
        if (m_nSelPoolOfficer != -1)
            m_pPoolOfficerIcons[m_nSelPoolOfficer]->m_current = 0;
        SetSlider(g_CrewPools[g_CrewPoolSel].nA, 1);
        for (j = 0; j < 12; j++) {
            m_pPoolEntryMarks[j]->m_state = 0;
            m_pPoolCrewIcons[j]->m_current = 0;
        }
        for (i = 0; i < 3; i++) {
            SCrewRec* r = &g_CrewPools[sel].e[32 + m_nPoolScroll[1] + i];
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", r->name, (double)r->m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[1] + i < nA;
            m_pPoolViewItems[i]->SetTextID(g_CrewPools[sel].e[32 + m_nPoolScroll[1] + i].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[1] + i < nA;
        }
        break;
    case 2:
        for (j = 0; j < 32; j++) {
            m_pPoolOfficerIcons[j]->m_state = 0;
            m_pPoolOfficerIcons[j]->m_current = 0;
        }
        if (m_nSelPoolOfficer != -1)
            m_pPoolOfficerIcons[m_nSelPoolOfficer]->m_current = 0;
        SetSlider(g_CrewPools[g_CrewPoolSel].nB, 2);
        for (j = 0; j < 12; j++) {
            m_pPoolEntryMarks[j]->m_state = 0;
            m_pPoolCrewIcons[j]->m_current = 2;
        }
        for (i = 0; i < 3; i++) {
            SCrewRec* r = &g_CrewPools[sel].e[62 + m_nPoolScroll[2] + i];
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", r->name, (double)r->m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[2] + i < nB;
            m_pPoolViewItems[i]->SetTextID(g_CrewPools[sel].e[62 + m_nPoolScroll[2] + i].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[2] + i < nB;
        }
        break;
    }
}

// Scrolls pool list `list` to slider position pos and redraws its 12 entries and the three
// name lines.  (name from the declaration)
// FUNCTION: SH3 0x00417210
void CPageBarracks::UpdateSlider(int n, int list, int pos)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
        return;
    }
    {
        m_pPoolPageUp->m_focusable = 1;
        m_pPoolPageDown->m_focusable = 1;
        m_pPoolSlider->m_focusable = 1;
        if (m_nPoolScrollMax != 0) {
            int i;
            if (list == 0) {
                for (i = 0; i < 32; i++) {
                    m_pPoolOfficerIcons[i]->m_state = 0;
                    m_pPoolOfficerIcons[i]->m_current = 0;
                }
                for (i = 0; i < 12; i++)
                    m_pPoolCrewIcons[i]->m_state = 0;
            } else {
                for (i = 0; i < 12; i++)
                    m_pPoolCrewIcons[i]->m_state = 0;
                for (i = 0; i < 32; i++)
                    m_pPoolOfficerIcons[i]->m_state = 0;
            }
            m_nPoolScroll[list] = m_nPoolScrollMax - pos;
            int k = 0; int base[3];
            base[0] = 0;
            base[1] = 32;
            base[2] = 62;
            int b = base[list];
            for (; k < 12; k++) {
                if (list == 0 && !PB_POOL_ICON_OK(m_nPoolScroll[0] + k)) {
                    // SH3A-47 (B, FixPoolListBounds): no officer icon past m_pPoolOfficerIcons[31] (indices 32.. are m_pPoolEntryMarks[]);
                    // the grade badge of the empty row is hidden as before
                    m_pPoolEntryMarks[k]->m_state = 0;
                    continue;
                }
                if (list == 0) {
                    m_pPoolOfficerIcons[m_nPoolScroll[0] + k]->MoveTo(m_fPoolIconX[k], m_fPoolIconY[k], 32.0f, 40.0f, 0.0f);
                    m_pPoolOfficerIcons[m_nPoolScroll[0] + k]->m_current = 0;
                    MenuStatBmpArray* it = m_pPoolOfficerIcons[m_nPoolScroll[0] + k];
                    it->m_state = m_nPoolScroll[0] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[m_nPoolScroll[0] + i].name, p->e[m_nPoolScroll[0] + i].m_renown);
                        m_pPoolRowNames[i]->m_state = m_nPoolScroll[0] + i < n;
                        m_pPoolViewItems[i]->SetTextID(p->e[m_nPoolScroll[0] + i].m_grade + 0xa0);
                        m_pPoolViewItems[i]->m_state = m_nPoolScroll[0] + i < n;
                    }
                } else {
                    m_pPoolCrewIcons[k]->m_state = m_nPoolScroll[list] + k < n;
                    m_pPoolCrewIcons[k]->m_current = list != 1 ? 2 : 0;
                }
                m_pPoolEntryMarks[k]->m_current = g_CrewPools[g_CrewPoolSel].e[PB_POOL_REC(m_nPoolScroll[list] + b + k)].m_grade - 6;   // SH3A-47 (A)
                m_pPoolEntryMarks[k]->m_state = m_nPoolScroll[list] + k < n;
                if (list == 1) {
                    m_pPoolSpecIcons[k]->m_current = p->e[32 + m_nPoolScroll[1] + k].m_nQual != 0 ? p->e[32 + m_nPoolScroll[1] + k].m_qual[0] : -1;
                    m_pPoolSpecIcons[k]->m_state = m_nPoolScroll[1] + k < n ? p->e[32 + m_nPoolScroll[1] + k].m_grade >= 3 : 0;
                    if (m_pPoolSpecIcons[k]->m_current == -1)
                        m_pPoolSpecIcons[k]->m_state = 0;
                    m_pPoolGradeBadges[k]->m_current = p->e[32 + m_nPoolScroll[1] + k].m_grade - 3;
                    m_pPoolGradeBadges[k]->m_state = m_nPoolScroll[1] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[32 + m_nPoolScroll[1] + i].name, p->e[32 + m_nPoolScroll[1] + i].m_renown);
                        m_pPoolRowNames[i]->m_state = m_nPoolScroll[1] + i < n;
                        m_pPoolViewItems[i]->SetTextID(p->e[32 + m_nPoolScroll[1] + i].m_grade + 0xa0);
                        m_pPoolViewItems[i]->m_state = m_nPoolScroll[1] + i < n;
                    }
                } else if (list == 2) {
                    // SH3A-47 (A): the hidden rows past list B read past e[120] (into the next pool or past g_CrewPools)
                    m_pPoolSpecIcons[k]->m_current = p->e[PB_POOL_REC(62 + m_nPoolScroll[2] + k)].m_nQual != 0 ? p->e[PB_POOL_REC(62 + m_nPoolScroll[2] + k)].m_qual[0] : -1;
                    m_pPoolSpecIcons[k]->m_state = m_nPoolScroll[2] + k < n ? p->e[62 + m_nPoolScroll[2] + k].m_grade >= 3 : 0;
                    if (m_pPoolSpecIcons[k]->m_current == -1)
                        m_pPoolSpecIcons[k]->m_state = 0;
                    m_pPoolGradeBadges[k]->m_current = p->e[PB_POOL_REC(62 + m_nPoolScroll[2] + k)].m_grade + 3;
                    m_pPoolGradeBadges[k]->m_state = m_nPoolScroll[2] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[62 + m_nPoolScroll[2] + i].name, p->e[62 + m_nPoolScroll[2] + i].m_renown);
                        m_pPoolRowNames[i]->m_state = m_nPoolScroll[2] + i < n;
                        m_pPoolViewItems[i]->SetTextID(p->e[62 + m_nPoolScroll[2] + i].m_grade + 0xa0);
                        m_pPoolViewItems[i]->m_state = m_nPoolScroll[2] + i < n;
                    }
                }
            }
        }
    }
}

// Redraws the 12 visible entries of pool list `page` (records base.. of the pool, n entries):
// uniform frame `mode`, specialisation icon (petty officers and up) and grade badge.
// FUNCTION: SH3 0x004178e0
void CPageBarracks::ShowPoolList(int n, int page, int base, int mode)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    for (int i = 0; i < 12; i++) {
        m_pPoolCrewIcons[i]->m_state = m_nPoolScroll[page] + i < n;
        m_pPoolCrewIcons[i]->m_current = mode;
        m_pPoolSpecIcons[i]->m_current = p->e[PB_POOL_REC(m_nPoolScroll[page] + i + base)].m_nQual != 0   // SH3A-47 (A): hidden rows past e[120]
            ? p->e[PB_POOL_REC(m_nPoolScroll[page] + i + base)].m_qual[0] : -1;
        if (STAB_SEL(m_pPoolSpecIcons[i]->m_current, m_pPoolCrewIcons[i]->m_current) == -1)   // A3-G1-19 (A): the specialisation icon's own frame, as the siblings test
            m_pPoolSpecIcons[i]->m_state = 0;
        else
            m_pPoolSpecIcons[i]->m_state = m_nPoolScroll[page] + i < n ? p->e[m_nPoolScroll[page] + i + base].m_grade >= 3 : 0;
        m_pPoolGradeBadges[i]->m_current = p->e[PB_POOL_REC(m_nPoolScroll[page] + i + base)].m_grade + (mode == 2 ? 3 : -3);
        m_pPoolGradeBadges[i]->m_state = m_nPoolScroll[page] + i < n;
    }
}

// Scrolls a pool list down by one entry (the counterpart of PoolPageUp 0x426e20).  (name invented)
// FUNCTION: SH3 0x00417a30
void CPageBarracks::PoolPageDown(int n, int list, int base)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
        return;
    }
    m_pPoolPageUp->m_focusable = 1;
    m_pPoolPageDown->m_focusable = 1;
    m_pPoolSlider->m_focusable = 1;
    if (m_pPoolSlider->m_value > 0) {
        m_pPoolSlider->m_value--;
        m_nPoolScroll[list]++;
        int i;
        if (list == 0) {
            for (i = 0; i < 32; i++) {
                m_pPoolOfficerIcons[i]->m_state = 0;
                m_pPoolOfficerIcons[i]->m_current = 0;
            }
            for (i = 0; i < 12; i++)
                m_pPoolCrewIcons[i]->m_state = 0;
        } else {
            for (i = 0; i < 12; i++)
                m_pPoolCrewIcons[i]->m_state = 0;
            for (i = 0; i < 32; i++)
                m_pPoolOfficerIcons[i]->m_state = 0;
        }
        switch (list) {
        case 0:
            for (i = 0; i < 12; i++) {
                if (!PB_POOL_ICON_OK(m_nPoolScroll[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_pPoolOfficerIcons[32..] is m_pPoolEntryMarks[]
                    m_pPoolEntryMarks[i]->m_state = 0;
                    continue;
                }
                m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->m_state = m_nPoolScroll[0] + i < n;
                m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->MoveTo(m_fPoolIconX[i], m_fPoolIconY[i], 32.0f, 40.0f, 0.0f);
                m_pPoolEntryMarks[i]->m_state = m_nPoolScroll[0] + i < n;
                m_pPoolEntryMarks[i]->m_current = p->e[m_nPoolScroll[0] + i].m_grade - 6;
            }
            for (i = 0; i < 3; i++) {
                sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[m_nPoolScroll[0] + i].name, p->e[m_nPoolScroll[0] + i].m_renown);
                m_pPoolRowNames[i]->m_state = m_nPoolScroll[0] + i < n;
                m_pPoolViewItems[i]->SetTextID(p->e[m_nPoolScroll[0] + i].m_grade + 0xa0);
                m_pPoolViewItems[i]->m_state = m_nPoolScroll[0] + i < n;
            }
            break;
        case 1:
            ShowPoolList(n, 1, base, 0);
            for (i = 0; i < 3; i++) {
                sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[32 + m_nPoolScroll[1] + i].name, p->e[32 + m_nPoolScroll[1] + i].m_renown);
                m_pPoolRowNames[i]->m_state = m_nPoolScroll[1] + i < n;
                m_pPoolViewItems[i]->SetTextID(p->e[32 + m_nPoolScroll[1] + i].m_grade + 0xa0);
                m_pPoolViewItems[i]->m_state = m_nPoolScroll[1] + i < n;
            }
            break;
        case 2:
            ShowPoolList(n, 2, base, 2);
            for (i = 0; i < 3; i++) {
                sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[62 + m_nPoolScroll[2] + i].name, p->e[62 + m_nPoolScroll[2] + i].m_renown);
                m_pPoolRowNames[i]->m_state = m_nPoolScroll[2] + i < n;
                m_pPoolViewItems[i]->SetTextID(p->e[62 + m_nPoolScroll[2] + i].m_grade + 0xa0);
                m_pPoolViewItems[i]->m_state = m_nPoolScroll[2] + i < n;
            }
        }
    }
}

// Uniform random number in [lo, hi) (hi when the range is empty); Random32() * 2^-32 is a
// [0, 1) draw.  Global: used by other TUs too.
// FUNCTION: SH3 0x00417ee0
float RandomFloat(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((hi - lo) * (Random32() * 2.3283064365386963e-10) + lo);
}

// Uniform random integer in [0, n).
// FUNCTION: SH3 0x00417f30
int RandomInt(int n)
{
    return (int)(n * (Random32() * 2.3283064365386963e-10));
}

// Maps crew slot idx (record idx + 13) to its category through the fixed slot layout of the
// screen (officer posts first, then the crew categories with crew[] slots each); *count gets the
// used slots from idx to the category's end.  Returns the category's last record, -1 if none.
// FUNCTION: SH3 0x00417f60
int CPageBarracks::GetCategoryUsed(int idx, int* count, int* cat)
{
    int crew[10] = { 15, 2, 3, 10, 10, 14, 16, 16, 8, 12 };
    int officers[3] = { 4, 3, 8 };
    int end = 16;
    int i;

    for (i = 0; i < 3; i++) {
        if (idx + 13 <= end) {
            *count = 0;
            *cat = i == 0 ? 0 : i + 8;
            for (int j = idx + 13; j < g_CrewRanges[*cat].last; j++)
                if (g_crew[j].id != -1)
                    (*count)++;
            return g_CrewRanges[*cat].last - 1;
        }
        end += officers[i + 1];
    }
    end = 27;
    for (i = 0; i < 10; i++) {
        if (idx + 13 <= end) {
            *count = 0;
            if (i == 9)
                i = 11;
            *cat = i;
            for (int j = idx + 13; j < g_CrewRanges[*cat].last; j++)
                if (g_crew[j].id != -1)
                    (*count)++;
            return g_CrewRanges[*cat].last - 1;
        }
        end += crew[i + 1];
    }
    return -1;
}

// Moves the officer candidate icon idx into its place in the visible pool list and refreshes
// the three name / renown lines.
// FUNCTION: SH3 0x004180c0
void CPageBarracks::ShowPoolPage(int idx)
{
    m_pPoolOfficerIcons[idx]->MoveTo(m_fPoolIconX[idx - m_nPoolScroll[0]], m_fPoolIconY[idx - m_nPoolScroll[0]], 32.0f, 40.0f, 0.0f);
    m_pPoolEntryMarks[idx - m_nPoolScroll[0]]->m_state = 1;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    for (int i = 0; i < 3; i++) {
        sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[m_nPoolScroll[0] + i].name, p->e[m_nPoolScroll[0] + i].m_renown);
        m_pPoolViewItems[i]->SetTextID(p->e[m_nPoolScroll[0] + i].m_grade + 0xa0);
    }
}

// The inverse of the screen slot layout: slot idx -> (*cat, *pos within the category).
// FUNCTION: SH3 0x004181d0
void CPageBarracks::GetSelection(int idx, int* cat, int* pos)
{
    int crew[10] = { 15, 2, 3, 10, 10, 14, 16, 16, 8, 12 };
    int officers[3] = { 4, 3, 8 };
    int v = idx;
    int i;
    for (i = 0; i < 3; i++) {
        if (idx - officers[i] < 0) {
            *cat = 0;
            *pos = v;
            return;
        }
        idx -= officers[i];
    }
    for (i = 1; i < 10; i++) {
        if (idx - crew[i] < 0) {
            if (i == 9)
                i = 11;
            *cat = i;
            *pos = idx;
            return;
        }
        idx -= crew[i];
    }
}

// Puts pool entry i of the petty officer list (a) or the seaman list (!a) back into place.
// FUNCTION: SH3 0x004182a0
void CPageBarracks::ShowPoolEntry(int i, bool a)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int base = 32;
    if (!a)
        base = 62;
    m_pPoolCrewIcons[i]->MoveTo(m_fPoolIconX[i] + 10.0f, m_fPoolIconY[i], 16.0f, 40.0f, 0.0f);
    m_pPoolSpecIcons[i]->m_state = p->e[m_nPoolScroll[m_nPoolTab] + base + i].m_grade >= 3
        && p->e[m_nPoolScroll[m_nPoolTab] + base + i].m_nQual != 0 ? 1 : 0;
    m_pPoolGradeBadges[i]->m_state = 1;
    ShowPoolPos((a == 0) + 1);
}

// Number of occupied records of category cat (CountUsed's body as an inline for the callers
// that have it expanded in sh3.exe).
inline int CountUsedInl(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id != -1)
            n++;
    return n;
}

// Number of occupied records of category cat.
// FUNCTION: SH3 0x00418370
int CPageBarracks::CountUsed(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id != -1)
            n++;
    return n;
}

// Number of occupied records of category cat whose crew is not kind 2 (not seriously hurt).
// FUNCTION: SH3 0x004183c0
int CPageBarracks::CountCategory(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2)
            n++;
    return n;
}

// First empty record of category cat (-1 when it is full); *first / *last get the range.
// FindEmpty2 is an identical second copy in sh3.exe.
// FUNCTION: SH3 0x00418410
int CPageBarracks::FindEmpty(int cat, int* first, int* last, int, bool)
{
    *first = g_CrewRanges[cat].first;

    *last = g_CrewRanges[cat].last - 1;
    int i;
    for (i = *first; i <= *last; i++)
        if (g_crew[i].id == -1)
            break;
    if (i == *last + 1)
        i = -1;
    return i;
}

// FUNCTION: SH3 0x00418470
int CPageBarracks::FindEmpty2(int cat, int* first, int* last, int)
{
    *first = g_CrewRanges[cat].first;

    *last = g_CrewRanges[cat].last - 1;
    int i;
    for (i = *first; i <= *last; i++)
        if (g_crew[i].id == -1)
            break;
    if (i == *last + 1)
        i = -1;
    return i;
}

// Moves officer icon i to its post on the boat class's layout (m_fPostBoxX / m_fPostBoxY per campaign
// mode) and shows its "needs rest" mark.
// FUNCTION: SH3 0x004184d0
void CPageBarracks::ShowOfficerIcon(int i)
{
    int k = g_CampaignMode * 13 + i;
    m_pOfficerIcons[i]->MoveTo(m_fPostBoxX[k], m_fPostBoxY[k], 32.0f, 40.0f, 0.0f);
    m_pOfficerRestMarks[i]->m_state = g_crew[i].m_needsRest != 0;
    m_pOfficerPostFrames[i]->m_state = 0;
}

// Takes (clears the m_bReassigned mark of) the first marked, fit crew member of category cat; returns its
// record or -1.  TakeAnyMarked tries the categories 6, 7, 5, 3, 4 in that order.
// FUNCTION: SH3 0x00418550
int CPageBarracks::TakeMarked(int cat)
{
    CCrewRange* r = &g_CrewRanges[cat];
    for (int i = r->first; i < r->last; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_bReassigned && g_crew[i].m_healthStatus == 0) {
            g_crew[i].m_bReassigned = false;
            return i;
        }
    }
    return -1;
}

// FUNCTION: SH3 0x004185b0
int CPageBarracks::TakeAnyMarked()
{
    int cats[5] = { 6, 7, 5, 3, 4 };
    for (int i = 0; i < 5; i++) {
        int r = TakeMarked(cats[i]);
        if (r != -1)
            return r;
    }
    return -1;
}

// FUNCTION: SH3 0x00418600
int CPageBarracks::GetOfficerSlot(int cat)
{
    return OfficerSlot(cat);
}

// Clamps the fatigue of a crew record to its grade's maximum (g_crewFatigueMax[grade], lowered by the
// career bonus m_1d9910 for list[12] == 8; 0 for the list[6] == 2 / list[7] == 3 cases).
// list[4..12] hold the awarded medals (list[4 + k] == k for medals 0..3, list[6 + k] == k + 2
// for medals 4..6; see the medal drop in Message): medals 2 and 3 cancel fatigue and keep
// morale at 1, medal 5 raises the morale floor, medal 6 lowers the fatigue maximum.
inline void ClampFatigue(SCrewRec* r)
{
    float hi = g_crewFatigueMax[r->m_grade];
    if (r->m_medalIdx[8] == 8)
        hi = (1.0f - CareerB()->m_decreaseFatigueMax) * hi;
    if (r->m_medalIdx[2] == 2 || r->m_medalIdx[3] == 3) {
        r->m_fatigue = 0;
        hi = 0.0f;
    }
    if (r->m_fatigue > hi)
        r->m_fatigue = hi;
}

// Morale update of one fit crew member: each of four counters that grew since the last update
// (m_nWounded against m_nLastWounded, m_nLost against m_nLastLost, a against m_nLastSunk, c against m_nLastTorpHits; m_nWounded / m_nLost are the
// wounded / lost crew counters of TickRecovery and RefreshCrew; a and c are the ships sunk and
// torpedo hits passed by Action, by the basic.cfg [CREW_%d] key names of the factor tables)
// adds its growth times the grade's factor ("Wounded" g_crewWounded, "Dead" g_crewDead, "SunkShips"
// g_crewSunkShips, "TorpedoImpact" g_crewTorpedoImpact), then morale is clamped to the grade's range
// [g_crewMoraleMin, g_crewMoraleMax] (the floor raised by [MEDALS_CREW] IncreaseMoraleMin, career m_1d9914,
// for list[11] == 7).
inline void CPageBarracks::Train(SCrewRec* r, int a, int c)
{
    if (r->m_healthStatus == 0) {
        CREWMOD_MORALE_START()
        if (m_nWounded > m_nLastWounded)
            r->m_morale += (m_nWounded - m_nLastWounded) * g_crewWounded[r->m_grade];
        if (m_nLost > m_nLastLost)
            r->m_morale += (m_nLost - m_nLastLost) * g_crewDead[r->m_grade];
        if (a > m_nLastSunk)
            r->m_morale += (a - m_nLastSunk) * g_crewSunkShips[r->m_grade];
        if (c > m_nLastTorpHits)
            r->m_morale += (c - m_nLastTorpHits) * g_crewTorpedoImpact[r->m_grade];
        CREWMOD_MORALE(a, c)
        float lo = g_crewMoraleMin[r->m_grade];
        if (r->m_medalIdx[7] == 7)
            lo = (CareerB()->m_increaseMoraleMin + 1.0f) * lo;
        if (r->m_morale < lo)
            r->m_morale = lo;
        float hi = g_crewMoraleMax[r->m_grade];
        if (r->m_medalIdx[2] == 2 || r->m_medalIdx[3] == 3) {
            r->m_morale = 1.0f;
            hi = 1.0f;
        }
        if (r->m_morale > hi)
            r->m_morale = hi;
    }
}

// Train() for record i if it is occupied; TrainAll runs it over every crew category and the 13
// officers.
// FUNCTION: SH3 0x00418640
void CPageBarracks::TrainCrew(int i, bool b, int a, int c)
{
    SCrewRec* crew = g_crew;
    if (crew[i].id != -1)
        Train(&crew[i], a, c);
}

// FUNCTION: SH3 0x004187a0
void CPageBarracks::TrainAll(int a, int b)
{
    int i;
    for (int c = 0; c < 12; c++)
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++)
            TrainCrew(i, true, a, b);
    for (i = 0; i < 13; i++)
        TrainCrew(i, false, a, b);
}

// One fatigue step for fit crew member i in category j (g_fatigueCoef[j].m_regular[0], the category's base
// rate), clamped to the grade maximum.  Used when crew is moved into a working station.
// FUNCTION: SH3 0x00418800
void CPageBarracks::AddFatigue(int i, int j)
{
    SCrewRec* crew = g_crew; if (crew[i].m_healthStatus == 0) {
        SCrewRec* r = &crew[i];
        r->m_fatigue += g_fatigueCoef[j].m_regular[0];
        ClampFatigue(r);
    }
}

// The periodic fatigue step of crew member i working in category j: g_fatigueCoef[j].m_badWeather[a] +
// m_specific[b] (the [FATIGUE_COEF] BadWeather and Specific factors chosen by the two flags a / b
// passed by ShowWatchCrew), nothing while the compartment damage m_fCompDamage[j] plus the Regular
// factor m_regular[b] is above 0.5; clamped as above.
// FUNCTION: SH3 0x004188a0
void CPageBarracks::AddFatigue2(int i, int j, bool a, bool b)
{
    float add;
    if (m_fCompDamage[j] + g_fatigueCoef[j].m_regular[b] > 0.5f)
        add = 0.0f;
    else
        add = g_fatigueCoef[j].m_badWeather[a] + g_fatigueCoef[j].m_specific[b];
    SCrewRec* crew = g_crew; crew[i].m_fatigue += CREWMOD_FATIGUE(i, j, add);
    ClampFatigue(&crew[i]);
}

// Whether crew slot i is highlighted on the qualification view (career m_bQualView set): view tab
// m_nQualTab 0 = promotion candidates (m_prom), 1 = the medal / award chosen in m_nSelMedal (quals[]),
// 2 = the course chosen in m_nSelCourse (m_qualFlag[]).  HasQualAt is the same test for a record index.
inline bool CPageBarracks::HasQual(int i)
{
    if (!CareerB()->m_bQualView)
        return false;
    if (g_crew[i + 13].m_prom && m_nQualTab == 0)
        return true;
    if (m_nSelMedal != -1 && m_nQualTab == 1) {
        int k = m_nSelMedal >= 4 ? m_nSelMedal + 2 : m_nSelMedal;
        // m_nSelMedal is re-read at each use, no copy

        if (g_crew[i + 13].m_medal[k])
            return true;
    }
    if (m_nSelCourse != -1 && m_nQualTab == 2 && g_crew[i + 13].m_qualFlag[m_nSelCourse])
        return true;
    return false;
}

// Fatigue recovery per grade while off watch: g_crewFatigueStep (game/gameinfo.cpp).

// FUNCTION: SH3 0x00418980
// Per-tick crew fatigue update, skipped above the watch time compression: crew of categories 6
// and 7 (and officers mapped to them) rest (fatigue falls by g_crewFatigueStep[grade] down to the grade
// minimum, 0 when wounded/ill); everybody else accumulates fatigue through AddFatigue2.
void CPageBarracks::ShowWatchCrew(bool night, bool second)
{
    night = !second && !night;
    if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)4))
        return;
    int i;
    for (int c = 0; c < 12; c++) {
        if (c == 6 || c == 7) {
            for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
                if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 0) {
                    g_crew[i].m_fatigue -= CREWMOD_REST(i, c, g_crewFatigueStep[g_crew[i].m_grade]);
                    if (g_crew[i].m_medalIdx[2] == 2 || g_crew[i].m_medalIdx[3] == 3)
                        g_crew[i].m_fatigue = 0;
                    if (g_crew[i].m_fatigue < g_crewFatigueMin[g_crew[i].m_grade])
                        g_crew[i].m_fatigue = g_crewFatigueMin[g_crew[i].m_grade];
                }
            }
        } else {
            for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++)
                if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 0)
                    AddFatigue2(i, c, night, second);
        }
    }
    for (i = 0; i < 13; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 0) {
            int cat = MapRankIndex(i);
            if (cat == 6 || cat == 7) {
                g_crew[i].m_fatigue -= CREWMOD_REST(i, cat, g_crewFatigueStep[g_crew[i].m_grade]);
                if (g_crew[i].m_medalIdx[2] == 2 || g_crew[i].m_medalIdx[3] == 3)
                    g_crew[i].m_fatigue = 0;
                if (g_crew[i].m_fatigue < g_crewFatigueMin[g_crew[i].m_grade])
                    g_crew[i].m_fatigue = g_crewFatigueMin[g_crew[i].m_grade];
            } else
                AddFatigue2(i, cat, night, second);
        }
    }
}

// Picks the frame of crew slot icon i: base frame by grade (seaman / petty officer) and health
// (kind 0, 1, 2 -> frames 0/2, 4/6, 8/10), +1 while selected or dragged (m_nSelPetty / m_nSelSeaman),
// 13 / 14 when highlighted on the qualification view.
// FUNCTION: SH3 0x00418b50
void CPageBarracks::ShowCrew(int i)
{ SCrewRec* crew = g_crew;

    int st = m_pSlotFigures[i]->m_current;
    if (st != 1 && st != 3 && g_crew[i + 13].m_healthStatus == 0) {
        int v;
        if (g_crew[i + 13].m_grade >= 3) {
            if (HasQual(i))
                v = 13;
            else
                v = 0;
        } else {
            if (HasQual(i))
                v = 14;
            else
                v = 2;
        }
        m_pSlotFigures[i]->m_current = v;
    }
    if (m_pSlotFigures[i]->m_current == 1 && m_nSelPetty == -1)
        m_pSlotFigures[i]->m_current = CareerB()->m_bQualView ? 13 : 0;
    if (m_pSlotFigures[i]->m_current == 3 && m_nSelSeaman == -1)
        m_pSlotFigures[i]->m_current = CareerB()->m_bQualView ? 14 : 2;
    st = m_pSlotFigures[i]->m_current;
    if (st != 5 && st != 7 && crew[i + 13].m_healthStatus == 1)
        m_pSlotFigures[i]->m_current = (crew[i + 13].m_grade < 3) * 2 + 4;
    if (m_pSlotFigures[i]->m_current == 5 && m_nSelPetty == -1)
        m_pSlotFigures[i]->m_current = 4;
    if (m_pSlotFigures[i]->m_current == 7 && m_nSelSeaman == -1)
        m_pSlotFigures[i]->m_current = 6;
    st = m_pSlotFigures[i]->m_current;
    if (st != 9 && st != 11 && crew[i + 13].m_healthStatus == 2)
        m_pSlotFigures[i]->m_current = (crew[i + 13].m_grade < 3) * 2 + 8;
    if (m_pSlotFigures[i]->m_current == 9 && m_nSelPetty == -1)
        m_pSlotFigures[i]->m_current = 8;
    if (m_pSlotFigures[i]->m_current == 11 && m_nSelSeaman == -1)
        m_pSlotFigures[i]->m_current = 10;
}

// The mount type (0, 1, 2) of flak slot i (0..5 within category 10), derived from which of the
// five career counters m_1d9e70..m_1d9e80 are positive (installed AA guns, by the look of the
// callers: CanUseSlot / FindFreeSlot accept a slot only if m_reported[3 + type] is clear).
// FUNCTION: SH3 0x00418e30
int CPageBarracks::GetSpecialType(int i)
{
    int a = 0, b = 0, d = 0, e = 0;
    int t[6] = { 0, 0, 0, 0, 0, 0 };
    CCareer* c = CareerB();
    if (c->m_guns[2] > 0)
        a = 1;
    if (c->m_guns[3] > 0) {
        b = 1;
        if (a)
            t[1] = 1;
    }
    if (c->m_guns[4] > 0) {
        d = 2;
        if (a) {
            if (b)
                t[3] = 2;
            else
                t[1] = 2;
            t[2] = 2;
        } else if (b) {
            t[1] = 2;
            t[2] = 2;
        }
    }
    if (c->m_guns[5] > 0) {
        e = 2;
        if (d) {
            t[2] = 1;
            t[3] = 1;
        }
    }
    if (c->m_guns[6] > 0) {
        if (d && e) {
            t[4] = 2;
            t[5] = 2;
        }
    }
    return t[i];
}

// Whether a crew member may be put into category cat: the deck gun (9) only when career flag
// m_reported[0] is clear; flak (10) only into an empty slot from *slot on whose mount is usable
// (the slot found is returned in *slot); every other category always.
// FUNCTION: SH3 0x00418f30
bool CPageBarracks::CanUseSlot(int cat, int* slot)
{
    if (cat == 9)
        return CareerB()->m_reported[0] ? false : true;
    if (cat == 10) {
        int last = g_CrewRanges[10].last;
        int i;
        for (i = *slot; i < last; i++) {
            CCareer* c = CareerB();
            int first = g_CrewRanges[10].first;
            if (!c->m_reported[GetSpecialType(i - first) + 3] && g_crew[i].id == -1)
                break;
        }
        if (i != last) {
            *slot = i;
            return true;
        }
        return false;
    }
    return true;
}

// Moves record idx into the first free slot of category cat if the category is below its limit
// for the boat class (g_crewSlotPos[mode][cat].y) and accepts the member (damage control 11 takes only fit
// crew); counts[] is the caller's running occupancy.  Leaving the quarters (6, 7) costs one
// fatigue step.  Returns false when nothing moved.
// FUNCTION: SH3 0x00419000
bool CPageBarracks::MoveCrew(int cat, int idx, int* counts)
{
    int first, slot;
    if (counts[cat] < g_crewSlotPos[g_CampaignMode][cat].y)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1)
        return false;
    if (CanUseSlot(cat, &slot) && (cat != 11 || g_crew[idx].m_healthStatus == 0)) {
        SCrewRec* crew = g_crew;
        crew[idx].id = -1;
        crew[slot] = crew[idx];
        crew[slot].id = cat;

        if (cat != 6 && cat != 7)
            AddFatigue(slot, cat);
        return true;
    }
    return false;
}

// Swaps the seven picture materials of two officer icons (officers exchanging posts).
// FUNCTION: SH3 0x004190d0
void CPageBarracks::SwapOfficerIcons(int a, int b)
{
    MenuMaterial* tmp[7];
    for (int k = 0; k < 7; k++) {
        tmp[k] = m_pOfficerIcons[a]->m_mats[k];
        m_pOfficerIcons[a]->m_mats[k] = m_pOfficerIcons[b]->m_mats[k];
        m_pOfficerIcons[b]->m_mats[k] = tmp[k];
    }
}

// Unselects every crew slot icon (back to its base or highlight frame) and gives slot sel the
// frame `value` (or its selected highlight frame).
// FUNCTION: SH3 0x00419130
void CPageBarracks::ClearSelection(int sel, int value)
{
    for (int c = 0; c < 12; c++) {
        for (int i = g_CrewRanges[c].first - 13; i < g_CrewRanges[c].last - 13; i++) {
            int st;
            if ((g_crew[i + 13].id != -1 && m_pSlotFigures[i]->m_current == 1)
                || (st = m_pSlotFigures[i]->m_current) == 3 || st == 5 || st == 7 || st == 9 || st == 11) {
                if (HasQual(i))
                    m_pSlotFigures[i]->m_current = (g_crew[i + 13].m_grade < 3) + 13;
                else
                    m_pSlotFigures[i]->m_current--;
            }
        }
    }
    m_pSlotFigures[sel]->m_current = HasQual(sel)
        ? (g_crew[sel + 13].m_grade < 3 ? 3 : 1)
        : value;

}

// First empty and usable record of category cat (deck gun / flak rules as in CanUseSlot), -1.
// FUNCTION: SH3 0x00419320
int CPageBarracks::FindFreeSlot(int cat)
{
    int last = g_CrewRanges[cat].last;
    for (int i = g_CrewRanges[cat].first; i < last; i++) {
        if (g_crew[i].id == -1) {
            if (cat != 9 && cat != 10)
                return i;
            if (cat == 9 && !CareerB()->m_reported[0])
                return i;
            if (cat == 10
                && !CareerB()->m_reported[GetSpecialType(i - g_CrewRanges[10].first) + 3])
                return i;
        }
    }
    return -1;
}

// First record of category cat that is wounded (kind != 0) or marked as needing rest (m_needsRest),
// -1 if none: the crew a rotation should replace first.
// FUNCTION: SH3 0x004193d0
int CPageBarracks::FindBusy(int cat)
{
    int i = g_CrewRanges[cat].first;
    int last = g_CrewRanges[cat].last;
    for (; i < last; i++)
        if (g_crew[i].id != -1 && (g_crew[i].m_healthStatus != 0 || g_crew[i].m_needsRest))
            break;
    if (i == last)
        i = -1;
    return i;
}

// Swaps crew records a and b (drag and drop between two slots); b's category gets a's member
// and vice versa, an empty b takes category `id`.  Damage control (11) refuses wounded crew.
// FUNCTION: SH3 0x00419420
bool CPageBarracks::SwapCrew(int a, int b, int id)
{
    int cnt, cat;
    // SH3A-42 (B, FixSwapCrewCategory): GetCategoryUsed takes a slot (record - 13); the record index gave
    // category 11 for records 94..105 and left cat unset for 106 and up (the real damage control slots)
    if (STAB_FIX(FixSwapCrewCategory)) {
        cat = -1;
        GetCategoryUsed(b - 13, &cnt, &cat);
    } else
    GetCategoryUsed(b, &cnt, &cat);
    if (cat != 11 || g_crew[a].m_healthStatus == 0) {
        SCrewRec* crew = g_crew; cat = crew[a].id;
        SCrewRec tmp = crew[a];
        int idb = crew[b].id;
        if (idb == -1) {
            idb = id;
            cat = -1;
        }
        crew[a] = crew[b];
        crew[b] = tmp;
        crew[a].id = cat;
        crew[b].id = idb;
        return true;   // (SH3A-42: the result; the original returned nothing)
    }
    return false;
}

// The automatic crew transfer: moves every member of the source categories cats[] (until
// counts[] of the source is 0) into the first target category of targets[] (in that priority
// order) that still has room and whose levels m_fCompDamage / m_fCompFlooding are below 0.99 (compartment
// unusable at 0.99, see GetSkill).  -1 entries are skipped.
// m_fCompDamage[cat] / m_fCompFlooding[cat] (CPageNetObject members) are the two per-compartment gauge values of
// the damage view, set by SetGauge2 and ShowItemGauge: by their use, the compartment's damage
// and its flooding (0..1; the exact split between the two is an inference).
// FUNCTION: SH3 0x004194d0
void CPageBarracks::Rebalance(int* cats, int* counts, int* targets)
{
    int j = 0;
    int saved = 0;
    for (int n = 0; n < 12; n++) {
        // (same behaviour as the former cats++ walk; j equals saved whenever the target loop starts)
        if (cats[n] != -1 && counts[cats[n]] != 0) {
            for (int i = g_CrewRanges[cats[n]].first; i < g_CrewRanges[cats[n]].last; i++) {
                if (counts[cats[n]] == 0)
                    break;
                if (g_crew[i].id != -1) {
                    for (j = saved; j < 12; j++) {
                        int t = targets[j];
                        if (t != -1 && m_fCompDamage[t] < 0.99f && m_fCompFlooding[t] < 0.99f && MoveCrew(t, i, counts)) {
                            counts[cats[n]]--;
                            saved = j;
                            counts[targets[j]]++;
                            break;
                        }
                    }
                }

            }
        }
    }
}

// Empties officer post i (hides its icon, shows the empty-post frame).  DismissOfficer also
// lowers the officer count g_nOfficers.
// FUNCTION: SH3 0x00419610
void CPageBarracks::RemoveOfficer(int i)
{
    m_pOfficerIcons[i]->m_state = 0;
    g_crew[i].id = -1;
    m_pOfficerPostFrames[i]->m_state = 1;
}

// FUNCTION: SH3 0x00419650
void CPageBarracks::DismissOfficer(int i)
{
    m_pOfficerIcons[i]->m_state = 0;
    g_crew[i].id = -1;
    m_pOfficerPostFrames[i]->m_state = 1;
    g_nOfficers--;
    g_crewLostCount = m_nLost;
}

// Clears the gun stations: the deck gun crew (9, boats with a deck gun) and the flak crew (10)
// are sent below, preferably to the quarters 6 / 7, then 1, 2, 5, 11, 8, 3, 4, 0.
// RebalanceOfficers does the same for the bridge (category 0).
// FUNCTION: SH3 0x004196a0
void CPageBarracks::RebalanceAll()
{
    int mode = g_CampaignMode;
    int a;
    if (mode == 0 || mode == 3)
        a = 0;
    else
        a = CountCategory(9);
    if (CountCategory(10) + a != 0) {
        int targets[12] = { 6, 7, 1, 2, 5, 11, mode == 0 || mode == 3 ? -1 : 8, 3, 4, 0, -1, -1 };
        int cats[12] = { mode == 0 || mode == 3 ? -1 : 9, 10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        int counts[12];
        for (int c = 0; c < 12; c++) {
            counts[c] = CountUsedInl(c);
        }
        Rebalance(cats, counts, targets);
    }
}

// FUNCTION: SH3 0x00419800
void CPageBarracks::RebalanceOfficers()
{
    if (CountCategory(0) != 0) {
        int mode = g_CampaignMode;
        int targets[12] = { 6, 7, 1, 2, 5, 11, 3, 4, mode == 0 || mode == 3 ? -1 : 8, 10,
                            mode == 0 || mode == 3 ? -1 : 9, -1 };
        int cats[12] = { 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        int counts[12];
        for (int c = 0; c < 12; c++)
            counts[c] = CountUsedInl(c);
        Rebalance(cats, counts, targets);
    }
}

// Ends a drag or selection: restores the frames of the selected officer (m_nSelOfficer) and crew
// slots (m_nSelPetty / m_nSelSeaman) and resets every selection index (pool m_nSelPoolPetty / m_nSelPoolSeaman too).
// FUNCTION: SH3 0x00419940
void CPageBarracks::CancelDrag()
{
    int i = m_nSelOfficer;
    if (i != -1) {
        m_nSelOfficer = -1;
        if (m_pOfficerIcons[i]->m_current == g_crew[i].m_healthStatus * 2 + 1)
            m_pOfficerIcons[i]->m_current = g_crew[i].m_healthStatus * 2;
    }
    i = m_nSelPetty;
    if (i != -1) {
        m_nSelPetty = -1;
        ShowCrew(i);
    } else {
        i = m_nSelSeaman;
        if (i != -1) {
            m_nSelSeaman = -1;
            ShowCrew(i);
        }
    }
    m_nSelPoolPetty = -1;
    m_nSelPoolSeaman = -1;
    m_nSelPetty = -1;
    m_nSelSeaman = -1;
    m_nSelOfficer = -1;
}

// Reloads the 3D crew model of dummy slot k in the boat (CGame::LoadSlotModel; slot 0 of
// group 1, slots 2..4 of group 0).
// FUNCTION: SH3 0x004199d0
void CPageBarracks::LoadSlot(int k)
{
    if (k == 0) {
        g_pGame->LoadSlotModel(1, k);
        return;
    }
    if (k > 1 && k < 5)
        g_pGame->LoadSlotModel(0, k);
}

// Drop target in category cat at screen point (x, y): the slot icon under the point (19 x 40
// pixel boxes), else the category's first free (usable) slot; -1 when there is none.
// FUNCTION: SH3 0x00419a10 (the second x test is `x > m_fSlotX', fixed)
int CPageBarracks::HitCrew(float x, float y, int cat)
{
    // (the bounds are re-read in both loop tests, as sh3.exe does)

    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        int a, b;
        GetSelection(i - 13, &a, &b);
        if (x < m_fSlotX[a][b] + 19.0f && x > m_fSlotX[a][b] && y < m_fSlotY[a][b] && m_fSlotY[a][b] - 40.0f < y)
            return i;
    }
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (cat == 10) {
            if (g_crew[i].id == -1 && !CareerB()->m_reported[GetSpecialType(i - g_CrewRanges[10].first) + 3])
                return i;
        } else if (g_crew[i].id == -1) {
            return i;
        }
    }
    return -1;
}

// Qualification icons of the 11 officer posts: clears the "course" frames of all but k, then
// sets k's frame (sel: selected, +1 when it is the chosen officer) plus the progress steps
// (+3 from 0.5, +6 from 0.9 of m_fCompDamage[k]).  (name invented)
// FUNCTION: SH3 0x00419b40
void CPageBarracks::ShowQualIcons(int k, MenuStatBmpArray** items, bool sel)
{
    if (k == -1 || k > 11)
        return;
    int i;
    for (i = 0; i < k; i++) {
        int cur = items[i]->m_current;
        if (cur == CareerB()->m_crewFlags[i] * 3 || cur == 6 || cur == 9)
            items[i]->m_current = -1;
    }
    for (i = k + 1; i < 11; i++) {
        int cur = items[i]->m_current;
        if (cur == CareerB()->m_crewFlags[i] * 3 || cur == 6 || cur == 9)
            items[i]->m_current = -1;
    }
    if (k == 11)
        return;
    if (sel) {
        items[k]->m_current = CareerB()->m_crewFlags[k] * 3;
        if (g_dcCategory == k)
            items[k]->m_current++;
    } else if (!CareerB()->m_crewFlags[k + 11])
        items[k]->m_current = CareerB()->m_crewFlags[k] * 3;
    if (CareerB()->m_crewFlags[k]) {
        if (m_fCompDamage[k] >= 0.5f && m_fCompDamage[k] < 0.9f) {
            items[k]->m_current += 3;
            return;
        }
        if (m_fCompDamage[k] >= 0.9f && items[k]->m_current != 10)
            items[k]->m_current += 6;
    }
}

// Toggles the selection of qualification k (career flags 0x1da447) and clears the others'
// selected frames.  (name invented)
// FUNCTION: SH3 0x00419d20
void CPageBarracks::ResetGauges(int k, MenuStatBmpArray** items)
{
    if (k >= 0 && k < 11)
        CareerB()->m_crewFlags[k + 11] = !CareerB()->m_crewFlags[k + 11];
    int i;
    for (i = 0; i < k; i++) {
        CareerB()->m_crewFlags[i + 11] = false;
        int cur = items[i]->m_current;
        if (cur == CareerB()->m_crewFlags[i] * 3 + 1 || cur == 7 || cur == 10)
            items[i]->m_current = -1;
    }
    for (i = k + 1; i < 11; i++) {
        CareerB()->m_crewFlags[i + 11] = false;
        int cur = items[i]->m_current;
        if (cur == CareerB()->m_crewFlags[i] * 3 + 1 || cur == 7 || cur == 10)
            items[i]->m_current = -1;
    }
    if (k != -1) {
        if (CareerB()->m_crewFlags[k + 11])
            items[k]->m_current = CareerB()->m_crewFlags[k] * 3 + 1;
        if (m_fCompDamage[k] >= 0.5f && m_fCompDamage[k] < 0.9f) {
            items[k]->m_current += 3;
            return;
        }
        if (m_fCompDamage[k] >= 0.9f)
            items[k]->m_current += 6;
    }
}

// Gauge frame of a 0..1 value in five steps (0; < 0.25, 0.5, 0.75, 0.9, 0.99; 9 when full).
// FUNCTION: SH3 0x00419ef0
int CPageBarracks::GetLevel5(float x)
{
    if (x == 0.0f)
        return 0;
    if (x < 0.25f)
        return 1;
    if (x < 0.5f)
        return 2;
    if (x < 0.75f)
        return 3;
    if (x < 0.9f)
        return 4;
    if (x < 0.99f)
        return 5;
    return 9;
}

// Gauge frame of a 0..1 value in three steps (0; < 0.6; < 1; 3 when full).
// FUNCTION: SH3 0x00419f90
int CPageBarracks::GetLevel3(float x)
{
    if (x == 0.0f)
        return 0;
    if (x < 0.6f)
        return 1;
    if (x < 1.0f)
        return 2;
    return 3;
}

// Drops the "selected" frame (odd frame numbers) of every crew and officer icon.
// FUNCTION: SH3 0x00419fe0
void CPageBarracks::ClearHighlights()
{
    int i;
    for (i = 0; i < 108; i++)
        if (m_pSlotFigures[i]->m_current != 12 && m_pSlotFigures[i]->m_current % 2 == 1)
            m_pSlotFigures[i]->m_current--;
    for (i = 0; i < 13; i++)
        if (m_pOfficerIcons[i]->m_current % 2 == 1)
            m_pOfficerIcons[i]->m_current--;
    m_nSelPetty = -1;
    m_nSelSeaman = -1;
    m_nSelOfficer = -1;
}

// Clears the qualification selections: unselects every post, hides the icon of posts with no
// progress and no usable item, unchecks the boxes.  (name invented)
// FUNCTION: SH3 0x0041a140
void CPageBarracks::ClearQualSelection()
{
    for (int k = 0; k < 11; k++) {
        CareerB()->m_crewFlags[k + 11] = false;
        int n = 0;
        for (int j = 0; j < m_nCatItems[k][15]; j++)
            if (g_gaugeRecord2[m_nCatItems[k][j]] == 0.0f)
                n++;
        if (m_fCompDamage[k] == 0.0f && n == m_nCatItems[k][15])
            m_pDamageGauges[k]->m_current = -1;
        m_pStationChecks[k]->m_checked = false;
    }
    m_pStationChecks[11]->m_checked = false;
    m_nCheckedCat = -1;
}

// The nine qualification (course) buttons of the qualification view: ResetQualButtons shows
// them disabled (string 0x6f0, not draggable); ShowQualButtons makes them draggable (0x6f6)
// when a patrol is behind the career and a course is available (career m_assignQual).
// FUNCTION: SH3 0x0041a2f0
void CPageBarracks::ResetQualButtons()
{
    for (int i = 0; i < 9; i++) {
        m_pCourseButtons[i]->m_current = 1;
        m_pCourseButtons[i]->m_draggable = false;
        m_pCourseButtons[i]->SetLabelString(0x6f0);
        m_pCourseChecks[i]->m_focusable = 0;
    }
    m_nSelCourse = -1;
}

// FUNCTION: SH3 0x0041a360
void CPageBarracks::ShowQualButtons()
{
    int n = CareerB()->m_curPatrol;
    int i;
    for (i = 0; i < 9; i++) {
        m_pCourseButtons[i]->m_state = 1;
        m_pCourseChecks[i]->m_state = 1;
    }
    if (n > 0 && CareerB()->m_assignQual) {
        for (i = 0; i < 9; i++) {
            m_pCourseButtons[i]->m_current = 0;
            m_pCourseButtons[i]->m_draggable = true;
            m_pCourseButtons[i]->SetLabelString(0x6f6);
        }
        return;
    }
    ResetQualButtons();
}

// The promotion token (m_pPromotionToken, count text m_szPromotions): ResetCourse shows it disabled with count 0;
// ShowCourse makes it draggable with the number of promotions the career has to give
// (m_promotions) after the first patrol.
// FUNCTION: SH3 0x0041a4c0
void CPageBarracks::ResetCourse()
{
    m_pPromotionToken->m_state = 1;
    m_pPromotionCount->m_state = 1;
    m_pPromotionToken->m_current = 1;
    m_pPromotionToken->m_draggable = false;
    sprintf(m_szPromotions, "%d", 0);
    m_pPromotionToken->SetLabelString(0x6f0);
}

// FUNCTION: SH3 0x0041a530
void CPageBarracks::ShowCourse()
{
    CCareer* c = CareerB();
    if (c->m_curPatrol - 1 >= 0 && c->m_promotions != 0) {
        m_pPromotionToken->m_state = 1;
        m_pPromotionCount->m_state = 1;
        m_pPromotionToken->m_current = 0;
        m_pPromotionToken->m_draggable = true;
        m_pPromotionToken->SetLabelString(0x6f6);
        sprintf(m_szPromotions, "%d", CareerB()->m_promotions);
        return;
    }
    ResetCourse();
}

// The seven medal slots of the qualification view (m_pMedalSlots icon, m_szMedalCounts count text, m_pMedalButtons
// button): ResetQualSlot shows slot i disabled with count 0.  PlaceQualSlot / HideQualSlots
// position and hide them; HideCourse / PlaceCourse, HideQualButtons / PlaceQualButton do the
// same for the promotion token and the nine course buttons.
// FUNCTION: SH3 0x0041a5e0
void CPageBarracks::ResetQualSlot(int i)
{
    m_pMedalSlots[i]->m_current = 1;
    m_pMedalSlots[i]->m_draggable = false;
    sprintf(m_szMedalCounts[i], "%d", 0);
    m_pMedalSlots[i]->SetLabelString(0x6f0);
    m_pMedalButtons[i]->m_state = 1;
    m_pMedalButtons[i]->m_focusable = 0;
    m_nSelMedal = -1;
}

// Shows the seven medal slots of the qualification page with the medals of the current
// patrol (slot 6: wounded badge, only when someone was wounded).  (name invented)
// FUNCTION: SH3 0x0041a670
void CPageBarracks::ShowMedalSlots()
{
    int cur = CareerB()->m_curPatrol - 1;
    int i;
    for (i = 0; i < 7; i++) {
        m_pMedalSlots[i]->m_state = 1;
        m_pMedalLabels[i]->m_state = 1;
        m_pMedalButtons[i]->m_state = 1;
        m_pMedalSlots[i]->m_draggable = true;
        m_pMedalButtons[i]->m_focusable = 1;
    }

    if (cur < 0) {
        for (i = 0; i <= 6; i++)
            ResetQualSlot(i);
        return;
    }
    int k = CareerB()->GetCurrentCareer();
    m_pMedalSlots[6]->m_state = 1;
    m_pMedalLabels[6]->m_state = 1;

    if (CareerB()->m_patrols[k][cur].m_planesDownAndCasualties[6] + CareerB()->m_patrols[k][cur].m_planesDownAndCasualties[5] + CareerB()->m_patrols[k][cur].m_planesDownAndCasualties[4] == 0 || CareerB()->m_medalsInPatrol[6] == 0) {
        m_pMedalSlots[6]->m_current = 1;
        m_pMedalSlots[6]->m_draggable = false;
        sprintf(m_szMedalCounts[6], "%d", 0);
        m_pMedalButtons[6]->m_focusable = 0;
    } else {
        m_pMedalSlots[6]->m_current = 0;
        m_pMedalSlots[6]->m_draggable = true;
        m_pMedalSlots[6]->SetLabelString(0x6f6);
        sprintf(m_szMedalCounts[6], "%d", CareerB()->m_medalsInPatrol[6]);
        m_pMedalButtons[6]->m_focusable = 1;
    }
    for (i = 0; i < 6; i++) {
        m_pMedalSlots[i]->m_state = 1;
        m_pMedalLabels[i]->m_state = 1;
        m_pMedalButtons[i]->m_state = 1;
        if (CareerB()->m_medalsInPatrol[i] == 0)
            ResetQualSlot(i);
        else {
            m_pMedalSlots[i]->m_current = 0;
            m_pMedalSlots[i]->m_draggable = true;
            m_pMedalSlots[i]->SetLabelString(0x6f6);
            sprintf(m_szMedalCounts[i], "%d", CareerB()->m_medalsInPatrol[i]);
            m_pMedalButtons[i]->m_focusable = 1;
        }
    }
}

// FUNCTION: SH3 0x0041aa50
void CPageBarracks::PlaceQualSlot(int i)
{
    float y;
    if (i == 4)
        y = m_fMedalY[4] - 8.0f;
    else
        y = m_fMedalY[i];
    m_pMedalSlots[i]->MoveTo(m_fMedalX[i], y, (float)(i == 4 ? 64 : 32), 32.0f, 0.0f);
    m_pMedalLabels[i]->MoveTo((i == 4 ? 71 : 55) + m_fMedalX[i], m_fMedalY[i] - 4.0f, 32.0f, 32.0f, 0.0f);
}

// FUNCTION: SH3 0x0041ab10
void CPageBarracks::HideQualSlots()
{
    for (int i = 0; i < 7; i++) {
        m_pMedalSlots[i]->m_state = 0;
        m_pMedalLabels[i]->m_state = 0;
        m_pMedalButtons[i]->m_state = 0;
    }
    m_nSelMedal = -1;
}

// FUNCTION: SH3 0x0041ac20
void CPageBarracks::HideCourse()
{
    m_pPromotionToken->m_state = 0;
    m_pPromotionCount->m_state = 0;
}

// FUNCTION: SH3 0x0041ac40
void CPageBarracks::PlaceCourse()
{
    m_pPromotionToken->MoveTo(m_fTokenX, m_fTokenY, m_fTokenW, m_fTokenH, 0.0f);
    m_pPromotionCount->MoveTo(m_fTokenX + 135.0f, m_fTokenY, m_fTokenW, m_fTokenH, 0.0f);
}

// FUNCTION: SH3 0x0041aca0
void CPageBarracks::HideQualButtons()
{
    for (int i = 0; i < 9; i++) {
        m_pCourseButtons[i]->m_state = 0;
        m_pCourseChecks[i]->m_state = 0;
    }
    m_nSelCourse = -1;
}

// FUNCTION: SH3 0x0041ad90
void CPageBarracks::PlaceQualButton(int i)
{
    m_pCourseButtons[i]->MoveTo(m_fCourseX[i], m_fCourseY[i], 22.0f, 22.0f, 0.0f);
}

// Gives crew record i the starting values of its grade: fatigue g_crewFatigueMin (the minimum),
// morale g_crewMoraleMax (the maximum) and m_hitPoints from g_crewHp.
// FUNCTION: SH3 0x0041add0
void CPageBarracks::ResetCrewStats(int i)
{
    SCrewRec* crew = g_crew;
    crew[i].m_fatigue = g_crewFatigueMin[crew[i].m_grade];
    crew[i].m_morale = g_crewMoraleMax[crew[i].m_grade];
    crew[i].m_hitPoints = PB_FULL_HP(crew[i]);   // SH3A-54 (B, FixMedalHitPoints): a promoted man keeps his medal bonus
}

// Crew icon states for qualification q: frame 6/0xe/0xd marks the officers/crew that lack
// its prerequisites (earlier qualifications, specialisation list[10..12], wounds).  (name invented)
// FUNCTION: SH3 0x0041ae10
void CPageBarracks::ShowQualIcons2(int q)
{
    int i, j;
    SCrewRec* crew = g_crew;    // local alias of the global
    for (i = 0; i < 13; i++) {
        if (g_crew[i].id != -1) {
            if (g_crew[i].m_patrols != 0) {
                m_pOfficerIcons[i]->m_current = 0;
                for (j = 0; j < 4; j++) {
                    int n = 0;
                    if (j == q && crew[i].m_medalIdx[j] != j) {
                        for (int k = 0; k < j; k++)
                            if (g_crew[i].m_medalIdx[k] == k)
                                n++;
                        if (n == j)
                            m_pOfficerIcons[i]->m_current = 6;
                    }
                }
                for (j = 6; j < 9; j++)
                    if (q + 2 == j && g_crew[i].m_medalIdx[j] != j)
                        m_pOfficerIcons[i]->m_current = 6;


                if (g_crew[i].m_wasWounded) {
                    if (q == 6)
                        m_pOfficerIcons[i]->m_current = 6;
                } else if (q == 6)
                    m_pOfficerIcons[i]->m_current = 0;
            } else
                m_pOfficerIcons[i]->m_current = 0;
        }
    }
    for (int c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            if (g_crew[i].id != -1) {
                if (g_crew[i].m_patrols != 0) {
                    if (g_crew[i].m_grade >= 3) {
                        m_pSlotFigures[i - 13]->m_current = 0;
                        for (j = 0; j < 4; j++) {
                            if (j == q && crew[i].m_medalIdx[j] != j) {
                                int n = 0;
                                for (int k = 0; k < j; k++)
                                    if (g_crew[i].m_medalIdx[k] == k)
                                        n++;
                                if (n == j)
                                    m_pSlotFigures[i - 13]->m_current = 0xd;
                            }
                        }
                        for (j = 6; j < 9; j++)
                            if (q + 2 == j && g_crew[i].m_medalIdx[j] != j)
                                m_pSlotFigures[i - 13]->m_current = 0xd;

                        if (g_crew[i].m_wasWounded) {
                            if (q == 6)
                                m_pSlotFigures[i - 13]->m_current = 0xd;
                        } else if (q == 6)
                            m_pSlotFigures[i - 13]->m_current = 0;
                    } else {
                        m_pSlotFigures[i - 13]->m_current = 2;
                        for (j = 0; j < 4; j++) {
                            if (j == q && crew[i].m_medalIdx[j] != j) {
                                int n = 0;
                                for (int k = 0; k < j; k++)
                                    if (g_crew[i].m_medalIdx[k] == k)
                                        n++;
                                if (n == j)
                                    m_pSlotFigures[i - 13]->m_current = 0xe;
                            }
                        }
                        for (j = 6; j < 9; j++)
                            if (q + 2 == j && g_crew[i].m_medalIdx[j] != j)
                                m_pSlotFigures[i - 13]->m_current = 0xe;

                        if (g_crew[i].m_wasWounded) {
                            if (q == 6)
                                m_pSlotFigures[i - 13]->m_current = 0xe;
                        } else if (q == 6)
                            m_pSlotFigures[i - 13]->m_current = 2;
                    }
                } else
                    m_pSlotFigures[i - 13]->m_current = g_crew[i].m_grade >= 3 ? 0 : 2;
            }
        }
    }
}

// Puts every officer and crew icon back to its base frame (no highlight, no selection).
// FUNCTION: SH3 0x0041b1c0
void CPageBarracks::ResetCrewIcons()
{
    int i; SCrewRec* crew = g_crew;
    for (i = 0; i < 13; i++)
        if (crew[i].id != -1)
            m_pOfficerIcons[i]->m_current = 0;
    for (int c = 0; c < 12; c++)
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++)
            if (crew[i].id != -1)
                m_pSlotFigures[i - 13]->m_current = crew[i].m_grade >= 3 ? 0 : 2;
    m_nSelSeaman = -1;
    m_nSelPetty = -1;
    m_nSelOfficer = -1;
}

// Crew icon states for a qualification course (cat 3: all): the officers (frame 6 when they
// lack the course) and the crew of every category.  (name invented)
// FUNCTION: SH3 0x0041b260
void CPageBarracks::ShowCourseIcons(int course)
{ SCrewRec* crew = g_crew;
    int i;
    for (i = 0; i < 13; i++) {
        if (crew[i].id != -1) {
            if (crew[i].m_patrols != 0) {
                if (crew[i].m_nQual < 3 && STAB_FIX(FixBarracksDisplay)) {
                    // SH3A-48 (B, FixBarracksDisplay): the frame was rewritten per qualification, so only the
                    // last one counted; marked (6) only when none of his courses is this one
                    bool held = false;
                    for (int j = 0; j < crew[i].m_nQual; j++)
                        if (crew[i].m_qual[j] == course)
                            held = true;
                    m_pOfficerIcons[i]->m_current = !held && course != 3 ? 6 : 0;
                } else if (crew[i].m_nQual < 3) {
                    for (int j = 0; j < crew[i].m_nQual; j++)
                        if (crew[i].m_qual[j] != course) {
                            if (course != 3) m_pOfficerIcons[i]->m_current = 6; else m_pOfficerIcons[i]->m_current = 0;
                        } else m_pOfficerIcons[i]->m_current = 0;
                } else
                    m_pOfficerIcons[i]->m_current = 0;
            } else
                m_pOfficerIcons[i]->m_current = 0;
        }
    }
    for (int c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            if (crew[i].id != -1) {
                if (crew[i].m_patrols != 0) {
                    if (crew[i].m_grade >= 3) {
                        if (crew[i].m_nQual < 1)
                            m_pSlotFigures[i - 13]->m_current = 0xd;
                        else
                            m_pSlotFigures[i - 13]->m_current = 0;
                    } else
                        m_pSlotFigures[i - 13]->m_current = 2;
                } else
                    m_pSlotFigures[i - 13]->m_current = crew[i].m_grade >= 3 ? 0 : 2;
            }
        }
    }
}

// Sends the "refresh" message to the page (CGame::ResetObjects).
// Recomputes the crew index range of every category from the page's category starts and the
// campaign mode's crew limits.  (name invented)
// FUNCTION: SH3 0x0041b390
void CPageBarracks::UpdateCrewRanges()
{
    int mode = g_CampaignMode;
    g_CrewRanges[0].first = m_nCatFirst0 + 13;
    g_CrewRanges[0].last = g_crewSlotPos[mode][0].y + g_CrewRanges[0].first;
    g_CrewRanges[1].first = m_nCatFirst1 + 13;
    g_CrewRanges[1].last = g_crewSlotPos[mode][1].y + g_CrewRanges[1].first;
    g_CrewRanges[2].first = m_nCatFirst2 + 13;
    g_CrewRanges[2].last = g_crewSlotPos[mode][2].y + g_CrewRanges[2].first;
    g_CrewRanges[3].first = m_nCatFirst3 + 13;
    g_CrewRanges[3].last = g_crewSlotPos[mode][3].y + g_CrewRanges[3].first;
    g_CrewRanges[4].first = m_nCatFirst4[0] + 13;
    g_CrewRanges[4].last = g_crewSlotPos[mode][4].y + g_CrewRanges[4].first;
    g_CrewRanges[5].first = m_nCatFirst4[1] + 13;
    g_CrewRanges[5].last = g_crewSlotPos[mode][5].y + g_CrewRanges[5].first;
    g_CrewRanges[6].first = m_nCatFirst4[2] + 13;
    g_CrewRanges[6].last = g_crewSlotPos[mode][6].y + g_CrewRanges[6].first;
    g_CrewRanges[7].first = m_nCatFirst4[3] + 13;
    g_CrewRanges[7].last = g_crewSlotPos[mode][7].y + g_CrewRanges[7].first;
    g_CrewRanges[8].first = m_nCatFirst4[4] + 13;
    g_CrewRanges[8].last = g_crewSlotPos[mode][8].y + g_CrewRanges[8].first;
    if (g_CampaignMode == 0 || g_CampaignMode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_crewSlotPos[g_CampaignMode][9].y + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_crewSlotPos[g_CampaignMode][10].y + 20;
    g_CrewRanges[11].first = m_nCatFirst11 + 13;
    g_CrewRanges[11].last = g_crewSlotPos[g_CampaignMode][11].y + g_CrewRanges[11].first;
}

// Shows the promotion marks of the qualification page: officers (frame 6) and crew (14 for
// grades 0..2, 13 for 3..5) whose experience reaches the next grade's threshold and who may be
// promoted (m_prom), within the campaign mode's crew limits.  (name from the declaration)
// FUNCTION: SH3 0x0041b510
void CPageBarracks::ShowQualPage()
{ SCrewRec* crew = g_crew;
    if (!CareerB()->m_promotions)
        return;
    int i; for (i = 0; i < 13; i++) {
        if (crew[i].id != -1) {
            if (crew[i].m_patrols != 0) {
                if (crew[i].m_grade < 8) {
                    if (crew[i].m_exp >= g_crewExperience[crew[i].m_grade + 1] && crew[i].m_prom)
                        m_pOfficerIcons[i]->m_current = 6;
                    else
                        m_pOfficerIcons[i]->m_current = 0;
                } else
                    m_pOfficerIcons[i]->m_current = 0;
            } else
                m_pOfficerIcons[i]->m_current = 0;
        }
    }
    for (int cat = 0; cat < 12; cat++) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
            if (crew[i].id != -1 && crew[i].m_patrols != 0) {
                if (crew[i].m_grade < 2) {
                    if (crew[i].m_exp >= g_crewExperience[crew[i].m_grade + 1] && crew[i].m_prom)
                        m_pSlotFigures[i - 13]->m_current = 14;
                    else
                        m_pSlotFigures[i - 13]->m_current = 2;
                } else if (crew[i].m_grade == 2) {
                    if (i == 30 || i == 31 || i == 32)
                        m_pSlotFigures[i - 13]->m_current = 2;
                    else if (g_nPettyOfficers + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxPO   // SH3A-25 (B, FixPromotionMarks): the minimum test was inverted
                             || (STAB_FIX(FixPromotionMarks) ? g_nSeamen - 1 < g_submarineCfg[g_CampaignMode].m_nrMinSeamen
                                                             : g_nSeamen - 1 > g_submarineCfg[g_CampaignMode].m_nrMinSeamen))
                        m_pSlotFigures[i - 13]->m_current = 2;
                    else if (crew[i].m_exp >= g_crewExperience[crew[i].m_grade + 1] && crew[i].m_prom)
                        m_pSlotFigures[i - 13]->m_current = 14;
                    else
                        m_pSlotFigures[i - 13]->m_current = 2;
                } else if (crew[i].m_grade < 5) {
                    if (crew[i].m_exp >= g_crewExperience[crew[i].m_grade + 1] && crew[i].m_prom)
                        m_pSlotFigures[i - 13]->m_current = 13;
                    else
                        m_pSlotFigures[i - 13]->m_current = 0;
                } else if (crew[i].m_grade == 5) {
                    if ((STAB_FIX(FixPromotionMarks) ? g_nPettyOfficers - 1 >= g_submarineCfg[g_CampaignMode].m_nrMinPO   // SH3A-25 (B, FixPromotionMarks): NrMinPO, not NrMinOff inverted
                                                     : g_nPettyOfficers - 1 <= g_submarineCfg[g_CampaignMode].m_nrMinOff)
                        && g_nOfficers + 1 <= g_submarineCfg[g_CampaignMode].m_nrMaxOff) {
                        if (crew[i].m_exp >= g_crewExperience[crew[i].m_grade + 1] && crew[i].m_prom)
                            m_pSlotFigures[i - 13]->m_current = 13;
                        else
                            m_pSlotFigures[i - 13]->m_current = 0;
                    } else m_pSlotFigures[i - 13]->m_current = 0;
                } else
                    m_pSlotFigures[i - 13]->m_current = 0;
            }
        }
    }
}

// Re-sends the pending text-scroll message 0xaaaa001d for item m_nScrollItem (when m_bDragging is set).
// FUNCTION: SH3 0x0041baa0
void CPageBarracks::Notify()
{
    if (m_bDragging && m_nScrollItem != -1)
        Message(0xaaaa001d, m_nScrollItem, 10);
}


// MenuPage::Refresh override.  Three situations: in a mission (the game page is active) the
// crew models of the boat are reloaded; in port with the qualification view pending (career
// m_bQualView) the page opens on its promotion tab and saves the career; otherwise it opens on the
// recruit pool.  Every selection is cleared and the page fades in.
// FUNCTION: SH3 0x0041bad0
void CPageBarracks::Refresh()
{
    if (m_bDragging && m_nScrollItem != -1)
        Message(0xaaaa001d, m_nScrollItem, 10);
    MenuPage::Refresh();
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        g_pGame->m_sim->m_gameInfo->m_bQualView = false;
        g_pGame->LoadAllSlotModels();
        sRuntimeInstance* cam = g_pGame->m_children->sRuntimeInstance::FindByID(0x23000000, 0, 0);
        if (cam)
            ((CPageEventCamera*)cam)->m_bShowInset = m_bSavedShowInset;
    } else if (g_pGame->m_sim->m_gameInfo->m_bQualView) {
        m_pQualTabs[0]->Check();
        m_nQualTab = 0;
        m_pQualTabs[0]->m_state = 0;
        m_pQualTabs[0]->m_state = 0;
        m_pQualTabs[0]->m_state = 0;
        m_pWasWoundedText->m_state = 0;
        HideQualSlots();
        m_pPromotionToken->m_state = 0;
        m_pPromotionCount->m_state = 0;
        HideQualButtons();
        SaveCareer();
    } else {
        m_pPoolTabs[0]->Check();
        m_nPoolTab = 0;
        m_pPoolList->m_current = 0;
        ShowPoolPos(0);
    }
    m_nSelSeaman = -1;
    m_nSelPoolSeaman = -1;
    m_nSelPetty = -1;
    m_nSelPoolPetty = -1;
    m_nSelPoolOfficer = -1;
    m_nSelOfficer = -1;
    Show(false, 0.1f, true);
    m_state = 0;
}

// The specialisation (qualification index 0..8) that suits category cat; for the bridge (0)
// also out[1] = 1 and out[2] = 2 (the three specialisations an officer there can use).
// Table: {0, 3, 4, 5, 5, 6, 7, 7, 6, 1, 2, 8} for categories 0..11.
// FUNCTION: SH3 0x0041bc60
void CPageBarracks::GetCrewTarget(int cat, int* out)
{
    int t[12] = { 0, 3, 4, 5, 5, 6, 7, 7, 6, 1, 2, 8 };
    *out = t[cat];
    if (cat == 0) {
        out[1] = 1;
        out[2] = 2;
    }
}

// Whether petty officer i (grades 3..5) has the specialisation of category cat as his first one.
// FUNCTION: SH3 0x0041bce0
bool CPageBarracks::HasTarget(int i, int cat)
{
    SCrewRec* crew = g_crew;
    int g = crew[i].m_grade;
    if (g >= 3 && g < 6 && crew[i].m_nQual != 0) {
        int t[3];
        t[0] = 0;
        GetCrewTarget(cat, t);
        if (crew[i].m_qual[0] == t[0])
            return true;
    }
    return false;
}

// The specialisation bonus of an officer: *out = g_crewQualEffect[grade] when one of his
// specialisations is t[0] (or, with one == 0, any of t[0..2]).  TargetBonuses stores it per
// officer grade (8 -> out[0], 7 -> out[1], 6 -> out[2]); GetSkill applies the first bonus > 1.
// FUNCTION: SH3 0x0041bd40
void CPageBarracks::TargetBonus(int i, int one, int* t, float* out)
{
    int k;
    if (one != 0) {
        for (k = 0; k < g_crew[i].m_nQual; k++)
            if (g_crew[i].m_qual[k] == t[0])
                *out = g_crewQualEffect[g_crew[i].m_grade];
    } else {
        for (k = 0; k < g_crew[i].m_nQual; k++) {
            int v = g_crew[i].m_qual[k];
            if (v == t[0] || v == t[1] || v == t[2])
                *out = g_crewQualEffect[g_crew[i].m_grade];
        }
    }
}

// FUNCTION: SH3 0x0041be00
void CPageBarracks::TargetBonuses(int i, float* out, int cat)
{
    SCrewRec* crew = g_crew; if (crew[i].m_nQual != 0) {
        int t[3];
        t[0] = 0;
        t[1] = 0;
        t[2] = 0;
        GetCrewTarget(cat, t);
        if (crew[i].m_grade == 8)
            TargetBonus(i, cat, t, out);
        if (crew[i].m_grade == 7)
            TargetBonus(i, cat, t, out + 1);
        if (crew[i].m_grade == 6)
            TargetBonus(i, cat, t, out + 2);
    }
}

// Marks a crew member as rested (morale and fatigue within the grade's limits) and shows the
// mark.  (name invented)
// FUNCTION: SH3 0x0041bea0
void CPageBarracks::UpdateRestMark(int i, float unused)
{
    SCrewRec* crew = g_crew;

    float morale = g_crewMoraleMax[crew[i].m_grade];
    if (crew[i].m_medalIdx[2] == 2 || crew[i].m_medalIdx[3] == 3) {
        morale = 1.0f;
        crew[i].m_morale = 1.0f;
    }
    float fat = g_crewFatigueMax[crew[i].m_grade];
    if (crew[i].m_medalIdx[8] == 8)
        fat *= 1.0f - CareerB()->m_decreaseFatigueMax;
    float low = g_crewMoraleMin[crew[i].m_grade];
    if (crew[i].m_medalIdx[7] == 7)
        low *= CareerB()->m_increaseMoraleMin + 1.0f;
    // A3-G1-16 (B): the floor plus a tenth (mirror of fat * 0.9); the range width is below the floor for grades 3..8.
    // (One expression: t stays in its x87 register for the compare, as in the original; FLOAT_RESTORE.md.)
    float t = STAB_FIX(FixRestMarkMorale) ? low * 1.1f : (morale - low) * 1.1f;
    int ok;
    if (crew[i].m_morale <= t || crew[i].m_fatigue >= fat * 0.9f)
        ok = 1;
    else
        ok = 0;
    *(char*)&crew[i].m_needsRest = (char)ok;
    if (i < 13) {
        m_pOfficerRestMarks[i]->m_state = ok;
        return;
    }
    m_pSlotRestMarks[i - 13]->m_state = ok;
}

// Clears the "needs rest" mark of record i (officer icon or crew slot).
// FUNCTION: SH3 0x0041bfb0
void CPageBarracks::ClearMark(int i)
{
    g_crew[i].m_needsRest = false;
    if (i < 13) {
        m_pOfficerRestMarks[i]->m_state = 0;
        return;
    }
    m_pSlotRestMarks[i - 13]->m_state = 0;
}

// Effectiveness of one fit crew member (0..1 before bonus):
//   (1 - (1 - F[g]) * fatigue) * ((1 - M[g]) * morale + M[g])
// with F = g_crewCoefFatigue and M = g_crewCoefMorale per grade g (the weight of fatigue and morale), times the
// grade's specialisation bonus g_crewQualEffect[g] when HasTarget(i, cat).  0 for an empty or hurt record.
// FUNCTION: SH3 0x0041bff0
float CPageBarracks::CrewSkill(int i, int cat)
{
    float v = 0.0f;
    SCrewRec* crew = g_crew;
    if (crew[i].id != -1 && crew[i].m_healthStatus == 0) {

        v = (1.0f - (1.0f - g_crewCoefFatigue[crew[i].m_grade]) * crew[i].m_fatigue) * ((1.0f - g_crewCoefMorale[crew[i].m_grade]) * crew[i].m_morale + g_crewCoefMorale[crew[i].m_grade]);
        if (HasTarget(i, cat))
            v *= g_crewQualEffect[crew[i].m_grade];
    }
    return v;
}

// Skill level (0, 0.33, 0.66, 1) of the single crew post k (0, 1) of category 1, against the
// quota thresholds for one man (g_compInterval1 / g_compInterval2 / g_compInterval3 at the row whose g_compNumberOfCrew is 1).
// GetSkill stores the two values in the career (+0x6c).  (name invented)
// FUNCTION: SH3 0x0041c070
float CPageBarracks::SonarSkill(int k)
{
    float v = CrewSkill(g_CrewRanges[1].first + k, 1);
    int j;
    for (j = 11; j < 13; j++)
        if (g_compNumberOfCrew[j] == 1)
            break;
    if (j == 13)   // C9b: no row for this crew count: the last row, as the other searches
        j = 12;
    if (!(v < g_compInterval1[j])) {
        if (v < g_compInterval2[j])
            return 0.33f;
        if (v < g_compInterval3[j])
            return 0.66f;
        if (v >= g_compInterval3[j])
            return 1.0f;
    }
    return 0.0f;
}

inline bool CPageBarracks::HasQualAt(int r)
{
    if (!CareerB()->m_bQualView)
        return false;
    if (g_crew[r].m_prom && m_nQualTab == 0)
        return true;
    int k = m_nSelMedal;
    if (k != -1 && m_nQualTab == 1) {
        if (k >= 4)
            k += 2;
        if (g_crew[r].m_medal[k])
            return true;
    }
    if (m_nSelCourse != -1 && m_nQualTab == 2 && g_crew[r].m_qualFlag[m_nSelCourse])
        return true;
    return false;
}

// Skill level (0, 0.33, 0.66, 1) of the radio crew on watch k (category 10).  (name invented)
// Note: category 10 is the one whose slots depend on the installed AA mounts (GetSpecialType),
// so k is more likely the flak mount (one or two gunners per mount by boat type); GetSkill
// stores the three values in the career (+0x60).
// FUNCTION: SH3 0x0041c110
float CPageBarracks::RadioSkill(int k)
{
    extern int g_subVersion;                        // 0x5f6040 (declared again below)
    float v = 0.0f;
    int n = 0;
    int first = g_CrewRanges[10].first;
    switch (k) {
    case 0:
        if (CareerB()->m_coningTower == 8) {
            v = CrewSkill(first, 10) + CrewSkill(first + 1, 10);
            n = 2;
        } else {
            v = CrewSkill(first, 10);
            n = 1;
        }
        break;
    case 1:
        if (CareerB()->m_coningTower == 8) {
            float a = CrewSkill(first + 2, 10);
            v = CrewSkill(first + 3, 10) + a;
            n = 2;
        } else if (CareerB()->m_coningTower == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
            float a = CrewSkill(first + 1, 10);
            v = CrewSkill(first + 2, 10) + a;
            n = 2;
        } else {
            v = CrewSkill(first + 1, 10);
            n = 1;
        }
        break;
    case 2:
        if (CareerB()->m_coningTower == 8) {
            float a = CrewSkill(first + 4, 10);
            v = CrewSkill(first + 5, 10) + a;
            n = 2;
        } else {
            float a = CrewSkill(first + 2, 10);
            v = CrewSkill(first + 3, 10) + a;
            n = 2;
        }
        break;
    }
    int j;
    for (j = 11; j < 13; j++)
        if (g_compNumberOfCrew[j] == n)
            break;
    if (j == 13)   // C9b: as SonarSkill
        j = 12;
    if (v < g_compInterval1[j])
        return 0.0f;
    if (v < g_compInterval2[j])
        return 0.33f;
    if (v < g_compInterval3[j])
        return 0.66f;
    if (v >= g_compInterval3[j])
        return 1.0f;
    return 0.0f;
}

// The skill value of a crew member (morale and fatigue against the grade tables).
#define PB_SKILL(r) ((1.0f - (1.0f - g_crewCoefFatigue[(r).m_grade]) * (r).m_fatigue) * ((1.0f - g_crewCoefMorale[(r).m_grade]) * (r).m_morale + g_crewCoefMorale[(r).m_grade]))
// Clears the rest mark of crew member i (ClearMark's body, written out where the original has it inline).
#define PB_CLEARMARK(i) \
    { g_crew[i].m_needsRest = false; if ((i) < 13) m_pOfficerRestMarks[i]->m_state = 0; else m_pSlotRestMarks[(i) - 13]->m_state = 0; }
// Multiplies sum by the first target bonus above 1.
#define PB_APPLYBONUS(sum, b) \
    { if ((b)[0] > 1.0f) sum *= (b)[0]; else if ((b)[1] > 1.0f) sum *= (b)[1]; else if ((b)[2] > 1.0f) sum *= (b)[2]; }

// The skill level (0, 0.33, 0.66, 1) of crew category cat: the summed skill of its crew and
// officer against the quota tables; *value gets the fraction.  Refreshes the rest marks and
// posts the "low skill" log messages of the watch (categories 3 and 4).  (name from the declaration)
// FUNCTION: SH3 0x0041c310
float CPageBarracks::GetSkill(int cat, float* value)
{ SCrewRec* crew = g_crew;
    if (m_fCompDamage[cat] >= 0.99f || m_fCompFlooding[cat] >= 0.99f) {
        *value = 0.0f;
        return 0.0f;
    }
    float sum = 0.0f;
    float bonus[3];
    bonus[0] = 1.0f;
    bonus[1] = 1.0f;
    bonus[2] = 1.0f;
    int k;
    if (cat == 10) {
        for (k = 0; k < 3; k++)
            CareerB()->m_radioSkill[k] = RadioSkill(k);
    } else if (cat == 1) {
        for (k = 0; k < 2; k++)
            CareerB()->m_sonarSkill[k] = SonarSkill(k);
    }
    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (g_crew[i].id != -1) {
            if (g_crew[i].m_healthStatus == 0) {
                float v = PB_SKILL(g_crew[i]);
                UpdateRestMark(i, v);
                if (HasTarget(i, cat))
                    sum += v * g_crewQualEffect[g_crew[i].m_grade];
                else sum += v;
            } else
                PB_CLEARMARK(i)
        }
    }
    if (cat < 2 && g_crew[cat].id != -1) {
        if (g_crew[cat].m_healthStatus == 0) {
            float v = PB_SKILL(g_crew[cat]);
            UpdateRestMark(cat, v);
            sum += v;
            TargetBonuses(cat, bonus, cat);
        } else
            PB_CLEARMARK(cat)
    } else if (cat == 2) {
        for (i = 2; i < 5; i++) {
            if (crew[i].id != -1) {
                if (crew[i].m_healthStatus == 0) {
                    float v = PB_SKILL(crew[i]);
                    UpdateRestMark(i, v);
                    sum += v;
                    TargetBonuses(i, bonus, 2);
                } else
                    PB_CLEARMARK(i)
            }
        }
    } else if (cat > 2 && cat < 9 && crew[cat + 2].id != -1) {
        if (crew[cat + 2].m_healthStatus == 0) {
            float v = PB_SKILL(crew[cat + 2]);
            UpdateRestMark(cat + 2, v);
            sum += v;
            TargetBonuses(cat + 2, bonus, cat);
        } else
            ClearMark(cat + 2);
    } else if ((cat == 9 || cat == 10) && g_crew[0].id != -1) {
        if (g_crew[0].m_healthStatus == 0) {
            float v = PB_SKILL(g_crew[0]);
            UpdateRestMark(0, v);
            sum += v;
            TargetBonuses(0, bonus, cat);
        } else
            PB_CLEARMARK(0)
    } else if (cat == 11 && g_crew[11].id != -1) {
        if (g_crew[11].m_healthStatus == 0) {
            float v = PB_SKILL(g_crew[11]);
            UpdateRestMark(11, v);
            sum += v;
            TargetBonuses(11, bonus, 11);
        } else
            ClearMark(11);
    }
    // Applied once for all officer branches: where TargetBonuses did not run, bonus[] is still
    // 1, the tests fold, and the paths skip it (the original's shared tail after the TargetBonuses
    // call, which the cat == 2 loop joins).
    PB_APPLYBONUS(sum, bonus)
    if (cat != 7 && cat != 6) {
        int q = g_crewSlotPos[g_CampaignMode][cat].y;
        int j;
        for (j = 0; j < 12; j++)
            if (g_compNumberOfCrew[j] == q)
                break;
        if (sum < g_compInterval1[j]) {
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (CareerUnitB()
                    && CareerUnitB()->m_pRecs[0].m_pOwner == &CareerUnitB()->m_Engine
                    && cat == 3 && m_bDieselCrewMsgDue) {
                    m_bDieselCrewMsgDue = false;
                    char* fmt = MenuStr(0x2cc);
                    STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(0x27f)), MenuStr(0x27f))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(0x27f)))   // UI-12
                    CareerB()->PostLogMessage(m_szLogBuf, 0, g_pGame->m_sim, 1, false, 0);
                }
                if (CareerUnitB()
                    && CareerUnitB()->m_pRecs[0].m_pOwner != &CareerUnitB()->m_Engine
                    && cat == 4 && m_bElectricCrewMsgDue) {
                    m_bElectricCrewMsgDue = false;
                    char* fmt = MenuStr(0x2cc);
                    STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(0x280)), MenuStr(0x280))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(0x280)))   // UI-12
                    CareerB()->PostLogMessage(m_szLogBuf, 0, g_pGame->m_sim, 0, false, 0);
                }
            }
            *value = sum / g_compInterval3[j];
            return CREWMOD_LEVEL(0.0f);
        }
        if (cat == 3)
            m_bDieselCrewMsgDue = true;
        else if (cat == 4)
            m_bElectricCrewMsgDue = true;
        *value = sum / g_compInterval3[j];
        if (*value >= 1.0f)
            *value = 1.0f;
        if (sum < g_compInterval2[j])
            return CREWMOD_LEVEL(0.33f);
        if (sum < g_compInterval3[j])
            return CREWMOD_LEVEL(0.66f);
        if (sum >= g_compInterval3[j])
            return CREWMOD_LEVEL(1.0f);
        *value = 0.0f; return 0.0f;
    }
    *value = 0.0f;
    return 0.0f;
}
#undef PB_SKILL
#undef PB_CLEARMARK
#undef PB_APPLYBONUS

// Shows or hides the controls of the crew view (the training page); the "back to game"
// button only when the game page is not active.  (name from the declaration)
// FUNCTION: SH3 0x0041cb90
void CPageBarracks::ResetCrewView(bool on)
{
    int s = on ? 1 : 0;
    m_pCrewCaptions[0]->m_state = s;
    m_pCrewCaptions[1]->m_state = s;
    m_pCrewCaptions[2]->m_state = s;
    m_pCrewCaptions[3]->m_state = s;
    m_pCrewCaptions[4]->m_state = s;
    m_pExpLabel->m_state = s;
    m_pExpText->m_state = s;
    m_pPatrolsText->m_state = s;
    m_pRenownText->m_state = s;
    m_pSpecTexts[0]->m_state = s;
    m_pSpecIcons[0]->m_state = s;
    m_pSpecTexts[1]->m_state = s;
    m_pSpecIcons[1]->m_state = s;
    m_pSpecTexts[2]->m_state = s;
    m_pSpecIcons[2]->m_state = s;
    m_pQualIcons[0]->m_state = s;
    m_pQualIcons[1]->m_state = s;
    m_pQualIcons[2]->m_state = s;
    m_pQualIcons[3]->m_state = s;
    m_pQualIcons[4]->m_state = s;
    m_pQualIcons[5]->m_state = s;
    m_pQualIcons[6]->m_state = s;
    m_pQualIcons[7]->m_state = s;
    m_pQualIcons[8]->m_state = s;
    m_pCrewExtraText->m_state = s;
    m_pNameText->m_state = s;
    m_pGradeText->m_state = s;
    m_pPortrait->m_state = s;
    m_pOfficerGradeBadge->m_state = s;
    m_pCrewFigure->m_state = s;
    m_pCrewGradeBadge->m_state = s;
    m_pFatigueBar->m_state = s;
    m_pMoraleBar->m_state = s;
    m_pMoraleLabel->m_state = s;
    m_pFatigueLabel->m_state = s;
    m_pHitPointsLabel->m_state = s;
    m_pExpBarItem->m_state = s;
    m_pHitPointsBar->m_state = s;
    m_pExpBar->m_state = s;
    m_pHealthStatus->m_state = s;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        m_pPoolViewItems[4]->m_state = 0;
        return;
    }
    m_pPoolViewItems[4]->m_state = s;
}
// Fills the crew view (training page) with crew member r: name, grade, uniform frame,
// specialisations, gauges and the qualification buttons.  `officer` selects the officer
// layout (frame = its picture); `pool` the recruit-pool selection.  (name invented)
// FUNCTION: SH3 0x0041cdc0
void CPageBarracks::ShowCrewDetails(SCrewRec* r, int frame, bool officer, bool pool)
{
    if (m_pInfoText->m_state == 1) {
        m_pInfoText->m_state = 0;
        m_pInfoState->m_state = 0;
        m_pInfoTime->m_state = 0;
    }
    ResetCrewView(true);
    switch (GetLanguage(0)) {
    case 0:
        m_pHealthStatus->m_current = r->m_healthStatus - 1;
        break;
    case 1:
        switch (r->m_healthStatus) {
        case 0:
            m_pHealthStatus->m_current = -1;
            break;
        case 1:
            m_pHealthStatus->m_current = 2;
            break;
        case 2:
            m_pHealthStatus->m_current = 3;
            break;
        }
        break;
    case 2:
        switch (r->m_healthStatus) {
        case 0:
            m_pHealthStatus->m_current = -1;
            break;
        case 1:
            m_pHealthStatus->m_current = 4;
            break;
        case 2:
            m_pHealthStatus->m_current = 5;
            break;
        }
        break;
    }
    if (m_pHealthStatus->m_current == -1)
        m_pHealthStatus->m_state = 0;
    m_pNameText->MenuText::SetText(r->name);
    int id = r->m_grade + 0xa0; m_pGradeText->MenuText::SetText(MenuStr(id));
    m_pOfficerGradeBadge->m_state = officer != 0;
    m_pPortrait->m_state = m_pOfficerGradeBadge->m_state;
    m_pCrewGradeBadge->m_state = officer == 0;
    m_pCrewFigure->m_state = m_pCrewGradeBadge->m_state;
    float v = r->m_hitPoints / g_crewHp[8];
    if (v > 1.0f)
        v = 1.0f;
    m_pHitPointsBar->m_value = v;
    m_pExpBar->m_value = r->m_exp / g_crewExperience[r->m_grade == 8 ? 8 : r->m_grade + 1] > 1.0f
        ? 1.0f : r->m_exp / g_crewExperience[r->m_grade == 8 ? 8 : r->m_grade + 1];
    m_pMoraleBar->m_value = r->m_morale;
    m_pFatigueBar->m_value = 1.0f - r->m_fatigue;
    if (!officer) {
        if (!pool) {
            if (m_nSelPoolPetty != -1)
                m_pCrewFigure->m_current = 0;
            else
                m_pCrewFigure->m_current = 1;
            if (m_nSelPoolPetty != -1)
                m_pCrewGradeBadge->m_current = r->m_grade - 3;
            else
                m_pCrewGradeBadge->m_current = r->m_grade + 3;
            int w = r->m_grade > 2 ? 12 : 15;
            m_pCrewGradeBadge->MoveTo(m_fViewX + 24.0f, m_fViewY - 143.0f, (float)w, 32.0f, 0);
        } else {
            if (m_nSelPetty != -1)
                m_pCrewFigure->m_current = 0;
            else if (m_nSelSeaman != -1)
                m_pCrewFigure->m_current = 1;
            if (m_nSelPetty != -1)
                m_pCrewGradeBadge->m_current = r->m_grade - 3;
            else if (m_nSelSeaman != -1)
                m_pCrewGradeBadge->m_current = r->m_grade + 3;
        }
        m_pCrewExtraText->m_state = 0;
        m_pCrewCaptions[2]->m_state = 0;
        m_pCrewCaptions[0]->m_state = 0;
    } else {
        m_pPortrait->m_current = frame;
        m_pOfficerGradeBadge->m_current = r->m_grade - 6;
        m_pCrewExtraText->m_state = 0;
        m_pCrewCaptions[2]->m_state = 0;
    }
    sprintf(m_szExp, "%0.f / %0.f", r->m_exp, g_crewExperience[r->m_grade == 8 ? 8 : r->m_grade + 1]);
    m_pExpText->MenuText::SetText(m_szExp);
    m_pExpText->m_w = 100.0f;
    sprintf(m_szPatrols, "%d", r->m_patrols);
    m_pPatrolsText->MenuText::SetText(m_szPatrols);
    sprintf(m_szRenown, "%.0f", r->m_renown);
    m_pRenownText->MenuText::SetText(m_szRenown);
    if (r->m_nQual > 3)
        r->m_nQual = 3;
    int i;
    for (i = 0; i < r->m_nQual; i++) {
        int id = r->m_qual[i] + 0x16d; (&m_pSpecTexts[0])[i]->MenuText::SetText(MenuStr(id));
        (&m_pSpecIcons[0])[i]->m_current = r->m_qual[i];
        if (!officer) {
            (&m_pSpecTexts[0])[i]->m_state = 1;
            m_pCrewCaptions[0]->m_state = 1;
        }
    }
    for (i = r->m_nQual; i < 3; i++) {
        (&m_pSpecTexts[0])[i]->m_state = 0;
        (&m_pSpecIcons[0])[i]->m_current = -1;
    }
    float f54 = r->m_fatigue;
    float morale = r->m_morale;
    if (r->m_medalIdx[2] == 2 || r->m_medalIdx[3] == 3)
        morale = 1.0f;
    float fat = 1.0f - f54;
    if (fat > 0.0f && fat < 0.0125f)
        fat = 0.0125f;
    m_pFatigueBar->m_value = fat;
    if (morale > 0.0f && morale < 0.0125f)
        morale = 0.0125f;
    m_pMoraleBar->m_value = morale;
    m_pWasWoundedText->m_state = 0;
    for (i = 0; i < 9; i++) {
        m_pQualIcons[i]->m_state = 1;
        ((MenuStatBmpArray*)m_pQualIcons[i])->m_current = 1;
        m_pQualIcons[i]->SetLabelText((char*)"", true);
    }
    int t[3];
    t[0] = 3;
    t[1] = 4;
    t[2] = 5;
    for (i = 4; i < 13; i++) {
        int q = r->m_qual[i];
        int j;
        for (j = 0; j < 3; j++)
            if (q == t[j])
                break;
        if (j < 3) {
            if (j != 0)
                m_pQualIcons[3]->m_state = 0;
            if (j != 1)
                m_pQualIcons[4]->m_state = 0;
            if (j != 2)
                m_pQualIcons[5]->m_state = 0;
        }
        if (q >= 0 && q < 9) {
            ((MenuStatBmpArray*)m_pQualIcons[q])->m_current = 0;
            if (g_MenuFocus_p3 == m_pQualIcons[q])
                m_pQualIcons[q]->SetLabelString(q + 0x14a);
        }
    }
    int n = 0;
    if (m_pQualIcons[3]->m_state == 1)
        n = 1;
    if (m_pQualIcons[4]->m_state == 1)
        n++;
    if (m_pQualIcons[5]->m_state == 1)
        n++;
    if (n > 1) {
        m_pQualIcons[4]->m_state = 0;
        m_pQualIcons[5]->m_state = 0;
    }
}

// Shows 12 entries of a recruit pool list from index a (mode 0: crew with up to three
// qualification icons, 1: officers e[32..], 2: petty officers e[62..]).
// FUNCTION: SH3 0x0041d4a0
void CPageBarracks::ShowPoolRange(int n, int a, int mode)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (a >= 0) {
        int j;
        for (j = 0; j < 9; j++)
            m_pPoolRowSpecIcons[j]->m_state = 0;
        int i = a;
        for (int k = 0; k < 12; k++, i++) {
            int on;
            int g;
            on = i < n; if (mode == 0) {
                if (PB_POOL_ICON_OK(k + a)) {   // SH3A-47 (B, FixPoolListBounds): m_pPoolOfficerIcons[32..] is m_pPoolEntryMarks[]
                MenuStatBmpArray** it = &m_pPoolOfficerIcons[k + a]; (*it)->MoveTo(m_fPoolIconX[k], m_fPoolIconY[k], 32.0f, 40.0f, 0.0f);
                on = i < n;
                (*it)->m_state = on;
                }
                m_pPoolCrewIcons[k]->m_state = 0;
                m_pPoolEntryMarks[k]->m_state = on;
                m_pPoolSpecIcons[k]->m_state = 0;
            } else {
                // on is the value computed above (the same i < n)
                m_pPoolCrewIcons[k]->m_state = on;
                m_pPoolOfficerIcons[k]->m_state = 0;
                m_pPoolEntryMarks[k]->m_state = 0;
            }
            switch (mode) {
            case 0:
                for (j = 0; j < 3; j++) {
                    if (j >= p->e[i].m_nQual || k * 3 + j >= 9)
                        break;
                    int v = 0;
                    if (i < n)
                        v = p->e[i].m_qual[j] >= 0;
                    m_pPoolRowSpecIcons[k * 3 + j]->m_state = v;
                    m_pPoolRowSpecIcons[k * 3 + j]->m_current = p->e[i].m_nQual != 0 ? p->e[i].m_qual[j] : -1;
                    if (m_pPoolRowSpecIcons[k * 3 + j]->m_current == -1)
                        m_pPoolRowSpecIcons[k * 3 + j]->m_state = 0;
                }
                m_pPoolEntryMarks[k]->m_current = p->e[i].m_grade - 6;
                break;
            case 1:
                m_pPoolSpecIcons[k]->m_state = on & (p->e[32 + i].m_grade >= 3);   // = m_grade < 3 ? 0 : on (on is 0 / 1)
                m_pPoolSpecIcons[k]->m_current = p->e[32 + i].m_nQual != 0 ? p->e[32 + i].m_qual[0] : -1;
                if (m_pPoolSpecIcons[k]->m_current == -1)
                    m_pPoolSpecIcons[k]->m_state = 0;
                g = p->e[32 + i].m_grade - 3;
                m_pPoolGradeBadges[k]->m_current = g;
                m_pPoolGradeBadges[k]->m_state = on;
                break;
            case 2:
                m_pPoolSpecIcons[k]->m_state = on & (p->e[PB_POOL_REC(62 + i)].m_grade >= 3);   // = m_grade < 3 ? 0 : on; SH3A-47 (A): hidden rows past e[120]
                m_pPoolSpecIcons[k]->m_current = p->e[PB_POOL_REC(62 + i)].m_nQual != 0 ? p->e[PB_POOL_REC(62 + i)].m_qual[0] : -1;
                if (m_pPoolSpecIcons[k]->m_current == -1)
                    m_pPoolSpecIcons[k]->m_state = 0;
                g = p->e[PB_POOL_REC(62 + i)].m_grade + 3;
                m_pPoolGradeBadges[k]->m_current = g;
                m_pPoolGradeBadges[k]->m_state = on;
                break;
            }
        }
    }
}
// FUNCTION: SH3 0x0041d7c0
void CPageBarracks::UpdateOfficer(int i)
{
    if (g_crew[i].id != -1) {
        m_pOfficerIcons[i]->m_state = 1;
        m_pOfficerIcons[i]->m_barFrame = 2;
        int v = g_crew[i].m_healthStatus * 2;
        MenuStatBmpArray* b = m_pOfficerIcons[i];
        if (b->m_current != v + 1 || m_nSelOfficer == -1) {
            if (HasQualAt(i))
                v = 6;
            m_pOfficerIcons[i]->m_current = v;
        }
        m_pOfficerRestMarks[i]->m_state = g_crew[i].m_needsRest ? 1 : 0;
    } else {
        if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()
            && (g_pGame->m_sim->m_gameInfo->m_bSurfaced || i != 0))
            m_pOfficerPostFrames[i]->m_state = 1;
        m_pOfficerIcons[i]->m_state = 0;
        m_pOfficerIcons[i]->m_barFill = 0;
        m_pOfficerRestMarks[i]->m_state = 0;
    }
}

// Takes crew member i out of service for good: kind 2, morale and fatigue 0, m_hitPoints = -1, rest
// mark cleared, the counter m_nLost (mirrored in g_crewLostCount) incremented, and his 3D figure detached
// from the boat's dummy slots (command room CH slots for category 2, RA slots for category 1,
// the UZO / deck slots for categories 0, 9, 10).  Most likely the "killed" path (inferred).
// FUNCTION: SH3 0x0041d950
void CPageBarracks::RefreshCrew(int i)
{
    SCrewRec* crew = g_crew;
    crew[i].m_hitPoints = -1.0f;
    crew[i].m_healthStatus = 2;
    crew[i].m_fatigue = 0;
    crew[i].m_morale = 0;
    crew[i].m_needsRest = false;
    g_crewLostCount = ++m_nLost;
    int k;
    if (crew[i].id == 2)
        for (k = 0; k < 6; k++)
            if (i == g_TypesCH[k])
                g_pGame->DetachSlotCH(k);
    if (crew[i].id == 1)
        for (k = 0; k < 2; k++)
            if (i == g_TypesRA[k])
                g_pGame->DetachSlotRA(k);
    int id = crew[i].id;
    if (id == 0 || id == 9 || id == 10)
        for (k = 0; k < 12; k++)
            if (i == g_TypesUZO12[k])
                g_pGame->DetachSlotUZO(k);
    CREWMOD_CASUALTY(i, 2)
}

// Loses crew member i outright (RefreshCrew) unless he is already lost (health m_hitPoints < 0); a
// wounded member (m_hitPoints exactly 0) also leaves the wounded counter m_nWounded / g_crewWoundedCount.
// FUNCTION: SH3 0x0041da30
void CPageBarracks::RefreshCrewIfDue(int i)
{
    SCrewRec* crew = g_crew;
    if (crew[i].id != -1) {
        if (STAB_FIX(FixWoundedCounter)) {   // A3-G1-15 (B): a wounded man (kind 1) leaves the wounded counter whatever his health; a healing one has m_hitPoints >= 1
            if (crew[i].m_healthStatus == 1) {
                g_crewWoundedCount = --m_nWounded;
                RefreshCrew(i);
            } else if (crew[i].m_healthStatus != 2 && crew[i].m_hitPoints >= 0.0f)
                RefreshCrew(i);
            return;
        }
        if (crew[i].m_hitPoints > 0.0f)
            RefreshCrew(i);
        else if (crew[i].m_hitPoints == 0.0f) {
            g_crewWoundedCount = --m_nWounded;
            RefreshCrew(i);
        }
    }
}

// Whether boat item v is one of the subsystem ids 0..3 or 24..28 (the conning tower SUBS
// entries and the guns of BuildQualPage).
// FUNCTION: SH3 0x0041da90
bool CPageBarracks::IsSpecialItem(int v)
{
    if (v != -1) {
        int t[9] = { 0, 1, 2, 3, 24, 25, 26, 27, 28 };
        for (int i = 0; i < 9; i++)
            if (v == t[i])
                return true;
    }
    return false;
}

// Whether category v is one of the deck categories 0, 9, 10 (bridge, deck gun, flak), whose
// officer post is record 0.
// FUNCTION: SH3 0x0041db00
bool CPageBarracks::IsOfficerCat(int v)
{
    int t[3] = { 0, 9, 10 };
    for (int i = 0; i < 3; i++)
        if (v == t[i])
            return true;
    return false;
}

// Work rate of a repair / damage-control crew of strength dt: dt * 0.2 per minute of game time,
// doubled when gameplay setting [5] is 0, and 0 while rigged for silent running (m_bSilentRunning).  Decay and
// DecayMorale subtract the same rate / 60 per call from a 0..1 value (repair progress), clamped at 0.
// FUNCTION: SH3 0x0041db40
float CPageBarracks::FatigueRate(float dt)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (g_pGame->m_sim->m_gameInfo->m_bSilentRunning)
        return 0.0f;
    return k * dt * 0.2f;
}

// Formats t seconds as "mm:ss"; FormatHours formats it as "hh:mm" with the minutes rounded up.
// FUNCTION: SH3 0x0041db90
void CPageBarracks::FormatTime(float t, char* buf)
{
    int s = (int)(t + 0.5f);
    int m = (int)(s * (1.0f / 60.0f));
    sprintf(buf, "%02d:%02d", m, s - m * 60);
}

// FUNCTION: SH3 0x0041dbe0
// `int u = 60; if (u) s -= m * u;' is s -= m * 60 (the original spelling is unknown).
void CPageBarracks::FormatHours(float t, char* buf)
{
    int s = (int)(t + 0.5f);
    int m = (int)(s * (1.0f / 60.0f));
    int h = (int)(s * (1.0f / 3600.0f));
    int u = 60;
    if (u)
        s -= m * u;
    float r = (float)s;
    if (r > 0.0f && r < 60.0f)
        m++;
    sprintf(buf, "%02d:%02d", h, m);
}

// Shows the bar and the two time texts of item gauge i (1..8): v is the fill, b - a the work
// left (shown as the time at the category's fatigue rate), extra a second time.  (name invented)
// FUNCTION: SH3 0x0041dc60
void CPageBarracks::ShowItemGauge(float v, int i, float a, float b, float extra)
{
    b = b - a;
    if (v != 0.0f)
        m_pDamageGauges[i + 10]->m_state = 1;
    else
        m_pDamageGauges[i + 10]->m_state = 0;
    if (b >= 0.0f) {
        m_pPumpTimeTexts[i - 1]->m_state = 1;
        m_pSinkTimeTexts[i - 1]->m_state = 1;
        m_pPumpTimeIcons[i - 1]->m_state = 1;
        m_pSinkTimeIcons[i - 1]->m_state = 1;
        CCareer* c = g_pGame->m_sim->m_gameInfo;
        float t = c->m_compSkill[i];
        if (g_dcCategory == i)
            t += c->m_compSkill[11];
        float rate = FatigueRate(t);
        if (rate > 0.0f) {
            if (b > 0.0f)
                FormatTime(b / rate * 60.0f, m_szPumpTime[i - 1]);
            else {
                m_pPumpTimeTexts[i - 1]->m_state = 0;
                m_pPumpTimeIcons[i - 1]->m_state = 0;
            }
        } else {
            m_pPumpTimeTexts[i - 1]->m_state = 0;
            m_pPumpTimeIcons[i - 1]->m_state = 0;
        }
        if (extra > 0.0f)
            FormatTime(extra, m_szSinkTime[i - 1]);
    } else {
        m_pPumpTimeTexts[i - 1]->m_state = 0;
        m_pSinkTimeTexts[i - 1]->m_state = 0;
        m_pPumpTimeIcons[i - 1]->m_state = 0;
        m_pSinkTimeIcons[i - 1]->m_state = 0;
    }
    m_pDamageGauges[i + 10]->m_barFill = v > 0.0f && v < 8.0f / 53.0f ? 8.0f / 53.0f : v;
    m_pDamageGauges[i + 10]->m_barFrame = 0;
    m_pDamageGauges[i + 10]->m_current = -1;
    m_pDamageGauges[i + 10]->m_barVertical = false;
    m_fCompFlooding[i] = v;
}

// Page title: menu string 0xf5 + k (the view's name) and string 0x29, tab-separated.
// FUNCTION: SH3 0x0041de80
void CPageBarracks::SetTitle(int k)
{
    char* a = MenuStr(k + 0xf5);
    sprintf(m_szTitle, "%s`T125`%s", a, MenuStr(0x29));
}

// FUNCTION: SH3 0x0041ded0
void CPageBarracks::DecayMorale(float dt, int j)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_gameInfo->m_bSilentRunning) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            m_fCompDamage[j] -= d * (1.0f / 60.0f);
            if (m_fCompDamage[j] < 0.0f)
                m_fCompDamage[j] = 0.0f;
        }
    }
}

// FUNCTION: SH3 0x0041df60
void CPageBarracks::Decay(float dt, float* v)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_gameInfo->m_bSilentRunning) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            *v -= CP_BARRACKS_DECAY_STEP(d * (1.0f / 60.0f), v);
            if (*v < 0.0f)
                *v = 0.0f;
        }
    }
}

// Log entry of special item k (g_itemEquipIdx type): the slot/kind and the string id.
// FUNCTION: SH3 0x0041dfe0
void CPageBarracks::GetItemLogInfo(int k, int* slot, int* text)
{
    int t[44];
    t[0] = 2;
    t[1] = 2;
    t[2] = 2;
    t[3] = 2;
    t[4] = 4;
    t[5] = 3;
    t[6] = 3;
    t[7] = 0;
    t[8] = 0;
    t[9] = 0;
    t[10] = 0;
    t[11] = 0;
    t[12] = 0;
    t[13] = 0;
    t[14] = 2;
    t[15] = 0;
    t[16] = 0;
    t[17] = 0;
    t[18] = 2;
    t[19] = 0;
    t[20] = 0;
    t[21] = 0;
    t[22] = 0;
    t[23] = 0;
    t[24] = 2;
    t[25] = 0;
    t[26] = 2;
    t[27] = 2;
    t[28] = 2;
    t[29] = 4;
    t[30] = 0;
    t[31] = 0;
    t[32] = 2;
    t[33] = 2;
    t[34] = 2;
    t[35] = 2;
    t[36] = 2;
    t[37] = 2;
    t[38] = 2;
    t[39] = 2;
    t[40] = 3;
    t[41] = 4;
    t[42] = 2;
    t[43] = 4;
    *slot = t[g_itemEquipIdx[k]];
    t[0] = 0x2c4;
    t[1] = 0x2c4;
    t[2] = 0x2c4;
    t[3] = 0x2c4;
    t[4] = 0x2c3;
    t[5] = 0x2c3;
    t[6] = 0x2c3;
    t[7] = 0x2c5;
    t[8] = 0x2c5;
    t[9] = 0x2c4;
    t[10] = 0x2c4;
    t[11] = 0x2c4;
    t[12] = 0x2c4;
    t[13] = 0x2c5;
    t[14] = 0x2c4;
    t[15] = 0x2c5;
    t[16] = 0x2c5;
    t[17] = 0x2c5;
    t[18] = 0x2c4;
    t[19] = 0x2c5;
    t[20] = 0x2c5;
    t[21] = 0x2c5;
    t[22] = 0x2c5;
    t[23] = 0x2c5;
    t[24] = 0x2c4;
    t[25] = 0x2c5;
    t[26] = 0x2c4;
    t[27] = 0x2c4;
    t[28] = 0x2c4;
    t[29] = 0x2c4;
    t[30] = 0x2c4;
    t[31] = 0x2c4;
    t[32] = 0x2c4;
    t[33] = 0x2c4;
    t[34] = 0x2c4;
    t[35] = 0x2c4;
    t[36] = 0x2c4;
    t[37] = 0x2c4;
    t[38] = 0x2c4;
    t[39] = 0x2c4;
    t[40] = 0x2c4;
    t[41] = 0x2c4;
    t[42] = 0x2c4;
    t[43] = 0x2c3;
    *text = t[g_itemEquipIdx[k]];
}

// Gauge frame of a skill value: 2/5/8 by thresholds (0.5/0.9 for crew, 0.6/0.99 for officers),
// +2 when the category is qualified (crew) or is the selected officer (g_dcCategory).  (name invented)
// FUNCTION: SH3 0x0041e1f0
void CPageBarracks::SetGaugeBar(float v, int* frame, int k, bool officer)
{
    if (v > 0.0f) {
        if (!officer) {
            if (v < 0.5f)
                *frame = 2;
            else if (v < 0.9f)
                *frame = 5;
            else if (v >= 0.9f)
                *frame = 8;
            if (CareerB()->m_crewFlags[k + 11])
                *frame += 2;
        } else {
            if (v < 0.6f)
                *frame = 2;
            else if (v < 0.99f)
                *frame = 5;
            else if (v >= 0.99f)
                *frame = 8;
            if (k == g_dcCategory)
                *frame += 2;
        }
    }
}

// Daily morale recovery of a category's crew (kind 0) and of its officer (g_crew[cat + 2]),
// capped by grade; crew marked list[6] == 2 or list[7] == 3 go to 1.0.
// FUNCTION: SH3 0x0041e2e0
void CPageBarracks::UpdateCategoryIcon(int cat)
{
    for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        SCrewRec* r = &g_crew[i];
        if (r->id != -1 && r->m_healthStatus == 0) {
            r->m_morale = g_crewMoraleStep[r->m_grade] + r->m_morale;
            float cap = g_crewMoraleMax[r->m_grade];
            if (r->m_medalIdx[2] == 2 || r->m_medalIdx[3] == 3) {
                r->m_morale = 1.0f;
                cap = 1.0f;
            }
            if (cap < r->m_morale)
                r->m_morale = cap;
        }
    }
    SCrewRec* crew = g_crew;
    if (crew[cat + 2].id != -1 && crew[cat + 2].m_healthStatus == 0) {
        crew[cat + 2].m_morale = g_crewMoraleStep[crew[cat + 2].m_grade] + crew[cat + 2].m_morale;
        float cap = g_crewMoraleMax[crew[cat + 2].m_grade];
        if (crew[cat + 2].m_medalIdx[2] == 2 || crew[cat + 2].m_medalIdx[3] == 3) {
            crew[cat + 2].m_morale = 1.0f;
            cap = 1.0f;
        }
        if (cap < crew[cat + 2].m_morale)
            crew[cat + 2].m_morale = cap;
    }
}

// Sets the crew sort mode (s_bSortByWatch: sorted by watch) and the frames of the six sort buttons.
// FUNCTION: SH3 0x0041e3f0
void CPageBarracks::SetSortMode(bool b)
{
    s_bSortByWatch = b;
    m_pWatchPlanButtons[0]->m_current = 1;
    m_pWatchPlanButtons[1]->m_current = m_pWatchPlanButtons[2]->m_current = !b;
    m_pWatchPlanButtons[3]->m_current = m_pWatchPlanButtons[4]->m_current = m_pWatchPlanButtons[5]->m_current = b != 0;
}

// Colours item picture t of the damage view by its state v (0..1): the career's three tints
// (+0x1feb0c below 0.6, +0x1feb1c below 0.99, +0x1feb2c from 0.99), or hides it and resets the
// tint to white when `on` is false.
// FUNCTION: SH3 0x0041e480
void CPageBarracks::SetItemColor(int t, bool on, float v)
{
    if (on) {
        if (t == 3 && CareerB()->m_upgrades[4] > 0)
            m_pItemPictures[3]->m_state = 1;
        // (one copy per arm, as sh3.exe 0x41e480)
        if (v < 0.6f)
            *(Quat*)m_pItemPictures[t]->m_tint = *(Quat*)CareerB()->m_colors[0];
        else if (v < 0.99f)
            *(Quat*)m_pItemPictures[t]->m_tint = *(Quat*)CareerB()->m_colors[1];
        else
            *(Quat*)m_pItemPictures[t]->m_tint = *(Quat*)CareerB()->m_colors[2];

        if (t != 0x12 && t != 0x14 && g_CampaignMode == 3)
            m_pItemPictures[t]->m_state = 1;
    } else {
        m_pItemPictures[t]->m_state = 0;
        ColorToQuat(0xffffffff, *(Quat*)m_pItemPictures[t]->m_tint, true);
    }
}

// Sets or clears the career unit's component flag of category 9 (flag 0) or of the other
// categories (flag 1): set when the category has a crew member of kind 0.  (name invented)
// FUNCTION: SH3 0x0041e590
void CPageBarracks::UpdateComponentFlags(int cat)
{
    int k = g_CrewRanges[cat].first;
    int end = g_CrewRanges[cat].last;
    for (; k < end; k++) {
        if (g_crew[k].id != -1 && g_crew[k].m_healthStatus == 0) {
            if (cat == 9)
                SetComponentsFlag0(CareerUnitB());
            else
                SetComponentsFlag1(CareerUnitB());
            return;
        }
    }
    if (k == end) {
        if (cat == 9)
            ClearComponentsFlag0(CareerUnitB());
        else
            ClearComponentsFlag1(CareerUnitB());
    }
}

// MenuGroup::Draw while the page is shown, then the focused item once more on top (a dragged
// icon, class 0x407) so it is drawn above the other controls.
// FUNCTION: SH3 0x0041e670
void CPageBarracks::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        if (g_MenuFocus_p3 && IsFocusInside() && g_MenuFocus_p3->IsKindOf(0x407) && m_bDragging)
            g_MenuFocus_p3->Draw(cam);
    }
}

// Inline functions of PageBarracks.h, emitted with the vtables (some folded by /OPT:ICF
// into copies of the torpedo page's TU):
// FUNCTION: SH3 0x0040a690 CPageNetObject::GetInterface (ICF)
// FUNCTION: SH3 0x0040d490 CPageNetObject::`vector deleting destructor' adjustor 4 (ICF)
// FUNCTION: SH3 0x0040d4a0 CPageNetObject::`vector deleting destructor' adjustor 0x24 (ICF)
// FUNCTION: SH3 0x0040d5b0 CPageNetObject::`scalar deleting destructor' (ICF)
// FUNCTION: SH3 0x00412d80 CPageNetObject::OnReceive
// FUNCTION: SH3 0x00412d90 CPageNetObject::GetObjectType
// FUNCTION: SH3 0x00412da0 CPageNetObject::GetID
// FUNCTION: SH3 0x00412db0 CPageNetObject::GetPhysicalDest
// FUNCTION: SH3 0x00412dc0 CPageNetObject::InstantSave
// FUNCTION: SH3 0x00412e00 CPageBarracks::~CPageBarracks (inline, PageBarracks.h)
// FUNCTION: SH3 0x0041e6d0 CPageBarracks::`vector deleting destructor' adjustor 0x108
// FUNCTION: SH3 0x0041e6e0 CPageBarracks::`vector deleting destructor' adjustor 0x10c
// FUNCTION: SH3 0x0041e6f0 CPageBarracks::`vector deleting destructor' adjustor 0x12c

// Recruit generation helpers (used by ShowCrewPage).  ResetFigure burns 31 random numbers
// (sh3.exe does; the results are unused) and clears the figure's patrol count m_nPatrols.
// FUNCTION: SH3 0x0041e700
void ResetFigure(SBarracksFigure* f, int i, int unused)
{
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    f[i].m_nPatrols = 0;
}

// Fills the attributes of recruit figure i: a specialisations (b, c), renown d, experience e,
// m_fHitPoints from the grade table g_crewHp, morale g, fatigue h, m_nVoice = k.
// FUNCTION: SH3 0x0041e760
void InitFigure(SBarracksFigure* f, int i, int a, int b, int c, float d, int e, float unused, float g, float h, int k)
{
    f[i].m_nQuals = a;
    if (f[i].m_nQuals) {
        f[i].m_nQual0 = b;
        f[i].m_nQual1 = c;
    } else {
        f[i].m_nQual0 = -1;
        f[i].m_nQual1 = -1;
    }
    f[i].m_fRenown = d;
    f[i].m_nExp = e;
    ResetFigure(f, i, f[i].m_nGrade);
    f[i].m_fHitPoints = g_crewHp[f[i].m_nGrade];
    f[i].m_fMorale = g;
    f[i].m_fFatigue = h;
    f[i].m_nVoice = k;
}

// Draws a new first name (0..79) for figure i; *time = 0 restarts the caller's loop.
// FUNCTION: SH3 0x0041e7e0
void RandomFigureFrame(SBarracksFigure* f, int* frame, int i, int* time)
{
    *frame = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
    *time = 0;
    f[i].m_nFirstName = *frame;
}

// Re-rolls the frame of a figure whose crew member (first name *frame, surname `last` of the
// mode's table) is already on board.  (name invented)
// FUNCTION: SH3 0x0041e830
void MatchFigureName(SBarracksFigure* f, int last, int* frame, int i, int mode)
{
    switch (mode) {
    case 0:
        for (mode = 0; mode < 13; mode++) {
            SCrewRec* crew = g_crew;
            if (crew[mode].id != -1 && strstr(crew[mode].name, g_CrewFirstNames[*frame])
                && strstr(crew[mode].name, g_CrewSurnamesA[last]))
                RandomFigureFrame(f, frame, i, &mode);
        }
        break;
    case 1:
        for (mode = 13; mode < 121; mode++) {
            SCrewRec* crew = g_crew;
            if (crew[mode].id != -1 && strstr(crew[mode].name, g_CrewFirstNames[*frame])
                && strstr(crew[mode].name, g_CrewSurnamesB[last]))
                RandomFigureFrame(f, frame, i, &mode);
        }
        break;
    case 2:
        for (mode = 13; mode < 121; mode++) {
            SCrewRec* crew = g_crew;
            if (crew[mode].id != -1 && strstr(crew[mode].name, g_CrewFirstNames[*frame])
                && strstr(crew[mode].name, g_CrewSurnamesC[last]))
                RandomFigureFrame(f, frame, i, &mode);
        }
        break;
    }
}

// Picks a surname (0..18) not used by the first n figures and a frame (0..79); with `unique`
// the frame must differ from the other figures' too.  (name invented)
// FUNCTION: SH3 0x0041e9f0
void PickFigureName(SBarracksFigure* f, int* last, int* frame, int n, int unique)
{
    int i = 0;
    int miss = 0;
    for (i = 0; i < n; i++) {
        if (f[i].m_nSurname == *last) {
            *last = (int)(19.0 * (Random32() * 2.3283064365386963e-10));
            if (unique) {
                for (;;) {
                    int v = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
                    *frame = v;
                    for (int j = 0; j < n; j++) {
                        if (f[j].m_nFirstName != v) {
                            f[n].m_nFirstName = v;
                            goto done;
                        }
                    }
                }
            }
            i = 0;
        } else {
            miss++;
            *frame = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
        }
    }
done:
    if ((i == miss) == n)
        *frame = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
    MatchFigureName(f, *last, frame, n, unique);
}

// Picks a free head (nation, head) from the pool (refilled from the head set when empty), a
// helmet / face variant and the random attributes of a new crew member.  (name invented)
// FUNCTION: SH3 0x0041eb40
void PickCrewHead(bool officer, SHeadSet t, SHeadPool* pool, int* first, int* last,
                  int* a, int* face, bool* b, int* c, int* d)
{
    int n = 0;
    int i;
    for (i = 0; i < pool->m_n; i++)
        if (pool->m_nation[i] == -1 && pool->m_head[i] == -1)
            n++;
    if (pool->m_n == n) {
        if (officer)
            FillHeadPool(CareerB()->m_headSets[0], pool);
        else
            FillHeadPool(CareerB()->m_headSets[1], pool);
    }
    int f = (int)(t.m_nNations * (Random32() * 2.3283064365386963e-10));
    *first = f;
    int cnt = t.m_nHeadTga[*first];   // read back through *first
    int l = (int)(cnt * (Random32() * 2.3283064365386963e-10));
    *last = l;
    for (i = 0; i < pool->m_n; i++) {
        if (*first == pool->m_nation[i] && l == pool->m_head[i]) {
            pool->m_nation[i] = -1;
            pool->m_head[i] = -1;
            break;
        }
    }
    if (i == pool->m_n) {
        for (i = 0; i < pool->m_n; i++) {
            if (pool->m_nation[i] != -1 && pool->m_head[i] != -1) {
                *first = pool->m_nation[i];
                *last = pool->m_head[i];
                pool->m_nation[i] = -1;
                pool->m_head[i] = -1;
                break;
            }
        }
    }
    *a = 0;
    *face = (int)(t.m_nTga[0] * (Random32() * 2.3283064365386963e-10));
    *b = (int)(3.0 * (Random32() * 2.3283064365386963e-10)) != 0;
    *c = 0;
    *d = 0;
}
#include "../../Modernization/Ftol.h"   // D13: SH3_FTOL (InitFigure's voice below)
// ---- ShowCrewPage (0x41ed70).  Spelling aids (not original): BK_RND() is the uniform
// [0, 1) draw that RandomInt/RandomFloat compute; ResetFigureInl is ResetFigure (0x41e700)
// written inline (the original expands it in the loops of the first two blocks and calls it
// elsewhere).
#define BK_RND() (Random32() * 2.3283064365386963e-10)
inline float RandomFloatInl(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    float r = (float)((hi - lo) * BK_RND()); return r + lo;
}
inline void ResetFigureInl(SBarracksFigure* f, int i)
{
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    f[i].m_nPatrols = 0;
}

// Generates a new recruit pool: the officers/petty officers (4..7, pool count nOfficers), the
// sailors of the first list (10..19, nA) and of the second list (10..19, nB), each with a
// figure (name, grade, specialisations, face), then fills the pool records.  (name invented)
// FUNCTION: SH3 0x0041ed70
void CPageBarracks::ShowCrewPage()
{
    SBarracksFigure f[32];
    SHeadPool pool;
    int k = 0;
    int i; float fj;
    int n = (int)RandomFloatInl(4.0f, 7.3f);
    g_CrewPools[g_CrewPoolSel].nOfficers = n;
    int last = (int)(26.0 * BK_RND());
    f[0].m_nSurname = last;
    int frame = (int)(80.0 * BK_RND());
    f[0].m_nFirstName = frame;
    MatchFigureName(f, last, &frame, 0, 0);
    BuildHeadPool(&pool, 0);
    PickCrewHead(true, *OfficerHeads(), &pool, &f[0].m_nHead, &f[0].m_nHeadTga, &f[0].m_nBody, &f[0].m_nBodyTga,
                 &f[0].m_bHasHelmet, &f[0].m_nHelmet, &f[0].m_nHelmetTga);
    int g = (int)RandomFloatInl(7.0f, 8.9f);
    f[0].m_nGrade = g;
    f[0].m_nSpecial = (int)(3.0 * BK_RND());
    int full = 0;   // sh3.exe: a bool
    if (g == 8) {
        f[0].m_nQuals = 3;
        f[0].m_nQual0 = (int)(2.5 * BK_RND());
        f[0].m_nQual1 = (int)RandomFloatInl(4.0f, 8.5f);
        f[0].m_fRenown = 500.0f;
        f[0].m_nExp = 500;
        ResetFigure(f, 0, g);
        f[0].m_fHitPoints = g_crewHp[f[0].m_nGrade];
        f[0].m_fMorale = 0.8f;
        f[0].m_fFatigue = 0;
        f[0].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
        f[0].m_nQual2 = (int)RandomFloatInl(4.0f, 8.5f);
        while (f[0].m_nQual2 == f[0].m_nQual1)
            f[0].m_nQual2 = (int)RandomFloatInl(4.0f, 8.5f);
        full = 1;
    } else {
        f[0].m_nQuals = 2;
        f[0].m_nQual0 = (int)(2.5 * BK_RND());
        f[0].m_nQual1 = (int)RandomFloatInl(4.0f, 8.5f);
        f[0].m_fRenown = 400.0f;
        f[0].m_nExp = 400;
        ResetFigure(f, 0, g);
        f[0].m_fHitPoints = g_crewHp[f[0].m_nGrade];
        f[0].m_fMorale = 0.8f;
        f[0].m_fFatigue = 0;
        f[0].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
    }
    for (i = 1; i < n; i++) {
        last = (int)(26.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        int m = full ? n - 1 : n;
        float fk = (float)k;
        if (fk < (float)m * 0.1f + 1.0f)
            f[i].m_nGrade = 7;
        else
            f[i].m_nGrade = 6;
        PickFigureName(f, &last, &frame, i, 0);
        f[i].m_nSurname = last;
        f[i].m_nFirstName = frame;
        PickCrewHead(true, *OfficerHeads(), &pool, &f[i].m_nHead, &f[i].m_nHeadTga, &f[i].m_nBody, &f[i].m_nBodyTga,
                     &f[i].m_bHasHelmet, &f[i].m_nHelmet, &f[i].m_nHelmetTga);
        // (full ? n - 1 : n in the test)
        if ((float)(full ? n - 1 : n) * 0.1f + 1.0f > fk) {
            f[i].m_nGrade = 7;
            f[i].m_nQuals = 2;
            f[i].m_nQual0 = (int)(2.5 * BK_RND());
            f[i].m_nQual1 = (int)RandomFloatInl(4.0f, 8.5f);
            f[i].m_fRenown = 400.0f;
            f[i].m_nExp = 400;
            ResetFigureInl(f, i);
            f[i].m_fHitPoints = g_crewHp[7];
            f[i].m_fMorale = 0.8f;
            f[i].m_fFatigue = 0;
            f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
        } else {
            f[i].m_nGrade = 6;
            int b = i == 4 ? 0 : (int)RandomFloatInl(4.0f, 8.5f);
            f[i].m_nQuals = 1;
            f[i].m_nQual0 = b;
            f[i].m_nQual1 = 0;
            f[i].m_fRenown = 0.0f;
            f[i].m_nExp = 300;
            ResetFigureInl(f, i);
            f[i].m_fHitPoints = g_crewHp[6];
            f[i].m_fMorale = 0.8f;
            f[i].m_fFatigue = 0;
            f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
        }
        f[i].m_nSpecial = (int)(3.0 * BK_RND());
        k++;
    }
    GenerateCrew(n, 0, 2, f, g_CrewFirstNames, g_CrewSurnamesA);

    // The first sailor list.
    int nA = (int)RandomFloatInl(10.0f, 20.0f);
    g_CrewPools[g_CrewPoolSel].nA = nA;
    last = (int)(20.0 * BK_RND());
    f[0].m_nSurname = last;
    frame = (int)(80.0 * BK_RND());
    f[0].m_nFirstName = frame;
    MatchFigureName(f, last, &frame, 0, 1);
    BuildHeadPool(&pool, 1);
    PickCrewHead(false, CareerB()->m_headSets[1], &pool, &f[0].m_nHead, &f[0].m_nHeadTga,
                 &f[0].m_nBody, &f[0].m_nBodyTga, &f[0].m_bHasHelmet, &f[0].m_nHelmet, &f[0].m_nHelmetTga);
    f[0].m_nGrade = 5;
    float fa = RandomFloatInl(1.0f, 9.2f);
    float fb = (float)(8.5 * BK_RND());
    f[0].m_nQuals = (int)BK_RND();
    if (f[0].m_nQuals) {
        f[0].m_nQual0 = (int)fb;
        f[0].m_nQual1 = 0;
    } else {
        f[0].m_nQual0 = -1;
        f[0].m_nQual1 = -1;
    }
    f[0].m_fRenown = 200.0f;
    f[0].m_nExp = 200;
    ResetFigure(f, 0, 5);
    f[0].m_fHitPoints = g_crewHp[f[0].m_nGrade];
    f[0].m_fMorale = 0.7f;
    f[0].m_fFatigue = 0;
    f[0].m_nVoice = (int)fa;
    // (float)nA and (float)nA * 0.05f are loop invariants of the tests below; cl hoists
    // them after the loop guard (the original's fild nA / fstp after `cmp nA, 1; jl`).
    for (int j = 0; j < nA; j++) {
        i = j + 1;
        last = (int)(20.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        fj = (float)j;
        f[i].m_nGrade = fj < (float)nA * 0.05f ? 5
            : (float)nA * 0.25f + 1.0f > fj ? 4
            : 3;
        // sh3.exe's if / else-if chain written as a ternary
        // (same compares in the same order, same stores); with `int full` above gives the
        // original's 4341 bytes.
        PickFigureName(f, &last, &frame, i, 1);
        f[i].m_nSurname = last;
        f[i].m_nFirstName = frame;
        PickCrewHead(false, CareerB()->m_headSets[1], &pool, &f[i].m_nHead, &f[i].m_nHeadTga,
                     &f[i].m_nBody, &f[i].m_nBodyTga, &f[i].m_bHasHelmet, &f[i].m_nHelmet, &f[i].m_nHelmetTga);
        if (fj < (float)nA * 0.05f) {
            f[i].m_nGrade = 5;
            float fa = RandomFloatInl(1.0f, 9.2f);
            float fb = (float)(8.5 * BK_RND());
            f[i].m_nQuals = (int)BK_RND();
            if (f[i].m_nQuals) {
                f[i].m_nQual0 = (int)fb;
                f[i].m_nQual1 = 0;
            } else {
                f[i].m_nQual0 = -1;
                f[i].m_nQual1 = -1;
            }
            f[i].m_fRenown = 200.0f;
            f[i].m_nExp = 200;
            ResetFigureInl(f, i);
            f[i].m_fHitPoints = g_crewHp[5];
            f[i].m_fMorale = 0.7f;
            f[i].m_fFatigue = 0;
            f[i].m_nVoice = (int)fa;
        } else {
            f[i].m_nQuals = 0;
            if ((float)nA * 0.25f + 1.0f > fj) {
                f[i].m_nGrade = 4;
                f[i].m_nQual0 = -1;
                f[i].m_nQual1 = -1;
                f[i].m_fRenown = 150.0f;
                f[i].m_nExp = 150;
                ResetFigureInl(f, i);
                f[i].m_fHitPoints = g_crewHp[4];
                f[i].m_fMorale = 0.7f;
                f[i].m_fFatigue = 0;
                f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
            } else {
                f[i].m_nGrade = 3;
                f[i].m_nQual0 = -1;
                f[i].m_nQual1 = -1;
                f[i].m_fRenown = 0.0f;
                f[i].m_nExp = 100;
                ResetFigureInl(f, i);
                f[i].m_fHitPoints = g_crewHp[3];
                f[i].m_fMorale = 0.7f;
                f[i].m_fFatigue = 0;
                f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
            }
        }
    }
    GenerateCrew(nA, 0x20, 1, f, g_CrewFirstNames, g_CrewSurnamesB);

    // The second sailor list.
    int nB = (int)RandomFloat(10.0f, 20.0f);
    g_CrewPools[g_CrewPoolSel].nB = nB;
    last = (int)RandomFloat(0.0f, 25.0f);
    f[0].m_nSurname = last;
    frame = (int)RandomFloat(0.0f, 80.0f);
    f[0].m_nFirstName = frame;
    MatchFigureName(f, last, &frame, 0, 2);
    BuildHeadPool(&pool, 2);
    PickCrewHead(false, CareerB()->m_headSets[1], &pool, &f[0].m_nHead, &f[0].m_nHeadTga,
                 &f[0].m_nBody, &f[0].m_nBodyTga, &f[0].m_bHasHelmet, &f[0].m_nHelmet, &f[0].m_nHelmetTga);
    f[0].m_nGrade = 1;
    InitFigure(f, 0, 0, 0, 0, 50.0f, 50, 1.0f, 0.6f, 0.0f, SH3_FTOL(RandomFloat(1.0f, 9.2f)));
    // (float)nB * 0.25f: a loop invariant again.
    for (int i = 1; i <= nB; i++) {
        last = (int)(25.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        fj = (float)(i - 1);
        if (fj < (float)nB * 0.25f)
            f[i].m_nGrade = 1;
        else
            f[i].m_nGrade = 0;
        PickFigureName(f, &last, &frame, i, 2);
        f[i].m_nSurname = last;
        f[i].m_nFirstName = frame;
        PickCrewHead(false, CareerB()->m_headSets[1], &pool, &f[i].m_nHead, &f[i].m_nHeadTga,
                     &f[i].m_nBody, &f[i].m_nBodyTga, &f[i].m_bHasHelmet, &f[i].m_nHelmet, &f[i].m_nHelmetTga);
        f[i].m_nQuals = 0;
        if (fj < (float)nB * 0.25f) {
            f[i].m_nGrade = 1;
            f[i].m_nQual0 = -1;
            f[i].m_nQual1 = -1;
            f[i].m_fRenown = 20.0f;
            f[i].m_nExp = 20;
            ResetFigure(f, i, 1);
            f[i].m_fHitPoints = g_crewHp[f[i].m_nGrade];
            f[i].m_fMorale = 0.6f;
            f[i].m_fFatigue = 0;
            f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
        } else {
            f[i].m_nQual0 = -1;
            f[i].m_nQual1 = -1;
            f[i].m_nGrade = 0;
            f[i].m_fRenown = 0.0f;
            f[i].m_nExp = 0;
            ResetFigure(f, i, 0);
            f[i].m_fHitPoints = g_crewHp[f[i].m_nGrade];
            f[i].m_fMorale = 0.6f;
            f[i].m_fFatigue = 0;
            f[i].m_nVoice = (int)RandomFloatInl(1.0f, 9.2f);
        }
    }
    GenerateCrew(nB, 0x3e, 0, f, g_CrewFirstNames, g_CrewSurnamesC);
}
#undef BK_RND

// Gives the page its network ID (if it has none yet) in the default ID manager.
// FUNCTION: SH3 0x0041fe70
void CPageNetObject::Register()
{
    SetFlags(0x104);
    if (m_id.IsNil()) {
        unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld(0);
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
        MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    }
}

// The page constructor: creates and lays out every control of the page (unless the menus come
// from the menu ini, g_bMenusFromIni), builds the per-campaign-mode position tables and initialises
// the members.  Body complete (every call, string, constant and member store transcribed in
// order from the disassembly); not compared in detail yet.
// PB_COMP (spelling aid, not original): the eleven frames of a compartment bitmap, frame k at
// v0 = k * n / 1024 (the original has eleven explicit calls).
#define PB_COMP(item, file, n, u, u1, v1)     item->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, u, 0, u1, v1);     item->SetBitmapChecked(1, file, 1, 5, 0xfffffffe, u, 1 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(2, file, 1, 5, 0xfffffffe, u, 2 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(3, file, 1, 5, 0xfffffffe, u, 3 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(4, file, 1, 5, 0xfffffffe, u, 4 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(5, file, 1, 5, 0xfffffffe, u, 5 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(6, file, 1, 5, 0xfffffffe, u, 6 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(7, file, 1, 5, 0xfffffffe, u, 7 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(8, file, 1, 5, 0xfffffffe, u, 8 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(9, file, 1, 5, 0xfffffffe, u, 9 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(10, file, 1, 5, 0xfffffffe, u, 10 * n / 1024.0f, u1, v1)
// FUNCTION: SH3 0x0041fee0
CPageBarracks::CPageBarracks(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x67000000)
{
    int i, j;
    m_escPage = 0x4000000;
    m_closeOnFadeOut = true;
    m_fLastDay = 0;
    m_fLastTime = 0;
    m_nPendingWatch = 0;
    m_nWounded = 0;
    m_nLost = 0;
    m_bRedrawAll = true;
    m_pPlayerShip = 0; STAB_DO(m_nLastTorpHits = 0)   // SH3A-45: never initialised (a negative heap value gave one morale jump)
    m_fViewX = 545.0f;
    m_fViewY = 280.0f;
    g_crewLostCount = 0;
    g_crewWoundedCount = 0;
    m_nLastWounded = 0;
    m_nLastLost = 0;
    m_nDragSlot = -1;
    m_bQuartersMedic[0] = true;
    m_bQuartersMedic[1] = false;
    for (i = 0; i < 12; i++) {
        m_fCompDamage[i] = 0.0f;
        m_fCompFlooding[i] = 0.0f;
    }
    m_nCheckedCat = -1;
    m_nSelSeaman = -1;
    m_nSelPoolSeaman = -1;
    m_nSelPetty = -1;
    m_nSelPoolPetty = -1;
    m_nSelPoolOfficer = -1;
    m_nSelOfficer = -1;
    m_nOfficerHireBalance = 0;
    m_fCrewUpdateTime = 100.0f;
    m_nLastSunk = 0;
    {
        // The first crew index per group is a running sum (sizes table invented).
        int sizes[9] = { 15, 2, 3, 10, 10, 14, 16, 16, 8 };
        int* first = &m_nCatFirst0;
        first[0] = 0;
        for (i = 1; i < 10; i++)
            first[i] = first[i - 1] + sizes[i - 1];
        // m_nCatFirst0 .. m_nCatFirst3, m_nCatFirst4[0..4], m_nCatFirst11
    }
    m_unused_13d8 = 0;
    m_nPoolTab = 0;
    m_bDragging = false;
    m_bDraggingOfficer = false;
    m_nPoolScroll[2] = 0;
    m_nPoolScroll[1] = 0;
    m_nPoolScroll[0] = 0;
    {
        // crew category boxes per campaign mode: x, y, w, h [mode][cat]
        float x[4][12] = {
            {504.0f, 604.0f, 478.0f, 280.0f, 181.0f, 857.0f, 686.0f, 379.0f, -1.0f, 628.0f, 351.0f, 55.0f},
            {504.0f, 640.0f, 514.0f, 284.0f, 171.0f, 857.0f, 722.0f, 399.0f, 56.0f, 628.0f, 351.0f, 55.0f},
            {504.0f, 659.0f, 543.0f, 281.0f, 170.0f, 857.0f, 722.0f, 394.0f, 55.0f, 628.0f, 351.0f, 55.0f},
            {504.0f, 640.0f, 514.0f, 193.0f, 58.0f, 857.0f, 722.0f, 328.0f, 56.0f, 628.0f, 351.0f, 55.0f}};
        float y[4][12] = {
            {694.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, -1.0f, 658.0f, 658.0f, 724.0f},
            {694.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 658.0f, 658.0f, 724.0f},
            {694.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 658.0f, 658.0f, 724.0f},
            {694.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, -1.0f, 658.0f, 658.0f, 724.0f}};
        float w[4][12] = {
            {122.0f, 80.0f, 124.0f, 97.0f, 97.0f, 133.0f, 169.0f, 97.0f, -1.0f, 76.0f, 54.0f, 275.0f},
            {122.0f, 80.0f, 124.0f, 113.0f, 111.0f, 133.0f, 133.0f, 113.0f, 113.0f, 76.0f, 90.0f, 275.0f},
            {122.0f, 61.0f, 114.0f, 111.0f, 109.0f, 133.0f, 133.0f, 147.0f, 113.0f, 70.0f, 90.0f, 275.0f},
            {122.0f, 80.0f, 124.0f, 133.0f, 133.0f, 133.0f, 133.0f, 184.0f, -1.0f, 76.0f, 54.0f, 275.0f}};
        float h[4][12] = {
            {52.0f, 103.0f, 103.0f, 103.0f, 103.0f, 103.0f, 103.0f, 103.0f, -1.0f, 52.0f, 52.0f, 52.0f},
            {52.0f, 103.0f, 103.0f, 103.0f, 103.0f, 154.0f, 154.0f, 103.0f, 103.0f, 52.0f, 52.0f, 52.0f},
            {52.0f, 103.0f, 103.0f, 103.0f, 103.0f, 154.0f, 154.0f, 103.0f, 103.0f, 52.0f, 52.0f, 52.0f},
            {52.0f, 103.0f, 103.0f, 103.0f, 103.0f, 154.0f, 154.0f, 103.0f, 103.0f, 52.0f, 52.0f, 52.0f}};
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 12; j++) {
                m_fCatBoxW[i * 12 + j] = w[i][j];
                m_fCatBoxH[i * 12 + j] = h[i][j];
                m_fCatBoxX[i * 12 + j] = x[i][j];
                m_fCatBoxY[i * 12 + j] = y[i][j];
            }
        }
    }
    {
        // officer icons per campaign mode: x, y [mode][slot]
        float x[4][13] = {
            {504.0f, -1.0f, 477.0f, 517.0f, 557.0f, 279.0f, 180.0f, 859.0f, 688.0f, 378.0f, -1.0f, 55.0f, -1.0f},
            {504.0f, -1.0f, 513.0f, 553.0f, 593.0f, 283.0f, 170.0f, 859.0f, 724.0f, 398.0f, 55.0f, 55.0f, -1.0f},
            {504.0f, -1.0f, 541.0f, 577.0f, 613.0f, 281.0f, 170.0f, 859.0f, 724.0f, 394.0f, 55.0f, 55.0f, -1.0f},
            {504.0f, -1.0f, 513.0f, 553.0f, 593.0f, 195.0f, 60.0f, 859.0f, 724.0f, 327.0f, -1.0f, 55.0f, -1.0f}};
        float y[4][13] = {
            {698.0f, -1.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, -1.0f, 728.0f, -1.0f},
            {698.0f, -1.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 728.0f, -1.0f},
            {694.0f, -1.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 728.0f, -1.0f},
            {698.0f, -1.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, 425.0f, -1.0f, 728.0f, -1.0f}};
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 13; j++) {
                m_fPostBoxW[i * 13 + j] = 40.0f;
                m_fPostBoxH[i * 13 + j] = 42.0f;
                m_fPostBoxX[i * 13 + j] = x[i][j] + 7.0f;
                m_fPostBoxY[i * 13 + j] = y[i][j] - 8.0f;
            }
        }
    }
    if (!g_bMenusFromIni) {
        char sea[256];
        char deco[256];
        char buf[256];
        m_pHealthStatus = new MenuStatBmpArray(this, NULL, 0x27800001, 2, false, 0, 0xd, false, false, 0, 0, 0, true, false);
        m_pHealthStatus->MoveTo(m_fViewX + 57.0f, m_fViewY, 256.0f, 256.0f, 0);
        for (i = 0; i < 2; i++) {
            sprintf(buf, "DATA/Menu/Data/CBS03_%d.tga", i);
            m_pHealthStatus->SetBitmapChecked(i, buf, 1, 9, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
        m_pHealthStatus->m_state = 0;
        m_pEmblem = new MenuStatBmpArray(this, NULL, 0x67000024, 1, false, 0, 0xd, false, false, 0, 0, 0, true, false);
        m_pEmblem->MoveTo(500.0f, 500.0f, 10.0f, 10.0f, 0);
        m_pSelFrame = new MenuStaticBmp(this, NULL, 0x67000020);
        m_pSelFrame->SetBitmap(0, "data\\menu\\gui\\layout\\tsel.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_pSelFrame->m_state = 0;
        m_pSelFrame->m_frame = 4;
        m_pBackButton = new MenuStatBmpArray(this, NULL, 0x27a90001, 1, false, 1, 0, true, true, 0, 0, 0, true, false);
        m_pBackButton->MoveTo(950.0f, 81.0f, 40.0f, 41.0f, 0);
        sprintf(buf, "DATA/Menu/Data/butoane.tga");
        ((MenuStatBmpArray*)m_pBackButton)->SetBitmapChecked(0, buf, 1, 9, 0xfffffffe, 0.3203125f, 0, 0.3125f, 0.640625f);
        int n = g_CrewPools[g_CrewPoolSel].nOfficers;
        int row = 0;
        int col = 0;
        m_nOfficers = 3;
        m_nPoolOfficers = 0x13;
        // Slot positions of the three compartment rows: x = 165 + 74 * column, y = 250 / 205 / 160.
        // Written as loops: cl unrolls them and keeps the stores in iteration order (x, y per slot
        // scheduled as the original: m_fPoolIconX[2], [3], [1], [0] ...); explicit stores are reordered.
        for (i = 0; i < 4; i++) {
            m_fPoolIconX[0 + i] = 165.0f + i * 74.0f;
            m_fPoolIconY[0 + i] = 250.0f;
        }
        for (i = 0; i < 4; i++) {
            m_fPoolIconX[4 + i] = 165.0f + i * 74.0f;
            m_fPoolIconY[4 + i] = 205.0f;
        }
        for (i = 0; i < 4; i++) {
            m_fPoolIconX[8 + i] = 165.0f + i * 74.0f;
            m_fPoolIconY[8 + i] = 160.0f;
        }

        for (i = 12; i < 32; i++) {
            m_fPoolIconX[i] = -1.0f;
            m_fPoolIconY[i] = -1.0f;
        }
        for (i = 0; i < 32; i++) {
            int left, right, up, down;
            m_pPoolOfficerIcons[i] = new MenuStatBmpArray(this, NULL, 0x24050002 + i, 6, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_pPoolOfficerIcons[i]->MoveTo(m_fPoolIconX[i], m_fPoolIconY[i], 32.0f, 40.0f, 0);
            m_pPoolOfficerIcons[i]->m_frame = 0;
            m_pPoolOfficerIcons[i]->m_current = i < n ? 0 : -1;
            m_pPoolOfficerIcons[i]->m_state = 0;
            left = col == 0 ? 0 : 0x2404ffff + i;
            right = col == 1 ? 0 : 0x24050005 + i;
            up = row == 0 ? 0x24050004 + i : 0x24050001 + i;
            down = row == 2 ? 0x24050000 + i : 0x24050003 + i;
            m_pPoolOfficerIcons[i]->SetNavigation(left, right, up, down);
            row++;
            if (row == 3 || row == 6 || row == 9 || row == 12 || row == 15)
                col++;
        }
        for (i = 0; i < 12; i++) {
            sprintf(buf, "DATA/Menu/Data/grade.tga");
            m_pPoolEntryMarks[i] = new MenuStatBmpArray(this, NULL, 0x27100001 + i, 3, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_pPoolEntryMarks[i]->MoveTo(m_fPoolIconX[i] + 32.0f, m_fPoolIconY[i] - 8.0f, 12.0f, 32.0f, 0);
            m_pPoolEntryMarks[i]->m_frame = 0;
            m_pPoolEntryMarks[i]->m_current = 1;
            for (j = 0; j < 3; j++) {
                sprintf(buf, "DATA/Menu/Data/grade.tga");
                m_pPoolEntryMarks[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.09375f, 0, 0.09375f, 1.0f);
            }
            sprintf(buf, "DATA/Menu/Data/QSmall.tga");
            m_pPoolSpecIcons[i] = new MenuStatBmpArray(this, NULL, 0x27400001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_pPoolSpecIcons[i]->MoveTo(m_fPoolIconX[i] + 20.0f, m_fPoolIconY[i] - 24.0f, 15.0f, 16.0f, 0);
            m_pPoolSpecIcons[i]->m_frame = 0;
            m_pPoolSpecIcons[i]->m_current = 1;
            for (j = 0; j < 9; j++)
                m_pPoolSpecIcons[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0625f, 0, 0.0625f, 1.0f);
            m_pPoolCrewIcons[i] = new MenuStatBmpArray(this, NULL, 0x27300001 + i, 4, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_pPoolCrewIcons[i]->MoveTo(m_fPoolIconX[i] + 10.0f, m_fPoolIconY[i], 16.0f, 40.0f, 0);
            m_pPoolCrewIcons[i]->m_frame = 0;
            for (j = 0; j < 4; j++) {
                sprintf(sea, "DATA/Menu/Data/petsea01.tga");
                m_pPoolCrewIcons[i]->SetBitmapChecked(j, sea, 1, 5, 0xfffffffe, (float)j * 0.0703125f, 0, 0.0625f, 0.625f);
            }
            m_pPoolEntryMarks[12 + i] = (MenuStatBmpArray*)new CMenuProgressBar(this, NULL, 0x67000066 + i,
                0.0f, 0.14509805f, 0.36078432f, 0.0f, 0.45882353f, 0.75686276f, 1.0f, false, false,
                MenuStr(0x249), 0.0f, 0.0f, 0.0f, 1);
            m_pPoolEntryMarks[12 + i]->MoveTo(m_fPoolIconX[i] - 17.0f, m_fPoolIconY[i], 8.0f, 39.0f, 0);
            m_pPoolEntryMarks[24 + i] = (MenuStatBmpArray*)new CMenuProgressBar(this, NULL, 0x67000096 + i,
                1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, false, false,
                MenuStr(0x24a), 0.0f, 0.0f, 0.0f, 1);
            m_pPoolEntryMarks[24 + i]->MoveTo(m_fPoolIconX[i] - 11.0f, m_fPoolIconY[i], 8.0f, 39.0f, 0);
        }
        m_nPoolScrollMax = (n - 12) / 3 + 1;
        m_pPoolSlider = new MenuSlider(this, NULL, 0x67000006, 1, m_nPoolScrollMax, m_nPoolScrollMax, true);
        m_pPoolSlider->SetKnobBitmap(1, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetKnobBitmap(0, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetKnobBitmap(2, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetKnobBitmap(3, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetBarBitmap(1, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetBarBitmap(0, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetBarBitmap(2, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->SetBarBitmap(3, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_pPoolSlider->MoveTo(457.0f, 218.0f, 16.0f, 68.0f, 0);
        m_nSliderRange = m_nPoolScrollMax;
        m_pPoolPageUp = (MenuSlider*)CreateMenuBitmapButton(this, 0x67000004, "1");
        m_pPoolPageUp->MoveTo(457.0f, 250.0f, 16.0f, 32.0f, 0);
        m_pPoolPageDown = (MenuSlider*)CreateMenuBitmapButton(this, 0x67000005, "2");
        m_pPoolPageDown->MoveTo(457.0f, 150.0f, 16.0f, 32.0f, 0);
        m_pPoolSlider->m_state = 1;
        m_pPoolPageUp->m_state = 1;
        m_pPoolPageDown->m_state = 1;
        m_pOkButton = CreateMenuButtonB(this, 0x67000416, 0x3c);
        m_pOkButton->MoveTo(50.0f, 730.0f, 120.0f, 32.0f, 0);
        m_pRenownItems[2] = CreateMenuButtonB(this, 0x6700001b, 0x57);
        m_pRenownItems[2]->MoveTo(363.0f, 86.0f, 115.0f, 82.0f, 0);
        ((MenuButton*)m_pRenownItems[2])->SetPartBitmap(1, "DATA/Menu/Data/ok.tga", 1, 9, 0.00390625f, 0.00390625f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_pRenownItems[2])->SetPartBitmap(3, "DATA/Menu/Data/ok.tga", 1, 9, 0.45703125f, 0.00390625f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_pRenownItems[2])->SetPartBitmap(2, "DATA/Menu/Data/ok.tga", 1, 9, 0.00390625f, 0.328125f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_pRenownItems[2])->m_sounds[1] = 0xff;
        ((MenuButton*)m_pRenownItems[2])->m_sounds[3] = 0xff8800ff;
        m_pRenownItems[2]->m_format = 9;
        m_pRenownItems[2]->m_state = 0;
        ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[0] = 2;
        ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[1] = 2;
        ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[2] = 2;
        ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[3] = 2;
        {
            float ty[3] = {250.0f, 200.0f, 150.0f};
            for (i = 0; i < 3; i++) {
                m_pPoolTabs[i] = CreateMenuRadioRow(this, 0x67000001 + i, i + 0x52, 0x750100e0, "back.tga", i);
                m_pPoolTabs[i]->MoveTo(10.0f, ty[i], 128.0f, 21.0f, 0);
                m_pPoolTabs[i]->m_resetOnUnfocus = 0;
            }
        }
        m_pPoolTabs[0]->Check();
        LinkMenuItemsH(3, true, m_pPoolTabs[0], m_pPoolTabs[1], m_pPoolTabs[2]);
        m_pPoolList = new MenuStatBmpArray(this, NULL, 0x27050001, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pPoolList->MoveTo(157.0f, 286.0f, 266.0f, 145.0f, 0);
        sprintf(buf, "DATA/Menu/Data/back.tga");
        m_pPoolList->SetBitmapChecked(0, buf, 0, 2, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_pPoolList->m_current = 0;
        m_pPoolList->m_state = 1;
        {
            float pos[5][2] = {
                {m_fViewX + 190.0f, m_fViewY - 129.0f}, {-1.0f, -1.0f}, {m_fViewX + 190.0f, m_fViewY - 108.0f},
                {m_fViewX + 313.0f, m_fViewY - 178.0f}, {m_fViewX + 313.0f, m_fViewY - 151.0f}};
            for (i = 0; i < 5; i++) {
                m_pCrewCaptions[i] = CreateMenuTextA(this, 0x67000007 + i, i + 0xe6);
                m_pCrewCaptions[i]->MoveTo(pos[i][0], pos[i][1], 150.0f, 20.0f, 0);
                ColorToQuat(0xff, *(Quat*)m_pCrewCaptions[i]->m_tint, true);
                m_pCrewCaptions[i]->m_state = 0;
            }
        }
        m_pCrewCaptions[1]->m_state = 0;
        for (i = 0; i < 3; i++) {
            m_pSpecTexts[i] = CreateMenuTextC(this, 0x6700000c + i, "");
            m_pSpecTexts[i]->MoveTo(m_fViewX + 213.0f, m_fViewY - 155.0f - (float)(i * 20), 180.0f, 20.0f, 0);
            ColorToQuat(0xff, *(Quat*)m_pSpecTexts[i]->m_tint, true);
            m_pSpecIcons[i] = new MenuStatBmpArray(this, NULL, 0x27060001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_pSpecIcons[i]->MoveTo(m_fViewX + 190.0f, m_fViewY - 151.0f - (float)(i * 20), 22.0f, 22.0f, 0);
            char big[256];
            sprintf(big, "DATA/Menu/Data/QBig.tga");
            for (j = 0; j < 9; j++)
                m_pSpecIcons[i]->SetBitmapChecked(j, big, 1, 9, 0xfffffffe, (float)j * 0.0859375f, 0, 0.0859375f, 0.6875f);
            m_pSpecIcons[i]->m_current = i;
            m_pSpecIcons[i]->m_state = 0;
        }
        {
            sprintf(deco, "DATA/Menu/Data/Deco00.tga");
            for (i = 0; i < 9; i++) {
                m_pQualIcons[i] = (MenuControl*)new MenuStatBmpArray(this, NULL, 0x67000012 + i, 2, false, 1, 0, false, true, 0, 0, 0, true, false);
                for (j = 0; j < 2; j++) {
                    float u, w;
                    if (i == 6) w = 0.125f; else w = 0.0625f;
                    if (i < 7) u = (float)i * 0.0625f; else u = (float)(i + 1) * 0.0625f;

                    m_pQualIcons[i]->SetBitmapChecked(j, deco, 1, 9, 0xfffffffe, u, (float)j * 0.5f, w, 0.5f);
                }
                ((MenuStatBmpArray*)m_pQualIcons[i])->m_current = 1;
                m_fQualIconX[i] = (float)(i * 32) + m_fViewX + 154.0f;
                if (i == 4 || i == 5)
                    m_fQualIconX[i] = m_fQualIconX[3];
                else if (i == 6)
                    m_fQualIconX[6] = m_fViewX + 282.0f;
                else if (i > 6)
                    m_fQualIconX[i] = (float)(i * 32 - 32) + m_fViewX + 154.0f;
                m_fQualIconY[i] = m_fViewY - 49.0f;
                m_pQualIcons[i]->m_state = 0;
                m_pQualIcons[i]->MoveTo(m_fQualIconX[i], m_fQualIconY[i], (float)(i == 6 ? 64 : 32), 32.0f, 0);
            }
        }
        m_pNameText = CreateMenuTextA(this, 0x67000031, -1);
        m_pNameText->MoveTo(m_fViewX, m_fViewY - 175.0f, 175.0f, 20.0f, 0);
        m_pNameText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pNameText->m_tint, true);
        m_pGradeText = CreateMenuTextA4(this, 0x67000032, -1);
        m_pGradeText->MoveTo(m_fViewX, m_fViewY - 153.0f, 175.0f, 20.0f, 0);
        m_pGradeText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pGradeText->m_tint, true);
        m_pExpText = CreateMenuTextA4(this, 0x67000030, -1);
        m_pExpText->MoveTo(m_fViewX + 373.0f, m_fViewY - 153.0f, 50.0f, 20.0f, 0);
        m_pExpText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pExpText->m_tint, true);
        m_pPatrolsText = CreateMenuTextA4(this, 0x67000034, -1);
        m_pPatrolsText->MoveTo(m_fViewX + 373.0f, m_fViewY - 179.0f, 50.0f, 20.0f, 0);
        m_pPatrolsText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pPatrolsText->m_tint, true);
        m_pCrewExtraText = CreateMenuTextA4(this, 0x67000033, -1);
        m_pCrewExtraText->MoveTo(m_fViewX + 260.0f, m_fViewY - 109.0f, 154.0f, 20.0f, 0);
        m_pCrewExtraText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pCrewExtraText->m_tint, true);
        m_pPortrait = new MenuStatBmpArray(this, NULL, 0x27070001, 0x4d, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pPortrait->MoveTo(m_fViewX + 16.0f, m_fViewY - 46.0f, 64.0f, 80.0f, 0);
        ((MenuStatBmpArray*)m_pPortrait)->m_current = 0;
        m_pPortrait->m_state = 0;
        m_pOfficerGradeBadge = new MenuStatBmpArray(this, NULL, 0x27080001, 5, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pOfficerGradeBadge->MoveTo(m_fViewX + 84.0f, m_fViewY - 93.0f, 12.0f, 32.0f, 0);
        sprintf(buf, "DATA/Menu/Data/grade.tga");
        for (j = 0; j < 5; j++)
            m_pOfficerGradeBadge->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.09375f, 0, 0.09375f, 1.0f);
        m_pOfficerGradeBadge->m_current = 0;
        m_pOfficerGradeBadge->m_state = 0;
        m_pCrewFigure = new MenuStatBmpArray(this, NULL, 0x27500001, 2, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pCrewFigure->MoveTo(m_fViewX + 16.0f, m_fViewY - 46.0f, 32.0f, 128.0f, 0);
        m_pCrewFigure->m_current = 0;
        m_pCrewFigure->m_state = 0;
        sprintf(buf, "DATA/Menu/Data/petsea00.tga");
        for (j = 0; j < 2; j++)
            m_pCrewFigure->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.5f, 0, 0.5f, 1.0f);
        m_pCrewGradeBadge = new MenuStatBmpArray(this, NULL, 0x27550001, 6, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pCrewGradeBadge->MoveTo(m_fViewX + 40.0f, m_fViewY - 93.0f, 15.0f, 32.0f, 0);
        sprintf(buf, "DATA/Menu/Data/grade.tga");
        for (j = 0; j < 3; j++)
            m_pCrewGradeBadge->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.09375f + 0.28125f, 0, 0.09375f, 1.0f);
        for (j = 0; j < 3; j++)
            m_pCrewGradeBadge->SetBitmapChecked(j + 3, buf, 1, 9, 0xfffffffe, (float)j * 0.1171875f + 0.5625f, 0, 0.1171875f, 1.0f);
        m_pCrewGradeBadge->m_current = 0;
        m_pCrewGradeBadge->m_state = 0;
        m_pMoraleBar = new CMenuProgressBar(this, NULL, 0x67000073,
            0.0f, 0.14509805f, 0.36078432f, 0.0f, 0.45882353f, 0.75686276f, 1.0f, false, false,
            MenuStr(0x249), 0.0f, 0.45882353f, 0.75686276f, 1);
        m_pMoraleBar->MoveTo(m_fViewX, m_fViewY - 46.0f, 8.0f, 80.0f, 0);
        m_pMoraleBar->m_state = 0;
        m_pFatigueBar = new CMenuProgressBar(this, NULL, 0x670000a3,
            1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, false, false,
            MenuStr(0x24a), 0.0f, 0.0f, 0.0f, 1);
        m_pFatigueBar->MoveTo(m_fViewX + 6.0f, m_fViewY - 46.0f, 8.0f, 80.0f, 0);
        m_pFatigueBar->m_state = 0;
        int i; for (i = 0; i < 13; i++) {  // a new i up to the end of this block
            m_pOfficerRestMarks[i] = new MenuStaticBmp(this, NULL, 0x67000110 + i);
            m_pOfficerRestMarks[i]->SetBitmap(0, "data\\menu\\data\\crew_sign.tga", 1, 5, 0xfffffffe, 0, 0, 0.75f, 0.625f);
            m_pOfficerRestMarks[i]->m_state = 0;
            m_pOfficerRestMarks[i]->MoveTo(m_fPostBoxX[13 + i] + 32.0f - 6.0f, m_fPostBoxY[13 + i], 6.0f, 20.0f, 0);
            m_pOfficerIcons[i] = new MenuStatBmpArray(this, NULL, 0x26550001 + i, 7, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_pOfficerIcons[i]->MoveTo(m_fPostBoxX[13 + i], m_fPostBoxY[13 + i], 32.0f, 40.0f, 0);
            m_pOfficerIcons[i]->m_frame = 0;
            m_pOfficerIcons[i]->m_current = -1;
            m_pOfficerIcons[i]->m_state = 0;
        }
        for (i = 0; i < 108; i++) {
            sprintf(buf, "DATA/Menu/Data/QSmall.tga");
            m_pSlotSpecIcons[i] = new MenuStatBmpArray(this, NULL, 0x27600001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_pSlotSpecIcons[i]->m_frame = 0;
            m_pSlotSpecIcons[i]->m_state = 0;
            m_pSlotSpecIcons[i]->m_current = -1;
            for (j = 0; j < 9; j++)
                m_pSlotSpecIcons[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0625f, 0, 0.0625f, 1.0f);
            m_pSlotRestMarks[i] = (MenuStatBmpArray*)new MenuStaticBmp(this, NULL, 0x67000210 + i);
            m_pSlotRestMarks[i]->SetBitmap(0, "data\\menu\\data\\crew_sign.tga", 1, 5, 0xfffffffe, 0, 0, 0.75f, 0.625f);
            m_pSlotRestMarks[i]->m_state = 0;
            sprintf(buf, "DATA/Menu/Data/petsea01.tga");
            m_pSlotFigures[i] = new MenuStatBmpArray(this, NULL, 0x27700001 + i, 13, true, 1, 0, true, true, 2, 0, 0, true, false);
            m_pSlotFigures[i]->m_frame = 0;
            m_pSlotFigures[i]->m_state = 0;
            for (j = 0; j < 13; j++)
                m_pSlotFigures[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0703125f, 0, 0.0625f, 0.625f);
        }
        m_pSlotFigures[0]->MoveTo(m_fCatBoxX[12], m_fCatBoxY[12], 16.0f, 40.0f, 0);
        m_pHammer = new MenuStatBmpArray(this, NULL, 0x67000325, 1, false, 1, 0, false, true, 0, 0, 0, true, false);
        m_pHammer->SetBitmapChecked(0, "data\\menu\\data\\ciocan.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_pHammer->m_state = 1;
        m_pHammer->MoveTo(291.0f, 676.0f, 32.0f, 64.0f, 0);
        m_pHammer->m_angle = -0.69813168f;
        m_pHammer->m_frame = 5;
        m_pAssignedToLabel = CreateMenuTextA(this, 0x67000326, 0x2b2);
        m_pAssignedToLabel->MoveTo(55.0f, 671.0f, 117.0f, 19.0f, 0);
        ColorToQuat(0x333333ff, *(Quat*)m_pAssignedToLabel->m_tint, true);
        m_pTitle = CreateMenuTextA(this, 0x67000328, -1);
        m_pTitle->MoveTo(55.0f, 652.0f, 300.0f, 19.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_pTitle->m_tint, true);
        m_pTitle->m_text = m_szTitle;
        m_szTitle[0] = 0;
        m_pBoatText = CreateMenuTextID(this, 0x6700000f, 0x50);
        m_pBoatText->MoveTo(156.0f, 712.0f, 181.0f, 25.0f, 0);
        m_pBoatText->m_format = 4;
        ColorToQuat(0xff, *(Quat*)m_pBoatText->m_tint, true);
        m_pBoatText->m_text = m_szBoat;
        m_pCrewTotals = CreateMenuTextA(this, 0x67000010, 0x51);
        m_pCrewTotals->MoveTo(156.0f, 670.0f, 190.0f, 140.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_pCrewTotals->m_tint, true);
        m_pMinMaxLabel = CreateMenuTextA(this, 0x6700001c, 0x59);
        m_pMinMaxLabel->MoveTo(257.0f, 694.0f, 108.0f, 25.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_pMinMaxLabel->m_tint, true);
        m_szCrewTotals[0] = 0;
        m_pCrewTotals->m_text = m_szCrewTotals;
        m_pRenownItems[0] = CreateMenuTextA13(this, 0x6700001d, 0x55);
        m_pRenownItems[0]->MoveTo(567.0f, 68.0f, 185.0f, 62.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_pRenownItems[0]->m_tint, true);
        m_pRenownItems[1] = CreateMenuTextA13(this, 0x6700001e, 0x56);
        m_pRenownItems[1]->MoveTo(760.0f, 68.0f, 75.0f, 62.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_pRenownItems[1]->m_tint, true);
        m_szPlayerRenown[0] = 0;
        m_pRenownItems[1]->m_text = m_szPlayerRenown;
        {
            float xa[8] = {603.0f, 487.0f, 289.0f, 228.0f, 776.0f, 657.0f, 378.0f, 168.0f};
            float xb[8] = {628.0f, 577.0f, 350.0f, 262.0f, 845.0f, 740.0f, 459.0f, 202.0f};
            for (i = 0; i < 8; i++) {
                m_pPumpTimeTexts[i] = CreateMenuTextC(this, 0x67000349 + i, "");
                m_pPumpTimeTexts[i]->MenuText::SetTextEx("", g_pMenuFonts->GetFont(15), 0);
                m_pPumpTimeTexts[i]->MoveTo(xa[i], 522.0f, 24.0f, 12.0f, 0);
                m_pPumpTimeTexts[i]->m_state = 0;
                ColorToQuat(0xffffffff, *(Quat*)m_pPumpTimeTexts[i]->m_tint, true);
                m_pPumpTimeTexts[i]->m_text = m_szPumpTime[i];
                m_pPumpTimeIcons[i] = new MenuStaticBmp(this, NULL, 0x67000369 + i);
                m_pPumpTimeIcons[i]->SetBitmap(0, "data\\menu\\data\\icons.tga", 1, 5, 0xfffffffe, 0, 0, 0.375f, 1.0f);
                m_pPumpTimeIcons[i]->m_state = 0;
                m_pPumpTimeIcons[i]->MoveTo(xa[i], 543.0f, 24.0f, 32.0f, 0);
                m_pSinkTimeTexts[i] = CreateMenuTextC(this, 0x67000359 + i, "");
                m_pSinkTimeTexts[i]->MenuText::SetTextEx("", g_pMenuFonts->GetFont(15), 0);
                m_pSinkTimeTexts[i]->MoveTo(xb[i], 522.0f, 24.0f, 12.0f, 0);
                m_pSinkTimeTexts[i]->m_state = 0;
                ColorToQuat(0xffffffff, *(Quat*)m_pSinkTimeTexts[i]->m_tint, true);
                m_pSinkTimeTexts[i]->m_text = m_szSinkTime[i];
                m_pSinkTimeIcons[i] = new MenuStaticBmp(this, NULL, 0x67000379 + i);
                m_pSinkTimeIcons[i]->SetBitmap(0, "data\\menu\\data\\icons.tga", 1, 5, 0xfffffffe, 0.375f, 0, 0.375f, 1.0f);
                m_pSinkTimeIcons[i]->m_state = 0;
                m_pSinkTimeIcons[i]->MoveTo(xb[i], 543.0f, 24.0f, 32.0f, 0);
            }
        }
        {
            // the compartment bitmaps of the damage view (pixel coordinates in comp-2.tga, 1024 wide)
            float u1[8] = {49 / 1024.0f, 117 / 1024.0f, 88 / 1024.0f, 59 / 1024.0f, 117 / 1024.0f, 117 / 1024.0f, 108 / 1024.0f, 98 / 1024.0f};
            float x[8] = {602.0f, 484.0f, 286.0f, 226.0f, 770.0f, 652.0f, 375.0f, 127.0f};
            float y[8] = {562.0f, 562.0f, 562.0f, 561.0f, 562.0f, 562.0f, 562.0f, 570.0f};
            float w[8] = {49.0f, 117.0f, 88.0f, 59.0f, 117.0f, 117.0f, 108.0f, 98.0f};
            int i; for (i = 0; i < 8; i++) {
                m_pDamageGauges[11 + i] = new MenuStatBmpArray(this, NULL, 0x27a70001 + i, 1, false, 1, 0, false, true, 0, 0, 0, true, false);
                m_pDamageGauges[11 + i]->SetBitmapChecked(0, "data\\menu\\data\\damage\\comp-2.tga", 1, 5, 0xfffffffe,
                                                 (float)i * (117 / 1024.0f), 0, u1[i], 536 / 1024.0f);
                m_pDamageGauges[11 + i]->m_frame = 2;
                m_pDamageGauges[11 + i]->MoveTo(x[i], y[i], w[i], 67.0f, 0);
                m_pDamageGauges[11 + i]->m_focusable = 1;
                m_pDamageGauges[11 + i]->m_state = 0;
            }
        }
        {
            float u0[44] = {0, 29.0f, 3 / 1024.0f, 14 / 1024.0f, 33 / 1024.0f, 40 / 1024.0f, 54 / 1024.0f, 61 / 1024.0f, 70 / 1024.0f, 174 / 1024.0f, 259 / 1024.0f, 344 / 1024.0f, 374 / 1024.0f, 404 / 1024.0f, 431 / 1024.0f, 491 / 1024.0f, 535 / 1024.0f, 651 / 1024.0f, 779 / 1024.0f, 832 / 1024.0f, 853 / 1024.0f, 874 / 1024.0f, 897 / 1024.0f, 901 / 1024.0f, 907 / 1024.0f, 0, 0, 52 / 1024.0f, 973 / 1024.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 512 / 1024.0f, 624 / 1024.0f, 732 / 1024.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float u1[44] = {3 / 1024.0f, 4 / 1024.0f, 11 / 1024.0f, 15 / 1024.0f, 7 / 1024.0f, 7 / 1024.0f, 7 / 1024.0f, 9 / 1024.0f, 90 / 1024.0f, 76 / 1024.0f, 76 / 1024.0f, 30 / 1024.0f, 30 / 1024.0f, 27 / 1024.0f, 56 / 1024.0f, 44 / 1024.0f, 80 / 1024.0f, 122 / 1024.0f, 49 / 1024.0f, 21 / 1024.0f, 21 / 1024.0f, 23 / 1024.0f, 4 / 1024.0f, 6 / 1024.0f, 60 / 1024.0f, 768 / 1024.0f, 50 / 1024.0f, 46 / 1024.0f, 51 / 1024.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 112 / 1024.0f, 108 / 1024.0f, 112 / 1024.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float v1[44] = {1.0f, 1.0f, 240 / 1024.0f, 368 / 1024.0f, 240 / 1024.0f, 112 / 1024.0f, 112 / 1024.0f, 464 / 1024.0f, 400 / 1024.0f, 832 / 1024.0f, 832 / 1024.0f, 288 / 1024.0f, 288 / 1024.0f, 160 / 1024.0f, 400 / 1024.0f, 48 / 1024.0f, 272 / 1024.0f, 272 / 1024.0f, 160 / 1024.0f, 48 / 1024.0f, 496 / 1024.0f, 512 / 1024.0f, 64 / 1024.0f, 336 / 1024.0f, 320 / 1024.0f, 1.0f, 1.0f, 1056 / 1024.0f, 448 / 1024.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 64 / 1024.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float x[44] = {536.0f, 568.0f, 557.0f, 520.0f, 667.0f, 630.0f, 620.0f, 500.0f, 498.0f, 297.0f, 294.0f, 247.0f, 244.0f, 193.0f, 830.0f, 860.0f, 672.0f, 395.0f, 128.0f, 65.0f, 35.0f, 41.0f, 89.0f, 93.0f, 612.0f, 590.0f, 482.0f, 473.0f, 411.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 828.0f, 831.0f, 829.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float y[44] = {687.0f, 687.0f, 640.0f, 647.0f, 541.0f, 533.0f, 543.0f, 552.0f, 523.0f, 550.0f, 555.0f, 522.0f, 525.0f, 518.0f, 542.0f, 511.0f, 516.0f, 514.0f, 542.0f, 514.0f, 533.0f, 531.0f, 508.0f, 523.0f, 592.0f, 700.0f, 639.0f, 631.0f, 616.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 544.0f, 523.0f, 525.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float w[44] = {3.0f, 4.0f, 11.0f, 15.0f, 7.0f, 7.0f, 7.0f, 9.0f, 90.0f, 76.0f, 76.0f, 30.0f, 30.0f, 27.0f, 56.0f, 44.0f, 80.0f, 122.0f, 49.0f, 21.0f, 21.0f, 23.0f, 4.0f, 6.0f, 60.0f, 6.0f, 25.0f, 23.0f, 51.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 56.0f, 54.0f, 56.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            float h[44] = {64.0f, 64.0f, 15.0f, 23.0f, 15.0f, 7.0f, 7.0f, 29.0f, 25.0f, 52.0f, 52.0f, 18.0f, 18.0f, 10.0f, 25.0f, 3.0f, 17.0f, 17.0f, 10.0f, 3.0f, 31.0f, 32.0f, 4.0f, 21.0f, 20.0f, 128.0f, 32.0f, 33.0f, 28.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 32.0f, 32.0f, 32.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
            char files[3][50] = {"data\\menu\\data\\damage\\comp-2.tga", "data\\menu\\data\\damage\\comp-2.tga",
                                 "data\\menu\\data\\Snorkel.tga"};
            int file[44] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 1, 0, 2, 2, 2, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0};
            for (i = 0; i < 44; i++) {
                m_pItemPictures[i] = new MenuStatBmpArray(this, NULL, 0x27a80001 + i, 1, false, 1, 0, true, true, 0, 0, 0, true, false);
                ((MenuControl*)m_pItemPictures[i])->SetBitmapChecked(0, files[file[i]], 1, 5, 0xfffffffe, u0[i], 0, u1[i], v1[i]);
                m_pItemPictures[i]->m_frame = 2;
                m_pItemPictures[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                ((MenuControl*)m_pItemPictures[i])->m_focusable = 1;
                m_pItemPictures[i]->m_state = 0;
            }
        }
        {
            float u1[11] = {62 / 1024.0f, 49 / 1024.0f, 117 / 1024.0f, 88 / 1024.0f, 59 / 1024.0f, 117 / 1024.0f, 117 / 1024.0f, 108 / 1024.0f, 98 / 1024.0f, 60 / 1024.0f, 105 / 1024.0f};
            float v1[11] = {52 / 1024.0f, 93 / 1024.0f, 93 / 1024.0f, 93 / 1024.0f, 92 / 1024.0f, 82 / 1024.0f, 93 / 1024.0f, 93 / 1024.0f, 154 / 1024.0f, 38 / 1024.0f, 138 / 1024.0f};
            {
                float x[11] = {518.0f, 602.0f, 484.0f, 286.0f, 226.0f, 770.0f, 652.0f, 375.0f, 127.0f, 612.0f, 413.0f};
                float y[11] = {624.0f, 572.0f, 572.0f, 572.0f, 571.0f, 572.0f, 572.0f, 572.0f, 570.0f, 592.0f, 641.0f};
                float w[11] = {62.0f, 49.0f, 117.0f, 88.0f, 59.0f, 117.0f, 117.0f, 108.0f, 98.0f, 60.0f, 105.0f};
                float h[11] = {52.0f, 93.0f, 93.0f, 93.0f, 92.0f, 89.0f, 93.0f, 93.0f, 77.0f, 19.0f, 69.0f};
                for (i = 0; i < 8; i++) {
                    m_pDamageGauges[i] = new MenuStatBmpArray(this, NULL, 0x27a50001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)i * (117 / 1024.0f);
                    PB_COMP(m_pDamageGauges[i], "data\\menu\\data\\damage\\comp-2.tga", 93, u, u1[i], v1[i]);
                    m_pDamageGauges[i]->m_frame = 2;
                    m_pDamageGauges[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_pDamageGauges[i]->m_focusable = 1;
                    m_pDamageGauges[i]->m_state = 1;
                }
                for (i = 8; i < 11; i++) {
                    m_pDamageGauges[i] = new MenuStatBmpArray(this, NULL, 0x27a50001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)(i - 8) * (234 / 1024.0f);
                    PB_COMP(m_pDamageGauges[i], "data\\menu\\data\\damage\\comp-2.tga", 93, u, u1[i], v1[i]);
                    m_pDamageGauges[i]->m_frame = 2;
                    m_pDamageGauges[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_pDamageGauges[i]->m_focusable = 1;
                    m_pDamageGauges[i]->m_state = 1;
                }
            }
            {
                float x[11] = {199.0f, 214.0f, 187.0f, 137.0f, 119.0f, 260.0f, 235.0f, 160.0f, 95.0f, 222.0f, 175.0f};
                float y[11] = {633.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 626.0f, 628.0f};
                float w[11] = {14.0f, 19.0f, 23.0f, 21.0f, 16.0f, 21.0f, 23.0f, 23.0f, 23.0f, 14.0f, 14.0f};
                float h[11] = {14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f};
                sprintf(buf, "data\\menu\\data\\damage\\comp-2.tga");
                for (i = 0; i < 11; i++) {
                    m_pDamageIcons[i] = new MenuStatBmpArray(this, NULL, 0x27a60001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)i * (92 / 1024.0f);
                    PB_COMP(m_pDamageIcons[i], buf, 56, u, u1[i], v1[i]);
                    m_pDamageIcons[i]->m_frame = 2;
                    m_pDamageIcons[i]->m_current = -1;
                    m_pDamageIcons[i]->m_state = 1;
                    m_pDamageIcons[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_pDamageIcons[i]->m_focusable = 1;
                }
            }
        }
        m_pRepairPicture = new MenuStatBmpArray(this, NULL, 0x67000329, 6, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pRepairPicture->MoveTo(66.0f, 634.0f, 256.0f, 47.0f, 0);
        char rep[6][256] = {"DATA/Menu/Data//damage/Repar22.tga", "DATA/Menu/Data//damage/Repar7.tga",
                            "DATA/Menu/Data//damage/Repar9.tga", "DATA/Menu/Data//damage/Repar-21.tga",
                            "DATA/Menu/Data//damage/Repar7c4.tga", "DATA/Menu/Data//damage/Repar2.tga"};
        for (i = 0; i < 6; i++)
            m_pRepairPicture->SetBitmapChecked(i, rep[i], 0, 2, 0xfffffffe, 0, 0, 1.0f, 0.734375f);
        m_pRepairPicture->m_state = 1;
        {
            float x[3] = {290.0f, 537.0f, 644.0f};
            float w[3] = {240.0f, 110.0f, 75.0f};
            for (i = 0; i < 3; i++) {
                m_szInfoText[i * 512] = 0;
                (&m_pInfoText)[i] = (MenuScrollText*)CreateMenuScrollTextB(this, 0x67000389 + i, "");
                (&m_pInfoText)[i]->MoveTo(x[i], 316.0f, w[i], 167.0f, 0);
                (&m_pInfoText)[i]->m_state = 0;
                (&m_pInfoText)[i]->m_text = m_szInfoText + i * 512;
                (&m_pInfoText)[i]->m_noArrows = true;
                ColorToQuat(0xff, *(Quat*)(&m_pInfoText)[i]->m_tint, true);
            }
        }
        m_pInfoTime->m_noArrows = false;
        for (i = 0; i < 12; i++) {
            m_pCategoryFrames[i] = new MenuStaticBmp(this, NULL, 0x67000036 + i);
            m_pCategoryFrames[i]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            m_pCategoryFrames[i]->MoveTo(m_fCatBoxX[12 + i], m_fCatBoxY[12 + i], m_fCatBoxW[12 + i], m_fCatBoxH[12 + i], 0);
            m_pCategoryFrames[i]->m_frame = 0;
            m_pOfficerPostFrames[i] = new MenuStaticBmp(this, NULL, 0x67000046 + i);
            m_pOfficerPostFrames[i]->SetBitmap(0, "data\\menu\\data\\ofaces\\off_sh.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 0.625f);
            m_pOfficerPostFrames[i]->MoveTo(m_fPostBoxX[13 + i], m_fPostBoxY[13 + i], 32.0f, 40.0f, 0);
        }
        m_pCategoryFrames[0]->m_state = 0;
        m_pOfficerPostFrames[12] = new MenuStaticBmp(this, NULL, 0x67000052);
        m_pOfficerPostFrames[12]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_pOfficerPostFrames[12]->MoveTo(m_fPostBoxX[25], m_fPostBoxY[25], 32.0f, 40.0f, 0);
        {
            int icon[12] = {0, 3, 4, 5, 5, 6, 7, 7, 6, 1, 2, 8};
            for (i = 0; i < 12; i++) {
                m_pSkillBars[i] = new CMenuProgressBar(this, NULL, 0x670000c6 + i,
                    0.21960784f, 0.69411767f, 0.45098040f, 0.13333334f, 0.24313726f, 0.18431373f, 1.0f, true, true,
                    "", 0.21960784f, 0.69411767f, 0.45098040f, 1);
                m_pSkillBars[i]->m_state = 1;
                m_pStationChecks[i] = CreateMenuCheckBox(this, 0x67000056 + i, i + 0xf5, 0);
                m_pStationChecks[i]->m_rightClickMsg = true;
                m_pCategoryIcons[i] = new MenuStaticBmp(this, NULL, 0x67000310 + i);
                m_pCategoryIcons[i]->SetBitmap(0, "data\\menu\\data\\QBig.tga", 1, 5, 0xfffffffe, (float)icon[i] * 0.0859375f, 0, 0.0859375f, 0.6875f);
                m_pCategoryIcons[i]->m_frame = 0;
                if (i == 11)
                    break;
            }
        }
        m_pCategoryIcons[9]->m_state = 0;
        m_pSkillBars[6]->m_state = 0;
        m_pSkillBars[7]->m_state = 0;
        m_pStationChecks[4]->m_format |= 0x10;
        m_pSkillBars[11]->MoveTo(m_fCatBoxX[23], m_fCatBoxY[23] + 10.0f, 275.0f, 8.0f, 0);
        m_pStationChecks[11]->MoveTo(m_fCatBoxX[23] + 23.0f, m_fCatBoxY[23] + 30.0f, 120.0f, 19.0f, 0);
        m_pCategoryIcons[11]->MoveTo(m_fCatBoxX[23], m_fCatBoxY[23] + 35.0f, 22.0f, 22.0f, 0);
        sprintf(buf, "data\\menu\\data\\crewicon.tga");
        for (i = 0; i < 6; i++) {
            m_pWatchPlanButtons[i] = new MenuStatBmpArray(this, NULL, 0x67000300 + i, 4, false, 1, 0, true, true, 0, 0, 0, true, false);
            float v = (float)i * 0.125f;
            for (int j = 0; j < 4; j++)
                m_pWatchPlanButtons[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.25f, v, 0.25f, 0.125f);
            int x = i * 40 < 120 ? i * 40 : i * 40 - 120;
            m_pWatchPlanButtons[i]->MoveTo((float)(x + 731), (float)(i < 3 ? 247 : 207), 32.0f, 32.0f, 0);
            m_pWatchPlanButtons[i]->m_current = 1;
        }
        {
            float pos[3][4] = {{55.0f, 759.0f, 284.0f, 173.0f}, {284.0f, 319.0f, 436.0f, 171.0f}, {722.0f, 268.0f, 268.0f, 120.0f}};
            for (i = 0; i < 3; i++) {
                m_pViewFrames[i] = new MenuStaticBmp(this, NULL, 0x67000042 + i);
                m_pViewFrames[i]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
                m_pViewFrames[i]->MoveTo(pos[i][0], pos[i][1], pos[i][2], pos[i][3], 0);
                m_pViewFrames[i]->m_frame = 0;
            }
        }
        m_pViewFrames[1]->m_state = 0;
        m_pBoatPicture = new MenuStatBmpArray(this, NULL, 0x27a10001, 4, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_pBoatPicture->MoveTo(0, 605.0f, MOD_LW(1024.0f), 128.0f, 0);   // (modernization build: the layout width)
        char typ[4][256] = {"DATA/Menu/Data/Damage/Typ2.tga", "DATA/Menu/Data/Damage/Typ7.tga",
                            "DATA/Menu/Data/Damage/Typ9.tga", "DATA/Menu/Data/Damage/Typ21.tga"};
        for (i = 0; i < 4; i++)
            m_pBoatPicture->SetBitmapChecked(i, typ[i], 1, 9, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_pBoatPicture->m_current = 0;
        m_pBoatPicture->m_state = 1;
        m_pHullIntegrity = CreateMenuTextA(this, 0x67000404, -1);
        m_pHullIntegrity->m_state = 0;
        m_pHullIntegrity->MoveTo(805.0f, 600.0f, 200.0f, 30.0f, 0);
        m_pHullIntegrity->m_text = m_szHullIntegrity;
        ColorToQuat(0xff, *(Quat*)m_pHullIntegrity->m_tint, true);
        for (i = 0; i < 7; i++)
            m_pTowerAndGuns[i] = new MenuStatBmpArray(this, NULL, 0x67000417 + i, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        for (i = 0; i < 8; i++)
            m_pEquipPics[i] = new MenuStatBmpArray(this, NULL, 0x6700041e + i, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        {
            float r[2][4] = {{m_fCatBoxX[13] + 7.0f, m_fCatBoxY[13] - 5.0f, 44.0f, 12.0f},
                             {m_fCatBoxX[13] + 7.0f, 368.0f, 44.0f, 12.0f}};
            for (i = 0; i < 2; i++) {
                m_pRoomLabels[i] = CreateMenuTextA4(this, 0x67000320 + i, i + 0x24b);
                ColorToQuat(0xff, *(Quat*)m_pRoomLabels[i]->m_tint, true);
                m_pRoomLabels[i]->MoveTo(r[i][0], r[i][1], r[i][2], r[i][3], 0);
            }
        }
        {
            float q[3][4] = {{m_fPostBoxX[15] + 7.0f, m_fCatBoxY[14] - 2.0f, 20.0f, 12.0f},
                             {m_fPostBoxX[16] + 7.0f, m_fCatBoxY[14] - 2.0f, 20.0f, 12.0f},
                             {m_fPostBoxX[17] + 7.0f, m_fCatBoxY[14] - 2.0f, 20.0f, 12.0f}};
            for (i = 0; i < 3; i++) {
                m_pPostLabels[i] = CreateMenuTextA4(this, 0x67000399 + i, i + 0x26);
                ColorToQuat(0xff, *(Quat*)m_pPostLabels[i]->m_tint, true);
                m_pPostLabels[i]->MoveTo(q[i][0], q[i][1], q[i][2], q[i][3], 0);
            }
        }
        m_pBackground = new MenuStatBmpArray(this, NULL, 0x67000415, 2, false, 1, 0, true, true, 0, 0, 0, true, false);
        m_pBackground->MoveTo(0, MOD_LH(768.0f), MOD_LW(1024.0f), MOD_LH(768.0f), 0);   // (modernization build: the layout size)
        for (i = 0; i < 2; i++) {
            char back[256];
            if (i == 0)
                sprintf(back, "DATA/Menu/Data/BackPap2.tga");
            else
                sprintf(back, "DATA/Menu/Data/Baracs.tga");
            m_pBackground->SetBitmapChecked(i, back, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
        m_pBackground->m_current = 1;
        m_pBackground->m_state = 1;
        MenuItem::Show(true, 0, true);
        m_state = 0;
    }
}
#undef PB_COMP

// FUNCTION: SH3 0x00425e40 CPageBarracks::`scalar deleting destructor'

// MenuItem::Reset override: attaches the tooltip strings (0x14a.., 0x1a7..) and the tooltip
// items of the game to the nine qualification icons and the six sort buttons, then resets the
// children.
// FUNCTION: SH3 0x00425e60
void CPageBarracks::Reset()
{
    int i;
    for (i = 0; i < 9; i++) {
        m_pQualIcons[i]->SetLabelString(i + 0x14a);
        m_pQualIcons[i]->SetLabelItems(FindByID(0x11000002, (MenuItem*)g_pGame, true),
                                 FindByID(0x11000001, (MenuItem*)g_pGame, true));
    }
    for (i = 0; i < 6; i++) {
        m_pWatchPlanButtons[i]->SetLabelString(i + 0x1a7);
        m_pWatchPlanButtons[i]->SetLabelItems(FindByID(0x11000002, (MenuItem*)g_pGame, true),
                                 FindByID(0x11000001, (MenuItem*)g_pGame, true));
    }
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->Reset();
}

// Scrolls the current pool list (m_nPoolTab) so that entry a is visible in a list of b entries and
// redraws it.  (name from the declaration; it has nothing to do with qualifications)
// FUNCTION: SH3 0x00425f30
void CPageBarracks::SetQualification(int a, int b)
{
    int q = a / 3;
    if (b <= 3) {
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
    } else {
        UpdateRank(q, b);
    }
    if (m_pPoolSlider->m_focusable == 1) {
        m_nPoolScroll[m_nPoolTab] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_nPoolScroll[m_nPoolTab] = 0;
    }
    UpdateSlider(b, m_nPoolTab, m_pPoolSlider->m_value);
}

// Sends crew member idx (record idx + 13) back to the recruit pool, sorted in by grade and renown:
// petty officers to list A (at most 30), seamen to list B (at most 59; message 0x67 when full).
// The crew counters drop, a slot of a compacted category (IsSpecialSlotKind) closes up, and the
// category's skill level is recomputed.
// FUNCTION: SH3 0x00426010
void CPageBarracks::MoveToCareer(int idx)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    bool high = g_crew[idx + 13].m_grade >= 3;
    SCrewRec* r = &g_crew[idx];
    int pos = FindCareerCrew(idx, high);
    int i, k;
    if (high) {
        int n = ++p->nA;
        if (n > 30) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
            p->nA--;
            return;
        }
        // SH3A-43 (B, FixDismissToPool): -1 ("ranks below everybody") goes to the end of the list; the
        // shift loop copied e[31] (officer slot 31) to the top and stored the man at e[31]
        if (pos == -1 && STAB_FIX(FixDismissToPool))
            pos = n - 1;
        for (i = n - 1; i > pos; i--)
            p->e[32 + i] = p->e[31 + i];
        k = idx + 13;
        p->e[32 + pos] = r[13];
        p->e[32 + pos].id = -1;
        g_nPettyOfficers--;
        SetQualification(pos, p->nA);
    } else {
        int n = ++p->nB;
        if (n > 59) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
            p->nB--;
            return;
        }
        if (pos == -1 && STAB_FIX(FixDismissToPool))   // SH3A-43 (B, FixDismissToPool): the end of list B (the loop overwrote e[61], list A's slot 29)
            pos = n - 1;
        for (i = n - 1; i > pos; i--)
            p->e[62 + i] = p->e[61 + i];
        k = idx + 13;
        p->e[62 + pos] = r[13];
        p->e[62 + pos].id = -1;
        g_nSeamen--;
        SetQualification(pos, p->nB);
    }
    int count, cat;
    int last = GetCategoryUsed(idx, &count, &cat);
    if (IsSpecialSlotKind(cat)) {
        for (i = k; i <= last - 1; i++)
            g_crew[i] = g_crew[i + 1];
        g_crew[count + idx + 12].id = -1;
        m_pSlotFigures[count + idx - 1]->m_current = 12;
    } else {
        m_pSlotFigures[idx]->m_current = 12;
        r[13].id = -1;
    }
    g_pGame->m_sim->m_gameInfo->m_compState[cat] = GetSkill(cat, &g_pGame->m_sim->m_gameInfo->m_compSkill[cat]);
    m_pSkillBars[cat]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[cat];
}

// Returns the selected officer (m_nSelOfficer) to the pool's officer list (at most 32 candidates),
// sorted in by grade and renown, with his face and icon materials; the slider is updated.
// (g_nOfficers-- after the record copy: the records and g_nOfficers are one object, the pools are a separate one, so the store stays after the rep movsd)
// FUNCTION: SH3 0x00426300
void CPageBarracks::ReturnOfficer()
{
    MenuMaterial* tmp[7];
    char buf[256];
    int m_grade = g_crew[m_nSelOfficer].m_grade;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    // SH3A-44 (B, FixReturnOfficerFull): the "pool full" refusal came after the officer had left his post
    // (id = -1, post icon shown empty) without reaching the pool; refuse first, he stays at his post
    if (m_nPoolOfficers + 1 > 32 && STAB_FIX(FixReturnOfficerFull)) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
        return;
    }
    g_crew[m_nSelOfficer].id = -1;
    int pos;
    for (pos = 0; pos < p->nOfficers; pos++) {
        if (p->e[pos].m_grade < m_grade)
            break;
        if (p->e[pos].m_grade == m_grade && p->e[pos].m_renown <= g_crew[m_nSelOfficer].m_renown)
            break;
    }
    m_pOfficerPostFrames[m_nSelOfficer]->m_state = 1;
    if (++m_nPoolOfficers > 32) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
        m_nPoolOfficers--;
        return;
    }
    m_nOfficerHireBalance--;
    int i, j;
    for (j = 0; j < 7; j++)
        tmp[j] = m_pPoolOfficerIcons[m_nPoolOfficers - 1]->m_mats[j];
    for (i = m_nPoolOfficers - 1; i > pos; i--) {
        m_nPoolFace[i] = m_nPoolFace[i - 1];
        SCrewRec* d = &g_CrewPools[g_CrewPoolSel].e[i];
        *d = d[-1];
        for (j = 0; j < 7; j++)
            m_pPoolOfficerIcons[i]->m_mats[j] = m_pPoolOfficerIcons[i - 1]->m_mats[j];
    }
    m_nPoolFace[pos] = m_nOfficerFace[m_nSelOfficer];
    sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_nPoolFace[pos], 0, 51), m_nPoolFace[pos])]);   // SH3A-46
    m_pPortrait->SetBitmapChecked(m_nPoolFace[pos], buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);
    g_CrewPools[g_CrewPoolSel].e[pos] = g_crew[m_nSelOfficer];
    g_nOfficers--;
    for (j = 0; j < 7; j++) {
        m_pPoolOfficerIcons[pos]->m_mats[j] = m_pOfficerIcons[m_nSelOfficer]->m_mats[j];
        m_pOfficerIcons[m_nSelOfficer]->m_mats[j] = tmp[j];
    }
    m_pOfficerIcons[m_nSelOfficer]->m_state = 0;
    m_nOfficers--;
    int q = pos / 3;
    int n = ++p->nOfficers;
    if (n <= 3) {
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
    } else {
        UpdateRank(q, n);
    }
    if (m_pPoolSlider->m_focusable == 1) {
        m_nPoolScroll[m_nPoolTab] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_nPoolScroll[0] = 0;
    }
    for (i = 0; i < 32; i++) {
        m_pPoolOfficerIcons[i]->m_state = 0;
        m_pPoolOfficerIcons[i]->m_current = 0;
    }
    int cnt = p->nOfficers;
    for (i = 0; i < 12; i++) {
        if (!PB_POOL_ICON_OK(m_nPoolScroll[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_pPoolOfficerIcons[32..] is m_pPoolEntryMarks[]
            m_pPoolEntryMarks[i]->m_state = 0;
            continue;
        }
        m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->MoveTo(m_fPoolIconX[i], m_fPoolIconY[i], 32.0f, 40.0f, 0.0f);
        m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->m_state = m_nPoolScroll[0] + i < cnt;
        m_pPoolEntryMarks[i]->m_current = g_CrewPools[g_CrewPoolSel].e[m_nPoolScroll[0] + i].m_grade - 6;
        m_pPoolEntryMarks[i]->m_state = m_nPoolScroll[0] + i < cnt;
    }
    UpdateSlider(p->nOfficers, 0, m_pPoolSlider->m_value);
}

// Hires the selected officer candidate (pool entry m_nSelPoolOfficer) into officer post k: the record is
// copied, its category set (MapRankIndex), the officer count raised and the candidate's renown
// paid from the player's renown g_PlayerRenown; the pool list closes up.
// FUNCTION: SH3 0x004268d0
void CPageBarracks::HireOfficer(int k)
{
    MenuMaterial* tmp[7];
    char buf[256];
    int j;
    for (j = 0; j < 7; j++) {
        tmp[j] = m_pOfficerIcons[k]->m_mats[j];
        m_pOfficerIcons[k]->m_mats[j] = m_pPoolOfficerIcons[m_nSelPoolOfficer]->m_mats[j];
    }
    m_pOfficerIcons[k]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + k], m_fPostBoxY[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0.0f);
    m_nOfficers++;
    g_crew[k] = g_CrewPools[g_CrewPoolSel].e[m_nSelPoolOfficer];
    g_crew[k].id = MapRankIndex(k);
    g_nOfficers++;
    g_PlayerRenown -= g_CrewPools[g_CrewPoolSel].e[m_nSelPoolOfficer].m_renown;
    m_pOfficerPostFrames[k]->m_state = 0;
    m_nOfficerFace[k] = m_nPoolFace[m_nSelPoolOfficer];
    g_crew[k].m_index = m_nOfficerFace[k];
    sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_nOfficerFace[k], 0, 51), m_nOfficerFace[k])]);   // SH3A-46
    m_pPortrait->SetBitmapChecked(PB_OFFICER_FACE_FRAME(m_nOfficerFace[k]), buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);   // SH3A-48
    for (int i = m_nSelPoolOfficer; i < m_nPoolOfficers - 1; i++) {
        m_nPoolFace[i] = m_nPoolFace[i + 1];
        g_CrewPools[g_CrewPoolSel].e[i] = g_CrewPools[g_CrewPoolSel].e[i + 1];
        for (j = 0; j < 7; j++)
            m_pPoolOfficerIcons[i]->m_mats[j] = m_pPoolOfficerIcons[i + 1]->m_mats[j];
    }
    m_pOfficerIcons[k]->m_state = 1;
    UpdateOfficer(k);
    m_nOfficerHireBalance++;
    for (j = 0; j < 7; j++)
        m_pPoolOfficerIcons[m_nPoolOfficers - 1]->m_mats[j] = tmp[j];
    m_pPoolOfficerIcons[m_nPoolOfficers - 1]->m_state = 0;
    if (m_nPoolOfficers - m_nPoolScroll[0] - 1 < 12)
        m_pPoolEntryMarks[m_nPoolOfficers - m_nPoolScroll[0] - 1]->m_state = 0;
    m_nPoolOfficers--;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int n = --p->nOfficers;
    int q = m_nSelPoolOfficer / 3;
    if (n <= 3) {
        m_nPoolScrollMax = 0;
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
        m_nPoolScroll[0] = 0;
    } else {
        UpdateRank(q, n);
    }
    if (m_pPoolSlider->m_focusable == 1) {
        m_nPoolScroll[0] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_nPoolScroll[0] = 0;
    }
    m_pPoolOfficerIcons[m_nSelPoolOfficer]->m_current = 0;
    m_nSelPoolOfficer = -1;
    UpdateSlider(p->nOfficers, 0, m_pPoolSlider->m_value);
}

// Scrolls a pool list up by one entry (the slider's up arrow); PoolPageDown is the counterpart.
// FUNCTION: SH3 0x00426e20
void CPageBarracks::PoolPageUp(int n, int list, int base)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_pPoolPageUp->m_focusable = 0;
        m_pPoolPageDown->m_focusable = 0;
        m_pPoolSlider->m_value = 0;
        m_pPoolSlider->m_max = 1;
        m_pPoolSlider->m_focusable = 0;
        return;
    }
    m_pPoolPageUp->m_focusable = 1;
    m_pPoolPageDown->m_focusable = 1;
    m_pPoolSlider->m_focusable = 1;
    if (m_pPoolSlider->m_value >= m_pPoolSlider->m_max)
        return;
    m_pPoolSlider->m_value++;
    if (--m_nPoolScroll[list] < 0)
        m_nPoolScroll[list] = 0;
    int i;
    if (list == 0) {
        int i; for (i = 0; i < 32; i++) {   // own counter
            m_pPoolOfficerIcons[i]->m_state = 0;
            m_pPoolOfficerIcons[i]->m_current = 0;
        }
        for (i = 0; i < 12; i++)
            m_pPoolCrewIcons[i]->m_state = 0;
    } else {
        for (i = 0; i < 12; i++)
            m_pPoolCrewIcons[i]->m_state = 0;
        for (i = 0; i < 32; i++)
            m_pPoolOfficerIcons[i]->m_state = 0;
    }
    switch (list) {
    case 0:
        for (i = 0; i < 12; i++) {
            if (!PB_POOL_ICON_OK(m_nPoolScroll[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_pPoolOfficerIcons[32..] is m_pPoolEntryMarks[]
                m_pPoolEntryMarks[i]->m_state = 0;
                continue;
            }
            m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->m_state = 1;
            m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->MoveTo(m_fPoolIconX[i], m_fPoolIconY[i], 32.0f, 40.0f, 0.0f);
            m_pPoolEntryMarks[i]->m_state = m_nPoolScroll[0] + i < n;
            m_pPoolEntryMarks[i]->m_current = p->e[m_nPoolScroll[0] + i].m_grade - 6;
        }
        for (i = 12; i < 21; i++) {
            if (!PB_POOL_ICON_OK(m_nPoolScroll[0] + i))   // SH3A-47 (B): the 12..20 loop ran to m_pPoolOfficerIcons[40] (m_pPoolEntryMarks[0..8]: grade badges hidden)
                break;
            m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->m_state = 0;
            m_pPoolOfficerIcons[m_nPoolScroll[0] + i]->m_current = 0;
        }
        for (i = 0; i < 3; i++) {
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[m_nPoolScroll[0] + i].name, p->e[m_nPoolScroll[0] + i].m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[0] + i < n;
            m_pPoolViewItems[i]->SetTextID(p->e[m_nPoolScroll[0] + i].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[0] + i < n;
        }
        break;
    case 1:
        ShowPoolList(n, 1, base, 0);
        for (i = 0; i < 3; i++) {
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[base + i + m_nPoolScroll[list]].name, p->e[base + i + m_nPoolScroll[list]].m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[list] + i < n;
            m_pPoolViewItems[i]->SetTextID(p->e[base + i + m_nPoolScroll[list]].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[list] + i < n;
        }
        break;
    case 2:
        ShowPoolList(n, 2, base, 2);
        for (i = 0; i < 3; i++) {
            sprintf(m_szPoolRows[i], "%s`T240`%.0f", p->e[i + base + m_nPoolScroll[2]].name, p->e[i + base + m_nPoolScroll[2]].m_renown);
            m_pPoolRowNames[i]->m_state = m_nPoolScroll[2] + i < n;
            m_pPoolViewItems[i]->SetTextID(p->e[i + base + m_nPoolScroll[2]].m_grade + 0xa0);
            m_pPoolViewItems[i]->m_state = m_nPoolScroll[2] + i < n;
        }
        break;
    }
}

// Category box (officers == false) or officer post (officers == true) under the mouse, using
// the per-campaign-mode boxes m_fCatBoxX/m_fCatBoxY/m_fCatBoxW/m_fCatBoxH (x, y, w, h per category) and
// m_fPostBoxX/m_fPostBoxY/m_fPostBoxW/m_fPostBoxH (per officer post); while m_bHighlightedOnly is set only highlighted targets
// count.  Officer hits on a category box map to the category's post.  -1 for none.
// FUNCTION: SH3 0x00427420
int CPageBarracks::HitOfficer(bool officers)
{
    float x = (float)g_MenuInput.m_mouseX;
    float y = (float)g_MenuInput.m_mouseY;
    int i;
    for (i = 0; i < 3; i++) {
        if (!officers ? x > m_fCatBoxX[g_CampaignMode * 12 + i]
                        && m_fCatBoxW[g_CampaignMode * 12 + i] + m_fCatBoxX[g_CampaignMode * 12 + i] > x
                        && m_fCatBoxY[g_CampaignMode * 12 + i] - m_fCatBoxH[g_CampaignMode * 12 + i] < y
                        && y < m_fCatBoxY[g_CampaignMode * 12 + i]
                      : x > m_fPostBoxX[g_CampaignMode * 13 + i]
                        && m_fPostBoxW[g_CampaignMode * 13 + i] + m_fPostBoxX[g_CampaignMode * 13 + i] > x
                        && m_fPostBoxY[g_CampaignMode * 13 + i] - m_fPostBoxH[g_CampaignMode * 13 + i] < y
                        && y < m_fPostBoxY[g_CampaignMode * 13 + i]) {
            if (m_bHighlightedOnly && (m_pCategoryFrames[i]->m_state == 1 || officers && m_pOfficerPostFrames[i]->m_state == 1))
                return i;
            if (!m_bHighlightedOnly)
                return i;
        }
    }
    for (i = 3; i < 5; i++) {
        if (officers && x > m_fPostBoxX[g_CampaignMode * 13 + i]
            && m_fPostBoxW[g_CampaignMode * 13 + i] + m_fPostBoxX[g_CampaignMode * 13 + i] > x
            && m_fPostBoxY[g_CampaignMode * 13 + i] - m_fPostBoxH[g_CampaignMode * 13 + i] < y
            && y < m_fPostBoxY[g_CampaignMode * 13 + i])
            return i;
    }
    for (i = 3; i < 12; i++) {
        if (x > m_fCatBoxX[g_CampaignMode * 12 + i]
            && m_fCatBoxW[g_CampaignMode * 12 + i] + m_fCatBoxX[g_CampaignMode * 12 + i] > x
            && m_fCatBoxY[g_CampaignMode * 12 + i] - m_fCatBoxH[g_CampaignMode * 12 + i] < y
            && y < m_fCatBoxY[g_CampaignMode * 12 + i]) {
            if (!m_bHighlightedOnly || m_pCategoryFrames[i]->m_state == 1) {
                if (officers) {
                    if (i < 9)
                        return i + 2;
                    if (i < 11)
                        return 0;
                }
                return i;
            }
        }
    }
    for (i = 5; i < 13; i++) {
        if (officers && x > m_fPostBoxX[g_CampaignMode * 13 + i]
            && m_fPostBoxW[g_CampaignMode * 13 + i] + m_fPostBoxX[g_CampaignMode * 13 + i] > x
            && m_fPostBoxY[g_CampaignMode * 13 + i] - m_fPostBoxH[g_CampaignMode * 13 + i] < y
            && y < m_fPostBoxY[g_CampaignMode * 13 + i])
            return i;
    }
    return -1;
}

// Officers serving category cat who are not kind 2: its post (posts 2..4 for category 2), plus
// post 12 for damage control (11).  CountTotal adds the crew (CountCategory).
// FUNCTION: SH3 0x00427770
int CPageBarracks::CountOfficers(int cat)
{
    int slot = OfficerSlot(cat);
    int n = 0;
    if (slot == -1) {
        WriteMessage("page_barracks->invalid officer index\n");
        return 0;
    }
    SCrewRec* crew = g_crew;
    if (cat != 2) {
        if (crew[slot].id != -1 && crew[slot].m_healthStatus != 2)
            n = 1;
    } else {
        if (crew[slot].id != -1 && crew[slot].m_healthStatus != 2)
            n = 1;
        if (crew[slot + 1].id != -1 && crew[slot + 1].m_healthStatus != 2)
            n++;
        if (crew[slot + 2].id != -1 && crew[slot + 2].m_healthStatus != 2)
            n++;
    }
    if (cat == 11 && crew[12].id != -1 && crew[12].m_healthStatus != 2)
        n++;
    return n;
}

// FUNCTION: SH3 0x00427830
int CPageBarracks::CountTotal(int cat)
{
    int n = CountCategory(cat);
    return CountOfficers(cat) + n;
}

// Hires pool entry idx (list A petty officers when `high`, list B seamen) into crew record
// `slot` of category id: pays its renown from g_PlayerRenown, raises the petty officer / seaman
// count and closes up the pool list.
// FUNCTION: SH3 0x00427860
void CPageBarracks::HireFromPool(int idx, int slot, int id, bool high)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int base = 32;
    if (!high)
        base = 62;
    SCrewRec* crew = g_crew;
    crew[slot] = p->e[base + idx];
    crew[slot].id = id;

    g_PlayerRenown -= g_CrewPools[g_CrewPoolSel].e[base + idx].m_renown;
    int i;
    if (high) {
        g_nPettyOfficers++;
        p->nA--;
        for (i = idx; i < p->nA; i++)
            p->e[32 + i] = p->e[33 + i];
    } else {
        g_nSeamen++;
        p->nB--;
        for (i = idx; i < p->nB; i++)
            p->e[base + i] = p->e[base + i + 1];
    }
    m_pSlotFigures[slot - 13]->m_current = m_pPoolCrewIcons[idx - m_nPoolScroll[m_nPoolTab]]->m_current;
    m_pSlotSpecIcons[slot - 13]->m_current = m_pPoolSpecIcons[idx - m_nPoolScroll[m_nPoolTab]]->m_current;
    if (high)
        SetQualification(m_nPoolScroll[m_nPoolTab], p->nA);
    else
        SetQualification(m_nPoolScroll[m_nPoolTab], p->nB);
}

// Moves crew slot icon idx to box (a, b) with its specialisation and rest-mark icons; hides the
// drag icon m_pSlotFigures[14].
// FUNCTION: SH3 0x00427a30
void CPageBarracks::ShowCrewIcons(int idx, int a, int b)
{
    SCrewRec* crew = g_crew; m_pSlotFigures[idx]->MoveTo(m_fSlotX[a][b], m_fSlotY[a][b], 16.0f, 40.0f, 0.0f);
    m_pSlotSpecIcons[idx]->m_state = crew[idx + 13].m_nQual != 0;
    m_pSlotRestMarks[idx]->m_state = crew[idx + 13].m_needsRest != 0;
    m_pSlotFigures[14]->MoveTo(m_fSlotX[0][14], m_fSlotY[0][14], 16.0f, 40.0f, 0.0f);
    m_pSlotFigures[14]->m_state = 0;
}

// One hit on crew member i: his health counter m_hitPoints (initialised per grade from g_crewHp)
// drops by 1.  Reaching (-1, 0] wounds a fit member (kind 1, wounded counter m_nWounded / g_crewWoundedCount +1,
// fatigue set to the grade maximum); at -1 or below he is lost (RefreshCrew, wounded -1).
// FUNCTION: SH3 0x00427af0
void CPageBarracks::TickRecovery(int i)
{
    SCrewRec* crew = g_crew;
    float v = crew[i].m_hitPoints - 1.0f;
    crew[i].m_hitPoints = v;
    if (v <= 0.0f && v > -1.0f && crew[i].m_healthStatus == 0) {
        crew[i].m_healthStatus = 1;
        m_nWounded++;
        g_crewWoundedCount = m_nWounded;
        float f = g_crewFatigueMax[crew[i].m_grade];
        if (crew[i].m_medalIdx[8] == 8)
            f = (1.0f - CareerB()->m_decreaseFatigueMax) * f;
        crew[i].m_fatigue = f;
        CREWMOD_CASUALTY(i, 1)
        return;
    }
    if (v <= -1.0f) {
        RefreshCrew(i);
        m_nWounded--;
        g_crewWoundedCount = m_nWounded;
    }
}

// Distributes n hits (casualties, despite the invented name) among the crew of category cat,
// its officer(s) and, when cat is the compartment damage control works in (g_dcCategory), the
// damage control team (records 0x6d.. and post 11): while n covers everybody each member takes
// one TickRecovery, the remainder goes to random members.
// FUNCTION: SH3 0x00427bc0
void CPageBarracks::RecoverCrew(float n, int cat)
{
    int count = 0;
    int list[25];
    int i;
    if (n <= 0.0f)
        return;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
        if (g_crew[i].id != -1 && g_crew[i].m_hitPoints >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = i;   // SH3A-38: list[25] (26+ fit men overwrote the return address)
    int slot = OfficerSlot(cat);
    if (slot == -1) {
        WriteMessage("page_barracks->invalid officer index\n");
        return;
    }
    SCrewRec* crew = g_crew;   // the officer records through `crew = g_crew' (as MoveToOfficer)
    if (cat != 9 && cat != 10) {
        if (crew[slot].id != -1 && crew[slot].m_hitPoints >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = slot;   // SH3A-38
    }
    if (cat == 2) {
        int k = slot + 1;
        if (crew[k].id != -1 && crew[k].m_hitPoints >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = k;   // SH3A-38
        if (crew[k + 1].id != -1 && crew[k + 1].m_hitPoints >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = k + 1;   // SH3A-38
    }
    if (g_dcCategory == cat) {
        i = 0x6d;
        int last = g_crewSlotPos[g_CampaignMode][11].y + i;
        // SH3A-39 (B, FixDamageControlCasualties): the team is records 107 .. 107 + quota (g_CrewRanges[11]);
        // 0x6d skipped its first two men
        if (STAB_FIX(FixDamageControlCasualties)) { i = g_CrewRanges[11].first; last = g_CrewRanges[11].last; }
        for (; i < last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_hitPoints >= 0.0f)
                list[STAB_SEL(count < 25 ? count++ : 24, count++)] = i;   // SH3A-38
        if (g_crew[11].id != -1 && g_crew[11].m_hitPoints >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = 11;   // SH3A-38
    }
    if (count == 0)
        return;
    CREWMOD_CASUALTIES(n, cat, list, count)
    while (count <= n) {
        bool stabTicked = false;    // A2-EXE-11
        for (i = 0; i < count; i++) {
            if (g_crew[list[i]].m_hitPoints >= 0.0f) {
                stabTicked = true;
                TickRecovery(list[i]);
                if (g_crew[list[i]].m_hitPoints <= -1.0f) {   // A2-EXE-11: the original test (SH3A-40 now ends the loops below instead)
                    count--;
                    for (int j = i; j < count; j++)
                        list[j] = list[j + 1];
                }
                n -= 1.0f;
            }
        }
        if (count == 0)
            return;
        STAB_RET(!stabTicked)   // SH3A-40 / A2-EXE-11: every member left is in (-1, 0) (fractional hit points): the original looped forever; a pass that ticks someone runs as the original
    }
    while (n > 0.0f) {
        if (count == 0)
            return;
        if (StabOn()) {         // SH3A-40 / A2-EXE-11: no member left with m_hitPoints >= 0: the original drew forever; otherwise the same draws
            int q = 0;
            while (q < count && g_crew[list[q]].m_hitPoints < 0.0f)
                q++;
            if (q == count)
                return;
        }
        int k = (int)(count * (Random32() * 2.3283064365386963e-10));
        if (g_crew[list[k]].m_hitPoints >= 0.0f) {
            TickRecovery(list[k]);
            count--;
            for (int j = k; j < count; j++)
                list[j] = list[j + 1];
            n -= 1.0f;
        }
    }
}

// Takes the first fit seaman (low) or petty officer (!low) out of category cat (his record is
// emptied, the index returned); medics (specialisation 7) stay in the quarters 6 / 7.
// FUNCTION: SH3 0x004280b0
int CPageBarracks::FindFreeCrew(int cat, bool low)
{
    CCrewRange* r = &g_CrewRanges[cat];
    for (int i = r->first; i < r->last; i++) {
        if (g_crew[i].id == -1 || g_crew[i].m_healthStatus != 0)
            continue;
        if (g_crew[i].m_qual[0] == 7 && (cat == 6 || cat == 7))
            continue;
        if (low) {
            if (g_crew[i].m_grade > 2)
                continue;
        } else if (g_crew[i].m_grade <= 2) {
            continue;
        }
        g_crew[i].id = -1;
        return i;
    }
    return -1;
}

// MoveCrew with the category's own occupancy: moves record idx into category cat if it has room;
// with `update` also the fatigue step, the category's new skill level and, for records below
// 17, the m_bReassigned mark.  MoveToOfficer is the variant without the skill update.
// FUNCTION: SH3 0x00428140
bool CPageBarracks::MoveToCategory(int cat, int idx, bool update)
{ STAB_RETV(cat < 0, false)   // SH3A-49: no category (cats[] -1 entries)
    int first, slot;
    if (CountUsed(cat) < g_crewSlotPos[g_CampaignMode][cat].y)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1) {
        WriteMessage("iOff = -1\n");
        return false;
    }
    if (CanUseSlot(cat, &slot)) {
        SCrewRec* crew = g_crew;   // as MoveToOfficer
        crew[idx].id = -1;
        crew[slot] = crew[idx];
        crew[slot].id = cat;

        if (update) {
            if (cat != 6 && cat != 7) {
                AddFatigue(slot, cat);
                g_pGame->m_sim->m_gameInfo->m_compState[cat] = GetSkill(cat, &g_pGame->m_sim->m_gameInfo->m_compSkill[cat]);
                m_pSkillBars[cat]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[cat];
            }
            if (idx < 17)
                crew[slot].m_bReassigned = true;
        }
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x00428290
bool CPageBarracks::MoveToOfficer(int cat, int idx)
{
    int first, slot;
    if (CountUsed(cat) < g_crewSlotPos[g_CampaignMode][cat].y)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1) {
        WriteMessage("iOff = -1\n");
        return false;
    }
    if (CanUseSlot(cat, &slot) && (cat != 11 || g_crew[idx].m_healthStatus == 0)) {
        SCrewRec* crew = g_crew;
        crew[idx].id = -1;
        crew[slot] = crew[idx];
        crew[slot].id = cat;

        if (cat != 6 && cat != 7)
            AddFatigue(slot, cat);
        return true;
    }
    return false;
}

// Moves the officer of post a to post b (icons, faces, record), refused with message 0x1a0
// unless `quiet` when b's category is at level 0.99 or more (unusable compartment).
// FUNCTION: SH3 0x00428370
void CPageBarracks::AssignOfficer(int a, int b, bool quiet)
{
    if (m_fCompDamage[MapRankIndex(b)] >= 0.99f) {
        if (!quiet)
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    SwapOfficerIcons(a, b);
    m_pOfficerIcons[b]->m_state = 1;
    m_pOfficerPostFrames[b]->m_state = 0;
    m_nOfficerFace[b] = m_nOfficerFace[a];
    SCrewRec* crew = g_crew; SCrewRec* dst = &crew[b];
    crew[b] = *CrewPtr(a);
    m_pOfficerIcons[a]->m_state = 0;
    CrewPtr(a)->id = -1;
    m_pOfficerPostFrames[a]->m_state = 1;
    dst->id = MapRankIndex(b);
    UpdateOfficer(a);
    UpdateOfficer(b);
}

// Recomputes the skill level (career m_compState[cat], fraction m_compSkill[cat], bar m_pSkillBars) of the
// category of officer post `rank`; the deck post updates bridge, flak and deck gun together.
// FUNCTION: SH3 0x00428480
void CPageBarracks::UpdateRankSkill(int rank)
{
    int k = MapRankIndex(rank);
    if (k != 0 && k != 9 && k != 10) {
        g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
        m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
    } else {
        g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
        m_pSkillBars[0]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[0];
        g_pGame->m_sim->m_gameInfo->m_compState[10] = GetSkill(10, &g_pGame->m_sim->m_gameInfo->m_compSkill[10]);
        m_pSkillBars[10]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[10];
        if (g_CampaignMode == 1 || g_CampaignMode == 2) {
            g_pGame->m_sim->m_gameInfo->m_compState[9] = GetSkill(9, &g_pGame->m_sim->m_gameInfo->m_compSkill[9]);
            m_pSkillBars[9]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[9];
        }
    }
}

// For the quarters (6, 7): m_bQuartersMedic[cat - 6] = whether a fit petty officer or the officer there has
// the quarters' specialisation (7, the medic by the table of GetCrewTarget).
// FUNCTION: SH3 0x00428620
void CPageBarracks::UpdateCategoryMark(int cat)
{
    if (cat == 6 || cat == 7) {
        int t[3];
        t[0] = 0;
        GetCrewTarget(cat, t);
        int target = t[0];
        m_bQuartersMedic[cat - 6] = false;
        for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_grade >= 3 && g_crew[i].m_healthStatus == 0
                && g_crew[i].m_nQual != 0 && g_crew[i].m_qual[0] == target)
                m_bQuartersMedic[cat - 6] = true;
        if (g_crew[cat + 2].id != -1 && g_crew[cat + 2].m_healthStatus == 0 && g_crew[cat + 2].m_nQual != 0)
            for (int j = 0; j < g_crew[cat + 2].m_nQual; j++)
                if (g_crew[cat + 2].m_qual[j] == target)
                    m_bQuartersMedic[cat - 6] = true;
    }
}

// Puts officer a into the empty post cat (with the fatigue step and skill refresh); false when
// the post is taken.  (The message test `cat < 2 && cat > 4` can never be true, as in sh3.exe.)
// FUNCTION: SH3 0x00428710
bool CPageBarracks::FillOfficer(int a, int cat)
{
    if (g_crew[cat].id == -1) {
        AssignOfficer(a, cat, 0);
        int k = MapRankIndex(cat);
        if (cat != 8 && cat != 9)
            AddFatigue(cat, k);
        GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
        m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
        UpdateOfficer(cat);
        return true;
    }
    // SH3A-48 (B, FixBarracksDisplay): "Officer already set!" for an occupied post; posts 2..4 excluded
    // (their caller tries all three and shows the message itself)
    if (STAB_FIX(FixBarracksDisplay) ? (cat < 2 || cat > 4) : (cat < 2 && cat > 4))
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x68));
    return false;
}

// Watch-plan helper: moves fit, rested petty officers of the source categories cats[] whose
// first specialisation suits a target category (GetCrewTarget) there, when the source keeps
// enough skill (need: the source's level times its top threshold, minus his effectiveness) or
// the target is the bridge; if the target is full he swaps with a hurt or tired member there.
// *changed is set when anything moved.
// FUNCTION: SH3 0x004287e0
void CPageBarracks::BalanceSkills(int* cats, int* counts, int* targets, bool* changed)
{
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1)
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_crew[i].id == -1 || g_crew[i].m_grade < 3 || g_crew[i].m_healthStatus != 0 || g_crew[i].m_needsRest
                || (cats[c] == 6 || cats[c] == 7) && g_crew[i].m_qual[0] == 7)
                continue;
            for (int k = 0; k < 12; k++) {
                int tg = targets[k];
                if (tg == -1 || !(m_fCompDamage[tg] < 0.99f) || !(m_fCompFlooding[tg] < 0.99f))
                    continue;
                float eff = (1.0f - (1.0f - g_crewCoefFatigue[g_crew[i].m_grade]) * g_crew[i].m_fatigue)
                          * ((1.0f - g_crewCoefMorale[g_crew[i].m_grade]) * g_crew[i].m_morale + g_crewCoefMorale[g_crew[i].m_grade]);
                int lim = g_crewSlotPos[g_CampaignMode][cats[c]].y;
                int j;
                for (j = 0; j < 12; j++)
                    if (g_compNumberOfCrew[j] == lim)
                        break;
                float need = g_pGame->m_sim->m_gameInfo->m_compSkill[cats[c]] * g_compInterval3[j];
                if (need > eff)
                    need -= eff;
                else
                    need = 0.0f;
                if (g_crew[i].m_grade >= 3 && g_crew[i].m_grade < 6 && g_crew[i].m_nQual != 0) {
                    int t[3];
                    t[0] = 0;
                    GetCrewTarget(tg, t);
                    if (g_crew[i].m_qual[0] == t[0] && (need == 0.0f || need > g_compInterval1[j] || tg == 0)) {
                        if (MoveCrew(tg, i, counts)) {
                            counts[cats[c]]--;
                            counts[targets[k]]++;
                            if (changed)
                                *changed = true;
                            break;
                        }
                        int slot = FindBusy(targets[k]);
                        if (slot != -1 && CanUseSlot(targets[k], &slot)) {
                            SwapCrew(i, slot, -1);
                            if (changed)
                                *changed = true;
                            break;
                        }
                    }
                }
            }
        }
    }
}

// Watch-plan helper: fills weak target categories (skill level below 0.3, or always the deck
// stations 0 / 9 / 10) with fit, rested seamen (low) or petty officers (!low) from the source
// categories; a target that reaches 0.33 is dropped from the list.  t[0] is the specialisation
// that stays in the quarters (BalanceAll passes 7).
// FUNCTION: SH3 0x00428b00
void CPageBarracks::BalanceGive(int* cats, int* counts, int* targets, bool low, int* t, bool* changed)
{ SCrewRec* crew = g_crew;
    int start = 0;
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            int k;
            if (low) {
                if (crew[i].id != -1 && crew[i].m_grade < 3 && crew[i].m_healthStatus == 0 && !crew[i].m_needsRest) {
                    for (k = start; k < 12; k++) {
                        int tg = targets[k];
                        if (tg != -1 && m_fCompDamage[tg] < 0.99f && m_fCompFlooding[tg] < 0.99f
                            && (g_pGame->m_sim->m_gameInfo->m_compState[tg] < 0.3f || tg == 0 || tg == 10 || tg == 9)
                            && MoveCrew(tg, i, counts)) {
                        counts[cats[c]]--;
                        start = k;
                        if (counts[cats[c]] == 0)
                            cats[c] = -1;
                        counts[targets[k]]++;
                        g_pGame->m_sim->m_gameInfo->m_compState[targets[k]] = GetSkill(targets[k], &g_pGame->m_sim->m_gameInfo->m_compSkill[targets[k]]);
                        if (g_pGame->m_sim->m_gameInfo->m_compState[targets[k]] >= 0.33f && targets[k] != 9
                            && targets[k] != 10 && targets[k] != 0)
                            targets[k] = -1;
                        if (changed)
                            *changed = true;
                        break;
                        }
                    }
                }
            } else if (crew[i].id != -1 && crew[i].m_grade >= 3 && crew[i].m_healthStatus == 0 && !crew[i].m_needsRest
                       && (cats[c] != 6 && cats[c] != 7 || crew[i].m_qual[0] != *t)) {
                for (k = start; k < 12; k++) {
                    int tg = targets[k];
                    if (tg != -1 && m_fCompDamage[tg] < 0.99f && m_fCompFlooding[tg] < 0.99f
                        && g_pGame->m_sim->m_gameInfo->m_compState[tg] < 0.3f && MoveCrew(tg, i, counts)) {
                    counts[cats[c]]--;
                    start = k;
                    if (counts[cats[c]] == 0)
                        cats[c] = -1;
                    counts[targets[k]]++;
                    { int& tk = targets[k]; g_pGame->m_sim->m_gameInfo->m_compState[tk] = GetSkill(tk, &g_pGame->m_sim->m_gameInfo->m_compSkill[tk]); }
                    if (g_pGame->m_sim->m_gameInfo->m_compState[targets[k]] >= 0.33f && targets[k] != 9
                        && targets[k] != 10 && targets[k] != 0)
                        targets[k] = -1;
                    if (changed)
                        *changed = true;
                    break;
                    }
                }
            }
            if (cats[c] == -1)   // A3-G1-20 (A; C9b: always): the source category was emptied: the scan went on with g_CrewRanges[-1] and counts[-1]--
                break;
        }
    }
}

// Watch-plan helper: replaces the hurt or tired members of each usable target category by fit,
// rested seamen of the source categories (low; deck gun / flak mount rules kept), or sends them
// to free bunks in the quarters 6 / 7 (!low).  Recomputes each target's skill level.
// FUNCTION: SH3 0x00428eb0
void CPageBarracks::BalanceTake(int* cats, int* counts, int* targets, bool low, int* t, bool* changed)
{   SCrewRec* crew = g_crew;
    for (int k = 0; k < 12; k++) {
        if (targets[k] == -1 || !(m_fCompDamage[targets[k]] < 0.99f))
            continue;
        for (int i = g_CrewRanges[targets[k]].first; i < g_CrewRanges[targets[k]].last; i++) {
            if (g_crew[i].id == -1 || g_crew[i].m_healthStatus == 0 && !g_crew[i].m_needsRest)
                continue;
            bool done = false;
            for (int c = 0; c < 12; c++) {
                int cat = cats[c];
                if (cat == -1 || done)
                    continue;
                for (int j = g_CrewRanges[cat].first; j < g_CrewRanges[cat].last; j++) {
                    if (low) {
                        if (g_crew[j].id != -1 && g_crew[j].m_grade < 3 && g_crew[j].m_healthStatus == 0
                            && !crew[j].m_needsRest) {
                            if ((targets[k] != 9 && cat != 9 || !CareerB()->m_reported[0])
                                && (targets[k] != 10
                                    || !CareerB()->m_reported[GetSpecialType(i - g_CrewRanges[10].first) + 3])
                                && ((STAB_FIX(FixWatchPlanFlakCheck) ? cat : cats[k]) != 10   // SH3A-41 (B, FixWatchPlanFlakCheck): the source category, not cats[k] (k is the target index: GetSpecialType of a non-flak slot read past t[6])
                                    || !CareerB()->m_reported[GetSpecialType(j - g_CrewRanges[10].first) + 3])) {
                                if (SwapCrew(i, j, -1) || !STAB_FIX(FixSwapCrewCategory)) {   // SH3A-42 (B, FixSwapCrewCategory): a refused swap (hurt man into damage control) is not counted as done
                                done = true;
                                if (changed)
                                    *changed = true;
                                }
                            }
                            break;
                        }
                    } else if (crew[j].id == -1 && (cat == 6 || cat == 7)) {
                        if (!SwapCrew(i, j, cat) && STAB_FIX(FixSwapCrewCategory))   // SH3A-42 (B, FixSwapCrewCategory): a refused swap moved nobody
                            continue;
                        counts[targets[k]]--;
                        counts[cats[c]]++;
                        done = true;
                        if (changed)
                            *changed = true;
                        break;
                    }
                }
            }
        }
        g_pGame->m_sim->m_gameInfo->m_compState[targets[k]] = GetSkill(targets[k], &g_pGame->m_sim->m_gameInfo->m_compSkill[targets[k]]);
        if (g_pGame->m_sim->m_gameInfo->m_compState[targets[k]] >= 0.33f && targets[k] != 0 && targets[k] != 9
            && targets[k] != 10)
            targets[k] = -1;
    }
}

// A full watch rotation over the source / target tables of a watch plan button: replace the
// tired and hurt (seamen, then petty officers), then reinforce weak stations (seamen, then
// petty officers); medics (specialisation 7) stay in the quarters.
// FUNCTION: SH3 0x004291a0
void CPageBarracks::BalanceAll(int* cats, int* counts, int* targets, bool* changed)
{
    int t[3] = {7, 0, 0};
    BalanceTake(cats, counts, targets, true, t, changed);
    BalanceTake(cats, counts, targets, false, t, changed);
    BalanceGive(cats, counts, targets, true, t, changed);
    BalanceGive(cats, counts, targets, false, t, changed);
}

// FUNCTION: SH3 0x00429230 (byte-array form, as gameinfo.cpp CGameInfoStream)
inline bool CNetStream::WriteInt(unsigned int v)
{
    if (!error) {
        if (pos + 4 > size)
            error = true;
        else {
            unsigned char* p = buffer + pos;
            p[0] = ((unsigned char*)&v)[3];
            p[1] = ((unsigned char*)&v)[2];
            p[2] = ((unsigned char*)&v)[1];
            p[3] = ((unsigned char*)&v)[0];


            pos += 4;
            return true;
        }
    }
    return false;
}

// Hover help of category k when nothing is selected and no category is chosen: the category
// name (string 0xf5 + k) and its description (0xb4 + k) in the text box m_pInfoText.
// FUNCTION: SH3 0x00429280
void CPageBarracks::ShowPromotionText(int k)
{
    if (m_nSelOfficer == -1 && m_nSelPetty == -1 && m_nSelSeaman == -1) {
        int n = 0;
        for (int i = 0; i < 11; i++)
            if (!CareerB()->m_crewFlags[i + 11])
                n++;
        if (n == 11) {
            if (k < n) {
                char* name = MenuStr(k + 0xf5);
                char* fmt = MenuStr(0x23);
                STAB_DO(StabFmtCut(m_szInfoText, sizeof(m_szInfoText), fmt, "ss", StabSLen(name, MenuStr(k + 0xb4)), name, MenuStr(k + 0xb4))) STAB_ORIG(sprintf(m_szInfoText, fmt, name, MenuStr(k + 0xb4)))   // UI-12
            } else {
                char* name = MenuStr(k + 0xf5);
                char* fmt = MenuStr(0x23);
                STAB_DO(StabFmtCut(m_szInfoText, sizeof(m_szInfoText), fmt, "ss", StabSLen(name, MenuStr(k + 0xb4)), name, MenuStr(k + 0xb4))) STAB_ORIG(sprintf(m_szInfoText, fmt, name, MenuStr(k + 0xb4)))   // UI-12
            }
            m_pInfoText->MoveTo(290.0f, 316.0f, 390.0f, 167.0f, 0.0f);
            m_pInfoText->m_firstLine = 0;
            m_szInfoState[0] = 0;
            char* t = m_szInfoTime; t[0] = 0;   // through a pointer: keeps the m_pInfoText reload below the store (fitted)
            m_pInfoText->m_state = 1;
            m_pInfoState->m_state = 1;
            m_pInfoTime->m_state = 1;
        }
    }
}

// Recomputes the skill level of the category of officer post `rank` (or, for rank -1, of the
// category that crew slot cat belongs to).
// FUNCTION: SH3 0x004293e0
void CPageBarracks::UpdateSkill(int rank, int cat)
{
    int k = rank != -1 ? MapRankIndex(rank) : -1;
    if (k == -1)
        GetCategoryUsed(cat, &cat, &k);
    g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
    m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
}


inline int FindEmptyInl(int cat)
{
    int last = g_CrewRanges[cat].last - 1;
    int i;
    for (i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id == -1)
            break;
    if (i == last + 1)
        i = -1;
    return i;
}

// Breaks up the damage control team: its officer (post 11) takes a free post 2..7 or 0, its
// crew goes to the quarters 6, 7, then category 1, then the posts of categories 0, 3, 4, 5.
// (name invented)
// FUNCTION: SH3 0x00429490
void CPageBarracks::PlaceSpecialists()
{
    int i;
    if (g_crew[11].id != -1) {
        for (i = 2; i < 8; i++) {
            if (g_crew[i].id == -1) {
                SCrewRec* crew = g_crew;
                crew[i] = crew[11];
                crew[i].id = MapRankIndex(i);
                crew[11].id = -1;
                goto done;
            }
        }
        if (g_crew[0].id == -1) {
            g_crew[0] = g_crew[11];
            g_crew[0].id = MapRankIndex(0);
            g_crew[11].id = -1;
        }
    }
done:
    for (i = g_CrewRanges[11].first; i < g_CrewRanges[11].last; i++) {
        if (g_crew[i].id == -1)
            continue;
        if (CountUsedInl(6) < g_crewSlotPos[g_CampaignMode][6].y) {
            int slot = FindEmptyInl(6);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_crew;
                crew[i].id = -1;
                crew[slot] = crew[i];
                crew[slot].id = 6;

                continue;
            }
        }
        if (CountUsedInl(7) < g_crewSlotPos[g_CampaignMode][7].y) {
            int slot = FindEmptyInl(7);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_crew;
                crew[i].id = -1;
                crew[slot] = crew[i];
                crew[slot].id = 7;

                continue;
            }
        }
        if (CountUsedInl(1) < g_crewSlotPos[g_CampaignMode][1].y) {
            int first, last;
            int slot = FindEmpty2(1, &first, &last, i - 13);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_crew;
                crew[i].id = -1;
                crew[slot] = crew[i];
                crew[slot].id = 1;

                AddFatigue(slot, 1);
                continue;
            }
        }
        if (!MoveToOfficer(0, i) && !MoveToOfficer(3, i) && !MoveToOfficer(4, i))
            MoveToOfficer(5, i);
    }
}

// Ends the modal drag of crew slot idx (puts its icon back, releases the input).
// FUNCTION: SH3 0x004297e0
void CPageBarracks::DropSelection(int idx)
{
    int sel = m_nDragSlot;
    if (sel == idx && !m_bDraggingOfficer) {
        int a;
        GetSelection(sel, &a, &idx);
        ShowCrewIcons(sel, a, idx);
        g_MenuInput.RestoreModal();
        m_bDragging = false;
        m_nDragSlot = -1;
    }
}

// RefreshCrewIfDue for every crew and officer record: the whole crew is lost.  (name invented)
// FUNCTION: SH3 0x00429850
void CPageBarracks::RefreshAll()
{
    int i;
    for (int c = 0; c < 12; c++) {
        int last = g_CrewRanges[c].last - 1;
        for (i = g_CrewRanges[c].first; i <= last; i++) {
            if (g_crew[i].id != -1) {
                if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                    RefreshCrewIfDue(i);
                else if (g_crew[i].m_hitPoints > 0.0f)
                    RefreshCrew(i);
                else if (g_crew[i].m_hitPoints == 0.0f) {
                    g_crewWoundedCount = --m_nWounded;
                    RefreshCrew(i);
                }

            }
        }
    }
    for (i = 0; i < 13; i++) {
        if (g_crew[i].id != -1) {
            if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                RefreshCrewIfDue(i);
            else if (g_crew[i].m_hitPoints > 0.0f)
                RefreshCrew(i);
            else if (g_crew[i].m_hitPoints == 0.0f) {
                g_crewWoundedCount = --m_nWounded;
                RefreshCrew(i);
            }

        }
    }
}

// Redraws the slot icons of category cat (member frame, specialisation, rest mark, grade bar;
// empty slots frame 12); categories the boat class lacks are skipped.
// FUNCTION: SH3 0x00429940
void CPageBarracks::RefreshCategory(int cat)
{
    int last = g_CrewRanges[cat].last - 14;
    for (int i = g_CrewRanges[cat].first - 13; i <= last; i++) {
        if ((cat == 8 || cat == 9) && (g_CampaignMode == 0 || g_CampaignMode == 3))
            return;
        SCrewRec* r = &g_crew[i + 13];
        if (r->id != -1) {
            ShowCrew(i);
            m_pSlotFigures[i]->m_state = 1;
            m_pSlotSpecIcons[i]->m_current = r->m_nQual ? r->m_qual[0] : -1;
            m_pSlotSpecIcons[i]->m_state = r->m_nQual != 0;
            m_pSlotRestMarks[i]->m_state = r->m_needsRest != 0;
            m_pSlotFigures[i]->m_barFrame = r->m_grade < 3 ? 6 : 4;
            DropSelection(i);
        } else {
            m_pSlotFigures[i]->m_state = 1;
            m_pSlotFigures[i]->m_current = 12;
            m_pSlotRestMarks[i]->m_state = 0;
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && i < 15) {
                if (m_nPendingWatch == 2 && ((bool (*)())IsPlayerHullAboveWater)() || m_pCategoryFrames[cat]->m_state == 1)
                    m_pSlotFigures[i]->m_state = 1;
                else
                    m_pSlotFigures[i]->m_state = 0;
            }
            if (!(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) && cat == 11)
                m_pSlotFigures[i]->m_state = 0;
            DropSelection(i);
            m_pSlotSpecIcons[i]->m_state = 0;
        }
    }
}

// When m_bRedrawAll is set: redraws all categories and recomputes their skill levels once.
// FUNCTION: SH3 0x00429b10
void CPageBarracks::ApplySkills()
{
    if (m_bRedrawAll) {
        for (int i = 0; i < 12; i++) {
            RefreshCategory(i);
            g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
            m_pSkillBars[i]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[i];
        }
        m_bRedrawAll = false;
    }
}

// Redraws category cat and its officer post(s) (and damage control when it works there).
// FUNCTION: SH3 0x00429bb0
void CPageBarracks::SelectOfficer(int cat)
{
    RefreshCategory(cat);
    if (g_dcCategory == cat) {
        RefreshCategory(11);
        UpdateOfficer(11);
    }
    int slot = OfficerSlot(cat);
    if (slot == -1) {
        WriteMessage("page_barracks->invalid officer index\n");
        return;
    }
    UpdateOfficer(slot);
    if (cat == 2) {
        UpdateOfficer(3);
        UpdateOfficer(4);
    }
}

// Decay (0x41df60) once more: lowers *value by the work rate of strength dt.
// FUNCTION: SH3 0x00429c40
void CPageBarracks::DecaySkill(float dt, int unused, float* value)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_gameInfo->m_bSilentRunning) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            *value -= d * (1.0f / 60.0f);
            if (*value < 0.0f)
                *value = 0.0f;
        }
    }
}

// Damage view gauges of compartment i for value v: the bar frame (SetGaugeBar) and the icon
// frame m_pDamageIcons[i] (2 / 5 / 8 for < 0.6, < 0.99, >= 0.99; +2 where damage control works).
// SetGauge2 also stores v in m_fCompDamage[i].
// FUNCTION: SH3 0x00429cc0
void CPageBarracks::SetGauge(int i, float v)
{
    if (i != -1) {
        SetGaugeBar(v, &m_pDamageGauges[i]->m_current, i, 0);
        int* p = &m_pDamageIcons[i]->m_current;
        if (v > 0.0f) {
            if (v < 0.6f)
                *p = 2;
            else if (v < 0.99f)
                *p = 5;
            else if (v >= 0.99f)
                *p = 8;
            if (i == g_dcCategory)
                *p += 2;
        }
    }
}

// FUNCTION: SH3 0x00429d70
void CPageBarracks::SetGauge2(float v, int i)
{
    if (i != -1) {
        SetGaugeBar(v, &m_pDamageGauges[i]->m_current, i, 0);
        int* p = &m_pDamageIcons[i]->m_current;
        if (v > 0.0f) {
            if (v < 0.6f)
                *p = 2;
            else if (v < 0.99f)
                *p = 5;
            else if (v >= 0.99f)
                *p = 8;
            if (i == g_dcCategory)
                *p += 2;
        }
        m_fCompDamage[i] = v;
    }
}

// Repairs (despite the invented name "Train"): the damage-control functions 0x429e20..0x42a770.
// TrainOfficer: once the work accumulator *acc reaches 1, the compartment's damage m_fCompDamage[cat] and
// *out are lowered at the work rate of the compartment's crew strength (career m_compSkill[cat], plus
// the damage control team's m_compSkill[11] when it works there, g_dcCategory); when the damage reaches 0
// a "repaired" entry (string 0x2c3) goes to the patrol log.
// FUNCTION: SH3 0x00429e20
void CPageBarracks::TrainOfficer(float* p, int cat, float* acc, float* out)
{
    float s = g_pGame->m_sim->m_gameInfo->m_compSkill[cat];
    if (*acc >= 1.0f) {
        *acc = 0;
        if (g_dcCategory == cat)
            s += g_pGame->m_sim->m_gameInfo->m_compSkill[11];
        CREWMOD_REPAIR_S(SH3RK_COMPARTMENT, cat, -1, m_fCompDamage[cat], s)
        DecayMorale(s, cat);
        Decay(s, out);
        if ((*p = m_fCompDamage[cat]) == 0.0f) {
            long date, time;
            GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
            char* fmt = MenuStr(0x2c3);
            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(cat + 0x27c)), MenuStr(cat + 0x27c))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(cat + 0x27c))) long t = time; long d = date;  // UI-12
            if (CareerInfo()->IsCrewSlotFilled(0))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, 0, d, t, 0));
            CREWMOD_REPAIRED(SH3RK_COMPARTMENT, cat, -1)
        }
    }
}

// Whether compartment cat has enough able hands to repair: crew + officers (+ the damage
// control team when it works there) not kind 2, at least 2 (4 in category 3).
// FUNCTION: SH3 0x00429f90
bool CPageBarracks::IsCategoryFull(int cat)
{
    int c = CountCategory(cat);
    int n = CountOfficers(cat) + c;
    if (g_dcCategory == cat) {
        int k = CountCategory(11);
        int m = 0;
        if (g_crew[11].id != -1 && g_crew[11].m_healthStatus != 2)
            m = 1;
        if (g_crew[12].id != -1 && g_crew[12].m_healthStatus != 2)
            m++;
        n += m + k;
    }
    if (n >= 2 && cat != 3 || cat == 3 && n >= 4)
        return true;
    return false;
}

// Repairs compartment cat (TrainOfficer) if it is damaged but not destroyed (0 < m_fCompDamage < 0.99),
// someone works on it and IsCategoryFull; the deck categories (0, 9, 10) also need career flag
// m_bSurfaced.  Otherwise the accumulator is reset.
// FUNCTION: SH3 0x0042a020
void CPageBarracks::TryTrainOfficer(float* p, int cat, float* acc, float* out)
{
    if (m_fCompDamage[cat] < 0.99f && m_fCompDamage[cat] > 0.0f) {
        CCareer* c = CareerB();
        if (g_pGame->m_sim->m_gameInfo->m_compSkill[cat] != 0.0f
            || g_dcCategory == cat && g_pGame->m_sim->m_gameInfo->m_compSkill[11] != 0.0f) {
            if (IsOfficerCat(cat)) {
                if (c->m_reported[6] && IsCategoryFull(cat)) {
                    TrainOfficer(p, cat, acc, out);
                    return;
                }
                *acc = 0;
                return;
            }
            if (IsCategoryFull(cat))
                TrainOfficer(p, cat, acc, out);
            return;
        }
    }
    *acc = 0;
}

// Repairs equipment item k of compartment cat: like TrainOfficer for the item's damage *p (also
// published in g_gaugeRecord2 for the simulation); at 0 the item's "repaired" log entry is posted
// (GetItemLogInfo gives the log slot and string).  TryTrainItem applies the same conditions as
// TryTrainOfficer (deck subsystems: IsSpecialItem).
// FUNCTION: SH3 0x0042a130
void CPageBarracks::TrainItem(float* p, int k, int cat, float* acc, int item)
{
    if (item != -1) {
        // SH3A-59 (B, FixDuplicateItemRepair): the second of two identical units (item 0x12 / 0x14, see
        // UpdateCrew): its own g_gaugeRecord2 slot and its own name in the "repaired" entry (the names as
        // UpdateCrew's "damaged" entry gives them)
        if (*acc >= 1.0f) {
            *acc = 0;
            if (g_dcCategory == cat)
                CP_BARRACKS_REPAIR_DECAY(Decay, CREWMOD_REPAIR(SH3RK_ITEM, cat, item, *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat] + g_pGame->m_sim->m_gameInfo->m_compSkill[11]), p);
            else
                CP_BARRACKS_REPAIR_DECAY(Decay, CREWMOD_REPAIR(SH3RK_ITEM, cat, item, *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat]), p);
            SetGauge(cat, *p);
            g_gaugeRecord2[item] = *p;
            if (*p == 0.0f) {
                long date, time;
                GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
                int slot, text;
                GetItemLogInfo(k, &slot, &text);
                int id = item + 0x1c3;
                if (g_CampaignMode == 3 && item == 0x12)
                    id = 0x1c5;
                else if (g_CampaignMode == 3 && item == 0x14)
                    id = 0x1d2;
                STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), MenuStr(text), "s", StabSLen(MenuStr(id)), MenuStr(id))) STAB_ORIG(sprintf(m_szLogBuf, MenuStr(text), MenuStr(id)))   // UI-12
                if (slot != -1 && CareerInfo()->IsCrewSlotFilled(slot))
                    PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, slot, date, time, 0));
                CREWMOD_REPAIRED(SH3RK_ITEM, cat, item)
            }
        }
        return;
    }
    if (*acc >= 1.0f) {
        *acc = 0;
        if (g_dcCategory == cat)
            CP_BARRACKS_REPAIR_DECAY(Decay, CREWMOD_REPAIR(SH3RK_ITEM, cat, g_itemEquipIdx[k], *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat] + g_pGame->m_sim->m_gameInfo->m_compSkill[11]), p);
        else
            CP_BARRACKS_REPAIR_DECAY(Decay, CREWMOD_REPAIR(SH3RK_ITEM, cat, g_itemEquipIdx[k], *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat]), p);
        SetGauge(cat, *p);
        if (g_itemEquipIdx[k] != -1)
            g_gaugeRecord2[g_itemEquipIdx[k]] = *p;
        if (*p == 0.0f) {
            long date, time;
            GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
            int slot, text;
            GetItemLogInfo(k, &slot, &text); int id = g_itemEquipIdx[k] + 0x1c3;
            char* fmt = MenuStr(text);
            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(id)), MenuStr(id))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(id))) int s = slot; long t = time; long d = date;  // UI-12
            if (s != -1 && CareerInfo()->IsCrewSlotFilled(s))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, s, d, t, 0));
            CREWMOD_REPAIRED(SH3RK_ITEM, cat, g_itemEquipIdx[k])
        }
    }
}

// FUNCTION: SH3 0x0042a2d0
void CPageBarracks::TryTrainItem(float* v, int k, int cat, float* out, int item)
{
    if (*v < 1.0f && *v > 0.0f) {
        CCareer* c = CareerB();
        if (g_pGame->m_sim->m_gameInfo->m_compSkill[cat] != 0.0f
            || g_dcCategory == cat && g_pGame->m_sim->m_gameInfo->m_compSkill[11] != 0.0f) {
            if (IsSpecialItem(g_itemEquipIdx[k])) {   // (SH3A-59: the unit's kind, the same for both units)
                if (c->m_reported[6] && IsCategoryFull(cat)) {
                    TrainItem(v, k, cat, out, item);
                    return;
                }
                *out = 0;
                return;
            }
            if (IsCategoryFull(cat))
                TrainItem(v, k, cat, out, item);
            return;
        }
    }
    *out = 0;
}

// Per-tick update of a damaged equipment item (its damage value at *item->m_pBoundDamage): copies it to
// g_gaugeRecord2, accumulates repair work time, repairs it, updates the gauge and colour, and posts
// the "damaged" (0x279) / "destroyed" (0x27a, at 0.99) log entries once each (m_bDamagedLogged / m_bDestroyedLogged).
// FUNCTION: SH3 0x0042a3e0
void CPageBarracks::UpdateItem(CSimAttached* item, int k, int cat, int* count, int n, int base, float add, long date, long time)
{
    if ((unsigned)(n + k - base) >= 0x2c)   // C9b: no gauge for this item (tower 8 on a XXI): not updated
        return;
    g_gaugeRecord2[n + k - base] = *item->m_pBoundDamage;
    g_itemTrainTime[g_itemEquipIdx[k]] += add;
    int idx = n + k - base;
    TryTrainItem(item->m_pBoundDamage, k, cat, &g_itemTrainTime[g_itemEquipIdx[k]]);
    CareerB()->m_crewFlags[g_itemEquipIdx[k] + 22] = true;
    SetGauge(cat, *item->m_pBoundDamage);
    if (cat == 10)
        CareerB()->m_reported[GetSpecialType(k - base) + 3] = false;
    else
        CareerB()->m_crewFlags[cat * 3 - base + k + 39] = 0;
    if (*item->m_pBoundDamage != 0.0f) {
        SetItemColor(g_itemEquipIdx[k], true, *item->m_pBoundDamage);
        (*count)++;
        float* v = item->m_pBoundDamage;
        if (*v < 0.99f && !m_bDamagedLogged[idx]) {
            char* fmt = MenuStr(0x279);
            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(idx + 0x1c3)), MenuStr(idx + 0x1c3))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(idx + 0x1c3)))   // UI-12
            if (CareerInfo()->IsCrewSlotFilled(2))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, 2, date, time, 0));
            m_bDamagedLogged[idx] = true;
            return;
        }
        if (*v >= 0.99f && !m_bDestroyedLogged[idx]) {
            char* fmt = MenuStr(0x27a);
            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(idx + 0x1c3)), MenuStr(idx + 0x1c3))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(idx + 0x1c3)))   // UI-12
            if (CareerInfo()->IsCrewSlotFilled(2))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, 2, date, time, 0));
            m_bDestroyedLogged[idx] = true;
            CareerB()->m_crewFlags[cat * 3 - base + k + 39] = 1;
            CareerB()->m_crewFlags[g_itemEquipIdx[k] + 22] = false;
            return;
        }
        if (*item->m_pBoundDamage >= 0.99f)
            CareerB()->m_crewFlags[g_itemEquipIdx[k] + 22] = false;
    } else {
        m_bDamagedLogged[idx] = false;
        m_bDestroyedLogged[idx] = false;
        int t = g_itemEquipIdx[k];
        m_pItemPictures[t]->m_state = 0;
        ColorToQuat(0xffffffff, *(Quat*)m_pItemPictures[t]->m_tint, true);
    }
}

// Applies new damage (*open) and flooding (*closed) values (0..1) of compartment cat (boat
// compartment comp).  A compartment that becomes destroyed (>= 0.99) or flooded loses all its
// crew, officers and the damage control team working there.  Any rise of the damage causes
// casualties: (rise) * the career's casualty factor for enclosed (categories 1..7, 11),
// partially open (bridge 0; flak 10 when one of the gun types 2, 3, 5, 7, 9, 10 is installed) or
// open compartments (deck gun 9, flak 10) * the compartment's crew capacity, handed to
// RecoverCrew as hits.  (parameter names invented: open = damage, closed = flooding)
// FUNCTION: SH3 0x0042a770
void CPageBarracks::UpdateCompartment(int comp, float* open, int cat, float* closed)
{
    int i;
    if (cat < 0 || cat > 11) {
        WriteMessage("page_barracks->invalid index_comp\n");
        return;
    }
    if (*open >= 0.99f && m_fCompDamage[cat] != *open || *closed >= 0.99f && m_fCompFlooding[cat] != *closed) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
            RefreshCrewIfDue(i);
        int slot = OfficerSlot(cat);
        if (slot == -1) {
            WriteMessage("page_barracks->invalid officer index\n");
            return;
        }
        if (cat != 9 && cat != 10)
            RefreshCrewIfDue(slot);
        if (cat == 2)
            for (int j = 1; j < 3; j++)
                RefreshCrewIfDue(j + slot);
        if (g_dcCategory == cat) {
            if (STAB_FIX(FixDamageControlCasualties)) {   // SH3A-39 (B, FixDamageControlCasualties): the whole team (107 ..), not 0x6d ..
                for (i = g_CrewRanges[11].first; i < g_CrewRanges[11].last; i++)
                    RefreshCrewIfDue(i);
            } else
            for (i = 0x6d; i < g_crewSlotPos[g_CampaignMode][11].y + 0x6d; i++)
                RefreshCrewIfDue(i);
            if (g_crew[11].id != -1) {
                if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                    RefreshCrewIfDue(11);
                else if (g_crew[11].m_hitPoints > 0.0f)
                    RefreshCrew(11);
                else if (g_crew[11].m_hitPoints == 0.0f) {
                    g_crewWoundedCount = --m_nWounded;
                    RefreshCrew(11);
                }
            }
        }

        m_fCompDamage[cat] = *open;
        for (i = 0; i < m_nCatItems[cat][15]; i++)
            g_gaugeRecord2[m_nCatItems[cat][i]] = 1.0f;
        m_fCompFlooding[cat] = *closed;
        SelectOfficer(cat);
    }
    if (*open > m_fCompDamage[cat]) {
        STAB_RET(!g_pSubWeapon || !g_pSubWeapon->GetSelectionA()) CZoneType* cp = &g_pSubWeapon->GetSelectionA()->m_pTypes[comp];   // SH3A-60
        int cap = cp->m_nHitPoints;
        CGameInfo* c = g_pGame->m_sim->m_gameInfo;
        bool open2 = false;
        for (i = 0; i < 9; i++) {
            int g = (&c->m_guns[1])[i];
            if (g == 2 || g == 3 || g == 5 || g == 7 || g == 9 || g == 10)
                open2 = true;
        }
        if (cat >= 1 && cat < STAB_FIX_SEL(FixAftRoomCasualties, 9, 8) || cat == 11)   // A3-G1-21 (B): category 8 (aft torpedo room, VII / IX) matched no arm
            RecoverCrew((*open - m_fCompDamage[cat]) * c->m_enclosedComp * cap, cat);
        else if (cat == 0 || cat == 10 && open2)
            RecoverCrew((*open - m_fCompDamage[cat]) * c->m_partiallyOpenComp * cap, cat);
        else if (cat == 10 || cat == 9)
            RecoverCrew((*open - m_fCompDamage[cat]) * c->m_openComp * cap, cat);
        SelectOfficer(cat);
    }
    if (cat != 11)
        m_fCompDamage[cat] = *open;
}

// Moves the able crew of category `from` into category `to` (petty officers with a suitable
// specialisation first, then seamen; medics stay in the quarters).  Without `force` it refuses
// with a message when `to` is destroyed (0x1a0) or flooded (0x17d), `from` is empty (0x19b) or
// `to` is full (0x196).  *done is set when anybody moved.
// FUNCTION: SH3 0x0042aae0
bool CPageBarracks::TransferCrew(int from, int to, bool* done, bool force, bool allow)
{
    *done = false;
    if (m_fCompDamage[to] >= 0.99f && !force) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        *done = false;
        return false;
    }
    if (m_fCompFlooding[to] >= 0.99f) {
        if (!force) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x17d));
            *done = false;
            return false;
        }
    } else if (!force) {
        if (CountUsed(from) == 0) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19b));
            return false;
        }
        if (CountUsed(to) == g_crewSlotPos[g_CampaignMode][to].y) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x196));
            return false;
        }
    }
    int i;
    for (i = g_CrewRanges[from].first; i < g_CrewRanges[from].last; i++)
        if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && (g_crew[i].m_qual[0] != 7 || from != 6 && from != 7)
            && g_crew[i].m_grade >= 3 && HasTarget(i, to) && (force || allow) && MoveToOfficer(to, i))
            *done = true;
    for (i = g_CrewRanges[from].first; i < g_CrewRanges[from].last; i++)
        if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && (g_crew[i].m_qual[0] != 7 || from != 6 && from != 7)
            && g_crew[i].m_grade < 3 && (force || allow) && MoveToOfficer(to, i))
            *done = true;
    return true;
}

// Sends the crew of category cat (its first 8 slots, or all with `all`) to rest in the quarters
// 6 or 7 when they are usable.  (name invented; nothing is promoted)
// FUNCTION: SH3 0x0042ad00
void CPageBarracks::TryPromote(int cat, bool* done, bool all)
{
    int i;
    if (!all) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].first + 8; i++) {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2) {
                if (m_fCompDamage[6] < 0.99f && m_fCompFlooding[6] < 0.99f && MoveToOfficer(6, i)) *done = true;
                else if (m_fCompDamage[7] < 0.99f && m_fCompFlooding[7] < 0.99f && MoveToOfficer(7, i))
                    *done = true;
            }
        }
    } else {
        i = g_CrewRanges[cat].first; if (i < g_CrewRanges[cat].last) { do {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2) {
                if (m_fCompDamage[6] < 0.99f && m_fCompFlooding[6] < 0.99f && MoveToOfficer(6, i)
                    || m_fCompDamage[7] < 0.99f && m_fCompFlooding[7] < 0.99f && MoveToOfficer(7, i))
                    *done = true;
            }
        } while (++i < g_CrewRanges[cat].last); }
    }
}
inline void BkUpdateSkill(CPageBarracks* pg, const int& cat) { g_pGame->m_sim->m_gameInfo->m_compState[cat] = pg->GetSkill(cat, &g_pGame->m_sim->m_gameInfo->m_compSkill[cat]); pg->m_pSkillBars[cat]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[cat]; }   // the skill updates of FillSecondOfficer and DropCrew as one helper
// When the officer of post 2 is hurt: moves him to the first free post of the list below, then
// brings the first fit officer of those posts into post 2.
// FUNCTION: SH3 0x0042aea0
void CPageBarracks::FillSecondOfficer()
{ SCrewRec* crew = g_crew;
    int slots[10] = { 8, 9, 5, 6, 7, 10, 11, 3, 4, 0 };
    if (crew[2].id != -1 && crew[2].m_healthStatus != 0) {
        int i;
        for (i = 0; i < 10; i++) {
            if (crew[slots[i]].id == -1) {
                AssignOfficer(2, slots[i], true);
                g_pGame->m_sim->m_gameInfo->m_compState[2] = GetSkill(2, &g_pGame->m_sim->m_gameInfo->m_compSkill[2]); m_pSkillBars[2]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[2];

                break;
            }
        }
        if (STAB_SEL(i != 10 && crew[2].id == -1, i != 10)) {   // SH3A-51: the hurt second officer was overwritten when AssignOfficer refused the move
            for (i = 0; i < 10; i++) {
                if (crew[slots[i]].id != -1 && crew[slots[i]].m_healthStatus == 0) {
                    AssignOfficer(slots[i], 2, true);
                    g_pGame->m_sim->m_gameInfo->m_compState[slots[i]] = GetSkill(slots[i], &g_pGame->m_sim->m_gameInfo->m_compSkill[slots[i]]); m_pSkillBars[slots[i]]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[slots[i]];


                    return;
                }
            }
        }
    }
}

// MessageNet save/load of the page's crew state (ISaveLoad, through InstantSave): the casualty
// counters, the per-compartment damage / flooding levels, the 44 item values and the flag
// arrays, in a fixed order; floats are written as their four bytes.
// FUNCTION: SH3 0x0042b060
void CPageNetObject::Serialize(MsgNet::CMsgStream* stream)
{
    CBarracksStream* s = (CBarracksStream*)stream;
    int i;
    s->SerializeInt(&m_nWounded);
    s->SerializeInt(&m_nLost);
    s->SerializeInt(&m_nLastWounded);
    s->SerializeInt(&m_nLastLost);
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_fCompDamage[i]);
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_fCompFlooding[i]);
    for (i = 0; i < 44; i++)
        s->SerializeFloat(&m_fNetItemValues[i]);
    s->SerializeInt(&m_nNetValue0);
    s->SerializeInt(&m_nNetValue1);
    s->SerializeInt(&m_nNetValue2);
    s->SerializeFloat(&m_fNetValue);
    s->SerializeByte(&m_bGunCrewToBridge);
    for (i = 0; i < 44; i++)
        s->SerializeByte(&m_netItemBytes0[i]);
    for (i = 0; i < 44; i++)
        s->SerializeByte(&m_netItemBytes1[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_netCatBytes0[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_netCatBytes1[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_netCatBytes2[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_netCatBytes3[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_netCatBytes4[i]);
    s->SerializeInt(&m_nNetValue3);
    s->SerializeByte(&m_bNetFlag0);
    s->SerializeByte(&m_bNetFlag1);
    s->SerializeByte(&m_bNetFlag2);
    s->SerializeByte(&m_bNetFlag3);
    m_bSerialized = true;
    m_unused_1f8 = false;
}

// Drop of officer candidate idx from the pool onto an officer post (`officer`: onto the panel,
// the first free post is taken).  Refusals with a message: post taken (0x68), the boat class's
// NrMaxOff reached (0x65), not enough renown (0x69; renown <= 0 is not checked); then the
// player is asked (string 100) before HireOfficer.  Category 2 has three posts (2..4).
// FUNCTION: SH3 0x0042c770
void CPageBarracks::HireFromPoolAsk(int idx, bool officer)
{
    m_nSelPoolOfficer = idx;
    int k = -1;
    if (officer) {
        if (m_pOfficerIcons[8]->m_state == 0)
            k = 8;
        else if (m_pOfficerIcons[9]->m_state == 0)
            k = 9;
        else if (STAB_FIX(FixHireOfficerPost)) {   // A3-G1-23 (B): every post 0..10 the boat class shows, not only 8, 9 and 0 (the button did nothing with those three taken)
            for (int i = 0; i < 11; i++)
                if (m_pOfficerIcons[i]->m_state == 0 && g_crewSlotPos[g_CampaignMode][MapRankIndex(i)].x != 0) {
                    k = i;
                    break;
                }
        } else {
            int i = 0; do { if (i >= 11 || m_pOfficerIcons[i]->m_state) break; k = i; i++; } while (i != 1);
        }
    } else {
        k = HitOfficer(true);
    }
    if (k == -1 || k >= 11) {
        m_nSelPoolOfficer = -1;
        ShowPoolPage(idx);
        return;
    }
    if (m_pOfficerIcons[k]->m_state == 1 && k != 2
        || k == 2 && m_pOfficerIcons[k]->m_state == 1 && m_pOfficerIcons[k + 1]->m_state == 1 && m_pOfficerIcons[k + 2]->m_state == 1) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x68));
        ShowPoolPage(idx);
        return;
    }
    if (g_nOfficers + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxOff) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x65));
        ShowPoolPage(idx);
        return;
    }
    if ((g_PlayerRenown > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[idx].m_renown > 0.0f)) && g_PlayerRenown < g_CrewPools[g_CrewPoolSel].e[idx].m_renown) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        ShowPoolPage(idx);
        return;
    }
    if (g_pExitPrompt_r3->Ask(0, MenuStr(100), 1) == 1) {
        ShowPoolPage(idx);
        return;
    }
    if (m_pOfficerIcons[k]->m_state == 1 && m_pOfficerIcons[k + 1]->m_state == 1 && k == 2)
        HireOfficer(4);
    else if (m_pOfficerIcons[k]->m_state == 1 && k == 2)
        HireOfficer(3);
    else
        HireOfficer(k);
    UpdateRankSkill(k);
    m_bRedrawAll = true;
    ShowPoolPage(idx);
    return;
}

// Drop of pool entry idx (petty officer list when `high`, else seaman list) onto a category box
// (or, with `any`, into the first category with a free slot: quarters 6, 7, then 0..5, 8..10).
// Refusals: NrMaxPO (0x6a) / NrMaxSeamen (0x6c) of the boat class, renown (0x69), category full
// (0x6b); then the confirmation and HireFromPool.
// FUNCTION: SH3 0x0042c960
void CPageBarracks::HireCrewAsk(int idx, bool high, bool any)
{
    int cat = -1;
    bool found = false;
    int i;
    if (any) {
        for (i = g_CrewRanges[6].first; i <= g_CrewRanges[6].last - 1; i++)
            if (g_crew[i].id == -1) {
                cat = 6;
                found = true;
            }
        if (!found) {
            for (i = g_CrewRanges[7].first; i <= g_CrewRanges[7].last - 1; i++)
                if (g_crew[i].id == -1) {
                    cat = 7;
                    found = true;
                }
            if (!found) {

                int c;
                for (c = 0; c < 6; c++)
                    for (i = g_CrewRanges[c].first; i <= g_CrewRanges[c].last - 1; i++)
                        if (g_crew[i].id == -1) {
                            cat = c;
                            found = true;
                        }
                if (!found)
                    for (c = 8; c < 11; c++)
                        for (i = g_CrewRanges[c].first; i <= g_CrewRanges[c].last - 1; i++)
                            if (g_crew[i].id == -1)
                                cat = c;
            }
        }
    } else {
        cat = HitOfficer(false);
    }
    if (cat == -1) {
        ShowPoolEntry(idx, high);
        return;
    }
    if (g_nPettyOfficers + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxPO && high) {
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6a));
        return;
    }
    if ((g_PlayerRenown > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[32 + m_nPoolScroll[1] + m_nSelPoolPetty].m_renown > 0.0f)) && g_PlayerRenown < g_CrewPools[g_CrewPoolSel].e[32 + m_nPoolScroll[1] + m_nSelPoolPetty].m_renown && high) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        return;
    }
    if (g_nSeamen + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxSeamen && !high) {
        ShowPoolEntry(idx, false);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6c));
        return;
    }
    if ((g_PlayerRenown > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[62 + m_nPoolScroll[2] + m_nSelPoolSeaman].m_renown > 0.0f)) && g_PlayerRenown < g_CrewPools[g_CrewPoolSel].e[62 + m_nPoolScroll[2] + m_nSelPoolSeaman].m_renown && !high) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        ShowPoolEntry(idx, false);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        return;
    }
    if (CountUsedInl(cat) == g_crewSlotPos[g_CampaignMode][cat].y) {
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6b));
        return;
    }
    if (g_pExitPrompt_r3->Ask(0, MenuStr(100), 1) == 1) {
        ShowPoolEntry(idx, high);
        return;
    }
    int a, b;
    HireFromPool(m_nPoolScroll[m_nPoolTab] + idx, FindEmpty(cat, &a, &b, m_nPoolScroll[m_nPoolTab] + idx, high), cat, high);

    g_pGame->m_sim->m_gameInfo->m_compState[cat] = GetSkill(cat, &g_pGame->m_sim->m_gameInfo->m_compSkill[cat]);
    m_pSkillBars[cat]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[cat];
    ShowPoolEntry(idx, high);
    m_bRedrawAll = true;
}

// With `apply`: recomputes the skill level of category i and redraws it.
// FUNCTION: SH3 0x0042cd40
void CPageBarracks::ApplySkill(int i, bool apply)
{
    if (apply) {
        g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
        m_pSkillBars[i]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[i];
        RefreshCategory(i);
    }
}

// Healing tick of quarters cat (6 or 7): with a medic there (UpdateCategoryMark), every wounded
// member (kind 1) and the officer gain 1 health (at least 1) and are fit again (kind 0, wounded
// counter -1) when their health reaches the grade's full value g_crewHp; fit members regain
// 2 health per tick up to that value, medic or not.
// FUNCTION: SH3 0x0042cdc0
void CPageBarracks::TickCategory(int cat)
{
    UpdateCategoryMark(cat);
    int i; SCrewRec* crew = g_crew;
    if (m_bQuartersMedic[cat - 6]) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
            if (crew[i].id != -1 && crew[i].m_healthStatus == 1) {
                if ((crew[i].m_hitPoints += CREWMOD_HEAL(i, cat, 1.0f)) < 1.0f)
                    crew[i].m_hitPoints = 1.0f;
                if (PB_HEALED(crew[i])) {   // SH3A-54
                    crew[i].m_healthStatus = 0;
                    g_crewWoundedCount = --m_nWounded;
                }
            }
        }
        if (crew[cat + 2].id != -1 && crew[cat + 2].m_healthStatus == 1) {
            if ((crew[cat + 2].m_hitPoints += CREWMOD_HEAL(cat + 2, cat, 1.0f)) < 1.0f)
                crew[cat + 2].m_hitPoints = 1.0f;
            if (PB_HEALED(crew[cat + 2])) {   // SH3A-54
                crew[cat + 2].m_healthStatus = 0;
                g_crewWoundedCount = --m_nWounded;
            }
        }
    }
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (crew[i].id != -1 && crew[i].m_healthStatus == 0) {
            if (crew[i].m_hitPoints < PB_FULL_HP(crew[i]))   // SH3A-54
                crew[i].m_hitPoints += 2.0f;
            if (crew[i].m_hitPoints > PB_FULL_HP(crew[i]))
                crew[i].m_hitPoints = PB_FULL_HP(crew[i]);
        }
    }
    if (crew[cat + 2].id != -1 && crew[cat + 2].m_healthStatus == 0) {
        if (crew[cat + 2].m_hitPoints < PB_FULL_HP(crew[cat + 2]))   // SH3A-54
            crew[cat + 2].m_hitPoints += 2.0f;
        if (crew[cat + 2].m_hitPoints > PB_FULL_HP(crew[cat + 2]))
            crew[cat + 2].m_hitPoints = PB_FULL_HP(crew[cat + 2]);
    }
}

// Mans the empty bridge (category 0, records 13..27) with four lookouts: marked crew first
// (TakeAnyMarked), else fit seamen from the quarters and the engine / torpedo rooms, else petty
// officers; message 0x192 when nobody is left.  Not when the bridge is destroyed.  (name invented)
// FUNCTION: SH3 0x0042cfe0
void CPageBarracks::FillSailors()
{
    if (m_fCompDamage[0] >= 0.99f) {
        RefreshCategory(0);
        RefreshCategory(9);
        RefreshCategory(10);
        return;
    }
    int i, n; SCrewRec* crew = g_crew;
    for (i = 13; i < 28; i++)
        if (g_crew[i].id != -1)
            return;
    bool touched[5];
    touched[0] = false;
    touched[1] = false;
    touched[2] = false;
    touched[3] = false;
    touched[4] = false;
    int cats[9] = { 7, 5, 3, 4, 6, 7, 5, 3, 4 };
    int j;
    for (n = 0; n < 4; n++) {
        int src = TakeAnyMarked();
        if (src == -1) {
            src = FindFreeCrew(6, true);
            for (j = 0; j < 4; j++)
                if (src == -1)
                    src = FindFreeCrew(cats[j], true);
            for (j = 0; j < 5; j++)
                if (src == -1)
                    src = FindFreeCrew(cats[j + 4], false);
            if (src == -1) {
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x192));
                break;
            }
        }
        crew[src].id = -1;
        int iOff = FindEmptyInl(0);
        if (iOff == -1) {
            WriteMessage("iOff = -1\n");
            return;
        }
        crew[iOff] = crew[src];
        crew[iOff].id = 0;
        AddFatigue(iOff, 0);
        if (src < m_nCatFirst4[0] + 13)
            touched[3] = true;
        else if (src < m_nCatFirst4[1] + 13)
            touched[4] = true;
        else if (src < m_nCatFirst4[2] + 13)
            touched[2] = true;
        else if (src < m_nCatFirst4[3] + 13)
            touched[0] = true;
        else if ((g_CampaignMode == 1 || g_CampaignMode == 2) && src < m_nCatFirst4[4] + 13)
            touched[1] = true;
    }
    for (i = 0; i < 4; i++)
        m_pSlotFigures[i]->MoveTo(m_fSlotX[0][i], m_fSlotY[0][i], 16.0f, 40.0f, 0.0f);
    g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
    m_pSkillBars[0]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[0];
    int sel = m_nSelPetty;
    if (sel != -1) {
        m_nSelPetty = -1;
        ShowCrew(sel);
    } else {
        sel = m_nSelSeaman;
        if (sel != -1) {
            m_nSelSeaman = -1;
            ShowCrew(sel);
        }
    }
    m_nSelOfficer = -1;
    m_nSelPoolOfficer = -1;
    m_nSelPetty = -1;
    m_nSelPoolPetty = -1;
    m_nSelSeaman = -1;
    m_nSelPoolSeaman = -1;
    for (i = 0; i < 5; i++)
        ApplySkill(cats[i + 4], touched[i]);
    RefreshCategory(0);
    RefreshCategory(9);
    RefreshCategory(10);
}

// Clears the bridge (the counterpart of FillSailors, e.g. before diving): the bridge officer
// (post 0) goes to the first free post of a fixed list, the bridge crew to the quarters 6, 7,
// then categories 5, 3, 4 (message 0x196 when all are full); skill levels are refreshed.
// FUNCTION: SH3 0x0042d350
void CPageBarracks::DistributeSailors()
{
    int i;
    if (g_crew[0].id != -1) {
        if (m_bDragging && m_nDragSlot == 0 && m_bDraggingOfficer) {
            g_MenuInput.RestoreModal();
            m_bDragging = false;
            m_nDragSlot = -1;
        }
        int slots[11] = { 8, 9, 7, 10, 2, 3, 4, 6, 5, 11, 12 };
        for (i = 0; i < 11; i++) {
            if (g_crew[slots[i]].id == -1) {
                if (STAB_FIX(FixDiveOfficerPost) && m_fCompDamage[MapRankIndex(slots[i])] >= 0.99f)   // A3-G1-22 (B): a post in a destroyed compartment is refused by AssignOfficer (message 0x1a0 at every dive): take the next free one
                    continue;
                int k = slots[i];
                FillOfficer(0, k);
                m_pOfficerPostFrames[0]->m_state = 0;
                m_pOfficerPostFrames[k]->m_state = 0;
                break;
            }
        }
    }
    bool touched[12];
    for (i = 0; i < 12; i++)
        touched[i] = false;
    int cats[5] = { 6, 7, 5, 3, 4 };
    for (i = 13; i < 28; i++) {
        if (g_crew[i].id != -1) {
            for (int t = 0; t < 5; t++) {
                if (MoveToCategory(cats[t], i, true)) {
                    touched[cats[t]] = true;
                    break;
                }
                if (t == 4)
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x196));
            }
        }
    }
    int sel = m_nSelPetty;
    if (sel != -1) {
        m_nSelPetty = -1;
        ShowCrew(sel);
    } else {
        sel = m_nSelSeaman;
        if (sel != -1) {
            m_nSelSeaman = -1;
            ShowCrew(sel);
        }
    }
    m_nSelOfficer = -1;
    m_nSelPoolOfficer = -1;
    m_nSelPetty = -1;
    m_nSelPoolPetty = -1;
    m_nSelSeaman = -1;
    m_nSelPoolSeaman = -1;
    for (i = 0; i < 12; i++)
        if (touched[i])
            RefreshCategory(i);
    g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
    m_pSkillBars[0]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[0];
    RefreshCategory(0);
    if (g_CampaignMode == 1 || g_CampaignMode == 2) {
        g_pGame->m_sim->m_gameInfo->m_compState[9] = GetSkill(9, &g_pGame->m_sim->m_gameInfo->m_compSkill[9]);
        m_pSkillBars[9]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[9];
        RefreshCategory(9);
    }
    g_pGame->m_sim->m_gameInfo->m_compState[10] = GetSkill(10, &g_pGame->m_sim->m_gameInfo->m_compSkill[10]);
    m_pSkillBars[10]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[10];
    RefreshCategory(10);
}

// Sends category idx's crew to rest (TryPromote) and redraws the quarters.  (name invented)
// FUNCTION: SH3 0x0042d690
void CPageBarracks::Promote(int idx, bool b)
{
    bool done = false;
    TryPromote(idx, &done, b);
    if (done) {
        ApplySkill(idx, true);
        RefreshCategory(6);
        RefreshCategory(7);
    }
}

// Drop of crew slot idx onto category cat (slot: the exact target, -1 for the first free one).
// Refusals with a message: same category (0x193), destroyed (0x1a0), deck gun / flak mount not
// usable (399), flooded (0x17d), full (0x196; a full quarters tries the other one, 0x191).  The
// member moves, a compacted source category closes up, both skill levels are refreshed.
// FUNCTION: SH3 0x0042d6e0
void CPageBarracks::DropCrew(int cat, int idx, int* srcCat, int slot)
{ SCrewRec* crew = g_crew;
    *srcCat = -1;
    int hit = HitOfficer(false);
    if (hit != -1 && cat == hit) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x193));
        return;
    }
    if (m_fCompDamage[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    if (cat == 9) {
        if (slot >= g_CrewRanges[9].first && slot < g_CrewRanges[9].last && CareerB()->m_reported[0]) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
            return;
        }
    } else if (cat == 10 && slot >= g_CrewRanges[10].first && slot < g_CrewRanges[10].last
               && CareerB()->m_reported[GetSpecialType(slot - g_CrewRanges[10].first) + 3]) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
        return;
    }
    if (m_fCompFlooding[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x17d));
        return;
    }
    if (cat == 6 || cat == 7) {
        if (CountUsed(cat) == g_crewSlotPos[g_CampaignMode][cat].y) {
            if (cat == 6)
                cat = 7;
            else if (cat == 7)
                cat = 6;
        }
        if (CountUsed(cat) == g_crewSlotPos[g_CampaignMode][cat].y) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x191));
            return;
        }
    } else if (CountUsed(cat) == g_crewSlotPos[g_CampaignMode][cat].y) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x196));
        return;
    }
    int count, dst;
    if (slot == -1)
        dst = FindEmpty2(cat, &count, &dst, idx); else dst = slot;
    crew[dst] = crew[idx + 13];
    crew[dst].id = cat;
    int last = GetCategoryUsed(idx, &count, srcCat);
    if (IsSpecialSlotKind(*srcCat)) {
        for (int j = idx + 13; j <= last - 1; j++)
            crew[j] = crew[j + 1];
        m_pSlotFigures[count + idx - 1]->m_current = 12;
        crew[count + idx + 12].id = -1;
        m_pSlotFigures[idx]->m_current = m_pSlotFigures[idx]->m_current % 2 ? m_pSlotFigures[idx]->m_current - 1 : m_pSlotFigures[idx]->m_current;
        m_pSlotSpecIcons[idx]->m_current = m_pSlotFigures[idx]->m_current % 2 ? m_pSlotFigures[idx]->m_current - 1 : m_pSlotFigures[idx]->m_current;
        m_pSlotRestMarks[idx]->m_state = crew[idx + 13].m_needsRest != 0;
    } else {
        m_pSlotFigures[idx]->m_current = 12;
        crew[idx + 13].id = -1;
    }
    m_pSlotFigures[dst - 13]->m_current = m_pSlotFigures[idx]->m_current;
    m_pSlotSpecIcons[dst - 13]->m_current = m_pSlotFigures[idx]->m_current;
    m_pSlotRestMarks[dst - 13]->m_state = crew[dst].m_needsRest != 0;
    if (*srcCat != -1) {
        AddFatigue(dst, *srcCat);
        if (crew[dst].m_healthStatus == 0) {
            BkUpdateSkill(this, *srcCat);

            BkUpdateSkill(this, m_nCheckedCat);

        }
    }
    CancelDrag();
    RefreshCategory(*srcCat);
    RefreshCategory(cat);
}

// Rebalance variants used by the watch plans and the dive / surface transfers:
// Rebalance2 moves fit petty officers of the source categories to a target matching their
// specialisation; RebalanceRecovering moves the wounded (kind 1) out of usable sources;
// Rebalance3 moves fit seamen (preferring category 2 while it is usable and short of crew) and
// then petty officers (medics stay in the quarters), optionally skipping those marked for rest.
// FUNCTION: SH3 0x0042db90
void CPageBarracks::Rebalance2(int* cats, int* counts, int* targets)
{
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1)
            continue;
        bool moved = false;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 0 && g_crew[i].m_grade >= 3) {
                for (int t = 0; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_fCompDamage[k] < 0.99f && m_fCompFlooding[k] < 0.99f && HasTarget(i, k)
                        && MoveCrew(k, i, counts)) {
                        counts[cats[c]]--;
                        counts[targets[t]]++;
                        RefreshCategory(cats[c]);
                        moved = true;
                        break;
                    }
                }
            }
        }
        if (moved) {
            int k = cats[c];
            g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
            m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
            RefreshCategory(k);
        }
    }
}

// FUNCTION: SH3 0x0042dd50
void CPageBarracks::RebalanceRecovering(int* cats, int* counts, int* targets)
{
    bool moved[12] = { false, false, false, false, false, false, false, false, false, false, false, false };
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1 || !(m_fCompDamage[cats[c]] < 0.99f))
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 1) {
                for (int t = 0; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_fCompDamage[k] < 0.99f && m_fCompFlooding[k] < 0.99f && MoveCrew(k, i, counts)) {
                        counts[cats[c]]--;
                        moved[cats[c]] = true;
                        counts[targets[t]]++;
                        break;
                    }
                }
            }
        }
        int k = cats[c];
        if (moved[k]) {
            g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
            m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
            RefreshCategory(k);
        }
    }
}

// FUNCTION: SH3 0x0042df30
void CPageBarracks::Rebalance3(int* cats, int* counts, int* targets, bool skipMarked)
{
    int start = 0;
    bool moved[12] = { false, false, false, false, false, false, false, false, false, false, false, false };
    int c, i, t;
    for (c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (counts[cats[c]] == 0)
                break;
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 0 && (!skipMarked || !g_crew[i].m_needsRest)
                && g_crew[i].m_grade < 3) {
                if (!(m_fCompDamage[2] < 0.99f) || !(m_fCompFlooding[2] < 0.99f)
                    || counts[2] >= g_crewSlotPos[g_CampaignMode][2].y - 1) {
                    for (t = start; t < 12; t++) {
                        int k = targets[t];
                        if (k != -1 && m_fCompDamage[k] < 0.99f && m_fCompFlooding[k] < 0.99f && MoveCrew(k, i, counts)) {
                            counts[cats[c]]--;
                            start = t;
                            moved[cats[c]] = true;
                            counts[targets[t]]++;
                            break;
                        }
                    }
                } else if (MoveCrew(2, i, counts)) {
                    counts[cats[c]]--;
                    moved[cats[c]] = true;
                    moved[2] = true;
                    counts[2]++;
                }
            }
        }
        int k = cats[c];
        if (moved[k]) {
            g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
            m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
            RefreshCategory(k);
        }
    }
    for (c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (int j = g_CrewRanges[cats[c]].first; j < g_CrewRanges[cats[c]].last; j++) {
            if (counts[cats[c]] == 0)
                break;
            if (g_crew[j].id != -1 && g_crew[j].m_healthStatus == 0 && (!skipMarked || !g_crew[j].m_needsRest)
                && (g_crew[j].m_qual[0] != 7 || cats[c] != 6 && cats[c] != 7) && g_crew[j].m_grade >= 3) {
                for (t = start; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_fCompDamage[k] < 0.99f && m_fCompFlooding[k] < 0.99f && MoveCrew(k, j, counts)) {
                        counts[cats[c]]--;
                        counts[targets[t]]++;
                        start = t;
                        moved[cats[c]] = true;
                        break;
                    }
                }
            }
        }
        int k = cats[c];
        if (moved[k]) {
            g_pGame->m_sim->m_gameInfo->m_compState[k] = GetSkill(k, &g_pGame->m_sim->m_gameInfo->m_compSkill[k]);
            m_pSkillBars[k]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[k];
            RefreshCategory(k);
        }
    }
}

// Removes the lost crew (kind 2) from category cat's records: the record is freed and the
// petty officer / seaman count lowered; the skill level is refreshed.  (name invented)
// FUNCTION: SH3 0x0042e3d0
void CPageBarracks::DismissTemporary(int cat)
{
    for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        SCrewRec* r = &g_crew[i];
        if (r->id != -1 && r->m_healthStatus == 2) {
            r->id = -1;
            if (r->m_grade > 2)
                g_nPettyOfficers--;
            else
                g_nSeamen--;
        }
    }
    g_crewLostCount = m_nLost;
    g_pGame->m_sim->m_gameInfo->m_compState[cat] = GetSkill(cat, &g_pGame->m_sim->m_gameInfo->m_compSkill[cat]);
    m_pSkillBars[cat]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[cat];
    RefreshCategory(cat);
}

// When the bridge and the gun stations are manned together: sends the first four bridge
// records (13..16) below (quarters, engine / torpedo rooms, 1, 2, guns, damage control).
// (name invented)
// FUNCTION: SH3 0x0042e4b0
void CPageBarracks::DistributeRecruits(int cat)
{
    int n = CountCategory(0);
    if ((cat == 9 && CountCategory(cat) != 0 || cat == 10 && CountCategory(cat) != 0) && n != 0
        || cat == 0 && CountCategory(9) + CountCategory(10) != 0) {
        bool moved[11];
        memset(moved, 0, sizeof(moved));
        int mode = g_CampaignMode;
        int cats[11] = { 6, 7, 5, 3, mode == 0 || mode == 3 ? 0 : 8, 1, 2,
                         mode == 0 || mode == 3 ? -1 : 9, 10, 11, -1 };
        int i, t;
        for (i = 13; i < 17; i++) {
            if (g_crew[i].id != -1) {
                for (t = 0; t < 11; t++) {
                    if (STAB_SEL(cats[t] >= 0 && MoveToCategory(cats[t], i, true), MoveToCategory(cats[t], i, true))) {   // SH3A-49
                        moved[t] = true;
                        break;
                    }
                }
            }
        }
        for (t = 0; t < 11; t++)
            if (moved[t])
                RefreshCategory(cats[t]);
        g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
        m_pSkillBars[0]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[0];
        RefreshCategory(0);
    }
}

// Clears the gun crews (deck gun 9, flak 10) to the bridge and below (Rebalance2 then
// Rebalance3); with needOfficer only while the bridge is manned.
// FUNCTION: SH3 0x0042e680
void CPageBarracks::RebalanceSpecial(bool needOfficer)
{
    int a = CountCategory(10);
    if (CountCategory(9) + a != 0) {
        if (needOfficer && CountCategory(0) == 0)
            return;
        int mode = g_CampaignMode;
        int targets[12] = { 0, 6, 7, 1, 2, 3, 5, 11, mode == 0 || mode == 3 ? -1 : 8, -1, -1, -1 };
        int cats[12] = { mode == 0 || mode == 3 ? -1 : 9, 10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        int counts[12];
        for (int c = 0; c < 12; c++)
            counts[c] = CountUsedInl(c);
        Rebalance2(cats, counts, targets);
        Rebalance3(cats, counts, targets, 0);
    }
}

// The three-column info text of compartment cat (hover, or `full` on click): name and item
// list, state (GetLevel5 of the damage m_fCompDamage, GetLevel3 of each item's damage g_gaugeRecord2; red when
// destroyed) and the repair time left (damage / work rate * 60 s, shown hh:mm, only when the
// compartment has enough hands), plus the flooding pump-out time (m_fCompFlooding, mm:ss).  The aft torpedo
// tube items (0x12, 0x20) are numbered after the bow tubes of the boat configuration.
// FUNCTION: SH3 0x0042e800
void CPageBarracks::ShowCategoryInfo(int cat, bool full)
{
    char buf[256];
    int n;
    if (m_nSelOfficer != -1 || m_nSelPetty != -1 || m_nSelSeaman != -1) {
        m_pInfoText->m_state = 0;
        m_pInfoState->m_state = 0;
        m_pInfoTime->m_state = 0;
        return;
    }
    switch (GetLanguage(0)) {
    case 0:
        m_pInfoText->MoveTo(290.0f, 316.0f, 240.0f, 167.0f, 0.0f);
        m_pInfoState->MoveTo(537.0f, 316.0f, 110.0f, 167.0f, 0.0f);
        break;
    case 1:
        m_pInfoText->MoveTo(290.0f, 316.0f, 220.0f, 167.0f, 0.0f);
        m_pInfoState->MoveTo(517.0f, 316.0f, 130.0f, 167.0f, 0.0f);
        break;
    }
    sprintf(m_szInfoText, "%s", MenuStr(0x2c));
    if (!full) {
        m_pInfoText->m_firstLine = 0;
        m_pInfoState->m_firstLine = 0;
        m_pInfoTime->m_firstLine = 0;
    } else {
        n = strlen(m_szInfoText);
        sprintf(m_szInfoText + n, "\n\n%s\n\n", MenuStr(cat + 0x27c));
    }
    CGameInfo* c = g_pGame->m_sim->m_gameInfo;
    float v = c->m_compSkill[cat];
    if (g_dcCategory == cat)
        v += c->m_compSkill[11];
    float rate = FatigueRate(v);
    int lvl = GetLevel5(m_fCompDamage[cat]);
    sprintf(m_szInfoState, "%s\n\n", MenuStr(0x2a));
    sprintf(m_szInfoTime, "%s\n\n", MenuStr(0x2b));
    if (lvl >= 5) {
        n = strlen(m_szInfoState);
        sprintf(m_szInfoState + n, "`C0xAA0000FF`%s\n\n`C0x00000000`", MenuStr(lvl + 0x226));
    } else {
        n = strlen(m_szInfoState);
        sprintf(m_szInfoState + n, "%s\n\n", MenuStr(lvl + 0x226));
    }
    if (m_fCompDamage[cat] == 1.0f) {
        n = strlen(m_szInfoTime);
        sprintf(m_szInfoTime + n, "%s\n\n", "");
    } else if (m_fCompDamage[cat] > 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
        FormatHours(CREWMOD_SHOWN_TIME(SH3RK_COMPARTMENT, cat, -1, m_fCompDamage[cat], v, m_fCompDamage[cat] / rate * 60.0f), buf);
        n = strlen(m_szInfoTime);
        sprintf(m_szInfoTime + n, "%s\n\n", buf);
    } else {
        n = strlen(m_szInfoTime);
        sprintf(m_szInfoTime + n, "%s\n\n", "");
    }
    for (int i = 0; i < m_nCatItems[cat][15]; i++) {
        if (g_pGame->m_sim->m_gameInfo->m_onBoard[m_nCatItems[cat][i]] == -1)
            break;
        if (cat == 8 && (m_nCatItems[cat][i] == 0x12 || m_nCatItems[cat][i] == 0x20)) {
            if (full) {
                n = strlen(m_szInfoText);
                int id = 0x1c3 + m_nCatItems[cat][i]; char* name = MenuStr(id);
                sprintf(m_szInfoText + n, "%s %d\n", name, (m_nBoatCfg >= 0 && m_nBoatCfg < 12 ? g_subAmmoCfg[m_nBoatCfg].m_foreTubes : 0) + (m_nCatItems[cat][i] == 0x20) + 1);   // SH3A-58 (2): no g_subAmmoCfg entry: index 12 (C9b: always)
            }
        } else if (full) {
            n = strlen(m_szInfoText); int id = 0x1c3 + m_nCatItems[cat][i]; sprintf(m_szInfoText + n, "%s\n", MenuStr(id));
        }
        int l = GetLevel3(g_gaugeRecord2[m_nCatItems[cat][i]]);
        if (l == 3) {
            n = strlen(m_szInfoState);
            sprintf(m_szInfoState + n, "`C0xAA0000FF`%s\n`C0x00000000`", MenuStr(0x22f));
        } else {
            n = strlen(m_szInfoState);
            sprintf(m_szInfoState + n, "%s\n", MenuStr(l + 0x22c));
        }
        if (g_gaugeRecord2[m_nCatItems[cat][i]] == 1.0f) {
            n = strlen(m_szInfoTime);
            sprintf(m_szInfoTime + n, "%s\n", "");
        } else if (g_gaugeRecord2[m_nCatItems[cat][i]] > 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
            CP_BARRACKS_ITEM_HOURS(FormatHours, CREWMOD_SHOWN_TIME(SH3RK_ITEM, cat, m_nCatItems[cat][i], g_gaugeRecord2[m_nCatItems[cat][i]], v, g_gaugeRecord2[m_nCatItems[cat][i]] / rate * 60.0f), buf);
            n = strlen(m_szInfoTime);
            sprintf(m_szInfoTime + n, "%s\n", buf);
        } else {
            n = strlen(m_szInfoTime);
            sprintf(m_szInfoTime + n, "%s\n", "");
        }
    }
    if (m_fCompFlooding[cat] != 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
        n = strlen(m_szInfoText);
        sprintf(m_szInfoText + n, "\n\n%s\n", MenuStr(0x2d0));
        FormatTime(m_fCompFlooding[cat] / rate * 60.0f, buf);
        n = strlen(m_szInfoState);
        sprintf(m_szInfoState + n, "\n\n%s sec\n", buf);
        n = strlen(m_szInfoTime);
        sprintf(m_szInfoTime + n, "\n\n\n");   // (the third column only pads the rows)
    }
}

// Rebalance with only the given target categories (two copies in 0x42ef40).
#define BARRACKS_BALANCE()                              \
    for (i = 0; i < 12; i++) {                          \
        targets[i] = -1;                                \
        cats[i] = -1;                                   \
        counts[i] = CountUsed(i);                       \
    }


// The station check box of category cat: mans the station from the quarters 6 / 7 (suitable
// petty officers first, BalanceSkills, then a full BalanceAll).  Refused when the compartment is
// destroyed (0x1a0), the deck gun / flak mount is unusable (399) or, for the guns, when the
// player's boat is not in a position to man them (IsInRange of its platform, 0x194).  Nobody to
// send gives 0x19c.  Manning the bridge clears the guns and vice versa.
// FUNCTION: SH3 0x0042ef40
void CPageBarracks::ClickCategory(int cat, bool quiet)
{
    int n7, n6;
    int cats[12];
    int targets[12];
    int counts[12];
    int i;
    m_pStationChecks[cat]->m_checked = false;
    if (cat == 6 || cat == 7)
        return;
    if (m_fCompDamage[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    if (cat == 9) {
        if (g_pGame->m_sim->m_gameInfo->m_reported[0]) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
            return;
        }
    } else if (cat == 10) {
        int k = FindFreeSlot(10);
        if (k != -1 && g_pGame->m_sim->m_gameInfo->m_reported[GetSpecialType(k - g_CrewRanges[10].first) + 3]) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
            return;
        }
    } else
        goto balance;
    if (g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x194));
        return;
    }
balance:
    BARRACKS_BALANCE();
    int sum = counts[6] + counts[7];
    targets[0] = cat;
    cats[0] = 6;
    cats[1] = 7;
    BalanceSkills(cats, counts, targets, 0);
    BalanceAll(cats, counts, targets, 0);
    if (sum == CountUsed(6) + CountUsed(7)) {
        if (sum == 0) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19c));
            m_bRedrawAll = true;
            return;
        }
        n6 = 0;
        n7 = 0;
        if (counts[6] != 0)
            for (i = g_CrewRanges[6].first; i < g_CrewRanges[6].last; i++)
                if (g_crew[i].id != -1 && !HasTarget(i, 6))
                    n6++;
        if (counts[7] != 0)
            for (i = g_CrewRanges[7].first; i < g_CrewRanges[7].last; i++)
                if (g_crew[i].id != -1 && !HasTarget(i, 6))
                    n7++;
        if (n7 + n6 == 0) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19c));
            return;
        }
    } else {
        if (cat == 0)
            RebalanceSpecial(true);
        else if (cat == 9 || cat == 10)
            DistributeRecruits(0);
        if (!quiet && (cat == 9 || cat == 10)) {
            BARRACKS_BALANCE();
            BalanceSkills(cats, counts, targets, 0);
            BalanceAll(cats, counts, targets, 0);
            ApplySkill(cat, true);
        }
        m_nCheckedCat = -1;
        for (i = 0; i < 11; i++)
            g_pGame->m_sim->m_gameInfo->m_crewFlags[i + 11] = false;
        ResetGauges(-1, m_pDamageGauges);
        ShowPromotionText(cat);
        SetSortMode(g_pGame->m_sim->m_gameInfo->m_bSurfaced);
        CancelDrag();
    }
    m_bRedrawAll = true;
}

#define PB_SCROLL(k) ((&m_pInfoText)[k])
// Spelling aids (not original source): the qualification highlight test of a crew record, and
// the reset of the odd (selected) crew frames.
#define PB_HIGHLIGHT(r) (CareerB()->m_bQualView && ((r).m_prom && m_nQualTab == 0 \
    || m_nSelMedal != -1 && m_nQualTab == 1 && (r).m_medal[m_nSelMedal >= 4 ? m_nSelMedal + 2 : m_nSelMedal] \
    || m_nSelCourse != -1 && m_nQualTab == 2 && (r).m_qualFlag[m_nSelCourse]))
#define PB_CLEAR_ODD_CREW(x) { int rr; for (rr = 0; rr < 12; rr++) { int jj; \
    for (jj = g_CrewRanges[rr].first - 13; jj < g_CrewRanges[rr].last - 13; jj++) if (g_crew[jj + 13].id != -1 && m_pSlotFigures[jj]->m_current % 2 == 1) m_pSlotFigures[jj]->m_current--; } }

// The page's message handler: hover hints, buttons, check boxes, radio buttons, drag and drop
// of crew members between the compartments, the pool and the officer slots.
// Cases (menubase message ids; control ids are 0x67xxxxxx): 0x24 / 0x25 scroll the info texts;
// 0x02 FOCUS_RECEIVED hover hints (category help, qualification icons, sort buttons);
// 0x03 BUTTON_PRESSED selects a pool / crew / officer entry; 0x04 BUTTON_RELEASED: watch plans
// 0x67000300 + k (cats / targets tables for BalanceSkills / BalanceAll), compartment info, hire
// 0x6700002a, return to pool 0x6700002b, display mode 0x6700002c, OK 0x67000416, start
// 0x6700001b; 0x05 BUTTON_CHECKED (station check boxes, ClickCategory); 0x06 SLIDER_UPDATE (pool
// scrolling); 0x07 RADIOBUTTON_CHECKED (pool and qualification tabs); 0x1d drop (courses
// 0x67000642 + k, medals 0x67000612 + k, the promotion token 0x67000640, officer / pool / crew
// drops); 0x1e drag start; 0x1f, 0x21, 0x23 the remaining drag / click cases.  (Case list from
// the code.)  The drop rules for courses, medals and promotions are summarised in
// docs/mechanics/crew-barracks.md.
// FUNCTION: SH3 0x0042f3e0
intptr_t CPageBarracks::Message(int msg, uintptr_t a, uintptr_t b)
{
    // (x, y: block variables of the 0x407 hover arms)
    int k;
    // the pool counts in index form
    int pool0 = g_CrewPools[g_CrewPoolSel].nOfficers;
    int poolA = g_CrewPools[g_CrewPoolSel].nA;
    int poolB = g_CrewPools[g_CrewPoolSel].nB;
    switch (msg) {
    case 0xaaaa0024:
        for (k = 0; k < 2; k++) {
            PB_SCROLL(k)->m_downPressed = true;
            if (PB_SCROLL(k)->m_firstLine < PB_SCROLL(k)->m_textLine - PB_SCROLL(k)->m_numLines)
                PB_SCROLL(k)->m_firstLine++;
        }
        break;
    case 0xaaaa0025:
        for (k = 0; k < 2; k++) {
            PB_SCROLL(k)->m_upPressed = true;
            if (PB_SCROLL(k)->m_firstLine > 0)
                PB_SCROLL(k)->m_firstLine--;
        }
        break;
    case 0xaaaa0002:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0)
            break;
        if (g_MenuFocus_p3->IsKindOf(0x409)) {
            k = a - 0x67000056;
            if (k < 0xc && k >= 0) {
                ShowPromotionText(k);
                if (k != 0xb)
                    ShowQualIcons(k, m_pDamageGauges, false);
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if ((k = a - 0x27a60001) < 0xb && k >= 0) {
                if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                    break;
                ShowQualIcons(k, m_pDamageIcons, true);
            } else if ((k = a - 0x27a50001) < 0xb && k >= 0) {
                if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                    break;
                ShowQualIcons(k, m_pDamageGauges, false);
                ShowPromotionText(k);
                m_pStationChecks[k]->m_focusable = 2;
            } else if ((k = a - 0x67000300) < 6 && k >= 0) {
                int j;
                for (j = 0; j < 6; j++)
                    if (m_pWatchPlanButtons[j]->m_current == 2)
                        m_pWatchPlanButtons[j]->m_current = 1;
                if (m_pWatchPlanButtons[k]->m_current == 1)
                    m_pWatchPlanButtons[k]->m_current = 2;
            } else if ((k = a - 0x26550001) < 0xd && k >= 0) {
                if (g_crew[k].id == -1 || m_bDragging)
                    break;
                m_pOfficerFocus->m_state = 1;
                m_pPettyFocus->m_state = 0;
                m_pSeamanFocus->m_state = 0;
                float x, y; m_pOfficerIcons[k]->GetAbsPos(&x, &y);
                m_pOfficerFocus->MoveTo(x, y, 32.0f, 40.0f, 0);
            } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
                m_pOfficerFocus->m_state = 0;
                if (g_crew[k + 13].id == -1 || m_bDragging)
                    break;
                if (g_crew[k + 13].m_grade >= 3) {
                    m_pPettyFocus->m_state = 1;
                    m_pSeamanFocus->m_state = 0;
                    float x, y; m_pSlotFigures[k]->GetAbsPos(&x, &y);
                    m_pPettyFocus->MoveTo(x, y, 16.0f, 40.0f, 0);
                } else {
                    m_pPettyFocus->m_state = 0;
                    m_pSeamanFocus->m_state = 1;
                    float x, y; m_pSlotFigures[k]->GetAbsPos(&x, &y);
                    m_pSeamanFocus->MoveTo(x, y, 16.0f, 40.0f, 0);
                }
            } else if ((k = a - 0x24050002) < 0x20 && k >= 0 && !m_bDragging) {
                m_pOfficerFocus->m_state = 1;
                m_pPettyFocus->m_state = 0;
                m_pSeamanFocus->m_state = 0;
                float x, y; m_pPoolOfficerIcons[k]->GetAbsPos(&x, &y);
                m_pOfficerFocus->MoveTo(x, y, 32.0f, 40.0f, 0);
            } else if ((k = a - 0x27300001) < 0xc && k >= 0) {
                if ((m_pPoolCrewIcons[k]->m_current == 0 || m_pPoolCrewIcons[k]->m_current == 1) && !m_bDragging) {
                    m_pPettyFocus->m_state = 1;
                    m_pSeamanFocus->m_state = 0;
                    float x, y; m_pPoolCrewIcons[k]->GetAbsPos(&x, &y);
                    m_pPettyFocus->MoveTo(x, y, 16.0f, 40.0f, 0);
                } else {
                    m_pPettyFocus->m_state = 0;
                    m_pSeamanFocus->m_state = 1;
                    float x, y; m_pPoolCrewIcons[k]->GetAbsPos(&x, &y);
                    m_pSeamanFocus->MoveTo(x, y, 16.0f, 40.0f, 0);
                }
            } else if ((k = a - 0x67000415) == 0) {
                ShowQualIcons(0xb, m_pDamageGauges, false);
                ShowQualIcons(0xb, m_pDamageIcons, true);
                int j;
                for (j = 0; j < 6; j++)
                    if (m_pWatchPlanButtons[j]->m_current == 2)
                        m_pWatchPlanButtons[j]->m_current = 1;
                if (!m_szInfoState[0]) {
                    m_szInfoText[0] = 0;
                    m_pInfoText->m_state = 0;
                }
                m_pSelFrame->m_state = 0;
                m_pOfficerFocus->m_state = 0;
                m_pPettyFocus->m_state = 0;
                m_pSeamanFocus->m_state = 0;
            } else if ((k = a - 0x27a90001) == 0) {
                m_pSelFrame->m_state = 1;
                float x, y; m_pBackButton->GetAbsPos(&x, &y);
                m_pSelFrame->MoveTo(x - 2.0f, y + 2.0f, m_pBackButton->m_w + 4.0f, m_pBackButton->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0007:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (CareerB()->m_bQualView) {
            k = a - 0x67000541;
            if ((unsigned int)k < 3) {
                m_pQualTabs[k]->Check();
                m_nQualTab = k;
            }
            switch (k) {
            case 0:
                ShowCourse();
                ShowQualPage();
                HideQualSlots();
                HideQualButtons(); m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                break;
            case 1: {
                ResetCrewIcons();
                ShowMedalSlots();
                int j;
                for (j = 0; j < 7; j++)
                    if (CareerB()->m_medalsInPatrol[j] != 0)
                        m_pMedalButtons[j]->m_focusable = 1;
                HideCourse();
                HideQualButtons(); m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                break;
            }
            case 2: {
                ResetCrewIcons();
                ShowQualButtons();
                int j;
                for (j = 0; j < 9; j++)
                    if (CareerB()->m_assignQual)
                        m_pCourseChecks[j]->m_focusable = 1;
                HideQualSlots();
                HideCourse(); m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                break;
            }
            default:
                if ((k = a - 0x67001613) >= 0 && k < 7) {
                    if (((MenuCheckBox*)m_pMedalButtons[k])->m_checked && m_nSelMedal != k && CareerB()->m_medalsInPatrol[k] != 0) {
                        m_nSelMedal = k;
                        ((MenuCheckBox*)m_pMedalButtons[k])->m_checked = true;
                        ShowQualIcons2(m_nSelMedal);
                        m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                    } else {
                        m_nSelMedal = -1;
                        ((MenuCheckBox*)m_pMedalButtons[k])->m_checked = false;
                        ResetCrewIcons();
                        m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                    }
                } else if ((k = a - 0x67001642) >= 0 && k < 9) {
                    if (((MenuCheckBox*)m_pCourseChecks[k])->m_checked && m_nSelCourse != k && CareerB()->m_assignQual) {
                        m_nSelCourse = k;
                        ((MenuCheckBox*)m_pCourseChecks[k])->m_checked = true;
                        ShowCourseIcons(m_nSelCourse);
                        m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                    } else {
                        m_nSelCourse = -1;
                        ((MenuCheckBox*)m_pCourseChecks[k])->m_checked = false;
                        ResetCrewIcons();
                        m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                    }
                }
                // (no match: the base handler runs after the switch)
                break;
            }
        } else {
            k = a - 0x67000001;
            m_pPoolTabs[k]->Check();
            m_nPoolTab = k;
            m_pPoolList->m_current = k;
            m_nSelPoolSeaman = -1;
            m_nSelPoolPetty = -1;
            m_nSelPoolOfficer = -1;
            ShowPoolPos(k);
            m_pPoolSlider->m_value = m_pPoolSlider->m_max;
            m_nPoolScroll[m_nPoolTab] = 0;
            int counts[3] = { g_CrewPools[g_CrewPoolSel].nOfficers, g_CrewPools[g_CrewPoolSel].nA, g_CrewPools[g_CrewPoolSel].nB };
            ShowPoolRange(counts[m_nPoolTab], m_nPoolScroll[m_nPoolTab], m_nPoolTab);
            UpdateSlider(counts[m_nPoolTab], m_nPoolTab, m_pPoolSlider->m_value);
            ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
        }
        break;
    case 0xaaaa001e:
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            break;
        if ((k = a - 0x24050002) < 0x20 && k >= 0) {
            int j;
            for (j = 0; j < 0x20; j++)
                m_pPoolOfficerIcons[j]->m_current = 0;
            m_pPoolEntryMarks[k - m_nPoolScroll[0]]->m_state = 0;
            m_nScrollItem = a;
            // (these stores are written out in each drag arm)
            m_nSelOfficer = -1;
            m_nSelPoolOfficer = -1;
            m_nSelPetty = -1;
            m_nSelPoolPetty = -1;
            m_nSelSeaman = -1;
            m_nSelPoolSeaman = -1;
            m_bDragging = true;
            m_pOfficerFocus->m_state = 0;
            m_pPettyFocus->m_state = 0;
            m_pSeamanFocus->m_state = 0;
            // (m_nDragSlot = k is stored once, behind the else-if chain)
        } else if ((k = a - 0x26550001) < 0xd && k >= 0) {
            if (CareerB()->m_bQualView) {
                m_pOfficerIcons[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            int j;
            for (j = 0; j < 13; j++)
                m_pOfficerIcons[j]->m_current = g_crew[j].m_healthStatus * 2;
            if (IsTimeStopped()) {
                m_pOfficerIcons[k]->SetDragMoves(false);
                break;
            }
            if (m_pOfficerIcons[k]->m_state == 1)
                m_pOfficerIcons[k]->SetDragMoves(true);
            m_pOfficerPostFrames[k]->m_state = 1;
            m_pOfficerRestMarks[k]->m_state = 0;
            m_bDraggingOfficer = true;
            m_nScrollItem = a;
            m_nSelOfficer = -1; m_nSelPoolOfficer = -1; m_nSelPetty = -1; m_nSelPoolPetty = -1; m_nSelSeaman = -1; m_nSelPoolSeaman = -1; m_bDragging = true; m_pOfficerFocus->m_state = 0; m_pPettyFocus->m_state = 0; m_pSeamanFocus->m_state = 0;
        } else if ((k = a - 0x27300001) < 0xc && k >= 0) {
            int j;
            for (j = 0; j < 12; j++)
                m_pPoolCrewIcons[j]->m_current = m_nPoolTab != 1 ? 2 : 0;
            m_pPoolSpecIcons[k]->m_state = 0;
            m_pPoolGradeBadges[k]->m_state = 0;
            if (STAB_FIX(FixBarracksDisplay)) {   // A3-G1-26 (B, FixBarracksDisplay): name line k belongs to visible row k; a scroll origin (always list 1's) was subtracted
                if (k < 3) {
                    m_pPoolRowNames[k]->m_state = 0;
                    m_pPoolViewItems[k]->m_state = 0;
                }
            } else
            if (k - m_nPoolScroll[1] >= 0 && k - m_nPoolScroll[1] < 3) {
                m_pPoolRowNames[k - m_nPoolScroll[1]]->m_state = 0;
                m_pPoolViewItems[k - m_nPoolScroll[1]]->m_state = 0;
            }
            m_nScrollItem = a;
            m_nSelOfficer = -1; m_nSelPoolOfficer = -1; m_nSelPetty = -1; m_nSelPoolPetty = -1; m_nSelSeaman = -1; m_nSelPoolSeaman = -1; m_bDragging = true; m_pOfficerFocus->m_state = 0; m_pPettyFocus->m_state = 0; m_pSeamanFocus->m_state = 0;
        } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
            if (CareerB()->m_bQualView) {
                m_pSlotFigures[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            if (IsTimeStopped()) {
                m_pSlotFigures[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            if (m_pSlotFigures[k]->m_current == 0xc) {
                m_pSlotFigures[k]->SetDragMoves(false);
                break;
            }
            m_pSlotFigures[k]->SetDragMoves(true);
            int ri;
            for (ri = 0; ri < 12; ri++) {
                int j;
                for (j = g_CrewRanges[ri].first - 13; j < g_CrewRanges[ri].last - 13; j++)
                    if (g_crew[j + 13].id != -1 && m_pSlotFigures[j]->m_current % 2 == 1)
                        m_pSlotFigures[j]->m_current--;
            }
            m_pSlotSpecIcons[k]->m_state = 0;
            m_pSlotRestMarks[k]->m_state = 0;
            int cat, slot;
            GetSelection(k, &cat, &slot);
            m_pSlotFigures[14]->MoveTo(m_fSlotX[cat][slot], m_fSlotY[cat][slot], 16.0f, 40.0f, 0);
            m_pSlotFigures[14]->m_state = 1;
            m_pSlotFigures[14]->m_current = 0xc;
            m_nScrollItem = a;
            m_nSelOfficer = -1;
            m_nSelPoolOfficer = -1;
            m_nSelPetty = -1;
            m_nSelPoolPetty = -1;
            m_nSelSeaman = -1;
            m_nSelPoolSeaman = -1;
            m_bDragging = true;
            m_bDraggingOfficer = false;
            m_pOfficerFocus->m_state = 0;
            m_pPettyFocus->m_state = 0;
            m_pSeamanFocus->m_state = 0;
            // (m_nDragSlot = k: behind the chain)
        } else if ((k = a - 0x67000612) >= 0 && k < 7) {
            m_bDragging = true;
            int s0 = -1, s1 = -1, s2 = -1;
            if (m_nSelOfficer != -1)
                s0 = m_nSelOfficer;
            else if (m_nSelPetty != -1)
                s1 = m_nSelPetty;
            else if (m_nSelSeaman != -1)
                s2 = m_nSelSeaman;
            ResetCrewIcons();
            m_nSelOfficer = s0;
            m_nSelPetty = s1;
            m_nSelSeaman = s2;
            ShowQualIcons2(k);
            m_nSelMedal = k;
            ((MenuRadio*)m_pMedalButtons[k])->Check();
            // (m_nDragSlot = k: behind the chain)
        } else if ((k = a - 0x67000640) == 0) {
            m_bDragging = true;
            // (m_nDragSlot = k: behind the chain)
        } else if ((k = a - 0x67000642) >= 0 && k < 9) {
            m_bDragging = true;
            int s0 = -1, s1 = -1, s2 = -1;
            if (m_nSelOfficer != -1)
                s0 = m_nSelOfficer;
            else if (m_nSelPetty != -1)
                s1 = m_nSelPetty;
            else if (m_nSelSeaman != -1)
                s2 = m_nSelSeaman;
            ResetCrewIcons();
            m_nSelOfficer = s0;
            m_nSelPetty = s1;
            m_nSelSeaman = s2;
            ShowCourseIcons(k);
            m_nSelCourse = k;
            ((MenuCheckBox*)m_pCourseChecks[k])->m_checked = true;
        } else break;
        m_nDragSlot = k;          // (one store for every arm of the chain)
        break;
    case 0xaaaa001d: {
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            break;
        if (!m_bDragging)
            return MenuPage::Message(msg, a, b);
        int idx;
        m_bDragging = false;
        if ((k = a - 0x67000642) >= 0 && k < 9) {   // a qualification course dropped on a crew member
            float mx = (float)g_MenuInput.m_mouseX;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > 550.0f && mx < 950.0f && my < 300.0f && my > 100.0f) {
                CareerB()->GetCurrentCareer();
                idx = m_nSelOfficer;
                if (idx == -1)
                    idx = m_nSelPetty + 13;
                if (m_nSelPetty == -1 && m_nSelSeaman != -1)
                    idx = m_nSelSeaman + 13;
                if (m_nSelOfficer == -1 && m_nSelPetty == -1 && m_nSelSeaman == -1) {
                    PlaceQualButton(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e1));
                    break;
                }
                SCrewRec* r = &g_crew[idx];
                if (r->m_patrols != 0) {
                if (r->m_grade <= 2) {
                    PlaceQualButton(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ed));
                    break;
                }
                if (r->m_grade <= 5) {
                    if (r->m_nQual != 0) {
                        PlaceQualButton(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ee));
                        break;
                    }
                    PlaceQualButton(k);
                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                        break;
                    r->m_nQual = 1;
                    r->m_qual[0] = k;
                    CareerB()->m_assignQual = false;
                    m_pSlotSpecIcons[idx - 13]->m_current = r->m_nQual ? r->m_qual[0] : -1;
                    m_pSlotSpecIcons[idx - 13]->m_state = r->m_nQual != 0;
                    memset(r->m_qualFlag, 0, 9);
                    ShowQualButtons(); UpdateSkill(m_nSelOfficer, idx - 13); ResetCrewIcons(); break;
                } else {
                    if (r->m_nQual == 3) {
                        PlaceQualButton(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ef));
                        break;
                    }
                    PlaceQualButton(k);
                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                        break;
                    int j;
                    for (j = 0; j < g_crew[idx].m_nQual; j++)
                        if (k == g_crew[idx].m_qual[j]) {
                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ab));
                            goto qualDone;
                        }
                    if (k == 3) {
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7aa));
                        break;
                    }
                    g_crew[idx].m_qual[g_crew[idx].m_nQual] = k;
                    g_crew[idx].m_nQual++;
                    CareerB()->m_assignQual = false;
                    g_crew[idx].m_qualFlag[g_crew[idx].m_qual[g_crew[idx].m_nQual - 1]] = false;
                }
                ShowQualButtons();
                UpdateSkill(m_nSelOfficer, idx - 13);
                ResetCrewIcons();
                } else {
                    PlaceQualButton(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e3));
                }
            } else {
                PlaceQualButton(k);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e2));
            }
        qualDone:
            break;
        }
        if ((k = a - 0x67000612) >= 0 && k < 7) {
            // a medal dropped on a crew member
            char text[256];
            float mx = (float)g_MenuInput.m_mouseX;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > 550.0f && mx < 950.0f && my < 300.0f && my > 100.0f) {
                CareerB()->GetCurrentCareer();
                idx = m_nSelOfficer;
                if (idx == -1)
                    idx = m_nSelPetty + 13;
                if (m_nSelPetty == -1 && m_nSelSeaman != -1)
                    idx = m_nSelSeaman + 13;
                if ((m_nSelOfficer != -1 || m_nSelPetty != -1 || m_nSelSeaman != -1)
                    && (STAB_FIX(FixWoundedBadge)   // A3-G1-28 (B): the medal's own slot only (for k = 6 list[10] == 6 is medal 4, not this one)
                        ? (k <= 3 ? g_crew[idx].m_medalIdx[k] != k : g_crew[idx].m_medalIdx[k + 2] != k + 2)
                        : g_crew[idx].m_medalIdx[k] != k && g_crew[idx].m_medalIdx[k + 2] != k + 2)) {
                    // (sh3.exe indexes g_crew[idx] at every access here: no record pointer)
                    if (g_crew[idx].m_patrols != 0) {
                        if (k <= 3) {
                            if (k >= 1 && g_crew[idx].m_medalIdx[k - 1] != k - 1) {
                                char* fmt = MenuStr(0x6e5);
                                STAB_DO(StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(MenuStr(k + 0x149)), MenuStr(k + 0x149))) STAB_ORIG(sprintf(text, fmt, MenuStr(k + 0x149)))   // UI-12
                                PlaceQualSlot(k);
                                g_pExitPrompt_r3->ShowOK(0, text);
                                break;
                            }
                            PlaceQualSlot(k);
                            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                break;
                            g_crew[idx].m_medalIdx[k] = k;
                            ((MenuStatBmpArray*)m_pQualIcons[k])->m_current = 0;
                            { int* m = CareerB()->m_medalsInPatrol; m[k]--; }
                            sprintf(m_szMedalCounts[k], "%d", CareerB()->m_medalsInPatrol[k]);
                            if (CareerB()->m_medalsInPatrol[k] == 0) {
                                m_pMedalSlots[k]->m_current = 1;
                                m_pMedalSlots[k]->m_draggable = false;
                                m_pMedalButtons[k]->m_focusable = 0;
                                m_nSelMedal = -1;
                                ResetCrewIcons();
                            } else
                                ShowQualIcons2(k);
                            // (the bonus first, the flag behind it)
                            if (k == 1)
                                g_crew[idx].m_hitPoints += CareerB()->m_hpStep1stClass;
                            else if (k == 0)
                                g_crew[idx].m_exp *= CareerB()->m_experienceCrew;
                            if (STAB_FIX(FixMedalHighlight)) {
                                // SH3A-57 (B, FixMedalHighlight): the medal just awarded is no longer open
                                // (quals[k], the highlight's index for k <= 3); the next of the series opens as
                                // before; no clear of quals[5] (an unrelated flag) for k == 3
                                g_crew[idx].m_medal[k] = false;
                                if (k < 3)
                                    g_crew[idx].m_medal[k + 1] = true;
                            } else
                            if (k < 3)
                                g_crew[idx].m_medal[k + 1] = true;
                            else if (k >= 4)
                                g_crew[idx].m_medal[k] = false;
                            else
                                g_crew[idx].m_medal[k + 2] = false;

                        } else if (k != 6 || g_crew[idx].m_wasWounded) {
                            PlaceQualSlot(k);
                            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                break;
                            g_crew[idx].m_medalIdx[k + 2] = k + 2;
                            ((MenuStatBmpArray*)m_pQualIcons[k + 2])->m_current = 0;
                            { int* m = CareerB()->m_medalsInPatrol; m[k]--; }
                            sprintf(m_szMedalCounts[k], "%d", CareerB()->m_medalsInPatrol[k]);
                            if (CareerB()->m_medalsInPatrol[k] == 0) {
                                m_pMedalSlots[k]->m_current = 1;
                                m_pMedalSlots[k]->m_draggable = false;
                                m_pMedalButtons[k]->m_focusable = 0;
                                m_nSelMedal = -1;
                                ResetCrewIcons();
                            } else
                                ShowQualIcons2(k);
                            if (k == 4)
                                g_crew[idx].m_hitPoints += CareerB()->m_hpStep;

                            if (k >= 4)
                                g_crew[idx].m_medal[k + 2] = false;
                            else
                                g_crew[idx].m_medal[k] = false;
                        } else {
                            PlaceQualSlot(6);
                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e0));
                            break;
                        }
                        UpdateSkill(m_nSelOfficer, idx - 13);
                        PlaceQualSlot(k);
                    } else {
                        PlaceQualSlot(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e3));
                    }
                } else if (STAB_FIX(FixWoundedBadge)   // A3-G1-28 (B)
                           ? (k <= 3 ? g_crew[idx].m_medalIdx[k] == k : g_crew[idx].m_medalIdx[k + 2] == k + 2)
                           : g_crew[idx].m_medalIdx[k] == k || g_crew[idx].m_medalIdx[k + 2] == k + 2) {
                    PlaceQualSlot(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e4));
                } else {
                    if (m_nSelOfficer == -1 && m_nSelPetty == -1 && m_nSelSeaman == -1)
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e1));
                    PlaceQualSlot(k);
                }
            } else {
                PlaceQualSlot(k);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e2));
            }
            break;
        }
        if ((k = a - 0x67000640) == 0) {
            // the promotion button dropped on a crew member
            char text[256];
            float mx = (float)g_MenuInput.m_mouseX;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > 550.0f && mx < 950.0f && my < 300.0f && my > 100.0f) {
                CareerB()->GetCurrentCareer();
                int idx = m_nSelOfficer;
                if (idx == -1)
                    idx = m_nSelPetty + 13;
                if (m_nSelPetty == -1 && m_nSelSeaman != -1)
                    idx = m_nSelSeaman + 13;
                if (m_nSelOfficer == -1 && m_nSelPetty == -1 && m_nSelSeaman == -1) {
                    PlaceCourse();
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6eb));
                    break;
                }
                if (g_crew[idx].m_patrols != 0) {
                    SCrewRec* r = &g_crew[idx];
                    if (r->m_grade < 8) {
                        if (r->m_exp >= g_crewExperience[r->m_grade + 1]) {
                            if (r->m_grade == 5) {
                                // petty officer -> officer: needs a free officer slot
                                if (g_nOfficers + 1 <= g_submarineCfg[g_CampaignMode].m_nrMaxOff) {
                                    int s;
                                    for (s = 0; s < 13; s++)
                                        if (g_crew[s].id == -1 && g_crewSlotPos[g_CampaignMode][MapRankIndex(s)].x != 0)
                                            break;
                                    if (s == 13)
                                        goto dropEnd;
                                    PlaceCourse();
                                    if (g_nPettyOfficers - 1 < g_submarineCfg[g_CampaignMode].m_nrMinPO)
                                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6f3));
                                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                        goto dropEnd;
                                    r->m_type++;
                                    r->m_grade++;
                                    SCrewRec* d = &g_crew[s];
                                    *d = *r;
                                    if (STAB_FIX(FixPromotedOfficerPost)) {   // SH3A-56 (B, FixPromotedOfficerPost): the post's tag, as when hiring an officer (he kept his old compartment's)
                                        d->id = MapRankIndex(s);
                                        d->m_prom = false;   // A3-G1-30: the copy kept the promotion mark (only the vacated record's was cleared)
                                    }
                                    r->id = -1;
                                    g_nOfficers++;
                                    g_nPettyOfficers--;
                                    m_nSelPetty = -1;
                                    m_nSelOfficer = s;
                                    ResetCrewStats(s);
                                    m_pSlotFigures[idx - 13]->m_current = 0xc;
                                    m_pOfficerIcons[s]->m_current = d->m_healthStatus * 2 + 1;
                                    m_pOfficerIcons[s]->m_state = 1;
                                    CareerB()->m_promotions--;
                                    r->m_prom = false;
                                    sprintf(m_szPromotions, "%d", CareerB()->m_promotions);
                                    if (CareerB()->m_promotions == 0) {
                                        m_pPromotionToken->m_draggable = false;
                                        m_pPromotionToken->m_current = 1;
                                    }
                                    UpdateSkill(m_nSelOfficer, idx - 13);
                                } else {
                                    char* fmt = MenuStr(0x6e8);
                                    STAB_DO(StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(MenuStr(0xdc)), MenuStr(0xdc))) STAB_ORIG(sprintf(text, fmt, MenuStr(0xdc)))   // UI-12
                                    PlaceCourse();
                                    g_pExitPrompt_r3->ShowOK(0, text);
                                }
                            } else if (r->m_grade == 2) {
                                // seaman -> petty officer
                                if (idx != 0x1e && idx != 0x1f && idx != 0x20) {
                                    if (g_nPettyOfficers + 1 <= g_submarineCfg[g_CampaignMode].m_nrMaxPO) {
                                        PlaceCourse();
                                        if (g_nSeamen - 1 < g_submarineCfg[g_CampaignMode].m_nrMinSeamen)
                                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6f3));
                                        if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                            break;
                                        r->m_grade++;
                                        r->m_type++;
                                        g_nPettyOfficers++;
                                        g_nSeamen--;
                                        ResetCrewStats(idx);
                                        m_nSelPetty = m_nSelSeaman;
                                        m_nSelSeaman = -1;
                                        r->m_prom = false;
                                        if (r->id != -1)
                                            m_pSlotFigures[idx - 13]->m_current = 1;
                                        CareerB()->m_promotions--;
                                        sprintf(m_szPromotions, "%d", CareerB()->m_promotions);
                                        if (CareerB()->m_promotions == 0) {
                                            m_pPromotionToken->m_draggable = false;
                                            m_pPromotionToken->m_current = 1;
                                        }
                                        UpdateSkill(m_nSelOfficer, idx - 13);
                                    } else {
                                        PlaceCourse();
                                        char* fmt = MenuStr(0x6e8);
                                        STAB_DO(StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(MenuStr(0xdd)), MenuStr(0xdd))) STAB_ORIG(sprintf(text, fmt, MenuStr(0xdd)))   // UI-12
                                        g_pExitPrompt_r3->ShowOK(0, text);
                                    }
                                } else {
                                    PlaceCourse();
                                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ea));
                                }
                            } else {
                                // within the same rank class
                                if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) != 1) {
                                    r->m_grade++;
                                    ResetCrewStats(idx);
                                    CareerB()->m_promotions--;
                                    sprintf(m_szPromotions, "%d", CareerB()->m_promotions);
                                    if (idx < 13)
                                        m_pOfficerIcons[idx]->m_current = 1;
                                    else
                                        m_pSlotFigures[idx - 13]->m_current = r->m_grade <= 2 ? 3 : 1;
                                    r->m_prom = false;
                                    if (CareerB()->m_promotions == 0) {
                                        m_pPromotionToken->m_draggable = false;
                                        m_pPromotionToken->m_current = 1;
                                    }
                                    UpdateSkill(m_nSelOfficer, idx - 13);
                                }
                                PlaceCourse();
                            }
                        } else {
                            PlaceCourse();
                            char* fmt = MenuStr(0x6e7);
                            STAB_DO(StabFmtCut(text, sizeof(text), fmt, "f", 0, (double)g_crewExperience[r->m_grade + 1])) STAB_ORIG(sprintf(text, fmt, (double)g_crewExperience[r->m_grade + 1]))   // UI-12
                            g_pExitPrompt_r3->ShowOK(0, text);
                        }
                    } else {
                        PlaceCourse();
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e9));
                    }
                } else {
                    PlaceCourse();
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e3));
                }
            } else {
                PlaceCourse();
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e2));
            }
            break;
        }
        // a crew member, an officer or a pool entry dropped somewhere
        m_bDraggingOfficer = false;
        m_nDragSlot = -1;
        m_nScrollItem = -1;
        m_nSelOfficer = -1;
        m_nSelPoolOfficer = -1;
        m_nSelPetty = -1;
        m_nSelPoolPetty = -1;
        m_nSelSeaman = -1;
        m_nSelPoolSeaman = -1;
        if ((k = a - 0x26550001) < 0xd && k >= 0) {
            // an officer
            float mx = (float)g_MenuInput.m_mouseX;
            MenuStatBmpArray* it = m_pPoolList;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > it->m_x && mx < it->m_x + it->m_w && my < it->m_y && it->m_y - it->m_h < my
                && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())) {
                // onto the pool: the officer returns to the recruits
                m_pPoolTabs[0]->Check();
                m_nPoolTab = 0;
                m_pPoolList->m_current = 0;
                ShowPoolPos(0);
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nOfficers, m_nPoolScroll[0], 0);
                if (g_submarineCfg[g_CampaignMode].m_nrMinOff >= g_nOfficers) {
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ac));
                    ShowOfficerIcon(k);
                    break;
                }
                if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1) {
                    ShowOfficerIcon(k);
                    break;
                }
                m_nSelOfficer = k;
                ReturnOfficer();
                m_pOfficerIcons[k]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + k], m_fPostBoxY[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0);
                UpdateRankSkill(k);
                m_bRedrawAll = true;
                m_nSelOfficer = -1;
                goto dropEnd;
            }
            if (b == 0xa) {
                ShowOfficerIcon(k);
                return MenuPage::Message(msg, a, 0xa);
            }
            int dst = HitOfficer(true);
            if (dst == -1) {
                ShowOfficerIcon(k);
                goto dropEnd;
            }
            if (dst == 0xb && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())
                || k == dst || dst == 1) {
                ShowOfficerIcon(k);
                break;
            }
            int mk = MapRankIndex(k);
            // SH3A-53 (B, FixOfficerDropCompartment): dst is a post (0..12), not a category: the target's
            // compartment is MapRankIndex(dst) and its occupant g_crew[dst] (m_fCompDamage[12] read m_fCompFlooding[0])
            if (STAB_FIX(FixOfficerDropCompartment)
                    ? m_fCompDamage[MapRankIndex(dst)] >= 0.99f || m_fCompDamage[mk] >= 0.99f && g_crew[dst].id != -1
                    : m_fCompDamage[dst] >= 0.99f || m_fCompDamage[mk] >= 0.99f && GetOfficerSlot(dst) >= 0 && g_crew[GetOfficerSlot(dst)].id != -1) {   // C9b: post 12 has no officer slot (-1)
                ShowOfficerIcon(k);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
                break;
            }
            SCrewRec tmp = *(dst >= 0 ? &g_crew[dst] : g_crew);
            // (sh3.exe: the dst == 0xb kind tests jump into the mk == 0xb arms' messages)
            if (dst == 0xb) {
                if (g_crew[k].m_healthStatus == 2)
                    goto offKind2;
                if (g_crew[k].m_healthStatus == 1)
                    goto offKind1;
            }

            if (mk == 0xb) {


                if (g_crew[dst].id != -1 && g_crew[dst].m_healthStatus == 2) {
                offKind2:
                    ShowOfficerIcon(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x199));
                    break;
                }
                if (g_crew[dst].id != -1 && g_crew[dst].m_healthStatus == 1) {
                offKind1:
                    ShowOfficerIcon(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }

            }
            bool empty = false;
            m_pOfficerIcons[k]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + k], m_fPostBoxY[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0);
            SwapOfficerIcons(k, dst);
            SCrewRec* pd = &g_crew[dst];
            if (g_crew[dst].id != -1)
                tmp = *pd;
            else
                empty = true;
            int t = m_nOfficerFace[dst];
            m_nOfficerFace[dst] = m_nOfficerFace[k];
            m_nOfficerFace[k] = t;
            SCrewRec* pk = &g_crew[k];
            *pd = *pk;
            int md = MapRankIndex(dst);
            pd->id = md;
            if (!empty) {
                *pk = tmp;
                if (STAB_FIX(FixCrewSwapCompartment)) pk->id = mk;   // A3-G1-31 (B, FixCrewSwapCompartment): the swapped officer's tag is his new post's category (tmp carried the target post's)
                m_pOfficerPostFrames[k]->m_state = 0;
            } else {
                pk->id = -1;
                RemoveOfficer(k);
                m_pOfficerPostFrames[dst]->m_state = 0;
            }
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && md != mk) {
                AddFatigue(dst, md);
                if (!empty)
                    AddFatigue(k, mk);
            }
            UpdateRankSkill(dst);
            UpdateRankSkill(k);
            UpdateOfficer(dst);
            if (!empty)
                UpdateOfficer(k);
            LoadSlot(k);
            LoadSlot(dst);
            break;
        }
        if ((k = a - 0x24050002) < 0x20 && k >= 0) {
            // a recruit of the officer pool
            HireFromPoolAsk(k, false);
            goto dropEnd;
        }
        if ((k = a - 0x27300001) >= 0 && k < 0xc) {
            // a recruit of the crew pool
            if (m_pPoolCrewIcons[k]->m_current == 0 || m_pPoolCrewIcons[k]->m_current == 1) {
                m_nSelPoolPetty = k;
                HireCrewAsk(k, true, false);
                m_nSelPoolPetty = -1;
                goto dropRestore;
            }
            m_nSelPoolSeaman = k;
            int dst = HitOfficer(false);
            if (dst == -1) {
                CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
                m_pPoolCrewIcons[k]->MoveTo(m_fPoolIconX[k] + 10.0f, m_fPoolIconY[k], 16.0f, 40.0f, 0);
                SCrewRec* e = &p->e[m_nPoolScroll[m_nPoolTab] + k + 0x3e];
                m_pPoolSpecIcons[k]->m_state = e->m_grade >= 3 && e->m_nQual != 0 ? 1 : 0;
                m_pPoolGradeBadges[k]->m_state = 1;
                ShowPoolPos(2);
                m_nSelPoolSeaman = -1;
                goto dropRestore;
            }
            if (g_nSeamen + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxSeamen) {
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6c));
                m_nSelPoolSeaman = -1;
                goto dropRestore;
            }
            if ((g_PlayerRenown > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[m_nPoolScroll[2] + k + 0x3e].m_renown > 0.0f)) && g_PlayerRenown < g_CrewPools[g_CrewPoolSel].e[m_nPoolScroll[2] + k + 0x3e].m_renown) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
                m_nSelPoolSeaman = -1;
                goto dropRestore;
            }
            int n = 0, i;
            for (i = g_CrewRanges[dst].first; i <= g_CrewRanges[dst].last - 1; i++)
                if (g_crew[i].id != -1)
                    n++;
            if (n == g_crewSlotPos[g_CampaignMode][dst].y) {
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6b));
                m_nSelPoolSeaman = -1;
                goto dropRestore;
            }
            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1) {
                ShowPoolEntry(k, false);
                m_nSelPoolSeaman = -1;
                goto dropRestore;
            }
            int idx = m_nPoolScroll[m_nPoolTab] + k;
            int fe0, fe1;
            HireFromPool(idx, FindEmpty(dst, &fe1, &fe0, idx, 0), dst, false);
            g_pGame->m_sim->m_gameInfo->m_compState[dst] = GetSkill(dst, &g_pGame->m_sim->m_gameInfo->m_compSkill[dst]);
            m_pSkillBars[dst]->m_value = CareerB()->m_compSkill[dst];
            ShowPoolEntry(k, false);
            m_bRedrawAll = true;
            m_nSelPoolSeaman = -1;
            goto dropRestore;
        }
        if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
            // a crew member
            if (m_pSlotFigures[k]->m_current == 0xc)
                break;
            int c, s;
            GetSelection(k, &c, &s);
            float mx = (float)g_MenuInput.m_mouseX;
            MenuStatBmpArray* it = m_pPoolList;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > it->m_x && it->m_w + it->m_x > mx && my < it->m_y && it->m_y - it->m_h < my
                && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())) {
                // onto the pool: dismiss to the recruits
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    m_pSlotFigures[k]->MoveTo(m_fSlotX[c][s], m_fSlotY[c][s], 16.0f, 40.0f, 0);
                    break;
                }
                if (m_pSlotFigures[k]->m_current >= 2)
                    m_nPoolTab = 2;
                else
                    m_nPoolTab = 1;
                m_pPoolTabs[m_nPoolTab]->Check();
                m_pPoolList->m_current = m_nPoolTab;
                ShowPoolPos(m_nPoolTab); int cm = g_CampaignMode;   // (read once)
                switch (m_nPoolTab) {
                case 2:
                    ShowPoolRange(g_CrewPools[g_CrewPoolSel].nB, m_nPoolScroll[2], 2);
                    if (g_submarineCfg[cm].m_nrMinSeamen >= g_nSeamen) {
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ae));
                        ShowCrewIcons(k, c, s);
                        goto caseEnd;
                    }
                    break;
                case 1:
                    ShowPoolRange(g_CrewPools[g_CrewPoolSel].nA, m_nPoolScroll[1], 1);
                    if (g_submarineCfg[cm].m_nrMinPO >= g_nPettyOfficers) {
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ad));
                        ShowCrewIcons(k, c, s);
                        goto caseEnd;
                    }
                    break;
                }
                if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1) {
                    ShowCrewIcons(k, c, s);
                    break;
                }
                MoveToCareer(k);
                m_bRedrawAll = true;
                m_pSlotFigures[k]->MoveTo(m_fSlotX[c][s], m_fSlotY[c][s], 16.0f, 40.0f, 0);
                goto dropRestore;
            }
            int c2, s2;
            GetSelection(k, &c2, &s2);
            if (b == 0xa) {
                ShowCrewIcons(k, c2, s2);
                return MenuPage::Message(msg, a, 0xa);
            }
            int dst = HitOfficer(false);
            if (dst == -1) {
                ShowCrewIcons(k, c2, s2);
                goto dropRestore;
            }
            if (dst > 0xb) {
                WriteMessage("Error - compartment selected wrong (>11!)\n");
                ShowCrewIcons(k, c2, s2);
                break;
            }
            int hit = HitCrew(mx, my, dst);
            if (dst == 0xb && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())
                || hit == -1 || hit == k + 13) {
                ShowCrewIcons(k, c2, s2);
                break;
            }
            int self = k + 13;
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && (dst == 9 || dst == 10)
                && g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x194));
                break;
            }
            int srcCat, used;
            GetCategoryUsed(k, &used, &srcCat);
            SCrewRec* dr;
            if (m_fCompDamage[dst] >= 0.99f || (dr = &g_crew[hit])->id != -1 && m_fCompDamage[srcCat] >= 0.99f) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
                break;
            }
            int did = dr->id;
            if (dst == 9 ? CareerB()->m_reported[0]
                : dst == 10 ? CareerB()->m_reported[GetSpecialType(hit - g_CrewRanges[10].first) + 3] : false) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x18f));
                break;
            }
            if (m_fCompFlooding[dst] >= 0.99f) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x17d));
                break;
            }
            SCrewRec* sp = &g_crew[self];
            SCrewRec tmp = *sp;
            if (dst == 0xb) {
                if (g_crew[k + 13].m_healthStatus == 2)
                    goto crewKind2;     // (sh3.exe: into the srcCat arm's 0x199 message)


                if (g_crew[k + 13].m_healthStatus == 1) {
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }
            }
            if (srcCat == 0xb) {
                if (did != -1 && dr->m_healthStatus == 2) {
                crewKind2:
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x199));
                    break;
                }
                if (dr->id != -1 && dr->m_healthStatus == 1) {
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }
            } else if (srcCat == 9) {
                if (CareerB()->m_reported[0]) {
                    ShowCrewIcons(k, c2, s2);
                    break;
                }
            } else if (srcCat == 10) {
                if (CareerB()->m_reported[GetSpecialType(k - g_CrewRanges[10].first + 13) + 3]) {
                    ShowCrewIcons(k, c2, s2);
                    break;
                }
            }
            *sp = *dr;
            int nid = dr->id != -1 ? STAB_FIX_SEL(FixCrewSwapCompartment, srcCat, dst) : -1;   // A3-G1-31 (B, FixCrewSwapCompartment): the man who comes back sits in the source category (the target's was stored: a wrong NrComp)
            *dr = tmp;
            g_crew[k + 13].id = nid;
            dr->id = dst;
            int v = m_pSlotFigures[hit - 13]->m_current;
            m_pSlotFigures[hit - 13]->m_current = m_pSlotFigures[k]->m_current;
            m_pSlotFigures[k]->m_current = v;
            v = m_pSlotSpecIcons[hit - 13]->m_current;
            m_pSlotSpecIcons[hit - 13]->m_current = m_pSlotSpecIcons[k]->m_current;
            m_pSlotSpecIcons[k]->m_current = v;
            v = m_pSlotRestMarks[hit - 13]->m_state;
            m_pSlotRestMarks[hit - 13]->m_state = m_pSlotRestMarks[k]->m_state;
            m_pSlotRestMarks[k]->m_state = v != 0;
            m_pSlotFigures[k]->MoveTo(m_fSlotX[c2][s2], m_fSlotY[c2][s2], 16.0f, 40.0f, 0);
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && dst != srcCat) {
                AddFatigue(hit, dst);
                if (g_crew[k + 13].id != -1)
                    AddFatigue(self, srcCat);
            }
            g_pGame->m_sim->m_gameInfo->m_compState[srcCat] = GetSkill(srcCat, &g_pGame->m_sim->m_gameInfo->m_compSkill[srcCat]);
            m_pSkillBars[srcCat]->m_value = CareerB()->m_compSkill[srcCat];
            g_pGame->m_sim->m_gameInfo->m_compState[dst] = GetSkill(dst, &g_pGame->m_sim->m_gameInfo->m_compSkill[dst]);
            m_pSkillBars[dst]->m_value = CareerB()->m_compSkill[dst];
            RefreshCategory(srcCat);
            RefreshCategory(dst);
            if ((srcCat == 9 || srcCat == 10) && dst == 0 && g_pGame->m_pageGame
                && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                m_bGunCrewToBridge = true;
            else
                m_bGunCrewToBridge = false;
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (!m_bGunCrewToBridge)
                    DistributeRecruits(dst);
                else
                    RebalanceSpecial(true);
            }
            SetSortMode(CareerB()->m_bSurfaced);
        }
    dropRestore:
        m_pSlotFigures[14]->MoveTo(m_fSlotX[0][14], m_fSlotY[0][14], 16.0f, 40.0f, 0);
        m_pSlotFigures[14]->m_state = 0;
    dropEnd:
        m_nSelPetty = -1;
        m_nSelSeaman = -1;
        m_nSelOfficer = -1;
        m_nSelPoolPetty = -1;
        m_nSelPoolSeaman = -1;
        m_nSelPoolOfficer = -1;
    caseEnd:
        break;
    }
    case 0xaaaa0023:
        StabDoubleClickConsumed();   // A3-G1-10 (input.cpp): the double click on a crew slot is this page's gesture, no second click is made of it
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0)
            break;
        if (g_MenuFocus_p3->IsKindOf(0x409)) {
            ClickCategory(a - 0x67000056, true);
            break;
        }
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            break;
        if ((k = a - 0x24050002) < 0x20 && k >= 0) {
            HireFromPoolAsk(k, true);
            break;
        }
        if ((k = a - 0x27300001) >= 0 && k < 0xc) {
            if (m_pPoolCrewIcons[k]->m_current == 0 || m_pPoolCrewIcons[k]->m_current == 1) {
                m_nSelPoolPetty = k;
                HireCrewAsk(k, true, true);
                m_nSelPoolPetty = -1;
            } else {
                m_nSelPoolSeaman = k;
                HireCrewAsk(k, false, true);
                m_nSelPoolSeaman = -1;
            }
        }
        break;
    case 0xaaaa0005:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x409))
            break;
        k = a - 0x67000056;
        if (k >= 0 && k < 0xc)
            m_nCheckedCat = ((MenuCheckBox*)m_pStationChecks[k])->m_checked ? k : -1;
        {
            int j;
            for (j = 0; j < 0xb; j++)
                CareerB()->m_crewFlags[j + 11] = false;
            if (m_nCheckedCat != 0xb)
                ResetGauges(m_nCheckedCat, m_pDamageGauges);
            if (m_nCheckedCat == -1)
                ShowPromotionText(k);
            else
                ClearHighlights();
            if ((unsigned)m_nCheckedCat < 0xb) {   // = m_nCheckedCat < 0xb && m_nCheckedCat >= 0
                CareerB()->m_crewFlags[m_nCheckedCat + 11] = true;
                if (CareerB()->m_crewFlags[m_nCheckedCat + 11]) {
                    for (j = 0; j < 3; j++)
                        PB_SCROLL(j)->m_state = 1;
                    ShowCategoryInfo(m_nCheckedCat, false);
                } else {
                    for (j = 0; j < 3; j++)
                        PB_SCROLL(j)->m_state = 0;
                }
            }
        }
        break;
    case 0xaaaa0021: {
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x409))
            break;
        if ((unsigned)(k = a - 0x67000056) >= 0xc)   // = k < 0 || k >= 0xc
            break;
        if (m_nCheckedCat == -1) {
            // promote the whole category
            if (k == 6 || k == 7) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19d));
                break;
            }
            if (CountTotal(k) == 0 && k != 9 && k != 10 || CountTotal(k) <= 1 && (k == 9 || k == 10)) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19b));
                break;
            }
            if (CountUsed(6) == g_crewSlotPos[g_CampaignMode][6].y
                && CountUsed(7) == g_crewSlotPos[g_CampaignMode][7].y) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x198));
                break;
            }
            if (m_fCompDamage[6] >= 0.99f && m_fCompDamage[7] >= 0.99f) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19f));
                break;
            }
            if (m_fCompFlooding[6] >= 0.99f && m_fCompFlooding[7] >= 0.99f) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x17c));
                break;
            }
            if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x197), 1) == 1)
                break;
            CancelDrag();
            Promote(k, true);
        sortMode:
            SetSortMode(CareerB()->m_bSurfaced);
            break;
        }
        // move the crew of category k to the selected category m_nCheckedCat
        if (k == m_nCheckedCat)
            break;
        if (m_fCompDamage[m_nCheckedCat] >= 0.99f)
            goto noRoom;
        bool moved = false;
        if (!CareerB()->m_bSurfaced && (m_nCheckedCat == 9 || m_nCheckedCat == 10 || m_nCheckedCat == 0))
            break;
        if (m_nCheckedCat == 0) {
            if (k == 9) {
                if (CountCategory(10) > 1)
                    break;
            } else {
                int n9 = CountCategory(9);
                if (k == 10) {
                    if (n9 > 1)
                        break;
                } else if (n9 != 0 || CountCategory(10) != 0)
                    break;
            }
        }
        if (CountTotal(k) == 0) {
            g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19b));
            break;
        }
        if ((m_nCheckedCat == 9 || m_nCheckedCat == 10) && g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false))
            goto inRange;
        if (CountUsed(k) != 0 && m_nCheckedCat != 0xb && !TransferCrew(k, m_nCheckedCat, &moved, false, true))
            break;
        {
            int cats[12], counts[12], targets[12];
            int j, dst = m_nCheckedCat;
            for (j = 0; j < 12; j++) {
                cats[j] = -1;
                targets[j] = -1;
                counts[j] = CountUsed(j);
            }

            targets[0] = dst;
            cats[0] = k;
            BalanceSkills(cats, counts, targets, 0);
            BalanceAll(cats, counts, targets, 0);
        }
        ApplySkill(m_nCheckedCat, true);
        CancelDrag();
        if (m_nCheckedCat == 0)
            RebalanceAll();
        if (moved) {
            ApplySkill(k, true);
            g_pGame->m_sim->m_gameInfo->m_compState[m_nCheckedCat] = GetSkill(m_nCheckedCat, &g_pGame->m_sim->m_gameInfo->m_compSkill[m_nCheckedCat]);
            m_pSkillBars[m_nCheckedCat]->m_value = CareerB()->m_compSkill[m_nCheckedCat];
            RefreshCategory(m_nCheckedCat);
        }
        {
            int s = m_nCheckedCat;
            int slot = FindFreeSlot(s);
            if (m_fCompDamage[s] < 0.99f) {
                int t;
                if (slot > 0) {
                    if (s == 10)
                        t = GetSpecialType(slot - g_CrewRanges[10].first);
                    else
                        t = slot - g_CrewRanges[s].first;
                }
                if ((slot > 0 && !CareerB()->m_crewFlags[s * 3 + t + 39] || slot == -1) && (s == 9 || s == 10))
                    DistributeRecruits(s);
            }
        }
        SetSortMode(CareerB()->m_bSurfaced);
        m_bRedrawAll = true;
        break;
    }
    case 0xaaaa0006: {
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        int counts[3] = { pool0, poolA, poolB };
        UpdateSlider(counts[m_nPoolTab], m_nPoolTab, b);
        m_nSelPoolPetty = -1;
        m_nSelPoolSeaman = -1;
        m_nSelPoolOfficer = -1;
        break;
    }
    case 0xaaaa001f:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            goto sortMode;
        if ((k = a - 0x26550001) < 0xd && k >= 0) {
            // an officer
            if (m_nCheckedCat == -1) {
                if (g_crew[k].m_healthStatus == 2) {
                    if (!CareerB()->m_bSurfaced)
                        goto noSpecial;
                    if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x190), 1) == 1)
                        break;
                    CancelDrag();
                    DismissOfficer(k);
                    int r = MapRankIndex(k);
                    DismissTemporary(r);
                    if (r == 2) {
                        int j;
                        for (j = r; j < 5; j++)
                            if (g_crew[j].id != -1 && g_crew[j].m_healthStatus == 2)
                                DismissOfficer(j);
                    }
                    break;
                }
                if (g_crew[k].m_healthStatus != 1 || k == 8 || k == 9)
                    goto sortMode;
                CancelDrag();
                if (m_pOfficerIcons[8]->m_state == 0) {
                    AssignOfficer(k, 8, 0);
                    break;
                }
                if (m_pOfficerIcons[9]->m_state == 0) {
                    AssignOfficer(k, 9, 0);
                    break;
                }
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x191));
                break;
            }
            CancelDrag();
            if (m_fCompDamage[m_nCheckedCat] >= 0.99f)
                goto noRoom;
            if (m_nCheckedCat == 0 || m_nCheckedCat == 9 || m_nCheckedCat == 10) {
                if (!CareerB()->m_bSurfaced)
                    goto noOfficer;
                if (k == 0)
                    goto sameSlot;
                FillOfficer(k, 0);
                break;
            }
            if (m_nCheckedCat == 1) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x1fa));
                break;
            }
            if (m_nCheckedCat == 2) {
                if (k == 2 || k == 3 || k == 4)
                    goto sameSlot;
                if (FillOfficer(k, 2) || FillOfficer(k, 3) || FillOfficer(k, 4))
                    break;
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x68));
                break;
            }
            if (m_nCheckedCat < 9) {
                if (k - 2 == m_nCheckedCat)
                    goto sameSlot;
                FillOfficer(k, m_nCheckedCat + 2);
                break;
            }
            if (m_nCheckedCat != 0xb)
                goto sortMode;
            if (k == 0xb) {
            sameSlot:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x193));
                break;
            }
            {
                SCrewRec* o = &g_crew[k];
                if (o->id != -1 && o->m_healthStatus == 2)
                    goto kind2;
                if (o->id != -1 && o->m_healthStatus == 1)
                    goto kind1;
            }
            FillOfficer(k, 0xb);
            break;
        }
        if ((k = a - 0x27700001) < 0 || k >= 0x6c)
            goto sortMode;
        // a crew member
        if (m_pSlotFigures[k]->m_current == 0xc)
            break;
        if (m_nCheckedCat == -1) {
            if (g_crew[k + 13].m_healthStatus == 2) {
                if (CareerB()->m_bSurfaced) {
                if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x190), 1) == 1)
                    break;
                int cat, used;
                GetCategoryUsed(k, &used, &cat);
                CancelDrag();
                DismissTemporary(cat);
                int o = GetOfficerSlot(cat);
                if (o == -1) {
                    WriteMessage("page_barracks->invalid officer index\n");
                    break;
                }
                if (g_crew[o].id != -1 && g_crew[o].m_healthStatus == 2)
                    DismissOfficer(o);
                if (cat == 2) {
                    int j;
                    for (j = o; j < o + 3; j++)
                        if (g_crew[j].id != -1 && g_crew[j].m_healthStatus == 2)
                            DismissOfficer(j);
                }
                break;
                }
            noSpecial:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x195));
                break;
            }
            if (g_crew[k + 13].m_healthStatus != 1)
                goto sortMode;
            {
                int src;
                DropCrew(6, k, &src, -1);
            }
            break;
        }
        if (m_fCompDamage[m_nCheckedCat] >= 0.99f) {
        noRoom:
            g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x1a0));
            break;
        }
        if (m_nCheckedCat == 0xb) {
            if (g_crew[k + 13].id != -1 && g_crew[k + 13].m_healthStatus == 2) {
            kind2:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x199));
                break;
            }
            if (g_crew[k + 13].id != -1 && g_crew[k + 13].m_healthStatus == 1) {
            kind1:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19a));
                break;
            }
        }
        if (m_nCheckedCat == 0 && STAB_FIX(FixBridgeDoubleClick)) {   // A3-G1-29 (B): the man's category and the other gun's count, as the category version of this rule; k is a slot here
            int used29, cat29;
            GetCategoryUsed(k, &used29, &cat29);
            if (cat29 == 9) {
                if (CountCategory(10) > 1)
                    break;
            } else {
                int n9 = CountCategory(9);
                if (cat29 == 10) {
                    if (n9 > 1)
                        break;
                } else if (n9 != 0 || CountCategory(10) != 0)
                    break;
            }
        } else
        if (m_nCheckedCat == 0) {
            if (k == 9) {
                if (CountCategory(k) > 1)
                    break;
            } else if (k == 10) {
                if (CountCategory(k) > 1)
                    break;
            } else if (CountCategory(9) != 0 || CountCategory(10) != 0)
                break;
        }
        if ((m_nCheckedCat == 9 || m_nCheckedCat == 10) && g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        inRange:
            g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x194));
            break;
        }
        {
            CCareer* car;
            car = CareerB();
            if (!car->m_bSurfaced && (m_nCheckedCat == 9 || m_nCheckedCat == 10 || m_nCheckedCat == 0)) {
            noOfficer:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x2cb));
                break;
            }
            // (m_nCheckedCat, not a local copy: sh3.exe tests m_nCheckedCat == 10 again behind the m_nCheckedCat == 9 arm, nothing threaded)
            int slot = FindFreeSlot(m_nCheckedCat);
            if (slot == -1) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x196));
                break;
            }
            if (m_nCheckedCat == 9 && car->m_reported[0] || m_nCheckedCat == 10 && car->m_reported[GetSpecialType(slot - g_CrewRanges[10].first) + 3]) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x18f));
                break;
            }
            int src;
            DropCrew(m_nCheckedCat, k, &src, slot);
            if (m_fCompDamage[m_nCheckedCat] < 0.99f && slot > 0) {
                int t = slot - g_CrewRanges[m_nCheckedCat].first;
                if (t == 3)
                    t = 2;
                if (!CareerB()->m_crewFlags[m_nCheckedCat * 3 + t + 39] && (m_nCheckedCat == 9 || m_nCheckedCat == 10))
                    DistributeRecruits(m_nCheckedCat);
            }
        }
        break;
    case 0xaaaa0004:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0)
            break;
        if (g_MenuFocus_p3->IsKindOf(0x407)) {
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if ((k = a - 0x67000300) >= 0 && k < 6) {
                    // watch plans
                    if (m_pWatchPlanButtons[k]->m_current == 0)
                        break;
                    int j;
                    for (j = 0; j < 6; j++)
                        if (m_pWatchPlanButtons[j]->m_current == 3)
                            m_pWatchPlanButtons[j]->m_current = 2;
                    if (m_pWatchPlanButtons[k]->m_current == 2)
                        m_pWatchPlanButtons[k]->m_current = 3;
                    int cats[12], targets[12], counts[12];
                    // (the campaign-mode test is written at each use: sh3.exe evaluates it per store)
                    switch (k) {
                    case 0:
                        if (CareerB()->m_bSurfaced)
                            RebalanceAll();
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 6;
                        cats[1] = 7;
                        cats[2] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        cats[3] = 10;
                        cats[5] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        cats[6] = 5;
                        targets[0] = 2;
                        targets[1] = 0xb;
                        targets[2] = 1;
                        targets[3] = CareerB()->m_bSurfaced ? 3 : 4;
                        targets[4] = CareerB()->m_bSurfaced ? 0 : -1;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    case 1:
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 6;
                        cats[1] = 7;
                        cats[2] = 3;
                        cats[3] = 0;
                        cats[4] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        cats[5] = 10;
                        targets[0] = 2;
                        targets[1] = 1;
                        targets[2] = 5;
                        targets[3] = 4;
                        targets[4] = 0xb;
                        targets[5] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    case 2:
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 3;
                        cats[1] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        cats[2] = 10;
                        cats[3] = 0;
                        cats[4] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        cats[5] = 5;
                        cats[6] = 0xb;
                        cats[7] = 6;
                        cats[8] = 7;
                        targets[0] = 2;
                        targets[1] = 1;
                        targets[2] = 4;
                        targets[3] = 6;
                        targets[4] = 7;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    case 3:
                        RebalanceOfficers();
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 6;
                        cats[1] = 7;
                        cats[2] = 4;
                        cats[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        cats[4] = 0;
                        cats[5] = 10;
                        targets[0] = 2;
                        targets[1] = 1;
                        targets[2] = 5;
                        targets[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        targets[4] = 3;
                        targets[5] = 0xb;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    case 4:
                        RebalanceAll();
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 4;
                        cats[1] = 5;
                        cats[2] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        cats[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        cats[4] = 10;
                        cats[5] = 0xb;
                        cats[6] = 6;
                        cats[7] = 7;
                        targets[0] = 2;
                        targets[1] = 1;
                        targets[2] = 0;
                        targets[3] = 3;
                        targets[4] = 6;
                        targets[5] = 7;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    case 5:
                        RebalanceOfficers();
                        for (j = 0; j < sizeof(counts) / sizeof(counts[0]); j++) {
                            targets[j] = -1;
                            cats[j] = -1;
                            counts[j] = CountUsed(j);
                        }

                        cats[0] = 0;
                        cats[1] = 4;
                        cats[2] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                        cats[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                        cats[4] = 5;
                        cats[5] = 6;
                        cats[6] = 7;
                        targets[0] = 2;
                        targets[1] = 1;
                        targets[2] = 10;
                        targets[3] = 3;
                        targets[4] = 0xb;
                        targets[5] = 6;
                        targets[6] = 7;
                        BalanceSkills(cats, counts, targets, 0);
                        BalanceAll(cats, counts, targets, 0);
                        break;
                    }
                    CancelDrag();
                    m_bRedrawAll = true;
                    break;
                }
                if ((k = a - 0x27a50001) >= 0 && k < 0xb) {
                    // a compartment: show its crew info
                    if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                        break;
                    int j;
                    for (j = 0; j < k; j++)
                        CareerB()->m_crewFlags[j + 11] = false;
                    for (j = k + 1; j < 0xb; j++)
                        CareerB()->m_crewFlags[j + 11] = false;
                    ResetGauges(k, m_pDamageGauges);
                    if (CareerB()->m_crewFlags[k + 11]) {
                        ClearHighlights();
                        for (j = 0; j < 3; j++)
                            PB_SCROLL(j)->m_state = 1;
                        ShowCategoryInfo(k, false);
                    } else {
                        for (j = 0; j < 3; j++)
                            PB_SCROLL(j)->m_state = 0;
                    }
                    break;
                }
                if ((k = a - 0x27a60001) >= 0 && k < 0xb) {
                    // a compartment icon: select the compartment
                    if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                        break;
                    int j;
                    if (g_dcCategory == k) {
                        for (j = 0; j < 3; j++)
                            PB_SCROLL(j)->m_state = 0;
                        CareerB()->m_crewFlags[k + 11] = false;
                        g_dcCategory = -1;
                        m_pDamageIcons[k]->m_current = -1;
                        m_pDamageGauges[k]->m_current = -1;
                        break;
                    }
                    if (!CareerB()->m_bSurfaced && (k == 0 || k == 9 || k == 10)) {
                        g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x6d));
                        break;
                    }
                    g_dcCategory = k;
                    CareerB()->m_crewFlags[k + 11] = true;
                    int n = 0;
                    for (j = 0; j < m_nCatItems[k][15]; j++)
                        if (g_gaugeRecord2[m_nCatItems[k][j]] == 0.0f)
                            n++;
                    if (m_fCompDamage[k] == 0.0f && n == m_nCatItems[k][15])
                        SetTitle(k);
                    else {   // A3-SIDE-17: braces (the STAB_ORIG was a statement of its own and also ran after SetTitle with Enabled=0)
                        STAB_DO(StabFmtCut(m_szTitle, sizeof(m_szTitle), GetMenuString(k + 0xf5), "", 0)) STAB_ORIG(sprintf(m_szTitle, GetMenuString(k + 0xf5)))   // UI-12
                    }
                    ClearHighlights();
                    CareerB()->m_crewFlags[k + 11] = false;
                    ResetGauges(k, m_pDamageIcons);
                    CareerB()->m_crewFlags[k + 11] = false;
                    ResetGauges(k, m_pDamageGauges);
                    for (j = 0; j < 3; j++)
                        PB_SCROLL(j)->m_state = 1;
                    ShowCategoryInfo(k, false);
                    break;
                }
                if ((k = a - 0x67000415) >= 0 && k < 1) {
                    ClearQualSelection();
                    ClearHighlights();
                    int j;
                    for (j = 0; j < 3; j++) {
                        PB_SCROLL(j)->m_state = 0;
                        m_szInfoText[j * 0x200] = 0;
                    }
                }
                break;
            }
            if ((k = a - 0x67000415) >= 0 && k < 1) {
                m_pSelFrame->m_state = 0;
                break;
            }
            if ((k = a - 0x27a90001) == 0) {
                Open(m_escPage, 0);
                break;
            }
            if ((k = a - 0x67000612) >= 0 && k < 7) {
                if (CareerB()->m_medalsInPatrol[k] != 0 && m_nSelMedal != k) {
                    m_nSelMedal = k;
                    ((MenuRadio*)m_pMedalButtons[k])->Check();
                    ShowQualIcons2(m_nSelMedal);
                    m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                } else {
                    m_nSelMedal = -1;
                    ((MenuCheckBox*)m_pMedalButtons[k])->m_checked = false;
                    ResetCrewIcons();
                    m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                }
                break;
            }
            if ((k = a - 0x67000642) >= 0 && k < 9) {
                if (CareerB()->m_assignQual && m_nSelCourse != k) {
                    m_nSelCourse = k;
                    ((MenuRadio*)m_pCourseChecks[k])->Check();
                    ShowCourseIcons(m_nSelCourse);
                    m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                } else {
                    m_nSelCourse = -1;
                    ((MenuCheckBox*)m_pCourseChecks[k])->m_checked = false;
                    ResetCrewIcons();
                    m_nSelSeaman = -1; m_nSelPetty = -1; m_nSelOfficer = -1;
                }
                // (each branch stores the -1s: the original's true and false paths end in different tails)
            }
            break;
        }
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x408))
            break;
        if ((k = a - 0x67000416) == 0) {
            Open(0x4000000, 0.1f);
            Refresh();
            break;
        }
        if ((k = a - 0x6700001b) == 0) {
            if (CheckCareerStart()) {
                SaveCrewTemplate(0);
                Open(0x4000000, 0);
            }
            break;
        }
        if ((k = a - 0x6700002a) == 0) {
            // hire button
            if (m_nSelPoolOfficer < 0x20 && m_nSelPoolOfficer >= 0) {
                HireFromPoolAsk(m_nSelPoolOfficer, true);
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
                break;
            }
            int s = m_nSelPoolPetty;
            if (s == -1)
                s = m_nSelPoolSeaman;
            if (s >= 0 && s < 0xc) {
                if (m_pPoolCrewIcons[s]->m_current == 0 || m_pPoolCrewIcons[s]->m_current == 1) {
                    m_nSelPoolPetty = s;
                    HireCrewAsk(s, true, true);
                    m_nSelPoolPetty = -1;
                    ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
                } else {
                    m_nSelPoolSeaman = s;
                    HireCrewAsk(s, false, true);
                    m_nSelPoolSeaman = -1;
                    ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
                }
            }
            break;
        }
        if ((k = a - 0x6700002b) == 0) {
            // return button: the selected officer / crew member goes back to the pool
            int i = m_nSelOfficer;
            if (i < 13 && i >= 0) {
                m_pPoolTabs[0]->Check();
                m_nPoolTab = 0;
                m_pPoolList->m_current = 0;
                ShowPoolPos(0);
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nOfficers, m_nPoolScroll[0], 0);
                if (g_submarineCfg[g_CampaignMode].m_nrMinOff >= g_nOfficers) {
                    g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x7ac));
                    ShowOfficerIcon(i);
                    break;
                }
                if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x64), 1) == 1) {
                    ShowOfficerIcon(i);
                    break;
                }
                m_nSelOfficer = i;
                ReturnOfficer();
                m_pOfficerIcons[i]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + i], m_fPostBoxY[g_CampaignMode * 13 + i], 32.0f, 40.0f, 0);
                UpdateRankSkill(i);
                m_bRedrawAll = true;
                m_nSelOfficer = -1;
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
                break;
            }
            i = m_nSelPetty;
            if (i == -1)
                i = m_nSelSeaman;
            if (i < 0 || i >= 0x6c)
                break;
            if (m_pSlotFigures[i]->m_current == 0xc)
                break;
            int c, s;
            GetSelection(i, &c, &s);
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                m_pSlotFigures[i]->MoveTo(m_fSlotX[c][s], m_fSlotY[c][s], 16.0f, 40.0f, 0);
                break;
            }
            if (m_pSlotFigures[i]->m_current >= 2)
                m_nPoolTab = 2;
            else
                m_nPoolTab = 1;
            m_pPoolTabs[m_nPoolTab]->Check();
            m_pPoolList->m_current = m_nPoolTab;
            ShowPoolPos(m_nPoolTab); int cm = g_CampaignMode;
            switch (m_nPoolTab) {
            case 1:
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nA, m_nPoolScroll[1], 1);
                if (g_submarineCfg[cm].m_nrMinPO >= g_nPettyOfficers) {
                    g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x7ad));
                    ShowCrewIcons(i, c, s);
                    return MenuPage::Message(msg, a, b);
                }
                break;
            case 2:
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nB, m_nPoolScroll[2], 2);
                if (g_submarineCfg[cm].m_nrMinSeamen >= g_nSeamen) {
                    g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x7ae));
                    ShowCrewIcons(i, c, s);
                    return MenuPage::Message(msg, a, b);
                }
                break;
            }
            if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x64), 1) == 1) {
                ShowCrewIcons(i, c, s);
                break;
            }
            MoveToCareer(i);
            m_nSelSeaman = -1;
            m_nSelPetty = -1;
            m_bRedrawAll = true;
            m_pSlotFigures[i]->MoveTo(m_fSlotX[c][s], m_fSlotY[c][s], 16.0f, 40.0f, 0);
            ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
            break;
        }
        if ((k = a - 0x6700002c) == 0) {
            // qualification display mode on / off
            ResetCrewIcons();
            Refresh();
            CareerB()->m_bQualView = !CareerB()->m_bQualView;
            if (CareerB()->m_bQualView) {
                m_pPoolViewItems[9]->SetTextID(0x7c2);
                m_pPageCaption->SetTextID(0x15);
            } else {
                m_pPoolViewItems[9]->SetTextID(0x7c1);
                m_pPageCaption->SetTextID(0x12);
            }
            ResetAlpha();
        }
        break;
    case 0xaaaa0003:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            int j;
            if ((k = a - 0x27300001) >= 0 && k < 0xc) {
                // a crew pool entry
                for (j = 0; j < 13; j++)
                    m_pOfficerIcons[j]->m_current = g_crew[j].m_healthStatus * 2;
                PB_CLEAR_ODD_CREW(0);
                switch (m_pPoolCrewIcons[k]->m_current) {
                case 0:
                    for (j = 0; j < 12; j++)
                        if (m_pPoolCrewIcons[j]->m_current % 2 == 1)
                            m_pPoolCrewIcons[j]->m_current--;
                    m_pPoolCrewIcons[k]->m_current = 1;
                    m_nSelPoolPetty = k;
                    m_nSelPoolSeaman = -1;
                    m_nSelPoolOfficer = -1;
                    m_nSelSeaman = -1;
                    m_nSelPetty = -1;
                    m_nSelOfficer = -1;
                    break;
                case 1:
                    m_pPoolCrewIcons[k]->m_current = 0;
                    m_nSelPoolSeaman = -1;
                    m_nSelPoolOfficer = -1;
                    m_nSelSeaman = -1;
                    m_nSelPetty = -1;
                    m_nSelOfficer = -1;
                    m_nSelPoolPetty = -1;
                    break;
                case 2:
                    for (j = 0; j < 12; j++)
                        if (m_pPoolCrewIcons[j]->m_current % 2 == 1)
                            m_pPoolCrewIcons[j]->m_current--;
                    m_pPoolCrewIcons[k]->m_current = 3;
                    m_nSelPoolSeaman = k;
                    m_nSelPoolOfficer = -1;
                    m_nSelSeaman = -1;
                    m_nSelPetty = -1;
                    m_nSelOfficer = -1;
                    m_nSelPoolPetty = -1;
                    break;
                case 3:
                    m_pPoolCrewIcons[k]->m_current = 2;
                    m_nSelPoolOfficer = -1;
                    m_nSelSeaman = -1;
                    m_nSelPetty = -1;
                    m_nSelOfficer = -1;
                    m_nSelPoolPetty = -1;
                    m_nSelPoolSeaman = -1;
                    break;
                }
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = m_nSelPoolPetty == -1 && m_nSelPoolSeaman == -1 ? 0 : 1;
            } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
                // a crew member
                if (m_pSlotFigures[k]->m_current == 0xc)
                    break;
                for (j = 0; j < 13; j++)
                    m_pOfficerIcons[j]->m_current = PB_HIGHLIGHT(g_crew[j]) ? 6 : g_crew[j].m_healthStatus * 2;
                for (j = 0; j < 0x20; j++)
                    m_pPoolOfficerIcons[j]->m_current = 0;
                for (j = 0; j < 12; j++)
                    if (m_pPoolCrewIcons[j]->m_current % 2 == 1)
                        m_pPoolCrewIcons[j]->m_current--;
                int cur = m_pSlotFigures[k]->m_current;
                if (cur % 2 == 1 && cur != 0xd) {
                    if (PB_HIGHLIGHT(g_crew[k + 13]))
                        m_pSlotFigures[k]->m_current = (g_crew[k + 13].m_grade < 3) + 0xd;
                    else
                        m_pSlotFigures[k]->m_current--;
                    m_nSelSeaman = -1;
                    m_nSelPetty = -1;
                } else {
                    ClearSelection(k, cur + 1);
                    if (g_crew[k + 13].m_grade > 2) {
                        m_nSelPetty = k;
                        m_nSelSeaman = -1;
                    } else {
                        m_nSelSeaman = k;
                        m_nSelPetty = -1;
                    }
                }
                m_nSelPoolOfficer = -1;
                m_nSelOfficer = -1;
                m_nSelPoolPetty = -1;
                m_nSelPoolSeaman = -1;
                ClearQualSelection();
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = m_nSelPetty == -1 && m_nSelSeaman == -1 ? 0 : 1;
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
            } else if ((k = a - 0x26550001) >= 0 && k < 0xd) {
                // an officer
                int ri;
                for (ri = 0; ri < 12; ri++) {
                    for (j = g_CrewRanges[ri].first - 13; j < g_CrewRanges[ri].last - 13; j++) {
                        if (g_crew[j + 13].id == -1)
                            continue;
                        int c = m_pSlotFigures[j]->m_current;
                        if (c % 2 != 1 || c == 0xd)
                            continue;
                        if (PB_HIGHLIGHT(g_crew[j + 13]))
                            m_pSlotFigures[j]->m_current = (g_crew[j + 13].m_grade < 3) + 0xd;
                        else
                            m_pSlotFigures[j]->m_current--;
                    }
                }
                if (m_pOfficerIcons[k]->m_current % 2 == 0) {
                    m_nSelOfficer = k;
                    if (PB_HIGHLIGHT(g_crew[k]))
                        m_pOfficerIcons[k]->m_current = 1;
                    else
                        m_pOfficerIcons[k]->m_current++;
                } else {
                    m_nSelOfficer = -1;
                    if (PB_HIGHLIGHT(g_crew[k]))
                        m_pOfficerIcons[k]->m_current = 6;
                    else
                        m_pOfficerIcons[k]->m_current--;
                }
                for (j = 0; j < 13; j++)
                    if (j != k)
                        m_pOfficerIcons[j]->m_current = PB_HIGHLIGHT(g_crew[j]) ? 6 : g_crew[j].m_healthStatus * 2;
                for (j = 0; j < 12; j++)
                    m_pPoolCrewIcons[j]->m_current = m_nPoolTab != 1 ? 2 : 0;
                for (j = 0; j < 0x20; j++)
                    m_pPoolOfficerIcons[j]->m_current = 0;
                m_nSelPoolOfficer = -1;
                m_nSelPoolPetty = -1;
                m_nSelPoolSeaman = -1;
                m_nSelPetty = -1;
                m_nSelSeaman = -1;
                ClearQualSelection();
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = m_nSelOfficer != -1;
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
            } else if ((k = a - 0x24050002) < 0x20 && k >= 0) {
                // an officer pool entry
                switch (m_pPoolOfficerIcons[k]->m_current) {
                case 0:
                    for (j = 0; j < 0x20; j++)
                        if (m_pPoolOfficerIcons[j]->m_current == 1)
                            m_pPoolOfficerIcons[j]->m_current--;
                    m_pPoolOfficerIcons[k]->m_current = 1;
                    m_nSelPoolOfficer = k;
                    break;
                case 1:
                    m_pPoolOfficerIcons[k]->m_current = 0;
                    m_nSelPoolOfficer = -1;
                    break;
                }
                for (j = 0; j < 13; j++)
                    m_pOfficerIcons[j]->m_current = g_crew[j].m_healthStatus * 2;
                PB_CLEAR_ODD_CREW(0);
                m_nSelPoolPetty = PbSel(true, -1, 0);
                m_nSelPoolSeaman = -1;
                m_nSelPetty = -1;
                m_nSelSeaman = -1;
                m_nSelOfficer = -1;
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = m_nSelPoolOfficer != -1;
            } else {
                ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
                ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
            }
        }
        if (m_nPoolScrollMax != 0) {
            int base[3] = { 0, 0x20, 0x3e };
            int cnt[3] = { pool0, poolA, poolB };
            switch (a) {   // sh3.exe 0x4351c1: a switch on a; the resets are merged tails
            case 0x67000004:
                PoolPageUp(cnt[m_nPoolTab], m_nPoolTab, base[m_nPoolTab]);
                m_nSelPoolPetty = -1; m_nSelPoolSeaman = -1; m_nSelPoolOfficer = -1;
                break;
            case 0x67000005:
                PoolPageDown(cnt[m_nPoolTab], m_nPoolTab, base[m_nPoolTab]);
                m_nSelPoolPetty = -1; m_nSelPoolSeaman = -1; m_nSelPoolOfficer = -1;
            }
        }
        break;
    }
    return MenuPage::Message(msg, a, b);
}

#undef PB_SCROLL
#undef PB_HIGHLIGHT
#undef PB_CLEAR_ODD_CREW

// End-of-patrol crew reset (in port): the extra crew of records 111..120 is moved to the
// quarters 6, 7 or categories 5, 3, 4; the damage control officer (post 11) takes a free post;
// every surviving member is restored (fatigue to the grade minimum, morale to the maximum,
// health full, WasWounded m_wasWounded = he was wounded, fit again) and the lost (kind 2) are removed
// from the rank counters.  The casualty counters are reset.  (name invented)
// FUNCTION: SH3 0x00435300
void CPageBarracks::ResetCrewState()
{ SCrewRec* crew = g_crew;
    int cat = 0;
    int dummy;
    bool touched[11] = { false, false, false, false, false, false, false, false, false, false, false };
    int cats[5] = { 6, 7, 5, 3, 4 };
    int i, t;
    for (i = 111; i < 121; i++) {
        if (crew[i].id != -1) {
            for (t = 0; t < 5; t++) {
                if (MoveToCategory(cats[t], i, false))
                    break;
                if (t == 4) {
                    // SH3A-50: before the man is deleted, the posts RebalanceAll also sends men to (1, 2, 8 on boats that
                    // show it, 0); the message and the deletion only when none has room.  Everyone placed: unchanged.
                    if (StabOn() && (MoveToCategory(1, i, false) || MoveToCategory(2, i, false)
                                     || (g_CampaignMode != 0 && g_CampaignMode != 3 && MoveToCategory(8, i, false))
                                     || MoveToCategory(0, i, false)))
                        break;
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x196));
                }
            }
            crew[i].id = -1;
        }
    }
    if (crew[11].id != -1) {
        for (i = 0; i < 11; i++) {
            if (crew[i].id == -1) {
                crew[i] = crew[11];
                crew[i].id = MapRankIndex(i);
                crew[11].id = -1;
                SwapOfficerIcons(i, 11);
                m_nOfficerFace[i] = m_nOfficerFace[11];
                break;
            }
        }
    }
    for (i = 0; i < 111; i++) {
        if (crew[i].id == -1)
            continue;
        if (crew[i].m_healthStatus != 2) {
            float f = g_crewMoraleMax[crew[i].m_grade];
            crew[i].m_fatigue = g_crewFatigueMin[crew[i].m_grade];
            if (crew[i].m_medalIdx[2] == 2 || crew[i].m_medalIdx[3] == 3)
                f = 1.0f;
            crew[i].m_hitPoints = PB_FULL_HP(crew[i]);   // SH3A-54 (B, FixMedalHitPoints): the medal bonus was wiped here at patrol start
            crew[i].m_morale = f;
            crew[i].m_wasWounded = STAB_FIX(FixWoundedBadge) && crew[i].m_wasWounded || crew[i].m_healthStatus == 1;   // A3-G1-27 (B): the second showing of the port barracks wiped the flag (kind is already 0 then); InitCrewCounts clears it at the next mission start
            crew[i].m_healthStatus = 0;
            crew[i].m_bReassigned = false;
        } else {
            crew[i].id = -1;
            if (crew[i].m_grade < 3)
                g_nSeamen--;
            else if (crew[i].m_grade < 6)
                g_nPettyOfficers--;
            else
                g_nOfficers--;
            if (i < 13)
                cat = MapRankIndex(i);
            else
                GetCategoryUsed(i - 13, &dummy, &cat);
            STAB_DO(if (cat >= 0 && cat < 11) touched[cat] = true) STAB_ORIG(touched[cat] = true)   // SH3A-58 (3): touched[11]
        }
    }
    for (i = 0; i < 11; i++)
        ApplySkill(i, touched[i]);
    m_bRedrawAll = true;
    m_nLastSunk = 0;
    m_nLastLost = 0;
    m_nLastWounded = 0;
    m_nLost = 0;
    m_nWounded = 0;
    g_crewLostCount = 0;
    g_crewWoundedCount = 0;
}

// Start-of-mission / page set-up: clears the casualty counters and the compartment damage /
// flooding levels, recomputes the skill levels and counts the seamen, petty officers and
// officers on board (post 10 does not count on boat classes 0 and 3).  In a mission the gun
// crews are sent below; in port the damage control team is broken up and the bridge is manned
// from the other stations (BalanceSkills / BalanceAll with the bridge as the only target).
// FUNCTION: SH3 0x00435580
void CPageBarracks::InitCrewCounts()
{
    int i, c;
    m_nLastSunk = 0;
    m_nLastLost = 0;
    m_nLastWounded = 0;
    m_nLost = 0;
    m_nWounded = 0;
    g_crewLostCount = 0;
    g_crewWoundedCount = 0;
    for (i = 0; i < 12; i++) {
        m_fCompDamage[i] = 0;
        m_fCompFlooding[i] = 0;
        g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
        m_pSkillBars[i]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[i];
    }
    g_nSeamen = 0;
    g_nPettyOfficers = 0;
    g_nOfficers = 0;
    for (c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            SCrewRec* r = &g_crew[i];
            if (r->id != -1 && g_crewSlotPos[g_CampaignMode][c].y != 0) {
                if (r->m_grade < 3)
                    g_nSeamen++;
                else if (r->m_grade < 6)
                    g_nPettyOfficers++;
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                    r->m_wasWounded = false;
            }
        }
    }
    for (i = 0; i < 13; i++) {
        SCrewRec* r = &g_crew[i];
        if (r->id != -1 && r->m_grade >= 6) {
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                r->m_wasWounded = false;
            if (g_CampaignMode != 0 && g_CampaignMode != 3 || i != 10)
                g_nOfficers++;
        }
    }
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        RebalanceSpecial(true);
        m_nPendingWatch = ((bool (*)())IsPlayerHullAboveWater)() ? 2 : 1;
        return;
    }
    RebalanceSpecial(false);
    PlaceSpecialists();
    int mode = g_CampaignMode;
    int targets[12] = { 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
    int cats[12] = { 6, 7, 11, mode == 0 || mode == 3 ? -1 : 9, 10, 5, mode == 0 || mode == 3 ? -1 : 8, 3, 4, 1, 2, -1 };
    int counts[12];
    bool changed = false;
    for (c = 0; c < 12; c++)
        counts[c] = CountUsedInl(c);
    BalanceSkills(cats, counts, targets, &changed);
    BalanceAll(cats, counts, targets, &changed);
    if (changed)
        m_bRedrawAll = true;
    g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
    m_pSkillBars[0]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[0];
}

// Reloads every officer face picture (after a load) and redraws the posts and categories.
// FUNCTION: SH3 0x00435950
void CPageBarracks::ReloadOfficerFaces()
{
    char buf[256];
    LoadOfficerFaces();
    m_bRedrawAll = true;
    int i;
    for (i = 0; i < 13; i++) {
        int face = g_crew[i].m_index;
        for (int j = 0; j < 7; j++) {
            sprintf(buf, "DATA/Menu/Data/ofaces/%s_0.tga", g_OfficerFaces[STAB_SEL(StabClamp(face, 0, 51), face)]);   // SH3A-46
            m_pOfficerIcons[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, j * 0.125f, 0.0f, 0.125f, 0.625f);
        }
    }
    for (i = 0; i < 13; i++)
        UpdateOfficer(i);
    ApplySkills();
}

// Repair step of a damage value *p of compartment cat (0 < *p < 0.99): each time the work
// accumulator *acc reaches 1, *p falls at the work rate of the compartment's crew strength (+
// damage control), if the compartment has enough hands.  (name invented; nothing is trained)
// FUNCTION: SH3 0x00435a20
void CPageBarracks::TrainSkill(float* p, int cat, float* acc)
{
    if (*p < 0.99f && *p > 0.0f) {
        if (g_pGame->m_sim->m_gameInfo->m_compSkill[cat] != 0.0f
            || g_dcCategory == cat && g_pGame->m_sim->m_gameInfo->m_compSkill[11] != 0.0f) {
            if (*acc >= 1.0f) {
                *acc = 0;
                if (IsCategoryFull(cat)) {
                    if (g_dcCategory == cat)
                        DecaySkill(CREWMOD_REPAIR(SH3RK_FLOODING, cat, -1, *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat] + g_pGame->m_sim->m_gameInfo->m_compSkill[11]), cat, p);
                    else
                        DecaySkill(CREWMOD_REPAIR(SH3RK_FLOODING, cat, -1, *p, g_pGame->m_sim->m_gameInfo->m_compSkill[cat]), cat, p);
                }
            }
            return;
        }
    }
    *acc = 0;
}

// ---- UpdateCrew (0x435b30) declarations.  The objects are the ones CGameInfo::CheckDamageStatus reads (unit_Ship's wpn_Cannons, SelNode / CZoneState), with the members this function needs in addition (zone virtuals, node +0xc).
extern char g_zoneGaugeIdx[];                  // 0x566898  zone type -> gauge index (-1: none)
// The torpedo tube objects are the `dummy' pointers of four of Game.cpp's UZO slots (GameShared.h)
#define g_bowTubesType8 g_SlotsUZO14[8].dummy      // 0x546da8  torpedo tubes (boat type 8: bow)
#define g_sternTubesType8 g_SlotsUZO14[10].dummy     // 0x546e70  (boat type 8: stern)
#define g_bowTubes g_SlotsUZO12_p[8].dummy    // 0x5468f8  (other boats: bow)
#define g_sternTubes g_SlotsUZO12_p[9].dummy    // 0x54695c  (other boats: stern)
extern sAutoList* g_FullSelNodes;           // 0x5547d4  (Mission/MisSelection.cpp)
extern float g_officerTrainTime[];          // 0x54708c  officer training accumulators (.bss, used only here)
extern float g_skillTrainTime[];            // 0x5470b8  skill training accumulators (.bss, used only here)
extern int g_subVersion;                    // 0x5f6040
// (CGameInfo::GetValue1feaa0 0x4e1a00 / QueueMessage 0x4ef9e0: ../GameShared.h.)
inline void BkZoneMsg(bool* f, char* buf, int str, int msg, long date, long time) { if (!*f) { STAB_DO(StabFmtCut(buf, 256, MenuStr(str), "", 0)) STAB_ORIG(sprintf(buf, MenuStr(str))) *f = true; if (CareerInfo()->IsCrewSlotFilled(0)) { PatrolLog()->AddEntry((CLogEntry*)new CLogText(buf, 0, 0, date, time, 0)); CareerB()->QueueMessage(0, msg, date, time); } } }   // UI-12
inline void BkFmt(char* buf, int fmt, int str) { char* f = MenuStr(fmt); STAB_DO(StabFmtCut(buf, 256, f, "s", StabSLen(MenuStr(str)), MenuStr(str))) STAB_ORIG(sprintf(buf, f, MenuStr(str))) }   // UI-12
inline void BkLog(char* buf, int slot, long date, long time) { if (slot != -1 && g_pGame->m_sim->m_gameInfo->IsCrewSlotFilled(slot)) PatrolLog()->AddEntry((CLogEntry*)new CLogText(buf, 0, slot, date, time, 0)); }
// The three helpers above are UpdateCrew's log entries.

// (UpdateCrew walks the player boat's guns, SSimArmament::m_pWeapons' wpn_Cannons, and the damage zones of
// the selection points, Mission's SelNodes: SH3Collisions' CZoneStates)
// Non-null if the parent of rec's object is on the parent chain of the object ap points to
// (gameinfo.cpp IsOnParentChain).
inline sObject* BkOnParentChain(sAutoPointer& ap, wpn_Cannon* rec)
{
    for (sObject* o = (sObject*)ap.Get(); o; o = o->parent)
        if (o->parent == rec->target)
            return o->parent;
    return 0;
}

// Per-frame update of the damage/repair view: torpedo tubes and equipment, damage zones,
// repair progress and the damage reports of the crew.  Mirrors CGameInfo::CheckDamageStatus.
// FUNCTION: SH3 0x00435b30
void CPageBarracks::UpdateCrew(float dt)
{
    int nTubes = 0;
    int nOther = 0;
    long date, time;
    GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
    if (!m_pPlayerShip)
        m_pPlayerShip = (unit_Ship*)((sRuntimeInstance*)g_pGame->m_sim->m_player)->FindSubObjectByID(0, 0x2e7a6593, 0);
    STAB_RET(!m_pPlayerShip) int item = 0x7a;   // SH3A-60: a boat without the damage controller
    float maxOther = 0.0f;
    float maxTube = 0.0f;
    float maxZ = 0.0f;
    CareerInfo()->IsPlayerSubmerged(g_pGame->m_sim);
    for (SSimAutoList* n = m_pPlayerShip->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* rec = (wpn_Cannon*)n->m_nMember;
        if (rec->m_nGunType == 1) {
            if (CareerB()->m_coningTower == 8) {
                if (BkOnParentChain(g_bowTubesType8, rec)) {
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[0];
                    item = 0x40;
                } else if (BkOnParentChain(g_sternTubesType8, rec)) {
                    item = 0x41;
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[1];
                } else {
                    item = 0x42;
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[2];
                }
                UpdateItem(rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_pBoundDamage;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            } else if (CareerB()->m_coningTower == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
                if (BkOnParentChain(g_bowTubes, rec)) {
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[0];
                    item = 0x40;
                } else if (BkOnParentChain(g_sternTubes, rec)) {
                    item = 0x42;
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[1];
                }
                UpdateItem(rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_pBoundDamage;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            } else {
                if (BkOnParentChain(g_bowTubes, rec)) {
                    if (g_CampaignMode != 3) {
                        rec->m_pCrewFactor = &CareerB()->m_radioSkill[0];
                        item = 0x40;
                    } else
                        item = 0x7a;
                } else if (BkOnParentChain(g_sternTubes, rec)) {
                    if (g_CampaignMode != 3) {
                        rec->m_pCrewFactor = &CareerB()->m_radioSkill[1];
                        item = 0x41;
                    } else
                        item = 0x7b;
                } else if (g_CampaignMode != 3) {
                    rec->m_pCrewFactor = &CareerB()->m_radioSkill[2];
                    item = 0x42;
                } else
                    item = 0x7b;
                UpdateItem(rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_pBoundDamage;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            }
        } else if (rec->m_nGunType == 0) {
            rec->m_pCrewFactor = &CareerB()->m_compState[9];
            UpdateItem(rec, 0x3e, 9, &nOther, 0x18, 0x3e, dt, date, time);
            float* v = rec->m_pBoundDamage;
            item = 0x3e;
            if (maxOther < *v && *v < 0.99f)
                maxOther = *v;
        }
    }
    int n2 = 0;
    int n15 = 0;
    SelNode* z = (SelNode*)g_FullSelNodes;
    while (z) {
        int type = z->m_pPoint->m_pZone->m_nType;
        if (type < 0 || type >= 200 || g_zoneGaugeIdx[type] == -1) {   // SH3A-58 (1; C9b: always): zone ids >= 200 read past g_zoneGaugeIdx[200]
            SelNode* next = (SelNode*)z->next;
            delete z->m_pOwner;
            z = next;
            continue;
        }
        if (type < 200)
            UpdateCompartment(type, &z->m_pPoint->m_fLevel, g_zoneGaugeIdx[type], &z->m_pPoint->m_fFlood);
        int nShown = 0;
        SetGauge2(z->m_pPoint->m_fLevel, g_zoneGaugeIdx[type]);
        if (z->m_pPoint->m_nLinks) {
            maxZ = 0.0f;
            int cnt = 0;
            for (int i = 0; i < z->m_pPoint->m_nLinks; i++) {
                CZoneState* c = z->m_pPoint->m_pLinks[i];
                if (c) {
                int k = (unsigned)c->m_pZone->m_nType < 200 ? g_itemEquipIdx[c->m_pZone->m_nType] : -1;   // C9b: a link zone type past the table: no item
                if (k != -1) {
                char cat = g_zoneGaugeIdx[type];
                if (cat == 10 || cat == 9) {
                    if (c->m_fLevel >= 0.999f)
                        cnt++;
                    if (cnt == z->m_pPoint->m_nLinks)
                        z->m_pPoint->SetDamage(0.99f, !CareerB()->m_bSurfaced, 1, 0);
                    if ((cat = g_zoneGaugeIdx[type]) != 9 || k != 0x19)
                        continue;
                }
                if (k == 2) {
                    if (++n2 == 2)
                        k = 0x12;
                } else if (k == 0xf && ++n15 == 2)
                    k = 0x14;
                SetGauge(cat, z->m_pPoint->m_pLinks[i]->m_fLevel);
                float* acc = &g_itemTrainTime[k];
                *acc += dt;
                c = z->m_pPoint->m_pLinks[i];
                // SH3A-59 (B, FixDuplicateItemRepair): the remapped second unit (k = 0x12 / 0x14) repairs its own
                // slot; TrainItem wrote g_gaugeRecord2[g_itemEquipIdx[id]] (the first unit's) and named the first unit
                TryTrainItem(&c->m_fLevel, c->m_pZone->m_nType, g_zoneGaugeIdx[type], acc,
                             STAB_FIX(FixDuplicateItemRepair) && k != g_itemEquipIdx[c->m_pZone->m_nType] ? k : -1);
                g_gaugeRecord2[k] = z->m_pPoint->m_pLinks[i]->m_fLevel;
                CareerB()->m_crewFlags[k + 22] = true;
                if (maxZ < z->m_pPoint->m_pLinks[i]->m_fLevel && z->m_pPoint->m_pLinks[i]->m_fLevel < 0.99f)
                    maxZ = z->m_pPoint->m_pLinks[i]->m_fLevel;
                c = z->m_pPoint->m_pLinks[i];
                if (c->m_fLevel != 0.0f) {
                    SetItemColor(k, true, c->m_fLevel);
                    nShown++;
                    c = z->m_pPoint->m_pLinks[i];
                    int slot, text;
                    GetItemLogInfo(c->m_pZone->m_nType, &slot, &text);
                    if (c->m_fLevel < 0.99f && !m_bDamagedLogged[k]) {
                        if (g_CampaignMode == 3 && k == 0x12) {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(0x1c5)), MenuStr(0x1c5))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(0x1c5)))   // UI-12
                        } else if (g_CampaignMode == 3 && k == 0x14) {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(0x1d2)), MenuStr(0x1d2))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(0x1d2)))   // UI-12
                        } else {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(k + 0x1c3)), MenuStr(k + 0x1c3))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(k + 0x1c3)))   // UI-12
                        }
                        BkLog(m_szLogBuf, slot, date, time);

                        m_bDamagedLogged[k] = true;
                    } else if (c->m_fLevel >= 0.99f && !m_bDestroyedLogged[k]) {
                        char* fmt = MenuStr(0x27a);
                        STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(k + 0x1c3)), MenuStr(k + 0x1c3))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(k + 0x1c3)))   // UI-12
                        BkLog(m_szLogBuf, slot, date, time);

                        m_bDestroyedLogged[k] = true;
                    }
                } else {
                    m_bDestroyedLogged[k] = false;
                    m_bDamagedLogged[k] = false;
                    m_pItemPictures[k]->m_state = 0;
                    ColorToQuat(0xffffffff, *(Quat*)m_pItemPictures[k]->m_tint, true);
                }
                }
                } else if ((g_zoneGaugeIdx[type] == 10 || g_zoneGaugeIdx[type] == 9) && ++cnt == z->m_pPoint->m_nLinks)
                    z->m_pPoint->SetDamage(0.99f, !CareerB()->m_bSurfaced, 1, 0);
            }
        }
        int cat = g_zoneGaugeIdx[type];
        g_officerTrainTime[cat] += dt;
        TryTrainOfficer(&z->m_pPoint->m_fLevel, cat, &g_officerTrainTime[cat], &z->m_pPoint->m_fWater);
        if (maxZ < z->m_pPoint->m_fLevel && z->m_pPoint->m_fLevel < 0.99f)
            maxZ = z->m_pPoint->m_fLevel;
        char c9 = g_zoneGaugeIdx[type];
        if (c9 == 9 && maxZ < maxOther)
            maxZ = maxOther;
        if (g_zoneGaugeIdx[type] == 10 && maxZ < maxTube)  // re-read: the original tests == 10 also after the == 9 arm
            maxZ = maxTube;
        if (g_dcCategory != -1 && g_dcCategory == c9) {
            if (maxZ > 0.0f) {
                CCareer* cr = CareerB();
                float s = cr->m_compSkill[c9] + cr->m_compSkill[11];
                float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
                float rate;
                if (CareerB()->m_bSilentRunning || !((rate = k * s * 0.2f) > 0.0f)) {  // logic fix: a NaN rate takes this branch
                    m_pHammer->m_state = 0;
                    m_pTitle->m_state = 0;
                    m_pTitle->m_state = 1;
                } else if (maxZ / rate * 60.0f < 0.0f) {
                    m_pHammer->m_state = 0;
                    m_pTitle->m_state = 0;
                } else {
                    if (IsCategoryFull(g_zoneGaugeIdx[type])) {
                        m_pHammer->m_state = 1;
                        m_pTitle->m_state = 1;
                    }
                    STAB_DO(StabFmtCut(m_szTitle, sizeof(m_szTitle), MenuStr(g_zoneGaugeIdx[type] + 0xf5), "", 0)) STAB_ORIG(sprintf(m_szTitle, MenuStr(g_zoneGaugeIdx[type] + 0xf5)))   // UI-12
                }
            } else {
                m_pHammer->m_state = 0;
                m_pTitle->m_state = 0;
                m_pTitle->m_state = 1;
                char* name = MenuStr(g_zoneGaugeIdx[type] + 0xf5);
                sprintf(m_szTitle, "%s`T125`%s", name, MenuStr(0x29));
            }
        }
        if (g_zoneGaugeIdx[type] >= 1 && g_zoneGaugeIdx[type] <= 8) {
            ShowItemGauge(z->m_pPoint->m_fFlood, g_zoneGaugeIdx[type], z->m_pPoint->GetType()->m_fCriticFlotation, z->m_pPoint->m_fLevel, z->m_pPoint->GetTimeToSink());
            int ci = g_zoneGaugeIdx[type];
            g_skillTrainTime[ci] += dt;
            TrainSkill(&z->m_pPoint->m_fFlood, ci, &g_skillTrainTime[ci]);
        }
        if (nShown == 0 && z->m_pPoint->m_fLevel == 0.0f && z->m_pPoint->m_fFlood == 0.0f && g_zoneGaugeIdx[type] != 10 && g_zoneGaugeIdx[type] != 9
            || nTubes == 0 && z->m_pPoint->m_fLevel == 0.0f && g_zoneGaugeIdx[type] == 10
            || nOther == 0 && z->m_pPoint->m_fLevel == 0.0f && g_zoneGaugeIdx[type] == 9) {
            CareerB()->m_crewFlags[g_zoneGaugeIdx[type]] = false;
            int* p = &m_pDamageGauges[g_zoneGaugeIdx[type]]->m_current;
            if (*p == 4)
                *p = 1;
            else if (*p == 2)
                *p = -1;
            p = &m_pDamageIcons[g_zoneGaugeIdx[type]]->m_current;
            if (*p == 4)
                *p = 1;
            else if (*p == 2)
                *p = -1;
        } else
            CareerB()->m_crewFlags[g_zoneGaugeIdx[type]] = true;
        if (z->m_pPoint->m_fLevel != 0.0f) {
            if (z->m_pPoint->m_fLevel < 0.99f && !m_bCompDamagedLogged[g_zoneGaugeIdx[type]]) {
                BkFmt(m_szLogBuf, 0x279, g_zoneGaugeIdx[type] + 0x27c);
                BkLog(m_szLogBuf, 0, date, time);


                m_bCompDamagedLogged[g_zoneGaugeIdx[type]] = true;
            } else if (z->m_pPoint->m_fLevel >= 0.99f && !m_bCompDestroyedLogged[g_zoneGaugeIdx[type]]) {
                BkFmt(m_szLogBuf, 0x27a, g_zoneGaugeIdx[type] + 0x27c);
                BkLog(m_szLogBuf, 0, date, time);


                m_bCompDestroyedLogged[g_zoneGaugeIdx[type]] = true;
            }
        } else {
            m_bCompDestroyedLogged[g_zoneGaugeIdx[type]] = false;
            m_bCompDamagedLogged[g_zoneGaugeIdx[type]] = false;
        }
        if (z->m_pPoint->m_fFlood != 0.0f) {
            if (z->m_pPoint->m_fFlood < 0.35f) {
                // (the flag address in the call)
                BkZoneMsg(&m_bFloodLightLogged[g_zoneGaugeIdx[type]], m_szLogBuf, 0x250, 5, date, time);

            } else if (z->m_pPoint->m_fFlood < 0.6f) {
                m_bFloodLightLogged[g_zoneGaugeIdx[type]] = false;
                // (the flag address in the call)
                BkZoneMsg(&m_bFloodMediumLogged[g_zoneGaugeIdx[type]], m_szLogBuf, 0x251, 4, date, time);

            } else if (z->m_pPoint->m_fFlood >= 0.6f) {
                m_bFloodLightLogged[g_zoneGaugeIdx[type]] = false;
                m_bFloodMediumLogged[g_zoneGaugeIdx[type]] = false;
                // (the flag address in the call)
                BkZoneMsg(&m_bFloodHeavyLogged[g_zoneGaugeIdx[type]], m_szLogBuf, 0x252, 3, date, time);

            }
        } else {
            m_bFloodLightLogged[g_zoneGaugeIdx[type]] = false;
            m_bFloodMediumLogged[g_zoneGaugeIdx[type]] = false;
            m_bFloodHeavyLogged[g_zoneGaugeIdx[type]] = false;
        }
        z = (SelNode*)z->next;
    }
}

// Crew reaction to the boat's state and the periodic crew tick (called from Action).
// mode 2 (or 3 with flag): the boat surfaced: the bridge controls appear, the bridge is manned
// (FillSailors), career m_bSurfaced (on the surface) is set.  mode 1 / 3: diving: the bridge is
// cleared (DistributeSailors).  Then once per game day change or 600 s of game time
// (m_fLastDay / m_fLastTime hold the last tick): the fatigue step (ShowWatchCrew; its first flag is
// sim wind speed > 6, which selects the [FATIGUE_COEF] BadWeather factors: a weather value such as
// the wind speed, not confirmed), morale recovery in the quarters, and -- with gameplay setting [2] while
// the boat is not at the surface level -- the air counter career m_oxygenUsed rises by 1/180,
// 1/216, 1/240 or 1/276 per tick by boat class (30, 36, 40, 46 hours to reach 1); at 1 a log
// entry (0x79e) is written and the whole crew is lost (RefreshAll).  The skill levels are
// recomputed and the medics heal (TickCategory).  Above the time compression of the watch tick
// the wounded are moved to the quarters, and flooding drops the time compression.
// FUNCTION: SH3 0x00436f40
void CPageBarracks::UpdateWatch(int mode, bool flag)
{
    int i;
    if (mode == 2 || mode == 3 && flag) {
        ShowOfficerButtons(true);
        FillSailors();
        m_nPendingWatch = 0;
        g_pGame->m_sim->m_gameInfo->m_bSurfaced = true;
        g_bDieselsInUse = !g_pGame->m_sim->m_gameInfo->m_bSurfaced;
    } else if (mode == 3 || mode == 1) {
        ShowOfficerButtons(false);
        if (!m_bDraggingOfficer && m_nDragSlot >= 0 && m_nDragSlot < m_nCatFirst1) {
            m_pSlotFigures[14]->MoveTo(m_fSlotX[0][14], m_fSlotY[0][14], 16.0f, 40.0f, 0.0f);
            m_pSlotFigures[14]->m_state = 0;
        }
        DistributeSailors();
        g_pGame->m_sim->m_gameInfo->m_bSurfaced = false;
        g_bDieselsInUse = !g_pGame->m_sim->m_gameInfo->m_bSurfaced;
        m_nPendingWatch = 0;
    }
    if (g_pGame->m_sim->m_hours != m_fLastDay || m_fLastTime + CREWMOD_TICK_SECONDS <= g_pGame->m_sim->m_seconds) {
        if (mode == 2)
            ShowWatchCrew(g_pGame->m_sim->m_water.m_sea.m_windSpeed > 6.0f, false);
        else if (mode == 1)
            ShowWatchCrew(g_pGame->m_sim->m_water.m_sea.m_windSpeed > 6.0f, true);
        else
            ShowWatchCrew(g_pGame->m_sim->m_water.m_sea.m_windSpeed > 6.0f, !flag);
        for (i = 6; i < 8; i++)
            UpdateCategoryIcon(i);
        float level = 1.0f;
        if (g_pSubWeapon && g_pSubWeapon->GetSelectionB())
            level = ((unit_Submarine*)g_pSubWeapon->GetSelectionB())->m_fAirIntake;
        else if (!g_pGame->m_sim->m_gameInfo->m_bSurfaced)
            level = 0.0f;
        if (((int*)GetGameplaySettings())[2] != 0 && level < 1.0f) {
            CP_BARRACKS_O2_TICK(&g_pGame->m_sim->m_gameInfo->m_oxygenUsed, g_CampaignMode, g_pGame->m_sim->m_units->m_nCrewFit) switch (g_CampaignMode) {
            case 0:
                g_pGame->m_sim->m_gameInfo->m_oxygenUsed += 0.0055555557f;
                break;
            case 1:
                g_pGame->m_sim->m_gameInfo->m_oxygenUsed += 0.0046296297f;
                break;
            case 2:
                g_pGame->m_sim->m_gameInfo->m_oxygenUsed += 0.0041666669f;
                break;
            case 3:
                g_pGame->m_sim->m_gameInfo->m_oxygenUsed += 0.0036231885f;
                break;
            }
            if (g_pGame->m_sim->m_gameInfo->m_oxygenUsed >= 1.0f) {
                g_pGame->m_sim->m_gameInfo->m_oxygenUsed = 1.0f;
                STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), MenuStr(0x79e), "", 0)) STAB_ORIG(sprintf(m_szLogBuf, MenuStr(0x79e)))   // UI-12
                long date, time;
                GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
                long t = time;
                long d = date;
                if (CareerInfo()->IsCrewSlotFilled(0))
                    PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, 0, d, t, 0));
                RefreshAll();
            }
        } else
            CP_BARRACKS_O2_SURFACED() g_pGame->m_sim->m_gameInfo->m_oxygenUsed = 0.0f;
        m_fLastDay = g_pGame->m_sim->m_hours;
        m_fLastTime = g_pGame->m_sim->m_seconds;
        for (i = 0; i < 12; i++) {
            g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
            m_pSkillBars[i]->m_value = g_pGame->m_sim->m_gameInfo->m_compSkill[i];
        }
        for (i = 6; i < 8; i++)
            TickCategory(i);
        m_bRedrawAll = true;
        for (i = 0; i < 13; i++)
            UpdateOfficer(i);
        CREWMOD_TICK()
    }
    if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)4)) {
        int m = g_CampaignMode;
        int targets[12] = { 6, 7, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        int cats[12] = { 2, 11, m == 0 || m == 3 ? -1 : 9, 10, 5, m == 0 || m == 3 ? -1 : 8, 0, 3, 4, 1, -1, -1 };
        int counts[12];
        if (STAB_FIX(FixWoundedToBunks))   // SH3A-52 (B, FixWoundedToBunks): counts[] was never filled (MoveCrew tested stack garbage)
            for (int c = 0; c < 12; c++)
                counts[c] = CountUsedInl(c);
        RebalanceRecovering(cats, counts, targets);
        for (i = 1; i < 9; i++)
            if (m_fCompFlooding[i] > 0.0f)
                GetTimeComprManager()->DoCommand(6, 1.0f);
    }
}

// On boats with a deck gun (campaign modes 1, 2): sends the crew of category cat to the bridge
// and below (Rebalance2 / Rebalance3).
// FUNCTION: SH3 0x00437560
void CPageBarracks::RebalanceCareer(int cat)
{
    if (g_CampaignMode == 1 || g_CampaignMode == 2) {
        int targets[12] = { 0, 6, 7, 1, 2, 3, 5, 11, -1, -1, -1, -1 };
        int cats[12] = { cat, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        int counts[12];
        for (int c = 0; c < 12; c++)
            counts[c] = CountUsedInl(c);
        Rebalance2(cats, counts, targets);
        Rebalance3(cats, counts, targets, 0);
    }
}

// Engine room swap on surfacing (on) / diving (!on): moves the crew of category 4 into category
// 3 (or back), suitable petty officers first, and the officer of post 6 to post 5 (or back);
// g_bDieselsInUse remembers the state.  By this and the surface test of GetSkill's log messages,
// category 3 is the diesel room and 4 the electric motor room.
// FUNCTION: SH3 0x00437690
void CPageBarracks::SwapWatch(bool on)
{
    bool moved;
    int i;
    if (on) {
        if (g_bDieselsInUse)
            return;
        moved = false;
        g_bDieselsInUse = true;
        for (i = g_CrewRanges[4].first; i < g_CrewRanges[4].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && g_crew[i].m_grade >= 3 && HasTarget(i, 3)
                && MoveToOfficer(3, i))
                moved = true;
        for (i = g_CrewRanges[4].first; i < g_CrewRanges[4].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && g_crew[i].m_grade < 3 && MoveToOfficer(3, i))
                moved = true;
        if (g_crew[6].id != -1 && g_crew[6].m_healthStatus == 0 && g_crew[5].id == -1)
            FillOfficer(6, 5);
    } else {
        if (!g_bDieselsInUse)
            return;
        g_bDieselsInUse = false;
        moved = false;
        for (i = g_CrewRanges[3].first; i < g_CrewRanges[3].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && g_crew[i].m_grade >= 3 && HasTarget(i, 4)
                && MoveToOfficer(4, i))
                moved = true;
        for (i = g_CrewRanges[3].first; i < g_CrewRanges[3].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2 && g_crew[i].m_grade < 3 && MoveToOfficer(4, i))
                moved = true;
        if (g_crew[5].id != -1 && g_crew[5].m_healthStatus == 0 && g_crew[6].id == -1)
            FillOfficer(5, 6);
    }
    if (moved) {
        ApplySkill(4, true);
        ApplySkill(3, true);
    }
}

// The language-dependent widths of the category check boxes (SetCampaignMode).
// (the per-language width tables are float arrays copied by a loop per case: element-wise copies)

// Lays the page out for boat class `mode` (g_CampaignMode): crew ranges and counts, the deck
// gun and flak quotas from the installed guns (career m_guns, m_1d9e70..), the per-class slot
// splits and box positions (m_fCatBoxX.. / m_fPostBoxX..), the check-box widths per language and the
// compartment item lists m_nCatItems (compacted from the career's int[11][15] at +0x1da0c8).
// FUNCTION: SH3 0x004378a0
void CPageBarracks::SetCampaignMode(int mode)
{ SCrewRec* crew = g_crew;
    int i, k, c;
    UpdateCrewRanges();
    InitCrewCounts();
    m_pBoatPicture->m_current = g_CampaignMode;
    int order[12] = {0, 8, 4, 3, 7, 2, 1, 6, 5, 10, 9, 11};
    if (CareerB()->m_guns[1] < 0)
        g_crewSlotPos[g_CampaignMode][9].y = 0;
    m_fCatBoxW[g_CampaignMode * 12 + 9] = (float)(g_crewSlotPos[g_CampaignMode][9].y
        ? (g_crewSlotPos[g_CampaignMode][9].y * 5 + 5) * 4 : 0);
    g_CrewRanges[9].last = g_crewSlotPos[g_CampaignMode][9].y + g_CrewRanges[9].first;
    g_crewSlotPos[g_CampaignMode][10].y = 0;
    if (CareerB()->m_guns[2] > 0)
        g_crewSlotPos[g_CampaignMode][10].y++;
    if (CareerB()->m_guns[3] > 0)
        g_crewSlotPos[g_CampaignMode][10].y++;
    if (CareerB()->m_guns[4] > 0)
        g_crewSlotPos[g_CampaignMode][10].y += 2;
    if (CareerB()->m_guns[5] > 0)
        g_crewSlotPos[g_CampaignMode][10].y += 2;
    if (CareerB()->m_guns[6] > 0)
        g_crewSlotPos[g_CampaignMode][10].y += 2;
    m_fCatBoxW[g_CampaignMode * 12 + 10] = (float)(g_crewSlotPos[g_CampaignMode][10].y
        ? (g_crewSlotPos[g_CampaignMode][10].y * 5 + 5) * 4 : 0);
    g_CrewRanges[10].last = g_crewSlotPos[g_CampaignMode][10].y + g_CrewRanges[10].first;
    int tmp[12][16];                                    // 12 rows (the original frame), 11 used
    for (c = 0; c < 11; c++) {
        m_nCatItems[c][15] = 0;
        for (k = 0; k < 15; k++) {
            tmp[c][k] = CareerB()->m_compCrew[c][k];
            if (tmp[c][k] >= 0)
                m_nCatItems[c][15]++;
        }
        int n = 0;
        for (k = 0; k < 15; k++)
            if (tmp[c][k] >= 0)
                m_nCatItems[c][n++] = tmp[c][k];
    }
    for (i = 0; i < 12; i++)
        ShowCategorySlots(i);
    if (mode != 0 && mode != 3) {
        m_pSkillBars[8]->m_state = 1;
        m_pStationChecks[8]->m_state = m_pSkillBars[8]->m_state;
        m_pOfficerPostFrames[10]->m_state = m_pStationChecks[8]->m_state;
        m_pCategoryIcons[8]->m_state = m_pOfficerPostFrames[10]->m_state;
        m_pCategoryFrames[8]->m_state = m_pCategoryIcons[8]->m_state;
        m_pStationChecks[8]->m_focusable = 1;
        m_pStationChecks[9]->m_focusable = 1;
    } else {
        m_pSkillBars[8]->m_state = 0;
        m_pStationChecks[8]->m_state = m_pSkillBars[8]->m_state;
        m_pOfficerPostFrames[10]->m_state = m_pStationChecks[8]->m_state;
        m_pCategoryIcons[8]->m_state = m_pOfficerPostFrames[10]->m_state;
        m_pCategoryFrames[8]->m_state = m_pCategoryIcons[8]->m_state;
    }
    if (!g_pGame->m_pageGame || !((MenuPage*)g_pGame->m_pageGame)->IsActive())
        ShowOfficerButtons(true);
    float widths[11];
    {
        float a[11] = {65.0f, 65.0f, 90.0f, 65.0f, 90.0f, 65.0f, 90.0f, 90.0f, 90.0f, 60.0f, 45.0f};
        float b[11] = {90.0f, 85.0f, 110.0f, 80.0f, 110.0f, 85.0f, 110.0f, 110.0f, 110.0f, 110.0f, 100.0f};
        if (StabOn())   // A3-G1-32 (A): a TextsLanguage outside 0..2 (texts fall back to "en") left the widths uninitialised
            for (k = 0; k < 11; k++) widths[k] = a[k];
        switch (GetLanguage(0)) {
        case 0:
            for (k = 0; k < 11; k++) widths[k] = a[k];
            break;
        case 1:
            for (k = 0; k < 11; k++) widths[k] = b[k];
            break;
        case 2:
            for (k = 0; k < 11; k++) widths[k] = a[k];
            break;
        }
    }
    for (i = 0; i < 12; i++) {
        k = g_CampaignMode * 12 + i;
        m_pCategoryFrames[i]->MoveTo(m_fCatBoxX[k], m_fCatBoxY[k], m_fCatBoxW[k], m_fCatBoxH[k], 0.0f);

        m_pOfficerPostFrames[i]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + i], m_fPostBoxY[g_CampaignMode * 13 + i], 32.0f, 40.0f, 0.0f);
    }
    m_pOfficerPostFrames[12]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + 12], m_fPostBoxY[g_CampaignMode * 13 + 12], 32.0f, 40.0f, 0.0f);
    {
        int cm = g_CampaignMode;
        float r[2][4] = {{m_fCatBoxX[cm * 12 + 1] + 14.0f, m_fCatBoxY[cm * 12 + 1] - 5.0f, 44.0f, 12.0f},
                         {m_fCatBoxX[cm * 12 + 1] + 14.0f, 368.0f, 44.0f, 12.0f}};
        if (cm == 1) {
            r[0][0] += 8.0f;
            r[1][0] += 8.0f;
        } else if (cm == 0 || cm == 3) {
            r[0][0] += 12.0f;
            r[1][0] += 12.0f;
        }
        for (i = 0; i < 2; i++)
            m_pRoomLabels[i]->MoveTo(r[i][0], r[i][1], r[i][2], r[i][3], 0.0f);
    }
    {
        int cm = g_CampaignMode;
        float q[3][4] = {{m_fPostBoxX[cm * 13 + 2] + 7.0f, m_fCatBoxY[cm * 12 + 2] + 2.0f, 20.0f, 12.0f},
                         {m_fPostBoxX[cm * 13 + 3] + 7.0f, m_fCatBoxY[cm * 12 + 2] + 2.0f, 20.0f, 12.0f},
                         {m_fPostBoxX[cm * 13 + 4] + 7.0f, m_fCatBoxY[cm * 12 + 2] + 2.0f, 20.0f, 12.0f}};
        for (i = 0; i < 3; i++)
            m_pPostLabels[i]->MoveTo(q[i][0], q[i][1], q[i][2], q[i][3], 0.0f);
    }
    for (i = 0; i < 11; i++) {
        k = g_CampaignMode * 12 + i;
        float x = m_fCatBoxX[k];
        m_pSkillBars[i]->MoveTo(x, m_fCatBoxY[k] + 10.0f, m_fCatBoxW[k], 8.0f, 0.0f);
        g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
        m_pSkillBars[i]->m_value = CareerB()->m_compSkill[i];
        m_pStationChecks[i]->MoveTo(x + 23.0f, m_fCatBoxY[g_CampaignMode * 12 + i] + 40.0f, widths[i], 38.0f, 0.0f);
        m_pCategoryIcons[i]->MoveTo(x, m_fCatBoxY[g_CampaignMode * 12 + i] + 35.0f, 22.0f, 22.0f, 0.0f);
    }
    // g_crewSlotPos[mode] is indexed at each use: the original folds the table address into every access (no pointer local)
    if (g_crewSlotPos[mode][9].y == 0) {
        m_pSkillBars[9]->m_h = 0;
        m_pSkillBars[9]->m_x = -100.0f;
    }
    if (g_crewSlotPos[mode][10].y == 0) {
        m_pSkillBars[10]->m_h = 0;
        m_pSkillBars[10]->m_x = -100.0f;
    }
    for (i = 0; i < 10; i++)
        m_pOfficerPostFrames[i]->m_state = g_crew[i].id == -1 && i != 0 || i == 0 && m_pCategoryFrames[0]->m_state == 1 && g_crew[i].id == -1;
    for (i = 0; i < 13; i++) {
        k = g_CampaignMode * 13 + i;
        m_pOfficerIcons[i]->MoveTo(m_fPostBoxX[k], m_fPostBoxY[k] - 1.0f, 32.0f, 40.0f, 0.0f);

        m_pOfficerRestMarks[i]->MoveTo(m_fPostBoxX[g_CampaignMode * 13 + i] + 32.0f - 6.0f, m_fPostBoxY[g_CampaignMode * 13 + i] - 1.0f, 6.0f, 20.0f, 0.0f);
    }
    PlaceCrewSlots(0, 0, g_crewSlotPos[mode][0].y, m_fCatBoxX[g_CampaignMode * 12], m_fCatBoxY[g_CampaignMode * 12], 0, 1, true);
    if (mode == 1 || mode == 2)
        PlaceCrewSlots(0, g_crewSlotPos[mode][0].y, g_crewSlotPos[mode][9].y + g_crewSlotPos[mode][0].y,
                       m_fCatBoxX[g_CampaignMode * 12 + 9], m_fCatBoxY[g_CampaignMode * 12 + 9], 0, 1, false);
    PlaceCrewSlots(0, g_crewSlotPos[mode][0].y + 3, g_crewSlotPos[mode][0].y + g_crewSlotPos[mode][10].y + 3,
                   m_fCatBoxX[g_CampaignMode * 12 + 10], m_fCatBoxY[g_CampaignMode * 12 + 10], 0, 1, false);
    int slots[4][9] = {{0, -1, 2, 2, 2, 0, 1, 6, 4},
                       {0, 3, 3, 3, 3, 0, 1, 4, 4},
                       {0, 3, 3, 3, 5, 0, 1, 4, 4},
                       {0, -1, 4, 4, 7, 0, 1, 4, 4}};
    int s[9];
    for (i = 0; i < 9; i++)
        s[i] = slots[g_CampaignMode][i];
    for (i = 0; i < 6; i++) {
        int base = g_CrewRanges[order[1 + i]].first - 13;
        int n = s[1 + i];
        if (n != -1) {
            k = g_CampaignMode * 12 + order[1 + i];
            PlaceCrewSlots(order[1 + i], 0, n, m_fCatBoxX[k], m_fCatBoxY[k], base, 2, order[1 + i] != 1);
            k = g_CampaignMode * 12 + order[1 + i];
            PlaceCrewSlots(order[1 + i], n, g_crewSlotPos[mode][order[1 + i]].y,
                           m_fCatBoxX[k], m_fCatBoxY[k] - m_fCatBoxH[k] * 0.5f, base, 2, false);
        }
    }
    for (i = 0; i < 2; i++) {
        int base = g_CrewRanges[order[7 + i]].first - 13;
        if (g_CampaignMode == 0) {
            PlaceCrewSlots(order[7 + i], 0, s[7 + i], m_fCatBoxX[order[7 + i]], m_fCatBoxY[order[7 + i]], base, 2, order[7 + i] != 1);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], s[7 + i], g_crewSlotPos[mode][order[7 + i]].y,
                           m_fCatBoxX[k], m_fCatBoxY[k] - m_fCatBoxH[k] * 0.5f, base, 2, false);
        } else {
            int n = s[7 + i];
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], 0, n, m_fCatBoxX[k], m_fCatBoxY[k], base, 3, true);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], n, n + 6, m_fCatBoxX[k], m_fCatBoxY[k] - m_fCatBoxH[k] * 0.33333334f, base, 3, false);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], n + 6, g_crewSlotPos[mode][order[7 + i]].y, m_fCatBoxX[k], m_fCatBoxY[k] - m_fCatBoxH[k] * 0.6666667f, base, 3, false);
        }
    }
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {

        PlaceCrewSlots(11, 0, g_crewSlotPos[mode][11].y, m_fCatBoxX[g_CampaignMode * 12 + 11] + 30.0f, m_fCatBoxY[g_CampaignMode * 12 + 11], g_CrewRanges[11].first - 13, 1, true);
        m_pCategoryFrames[11]->m_state = 1;
        m_pSkillBars[11]->m_state = 1;
        m_pStationChecks[11]->m_state = 1;
        m_pCategoryIcons[11]->m_state = 1;
        m_pOfficerPostFrames[11]->m_state = crew[11].id == -1;
        m_pStationChecks[11]->m_focusable = 1;
        for (i = 1; i < 9; i++) {
            if (i != 8 || g_CampaignMode != 0 && g_CampaignMode != 3)
                m_pStationChecks[i]->m_state = 1;
            m_pStationChecks[i]->m_focusable = 1;
        }
        return;
    }
    for (i = m_nCatFirst11; i < g_crewSlotPos[mode][11].y + m_nCatFirst11; i++) {
        // SH3A-50: a damage control man PlaceSpecialists could not place (quarters 6 / 7, category 1, posts 0 / 3 / 4 / 5
        // full) was deleted here; first the posts it does not try (2, and 8 on boats that show it, RebalanceAll's
        // order).  Empty records (everyone placed): unchanged.
        if (StabOn() && crew[i + 13].id != -1 && crew[i + 13].m_healthStatus != 2)   // (not the lost)
            if (!MoveToOfficer(2, i + 13) && (g_CampaignMode == 0 || g_CampaignMode == 3 || !MoveToOfficer(8, i + 13)))
                WriteMessage("SH3A-50: no room for a damage control man in port; he is removed as before\n");
        crew[i + 13].id = -1;
    }
    m_pStationChecks[11]->m_state = 0;
    m_pCategoryIcons[11]->m_state = 0;
    m_pSkillBars[11]->m_state = 0;
    m_pOfficerPostFrames[12]->m_state = 0;
    m_pOfficerPostFrames[11]->m_state = 0;
    m_pCategoryFrames[11]->m_state = 0;
    for (i = 0; i < 11; i++)
        m_pStationChecks[i]->m_focusable = 0;
}

extern int g_gameMode;                                 // 0x5fd914  0..7 (gameinfo.cpp)
extern int g_subVersion;                                // 0x5f6040
extern int g_crewTotal;                                    // 0x5fd91c  crew total (CareerUtils.cpp)
void SavePlayerSettings();                              // 0x4e1270 (game/gameinfo.cpp)

// Full re-initialisation when a mission or the port screen starts: default slot positions,
// visibility of the port-only buttons per game mode, the boat's item -> type table g_itemEquipIdx
// (career +0x281510 per class), crew counts and total (g_crewTotal), the damage view gauges, the
// boat picture, SetCampaignMode, and the list of equipment on board (career m_onBoard), with the
// academy missions (g_gameMode 2) removing the items their course does not use.
// FUNCTION: SH3 0x00438c10
void CPageBarracks::RefreshPage()
{
    m_fViewY = 353.0f;
    m_fViewX = 286.0f;
    SetPoolOrigin(286.0f, 353.0f);
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 12; j++)
            g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x, g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
    m_pCrewTotalBars[0]->m_state = 0;
    m_pCrewTotalBars[1]->m_state = 0;
    m_pCrewTotalBars[2]->m_state = 0;
    m_pPoolViewItems[4]->m_state = 0;
    CareerB()->m_bQualView = false;
    m_pBackButton->m_state = 0;
    m_pMinMaxLabel->m_state = 0;
    m_pPageCaption->m_state = 0;
    m_pPoolViewItems[7]->m_state = 0;
    m_pPoolViewItems[8]->m_state = 0;
    m_pPoolViewItems[9]->m_state = 0;
    m_pPoolViewItems[3]->m_state = 0;
    m_pPoolViewItems[5]->m_state = 0;
    m_pPoolViewItems[6]->m_state = 0;
    if (g_gameMode == 0 || g_gameMode == 2 || g_gameMode == 4 || g_gameMode == 6)
        m_pStartDate->m_state = 0;
    else
        m_pStartDate->m_state = 1;
    m_escPage = 0;
    for (i = 0; i < 200; i++)
        { char e = (char)CareerB()->m_subCrewSlots[g_CampaignMode][i]; g_itemEquipIdx[i] = e >= -1 && e < 0x2c ? e : -1; }   // C9b: a basic.cfg index past g_gaugeRecord2[0x2c]: no item
    m_bElectricCrewMsgDue = true;
    m_bDieselCrewMsgDue = true;
    InitCrewCounts();
    g_crewTotal = g_nOfficers + g_nPettyOfficers + g_nSeamen;
    SavePlayerSettings();
    sRuntimeInstance* inst = g_pGame->m_sim->m_player->HFindByID(0, 0x2e7a6593, 3, 0);
    STAB_DO(if (inst) CareerB()->m_side = ((unit_Ship*)inst)->m_p->m_nSide) STAB_ORIG(CareerB()->m_side = ((unit_Ship*)inst)->m_p->m_nSide)   // SH3A-60
    m_fLastDay = g_pGame->m_sim->m_hours;
    m_fLastTime = g_pGame->m_sim->m_seconds;
    m_fCrewUpdateTime = 10.0f;
    m_pTitle->m_text = m_szTitle;
    m_pAssignedToLabel->m_state = 1;
    m_szTitle[0] = 0;
    m_pViewFrames[1]->m_state = 1;
    m_pRenownItems[0]->m_state = 0;
    m_pRenownItems[1]->m_state = 0;
    m_pRenownItems[2]->m_state = 0;
    m_pBoatText->MoveTo(900.0f, 712.0f, 181.0f, 25.0f, 0.0f);
    m_pCrewTotals->m_state = 0;
    m_pBackground->m_current = 0;
    for (i = 0; i < 11; i++) {
        m_pDamageGauges[i]->m_state = 1;
        m_pDamageGauges[i]->m_current = -1;
        m_pDamageIcons[i]->m_state = 1;
        m_pDamageIcons[i]->m_current = -1;
        m_pStationChecks[i]->m_checked = false;
        CareerB()->m_crewFlags[i + 11] = false;
    }
    for (i = 0; i < 8; i++) {
        m_pDamageGauges[11 + i]->m_state = 0;
        m_pPumpTimeTexts[i]->m_text = m_szPumpTime[i];
        m_szPumpTime[i][0] = 0;
        m_pSinkTimeTexts[i]->m_text = m_szSinkTime[i];
        m_szSinkTime[i][0] = 0;
        m_pPumpTimeTexts[i]->m_state = 0;
        m_pSinkTimeTexts[i]->m_state = 0;
        m_pPumpTimeIcons[i]->m_state = 0;
        m_pSinkTimeIcons[i]->m_state = 0;
    }
    for (i = 0; i < 44; i++)
        m_pItemPictures[i]->m_state = 0;
    m_pDamageIcons[11]->m_state = 1;
    m_pDamageIcons[11]->m_text = (char*)&m_pDamageIcons[12];
    *(char*)&m_pDamageIcons[12] = 0;
    g_dcCategory = -1;
    m_pHammer->m_state = 0;
    m_nHammerInt = 0;
    m_pRepairPicture->m_state = 1;
    m_pRepairPicture->m_current = g_CampaignMode;
    if (CareerB()->m_coningTower == 8)
        m_pRepairPicture->m_current = 4;
    if (g_CampaignMode == 0 && CareerB()->m_coningTower == 2)
        m_pRepairPicture->m_current = 5;
    for (i = 0; i < 3; i++) {
        (&m_pInfoText)[i]->m_state = 0;
        (&m_pInfoText)[i]->m_text = m_szInfoText + i * 512;
        m_szInfoText[i * 512] = 0;
    }
    m_nCheckedCat = -1;
    m_pStationChecks[11]->m_checked = false;
    for (i = 0; i < 11; i++)
        for (j = 0; j < m_nCatItems[i][15]; j++)
            m_cItemCat[m_nCatItems[i][j]] = (char)i;
    m_bHighlightedOnly = true;
    m_nScrollItem = -1;
    SetCampaignMode(g_CampaignMode);
    for (i = 0; i < 44; i++)
        CareerB()->m_onBoard[i] = -1;
    for (int k = 0; k < 44; k++)
        for (i = 0; i < 11; i++)
            for (j = 0; j < m_nCatItems[i][15]; j++)
                if (m_nCatItems[i][j] == k)
                    CareerB()->m_onBoard[k] = k;
    if (g_CampaignMode == 3)
        CareerB()->m_onBoard[20] = 15;
    if (g_gameMode == 2) {
        switch (CareerB()->m_examIdx) {
        case 0:
            CareerB()->m_onBoard[24] = -1;
            CareerB()->m_onBoard[26] = -1;
            CareerB()->m_onBoard[14] = -1; CareerB()->m_onBoard[18] = -1; CareerB()->m_onBoard[32] = -1;
            CareerB()->m_onBoard[33] = -1; CareerB()->m_onBoard[34] = -1; CareerB()->m_onBoard[35] = -1;
            CareerB()->m_onBoard[36] = -1; CareerB()->m_onBoard[37] = -1; CareerB()->m_onBoard[38] = -1;
            CareerB()->m_onBoard[39] = -1;
            break;
        case 1:
            CareerB()->m_onBoard[26] = -1;
            CareerB()->m_onBoard[14] = -1; CareerB()->m_onBoard[18] = -1; CareerB()->m_onBoard[32] = -1;
            CareerB()->m_onBoard[33] = -1; CareerB()->m_onBoard[34] = -1; CareerB()->m_onBoard[35] = -1;
            CareerB()->m_onBoard[36] = -1; CareerB()->m_onBoard[37] = -1; CareerB()->m_onBoard[38] = -1;
            CareerB()->m_onBoard[39] = -1;
            break;
        case 2:
            CareerB()->m_onBoard[24] = -1;
            CareerB()->m_onBoard[14] = -1; CareerB()->m_onBoard[18] = -1; CareerB()->m_onBoard[32] = -1;
            CareerB()->m_onBoard[33] = -1; CareerB()->m_onBoard[34] = -1; CareerB()->m_onBoard[35] = -1;
            CareerB()->m_onBoard[36] = -1; CareerB()->m_onBoard[37] = -1; CareerB()->m_onBoard[38] = -1;
            CareerB()->m_onBoard[39] = -1;
            break;
        case 3:
            CareerB()->m_onBoard[24] = -1; CareerB()->m_onBoard[26] = -1;
            break;
        }
    }

    for (i = 0; i < 12; i++)
        if (g_subAmmoCfg[i].m_type == g_CampaignMode && g_subAmmoCfg[i].m_version == g_subVersion)
            break;
    m_nBoatCfg = i;
    m_bLostMsgDue = true;
    m_bWoundedMsgDue = true;
    BuildCrewPage();
    BuildQualPage();
    if (!m_bSerialized || g_gameMode != 6 && g_gameMode != 7) {
        bool over = ((bool (*)())IsPlayerHullAboveWater)();
        CareerB()->m_bSurfaced = over;
    }
    CMisUnitsConfig* ms = g_pGame->m_sim->m_units;
    CountCrewGrades((int*)&ms->m_nCrewFit, (int*)&ms->m_nCrewWounded, (int*)&ms->m_nCrewLost);
}

// OnOpen: registers the page's network object (CPageNetObject) and re-initialises it
// (RefreshPage).  OnClose releases the network ID, restores the port layout and reloads the
// crew configuration of the career (LoadCrewConfig) before recounting the crew.
// FUNCTION: SH3 0x00439530
void CPageBarracks::OnOpen()
{
    m_bGunCrewToBridge = false;
    Register();
    m_unused_1f8 = false;
    RefreshPage();
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x00439560
void CPageBarracks::OnClose()
{
    int i, j;
    MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
    m_id.SetNil();
    m_escPage = 0x4000000;
    m_fViewX = 545.0f;
    m_fViewY = 280.0f;
    SetPoolOrigin(545.0f, 280.0f);
    m_pBackButton->m_state = 1;
    m_szTitle[0] = 0;
    m_pPageCaption->m_state = 1;
    m_pCrewTotalBars[0]->m_state = 1;
    m_pCrewTotalBars[1]->m_state = 1;
    m_pCrewTotalBars[2]->m_state = 1;
    m_pPoolViewItems[4]->m_state = 1;
    m_unused_1f8 = false;
    m_pPoolViewItems[7]->m_state = 1;
    m_pPoolViewItems[8]->m_state = 1;
    m_pPoolViewItems[9]->m_state = 1;
    m_pPoolViewItems[3]->m_state = 1;
    m_pPoolViewItems[5]->m_state = 1;
    m_pPoolViewItems[6]->m_state = 1;
    m_pRenownItems[0]->m_state = 1;
    m_pRenownItems[1]->m_state = 1;
    m_pRenownItems[2]->m_state = 0;
    m_pBoatText->MoveTo(156.0f, 712.0f, 181.0f, 25.0f, 0.0f);
    m_pCrewTotals->m_state = 1;
    m_pViewFrames[1]->m_state = 0;
    g_pGame->m_sim->m_gameInfo->m_reportState = 0;
    for (i = 0; i < 6; i++)
        g_pGame->m_sim->m_gameInfo->m_msgLists[i].RemoveAll();
    for (i = 0; i < 4; i++)
        for (j = 0; j < 12; j++) {
            g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x;
            g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
        }
    g_pGame->m_sim->m_gameInfo->LoadCrewConfig();
    InitCrewCounts();
    m_bHighlightedOnly = false;
    m_pDamageIcons[11]->m_state = 0;
    m_pBackground->m_current = 1;
    for (i = 0; i < 11; i++) {
        m_pDamageGauges[i]->m_state = 0;
        m_pDamageGauges[i]->m_current = -1;
        m_pDamageIcons[i]->m_state = 0;
        m_pDamageIcons[i]->m_current = -1;
        m_pStationChecks[i]->m_checked = false;
        g_pGame->m_sim->m_gameInfo->m_crewFlags[i + 11] = false;
    }
    for (i = 0; i < 8; i++) {
        m_pDamageGauges[11 + i]->m_state = 0;
        m_pPumpTimeTexts[i]->m_text = m_szPumpTime[i];
        m_szPumpTime[i][0] = 0;
        m_pSinkTimeTexts[i]->m_text = m_szSinkTime[i];
        m_szSinkTime[i][0] = 0;
        m_pPumpTimeTexts[i]->m_state = 0;
        m_pSinkTimeTexts[i]->m_state = 0;
        m_pPumpTimeIcons[i]->m_state = 0;
        m_pSinkTimeIcons[i]->m_state = 0;
    }
    for (i = 0; i < 44; i++)
        m_pItemPictures[i]->m_state = 0;
    MenuGroup::OnClose();
}

// ---- Game.cpp helpers (PagesD_ext.h signatures).
void StopTime(bool stop, bool force);                                            // 0x403f90
sRuntimeInstance* SendGameMessage(unsigned id, int msg, uintptr_t p1, uintptr_t p2, int* result);   // 0x402b50
static inline sRuntimeInstance* FindGameObjectB(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// MenuPage::ResetAlpha override (the page is shown): clears the selections, fills the boat name
// line and shows the in-game (crew management, no pool or qualification tabs) or the port
// variant of the page.
// The early return of the in-game branch is a jump to the shared tail (`goto done`).
// FUNCTION: SH3 0x00439860
void CPageBarracks::ResetAlpha()
{
    int i;
    MenuPage::ResetAlpha();
    m_pOfficerFocus->m_state = 0;
    m_pPettyFocus->m_state = 0;
    m_pSeamanFocus->m_state = 0;
    Show(true, 0.1f, true);
    STAB_DO(if (FindGameObjectB(0x62000000)) ((CPageFore*)FindGameObjectB(0x62000000))->m_title->m_state = 0) STAB_ORIG(((CPageFore*)FindGameObjectB(0x62000000))->m_title->m_state = 0)   // SH3A-60
    m_nSelSeaman = -1;
    m_nSelPoolSeaman = -1;
    m_nSelPetty = -1;
    m_nSelPoolPetty = -1;
    m_nSelPoolOfficer = -1;
    m_nSelOfficer = -1;
    m_nPoolScroll[2] = 0;
    m_nPoolScroll[1] = 0;
    m_nPoolScroll[0] = 0;
    ResetCrewView(0);
    char* cls = MenuStr(0x77f);
    char* fmt = MenuStr(0x50);
    if (StabOn())   // UI-12: m_szBoat[0xc8]
        StabFmtCut(m_szBoat, sizeof(m_szBoat), fmt, "sss", StabSLen(g_pGame->m_sim->m_gameInfo->m_subUnitName, cls, g_pGame->m_sim->m_gameInfo->m_subClassName + 6),
                   g_pGame->m_sim->m_gameInfo->m_subUnitName, cls, g_pGame->m_sim->m_gameInfo->m_subClassName + 6);
    else
    sprintf(m_szBoat, fmt, g_pGame->m_sim->m_gameInfo->m_subUnitName, cls,
            g_pGame->m_sim->m_gameInfo->m_subClassName + 6);
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        m_pPoolTabs[0]->m_state = 0;
        m_pQualTabs[0]->m_state = 0;
        m_pPoolTabs[1]->m_state = 0;
        m_pQualTabs[1]->m_state = 0;
        m_pPoolTabs[2]->m_state = 0;
        m_pQualTabs[2]->m_state = 0;
        for (i = 0; i < 11; i++)
            g_pGame->m_sim->m_gameInfo->m_crewFlags[i + 11] = false;
        m_pPoolList->m_state = 0;
        for (i = 0; i < 32; i++)
            m_pPoolOfficerIcons[i]->m_state = 0;
        for (i = 0; i < 12; i++) {
            m_pPoolCrewIcons[i]->m_state = 0;
            m_pPoolEntryMarks[i]->m_state = 0;
            m_pPoolSpecIcons[i]->m_state = 0;
            m_pPoolGradeBadges[i]->m_state = 0;
        }
        m_pQualCaption->m_state = 0;
        for (i = 0; i < 9; i++)
            m_pPoolRowSpecIcons[i]->m_state = 0;
        m_pPoolRowNames[0]->m_state = 0;
        m_pPoolViewItems[0]->m_state = 0;
        m_pPoolRowNames[1]->m_state = 0;
        m_pPoolViewItems[1]->m_state = 0;
        m_pPoolRowNames[2]->m_state = 0;
        m_pPoolViewItems[2]->m_state = 0;
        m_pPoolSlider->m_state = 0;
        m_pPoolPageUp->m_state = 0;
        m_pPoolPageDown->m_state = 0;
        for (i = 0; i < 6; i++)
            m_pWatchPlanButtons[i]->m_state = 1;
        m_fCrewUpdateTime = 0;
        m_nCheckedCat = -1;
        SetSortMode(g_pGame->m_sim->m_gameInfo->m_bSurfaced);
        m_pViewFrames[0]->m_state = 1;
        m_pViewFrames[2]->m_state = 1;
        sRuntimeInstance* cam = g_pGame->m_children->sRuntimeInstance::FindByID(0x23000000, 0, 0);
        if (cam) {
            m_bSavedShowInset = ((CPageEventCamera*)cam)->m_bShowInset;
            ((CPageEventCamera*)cam)->m_bShowInset = 0;
        }
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xef, 0xff, 0);
        goto done;
    }
    ResetCrewState();
    StopTime(false, false);
    SetCampaignMode(g_CampaignMode);
    BuildCrewPage();
    fmt = MenuStr(0x56);
    STAB_DO(StabFmtCut(m_szPlayerRenown, sizeof(m_szPlayerRenown), fmt, "f", 0, (double)g_PlayerRenown)) STAB_ORIG(sprintf(m_szPlayerRenown, fmt, g_PlayerRenown))   // UI-12
    if (g_pGame->m_sim->m_gameInfo->m_bQualView) {
        m_pPoolViewItems[3]->m_state = 0;
        m_pPoolViewItems[5]->m_state = 0;
        m_pPoolViewItems[6]->m_state = 0;
        m_pQualCaption->m_state = 0;
        m_pPoolViewItems[7]->m_state = 0;
        m_pPoolViewItems[8]->m_state = 0;
        m_pBackground->m_current = 2;
        m_pPoolTabs[0]->m_state = 0;
        m_pQualTabs[0]->m_state = 1;
        m_pPoolTabs[1]->m_state = 0;
        m_pQualTabs[1]->m_state = 1;
        m_pPoolTabs[2]->m_state = 0;
        m_pQualTabs[2]->m_state = 1;
        m_pQualTabs[0]->Check();
        m_nQualTab = 0;
        ShowCourse();
        m_pPoolViewItems[9]->SetTextID(0x7c2);
        m_pPageCaption->SetTextID(0x15);
        ShowQualPage();
        m_pPoolList->m_state = 0;
        for (i = 0; i < 32; i++)
            m_pPoolOfficerIcons[i]->m_state = 0;
        for (i = 0; i < 12; i++) {
            m_pPoolCrewIcons[i]->m_state = 0;
            m_pPoolEntryMarks[i]->m_state = 0;
            m_pPoolSpecIcons[i]->m_state = 0;
            m_pPoolGradeBadges[i]->m_state = 0;
        }
        for (i = 0; i < 9; i++)
            m_pPoolRowSpecIcons[i]->m_state = 0;
        m_pPoolRowNames[0]->m_state = 0;
        m_pPoolViewItems[0]->m_state = 0;
        m_pPoolRowNames[1]->m_state = 0;
        m_pPoolViewItems[1]->m_state = 0;
        m_pPoolRowNames[2]->m_state = 0;
        m_pPoolViewItems[2]->m_state = 0;
        m_pPoolSlider->m_state = 0;
        m_pPoolPageUp->m_state = 0;
        m_pPoolPageDown->m_state = 0;
        m_pViewFrames[0]->m_state = 0;
        m_pViewFrames[2]->m_state = 0;
        m_pHammer->m_state = 0;
        m_pRepairPicture->m_state = 0;
        m_pAssignedToLabel->m_state = 0;
        for (i = 0; i < 6; i++)
            m_pWatchPlanButtons[i]->m_state = 0;
    } else {
        m_pPoolViewItems[3]->m_state = 1;
        m_pPoolViewItems[5]->m_state = 1;
        m_pPoolViewItems[6]->m_state = 1;
        m_pPoolViewItems[7]->m_state = 1;
        m_pPoolViewItems[8]->m_state = 1;
        m_pQualCaption->m_state = 1;
        ((MenuControl*)m_pPoolViewItems[7])->m_focusable = 0;
        ((MenuControl*)m_pPoolViewItems[8])->m_focusable = 0;
        m_pPoolViewItems[9]->SetTextID(0x7c1);
        m_pPageCaption->SetTextID(0x12);
        m_pBackground->m_current = 1;
        ShowCrewPage();
        int* sel = &m_unused_13d8; *sel = 0;   // through a pointer: lets the m_pPoolTabs load move above the store (fitted)
        m_pPoolTabs[0]->m_state = 1;
        m_pQualTabs[0]->m_state = 0;
        m_pPoolTabs[1]->m_state = 1;
        m_pQualTabs[1]->m_state = 0;
        m_pPoolTabs[2]->m_state = 1;
        m_pQualTabs[2]->m_state = 0;
        m_pPoolList->m_state = 1;
        m_pPoolSlider->m_state = 1;
        m_pPoolPageUp->m_state = 1;
        m_pPoolPageDown->m_state = 1;
        LoadPoolFaces();
        ResetPoolList();
        m_pPoolTabs[0]->Check();
        m_nPoolTab = 0;
        m_pPoolList->m_current = 0;
        ShowPoolPos(0);
        m_pPoolSlider->m_value = m_pPoolSlider->m_max;
        ShowPoolRange(g_CrewPools[g_CrewPoolSel].nOfficers, m_nPoolScroll[0], 0);
        UpdateSlider(g_CrewPools[g_CrewPoolSel].nOfficers, 0, m_pPoolSlider->m_value);
        for (i = 0; i < 6; i++)
            m_pWatchPlanButtons[i]->m_state = 0;
        m_nOfficerHireBalance = 0;
        m_pViewFrames[0]->m_state = 0;
        m_pViewFrames[2]->m_state = 0;
        m_pHammer->m_state = 0;
        m_pRepairPicture->m_state = 0;
        m_pAssignedToLabel->m_state = 0;
        int j;
        for (i = 0; i < 4; i++)
            for (j = 0; j < 12; j++) {
                g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x;
                g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
            }
    }
    for (i = 0; i < 3; i++) {
        (&m_pInfoText)[i]->m_state = 0;
        (&m_pInfoText)[i]->m_text = m_szInfoText + i * 512;
        m_szInfoText[i * 512] = 0;
    }
    for (i = 0; i < 44; i++) {
        g_gaugeRecord2[i] = 0;
        m_pItemPictures[i]->m_state = 0;
    }
    for (i = 0; i < 11; i++) {
        m_pDamageGauges[i]->m_state = 0;
        m_pDamageGauges[i]->m_current = -1;
        m_pDamageIcons[i]->m_state = 0;
        m_pDamageIcons[i]->m_current = -1;
        m_pStationChecks[i]->m_checked = false;
        g_pGame->m_sim->m_gameInfo->m_crewFlags[i + 11] = false;
    }
    for (i = 0; i < 8; i++) {
        m_pDamageGauges[11 + i]->m_state = 0;
        m_pPumpTimeTexts[i]->m_text = m_szPumpTime[i];
        m_szPumpTime[i][0] = 0;
        m_pSinkTimeTexts[i]->m_text = m_szSinkTime[i];
        m_szSinkTime[i][0] = 0;
        m_pPumpTimeTexts[i]->m_state = 0;
        m_pSinkTimeTexts[i]->m_state = 0;
        m_pPumpTimeIcons[i]->m_state = 0;
        m_pSinkTimeIcons[i]->m_state = 0;
    }
done:
    ReloadOfficerFaces();
    m_state = 1;
}

// ---- Action (0x43a2d0) declarations.
extern int g_startYear;                     // 0x5f5fb4 (game/gameinfo.cpp names)
extern int g_startMonth;                    // 0x5f5fb8
extern int g_startDay;                      // 0x5f5fbc
extern float g_lastHull;                    // 0x566a28 (game/gameinfo.cpp)
extern "C" double __cdecl fabs(double);    // CRT intrinsic (math.h is not included by this TU)
// The three crew-count bars m_pCrewTotalBars[]: CMenuProgressBars (their full colour m_rgb[1] and m_value).
#define PB_BAR(k) ((CMenuProgressBar*)m_pCrewTotalBars[k])

// The crew messages of Action: log entry, flag reset and career message.
inline void BarracksCrewMessage(bool* flag, int msg, long date, long time, char* s)   // the original has the four bodies inline; the text last, so the caller fetches it before the date/time copies
{
    // only when the radio operator slot is filled: no log entry, flag reset or message otherwise
    if (CareerInfo()->IsCrewSlotFilled(2)) {
        PatrolLog()->AddEntry((CLogEntry*)new CLogText(s, 0, 2, date, time, 0));
        if (flag) *flag = false;
        CareerB()->QueueMessage(2, msg, date, time);
    }
}
// Inlined crew counts (CountUsed / CountCategory bodies).
inline int BarracksCountUsed(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id != -1)
            n++;
    return n;
}
inline int BarracksCountValid(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_crew[i].id != -1 && g_crew[i].m_healthStatus != 2)
            n++;
    return n;
}
// The selected crew member's details (end of Action).
inline void BarracksShowSel(CPageBarracks* pg, int idx, bool officer)
{
    pg->ResetCrewView(false);
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel]; SCrewRec* c = &g_crew[idx];   // the original forms &g_crew[idx] before the tests in every caller block
    if (officer) {
        if (pg->m_nSelPoolOfficer == -1) {      // the pool test negated, the crew arm first
            if (pg->m_nSelOfficer != -1) pg->ShowCrewDetails(c, PB_OFFICER_FACE_FRAME(pg->m_nOfficerFace[pg->m_nSelOfficer]), true, false);   // SH3A-48
        } else
            pg->ShowCrewDetails(&p->e[pg->m_nSelPoolOfficer], pg->m_nPoolFace[pg->m_nSelPoolOfficer], true, false);
    } else if (pg->m_nSelPoolPetty != -1 || pg->m_nSelPoolSeaman != -1)
        pg->ShowCrewDetails(&p->e[idx], -1, false, false);
    else if (pg->m_nSelPetty != -1 || pg->m_nSelSeaman != -1)
        pg->ShowCrewDetails(c, -1, false, true);
}

// MenuPage::Action override, every frame (dt in seconds): the page's date line; first-time
// skill levels; in a mission (game page active, time running): keeps category 2 at its quota,
// runs the damage / repair update (UpdateCrew), posts the "destroyed" log entries of equipment
// and frees the crews of destroyed guns, applies the morale effect of new casualties
// (TrainAll when the counters m_nWounded / m_nLost or the two running totals changed), swaps the engine
// room crews to match the surface / submerged state (SwapWatch), clears the gun crews while
// they cannot man the guns, runs the surface / dive transfers and the periodic tick
// (UpdateWatch with m_nPendingWatch), and publishes the deck gun / flak manned flags to the boat
// (UpdateComponentFlags).  In port it drives the qualification view's highlights.  The
// selection details (ShowCrewDetails) and ApplySkills come last.
// FUNCTION: SH3 0x0043a2d0
void CPageBarracks::Action(float dt)
{
    int i, j;
    int a[12];
    int b[12];
    int counts[12];
    long date = 0;
    long time = 0;
    char* month = MenuStr(g_startMonth + 0x2b2);
    sprintf(m_szStartDate, "%s %d, %d", month, g_startDay, g_startYear);
    if (g_crewSkillsLoaded == 0) {
        g_crewSkillsLoaded = 1;
        for (i = 0; i < 12; i++) {
            g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
            m_pSkillBars[i]->m_value = CareerB()->m_compSkill[i];
        }
    }
    if (m_bSerialized && (g_gameMode == 6 || g_gameMode == 7)) {
        RefreshPage();
        i = 0;
        while (i < 44)
            CareerB()->m_onBoard[i++] = -1;
        for (i = 0; i < 44; i++)
            for (int c = 0; c < 11; c++)
                for (j = 0; j < m_nCatItems[c][15]; j++)
                    if (m_nCatItems[c][j] == i)
                        CareerB()->m_onBoard[i] = i;
        if (g_CampaignMode == 3)
            CareerB()->m_onBoard[20] = 15;
        CMisUnitsConfig* ms = g_pGame->m_sim->m_units;
        CountCrewGrades((int*)&ms->m_nCrewFit, (int*)&ms->m_nCrewWounded, (int*)&ms->m_nCrewLost);
        if (CareerB()->m_bSurfaced) {
            ShowOfficerButtons(true);
            FillSailors();
            g_bDieselsInUse = !CareerB()->m_bSurfaced;
        } else {
            ShowOfficerButtons(false);
            if (!m_bDraggingOfficer && m_nDragSlot >= 0 && m_nDragSlot < m_nCatFirst1) {
                m_pSlotFigures[14]->MoveTo(m_fSlotX[0][14], m_fSlotY[0][14], 16.0f, 40.0f, 0.0f);
                m_pSlotFigures[14]->m_state = 0;
            }
            DistributeSailors();
            g_bDieselsInUse = !CareerB()->m_bSurfaced;
        }
        m_nPendingWatch = 0;
        m_bSerialized = false;
    }
    if (CareerB()->m_reportState >= 0x4e || g_gameMode == 3)
        return;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        dt *= GetTimeCompr((E_TimeCompr)0x12);
        if (!IsTimeStopped()) {
            m_fCrewUpdateTime += dt;
            if (m_state == 1 && CountUsed(2) != g_crewSlotPos[g_CampaignMode][2].y) {
                b[0] = 2;
                b[1] = -1;
                b[2] = -1;
                b[3] = -1;
                b[4] = -1;
                b[5] = -1;
                b[6] = -1;
                b[7] = -1;
                b[8] = -1;
                b[9] = -1;
                b[10] = -1;
                b[11] = -1;
                a[0] = 6;
                a[1] = 7;
                a[2] = 11;
                a[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                a[4] = 10;
                a[5] = 5;
                a[6] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                a[7] = 0;
                a[8] = 3;
                a[9] = 4;
                a[10] = 1;
                a[11] = -1;
                for (i = 0; i < 12; i++)
                    counts[i] = CountUsed(i);
                Rebalance3(a, counts, b, true);
                RefreshCategory(2);
                g_pGame->m_sim->m_gameInfo->m_compState[2] = GetSkill(2, &g_pGame->m_sim->m_gameInfo->m_compSkill[2]);
                m_pSkillBars[2]->m_value = CareerB()->m_compSkill[2];
            }
        }
        if (m_fCrewUpdateTime > 1.0f || m_state == 1) {
            if (!IsTimeStopped()) {
                FillSecondOfficer();
                if (m_fHammer >= 0.25f && m_fHammer <= 0.0f)
                    m_fHammer += dt * 0.6666666865348816f;
                else
                    m_fHammer += dt * 2.5f;
                if (m_fHammer > 1.0f)
                    m_fHammer = -1.0f;
                m_pHammer->m_angle = ((float)fabs(m_fHammer) * 50.0f + 270.0f) * 0.01745329238474369f;
                i = 0;
                while (i < 44)
                    CareerB()->m_crewFlags[i++ + 22] = false;
                if (m_fCrewUpdateTime > 1.0f) {
                    while (m_fCrewUpdateTime > 1.0f) {
                        UpdateCrew(1.01f);
                        m_fCrewUpdateTime -= 1.0f;
                    }
                } else
                    UpdateCrew(dt);
                if (g_dcCategory == -1) {
                    m_pHammer->m_state = 0;
                    m_pTitle->m_state = 0;
                }
                GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
                for (i = 0; i < 44; i++) {
                    if (CareerB()->m_onBoard[i] == -1 || CareerB()->m_crewFlags[i + 22])
                        continue;
                    SetItemColor(i, true, 1.0f);
                    g_gaugeRecord2[i] = 1.0f;
                    if (!m_bDestroyedLogged[i]) {
                        char* fmt = MenuStr(0x27a);
                        STAB_DO(StabFmtCut(m_szLogBuf, sizeof(m_szLogBuf), fmt, "s", StabSLen(MenuStr(i + 0x1c3)), MenuStr(i + 0x1c3))) STAB_ORIG(sprintf(m_szLogBuf, fmt, MenuStr(i + 0x1c3))) long t = time; long d = date;  // UI-12
                        if (CareerInfo()->IsCrewSlotFilled(0))
                            PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_szLogBuf, 0, 0, d, t, 0));
                        m_bDestroyedLogged[i] = true;
                    }
                    switch (i) {
                    case 24:
                        if (!CareerB()->m_reported[0]) {
                            for (j = g_CrewRanges[9].first; j < g_CrewRanges[9].last; j++)
                                RefreshCrewIfDue(j);
                            RefreshCategory(9);
                            CareerB()->m_reported[0] = true;
                        }
                        break;
                    case 26:
                        if (!CareerB()->m_reported[3]) {
                            if (CareerB()->m_coningTower == 8) {
                                for (j = g_CrewRanges[10].first; j < g_CrewRanges[10].first + 2; j++)
                                    RefreshCrewIfDue(j);
                            } else
                                RefreshCrewIfDue(g_CrewRanges[10].first);
                            RefreshCategory(10);
                            CareerB()->m_reported[3] = true;
                        }
                        break;
                    case 27:
                        if (!CareerB()->m_reported[4]) {
                            int bt = CareerB()->m_coningTower;
                            if (bt == 8) {
                                for (j = g_CrewRanges[10].first + 2; j < g_CrewRanges[10].first + 4; j++)
                                    RefreshCrewIfDue(j);
                            } else if (bt == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
                                for (j = g_CrewRanges[10].first + 1; j < g_CrewRanges[10].first + 3; j++)
                                    RefreshCrewIfDue(j);
                            } else
                                RefreshCrewIfDue(g_CrewRanges[10].first + 1);
                            RefreshCategory(10);
                            CareerB()->m_reported[4] = true;
                        }
                        break;
                    case 28:
                        if (!CareerB()->m_reported[5]) {
                            if (CareerB()->m_coningTower == 8) {
                                for (j = g_CrewRanges[10].first + 4; j < g_CrewRanges[10].first + 6; j++)
                                    RefreshCrewIfDue(j);
                            } else {
                                for (j = g_CrewRanges[10].first + 2; j < g_CrewRanges[10].last; j++)
                                    RefreshCrewIfDue(j);
                            }
                            RefreshCategory(10);
                            CareerB()->m_reported[5] = true;
                        }
                        break;
                    }
                }
            }
            for (i = 0; i < 11; i++)
                if (CareerB()->m_crewFlags[i + 11]) {
                    for (j = 0; j < 3; j++)
                        (&m_pInfoText)[j]->m_state = 1;
                    ShowCategoryInfo(i, true);
                }
            bool over = ((bool (*)())IsPlayerHullAboveWater)();
            if (!IsTimeStopped()) {
                int n;
                switch (CareerB()->m_side) {
                case 1:
                    n = g_pGame->m_sim->m_units->m_destroyed.m_nUnits[2];
                    break;
                case 2:
                    n = g_pGame->m_sim->m_units->m_destroyed.m_nUnits[1];
                    break;
                default:
                    n = 0;
                    break;
                }
                int v;
                CareerB()->GetValue1feaa0(&v);
                if (m_nLastWounded != m_nWounded || m_nLastLost != m_nLost || n != m_nLastSunk || m_nLastTorpHits != v) {
                    TrainAll(n, v);
                    if (m_nLastLost < m_nLost || m_bLostMsgDue && m_nLost)
                        BarracksCrewMessage(&m_bLostMsgDue, 6, date, time, MenuStr(0x24f));
                    if (m_nLastWounded < m_nWounded || m_bWoundedMsgDue && m_nWounded)
                        BarracksCrewMessage(&m_bWoundedMsgDue, 7, date, time, MenuStr(0x24e));
                    m_nLastWounded = m_nWounded;
                    m_nLastLost = m_nLost;
                    m_nLastSunk = n;
                    m_nLastTorpHits = v;
                    if (g_pGame->m_sim->m_hours == m_fLastDay)   // operand order: the original loads m_fLastDay first, above the m_nLastWounded.. stores
                        for (i = 0; i < 12; i++) {
                            g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
                            m_pSkillBars[i]->m_value = CareerB()->m_compSkill[i];
                        }
                }
                if (m_bLostMsgDue && m_nLost)
                    BarracksCrewMessage(&m_bLostMsgDue, 6, date, time, MenuStr(0x24f));
                if (m_bWoundedMsgDue && m_nWounded)
                    BarracksCrewMessage(&m_bWoundedMsgDue, 7, date, time, MenuStr(0x24e));
                if (CareerUnitB()) {
                    // CareerUnitB() at each use, no pointer local: sh3.exe reloads the unit after the test
                    SwapWatch(CareerUnitB()->m_pRecs[0].m_pOwner == &CareerUnitB()->m_Engine);
                }
            }
            for (i = 0; i < 11; i++) {
                if (CareerB()->m_crewFlags[i + 11]) {
                    m_nCheckedCat = i;
                    m_pStationChecks[i]->m_checked = true;
                    m_pStationChecks[i]->m_focusable = 3;
                } else
                    m_pStationChecks[i]->m_focusable = 1;
            }
            m_pStationChecks[11]->m_focusable = m_pStationChecks[11]->m_checked ? 3 : 1;
            if (!IsTimeStopped()) {
            if (g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)
                && BarracksCountUsed(9) + BarracksCountUsed(10) != 0) {
                b[0] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                b[1] = 10;
                b[2] = -1;
                b[3] = -1;
                b[4] = -1;
                b[5] = -1;
                b[6] = -1;
                b[7] = -1;
                b[8] = -1;
                b[9] = -1;
                b[10] = -1;
                b[11] = -1;
                a[0] = 6;
                a[1] = 7;
                a[2] = 11;
                a[3] = -1;
                a[4] = -1;
                a[5] = 5;
                a[6] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                a[7] = 0;
                a[8] = 3;
                a[9] = 4;
                a[10] = 1;
                a[11] = -1;
                for (i = 0; i < 9; i++)
                    counts[i] = BarracksCountUsed(i);
                counts[11] = BarracksCountUsed(11);
                { int n = BarracksCountValid(9); int v = 0; if (g_crew[0].id != -1 && g_crew[0].m_healthStatus != 2) v = 1; counts[9] = n + v; }
                { int n = BarracksCountValid(10); int v = 0; if (g_crew[0].id != -1 && g_crew[0].m_healthStatus != 2) v = 1; counts[10] = n + v; }   // the captain term is evaluated after each count loop, as in the original
                Rebalance2(b, counts, a);
                Rebalance3(b, counts, a, false);
                for (i = 9; i < 11; i++) {
                    RefreshCategory(i);
                    g_pGame->m_sim->m_gameInfo->m_compState[i] = GetSkill(i, &g_pGame->m_sim->m_gameInfo->m_compSkill[i]);
                    m_pSkillBars[i]->m_value = CareerB()->m_compSkill[i];
                }
            }
            if (m_nPendingWatch == 1)
                UpdateWatch(1, false);
            else if (m_nPendingWatch == 2) {
                if (over)
                    UpdateWatch(2, over);
            } else
                UpdateWatch(m_nPendingWatch, over);
            if (!CareerB()->m_bSurfaced && (g_dcCategory == 0 || g_dcCategory == 9 || g_dcCategory == 10))
                g_dcCategory = -1;
            if (m_pCategoryFrames[0]->m_state == 1) {
                int n9 = 0;
                if (g_CampaignMode != 0 && g_CampaignMode != 3)
                    n9 = BarracksCountValid(9);
                if (n9 + BarracksCountValid(10) == 0 && BarracksCountValid(0) == 0 && !m_bGunCrewToBridge) {
                    b[0] = 0;
                    b[1] = -1;
                    b[2] = -1;
                    b[3] = -1;
                    b[4] = -1;
                    b[5] = -1;
                    b[6] = -1;
                    b[7] = -1;
                    b[8] = -1;
                    b[9] = -1;
                    b[10] = -1;
                    b[11] = -1;
                    a[0] = 6;
                    a[1] = 7;
                    a[2] = 11;
                    a[3] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;
                    a[4] = 10;
                    a[5] = 5;
                    a[6] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 8;
                    a[7] = 3;
                    a[8] = 4;
                    a[9] = 1;
                    a[10] = 2;
                    a[11] = -1;
                    bool changed = false;
                    for (i = 0; i < 12; i++)
                        counts[i] = BarracksCountUsed(i);
                    BalanceSkills(a, counts, b, &changed);
                    BalanceAll(a, counts, b, &changed);
                    if (changed)
                        m_bRedrawAll = true;
                    g_pGame->m_sim->m_gameInfo->m_compState[0] = GetSkill(0, &g_pGame->m_sim->m_gameInfo->m_compSkill[0]);
                    m_pSkillBars[0]->m_value = CareerB()->m_compSkill[0];
                }
            }
            m_fCrewUpdateTime = 0;
            }
        }
        g_pGame->LoadAllSlotModels();
        if (!IsTimeStopped()) {
            UpdateComponentFlags(9);
            UpdateComponentFlags(10);
        }
    } else {
        m_pPlayerShip = 0;
        int mode = g_CampaignMode;
        if (mode >= 0 && mode < 4)
            sprintf(m_szCrewTotals, "%s\n`T150`%d/%d\n`C0x00000000`%s\n`T150`%d/%d\n`C0x00000000`%s\n`T150`%d/%d\n`C0x00000000`",
                    MenuStr(0x52), g_nOfficers, g_submarineCfg[mode].m_nrMaxOff,
                    MenuStr(0x53), g_nPettyOfficers, g_submarineCfg[mode].m_nrMaxPO,
                    MenuStr(0x54), g_nSeamen, g_submarineCfg[mode].m_nrMaxSeamen);
        // (the original indexes g_submarineCfg[mode] at each use: no mode pointer)
        PB_BAR(0)->m_rgb[1][0] = g_nOfficers < g_submarineCfg[mode].m_nrMinOff ? 1.0f : 0.30588236451148987f;
        PB_BAR(0)->m_rgb[1][1] = g_nOfficers < g_submarineCfg[mode].m_nrMinOff ? 0.0f : 0.6901960968971252f;
        PB_BAR(0)->m_rgb[1][2] = g_nOfficers < g_submarineCfg[mode].m_nrMinOff ? 0.0f : 0.45098039507865906f;
        PB_BAR(0)->m_value = (float)g_nOfficers / g_submarineCfg[mode].m_nrMaxOff;
        PB_BAR(1)->m_value = (float)g_nPettyOfficers / g_submarineCfg[mode].m_nrMaxPO;
        PB_BAR(1)->m_rgb[1][0] = g_nPettyOfficers < g_submarineCfg[mode].m_nrMinPO ? 1.0f : 0.30588236451148987f;
        PB_BAR(1)->m_rgb[1][1] = g_nPettyOfficers < g_submarineCfg[mode].m_nrMinPO ? 0.0f : 0.6901960968971252f;
        PB_BAR(1)->m_rgb[1][2] = g_nPettyOfficers < g_submarineCfg[mode].m_nrMinPO ? 0.0f : 0.45098039507865906f;
        PB_BAR(2)->m_value = (float)g_nSeamen / g_submarineCfg[mode].m_nrMaxSeamen;
        PB_BAR(2)->m_rgb[1][0] = g_nSeamen < g_submarineCfg[mode].m_nrMinSeamen ? 1.0f : 0.30588236451148987f;
        PB_BAR(2)->m_rgb[1][1] = g_nSeamen < g_submarineCfg[mode].m_nrMinSeamen ? 0.0f : 0.6901960968971252f;
        PB_BAR(2)->m_rgb[1][2] = g_nSeamen < g_submarineCfg[mode].m_nrMinSeamen ? 0.0f : 0.45098039507865906f;
        STAB_DO(StabFmtCut(m_szPlayerRenown, sizeof(m_szPlayerRenown), MenuStr(0x56), "f", 0, (double)g_PlayerRenown)) STAB_ORIG(sprintf(m_szPlayerRenown, MenuStr(0x56), g_PlayerRenown))   // UI-12
    }
    if (m_state != 1)
        return;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        char buf[20];                                   // 20: the original frame (counts[] at +0x8c)
        sprintf(buf, "%d %%", (int)(g_lastHull / CareerB()->m_hull * 100.0f));
        STAB_DO(StabFmtCut(m_szHullIntegrity, sizeof(m_szHullIntegrity), MenuStr(0x24d), "s", StabSLen(buf), buf)) STAB_ORIG(sprintf(m_szHullIntegrity, MenuStr(0x24d), buf))   // UI-12
        bool sort = CareerB()->m_bSurfaced && m_pCategoryFrames[0]->m_state == 1;
        if (sort != s_bSortByWatch)
            SetSortMode(sort);
    } else if (CareerB()->m_bQualView) {
        for (i = 0; i < 3; i++) {
            if (m_nQualTab == i) {
                m_pQualTabs[i]->m_checked = true;
                m_pQualTabs[i]->m_focusable = 3;
            } else
                m_pQualTabs[i]->m_focusable = 1;
        }
        for (i = 0; i < 7; i++) {
            if (m_nSelMedal == i) {
                if (CareerB()->m_medalsInPatrol[i] != 0) {
                    ((MenuCheckBox*)m_pMedalButtons[i])->m_checked = true;
                    m_pMedalButtons[i]->m_focusable = 3;
                }
            } else if (CareerB()->m_medalsInPatrol[i] == 0)
                m_pMedalButtons[i]->m_focusable = 0;
            else
                m_pMedalButtons[i]->m_focusable = 1;
        }
        for (i = 0; i < 9; i++) {
            if (m_nSelCourse == i) {
                ((MenuCheckBox*)m_pCourseChecks[i])->m_checked = true;
                m_pCourseChecks[i]->m_focusable = 3;
            } else if (m_nSelCourse == -1 && !CareerB()->m_assignQual)
                m_pCourseChecks[i]->m_focusable = 0;
            else
                m_pCourseChecks[i]->m_focusable = 1;
        }
    } else {
        int n[3];
        n[0] = g_CrewPools[g_CrewPoolSel].nOfficers;
        n[1] = g_CrewPools[g_CrewPoolSel].nA;
        n[2] = g_CrewPools[g_CrewPoolSel].nB;
        ShowPoolRange(n[m_nPoolTab], m_nPoolScroll[m_nPoolTab], m_nPoolTab);
        s_bSortByWatch = true;
        g_crewSkillsLoaded = 0;
        for (i = 0; i < 3; i++) {
            if (m_nPoolTab == i) {
                m_pPoolTabs[i]->m_checked = true;
                m_pPoolTabs[i]->m_focusable = 3;
            } else
                m_pPoolTabs[i]->m_focusable = 1;
        }
    }
    if (m_nSelPoolOfficer != -1 || m_nSelOfficer != -1)
        BarracksShowSel(this, m_nSelOfficer, true);
    else if (m_nSelPoolPetty != -1)
        BarracksShowSel(this, m_nPoolScroll[1] + m_nSelPoolPetty + 0x20, false);
    else if (m_nSelPetty != -1)
        BarracksShowSel(this, m_nSelPetty + 0xd, false);
    else if (m_nSelPoolSeaman != -1)
        BarracksShowSel(this, m_nPoolScroll[2] + m_nSelPoolSeaman + 0x3e, false);
    else if (m_nSelSeaman != -1)
        BarracksShowSel(this, m_nSelSeaman + 0xd, false);
    else
        BarracksShowSel(this, 0, true);
    ApplySkills();
    MenuPage::Action(dt);
}
#undef PB_BAR

// MenuGroup::SaveScrollOrigin override, called once after the page's controls exist: binds the
// control pointers by id (FindByID 0x67xxxxxx), sets the pool list geometry and the keyboard /
// pad navigation between the list entries, and initialises the selection state.
// FUNCTION: SH3 0x0043c010
void CPageBarracks::SaveScrollOrigin()
{
    int i;
    int n = g_CrewPools[g_CrewPoolSel].nOfficers;
    int row = 0;
    int col = 0;
    m_nOfficers = 5;
    m_nPoolOfficers = 12;
    m_nSelCourse = -1;
    m_nSelMedal = -1;
    m_bSerialized = false;
    m_unused_1f8 = false;
    m_pPageCaption = FindByID(0x67000011, NULL, false);
    m_pEmblem = (MenuStatBmpArray*)FindByID(0x67000024, NULL, false);
    m_pStartDate = FindByID(0x67000021, NULL, false);
    m_szStartDate[0] = 0;
    m_pStartDate->m_text = m_szStartDate;
    m_pPoolViewItems[3] = FindByID(0x67000022, NULL, false);
    m_pPoolViewItems[4] = FindByID(0x67000023, NULL, false);
    m_pPoolViewItems[5] = FindByID(0x67000025, NULL, false);
    m_pPoolViewItems[6] = FindByID(0x67000026, NULL, false);
    m_pQualCaption = FindByID(0x6700002d, NULL, false);
    m_pPoolViewItems[7] = FindByID(0x6700002a, NULL, false);
    m_pPoolViewItems[8] = FindByID(0x6700002b, NULL, false);
    m_pPoolViewItems[9] = FindByID(0x6700002c, NULL, false);
    m_pMoraleLabel = FindByID(0x67000027, NULL, false);
    m_pFatigueLabel = FindByID(0x67000028, NULL, false);
    m_pHitPointsLabel = FindByID(0x67000029, NULL, false);
    m_pExpBarItem = FindByID(0x67000130, NULL, false);
    m_pHitPointsBar = (CMenuProgressBar*)FindByID(0x67000131, NULL, false);
    m_pExpBar = (CMenuProgressBar*)FindByID(0x67000130, NULL, false);
    for (i = 0; i < 3; i++)
        m_pCrewTotalBars[i] = FindByID(0x67000900 + i, NULL, false);
    m_fPoolIconX[0] = 165.0f;
    m_fPoolIconX[1] = 165.0f;
    m_fPoolIconX[2] = 165.0f;
    m_fPoolIconY[0] = 220.0f;
    m_fPoolIconY[1] = 175.0f;
    m_fPoolIconY[2] = 130.0f;
    for (i = 3; i < 32; i++) {
        m_fPoolIconX[i] = -1.0f;
        m_fPoolIconY[i] = -1.0f;
    }
    for (i = 0; i < 3; i++) {
        m_pPoolRowNames[i] = FindByID(0x6700b001 + i, NULL, false);
        m_pPoolRowNames[i]->m_state = 0;
        m_szPoolRows[i][0] = 0;
        m_pPoolRowNames[i]->m_text = m_szPoolRows[i];
        m_pPoolViewItems[i] = FindByID(0x6700b004 + i, NULL, false);
        m_pPoolViewItems[i]->m_state = 0;
    }
    for (i = 0; i < 9; i++) {
        m_pPoolRowSpecIcons[i] = (MenuStatBmpArray*)FindByID(0x27066001 + i, NULL, false);
        m_pPoolRowSpecIcons[i]->m_state = 0;
        m_pPoolRowSpecIcons[i]->MoveTo((int)((unsigned)i % 3 * 16) + m_fPoolIconX[(unsigned)i / 3] + 214.0f,
                                                 m_fPoolIconY[(unsigned)i / 3] - 5.0f, 16.0f, 16.0f, 0.0f);
    }
    m_pHealthStatus = (MenuStatBmpArray*)FindByID(0x27800001, NULL, false);
    for (i = 0; i < 32; i++) {
        int left, right, up, down;
        m_pPoolOfficerIcons[i] = (MenuStatBmpArray*)FindByID(0x24050002 + i, NULL, false);
        m_pPoolOfficerIcons[i]->m_current = i < n ? 0 : -1;
        m_pPoolOfficerIcons[i]->m_state = 0;
        m_pPoolOfficerIcons[i]->m_wheel = true;
        left = col == 0 ? 0 : 0x2404ffff + i;
        right = col == 1 ? 0 : 0x24050005 + i;
        up = row == 0 ? 0x24050004 + i : 0x24050001 + i;
        down = row == 2 ? 0x24050000 + i : 0x24050003 + i;
        m_pPoolOfficerIcons[i]->SetNavigation(left, right, up, down);
        row++;
        if (row == 3 || row == 6 || row == 9 || row == 12 || row == 15)
            col++;
    }
    for (i = 0; i < 12; i++) {
        m_pPoolEntryMarks[i] = (MenuStatBmpArray*)FindByID(0x27100001 + i, NULL, false);
        m_pPoolOfficerIcons[i]->m_state = 0;
        m_pPoolEntryMarks[i]->m_current = 1;
        m_pPoolEntryMarks[i]->m_state = 0;
        m_pPoolSpecIcons[i] = (MenuStatBmpArray*)FindByID(0x27400001 + i, NULL, false);
        m_pPoolSpecIcons[i]->m_current = 1;
        m_pPoolSpecIcons[i]->m_state = 0;
        m_pPoolGradeBadges[i] = (MenuStatBmpArray*)FindByID(0x67001001 + i, NULL, false);
        m_pPoolGradeBadges[i]->m_current = 1;
        m_pPoolGradeBadges[i]->m_state = 0;
        m_pPoolGradeBadges[i]->MoveTo(m_fPoolIconX[i] + 32.0f, m_fPoolIconY[i] - 8.0f, 12.0f, 32.0f, 0.0f);
        m_pPoolCrewIcons[i] = (MenuStatBmpArray*)FindByID(0x27300001 + i, NULL, false);
        m_pPoolCrewIcons[i]->m_wheel = true;
        m_pPoolEntryMarks[12 + i] = (MenuStatBmpArray*)FindByID(0x67000066 + i, NULL, false);
        m_pPoolEntryMarks[24 + i] = (MenuStatBmpArray*)FindByID(0x67000096 + i, NULL, false);
        m_pPoolEntryMarks[i]->MoveTo(m_fPoolIconX[i] + 32.0f, m_fPoolIconY[i] - 8.0f, 12.0f, 32.0f, 0.0f);
        m_pPoolSpecIcons[i]->MoveTo(m_fPoolIconX[i] + 214.0f, m_fPoolIconY[i] - 5.0f, 15.0f, 16.0f, 0.0f);
        m_pPoolCrewIcons[i]->MoveTo(m_fPoolIconX[i] + 10.0f, m_fPoolIconY[i], 16.0f, 40.0f, 0.0f);
        m_pPoolEntryMarks[12 + i]->MoveTo(m_fPoolIconX[i] - 17.0f, m_fPoolIconY[i], 8.0f, 39.0f, 0.0f);
        m_pPoolEntryMarks[24 + i]->MoveTo(m_fPoolIconX[i] - 11.0f, m_fPoolIconY[i], 8.0f, 39.0f, 0.0f);
        m_pPoolEntryMarks[12 + i]->m_state = 0;
        m_pPoolEntryMarks[24 + i]->m_state = 0;
    }
    m_nPoolScrollMax = (n - 3) / 3 + 1;
    m_pPoolSlider = (MenuSlider*)FindByID(0x67000006, NULL, false);
    m_pPoolSlider->m_focusable = 0;
    m_nSliderRange = m_nPoolScrollMax;
    m_pPoolPageUp = (MenuSlider*)FindByID(0x67000004, NULL, false);
    m_pPoolPageDown = (MenuSlider*)FindByID(0x67000005, NULL, false);
    m_pOkButton = FindByID(0x67000416, NULL, false);
    m_pOkButton->m_state = 0;
    m_pPoolSlider->m_state = 1;
    m_pPoolPageUp->m_state = 1;
    m_pPoolPageDown->m_state = 1;
    for (i = 0; i < 3; i++) {
        m_pPoolTabs[i] = (MenuRadio*)FindByID(0x67000001 + i, NULL, false);
        m_pPoolTabs[i]->m_resetOnUnfocus = 0;
    }
    m_pPoolTabs[0]->Check();
    LinkMenuItemsV(3, true, m_pPoolTabs[0], m_pPoolTabs[1], m_pPoolTabs[2]);
    m_pPoolList = (MenuStatBmpArray*)FindByID(0x27050001, NULL, false);
    m_pPoolList->m_current = 0;
    m_pPoolList->m_state = 1;
    for (i = 0; i < 3; i++) {
        m_pQualTabs[i] = (MenuRadio*)FindByID(0x67000541 + i, NULL, false);
        m_pQualTabs[i]->m_resetOnUnfocus = 0;
    }
    m_pQualTabs[0]->Check();
    LinkMenuItemsV(3, true, m_pQualTabs[0], m_pQualTabs[1], m_pQualTabs[2]);
    m_pRenownItems[0] = FindByID(0x6700001d, NULL, false);
    m_szPlayerRenown[0] = 0;
    m_pRenownItems[1] = FindByID(0x6700001e, NULL, false);
    m_pRenownItems[1]->m_text = m_szPlayerRenown;
    m_pRenownItems[1]->MoveTo(350.0f, 68.0f, 75.0f, 62.0f, 0.0f);
    m_pRenownItems[2] = FindByID(0x6700001b, NULL, false);
    ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[0] = 2;
    ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[1] = 2;
    ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[2] = 2;
    ((MenuButton*)m_pRenownItems[2])->m_stateFrame2[3] = 2;
    m_pRenownItems[2]->m_state = 0;
    m_pBoatText = FindByID(0x6700000f, NULL, false);
    m_szBoat[0] = 0;
    m_pBoatText->m_text = m_szBoat;
    m_pCrewTotals = FindByID(0x67000010, NULL, false);
    m_pCrewTotals->m_text = m_szCrewTotals;
    m_pCrewTotals->MoveTo(156.0f, 670.0f, 200.0f, 140.0f, 0.0f);
    m_szCrewTotals[0] = 0;
    m_pMinMaxLabel = FindByID(0x6700001c, NULL, false);
    m_pMinMaxLabel->m_state = 0;
    m_pHammer = (MenuStatBmpArray*)FindByID(0x67000325, NULL, false);
    m_pAssignedToLabel = FindByID(0x67000326, NULL, false);
    m_pTitle = FindByID(0x67000328, NULL, false);
    m_pTitle->m_text = m_szTitle;
    m_szTitle[0] = 0;
    m_pRepairPicture = (MenuStatBmpArray*)FindByID(0x67000329, NULL, false);
    for (i = 0; i < 5; i++) {
        m_pCrewCaptions[i] = FindByID(0x67000007 + i, NULL, false);
        m_pCrewCaptions[i]->m_state = 0;
    }
    m_pExpLabel = FindByID(0x6700aaaf, NULL, false);
    m_pExpLabel->m_state = 0;
    for (i = 0; i < 3; i++) {
        m_pSpecTexts[i] = FindByID(0x6700000c + i, NULL, false);
        m_pSpecIcons[i] = (MenuStatBmpArray*)FindByID(0x27060001 + i, NULL, false);
        m_pSpecIcons[i]->m_current = i;
        m_pSpecIcons[i]->m_state = 0;
        m_pViewFrames[i] = FindByID(0x67000042 + i, NULL, false);
    }
    m_pViewFrames[1]->m_state = 0;
    m_pOfficerFocus = FindByID(0x67000888, NULL, false);
    m_pOfficerFocus->m_state = 0;
    m_pSeamanFocus = FindByID(0x67000889, NULL, false);
    m_pSeamanFocus->m_state = 0;
    m_pPettyFocus = FindByID(0x67000890, NULL, false);
    m_pPettyFocus->m_state = 0;
    for (i = 0; i < 9; i++) {
        m_pQualIcons[i] = (MenuControl*)FindByID(0x67000012 + i, NULL, false);
        m_fQualIconX[i] = m_pQualIcons[i]->m_x;
        m_fQualIconY[i] = m_pQualIcons[i]->m_y;
        m_pQualIcons[i]->m_state = 0;
    }
    for (i = 0; i < 7; i++) {
        m_pMedalSlots[i] = (MenuStatBmpArray*)FindByID(0x67000612 + i, NULL, false);
        m_pMedalSlots[i]->m_state = 0;
        m_pMedalLabels[i] = FindByID(0x6700061b + i, NULL, false);
        m_pMedalLabels[i]->m_state = 0;
        m_pMedalLabels[i]->m_text = m_szMedalCounts[i];
        m_szMedalCounts[i][0] = 0;
        m_fMedalX[i] = m_pMedalSlots[i]->m_x;
        m_fMedalY[i] = m_pMedalSlots[i]->m_y;
        m_pMedalButtons[i] = (MenuControl*)FindByID(0x67001613 + i, NULL, false);
        m_pMedalButtons[i]->m_state = 0;
        ((MenuRadio*)m_pMedalButtons[i])->m_resetOnUnfocus = 0;
    }
    LinkMenuItemsV(7, true, m_pMedalButtons[0], m_pMedalButtons[1], m_pMedalButtons[2], m_pMedalButtons[3], m_pMedalButtons[4], m_pMedalButtons[5], m_pMedalButtons[6]);
    m_pPromotionToken = (MenuStatBmpArray*)FindByID(0x67000640, NULL, false);
    m_pPromotionToken->m_state = 0;
    m_pPromotionCount = FindByID(0x67000641, NULL, false);
    m_pPromotionCount->m_state = 0;
    m_pPromotionCount->m_text = m_szPromotions;
    m_szPromotions[0] = 0;
    m_fTokenX = m_pPromotionToken->m_x;
    m_fTokenY = m_pPromotionToken->m_y;
    m_fTokenW = m_pPromotionToken->m_w;
    m_fTokenH = m_pPromotionToken->m_h;
    for (i = 0; i < 9; i++) {
        m_pCourseButtons[i] = (MenuStatBmpArray*)FindByID(0x67000642 + i, NULL, false);
        m_pCourseButtons[i]->m_state = 0;
        m_fCourseX[i] = m_pCourseButtons[i]->m_x;
        m_fCourseY[i] = m_pCourseButtons[i]->m_y;
        m_pCourseChecks[i] = (MenuControl*)FindByID(0x67001642 + i, NULL, false);
        m_pCourseChecks[i]->m_state = 0;
        ((MenuRadio*)m_pCourseChecks[i])->m_resetOnUnfocus = 0;
    }
    LinkMenuItemsV(9, true, m_pCourseChecks[0], m_pCourseChecks[1], m_pCourseChecks[2], m_pCourseChecks[3], m_pCourseChecks[4], m_pCourseChecks[5], m_pCourseChecks[6], m_pCourseChecks[7], m_pCourseChecks[8]);
    m_pNameText = FindByID(0x67000031, NULL, false);
    m_pNameText->m_state = 0;
    m_pGradeText = FindByID(0x67000032, NULL, false);
    m_pGradeText->m_state = 0;
    m_pExpText = FindByID(0x67000030, NULL, false);
    m_pExpText->m_state = 0;
    m_pRenownText = FindByID(0x6700001f, NULL, false);
    m_pPatrolsText = FindByID(0x67000034, NULL, false);
    m_pPatrolsText->m_state = 0;
    m_pWasWoundedText = FindByID(0x67000630, NULL, false);
    m_pWasWoundedText->m_state = 0;
    m_pCrewExtraText = FindByID(0x67000033, NULL, false);
    m_pCrewExtraText->m_state = 0;
    m_nSelPoolSeaman = -1;
    m_nSelPoolPetty = -1;
    m_nSelPoolOfficer = -1;
    m_pPortrait = (MenuStatBmpArray*)FindByID(0x27070001, NULL, false);
    ((MenuStatBmpArray*)m_pPortrait)->m_current = 0;
    m_pPortrait->m_state = 0;
    m_pOfficerGradeBadge = (MenuStatBmpArray*)FindByID(0x27080001, NULL, false);
    m_pOfficerGradeBadge->m_current = 0;
    m_pOfficerGradeBadge->m_state = 0;
    m_pCrewFigure = (MenuStatBmpArray*)FindByID(0x27500001, NULL, false);
    m_pCrewFigure->m_current = 0;
    m_pCrewFigure->m_state = 0;
    m_pCrewGradeBadge = (MenuStatBmpArray*)FindByID(0x27550001, NULL, false);
    m_pCrewGradeBadge->m_current = 0;
    m_pCrewGradeBadge->m_state = 0;
    m_pMoraleBar = (CMenuProgressBar*)FindByID(0x67000073, NULL, false);
    m_pMoraleBar->m_state = 0;
    m_pFatigueBar = (CMenuProgressBar*)FindByID(0x670000a3, NULL, false);
    m_pFatigueBar->m_state = 0;
    for (i = 0; i < 13; i++) {
        m_pOfficerIcons[i] = (MenuStatBmpArray*)FindByID(0x26550001 + i, NULL, false);
        m_pOfficerIcons[i]->m_current = -1;
        m_pOfficerIcons[i]->m_state = 0;
        m_pOfficerRestMarks[i] = FindByID(0x67000110 + i, NULL, false);
    }
    for (i = 0; i < 108; i++) {
        m_pSlotSpecIcons[i] = (MenuStatBmpArray*)FindByID(0x27600001 + i, NULL, false);
        m_pSlotSpecIcons[i]->m_current = -1;
        m_pSlotSpecIcons[i]->m_state = 0;
        m_pSlotFigures[i] = (MenuStatBmpArray*)FindByID(0x27700001 + i, NULL, false);
        m_pSlotFigures[i]->m_state = 0;
        m_pSlotRestMarks[i] = (MenuStatBmpArray*)FindByID(0x67000210 + i, NULL, false);
    }
    m_pBackButton = FindByID(0x27a90001, NULL, false);
    m_pSelFrame = (MenuStaticBmp*)FindByID(0x67000020, NULL, false);
    m_pSelFrame->m_state = 0;
    for (i = 0; i < 3; i++) {
        (&m_pInfoText)[i] = (MenuScrollText*)FindByID(0x67000389 + i, NULL, false);
        (&m_pInfoText)[i]->m_state = 0;
        (&m_pInfoText)[i]->m_text = m_szInfoText + i * 512;
        m_szInfoText[i * 512] = 0;
        (&m_pInfoText)[i]->m_noArrows = true;
    }
    m_pInfoTime->m_noArrows = false;
    for (i = 0; i < 12; i++) {
        m_pCategoryFrames[i] = FindByID(0x67000036 + i, NULL, false);
        m_pOfficerPostFrames[i] = FindByID(0x67000046 + i, NULL, false);
        m_pStationChecks[i] = (MenuCheckBox*)FindByID(0x67000056 + i, NULL, false);
        m_pStationChecks[i]->m_rightClickMsg = true;
        m_pSkillBars[i] = (CMenuProgressBar*)FindByID(0x670000c6 + i, NULL, false);
        m_pSkillBars[i]->m_state = 1;
        m_pCategoryIcons[i] = FindByID(0x67000310 + i, NULL, false);
    }
    m_pSkillBars[6]->m_state = 0;
    m_pSkillBars[7]->m_state = 0;
    m_pCategoryIcons[9]->m_state = 0;
    m_pOfficerPostFrames[12] = FindByID(0x67000052, NULL, false);
    for (i = 0; i < 6; i++)
        m_pWatchPlanButtons[i] = (MenuStatBmpArray*)FindByID(0x67000300 + i, NULL, false);
    m_pBoatPicture = (MenuStatBmpArray*)FindByID(0x27a10001, NULL, false);
    m_pBoatPicture->m_current = 0;
    m_pBoatPicture->m_state = 1;
    for (i = 0; i < 7; i++)
        m_pTowerAndGuns[i] = (MenuStatBmpArray*)FindByID(0x67000417 + i, NULL, false);
    for (i = 0; i < 8; i++)
        m_pEquipPics[i] = (MenuStatBmpArray*)FindByID(0x6700041e + i, NULL, false);
    for (i = 0; i < 11; i++) {
        m_pDamageGauges[i] = (MenuStatBmpArray*)FindByID(0x27a50001 + i, NULL, false);
        m_pDamageGauges[i]->m_state = 1;
        m_pDamageGauges[i]->m_current = -1;
        m_pDamageGauges[i]->m_frame = 2;
        m_pDamageIcons[i] = (MenuStatBmpArray*)FindByID(0x27a60001 + i, NULL, false);
        m_pDamageIcons[i]->m_frame = 2;
        m_pDamageIcons[i]->m_state = 1;
        m_pDamageIcons[i]->m_current = -1;
    }
    for (i = 0; i < 8; i++) {
        m_pDamageGauges[11 + i] = (MenuStatBmpArray*)FindByID(0x27a70001 + i, NULL, false);
        m_pDamageGauges[11 + i]->m_state = 0;
        m_pDamageGauges[11 + i]->m_frame = 2;
        m_pPumpTimeTexts[i] = FindByID(0x67000349 + i, NULL, false);
        m_pPumpTimeTexts[i]->m_text = m_szPumpTime[i];
        m_szPumpTime[i][0] = 0;
        m_pSinkTimeTexts[i] = FindByID(0x67000359 + i, NULL, false);
        m_pSinkTimeTexts[i]->m_text = m_szSinkTime[i];
        m_szSinkTime[i][0] = 0;
        m_pPumpTimeIcons[i] = FindByID(0x67000369 + i, NULL, false);
        m_pSinkTimeIcons[i] = FindByID(0x67000379 + i, NULL, false);
    }
    for (i = 0; i < 44; i++) {
        m_pItemPictures[i] = FindByID(0x27a80001 + i, NULL, false);
        m_pItemPictures[i]->m_state = 0;
        m_pItemPictures[i]->m_frame = 2;
    }
    m_pHullIntegrity = FindByID(0x67000404, NULL, false);
    m_pHullIntegrity->m_state = 0;
    m_pHullIntegrity->m_text = m_szHullIntegrity;
    m_szHullIntegrity[0] = 0;
    for (i = 0; i < 2; i++) {
        m_pRoomLabels[i] = FindByID(0x67000320 + i, NULL, false);
        m_pPostLabels[i] = FindByID(0x67000399 + i, NULL, false);
    }
    m_pPostLabels[2] = FindByID(0x6700039b, NULL, false);
    m_pBackground = (MenuStatBmpArray*)FindByID(0x67000415, NULL, false);
    m_pBackground->m_current = 1;
    SetCampaignMode(g_CampaignMode);
    m_fViewX = 545.0f;
    m_fViewY = 280.0f;
    SetPoolOrigin(m_fViewX, 280.0f);
    Show(true, 0.0f, true);
    m_state = 0;
}
// ---------------------------------------------------------------- the page's data
// PageBarracks.obj's .data 0x53bbb0-0x53cab0 (the crew name tables GenerateCrew draws from) and the rest of its .bss
// 0x547080-0x5471b8 (the first three variables are defined at the head of the file).
char g_CrewSurnamesA[26][30] = {                         // 0x53bbb0
    "Akermann", "Arendt", "Aust", "Bargsten", "Baumann", "Beckman", "Carlsen", "Deckert",
    "Eberbach", "Emmrich", "Friedburg", "Geissler", "Hagenau", "Kaeding", "Kimmelmann", "Marbach",
    "Mayer", "Rahn", "Ringelmann", "Schaefer", "Unterhorst", "Vowe", "Witte", "Wurdemann",
    "Zapf", "Zeisller",
};
char g_CrewSurnamesB[20][30] = {                         // 0x53bec0
    "Altmeier", "Baltz", "Blaudow", "Eckermann", "Richter", "Eppen", "Fechner", "Fischer",
    "Goldbeck", "Hartmann", "Hessler", "Kals", "Kettner", "Mannesmann", "Reckhoff", "Vogel",
    "Wissmann", "Wittenberg", "Zinke", "Sauer",
};
char g_CrewSurnamesC[25][30] = {                         // 0x53c118
    "Abel", "Albrecht", "Bahn", "Balke", "Clausen", "Cohausz", "Creutz", "Dobbert",
    "Ebert", "Euler", "Falke", "Ganzer", "Hansen", "Hauber", "Kaufmann", "Keller",
    "Massmann", "Rausch", "Reichmann", "Sander", "Schendel", "Thomsen", "Vogler", "Wolfbauer",
    "Zimmermann",
};
char g_CrewFirstNames[85][20] = {                        // 0x53c408
    "Albert", "Albrecht", "Alexander", "Alfred", "Arend", "August", "Axel", "Bernhard",
    "Berthold", "Bruno", "Burckhart", "Carl", "Dieter", "Dietrich", "Ebe", "Eberhard",
    "Edgar", "Egon", "Ekkehard", "Emmo", "Erich", "Ernst", "Erwin", "Ewald",
    "Ferdinand", "Frantz", "Freiherr", "Friederich", "Fritz", "Georg", "Gerhart", "Gert",
    "Gottfried", "Gotz", "Gunther", "Hans", "Harald", "Harro", "Hartwig", "Hasso",
    "Heino", "Heintz", "Helmuth", "Henning", "Herbert", "Hermann", "Hilmar", "Horst",
    "Hugo", "Joachim", "Johann", "Johannes", "Jorg", "Jurgen", "Klemens", "Konrad",
    "Kurt", "Ludwig", "Manfred", "Martin", "Matthias", "Max", "Michael", "Oscar",
    "Oskar", "Otto", "Paul", "Peter", "Philipp", "Reiner", "Reinhard", "Richard",
    "Robert", "Rolf", "Rudolf", "Siegfried", "Udo", "Ulrich", "Viktor", "Volkmar",
    "Walter", "Werner", "Wilhelm", "Willi", "Wolf",
};
// Repair work accumulators (the *acc arguments of the repair functions; "Train" names invented):
// 11 and 12 entries indexed by compartment / category, 52 by equipment type (g_itemEquipIdx value).
float g_officerTrainTime[11] = {0};                 // 0x54708c
float g_skillTrainTime[12] = {0};                   // 0x5470b8
float g_itemTrainTime[52] = {0};                    // 0x5470e8

#if defined(SH3MOD_ENABLED)
// ---- the mod API's crew role (SH3OV_CREW) and events (5G G1): the helpers of the CREWMOD_ macros above
static __declspec(noinline) float ModCrewLevel(int cat, float level, float* value, float sum, int j)
{
    SH3CrewEfficiency e = { sizeof(e), cat, sum, { g_compInterval1[j], g_compInterval2[j], g_compInterval3[j] } };
    SH3CrewSkill s = { level, *value };
    if (SH3MOD_OWNED(SH3OV_CREW) && SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_EFFICIENCY, &e, &s) == SH3MOD_OK) {
        *value = s.strength;
        level = s.level;
    }
    if (SH3MOD_FILTERING(SH3F_CREW_EFFICIENCY) && *value == *value) {  // (part 3) the strength (a number); the level stays
        SH3CtxCrewEfficiency c = { sizeof(c), cat, level };
        float v = SH3MOD_FILTER_F32(SH3F_CREW_EFFICIENCY, &c, *value);
        if (v != *value) {
            if (!(v >= 0.0f))
                v = 0.0f;
            if (v > 1.0f)
                v = 1.0f;
            *value = v;
        }
    }
    return level;
}

// The owner's Casualties, asked before RecoverCrew shares the hits out: false (the game's share) leaves its loop to
// run untouched.  An owner's share: RecoverCrew's own two passes on copies of the hit points make the game's draws
// (the same tests, the same draws; where the original would loop for ever, no member left to tick, they stop as the
// stability fix does), then the owner's hits go through TickRecovery, each while the member has hit points left.
static __declspec(noinline) bool ModCrewCasualties(CPageBarracks* page, float n, int cat, const int* list, int count)
{
    if (count > SH3_CREW_CASUALTIES_MAX)
        return false;
    SH3CrewCasualties c;
    memset(&c, 0, sizeof(c));
    c.size = sizeof(c);
    c.category = cat;
    c.hits = n;
    c.count = count;
    sh3i32 hits[SH3_CREW_CASUALTIES_MAX];
    int i, j;
    for (i = 0; i < count; i++) {
        c.member[i] = list[i];
        c.hitPoints[i] = g_crew[list[i]].m_hitPoints;
        hits[i] = -1;                       // (-1: the game's share)
    }
    if (SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_CASUALTIES, &c, hits) != SH3MOD_OK)
        return false;                       // the game shares the hits out (its own loop, untouched)
    for (i = 0; i < count; i++)
        if (hits[i] < 0)
            return false;
    // The owner's share: the game's draws are still made, its two passes on copies of the hit points (the same
    // draws, the same tests; where the original would loop for ever the copies stop).
    float hp[121];
    int l[SH3_CREW_CASUALTIES_MAX];
    int cnt = count;
    for (i = 0; i < 121; i++)
        hp[i] = g_crew[i].m_hitPoints;
    for (i = 0; i < count; i++)
        l[i] = list[i];
    while (cnt <= n) {
        bool ticked = false;
        for (i = 0; i < cnt; i++) {
            if (hp[l[i]] >= 0.0f) {
                ticked = true;
                hp[l[i]] -= 1.0f;
                if (hp[l[i]] <= -1.0f) {
                    cnt--;
                    for (j = i; j < cnt; j++)
                        l[j] = l[j + 1];
                }
                n -= 1.0f;
            }
        }
        if (cnt == 0 || !ticked)
            goto done;
    }
    while (n > 0.0f) {
        if (cnt == 0)
            goto done;
        for (j = 0; j < cnt && hp[l[j]] < 0.0f; j++) {}
        if (j == cnt)
            goto done;
        int k = (int)(cnt * (Random32() * 2.3283064365386963e-10));
        if (hp[l[k]] >= 0.0f) {
            hp[l[k]] -= 1.0f;
            cnt--;
            for (j = k; j < cnt; j++)
                l[j] = l[j + 1];
            n -= 1.0f;
        }
    }
done:
    for (i = 0; i < count; i++)
        for (j = 0; j < hits[i]; j++)
            if (g_crew[list[i]].m_hitPoints >= 0.0f)
                page->TickRecovery(list[i]);
    return true;
}

static __declspec(noinline) float ModCrewRepair(int kind, int cat, int item, float damage, float strength)
{
    SH3CrewRepair r = { sizeof(r), kind, cat, item, damage };
    float s = strength;
    if (!SH3MOD_OWNED(SH3OV_CREW) || SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_REPAIR, &r, &s) != SH3MOD_OK)
        s = strength;
    if (SH3MOD_FILTERING(SH3F_REPAIR_TIME)) {      // (part 3) the time's factor divides the strength
        float f = ModCrewRepairTime(kind, cat, item, damage, s, 0);
        if (f != 1.0f)
            s /= f;
    }
    return s;
}

// (part 3) SH3F_REPAIR_TIME's factor, kept in 0.01..100 (1: the game's time)
static __declspec(noinline) float ModCrewRepairTime(int kind, int cat, int item, float damage, float strength, int shown)
{
    SH3CtxRepairTime c = { sizeof(c), kind, cat, item, damage, strength, shown };
    float f = SH3MOD_FILTER_F32(SH3F_REPAIR_TIME, &c, 1.0f);
    if (!(f >= 0.01f))
        f = f == f ? 0.01f : 1.0f;
    if (f > 100.0f)
        f = 100.0f;
    return f;
}

// (part 3) SH3F_CREW_FATIGUE: one man's change at the watch tick (resting: the negated rest step); 0 is not asked
static __declspec(noinline) float ModCrewFatigue(int i, int cat, int resting, float change)
{
    if (change == 0.0f)
        return change;
    SH3CtxCrewFatigue c = { sizeof(c), i, cat, resting };
    float v = SH3MOD_FILTER_F32(SH3F_CREW_FATIGUE, &c, change);
    return v == v ? v : change;
}

// (part 3) SH3F_CREW_MORALE: Train's change since before (the morale written back only when the filter changed it)
static __declspec(noinline) void ModCrewMorale(CPageBarracks* page, SCrewRec* r, float before, int a, int c)
{
    float change = r->m_morale - before;
    if (change == 0.0f)
        return;
    SH3CtxCrewMorale m = { sizeof(m), (SH3CrewMember)(r - g_crew),
                           page->m_nWounded > page->m_nLastWounded ? page->m_nWounded - page->m_nLastWounded : 0,
                           page->m_nLost > page->m_nLastLost ? page->m_nLost - page->m_nLastLost : 0,
                           a > page->m_nLastSunk ? a - page->m_nLastSunk : 0,
                           c > page->m_nLastTorpHits ? c - page->m_nLastTorpHits : 0 };
    float v = SH3MOD_FILTER_F32(SH3F_CREW_MORALE, &m, change);
    if (v != change && v == v)
        r->m_morale = before + v;
}

static __declspec(noinline) float ModCrewHeal(int i, int cat, float full, float gain)
{
    SH3CrewHeal h = { sizeof(h), i, cat, g_crew[i].m_hitPoints, full };
    float g = gain;
    if (SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_HEAL, &h, &g) != SH3MOD_OK)
        return gain;
    return g;
}

static __declspec(noinline) void ModCrewTick(CPageBarracks* page)
{
    SH3CrewTick t;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    long date, time;
    GetDateTimeFromSystemTime(GameSimTime(), &date, &time);
    t.date = date;
    t.time = time;
    CGameInfo* gi = g_pGame->m_sim->m_gameInfo;
    t.surfaced = gi->m_bSurfaced ? 1 : 0;
    t.oxygen = gi->m_oxygenUsed;
    t.wounded = page->m_nWounded;
    t.lost = page->m_nLost;
    for (int i = 0; i < SH3CC_COUNT; i++) {
        t.level[i] = gi->m_compState[i];
        t.strength[i] = gi->m_compSkill[i];
    }
    if (SH3MOD_OWNED(SH3OV_CREW))
        SH3MOD_OVERRIDE(SH3OV_CREW, SH3MOD_CREW_TICK, &t, 0);
    SH3MOD_RAISE(SH3EV_CREW_TICK, &t)
}

static __declspec(noinline) void ModCrewCasualty(int i, int state)
{
    SH3EvCrewCasualty e = { sizeof(e), i, g_crew[i].id, state, g_crew[i].m_hitPoints };
    SH3MOD_RAISE(SH3EV_CREW_CASUALTY, &e)
}

static __declspec(noinline) void ModCrewRepaired(int kind, int cat, int item)
{
    SH3EvRepaired e = { sizeof(e), kind, cat, item };
    SH3MOD_RAISE(SH3EV_REPAIRED, &e)
}

// ---- 5G G1 part 2: the crew's queries and changes for the mod API (GameAdapter::Crew*, ModGame.cpp; the host checked
// the indexes and values: ModCrew.cpp)
static __declspec(noinline) CPageBarracks* ModCrewPage()
{
    return g_pGame ? g_pGame->m_barracks : 0;
}

static __declspec(noinline) CGameInfo* ModCrewInfo()
{
    return g_pGame && g_pGame->m_sim ? g_pGame->m_sim->m_gameInfo : 0;
}

// A record's fatigue and morale ranges, as ClampFatigue and Train hold them.
static __declspec(noinline) void ModCrewRanges(const SCrewRec& r, float* fatigueMax, float* moraleMin, float* moraleMax)
{
    float hi = g_crewFatigueMax[r.m_grade];
    if (r.m_medalIdx[8] == 8)
        hi = (1.0f - CareerB()->m_decreaseFatigueMax) * hi;
    float lo = g_crewMoraleMin[r.m_grade];
    if (r.m_medalIdx[7] == 7)
        lo = (CareerB()->m_increaseMoraleMin + 1.0f) * lo;
    float top = g_crewMoraleMax[r.m_grade];
    if (r.m_medalIdx[2] == 2 || r.m_medalIdx[3] == 3) {
        hi = 0.0f;
        lo = top = 1.0f;
    }
    *fatigueMax = hi;
    *moraleMin = lo;
    *moraleMax = top;
}

// An occupied record (a grade the tables have), else 0.
static __declspec(noinline) SCrewRec* ModCrewRecord(int i)
{
    if (i < 0 || i >= 121 || g_crew[i].id == -1 || (unsigned)g_crew[i].m_grade > 8)
        return 0;
    return &g_crew[i];
}

int ModCrewGetMember(int i, SH3CrewMemberInfo* o)
{
    const SCrewRec* r = ModCrewRecord(i);
    if (!r)
        return SH3MOD_E_NOTFOUND;
    o->member = i;
    o->category = r->id;
    o->grade = r->m_grade;
    o->rank = r->m_rank;
    o->health = r->m_healthStatus;
    o->hitPoints = r->m_hitPoints;
    o->fullHitPoints = PB_FULL_HP(*r);
    o->fatigue = r->m_fatigue;
    o->morale = r->m_morale;
    ModCrewRanges(*r, &o->fatigueMax, &o->moraleMin, &o->moraleMax);
    o->experience = r->m_exp;
    o->renown = r->m_renown;
    o->patrols = r->m_patrols;
    for (int k = 0; k < 9; k++) {
        if (r->m_qualFlag[k])
            o->qualifications |= 1u << k;
        if (r->m_medal[k])
            o->medals |= 1u << k;
    }
    o->special = r->m_special;
    o->needsRest = r->m_needsRest ? 1 : 0;
    memcpy(o->name, r->name, 0x31);         // (the career files' 0x31 characters)
    o->name[0x31] = 0;
    return SH3MOD_OK;
}

int ModCrewGetCompartment(int cat, SH3CrewCompartmentInfo* o)
{
    CPageBarracks* page = ModCrewPage();
    CGameInfo* gi = ModCrewInfo();
    if (!page || !gi)
        return SH3MOD_E_UNSUPPORTED;
    o->category = cat;
    o->level = gi->m_compState[cat];
    o->strength = gi->m_compSkill[cat];
    o->damage = page->m_fCompDamage[cat];
    o->flooding = page->m_fCompFlooding[cat];
    o->members = page->CountUsed(cat);
    o->capacity = g_crewSlotPos[g_CampaignMode][cat].y;
    o->officer = OfficerSlot(cat);
    o->items = page->m_nCatItems[cat][15];
    return SH3MOD_OK;
}

// The items' names: the career files' keys (game/gameinfo.cpp CAREER_EQUIPMENT_KEYS, g_gaugeRecord2's order).
static const char* const s_modCrewItemNames[44] = {
    "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna", "Hydrophone",
    "LRRadio", "Radar", "MainPump", "FuelTank", "StarboardDieselEngine", "PortDieselEngine",
    "StarboardElectricEngine", "PortElectricEngine", "Compressor", "BowTorpedoTubes",
    "BowDivePlanes", "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes",
    "RudderFort", "RudderStarboard", "PropellerFort", "PropellerStarboard", "DeckGun", "Snorkel",
    "FlakGun1", "FlakGun2", "FlakGun3", "ActiveSonar", "StarboardCreepElectricEngine",
    "PortCreepElectricEngine", "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4",
    "BowTorpedoTubes2", "BowTorpedoTubes3", "BowTorpedoTubes4", "BowTorpedoTubes5",
    "BowTorpedoTubes6", "RadarWarningReceiver", "Sonar", "Decoy_Launcher", "Hydrophones_Receivers"
};

int ModCrewGetItem(int k, SH3CrewItemInfo* o)
{
    CPageBarracks* page = ModCrewPage();
    CGameInfo* gi = ModCrewInfo();
    if (!page || !gi)
        return SH3MOD_E_UNSUPPORTED;
    o->item = k;
    o->category = page->m_cItemCat[k];
    o->damage = g_gaugeRecord2[k];
    o->fitted = gi->m_onBoard[k] != -1 ? 1 : 0;
    strncpy(o->name, s_modCrewItemNames[k], sizeof(o->name) - 1);
    return SH3MOD_OK;
}

int ModCrewSetState(int i, float fatigue, float morale)
{
    SCrewRec* r = ModCrewRecord(i);
    if (!r)
        return SH3MOD_E_NOTFOUND;
    if (r->m_healthStatus == 2)
        return SH3MOD_E_REFUSED;            // (lost)
    float fmax, mlo, mhi;
    ModCrewRanges(*r, &fmax, &mlo, &mhi);
    if (fatigue >= 0.0f)
        r->m_fatigue = fatigue > fmax ? fmax : fatigue;
    if (morale >= 0.0f)
        r->m_morale = morale < mlo ? mlo : morale > mhi ? mhi : morale;
    return SH3MOD_OK;
}

// The game's own transitions: a fit man at 0 or below is wounded through TickRecovery's (one hit from hp + 1: its
// counters, his fatigue, SH3EV_CREW_CASUALTY), a wounded man at his full hit points is fit again as TickCategory's.
int ModCrewSetHealth(int i, float hp)
{
    SCrewRec* r = ModCrewRecord(i);
    CPageBarracks* page = ModCrewPage();
    if (!r)
        return SH3MOD_E_NOTFOUND;
    if (!page)
        return SH3MOD_E_UNSUPPORTED;
    if (r->m_healthStatus == 2)
        return SH3MOD_E_REFUSED;            // (lost)
    float full = PB_FULL_HP(*r);
    if (hp > full)
        hp = full;
    if (r->m_healthStatus == 0 && hp <= 0.0f) {
        r->m_hitPoints = hp + 1.0f;
        page->TickRecovery(i);
    }
    r->m_hitPoints = hp;
    if (r->m_healthStatus == 1 && hp >= full) {
        r->m_healthStatus = 0;
        g_crewWoundedCount = --page->m_nWounded;
    }
    return SH3MOD_OK;
}

int ModCrewSetOxygen(float used)
{
    CGameInfo* gi = ModCrewInfo();
    if (!gi)
        return SH3MOD_E_UNSUPPORTED;
    gi->m_oxygenUsed = used;
    return SH3MOD_OK;
}

// As the page's automatic transfer (Rebalance2): MoveCrew into the compartment's first free place, then the levels,
// the skill bars and the category views of both compartments.
int ModCrewMoveTo(int i, int cat)
{
    SCrewRec* r = ModCrewRecord(i);
    CPageBarracks* page = ModCrewPage();
    CGameInfo* gi = ModCrewInfo();
    if (!r)
        return SH3MOD_E_NOTFOUND;
    if (!page || !gi)
        return SH3MOD_E_UNSUPPORTED;
    int src = r->id;
    if (r->m_healthStatus == 2)
        return SH3MOD_E_REFUSED;            // (lost)
    if (src == cat)
        return SH3MOD_OK;
    if (page->m_fCompDamage[cat] >= 0.99f || page->m_fCompFlooding[cat] >= 0.99f)
        return SH3MOD_E_REFUSED;
    int counts[12];
    for (int c = 0; c < 12; c++)
        counts[c] = page->CountUsed(c);
    if (!page->MoveCrew(cat, i, counts))
        return SH3MOD_E_REFUSED;
    int both[2] = { src, cat };
    for (int k = 0; k < 2; k++) {
        int c = both[k];
        if (c < 0 || c >= 12)
            continue;
        gi->m_compState[c] = page->GetSkill(c, &gi->m_compSkill[c]);
        if (page->m_pSkillBars[c])
            page->m_pSkillBars[c]->m_value = gi->m_compSkill[c];
        page->RefreshCategory(c);
    }
    return SH3MOD_OK;
}
#endif
