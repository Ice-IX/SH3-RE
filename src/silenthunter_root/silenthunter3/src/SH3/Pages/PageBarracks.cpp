// PageBarracks.cpp -- the "Page barracks" menu page (id 0x67000000): crew pool, officers, qualifications and promotions.  TU name reconstructed;
// code 0x412890-0x43d32f (the part 0x412890-0x41fe6f lies in worker A's address range but belongs to this TU, see TU_MAP_41fe00-43d800.md).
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
//  * m_50 morale and m_54 fatigue are 0..1 fractions; kind 0 = fit for duty, kind 1 / 2 = wounded
//    (the "HealthStatus" field; exact meaning of 1 and 2 not confirmed).
//  * "watch": the crew of a category; officers are attached to categories through OfficerSlot().
// Many members and functions keep their address names (m_<offset>, g_<address>): their meaning is
// only noted where the code shows it.
inline void PB_Late2();   // FITTED (emission order, pb20): the late chain, defined on the TU's last line (no code; codegen-recipes items 104/105)
#define PAGEBARRACKS_DTOR virtual ~CPageBarracks(); static void operator delete(void* p) { ::operator delete(p); PB_Late2(); }   // FITTED (pb20): the destructor out of class (defined after the crew-name generator: compiled in place after InstantSave, a vftable user there, so the ??_E thunks follow Draw); the class operator delete (::operator delete's code, inlined into ??_G) waits for PB_Late2, so ??_G heads end sweep 2 right after the constructor, as in sh3.exe
#define SH3_PAGEBARRACKS_TU
#define NETSTREAM_NOINLINE __declspec(nothrow)   // FITTED opt-in (fableS14, codegen-recipes item 203): NetStream.h's ReadInt / WriteByte / ReadByte are inline candidates of this TU (c2 decides per site in Serialize 0x42b060); `nothrow' (no code) and not nothing keeps the two ??_E thunk batches in sh3.exe's order (a pointer tie)
#include "PageBarracks.h"
bool g_547080 = false; int g_547084 = 0; static bool s_547088 = false;   // 0x547088  crew sorted by watch (file static: the original's stores are not ordered against member loads; ext.h's extern g_547088 is unused); 0x547080 / 0x547084 (no user known) in front of it: the object's .bss in address order (FITTED zero initialisers, see the end of the file)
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
#include "../../Stability/Stability.h"   // (in front of #line 26: no line moves)
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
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
#line 26
// Members of the not yet laid out parts of the page (offset access, same code as a member).
#define PB_AT(T, off) (*(T*)((char*)this + (off)))
// Career fields not in the shared CCareer layout (offset access).
#define PB_CAREER(T, off) (*(T*)((char*)CareerB() + (off)))

// SH3A-48 (B, FixBarracksDisplay): the portrait control m_1160 (77 frames) holds pool candidates at
// frame = face and officers at face + 32, so pool faces 32..51 and officer faces 0..19 shared frames
// (wrong portrait) and officer faces 45..51 fell past frame 76 (blank).  Both load the same picture
// (ofaces/<face>.tga), so with the fix the officers use frame = face too.
#define PB_OFFICER_FACE_FRAME(face) (STAB_FIX(FixBarracksDisplay) ? (face) : (face) + 32)

// SH3A-47: the pool list views scroll an origin m_1330[list] of up to n - 3 and touch 12 (PoolPageUp:
// 21) rows from it.  (B, FixPoolListBounds) the officer icons m_614[32] end at 31: indices 32.. are
// m_694[0..] (the grade badges), whose state / frame / position the views changed.  (A, StabOn) the
// record reads of the hidden rows past list B ran past e[120] (into the next pool, or past g_CrewPools
// for pool 1); they stay in the array (the values only feed hidden controls).
#define PB_POOL_ICON_OK(j) (!STAB_FIX(FixPoolListBounds) || (j) < 32)
#define PB_POOL_REC(i) STAB_SEL(StabClamp((i), 0, 120), (i))

// SH3A-54 (B, FixMedalHitPoints): the hit point bonus of the two medals the award adds to m_a0
// (Message: k == 1 -> list[5] == 1, +0x1d9934; k == 4 -> list[10] == 6, +0x1d9930), recomputed from
// the medals held, so nothing new is stored (crew-file format unchanged).
inline float MedalHpBonus(const SCrewRec& r)
{
    float b = 0.0f;
    if (r.list[5] == 1)
        b += PB_CAREER(float, 0x1d9934);
    if (r.list[10] == 6)
        b += PB_CAREER(float, 0x1d9930);
    return b;
}
// The full hit points of a man: the grade's value (g_56f244), plus his medal bonus with the fix.
#define PB_FULL_HP(r) (g_56f244[(r).grade] + (STAB_FIX(FixMedalHitPoints) ? MedalHpBonus(r) : 0.0f))
// A wounded man is fit again at his full value: `==' in the original (never for non-integer values).
#define PB_HEALED(r) (STAB_FIX(FixMedalHitPoints) ? (r).m_a0 >= PB_FULL_HP(r) : (r).m_a0 == g_56f244[(r).grade])

inline SCrewRec& CrewRef(int i) { return g_Crew[i]; }
inline SCrewRec* CrewPtr(int i) { return &g_Crew[i]; }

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

// Crew name tables of the career (0x7fb4 bytes, by value): n first names, the surname count
// per first name, and the face count at +0x77dc.  Layout between them unknown.  (names invented)
struct SCrewNameTable {
    int n;                      // +0x00
    int nLast[64];              // +0x04  per first name (size unknown)
    char _pad_104[0x77dc - 0x104];
    int nFaces;                 // +0x77dc
    char _pad_77e0[0x7fb4 - 0x77e0];
};
// A pool of unused (first, last) name pairs (0x3cc bytes; career +0x1cc294 / +0x1cc660).
struct SCrewNamePool {
    int first[121];             // +0x000
    int last[121];              // +0x1e4
    int n;                      // +0x3c8
};

// An animated crew figure of the barracks scene (0x5c bytes; the ctor's tables).  Names unknown.
// +0x3c..+0x58 are the crew member's name/face attributes (PickCrewName's outputs).
struct SBarracksFigure {
    int m_0;                    // +0x00  surname (g_CrewSurnames*)
    int m_4;                    // +0x04  first name (g_CrewFirstNames)
    int m_8;                    // +0x08  grade (g_56f244 index)
    int m_c;
    float m_10;                 // +0x10  morale
    float m_14;                 // +0x14  fatigue
    int m_18;                   // +0x18  m_18..m_20: specialisations (m_24 of them)
    int m_1c;                   // +0x1c
    int m_20;
    int m_24;                   // +0x24
    int m_28;
    int m_2c;                   // +0x2c
    float m_30;                 // +0x30
    float m_34;                 // +0x34  renown
    int m_38;                   // +0x38  experience
    int m_3c;                   // +0x3c  name table first
    int m_40;                   // +0x40  name table last
    int m_44;                   // +0x44
    int m_48;                   // +0x48  face
    bool m_4c;                  // +0x4c
    int m_50;                   // +0x50
    int m_54;                   // +0x54
    int m_58;                   // +0x58
};

// Appends a (first, last) pair to a name list.  (name invented)
inline void AddUsedName(SCrewNamePool* p, int first, int last)
{
    p->first[p->n] = first;
    p->last[p->n] = last;
    p->n++;
}

// The crew name table of the career (+0x1bc32c).
inline SCrewNameTable* CrewNameTable() { return (SCrewNameTable*)((char*)CareerB() + 0x1bc32c); }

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
        sprintf(r->name, "%s %s", first[g->m_4], last[g->m_0]);
        if (type == 2) {
            r->m_34 = 0;
            for (int k = 0; k < g->m_3c; k++)
                r->m_34 += CrewNameTable()->nLast[k] * CrewNameTable()->nFaces * 2;
            r->m_34 += (g->m_4c != 0) + (CrewNameTable()->nFaces * g->m_40 + g->m_48) * 2;
            AddUsedName((SCrewNamePool*)((char*)c + 0x1cc294), g->m_3c, g->m_40);
        } else {
            AddUsedName((SCrewNamePool*)((char*)c + 0x1cc660), g->m_3c, g->m_40);
        }
        r->m_44 = type;
        r->grade = g->m_8;
        r->head = g->m_3c;
        r->face = g->m_40;
        r->m_b8 = g->m_44;
        r->extra = g->m_48;
        r->dressed = g->m_4c;
        r->m_c4 = g->m_50;
        r->m_c8 = g->m_54;
        r->m_cc = g->m_58;
        r->m_3c = g->m_34;
        r->m_40 = g->m_2c;
        r->m_50 = g->m_10;
        r->m_54 = g->m_14;
        r->kind = 0;
        r->m_a0 = g->m_30;
        r->m_exp = (float)g->m_38;
        *(int*)&r->m_64 = g->m_8;
        if (type == 0) {
            r->count = 0;
            r->list[3] = -1;
        } else {
            r->count = g->m_24;
            for (int k = 0; k < g->m_24; k++)
                r->list[k] = (&g->m_18)[k];
            if (type == 2)
                r->list[3] = g->m_28;
            else
                r->list[3] = -1;
        }
        for (int k = 4; k < 13; k++)
            r->list[k] = -1;
    }
}
#undef r

// Fills the pool with every (first, last) pair of the table.  (name invented)
// FUNCTION: SH3 0x00412ae0
void FillNamePool(SCrewNameTable t, SCrewNamePool* pool)
{
    memset(pool, 0xff, sizeof(SCrewNamePool));
    pool->n = 0;
    for (int i = 0; i < t.n; i++) {
        for (int j = 0; j < t.nLast[i]; j++) {
            STAB_RET(pool->n >= 121)   // A3-G1-18 (A): the pool has 121 pairs, the head tables allow 200
            pool->first[pool->n] = i;
            pool->last[pool->n] = j;
            pool->n++;
        }
    }
}

// Removes the pairs of `used` from the pool (marks them -1).  (name invented)
// FUNCTION: SH3 0x00412b60
void RemoveUsedNames(SCrewNamePool used, SCrewNamePool* pool)
{
    for (int i = 0; i < used.n; i++) {
        for (int j = 0; j < pool->n; j++) {
            if (pool->first[j] == used.first[i] && pool->last[j] == used.last[i]) {
                pool->first[j] = -1;
                pool->last[j] = -1;
            }
        }
    }
}

// Builds the pool of free names for the crew (mode 0) or the recruits (mode 1, 2): all pairs
// minus the ones in use on board and in the career's used-name lists.  (name invented)
// FUNCTION: SH3 0x00412bd0 (pb20, helper hP: FillNamePool called per mode arm, the career read in each RemoveUsedNames arm (cl hoists their shared call prefix as sh3.exe), `n = 0` before the memset)
void BuildNamePool(SCrewNamePool* out, int mode)
{
    SCrewNamePool pool;
    if (mode == 0) FillNamePool(PB_CAREER(SCrewNameTable, 0x1bc32c), &pool);   // pb20 (helper hP): a call per arm, the career read per arm below
    else FillNamePool(PB_CAREER(SCrewNameTable, 0x1c42e0), &pool);
    for (int i = mode != 0 ? 13 : 0; i < (mode != 0 ? 121 : 13); i++) {
        SCrewRec* r = &g_Crew[i];
        if (r->id != -1 || r->kind == 2) {
            for (int k = 0; k < pool.n; k++) {
                if (pool.first[k] == r->head && pool.last[k] == r->face) {
                    pool.first[k] = -1;
                    pool.last[k] = -1;
                }
            }
        }
    }

    if (mode == 0) { CCareer* c = CareerB();
        RemoveUsedNames(*(SCrewNamePool*)((char*)c + 0x1cc294), &pool);
        ((SCrewNamePool*)((char*)c + 0x1cc294))->n = 0;
    } else { CCareer* c = CareerB();
        RemoveUsedNames(*(SCrewNamePool*)((char*)c + 0x1cc660), &pool);
        if (mode == 2)
            ((SCrewNamePool*)((char*)c + 0x1cc660))->n = 0;
    }
    int n = 0;
    memset(out, 0xff, sizeof(SCrewNamePool));
    for (int k = 0; k < pool.n; k++) {
        if (pool.first[k] != -1 && pool.last[k] != -1) {
            out->first[n] = pool.first[k];
            out->last[n] = pool.last[k];
            n++;
        }
    }
    out->n = n;
}
// Where a crew member (career crew record idx + 13) would be listed in the recruit pool: the
// first pool entry (list A for petty officers when `pool`, else list B for seamen) ranked below
// it (lower grade, or same grade and no more renown); -1 when it goes to the end.
inline CPageNetObject::CPageNetObject() : MsgNet::CMessage(true) {}   CPageBarracks::~CPageBarracks() {}   // FITTED (TU map, eighteenth pass): defined here, sh3.exe compiles the CPageNetObject vftable (and its in-class virtuals 0x412d80-0x412dc0) after BuildNamePool; pb20: the destructor (0x412e00) out of class here, after InstantSave as in sh3.exe (PAGEBARRACKS_DTOR, line 4)
// FUNCTION: SH3 0x00412e60
int CPageBarracks::FindCareerCrew(int idx, bool pool)
{
    SCrewRec* c = &g_Crew[idx + 13];
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int i = 0;
    if (pool) {
        for (i = 0; i < p->nA; i++) {
            SCrewRec* e = &p->e[32 + i];
            if (e->grade < c->grade)
                return i;
            if (e->grade == c->grade && e->m_3c <= c->m_3c)
                return i;
        }
    } else {
        for (i = 0; i < p->nB; i++) {
            SCrewRec* e = &p->e[62 + i];
            if (e->grade < c->grade)
                return i;
            if (e->grade == c->grade && e->m_3c <= c->m_3c)
                return i;
        }
    }
    return -1;
}

// Sets the range of the pool scroll slider (m_730) for a list of b entries (three visible).
// FUNCTION: SH3 0x00412f20
void CPageBarracks::UpdateRank(int a, int b)
{
    if (a < 6)
        m_730->m_100 = b - 3;
    else
        m_730->m_100 = b - a / 2 - 3;
    m_730->m_104 = b - 3;
    m_750 = b - 3;
    m_730->m_100 = m_730->m_104 - m_730->m_100;
    m_734->m_focusable = 1;
    m_738->m_focusable = 1;
    m_730->m_focusable = 1;
}

// Shows or hides the controls (check box, frame, label, skill bar) of the bridge category 0,
// the flak category 10 and, on boats with a deck gun (campaign modes 1 and 2), the deck gun
// category 9 (the deck stations; see RebalanceAll for the crew they lose on diving).
// FUNCTION: SH3 0x00412fc0
void CPageBarracks::ShowOfficerButtons(bool on)
{
    m_20ac[0]->m_state = 0;
    m_1404[0]->m_state = 0;
    m_2628[0]->m_state = 0;
    m_1300[0]->m_state = 0;
    m_20ac[9]->m_state = 0;
    m_1404[9]->m_state = 0;
    m_2628[9]->m_state = 0;
    m_1300[9]->m_state = 0;
    m_20ac[10]->m_state = 0;
    m_1404[10]->m_state = 0;
    m_2628[10]->m_state = 0;
    m_1300[10]->m_state = 0;
    int k;
    if (g_CampaignMode == 0 || g_CampaignMode == 3)
        k = 0;
    else
        k = 9;
    m_1300[0]->m_state = m_2628[0]->m_state = m_1404[0]->m_state = m_20ac[0]->m_state = on ? 1 : 0;
    if (on)
        m_20ac[0]->m_focusable = 1;
    m_1300[k]->m_state = m_2628[k]->m_state = m_1404[k]->m_state = m_20ac[k]->m_state = on ? 1 : 0;
    if (on)
        m_20ac[k]->m_focusable = 1;
    m_1300[10]->m_state = m_2628[10]->m_state = m_1404[10]->m_state = m_20ac[10]->m_state = on ? 1 : 0;
    if (on)
        m_20ac[10]->m_focusable = 1;
    m_1d38[0]->m_state = on ? 1 : 0;
}

// Lays out the crew slot icons from..to of a category (row at x, y; 19 pixels apart) and
// stores their positions in m_1734/m_1a34.  (name invented)
// FUNCTION: SH3 0x004131e0
void CPageBarracks::PlaceCrewSlots(int cat, int from, int to, float x, float y, int base, int scale, bool flag)
{
    for (int j = from; j < to; j++) {
        float px = (float)((j - from) * 19) + x;
        m_1734[cat][j] = px + 7.0f;
        m_1f0c[g_CampaignMode * 13] = 40.0f;
        if (flag)
            m_1734[cat][j] = m_1f0c[g_CampaignMode * 13] + m_1734[cat][j];
        if (cat == 1) {
            if (g_CampaignMode != 2) m_1734[1][j] -= 1.0f; else m_1734[1][j] = px; }
        m_1a34[cat][j] = from == 0 ? y - 8.0f : y - 5.0f;
        if (cat == 2 || cat == 0 || cat == 11) {
            m_1a34[cat][j] = y - 5.0f;
            if (cat == 11 && g_CampaignMode == 3)
                m_1734[11][j] -= 30.0f;
        }
        m_2468[base + j]->MoveTo(m_1734[cat][j] + 8.0f,
                                 m_1a34[cat][j] - 1.0f / (float)scale * m_1674[cat + g_CampaignMode * 12] + 22.0f, 16.0f, 16.0f, 0.0f);
        m_2108[base + j]->MoveTo(m_1734[cat][j], m_1a34[cat][j], 16.0f, 40.0f, 0.0f);
        m_22b8[base + j]->MoveTo(m_1734[cat][j] + 16.0f - 5.0f, m_1a34[cat][j], 6.0f, 20.0f, 0.0f);
    }
}

// Shows the slot icons of category cat: its used range, minus the slots a boat class lacks
// (campaign modes 0 and 3 have no aft torpedo room 8 and no deck gun 9), and hides the rest
// of the category's maximum capacity cap[cat].
// FUNCTION: SH3 0x004133e0 (the cat 10 loop runs over the two slots after cap[10]: the bound is (first + cap[10]) + 2; TU map, eighth pass)
void CPageBarracks::ShowCategorySlots(int cat)
{
    int cap[12] = { 4, 2, 3, 10, 10, 14, 16, 16, 8, 3, 4, 12 };
    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
        m_2108[i - 13]->m_state = 1;
    if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (cat == 8 || cat == 9)) {

        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].first + (cat == 8 ? 8 : 3); i++) {
            m_2108[i - 13]->m_state = 0;
            m_2468[i - 13]->m_state = 0;
            m_22b8[i - 13]->m_state = 0;
        }
    }
    int c = cap[cat];
    for (i = g_CrewRanges[cat].last; i < g_CrewRanges[cat].first + c; i++) {
        m_2468[i - 13]->m_state = 0;
        m_2108[i - 13]->m_state = 0;
        m_22b8[i - 13]->m_state = 0;
    }
    if (cat == 10) {
        for (i = g_CrewRanges[10].first + cap[10]; i < g_CrewRanges[10].first + cap[10] + 2; i++) {
            m_2468[i - 13]->m_state = 0;
            m_2108[i - 13]->m_state = 0;
            m_22b8[i - 13]->m_state = 0;
        }
    }
}

// Loads the small face pictures (ofaces/<face>_0.tga, seven frames) of the officer candidates
// in the selected recruit pool; m_89c[] keeps their face index.
// FUNCTION: SH3 0x004135a0
void CPageBarracks::LoadPoolFaces()
{
    char buf[256];
    int n = g_CrewPools[g_CrewPoolSel].m_0;
    int i;
    for (i = 0; i < n; i++) {
        m_614[i]->m_state = n < 12;
        m_89c[i] = g_CrewPools[g_CrewPoolSel].e[i].m_34;
        for (int j = 0; j < 7; j++) {
            sprintf(buf, "DATA/Menu/Data/ofaces/%s_0.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_89c[i], 0, 51), m_89c[i])]);   // SH3A-46: a face index from the crew file outside g_OfficerFaces[52]
            m_614[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, j * 0.125f, 0.0f, 0.125f, 0.625f);
        }
        m_614[i]->m_current = 0;
    }
    for (i = n; i < 32; i++)
        m_614[i]->m_state = 0;
    m_134c = n;
    m_1348 = g_5fcdfc;
}

// Loads the large face pictures (ofaces/<face>.tga) into the portrait control m_1160: frames
// 0..31 for the pool's officer candidates, 32 + face for the 13 officers on board.
// FUNCTION: SH3 0x00413710
void CPageBarracks::LoadOfficerFaces()
{
    char buf[256];
    int n = g_CrewPools[g_CrewPoolSel].m_0;
    int i;
    for (i = 0; i < n; i++) {
        sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_89c[i], 0, 51), m_89c[i])]);   // SH3A-46
        m_1160->SetBitmapChecked(m_89c[i], buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);
    }
    for (i = 0; i < 13; i++) {
        m_91c[i] = g_Crew[i].m_34;
        sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_91c[i], 0, 51), m_91c[i])]);   // SH3A-46 (empty posts keep their last Index)
        m_1160->SetBitmapChecked(PB_OFFICER_FACE_FRAME(m_91c[i]), buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);   // SH3A-48
    }
}

// Resets the frames of the 12 visible pool list entries and hides the unused ones.
// FUNCTION: SH3 0x00413800
void CPageBarracks::ResetPoolList()
{
    int nA = g_CrewPools[g_CrewPoolSel].nA;
    int n = g_CrewPools[g_CrewPoolSel].m_0;
    m_95c[0]->m_current = 0;
    int i;
    for (i = 1; i < nA; i++) {
        if (i >= 12)
            break;
        m_95c[i]->m_current = 0;
    }
    for (i = n; i < 12; i++) {
        m_95c[i]->m_state = 0;
        m_9dc[i]->m_state = 0;
        m_a0c[i]->m_state = 0;
    }
}

static __forceinline int PbSel(bool b, int x, int y) { if (b) return x; return y; } // FITTED: unroll suppression (ltcg.md), stands for an unknown inline; TU map
// Lays out the conning-tower picture of the barracks from conning_barracks_<boat>.cfg: the
// emblem, the tower, the installed guns (M01..S03) and the radar / radar warning receiver.
// (name from the declaration; same file and layout code as CPageShell::LoadLayout)
// FUNCTION: SH3 0x00413890 (the file name is 100 bytes and the RWR block reads into its own 256-byte buffer (the original's slot at +0x344; FITTED name buf2); key[10]: slots are laid out by reference density, 37/10 > k's 14/4)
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
    sprintf(file, "data/menu/cfg/game/conning_barracks_%d.cfg", CareerB()->m_boatType);
    cfg->CreateIniData(file);
    sprintf(section, "CT");
    sprintf(key, "PozEmblem");
    char* str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g", &x, &y);
    PB_AT(MenuItem*, 0x265c)->MoveTo(x, y, 10.0f, 10.0f, 0);
    PB_AT(MenuItem*, 0x265c)->Free();
    PB_AT(MenuItem*, 0x265c)->Alloc(1);
    if (strcmp(CareerB()->m_e0[0], "NULL"))
        PB_AT(MenuControl*, 0x265c)->SetBitmapChecked(0, CareerB()->m_e0[0], 0x40, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
    sprintf(key, "Pos");
    str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    PB_AT(MenuItem*, 0x2810)->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    PB_AT(MenuItem*, 0x2810)->Free();
    PB_AT(MenuItem*, 0x2810)->Alloc(1);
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
        PB_AT(MenuControl*, 0x2810)->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    int i, k;
    for (i = 0; i < 3; i++)
        CareerB()->m_1da481[i] = true;
    char names[7][5] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
    int j, n, v;
    for (k = 1; k < 7; k++) {
        (&PB_AT(MenuItem*, 0x2810))[k]->m_state = 0;
        if (CareerB()->m_boatType == 12)
            continue;
        sprintf(section, names[k]);
        sprintf(key, "Nb");
        n = cfg->GetPrivateProfileInt(section, key, PbSel(true, -1, 0));
        for (j = 0; j < n; j++) {
            sprintf(key, "GunIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if ((v = cfg->GetPrivateProfileInt(section, key, -1)) != CareerB()->m_equip[k])
                continue;
            // gpos/guv are shared with the two radar blocks below (one frame object each in
            // sh3.exe); the CT emblem (x, y), Pos and Mat reads have their own.
            (&PB_AT(MenuItem*, 0x2810))[k]->m_state = 1;
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            (&PB_AT(MenuItem*, 0x2810))[k]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            (&PB_AT(MenuItem*, 0x2810))[k]->Free();
            (&PB_AT(MenuItem*, 0x2810))[k]->Alloc(1);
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
                (&PB_AT(MenuControl*, 0x2810))[k]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            }
            switch (k) {
            case 3:
            case 5:
                CareerB()->m_1da481[1] = false;
                break;
            case 4:
                CareerB()->m_1da481[2] = false;
                break;
            case 2:
            case 6:
                CareerB()->m_1da481[0] = false;
                break;
            }
        }
    }
    // i/k (the loop counters above) receive the radar operator's compartment and slot
    PB_AT(MenuItem*, 0x2840)->m_state = 0;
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
            PB_AT(MenuItem*, 0x2840)->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            PB_AT(MenuItem*, 0x2840)->Free();
            PB_AT(MenuItem*, 0x2840)->Alloc(1);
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
            PB_AT(MenuControl*, 0x2840)->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            PB_AT(MenuItem*, 0x2840)->m_state = 1;
        }
    }
    PB_AT(MenuItem*, 0x2844)->m_state = 0;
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
            PB_AT(MenuItem*, 0x2844)->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            PB_AT(MenuItem*, 0x2844)->Free();
            PB_AT(MenuItem*, 0x2844)->Alloc(1);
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
            PB_AT(MenuControl*, 0x2844)->SetBitmapChecked(0, buf2, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            PB_AT(MenuItem*, 0x2844)->m_state = 1;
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
// STUB: SH3 0x00414450 (logic verified; pb14: the 759 and 924 loops, the gun-loop n and the 817/845 cnt are their own variables (the original frame has separate homes for them; FITTED placement), 5730 -> 2749; frame 0x66c as in the original with per-block pos/uv/comp objects, key[16], section[32]; pb15: the 666/930 n and the snorkel and sensor-loop slot are block variables (frame_map: every 4-byte slot group as in the original), 2749 -> 2237; pb17: file2 declared 99 bytes (FITTED size: the 100-byte slot tie goes to the denser buffer, item 69) puts file/file2 at the original offsets; left: the cnt/id pair, the snorkel slot and one CLK temp in other groups, the 792 loop i, register allocation)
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
    // the original frame has one object per block (TU map, tenth pass); key/section sizes from the frame
    char* str;
    int i, j, m, n, cnt, v;
    sprintf(file, "data/menu/cfg/game/damage_%d.cfg", g_CampaignMode);
    dmg->CreateIniData(file);
    CIniFile ctIni;
    CIniFile* ct = &ctIni;
    sprintf(file2, "data/menu/cfg/game/conning_barracks_%d.cfg", CareerB()->m_boatType);
    ct->CreateIniData(file2);

    // compartment pictures shown from the conning tower file
    int ids[3] = { 0, 9, 10 };
    for (i = 0; i < 3; i++) { float pos[4];
        int id = ids[i];
        sprintf(section, "ID%d", id);
        sprintf(key, "Pos");
        str = ct->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2714[id]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_2714[id]->Free();
        m_2714[id]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            ct->GetPrivateProfileString(section, key, "", buf2, 0xff);
            sprintf(key, "Crop %d", m);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_2714[id]->SetBitmapChecked(m, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
        sprintf(section, "ICON%d", id);
        sprintf(key, "Pos");
        str = ct->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2760[ids[i]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_2760[id]->Free();
        m_2760[id]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            ct->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_2760[id]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }

    // the conning tower subsystems (SUBS0..3) and the guns (SUBS24, 26..28)
    m_2664[0]->m_state = 0;
    m_2664[1]->m_state = 0;
    m_2664[2]->m_state = 0;
    int subs[8] = { 0, 1, 2, 3, 0x18, 0x1a, 0x1b, 0x1c };
    m_2664[3]->m_state = 0;
    for (i = 0; i < 4; i++) {
        int id = subs[i];
        sprintf(section, "SUBS%d", id);
        if (i != 3) { float pos[4];
            sprintf(key, "Pos");
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_2664[id]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            cnt = ct->GetPrivateProfileInt(section, "Materials", -1);
            m_2664[id]->Free();
            m_2664[id]->Alloc(cnt);
            m_2664[id]->m_state = 1;
            for (m = 0; m < cnt; m++) { float uv[4];
                sprintf(key, "Mat %d", m);
                ct->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop %d", m);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_2664[id])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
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
                m_2664[3]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
                m_2664[3]->Free();
                m_2664[3]->Alloc(1);
                sprintf(key, "Mat%d %d", j, 0);
                ct->GetPrivateProfileString(section, key, "", buf2, 0xff);
                sprintf(key, "Crop%d %d", j, 0);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_2664[3])->SetBitmapChecked(0, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
                m_2664[3]->m_state = 1;
            }
        }
    }
    // radar warning receiver (SUBS40)
    m_2664[0x28]->m_state = 0;
    sprintf(section, "SUBS%d", 0x28);
    n = ct->GetPrivateProfileInt(section, "Nb", -1);
    for (j = 0; j < n; j++) {
        sprintf(key, "NameIdx%d", j);
        if (ct->EntryExists(section, key)
            && (v = ct->GetPrivateProfileInt(section, key, -1)) == CareerB()->m_upgrades[5]) { float pos[4]; float uv[4];
            sprintf(key, "Pos%d", j);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_2664[0x28]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            cnt = ct->GetPrivateProfileInt(section, "Materials", -1);
            m_2664[0x28]->Free();
            m_2664[0x28]->Alloc(cnt);
            sprintf(key, "Mat%d 0", j);
            ct->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop%d 0", j);
            str = ct->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            ((MenuControl*)m_2664[0x28])->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            if (STAB_FIX(FixBarracksDisplay))   // SH3A-48: shown only for the fitted equipment
                m_2664[0x28]->m_state = 1;
        }
        if (!STAB_FIX(FixBarracksDisplay))   // SH3A-48 (B, FixBarracksDisplay): was shown whenever the file lists any entry
        m_2664[0x28]->m_state = 1;
    }
    // installed guns; an empty mount (-100) takes the next of the extra mounts
    CCareer* c = CareerB();
    int gun[4];
    gun[0] = c->m_guns[0];
    gun[1] = c->m_guns[1];
    gun[2] = c->m_guns[2];
    gun[3] = c->m_guns[3];
    int extra = 0;
    if (STAB_FIX(FixBarracksDisplay)) {
        // SH3A-48 (B, FixBarracksDisplay): with the deck gun and both flak mounts empty the indices ran to
        // m_guns[6] / [7] (past the six mounts: padding, a stray gun picture); no extra mount left = none
        for (int g = 0; g < 4; g++)
            if (gun[g] == -100)
                gun[g] = 4 + extra < 6 ? c->m_guns[4 + extra++] : -100;
    } else {
    if (c->m_guns[0] == -100)
        gun[0] = c->m_guns[4 + extra++];
    if (c->m_guns[1] == -100)
        gun[1] = c->m_guns[4 + extra++];
    if (c->m_guns[2] == -100)
        gun[2] = c->m_guns[4 + extra++];
    if (gun[3] == -100)
        gun[3] = c->m_guns[4 + extra];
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
            m_2664[subs[i + 4]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            sprintf(key, "Materials%d", j);
            cnt = ct->GetPrivateProfileInt(section, key, -1);
            m_2664[id]->Free();
            m_2664[id]->Alloc(cnt);
            for (m = 0; m < cnt; m++) { float uv[4];
                sprintf(key, "Mat%d %d", j, m);
                ct->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop%d %d", j, m);
                str = ct->GetPrivateProfileStringPtr(section, key, "");
                PB_READ_UV(str, uv);
                ((MenuControl*)m_2664[id])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            }
        }
    }

    // compartments 1..8 and their icons from the damage file
    for (int i = 1; i < 9; i++) { float pos[4];
        sprintf(section, "ID%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2714[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_2714[i]->Free();
        m_2714[i]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_2714[i]->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
        sprintf(section, "ICON%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2760[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_2760[i]->Free();
        m_2760[i]->Alloc(0xb);
        for (m = 0; m < 0xb; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf2, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            m_2760[i]->SetBitmapChecked(m, buf2, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }
    // flooding pictures FL0..7 (m_2714[11..18])
    for (i = 0; i < 8; i++) { float pos[4]; float uv[4];
        sprintf(section, "FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2714[11 + i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_2714[11 + i]->Free();
        m_2714[11 + i]->Alloc(1);
        sprintf(key, "Mat %d", 0);
        dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", 0);
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        PB_READ_UV(str, uv);
        m_2714[11 + i]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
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
        m_2664[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        int cnt = dmg->GetPrivateProfileInt(section, "Materials", -1);
        m_2664[i]->Free();
        m_2664[i]->Alloc(cnt);
        for (m = 0; m < cnt; m++) { float uv[4];
            sprintf(key, "Mat %d", m);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop %d", m);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            ((MenuControl*)m_2664[i])->SetBitmapChecked(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }
    // upgradeable subsystems: picture chosen by the installed upgrade
    {
        int sub[5] = { 4, 0x2b, 0x29, 6, 0x2a };
        int upg[5] = { 2, 2, 3, 4, 6 };
        for (i = 0; i < 5; i++) {
            m_2664[sub[i]]->m_state = 0;
            sprintf(section, "SUBS%d", sub[i]);
            n = dmg->GetPrivateProfileInt(section, "Nb", -1);
            for (j = 0; j < n; j++) {
                sprintf(key, "NameIdx%d", j);
                if (dmg->EntryExists(section, key)
                    && (v = dmg->GetPrivateProfileInt(section, key, -1)) == CareerB()->m_upgrades[upg[i]]) { float pos[4]; float uv[4];
                    sprintf(key, "Pos%d", j);
                    str = dmg->GetPrivateProfileStringPtr(section, key, "");
                    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
                    m_2664[sub[i]]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
                    int cnt = dmg->GetPrivateProfileInt(section, "Materials", -1);
                    m_2664[sub[i]]->Free();
                    m_2664[sub[i]]->Alloc(cnt);
                    sprintf(key, "Mat%d 0", j);
                    dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
                    sprintf(key, "Crop%d 0", j);
                    str = dmg->GetPrivateProfileStringPtr(section, key, "");
                    PB_READ_UV(str, uv);
                    ((MenuControl*)m_2664[sub[i]])->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
                    if (STAB_FIX(FixBarracksDisplay))   // SH3A-48: shown only for the fitted equipment
                        m_2664[sub[i]]->m_state = 1;
                }
                if (!STAB_FIX(FixBarracksDisplay))   // SH3A-48 (B, FixBarracksDisplay): was shown whenever the file lists any entry (hydrophone, sonar, radar, decoy on boats without them)
                m_2664[sub[i]]->m_state = 1;
            }
        }
    }
    // damage / flooding click areas and icons
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "CLK_DAM%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2890[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "ICON_DAM%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2a40[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "CLK_FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2a60[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    for (i = 0; i < 8; i++) { float pos[4];
        sprintf(section, "ICON_FL%d", i);
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_2c10[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    }
    // compartments 8 and 9 exist only outside campaign modes 0 and 3
    if (g_CampaignMode == 0 || g_CampaignMode == 3) {
        m_2714[9]->m_state = 0;
        m_2760[9]->m_state = 0;
        m_2714[8]->m_state = 0;
        m_2760[8]->m_state = 0;
    } else {
        m_2714[9]->m_state = 1;
        m_2760[9]->m_state = 1;
        m_2714[8]->m_state = 1;
        m_2760[8]->m_state = 1;
    }
    // snorkel
    int comp; { int slot;
    PB_AT(MenuItem*, 0x282c)->m_state = 0;
    FindCrewSlotForQual(&comp, &slot, 0x19);
    if (comp != -1 && slot != -1 && CareerB()->m_upgrades[7] != -1) { float pos[4]; float uv[4];
        sprintf(section, "Snorkel");
        sprintf(key, "Pos");
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        PB_AT(MenuItem*, 0x282c)->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        PB_AT(MenuItem*, 0x282c)->Free();
        PB_AT(MenuItem*, 0x282c)->Alloc(1);
        sprintf(key, "Mat %d", 0);
        dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", 0);
        str = dmg->GetPrivateProfileStringPtr(section, key, "");
        PB_READ_UV(str, uv);
        PB_AT(MenuControl*, 0x282c)->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        PB_AT(MenuItem*, 0x282c)->m_state = 1;
    } }
    // sensor / decoy pictures (m_2830[5]), shown when a crew member can operate them
    char names[5][30] = { "Hydrophone", "Hydrophone_Rec", "SONAR", "Radar", "Decoy_Launcher" };
    int sub[5] = { 4, 0x2b, 0x29, 6, 0x2a };
    int upg[5] = { 2, 2, 3, 4, 6 };
    for (int i = 0; i < 5; i++) { int comp, slot;
        (&PB_AT(MenuItem*, 0x2830))[i]->m_state = 0;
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
            (&PB_AT(MenuItem*, 0x2830))[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            (&PB_AT(MenuItem*, 0x2830))[i]->Free();
            (&PB_AT(MenuItem*, 0x2830))[i]->Alloc(1);
            sprintf(key, "Mat%d 0", j);
            dmg->GetPrivateProfileString(section, key, "", buf, 0xff);
            sprintf(key, "Crop%d 0", j);
            str = dmg->GetPrivateProfileStringPtr(section, key, "");
            PB_READ_UV(str, uv);
            (&PB_AT(MenuControl*, 0x2830))[i]->SetBitmapChecked(0, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            (&PB_AT(MenuItem*, 0x2830))[i]->m_state = 1;
        }
    }
}

// Lays out the controls of the crew view relative to (x, y).  (name from the declaration)
// FUNCTION: SH3 0x00416750
void CPageBarracks::SetPoolOrigin(float x, float y)
{
    PB_AT(MenuItem*, 0x2618)->MoveTo(x + 49.0f, y - 85.0f, 64.0f, 64.0f, 0.0f);
    float pos[6][2] = {
        { x + 250.0f, y - 99.0f }, { -1.0f, -1.0f }, { x + 190.0f, y - 108.0f },
        { x, y - 77.0f }, { x + 313.0f, y - 185.0f }, { x, y - 180.0f }
    };
    int i;
    for (i = 0; i < 6; i++)
        PB_AT(MenuItem*, 0x10f0 + i * 4)->MoveTo(pos[i][0], pos[i][1], 150.0f, 20.0f, 0.0f);
    for (i = 0; i < 3; i++) {
        PB_AT(MenuItem*, 0x1108 + i * 4)->MoveTo(x + 273.0f, y - 125.0f - (float)(i * 20), 180.0f, 20.0f, 0.0f);
        PB_AT(MenuItem*, 0x1114 + i * 4)->MoveTo(x + 250.0f, y - 121.0f - (float)(i * 20), 22.0f, 22.0f, 0.0f);
    }
    float x2 = x + 129.0f;
    PB_AT(MenuItem*, 0x3dc)->MoveTo(x2, y - 99.0f, 180.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x3e0)->MoveTo(x2, y - 124.0f, 180.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x3e4)->MoveTo(x2, y - 151.0f, 180.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x3e8)->MoveTo(x, y - 186.0f, 180.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x3f0)->MoveTo(x2, y - 166.0f, 80.0f, 4.0f, 0.0f);
    PB_AT(MenuItem*, 0x3f4)->MoveTo(x, y - 195.0f, 210.0f, 4.0f, 0.0f);
    PB_AT(MenuItem*, 0x1168)->MoveTo(x2, y - 115.0f, 80.0f, 4.0f, 0.0f);
    PB_AT(MenuItem*, 0x116c)->MoveTo(x2, y - 139.0f, 80.0f, 4.0f, 0.0f);
    float yb = y - 49.0f;
    for (i = 0; i < 9; i++) {
        PB_AT(float, 0x854 + i * 4) = (float)((i + 2) * 32) + x + 220.0f;
        PB_AT(float, 0x878 + i * 4) = yb;
        if (i == 4 || i == 5) {
            PB_AT(float, 0x854 + i * 4) = PB_AT(float, 0x860);
            PB_AT(float, 0x878 + i * 4) = yb;
        } else if (i == 6) {
            PB_AT(float, 0x86c) = x + 220.0f;
            PB_AT(float, 0x890) = yb - 22.0f;
        } else if (i > 6) {
            PB_AT(float, 0x854 + i * 4) = i == 8 ? x + 220.0f : x + 252.0f;
            PB_AT(float, 0x878 + i * 4) = yb;
        }
        m_1120[i]->MoveTo(PB_AT(float, 0x854 + i * 4), PB_AT(float, 0x878 + i * 4), (float)(i == 6 ? 64 : 32), 32.0f, 0.0f);
    }
    PB_AT(MenuItem*, 0x114c)->MoveTo(x, y - 37.0f, 175.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x1150)->MoveTo(x, y - 57.0f, 175.0f, 20.0f, 0.0f);
    float x3 = x + 150.0f;
    PB_AT(MenuItem*, 0x1144)->m_format = 0;
    PB_AT(MenuItem*, 0x1144)->MoveTo(x3, y - 180.0f, 50.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x1144)->m_state = 0;
    PB_AT(MenuItem*, 0x1158)->MoveTo(x3, y - 77.0f, 50.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x1158)->m_format = 0;
    PB_AT(MenuItem*, 0x1148)->MoveTo(x + 403.0f, y - 185.0f, 50.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x1148)->m_format = 0;
    PB_AT(MenuItem*, 0x115c)->MoveTo(658.0f, 95.0f, 350.0f, 20.0f, 0.0f);
    PB_AT(MenuItem*, 0x1154)->MoveTo(x + 260.0f, y - 109.0f, 154.0f, 20.0f, 0.0f);
    m_1160->MoveTo(x, y - 97.0f, 64.0f, 80.0f, 0.0f);
    float y2 = y - 143.0f;
    PB_AT(MenuItem*, 0x1164)->MoveTo(x + 68.0f, y2, 12.0f, 32.0f, 0.0f);
    PB_AT(MenuItem*, 0xa3c)->MoveTo(x, y - 96.0f, 32.0f, 128.0f, 0.0f);
    PB_AT(MenuItem*, 0xa40)->MoveTo(x + 24.0f, y2, 15.0f, 32.0f, 0.0f);
}

// Enables the pool slider for a list of a entries (scroll list b) when more than three are
// listed, else disables it.
// FUNCTION: SH3 0x00416d10
void CPageBarracks::SetSlider(int a, int b)
{
    if (a > 3) {
        UpdateRank(0, a);
        m_730->m_100 = (a - 4) / 3 - m_1330[b] / 3 + 1;
        return;
    }
    m_734->m_focusable = 0;
    m_738->m_focusable = 0;
    m_730->m_100 = 0;
    m_730->m_104 = 1;
    m_730->m_focusable = 0;
}

// Shows the pool list of a recruit group (0: crew, 1: officers, 2: petty officers) with
// the three entries from the group's scroll position.  (name from the declaration)
// FUNCTION: SH3 0x00416db0
void CPageBarracks::ShowPoolPos(int mode)
{
    int sel = g_CrewPoolSel;
    int n0 = g_CrewPools[sel].m_0;
    int nA = g_CrewPools[sel].nA;
    int nB = g_CrewPools[sel].nB;
    int i;
    int j;
    switch (mode) {
    case 0:
        for (j = 0; j < 12; j++) {
            m_95c[j]->m_state = 0;
            m_9dc[j]->m_state = 0;
            m_a0c[j]->m_state = 0;
        }
        if (m_748 != -1)
            m_95c[m_748]->m_current = 0;
        if (m_74c != -1)
            m_95c[m_74c]->m_current = 2;
        SetSlider(g_CrewPools[g_CrewPoolSel].m_0, 0);
        for (i = 0; i < 3; i++) {
            char* r = (char*)&g_CrewPools[sel] + (m_1330[0] + i) * sizeof(SCrewRec);
            sprintf(m_bc8[i], "%s`T240`%.0f", ((SCrewRec*)(r + 0xc))->name, (double)((SCrewRec*)(r + 0xc))->m_3c);
            m_5e0[i]->m_state = m_1330[0] + i < n0;
            m_5ec[i]->SetTextID(g_CrewPools[sel].e[m_1330[0] + i].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[0] + i < n0;
        }
        break;
    case 1:
        for (j = 0; j < 32; j++) {
            m_614[j]->m_state = 0;
            m_614[j]->m_current = 0;
        }
        if (m_744 != -1)
            m_614[m_744]->m_current = 0;
        SetSlider(g_CrewPools[g_CrewPoolSel].nA, 1);
        for (j = 0; j < 12; j++) {
            m_694[j]->m_state = 0;
            m_95c[j]->m_current = 0;
        }
        for (i = 0; i < 3; i++) {
            char* r = (char*)&g_CrewPools[sel] + (m_1330[1] + i) * sizeof(SCrewRec);
            sprintf(m_bc8[i], "%s`T240`%.0f", ((SCrewRec*)(r + 0x1c8c))->name, (double)((SCrewRec*)(r + 0x1c8c))->m_3c);
            m_5e0[i]->m_state = m_1330[1] + i < nA;
            m_5ec[i]->SetTextID(g_CrewPools[sel].e[32 + m_1330[1] + i].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[1] + i < nA;
        }
        break;
    case 2:
        for (j = 0; j < 32; j++) {
            m_614[j]->m_state = 0;
            m_614[j]->m_current = 0;
        }
        if (m_744 != -1)
            m_614[m_744]->m_current = 0;
        SetSlider(g_CrewPools[g_CrewPoolSel].nB, 2);
        for (j = 0; j < 12; j++) {
            m_694[j]->m_state = 0;
            m_95c[j]->m_current = 2;
        }
        for (i = 0; i < 3; i++) {
            char* r = (char*)&g_CrewPools[sel] + (m_1330[2] + i) * sizeof(SCrewRec);
            sprintf(m_bc8[i], "%s`T240`%.0f", ((SCrewRec*)(r + 0x3744))->name, (double)((SCrewRec*)(r + 0x3744))->m_3c);
            m_5e0[i]->m_state = m_1330[2] + i < nB;
            m_5ec[i]->SetTextID(g_CrewPools[sel].e[62 + m_1330[2] + i].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[2] + i < nB;
        }
        break;
    }
}

// Scrolls pool list `list` to slider position pos and redraws its 12 entries and the three
// name lines.  (name from the declaration)
// FUNCTION: SH3 0x00417210 (the grade line re-reads g_CrewPoolSel as in the original; parA5: the list-0 state store through an element pointer `it` read first, with the sum written again in the compare, computes the sum in k's register as sh3.exe)
void CPageBarracks::UpdateSlider(int n, int list, int pos)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
        return;
    }
    {
        m_734->m_focusable = 1;
        m_738->m_focusable = 1;
        m_730->m_focusable = 1;
        if (m_750 != 0) {
            int i;
            if (list == 0) {
                for (i = 0; i < 32; i++) {
                    m_614[i]->m_state = 0;
                    m_614[i]->m_current = 0;
                }
                for (i = 0; i < 12; i++)
                    m_95c[i]->m_state = 0;
            } else {
                for (i = 0; i < 12; i++)
                    m_95c[i]->m_state = 0;
                for (i = 0; i < 32; i++)
                    m_614[i]->m_state = 0;
            }
            m_1330[list] = m_750 - pos;
            int k = 0; int base[3];
            base[0] = 0;
            base[1] = 32;
            base[2] = 62;
            int b = base[list];
            for (; k < 12; k++) {
                if (list == 0 && !PB_POOL_ICON_OK(m_1330[0] + k)) {
                    // SH3A-47 (B, FixPoolListBounds): no officer icon past m_614[31] (indices 32.. are m_694[]);
                    // the grade badge of the empty row is hidden as before
                    m_694[k]->m_state = 0;
                    continue;
                }
                if (list == 0) {
                    m_614[m_1330[0] + k]->MoveTo(m_754[k], m_7d4[k], 32.0f, 40.0f, 0.0f);
                    m_614[m_1330[0] + k]->m_current = 0;
                    MenuStatBmpArray* it = m_614[m_1330[0] + k];
                    it->m_state = m_1330[0] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_bc8[i], "%s`T240`%.0f", p->e[m_1330[0] + i].name, p->e[m_1330[0] + i].m_3c);
                        m_5e0[i]->m_state = m_1330[0] + i < n;
                        m_5ec[i]->SetTextID(p->e[m_1330[0] + i].grade + 0xa0);
                        m_5ec[i]->m_state = m_1330[0] + i < n;
                    }
                } else {
                    m_95c[k]->m_state = m_1330[list] + k < n;
                    m_95c[k]->m_current = list != 1 ? 2 : 0;
                }
                m_694[k]->m_current = g_CrewPools[g_CrewPoolSel].e[PB_POOL_REC(m_1330[list] + b + k)].grade - 6;   // SH3A-47 (A)
                m_694[k]->m_state = m_1330[list] + k < n;
                if (list == 1) {
                    m_9dc[k]->m_current = p->e[32 + m_1330[1] + k].count != 0 ? p->e[32 + m_1330[1] + k].list[0] : -1;
                    m_9dc[k]->m_state = m_1330[1] + k < n ? p->e[32 + m_1330[1] + k].grade >= 3 : 0;
                    if (m_9dc[k]->m_current == -1)
                        m_9dc[k]->m_state = 0;
                    m_a0c[k]->m_current = p->e[32 + m_1330[1] + k].grade - 3;
                    m_a0c[k]->m_state = m_1330[1] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_bc8[i], "%s`T240`%.0f", p->e[32 + m_1330[1] + i].name, p->e[32 + m_1330[1] + i].m_3c);
                        m_5e0[i]->m_state = m_1330[1] + i < n;
                        m_5ec[i]->SetTextID(p->e[32 + m_1330[1] + i].grade + 0xa0);
                        m_5ec[i]->m_state = m_1330[1] + i < n;
                    }
                } else if (list == 2) {
                    // SH3A-47 (A): the hidden rows past list B read past e[120] (into the next pool or past g_CrewPools)
                    m_9dc[k]->m_current = p->e[PB_POOL_REC(62 + m_1330[2] + k)].count != 0 ? p->e[PB_POOL_REC(62 + m_1330[2] + k)].list[0] : -1;
                    m_9dc[k]->m_state = m_1330[2] + k < n ? p->e[62 + m_1330[2] + k].grade >= 3 : 0;
                    if (m_9dc[k]->m_current == -1)
                        m_9dc[k]->m_state = 0;
                    m_a0c[k]->m_current = p->e[PB_POOL_REC(62 + m_1330[2] + k)].grade + 3;
                    m_a0c[k]->m_state = m_1330[2] + k < n;
                    for (i = 0; i < 3; i++) {
                        sprintf(m_bc8[i], "%s`T240`%.0f", p->e[62 + m_1330[2] + i].name, p->e[62 + m_1330[2] + i].m_3c);
                        m_5e0[i]->m_state = m_1330[2] + i < n;
                        m_5ec[i]->SetTextID(p->e[62 + m_1330[2] + i].grade + 0xa0);
                        m_5ec[i]->m_state = m_1330[2] + i < n;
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
        m_95c[i]->m_state = m_1330[page] + i < n;
        m_95c[i]->m_current = mode;
        m_9dc[i]->m_current = p->e[PB_POOL_REC(m_1330[page] + i + base)].count != 0   // SH3A-47 (A): hidden rows past e[120]
            ? p->e[PB_POOL_REC(m_1330[page] + i + base)].list[0] : -1;
        if (STAB_SEL(m_9dc[i]->m_current, m_95c[i]->m_current) == -1)   // A3-G1-19 (A): the specialisation icon's own frame, as the siblings test
            m_9dc[i]->m_state = 0;
        else
            m_9dc[i]->m_state = m_1330[page] + i < n ? p->e[m_1330[page] + i + base].grade >= 3 : 0;
        m_a0c[i]->m_current = p->e[PB_POOL_REC(m_1330[page] + i + base)].grade + (mode == 2 ? 3 : -3);
        m_a0c[i]->m_state = m_1330[page] + i < n;
    }
}

// Scrolls a pool list down by one entry (the counterpart of PoolPageUp 0x426e20).  (name invented)
// FUNCTION: SH3 0x00417a30
void CPageBarracks::PoolPageDown(int n, int list, int base)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
        return;
    }
    m_734->m_focusable = 1;
    m_738->m_focusable = 1;
    m_730->m_focusable = 1;
    if (m_730->m_100 > 0) {
        m_730->m_100--;
        m_1330[list]++;
        int i;
        if (list == 0) {
            for (i = 0; i < 32; i++) {
                m_614[i]->m_state = 0;
                m_614[i]->m_current = 0;
            }
            for (i = 0; i < 12; i++)
                m_95c[i]->m_state = 0;
        } else {
            for (i = 0; i < 12; i++)
                m_95c[i]->m_state = 0;
            for (i = 0; i < 32; i++)
                m_614[i]->m_state = 0;
        }
        switch (list) {
        case 0:
            for (i = 0; i < 12; i++) {
                if (!PB_POOL_ICON_OK(m_1330[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_614[32..] is m_694[]
                    m_694[i]->m_state = 0;
                    continue;
                }
                m_614[m_1330[0] + i]->m_state = m_1330[0] + i < n;
                m_614[m_1330[0] + i]->MoveTo(m_754[i], m_7d4[i], 32.0f, 40.0f, 0.0f);
                m_694[i]->m_state = m_1330[0] + i < n;
                m_694[i]->m_current = p->e[m_1330[0] + i].grade - 6;
            }
            for (i = 0; i < 3; i++) {
                sprintf(m_bc8[i], "%s`T240`%.0f", p->e[m_1330[0] + i].name, p->e[m_1330[0] + i].m_3c);
                m_5e0[i]->m_state = m_1330[0] + i < n;
                m_5ec[i]->SetTextID(p->e[m_1330[0] + i].grade + 0xa0);
                m_5ec[i]->m_state = m_1330[0] + i < n;
            }
            break;
        case 1:
            ShowPoolList(n, 1, base, 0);
            for (i = 0; i < 3; i++) {
                sprintf(m_bc8[i], "%s`T240`%.0f", p->e[32 + m_1330[1] + i].name, p->e[32 + m_1330[1] + i].m_3c);
                m_5e0[i]->m_state = m_1330[1] + i < n;
                m_5ec[i]->SetTextID(p->e[32 + m_1330[1] + i].grade + 0xa0);
                m_5ec[i]->m_state = m_1330[1] + i < n;
            }
            break;
        case 2:
            ShowPoolList(n, 2, base, 2);
            for (i = 0; i < 3; i++) {
                sprintf(m_bc8[i], "%s`T240`%.0f", p->e[62 + m_1330[2] + i].name, p->e[62 + m_1330[2] + i].m_3c);
                m_5e0[i]->m_state = m_1330[2] + i < n;
                m_5ec[i]->SetTextID(p->e[62 + m_1330[2] + i].grade + 0xa0);
                m_5ec[i]->m_state = m_1330[2] + i < n;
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
    return (hi - lo) * (Random32() * 2.3283064365386963e-10) + lo;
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
// FUNCTION: SH3 0x00417f60 (pb21: crew[] declared before officers[] as GetSelection, idx + 13 written at each use so j is its own copy)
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
                if (g_Crew[j].id != -1)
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
                if (g_Crew[j].id != -1)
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
    m_614[idx]->MoveTo(m_754[idx - m_1330[0]], m_7d4[idx - m_1330[0]], 32.0f, 40.0f, 0.0f);
    m_694[idx - m_1330[0]]->m_state = 1;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    for (int i = 0; i < 3; i++) {
        sprintf(m_bc8[i], "%s`T240`%.0f", p->e[m_1330[0] + i].name, p->e[m_1330[0] + i].m_3c);
        m_5ec[i]->SetTextID(p->e[m_1330[0] + i].grade + 0xa0);
    }
}

// The inverse of the screen slot layout: slot idx -> (*cat, *pos within the category).
// FUNCTION: SH3 0x004181d0 (pb20, helper hP: idx is the running remainder, v keeps the original index for the officer post; logic verified)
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
    m_95c[i]->MoveTo(m_754[i] + 10.0f, m_7d4[i], 16.0f, 40.0f, 0.0f);
    m_9dc[i]->m_state = p->e[m_1330[m_1350] + base + i].grade >= 3
        && p->e[m_1330[m_1350] + base + i].count != 0 ? 1 : 0;
    m_a0c[i]->m_state = 1;
    ShowPoolPos((a == 0) + 1);
}

// Number of occupied records of category cat (CountUsed's body as an inline for the callers
// that have it expanded in sh3.exe).
inline int CountUsedInl(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_Crew[i].id != -1)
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
        if (g_Crew[i].id != -1)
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
        if (g_Crew[i].id != -1 && g_Crew[i].kind != 2)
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
        if (g_Crew[i].id == -1)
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
        if (g_Crew[i].id == -1)
            break;
    if (i == *last + 1)
        i = -1;
    return i;
}

// Moves officer icon i to its post on the boat class's layout (m_1d6c / m_1e3c per campaign
// mode) and shows its "needs rest" mark.
// FUNCTION: SH3 0x004184d0
void CPageBarracks::ShowOfficerIcon(int i)
{
    int k = g_CampaignMode * 13 + i;
    m_1358[i]->MoveTo(m_1d6c[k], m_1e3c[k], 32.0f, 40.0f, 0.0f);
    m_138c[i]->m_state = g_Crew[i].m_ac != 0;
    m_1d38[i]->m_state = 0;
}

// Takes (clears the m_4c mark of) the first marked, fit crew member of category cat; returns its
// record or -1.  TakeAnyMarked tries the categories 6, 7, 5, 3, 4 in that order.
// FUNCTION: SH3 0x00418550
int CPageBarracks::TakeMarked(int cat)
{
    CCrewRange* r = &g_CrewRanges[cat];
    for (int i = r->first; i < r->last; i++) {
        if (g_Crew[i].id != -1 && g_Crew[i].m_4c && g_Crew[i].kind == 0) {
            g_Crew[i].m_4c = false;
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

// Clamps the fatigue of a crew record to its grade's maximum (g_56f1b4[grade], lowered by the
// career bonus m_1d9910 for list[12] == 8; 0 for the list[6] == 2 / list[7] == 3 cases).
// list[4..12] hold the awarded medals (list[4 + k] == k for medals 0..3, list[6 + k] == k + 2
// for medals 4..6; see the medal drop in Message): medals 2 and 3 cancel fatigue and keep
// morale at 1, medal 5 raises the morale floor, medal 6 lowers the fatigue maximum.
__forceinline void ClampFatigue(SCrewRec* r)
{
    float hi = g_56f1b4[r->grade];
    if (r->list[12] == 8)
        hi = (1.0f - CareerB()->m_1d9910) * hi;
    if (r->list[6] == 2 || r->list[7] == 3) {
        r->m_54 = 0;
        hi = 0.0f;
    }
    if (r->m_54 > hi)
        r->m_54 = hi;
}

// Morale update of one fit crew member: each of four counters that grew since the last update
// (m_28 against m_30, m_2c against m_34, a against m_2620, c against m_2624; m_28 / m_2c are the
// wounded / lost crew counters of TickRecovery and RefreshCrew; a and c are the ships sunk and
// torpedo hits passed by Action, by the basic.cfg [CREW_%d] key names of the factor tables)
// adds its growth times the grade's factor ("Wounded" g_56f268, "Dead" g_56f28c, "SunkShips"
// g_56f2b0, "TorpedoImpact" g_56f2d4), then morale is clamped to the grade's range
// [g_56f148, g_56f16c] (the floor raised by [MEDALS_CREW] IncreaseMoraleMin, career m_1d9914,
// for list[11] == 7).
__forceinline void CPageBarracks::Train(SCrewRec* r, int a, int c)
{
    if (r->kind == 0) {
        if (m_28 > m_30)
            r->m_50 += (m_28 - m_30) * g_56f268[r->grade];
        if (m_2c > m_34)
            r->m_50 += (m_2c - m_34) * g_56f28c[r->grade];
        if (a > m_2620)
            r->m_50 += (a - m_2620) * g_56f2b0[r->grade];
        if (c > m_2624)
            r->m_50 += (c - m_2624) * g_56f2d4[r->grade];
        float lo = g_56f148[r->grade];
        if (r->list[11] == 7)
            lo = (CareerB()->m_1d9914 + 1.0f) * lo;
        if (r->m_50 < lo)
            r->m_50 = lo;
        float hi = g_56f16c[r->grade];
        if (r->list[6] == 2 || r->list[7] == 3) {
            r->m_50 = 1.0f;
            hi = 1.0f;
        }
        if (r->m_50 > hi)
            r->m_50 = hi;
    }
}

// Train() for record i if it is occupied; TrainAll runs it over every crew category and the 13
// officers.
// FUNCTION: SH3 0x00418640
void CPageBarracks::TrainCrew(int i, bool b, int a, int c)
{
    SCrewRec* crew = g_Crew;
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

// One fatigue step for fit crew member i in category j (g_56ef10[j].v[0], the category's base
// rate), clamped to the grade maximum.  Used when crew is moved into a working station.
// FUNCTION: SH3 0x00418800
void CPageBarracks::AddFatigue(int i, int j)
{
    SCrewRec* crew = g_Crew; if (crew[i].kind == 0) {
        SCrewRec* r = &crew[i];
        r->m_54 += g_56ef10[j].v[0];
        ClampFatigue(r);
    }
}

// The periodic fatigue step of crew member i working in category j: g_56ef10[j].v[a + 4] +
// v[b + 2] (the [FATIGUE_COEF] BadWeather and Specific factors chosen by the two flags a / b
// passed by ShowWatchCrew), nothing while the compartment damage m_38[j] plus the Regular
// factor v[b] is above 0.5; clamped as above.
// FUNCTION: SH3 0x004188a0
void CPageBarracks::AddFatigue2(int i, int j, bool a, bool b)
{
    float add;
    if (m_38[j] + g_56ef10[j].v[b] > 0.5f)
        add = 0.0f;
    else
        add = g_56ef10[j].v[a + 4] + g_56ef10[j].v[b + 2];
    SCrewRec* crew = g_Crew; crew[i].m_54 += add;
    ClampFatigue(&crew[i]);
}

// Whether crew slot i is highlighted on the qualification view (career m_1fea64 set): view tab
// m_1354 0 = promotion candidates (m_d0), 1 = the medal / award chosen in m_3d4 (quals[]),
// 2 = the course chosen in m_3d8 (m_da[]).  HasQualAt is the same test for a record index.
__forceinline bool CPageBarracks::HasQual(int i)
{
    if (!CareerB()->m_1fea64)
        return false;
    if (g_Crew[i + 13].m_d0 && m_1354 == 0)
        return true;
    if (m_3d4 != -1 && m_1354 == 1) {
        int k = m_3d4 >= 4 ? m_3d4 + 2 : m_3d4;
        // m_3d4 is re-read at each use, no copy (ShowCrew: the original's eax/edx; TU map, tenth pass)

        if (g_Crew[i + 13].quals[k])
            return true;
    }
    if (m_3d8 != -1 && m_1354 == 2 && g_Crew[i + 13].m_da[m_3d8])
        return true;
    return false;
}

// Fatigue recovery per grade while off watch: g_56f124 = g_CrewData.f_56f124 (PageBarracks_ext.h).






// FUNCTION: SH3 0x00418980
// Per-tick crew fatigue update, skipped above the watch time compression: crew of categories 6
// and 7 (and officers mapped to them) rest (fatigue falls by g_56f124[grade] down to the grade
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
                if (g_Crew[i].id != -1 && g_Crew[i].kind == 0) {
                    g_Crew[i].m_54 -= g_56f124[g_Crew[i].grade];
                    if (g_Crew[i].list[6] == 2 || g_Crew[i].list[7] == 3)
                        g_Crew[i].m_54 = 0;
                    if (g_Crew[i].m_54 < g_56f190[g_Crew[i].grade])
                        g_Crew[i].m_54 = g_56f190[g_Crew[i].grade];
                }
            }
        } else {
            for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++)
                if (g_Crew[i].id != -1 && g_Crew[i].kind == 0)
                    AddFatigue2(i, c, night, second);
        }
    }
    for (i = 0; i < 13; i++) {
        if (g_Crew[i].id != -1 && g_Crew[i].kind == 0) {
            int cat = MapRankIndex(i);
            if (cat == 6 || cat == 7) {
                g_Crew[i].m_54 -= g_56f124[g_Crew[i].grade];
                if (g_Crew[i].list[6] == 2 || g_Crew[i].list[7] == 3)
                    g_Crew[i].m_54 = 0;
                if (g_Crew[i].m_54 < g_56f190[g_Crew[i].grade])
                    g_Crew[i].m_54 = g_56f190[g_Crew[i].grade];
            } else
                AddFatigue2(i, cat, night, second);
        }
    }
}

// Picks the frame of crew slot icon i: base frame by grade (seaman / petty officer) and health
// (kind 0, 1, 2 -> frames 0/2, 4/6, 8/10), +1 while selected or dragged (m_1340 / m_1344),
// 13 / 14 when highlighted on the qualification view.
// FUNCTION: SH3 0x00418b50 (no m_2108[i] local: the original reloads it after each store; HasQual re-reads m_3d4)
void CPageBarracks::ShowCrew(int i)
{ SCrewRec* crew = g_Crew;

    int st = m_2108[i]->m_current;
    if (st != 1 && st != 3 && g_Crew[i + 13].kind == 0) {
        int v;
        if (g_Crew[i + 13].grade >= 3) {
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
        m_2108[i]->m_current = v;
    }
    if (m_2108[i]->m_current == 1 && m_1340 == -1)
        m_2108[i]->m_current = CareerB()->m_1fea64 ? 13 : 0;
    if (m_2108[i]->m_current == 3 && m_1344 == -1)
        m_2108[i]->m_current = CareerB()->m_1fea64 ? 14 : 2;
    st = m_2108[i]->m_current;
    if (st != 5 && st != 7 && crew[i + 13].kind == 1)
        m_2108[i]->m_current = (crew[i + 13].grade < 3) * 2 + 4;
    if (m_2108[i]->m_current == 5 && m_1340 == -1)
        m_2108[i]->m_current = 4;
    if (m_2108[i]->m_current == 7 && m_1344 == -1)
        m_2108[i]->m_current = 6;
    st = m_2108[i]->m_current;
    if (st != 9 && st != 11 && crew[i + 13].kind == 2)
        m_2108[i]->m_current = (crew[i + 13].grade < 3) * 2 + 8;
    if (m_2108[i]->m_current == 9 && m_1340 == -1)
        m_2108[i]->m_current = 8;
    if (m_2108[i]->m_current == 11 && m_1344 == -1)
        m_2108[i]->m_current = 10;
}

// The mount type (0, 1, 2) of flak slot i (0..5 within category 10), derived from which of the
// five career counters m_1d9e70..m_1d9e80 are positive (installed AA guns, by the look of the
// callers: CanUseSlot / FindFreeSlot accept a slot only if m_1da481[type] is clear).
// FUNCTION: SH3 0x00418e30
int CPageBarracks::GetSpecialType(int i)
{
    int a = 0, b = 0, d = 0, e = 0;
    int t[6] = { 0, 0, 0, 0, 0, 0 };
    CCareer* c = CareerB();
    if (c->m_1d9e70 > 0)
        a = 1;
    if (c->m_1d9e74 > 0) {
        b = 1;
        if (a)
            t[1] = 1;
    }
    if (c->m_1d9e78 > 0) {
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
    if (c->m_1d9e7c > 0) {
        e = 2;
        if (d) {
            t[2] = 1;
            t[3] = 1;
        }
    }
    if (c->m_1d9e80 > 0) {
        if (d && e) {
            t[4] = 2;
            t[5] = 2;
        }
    }
    return t[i];
}

// Whether a crew member may be put into category cat: the deck gun (9) only when career flag
// m_1da47e is clear; flak (10) only into an empty slot from *slot on whose mount is usable
// (the slot found is returned in *slot); every other category always.
// FUNCTION: SH3 0x00418f30
bool CPageBarracks::CanUseSlot(int cat, int* slot)
{
    if (cat == 9)
        return CareerB()->m_1da47e ? false : true;
    if (cat == 10) {
        int last = g_CrewRanges[10].last;
        int i;
        for (i = *slot; i < last; i++) {
            CCareer* c = CareerB();
            int first = g_CrewRanges[10].first;
            if (!c->m_1da481[GetSpecialType(i - first)] && g_Crew[i].id == -1)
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
// for the boat class (g_CrewLimits) and accepts the member (damage control 11 takes only fit
// crew); counts[] is the caller's running occupancy.  Leaving the quarters (6, 7) costs one
// fatigue step.  Returns false when nothing moved.
// FUNCTION: SH3 0x00419000
bool CPageBarracks::MoveCrew(int cat, int idx, int* counts)
{
    int first, slot;
    if (counts[cat] < g_CrewLimits[cat + g_CampaignMode * 12].first)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1)
        return false;
    if (CanUseSlot(cat, &slot) && (cat != 11 || g_Crew[idx].kind == 0)) {
        SCrewRec* crew = g_Crew;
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
        tmp[k] = m_1358[a]->m_mats[k];
        m_1358[a]->m_mats[k] = m_1358[b]->m_mats[k];
        m_1358[b]->m_mats[k] = tmp[k];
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
            if ((g_Crew[i + 13].id != -1 && m_2108[i]->m_current == 1)
                || (st = m_2108[i]->m_current) == 3 || st == 5 || st == 7 || st == 9 || st == 11) {
                if (HasQual(i))
                    m_2108[i]->m_current = (g_Crew[i + 13].grade < 3) + 13;
                else
                    m_2108[i]->m_current--;
            }
        }
    }
    m_2108[sel]->m_current = HasQual(sel)
        ? (g_Crew[sel + 13].grade < 3 ? 3 : 1)
        : value;

}

// First empty and usable record of category cat (deck gun / flak rules as in CanUseSlot), -1.
// FUNCTION: SH3 0x00419320
int CPageBarracks::FindFreeSlot(int cat)
{
    int last = g_CrewRanges[cat].last;
    for (int i = g_CrewRanges[cat].first; i < last; i++) {
        if (g_Crew[i].id == -1) {
            if (cat != 9 && cat != 10)
                return i;
            if (cat == 9 && !CareerB()->m_1da47e)
                return i;
            if (cat == 10
                && !CareerB()->m_1da481[GetSpecialType(i - g_CrewRanges[10].first)])
                return i;
        }
    }
    return -1;
}

// First record of category cat that is wounded (kind != 0) or marked as needing rest (m_ac),
// -1 if none: the crew a rotation should replace first.
// FUNCTION: SH3 0x004193d0
int CPageBarracks::FindBusy(int cat)
{
    int i = g_CrewRanges[cat].first;
    int last = g_CrewRanges[cat].last;
    for (; i < last; i++)
        if (g_Crew[i].id != -1 && (g_Crew[i].kind != 0 || g_Crew[i].m_ac))
            break;
    if (i == last)
        i = -1;
    return i;
}

// Swaps crew records a and b (drag and drop between two slots); b's category gets a's member
// and vice versa, an empty b takes category `id`.  Damage control (11) refuses wounded crew.
// FUNCTION: SH3 0x00419420 (pb20, helper hP: the records through `crew = g_Crew`, tmp copied before b's id is read)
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
    if (cat != 11 || g_Crew[a].kind == 0) {
        SCrewRec* crew = g_Crew; cat = crew[a].id;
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
// order) that still has room and whose levels m_38 / m_68 are below 0.99 (compartment
// unusable at 0.99, see GetSkill).  -1 entries are skipped.
// m_38[cat] / m_68[cat] (CPageNetObject members) are the two per-compartment gauge values of
// the damage view, set by SetGauge2 and ShowItemGauge: by their use, the compartment's damage
// and its flooding (0..1; the exact split between the two is an inference).
// FUNCTION: SH3 0x004194d0 (pb20, helper hP: cats[n] indexed at each use (sh3.exe reloads it), the target loop starts at `j = saved` (the former `j = saved` after it), saved stored before the count update)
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
                if (g_Crew[i].id != -1) {
                    for (j = saved; j < 12; j++) {
                        int t = targets[j];
                        if (t != -1 && m_38[t] < 0.99f && m_68[t] < 0.99f && MoveCrew(t, i, counts)) {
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
// lowers the officer count g_5fcdfc.
// FUNCTION: SH3 0x00419610
void CPageBarracks::RemoveOfficer(int i)
{
    m_1358[i]->m_state = 0;
    g_Crew[i].id = -1;
    m_1d38[i]->m_state = 1;
}

// FUNCTION: SH3 0x00419650
void CPageBarracks::DismissOfficer(int i)
{
    m_1358[i]->m_state = 0;
    g_Crew[i].id = -1;
    m_1d38[i]->m_state = 1;
    g_5fcdfc--;
    g_5fd310 = m_2c;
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

// Ends a drag or selection: restores the frames of the selected officer (m_133c) and crew
// slots (m_1340 / m_1344) and resets every selection index (pool m_748 / m_74c too).
// FUNCTION: SH3 0x00419940
void CPageBarracks::CancelDrag()
{
    int i = m_133c;
    if (i != -1) {
        m_133c = -1;
        if (m_1358[i]->m_current == g_Crew[i].kind * 2 + 1)
            m_1358[i]->m_current = g_Crew[i].kind * 2;
    }
    i = m_1340;
    if (i != -1) {
        m_1340 = -1;
        ShowCrew(i);
    } else {
        i = m_1344;
        if (i != -1) {
            m_1344 = -1;
            ShowCrew(i);
        }
    }
    m_748 = -1;
    m_74c = -1;
    m_1340 = -1;
    m_1344 = -1;
    m_133c = -1;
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
// FUNCTION: SH3 0x00419a10 (pb20, helper hP: the range bounds read in each loop header, no first/last locals. Logic audited: the second x test is `x > m_1734` (fld x / fcomp), fixed)
int CPageBarracks::HitCrew(float x, float y, int cat)
{
    // (the bounds are re-read in both loop tests, as sh3.exe does)

    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        int a, b;
        GetSelection(i - 13, &a, &b);
        if (x < m_1734[a][b] + 19.0f && x > m_1734[a][b] && y < m_1a34[a][b] && m_1a34[a][b] - 40.0f < y)
            return i;
    }
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (cat == 10) {
            if (g_Crew[i].id == -1 && !CareerB()->m_1da481[GetSpecialType(i - g_CrewRanges[10].first)])
                return i;
        } else if (g_Crew[i].id == -1) {
            return i;
        }
    }
    return -1;
}

// Qualification icons of the 11 officer posts: clears the "course" frames of all but k, then
// sets k's frame (sel: selected, +1 when it is the chosen officer) plus the progress steps
// (+3 from 0.5, +6 from 0.9 of m_38[k]).  (name invented)
// FUNCTION: SH3 0x00419b40
void CPageBarracks::ShowQualIcons(int k, MenuStatBmpArray** items, bool sel)
{
    if (k == -1 || k > 11)
        return;
    int i;
    for (i = 0; i < k; i++) {
        int cur = items[i]->m_current;
        if (cur == PB_CAREER(unsigned char, 0x1da43c + i) * 3 || cur == 6 || cur == 9)
            items[i]->m_current = -1;
    }
    for (i = k + 1; i < 11; i++) {
        int cur = items[i]->m_current;
        if (cur == PB_CAREER(unsigned char, 0x1da43c + i) * 3 || cur == 6 || cur == 9)
            items[i]->m_current = -1;
    }
    if (k == 11)
        return;
    if (sel) {
        items[k]->m_current = PB_CAREER(unsigned char, 0x1da43c + k) * 3;
        if (g_541c6c == k)
            items[k]->m_current++;
    } else if (!CareerB()->m_1da447[k])
        items[k]->m_current = PB_CAREER(unsigned char, 0x1da43c + k) * 3;
    if (PB_CAREER(unsigned char, 0x1da43c + k)) {
        if (m_38[k] >= 0.5f && m_38[k] < 0.9f) {
            items[k]->m_current += 3;
            return;
        }
        if (m_38[k] >= 0.9f && items[k]->m_current != 10)
            items[k]->m_current += 6;
    }
}

// Toggles the selection of qualification k (career flags 0x1da447) and clears the others'
// selected frames.  (name invented)
// FUNCTION: SH3 0x00419d20
void CPageBarracks::ResetGauges(int k, MenuStatBmpArray** items)
{
    if (k >= 0 && k < 11)
        CareerB()->m_1da447[k] = !CareerB()->m_1da447[k];
    int i;
    for (i = 0; i < k; i++) {
        CareerB()->m_1da447[i] = false;
        int cur = items[i]->m_current;
        if (cur == PB_CAREER(unsigned char, 0x1da43c + i) * 3 + 1 || cur == 7 || cur == 10)
            items[i]->m_current = -1;
    }
    for (i = k + 1; i < 11; i++) {
        CareerB()->m_1da447[i] = false;
        int cur = items[i]->m_current;
        if (cur == PB_CAREER(unsigned char, 0x1da43c + i) * 3 + 1 || cur == 7 || cur == 10)
            items[i]->m_current = -1;
    }
    if (k != -1) {
        if (CareerB()->m_1da447[k])
            items[k]->m_current = PB_CAREER(unsigned char, 0x1da43c + k) * 3 + 1;
        if (m_38[k] >= 0.5f && m_38[k] < 0.9f) {
            items[k]->m_current += 3;
            return;
        }
        if (m_38[k] >= 0.9f)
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
        if (m_2108[i]->m_current != 12 && m_2108[i]->m_current % 2 == 1)
            m_2108[i]->m_current--;
    for (i = 0; i < 13; i++)
        if (m_1358[i]->m_current % 2 == 1)
            m_1358[i]->m_current--;
    m_1340 = -1;
    m_1344 = -1;
    m_133c = -1;
}

// Clears the qualification selections: unselects every post, hides the icon of posts with no
// progress and no usable item, unchecks the boxes.  (name invented)
// FUNCTION: SH3 0x0041a140
void CPageBarracks::ClearQualSelection()
{
    for (int k = 0; k < 11; k++) {
        CareerB()->m_1da447[k] = false;
        int n = 0;
        for (int j = 0; j < m_32d8[k][15]; j++)
            if (g_5fd860[m_32d8[k][j]] == 0.0f)
                n++;
        if (m_38[k] == 0.0f && n == m_32d8[k][15])
            m_2714[k]->m_current = -1;
        m_20ac[k]->m_checked = false;
    }
    m_20ac[11]->m_checked = false;
    m_261c = -1;
}

// The nine qualification (course) buttons of the qualification view: ResetQualButtons shows
// them disabled (string 0x6f0, not draggable); ShowQualButtons makes them draggable (0x6f6)
// when a patrol is behind the career and a course is available (career m_1feb00).
// FUNCTION: SH3 0x0041a2f0
void CPageBarracks::ResetQualButtons()
{
    for (int i = 0; i < 9; i++) {
        m_a68[i]->m_current = 1;
        m_a68[i]->m_draggable = false;
        m_a68[i]->SetLabelString(0x6f0);
        m_ad4[i]->m_focusable = 0;
    }
    m_3d8 = -1;
}

// FUNCTION: SH3 0x0041a360
void CPageBarracks::ShowQualButtons()
{
    int n = CareerB()->m_curPatrol;
    int i;
    for (i = 0; i < 9; i++) {
        m_a68[i]->m_state = 1;
        m_ad4[i]->m_state = 1;
    }
    if (n > 0 && CareerB()->m_1feb00) {
        for (i = 0; i < 9; i++) {
            m_a68[i]->m_current = 0;
            m_a68[i]->m_draggable = true;
            m_a68[i]->SetLabelString(0x6f6);
        }
        return;
    }
    ResetQualButtons();
}

// The promotion token (m_a44, count text m_a4c): ResetCourse shows it disabled with count 0;
// ShowCourse makes it draggable with the number of promotions the career has to give
// (m_1feaf8) after the first patrol.
// FUNCTION: SH3 0x0041a4c0
void CPageBarracks::ResetCourse()
{
    m_a44->m_state = 1;
    m_a48->m_state = 1;
    m_a44->m_current = 1;
    m_a44->m_draggable = false;
    sprintf(m_a4c, "%d", 0);
    m_a44->SetLabelString(0x6f0);
}

// FUNCTION: SH3 0x0041a530
void CPageBarracks::ShowCourse()
{
    CCareer* c = CareerB();
    if (c->m_curPatrol - 1 >= 0 && c->m_1feaf8 != 0) {
        m_a44->m_state = 1;
        m_a48->m_state = 1;
        m_a44->m_current = 0;
        m_a44->m_draggable = true;
        m_a44->SetLabelString(0x6f6);
        sprintf(m_a4c, "%d", CareerB()->m_1feaf8);
        return;
    }
    ResetCourse();
}

// The seven medal slots of the qualification view (m_122c icon, m_1280 count text, m_1248
// button): ResetQualSlot shows slot i disabled with count 0.  PlaceQualSlot / HideQualSlots
// position and hide them; HideCourse / PlaceCourse, HideQualButtons / PlaceQualButton do the
// same for the promotion token and the nine course buttons.
// FUNCTION: SH3 0x0041a5e0
void CPageBarracks::ResetQualSlot(int i)
{
    m_122c[i]->m_current = 1;
    m_122c[i]->m_draggable = false;
    sprintf(m_1280[i], "%d", 0);
    m_122c[i]->SetLabelString(0x6f0);
    m_1248[i]->m_state = 1;
    m_1248[i]->m_focusable = 0;
    m_3d4 = -1;
}

// Shows the seven medal slots of the qualification page with the medals of the current
// patrol (slot 6: wounded badge, only when someone was wounded).  (name invented)
// FUNCTION: SH3 0x0041a670
void CPageBarracks::ShowMedalSlots()
{
    int cur = CareerB()->m_curPatrol - 1;
    int i;
    for (i = 0; i < 7; i++) {
        m_122c[i]->m_state = 1;
        m_1264[i]->m_state = 1;
        m_1248[i]->m_state = 1;
        m_122c[i]->m_draggable = true;
        m_1248[i]->m_focusable = 1;
    }

    if (cur < 0) {
        for (i = 0; i <= 6; i++)
            ResetQualSlot(i);
        return;
    }
    int k = CareerB()->GetCurrentCareer();
    m_122c[6]->m_state = 1;
    m_1264[6]->m_state = 1;

    if (CareerB()->m_patrols[k][cur].m_5f00[6] + CareerB()->m_patrols[k][cur].m_5f00[5] + CareerB()->m_patrols[k][cur].m_5f00[4] == 0 || CareerB()->m_medalsInPatrol[6] == 0) {
        m_122c[6]->m_current = 1;
        m_122c[6]->m_draggable = false;
        sprintf(m_1280[6], "%d", 0);
        m_1248[6]->m_focusable = 0;
    } else {
        m_122c[6]->m_current = 0;
        m_122c[6]->m_draggable = true;
        m_122c[6]->SetLabelString(0x6f6);
        sprintf(m_1280[6], "%d", CareerB()->m_medalsInPatrol[6]);
        m_1248[6]->m_focusable = 1;
    }
    for (i = 0; i < 6; i++) {
        m_122c[i]->m_state = 1;
        m_1264[i]->m_state = 1;
        m_1248[i]->m_state = 1;
        if (CareerB()->m_medalsInPatrol[i] == 0)
            ResetQualSlot(i);
        else {
            m_122c[i]->m_current = 0;
            m_122c[i]->m_draggable = true;
            m_122c[i]->SetLabelString(0x6f6);
            sprintf(m_1280[i], "%d", CareerB()->m_medalsInPatrol[i]);
            m_1248[i]->m_focusable = 1;
        }
    }
}

// FUNCTION: SH3 0x0041aa50
void CPageBarracks::PlaceQualSlot(int i)
{
    float y;
    if (i == 4)
        y = m_12e4[4] - 8.0f;
    else
        y = m_12e4[i];
    m_122c[i]->MoveTo(m_12c8[i], y, (float)(i == 4 ? 64 : 32), 32.0f, 0.0f);
    m_1264[i]->MoveTo((i == 4 ? 71 : 55) + m_12c8[i], m_12e4[i] - 4.0f, 32.0f, 32.0f, 0.0f);
}

// FUNCTION: SH3 0x0041ab10
void CPageBarracks::HideQualSlots()
{
    for (int i = 0; i < 7; i++) {
        m_122c[i]->m_state = 0;
        m_1264[i]->m_state = 0;
        m_1248[i]->m_state = 0;
    }
    m_3d4 = -1;
}

// FUNCTION: SH3 0x0041ac20
void CPageBarracks::HideCourse()
{
    m_a44->m_state = 0;
    m_a48->m_state = 0;
}

// FUNCTION: SH3 0x0041ac40
void CPageBarracks::PlaceCourse()
{
    m_a44->MoveTo(m_a58, m_a5c, m_a60, m_a64, 0.0f);
    m_a48->MoveTo(m_a58 + 135.0f, m_a5c, m_a60, m_a64, 0.0f);
}

// FUNCTION: SH3 0x0041aca0
void CPageBarracks::HideQualButtons()
{
    for (int i = 0; i < 9; i++) {
        m_a68[i]->m_state = 0;
        m_ad4[i]->m_state = 0;
    }
    m_3d8 = -1;
}

// FUNCTION: SH3 0x0041ad90
void CPageBarracks::PlaceQualButton(int i)
{
    m_a68[i]->MoveTo(m_a8c[i], m_ab0[i], 22.0f, 22.0f, 0.0f);
}

// Gives crew record i the starting values of its grade: fatigue g_56f190 (the minimum),
// morale g_56f16c (the maximum) and m_a0 from g_56f244.
// FUNCTION: SH3 0x0041add0
void CPageBarracks::ResetCrewStats(int i)
{
    SCrewRec* crew = g_Crew;
    crew[i].m_54 = g_56f190[crew[i].grade];
    crew[i].m_50 = g_56f16c[crew[i].grade];
    crew[i].m_a0 = PB_FULL_HP(crew[i]);   // SH3A-54 (B, FixMedalHitPoints): a promoted man keeps his medal bonus
}

// Crew icon states for qualification q: frame 6/0xe/0xd marks the officers/crew that lack
// its prerequisites (earlier qualifications, specialisation list[10..12], wounds).  (name invented)
// FUNCTION: SH3 0x0041ae10
void CPageBarracks::ShowQualIcons2(int q)
{
    int i, j;
    SCrewRec* crew = g_Crew;    // local alias of the global (codegen-recipes item 27)
    for (i = 0; i < 13; i++) {
        if (g_Crew[i].id != -1) {
            if (g_Crew[i].m_40 != 0) {
                m_1358[i]->m_current = 0;
                for (j = 0; j < 4; j++) {
                    int n = 0;
                    if (j == q && crew[i].list[4 + j] != j) {
                        for (int k = 0; k < j; k++)
                            if (g_Crew[i].list[4 + k] == k)
                                n++;
                        if (n == j)
                            m_1358[i]->m_current = 6;
                    }
                }
                for (j = 6; j < 9; j++)
                    if (q + 2 == j && g_Crew[i].list[4 + j] != j)
                        m_1358[i]->m_current = 6;


                if (g_Crew[i].m_5c) {
                    if (q == 6)
                        m_1358[i]->m_current = 6;
                } else if (q == 6)
                    m_1358[i]->m_current = 0;
            } else
                m_1358[i]->m_current = 0;
        }
    }
    for (int c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            if (g_Crew[i].id != -1) {
                if (g_Crew[i].m_40 != 0) {
                    if (g_Crew[i].grade >= 3) {
                        m_2108[i - 13]->m_current = 0;
                        for (j = 0; j < 4; j++) {
                            if (j == q && crew[i].list[4 + j] != j) {
                                int n = 0;
                                for (int k = 0; k < j; k++)
                                    if (g_Crew[i].list[4 + k] == k)
                                        n++;
                                if (n == j)
                                    m_2108[i - 13]->m_current = 0xd;
                            }
                        }
                        for (j = 6; j < 9; j++)
                            if (q + 2 == j && g_Crew[i].list[4 + j] != j)
                                m_2108[i - 13]->m_current = 0xd;



                        if (g_Crew[i].m_5c) {
                            if (q == 6)
                                m_2108[i - 13]->m_current = 0xd;
                        } else if (q == 6)
                            m_2108[i - 13]->m_current = 0;
                    } else {
                        m_2108[i - 13]->m_current = 2;
                        for (j = 0; j < 4; j++) {
                            if (j == q && crew[i].list[4 + j] != j) {
                                int n = 0;
                                for (int k = 0; k < j; k++)
                                    if (g_Crew[i].list[4 + k] == k)
                                        n++;
                                if (n == j)
                                    m_2108[i - 13]->m_current = 0xe;
                            }
                        }
                        for (j = 6; j < 9; j++)
                            if (q + 2 == j && g_Crew[i].list[4 + j] != j)
                                m_2108[i - 13]->m_current = 0xe;



                        if (g_Crew[i].m_5c) {
                            if (q == 6)
                                m_2108[i - 13]->m_current = 0xe;
                        } else if (q == 6)
                            m_2108[i - 13]->m_current = 2;
                    }
                } else
                    m_2108[i - 13]->m_current = g_Crew[i].grade >= 3 ? 0 : 2;
            }
        }
    }
}

// Puts every officer and crew icon back to its base frame (no highlight, no selection).
// FUNCTION: SH3 0x0041b1c0
void CPageBarracks::ResetCrewIcons()
{
    int i; SCrewRec* crew = g_Crew;
    for (i = 0; i < 13; i++)
        if (crew[i].id != -1)
            m_1358[i]->m_current = 0;
    for (int c = 0; c < 12; c++)
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++)
            if (crew[i].id != -1)
                m_2108[i - 13]->m_current = crew[i].grade >= 3 ? 0 : 2;
    m_1344 = -1;
    m_1340 = -1;
    m_133c = -1;
}

// Crew icon states for a qualification course (cat 3: all): the officers (frame 6 when they
// lack the course) and the crew of every category.  (name invented)
// FUNCTION: SH3 0x0041b260
void CPageBarracks::ShowCourseIcons(int course)
{ SCrewRec* crew = g_Crew;
    int i;
    for (i = 0; i < 13; i++) {
        if (crew[i].id != -1) {
            if (crew[i].m_40 != 0) {
                if (crew[i].count < 3 && STAB_FIX(FixBarracksDisplay)) {
                    // SH3A-48 (B, FixBarracksDisplay): the frame was rewritten per qualification, so only the
                    // last one counted; marked (6) only when none of his courses is this one
                    bool held = false;
                    for (int j = 0; j < crew[i].count; j++)
                        if (crew[i].list[j] == course)
                            held = true;
                    m_1358[i]->m_current = !held && course != 3 ? 6 : 0;
                } else if (crew[i].count < 3) {
                    for (int j = 0; j < crew[i].count; j++)
                        if (crew[i].list[j] != course) {
                            if (course != 3) m_1358[i]->m_current = 6; else m_1358[i]->m_current = 0;
                        } else m_1358[i]->m_current = 0;
                } else
                    m_1358[i]->m_current = 0;
            } else
                m_1358[i]->m_current = 0;
        }
    }
    for (int c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            if (crew[i].id != -1) {
                if (crew[i].m_40 != 0) {
                    if (crew[i].grade >= 3) {
                        if (crew[i].count < 1)
                            m_2108[i - 13]->m_current = 0xd;
                        else
                            m_2108[i - 13]->m_current = 0;
                    } else
                        m_2108[i - 13]->m_current = 2;
                } else
                    m_2108[i - 13]->m_current = crew[i].grade >= 3 ? 0 : 2;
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
    g_CrewRanges[0].first = PB_AT(int, 0x20dc) + 13;
    g_CrewRanges[0].last = g_CrewLimits[mode * 12 + 0].first + g_CrewRanges[0].first;
    g_CrewRanges[1].first = PB_AT(int, 0x20e0) + 13;
    g_CrewRanges[1].last = g_CrewLimits[mode * 12 + 1].first + g_CrewRanges[1].first;
    g_CrewRanges[2].first = PB_AT(int, 0x20e4) + 13;
    g_CrewRanges[2].last = g_CrewLimits[mode * 12 + 2].first + g_CrewRanges[2].first;
    g_CrewRanges[3].first = PB_AT(int, 0x20e8) + 13;
    g_CrewRanges[3].last = g_CrewLimits[mode * 12 + 3].first + g_CrewRanges[3].first;
    g_CrewRanges[4].first = PB_AT(int, 0x20ec) + 13;
    g_CrewRanges[4].last = g_CrewLimits[mode * 12 + 4].first + g_CrewRanges[4].first;
    g_CrewRanges[5].first = PB_AT(int, 0x20f0) + 13;
    g_CrewRanges[5].last = g_CrewLimits[mode * 12 + 5].first + g_CrewRanges[5].first;
    g_CrewRanges[6].first = PB_AT(int, 0x20f4) + 13;
    g_CrewRanges[6].last = g_CrewLimits[mode * 12 + 6].first + g_CrewRanges[6].first;
    g_CrewRanges[7].first = PB_AT(int, 0x20f8) + 13;
    g_CrewRanges[7].last = g_CrewLimits[mode * 12 + 7].first + g_CrewRanges[7].first;
    g_CrewRanges[8].first = PB_AT(int, 0x20fc) + 13;
    g_CrewRanges[8].last = g_CrewLimits[mode * 12 + 8].first + g_CrewRanges[8].first;
    if (g_CampaignMode == 0 || g_CampaignMode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_CrewLimits[g_CampaignMode * 12 + 9].first + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_CrewLimits[g_CampaignMode * 12 + 10].first + 20;
    g_CrewRanges[11].first = PB_AT(int, 0x2100) + 13;
    g_CrewRanges[11].last = g_CrewLimits[g_CampaignMode * 12 + 11].first + g_CrewRanges[11].first;
}

// Shows the promotion marks of the qualification page: officers (frame 6) and crew (14 for
// grades 0..2, 13 for 3..5) whose experience reaches the next grade's threshold and who may be
// promoted (m_d0), within the campaign mode's crew limits.  (name from the declaration)
// FUNCTION: SH3 0x0041b510 (the grade 5 limit test is its own if with its own 0 store: one more item-pointer reference, esi; TU map, seventh pass)
void CPageBarracks::ShowQualPage()
{ SCrewRec* crew = g_Crew;
    if (!CareerB()->m_1feaf8)
        return;
    int i; for (i = 0; i < 13; i++) {
        if (crew[i].id != -1) {
            if (crew[i].m_40 != 0) {
                if (crew[i].grade < 8) {
                    if (crew[i].m_exp >= g_56f2f8[crew[i].grade + 1] && crew[i].m_d0)
                        m_1358[i]->m_current = 6;
                    else
                        m_1358[i]->m_current = 0;
                } else
                    m_1358[i]->m_current = 0;
            } else
                m_1358[i]->m_current = 0;
        }
    }
    for (int cat = 0; cat < 12; cat++) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
            if (crew[i].id != -1 && crew[i].m_40 != 0) {
                if (crew[i].grade < 2) {
                    if (crew[i].m_exp >= g_56f2f8[crew[i].grade + 1] && crew[i].m_d0)
                        m_2108[i - 13]->m_current = 14;
                    else
                        m_2108[i - 13]->m_current = 2;
                } else if (crew[i].grade == 2) {
                    if (i == 30 || i == 31 || i == 32)
                        m_2108[i - 13]->m_current = 2;
                    else if (g_5fce00 + 1 > g_CrewData.modes[g_CampaignMode].m_nrMaxPO   // SH3A-25 (B, FixPromotionMarks): the minimum test was inverted
                             || (STAB_FIX(FixPromotionMarks) ? g_5fce04 - 1 < g_CrewData.modes[g_CampaignMode].m_nrMinSeamen
                                                             : g_5fce04 - 1 > g_CrewData.modes[g_CampaignMode].m_nrMinSeamen))
                        m_2108[i - 13]->m_current = 2;
                    else if (crew[i].m_exp >= g_56f2f8[crew[i].grade + 1] && crew[i].m_d0)
                        m_2108[i - 13]->m_current = 14;
                    else
                        m_2108[i - 13]->m_current = 2;
                } else if (crew[i].grade < 5) {
                    if (crew[i].m_exp >= g_56f2f8[crew[i].grade + 1] && crew[i].m_d0)
                        m_2108[i - 13]->m_current = 13;
                    else
                        m_2108[i - 13]->m_current = 0;
                } else if (crew[i].grade == 5) {
                    if ((STAB_FIX(FixPromotionMarks) ? g_5fce00 - 1 >= g_CrewData.modes[g_CampaignMode].m_nrMinPO   // SH3A-25 (B, FixPromotionMarks): NrMinPO, not NrMinOff inverted
                                                     : g_5fce00 - 1 <= g_CrewData.modes[g_CampaignMode].m_nrMinOff)
                        && g_5fcdfc + 1 <= g_CrewData.modes[g_CampaignMode].m_nrMaxOff) {
                        if (crew[i].m_exp >= g_56f2f8[crew[i].grade + 1] && crew[i].m_d0)
                            m_2108[i - 13]->m_current = 13;
                        else
                            m_2108[i - 13]->m_current = 0;
                    } else m_2108[i - 13]->m_current = 0;
                } else
                    m_2108[i - 13]->m_current = 0;
            }
        }
    }
}

// Re-sends the pending text-scroll message 0xaaaa001d for item m_958 (when m_1d34 is set).
// FUNCTION: SH3 0x0041baa0
void CPageBarracks::Notify()
{
    if (m_1d34 && m_958 != -1)
        Message(0xaaaa001d, m_958, 10);
}


// MenuPage::Refresh override.  Three situations: in a mission (the game page is active) the
// crew models of the boat are reloaded; in port with the qualification view pending (career
// m_1fea64) the page opens on its promotion tab and saves the career; otherwise it opens on the
// recruit pool.  Every selection is cleared and the page fades in.
// FUNCTION: SH3 0x0041bad0
void CPageBarracks::Refresh()
{
    if (m_1d34 && m_958 != -1)
        Message(0xaaaa001d, m_958, 10);
    MenuPage::Refresh();
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        g_pGame->m_sim->m_career->m_1fea64 = false;
        g_pGame->LoadAllSlotModels();
        sRuntimeInstance* cam = g_pGame->m_children->sRuntimeInstance::FindByID(0x23000000, 0, 0);
        if (cam)
            *((char*)cam + 0x127) = PB_AT(char, 0x27f8);
    } else if (g_pGame->m_sim->m_career->m_1fea64) {
        PB_AT(MenuRadio*, 0x13e8)->Check();
        m_1354 = 0;
        PB_AT(MenuItem*, 0x13e8)->m_state = 0;
        PB_AT(MenuItem*, 0x13e8)->m_state = 0;
        PB_AT(MenuItem*, 0x13e8)->m_state = 0;
        PB_AT(MenuItem*, 0x115c)->m_state = 0;
        HideQualSlots();
        m_a44->m_state = 0;
        m_a48->m_state = 0;
        HideQualButtons();
        SaveCareer();
    } else {
        PB_AT(MenuRadio*, 0x13dc)->Check();
        m_1350 = 0;
        PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = 0;
        ShowPoolPos(0);
    }
    m_1344 = -1;
    m_74c = -1;
    m_1340 = -1;
    m_748 = -1;
    m_744 = -1;
    m_133c = -1;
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
    SCrewRec* crew = g_Crew;
    int g = crew[i].grade;
    if (g >= 3 && g < 6 && crew[i].count != 0) {
        int t[3];
        t[0] = 0;
        GetCrewTarget(cat, t);
        if (crew[i].list[0] == t[0])
            return true;
    }
    return false;
}

// The specialisation bonus of an officer: *out = g_56f220[grade] when one of his
// specialisations is t[0] (or, with one == 0, any of t[0..2]).  TargetBonuses stores it per
// officer grade (8 -> out[0], 7 -> out[1], 6 -> out[2]); GetSkill applies the first bonus > 1.
// FUNCTION: SH3 0x0041bd40
void CPageBarracks::TargetBonus(int i, int one, int* t, float* out)
{
    int k;
    if (one != 0) {
        for (k = 0; k < g_Crew[i].count; k++)
            if (g_Crew[i].list[k] == t[0])
                *out = g_56f220[g_Crew[i].grade];
    } else {
        for (k = 0; k < g_Crew[i].count; k++) {
            int v = g_Crew[i].list[k];
            if (v == t[0] || v == t[1] || v == t[2])
                *out = g_56f220[g_Crew[i].grade];
        }
    }
}

// FUNCTION: SH3 0x0041be00
void CPageBarracks::TargetBonuses(int i, float* out, int cat)
{
    SCrewRec* crew = g_Crew; if (crew[i].count != 0) {
        int t[3];
        t[0] = 0;
        t[1] = 0;
        t[2] = 0;
        GetCrewTarget(cat, t);
        if (crew[i].grade == 8)
            TargetBonus(i, cat, t, out);
        if (crew[i].grade == 7)
            TargetBonus(i, cat, t, out + 1);
        if (crew[i].grade == 6)
            TargetBonus(i, cat, t, out + 2);
    }
}

// Marks a crew member as rested (morale and fatigue within the grade's limits) and shows the
// mark.  (name invented)
// FUNCTION: SH3 0x0041bea0
void CPageBarracks::UpdateRestMark(int i, float unused)
{
    SCrewRec* crew = g_Crew;

    float morale = g_56f16c[crew[i].grade];
    if (crew[i].list[6] == 2 || crew[i].list[7] == 3) {
        morale = 1.0f;
        crew[i].m_50 = 1.0f;
    }
    float fat = g_56f1b4[crew[i].grade];
    if (crew[i].list[12] == 8)
        fat *= 1.0f - CareerB()->m_1d9910;
    float low = g_56f148[crew[i].grade];
    if (crew[i].list[11] == 7)
        low *= CareerB()->m_1d9914 + 1.0f;
    // A3-G1-16 (B): the floor plus a tenth (mirror of fat * 0.9); the range width is below the floor for grades 3..8.
    // (One expression: t stays in its x87 register for the compare, as in the original; FLOAT_RESTORE.md.)
    float t = STAB_FIX(FixRestMarkMorale) ? low * 1.1f : (morale - low) * 1.1f;
    int ok;
    if (crew[i].m_50 <= t || crew[i].m_54 >= fat * 0.9f)
        ok = 1;
    else
        ok = 0;
    *(char*)&crew[i].m_ac = (char)ok;
    if (i < 13) {
        m_138c[i]->m_state = ok;
        return;
    }
    m_22b8[i - 13]->m_state = ok;
}

// Clears the "needs rest" mark of record i (officer icon or crew slot).
// FUNCTION: SH3 0x0041bfb0
void CPageBarracks::ClearMark(int i)
{
    g_Crew[i].m_ac = false;
    if (i < 13) {
        m_138c[i]->m_state = 0;
        return;
    }
    m_22b8[i - 13]->m_state = 0;
}

// Effectiveness of one fit crew member (0..1 before bonus):
//   (1 - (1 - F[g]) * fatigue) * ((1 - M[g]) * morale + M[g])
// with F = g_56f1fc and M = g_56f1d8 per grade g (the weight of fatigue and morale), times the
// grade's specialisation bonus g_56f220[g] when HasTarget(i, cat).  0 for an empty or hurt record.
// FUNCTION: SH3 0x0041bff0
float CPageBarracks::CrewSkill(int i, int cat)
{
    float v = 0.0f;
    SCrewRec* crew = g_Crew;
    if (crew[i].id != -1 && crew[i].kind == 0) {

        v = (1.0f - (1.0f - g_56f1fc[crew[i].grade]) * crew[i].m_54) * ((1.0f - g_56f1d8[crew[i].grade]) * crew[i].m_50 + g_56f1d8[crew[i].grade]);
        if (HasTarget(i, cat))
            v *= g_56f220[crew[i].grade];
    }
    return v;
}

// Skill level (0, 0.33, 0.66, 1) of the single crew post k (0, 1) of category 1, against the
// quota thresholds for one man (g_56f064 / g_56f098 / g_56f0cc at the row whose g_56f030 is 1).
// GetSkill stores the two values in the career (+0x6c).  (name invented)
// FUNCTION: SH3 0x0041c070
float CPageBarracks::SonarSkill(int k)
{
    float v = CrewSkill(g_CrewRanges[1].first + k, 1);
    int j;
    for (j = 11; j < 13; j++)
        if (g_56f030[j] == 1)
            break;
    if (!(v < g_56f064[j])) {
        if (v < g_56f098[j])
            return 0.33f;
        if (v < g_56f0cc[j])
            return 0.66f;
        if (v >= g_56f0cc[j])
            return 1.0f;
    }
    return 0.0f;
}

__forceinline bool CPageBarracks::HasQualAt(int r)
{
    if (!CareerB()->m_1fea64)
        return false;
    if (g_Crew[r].m_d0 && m_1354 == 0)
        return true;
    int k = m_3d4;
    if (k != -1 && m_1354 == 1) {
        if (k >= 4)
            k += 2;
        if (g_Crew[r].quals[k])
            return true;
    }
    if (m_3d8 != -1 && m_1354 == 2 && g_Crew[r].m_da[m_3d8])
        return true;
    return false;
}

// Skill level (0, 0.33, 0.66, 1) of the radio crew on watch k (category 10).  (name invented)
// Note: category 10 is the one whose slots depend on the installed AA mounts (GetSpecialType),
// so k is more likely the flak mount (one or two gunners per mount by boat type); GetSkill
// stores the three values in the career (+0x60).
// FUNCTION: SH3 0x0041c110 (case 1/2 sums need the first call in a local; case 0 must stay one expression)
float CPageBarracks::RadioSkill(int k)
{
    extern int g_subVersion;                        // 0x5f6040 (declared again below)
    float v = 0.0f;
    int n = 0;
    int first = g_CrewRanges[10].first;
    switch (k) {
    case 0:
        if (CareerB()->m_boatType == 8) {
            v = CrewSkill(first, 10) + CrewSkill(first + 1, 10);
            n = 2;
        } else {
            v = CrewSkill(first, 10);
            n = 1;
        }
        break;
    case 1:
        if (CareerB()->m_boatType == 8) {
            float a = CrewSkill(first + 2, 10);
            v = CrewSkill(first + 3, 10) + a;
            n = 2;
        } else if (CareerB()->m_boatType == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
            float a = CrewSkill(first + 1, 10);
            v = CrewSkill(first + 2, 10) + a;
            n = 2;
        } else {
            v = CrewSkill(first + 1, 10);
            n = 1;
        }
        break;
    case 2:
        if (CareerB()->m_boatType == 8) {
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
        if (g_56f030[j] == n)
            break;
    if (v < g_56f064[j])
        return 0.0f;
    if (v < g_56f098[j])
        return 0.33f;
    if (v < g_56f0cc[j])
        return 0.66f;
    if (v >= g_56f0cc[j])
        return 1.0f;
    return 0.0f;
}

// The skill value of a crew member (morale and fatigue against the grade tables).
#define PB_SKILL(r) ((1.0f - (1.0f - g_56f1fc[(r).grade]) * (r).m_54) * ((1.0f - g_56f1d8[(r).grade]) * (r).m_50 + g_56f1d8[(r).grade]))
// Clears the rest mark of crew member i (ClearMark's body, written out where the original has it inline).
#define PB_CLEARMARK(i) \
    { g_Crew[i].m_ac = false; if ((i) < 13) m_138c[i]->m_state = 0; else m_22b8[(i) - 13]->m_state = 0; }
// Multiplies sum by the first target bonus above 1.
#define PB_APPLYBONUS(sum, b) \
    { if ((b)[0] > 1.0f) sum *= (b)[0]; else if ((b)[1] > 1.0f) sum *= (b)[1]; else if ((b)[2] > 1.0f) sum *= (b)[2]; }



// The skill level (0, 0.33, 0.66, 1) of crew category cat: the summed skill of its crew and
// officer against the quota tables; *value gets the fraction.  Refreshes the rest marks and
// posts the "low skill" log messages of the watch (categories 3 and 4).  (name from the declaration)
// FUNCTION: SH3 0x0041c310 (one PB_APPLYBONUS after the officer chain; per-arm `sum +=` in the crew loop; crew alias in the cat 2 loop and the cat 3-8 branch; TU map, eighth pass)
float CPageBarracks::GetSkill(int cat, float* value)
{ SCrewRec* crew = g_Crew;
    if (m_38[cat] >= 0.99f || m_68[cat] >= 0.99f) {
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
            (&PB_CAREER(float, 0x60))[k] = RadioSkill(k);
    } else if (cat == 1) {
        for (k = 0; k < 2; k++)
            (&PB_CAREER(float, 0x6c))[k] = SonarSkill(k);
    }
    int i;
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (g_Crew[i].id != -1) {
            if (g_Crew[i].kind == 0) {
                float v = PB_SKILL(g_Crew[i]);
                UpdateRestMark(i, v);
                if (HasTarget(i, cat))
                    sum += v * g_56f220[g_Crew[i].grade];
                else sum += v;
            } else
                PB_CLEARMARK(i)
        }
    }
    if (cat < 2 && g_Crew[cat].id != -1) {
        if (g_Crew[cat].kind == 0) {
            float v = PB_SKILL(g_Crew[cat]);
            UpdateRestMark(cat, v);
            sum += v;
            TargetBonuses(cat, bonus, cat);
        } else
            PB_CLEARMARK(cat)
    } else if (cat == 2) {
        for (i = 2; i < 5; i++) {
            if (crew[i].id != -1) {
                if (crew[i].kind == 0) {
                    float v = PB_SKILL(crew[i]);
                    UpdateRestMark(i, v);
                    sum += v;
                    TargetBonuses(i, bonus, 2);
                } else
                    PB_CLEARMARK(i)
            }
        }
    } else if (cat > 2 && cat < 9 && crew[cat + 2].id != -1) {
        if (crew[cat + 2].kind == 0) {
            float v = PB_SKILL(crew[cat + 2]);
            UpdateRestMark(cat + 2, v);
            sum += v;
            TargetBonuses(cat + 2, bonus, cat);
        } else
            ClearMark(cat + 2);
    } else if ((cat == 9 || cat == 10) && g_Crew[0].id != -1) {
        if (g_Crew[0].kind == 0) {
            float v = PB_SKILL(g_Crew[0]);
            UpdateRestMark(0, v);
            sum += v;
            TargetBonuses(0, bonus, cat);
        } else
            PB_CLEARMARK(0)
    } else if (cat == 11 && g_Crew[11].id != -1) {
        if (g_Crew[11].kind == 0) {
            float v = PB_SKILL(g_Crew[11]);
            UpdateRestMark(11, v);
            sum += v;
            TargetBonuses(11, bonus, 11);
        } else
            ClearMark(11);
    }
    // Applied once for all officer branches: where TargetBonuses did not run, bonus[] is still
    // 1, the tests fold, and the paths skip it (the original's shared tail after `mov ecx,edi;
    // call TargetBonuses`, which the cat == 2 loop joins after the call).
    PB_APPLYBONUS(sum, bonus)
    if (cat != 7 && cat != 6) {
        int q = g_CrewQuota[g_CampaignMode].cat[cat].count;
        int j;
        for (j = 0; j < 12; j++)
            if (g_56f030[j] == q)
                break;
        if (sum < g_56f064[j]) {
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (CareerUnitB()
                    && *(char**)(*(char**)((char*)CareerUnitB() + 0x320) + 4) == (char*)CareerUnitB() + 0x300
                    && cat == 3 && PB_AT(bool, 0x370b)) {
                    PB_AT(bool, 0x370b) = false;
                    char* fmt = MenuStr(0x2cc);
                    STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(0x27f)), MenuStr(0x27f))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(0x27f)))   // UI-12
                    CareerB()->PostLogMessage(m_35dc, 0, (CGameSimView*)g_pGame->m_sim, 1, false, 0);
                }
                if (CareerUnitB()
                    && *(char**)(*(char**)((char*)CareerUnitB() + 0x320) + 4) != (char*)CareerUnitB() + 0x300
                    && cat == 4 && PB_AT(bool, 0x370a)) {
                    PB_AT(bool, 0x370a) = false;
                    char* fmt = MenuStr(0x2cc);
                    STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(0x280)), MenuStr(0x280))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(0x280)))   // UI-12
                    CareerB()->PostLogMessage(m_35dc, 0, (CGameSimView*)g_pGame->m_sim, 0, false, 0);
                }
            }
            *value = sum / g_56f0cc[j];
            return 0.0f;
        }
        if (cat == 3)
            PB_AT(bool, 0x370b) = true;
        else if (cat == 4)
            PB_AT(bool, 0x370a) = true;
        *value = sum / g_56f0cc[j];
        if (*value >= 1.0f)
            *value = 1.0f;
        if (sum < g_56f098[j])
            return 0.33f;
        if (sum < g_56f0cc[j])
            return 0.66f;
        if (sum >= g_56f0cc[j])
            return 1.0f;
        *value = 0.0f; return 0.0f;     // its own copy: cl cross-jumps it into the final one below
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
    PB_AT(MenuItem*, 0x10f0)->m_state = s;
    PB_AT(MenuItem*, 0x10f4)->m_state = s;
    PB_AT(MenuItem*, 0x10f8)->m_state = s;
    PB_AT(MenuItem*, 0x10fc)->m_state = s;
    PB_AT(MenuItem*, 0x1100)->m_state = s;
    PB_AT(MenuItem*, 0x1104)->m_state = s;
    PB_AT(MenuItem*, 0x1144)->m_state = s;
    PB_AT(MenuItem*, 0x1158)->m_state = s;
    PB_AT(MenuItem*, 0x1148)->m_state = s;
    PB_AT(MenuItem*, 0x1108)->m_state = s;
    PB_AT(MenuItem*, 0x1114)->m_state = s;
    PB_AT(MenuItem*, 0x110c)->m_state = s;
    PB_AT(MenuItem*, 0x1118)->m_state = s;
    PB_AT(MenuItem*, 0x1110)->m_state = s;
    PB_AT(MenuItem*, 0x111c)->m_state = s;
    PB_AT(MenuItem*, 0x1120)->m_state = s;
    PB_AT(MenuItem*, 0x1124)->m_state = s;
    PB_AT(MenuItem*, 0x1128)->m_state = s;
    PB_AT(MenuItem*, 0x112c)->m_state = s;
    PB_AT(MenuItem*, 0x1130)->m_state = s;
    PB_AT(MenuItem*, 0x1134)->m_state = s;
    PB_AT(MenuItem*, 0x1138)->m_state = s;
    PB_AT(MenuItem*, 0x113c)->m_state = s;
    PB_AT(MenuItem*, 0x1140)->m_state = s;
    PB_AT(MenuItem*, 0x1154)->m_state = s;
    PB_AT(MenuItem*, 0x114c)->m_state = s;
    PB_AT(MenuItem*, 0x1150)->m_state = s;
    PB_AT(MenuItem*, 0x1160)->m_state = s;
    PB_AT(MenuItem*, 0x1164)->m_state = s;
    PB_AT(MenuItem*, 0xa3c)->m_state = s;
    PB_AT(MenuItem*, 0xa40)->m_state = s;
    PB_AT(MenuItem*, 0x116c)->m_state = s;
    PB_AT(MenuItem*, 0x1168)->m_state = s;
    PB_AT(MenuItem*, 0x3dc)->m_state = s;
    PB_AT(MenuItem*, 0x3e0)->m_state = s;
    PB_AT(MenuItem*, 0x3e4)->m_state = s;
    PB_AT(MenuItem*, 0x3e8)->m_state = s;
    PB_AT(MenuItem*, 0x3f0)->m_state = s;
    PB_AT(MenuItem*, 0x3f4)->m_state = s;
    PB_AT(MenuItem*, 0x2618)->m_state = s;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        m_5ec[4]->m_state = 0;
        return;
    }
    m_5ec[4]->m_state = s;
}
#define PB_SCD_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; zp1 < 0; zp1++) ; for (int zp2 = 0; zp2 < 0; zp2++) ; for (int zp3 = 0; zp3 < 0; zp3++) ; for (int zp4 = 0; zp4 < 0; zp4++) ; for (int zp5 = 0; zp5 < 0; zp5++) ; for (int zp6 = 0; zp6 < 0; zp6++) ; for (int zp7 = 0; zp7 < 0; zp7++) ; for (int zp8 = 0; zp8 < 0; zp8++) ; for (int zp9 = 0; zp9 < 0; zp9++) ; for (int zp10 = 0; zp10 < 0; zp10++) ; for (int zp11 = 0; zp11 < 0; zp11++) ; for (int zp12 = 0; zp12 < 0; zp12++) ; for (int zp13 = 0; zp13 < 0; zp13++) ; for (int zp14 = 0; zp14 < 0; zp14++) ; for (int zp15 = 0; zp15 < 0; zp15++) ; for (int zp16 = 0; zp16 < 0; zp16++) ; for (int zp17 = 0; zp17 < 0; zp17++) ; for (int zp18 = 0; zp18 < 0; zp18++) ; for (int zp19 = 0; zp19 < 0; zp19++) ; for (int zp20 = 0; zp20 < 0; zp20++) ; for (int zp21 = 0; zp21 < 0; zp21++) ; for (int zp22 = 0; zp22 < 0; zp22++) ; for (int zp23 = 0; zp23 < 0; zp23++) ; for (int zp24 = 0; zp24 < 0; zp24++) ; for (int zp25 = 0; zp25 < 0; zp25++) ; for (int zp26 = 0; zp26 < 0; zp26++) ; for (int zp27 = 0; zp27 < 0; zp27++) ;  // FITTED (pin pass): 28 zero-trip loops, each its own local: the IL-local count that ShowCrewDetails' eax/ecx, ebx/ebp and 0/-1 register ties read (codegen-recipes items 92, 94); no code
// Fills the crew view (training page) with crew member r: name, grade, uniform frame,
// specialisations, gauges and the qualification buttons.  `officer` selects the officer
// layout (frame = its picture); `pool` the recruit-pool selection.  (name invented)
// FUNCTION: SH3 0x0041cdc0 (pin pass: MATCH with PB_SCD_PINS on the brace line; without it: same size and block layout; register allocation: eax/ecx swapped in the early stores, sprintf pointer in ebx vs the original's ebp, constants 0/-1 of the clearing loop in ebx/edx swapped)
void CPageBarracks::ShowCrewDetails(SCrewRec* r, int frame, bool officer, bool pool)
{ PB_SCD_PINS 
    if (m_2c38->m_state == 1) {
        m_2c38->m_state = 0;
        m_2c3c->m_state = 0;
        m_2c40->m_state = 0;
    }
    ResetCrewView(true);
    switch (GetLanguage(0)) {
    case 0:
        PB_AT(MenuStatBmpArray*, 0x2618)->m_current = r->kind - 1;
        break;
    case 1:
        switch (r->kind) {
        case 0:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = -1;
            break;
        case 1:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = 2;
            break;
        case 2:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = 3;
            break;
        }
        break;
    case 2:
        switch (r->kind) {
        case 0:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = -1;
            break;
        case 1:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = 4;
            break;
        case 2:
            PB_AT(MenuStatBmpArray*, 0x2618)->m_current = 5;
            break;
        }
        break;
    }
    if (PB_AT(MenuStatBmpArray*, 0x2618)->m_current == -1)
        PB_AT(MenuStatBmpArray*, 0x2618)->m_state = 0;
    PB_AT(MenuItem*, 0x114c)->MenuText::SetText(r->name);
    int id = r->grade + 0xa0; PB_AT(MenuItem*, 0x1150)->MenuText::SetText(MenuStr(id));
    PB_AT(MenuItem*, 0x1164)->m_state = officer != 0;
    m_1160->m_state = PB_AT(MenuItem*, 0x1164)->m_state;
    PB_AT(MenuItem*, 0xa40)->m_state = officer == 0;
    PB_AT(MenuItem*, 0xa3c)->m_state = PB_AT(MenuItem*, 0xa40)->m_state;
    float v = r->m_a0 / g_56f244[8];
    if (v > 1.0f)
        v = 1.0f;
    PB_AT(CBarracksBar*, 0x3f0)->m_value = v;
    PB_AT(CBarracksBar*, 0x3f4)->m_value = r->m_exp / g_56f2f8[r->grade == 8 ? 8 : r->grade + 1] > 1.0f
        ? 1.0f : r->m_exp / g_56f2f8[r->grade == 8 ? 8 : r->grade + 1];
    PB_AT(CBarracksBar*, 0x1168)->m_value = r->m_50;
    PB_AT(CBarracksBar*, 0x116c)->m_value = 1.0f - r->m_54;
    if (!officer) {
        if (!pool) {
            if (m_748 != -1)
                PB_AT(MenuStatBmpArray*, 0xa3c)->m_current = 0;
            else
                PB_AT(MenuStatBmpArray*, 0xa3c)->m_current = 1;
            if (m_748 != -1)
                PB_AT(MenuStatBmpArray*, 0xa40)->m_current = r->grade - 3;
            else
                PB_AT(MenuStatBmpArray*, 0xa40)->m_current = r->grade + 3;
            int w = r->grade > 2 ? 12 : 15;
            PB_AT(MenuItem*, 0xa40)->MoveTo(m_30c + 24.0f, m_310 - 143.0f, (float)w, 32.0f, 0);
        } else {
            if (m_1340 != -1)
                PB_AT(MenuStatBmpArray*, 0xa3c)->m_current = 0;
            else if (m_1344 != -1)
                PB_AT(MenuStatBmpArray*, 0xa3c)->m_current = 1;
            if (m_1340 != -1)
                PB_AT(MenuStatBmpArray*, 0xa40)->m_current = r->grade - 3;
            else if (m_1344 != -1)
                PB_AT(MenuStatBmpArray*, 0xa40)->m_current = r->grade + 3;
        }
        PB_AT(MenuItem*, 0x1154)->m_state = 0;
        PB_AT(MenuItem*, 0x10f8)->m_state = 0;
        PB_AT(MenuItem*, 0x10f0)->m_state = 0;
    } else {
        PB_AT(MenuStatBmpArray*, 0x1160)->m_current = frame;
        PB_AT(MenuStatBmpArray*, 0x1164)->m_current = r->grade - 6;
        PB_AT(MenuItem*, 0x1154)->m_state = 0;
        PB_AT(MenuItem*, 0x10f8)->m_state = 0;
    }
    sprintf(&PB_AT(char, 0x1170), "%0.f / %0.f", r->m_exp, g_56f2f8[r->grade == 8 ? 8 : r->grade + 1]);
    PB_AT(MenuItem*, 0x1144)->MenuText::SetText(&PB_AT(char, 0x1170));
    PB_AT(MenuItem*, 0x1144)->m_w = 100.0f;
    sprintf(&PB_AT(char, 0x11a2), "%d", r->m_40);
    PB_AT(MenuItem*, 0x1158)->MenuText::SetText(&PB_AT(char, 0x11a2));
    sprintf(&PB_AT(char, 0x11d4), "%.0f", r->m_3c);
    PB_AT(MenuItem*, 0x1148)->MenuText::SetText(&PB_AT(char, 0x11d4));
    if (r->count > 3)
        r->count = 3;
    int i;
    for (i = 0; i < r->count; i++) {
        int id = r->list[i] + 0x16d; (&PB_AT(MenuItem*, 0x1108))[i]->MenuText::SetText(MenuStr(id));
        (&PB_AT(MenuStatBmpArray*, 0x1114))[i]->m_current = r->list[i];
        if (!officer) {
            (&PB_AT(MenuItem*, 0x1108))[i]->m_state = 1;
            PB_AT(MenuItem*, 0x10f0)->m_state = 1;
        }
    }
    for (i = r->count; i < 3; i++) {
        (&PB_AT(MenuItem*, 0x1108))[i]->m_state = 0;
        (&PB_AT(MenuStatBmpArray*, 0x1114))[i]->m_current = -1;
    }
    float f54 = r->m_54;
    float morale = r->m_50;
    if (r->list[6] == 2 || r->list[7] == 3)
        morale = 1.0f;
    float fat = 1.0f - f54;
    if (fat > 0.0f && fat < 0.0125f)
        fat = 0.0125f;
    PB_AT(CBarracksBar*, 0x116c)->m_value = fat;
    if (morale > 0.0f && morale < 0.0125f)
        morale = 0.0125f;
    PB_AT(CBarracksBar*, 0x1168)->m_value = morale;
    PB_AT(MenuItem*, 0x115c)->m_state = 0;
    for (i = 0; i < 9; i++) {
        m_1120[i]->m_state = 1;
        ((MenuStatBmpArray*)m_1120[i])->m_current = 1;
        m_1120[i]->SetLabelText((char*)"", true);
    }
    int t[3];
    t[0] = 3;
    t[1] = 4;
    t[2] = 5;
    for (i = 4; i < 13; i++) {
        int q = r->list[i];
        int j;
        for (j = 0; j < 3; j++)
            if (q == t[j])
                break;
        if (j < 3) {
            if (j != 0)
                m_1120[3]->m_state = 0;
            if (j != 1)
                m_1120[4]->m_state = 0;
            if (j != 2)
                m_1120[5]->m_state = 0;
        }
        if (q >= 0 && q < 9) {
            ((MenuStatBmpArray*)m_1120[q])->m_current = 0;
            if (g_MenuFocus_p3 == m_1120[q])
                m_1120[q]->SetLabelString(q + 0x14a);
        }
    }
    int n = 0;
    if (m_1120[3]->m_state == 1)
        n = 1;
    if (m_1120[4]->m_state == 1)
        n++;
    if (m_1120[5]->m_state == 1)
        n++;
    if (n > 1) {
        m_1120[4]->m_state = 0;
        m_1120[5]->m_state = 0;
    }
}

// Shows 12 entries of a recruit pool list from index a (mode 0: crew with up to three
// qualification icons, 1: officers e[32..], 2: petty officers e[62..]).
// STUB: SH3 0x0041d4a0 (same size and block layout; register allocation: the original keeps this in ebp and the pool in edi, ours this in edi and a in ebp)
void CPageBarracks::ShowPoolRange(int n, int a, int mode)
{
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (a >= 0) {
        int j;
        for (j = 0; j < 9; j++)
            PB_AT(MenuStatBmpArray*, 0x1208 + j * 4)->m_state = 0;
        int i = a;
        for (int k = 0; k < 12; k++, i++) {
            int on;
            int g;
            on = i < n; if (mode == 0) {   // FITTED: length device (with the else arm's on, the m_9dc state forms and the grade store behind the j loop: 811 -> 798 = sh3.exe)
                if (PB_POOL_ICON_OK(k + a)) {   // SH3A-47 (B, FixPoolListBounds): m_614[32..] is m_694[]
                MenuStatBmpArray** it = &m_614[k + a]; (*it)->MoveTo(m_754[k], m_7d4[k], 32.0f, 40.0f, 0.0f);
                on = i < n;
                (*it)->m_state = on;
                }
                m_95c[k]->m_state = 0;
                m_694[k]->m_state = on;
                m_9dc[k]->m_state = 0;
            } else {
                // FITTED: length device: on is the value computed above (the same i < n)
                m_95c[k]->m_state = on;
                m_614[k]->m_state = 0;
                m_694[k]->m_state = 0;
            }
            switch (mode) {
            case 0:
                for (j = 0; j < 3; j++) {
                    if (j >= p->e[i].count || k * 3 + j >= 9)
                        break;
                    int v = 0;
                    if (i < n)
                        v = p->e[i].list[j] >= 0;
                    PB_AT(MenuStatBmpArray*, 0x1208 + (k * 3 + j) * 4)->m_state = v;
                    PB_AT(MenuStatBmpArray*, 0x1208 + (k * 3 + j) * 4)->m_current = p->e[i].count != 0 ? p->e[i].list[j] : -1;
                    if (PB_AT(MenuStatBmpArray*, 0x1208 + (k * 3 + j) * 4)->m_current == -1)
                        PB_AT(MenuStatBmpArray*, 0x1208 + (k * 3 + j) * 4)->m_state = 0;
                }
                m_694[k]->m_current = p->e[i].grade - 6;   // FITTED: length device (sh3.exe stores it before the j loop; other objects, same values)
                break;
            case 1:
                m_9dc[k]->m_state = on & (p->e[32 + i].grade >= 3);   // FITTED: length device (= grade < 3 ? 0 : on, on is 0 / 1)
                m_9dc[k]->m_current = p->e[32 + i].count != 0 ? p->e[32 + i].list[0] : -1;
                if (m_9dc[k]->m_current == -1)
                    m_9dc[k]->m_state = 0;
                g = p->e[32 + i].grade - 3;
                m_a0c[k]->m_current = g;
                m_a0c[k]->m_state = on;
                break;
            case 2:
                m_9dc[k]->m_state = on & (p->e[PB_POOL_REC(62 + i)].grade >= 3);   // FITTED: length device (= grade < 3 ? 0 : on); SH3A-47 (A): hidden rows past e[120]
                m_9dc[k]->m_current = p->e[PB_POOL_REC(62 + i)].count != 0 ? p->e[PB_POOL_REC(62 + i)].list[0] : -1;
                if (m_9dc[k]->m_current == -1)
                    m_9dc[k]->m_state = 0;
                g = p->e[PB_POOL_REC(62 + i)].grade + 3;
                m_a0c[k]->m_current = g;
                m_a0c[k]->m_state = on;
                break;
            }
        }
    }
}
#define PB_UO_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; zp1 < 0; zp1++) ; for (int zp2 = 0; zp2 < 0; zp2++) ; for (int zp3 = 0; zp3 < 0; zp3++) ; for (int zp4 = 0; zp4 < 0; zp4++) ; for (int zp5 = 0; zp5 < 0; zp5++) ; for (int zp6 = 0; zp6 < 0; zp6++) ; for (int zp7 = 0; zp7 < 0; zp7++) ; for (int zp8 = 0; zp8 < 0; zp8++) ; for (int zp9 = 0; zp9 < 0; zp9++) ; for (int zp10 = 0; zp10 < 0; zp10++) ; for (int zp11 = 0; zp11 < 0; zp11++) ; for (int zp12 = 0; zp12 < 0; zp12++) ; for (int zp13 = 0; zp13 < 0; zp13++) ; for (int zp14 = 0; zp14 < 0; zp14++) ; for (int zp15 = 0; zp15 < 0; zp15++) ; for (int zp16 = 0; zp16 < 0; zp16++) ; for (int zp17 = 0; zp17 < 0; zp17++) ; for (int zp18 = 0; zp18 < 0; zp18++) ;  // FITTED (pin pass): 19 zero-trip loops, each its own local: the IL-local count that UpdateOfficer's ebx/edx tie reads (codegen-recipes items 92, 94); no code
// FUNCTION: SH3 0x0041d7c0 (pin pass: MATCH with PB_UO_PINS on the brace line; without it ebx/edx are swapped for m_1358[i] and kind*2+1)
void CPageBarracks::UpdateOfficer(int i)
{ PB_UO_PINS 
    if (g_Crew[i].id != -1) {
        m_1358[i]->m_state = 1;
        m_1358[i]->m_barFrame = 2;
        int v = g_Crew[i].kind * 2;
        MenuStatBmpArray* b = m_1358[i];
        if (b->m_current != v + 1 || m_133c == -1) {
            if (HasQualAt(i))
                v = 6;
            m_1358[i]->m_current = v;
        }
        m_138c[i]->m_state = g_Crew[i].m_ac ? 1 : 0;
    } else {
        if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()
            && (g_pGame->m_sim->m_career->m_1da484 || i != 0))
            m_1d38[i]->m_state = 1;
        m_1358[i]->m_state = 0;
        m_1358[i]->m_barFill = 0;
        m_138c[i]->m_state = 0;
    }
}

// Takes crew member i out of service for good: kind 2, morale and fatigue 0, m_a0 = -1, rest
// mark cleared, the counter m_2c (mirrored in g_5fd310) incremented, and his 3D figure detached
// from the boat's dummy slots (command room CH slots for category 2, RA slots for category 1,
// the UZO / deck slots for categories 0, 9, 10).  Most likely the "killed" path (inferred).
// FUNCTION: SH3 0x0041d950
void CPageBarracks::RefreshCrew(int i)
{
    SCrewRec* crew = g_Crew;
    crew[i].m_a0 = -1.0f;
    crew[i].kind = 2;
    crew[i].m_54 = 0;
    crew[i].m_50 = 0;
    crew[i].m_ac = false;
    g_5fd310 = ++m_2c;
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
}

// Loses crew member i outright (RefreshCrew) unless he is already lost (health m_a0 < 0); a
// wounded member (m_a0 exactly 0) also leaves the wounded counter m_28 / g_5fd30c.
// FUNCTION: SH3 0x0041da30
void CPageBarracks::RefreshCrewIfDue(int i)
{
    SCrewRec* crew = g_Crew;
    if (crew[i].id != -1) {
        if (STAB_FIX(FixWoundedCounter)) {   // A3-G1-15 (B): a wounded man (kind 1) leaves the wounded counter whatever his health; a healing one has m_a0 >= 1
            if (crew[i].kind == 1) {
                g_5fd30c = --m_28;
                RefreshCrew(i);
            } else if (crew[i].kind != 2 && crew[i].m_a0 >= 0.0f)
                RefreshCrew(i);
            return;
        }
        if (crew[i].m_a0 > 0.0f)
            RefreshCrew(i);
        else if (crew[i].m_a0 == 0.0f) {
            g_5fd30c = --m_28;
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
// doubled when gameplay setting [5] is 0, and 0 while career flag m_1fea5c is set.  Decay and
// DecayMorale subtract the same rate / 60 per call from a 0..1 value (repair progress), clamped at 0.
// FUNCTION: SH3 0x0041db40
float CPageBarracks::FatigueRate(float dt)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (g_pGame->m_sim->m_career->m_1fea5c)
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
// FITTED (codegen-recipes item 26): `int u = 60; if (u) s -= m * u;` reproduces cl's join-merged
// imul -0x3c/add form and the m/s registers; the original spelling is unknown.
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
        m_2714[i + 10]->m_state = 1;
    else
        m_2714[i + 10]->m_state = 0;
    if (b >= 0.0f) {
        m_2890[i - 1]->m_state = 1;
        m_2a60[i - 1]->m_state = 1;
        m_2a40[i - 1]->m_state = 1;
        m_2c10[i - 1]->m_state = 1;
        CCareer* c = g_pGame->m_sim->m_career;
        float t = c->m_74[i];
        if (g_541c6c == i)
            t += c->m_74[11];
        float rate = FatigueRate(t);
        if (rate > 0.0f) {
            if (b > 0.0f)
                FormatTime(b / rate * 60.0f, m_28b0[i - 1]);
            else {
                m_2890[i - 1]->m_state = 0;
                m_2a40[i - 1]->m_state = 0;
            }
        } else {
            m_2890[i - 1]->m_state = 0;
            m_2a40[i - 1]->m_state = 0;
        }
        if (extra > 0.0f)
            FormatTime(extra, m_2a80[i - 1]);
    } else {
        m_2890[i - 1]->m_state = 0;
        m_2a60[i - 1]->m_state = 0;
        m_2a40[i - 1]->m_state = 0;
        m_2c10[i - 1]->m_state = 0;
    }
    m_2714[i + 10]->m_barFill = v > 0.0f && v < 8.0f / 53.0f ? 8.0f / 53.0f : v;
    m_2714[i + 10]->m_barFrame = 0;
    m_2714[i + 10]->m_current = -1;
    m_2714[i + 10]->m_barVertical = false;
    m_68[i] = v;
}

// Page title: menu string 0xf5 + k (the view's name) and string 0x29, tab-separated.
// FUNCTION: SH3 0x0041de80
void CPageBarracks::SetTitle(int k)
{
    char* a = MenuStr(k + 0xf5);
    sprintf(m_2850, "%s`T125`%s", a, MenuStr(0x29));
}

// FUNCTION: SH3 0x0041ded0
void CPageBarracks::DecayMorale(float dt, int j)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_career->m_1fea5c) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            m_38[j] -= d * (1.0f / 60.0f);
            if (m_38[j] < 0.0f)
                m_38[j] = 0.0f;
        }
    }
}

// FUNCTION: SH3 0x0041df60
void CPageBarracks::Decay(float dt, float* v)
{
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_career->m_1fea5c) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            *v -= CP_BARRACKS_DECAY_STEP(d * (1.0f / 60.0f), v);
            if (*v < 0.0f)
                *v = 0.0f;
        }
    }
}

// Log entry of special item k (g_566960 type): the slot/kind and the string id.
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
    *slot = t[g_566960[k]];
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
    *text = t[g_566960[k]];
}

// Gauge frame of a skill value: 2/5/8 by thresholds (0.5/0.9 for crew, 0.6/0.99 for officers),
// +2 when the category is qualified (crew) or is the selected officer (g_541c6c).  (name invented)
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
            if (CareerB()->m_1da447[k])
                *frame += 2;
        } else {
            if (v < 0.6f)
                *frame = 2;
            else if (v < 0.99f)
                *frame = 5;
            else if (v >= 0.99f)
                *frame = 8;
            if (k == g_541c6c)
                *frame += 2;
        }
    }
}

// Daily morale recovery of a category's crew (kind 0) and of its officer (g_crew[cat + 2]),
// capped by grade; crew marked list[6] == 2 or list[7] == 3 go to 1.0.
// FUNCTION: SH3 0x0041e2e0 (record pointer idiom: crew[cat + 2].f through the crew alias; MATCH since the RP13 pass, annotation updated in the eleventh pass)
void CPageBarracks::UpdateCategoryIcon(int cat)
{
    for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        SCrewRec* r = &g_Crew[i];
        if (r->id != -1 && r->kind == 0) {
            r->m_50 = g_56f100[r->grade] + r->m_50;
            float cap = g_56f16c[r->grade];
            if (r->list[6] == 2 || r->list[7] == 3) {
                r->m_50 = 1.0f;
                cap = 1.0f;
            }
            if (cap < r->m_50)
                r->m_50 = cap;
        }
    }
    SCrewRec* crew = g_Crew;
    if (crew[cat + 2].id != -1 && crew[cat + 2].kind == 0) {
        crew[cat + 2].m_50 = g_56f100[crew[cat + 2].grade] + crew[cat + 2].m_50;
        float cap = g_56f16c[crew[cat + 2].grade];
        if (crew[cat + 2].list[6] == 2 || crew[cat + 2].list[7] == 3) {
            crew[cat + 2].m_50 = 1.0f;
            cap = 1.0f;
        }
        if (cap < crew[cat + 2].m_50)
            crew[cat + 2].m_50 = cap;
    }
}

// Sets the crew sort mode (s_547088: sorted by watch) and the frames of the six sort buttons.
// FUNCTION: SH3 0x0041e3f0
void CPageBarracks::SetSortMode(bool b)
{
    s_547088 = b;
    m_13c0[0]->m_current = 1;
    m_13c0[1]->m_current = m_13c0[2]->m_current = !b;
    m_13c0[3]->m_current = m_13c0[4]->m_current = m_13c0[5]->m_current = b != 0;
}

// Colours item picture t of the damage view by its state v (0..1): the career's three tints
// (+0x1feb0c below 0.6, +0x1feb1c below 0.99, +0x1feb2c from 0.99), or hides it and resets the
// tint to white when `on` is false.
// FUNCTION: SH3 0x0041e480 (pb20, helper hP: the tint copy written in each arm, no Quat* local)
void CPageBarracks::SetItemColor(int t, bool on, float v)
{
    if (on) {
        if (t == 3 && PB_CAREER(int, 0x1d9ea0) > 0)
            m_2664[3]->m_state = 1;
        // (one copy per arm, as sh3.exe 0x41e480)
        if (v < 0.6f)
            *(Quat*)m_2664[t]->m_tint = PB_CAREER(Quat, 0x1feb0c);
        else if (v < 0.99f)
            *(Quat*)m_2664[t]->m_tint = PB_CAREER(Quat, 0x1feb1c);
        else
            *(Quat*)m_2664[t]->m_tint = PB_CAREER(Quat, 0x1feb2c);

        if (t != 0x12 && t != 0x14 && g_CampaignMode == 3)
            m_2664[t]->m_state = 1;
    } else {
        m_2664[t]->m_state = 0;
        ColorToQuat(0xffffffff, *(Quat*)m_2664[t]->m_tint, true);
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
        if (g_Crew[k].id != -1 && g_Crew[k].kind == 0) {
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
        if (g_MenuFocus_p3 && IsFocusInside() && g_MenuFocus_p3->IsKindOf(0x407) && m_1d34)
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
inline void PB_Late(); inline void PB_Late2();   // FITTED (emission order, pb20): every function from ResetFigure on calls PB_Late (defined on the last line, no code): they are end-phase as in sh3.exe, whose ??_E adjustor thunks follow Draw

// Recruit generation helpers (used by ShowCrewPage).  ResetFigure burns 31 random numbers
// (sh3.exe does; the results are unused) and clears the figure's patrol count m_2c.
// FUNCTION: SH3 0x0041e700
void ResetFigure(SBarracksFigure* f, int i, int unused)
{ PB_Late();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    f[i].m_2c = 0;
}

// Fills the attributes of recruit figure i: a specialisations (b, c), renown d, experience e,
// m_30 from the grade table g_56f244, morale g, fatigue h, m_58 = k.
// FUNCTION: SH3 0x0041e760 (written f[i].x at every access: a pointer local gives imul esi / add esi instead of imul eax / lea esi,[eax+edx])
void InitFigure(SBarracksFigure* f, int i, int a, int b, int c, float d, int e, float unused, float g, float h, int k)
{ PB_Late();
    f[i].m_24 = a;
    if (f[i].m_24) {
        f[i].m_18 = b;
        f[i].m_1c = c;
    } else {
        f[i].m_18 = -1;
        f[i].m_1c = -1;
    }
    f[i].m_34 = d;
    f[i].m_38 = e;
    ResetFigure(f, i, f[i].m_8);
    f[i].m_30 = g_56f244[f[i].m_8];
    f[i].m_10 = g;
    f[i].m_14 = h;
    f[i].m_58 = k;
}

// Draws a new first name (0..79) for figure i; *time = 0 restarts the caller's loop.
// FUNCTION: SH3 0x0041e7e0
void RandomFigureFrame(SBarracksFigure* f, int* frame, int i, int* time)
{ PB_Late();
    *frame = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
    *time = 0;
    f[i].m_4 = *frame;
}

// Re-rolls the frame of a figure whose crew member (first name *frame, surname `last` of the
// mode's table) is already on board.  (name invented)
// FUNCTION: SH3 0x0041e830 (record pointer idiom, item 13: the crew alias in index form in all three loops; TU map, seventh pass)
void MatchFigureName(SBarracksFigure* f, int last, int* frame, int i, int mode)
{ PB_Late();
    switch (mode) {
    case 0:
        for (mode = 0; mode < 13; mode++) {
            SCrewRec* crew = g_Crew;
            if (crew[mode].id != -1 && strstr(crew[mode].name, g_CrewFirstNames[*frame])
                && strstr(crew[mode].name, g_CrewSurnamesA[last]))
                RandomFigureFrame(f, frame, i, &mode);
        }
        break;
    case 1:
        for (mode = 13; mode < 121; mode++) {
            SCrewRec* crew = g_Crew;
            if (crew[mode].id != -1 && strstr(crew[mode].name, g_CrewFirstNames[*frame])
                && strstr(crew[mode].name, g_CrewSurnamesB[last]))
                RandomFigureFrame(f, frame, i, &mode);
        }
        break;
    case 2:
        for (mode = 13; mode < 121; mode++) {
            SCrewRec* crew = g_Crew;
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
{ PB_Late();
    int i = 0;
    int miss = 0;
    for (i = 0; i < n; i++) {
        if (f[i].m_0 == *last) {
            *last = (int)(19.0 * (Random32() * 2.3283064365386963e-10));
            if (unique) {
                for (;;) {
                    int v = (int)(80.0 * (Random32() * 2.3283064365386963e-10));
                    *frame = v;
                    for (int j = 0; j < n; j++) {
                        if (f[j].m_4 != v) {
                            f[n].m_4 = v;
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

// Picks a free name (first, last) from the pool (refilled from the table when empty), a face
// and the random attributes of a new crew member.  (name invented)
// FUNCTION: SH3 0x0041eb40 (pb20, helper hP: cnt read back through *first, which makes cl store it into the dead argument slot before the second Random32 as sh3.exe)
void PickCrewName(bool officer, SCrewNameTable t, SCrewNamePool* pool, int* first, int* last,
                  int* a, int* face, bool* b, int* c, int* d)
{ PB_Late();
    int n = 0;
    int i;
    for (i = 0; i < pool->n; i++)
        if (pool->first[i] == -1 && pool->last[i] == -1)
            n++;
    if (pool->n == n) {
        if (officer)
            FillNamePool(*(SCrewNameTable*)((char*)CareerB() + 0x1bc32c), pool);
        else
            FillNamePool(*(SCrewNameTable*)((char*)CareerB() + 0x1c42e0), pool);
    }
    int f = (int)(t.n * (Random32() * 2.3283064365386963e-10));
    *first = f;
    int cnt = t.nLast[*first];   // pb20 (helper hP): read back through *first (sh3.exe stores cnt before the second Random32)
    int l = (int)(cnt * (Random32() * 2.3283064365386963e-10));
    *last = l;
    for (i = 0; i < pool->n; i++) {
        if (*first == pool->first[i] && l == pool->last[i]) {
            pool->first[i] = -1;
            pool->last[i] = -1;
            break;
        }
    }
    if (i == pool->n) {
        for (i = 0; i < pool->n; i++) {
            if (pool->first[i] != -1 && pool->last[i] != -1) {
                *first = pool->first[i];
                *last = pool->last[i];
                pool->first[i] = -1;
                pool->last[i] = -1;
                break;
            }
        }
    }
    *a = 0;
    *face = (int)(t.nFaces * (Random32() * 2.3283064365386963e-10));
    *b = (int)(3.0 * (Random32() * 2.3283064365386963e-10)) != 0;
    *c = 0;
    *d = 0;
}

// ---- ShowCrewPage (0x41ed70).  Spelling aids (not original): BK_RND() is the uniform
// [0, 1) draw that RandomInt/RandomFloat compute; ResetFigureInl is ResetFigure (0x41e700)
// written inline (the original expands it in the loops of the first two blocks and calls it
// elsewhere).
#define BK_RND() (Random32() * 2.3283064365386963e-10)
inline float RandomFloatInl(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    float r = (hi - lo) * BK_RND(); return r + lo;
}
inline void ResetFigureInl(SBarracksFigure* f, int i)
{
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    Random32(); Random32(); Random32(); Random32(); Random32(); Random32(); Random32();
    f[i].m_2c = 0;
}

// Generates a new recruit pool: the officers/petty officers (4..7, pool count m_0), the
// sailors of the first list (10..19, nA) and of the second list (10..19, nB), each with a
// figure (name, grade, specialisations, face), then fills the pool records.  (name invented)
// STUB: SH3 0x0041ed70 (body complete, same size and frame; the list counts nA/nB and the loop's fa/fb are their own variables (item 29); the lists' (float)n and limit terms are written in the tests: cl hoists them after the loop guard, as the original; FITTED: `fj` at function scope, the second list's own `int i`; pb17: the officer loop's second `full ? n - 1 : n` is written in its test (no reassignment of m): n and m in the original's slot groups; left: the second list's fj (orig with m, a split there moves i/n), the list-A loop test (orig `cmp n,1; jl` / `lea ecx,[j+1]; cmp; jle`))
void CPageBarracks::ShowCrewPage()
{ PB_Late();
    SBarracksFigure f[32];
    SCrewNamePool pool;
    int k = 0;
    int i; float fj;
    int n = (int)RandomFloatInl(4.0f, 7.3f);
    g_CrewPools[g_CrewPoolSel].m_0 = n;
    int last = (int)(26.0 * BK_RND());
    f[0].m_0 = last;
    int frame = (int)(80.0 * BK_RND());
    f[0].m_4 = frame;
    MatchFigureName(f, last, &frame, 0, 0);
    BuildNamePool(&pool, 0);
    PickCrewName(true, *CrewNameTable(), &pool, &f[0].m_3c, &f[0].m_40, &f[0].m_44, &f[0].m_48,
                 &f[0].m_4c, &f[0].m_50, &f[0].m_54);
    int g = (int)RandomFloatInl(7.0f, 8.9f);
    f[0].m_8 = g;
    f[0].m_28 = (int)(3.0 * BK_RND());
    int full = 0;   // FITTED: length device (sh3.exe: a bool, byte slot); with the ternary below gives 4341
    if (g == 8) {
        f[0].m_24 = 3;
        f[0].m_18 = (int)(2.5 * BK_RND());
        f[0].m_1c = (int)RandomFloatInl(4.0f, 8.5f);
        f[0].m_34 = 500.0f;
        f[0].m_38 = 500;
        ResetFigure(f, 0, g);
        f[0].m_30 = g_56f244[f[0].m_8];
        f[0].m_10 = 0.8f;
        f[0].m_14 = 0;
        f[0].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
        f[0].m_20 = (int)RandomFloatInl(4.0f, 8.5f);
        while (f[0].m_20 == f[0].m_1c)
            f[0].m_20 = (int)RandomFloatInl(4.0f, 8.5f);
        full = 1;
    } else {
        f[0].m_24 = 2;
        f[0].m_18 = (int)(2.5 * BK_RND());
        f[0].m_1c = (int)RandomFloatInl(4.0f, 8.5f);
        f[0].m_34 = 400.0f;
        f[0].m_38 = 400;
        ResetFigure(f, 0, g);
        f[0].m_30 = g_56f244[f[0].m_8];
        f[0].m_10 = 0.8f;
        f[0].m_14 = 0;
        f[0].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
    }
    for (i = 1; i < n; i++) {
        last = (int)(26.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        int m = full ? n - 1 : n;
        float fk = (float)k;
        if (fk < (float)m * 0.1f + 1.0f)
            f[i].m_8 = 7;
        else
            f[i].m_8 = 6;
        PickFigureName(f, &last, &frame, i, 0);
        f[i].m_0 = last;
        f[i].m_4 = frame;
        PickCrewName(true, *CrewNameTable(), &pool, &f[i].m_3c, &f[i].m_40, &f[i].m_44, &f[i].m_48,
                     &f[i].m_4c, &f[i].m_50, &f[i].m_54);
        // (full ? n - 1 : n in the test)
        if ((float)(full ? n - 1 : n) * 0.1f + 1.0f > fk) {
            f[i].m_8 = 7;
            f[i].m_24 = 2;
            f[i].m_18 = (int)(2.5 * BK_RND());
            f[i].m_1c = (int)RandomFloatInl(4.0f, 8.5f);
            f[i].m_34 = 400.0f;
            f[i].m_38 = 400;
            ResetFigureInl(f, i);
            f[i].m_30 = g_56f244[7];
            f[i].m_10 = 0.8f;
            f[i].m_14 = 0;
            f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
        } else {
            f[i].m_8 = 6;
            int b = i == 4 ? 0 : (int)RandomFloatInl(4.0f, 8.5f);
            f[i].m_24 = 1;
            f[i].m_18 = b;
            f[i].m_1c = 0;
            f[i].m_34 = 0.0f;
            f[i].m_38 = 300;
            ResetFigureInl(f, i);
            f[i].m_30 = g_56f244[6];
            f[i].m_10 = 0.8f;
            f[i].m_14 = 0;
            f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
        }
        f[i].m_28 = (int)(3.0 * BK_RND());
        k++;
    }
    GenerateCrew(n, 0, 2, f, g_CrewFirstNames, g_CrewSurnamesA);

    // The first sailor list.
    int nA = (int)RandomFloatInl(10.0f, 20.0f);
    g_CrewPools[g_CrewPoolSel].nA = nA;
    last = (int)(20.0 * BK_RND());
    f[0].m_0 = last;
    frame = (int)(80.0 * BK_RND());
    f[0].m_4 = frame;
    MatchFigureName(f, last, &frame, 0, 1);
    BuildNamePool(&pool, 1);
    PickCrewName(false, *(SCrewNameTable*)((char*)CareerB() + 0x1c42e0), &pool, &f[0].m_3c, &f[0].m_40,
                 &f[0].m_44, &f[0].m_48, &f[0].m_4c, &f[0].m_50, &f[0].m_54);
    f[0].m_8 = 5;
    float fa = RandomFloatInl(1.0f, 9.2f);
    float fb = (float)(8.5 * BK_RND());
    f[0].m_24 = (int)BK_RND();
    if (f[0].m_24) {
        f[0].m_18 = (int)fb;
        f[0].m_1c = 0;
    } else {
        f[0].m_18 = -1;
        f[0].m_1c = -1;
    }
    f[0].m_34 = 200.0f;
    f[0].m_38 = 200;
    ResetFigure(f, 0, 5);
    f[0].m_30 = g_56f244[f[0].m_8];
    f[0].m_10 = 0.7f;
    f[0].m_14 = 0;
    f[0].m_58 = (int)fa;
    // (float)nA and (float)nA * 0.05f are loop invariants of the tests below; cl hoists
    // them after the loop guard (the original's fild nA / fstp after `cmp nA, 1; jl`).
    for (int j = 0; j < nA; j++) {
        i = j + 1;
        last = (int)(20.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        fj = (float)j;
        f[i].m_8 = fj < (float)nA * 0.05f ? 5
            : (float)nA * 0.25f + 1.0f > fj ? 4
            : 3;
        // FITTED: length device: the if / else-if chain of sh3.exe written as a ternary
        // (same compares in the same order, same stores); with `int full` above gives the
        // original's 4341 bytes.
        PickFigureName(f, &last, &frame, i, 1);
        f[i].m_0 = last;
        f[i].m_4 = frame;
        PickCrewName(false, *(SCrewNameTable*)((char*)CareerB() + 0x1c42e0), &pool, &f[i].m_3c, &f[i].m_40,
                     &f[i].m_44, &f[i].m_48, &f[i].m_4c, &f[i].m_50, &f[i].m_54);
        if (fj < (float)nA * 0.05f) {
            f[i].m_8 = 5;
            float fa = RandomFloatInl(1.0f, 9.2f);
            float fb = (float)(8.5 * BK_RND());
            f[i].m_24 = (int)BK_RND();
            if (f[i].m_24) {
                f[i].m_18 = (int)fb;
                f[i].m_1c = 0;
            } else {
                f[i].m_18 = -1;
                f[i].m_1c = -1;
            }
            f[i].m_34 = 200.0f;
            f[i].m_38 = 200;
            ResetFigureInl(f, i);
            f[i].m_30 = g_56f244[5];
            f[i].m_10 = 0.7f;
            f[i].m_14 = 0;
            f[i].m_58 = (int)fa;
        } else {
            f[i].m_24 = 0;
            if ((float)nA * 0.25f + 1.0f > fj) {
                f[i].m_8 = 4;
                f[i].m_18 = -1;
                f[i].m_1c = -1;
                f[i].m_34 = 150.0f;
                f[i].m_38 = 150;
                ResetFigureInl(f, i);
                f[i].m_30 = g_56f244[4];
                f[i].m_10 = 0.7f;
                f[i].m_14 = 0;
                f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
            } else {
                f[i].m_8 = 3;
                f[i].m_18 = -1;
                f[i].m_1c = -1;
                f[i].m_34 = 0.0f;
                f[i].m_38 = 100;
                ResetFigureInl(f, i);
                f[i].m_30 = g_56f244[3];
                f[i].m_10 = 0.7f;
                f[i].m_14 = 0;
                f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
            }
        }
    }
    GenerateCrew(nA, 0x20, 1, f, g_CrewFirstNames, g_CrewSurnamesB);

    // The second sailor list.
    int nB = (int)RandomFloat(10.0f, 20.0f);
    g_CrewPools[g_CrewPoolSel].nB = nB;
    last = (int)RandomFloat(0.0f, 25.0f);
    f[0].m_0 = last;
    frame = (int)RandomFloat(0.0f, 80.0f);
    f[0].m_4 = frame;
    MatchFigureName(f, last, &frame, 0, 2);
    BuildNamePool(&pool, 2);
    PickCrewName(false, *(SCrewNameTable*)((char*)CareerB() + 0x1c42e0), &pool, &f[0].m_3c, &f[0].m_40,
                 &f[0].m_44, &f[0].m_48, &f[0].m_4c, &f[0].m_50, &f[0].m_54);
    f[0].m_8 = 1;
    InitFigure(f, 0, 0, 0, 0, 50.0f, 50, 1.0f, 0.6f, 0.0f, (int)RandomFloat(1.0f, 9.2f));
    // (float)nB * 0.25f: a loop invariant again.
    for (int i = 1; i <= nB; i++) {
        last = (int)(25.0 * BK_RND());
        frame = (int)(80.0 * BK_RND());
        fj = (float)(i - 1);
        if (fj < (float)nB * 0.25f)
            f[i].m_8 = 1;
        else
            f[i].m_8 = 0;
        PickFigureName(f, &last, &frame, i, 2);
        f[i].m_0 = last;
        f[i].m_4 = frame;
        PickCrewName(false, *(SCrewNameTable*)((char*)CareerB() + 0x1c42e0), &pool, &f[i].m_3c, &f[i].m_40,
                     &f[i].m_44, &f[i].m_48, &f[i].m_4c, &f[i].m_50, &f[i].m_54);
        f[i].m_24 = 0;
        if (fj < (float)nB * 0.25f) {
            f[i].m_8 = 1;
            f[i].m_18 = -1;
            f[i].m_1c = -1;
            f[i].m_34 = 20.0f;
            f[i].m_38 = 20;
            ResetFigure(f, i, 1);
            f[i].m_30 = g_56f244[f[i].m_8];
            f[i].m_10 = 0.6f;
            f[i].m_14 = 0;
            f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
        } else {
            f[i].m_18 = -1;
            f[i].m_1c = -1;
            f[i].m_8 = 0;
            f[i].m_34 = 0.0f;
            f[i].m_38 = 0;
            ResetFigure(f, i, 0);
            f[i].m_30 = g_56f244[f[i].m_8];
            f[i].m_10 = 0.6f;
            f[i].m_14 = 0;
            f[i].m_58 = (int)RandomFloatInl(1.0f, 9.2f);
        }
    }
    GenerateCrew(nB, 0x3e, 0, f, g_CrewFirstNames, g_CrewSurnamesC);
}
#undef BK_RND

// Gives the page its network ID (if it has none yet) in the default ID manager.
// FUNCTION: SH3 0x0041fe70
void CPageNetObject::Register()
{ PB_Late();
    SetFlags(0x104);
    if (m_id.IsNil()) {
        unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld(0);
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
        MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    }
}

// The page constructor: creates and lays out every control of the page (unless the menus come
// from the menu ini, g_5449b4), builds the per-campaign-mode position tables and initialises
// the members.  Body complete (every call, string, constant and member store transcribed in
// order from the disassembly); not compared in detail yet.
// PB_COMP (spelling aid, not original): the eleven frames of a compartment bitmap, frame k at
// v0 = k * n / 1024 (the original has eleven explicit calls).
#define PB_COMP(item, file, n, u, u1, v1)     item->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, u, 0, u1, v1);     item->SetBitmapChecked(1, file, 1, 5, 0xfffffffe, u, 1 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(2, file, 1, 5, 0xfffffffe, u, 2 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(3, file, 1, 5, 0xfffffffe, u, 3 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(4, file, 1, 5, 0xfffffffe, u, 4 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(5, file, 1, 5, 0xfffffffe, u, 5 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(6, file, 1, 5, 0xfffffffe, u, 6 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(7, file, 1, 5, 0xfffffffe, u, 7 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(8, file, 1, 5, 0xfffffffe, u, 8 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(9, file, 1, 5, 0xfffffffe, u, 9 * n / 1024.0f, u1, v1);     item->SetBitmapChecked(10, file, 1, 5, 0xfffffffe, u, 10 * n / 1024.0f, u1, v1)
// FUNCTION: SH3 0x0041fee0 (pb14: the m_138c, m_2714[11 + i] and m_13c0 loops declare their own counters, for (int i/j = ..): the original's frame has separate homes for them (FITTED placement; TU map, fourteenth pass))
CPageBarracks::CPageBarracks(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x67000000)
{ PB_Late();
    int i, j;
    m_escPage = 0x4000000;
    m_closeOnFadeOut = true;
    m_378 = 0;
    m_37c = 0;
    m_3f8 = 0;
    m_28 = 0;
    m_2c = 0;
    m_308 = true;
    m_288c = 0; STAB_DO(m_2624 = 0)   // SH3A-45: never initialised (a negative heap value gave one morale jump)
    m_30c = 545.0f;
    m_310 = 280.0f;
    g_5fd310 = 0;
    g_5fd30c = 0;
    m_30 = 0;
    m_34 = 0;
    m_380 = -1;
    m_384[0] = true;
    m_384[1] = false;
    for (i = 0; i < 12; i++) {
        m_38[i] = 0.0f;
        m_68[i] = 0.0f;
    }
    m_261c = -1;
    m_1344 = -1;
    m_74c = -1;
    m_1340 = -1;
    m_748 = -1;
    m_744 = -1;
    m_133c = -1;
    m_954 = 0;
    m_2104 = 100.0f;
    m_2620 = 0;
    {
        // FITTED: the first crew index per group is a running sum written as a loop that cl unrolls
        // (the original keeps the sum in eax: `mov eax,edi / add eax,0xf / ...`); sizes table invented.
        int sizes[9] = { 15, 2, 3, 10, 10, 14, 16, 16, 8 };
        int* first = &m_20dc;
        first[0] = 0;
        for (i = 1; i < 10; i++)
            first[i] = first[i - 1] + sizes[i - 1];
        // m_20dc .. m_20e8, m_20ec[0..4], m_2100
    }
    m_13d8 = 0;
    m_1350 = 0;
    m_1d34 = false;
    m_2658 = false;
    m_1330[2] = 0;
    m_1330[1] = 0;
    m_1330[0] = 0;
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
                m_15b4[i * 12 + j] = w[i][j];
                m_1674[i * 12 + j] = h[i][j];
                m_1434[i * 12 + j] = x[i][j];
                m_14f4[i * 12 + j] = y[i][j];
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
                m_1f0c[i * 13 + j] = 40.0f;
                m_1fdc[i * 13 + j] = 42.0f;
                m_1d6c[i * 13 + j] = x[i][j] + 7.0f;
                m_1e3c[i * 13 + j] = y[i][j] - 8.0f;
            }
        }
    }
    if (!g_5449b4) {
        char sea[256];
        char deco[256];
        char buf[256];
        m_2618 = new MenuStatBmpArray(this, NULL, 0x27800001, 2, false, 0, 0xd, false, false, 0, 0, 0, true, false);
        m_2618->MoveTo(m_30c + 57.0f, m_310, 256.0f, 256.0f, 0);
        for (i = 0; i < 2; i++) {
            sprintf(buf, "DATA/Menu/Data/CBS03_%d.tga", i);
            m_2618->SetBitmapChecked(i, buf, 1, 9, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
        m_2618->m_state = 0;
        m_265c = new MenuStatBmpArray(this, NULL, 0x67000024, 1, false, 0, 0xd, false, false, 0, 0, 0, true, false);
        m_265c->MoveTo(500.0f, 500.0f, 10.0f, 10.0f, 0);
        m_38c = new MenuStaticBmp(this, NULL, 0x67000020);
        m_38c->SetBitmap(0, "data\\menu\\gui\\layout\\tsel.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_38c->m_state = 0;
        m_38c->m_frame = 4;
        m_388 = new MenuStatBmpArray(this, NULL, 0x27a90001, 1, false, 1, 0, true, true, 0, 0, 0, true, false);
        m_388->MoveTo(950.0f, 81.0f, 40.0f, 41.0f, 0);
        sprintf(buf, "DATA/Menu/Data/butoane.tga");
        ((MenuStatBmpArray*)m_388)->SetBitmapChecked(0, buf, 1, 9, 0xfffffffe, 0.3203125f, 0, 0.3125f, 0.640625f);
        int n = g_CrewPools[g_CrewPoolSel].m_0;
        int row = 0;
        int col = 0;
        m_1348 = 3;
        m_134c = 0x13;
        // Slot positions of the three compartment rows: x = 165 + 74 * column, y = 250 / 205 / 160.
        // Written as loops: cl unrolls them and keeps the stores in iteration order (x, y per slot
        // scheduled as the original: m_754[2], [3], [1], [0] ...); explicit stores are reordered.
        for (i = 0; i < 4; i++) {
            m_754[0 + i] = 165.0f + i * 74.0f;
            m_7d4[0 + i] = 250.0f;
        }
        for (i = 0; i < 4; i++) {
            m_754[4 + i] = 165.0f + i * 74.0f;
            m_7d4[4 + i] = 205.0f;
        }
        for (i = 0; i < 4; i++) {
            m_754[8 + i] = 165.0f + i * 74.0f;
            m_7d4[8 + i] = 160.0f;
        }









        for (i = 12; i < 32; i++) {
            m_754[i] = -1.0f;
            m_7d4[i] = -1.0f;
        }
        for (i = 0; i < 32; i++) {
            int left, right, up, down;
            m_614[i] = new MenuStatBmpArray(this, NULL, 0x24050002 + i, 6, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_614[i]->MoveTo(m_754[i], m_7d4[i], 32.0f, 40.0f, 0);
            m_614[i]->m_frame = 0;
            m_614[i]->m_current = i < n ? 0 : -1;
            m_614[i]->m_state = 0;
            left = col == 0 ? 0 : 0x2404ffff + i;
            right = col == 1 ? 0 : 0x24050005 + i;
            up = row == 0 ? 0x24050004 + i : 0x24050001 + i;
            down = row == 2 ? 0x24050000 + i : 0x24050003 + i;
            m_614[i]->SetNavigation(left, right, up, down);
            row++;
            if (row == 3 || row == 6 || row == 9 || row == 12 || row == 15)
                col++;
        }
        for (i = 0; i < 12; i++) {
            sprintf(buf, "DATA/Menu/Data/grade.tga");
            m_694[i] = new MenuStatBmpArray(this, NULL, 0x27100001 + i, 3, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_694[i]->MoveTo(m_754[i] + 32.0f, m_7d4[i] - 8.0f, 12.0f, 32.0f, 0);
            m_694[i]->m_frame = 0;
            m_694[i]->m_current = 1;
            for (j = 0; j < 3; j++) {
                sprintf(buf, "DATA/Menu/Data/grade.tga");
                m_694[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.09375f, 0, 0.09375f, 1.0f);
            }
            sprintf(buf, "DATA/Menu/Data/QSmall.tga");
            m_9dc[i] = new MenuStatBmpArray(this, NULL, 0x27400001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_9dc[i]->MoveTo(m_754[i] + 20.0f, m_7d4[i] - 24.0f, 15.0f, 16.0f, 0);
            m_9dc[i]->m_frame = 0;
            m_9dc[i]->m_current = 1;
            for (j = 0; j < 9; j++)
                m_9dc[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0625f, 0, 0.0625f, 1.0f);
            m_95c[i] = new MenuStatBmpArray(this, NULL, 0x27300001 + i, 4, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_95c[i]->MoveTo(m_754[i] + 10.0f, m_7d4[i], 16.0f, 40.0f, 0);
            m_95c[i]->m_frame = 0;
            for (j = 0; j < 4; j++) {
                sprintf(sea, "DATA/Menu/Data/petsea01.tga");
                m_95c[i]->SetBitmapChecked(j, sea, 1, 5, 0xfffffffe, (float)j * 0.0703125f, 0, 0.0625f, 0.625f);
            }
            m_694[12 + i] = (MenuStatBmpArray*)new CMenuProgressBar(this, NULL, 0x67000066 + i,
                0.0f, 0.14509805f, 0.36078432f, 0.0f, 0.45882353f, 0.75686276f, 1.0f, false, false,
                MenuStr(0x249), 0.0f, 0.0f, 0.0f, 1);
            m_694[12 + i]->MoveTo(m_754[i] - 17.0f, m_7d4[i], 8.0f, 39.0f, 0);
            m_694[24 + i] = (MenuStatBmpArray*)new CMenuProgressBar(this, NULL, 0x67000096 + i,
                1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, false, false,
                MenuStr(0x24a), 0.0f, 0.0f, 0.0f, 1);
            m_694[24 + i]->MoveTo(m_754[i] - 11.0f, m_7d4[i], 8.0f, 39.0f, 0);
        }
        m_750 = (n - 12) / 3 + 1;
        m_730 = new MenuSlider(this, NULL, 0x67000006, 1, m_750, m_750, true);
        m_730->SetKnobBitmap(1, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetKnobBitmap(0, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetKnobBitmap(2, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetKnobBitmap(3, "DATA/Menu/Data/S_back.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetBarBitmap(1, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetBarBitmap(0, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetBarBitmap(2, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->SetBarBitmap(3, "DATA/Menu/Data/S_slide.tga", 1, 5, 0, 0, 1.0f, 1.0f);
        m_730->MoveTo(457.0f, 218.0f, 16.0f, 68.0f, 0);
        m_740 = m_750;
        m_734 = (MenuSlider*)CreateMenuBitmapButton(this, 0x67000004, "1");
        m_734->MoveTo(457.0f, 250.0f, 16.0f, 32.0f, 0);
        m_738 = (MenuSlider*)CreateMenuBitmapButton(this, 0x67000005, "2");
        m_738->MoveTo(457.0f, 150.0f, 16.0f, 32.0f, 0);
        m_730->m_state = 1;
        m_734->m_state = 1;
        m_738->m_state = 1;
        m_73c = CreateMenuButtonB(this, 0x67000416, 0x3c);
        m_73c->MoveTo(50.0f, 730.0f, 120.0f, 32.0f, 0);
        m_10e4[2] = CreateMenuButtonB(this, 0x6700001b, 0x57);
        m_10e4[2]->MoveTo(363.0f, 86.0f, 115.0f, 82.0f, 0);
        ((MenuButton*)m_10e4[2])->SetPartBitmap(1, "DATA/Menu/Data/ok.tga", 1, 9, 0.00390625f, 0.00390625f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_10e4[2])->SetPartBitmap(3, "DATA/Menu/Data/ok.tga", 1, 9, 0.45703125f, 0.00390625f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_10e4[2])->SetPartBitmap(2, "DATA/Menu/Data/ok.tga", 1, 9, 0.00390625f, 0.328125f, 0.44921875f, 0.3203125f);
        ((MenuButton*)m_10e4[2])->m_sounds[1] = 0xff;
        ((MenuButton*)m_10e4[2])->m_sounds[3] = 0xff8800ff;
        m_10e4[2]->m_format = 9;
        m_10e4[2]->m_state = 0;
        ((MenuButton*)m_10e4[2])->m_stateFrame2[0] = 2;
        ((MenuButton*)m_10e4[2])->m_stateFrame2[1] = 2;
        ((MenuButton*)m_10e4[2])->m_stateFrame2[2] = 2;
        ((MenuButton*)m_10e4[2])->m_stateFrame2[3] = 2;
        {
            float ty[3] = {250.0f, 200.0f, 150.0f};
            for (i = 0; i < 3; i++) {
                m_13dc[i] = CreateMenuRadioRow(this, 0x67000001 + i, i + 0x52, 0x750100e0, "back.tga", i);
                m_13dc[i]->MoveTo(10.0f, ty[i], 128.0f, 21.0f, 0);
                m_13dc[i]->m_13c = 0;
            }
        }
        m_13dc[0]->Check();
        LinkMenuItemsH(3, true, m_13dc[0], m_13dc[1], m_13dc[2]);
        m_13f4 = new MenuStatBmpArray(this, NULL, 0x27050001, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_13f4->MoveTo(157.0f, 286.0f, 266.0f, 145.0f, 0);
        sprintf(buf, "DATA/Menu/Data/back.tga");
        m_13f4->SetBitmapChecked(0, buf, 0, 2, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_13f4->m_current = 0;
        m_13f4->m_state = 1;
        {
            float pos[5][2] = {
                {m_30c + 190.0f, m_310 - 129.0f}, {-1.0f, -1.0f}, {m_30c + 190.0f, m_310 - 108.0f},
                {m_30c + 313.0f, m_310 - 178.0f}, {m_30c + 313.0f, m_310 - 151.0f}};
            for (i = 0; i < 5; i++) {
                m_10f0[i] = CreateMenuTextA(this, 0x67000007 + i, i + 0xe6);
                m_10f0[i]->MoveTo(pos[i][0], pos[i][1], 150.0f, 20.0f, 0);
                ColorToQuat(0xff, *(Quat*)m_10f0[i]->m_tint, true);
                m_10f0[i]->m_state = 0;
            }
        }
        m_10f0[1]->m_state = 0;
        for (i = 0; i < 3; i++) {
            m_1108[i] = CreateMenuTextC(this, 0x6700000c + i, "");
            m_1108[i]->MoveTo(m_30c + 213.0f, m_310 - 155.0f - (float)(i * 20), 180.0f, 20.0f, 0);
            ColorToQuat(0xff, *(Quat*)m_1108[i]->m_tint, true);
            m_1114[i] = new MenuStatBmpArray(this, NULL, 0x27060001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_1114[i]->MoveTo(m_30c + 190.0f, m_310 - 151.0f - (float)(i * 20), 22.0f, 22.0f, 0);
            char big[256];
            sprintf(big, "DATA/Menu/Data/QBig.tga");
            for (j = 0; j < 9; j++)
                m_1114[i]->SetBitmapChecked(j, big, 1, 9, 0xfffffffe, (float)j * 0.0859375f, 0, 0.0859375f, 0.6875f);
            m_1114[i]->m_current = i;
            m_1114[i]->m_state = 0;
        }
        {
            sprintf(deco, "DATA/Menu/Data/Deco00.tga");
            for (i = 0; i < 9; i++) {
                m_1120[i] = (MenuControl*)new MenuStatBmpArray(this, NULL, 0x67000012 + i, 2, false, 1, 0, false, true, 0, 0, 0, true, false);
                for (j = 0; j < 2; j++) {
                    float u, w;
                    if (i == 6) w = 0.125f; else w = 0.0625f;
                    if (i < 7) u = (float)i * 0.0625f; else u = (float)(i + 1) * 0.0625f;
                    // (pb13: w and u as two tests; the original's i == 6 arm still loads i for u, which the
                    // three-arm form folded to a constant)






                    m_1120[i]->SetBitmapChecked(j, deco, 1, 9, 0xfffffffe, u, (float)j * 0.5f, w, 0.5f);
                }
                ((MenuStatBmpArray*)m_1120[i])->m_current = 1;
                m_854[i] = (float)(i * 32) + m_30c + 154.0f;
                if (i == 4 || i == 5)
                    m_854[i] = m_854[3];
                else if (i == 6)
                    m_854[6] = m_30c + 282.0f;
                else if (i > 6)
                    m_854[i] = (float)(i * 32 - 32) + m_30c + 154.0f;
                m_878[i] = m_310 - 49.0f;
                m_1120[i]->m_state = 0;
                m_1120[i]->MoveTo(m_854[i], m_878[i], (float)(i == 6 ? 64 : 32), 32.0f, 0);
            }
        }
        m_114c = CreateMenuTextA(this, 0x67000031, -1);
        m_114c->MoveTo(m_30c, m_310 - 175.0f, 175.0f, 20.0f, 0);
        m_114c->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_114c->m_tint, true);
        m_1150 = CreateMenuTextA4(this, 0x67000032, -1);
        m_1150->MoveTo(m_30c, m_310 - 153.0f, 175.0f, 20.0f, 0);
        m_1150->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_1150->m_tint, true);
        m_1144 = CreateMenuTextA4(this, 0x67000030, -1);
        m_1144->MoveTo(m_30c + 373.0f, m_310 - 153.0f, 50.0f, 20.0f, 0);
        m_1144->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_1144->m_tint, true);
        m_1158 = CreateMenuTextA4(this, 0x67000034, -1);
        m_1158->MoveTo(m_30c + 373.0f, m_310 - 179.0f, 50.0f, 20.0f, 0);
        m_1158->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_1158->m_tint, true);
        m_1154 = CreateMenuTextA4(this, 0x67000033, -1);
        m_1154->MoveTo(m_30c + 260.0f, m_310 - 109.0f, 154.0f, 20.0f, 0);
        m_1154->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_1154->m_tint, true);
        m_1160 = (MenuControl*)new MenuStatBmpArray(this, NULL, 0x27070001, 0x4d, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_1160->MoveTo(m_30c + 16.0f, m_310 - 46.0f, 64.0f, 80.0f, 0);
        ((MenuStatBmpArray*)m_1160)->m_current = 0;
        m_1160->m_state = 0;
        m_1164 = new MenuStatBmpArray(this, NULL, 0x27080001, 5, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_1164->MoveTo(m_30c + 84.0f, m_310 - 93.0f, 12.0f, 32.0f, 0);
        sprintf(buf, "DATA/Menu/Data/grade.tga");
        for (j = 0; j < 5; j++)
            m_1164->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.09375f, 0, 0.09375f, 1.0f);
        m_1164->m_current = 0;
        m_1164->m_state = 0;
        m_a3c = new MenuStatBmpArray(this, NULL, 0x27500001, 2, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_a3c->MoveTo(m_30c + 16.0f, m_310 - 46.0f, 32.0f, 128.0f, 0);
        m_a3c->m_current = 0;
        m_a3c->m_state = 0;
        sprintf(buf, "DATA/Menu/Data/petsea00.tga");
        for (j = 0; j < 2; j++)
            m_a3c->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.5f, 0, 0.5f, 1.0f);
        m_a40 = new MenuStatBmpArray(this, NULL, 0x27550001, 6, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_a40->MoveTo(m_30c + 40.0f, m_310 - 93.0f, 15.0f, 32.0f, 0);
        sprintf(buf, "DATA/Menu/Data/grade.tga");
        for (j = 0; j < 3; j++)
            m_a40->SetBitmapChecked(j, buf, 1, 9, 0xfffffffe, (float)j * 0.09375f + 0.28125f, 0, 0.09375f, 1.0f);
        for (j = 0; j < 3; j++)
            m_a40->SetBitmapChecked(j + 3, buf, 1, 9, 0xfffffffe, (float)j * 0.1171875f + 0.5625f, 0, 0.1171875f, 1.0f);
        m_a40->m_current = 0;
        m_a40->m_state = 0;
        m_1168 = new CMenuProgressBar(this, NULL, 0x67000073,
            0.0f, 0.14509805f, 0.36078432f, 0.0f, 0.45882353f, 0.75686276f, 1.0f, false, false,
            MenuStr(0x249), 0.0f, 0.45882353f, 0.75686276f, 1);
        m_1168->MoveTo(m_30c, m_310 - 46.0f, 8.0f, 80.0f, 0);
        m_1168->m_state = 0;
        m_116c = new CMenuProgressBar(this, NULL, 0x670000a3,
            1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, false, false,
            MenuStr(0x24a), 0.0f, 0.0f, 0.0f, 1);
        m_116c->MoveTo(m_30c + 6.0f, m_310 - 46.0f, 8.0f, 80.0f, 0);
        m_116c->m_state = 0;
        int i; for (i = 0; i < 13; i++) {  // pb14: a new i up to the end of this block (VC7.1 for-scope), as the original's second i home shows
            m_138c[i] = new MenuStaticBmp(this, NULL, 0x67000110 + i);
            m_138c[i]->SetBitmap(0, "data\\menu\\data\\crew_sign.tga", 1, 5, 0xfffffffe, 0, 0, 0.75f, 0.625f);
            m_138c[i]->m_state = 0;
            m_138c[i]->MoveTo(m_1d6c[13 + i] + 32.0f - 6.0f, m_1e3c[13 + i], 6.0f, 20.0f, 0);
            m_1358[i] = new MenuStatBmpArray(this, NULL, 0x26550001 + i, 7, true, 1, 0, true, true, 0, 0, 0, true, false);
            m_1358[i]->MoveTo(m_1d6c[13 + i], m_1e3c[13 + i], 32.0f, 40.0f, 0);
            m_1358[i]->m_frame = 0;
            m_1358[i]->m_current = -1;
            m_1358[i]->m_state = 0;
        }
        for (i = 0; i < 108; i++) {
            sprintf(buf, "DATA/Menu/Data/QSmall.tga");
            m_2468[i] = new MenuStatBmpArray(this, NULL, 0x27600001 + i, 9, false, 0, 0, false, false, 0, 0, 0, true, false);
            m_2468[i]->m_frame = 0;
            m_2468[i]->m_state = 0;
            m_2468[i]->m_current = -1;
            for (j = 0; j < 9; j++)
                m_2468[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0625f, 0, 0.0625f, 1.0f);
            m_22b8[i] = (MenuStatBmpArray*)new MenuStaticBmp(this, NULL, 0x67000210 + i);
            m_22b8[i]->SetBitmap(0, "data\\menu\\data\\crew_sign.tga", 1, 5, 0xfffffffe, 0, 0, 0.75f, 0.625f);
            m_22b8[i]->m_state = 0;
            sprintf(buf, "DATA/Menu/Data/petsea01.tga");
            m_2108[i] = new MenuStatBmpArray(this, NULL, 0x27700001 + i, 13, true, 1, 0, true, true, 2, 0, 0, true, false);
            m_2108[i]->m_frame = 0;
            m_2108[i]->m_state = 0;
            for (j = 0; j < 13; j++)
                m_2108[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.0703125f, 0, 0.0625f, 0.625f);
        }
        m_2108[0]->MoveTo(m_1434[12], m_14f4[12], 16.0f, 40.0f, 0);
        m_2c30 = new MenuStatBmpArray(this, NULL, 0x67000325, 1, false, 1, 0, false, true, 0, 0, 0, true, false);
        m_2c30->SetBitmapChecked(0, "data\\menu\\data\\ciocan.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_2c30->m_state = 1;
        m_2c30->MoveTo(291.0f, 676.0f, 32.0f, 64.0f, 0);
        m_2c30->m_angle = -0.69813168f;
        m_2c30->m_frame = 5;
        m_284c = CreateMenuTextA(this, 0x67000326, 0x2b2);
        m_284c->MoveTo(55.0f, 671.0f, 117.0f, 19.0f, 0);
        ColorToQuat(0x333333ff, *(Quat*)m_284c->m_tint, true);
        m_2884 = CreateMenuTextA(this, 0x67000328, -1);
        m_2884->MoveTo(55.0f, 652.0f, 300.0f, 19.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_2884->m_tint, true);
        m_2884->m_text = m_2850;
        m_2850[0] = 0;
        m_af8 = CreateMenuTextID(this, 0x6700000f, 0x50);
        m_af8->MoveTo(156.0f, 712.0f, 181.0f, 25.0f, 0);
        m_af8->m_format = 4;
        ColorToQuat(0xff, *(Quat*)m_af8->m_tint, true);
        m_af8->m_text = m_b00;
        m_f4c = CreateMenuTextA(this, 0x67000010, 0x51);
        m_f4c->MoveTo(156.0f, 670.0f, 190.0f, 140.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_f4c->m_tint, true);
        m_afc = CreateMenuTextA(this, 0x6700001c, 0x59);
        m_afc->MoveTo(257.0f, 694.0f, 108.0f, 25.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_afc->m_tint, true);
        m_f50[0] = 0;
        m_f4c->m_text = m_f50;
        m_10e4[0] = CreateMenuTextA13(this, 0x6700001d, 0x55);
        m_10e4[0]->MoveTo(567.0f, 68.0f, 185.0f, 62.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_10e4[0]->m_tint, true);
        m_10e4[1] = CreateMenuTextA13(this, 0x6700001e, 0x56);
        m_10e4[1]->MoveTo(760.0f, 68.0f, 75.0f, 62.0f, 0);
        ColorToQuat(0xff, *(Quat*)m_10e4[1]->m_tint, true);
        m_314[0] = 0;
        m_10e4[1]->m_text = m_314;
        {
            float xa[8] = {603.0f, 487.0f, 289.0f, 228.0f, 776.0f, 657.0f, 378.0f, 168.0f};
            float xb[8] = {628.0f, 577.0f, 350.0f, 262.0f, 845.0f, 740.0f, 459.0f, 202.0f};
            for (i = 0; i < 8; i++) {
                m_2890[i] = CreateMenuTextC(this, 0x67000349 + i, "");
                m_2890[i]->MenuText::SetTextEx("", g_pMenuFonts->GetFont(15), 0);
                m_2890[i]->MoveTo(xa[i], 522.0f, 24.0f, 12.0f, 0);
                m_2890[i]->m_state = 0;
                ColorToQuat(0xffffffff, *(Quat*)m_2890[i]->m_tint, true);
                m_2890[i]->m_text = m_28b0[i];
                m_2a40[i] = new MenuStaticBmp(this, NULL, 0x67000369 + i);
                m_2a40[i]->SetBitmap(0, "data\\menu\\data\\icons.tga", 1, 5, 0xfffffffe, 0, 0, 0.375f, 1.0f);
                m_2a40[i]->m_state = 0;
                m_2a40[i]->MoveTo(xa[i], 543.0f, 24.0f, 32.0f, 0);
                m_2a60[i] = CreateMenuTextC(this, 0x67000359 + i, "");
                m_2a60[i]->MenuText::SetTextEx("", g_pMenuFonts->GetFont(15), 0);
                m_2a60[i]->MoveTo(xb[i], 522.0f, 24.0f, 12.0f, 0);
                m_2a60[i]->m_state = 0;
                ColorToQuat(0xffffffff, *(Quat*)m_2a60[i]->m_tint, true);
                m_2a60[i]->m_text = m_2a80[i];
                m_2c10[i] = new MenuStaticBmp(this, NULL, 0x67000379 + i);
                m_2c10[i]->SetBitmap(0, "data\\menu\\data\\icons.tga", 1, 5, 0xfffffffe, 0.375f, 0, 0.375f, 1.0f);
                m_2c10[i]->m_state = 0;
                m_2c10[i]->MoveTo(xb[i], 543.0f, 24.0f, 32.0f, 0);
            }
        }
        {
            // the compartment bitmaps of the damage view (pixel coordinates in comp-2.tga, 1024 wide)
            float u1[8] = {49 / 1024.0f, 117 / 1024.0f, 88 / 1024.0f, 59 / 1024.0f, 117 / 1024.0f, 117 / 1024.0f, 108 / 1024.0f, 98 / 1024.0f};
            float x[8] = {602.0f, 484.0f, 286.0f, 226.0f, 770.0f, 652.0f, 375.0f, 127.0f};
            float y[8] = {562.0f, 562.0f, 562.0f, 561.0f, 562.0f, 562.0f, 562.0f, 570.0f};
            float w[8] = {49.0f, 117.0f, 88.0f, 59.0f, 117.0f, 117.0f, 108.0f, 98.0f};
            int i; for (i = 0; i < 8; i++) {
                m_2714[11 + i] = new MenuStatBmpArray(this, NULL, 0x27a70001 + i, 1, false, 1, 0, false, true, 0, 0, 0, true, false);
                m_2714[11 + i]->SetBitmapChecked(0, "data\\menu\\data\\damage\\comp-2.tga", 1, 5, 0xfffffffe,
                                                 (float)i * (117 / 1024.0f), 0, u1[i], 536 / 1024.0f);
                m_2714[11 + i]->m_frame = 2;
                m_2714[11 + i]->MoveTo(x[i], y[i], w[i], 67.0f, 0);
                m_2714[11 + i]->m_focusable = 1;
                m_2714[11 + i]->m_state = 0;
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
                m_2664[i] = new MenuStatBmpArray(this, NULL, 0x27a80001 + i, 1, false, 1, 0, true, true, 0, 0, 0, true, false);
                ((MenuControl*)m_2664[i])->SetBitmapChecked(0, files[file[i]], 1, 5, 0xfffffffe, u0[i], 0, u1[i], v1[i]);
                m_2664[i]->m_frame = 2;
                m_2664[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                ((MenuControl*)m_2664[i])->m_focusable = 1;
                m_2664[i]->m_state = 0;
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
                    m_2714[i] = new MenuStatBmpArray(this, NULL, 0x27a50001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)i * (117 / 1024.0f);
                    PB_COMP(m_2714[i], "data\\menu\\data\\damage\\comp-2.tga", 93, u, u1[i], v1[i]);
                    m_2714[i]->m_frame = 2;
                    m_2714[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_2714[i]->m_focusable = 1;
                    m_2714[i]->m_state = 1;
                }
                for (i = 8; i < 11; i++) {
                    m_2714[i] = new MenuStatBmpArray(this, NULL, 0x27a50001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)(i - 8) * (234 / 1024.0f);
                    PB_COMP(m_2714[i], "data\\menu\\data\\damage\\comp-2.tga", 93, u, u1[i], v1[i]);
                    m_2714[i]->m_frame = 2;
                    m_2714[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_2714[i]->m_focusable = 1;
                    m_2714[i]->m_state = 1;
                }
            }
            {
                float x[11] = {199.0f, 214.0f, 187.0f, 137.0f, 119.0f, 260.0f, 235.0f, 160.0f, 95.0f, 222.0f, 175.0f};
                float y[11] = {633.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 606.0f, 626.0f, 628.0f};
                float w[11] = {14.0f, 19.0f, 23.0f, 21.0f, 16.0f, 21.0f, 23.0f, 23.0f, 23.0f, 14.0f, 14.0f};
                float h[11] = {14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f};
                sprintf(buf, "data\\menu\\data\\damage\\comp-2.tga");
                for (i = 0; i < 11; i++) {
                    m_2760[i] = new MenuStatBmpArray(this, NULL, 0x27a60001 + i, 11, false, 1, 0, true, true, 0, 0, 0, true, false);
                    float u = (float)i * (92 / 1024.0f);
                    PB_COMP(m_2760[i], buf, 56, u, u1[i], v1[i]);
                    m_2760[i]->m_frame = 2;
                    m_2760[i]->m_current = -1;
                    m_2760[i]->m_state = 1;
                    m_2760[i]->MoveTo(x[i], y[i], w[i], h[i], 0);
                    m_2760[i]->m_focusable = 1;
                }
            }
        }
        m_2888 = new MenuStatBmpArray(this, NULL, 0x67000329, 6, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_2888->MoveTo(66.0f, 634.0f, 256.0f, 47.0f, 0);
        char rep[6][256] = {"DATA/Menu/Data//damage/Repar22.tga", "DATA/Menu/Data//damage/Repar7.tga",
                            "DATA/Menu/Data//damage/Repar9.tga", "DATA/Menu/Data//damage/Repar-21.tga",
                            "DATA/Menu/Data//damage/Repar7c4.tga", "DATA/Menu/Data//damage/Repar2.tga"};
        for (i = 0; i < 6; i++)
            m_2888->SetBitmapChecked(i, rep[i], 0, 2, 0xfffffffe, 0, 0, 1.0f, 0.734375f);
        m_2888->m_state = 1;
        {
            float x[3] = {290.0f, 537.0f, 644.0f};
            float w[3] = {240.0f, 110.0f, 75.0f};
            for (i = 0; i < 3; i++) {
                m_2c44[i * 512] = 0;
                (&m_2c38)[i] = (MenuScrollText*)CreateMenuScrollTextB(this, 0x67000389 + i, "");
                (&m_2c38)[i]->MoveTo(x[i], 316.0f, w[i], 167.0f, 0);
                (&m_2c38)[i]->m_state = 0;
                (&m_2c38)[i]->m_text = m_2c44 + i * 512;
                (&m_2c38)[i]->m_124 = true;
                ColorToQuat(0xff, *(Quat*)(&m_2c38)[i]->m_tint, true);
            }
        }
        m_2c40->m_124 = false;
        for (i = 0; i < 12; i++) {
            m_1404[i] = new MenuStaticBmp(this, NULL, 0x67000036 + i);
            m_1404[i]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            m_1404[i]->MoveTo(m_1434[12 + i], m_14f4[12 + i], m_15b4[12 + i], m_1674[12 + i], 0);
            m_1404[i]->m_frame = 0;
            m_1d38[i] = new MenuStaticBmp(this, NULL, 0x67000046 + i);
            m_1d38[i]->SetBitmap(0, "data\\menu\\data\\ofaces\\off_sh.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 0.625f);
            m_1d38[i]->MoveTo(m_1d6c[13 + i], m_1e3c[13 + i], 32.0f, 40.0f, 0);
        }
        m_1404[0]->m_state = 0;
        m_1d38[12] = new MenuStaticBmp(this, NULL, 0x67000052);
        m_1d38[12]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_1d38[12]->MoveTo(m_1d6c[25], m_1e3c[25], 32.0f, 40.0f, 0);
        {
            int icon[12] = {0, 3, 4, 5, 5, 6, 7, 7, 6, 1, 2, 8};
            for (i = 0; i < 12; i++) {
                m_1300[i] = (CBarracksBar*)new CMenuProgressBar(this, NULL, 0x670000c6 + i,
                    0.21960784f, 0.69411767f, 0.45098040f, 0.13333334f, 0.24313726f, 0.18431373f, 1.0f, true, true,
                    "", 0.21960784f, 0.69411767f, 0.45098040f, 1);
                m_1300[i]->m_state = 1;
                m_20ac[i] = CreateMenuCheckBox(this, 0x67000056 + i, i + 0xf5, 0);
                m_20ac[i]->m_134 = true;
                m_2628[i] = new MenuStaticBmp(this, NULL, 0x67000310 + i);
                m_2628[i]->SetBitmap(0, "data\\menu\\data\\QBig.tga", 1, 5, 0xfffffffe, (float)icon[i] * 0.0859375f, 0, 0.0859375f, 0.6875f);
                m_2628[i]->m_frame = 0;
                if (i == 11)
                    break;
            }
        }
        m_2628[9]->m_state = 0;
        m_1300[6]->m_state = 0;
        m_1300[7]->m_state = 0;
        m_20ac[4]->m_format |= 0x10;
        m_1300[11]->MoveTo(m_1434[23], m_14f4[23] + 10.0f, 275.0f, 8.0f, 0);
        m_20ac[11]->MoveTo(m_1434[23] + 23.0f, m_14f4[23] + 30.0f, 120.0f, 19.0f, 0);
        m_2628[11]->MoveTo(m_1434[23], m_14f4[23] + 35.0f, 22.0f, 22.0f, 0);
        sprintf(buf, "data\\menu\\data\\crewicon.tga");
        for (i = 0; i < 6; i++) {
            m_13c0[i] = new MenuStatBmpArray(this, NULL, 0x67000300 + i, 4, false, 1, 0, true, true, 0, 0, 0, true, false);
            float v = (float)i * 0.125f;
            for (int j = 0; j < 4; j++)
                m_13c0[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, (float)j * 0.25f, v, 0.25f, 0.125f);
            int x = i * 40 < 120 ? i * 40 : i * 40 - 120;
            m_13c0[i]->MoveTo((float)(x + 731), (float)(i < 3 ? 247 : 207), 32.0f, 32.0f, 0);
            m_13c0[i]->m_current = 1;
        }
        {
            float pos[3][4] = {{55.0f, 759.0f, 284.0f, 173.0f}, {284.0f, 319.0f, 436.0f, 171.0f}, {722.0f, 268.0f, 268.0f, 120.0f}};
            for (i = 0; i < 3; i++) {
                (&m_13f8)[i] = new MenuStaticBmp(this, NULL, 0x67000042 + i);
                (&m_13f8)[i]->SetBitmap(0, "data\\menu\\data\\BB00.tga", 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
                (&m_13f8)[i]->MoveTo(pos[i][0], pos[i][1], pos[i][2], pos[i][3], 0);
                (&m_13f8)[i]->m_frame = 0;
            }
        }
        m_13fc->m_state = 0;
        m_2660 = new MenuStatBmpArray(this, NULL, 0x27a10001, 4, false, 0, 0, false, false, 0, 0, 0, true, false);
        m_2660->MoveTo(0, 605.0f, MOD_LW(1024.0f), 128.0f, 0);   // (modernization build: the layout width)
        char typ[4][256] = {"DATA/Menu/Data/Damage/Typ2.tga", "DATA/Menu/Data/Damage/Typ7.tga",
                            "DATA/Menu/Data/Damage/Typ9.tga", "DATA/Menu/Data/Damage/Typ21.tga"};
        for (i = 0; i < 4; i++)
            m_2660->SetBitmapChecked(i, typ[i], 1, 9, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_2660->m_current = 0;
        m_2660->m_state = 1;
        m_278c = CreateMenuTextA(this, 0x67000404, -1);
        m_278c->m_state = 0;
        m_278c->MoveTo(805.0f, 600.0f, 200.0f, 30.0f, 0);
        m_278c->m_text = m_2790;
        ColorToQuat(0xff, *(Quat*)m_278c->m_tint, true);
        for (i = 0; i < 7; i++)
            m_2810[i] = new MenuStatBmpArray(this, NULL, 0x67000417 + i, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        for (i = 0; i < 8; i++)
            m_282c[i] = new MenuStatBmpArray(this, NULL, 0x6700041e + i, 1, false, 0, 0, false, false, 0, 0, 0, true, false);
        {
            float r[2][4] = {{m_1434[13] + 7.0f, m_14f4[13] - 5.0f, 44.0f, 12.0f},
                             {m_1434[13] + 7.0f, 368.0f, 44.0f, 12.0f}};
            for (i = 0; i < 2; i++) {
                m_27fc[i] = CreateMenuTextA4(this, 0x67000320 + i, i + 0x24b);
                ColorToQuat(0xff, *(Quat*)m_27fc[i]->m_tint, true);
                m_27fc[i]->MoveTo(r[i][0], r[i][1], r[i][2], r[i][3], 0);
            }
        }
        {
            float q[3][4] = {{m_1d6c[15] + 7.0f, m_14f4[14] - 2.0f, 20.0f, 12.0f},
                             {m_1d6c[16] + 7.0f, m_14f4[14] - 2.0f, 20.0f, 12.0f},
                             {m_1d6c[17] + 7.0f, m_14f4[14] - 2.0f, 20.0f, 12.0f}};
            for (i = 0; i < 3; i++) {
                m_2804[i] = CreateMenuTextA4(this, 0x67000399 + i, i + 0x26);
                ColorToQuat(0xff, *(Quat*)m_2804[i]->m_tint, true);
                m_2804[i]->MoveTo(q[i][0], q[i][1], q[i][2], q[i][3], 0);
            }
        }
        m_27f4 = new MenuStatBmpArray(this, NULL, 0x67000415, 2, false, 1, 0, true, true, 0, 0, 0, true, false);
        m_27f4->MoveTo(0, MOD_LH(768.0f), MOD_LW(1024.0f), MOD_LH(768.0f), 0);   // (modernization build: the layout size)
        for (i = 0; i < 2; i++) {
            char back[256];
            if (i == 0)
                sprintf(back, "DATA/Menu/Data/BackPap2.tga");
            else
                sprintf(back, "DATA/Menu/Data/Baracs.tga");
            m_27f4->SetBitmapChecked(i, back, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
        m_27f4->m_current = 1;
        m_27f4->m_state = 1;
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
{ PB_Late2();
    int i;
    for (i = 0; i < 9; i++) {
        m_1120[i]->SetLabelString(i + 0x14a);
        m_1120[i]->SetLabelItems(FindByID(0x11000002, (MenuItem*)g_pGame, true),
                                 FindByID(0x11000001, (MenuItem*)g_pGame, true));
    }
    for (i = 0; i < 6; i++) {
        m_13c0[i]->SetLabelString(i + 0x1a7);
        m_13c0[i]->SetLabelItems(FindByID(0x11000002, (MenuItem*)g_pGame, true),
                                 FindByID(0x11000001, (MenuItem*)g_pGame, true));
    }
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->Reset();
}

// Scrolls the current pool list (m_1350) so that entry a is visible in a list of b entries and
// redraws it.  (name from the declaration; it has nothing to do with qualifications)
// FUNCTION: SH3 0x00425f30
void CPageBarracks::SetQualification(int a, int b)
{ PB_Late2();
    int q = a / 3;
    if (b <= 3) {
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
    } else {
        UpdateRank(q, b);
    }
    if (m_730->m_focusable == 1) {
        m_1330[m_1350] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_1330[m_1350] = 0;
    }
    UpdateSlider(b, m_1350, m_730->m_100);
}

// Sends crew member idx (record idx + 13) back to the recruit pool, sorted in by grade and renown:
// petty officers to list A (at most 30), seamen to list B (at most 59; message 0x67 when full).
// The crew counters drop, a slot of a compacted category (IsSpecialSlotKind) closes up, and the
// category's skill level is recomputed.
// STUB: SH3 0x00426010 (pb21: the copy source as r[13] gives the original size 747, exact 135 -> 165/212; left: sh3.exe keeps r as a pointer in a stack slot, high in bl, the shift counter in ebx and idx only in its argument slot)
void CPageBarracks::MoveToCareer(int idx)
{ PB_Late2();
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    bool high = g_Crew[idx + 13].grade >= 3;
    SCrewRec* r = &g_Crew[idx];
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
        g_5fce00--;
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
        g_5fce04--;
        SetQualification(pos, p->nB);
    }
    int count, cat;
    int last = GetCategoryUsed(idx, &count, &cat);
    if (IsSpecialSlotKind(cat)) {
        for (i = k; i <= last - 1; i++)
            g_Crew[i] = g_Crew[i + 1];
        g_Crew[count + idx + 12].id = -1;
        m_2108[count + idx - 1]->m_current = 12;
    } else {
        m_2108[idx]->m_current = 12;
        r[13].id = -1;
    }
    g_pGame->m_sim->m_career->m_30[cat] = GetSkill(cat, &g_pGame->m_sim->m_career->m_74[cat]);
    m_1300[cat]->m_value = g_pGame->m_sim->m_career->m_74[cat];
}

// Returns the selected officer (m_133c) to the pool's officer list (at most 32 candidates),
// sorted in by grade and renown, with his face and icon materials; the slider is updated.
// (g_5fcdfc-- after the record copy: the records and g_nOfficers are one object, the pools are a separate one, so the store stays after the rep movsd)
// FUNCTION: SH3 0x00426300
void CPageBarracks::ReturnOfficer()
{ PB_Late2();
    MenuMaterial* tmp[7];
    char buf[256];
    int grade = g_Crew[m_133c].grade;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    // SH3A-44 (B, FixReturnOfficerFull): the "pool full" refusal came after the officer had left his post
    // (id = -1, post icon shown empty) without reaching the pool; refuse first, he stays at his post
    if (m_134c + 1 > 32 && STAB_FIX(FixReturnOfficerFull)) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
        return;
    }
    g_Crew[m_133c].id = -1;
    int pos;
    for (pos = 0; pos < p->m_0; pos++) {
        if (p->e[pos].grade < grade)
            break;
        if (p->e[pos].grade == grade && p->e[pos].m_3c <= g_Crew[m_133c].m_3c)
            break;
    }
    m_1d38[m_133c]->m_state = 1;
    if (++m_134c > 32) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x67));
        m_134c--;
        return;
    }
    m_954--;
    int i, j;
    for (j = 0; j < 7; j++)
        tmp[j] = m_614[m_134c - 1]->m_mats[j];
    for (i = m_134c - 1; i > pos; i--) {
        m_89c[i] = m_89c[i - 1];
        SCrewRec* d = &g_CrewPools[g_CrewPoolSel].e[i];
        *d = d[-1];
        for (j = 0; j < 7; j++)
            m_614[i]->m_mats[j] = m_614[i - 1]->m_mats[j];
    }
    m_89c[pos] = m_91c[m_133c];
    sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_89c[pos], 0, 51), m_89c[pos])]);   // SH3A-46
    m_1160->SetBitmapChecked(m_89c[pos], buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);
    g_CrewPools[g_CrewPoolSel].e[pos] = g_Crew[m_133c];
    g_5fcdfc--;
    for (j = 0; j < 7; j++) {
        m_614[pos]->m_mats[j] = m_1358[m_133c]->m_mats[j];
        m_1358[m_133c]->m_mats[j] = tmp[j];
    }
    m_1358[m_133c]->m_state = 0;
    m_1348--;
    int q = pos / 3;
    int n = ++p->m_0;
    if (n <= 3) {
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
    } else {
        UpdateRank(q, n);
    }
    if (m_730->m_focusable == 1) {
        m_1330[m_1350] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_1330[0] = 0;
    }
    for (i = 0; i < 32; i++) {
        m_614[i]->m_state = 0;
        m_614[i]->m_current = 0;
    }
    int cnt = p->m_0;
    for (i = 0; i < 12; i++) {
        if (!PB_POOL_ICON_OK(m_1330[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_614[32..] is m_694[]
            m_694[i]->m_state = 0;
            continue;
        }
        m_614[m_1330[0] + i]->MoveTo(m_754[i], m_7d4[i], 32.0f, 40.0f, 0.0f);
        m_614[m_1330[0] + i]->m_state = m_1330[0] + i < cnt;
        m_694[i]->m_current = g_CrewPools[g_CrewPoolSel].e[m_1330[0] + i].grade - 6;
        m_694[i]->m_state = m_1330[0] + i < cnt;
    }
    UpdateSlider(p->m_0, 0, m_730->m_100);
}

// Hires the selected officer candidate (pool entry m_744) into officer post k: the record is
// copied, its category set (MapRankIndex), the officer count raised and the candidate's renown
// paid from the player's renown g_5f5fac; the pool list closes up.
// FUNCTION: SH3 0x004268d0
void CPageBarracks::HireOfficer(int k)
{ PB_Late2();
    MenuMaterial* tmp[7];
    char buf[256];
    int j;
    for (j = 0; j < 7; j++) {
        tmp[j] = m_1358[k]->m_mats[j];
        m_1358[k]->m_mats[j] = m_614[m_744]->m_mats[j];
    }
    m_1358[k]->MoveTo(m_1d6c[g_CampaignMode * 13 + k], m_1e3c[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0.0f);
    m_1348++;
    g_Crew[k] = g_CrewPools[g_CrewPoolSel].e[m_744];
    g_Crew[k].id = MapRankIndex(k);
    g_5fcdfc++;
    g_5f5fac -= g_CrewPools[g_CrewPoolSel].e[m_744].m_3c;
    m_1d38[k]->m_state = 0;
    m_91c[k] = m_89c[m_744];
    g_Crew[k].m_34 = m_91c[k];
    sprintf(buf, "DATA/Menu/Data/ofaces/%s.tga", g_OfficerFaces[STAB_SEL(StabClamp(m_91c[k], 0, 51), m_91c[k])]);   // SH3A-46
    m_1160->SetBitmapChecked(PB_OFFICER_FACE_FRAME(m_91c[k]), buf, 1, 9, 0xfffffffe, 0.0f, 0.0f, 1.0f, 0.625f);   // SH3A-48
    for (int i = m_744; i < m_134c - 1; i++) {
        m_89c[i] = m_89c[i + 1];
        g_CrewPools[g_CrewPoolSel].e[i] = g_CrewPools[g_CrewPoolSel].e[i + 1];
        for (j = 0; j < 7; j++)
            m_614[i]->m_mats[j] = m_614[i + 1]->m_mats[j];
    }
    m_1358[k]->m_state = 1;
    UpdateOfficer(k);
    m_954++;
    for (j = 0; j < 7; j++)
        m_614[m_134c - 1]->m_mats[j] = tmp[j];
    m_614[m_134c - 1]->m_state = 0;
    if (m_134c - m_1330[0] - 1 < 12)
        m_694[m_134c - m_1330[0] - 1]->m_state = 0;
    m_134c--;
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int n = --p->m_0;
    int q = m_744 / 3;
    if (n <= 3) {
        m_750 = 0;
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
        m_1330[0] = 0;
    } else {
        UpdateRank(q, n);
    }
    if (m_730->m_focusable == 1) {
        m_1330[0] = q >= 6 ? q * 3 - 15 : 0;
    } else {
        m_1330[0] = 0;
    }
    m_614[m_744]->m_current = 0;
    m_744 = -1;
    UpdateSlider(p->m_0, 0, m_730->m_100);
}

// Scrolls a pool list up by one entry (the slider's up arrow); PoolPageDown is the counterpart.
// FUNCTION: SH3 0x00426e20 (case 1 indexes m_1330 with `list`: c2 folds the case constant late, so the scroll origin is a register value in the sprintf line and the three-term index sorts as in sh3.exe; cases 0 and 2 name the element)
void CPageBarracks::PoolPageUp(int n, int list, int base)
{ PB_Late2();
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    if (n < 3) {
        m_734->m_focusable = 0;
        m_738->m_focusable = 0;
        m_730->m_100 = 0;
        m_730->m_104 = 1;
        m_730->m_focusable = 0;
        return;
    }
    m_734->m_focusable = 1;
    m_738->m_focusable = 1;
    m_730->m_focusable = 1;
    if (m_730->m_100 >= m_730->m_104)
        return;
    m_730->m_100++;
    if (--m_1330[list] < 0)
        m_1330[list] = 0;
    int i;
    if (list == 0) {
        int i; for (i = 0; i < 32; i++) {   // own counter (counter_scope_search, codegen-recipes item 93): PoolPageUp 0x426e20 1190 -> 1092
            m_614[i]->m_state = 0;
            m_614[i]->m_current = 0;
        }
        for (i = 0; i < 12; i++)
            m_95c[i]->m_state = 0;
    } else {
        for (i = 0; i < 12; i++)
            m_95c[i]->m_state = 0;
        for (i = 0; i < 32; i++)
            m_614[i]->m_state = 0;
    }
    switch (list) {
    case 0:
        for (i = 0; i < 12; i++) {
            if (!PB_POOL_ICON_OK(m_1330[0] + i)) {   // SH3A-47 (B, FixPoolListBounds): m_614[32..] is m_694[]
                m_694[i]->m_state = 0;
                continue;
            }
            m_614[m_1330[0] + i]->m_state = 1;
            m_614[m_1330[0] + i]->MoveTo(m_754[i], m_7d4[i], 32.0f, 40.0f, 0.0f);
            m_694[i]->m_state = m_1330[0] + i < n;
            m_694[i]->m_current = p->e[m_1330[0] + i].grade - 6;
        }
        for (i = 12; i < 21; i++) {
            if (!PB_POOL_ICON_OK(m_1330[0] + i))   // SH3A-47 (B): the 12..20 loop ran to m_614[40] (m_694[0..8]: grade badges hidden)
                break;
            m_614[m_1330[0] + i]->m_state = 0;
            m_614[m_1330[0] + i]->m_current = 0;
        }
        for (i = 0; i < 3; i++) {
            sprintf(m_bc8[i], "%s`T240`%.0f", p->e[m_1330[0] + i].name, p->e[m_1330[0] + i].m_3c);
            m_5e0[i]->m_state = m_1330[0] + i < n;
            m_5ec[i]->SetTextID(p->e[m_1330[0] + i].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[0] + i < n;
        }
        break;
    case 1:
        ShowPoolList(n, 1, base, 0);
        for (i = 0; i < 3; i++) {
            sprintf(m_bc8[i], "%s`T240`%.0f", p->e[base + i + m_1330[list]].name, p->e[base + i + m_1330[list]].m_3c);
            m_5e0[i]->m_state = m_1330[list] + i < n;
            m_5ec[i]->SetTextID(p->e[base + i + m_1330[list]].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[list] + i < n;
        }
        break;
    case 2:
        ShowPoolList(n, 2, base, 2);
        for (i = 0; i < 3; i++) {
            sprintf(m_bc8[i], "%s`T240`%.0f", p->e[i + base + m_1330[2]].name, p->e[i + base + m_1330[2]].m_3c);
            m_5e0[i]->m_state = m_1330[2] + i < n;
            m_5ec[i]->SetTextID(p->e[i + base + m_1330[2]].grade + 0xa0);
            m_5ec[i]->m_state = m_1330[2] + i < n;
        }
        break;
    }
}

// Category box (officers == false) or officer post (officers == true) under the mouse, using
// the per-campaign-mode boxes m_1434/m_14f4/m_15b4/m_1674 (x, y, w, h per category) and
// m_1d6c/m_1e3c/m_1f0c/m_1fdc (per officer post); while m_950 is set only highlighted targets
// count.  Officer hits on a category box map to the category's post.  -1 for none.
// FUNCTION: SH3 0x00427420
int CPageBarracks::HitOfficer(bool officers)
{ PB_Late2();
    float x = (float)g_MenuInput.m_mouseX;
    float y = (float)g_MenuInput.m_mouseY;
    int i;
    for (i = 0; i < 3; i++) {
        if (!officers ? x > m_1434[g_CampaignMode * 12 + i]
                        && m_15b4[g_CampaignMode * 12 + i] + m_1434[g_CampaignMode * 12 + i] > x
                        && m_14f4[g_CampaignMode * 12 + i] - m_1674[g_CampaignMode * 12 + i] < y
                        && y < m_14f4[g_CampaignMode * 12 + i]
                      : x > m_1d6c[g_CampaignMode * 13 + i]
                        && m_1f0c[g_CampaignMode * 13 + i] + m_1d6c[g_CampaignMode * 13 + i] > x
                        && m_1e3c[g_CampaignMode * 13 + i] - m_1fdc[g_CampaignMode * 13 + i] < y
                        && y < m_1e3c[g_CampaignMode * 13 + i]) {
            if (m_950 && (m_1404[i]->m_state == 1 || officers && m_1d38[i]->m_state == 1))
                return i;
            if (!m_950)
                return i;
        }
    }
    for (i = 3; i < 5; i++) {
        if (officers && x > m_1d6c[g_CampaignMode * 13 + i]
            && m_1f0c[g_CampaignMode * 13 + i] + m_1d6c[g_CampaignMode * 13 + i] > x
            && m_1e3c[g_CampaignMode * 13 + i] - m_1fdc[g_CampaignMode * 13 + i] < y
            && y < m_1e3c[g_CampaignMode * 13 + i])
            return i;
    }
    for (i = 3; i < 12; i++) {
        if (x > m_1434[g_CampaignMode * 12 + i]
            && m_15b4[g_CampaignMode * 12 + i] + m_1434[g_CampaignMode * 12 + i] > x
            && m_14f4[g_CampaignMode * 12 + i] - m_1674[g_CampaignMode * 12 + i] < y
            && y < m_14f4[g_CampaignMode * 12 + i]) {
            if (!m_950 || m_1404[i]->m_state == 1) {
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
        if (officers && x > m_1d6c[g_CampaignMode * 13 + i]
            && m_1f0c[g_CampaignMode * 13 + i] + m_1d6c[g_CampaignMode * 13 + i] > x
            && m_1e3c[g_CampaignMode * 13 + i] - m_1fdc[g_CampaignMode * 13 + i] < y
            && y < m_1e3c[g_CampaignMode * 13 + i])
            return i;
    }
    return -1;
}

// Officers serving category cat who are not kind 2: its post (posts 2..4 for category 2), plus
// post 12 for damage control (11).  CountTotal adds the crew (CountCategory).
// FUNCTION: SH3 0x00427770 (the cat == 11 test after the if/else keeps the cat != 2 copy of the shared tail; TU map, seventh pass)
int CPageBarracks::CountOfficers(int cat)
{ PB_Late2();
    int slot = OfficerSlot(cat);
    int n = 0;
    if (slot == -1) {
        WriteMessage("page_barracks->invalid officer index\n");
        return 0;
    }
    SCrewRec* crew = g_Crew;
    if (cat != 2) {
        if (crew[slot].id != -1 && crew[slot].kind != 2)
            n = 1;
    } else {
        if (crew[slot].id != -1 && crew[slot].kind != 2)
            n = 1;
        if (crew[slot + 1].id != -1 && crew[slot + 1].kind != 2)
            n++;
        if (crew[slot + 2].id != -1 && crew[slot + 2].kind != 2)
            n++;
    }
    if (cat == 11 && crew[12].id != -1 && crew[12].kind != 2)
        n++;
    return n;
}

// FUNCTION: SH3 0x00427830
int CPageBarracks::CountTotal(int cat)
{ PB_Late2();
    int n = CountCategory(cat);
    return CountOfficers(cat) + n;
}

// Hires pool entry idx (list A petty officers when `high`, list B seamen) into crew record
// `slot` of category id: pays its renown from g_5f5fac, raises the petty officer / seaman
// count and closes up the pool list.
// FUNCTION: SH3 0x00427860 (pb20, helper hP: the copy through `crew = g_Crew`; the low arm shifts with `base` (= 62 there) as sh3.exe)
void CPageBarracks::HireFromPool(int idx, int slot, int id, bool high)
{ PB_Late2();
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
    int base = 32;
    if (!high)
        base = 62;
    SCrewRec* crew = g_Crew;
    crew[slot] = p->e[base + idx];
    crew[slot].id = id;

    g_5f5fac -= g_CrewPools[g_CrewPoolSel].e[base + idx].m_3c;
    int i;
    if (high) {
        g_5fce00++;
        p->nA--;
        for (i = idx; i < p->nA; i++)
            p->e[32 + i] = p->e[33 + i];
    } else {
        g_5fce04++;
        p->nB--;
        for (i = idx; i < p->nB; i++)
            p->e[base + i] = p->e[base + i + 1];
    }
    m_2108[slot - 13]->m_current = m_95c[idx - m_1330[m_1350]]->m_current;
    m_2468[slot - 13]->m_current = m_9dc[idx - m_1330[m_1350]]->m_current;
    if (high)
        SetQualification(m_1330[m_1350], p->nA);
    else
        SetQualification(m_1330[m_1350], p->nB);
}

// Moves crew slot icon idx to box (a, b) with its specialisation and rest-mark icons; hides the
// drag icon m_2108[14].
// FUNCTION: SH3 0x00427a30
void CPageBarracks::ShowCrewIcons(int idx, int a, int b)
{ PB_Late2();
    SCrewRec* crew = g_crew; m_2108[idx]->MoveTo(m_1734[a][b], m_1a34[a][b], 16.0f, 40.0f, 0.0f);
    m_2468[idx]->m_state = crew[idx + 13].count != 0;
    m_22b8[idx]->m_state = crew[idx + 13].m_ac != 0;
    m_2108[14]->MoveTo(m_1734[0][14], m_1a34[0][14], 16.0f, 40.0f, 0.0f);
    m_2108[14]->m_state = 0;
}

// One hit on crew member i: his health counter m_a0 (initialised per grade from g_56f244)
// drops by 1.  Reaching (-1, 0] wounds a fit member (kind 1, wounded counter m_28 / g_5fd30c +1,
// fatigue set to the grade maximum); at -1 or below he is lost (RefreshCrew, wounded -1).
// FUNCTION: SH3 0x00427af0
void CPageBarracks::TickRecovery(int i)
{ PB_Late2();
    SCrewRec* crew = g_Crew;
    float v = crew[i].m_a0 - 1.0f;
    crew[i].m_a0 = v;
    if (v <= 0.0f && v > -1.0f && crew[i].kind == 0) {
        crew[i].kind = 1;
        m_28++;
        g_5fd30c = m_28;
        float f = g_56f1b4[crew[i].grade];
        if (crew[i].list[12] == 8)
            f = (1.0f - CareerB()->m_1d9910) * f;
        crew[i].m_54 = f;
        return;
    }
    if (v <= -1.0f) {
        RefreshCrew(i);
        m_28--;
        g_5fd30c = m_28;
    }
}

// Distributes n hits (casualties, despite the invented name) among the crew of category cat,
// its officer(s) and, when cat is the compartment damage control works in (g_541c6c), the
// damage control team (records 0x6d.. and post 11): while n covers everybody each member takes
// one TickRecovery, the remainder goes to random members.
// FUNCTION: SH3 0x00427bc0 (pb20, helper hP: the officer records through `crew = g_Crew`; the 0x6d.. loop's start assigned before its bound `first + i`)
void CPageBarracks::RecoverCrew(float n, int cat)
{ PB_Late2();
    int count = 0;
    int list[25];
    int i;
    if (n <= 0.0f)
        return;
    for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)   // own counter (counter_scope_search, codegen-recipes item 93): RecoverCrew 0x427bc0 708 -> 141, the original size
        if (g_Crew[i].id != -1 && g_Crew[i].m_a0 >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = i;   // SH3A-38: list[25] (26+ fit men overwrote the return address)
    int slot = OfficerSlot(cat);
    if (slot == -1) {
        WriteMessage("page_barracks->invalid officer index\n");
        return;
    }
    SCrewRec* crew = g_Crew;   // pb20 (helper hP): the officer records through `crew = g_Crew` (MoveToOfficer's idiom)
    if (cat != 9 && cat != 10) {
        if (crew[slot].id != -1 && crew[slot].m_a0 >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = slot;   // SH3A-38
    }
    if (cat == 2) {
        int k = slot + 1;
        if (crew[k].id != -1 && crew[k].m_a0 >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = k;   // SH3A-38
        if (crew[k + 1].id != -1 && crew[k + 1].m_a0 >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = k + 1;   // SH3A-38
    }
    if (g_541c6c == cat) {
        i = 0x6d;
        int last = g_CrewLimits[g_CampaignMode * 12 + 11].first + i;
        // SH3A-39 (B, FixDamageControlCasualties): the team is records 107 .. 107 + quota (g_CrewRanges[11]);
        // 0x6d skipped its first two men
        if (STAB_FIX(FixDamageControlCasualties)) { i = g_CrewRanges[11].first; last = g_CrewRanges[11].last; }
        for (; i < last; i++)
            if (g_Crew[i].id != -1 && g_Crew[i].m_a0 >= 0.0f)
                list[STAB_SEL(count < 25 ? count++ : 24, count++)] = i;   // SH3A-38
        if (g_Crew[11].id != -1 && g_Crew[11].m_a0 >= 0.0f)
            list[STAB_SEL(count < 25 ? count++ : 24, count++)] = 11;   // SH3A-38
    }
    if (count == 0)
        return;
    while (count <= n) {
        bool stabTicked = false;    // A2-EXE-11
        for (i = 0; i < count; i++) {
            if (g_Crew[list[i]].m_a0 >= 0.0f) {
                stabTicked = true;
                TickRecovery(list[i]);
                if (g_Crew[list[i]].m_a0 <= -1.0f) {   // A2-EXE-11: the original test (SH3A-40 now ends the loops below instead)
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
        if (StabOn()) {         // SH3A-40 / A2-EXE-11: no member left with m_a0 >= 0: the original drew forever; otherwise the same draws
            int q = 0;
            while (q < count && g_Crew[list[q]].m_a0 < 0.0f)
                q++;
            if (q == count)
                return;
        }
        int k = (int)(count * (Random32() * 2.3283064365386963e-10));
        if (g_Crew[list[k]].m_a0 >= 0.0f) {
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
{ PB_Late2();
    CCrewRange* r = &g_CrewRanges[cat];
    for (int i = r->first; i < r->last; i++) {
        if (g_crew[i].id == -1 || g_crew[i].kind != 0)
            continue;
        if (g_crew[i].list[0] == 7 && (cat == 6 || cat == 7))
            continue;
        if (low) {
            if (g_crew[i].grade > 2)
                continue;
        } else if (g_crew[i].grade <= 2) {
            continue;
        }
        g_crew[i].id = -1;
        return i;
    }
    return -1;
}

// MoveCrew with the category's own occupancy: moves record idx into category cat if it has room;
// with `update` also the fatigue step, the category's new skill level and, for records below
// 17, the m_4c mark.  MoveToOfficer is the variant without the skill update.
// FUNCTION: SH3 0x00428140 (pb20, helper hP: the record moves written through `crew = g_Crew` as MoveToOfficer)
bool CPageBarracks::MoveToCategory(int cat, int idx, bool update)
{ PB_Late2(); STAB_RETV(cat < 0, false)   // SH3A-49: no category (cats[] -1 entries)
    int first, slot;
    if (CountUsed(cat) < g_CrewLimits[cat + g_CampaignMode * 12].first)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1) {
        WriteMessage("iOff = -1\n");
        return false;
    }
    if (CanUseSlot(cat, &slot)) {
        SCrewRec* crew = g_Crew;   // pb20 (helper hP): MoveToOfficer's idiom
        crew[idx].id = -1;
        crew[slot] = crew[idx];
        crew[slot].id = cat;

        if (update) {
            if (cat != 6 && cat != 7) {
                AddFatigue(slot, cat);
                g_pGame->m_sim->m_career->m_30[cat] = GetSkill(cat, &g_pGame->m_sim->m_career->m_74[cat]);
                m_1300[cat]->m_value = g_pGame->m_sim->m_career->m_74[cat];
            }
            if (idx < 17)
                crew[slot].m_4c = true;
        }
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x00428290
bool CPageBarracks::MoveToOfficer(int cat, int idx)
{ PB_Late2();
    int first, slot;
    if (CountUsed(cat) < g_CrewLimits[cat + g_CampaignMode * 12].first)
        slot = FindEmpty2(cat, &first, &slot, idx - 13);
    else
        return false;
    if (slot == -1) {
        WriteMessage("iOff = -1\n");
        return false;
    }
    if (CanUseSlot(cat, &slot) && (cat != 11 || g_Crew[idx].kind == 0)) {
        SCrewRec* crew = g_Crew;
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
{ PB_Late2();
    if (m_38[MapRankIndex(b)] >= 0.99f) {
        if (!quiet)
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    SwapOfficerIcons(a, b);
    m_1358[b]->m_state = 1;
    m_1d38[b]->m_state = 0;
    m_91c[b] = m_91c[a];
    SCrewRec* crew = g_Crew; SCrewRec* dst = &crew[b];
    crew[b] = *CrewPtr(a);
    m_1358[a]->m_state = 0;
    CrewPtr(a)->id = -1;
    m_1d38[a]->m_state = 1;
    dst->id = MapRankIndex(b);
    UpdateOfficer(a);
    UpdateOfficer(b);
}

// Recomputes the skill level (career m_30[cat], fraction m_74[cat], bar m_1300) of the
// category of officer post `rank`; the deck post updates bridge, flak and deck gun together.
// FUNCTION: SH3 0x00428480
void CPageBarracks::UpdateRankSkill(int rank)
{ PB_Late2();
    int k = MapRankIndex(rank);
    if (k != 0 && k != 9 && k != 10) {
        g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
        m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
    } else {
        g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
        m_1300[0]->m_value = g_pGame->m_sim->m_career->m_74[0];
        g_pGame->m_sim->m_career->m_30[10] = GetSkill(10, &g_pGame->m_sim->m_career->m_74[10]);
        m_1300[10]->m_value = g_pGame->m_sim->m_career->m_74[10];
        if (g_CampaignMode == 1 || g_CampaignMode == 2) {
            g_pGame->m_sim->m_career->m_30[9] = GetSkill(9, &g_pGame->m_sim->m_career->m_74[9]);
            m_1300[9]->m_value = g_pGame->m_sim->m_career->m_74[9];
        }
    }
}

// For the quarters (6, 7): m_384[cat - 6] = whether a fit petty officer or the officer there has
// the quarters' specialisation (7, the medic by the table of GetCrewTarget).
// FUNCTION: SH3 0x00428620
void CPageBarracks::UpdateCategoryMark(int cat)
{ PB_Late2();
    if (cat == 6 || cat == 7) {
        int t[3];
        t[0] = 0;
        GetCrewTarget(cat, t);
        int target = t[0];
        m_384[cat - 6] = false;
        for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++)
            if (g_crew[i].id != -1 && g_crew[i].grade >= 3 && g_crew[i].kind == 0
                && g_crew[i].count != 0 && g_crew[i].list[0] == target)
                m_384[cat - 6] = true;
        if (g_crew[cat + 2].id != -1 && g_crew[cat + 2].kind == 0 && g_crew[cat + 2].count != 0)
            for (int j = 0; j < g_crew[cat + 2].count; j++)
                if (g_crew[cat + 2].list[j] == target)
                    m_384[cat - 6] = true;
    }
}

// Puts officer a into the empty post cat (with the fatigue step and skill refresh); false when
// the post is taken.  (The message test `cat < 2 && cat > 4` can never be true, as in sh3.exe.)
// FUNCTION: SH3 0x00428710
bool CPageBarracks::FillOfficer(int a, int cat)
{ PB_Late2();
    if (g_Crew[cat].id == -1) {
        AssignOfficer(a, cat, 0);
        int k = MapRankIndex(cat);
        if (cat != 8 && cat != 9)
            AddFatigue(cat, k);
        GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
        m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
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
{ PB_Late2();
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1)
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_Crew[i].id == -1 || g_Crew[i].grade < 3 || g_Crew[i].kind != 0 || g_Crew[i].m_ac
                || (cats[c] == 6 || cats[c] == 7) && g_Crew[i].list[0] == 7)
                continue;
            for (int k = 0; k < 12; k++) {
                int tg = targets[k];
                if (tg == -1 || !(m_38[tg] < 0.99f) || !(m_68[tg] < 0.99f))
                    continue;
                float eff = (1.0f - (1.0f - g_56f1fc[g_Crew[i].grade]) * g_Crew[i].m_54)
                          * ((1.0f - g_56f1d8[g_Crew[i].grade]) * g_Crew[i].m_50 + g_56f1d8[g_Crew[i].grade]);
                int lim = g_CrewLimits[cats[c] + g_CampaignMode * 12].first;
                int j;
                for (j = 0; j < 12; j++)
                    if (g_56f030[j] == lim)
                        break;
                float need = g_pGame->m_sim->m_career->m_74[cats[c]] * g_56f0cc[j];
                if (need > eff)
                    need -= eff;
                else
                    need = 0.0f;
                if (g_Crew[i].grade >= 3 && g_Crew[i].grade < 6 && g_Crew[i].count != 0) {
                    int t[3];
                    t[0] = 0;
                    GetCrewTarget(tg, t);
                    if (g_Crew[i].list[0] == t[0] && (need == 0.0f || need > g_56f064[j] || tg == 0)) {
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
// FUNCTION: SH3 0x00428b00 (FITTED: the second arm's skill update reads targets[k] through a reference, which gives the original's scratch registers after GetSkill; TU map, eleventh pass)
void CPageBarracks::BalanceGive(int* cats, int* counts, int* targets, bool low, int* t, bool* changed)
{ PB_Late2(); SCrewRec* crew = g_Crew;
    int start = 0;
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            int k;
            if (low) {
                if (crew[i].id != -1 && crew[i].grade < 3 && crew[i].kind == 0 && !crew[i].m_ac) {
                    for (k = start; k < 12; k++) {
                        int tg = targets[k];
                        if (tg != -1 && m_38[tg] < 0.99f && m_68[tg] < 0.99f
                            && (g_pGame->m_sim->m_career->m_30[tg] < 0.3f || tg == 0 || tg == 10 || tg == 9)
                            && MoveCrew(tg, i, counts)) {
                        counts[cats[c]]--;
                        start = k;
                        if (counts[cats[c]] == 0)
                            cats[c] = -1;
                        counts[targets[k]]++;
                        g_pGame->m_sim->m_career->m_30[targets[k]] = GetSkill(targets[k], &g_pGame->m_sim->m_career->m_74[targets[k]]);
                        if (g_pGame->m_sim->m_career->m_30[targets[k]] >= 0.33f && targets[k] != 9
                            && targets[k] != 10 && targets[k] != 0)
                            targets[k] = -1;
                        if (changed)
                            *changed = true;
                        break;
                        }
                    }
                }
            } else if (crew[i].id != -1 && crew[i].grade >= 3 && crew[i].kind == 0 && !crew[i].m_ac
                       && (cats[c] != 6 && cats[c] != 7 || crew[i].list[0] != *t)) {
                for (k = start; k < 12; k++) {
                    int tg = targets[k];
                    if (tg != -1 && m_38[tg] < 0.99f && m_68[tg] < 0.99f
                        && g_pGame->m_sim->m_career->m_30[tg] < 0.3f && MoveCrew(tg, i, counts)) {
                    counts[cats[c]]--;
                    start = k;
                    if (counts[cats[c]] == 0)
                        cats[c] = -1;
                    counts[targets[k]]++;
                    { int& tk = targets[k]; g_pGame->m_sim->m_career->m_30[tk] = GetSkill(tk, &g_pGame->m_sim->m_career->m_74[tk]); }   // FITTED: reference (TU map, eleventh pass)
                    if (g_pGame->m_sim->m_career->m_30[targets[k]] >= 0.33f && targets[k] != 9
                        && targets[k] != 10 && targets[k] != 0)
                        targets[k] = -1;
                    if (changed)
                        *changed = true;
                    break;
                    }
                }
            }
            if (StabOn() && cats[c] == -1)   // A3-G1-20 (A): the source category was emptied: the scan went on with g_CrewRanges[-1] and counts[-1]--
                break;
        }
    }
}

// Watch-plan helper: replaces the hurt or tired members of each usable target category by fit,
// rested seamen of the source categories (low; deck gun / flak mount rules kept), or sends them
// to free bunks in the quarters 6 / 7 (!low).  Recomputes each target's skill level.
// FUNCTION: SH3 0x00428eb0 (FITTED: the crew alias in the m_ac test and the else-branch id bases the j-loop pointer at .id; TU map, seventh pass)
void CPageBarracks::BalanceTake(int* cats, int* counts, int* targets, bool low, int* t, bool* changed)
{ PB_Late2();   SCrewRec* crew = g_Crew;
    for (int k = 0; k < 12; k++) {
        if (targets[k] == -1 || !(m_38[targets[k]] < 0.99f))
            continue;
        for (int i = g_CrewRanges[targets[k]].first; i < g_CrewRanges[targets[k]].last; i++) {
            if (g_Crew[i].id == -1 || g_Crew[i].kind == 0 && !g_Crew[i].m_ac)
                continue;
            bool done = false;
            for (int c = 0; c < 12; c++) {
                int cat = cats[c];
                if (cat == -1 || done)
                    continue;
                for (int j = g_CrewRanges[cat].first; j < g_CrewRanges[cat].last; j++) {
                    if (low) {
                        if (g_Crew[j].id != -1 && g_Crew[j].grade < 3 && g_Crew[j].kind == 0
                            && !crew[j].m_ac) {
                            if ((targets[k] != 9 && cat != 9 || !CareerB()->m_1da47e)
                                && (targets[k] != 10
                                    || !CareerB()->m_1da481[GetSpecialType(i - g_CrewRanges[10].first)])
                                && ((STAB_FIX(FixWatchPlanFlakCheck) ? cat : cats[k]) != 10   // SH3A-41 (B, FixWatchPlanFlakCheck): the source category, not cats[k] (k is the target index: GetSpecialType of a non-flak slot read past t[6])
                                    || !CareerB()->m_1da481[GetSpecialType(j - g_CrewRanges[10].first)])) {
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
        g_pGame->m_sim->m_career->m_30[targets[k]] = GetSkill(targets[k], &g_pGame->m_sim->m_career->m_74[targets[k]]);
        if (g_pGame->m_sim->m_career->m_30[targets[k]] >= 0.33f && targets[k] != 0 && targets[k] != 9
            && targets[k] != 10)
            targets[k] = -1;
    }
}

// A full watch rotation over the source / target tables of a watch plan button: replace the
// tired and hurt (seamen, then petty officers), then reinforce weak stations (seamen, then
// petty officers); medics (specialisation 7) stay in the quarters.
// FUNCTION: SH3 0x004291a0
void CPageBarracks::BalanceAll(int* cats, int* counts, int* targets, bool* changed)
{ PB_Late2();
    int t[3] = {7, 0, 0};
    BalanceTake(cats, counts, targets, true, t, changed);
    BalanceTake(cats, counts, targets, false, t, changed);
    BalanceGive(cats, counts, targets, true, t, changed);
    BalanceGive(cats, counts, targets, false, t, changed);
}

// FUNCTION: SH3 0x00429230 (byte-array form, as gameinfo.cpp CGameInfoStream; `inline': Serialize 0x42b060 inlines it behind its first loop and calls it in front, c2's own decision, codegen-recipes items 200 / 203)
inline bool CNetStream::WriteInt(unsigned int v)
{ PB_Late2();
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
// name (string 0xf5 + k) and its description (0xb4 + k) in the text box m_2c38.
// FUNCTION: SH3 0x00429280
void CPageBarracks::ShowPromotionText(int k)
{ PB_Late2();
    if (m_133c == -1 && m_1340 == -1 && m_1344 == -1) {
        int n = 0;
        for (int i = 0; i < 11; i++)
            if (!CareerB()->m_1da447[i])
                n++;
        if (n == 11) {
            if (k < n) {
                char* name = MenuStr(k + 0xf5);
                char* fmt = MenuStr(0x23);
                STAB_DO(StabFmtCut(m_2c44, sizeof(m_2c44), fmt, "ss", StabSLen(name, MenuStr(k + 0xb4)), name, MenuStr(k + 0xb4))) STAB_ORIG(sprintf(m_2c44, fmt, name, MenuStr(k + 0xb4)))   // UI-12
            } else {
                char* name = MenuStr(k + 0xf5);
                char* fmt = MenuStr(0x23);
                STAB_DO(StabFmtCut(m_2c44, sizeof(m_2c44), fmt, "ss", StabSLen(name, MenuStr(k + 0xb4)), name, MenuStr(k + 0xb4))) STAB_ORIG(sprintf(m_2c44, fmt, name, MenuStr(k + 0xb4)))   // UI-12
            }
            m_2c38->MoveTo(290.0f, 316.0f, 390.0f, 167.0f, 0.0f);
            m_2c38->m_firstLine = 0;
            m_2e44[0] = 0;
            char* t = m_3044; t[0] = 0;   // through a pointer: keeps the m_2c38 reload below the store (fitted)
            m_2c38->m_state = 1;
            m_2c3c->m_state = 1;
            m_2c40->m_state = 1;
        }
    }
}

// Recomputes the skill level of the category of officer post `rank` (or, for rank -1, of the
// category that crew slot cat belongs to).
// FUNCTION: SH3 0x004293e0
void CPageBarracks::UpdateSkill(int rank, int cat)
{ PB_Late2();
    int k = rank != -1 ? MapRankIndex(rank) : -1;
    if (k == -1)
        GetCategoryUsed(cat, &cat, &k);
    g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
    m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
}


inline int FindEmptyInl(int cat)
{
    int last = g_CrewRanges[cat].last - 1;
    int i;
    for (i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_Crew[i].id == -1)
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
{ PB_Late2();
    int i;
    if (g_Crew[11].id != -1) {
        for (i = 2; i < 8; i++) {
            if (g_Crew[i].id == -1) {
                SCrewRec* crew = g_Crew;
                crew[i] = crew[11];
                crew[i].id = MapRankIndex(i);
                crew[11].id = -1;
                goto done;
            }
        }
        if (g_Crew[0].id == -1) {
            g_Crew[0] = g_Crew[11];
            g_Crew[0].id = MapRankIndex(0);
            g_Crew[11].id = -1;
        }
    }
done:
    for (i = g_CrewRanges[11].first; i < g_CrewRanges[11].last; i++) {
        if (g_Crew[i].id == -1)
            continue;
        if (CountUsedInl(6) < g_CrewLimits[g_CampaignMode * 12 + 6].first) {
            int slot = FindEmptyInl(6);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_Crew;
                crew[i].id = -1;
                crew[slot] = crew[i];
                crew[slot].id = 6;

                continue;
            }
        }
        if (CountUsedInl(7) < g_CrewLimits[g_CampaignMode * 12 + 7].first) {
            int slot = FindEmptyInl(7);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_Crew;
                crew[i].id = -1;
                crew[slot] = crew[i];
                crew[slot].id = 7;

                continue;
            }
        }
        if (CountUsedInl(1) < g_CrewLimits[g_CampaignMode * 12 + 1].first) {
            int first, last;
            int slot = FindEmpty2(1, &first, &last, i - 13);
            if (slot == -1) {
                WriteMessage("iOff = -1\n");
            } else {
                SCrewRec* crew = g_Crew;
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
{ PB_Late2();
    int sel = m_380;
    if (sel == idx && !m_2658) {
        int a;
        GetSelection(sel, &a, &idx);
        ShowCrewIcons(sel, a, idx);
        g_MenuInput.RestoreModal();
        m_1d34 = false;
        m_380 = -1;
    }
}

// RefreshCrewIfDue for every crew and officer record: the whole crew is lost.  (name invented)
// FUNCTION: SH3 0x00429850
void CPageBarracks::RefreshAll()
{ PB_Late2();
    int i;
    for (int c = 0; c < 12; c++) {
        int last = g_CrewRanges[c].last - 1;
        for (i = g_CrewRanges[c].first; i <= last; i++) {
            if (g_crew[i].id != -1) {
                if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                    RefreshCrewIfDue(i);
                else if (g_crew[i].m_a0 > 0.0f)
                    RefreshCrew(i);
                else if (g_crew[i].m_a0 == 0.0f) {
                    g_5fd30c = --m_28;
                    RefreshCrew(i);
                }

            }
        }
    }
    for (i = 0; i < 13; i++) {
        if (g_crew[i].id != -1) {
            if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                RefreshCrewIfDue(i);
            else if (g_crew[i].m_a0 > 0.0f)
                RefreshCrew(i);
            else if (g_crew[i].m_a0 == 0.0f) {
                g_5fd30c = --m_28;
                RefreshCrew(i);
            }

        }
    }
}

// Redraws the slot icons of category cat (member frame, specialisation, rest mark, grade bar;
// empty slots frame 12); categories the boat class lacks are skipped.
// FUNCTION: SH3 0x00429940
void CPageBarracks::RefreshCategory(int cat)
{ PB_Late2();
    int last = g_CrewRanges[cat].last - 14;
    for (int i = g_CrewRanges[cat].first - 13; i <= last; i++) {
        if ((cat == 8 || cat == 9) && (g_CampaignMode == 0 || g_CampaignMode == 3))
            return;
        SCrewRec* r = &g_crew[i + 13];
        if (r->id != -1) {
            ShowCrew(i);
            m_2108[i]->m_state = 1;
            m_2468[i]->m_current = r->count ? r->list[0] : -1;
            m_2468[i]->m_state = r->count != 0;
            m_22b8[i]->m_state = r->m_ac != 0;
            m_2108[i]->m_barFrame = r->grade < 3 ? 6 : 4;
            DropSelection(i);
        } else {
            m_2108[i]->m_state = 1;
            m_2108[i]->m_current = 12;
            m_22b8[i]->m_state = 0;
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && i < 15) {
                if (m_3f8 == 2 && ((bool (*)())IsCampaignOver)() || m_1404[cat]->m_state == 1)
                    m_2108[i]->m_state = 1;
                else
                    m_2108[i]->m_state = 0;
            }
            if (!(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) && cat == 11)
                m_2108[i]->m_state = 0;
            DropSelection(i);
            m_2468[i]->m_state = 0;
        }
    }
}

// When m_308 is set: redraws all categories and recomputes their skill levels once.
// FUNCTION: SH3 0x00429b10
void CPageBarracks::ApplySkills()
{ PB_Late2();
    if (m_308) {
        for (int i = 0; i < 12; i++) {
            RefreshCategory(i);
            g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
            m_1300[i]->m_value = g_pGame->m_sim->m_career->m_74[i];
        }
        m_308 = false;
    }
}

// Redraws category cat and its officer post(s) (and damage control when it works there).
// FUNCTION: SH3 0x00429bb0
void CPageBarracks::SelectOfficer(int cat)
{ PB_Late2();
    RefreshCategory(cat);
    if (g_541c6c == cat) {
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
{ PB_Late2();
    float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
    if (!g_pGame->m_sim->m_career->m_1fea5c) {
        float d = k * dt * 0.2f;
        if (!(d <= 0.0f)) {
            *value -= d * (1.0f / 60.0f);
            if (*value < 0.0f)
                *value = 0.0f;
        }
    }
}

// Damage view gauges of compartment i for value v: the bar frame (SetGaugeBar) and the icon
// frame m_2760[i] (2 / 5 / 8 for < 0.6, < 0.99, >= 0.99; +2 where damage control works).
// SetGauge2 also stores v in m_38[i].
// FUNCTION: SH3 0x00429cc0
void CPageBarracks::SetGauge(int i, float v)
{ PB_Late2();
    if (i != -1) {
        SetGaugeBar(v, &m_2714[i]->m_current, i, 0);
        int* p = &m_2760[i]->m_current;
        if (v > 0.0f) {
            if (v < 0.6f)
                *p = 2;
            else if (v < 0.99f)
                *p = 5;
            else if (v >= 0.99f)
                *p = 8;
            if (i == g_541c6c)
                *p += 2;
        }
    }
}

// FUNCTION: SH3 0x00429d70
void CPageBarracks::SetGauge2(float v, int i)
{ PB_Late2();
    if (i != -1) {
        SetGaugeBar(v, &m_2714[i]->m_current, i, 0);
        int* p = &m_2760[i]->m_current;
        if (v > 0.0f) {
            if (v < 0.6f)
                *p = 2;
            else if (v < 0.99f)
                *p = 5;
            else if (v >= 0.99f)
                *p = 8;
            if (i == g_541c6c)
                *p += 2;
        }
        m_38[i] = v;
    }
}

// Repairs (despite the invented name "Train"): the damage-control functions 0x429e20..0x42a770.
// TrainOfficer: once the work accumulator *acc reaches 1, the compartment's damage m_38[cat] and
// *out are lowered at the work rate of the compartment's crew strength (career m_74[cat], plus
// the damage control team's m_74[11] when it works there, g_541c6c); when the damage reaches 0
// a "repaired" entry (string 0x2c3) goes to the patrol log.
// FUNCTION: SH3 0x00429e20
void CPageBarracks::TrainOfficer(float* p, int cat, float* acc, float* out)
{ PB_Late2();
    float s = g_pGame->m_sim->m_career->m_74[cat];
    if (*acc >= 1.0f) {
        *acc = 0;
        if (g_541c6c == cat)
            s += g_pGame->m_sim->m_career->m_74[11];
        DecayMorale(s, cat);
        Decay(s, out);
        if ((*p = m_38[cat]) == 0.0f) {
            long date, time;
            GetDateTimeFromSystemTime(SimTime(), &date, &time);
            char* fmt = MenuStr(0x2c3);
            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(cat + 0x27c)), MenuStr(cat + 0x27c))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(cat + 0x27c))) long t = time; long d = date;  // FITTED: date/time copied before the log entry (TU map); UI-12
            if (CareerInfo()->IsCrewSlotFilled(0))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, 0, d, t, 0));
        }
    }
}

// Whether compartment cat has enough able hands to repair: crew + officers (+ the damage
// control team when it works there) not kind 2, at least 2 (4 in category 3).
// FUNCTION: SH3 0x00429f90
bool CPageBarracks::IsCategoryFull(int cat)
{ PB_Late2();
    int c = CountCategory(cat);
    int n = CountOfficers(cat) + c;
    if (g_541c6c == cat) {
        int k = CountCategory(11);
        int m = 0;
        if (g_crew[11].id != -1 && g_crew[11].kind != 2)
            m = 1;
        if (g_crew[12].id != -1 && g_crew[12].kind != 2)
            m++;
        n += m + k;
    }
    if (n >= 2 && cat != 3 || cat == 3 && n >= 4)
        return true;
    return false;
}

// Repairs compartment cat (TrainOfficer) if it is damaged but not destroyed (0 < m_38 < 0.99),
// someone works on it and IsCategoryFull; the deck categories (0, 9, 10) also need career flag
// m_1da481[3].  Otherwise the accumulator is reset.
// FUNCTION: SH3 0x0042a020
void CPageBarracks::TryTrainOfficer(float* p, int cat, float* acc, float* out)
{ PB_Late2();
    if (m_38[cat] < 0.99f && m_38[cat] > 0.0f) {
        CCareer* c = CareerB();
        if (g_pGame->m_sim->m_career->m_74[cat] != 0.0f
            || g_541c6c == cat && g_pGame->m_sim->m_career->m_74[11] != 0.0f) {
            if (IsOfficerCat(cat)) {
                if (c->m_1da481[3] && IsCategoryFull(cat)) {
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
// published in g_5fd860 for the simulation); at 0 the item's "repaired" log entry is posted
// (GetItemLogInfo gives the log slot and string).  TryTrainItem applies the same conditions as
// TryTrainOfficer (deck subsystems: IsSpecialItem).
// FUNCTION: SH3 0x0042a130
void CPageBarracks::TrainItem(float* p, int k, int cat, float* acc, int item)
{ PB_Late2();
    if (item != -1) {
        // SH3A-59 (B, FixDuplicateItemRepair): the second of two identical units (item 0x12 / 0x14, see
        // UpdateCrew): its own g_5fd860 slot and its own name in the "repaired" entry (the names as
        // UpdateCrew's "damaged" entry gives them)
        if (*acc >= 1.0f) {
            *acc = 0;
            if (g_541c6c == cat)
                CP_BARRACKS_REPAIR_DECAY(Decay, g_pGame->m_sim->m_career->m_74[cat] + g_pGame->m_sim->m_career->m_74[11], p);
            else
                CP_BARRACKS_REPAIR_DECAY(Decay, g_pGame->m_sim->m_career->m_74[cat], p);
            SetGauge(cat, *p);
            g_5fd860[item] = *p;
            if (*p == 0.0f) {
                long date, time;
                GetDateTimeFromSystemTime(SimTime(), &date, &time);
                int slot, text;
                GetItemLogInfo(k, &slot, &text);
                int id = item + 0x1c3;
                if (g_CampaignMode == 3 && item == 0x12)
                    id = 0x1c5;
                else if (g_CampaignMode == 3 && item == 0x14)
                    id = 0x1d2;
                STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), MenuStr(text), "s", StabSLen(MenuStr(id)), MenuStr(id))) STAB_ORIG(sprintf(m_35dc, MenuStr(text), MenuStr(id)))   // UI-12
                if (slot != -1 && CareerInfo()->IsCrewSlotFilled(slot))
                    PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, slot, date, time, 0));
            }
        }
        return;
    }
    if (*acc >= 1.0f) {
        *acc = 0;
        if (g_541c6c == cat)
            CP_BARRACKS_REPAIR_DECAY(Decay, g_pGame->m_sim->m_career->m_74[cat] + g_pGame->m_sim->m_career->m_74[11], p);
        else
            CP_BARRACKS_REPAIR_DECAY(Decay, g_pGame->m_sim->m_career->m_74[cat], p);
        SetGauge(cat, *p);
        if (g_566960[k] != -1)
            g_5fd860[g_566960[k]] = *p;
        if (*p == 0.0f) {
            long date, time;
            GetDateTimeFromSystemTime(SimTime(), &date, &time);
            int slot, text;
            GetItemLogInfo(k, &slot, &text); int id = g_566960[k] + 0x1c3;
            char* fmt = MenuStr(text);
            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(id)), MenuStr(id))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(id))) int s = slot; long t = time; long d = date;  // FITTED: date/time copied before the log entry (TU map); UI-12
            if (s != -1 && CareerInfo()->IsCrewSlotFilled(s))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, s, d, t, 0));
        }
    }
}

// FUNCTION: SH3 0x0042a2d0
void CPageBarracks::TryTrainItem(float* v, int k, int cat, float* out, int item)
{ PB_Late2();
    if (*v < 1.0f && *v > 0.0f) {
        CCareer* c = CareerB();
        if (g_pGame->m_sim->m_career->m_74[cat] != 0.0f
            || g_541c6c == cat && g_pGame->m_sim->m_career->m_74[11] != 0.0f) {
            if (IsSpecialItem(g_566960[k])) {   // (SH3A-59: the unit's kind, the same for both units)
                if (c->m_1da481[3] && IsCategoryFull(cat)) {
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

// Per-tick update of a damaged equipment item (its damage value at item->m_a4): copies it to
// g_5fd860, accumulates repair work time, repairs it, updates the gauge and colour, and posts
// the "damaged" (0x279) / "destroyed" (0x27a, at 0.99) log entries once each (m_3244 / m_3270).
// FUNCTION: SH3 0x0042a3e0 (the item index is its own local, defined after the g_5fd860 store, which comes first (the original loads *item->m_a4 above the g_itemTrainTime store); the last test reads item->m_a4 again (no jump threading); TU map, eleventh pass)
void CPageBarracks::UpdateItem(CBarracksItem* item, int k, int cat, int* count, int n, int base, float add, long date, long time)
{ PB_Late2();
    g_5fd860[n + k - base] = *item->m_a4;
    g_itemTrainTime[g_566960[k]] += add;
    int idx = n + k - base;
    TryTrainItem(item->m_a4, k, cat, &g_itemTrainTime[g_566960[k]]);
    CareerB()->m_1da452[g_566960[k]] = true;
    SetGauge(cat, *item->m_a4);
    if (cat == 10)
        CareerB()->m_1da481[GetSpecialType(k - base)] = false;
    else
        CareerB()->m_1da463[cat * 3 - base + k] = 0;
    if (*item->m_a4 != 0.0f) {
        SetItemColor(g_566960[k], true, *item->m_a4);
        (*count)++;
        float* v = item->m_a4;
        if (*v < 0.99f && !m_3244[idx]) {
            char* fmt = MenuStr(0x279);
            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(idx + 0x1c3)), MenuStr(idx + 0x1c3))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(idx + 0x1c3)))   // UI-12
            if (CareerInfo()->IsCrewSlotFilled(2))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, 2, date, time, 0));
            m_3244[idx] = true;
            return;
        }
        if (*v >= 0.99f && !m_3270[idx]) {
            char* fmt = MenuStr(0x27a);
            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(idx + 0x1c3)), MenuStr(idx + 0x1c3))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(idx + 0x1c3)))   // UI-12
            if (CareerInfo()->IsCrewSlotFilled(2))
                PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, 2, date, time, 0));
            m_3270[idx] = true;
            CareerB()->m_1da463[cat * 3 - base + k] = 1;
            CareerB()->m_1da452[g_566960[k]] = false;
            return;
        }
        if (*item->m_a4 >= 0.99f)
            CareerB()->m_1da452[g_566960[k]] = false;
    } else {
        m_3244[idx] = false;
        m_3270[idx] = false;
        int t = g_566960[k];
        m_2664[t]->m_state = 0;
        ColorToQuat(0xffffffff, *(Quat*)m_2664[t]->m_tint, true);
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
{ PB_Late2();
    int i;
    if (cat < 0 || cat > 11) {
        WriteMessage("page_barracks->invalid index_comp\n");
        return;
    }
    if (*open >= 0.99f && m_38[cat] != *open || *closed >= 0.99f && m_68[cat] != *closed) {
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
        if (g_541c6c == cat) {
            if (STAB_FIX(FixDamageControlCasualties)) {   // SH3A-39 (B, FixDamageControlCasualties): the whole team (107 ..), not 0x6d ..
                for (i = g_CrewRanges[11].first; i < g_CrewRanges[11].last; i++)
                    RefreshCrewIfDue(i);
            } else
            for (i = 0x6d; i < g_CrewLimits[g_CampaignMode * 12 + 11].first + 0x6d; i++)
                RefreshCrewIfDue(i);
            if (g_Crew[11].id != -1) {
                if (STAB_FIX(FixWoundedCounter))   // A3-G1-15 (B): the test of RefreshCrewIfDue (wounded = kind 1)
                    RefreshCrewIfDue(11);
                else if (g_Crew[11].m_a0 > 0.0f)
                    RefreshCrew(11);
                else if (g_Crew[11].m_a0 == 0.0f) {
                    g_5fd30c = --m_28;
                    RefreshCrew(11);
                }
            }
        }
done:
        m_38[cat] = *open;
        for (i = 0; i < m_32d8[cat][15]; i++)
            g_5fd860[m_32d8[cat][i]] = 1.0f;
        m_68[cat] = *closed;
        SelectOfficer(cat);
    }
    if (*open > m_38[cat]) {
        STAB_RET(!g_pSubWeapon || !g_pSubWeapon->GetSelectionA()) SBoatComp* cp = &((SPlayerBoat*)g_pSubWeapon->GetSelectionA())->m_comps[comp];   // SH3A-60
        int cap = cp->m_3c;
        CGameInfo* c = g_pGame->m_sim->m_career;
        bool open2 = false;
        for (i = 0; i < 9; i++) {
            int g = (&c->m_guns[0])[i];
            if (g == 2 || g == 3 || g == 5 || g == 7 || g == 9 || g == 10)
                open2 = true;
        }
        if (cat >= 1 && cat < STAB_FIX_SEL(FixAftRoomCasualties, 9, 8) || cat == 11)   // A3-G1-21 (B): category 8 (aft torpedo room, VII / IX) matched no arm
            RecoverCrew((*open - m_38[cat]) * c->m_enclosedComp * cap, cat);
        else if (cat == 0 || cat == 10 && open2)
            RecoverCrew((*open - m_38[cat]) * c->m_partiallyOpenComp * cap, cat);
        else if (cat == 10 || cat == 9)
            RecoverCrew((*open - m_38[cat]) * c->m_openComp * cap, cat);
        SelectOfficer(cat);
    }
    if (cat != 11)
        m_38[cat] = *open;
}

// Moves the able crew of category `from` into category `to` (petty officers with a suitable
// specialisation first, then seamen; medics stay in the quarters).  Without `force` it refuses
// with a message when `to` is destroyed (0x1a0) or flooded (0x17d), `from` is empty (0x19b) or
// `to` is full (0x196).  *done is set when anybody moved.
// FUNCTION: SH3 0x0042aae0
bool CPageBarracks::TransferCrew(int from, int to, bool* done, bool force, bool allow)
{ PB_Late2();
    *done = false;
    if (m_38[to] >= 0.99f && !force) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        *done = false;
        return false;
    }
    if (m_68[to] >= 0.99f) {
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
        if (CountUsed(to) == g_CrewLimits[to + g_CampaignMode * 12].first) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x196));
            return false;
        }
    }
    int i;
    for (i = g_CrewRanges[from].first; i < g_CrewRanges[from].last; i++)
        if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && (g_Crew[i].list[0] != 7 || from != 6 && from != 7)
            && g_Crew[i].grade >= 3 && HasTarget(i, to) && (force || allow) && MoveToOfficer(to, i))
            *done = true;
    for (i = g_CrewRanges[from].first; i < g_CrewRanges[from].last; i++)
        if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && (g_Crew[i].list[0] != 7 || from != 6 && from != 7)
            && g_Crew[i].grade < 3 && (force || allow) && MoveToOfficer(to, i))
            *done = true;
    return true;
}

// Sends the crew of category cat (its first 8 slots, or all with `all`) to rest in the quarters
// 6 or 7 when they are usable.  (name invented; nothing is promoted)
// STUB: SH3 0x0042ad00 (pb20: i initialised in each loop, the first loop's test as if / else if (sh3.exe 0x42ad00: one loop per arm, the first loop's two MoveToOfficer exits stored separately); left: this/record pointer in ebx/edi swapped, and the second loop keeps &ranges[cat].last in ebp where sh3.exe spills it to the `all` slot and keeps done in ebp)
void CPageBarracks::TryPromote(int cat, bool* done, bool all)
{ PB_Late2();
    int i;
    if (!all) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].first + 8; i++) {
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2) {
                if (m_38[6] < 0.99f && m_68[6] < 0.99f && MoveToOfficer(6, i)) *done = true;
                else if (m_38[7] < 0.99f && m_68[7] < 0.99f && MoveToOfficer(7, i))
                    *done = true;
            }
        }
    } else {
        i = g_CrewRanges[cat].first; if (i < g_CrewRanges[cat].last) { int* volatile plast = &g_CrewRanges[cat].last; do {   // FITTED: length device: sh3.exe spills &ranges[cat].last to a slot after the entry test (403 -> 410)
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2) {
                if (m_38[6] < 0.99f && m_68[6] < 0.99f && MoveToOfficer(6, i)
                    || m_38[7] < 0.99f && m_68[7] < 0.99f && MoveToOfficer(7, i))
                    *done = true;
            }
        } while (++i < *plast); }
    }
}
__forceinline void BkUpdateSkill(CPageBarracks* pg, const int& cat) { g_pGame->m_sim->m_career->m_30[cat] = pg->GetSkill(cat, &g_pGame->m_sim->m_career->m_74[cat]); pg->m_1300[cat]->m_value = g_pGame->m_sim->m_career->m_74[cat]; }   // FITTED (TU map, eleventh pass): the skill updates of FillSecondOfficer and DropCrew as one helper; the index is read through the reference at each use (the original reloads *srcCat / m_261c after GetSkill and slots[i] after AssignOfficer); __forceinline as BarracksCrewMessage
// When the officer of post 2 is hurt: moves him to the first free post of the list below, then
// brings the first fit officer of those posts into post 2.
// FUNCTION: SH3 0x0042aea0 (fableA6: both skill updates written out with the career read spelled g_pGame->m_sim->m_career and slots[i] named at each use; the BkUpdateSkill helper is DropCrew's only)
void CPageBarracks::FillSecondOfficer()
{ PB_Late2(); SCrewRec* crew = g_Crew;
    int slots[10] = { 8, 9, 5, 6, 7, 10, 11, 3, 4, 0 };
    if (crew[2].id != -1 && crew[2].kind != 0) {
        int i;
        for (i = 0; i < 10; i++) {
            if (crew[slots[i]].id == -1) {
                AssignOfficer(2, slots[i], true);
                g_pGame->m_sim->m_career->m_30[2] = GetSkill(2, &g_pGame->m_sim->m_career->m_74[2]); m_1300[2]->m_value = g_pGame->m_sim->m_career->m_74[2];

                break;
            }
        }
        if (STAB_SEL(i != 10 && crew[2].id == -1, i != 10)) {   // SH3A-51: the hurt second officer was overwritten when AssignOfficer refused the move
            for (i = 0; i < 10; i++) {
                if (crew[slots[i]].id != -1 && crew[slots[i]].kind == 0) {
                    AssignOfficer(slots[i], 2, true);
                    g_pGame->m_sim->m_career->m_30[slots[i]] = GetSkill(slots[i], &g_pGame->m_sim->m_career->m_74[slots[i]]); m_1300[slots[i]]->m_value = g_pGame->m_sim->m_career->m_74[slots[i]];


                    return;
                }
            }
        }
    }
}

// MessageNet save/load of the page's crew state (ISaveLoad, through InstantSave): the casualty
// counters, the per-compartment damage / flooding levels, the 44 item values and the flag
// arrays, in a fixed order; floats are written as their four bytes.
// FUNCTION: SH3 0x0042b060 (fableS14, codegen-recipes item 203: the float members go through WriteFloat(float) by value, so the written value lives in its stack slot only; the loops are plain loops, c2 unrolls 12 floats as 2 x 6, 44 as 11 x 4 and 12 bytes as 3 x 4; the helpers are inline candidates and c2 calls WriteInt / ReadInt in front of the first loop)
void CPageNetObject::Serialize(MsgNet::CMsgStream* stream)
{ PB_Late2();
    CBarracksStream* s = (CBarracksStream*)stream;
    int i;
    s->SerializeInt(&m_28);
    s->SerializeInt(&m_2c);
    s->SerializeInt(&m_30);
    s->SerializeInt(&m_34);
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_38[i]);
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_68[i]);
    for (i = 0; i < 44; i++)
        s->SerializeFloat(&m_98[i]);
    s->SerializeInt(&m_148);
    s->SerializeInt(&m_14c);
    s->SerializeInt(&m_150);
    s->SerializeFloat(&m_154);
    s->SerializeByte(&m_158);
    for (i = 0; i < 44; i++)
        s->SerializeByte(&m_159[i]);
    for (i = 0; i < 44; i++)
        s->SerializeByte(&m_185[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_1b1[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_1bd[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_1c9[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_1d5[i]);
    for (i = 0; i < 12; i++)
        s->SerializeByte(&m_1e1[i]);
    s->SerializeInt(&m_1f0);
    s->SerializeByte(&m_1f4);
    s->SerializeByte(&m_1f5);
    s->SerializeByte(&m_1f6);
    s->SerializeByte(&m_1f7);
    m_1f9 = true;
    m_1f8 = false;
}

inline void PB_Late2() { PB_Late(); } inline void PB_Late3(); inline void PB_LateB();   // FITTED (emission order, fableS14, codegen-recipes item 203 E; no code): Serialize inlines WriteInt, a late-chain function, and so waits one end sweep behind it (item 109);
#define PB_Late2 PB_Late3   // FITTED (the same): every function behind Serialize calls the 3-level chain PB_Late3 -> PB_LateB -> PB_Late (defined on the TU's last line), so Serialize heads end sweep 3 and the object keeps sh3.exe's order










































// Drop of officer candidate idx from the pool onto an officer post (`officer`: onto the panel,
// the first free post is taken).  Refusals with a message: post taken (0x68), the boat class's
// NrMaxOff reached (0x65), not enough renown (0x69; renown <= 0 is not checked); then the
// player is asked (string 100) before HireOfficer.  Category 2 has three posts (2..4).
// FUNCTION: SH3 0x0042c770
void CPageBarracks::HireFromPoolAsk(int idx, bool officer)
{ PB_Late2();
    m_744 = idx;
    int k = -1;
    if (officer) {
        if (m_1358[8]->m_state == 0)
            k = 8;
        else if (m_1358[9]->m_state == 0)
            k = 9;
        else if (STAB_FIX(FixHireOfficerPost)) {   // A3-G1-23 (B): every post 0..10 the boat class shows, not only 8, 9 and 0 (the button did nothing with those three taken)
            for (int i = 0; i < 11; i++)
                if (m_1358[i]->m_state == 0 && g_crewSlotPos[g_CampaignMode][MapRankIndex(i)].x != 0) {
                    k = i;
                    break;
                }
        } else {
            int i = 0; do { if (i >= 11 || m_1358[i]->m_state) break; k = i; i++; } while (i != 1);
        }
    } else {
        k = HitOfficer(true);
    }
    if (k == -1 || k >= 11) {
        m_744 = -1;
        ShowPoolPage(idx);
        return;
    }
    if (m_1358[k]->m_state == 1 && k != 2
        || k == 2 && m_1358[k]->m_state == 1 && m_1358[k + 1]->m_state == 1 && m_1358[k + 2]->m_state == 1) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x68));
        ShowPoolPage(idx);
        return;
    }
    if (g_5fcdfc + 1 > g_CrewData.modes[g_CampaignMode].m_nrMaxOff) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x65));
        ShowPoolPage(idx);
        return;
    }
    if ((g_5f5fac > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[idx].m_3c > 0.0f)) && g_5f5fac < g_CrewPools[g_CrewPoolSel].e[idx].m_3c) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        ShowPoolPage(idx);
        return;
    }
    if (g_pExitPrompt_r3->Ask(0, MenuStr(100), 1) == 1) {
        ShowPoolPage(idx);
        return;
    }
    if (m_1358[k]->m_state == 1 && m_1358[k + 1]->m_state == 1 && k == 2)
        HireOfficer(4);
    else if (m_1358[k]->m_state == 1 && k == 2)
        HireOfficer(3);
    else
        HireOfficer(k);
    UpdateRankSkill(k);
    m_308 = true;
    ShowPoolPage(idx);
    return;
}

// Drop of pool entry idx (petty officer list when `high`, else seaman list) onto a category box
// (or, with `any`, into the first category with a free slot: quarters 6, 7, then 0..5, 8..10).
// Refusals: NrMaxPO (0x6a) / NrMaxSeamen (0x6c) of the boat class, renown (0x69), category full
// (0x6b); then the confirmation and HireFromPool.
// FUNCTION: SH3 0x0042c960 (no k local: the pool index is written at both uses; TU map, seventh pass)
void CPageBarracks::HireCrewAsk(int idx, bool high, bool any)
{ PB_Late2();
    int cat = -1;
    bool found = false;
    int i;
    if (any) {
        for (i = g_CrewRanges[6].first; i <= g_CrewRanges[6].last - 1; i++)
            if (g_Crew[i].id == -1) {
                cat = 6;
                found = true;
            }
        if (!found) {
            for (i = g_CrewRanges[7].first; i <= g_CrewRanges[7].last - 1; i++)
                if (g_Crew[i].id == -1) {
                    cat = 7;
                    found = true;
                }
            if (!found) {

                int c;
                for (c = 0; c < 6; c++)
                    for (i = g_CrewRanges[c].first; i <= g_CrewRanges[c].last - 1; i++)
                        if (g_Crew[i].id == -1) {
                            cat = c;
                            found = true;
                        }
                if (!found)
                    for (c = 8; c < 11; c++)
                        for (i = g_CrewRanges[c].first; i <= g_CrewRanges[c].last - 1; i++)
                            if (g_Crew[i].id == -1)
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
    if (g_5fce00 + 1 > g_CrewData.modes[g_CampaignMode].m_nrMaxPO && high) {
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6a));
        return;
    }
    if ((g_5f5fac > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[32 + m_1330[1] + m_748].m_3c > 0.0f)) && g_5f5fac < g_CrewPools[g_CrewPoolSel].e[32 + m_1330[1] + m_748].m_3c && high) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        return;
    }
    if (g_5fce04 + 1 > g_CrewData.modes[g_CampaignMode].m_nrMaxSeamen && !high) {
        ShowPoolEntry(idx, false);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6c));
        return;
    }
    if ((g_5f5fac > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[62 + m_1330[2] + m_74c].m_3c > 0.0f)) && g_5f5fac < g_CrewPools[g_CrewPoolSel].e[62 + m_1330[2] + m_74c].m_3c && !high) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
        ShowPoolEntry(idx, false);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
        return;
    }
    if (CountUsedInl(cat) == g_CrewLimits[cat + g_CampaignMode * 12].first) {
        ShowPoolEntry(idx, high);
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6b));
        return;
    }
    if (g_pExitPrompt_r3->Ask(0, MenuStr(100), 1) == 1) {
        ShowPoolEntry(idx, high);
        return;
    }
    int a, b;
    HireFromPool(m_1330[m_1350] + idx, FindEmpty(cat, &a, &b, m_1330[m_1350] + idx, high), cat, high);

    g_pGame->m_sim->m_career->m_30[cat] = GetSkill(cat, &g_pGame->m_sim->m_career->m_74[cat]);
    m_1300[cat]->m_value = g_pGame->m_sim->m_career->m_74[cat];
    ShowPoolEntry(idx, high);
    m_308 = true;
}

// With `apply`: recomputes the skill level of category i and redraws it.
// FUNCTION: SH3 0x0042cd40
void CPageBarracks::ApplySkill(int i, bool apply)
{ PB_Late2();
    if (apply) {
        g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
        m_1300[i]->m_value = g_pGame->m_sim->m_career->m_74[i];
        RefreshCategory(i);
    }
}

// Healing tick of quarters cat (6 or 7): with a medic there (UpdateCategoryMark), every wounded
// member (kind 1) and the officer gain 1 health (at least 1) and are fit again (kind 0, wounded
// counter -1) when their health reaches the grade's full value g_56f244; fit members regain
// 2 health per tick up to that value, medic or not.
// FUNCTION: SH3 0x0042cdc0
void CPageBarracks::TickCategory(int cat)
{ PB_Late2();
    UpdateCategoryMark(cat);
    int i; SCrewRec* crew = g_Crew;
    if (m_384[cat - 6]) {
        for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
            if (crew[i].id != -1 && crew[i].kind == 1) {
                if ((crew[i].m_a0 += 1.0f) < 1.0f)
                    crew[i].m_a0 = 1.0f;
                if (PB_HEALED(crew[i])) {   // SH3A-54
                    crew[i].kind = 0;
                    g_5fd30c = --m_28;
                }
            }
        }
        if (crew[cat + 2].id != -1 && crew[cat + 2].kind == 1) {
            if ((crew[cat + 2].m_a0 += 1.0f) < 1.0f)
                crew[cat + 2].m_a0 = 1.0f;
            if (PB_HEALED(crew[cat + 2])) {   // SH3A-54
                crew[cat + 2].kind = 0;
                g_5fd30c = --m_28;
            }
        }
    }
    for (i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        if (crew[i].id != -1 && crew[i].kind == 0) {
            if (crew[i].m_a0 < PB_FULL_HP(crew[i]))   // SH3A-54
                crew[i].m_a0 += 2.0f;
            if (crew[i].m_a0 > PB_FULL_HP(crew[i]))
                crew[i].m_a0 = PB_FULL_HP(crew[i]);
        }
    }
    if (crew[cat + 2].id != -1 && crew[cat + 2].kind == 0) {
        if (crew[cat + 2].m_a0 < PB_FULL_HP(crew[cat + 2]))   // SH3A-54
            crew[cat + 2].m_a0 += 2.0f;
        if (crew[cat + 2].m_a0 > PB_FULL_HP(crew[cat + 2]))
            crew[cat + 2].m_a0 = PB_FULL_HP(crew[cat + 2]);
    }
}

// Mans the empty bridge (category 0, records 13..27) with four lookouts: marked crew first
// (TakeAnyMarked), else fit seamen from the quarters and the engine / torpedo rooms, else petty
// officers; message 0x192 when nobody is left.  Not when the bridge is destroyed.  (name invented)
// FUNCTION: SH3 0x0042cfe0
void CPageBarracks::FillSailors()
{ PB_Late2();
    if (m_38[0] >= 0.99f) {
        RefreshCategory(0);
        RefreshCategory(9);
        RefreshCategory(10);
        return;
    }
    int i, n; SCrewRec* crew = g_Crew;
    for (i = 13; i < 28; i++)
        if (g_Crew[i].id != -1)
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
        if (src < m_20ec[0] + 13)
            touched[3] = true;
        else if (src < m_20ec[1] + 13)
            touched[4] = true;
        else if (src < m_20ec[2] + 13)
            touched[2] = true;
        else if (src < m_20ec[3] + 13)
            touched[0] = true;
        else if ((g_CampaignMode == 1 || g_CampaignMode == 2) && src < m_20ec[4] + 13)
            touched[1] = true;
    }
    for (i = 0; i < 4; i++)
        m_2108[i]->MoveTo(m_1734[0][i], m_1a34[0][i], 16.0f, 40.0f, 0.0f);
    g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
    m_1300[0]->m_value = g_pGame->m_sim->m_career->m_74[0];
    int sel = m_1340;
    if (sel != -1) {
        m_1340 = -1;
        ShowCrew(sel);
    } else {
        sel = m_1344;
        if (sel != -1) {
            m_1344 = -1;
            ShowCrew(sel);
        }
    }
    m_133c = -1;
    m_744 = -1;
    m_1340 = -1;
    m_748 = -1;
    m_1344 = -1;
    m_74c = -1;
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
{ PB_Late2();
    int i;
    if (g_Crew[0].id != -1) {
        if (m_1d34 && m_380 == 0 && m_2658) {
            g_MenuInput.RestoreModal();
            m_1d34 = false;
            m_380 = -1;
        }
        int slots[11] = { 8, 9, 7, 10, 2, 3, 4, 6, 5, 11, 12 };
        for (i = 0; i < 11; i++) {
            if (g_Crew[slots[i]].id == -1) {
                if (STAB_FIX(FixDiveOfficerPost) && m_38[MapRankIndex(slots[i])] >= 0.99f)   // A3-G1-22 (B): a post in a destroyed compartment is refused by AssignOfficer (message 0x1a0 at every dive): take the next free one
                    continue;
                int k = slots[i];
                FillOfficer(0, k);
                m_1d38[0]->m_state = 0;
                m_1d38[k]->m_state = 0;
                break;
            }
        }
    }
    bool touched[12];
    for (i = 0; i < 12; i++)
        touched[i] = false;
    int cats[5] = { 6, 7, 5, 3, 4 };
    for (i = 13; i < 28; i++) {
        if (g_Crew[i].id != -1) {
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
    int sel = m_1340;
    if (sel != -1) {
        m_1340 = -1;
        ShowCrew(sel);
    } else {
        sel = m_1344;
        if (sel != -1) {
            m_1344 = -1;
            ShowCrew(sel);
        }
    }
    m_133c = -1;
    m_744 = -1;
    m_1340 = -1;
    m_748 = -1;
    m_1344 = -1;
    m_74c = -1;
    for (i = 0; i < 12; i++)
        if (touched[i])
            RefreshCategory(i);
    g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
    m_1300[0]->m_value = g_pGame->m_sim->m_career->m_74[0];
    RefreshCategory(0);
    if (g_CampaignMode == 1 || g_CampaignMode == 2) {
        g_pGame->m_sim->m_career->m_30[9] = GetSkill(9, &g_pGame->m_sim->m_career->m_74[9]);
        m_1300[9]->m_value = g_pGame->m_sim->m_career->m_74[9];
        RefreshCategory(9);
    }
    g_pGame->m_sim->m_career->m_30[10] = GetSkill(10, &g_pGame->m_sim->m_career->m_74[10]);
    m_1300[10]->m_value = g_pGame->m_sim->m_career->m_74[10];
    RefreshCategory(10);
}

// Sends category idx's crew to rest (TryPromote) and redraws the quarters.  (name invented)
// FUNCTION: SH3 0x0042d690
void CPageBarracks::Promote(int idx, bool b)
{ PB_Late2();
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
// FUNCTION: SH3 0x0042d6e0 (the destination slot is its own address-taken local dst; the two skill updates are the FITTED BkUpdateSkill; TU map, ninth and eleventh passes)
void CPageBarracks::DropCrew(int cat, int idx, int* srcCat, int slot)
{ PB_Late2(); SCrewRec* crew = g_Crew;
    *srcCat = -1;
    int hit = HitOfficer(false);
    if (hit != -1 && cat == hit) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x193));
        return;
    }
    if (m_38[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    if (cat == 9) {
        if (slot >= g_CrewRanges[9].first && slot < g_CrewRanges[9].last && CareerB()->m_1da47e) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
            return;
        }
    } else if (cat == 10 && slot >= g_CrewRanges[10].first && slot < g_CrewRanges[10].last
               && CareerB()->m_1da481[GetSpecialType(slot - g_CrewRanges[10].first)]) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
        return;
    }
    if (m_68[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x17d));
        return;
    }
    if (cat == 6 || cat == 7) {
        int mode = g_CampaignMode * 12;
        if (CountUsed(cat) == g_CrewLimits[cat + mode].first) {
            if (cat == 6)
                cat = 7;
            else if (cat == 7)
                cat = 6;
        }
        if (CountUsed(cat) == g_CrewLimits[mode + cat].first) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x191));
            return;
        }
    } else if (CountUsed(cat) == g_CrewLimits[cat + g_CampaignMode * 12].first) {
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
        m_2108[count + idx - 1]->m_current = 12;
        crew[count + idx + 12].id = -1;
        m_2108[idx]->m_current = m_2108[idx]->m_current % 2 ? m_2108[idx]->m_current - 1 : m_2108[idx]->m_current;
        m_2468[idx]->m_current = m_2108[idx]->m_current % 2 ? m_2108[idx]->m_current - 1 : m_2108[idx]->m_current;
        m_22b8[idx]->m_state = crew[idx + 13].m_ac != 0;
    } else {
        m_2108[idx]->m_current = 12;
        crew[idx + 13].id = -1;
    }
    m_2108[dst - 13]->m_current = m_2108[idx]->m_current;
    m_2468[dst - 13]->m_current = m_2108[idx]->m_current;
    m_22b8[dst - 13]->m_state = crew[dst].m_ac != 0;
    if (*srcCat != -1) {
        AddFatigue(dst, *srcCat);
        if (crew[dst].kind == 0) {
            BkUpdateSkill(this, *srcCat);

            BkUpdateSkill(this, m_261c);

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
{ PB_Late2();
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1)
            continue;
        bool moved = false;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_Crew[i].id != -1 && g_Crew[i].kind == 0 && g_Crew[i].grade >= 3) {
                for (int t = 0; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_38[k] < 0.99f && m_68[k] < 0.99f && HasTarget(i, k)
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
            g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
            m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
            RefreshCategory(k);
        }
    }
}

// FUNCTION: SH3 0x0042dd50
void CPageBarracks::RebalanceRecovering(int* cats, int* counts, int* targets)
{ PB_Late2();
    bool moved[12] = { false, false, false, false, false, false, false, false, false, false, false, false };
    for (int c = 0; c < 12; c++) {
        if (cats[c] == -1 || !(m_38[cats[c]] < 0.99f))
            continue;
        for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (g_Crew[i].id != -1 && g_Crew[i].kind == 1) {
                for (int t = 0; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_38[k] < 0.99f && m_68[k] < 0.99f && MoveCrew(k, i, counts)) {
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
            g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
            m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
            RefreshCategory(k);
        }
    }
}

// FUNCTION: SH3 0x0042df30
void CPageBarracks::Rebalance3(int* cats, int* counts, int* targets, bool skipMarked)
{ PB_Late2();
    int start = 0;
    bool moved[12] = { false, false, false, false, false, false, false, false, false, false, false, false };
    int c, i, t;
    for (c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++) {
            if (counts[cats[c]] == 0)
                break;
            if (g_Crew[i].id != -1 && g_Crew[i].kind == 0 && (!skipMarked || !g_Crew[i].m_ac)
                && g_Crew[i].grade < 3) {
                if (!(m_38[2] < 0.99f) || !(m_68[2] < 0.99f)
                    || counts[2] >= g_CrewLimits[2 + g_CampaignMode * 12].first - 1) {
                    for (t = start; t < 12; t++) {
                        int k = targets[t];
                        if (k != -1 && m_38[k] < 0.99f && m_68[k] < 0.99f && MoveCrew(k, i, counts)) {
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
            g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
            m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
            RefreshCategory(k);
        }
    }
    for (c = 0; c < 12; c++) {
        if (cats[c] == -1 || counts[cats[c]] == 0)
            continue;
        for (int j = g_CrewRanges[cats[c]].first; j < g_CrewRanges[cats[c]].last; j++) {
            if (counts[cats[c]] == 0)
                break;
            if (g_Crew[j].id != -1 && g_Crew[j].kind == 0 && (!skipMarked || !g_Crew[j].m_ac)
                && (g_Crew[j].list[0] != 7 || cats[c] != 6 && cats[c] != 7) && g_Crew[j].grade >= 3) {
                for (t = start; t < 12; t++) {
                    int k = targets[t];
                    if (k != -1 && m_38[k] < 0.99f && m_68[k] < 0.99f && MoveCrew(k, j, counts)) {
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
            g_pGame->m_sim->m_career->m_30[k] = GetSkill(k, &g_pGame->m_sim->m_career->m_74[k]);
            m_1300[k]->m_value = g_pGame->m_sim->m_career->m_74[k];
            RefreshCategory(k);
        }
    }
}

// Removes the lost crew (kind 2) from category cat's records: the record is freed and the
// petty officer / seaman count lowered; the skill level is refreshed.  (name invented)
// FUNCTION: SH3 0x0042e3d0
void CPageBarracks::DismissTemporary(int cat)
{ PB_Late2();
    for (int i = g_CrewRanges[cat].first; i < g_CrewRanges[cat].last; i++) {
        SCrewRec* r = &g_Crew[i];
        if (r->id != -1 && r->kind == 2) {
            r->id = -1;
            if (r->grade > 2)
                g_5fce00--;
            else
                g_5fce04--;
        }
    }
    g_5fd310 = m_2c;
    g_pGame->m_sim->m_career->m_30[cat] = GetSkill(cat, &g_pGame->m_sim->m_career->m_74[cat]);
    m_1300[cat]->m_value = g_pGame->m_sim->m_career->m_74[cat];
    RefreshCategory(cat);
}

// When the bridge and the gun stations are manned together: sends the first four bridge
// records (13..16) below (quarters, engine / torpedo rooms, 1, 2, guns, damage control).
// (name invented)
// FUNCTION: SH3 0x0042e4b0
void CPageBarracks::DistributeRecruits(int cat)
{ PB_Late2();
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
            if (g_Crew[i].id != -1) {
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
        g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
        m_1300[0]->m_value = g_pGame->m_sim->m_career->m_74[0];
        RefreshCategory(0);
    }
}

// Clears the gun crews (deck gun 9, flak 10) to the bridge and below (Rebalance2 then
// Rebalance3); with needOfficer only while the bridge is manned.
// FUNCTION: SH3 0x0042e680
void CPageBarracks::RebalanceSpecial(bool needOfficer)
{ PB_Late2();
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
// list, state (GetLevel5 of the damage m_38, GetLevel3 of each item's damage g_5fd860; red when
// destroyed) and the repair time left (damage / work rate * 60 s, shown hh:mm, only when the
// compartment has enough hands), plus the flooding pump-out time (m_68, mm:ss).  The aft torpedo
// tube items (0x12, 0x20) are numbered after the bow tubes of the boat configuration.
// FUNCTION: SH3 0x0042e800
void CPageBarracks::ShowCategoryInfo(int cat, bool full)
{ PB_Late2();
    char buf[256];
    int n;
    if (m_133c != -1 || m_1340 != -1 || m_1344 != -1) {
        m_2c38->m_state = 0;
        m_2c3c->m_state = 0;
        m_2c40->m_state = 0;
        return;
    }
    switch (GetLanguage(0)) {
    case 0:
        m_2c38->MoveTo(290.0f, 316.0f, 240.0f, 167.0f, 0.0f);
        m_2c3c->MoveTo(537.0f, 316.0f, 110.0f, 167.0f, 0.0f);
        break;
    case 1:
        m_2c38->MoveTo(290.0f, 316.0f, 220.0f, 167.0f, 0.0f);
        m_2c3c->MoveTo(517.0f, 316.0f, 130.0f, 167.0f, 0.0f);
        break;
    }
    sprintf(m_2c44, "%s", MenuStr(0x2c));
    if (!full) {
        m_2c38->m_firstLine = 0;
        m_2c3c->m_firstLine = 0;
        m_2c40->m_firstLine = 0;
    } else {
        n = strlen(m_2c44);
        sprintf(m_2c44 + n, "\n\n%s\n\n", MenuStr(cat + 0x27c));
    }
    CGameInfo* c = g_pGame->m_sim->m_career;
    float v = c->m_74[cat];
    if (g_541c6c == cat)
        v += c->m_74[11];
    float rate = FatigueRate(v);
    int lvl = GetLevel5(m_38[cat]);
    sprintf(m_2e44, "%s\n\n", MenuStr(0x2a));
    sprintf(m_3044, "%s\n\n", MenuStr(0x2b));
    if (lvl >= 5) {
        n = strlen(m_2e44);
        sprintf(m_2e44 + n, "`C0xAA0000FF`%s\n\n`C0x00000000`", MenuStr(lvl + 0x226));
    } else {
        n = strlen(m_2e44);
        sprintf(m_2e44 + n, "%s\n\n", MenuStr(lvl + 0x226));
    }
    if (m_38[cat] == 1.0f) {
        n = strlen(m_3044);
        sprintf(m_3044 + n, "%s\n\n", "");
    } else if (m_38[cat] > 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
        FormatHours(m_38[cat] / rate * 60.0f, buf);
        n = strlen(m_3044);
        sprintf(m_3044 + n, "%s\n\n", buf);
    } else {
        n = strlen(m_3044);
        sprintf(m_3044 + n, "%s\n\n", "");
    }
    for (int i = 0; i < m_32d8[cat][15]; i++) {
        if (g_pGame->m_sim->m_career->m_onBoard[m_32d8[cat][i]] == -1)
            break;
        if (cat == 8 && (m_32d8[cat][i] == 0x12 || m_32d8[cat][i] == 0x20)) {
            if (full) {
                n = strlen(m_2c44);
                int id = 0x1c3 + m_32d8[cat][i]; char* name = MenuStr(id);
                sprintf(m_2c44 + n, "%s %d\n", name, STAB_SEL(m_35d8 >= 0 && m_35d8 < 12 ? g_subAmmoCfg[m_35d8].m_foreTubes : 0, g_subAmmoCfg[m_35d8].m_foreTubes) + (m_32d8[cat][i] == 0x20) + 1);   // SH3A-58 (2): no g_subAmmoCfg entry: index 12
            }
        } else if (full) {
            n = strlen(m_2c44); int id = 0x1c3 + m_32d8[cat][i]; sprintf(m_2c44 + n, "%s\n", MenuStr(id));
        }
        int l = GetLevel3(g_5fd860[m_32d8[cat][i]]);
        if (l == 3) {
            n = strlen(m_2e44);
            sprintf(m_2e44 + n, "`C0xAA0000FF`%s\n`C0x00000000`", MenuStr(0x22f));
        } else {
            n = strlen(m_2e44);
            sprintf(m_2e44 + n, "%s\n", MenuStr(l + 0x22c));
        }
        if (g_5fd860[m_32d8[cat][i]] == 1.0f) {
            n = strlen(m_3044);
            sprintf(m_3044 + n, "%s\n", "");
        } else if (g_5fd860[m_32d8[cat][i]] > 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
            CP_BARRACKS_ITEM_HOURS(FormatHours, g_5fd860[m_32d8[cat][i]] / rate * 60.0f, buf);
            n = strlen(m_3044);
            sprintf(m_3044 + n, "%s\n", buf);
        } else {
            n = strlen(m_3044);
            sprintf(m_3044 + n, "%s\n", "");
        }
    }
    if (m_68[cat] != 0.0f && rate > 0.0f && IsCategoryFull(cat)) {
        n = strlen(m_2c44);
        sprintf(m_2c44 + n, "\n\n%s\n", MenuStr(0x2d0));
        FormatTime(m_68[cat] / rate * 60.0f, buf);
        n = strlen(m_2e44);
        sprintf(m_2e44 + n, "\n\n%s sec\n", buf);
        n = strlen(m_3044);
        sprintf(m_3044 + n, "\n\n\n", buf);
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
{ PB_Late2();
    int n7, n6;
    int cats[12];
    int targets[12];
    int counts[12];
    int i;
    m_20ac[cat]->m_checked = false;
    if (cat == 6 || cat == 7)
        return;
    if (m_38[cat] >= 0.99f) {
        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
        return;
    }
    if (cat == 9) {
        if (g_pGame->m_sim->m_career->m_1da47e) {
            g_pExitPrompt_r3->ShowOK(0, MenuStr(399));
            return;
        }
    } else if (cat == 10) {
        int k = FindFreeSlot(10);
        if (k != -1 && g_pGame->m_sim->m_career->m_1da481[GetSpecialType(k - g_CrewRanges[10].first)]) {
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
            m_308 = true;
            return;
        }
        n6 = 0;
        n7 = 0;
        if (counts[6] != 0)
            for (i = g_CrewRanges[6].first; i < g_CrewRanges[6].last; i++)
                if (g_Crew[i].id != -1 && !HasTarget(i, 6))
                    n6++;
        if (counts[7] != 0)
            for (i = g_CrewRanges[7].first; i < g_CrewRanges[7].last; i++)
                if (g_Crew[i].id != -1 && !HasTarget(i, 6))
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
        m_261c = -1;
        for (i = 0; i < 11; i++)
            g_pGame->m_sim->m_career->m_1da447[i] = false;
        ResetGauges(-1, m_2714);
        ShowPromotionText(cat);
        SetSortMode(g_pGame->m_sim->m_career->m_1da484);
        CancelDrag();
    }
    m_308 = true;
}

/// Not yet laid out members used by Message (offset access; move to PageBarracks.h later).
#define m_388 PB_AT(MenuItem*, 0x388)
#define m_38c PB_AT(MenuItem*, 0x38c)
#define m_390 PB_AT(MenuItem*, 0x390)
#define m_394 PB_AT(MenuItem*, 0x394)
#define m_398 PB_AT(MenuItem*, 0x398)
#define PB_SCROLL(k) ((&m_2c38)[k])
// Spelling aids (not original source): the qualification highlight test of a crew record, and
// the reset of the odd (selected) crew frames.
#define PB_HIGHLIGHT(r) (CareerB()->m_1fea64 && ((r).m_d0 && m_1354 == 0 \
    || m_3d4 != -1 && m_1354 == 1 && (r).quals[m_3d4 >= 4 ? m_3d4 + 2 : m_3d4] \
    || m_3d8 != -1 && m_1354 == 2 && (r).m_da[m_3d8]))
#define PB_CLEAR_ODD_CREW(x) { int rr; for (rr = 0; rr < 12; rr++) { int jj; \
    for (jj = g_CrewRanges[rr].first - 13; jj < g_CrewRanges[rr].last - 13; jj++) if (g_Crew[jj + 13].id != -1 && m_2108[jj]->m_current % 2 == 1) m_2108[jj]->m_current--; } }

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
// the code; TU_MAP_41fe00-43d800.md has the history.  The gotos stand for sh3.exe's tail-merged
// blocks.)  The drop rules for courses, medals and promotions are summarised in
// docs/mechanics/crew-barracks.md.
// STUB: SH3 0x0042f3e0 (logic verified; the original size since pb16: the balance blocks fill cats/targets/counts in one loop (item 43) and test the campaign mode at each store; x/y are block variables of each hover arm and the promotion drop has its own idx (frame map: packed in the original; FITTED placement); pb17: FindEmpty's two out values are two scalars `fe0, fe1` (the original keeps them in the pool0 / poolA 4-byte groups at 0x90/0x94): frame 0x1e0 as in the original, every slot from 0x90 up in place; left: the memberships of the 4-byte groups below 0x30, msg/poolA (and with them the cached 0) in ebx/edi where the original has edi/ebx, block layout)
int CPageBarracks::Message(int msg, unsigned int a, unsigned int b)
{ PB_Late2();
    // (x, y: block variables of the 0x407 hover arms)
    int k;
    // the pool counts in index form (pb13: the original folds g_CrewPools + sel * 0x6bd0 into each load)
    int pool0 = g_CrewPools[g_CrewPoolSel].m_0;
    int poolA = g_CrewPools[g_CrewPoolSel].nA;
    int poolB = g_CrewPools[g_CrewPoolSel].nB;
    switch (msg) {
    case 0xaaaa0024:
        for (k = 0; k < 2; k++) {
            PB_SCROLL(k)->m_131 = true;
            if (PB_SCROLL(k)->m_firstLine < PB_SCROLL(k)->m_textLine - PB_SCROLL(k)->m_numLines)
                PB_SCROLL(k)->m_firstLine++;
        }
        break;
    case 0xaaaa0025:
        for (k = 0; k < 2; k++) {
            PB_SCROLL(k)->m_130 = true;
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
                    ShowQualIcons(k, m_2714, false);
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if ((k = a - 0x27a60001) < 0xb && k >= 0) {
                if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                    break;
                ShowQualIcons(k, m_2760, true);
            } else if ((k = a - 0x27a50001) < 0xb && k >= 0) {
                if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                    break;
                ShowQualIcons(k, m_2714, false);
                ShowPromotionText(k);
                m_20ac[k]->m_focusable = 2;
            } else if ((k = a - 0x67000300) < 6 && k >= 0) {
                int j;
                for (j = 0; j < 6; j++)
                    if (m_13c0[j]->m_current == 2)
                        m_13c0[j]->m_current = 1;
                if (m_13c0[k]->m_current == 1)
                    m_13c0[k]->m_current = 2;
            } else if ((k = a - 0x26550001) < 0xd && k >= 0) {
                if (g_Crew[k].id == -1 || m_1d34)
                    break;
                m_390->m_state = 1;
                m_398->m_state = 0;
                m_394->m_state = 0;
                float x, y; m_1358[k]->GetAbsPos(&x, &y);
                m_390->MoveTo(x, y, 32.0f, 40.0f, 0);
            } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
                m_390->m_state = 0;
                if (g_Crew[k + 13].id == -1 || m_1d34)
                    break;
                if (g_Crew[k + 13].grade >= 3) {
                    m_398->m_state = 1;
                    m_394->m_state = 0;
                    float x, y; m_2108[k]->GetAbsPos(&x, &y);
                    m_398->MoveTo(x, y, 16.0f, 40.0f, 0);
                } else {
                    m_398->m_state = 0;
                    m_394->m_state = 1;
                    float x, y; m_2108[k]->GetAbsPos(&x, &y);
                    m_394->MoveTo(x, y, 16.0f, 40.0f, 0);
                }
            } else if ((k = a - 0x24050002) < 0x20 && k >= 0 && !m_1d34) {
                m_390->m_state = 1;
                m_398->m_state = 0;
                m_394->m_state = 0;
                float x, y; m_614[k]->GetAbsPos(&x, &y);
                m_390->MoveTo(x, y, 32.0f, 40.0f, 0);
            } else if ((k = a - 0x27300001) < 0xc && k >= 0) {
                if ((m_95c[k]->m_current == 0 || m_95c[k]->m_current == 1) && !m_1d34) {
                    m_398->m_state = 1;
                    m_394->m_state = 0;
                    float x, y; m_95c[k]->GetAbsPos(&x, &y);
                    m_398->MoveTo(x, y, 16.0f, 40.0f, 0);
                } else {
                    m_398->m_state = 0;
                    m_394->m_state = 1;
                    float x, y; m_95c[k]->GetAbsPos(&x, &y);
                    m_394->MoveTo(x, y, 16.0f, 40.0f, 0);
                }
            } else if ((k = a - 0x67000415) == 0) {
                ShowQualIcons(0xb, m_2714, false);
                ShowQualIcons(0xb, m_2760, true);
                int j;
                for (j = 0; j < 6; j++)
                    if (m_13c0[j]->m_current == 2)
                        m_13c0[j]->m_current = 1;
                if (!m_2e44[0]) {
                    m_2c44[0] = 0;
                    m_2c38->m_state = 0;
                }
                m_38c->m_state = 0;
                m_390->m_state = 0;
                m_398->m_state = 0;
                m_394->m_state = 0;
            } else if ((k = a - 0x27a90001) == 0) {
                m_38c->m_state = 1;
                float x, y; m_388->GetAbsPos(&x, &y);
                m_38c->MoveTo(x - 2.0f, y + 2.0f, m_388->m_w + 4.0f, m_388->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0007:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (CareerB()->m_1fea64) {
            k = a - 0x67000541;
            if ((unsigned int)k < 3) {
                PB_AT(MenuRadio*, 0x13e8 + k * 4)->Check();
                m_1354 = k;
            }
            switch (k) {
            case 0:
                ShowCourse();
                ShowQualPage();
                HideQualSlots();
                HideQualButtons(); m_1344 = -1; m_1340 = -1; m_133c = -1;
                break;
            case 1: {
                ResetCrewIcons();
                ShowMedalSlots();
                int j;
                for (j = 0; j < 7; j++)
                    if (CareerB()->m_medalsInPatrol[j] != 0)
                        m_1248[j]->m_focusable = 1;
                HideCourse();
                HideQualButtons(); m_1344 = -1; m_1340 = -1; m_133c = -1;
                break;
            }
            case 2: {
                ResetCrewIcons();
                ShowQualButtons();
                int j;
                for (j = 0; j < 9; j++)
                    if (PB_CAREER(bool, 0x1feb00))
                        m_ad4[j]->m_focusable = 1;
                HideQualSlots();
                HideCourse(); m_1344 = -1; m_1340 = -1; m_133c = -1;
                break;
            }
            default:
                if ((k = a - 0x67001613) >= 0 && k < 7) {
                    if (((MenuCheckBox*)m_1248[k])->m_checked && m_3d4 != k && CareerB()->m_medalsInPatrol[k] != 0) {
                        m_3d4 = k;
                        ((MenuCheckBox*)m_1248[k])->m_checked = true;
                        ShowQualIcons2(m_3d4);
                        m_1344 = -1; m_1340 = -1; m_133c = -1;
                    } else {
                        m_3d4 = -1;
                        ((MenuCheckBox*)m_1248[k])->m_checked = false;
                        ResetCrewIcons();
                        m_1344 = -1; m_1340 = -1; m_133c = -1;
                    }
                } else if ((k = a - 0x67001642) >= 0 && k < 9) {
                    if (((MenuCheckBox*)m_ad4[k])->m_checked && m_3d8 != k && PB_CAREER(bool, 0x1feb00)) {
                        m_3d8 = k;
                        ((MenuCheckBox*)m_ad4[k])->m_checked = true;
                        ShowCourseIcons(m_3d8);
                        m_1344 = -1; m_1340 = -1; m_133c = -1;
                    } else {
                        m_3d8 = -1;
                        ((MenuCheckBox*)m_ad4[k])->m_checked = false;
                        ResetCrewIcons();
                        m_1344 = -1; m_1340 = -1; m_133c = -1;
                    }
                }
                // (no match: the base handler runs after the switch)
                break;
            }
        } else {
            k = a - 0x67000001;
            PB_AT(MenuRadio*, 0x13dc + k * 4)->Check();
            m_1350 = k;
            PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = k;
            m_74c = -1;
            m_748 = -1;
            m_744 = -1;
            ShowPoolPos(k);
            m_730->m_100 = m_730->m_104;
            m_1330[m_1350] = 0;
            int counts[3] = { g_CrewPools[g_CrewPoolSel].m_0, g_CrewPools[g_CrewPoolSel].nA, g_CrewPools[g_CrewPoolSel].nB };
            ShowPoolRange(counts[m_1350], m_1330[m_1350], m_1350);
            UpdateSlider(counts[m_1350], m_1350, m_730->m_100);
            ((MenuControl*)m_5ec[7])->m_focusable = 0;
        }
        break;
    case 0xaaaa001e:
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            break;
        if ((k = a - 0x24050002) < 0x20 && k >= 0) {
            int j;
            for (j = 0; j < 0x20; j++)
                m_614[j]->m_current = 0;
            m_694[k - m_1330[0]]->m_state = 0;
            m_958 = a;
            // (these stores are written out in each drag arm; c2 merges the copies late: sh3.exe arms 2 / 3 jump back here)
            m_133c = -1;
            m_744 = -1;
            m_1340 = -1;
            m_748 = -1;
            m_1344 = -1;
            m_74c = -1;
            m_1d34 = true;
            m_390->m_state = 0;
            m_398->m_state = 0;
            m_394->m_state = 0;
            // (m_380 = k is stored once, behind the else-if chain)
        } else if ((k = a - 0x26550001) < 0xd && k >= 0) {
            if (CareerB()->m_1fea64) {
                m_1358[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            int j;
            for (j = 0; j < 13; j++)
                m_1358[j]->m_current = g_Crew[j].kind * 2;
            if (IsTimeStopped()) {
                m_1358[k]->SetDragMoves(false);
                break;
            }
            if (m_1358[k]->m_state == 1)
                m_1358[k]->SetDragMoves(true);
            m_1d38[k]->m_state = 1;
            m_138c[k]->m_state = 0;
            m_2658 = true;
            m_958 = a;
            m_133c = -1; m_744 = -1; m_1340 = -1; m_748 = -1; m_1344 = -1; m_74c = -1; m_1d34 = true; m_390->m_state = 0; m_398->m_state = 0; m_394->m_state = 0;
        } else if ((k = a - 0x27300001) < 0xc && k >= 0) {
            int j;
            for (j = 0; j < 12; j++)
                m_95c[j]->m_current = m_1350 != 1 ? 2 : 0;
            m_9dc[k]->m_state = 0;
            m_a0c[k]->m_state = 0;
            if (STAB_FIX(FixBarracksDisplay)) {   // A3-G1-26 (B, FixBarracksDisplay): name line k belongs to visible row k; a scroll origin (always list 1's) was subtracted
                if (k < 3) {
                    m_5e0[k]->m_state = 0;
                    m_5ec[k]->m_state = 0;
                }
            } else
            if (k - m_1330[1] >= 0 && k - m_1330[1] < 3) {
                m_5e0[k - m_1330[1]]->m_state = 0;
                m_5ec[k - m_1330[1]]->m_state = 0;
            }
            m_958 = a;
            m_133c = -1; m_744 = -1; m_1340 = -1; m_748 = -1; m_1344 = -1; m_74c = -1; m_1d34 = true; m_390->m_state = 0; m_398->m_state = 0; m_394->m_state = 0;
        } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
            if (CareerB()->m_1fea64) {
                m_2108[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            if (IsTimeStopped()) {
                m_2108[k]->SetDragMoves(false);
                return MenuPage::Message(msg, a, b);
            }
            if (m_2108[k]->m_current == 0xc) {
                m_2108[k]->SetDragMoves(false);
                break;
            }
            m_2108[k]->SetDragMoves(true);
            int ri;
            for (ri = 0; ri < 12; ri++) {
                int j;
                for (j = g_CrewRanges[ri].first - 13; j < g_CrewRanges[ri].last - 13; j++)
                    if (g_Crew[j + 13].id != -1 && m_2108[j]->m_current % 2 == 1)
                        m_2108[j]->m_current--;
            }
            m_2468[k]->m_state = 0;
            m_22b8[k]->m_state = 0;
            int cat, slot;
            GetSelection(k, &cat, &slot);
            PB_AT(MenuStatBmpArray*, 0x2140)->MoveTo(m_1734[cat][slot], m_1a34[cat][slot], 16.0f, 40.0f, 0);
            PB_AT(MenuStatBmpArray*, 0x2140)->m_state = 1;
            PB_AT(MenuStatBmpArray*, 0x2140)->m_current = 0xc;
            m_958 = a;
            m_133c = -1;
            m_744 = -1;
            m_1340 = -1;
            m_748 = -1;
            m_1344 = -1;
            m_74c = -1;
            m_1d34 = true;
            m_2658 = false;
            m_390->m_state = 0;
            m_398->m_state = 0;
            m_394->m_state = 0;
            // (m_380 = k: behind the chain)
        } else if ((k = a - 0x67000612) >= 0 && k < 7) {
            m_1d34 = true;
            int s0 = -1, s1 = -1, s2 = -1;
            if (m_133c != -1)
                s0 = m_133c;
            else if (m_1340 != -1)
                s1 = m_1340;
            else if (m_1344 != -1)
                s2 = m_1344;
            ResetCrewIcons();
            m_133c = s0;
            m_1340 = s1;
            m_1344 = s2;
            ShowQualIcons2(k);
            m_3d4 = k;
            ((MenuRadio*)m_1248[k])->Check();
            // (m_380 = k: behind the chain)
        } else if ((k = a - 0x67000640) == 0) {
            m_1d34 = true;
            // (m_380 = k: behind the chain)
        } else if ((k = a - 0x67000642) >= 0 && k < 9) {
            m_1d34 = true;
            int s0 = -1, s1 = -1, s2 = -1;
            if (m_133c != -1)
                s0 = m_133c;
            else if (m_1340 != -1)
                s1 = m_1340;
            else if (m_1344 != -1)
                s2 = m_1344;
            ResetCrewIcons();
            m_133c = s0;
            m_1340 = s1;
            m_1344 = s2;
            ShowCourseIcons(k);
            m_3d8 = k;
            ((MenuCheckBox*)m_ad4[k])->m_checked = true;
        } else break;
        m_380 = k;          // (one store for every arm of the chain: sh3.exe keeps k in one register, esi, in all of them)
        break;
    case 0xaaaa001d: {
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            break;
        if (!m_1d34)
            return MenuPage::Message(msg, a, b);
        int idx;
        m_1d34 = false;
        if ((k = a - 0x67000642) >= 0 && k < 9) {   // a qualification course dropped on a crew member
            float mx = (float)g_MenuInput.m_mouseX;
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > 550.0f && mx < 950.0f && my < 300.0f && my > 100.0f) {
                CareerB()->GetCurrentCareer();
                idx = m_133c;
                if (idx == -1)
                    idx = m_1340 + 13;
                if (m_1340 == -1 && m_1344 != -1)
                    idx = m_1344 + 13;
                if (m_133c == -1 && m_1340 == -1 && m_1344 == -1) {
                    PlaceQualButton(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e1));
                    break;
                }
                SCrewRec* r = &g_Crew[idx];
                if (r->m_40 != 0) {
                if (r->grade <= 2) {
                    PlaceQualButton(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ed));
                    break;
                }
                if (r->grade <= 5) {
                    if (r->count != 0) {
                        PlaceQualButton(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ee));
                        break;
                    }
                    PlaceQualButton(k);
                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                        break;
                    r->count = 1;
                    r->list[0] = k;
                    PB_CAREER(bool, 0x1feb00) = false;
                    m_2468[idx - 13]->m_current = r->count ? r->list[0] : -1;
                    m_2468[idx - 13]->m_state = r->count != 0;
                    memset(r->m_da, 0, 9);
                    ShowQualButtons(); UpdateSkill(m_133c, idx - 13); ResetCrewIcons(); break;
                } else {
                    if (r->count == 3) {
                        PlaceQualButton(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6ef));
                        break;
                    }
                    PlaceQualButton(k);
                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                        break;
                    int j;
                    for (j = 0; j < g_Crew[idx].count; j++)
                        if (k == g_Crew[idx].list[j]) {
                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ab));
                            goto qualDone;
                        }
                    if (k == 3) {
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7aa));
                        break;
                    }
                    g_Crew[idx].list[g_Crew[idx].count] = k;
                    g_Crew[idx].count++;
                    PB_CAREER(bool, 0x1feb00) = false;
                    g_Crew[idx].m_da[g_Crew[idx].list[g_Crew[idx].count - 1]] = false;
                }
                ShowQualButtons();
                UpdateSkill(m_133c, idx - 13);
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
                idx = m_133c;
                if (idx == -1)
                    idx = m_1340 + 13;
                if (m_1340 == -1 && m_1344 != -1)
                    idx = m_1344 + 13;
                if ((m_133c != -1 || m_1340 != -1 || m_1344 != -1)
                    && (STAB_FIX(FixWoundedBadge)   // A3-G1-28 (B): the medal's own slot only (for k = 6 list[10] == 6 is medal 4, not this one)
                        ? (k <= 3 ? g_Crew[idx].list[k + 4] != k : g_Crew[idx].list[k + 6] != k + 2)
                        : g_Crew[idx].list[k + 4] != k && g_Crew[idx].list[k + 6] != k + 2)) {
                    // (sh3.exe indexes g_Crew[idx] at every access here: no record pointer)
                    if (g_Crew[idx].m_40 != 0) {
                        if (k <= 3) {
                            if (k >= 1 && g_Crew[idx].list[k + 3] != k - 1) {
                                char* fmt = MenuStr(0x6e5);
                                STAB_DO(StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(MenuStr(k + 0x149)), MenuStr(k + 0x149))) STAB_ORIG(sprintf(text, fmt, MenuStr(k + 0x149)))   // UI-12
                                PlaceQualSlot(k);
                                g_pExitPrompt_r3->ShowOK(0, text);
                                break;
                            }
                            PlaceQualSlot(k);
                            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                break;
                            g_Crew[idx].list[k + 4] = k;
                            ((MenuStatBmpArray*)m_1120[k])->m_current = 0;
                            { int* m = CareerB()->m_medalsInPatrol; m[k]--; }
                            sprintf(m_1280[k], "%d", CareerB()->m_medalsInPatrol[k]);
                            if (CareerB()->m_medalsInPatrol[k] == 0) {
                                m_122c[k]->m_current = 1;
                                m_122c[k]->m_draggable = false;
                                m_1248[k]->m_focusable = 0;
                                m_3d4 = -1;
                                ResetCrewIcons();
                            } else
                                ShowQualIcons2(k);
                            // (the bonus first, the flag behind it: c2 threads k == 1 / k == 4 into a copy of the
                            // flag store and keeps k in its index, as sh3.exe 0x43090f does)
                            if (k == 1)
                                g_Crew[idx].m_a0 += PB_CAREER(float, 0x1d9934);
                            else if (k == 0)
                                g_Crew[idx].m_exp *= PB_CAREER(float, 0x1d9938);
                            if (STAB_FIX(FixMedalHighlight)) {
                                // SH3A-57 (B, FixMedalHighlight): the medal just awarded is no longer open
                                // (quals[k], the highlight's index for k <= 3); the next of the series opens as
                                // before; no clear of quals[5] (an unrelated flag) for k == 3
                                g_Crew[idx].quals[k] = false;
                                if (k < 3)
                                    g_Crew[idx].quals[k + 1] = true;
                            } else
                            if (k < 3)
                                g_Crew[idx].quals[k + 1] = true;
                            else if (k >= 4)
                                g_Crew[idx].quals[k] = false;
                            else
                                g_Crew[idx].quals[k + 2] = false;

                        } else if (k != 6 || g_Crew[idx].m_5c) {
                            PlaceQualSlot(k);
                            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                break;
                            g_Crew[idx].list[k + 6] = k + 2;
                            ((MenuStatBmpArray*)m_1120[k + 2])->m_current = 0;
                            { int* m = CareerB()->m_medalsInPatrol; m[k]--; }
                            sprintf(m_1280[k], "%d", CareerB()->m_medalsInPatrol[k]);
                            if (CareerB()->m_medalsInPatrol[k] == 0) {
                                m_122c[k]->m_current = 1;
                                m_122c[k]->m_draggable = false;
                                m_1248[k]->m_focusable = 0;
                                m_3d4 = -1;
                                ResetCrewIcons();
                            } else
                                ShowQualIcons2(k);
                            if (k == 4)
                                g_Crew[idx].m_a0 += PB_CAREER(float, 0x1d9930);

                            if (k >= 4)
                                g_Crew[idx].quals[k + 2] = false;
                            else
                                g_Crew[idx].quals[k] = false;
                        } else {
                            PlaceQualSlot(6);
                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e0));
                            break;
                        }
                        UpdateSkill(m_133c, idx - 13);
                        PlaceQualSlot(k);
                    } else {
                        PlaceQualSlot(k);
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e3));
                    }
                } else if (STAB_FIX(FixWoundedBadge)   // A3-G1-28 (B)
                           ? (k <= 3 ? g_Crew[idx].list[k + 4] == k : g_Crew[idx].list[k + 6] == k + 2)
                           : g_Crew[idx].list[k + 4] == k || g_Crew[idx].list[k + 6] == k + 2) {
                    PlaceQualSlot(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6e4));
                } else {
                    if (m_133c == -1 && m_1340 == -1 && m_1344 == -1)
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
                int idx = m_133c;
                if (idx == -1)
                    idx = m_1340 + 13;
                if (m_1340 == -1 && m_1344 != -1)
                    idx = m_1344 + 13;
                if (m_133c == -1 && m_1340 == -1 && m_1344 == -1) {
                    PlaceCourse();
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6eb));
                    break;
                }
                if (g_Crew[idx].m_40 != 0) {
                    SCrewRec* r = &g_Crew[idx];
                    if (r->grade < 8) {
                        if (r->m_exp >= g_56f2f8[r->grade + 1]) {
                            if (r->grade == 5) {
                                // petty officer -> officer: needs a free officer slot
                                if (g_5fcdfc + 1 <= g_CrewData.modes[g_CampaignMode].m_nrMaxOff) {
                                    int s;
                                    for (s = 0; s < 13; s++)
                                        if (g_Crew[s].id == -1 && g_crewSlotPos[g_CampaignMode][MapRankIndex(s)].x != 0)
                                            break;
                                    if (s == 13)
                                        goto dropEnd;
                                    PlaceCourse();
                                    if (g_5fce00 - 1 < g_CrewData.modes[g_CampaignMode].m_nrMinPO)
                                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6f3));
                                    if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                        goto dropEnd;
                                    r->m_44++;
                                    r->grade++;
                                    SCrewRec* d = &g_Crew[s];
                                    *d = *r;
                                    if (STAB_FIX(FixPromotedOfficerPost)) {   // SH3A-56 (B, FixPromotedOfficerPost): the post's tag, as when hiring an officer (he kept his old compartment's)
                                        d->id = MapRankIndex(s);
                                        d->m_d0 = false;   // A3-G1-30: the copy kept the promotion mark (only the vacated record's was cleared)
                                    }
                                    r->id = -1;
                                    g_5fcdfc++;
                                    g_5fce00--;
                                    m_1340 = -1;
                                    m_133c = s;
                                    ResetCrewStats(s);
                                    m_2108[idx - 13]->m_current = 0xc;
                                    m_1358[s]->m_current = d->kind * 2 + 1;
                                    m_1358[s]->m_state = 1;
                                    CareerB()->m_1feaf8--;
                                    r->m_d0 = false;
                                    sprintf(m_a4c, "%d", CareerB()->m_1feaf8);
                                    if (CareerB()->m_1feaf8 == 0) {
                                        m_a44->m_draggable = false;
                                        m_a44->m_current = 1;
                                    }
                                    UpdateSkill(m_133c, idx - 13);
                                } else {
                                    char* fmt = MenuStr(0x6e8);
                                    STAB_DO(StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(MenuStr(0xdc)), MenuStr(0xdc))) STAB_ORIG(sprintf(text, fmt, MenuStr(0xdc)))   // UI-12
                                    PlaceCourse();
                                    g_pExitPrompt_r3->ShowOK(0, text);
                                }
                            } else if (r->grade == 2) {
                                // seaman -> petty officer
                                if (idx != 0x1e && idx != 0x1f && idx != 0x20) {
                                    if (g_5fce00 + 1 <= g_CrewData.modes[g_CampaignMode].m_nrMaxPO) {
                                        PlaceCourse();
                                        if (g_5fce04 - 1 < g_CrewData.modes[g_CampaignMode].m_nrMinSeamen)
                                            g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6f3));
                                        if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1)
                                            break;
                                        r->grade++;
                                        r->m_44++;
                                        g_5fce00++;
                                        g_5fce04--;
                                        ResetCrewStats(idx);
                                        m_1340 = m_1344;
                                        m_1344 = -1;
                                        r->m_d0 = false;
                                        if (r->id != -1)
                                            m_2108[idx - 13]->m_current = 1;
                                        CareerB()->m_1feaf8--;
                                        sprintf(m_a4c, "%d", CareerB()->m_1feaf8);
                                        if (CareerB()->m_1feaf8 == 0) {
                                            m_a44->m_draggable = false;
                                            m_a44->m_current = 1;
                                        }
                                        UpdateSkill(m_133c, idx - 13);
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
                                    r->grade++;
                                    ResetCrewStats(idx);
                                    CareerB()->m_1feaf8--;
                                    sprintf(m_a4c, "%d", CareerB()->m_1feaf8);
                                    if (idx < 13)
                                        m_1358[idx]->m_current = 1;
                                    else
                                        m_2108[idx - 13]->m_current = r->grade <= 2 ? 3 : 1;
                                    r->m_d0 = false;
                                    if (CareerB()->m_1feaf8 == 0) {
                                        m_a44->m_draggable = false;
                                        m_a44->m_current = 1;
                                    }
                                    UpdateSkill(m_133c, idx - 13);
                                }
                                PlaceCourse();
                            }
                        } else {
                            PlaceCourse();
                            char* fmt = MenuStr(0x6e7);
                            STAB_DO(StabFmtCut(text, sizeof(text), fmt, "f", 0, (double)g_56f2f8[r->grade + 1])) STAB_ORIG(sprintf(text, fmt, (double)g_56f2f8[r->grade + 1]))   // UI-12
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
        m_2658 = false;
        m_380 = -1;
        m_958 = -1;
        m_133c = -1;
        m_744 = -1;
        m_1340 = -1;
        m_748 = -1;
        m_1344 = -1;
        m_74c = -1;
        if ((k = a - 0x26550001) < 0xd && k >= 0) {
            // an officer
            float mx = (float)g_MenuInput.m_mouseX;
            MenuStatBmpArray* it = PB_AT(MenuStatBmpArray*, 0x13f4);
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > it->m_x && mx < it->m_x + it->m_w && my < it->m_y && it->m_y - it->m_h < my
                && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())) {
                // onto the pool: the officer returns to the recruits
                PB_AT(MenuRadio*, 0x13dc)->Check();
                m_1350 = 0;
                PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = 0;
                ShowPoolPos(0);
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].m_0, m_1330[0], 0);
                if (g_CrewData.modes[g_CampaignMode].m_nrMinOff >= g_5fcdfc) {
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ac));
                    ShowOfficerIcon(k);
                    break;
                }
                if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1) {
                    ShowOfficerIcon(k);
                    break;
                }
                m_133c = k;
                ReturnOfficer();
                m_1358[k]->MoveTo(m_1d6c[g_CampaignMode * 13 + k], m_1e3c[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0);
                UpdateRankSkill(k);
                m_308 = true;
                m_133c = -1;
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
            // compartment is MapRankIndex(dst) and its occupant g_Crew[dst] (m_38[12] read m_68[0])
            if (STAB_FIX(FixOfficerDropCompartment)
                    ? m_38[MapRankIndex(dst)] >= 0.99f || m_38[mk] >= 0.99f && g_Crew[dst].id != -1
                    : m_38[dst] >= 0.99f || m_38[mk] >= 0.99f && g_Crew[GetOfficerSlot(dst)].id != -1) {
                ShowOfficerIcon(k);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
                break;
            }
            SCrewRec tmp = *(dst >= 0 ? &g_Crew[dst] : g_Crew);
            // (sh3.exe: the dst == 0xb kind tests jump into the mk == 0xb arms' messages)
            if (dst == 0xb) {
                if (g_Crew[k].kind == 2)
                    goto offKind2;
                if (g_Crew[k].kind == 1)
                    goto offKind1;
            }

            if (mk == 0xb) {


                if (g_Crew[dst].id != -1 && g_Crew[dst].kind == 2) {
                offKind2:
                    ShowOfficerIcon(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x199));
                    break;
                }
                if (g_Crew[dst].id != -1 && g_Crew[dst].kind == 1) {
                offKind1:
                    ShowOfficerIcon(k);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }

            }
            bool empty = false;
            m_1358[k]->MoveTo(m_1d6c[g_CampaignMode * 13 + k], m_1e3c[g_CampaignMode * 13 + k], 32.0f, 40.0f, 0);
            SwapOfficerIcons(k, dst);
            SCrewRec* pd = &g_Crew[dst];
            if (g_Crew[dst].id != -1)
                tmp = *pd;
            else
                empty = true;
            int t = m_91c[dst];
            m_91c[dst] = m_91c[k];
            m_91c[k] = t;
            SCrewRec* pk = &g_Crew[k];
            *pd = *pk;
            int md = MapRankIndex(dst);
            pd->id = md;
            if (!empty) {
                *pk = tmp;
                if (STAB_FIX(FixCrewSwapCompartment)) pk->id = mk;   // A3-G1-31 (B, FixCrewSwapCompartment): the swapped officer's tag is his new post's category (tmp carried the target post's)
                m_1d38[k]->m_state = 0;
            } else {
                pk->id = -1;
                RemoveOfficer(k);
                m_1d38[dst]->m_state = 0;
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
            if (m_95c[k]->m_current == 0 || m_95c[k]->m_current == 1) {
                m_748 = k;
                HireCrewAsk(k, true, false);
                m_748 = -1;
                goto dropRestore;
            }
            m_74c = k;
            int dst = HitOfficer(false);
            if (dst == -1) {
                CCrewPool* p = &g_CrewPools[g_CrewPoolSel];
                m_95c[k]->MoveTo(m_754[k] + 10.0f, m_7d4[k], 16.0f, 40.0f, 0);
                SCrewRec* e = &p->e[m_1330[m_1350] + k + 0x3e];
                m_9dc[k]->m_state = e->grade >= 3 && e->count != 0 ? 1 : 0;
                m_a0c[k]->m_state = 1;
                ShowPoolPos(2);
                m_74c = -1;
                goto dropRestore;
            }
            if (g_5fce04 + 1 > g_CrewData.modes[g_CampaignMode].m_nrMaxSeamen) {
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6c));
                m_74c = -1;
                goto dropRestore;
            }
            if ((g_5f5fac > 0.0f || (STAB_FIX(FixFreeHiring) && g_CrewPools[g_CrewPoolSel].e[m_1330[2] + k + 0x3e].m_3c > 0.0f)) && g_5f5fac < g_CrewPools[g_CrewPoolSel].e[m_1330[2] + k + 0x3e].m_3c) {   // SH3A-55 (B, FixFreeHiring): the renown test also when renown is 0 or below (hiring was free; the cost was still deducted); A2-B-02: a recruit that costs nothing stays free
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x69));
                m_74c = -1;
                goto dropRestore;
            }
            int n = 0, i;
            for (i = g_CrewRanges[dst].first; i <= g_CrewRanges[dst].last - 1; i++)
                if (g_Crew[i].id != -1)
                    n++;
            if (n == g_CrewQuota[g_CampaignMode].cat[dst].count) {
                ShowPoolEntry(k, false);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x6b));
                m_74c = -1;
                goto dropRestore;
            }
            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x64), 1) == 1) {
                ShowPoolEntry(k, false);
                m_74c = -1;
                goto dropRestore;
            }
            int idx = m_1330[m_1350] + k;
            int fe0, fe1;
            HireFromPool(idx, FindEmpty(dst, &fe1, &fe0, idx, 0), dst, false);
            g_pGame->m_sim->m_career->m_30[dst] = GetSkill(dst, &g_pGame->m_sim->m_career->m_74[dst]);
            m_1300[dst]->m_value = CareerB()->m_74[dst];
            ShowPoolEntry(k, false);
            m_308 = true;
            m_74c = -1;
            goto dropRestore;
        }
        if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
            // a crew member
            if (m_2108[k]->m_current == 0xc)
                break;
            int c, s;
            GetSelection(k, &c, &s);
            float mx = (float)g_MenuInput.m_mouseX;
            MenuStatBmpArray* it = PB_AT(MenuStatBmpArray*, 0x13f4);
            float my = (float)g_MenuInput.m_mouseY;
            if (mx > it->m_x && it->m_w + it->m_x > mx && my < it->m_y && it->m_y - it->m_h < my
                && (g_pGame->m_pageGame == 0 || !((MenuPage*)g_pGame->m_pageGame)->IsActive())) {
                // onto the pool: dismiss to the recruits
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    m_2108[k]->MoveTo(m_1734[c][s], m_1a34[c][s], 16.0f, 40.0f, 0);
                    break;
                }
                if (m_2108[k]->m_current >= 2)
                    m_1350 = 2;
                else
                    m_1350 = 1;
                PB_AT(MenuRadio*, 0x13dc + m_1350 * 4)->Check();
                PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = m_1350;
                ShowPoolPos(m_1350); int cm = g_CampaignMode;   // (sh3.exe: read once, in a register across ShowPoolRange)
                switch (m_1350) {
                case 2:
                    ShowPoolRange(g_CrewPools[g_CrewPoolSel].nB, m_1330[2], 2);
                    if (g_CrewData.modes[cm].m_nrMinSeamen >= g_5fce04) {
                        g_pExitPrompt_r3->ShowOK(0, MenuStr(0x7ae));
                        ShowCrewIcons(k, c, s);
                        goto caseEnd;
                    }
                    break;
                case 1:
                    ShowPoolRange(g_CrewPools[g_CrewPoolSel].nA, m_1330[1], 1);
                    if (g_CrewData.modes[cm].m_nrMinPO >= g_5fce00) {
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
                m_308 = true;
                m_2108[k]->MoveTo(m_1734[c][s], m_1a34[c][s], 16.0f, 40.0f, 0);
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
            if (m_38[dst] >= 0.99f || (dr = &g_Crew[hit])->id != -1 && m_38[srcCat] >= 0.99f) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x1a0));
                break;
            }
            int did = dr->id;
            if (dst == 9 ? PB_CAREER(bool, 0x1da47e)
                : dst == 10 ? CareerB()->m_1da481[GetSpecialType(hit - g_CrewRanges[10].first)] : false) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x18f));
                break;
            }
            if (m_68[dst] >= 0.99f) {
                ShowCrewIcons(k, c2, s2);
                g_pExitPrompt_r3->ShowOK(0, MenuStr(0x17d));
                break;
            }
            SCrewRec* sp = &g_Crew[self];
            SCrewRec tmp = *sp;
            if (dst == 0xb) {
                if (g_Crew[k + 13].kind == 2)
                    goto crewKind2;     // (sh3.exe: into the srcCat arm's 0x199 message)


                if (g_Crew[k + 13].kind == 1) {
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }
            }
            if (srcCat == 0xb) {
                if (did != -1 && dr->kind == 2) {
                crewKind2:
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x199));
                    break;
                }
                if (dr->id != -1 && dr->kind == 1) {
                    ShowCrewIcons(k, c2, s2);
                    g_pExitPrompt_r3->ShowOK(0, MenuStr(0x19a));
                    break;
                }
            } else if (srcCat == 9) {
                if (PB_CAREER(bool, 0x1da47e)) {
                    ShowCrewIcons(k, c2, s2);
                    break;
                }
            } else if (srcCat == 10) {
                if (CareerB()->m_1da481[GetSpecialType(k - g_CrewRanges[10].first + 13)]) {
                    ShowCrewIcons(k, c2, s2);
                    break;
                }
            }
            *sp = *dr;
            int nid = dr->id != -1 ? STAB_FIX_SEL(FixCrewSwapCompartment, srcCat, dst) : -1;   // A3-G1-31 (B, FixCrewSwapCompartment): the man who comes back sits in the source category (the target's was stored: a wrong NrComp)
            *dr = tmp;
            g_Crew[k + 13].id = nid;
            dr->id = dst;
            int v = m_2108[hit - 13]->m_current;
            m_2108[hit - 13]->m_current = m_2108[k]->m_current;
            m_2108[k]->m_current = v;
            v = m_2468[hit - 13]->m_current;
            m_2468[hit - 13]->m_current = m_2468[k]->m_current;
            m_2468[k]->m_current = v;
            v = m_22b8[hit - 13]->m_state;
            m_22b8[hit - 13]->m_state = m_22b8[k]->m_state;
            m_22b8[k]->m_state = v != 0;
            m_2108[k]->MoveTo(m_1734[c2][s2], m_1a34[c2][s2], 16.0f, 40.0f, 0);
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && dst != srcCat) {
                AddFatigue(hit, dst);
                if (g_Crew[k + 13].id != -1)
                    AddFatigue(self, srcCat);
            }
            g_pGame->m_sim->m_career->m_30[srcCat] = GetSkill(srcCat, &g_pGame->m_sim->m_career->m_74[srcCat]);
            m_1300[srcCat]->m_value = CareerB()->m_74[srcCat];
            g_pGame->m_sim->m_career->m_30[dst] = GetSkill(dst, &g_pGame->m_sim->m_career->m_74[dst]);
            m_1300[dst]->m_value = CareerB()->m_74[dst];
            RefreshCategory(srcCat);
            RefreshCategory(dst);
            if ((srcCat == 9 || srcCat == 10) && dst == 0 && g_pGame->m_pageGame
                && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                m_158 = true;
            else
                m_158 = false;
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (!m_158)
                    DistributeRecruits(dst);
                else
                    RebalanceSpecial(true);
            }
            SetSortMode(PB_CAREER(bool, 0x1da484));
        }
    dropRestore:
        PB_AT(MenuStatBmpArray*, 0x2140)->MoveTo(m_1734[0][14], m_1a34[0][14], 16.0f, 40.0f, 0);
        PB_AT(MenuStatBmpArray*, 0x2140)->m_state = 0;
    dropEnd:
        m_1340 = -1;
        m_1344 = -1;
        m_133c = -1;
        m_748 = -1;
        m_74c = -1;
        m_744 = -1;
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
            if (m_95c[k]->m_current == 0 || m_95c[k]->m_current == 1) {
                m_748 = k;
                HireCrewAsk(k, true, true);
                m_748 = -1;
            } else {
                m_74c = k;
                HireCrewAsk(k, false, true);
                m_74c = -1;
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
            m_261c = ((MenuCheckBox*)m_20ac[k])->m_checked ? k : -1;
        {
            int j;
            for (j = 0; j < 0xb; j++)
                CareerB()->m_1da447[j] = false;
            if (m_261c != 0xb)
                ResetGauges(m_261c, m_2714);
            if (m_261c == -1)
                ShowPromotionText(k);
            else
                ClearHighlights();
            if ((unsigned)m_261c < 0xb) {   // FITTED: length device (= m_261c < 0xb && m_261c >= 0 for every int; with the 0xaaaa0021 test below: 24368 -> 24352 = sh3.exe)
                CareerB()->m_1da447[m_261c] = true;
                if (CareerB()->m_1da447[m_261c]) {
                    for (j = 0; j < 3; j++)
                        PB_SCROLL(j)->m_state = 1;
                    ShowCategoryInfo(m_261c, false);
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
        if ((unsigned)(k = a - 0x67000056) >= 0xc)   // FITTED: length device (= k < 0 || k >= 0xc for every int)
            break;
        if (m_261c == -1) {
            // promote the whole category
            if (k == 6 || k == 7) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19d));
                break;
            }
            if (CountTotal(k) == 0 && k != 9 && k != 10 || CountTotal(k) <= 1 && (k == 9 || k == 10)) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19b));
                break;
            }
            if (CountUsed(6) == g_CrewQuota[g_CampaignMode].cat[6].count
                && CountUsed(7) == g_CrewQuota[g_CampaignMode].cat[7].count) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x198));
                break;
            }
            if (m_38[6] >= 0.99f && m_38[7] >= 0.99f) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19f));
                break;
            }
            if (m_68[6] >= 0.99f && m_68[7] >= 0.99f) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x17c));
                break;
            }
            if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x197), 1) == 1)
                break;
            CancelDrag();
            Promote(k, true);
        sortMode:
            SetSortMode(CareerB()->m_1da484);
            break;
        }
        // move the crew of category k to the selected category m_261c
        if (k == m_261c)
            break;
        if (m_38[m_261c] >= 0.99f)
            goto noRoom;
        bool moved = false;
        if (!CareerB()->m_1da484 && (m_261c == 9 || m_261c == 10 || m_261c == 0))
            break;
        if (m_261c == 0) {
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
        if ((m_261c == 9 || m_261c == 10) && g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false))
            goto inRange;
        if (CountUsed(k) != 0 && m_261c != 0xb && !TransferCrew(k, m_261c, &moved, false, true))
            break;
        {
            int cats[12], counts[12], targets[12];
            int j, dst = m_261c;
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
        ApplySkill(m_261c, true);
        CancelDrag();
        if (m_261c == 0)
            RebalanceAll();
        if (moved) {
            ApplySkill(k, true);
            g_pGame->m_sim->m_career->m_30[m_261c] = GetSkill(m_261c, &g_pGame->m_sim->m_career->m_74[m_261c]);
            m_1300[m_261c]->m_value = CareerB()->m_74[m_261c];
            RefreshCategory(m_261c);
        }
        {
            int s = m_261c;
            int slot = FindFreeSlot(s);
            if (m_38[s] < 0.99f) {
                int t;
                if (slot > 0) {
                    if (s == 10)
                        t = GetSpecialType(slot - g_CrewRanges[10].first);
                    else
                        t = slot - g_CrewRanges[s].first;
                }
                if ((slot > 0 && !CareerB()->m_1da463[s * 3 + t] || slot == -1) && (s == 9 || s == 10))
                    DistributeRecruits(s);
            }
        }
        SetSortMode(CareerB()->m_1da484);
        m_308 = true;
        break;
    }
    case 0xaaaa0006: {
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        int counts[3] = { pool0, poolA, poolB };
        UpdateSlider(counts[m_1350], m_1350, b);
        m_748 = -1;
        m_74c = -1;
        m_744 = -1;
        break;
    }
    case 0xaaaa001f:
        if (IsTimeStopped())
            return MenuPage::Message(msg, a, b);
        if (g_MenuFocus_p3 == 0 || !g_MenuFocus_p3->IsKindOf(0x407))
            goto sortMode;
        if ((k = a - 0x26550001) < 0xd && k >= 0) {
            // an officer
            if (m_261c == -1) {
                if (g_Crew[k].kind == 2) {
                    if (!CareerB()->m_1da484)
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
                            if (g_Crew[j].id != -1 && g_Crew[j].kind == 2)
                                DismissOfficer(j);
                    }
                    break;
                }
                if (g_Crew[k].kind != 1 || k == 8 || k == 9)
                    goto sortMode;
                CancelDrag();
                if (m_1358[8]->m_state == 0) {
                    AssignOfficer(k, 8, 0);
                    break;
                }
                if (m_1358[9]->m_state == 0) {
                    AssignOfficer(k, 9, 0);
                    break;
                }
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x191));
                break;
            }
            CancelDrag();
            if (m_38[m_261c] >= 0.99f)
                goto noRoom;
            if (m_261c == 0 || m_261c == 9 || m_261c == 10) {
                if (!CareerB()->m_1da484)
                    goto noOfficer;
                if (k == 0)
                    goto sameSlot;
                FillOfficer(k, 0);
                break;
            }
            if (m_261c == 1) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x1fa));
                break;
            }
            if (m_261c == 2) {
                if (k == 2 || k == 3 || k == 4)
                    goto sameSlot;
                if (FillOfficer(k, 2) || FillOfficer(k, 3) || FillOfficer(k, 4))
                    break;
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x68));
                break;
            }
            if (m_261c < 9) {
                if (k - 2 == m_261c)
                    goto sameSlot;
                FillOfficer(k, m_261c + 2);
                break;
            }
            if (m_261c != 0xb)
                goto sortMode;
            if (k == 0xb) {
            sameSlot:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x193));
                break;
            }
            {
                SCrewRec* o = &g_Crew[k];
                if (o->id != -1 && o->kind == 2)
                    goto kind2;
                if (o->id != -1 && o->kind == 1)
                    goto kind1;
            }
            FillOfficer(k, 0xb);
            break;
        }
        if ((k = a - 0x27700001) < 0 || k >= 0x6c)
            goto sortMode;
        // a crew member
        if (m_2108[k]->m_current == 0xc)
            break;
        if (m_261c == -1) {
            if (g_Crew[k + 13].kind == 2) {
                if (CareerB()->m_1da484) {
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
                if (g_Crew[o].id != -1 && g_Crew[o].kind == 2)
                    DismissOfficer(o);
                if (cat == 2) {
                    int j;
                    for (j = o; j < o + 3; j++)
                        if (g_Crew[j].id != -1 && g_Crew[j].kind == 2)
                            DismissOfficer(j);
                }
                break;
                }
            noSpecial:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x195));
                break;
            }
            if (g_Crew[k + 13].kind != 1)
                goto sortMode;
            {
                int src;
                DropCrew(6, k, &src, -1);
            }
            break;
        }
        if (m_38[m_261c] >= 0.99f) {
        noRoom:
            g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x1a0));
            break;
        }
        if (m_261c == 0xb) {
            if (g_Crew[k + 13].id != -1 && g_Crew[k + 13].kind == 2) {
            kind2:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x199));
                break;
            }
            if (g_Crew[k + 13].id != -1 && g_Crew[k + 13].kind == 1) {
            kind1:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x19a));
                break;
            }
        }
        if (m_261c == 0 && STAB_FIX(FixBridgeDoubleClick)) {   // A3-G1-29 (B): the man's category and the other gun's count, as the category version of this rule; k is a slot here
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
        if (m_261c == 0) {
            if (k == 9) {
                if (CountCategory(k) > 1)
                    break;
            } else if (k == 10) {
                if (CountCategory(k) > 1)
                    break;
            } else if (CountCategory(9) != 0 || CountCategory(10) != 0)
                break;
        }
        if ((m_261c == 9 || m_261c == 10) && g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        inRange:
            g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x194));
            break;
        }
        {
            CCareer* car;
            car = CareerB();
            if (!car->m_1da484 && (m_261c == 9 || m_261c == 10 || m_261c == 0)) {
            noOfficer:
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x2cb));
                break;
            }
            // (m_261c, not a local copy: sh3.exe tests m_261c == 10 again behind the m_261c == 9 arm, nothing threaded)
            int slot = FindFreeSlot(m_261c);
            if (slot == -1) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x196));
                break;
            }
            if (m_261c == 9 && car->m_1da47e || m_261c == 10 && car->m_1da481[GetSpecialType(slot - g_CrewRanges[10].first)]) {
                g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x18f));
                break;
            }
            int src;
            DropCrew(m_261c, k, &src, slot);
            if (m_38[m_261c] < 0.99f && slot > 0) {
                int t = slot - g_CrewRanges[m_261c].first;
                if (t == 3)
                    t = 2;
                if (!CareerB()->m_1da463[m_261c * 3 + t] && (m_261c == 9 || m_261c == 10))
                    DistributeRecruits(m_261c);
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
                    if (m_13c0[k]->m_current == 0)
                        break;
                    int j;
                    for (j = 0; j < 6; j++)
                        if (m_13c0[j]->m_current == 3)
                            m_13c0[j]->m_current = 2;
                    if (m_13c0[k]->m_current == 2)
                        m_13c0[k]->m_current = 3;
                    int cats[12], targets[12], counts[12];
                    // (the campaign-mode test is written at each use: sh3.exe evaluates it per store)
                    switch (k) {
                    case 0:
                        if (CareerB()->m_1da484)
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
                        targets[3] = CareerB()->m_1da484 ? 3 : 4;
                        targets[4] = CareerB()->m_1da484 ? 0 : -1;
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
                    m_308 = true;
                    break;
                }
                if ((k = a - 0x27a50001) >= 0 && k < 0xb) {
                    // a compartment: show its crew info
                    if ((g_CampaignMode == 0 || g_CampaignMode == 3) && (k == 8 || k == 9))
                        break;
                    int j;
                    for (j = 0; j < k; j++)
                        CareerB()->m_1da447[j] = false;
                    for (j = k + 1; j < 0xb; j++)
                        CareerB()->m_1da447[j] = false;
                    ResetGauges(k, m_2714);
                    if (CareerB()->m_1da447[k]) {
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
                    if (g_541c6c == k) {
                        for (j = 0; j < 3; j++)
                            PB_SCROLL(j)->m_state = 0;
                        CareerB()->m_1da447[k] = false;
                        g_541c6c = -1;
                        m_2760[k]->m_current = -1;
                        m_2714[k]->m_current = -1;
                        break;
                    }
                    if (!CareerB()->m_1da484 && (k == 0 || k == 9 || k == 10)) {
                        g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x6d));
                        break;
                    }
                    g_541c6c = k;
                    CareerB()->m_1da447[k] = true;
                    int n = 0;
                    for (j = 0; j < m_32d8[k][15]; j++)
                        if (g_5fd860[m_32d8[k][j]] == 0.0f)
                            n++;
                    if (m_38[k] == 0.0f && n == m_32d8[k][15])
                        SetTitle(k);
                    else {   // A3-SIDE-17: braces (the STAB_ORIG was a statement of its own and also ran after SetTitle with Enabled=0)
                        STAB_DO(StabFmtCut(m_2850, sizeof(m_2850), GetMenuString(k + 0xf5), "", 0)) STAB_ORIG(sprintf(m_2850, GetMenuString(k + 0xf5)))   // UI-12
                    }
                    ClearHighlights();
                    CareerB()->m_1da447[k] = false;
                    ResetGauges(k, m_2760);
                    CareerB()->m_1da447[k] = false;
                    ResetGauges(k, m_2714);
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
                        m_2c44[j * 0x200] = 0;
                    }
                }
                break;
            }
            if ((k = a - 0x67000415) >= 0 && k < 1) {
                m_38c->m_state = 0;
                break;
            }
            if ((k = a - 0x27a90001) == 0) {
                Open(m_escPage, 0);
                break;
            }
            if ((k = a - 0x67000612) >= 0 && k < 7) {
                if (CareerB()->m_medalsInPatrol[k] != 0 && m_3d4 != k) {
                    m_3d4 = k;
                    ((MenuRadio*)m_1248[k])->Check();
                    ShowQualIcons2(m_3d4);
                    m_1344 = -1; m_1340 = -1; m_133c = -1;
                } else {
                    m_3d4 = -1;
                    ((MenuCheckBox*)m_1248[k])->m_checked = false;
                    ResetCrewIcons();
                    m_1344 = -1; m_1340 = -1; m_133c = -1;
                }
                break;
            }
            if ((k = a - 0x67000642) >= 0 && k < 9) {
                if (PB_CAREER(bool, 0x1feb00) && m_3d8 != k) {
                    m_3d8 = k;
                    ((MenuRadio*)m_ad4[k])->Check();
                    ShowCourseIcons(m_3d8);
                    m_1344 = -1; m_1340 = -1; m_133c = -1;
                } else {
                    m_3d8 = -1;
                    ((MenuCheckBox*)m_ad4[k])->m_checked = false;
                    ResetCrewIcons();
                    m_1344 = -1; m_1340 = -1; m_133c = -1;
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
            if (m_744 < 0x20 && m_744 >= 0) {
                HireFromPoolAsk(m_744, true);
                ((MenuControl*)m_5ec[7])->m_focusable = 0;
                break;
            }
            int s = m_748;
            if (s == -1)
                s = m_74c;
            if (s >= 0 && s < 0xc) {
                if (m_95c[s]->m_current == 0 || m_95c[s]->m_current == 1) {
                    m_748 = s;
                    HireCrewAsk(s, true, true);
                    m_748 = -1;
                    ((MenuControl*)m_5ec[7])->m_focusable = 0;
                } else {
                    m_74c = s;
                    HireCrewAsk(s, false, true);
                    m_74c = -1;
                    ((MenuControl*)m_5ec[7])->m_focusable = 0;
                }
            }
            break;
        }
        if ((k = a - 0x6700002b) == 0) {
            // return button: the selected officer / crew member goes back to the pool
            int i = m_133c;
            if (i < 13 && i >= 0) {
                PB_AT(MenuRadio*, 0x13dc)->Check();
                m_1350 = 0;
                PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = 0;
                ShowPoolPos(0);
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].m_0, m_1330[0], 0);
                if (g_CrewData.modes[g_CampaignMode].m_nrMinOff >= g_5fcdfc) {
                    g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x7ac));
                    ShowOfficerIcon(i);
                    break;
                }
                if (g_pExitPrompt_r3->Ask(0, GetMenuString(0x64), 1) == 1) {
                    ShowOfficerIcon(i);
                    break;
                }
                m_133c = i;
                ReturnOfficer();
                m_1358[i]->MoveTo(m_1d6c[g_CampaignMode * 13 + i], m_1e3c[g_CampaignMode * 13 + i], 32.0f, 40.0f, 0);
                UpdateRankSkill(i);
                m_308 = true;
                m_133c = -1;
                ((MenuControl*)m_5ec[8])->m_focusable = 0;
                break;
            }
            i = m_1340;
            if (i == -1)
                i = m_1344;
            if (i < 0 || i >= 0x6c)
                break;
            if (m_2108[i]->m_current == 0xc)
                break;
            int c, s;
            GetSelection(i, &c, &s);
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                m_2108[i]->MoveTo(m_1734[c][s], m_1a34[c][s], 16.0f, 40.0f, 0);
                break;
            }
            if (m_2108[i]->m_current >= 2)
                m_1350 = 2;
            else
                m_1350 = 1;
            PB_AT(MenuRadio*, 0x13dc + m_1350 * 4)->Check();
            PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = m_1350;
            ShowPoolPos(m_1350); int cm = g_CampaignMode;
            switch (m_1350) {
            case 1:
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nA, m_1330[1], 1);
                if (g_CrewData.modes[cm].m_nrMinPO >= g_5fce00) {
                    g_pExitPrompt_r3->ShowOK(0, GetMenuString(0x7ad));
                    ShowCrewIcons(i, c, s);
                    return MenuPage::Message(msg, a, b);
                }
                break;
            case 2:
                ShowPoolRange(g_CrewPools[g_CrewPoolSel].nB, m_1330[2], 2);
                if (g_CrewData.modes[cm].m_nrMinSeamen >= g_5fce04) {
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
            m_1344 = -1;
            m_1340 = -1;
            m_308 = true;
            m_2108[i]->MoveTo(m_1734[c][s], m_1a34[c][s], 16.0f, 40.0f, 0);
            ((MenuControl*)m_5ec[8])->m_focusable = 0;
            break;
        }
        if ((k = a - 0x6700002c) == 0) {
            // qualification display mode on / off
            ResetCrewIcons();
            Refresh();
            CareerB()->m_1fea64 = !CareerB()->m_1fea64;
            if (CareerB()->m_1fea64) {
                m_5ec[9]->SetTextID(0x7c2);
                m_5dc->SetTextID(0x15);
            } else {
                m_5ec[9]->SetTextID(0x7c1);
                m_5dc->SetTextID(0x12);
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
                    m_1358[j]->m_current = g_Crew[j].kind * 2;
                PB_CLEAR_ODD_CREW(0);
                switch (m_95c[k]->m_current) {
                case 0:
                    for (j = 0; j < 12; j++)
                        if (m_95c[j]->m_current % 2 == 1)
                            m_95c[j]->m_current--;
                    m_95c[k]->m_current = 1;
                    m_748 = k;
                    m_74c = -1;
                    m_744 = -1;
                    m_1344 = -1;
                    m_1340 = -1;
                    m_133c = -1;
                    break;
                case 1:
                    m_95c[k]->m_current = 0;
                    m_74c = -1;
                    m_744 = -1;
                    m_1344 = -1;
                    m_1340 = -1;
                    m_133c = -1;
                    m_748 = -1;
                    break;
                case 2:
                    for (j = 0; j < 12; j++)
                        if (m_95c[j]->m_current % 2 == 1)
                            m_95c[j]->m_current--;
                    m_95c[k]->m_current = 3;
                    m_74c = k;
                    m_744 = -1;
                    m_1344 = -1;
                    m_1340 = -1;
                    m_133c = -1;
                    m_748 = -1;
                    break;
                case 3:
                    m_95c[k]->m_current = 2;
                    m_744 = -1;
                    m_1344 = -1;
                    m_1340 = -1;
                    m_133c = -1;
                    m_748 = -1;
                    m_74c = -1;
                    break;
                }
                ((MenuControl*)m_5ec[8])->m_focusable = 0;
                ((MenuControl*)m_5ec[7])->m_focusable = m_748 == -1 && m_74c == -1 ? 0 : 1;
            } else if ((k = a - 0x27700001) >= 0 && k < 0x6c) {
                // a crew member
                if (m_2108[k]->m_current == 0xc)
                    break;
                for (j = 0; j < 13; j++)
                    m_1358[j]->m_current = PB_HIGHLIGHT(g_Crew[j]) ? 6 : g_Crew[j].kind * 2;
                for (j = 0; j < 0x20; j++)
                    m_614[j]->m_current = 0;
                for (j = 0; j < 12; j++)
                    if (m_95c[j]->m_current % 2 == 1)
                        m_95c[j]->m_current--;
                int cur = m_2108[k]->m_current;
                if (cur % 2 == 1 && cur != 0xd) {
                    if (PB_HIGHLIGHT(g_Crew[k + 13]))
                        m_2108[k]->m_current = (g_Crew[k + 13].grade < 3) + 0xd;
                    else
                        m_2108[k]->m_current--;
                    m_1344 = -1;
                    m_1340 = -1;
                } else {
                    ClearSelection(k, cur + 1);
                    if (g_Crew[k + 13].grade > 2) {
                        m_1340 = k;
                        m_1344 = -1;
                    } else {
                        m_1344 = k;
                        m_1340 = -1;
                    }
                }
                m_744 = -1;
                m_133c = -1;
                m_748 = -1;
                m_74c = -1;
                ClearQualSelection();
                ((MenuControl*)m_5ec[8])->m_focusable = m_1340 == -1 && m_1344 == -1 ? 0 : 1;
                ((MenuControl*)m_5ec[7])->m_focusable = 0;
            } else if ((k = a - 0x26550001) >= 0 && k < 0xd) {
                // an officer
                int ri;
                for (ri = 0; ri < 12; ri++) {
                    for (j = g_CrewRanges[ri].first - 13; j < g_CrewRanges[ri].last - 13; j++) {
                        if (g_Crew[j + 13].id == -1)
                            continue;
                        int c = m_2108[j]->m_current;
                        if (c % 2 != 1 || c == 0xd)
                            continue;
                        if (PB_HIGHLIGHT(g_Crew[j + 13]))
                            m_2108[j]->m_current = (g_Crew[j + 13].grade < 3) + 0xd;
                        else
                            m_2108[j]->m_current--;
                    }
                }
                if (m_1358[k]->m_current % 2 == 0) {
                    m_133c = k;
                    if (PB_HIGHLIGHT(g_Crew[k]))
                        m_1358[k]->m_current = 1;
                    else
                        m_1358[k]->m_current++;
                } else {
                    m_133c = -1;
                    if (PB_HIGHLIGHT(g_Crew[k]))
                        m_1358[k]->m_current = 6;
                    else
                        m_1358[k]->m_current--;
                }
                for (j = 0; j < 13; j++)
                    if (j != k)
                        m_1358[j]->m_current = PB_HIGHLIGHT(g_Crew[j]) ? 6 : g_Crew[j].kind * 2;
                for (j = 0; j < 12; j++)
                    m_95c[j]->m_current = m_1350 != 1 ? 2 : 0;
                for (j = 0; j < 0x20; j++)
                    m_614[j]->m_current = 0;
                m_744 = -1;
                m_748 = -1;
                m_74c = -1;
                m_1340 = -1;
                m_1344 = -1;
                ClearQualSelection();
                ((MenuControl*)m_5ec[8])->m_focusable = m_133c != -1;
                ((MenuControl*)m_5ec[7])->m_focusable = 0;
            } else if ((k = a - 0x24050002) < 0x20 && k >= 0) {
                // an officer pool entry
                switch (m_614[k]->m_current) {
                case 0:
                    for (j = 0; j < 0x20; j++)
                        if (m_614[j]->m_current == 1)
                            m_614[j]->m_current--;
                    m_614[k]->m_current = 1;
                    m_744 = k;
                    break;
                case 1:
                    m_614[k]->m_current = 0;
                    m_744 = -1;
                    break;
                }
                for (j = 0; j < 13; j++)
                    m_1358[j]->m_current = g_Crew[j].kind * 2;
                PB_CLEAR_ODD_CREW(0);
                m_748 = PbSel(true, -1, 0);
                m_74c = -1;
                m_1340 = -1;
                m_1344 = -1;
                m_133c = -1;
                ((MenuControl*)m_5ec[8])->m_focusable = 0;
                ((MenuControl*)m_5ec[7])->m_focusable = m_744 != -1;
            } else {
                ((MenuControl*)m_5ec[8])->m_focusable = 0;
                ((MenuControl*)m_5ec[7])->m_focusable = 0;
            }
        }
        if (m_750 != 0) {
            int base[3] = { 0, 0x20, 0x3e };
            int cnt[3] = { pool0, poolA, poolB };
            switch (a) {   // sh3.exe 0x4351c1: `sub eax,0x67000004 / je / dec eax / jne` is a switch on a; the resets are merged tails
            case 0x67000004:
                PoolPageUp(cnt[m_1350], m_1350, base[m_1350]);
                m_748 = -1; m_74c = -1; m_744 = -1;
                break;
            case 0x67000005:
                PoolPageDown(cnt[m_1350], m_1350, base[m_1350]);
                m_748 = -1; m_74c = -1; m_744 = -1;
            }
        }
        break;
    }
    return MenuPage::Message(msg, a, b);
}
#undef m_388
#undef m_38c
#undef m_390
#undef m_394
#undef m_398
#undef PB_SCROLL
#undef PB_HIGHLIGHT
#undef PB_CLEAR_ODD_CREW

// End-of-patrol crew reset (in port): the extra crew of records 111..120 is moved to the
// quarters 6, 7 or categories 5, 3, 4; the damage control officer (post 11) takes a free post;
// every surviving member is restored (fatigue to the grade minimum, morale to the maximum,
// health full, WasWounded m_5c = he was wounded, fit again) and the lost (kind 2) are removed
// from the rank counters.  The casualty counters are reset.  (name invented)
// FUNCTION: SH3 0x00435300
void CPageBarracks::ResetCrewState()
{ PB_Late2(); SCrewRec* crew = g_Crew;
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
                m_91c[i] = m_91c[11];
                break;
            }
        }
    }
    for (i = 0; i < 111; i++) {
        if (crew[i].id == -1)
            continue;
        if (crew[i].kind != 2) {
            float f = g_56f16c[crew[i].grade];
            crew[i].m_54 = g_56f190[crew[i].grade];
            if (crew[i].list[6] == 2 || crew[i].list[7] == 3)
                f = 1.0f;
            crew[i].m_a0 = PB_FULL_HP(crew[i]);   // SH3A-54 (B, FixMedalHitPoints): the medal bonus was wiped here at patrol start
            crew[i].m_50 = f;
            crew[i].m_5c = STAB_FIX(FixWoundedBadge) && crew[i].m_5c || crew[i].kind == 1;   // A3-G1-27 (B): the second showing of the port barracks wiped the flag (kind is already 0 then); InitCrewCounts clears it at the next mission start
            crew[i].kind = 0;
            crew[i].m_4c = false;
        } else {
            crew[i].id = -1;
            if (crew[i].grade < 3)
                g_5fce04--;
            else if (crew[i].grade < 6)
                g_5fce00--;
            else
                g_5fcdfc--;
            if (i < 13)
                cat = MapRankIndex(i);
            else
                GetCategoryUsed(i - 13, &dummy, &cat);
            STAB_DO(if (cat >= 0 && cat < 11) touched[cat] = true) STAB_ORIG(touched[cat] = true)   // SH3A-58 (3): touched[11]
        }
    }
    for (i = 0; i < 11; i++)
        ApplySkill(i, touched[i]);
    m_308 = true;
    m_2620 = 0;
    m_34 = 0;
    m_30 = 0;
    m_2c = 0;
    m_28 = 0;
    g_5fd310 = 0;
    g_5fd30c = 0;
}

// Start-of-mission / page set-up: clears the casualty counters and the compartment damage /
// flooding levels, recomputes the skill levels and counts the seamen, petty officers and
// officers on board (post 10 does not count on boat classes 0 and 3).  In a mission the gun
// crews are sent below; in port the damage control team is broken up and the bridge is manned
// from the other stations (BalanceSkills / BalanceAll with the bridge as the only target).
// FUNCTION: SH3 0x00435580
void CPageBarracks::InitCrewCounts()
{ PB_Late2();
    int i, c;
    m_2620 = 0;
    m_34 = 0;
    m_30 = 0;
    m_2c = 0;
    m_28 = 0;
    g_5fd310 = 0;
    g_5fd30c = 0;
    for (i = 0; i < 12; i++) {
        m_38[i] = 0;
        m_68[i] = 0;
        g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
        m_1300[i]->m_value = g_pGame->m_sim->m_career->m_74[i];
    }
    g_5fce04 = 0;
    g_5fce00 = 0;
    g_5fcdfc = 0;
    for (c = 0; c < 12; c++) {
        for (i = g_CrewRanges[c].first; i < g_CrewRanges[c].last; i++) {
            SCrewRec* r = &g_Crew[i];
            if (r->id != -1 && g_CrewLimits[c + g_CampaignMode * 12].first != 0) {
                if (r->grade < 3)
                    g_5fce04++;
                else if (r->grade < 6)
                    g_5fce00++;
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                    r->m_5c = false;
            }
        }
    }
    for (i = 0; i < 13; i++) {
        SCrewRec* r = &g_Crew[i];
        if (r->id != -1 && r->grade >= 6) {
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                r->m_5c = false;
            if (g_CampaignMode != 0 && g_CampaignMode != 3 || i != 10)
                g_5fcdfc++;
        }
    }
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        RebalanceSpecial(true);
        m_3f8 = ((bool (*)())IsCampaignOver)() ? 2 : 1;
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
        m_308 = true;
    g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
    m_1300[0]->m_value = g_pGame->m_sim->m_career->m_74[0];
}

// Reloads every officer face picture (after a load) and redraws the posts and categories.
// FUNCTION: SH3 0x00435950
void CPageBarracks::ReloadOfficerFaces()
{ PB_Late2();
    char buf[256];
    LoadOfficerFaces();
    m_308 = true;
    int i;
    for (i = 0; i < 13; i++) {
        int face = g_Crew[i].m_34;
        for (int j = 0; j < 7; j++) {
            sprintf(buf, "DATA/Menu/Data/ofaces/%s_0.tga", g_OfficerFaces[STAB_SEL(StabClamp(face, 0, 51), face)]);   // SH3A-46
            m_1358[i]->SetBitmapChecked(j, buf, 1, 5, 0xfffffffe, j * 0.125f, 0.0f, 0.125f, 0.625f);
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
{ PB_Late2();
    if (*p < 0.99f && *p > 0.0f) {
        if (g_pGame->m_sim->m_career->m_74[cat] != 0.0f
            || g_541c6c == cat && g_pGame->m_sim->m_career->m_74[11] != 0.0f) {
            if (*acc >= 1.0f) {
                *acc = 0;
                if (IsCategoryFull(cat)) {
                    if (g_541c6c == cat)
                        DecaySkill(g_pGame->m_sim->m_career->m_74[cat] + g_pGame->m_sim->m_career->m_74[11], cat, p);
                    else
                        DecaySkill(g_pGame->m_sim->m_career->m_74[cat], cat, p);
                }
            }
            return;
        }
    }
    *acc = 0;
}

// ---- UpdateCrew (0x435b30) declarations.  The views below are the ones of game/gameinfo_decls.h (SDamageCtl/SDamageNode/SDamageRec, SZoneNode/SDamageZone), with the members this function needs in addition (zone virtuals, node +0xc).
extern char g_reportIdx[];                  // 0x566898  zone type -> gauge index (-1: none) (gameinfo.cpp's name)
#define g_566898 g_reportIdx
// The torpedo tube objects are the `dummy' pointers of four of Game.cpp's UZO slots (GameShared.h; fableL4: views bound to the defining objects)
#define g_546da8 g_SlotsUZO14[8].dummy      // 0x546da8  torpedo tubes (boat type 8: bow)
#define g_546e70 g_SlotsUZO14[10].dummy     // 0x546e70  (boat type 8: stern)
#define g_5468f8 g_SlotsUZO12_p[8].dummy    // 0x5468f8  (other boats: bow)
#define g_54695c g_SlotsUZO12_p[9].dummy    // 0x54695c  (other boats: stern)
extern sAutoList* g_FullSelNodes;           // 0x5547d4  (Mission/MisSelection.cpp)
extern float g_officerTrainTime[];          // 0x54708c  officer training accumulators (.bss, used only here)
extern float g_skillTrainTime[];            // 0x5470b8  skill training accumulators (.bss, used only here)
extern int g_subVersion;                    // 0x5f6040
// (CGameInfo::GetValue1feaa0 0x4e1a00 / QueueMessage 0x4ef9e0: ../GameShared.h.)
__forceinline void BkZoneMsg(bool* f, char* buf, int str, int msg, long date, long time) { if (!*f) { STAB_DO(StabFmtCut(buf, 256, MenuStr(str), "", 0)) STAB_ORIG(sprintf(buf, MenuStr(str))) *f = true; if (CareerInfo()->IsCrewSlotFilled(0)) { PatrolLog()->AddEntry((CLogEntry*)new CLogText(buf, 0, 0, date, time, 0)); CareerB()->QueueMessage(0, msg, date, time); } } }   // UI-12
__forceinline void BkFmt(char* buf, int fmt, int str) { char* f = MenuStr(fmt); STAB_DO(StabFmtCut(buf, 256, f, "s", StabSLen(MenuStr(str)), MenuStr(str))) STAB_ORIG(sprintf(buf, f, MenuStr(str))) }   // UI-12
__forceinline void BkLog(char* buf, int slot, long date, long time) { if (slot != -1 && g_pGame->m_sim->m_career->IsCrewSlotFilled(slot)) PatrolLog()->AddEntry((CLogEntry*)new CLogText(buf, 0, slot, date, time, 0)); }
// FITTED (TU map, twelfth pass): the three helpers above are UpdateCrew's log entries; by-value date/time/slot/str give the original's copies and the damage text index read before GetString(fmt)

struct SBkDamageRec { char _pad_0[0x2c]; sObject* m_parent; char _pad_30[0x74]; float* m_a4; float* m_a8; char _pad_ac[0x88]; int m_134; };
struct SBkDamageNode { char _pad_0[4]; SBkDamageNode* next; char _pad_8[4]; SBkDamageRec* m_rec; };
struct SBkDamageCtl { char _pad_0[0x2bc]; SBkDamageNode* m_damage; };
struct SBkZoneType { char _pad_0[8]; int m_id; };
struct SBkZoneVal { char _pad_0[0x14]; float m_14; };
struct SBkZone {
    virtual SBkZoneVal* GetValue();                         // [0]
    virtual void vf1();
    virtual float GetTime();                                // [2]
    virtual float SetDamage(float v, bool on, int a, int b);    // [3]
    char _pad_4[4];
    SBkZone** m_children;       // +0x08
    int m_nChildren;            // +0x0c
    SBkZoneType* m_type;        // +0x10
    float m_damage;             // +0x14
    int m_kind;                 // +0x18
    float m_1c;                 // +0x1c
    float m_20;                 // +0x20
};
struct SBkZoneObj { virtual ~SBkZoneObj(); };
struct SBkZoneNode { char _pad_0[4]; SBkZoneNode* next; char _pad_8[4]; SBkZoneObj* m_c; char _pad_10[4]; SBkZone* m_zone; };
// Non-null if the parent of rec's object is on the parent chain of the object ap points to
// (gameinfo.cpp IsOnParentChain).
__forceinline sObject* BkOnParentChain(sAutoPointer& ap, SBkDamageRec* rec)
{
    for (sObject* o = (sObject*)ap.Get(); o; o = o->parent)
        if (o->parent == rec->m_parent)
            return o->parent;
    return 0;
}

// Per-frame update of the damage/repair view: torpedo tubes and equipment, damage zones,
// repair progress and the damage reports of the crew.  Mirrors CGameInfo::CheckDamageStatus.
// FUNCTION: SH3 0x00435b30 (fableA6: BkLog tests the slot through the written-out career read (g_pGame->m_sim->m_career->IsCrewSlotFilled(slot), not CareerInfo()): the argument is then evaluated in front of the object chain, the reload of slot is the rotation pick that a late pass turns into `mov ecx,eax` (codegen-recipes item 165); frame 0x44, the log entries through the FITTED by-value helpers BkZoneMsg/BkFmt/BkLog)
void CPageBarracks::UpdateCrew(float dt)
{ PB_Late2();
    int nTubes = 0;
    int nOther = 0;
    long date, time;
    GetDateTimeFromSystemTime(SimTime(), &date, &time);
    if (!PB_AT(SBkDamageCtl*, 0x288c))
        PB_AT(SBkDamageCtl*, 0x288c) = (SBkDamageCtl*)((sRuntimeInstance*)g_pGame->m_sim->m_7f8)->FindSubObjectByID(0, 0x2e7a6593, 0);
    STAB_RET(!PB_AT(SBkDamageCtl*, 0x288c)) int item = 0x7a;   // SH3A-60: a boat without the damage controller
    float maxOther = 0.0f;
    float maxTube = 0.0f;
    float maxZ = 0.0f;
    CareerInfo()->IsPlayerAtSurface((CGameSimView*)g_pGame->m_sim);
    for (SBkDamageNode* n = PB_AT(SBkDamageCtl*, 0x288c)->m_damage; n; n = n->next) {
        SBkDamageRec* rec = n->m_rec;
        if (rec->m_134 == 1) {
            if (CareerB()->m_boatType == 8) {
                if (BkOnParentChain(g_546da8, rec)) {
                    rec->m_a8 = &CareerB()->m_30[12];
                    item = 0x40;
                } else if (BkOnParentChain(g_546e70, rec)) {
                    item = 0x41;
                    rec->m_a8 = &CareerB()->m_30[13];
                } else {
                    item = 0x42;
                    rec->m_a8 = &CareerB()->m_30[14];
                }
                UpdateItem((CBarracksItem*)rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_a4;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            } else if (CareerB()->m_boatType == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
                if (BkOnParentChain(g_5468f8, rec)) {
                    rec->m_a8 = &CareerB()->m_30[12];
                    item = 0x40;
                } else if (BkOnParentChain(g_54695c, rec)) {
                    item = 0x42;
                    rec->m_a8 = &CareerB()->m_30[13];
                }
                UpdateItem((CBarracksItem*)rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_a4;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            } else {
                if (BkOnParentChain(g_5468f8, rec)) {
                    if (g_CampaignMode != 3) {
                        rec->m_a8 = &CareerB()->m_30[12];
                        item = 0x40;
                    } else
                        item = 0x7a;
                } else if (BkOnParentChain(g_54695c, rec)) {
                    if (g_CampaignMode != 3) {
                        rec->m_a8 = &CareerB()->m_30[13];
                        item = 0x41;
                    } else
                        item = 0x7b;
                } else if (g_CampaignMode != 3) {
                    rec->m_a8 = &CareerB()->m_30[14];
                    item = 0x42;
                } else
                    item = 0x7b;
                UpdateItem((CBarracksItem*)rec, item, 10, &nTubes, 0x1a, g_CampaignMode != 3 ? 0x40 : 0x7a, dt, date, time);
                float* v = rec->m_a4;
                if (maxTube < *v && *v < 0.99f)
                    maxTube = *v;
            }
        } else if (rec->m_134 == 0) {
            rec->m_a8 = &CareerB()->m_30[9];
            UpdateItem((CBarracksItem*)rec, 0x3e, 9, &nOther, 0x18, 0x3e, dt, date, time);
            float* v = rec->m_a4;
            item = 0x3e;
            if (maxOther < *v && *v < 0.99f)
                maxOther = *v;
        }
    }
    int n2 = 0;
    int n15 = 0;
    SBkZoneNode* z = (SBkZoneNode*)g_FullSelNodes;
    while (z) {
        int type = z->m_zone->m_type->m_id;
        if (STAB_SEL(type < 0 || type >= 200 || g_566898[type] == -1, g_566898[type] == -1)) {   // SH3A-58 (1): zone ids >= 200 read past g_reportIdx[200]
            SBkZoneNode* next = z->next;
            delete z->m_c;
            z = next;
            continue;
        }
        if (type < 200)
            UpdateCompartment(type, &z->m_zone->m_damage, g_566898[type], &z->m_zone->m_1c);
        int nShown = 0;
        SetGauge2(z->m_zone->m_damage, g_566898[type]);
        if (z->m_zone->m_nChildren) {
            maxZ = 0.0f;
            int cnt = 0;
            for (int i = 0; i < z->m_zone->m_nChildren; i++) {
                SBkZone* c = z->m_zone->m_children[i];
                if (c) {
                int k = g_566960[c->m_type->m_id];
                if (k != -1) {
                char cat = g_566898[type];
                if (cat == 10 || cat == 9) {
                    if (c->m_damage >= 0.999f)
                        cnt++;
                    if (cnt == z->m_zone->m_nChildren)
                        z->m_zone->SetDamage(0.99f, !CareerB()->m_1da484, 1, 0);
                    if ((cat = g_566898[type]) != 9 || k != 0x19)
                        continue;
                }
                if (k == 2) {
                    if (++n2 == 2)
                        k = 0x12;
                } else if (k == 0xf && ++n15 == 2)
                    k = 0x14;
                SetGauge(cat, z->m_zone->m_children[i]->m_damage);
                float* acc = &g_itemTrainTime[k];
                *acc += dt;
                c = z->m_zone->m_children[i];
                // SH3A-59 (B, FixDuplicateItemRepair): the remapped second unit (k = 0x12 / 0x14) repairs its own
                // slot; TrainItem wrote g_5fd860[g_566960[id]] (the first unit's) and named the first unit
                TryTrainItem(&c->m_damage, c->m_type->m_id, g_566898[type], acc,
                             STAB_FIX(FixDuplicateItemRepair) && k != g_566960[c->m_type->m_id] ? k : -1);
                g_5fd860[k] = z->m_zone->m_children[i]->m_damage;
                CareerB()->m_1da452[k] = true;
                if (maxZ < z->m_zone->m_children[i]->m_damage && z->m_zone->m_children[i]->m_damage < 0.99f)
                    maxZ = z->m_zone->m_children[i]->m_damage;
                c = z->m_zone->m_children[i];
                if (c->m_damage != 0.0f) {
                    SetItemColor(k, true, c->m_damage);
                    nShown++;
                    c = z->m_zone->m_children[i];
                    int slot, text;
                    GetItemLogInfo(c->m_type->m_id, &slot, &text);
                    if (c->m_damage < 0.99f && !m_3244[k]) {
                        if (g_CampaignMode == 3 && k == 0x12) {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(0x1c5)), MenuStr(0x1c5))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(0x1c5)))   // UI-12
                        } else if (g_CampaignMode == 3 && k == 0x14) {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(0x1d2)), MenuStr(0x1d2))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(0x1d2)))   // UI-12
                        } else {
                            char* fmt = MenuStr(0x279);
                            STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(k + 0x1c3)), MenuStr(k + 0x1c3))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(k + 0x1c3)))   // UI-12
                        }
                        BkLog(m_35dc, slot, date, time);

                        m_3244[k] = true;
                    } else if (c->m_damage >= 0.99f && !m_3270[k]) {
                        char* fmt = MenuStr(0x27a);
                        STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(k + 0x1c3)), MenuStr(k + 0x1c3))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(k + 0x1c3)))   // UI-12
                        BkLog(m_35dc, slot, date, time);

                        m_3270[k] = true;
                    }
                } else {
                    m_3270[k] = false;
                    m_3244[k] = false;
                    m_2664[k]->m_state = 0;
                    ColorToQuat(0xffffffff, *(Quat*)m_2664[k]->m_tint, true);
                }
                }
                } else if ((g_566898[type] == 10 || g_566898[type] == 9) && ++cnt == z->m_zone->m_nChildren)
                    z->m_zone->SetDamage(0.99f, !CareerB()->m_1da484, 1, 0);
            }
        }
        int cat = g_566898[type];
        g_officerTrainTime[cat] += dt;
        TryTrainOfficer(&z->m_zone->m_damage, cat, &g_officerTrainTime[cat], &z->m_zone->m_20);
        if (maxZ < z->m_zone->m_damage && z->m_zone->m_damage < 0.99f)
            maxZ = z->m_zone->m_damage;
        char c9 = g_566898[type];
        if (c9 == 9 && maxZ < maxOther)
            maxZ = maxOther;
        if (g_566898[type] == 10 && maxZ < maxTube)  // re-read: the original tests == 10 also after the == 9 arm (no jump threading; TU map, twelfth pass)
            maxZ = maxTube;
        if (g_541c6c != -1 && g_541c6c == c9) {
            if (maxZ > 0.0f) {
                CCareer* cr = CareerB();
                float s = cr->m_74[c9] + cr->m_74[11];
                float k = ((int*)GetGameplaySettings())[5] == 0 ? 2.0f : 1.0f;
                float rate;
                if (CareerB()->m_1fea5c || !((rate = k * s * 0.2f) > 0.0f)) {  // logic fix (twelfth pass): a NaN rate takes this branch (test ah,41h / jne)
                    PB_AT(MenuItem*, 0x2c30)->m_state = 0;
                    PB_AT(MenuItem*, 0x2884)->m_state = 0;
                    PB_AT(MenuItem*, 0x2884)->m_state = 1;
                } else if (maxZ / rate * 60.0f < 0.0f) {
                    PB_AT(MenuItem*, 0x2c30)->m_state = 0;
                    PB_AT(MenuItem*, 0x2884)->m_state = 0;
                } else {
                    if (IsCategoryFull(g_566898[type])) {
                        PB_AT(MenuItem*, 0x2c30)->m_state = 1;
                        PB_AT(MenuItem*, 0x2884)->m_state = 1;
                    }
                    STAB_DO(StabFmtCut(m_2850, sizeof(m_2850), MenuStr(g_566898[type] + 0xf5), "", 0)) STAB_ORIG(sprintf(m_2850, MenuStr(g_566898[type] + 0xf5)))   // UI-12
                }
            } else {
                PB_AT(MenuItem*, 0x2c30)->m_state = 0;
                PB_AT(MenuItem*, 0x2884)->m_state = 0;
                PB_AT(MenuItem*, 0x2884)->m_state = 1;
                char* name = MenuStr(g_566898[type] + 0xf5);
                sprintf(m_2850, "%s`T125`%s", name, MenuStr(0x29));
            }
        }
        if (g_566898[type] >= 1 && g_566898[type] <= 8) {
            ShowItemGauge(z->m_zone->m_1c, g_566898[type], z->m_zone->GetValue()->m_14, z->m_zone->m_damage, z->m_zone->GetTime());
            int ci = g_566898[type];
            g_skillTrainTime[ci] += dt;
            TrainSkill(&z->m_zone->m_1c, ci, &g_skillTrainTime[ci]);
        }
        if (nShown == 0 && z->m_zone->m_damage == 0.0f && z->m_zone->m_1c == 0.0f && g_566898[type] != 10 && g_566898[type] != 9
            || nTubes == 0 && z->m_zone->m_damage == 0.0f && g_566898[type] == 10
            || nOther == 0 && z->m_zone->m_damage == 0.0f && g_566898[type] == 9) {
            PB_CAREER(bool, 0x1da43c + g_566898[type]) = false;
            int* p = &m_2714[g_566898[type]]->m_current;
            if (*p == 4)
                *p = 1;
            else if (*p == 2)
                *p = -1;
            p = &m_2760[g_566898[type]]->m_current;
            if (*p == 4)
                *p = 1;
            else if (*p == 2)
                *p = -1;
        } else
            PB_CAREER(bool, 0x1da43c + g_566898[type]) = true;
        if (z->m_zone->m_damage != 0.0f) {
            if (z->m_zone->m_damage < 0.99f && !PB_AT(bool, 0x329c + g_566898[type])) {
                BkFmt(m_35dc, 0x279, g_566898[type] + 0x27c);
                BkLog(m_35dc, 0, date, time);


                PB_AT(bool, 0x329c + g_566898[type]) = true;
            } else if (z->m_zone->m_damage >= 0.99f && !PB_AT(bool, 0x32a8 + g_566898[type])) {
                BkFmt(m_35dc, 0x27a, g_566898[type] + 0x27c);
                BkLog(m_35dc, 0, date, time);


                PB_AT(bool, 0x32a8 + g_566898[type]) = true;
            }
        } else {
            PB_AT(bool, 0x32a8 + g_566898[type]) = false;
            PB_AT(bool, 0x329c + g_566898[type]) = false;
        }
        if (z->m_zone->m_1c != 0.0f) {
            if (z->m_zone->m_1c < 0.35f) {
                // (the flag address in the call)
                BkZoneMsg(&PB_AT(bool, 0x32b4 + g_566898[type]), m_35dc, 0x250, 5, date, time);







            } else if (z->m_zone->m_1c < 0.6f) {
                PB_AT(bool, 0x32b4 + g_566898[type]) = false;
                // (the flag address in the call)
                BkZoneMsg(&PB_AT(bool, 0x32c0 + g_566898[type]), m_35dc, 0x251, 4, date, time);







            } else if (z->m_zone->m_1c >= 0.6f) {
                PB_AT(bool, 0x32b4 + g_566898[type]) = false;
                PB_AT(bool, 0x32c0 + g_566898[type]) = false;
                // (the flag address in the call)
                BkZoneMsg(&PB_AT(bool, 0x32cc + g_566898[type]), m_35dc, 0x252, 3, date, time);







            }
        } else {
            PB_AT(bool, 0x32b4 + g_566898[type]) = false;
            PB_AT(bool, 0x32c0 + g_566898[type]) = false;
            PB_AT(bool, 0x32cc + g_566898[type]) = false;
        }
        z = z->next;
    }
}

// Crew reaction to the boat's state and the periodic crew tick (called from Action).
// mode 2 (or 3 with flag): the boat surfaced: the bridge controls appear, the bridge is manned
// (FillSailors), career m_1da484 (on the surface) is set.  mode 1 / 3: diving: the bridge is
// cleared (DistributeSailors).  Then once per game day change or 600 s of game time
// (m_378 / m_37c hold the last tick): the fatigue step (ShowWatchCrew; its first flag is
// sim m_3d0 > 6, which selects the [FATIGUE_COEF] BadWeather factors: a weather value such as
// the wind speed, not confirmed), morale recovery in the quarters, and -- with gameplay setting [2] while
// the boat is not at the surface level -- the air counter career m_1fea60 rises by 1/180,
// 1/216, 1/240 or 1/276 per tick by boat class (30, 36, 40, 46 hours to reach 1); at 1 a log
// entry (0x79e) is written and the whole crew is lost (RefreshAll).  The skill levels are
// recomputed and the medics heal (TickCategory).  Above the time compression of the watch tick
// the wounded are moved to the quarters, and flooding drops the time compression.
// FUNCTION: SH3 0x00436f40
void CPageBarracks::UpdateWatch(int mode, bool flag)
{ PB_Late2();
    int i;
    if (mode == 2 || mode == 3 && flag) {
        ShowOfficerButtons(true);
        FillSailors();
        m_3f8 = 0;
        g_pGame->m_sim->m_career->m_1da484 = true;
        g_547080 = !g_pGame->m_sim->m_career->m_1da484;
    } else if (mode == 3 || mode == 1) {
        ShowOfficerButtons(false);
        if (!m_2658 && m_380 >= 0 && m_380 < m_20e0) {
            m_2108[14]->MoveTo(m_1734[0][14], m_1a34[0][14], 16.0f, 40.0f, 0.0f);
            m_2108[14]->m_state = 0;
        }
        DistributeSailors();
        g_pGame->m_sim->m_career->m_1da484 = false;
        g_547080 = !g_pGame->m_sim->m_career->m_1da484;
        m_3f8 = 0;
    }
    if (g_pGame->m_sim->m_828 != m_378 || m_37c + 600.0f <= g_pGame->m_sim->m_824) {
        if (mode == 2)
            ShowWatchCrew(g_pGame->m_sim->m_3d0 > 6.0f, false);
        else if (mode == 1)
            ShowWatchCrew(g_pGame->m_sim->m_3d0 > 6.0f, true);
        else
            ShowWatchCrew(g_pGame->m_sim->m_3d0 > 6.0f, !flag);
        for (i = 6; i < 8; i++)
            UpdateCategoryIcon(i);
        float level = 1.0f;
        if (g_pSubWeapon && g_pSubWeapon->GetSelectionB())
            level = *(float*)((char*)g_pSubWeapon->GetSelectionB() + 0x348);
        else if (!g_pGame->m_sim->m_career->m_1da484)
            level = 0.0f;
        if (((int*)GetGameplaySettings())[2] != 0 && level < 1.0f) {
            CP_BARRACKS_O2_TICK(&g_pGame->m_sim->m_career->m_1fea60, g_CampaignMode, *(int*)((char*)g_pGame->m_sim->m_7ec + 0x6c)) switch (g_CampaignMode) {
            case 0:
                g_pGame->m_sim->m_career->m_1fea60 += 0.0055555557f;
                break;
            case 1:
                g_pGame->m_sim->m_career->m_1fea60 += 0.0046296297f;
                break;
            case 2:
                g_pGame->m_sim->m_career->m_1fea60 += 0.0041666669f;
                break;
            case 3:
                g_pGame->m_sim->m_career->m_1fea60 += 0.0036231885f;
                break;
            }
            if (g_pGame->m_sim->m_career->m_1fea60 >= 1.0f) {
                g_pGame->m_sim->m_career->m_1fea60 = 1.0f;
                STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), MenuStr(0x79e), "", 0)) STAB_ORIG(sprintf(m_35dc, MenuStr(0x79e)))   // UI-12
                long date, time;
                GetDateTimeFromSystemTime(SimTime(), &date, &time);
                long t = time;
                long d = date;
                if (CareerInfo()->IsCrewSlotFilled(0))
                    PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, 0, d, t, 0));
                RefreshAll();
            }
        } else
            CP_BARRACKS_O2_SURFACED() g_pGame->m_sim->m_career->m_1fea60 = 0.0f;
        m_378 = g_pGame->m_sim->m_828;
        m_37c = g_pGame->m_sim->m_824;
        for (i = 0; i < 12; i++) {
            g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
            m_1300[i]->m_value = g_pGame->m_sim->m_career->m_74[i];
        }
        for (i = 6; i < 8; i++)
            TickCategory(i);
        m_308 = true;
        for (i = 0; i < 13; i++)
            UpdateOfficer(i);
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
            if (m_68[i] > 0.0f)
                GetTimeComprManager()->vf06(6, 1.0f);
    }
}

// On boats with a deck gun (campaign modes 1, 2): sends the crew of category cat to the bridge
// and below (Rebalance2 / Rebalance3).
// FUNCTION: SH3 0x00437560
void CPageBarracks::RebalanceCareer(int cat)
{ PB_Late2();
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
// g_547080 remembers the state.  By this and the surface test of GetSkill's log messages,
// category 3 is the diesel room and 4 the electric motor room.
// FUNCTION: SH3 0x00437690
void CPageBarracks::SwapWatch(bool on)
{ PB_Late2();
    bool moved;
    int i;
    if (on) {
        if (g_547080)
            return;
        moved = false;
        g_547080 = true;
        for (i = g_CrewRanges[4].first; i < g_CrewRanges[4].last; i++)
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && g_Crew[i].grade >= 3 && HasTarget(i, 3)
                && MoveToOfficer(3, i))
                moved = true;
        for (i = g_CrewRanges[4].first; i < g_CrewRanges[4].last; i++)
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && g_Crew[i].grade < 3 && MoveToOfficer(3, i))
                moved = true;
        if (g_Crew[6].id != -1 && g_Crew[6].kind == 0 && g_Crew[5].id == -1)
            FillOfficer(6, 5);
    } else {
        if (!g_547080)
            return;
        g_547080 = false;
        moved = false;
        for (i = g_CrewRanges[3].first; i < g_CrewRanges[3].last; i++)
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && g_Crew[i].grade >= 3 && HasTarget(i, 4)
                && MoveToOfficer(4, i))
                moved = true;
        for (i = g_CrewRanges[3].first; i < g_CrewRanges[3].last; i++)
            if (g_Crew[i].id != -1 && g_Crew[i].kind != 2 && g_Crew[i].grade < 3 && MoveToOfficer(4, i))
                moved = true;
        if (g_Crew[5].id != -1 && g_Crew[5].kind == 0 && g_Crew[6].id == -1)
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
// splits and box positions (m_1434.. / m_1d6c..), the check-box widths per language and the
// compartment item lists m_32d8 (compacted from the career's int[11][15] at +0x1da0c8).
// STUB: SH3 0x004378a0 (logic audited: calls/arguments/constants agree; the slot-8 state chains are sequential stores that re-read the previous item (the original reloads each) under `mode != 0 && mode != 3`; the GetSkill loop spells out g_pGame->m_sim->m_career as Action does (ninth pass); the original size since g_CrewQuota[mode] is indexed at each use and the m_1d38/m_138c/slot-11 positions index the tables without a k copy (tenth pass); left: 0 / 1 and the m_138c pointer swap ebx/ebp, and the slots[][] stores load 3 before 4)
void CPageBarracks::SetCampaignMode(int mode)
{ PB_Late2(); SCrewRec* crew = g_Crew;
    int i, k, c;
    UpdateCrewRanges();
    InitCrewCounts();
    PB_AT(MenuStatBmpArray*, 0x2660)->m_current = g_CampaignMode;
    int order[12] = {0, 8, 4, 3, 7, 2, 1, 6, 5, 10, 9, 11};
    if (CareerB()->m_guns[0] < 0)
        g_CrewQuota[g_CampaignMode].cat[9].count = 0;
    m_15b4[g_CampaignMode * 12 + 9] = (float)(g_CrewQuota[g_CampaignMode].cat[9].count
        ? (g_CrewQuota[g_CampaignMode].cat[9].count * 5 + 5) * 4 : 0);
    g_CrewRanges[9].last = g_CrewQuota[g_CampaignMode].cat[9].count + g_CrewRanges[9].first;
    g_CrewQuota[g_CampaignMode].cat[10].count = 0;
    if (CareerB()->m_1d9e70 > 0)
        g_CrewQuota[g_CampaignMode].cat[10].count++;
    if (CareerB()->m_1d9e74 > 0)
        g_CrewQuota[g_CampaignMode].cat[10].count++;
    if (CareerB()->m_1d9e78 > 0)
        g_CrewQuota[g_CampaignMode].cat[10].count += 2;
    if (CareerB()->m_1d9e7c > 0)
        g_CrewQuota[g_CampaignMode].cat[10].count += 2;
    if (CareerB()->m_1d9e80 > 0)
        g_CrewQuota[g_CampaignMode].cat[10].count += 2;
    m_15b4[g_CampaignMode * 12 + 10] = (float)(g_CrewQuota[g_CampaignMode].cat[10].count
        ? (g_CrewQuota[g_CampaignMode].cat[10].count * 5 + 5) * 4 : 0);
    g_CrewRanges[10].last = g_CrewQuota[g_CampaignMode].cat[10].count + g_CrewRanges[10].first;
    int tmp[12][16];                                    // 12 rows (the original frame), 11 used
    for (c = 0; c < 11; c++) {
        m_32d8[c][15] = 0;
        for (k = 0; k < 15; k++) {
            tmp[c][k] = PB_CAREER(int, 0x1da0c8 + (c * 15 + k) * 4);
            if (tmp[c][k] >= 0)
                m_32d8[c][15]++;
        }
        int n = 0;
        for (k = 0; k < 15; k++)
            if (tmp[c][k] >= 0)
                m_32d8[c][n++] = tmp[c][k];
    }
    for (int i = 0; i < 12; i++)   // own counter (counter_scope_search, codegen-recipes item 93): Action 0x43a2d0 1072 -> 1068
        ShowCategorySlots(i);
    if (mode != 0 && mode != 3) {
        m_1300[8]->m_state = 1;
        m_20ac[8]->m_state = m_1300[8]->m_state;
        m_1d38[10]->m_state = m_20ac[8]->m_state;
        m_2628[8]->m_state = m_1d38[10]->m_state;
        m_1404[8]->m_state = m_2628[8]->m_state;
        m_20ac[8]->m_focusable = 1;
        m_20ac[9]->m_focusable = 1;
    } else {
        m_1300[8]->m_state = 0;
        m_20ac[8]->m_state = m_1300[8]->m_state;
        m_1d38[10]->m_state = m_20ac[8]->m_state;
        m_2628[8]->m_state = m_1d38[10]->m_state;
        m_1404[8]->m_state = m_2628[8]->m_state;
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
        m_1404[i]->MoveTo(m_1434[k], m_14f4[k], m_15b4[k], m_1674[k], 0.0f);

        m_1d38[i]->MoveTo(m_1d6c[g_CampaignMode * 13 + i], m_1e3c[g_CampaignMode * 13 + i], 32.0f, 40.0f, 0.0f);
    }
    m_1d38[12]->MoveTo(m_1d6c[g_CampaignMode * 13 + 12], m_1e3c[g_CampaignMode * 13 + 12], 32.0f, 40.0f, 0.0f);
    {
        int cm = g_CampaignMode;
        float r[2][4] = {{m_1434[cm * 12 + 1] + 14.0f, m_14f4[cm * 12 + 1] - 5.0f, 44.0f, 12.0f},
                         {m_1434[cm * 12 + 1] + 14.0f, 368.0f, 44.0f, 12.0f}};
        if (cm == 1) {
            r[0][0] += 8.0f;
            r[1][0] += 8.0f;
        } else if (cm == 0 || cm == 3) {
            r[0][0] += 12.0f;
            r[1][0] += 12.0f;
        }
        for (i = 0; i < 2; i++)
            PB_AT(MenuItem*, 0x27fc + i * 4)->MoveTo(r[i][0], r[i][1], r[i][2], r[i][3], 0.0f);
    }
    {
        int cm = g_CampaignMode;
        float q[3][4] = {{m_1d6c[cm * 13 + 2] + 7.0f, m_14f4[cm * 12 + 2] + 2.0f, 20.0f, 12.0f},
                         {m_1d6c[cm * 13 + 3] + 7.0f, m_14f4[cm * 12 + 2] + 2.0f, 20.0f, 12.0f},
                         {m_1d6c[cm * 13 + 4] + 7.0f, m_14f4[cm * 12 + 2] + 2.0f, 20.0f, 12.0f}};
        for (i = 0; i < 3; i++)
            PB_AT(MenuItem*, 0x2804 + i * 4)->MoveTo(q[i][0], q[i][1], q[i][2], q[i][3], 0.0f);
    }
    for (i = 0; i < 11; i++) {
        k = g_CampaignMode * 12 + i;
        float x = m_1434[k];
        m_1300[i]->MoveTo(x, m_14f4[k] + 10.0f, m_15b4[k], 8.0f, 0.0f);
        g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
        m_1300[i]->m_value = CareerB()->m_74[i];
        m_20ac[i]->MoveTo(x + 23.0f, m_14f4[g_CampaignMode * 12 + i] + 40.0f, widths[i], 38.0f, 0.0f);
        m_2628[i]->MoveTo(x, m_14f4[g_CampaignMode * 12 + i] + 35.0f, 22.0f, 22.0f, 0.0f);
    }
    // g_CrewQuota[mode] is indexed at each use: the original folds the table address into every access (no pointer local)
    if (g_CrewQuota[mode].cat[9].count == 0) {
        m_1300[9]->m_h = 0;
        m_1300[9]->m_x = -100.0f;
    }
    if (g_CrewQuota[mode].cat[10].count == 0) {
        m_1300[10]->m_h = 0;
        m_1300[10]->m_x = -100.0f;
    }
    for (i = 0; i < 10; i++)
        m_1d38[i]->m_state = g_Crew[i].id == -1 && i != 0 || i == 0 && m_1404[0]->m_state == 1 && g_Crew[i].id == -1;
    for (i = 0; i < 13; i++) {
        k = g_CampaignMode * 13 + i;
        m_1358[i]->MoveTo(m_1d6c[k], m_1e3c[k] - 1.0f, 32.0f, 40.0f, 0.0f);

        m_138c[i]->MoveTo(m_1d6c[g_CampaignMode * 13 + i] + 32.0f - 6.0f, m_1e3c[g_CampaignMode * 13 + i] - 1.0f, 6.0f, 20.0f, 0.0f);
    }
    PlaceCrewSlots(0, 0, g_CrewQuota[mode].cat[0].count, m_1434[g_CampaignMode * 12], m_14f4[g_CampaignMode * 12], 0, 1, true);
    if (mode == 1 || mode == 2)
        PlaceCrewSlots(0, g_CrewQuota[mode].cat[0].count, g_CrewQuota[mode].cat[9].count + g_CrewQuota[mode].cat[0].count,
                       m_1434[g_CampaignMode * 12 + 9], m_14f4[g_CampaignMode * 12 + 9], 0, 1, false);
    PlaceCrewSlots(0, g_CrewQuota[mode].cat[0].count + 3, g_CrewQuota[mode].cat[0].count + g_CrewQuota[mode].cat[10].count + 3,
                   m_1434[g_CampaignMode * 12 + 10], m_14f4[g_CampaignMode * 12 + 10], 0, 1, false);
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
            PlaceCrewSlots(order[1 + i], 0, n, m_1434[k], m_14f4[k], base, 2, order[1 + i] != 1);
            k = g_CampaignMode * 12 + order[1 + i];
            PlaceCrewSlots(order[1 + i], n, g_CrewQuota[mode].cat[order[1 + i]].count,
                           m_1434[k], m_14f4[k] - m_1674[k] * 0.5f, base, 2, false);
        }
    }
    for (i = 0; i < 2; i++) {
        int base = g_CrewRanges[order[7 + i]].first - 13;
        if (g_CampaignMode == 0) {
            PlaceCrewSlots(order[7 + i], 0, s[7 + i], m_1434[order[7 + i]], m_14f4[order[7 + i]], base, 2, order[7 + i] != 1);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], s[7 + i], g_CrewQuota[mode].cat[order[7 + i]].count,
                           m_1434[k], m_14f4[k] - m_1674[k] * 0.5f, base, 2, false);
        } else {
            int n = s[7 + i];
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], 0, n, m_1434[k], m_14f4[k], base, 3, true);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], n, n + 6, m_1434[k], m_14f4[k] - m_1674[k] * 0.33333334f, base, 3, false);
            k = g_CampaignMode * 12 + order[7 + i];
            PlaceCrewSlots(order[7 + i], n + 6, g_CrewQuota[mode].cat[order[7 + i]].count, m_1434[k], m_14f4[k] - m_1674[k] * 0.6666667f, base, 3, false);
        }
    }
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {

        PlaceCrewSlots(11, 0, g_CrewQuota[mode].cat[11].count, m_1434[g_CampaignMode * 12 + 11] + 30.0f, m_14f4[g_CampaignMode * 12 + 11], g_CrewRanges[11].first - 13, 1, true);
        m_1404[11]->m_state = 1;
        m_1300[11]->m_state = 1;
        m_20ac[11]->m_state = 1;
        m_2628[11]->m_state = 1;
        m_1d38[11]->m_state = crew[11].id == -1;
        m_20ac[11]->m_focusable = 1;
        for (i = 1; i < 9; i++) {
            if (i != 8 || g_CampaignMode != 0 && g_CampaignMode != 3)
                m_20ac[i]->m_state = 1;
            m_20ac[i]->m_focusable = 1;
        }
        return;
    }
    for (i = PB_AT(int, 0x2100); i < g_CrewQuota[mode].cat[11].count + PB_AT(int, 0x2100); i++) {
        // SH3A-50: a damage control man PlaceSpecialists could not place (quarters 6 / 7, category 1, posts 0 / 3 / 4 / 5
        // full) was deleted here; first the posts it does not try (2, and 8 on boats that show it, RebalanceAll's
        // order).  Empty records (everyone placed): unchanged.
        if (StabOn() && crew[i + 13].id != -1 && crew[i + 13].kind != 2)   // (not the lost)
            if (!MoveToOfficer(2, i + 13) && (g_CampaignMode == 0 || g_CampaignMode == 3 || !MoveToOfficer(8, i + 13)))
                WriteMessage("SH3A-50: no room for a damage control man in port; he is removed as before\n");
        crew[i + 13].id = -1;
    }
    m_20ac[11]->m_state = 0;
    m_2628[11]->m_state = 0;
    m_1300[11]->m_state = 0;
    m_1d38[12]->m_state = 0;
    m_1d38[11]->m_state = 0;
    m_1404[11]->m_state = 0;
    for (i = 0; i < 11; i++)
        m_20ac[i]->m_focusable = 0;
}

extern int g_gameMode;                                 // 0x5fd914  0..7 (gameinfo.cpp)
extern int g_subVersion;                                // 0x5f6040
extern int g_5fd91c;                                    // 0x5fd91c  crew total (CareerUtils.cpp)
void SavePlayerSettings();                              // 0x4e1270 (game/gameinfo.cpp)

// Full re-initialisation when a mission or the port screen starts: default slot positions,
// visibility of the port-only buttons per game mode, the boat's item -> type table g_566960
// (career +0x281510 per class), crew counts and total (g_5fd91c), the damage view gauges, the
// boat picture, SetCampaignMode, and the list of equipment on board (career m_onBoard), with the
// academy missions (g_gameMode 2) removing the items their course does not use.
// FUNCTION: SH3 0x00438c10 (each academy case stores its own onBoard -1 list, which cl tail-merges: -1 stays in ebp; TU map, seventh pass)
void CPageBarracks::RefreshPage()
{ PB_Late2();
    m_310 = 353.0f;
    m_30c = 286.0f;
    SetPoolOrigin(286.0f, 353.0f);
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 12; j++)
            g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x, g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
    m_724[0]->m_state = 0;
    m_724[1]->m_state = 0;
    m_724[2]->m_state = 0;
    m_5ec[4]->m_state = 0;
    CareerB()->m_1fea64 = false;
    m_388->m_state = 0;
    PB_AT(MenuItem*, 0xafc)->m_state = 0;
    m_5dc->m_state = 0;
    m_5ec[7]->m_state = 0;
    m_5ec[8]->m_state = 0;
    m_5ec[9]->m_state = 0;
    m_5ec[3]->m_state = 0;
    m_5ec[5]->m_state = 0;
    m_5ec[6]->m_state = 0;
    if (g_gameMode == 0 || g_gameMode == 2 || g_gameMode == 4 || g_gameMode == 6)
        PB_AT(MenuItem*, 0x39c)->m_state = 0;
    else
        PB_AT(MenuItem*, 0x39c)->m_state = 1;
    m_escPage = 0;
    for (i = 0; i < 200; i++)
        g_566960[i] = *((char*)CareerB() + 0x281510 + g_CampaignMode * 200 + i);
    PB_AT(bool, 0x370a) = true;
    PB_AT(bool, 0x370b) = true;
    InitCrewCounts();
    g_5fd91c = g_5fcdfc + g_5fce00 + g_5fce04;
    SavePlayerSettings();
    sRuntimeInstance* inst = g_pGame->m_sim->m_7f8->HFindByID(0, 0x2e7a6593, 3, 0);
    STAB_DO(if (inst) *(int*)((char*)CareerB() + 0x1feab8) = *(int*)(*(char**)((char*)inst + 0x130) + 0x5c)) STAB_ORIG(*(int*)((char*)CareerB() + 0x1feab8) = *(int*)(*(char**)((char*)inst + 0x130) + 0x5c))   // SH3A-60
    m_378 = g_pGame->m_sim->m_828;
    m_37c = g_pGame->m_sim->m_824;
    m_2104 = 10.0f;
    PB_AT(MenuItem*, 0x2884)->m_text = m_2850;
    PB_AT(MenuItem*, 0x284c)->m_state = 1;
    m_2850[0] = 0;
    m_13fc->m_state = 1;
    m_10e4[0]->m_state = 0;
    m_10e4[1]->m_state = 0;
    m_10e4[2]->m_state = 0;
    m_af8->MoveTo(900.0f, 712.0f, 181.0f, 25.0f, 0.0f);
    m_f4c->m_state = 0;
    m_27f4->m_current = 0;
    for (i = 0; i < 11; i++) {
        m_2714[i]->m_state = 1;
        m_2714[i]->m_current = -1;
        m_2760[i]->m_state = 1;
        m_2760[i]->m_current = -1;
        m_20ac[i]->m_checked = false;
        CareerB()->m_1da447[i] = false;
    }
    for (i = 0; i < 8; i++) {
        m_2714[11 + i]->m_state = 0;
        m_2890[i]->m_text = m_28b0[i];
        m_28b0[i][0] = 0;
        m_2a60[i]->m_text = m_2a80[i];
        m_2a80[i][0] = 0;
        m_2890[i]->m_state = 0;
        m_2a60[i]->m_state = 0;
        m_2a40[i]->m_state = 0;
        m_2c10[i]->m_state = 0;
    }
    for (i = 0; i < 44; i++)
        m_2664[i]->m_state = 0;
    m_2760[11]->m_state = 1;
    m_2760[11]->m_text = (char*)&m_2760[12];
    *(char*)&m_2760[12] = 0;
    g_541c6c = -1;
    PB_AT(MenuItem*, 0x2c30)->m_state = 0;
    PB_AT(int, 0x2c34) = 0;
    PB_AT(MenuStatBmpArray*, 0x2888)->m_state = 1;
    PB_AT(MenuStatBmpArray*, 0x2888)->m_current = g_CampaignMode;
    if (CareerB()->m_boatType == 8)
        PB_AT(MenuStatBmpArray*, 0x2888)->m_current = 4;
    if (g_CampaignMode == 0 && CareerB()->m_boatType == 2)
        PB_AT(MenuStatBmpArray*, 0x2888)->m_current = 5;
    for (i = 0; i < 3; i++) {
        (&m_2c38)[i]->m_state = 0;
        (&m_2c38)[i]->m_text = m_2c44 + i * 512;
        m_2c44[i * 512] = 0;
    }
    m_261c = -1;
    m_20ac[11]->m_checked = false;
    for (i = 0; i < 11; i++)
        for (j = 0; j < m_32d8[i][15]; j++)
            PB_AT(char, 0x36dc + m_32d8[i][j]) = (char)i;
    m_950 = true;
    m_958 = -1;
    SetCampaignMode(g_CampaignMode);
    for (i = 0; i < 44; i++)
        CareerB()->m_onBoard[i] = -1;
    for (int k = 0; k < 44; k++)
        for (i = 0; i < 11; i++)
            for (j = 0; j < m_32d8[i][15]; j++)
                if (m_32d8[i][j] == k)
                    CareerB()->m_onBoard[k] = k;
    if (g_CampaignMode == 3)
        CareerB()->m_onBoard[20] = 15;
    if (g_gameMode == 2) {
        switch (CareerB()->m_academyCourse) {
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
    m_35d8 = i;
    PB_AT(bool, 0x3708) = true;
    PB_AT(bool, 0x3709) = true;
    BuildCrewPage();
    BuildQualPage();
    if (!m_1f9 || g_gameMode != 6 && g_gameMode != 7) {
        bool over = ((bool (*)())IsCampaignOver)();
        CareerB()->m_1da484 = over;
    }
    char* ms = (char*)g_pGame->m_sim->m_7ec;
    CountCrewGrades((int*)(ms + 0x6c), (int*)(ms + 0x70), (int*)(ms + 0x74));
}

// OnOpen: registers the page's network object (CPageNetObject) and re-initialises it
// (RefreshPage).  OnClose releases the network ID, restores the port layout and reloads the
// crew configuration of the career (LoadCrewConfig) before recounting the crew.
// FUNCTION: SH3 0x00439530
void CPageBarracks::OnOpen()
{ PB_Late2();
    m_158 = false;
    Register();
    m_1f8 = false;
    RefreshPage();
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x00439560
void CPageBarracks::OnClose()
{ PB_Late2();
    int i, j;
    MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
    m_id.SetNil();
    m_escPage = 0x4000000;
    m_30c = 545.0f;
    m_310 = 280.0f;
    SetPoolOrigin(545.0f, 280.0f);
    m_388->m_state = 1;
    m_2850[0] = 0;
    m_5dc->m_state = 1;
    m_724[0]->m_state = 1;
    m_724[1]->m_state = 1;
    m_724[2]->m_state = 1;
    m_5ec[4]->m_state = 1;
    m_1f8 = false;
    m_5ec[7]->m_state = 1;
    m_5ec[8]->m_state = 1;
    m_5ec[9]->m_state = 1;
    m_5ec[3]->m_state = 1;
    m_5ec[5]->m_state = 1;
    m_5ec[6]->m_state = 1;
    m_10e4[0]->m_state = 1;
    m_10e4[1]->m_state = 1;
    m_10e4[2]->m_state = 0;
    m_af8->MoveTo(156.0f, 712.0f, 181.0f, 25.0f, 0.0f);
    m_f4c->m_state = 1;
    m_13fc->m_state = 0;
    g_pGame->m_sim->m_career->m_1fea58 = 0;
    for (i = 0; i < 6; i++)
        g_pGame->m_sim->m_career->m_slots[i].RemoveAll();
    for (i = 0; i < 4; i++)
        for (j = 0; j < 12; j++) {
            g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x;
            g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
        }
    g_pGame->m_sim->m_career->LoadCrewConfig();
    InitCrewCounts();
    m_950 = false;
    m_2760[11]->m_state = 0;
    m_27f4->m_current = 1;
    for (i = 0; i < 11; i++) {
        m_2714[i]->m_state = 0;
        m_2714[i]->m_current = -1;
        m_2760[i]->m_state = 0;
        m_2760[i]->m_current = -1;
        m_20ac[i]->m_checked = false;
        g_pGame->m_sim->m_career->m_1da447[i] = false;
    }
    for (i = 0; i < 8; i++) {
        m_2714[11 + i]->m_state = 0;
        m_2890[i]->m_text = m_28b0[i];
        m_28b0[i][0] = 0;
        m_2a60[i]->m_text = m_2a80[i];
        m_2a80[i][0] = 0;
        m_2890[i]->m_state = 0;
        m_2a60[i]->m_state = 0;
        m_2a40[i]->m_state = 0;
        m_2c10[i]->m_state = 0;
    }
    for (i = 0; i < 44; i++)
        m_2664[i]->m_state = 0;
    MenuGroup::OnClose();
}

// ---- Game.cpp helpers (PagesD_ext.h signatures).
void StopTime(bool stop, bool force);                                            // 0x403f90
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50
static inline sRuntimeInstance* FindGameObjectB(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// MenuPage::ResetAlpha override (the page is shown): clears the selections, fills the boat name
// line and shows the in-game (crew management, no pool or qualification tabs) or the port
// variant of the page.
// The early return of the in-game branch is a jump to the shared tail (`goto done`): cl then
// merges the two `ReloadOfficerFaces(); m_state = 1;` tails and re-materializes 1 in ebp for the
// store, as the original does (an early `return` gives a separate tail with an immediate).
// FUNCTION: SH3 0x00439860
void CPageBarracks::ResetAlpha()
{ PB_Late2();
    int i;
    MenuPage::ResetAlpha();
    PB_AT(MenuItem*, 0x390)->m_state = 0;
    PB_AT(MenuItem*, 0x398)->m_state = 0;
    PB_AT(MenuItem*, 0x394)->m_state = 0;
    Show(true, 0.1f, true);
    STAB_DO(if (FindGameObjectB(0x62000000)) (*(MenuItem**)((char*)FindGameObjectB(0x62000000) + 0x108))->m_state = 0) STAB_ORIG((*(MenuItem**)((char*)FindGameObjectB(0x62000000) + 0x108))->m_state = 0)   // SH3A-60
    m_1344 = -1;
    m_74c = -1;
    m_1340 = -1;
    m_748 = -1;
    m_744 = -1;
    m_133c = -1;
    m_1330[2] = 0;
    m_1330[1] = 0;
    m_1330[0] = 0;
    ResetCrewView(0);
    char* cls = MenuStr(0x77f);
    char* fmt = MenuStr(0x50);
    if (StabOn())   // UI-12: m_b00[0xc8]
        StabFmtCut(m_b00, sizeof(m_b00), fmt, "sss", StabSLen(g_pGame->m_sim->m_career->m_subName, cls, g_pGame->m_sim->m_career->m_subClassName + 6),
                   g_pGame->m_sim->m_career->m_subName, cls, g_pGame->m_sim->m_career->m_subClassName + 6);
    else
    sprintf((char*)this + 0xb00, fmt, g_pGame->m_sim->m_career->m_subName, cls,
            g_pGame->m_sim->m_career->m_subClassName + 6);
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        PB_AT(MenuItem*, 0x13dc)->m_state = 0;
        PB_AT(MenuItem*, 0x13e8)->m_state = 0;
        PB_AT(MenuItem*, 0x13e0)->m_state = 0;
        PB_AT(MenuItem*, 0x13ec)->m_state = 0;
        PB_AT(MenuItem*, 0x13e4)->m_state = 0;
        PB_AT(MenuItem*, 0x13f0)->m_state = 0;
        for (i = 0; i < 11; i++)
            g_pGame->m_sim->m_career->m_1da447[i] = false;
        PB_AT(MenuItem*, 0x13f4)->m_state = 0;
        for (i = 0; i < 32; i++)
            m_614[i]->m_state = 0;
        for (i = 0; i < 12; i++) {
            m_95c[i]->m_state = 0;
            m_694[i]->m_state = 0;
            m_9dc[i]->m_state = 0;
            m_a0c[i]->m_state = 0;
        }
        PB_AT(MenuItem*, 0x3ec)->m_state = 0;
        for (i = 0; i < 9; i++)
            PB_AT(MenuItem*, 0x1208 + i * 4)->m_state = 0;
        m_5e0[0]->m_state = 0;
        m_5ec[0]->m_state = 0;
        m_5e0[1]->m_state = 0;
        m_5ec[1]->m_state = 0;
        m_5e0[2]->m_state = 0;
        m_5ec[2]->m_state = 0;
        m_730->m_state = 0;
        m_734->m_state = 0;
        m_738->m_state = 0;
        for (i = 0; i < 6; i++)
            m_13c0[i]->m_state = 1;
        m_2104 = 0;
        m_261c = -1;
        SetSortMode(g_pGame->m_sim->m_career->m_1da484);
        PB_AT(MenuItem*, 0x13f8)->m_state = 1;
        PB_AT(MenuItem*, 0x1400)->m_state = 1;
        sRuntimeInstance* cam = g_pGame->m_children->sRuntimeInstance::FindByID(0x23000000, 0, 0);
        if (cam) {
            PB_AT(char, 0x27f8) = *((char*)cam + 0x127);
            *((char*)cam + 0x127) = 0;
        }
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xef, 0xff, 0);
        goto done;
    }
    ResetCrewState();
    StopTime(false, false);
    SetCampaignMode(g_CampaignMode);
    BuildCrewPage();
    fmt = MenuStr(0x56);
    STAB_DO(StabFmtCut(m_314, sizeof(m_314), fmt, "f", 0, (double)g_5f5fac)) STAB_ORIG(sprintf((char*)this + 0x314, fmt, g_5f5fac))   // UI-12
    if (g_pGame->m_sim->m_career->m_1fea64) {
        m_5ec[3]->m_state = 0;
        m_5ec[5]->m_state = 0;
        m_5ec[6]->m_state = 0;
        PB_AT(MenuItem*, 0x3ec)->m_state = 0;
        m_5ec[7]->m_state = 0;
        m_5ec[8]->m_state = 0;
        m_27f4->m_current = 2;
        PB_AT(MenuItem*, 0x13dc)->m_state = 0;
        PB_AT(MenuItem*, 0x13e8)->m_state = 1;
        PB_AT(MenuItem*, 0x13e0)->m_state = 0;
        PB_AT(MenuItem*, 0x13ec)->m_state = 1;
        PB_AT(MenuItem*, 0x13e4)->m_state = 0;
        PB_AT(MenuItem*, 0x13f0)->m_state = 1;
        PB_AT(MenuRadio*, 0x13e8)->Check();
        m_1354 = 0;
        ShowCourse();
        m_5ec[9]->SetTextID(0x7c2);
        m_5dc->SetTextID(0x15);
        ShowQualPage();
        PB_AT(MenuItem*, 0x13f4)->m_state = 0;
        for (i = 0; i < 32; i++)
            m_614[i]->m_state = 0;
        for (i = 0; i < 12; i++) {
            m_95c[i]->m_state = 0;
            m_694[i]->m_state = 0;
            m_9dc[i]->m_state = 0;
            m_a0c[i]->m_state = 0;
        }
        for (i = 0; i < 9; i++)
            PB_AT(MenuItem*, 0x1208 + i * 4)->m_state = 0;
        m_5e0[0]->m_state = 0;
        m_5ec[0]->m_state = 0;
        m_5e0[1]->m_state = 0;
        m_5ec[1]->m_state = 0;
        m_5e0[2]->m_state = 0;
        m_5ec[2]->m_state = 0;
        m_730->m_state = 0;
        m_734->m_state = 0;
        m_738->m_state = 0;
        PB_AT(MenuItem*, 0x13f8)->m_state = 0;
        PB_AT(MenuItem*, 0x1400)->m_state = 0;
        PB_AT(MenuItem*, 0x2c30)->m_state = 0;
        PB_AT(MenuItem*, 0x2888)->m_state = 0;
        PB_AT(MenuItem*, 0x284c)->m_state = 0;
        for (i = 0; i < 6; i++)
            m_13c0[i]->m_state = 0;
    } else {
        m_5ec[3]->m_state = 1;
        m_5ec[5]->m_state = 1;
        m_5ec[6]->m_state = 1;
        m_5ec[7]->m_state = 1;
        m_5ec[8]->m_state = 1;
        PB_AT(MenuItem*, 0x3ec)->m_state = 1;
        ((MenuControl*)m_5ec[7])->m_focusable = 0;
        ((MenuControl*)m_5ec[8])->m_focusable = 0;
        m_5ec[9]->SetTextID(0x7c1);
        m_5dc->SetTextID(0x12);
        m_27f4->m_current = 1;
        ShowCrewPage();
        int* sel = &m_13d8; *sel = 0;   // through a pointer: lets the m_13dc load move above the store (fitted)
        PB_AT(MenuItem*, 0x13dc)->m_state = 1;
        PB_AT(MenuItem*, 0x13e8)->m_state = 0;
        PB_AT(MenuItem*, 0x13e0)->m_state = 1;
        PB_AT(MenuItem*, 0x13ec)->m_state = 0;
        PB_AT(MenuItem*, 0x13e4)->m_state = 1;
        PB_AT(MenuItem*, 0x13f0)->m_state = 0;
        PB_AT(MenuItem*, 0x13f4)->m_state = 1;
        m_730->m_state = 1;
        m_734->m_state = 1;
        m_738->m_state = 1;
        LoadPoolFaces();
        ResetPoolList();
        PB_AT(MenuRadio*, 0x13dc)->Check();
        m_1350 = 0;
        PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = 0;
        ShowPoolPos(0);
        m_730->m_100 = m_730->m_104;
        ShowPoolRange(g_CrewPools[g_CrewPoolSel].m_0, m_1330[0], 0);
        UpdateSlider(g_CrewPools[g_CrewPoolSel].m_0, 0, m_730->m_100);
        for (i = 0; i < 6; i++)
            m_13c0[i]->m_state = 0;
        m_954 = 0;
        PB_AT(MenuItem*, 0x13f8)->m_state = 0;
        PB_AT(MenuItem*, 0x1400)->m_state = 0;
        PB_AT(MenuItem*, 0x2c30)->m_state = 0;
        PB_AT(MenuItem*, 0x2888)->m_state = 0;
        PB_AT(MenuItem*, 0x284c)->m_state = 0;
        int j;
        for (i = 0; i < 4; i++)
            for (j = 0; j < 12; j++) {
                g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x;
                g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
            }
    }
    for (i = 0; i < 3; i++) {
        (&m_2c38)[i]->m_state = 0;
        (&m_2c38)[i]->m_text = m_2c44 + i * 512;
        m_2c44[i * 512] = 0;
    }
    for (i = 0; i < 44; i++) {
        g_5fd860[i] = 0;
        m_2664[i]->m_state = 0;
    }
    for (i = 0; i < 11; i++) {
        m_2714[i]->m_state = 0;
        m_2714[i]->m_current = -1;
        m_2760[i]->m_state = 0;
        m_2760[i]->m_current = -1;
        m_20ac[i]->m_checked = false;
        g_pGame->m_sim->m_career->m_1da447[i] = false;
    }
    for (i = 0; i < 8; i++) {
        m_2714[11 + i]->m_state = 0;
        m_2890[i]->m_text = m_28b0[i];
        m_28b0[i][0] = 0;
        m_2a60[i]->m_text = m_2a80[i];
        m_2a80[i][0] = 0;
        m_2890[i]->m_state = 0;
        m_2a60[i]->m_state = 0;
        m_2a40[i]->m_state = 0;
        m_2c10[i]->m_state = 0;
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
#define g_crewSkillsLoaded g_547084         // 0x547084  crew skills initialised (.bss, used only here): the object defined on line 8 (fableL18: the extern of this name was a name no object defines, an undefined of the exact-array link)
//
// The colour/value floats of the three crew-count bars m_724[] (+0xe0..+0xec).
struct SBarracksCountBar { char _pad_0[0xe0]; float r, g, b, value; };
#define PB_BAR(k) ((SBarracksCountBar*)m_724[k])

// The crew messages of Action: log entry, flag reset and career message.
__forceinline void BarracksCrewMessage(bool* flag, int msg, long date, long time, char* s)   // FITTED: __forceinline (the original has the four bodies inline; /Ob1 declined `inline`); the text last, so the caller fetches it before the date/time copies (as in the original)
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
        if (g_Crew[i].id != -1)
            n++;
    return n;
}
inline int BarracksCountValid(int cat)
{
    int n = 0;
    int last = g_CrewRanges[cat].last - 1;
    for (int i = g_CrewRanges[cat].first; i <= last; i++)
        if (g_Crew[i].id != -1 && g_Crew[i].kind != 2)
            n++;
    return n;
}
// The selected crew member's details (end of Action).
inline void BarracksShowSel(CPageBarracks* pg, int idx, bool officer)
{
    pg->ResetCrewView(false);
    CCrewPool* p = &g_CrewPools[g_CrewPoolSel]; SCrewRec* c = &g_Crew[idx];   // twelfth pass: the original forms &g_Crew[idx] before the tests in every caller block (Action at the original size)
    if (officer) {
        if (pg->m_744 == -1) {      // fableX12 / fableS11: the pool test negated with the crew arm first (Action at sh3.exe's 7488 bytes)
            if (pg->m_133c != -1) pg->ShowCrewDetails(c, PB_OFFICER_FACE_FRAME(pg->m_91c[pg->m_133c]), true, false);   // SH3A-48
        } else
            pg->ShowCrewDetails(&p->e[pg->m_744], pg->m_89c[pg->m_744], true, false);
    } else if (pg->m_748 != -1 || pg->m_74c != -1)
        pg->ShowCrewDetails(&p->e[idx], -1, false, false);
    else if (pg->m_1340 != -1 || pg->m_1344 != -1)
        pg->ShowCrewDetails(c, -1, false, true);
}

// MenuPage::Action override, every frame (dt in seconds): the page's date line; first-time
// skill levels; in a mission (game page active, time running): keeps category 2 at its quota,
// runs the damage / repair update (UpdateCrew), posts the "destroyed" log entries of equipment
// and frees the crews of destroyed guns, applies the morale effect of new casualties
// (TrainAll when the counters m_28 / m_2c or the two running totals changed), swaps the engine
// room crews to match the surface / submerged state (SwapWatch), clears the gun crews while
// they cannot man the guns, runs the surface / dive transfers and the periodic tick
// (UpdateWatch with m_3f8), and publishes the deck gun / flak manned flags to the boat
// (UpdateComponentFlags).  In port it drives the qualification view's highlights.  The
// selection details (ShowCrewDetails) and ApplySkills come last.
// STUB: SH3 0x0043a2d0 (logic audited, 5413 -> 3532 bytes (medal checks read m_medalsInPatrol; date/time copied before the item log entry): register allocation and scheduling only; BarracksCrewMessage must be inlined, hence __forceinline; the skill updates spell out g_pGame->m_sim->m_career (CareerB() makes cl evaluate the m_30 address before the GetSkill call, the original reloads it after); the frame is the original's since buf is char[20] (eighth pass); the four inline crew messages match (ninth pass: their flag reset and message are inside the IsCrewSlotFilled test, the text is the helper's last argument); twelfth pass: the original size (MenuStr, g_CrewData.modes[mode] indexed, the BarracksShowSel record pointer, per-count captain terms); left: 1 / -1 cached in ebx / ebp where the original has the reverse, the count sums in edi (original eax), scheduling; pb18: CareerUnitB() written at each use in the SwapWatch test (the original reloads the unit after the test), which puts everything up to the officer BarracksShowSel copies at the original offsets: those copies were then 16 bytes over (7504 of 7488; the twelfth pass size match cancelled the 16 short SwapWatch block); fableX12 / fableS11: the officer arm of BarracksShowSel tests `m_744 == -1' first: sh3.exe's 7488 bytes, 1050 differing; left in the medal loop 0x19a0: sh3.exe has the career walk in ecx, the counter in edi and 3 in ebx with an unfused load of m_medalsInPatrol[i] in each arm (one colourer order))
void CPageBarracks::Action(float dt)
{ PB_Late2();
    int i, j;
    int a[12];
    int b[12];
    int counts[12];
    long date = 0;
    long time = 0;
    char* month = MenuStr(g_startMonth + 0x2b2);
    sprintf((char*)this + 0x3a0, "%s %d, %d", month, g_startDay, g_startYear);
    if (g_crewSkillsLoaded == 0) {
        g_crewSkillsLoaded = 1;
        for (i = 0; i < 12; i++) {
            g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
            m_1300[i]->m_value = CareerB()->m_74[i];
        }
    }
    if (m_1f9 && (g_gameMode == 6 || g_gameMode == 7)) {
        RefreshPage();
        i = 0;
        while (i < 44)
            CareerB()->m_onBoard[i++] = -1;
        for (i = 0; i < 44; i++)
            for (int c = 0; c < 11; c++)
                for (j = 0; j < m_32d8[c][15]; j++)
                    if (m_32d8[c][j] == i)
                        CareerB()->m_onBoard[i] = i;
        if (g_CampaignMode == 3)
            CareerB()->m_onBoard[20] = 15;
        char* ms = (char*)g_pGame->m_sim->m_7ec;
        CountCrewGrades((int*)(ms + 0x6c), (int*)(ms + 0x70), (int*)(ms + 0x74));
        if (CareerB()->m_1da484) {
            ShowOfficerButtons(true);
            FillSailors();
            g_547080 = !CareerB()->m_1da484;
        } else {
            ShowOfficerButtons(false);
            if (!m_2658 && m_380 >= 0 && m_380 < m_20e0) {
                m_2108[14]->MoveTo(m_1734[0][14], m_1a34[0][14], 16.0f, 40.0f, 0.0f);
                m_2108[14]->m_state = 0;
            }
            DistributeSailors();
            g_547080 = !CareerB()->m_1da484;
        }
        m_3f8 = 0;
        m_1f9 = false;
    }
    if (CareerB()->m_1fea58 >= 0x4e || g_gameMode == 3)
        return;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        dt *= GetTimeCompr((E_TimeCompr)0x12);
        if (!IsTimeStopped()) {
            m_2104 += dt;
            if (m_state == 1 && CountUsed(2) != g_CrewQuota[g_CampaignMode].cat[2].count) {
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
                g_pGame->m_sim->m_career->m_30[2] = GetSkill(2, &g_pGame->m_sim->m_career->m_74[2]);
                m_1300[2]->m_value = CareerB()->m_74[2];
            }
        }
        if (m_2104 > 1.0f || m_state == 1) {
            if (!IsTimeStopped()) {
                FillSecondOfficer();
                if (PB_AT(float, 0x2c34) >= 0.25f && PB_AT(float, 0x2c34) <= 0.0f)
                    PB_AT(float, 0x2c34) += dt * 0.6666666865348816f;
                else
                    PB_AT(float, 0x2c34) += dt * 2.5f;
                if (PB_AT(float, 0x2c34) > 1.0f)
                    PB_AT(float, 0x2c34) = -1.0f;
                PB_AT(MenuStatBmpArray*, 0x2c30)->m_angle = ((float)fabs(PB_AT(float, 0x2c34)) * 50.0f + 270.0f) * 0.01745329238474369f;
                i = 0;
                while (i < 44)
                    CareerB()->m_1da452[i++] = false;
                if (m_2104 > 1.0f) {
                    while (m_2104 > 1.0f) {
                        UpdateCrew(1.01f);
                        m_2104 -= 1.0f;
                    }
                } else
                    UpdateCrew(dt);
                if (g_541c6c == -1) {
                    PB_AT(MenuItem*, 0x2c30)->m_state = 0;
                    PB_AT(MenuItem*, 0x2884)->m_state = 0;
                }
                GetDateTimeFromSystemTime(SimTime(), &date, &time);
                for (i = 0; i < 44; i++) {
                    if (CareerB()->m_onBoard[i] == -1 || CareerB()->m_1da452[i])
                        continue;
                    SetItemColor(i, true, 1.0f);
                    g_5fd860[i] = 1.0f;
                    if (!m_3270[i]) {
                        char* fmt = MenuStr(0x27a);
                        STAB_DO(StabFmtCut(m_35dc, sizeof(m_35dc), fmt, "s", StabSLen(MenuStr(i + 0x1c3)), MenuStr(i + 0x1c3))) STAB_ORIG(sprintf(m_35dc, fmt, MenuStr(i + 0x1c3))) long t = time; long d = date;  // FITTED: date/time copied before the log entry (TU map); UI-12
                        if (CareerInfo()->IsCrewSlotFilled(0))
                            PatrolLog()->AddEntry((CLogEntry*)new CLogText(m_35dc, 0, 0, d, t, 0));
                        m_3270[i] = true;
                    }
                    switch (i) {
                    case 24:
                        if (!CareerB()->m_1da47e) {
                            for (j = g_CrewRanges[9].first; j < g_CrewRanges[9].last; j++)
                                RefreshCrewIfDue(j);
                            RefreshCategory(9);
                            CareerB()->m_1da47e = true;
                        }
                        break;
                    case 26:
                        if (!CareerB()->m_1da481[0]) {
                            if (CareerB()->m_boatType == 8) {
                                for (j = g_CrewRanges[10].first; j < g_CrewRanges[10].first + 2; j++)
                                    RefreshCrewIfDue(j);
                            } else
                                RefreshCrewIfDue(g_CrewRanges[10].first);
                            RefreshCategory(10);
                            CareerB()->m_1da481[0] = true;
                        }
                        break;
                    case 27:
                        if (!CareerB()->m_1da481[1]) {
                            int bt = CareerB()->m_boatType;
                            if (bt == 8) {
                                for (j = g_CrewRanges[10].first + 2; j < g_CrewRanges[10].first + 4; j++)
                                    RefreshCrewIfDue(j);
                            } else if (bt == 9 && g_CampaignMode == 2 && g_subVersion == 0) {
                                for (j = g_CrewRanges[10].first + 1; j < g_CrewRanges[10].first + 3; j++)
                                    RefreshCrewIfDue(j);
                            } else
                                RefreshCrewIfDue(g_CrewRanges[10].first + 1);
                            RefreshCategory(10);
                            CareerB()->m_1da481[1] = true;
                        }
                        break;
                    case 28:
                        if (!CareerB()->m_1da481[2]) {
                            if (CareerB()->m_boatType == 8) {
                                for (j = g_CrewRanges[10].first + 4; j < g_CrewRanges[10].first + 6; j++)
                                    RefreshCrewIfDue(j);
                            } else {
                                for (j = g_CrewRanges[10].first + 2; j < g_CrewRanges[10].last; j++)
                                    RefreshCrewIfDue(j);
                            }
                            RefreshCategory(10);
                            CareerB()->m_1da481[2] = true;
                        }
                        break;
                    }
                }
            }
            for (i = 0; i < 11; i++)
                if (CareerB()->m_1da447[i]) {
                    for (j = 0; j < 3; j++)
                        (&m_2c38)[j]->m_state = 1;
                    ShowCategoryInfo(i, true);
                }
            bool over = ((bool (*)())IsCampaignOver)();
            if (!IsTimeStopped()) {
                int n;
                switch (PB_CAREER(int, 0x1feab8)) {
                case 1:
                    n = *(int*)((char*)g_pGame->m_sim->m_7ec + 0x2814);
                    break;
                case 2:
                    n = *(int*)((char*)g_pGame->m_sim->m_7ec + 0x2810);
                    break;
                default:
                    n = 0;
                    break;
                }
                int v;
                CareerB()->GetValue1feaa0(&v);
                if (m_30 != m_28 || m_34 != m_2c || n != m_2620 || m_2624 != v) {
                    TrainAll(n, v);
                    if (m_34 < m_2c || PB_AT(bool, 0x3708) && m_2c)
                        BarracksCrewMessage(&PB_AT(bool, 0x3708), 6, date, time, MenuStr(0x24f));
                    if (m_30 < m_28 || PB_AT(bool, 0x3709) && m_28)
                        BarracksCrewMessage(&PB_AT(bool, 0x3709), 7, date, time, MenuStr(0x24e));
                    m_30 = m_28;
                    m_34 = m_2c;
                    m_2620 = n;
                    m_2624 = v;
                    if (g_pGame->m_sim->m_828 == m_378)   // operand order: the original loads m_378 first, above the m_30.. stores (twelfth pass)
                        for (i = 0; i < 12; i++) {
                            g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
                            m_1300[i]->m_value = CareerB()->m_74[i];
                        }
                }
                if (PB_AT(bool, 0x3708) && m_2c)
                    BarracksCrewMessage(&PB_AT(bool, 0x3708), 6, date, time, MenuStr(0x24f));
                if (PB_AT(bool, 0x3709) && m_28)
                    BarracksCrewMessage(&PB_AT(bool, 0x3709), 7, date, time, MenuStr(0x24e));
                if (CareerUnitB()) {
                    // CareerUnitB() at each use, no pointer local: sh3.exe reloads the unit after the test (TU map, eighteenth pass)
                    SwapWatch(*(char**)(*(char**)((char*)CareerUnitB() + 0x320) + 4) == (char*)CareerUnitB() + 0x300);
                }
            }
            for (i = 0; i < 11; i++) {
                if (CareerB()->m_1da447[i]) {
                    m_261c = i;
                    m_20ac[i]->m_checked = true;
                    m_20ac[i]->m_focusable = 3;
                } else
                    m_20ac[i]->m_focusable = 1;
            }
            m_20ac[11]->m_focusable = m_20ac[11]->m_checked ? 3 : 1;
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
                { int n = BarracksCountValid(9); int v = 0; if (g_Crew[0].id != -1 && g_Crew[0].kind != 2) v = 1; counts[9] = n + v; }
                { int n = BarracksCountValid(10); int v = 0; if (g_Crew[0].id != -1 && g_Crew[0].kind != 2) v = 1; counts[10] = n + v; }   // FITTED (twelfth pass): the captain term is evaluated after each count loop, as in the original
                Rebalance2(b, counts, a);
                Rebalance3(b, counts, a, false);
                for (i = 9; i < 11; i++) {
                    RefreshCategory(i);
                    g_pGame->m_sim->m_career->m_30[i] = GetSkill(i, &g_pGame->m_sim->m_career->m_74[i]);
                    m_1300[i]->m_value = CareerB()->m_74[i];
                }
            }
            if (m_3f8 == 1)
                UpdateWatch(1, false);
            else if (m_3f8 == 2) {
                if (over)
                    UpdateWatch(2, over);
            } else
                UpdateWatch(m_3f8, over);
            if (!CareerB()->m_1da484 && (g_541c6c == 0 || g_541c6c == 9 || g_541c6c == 10))
                g_541c6c = -1;
            if (m_1404[0]->m_state == 1) {
                int n9 = 0;
                if (g_CampaignMode != 0 && g_CampaignMode != 3)
                    n9 = BarracksCountValid(9);
                if (n9 + BarracksCountValid(10) == 0 && BarracksCountValid(0) == 0 && !m_158) {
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
                        m_308 = true;
                    g_pGame->m_sim->m_career->m_30[0] = GetSkill(0, &g_pGame->m_sim->m_career->m_74[0]);
                    m_1300[0]->m_value = CareerB()->m_74[0];
                }
            }
            m_2104 = 0;
            }
        }
        g_pGame->LoadAllSlotModels();
        if (!IsTimeStopped()) {
            UpdateComponentFlags(9);
            UpdateComponentFlags(10);
        }
    } else {
        PB_AT(int, 0x288c) = 0;
        int mode = g_CampaignMode;
        if (mode >= 0 && mode < 4)
            sprintf((char*)this + 0xf50, "%s\n`T150`%d/%d\n`C0x00000000`%s\n`T150`%d/%d\n`C0x00000000`%s\n`T150`%d/%d\n`C0x00000000`",
                    MenuStr(0x52), g_5fcdfc, g_CrewData.modes[mode].m_nrMaxOff,
                    MenuStr(0x53), g_5fce00, g_CrewData.modes[mode].m_nrMaxPO,
                    MenuStr(0x54), g_5fce04, g_CrewData.modes[mode].m_nrMaxSeamen);
        // (the original indexes g_CrewData.modes[mode] at each use: no mode pointer)
        PB_BAR(0)->r = g_5fcdfc < g_CrewData.modes[mode].m_nrMinOff ? 1.0f : 0.30588236451148987f;
        PB_BAR(0)->g = g_5fcdfc < g_CrewData.modes[mode].m_nrMinOff ? 0.0f : 0.6901960968971252f;
        PB_BAR(0)->b = g_5fcdfc < g_CrewData.modes[mode].m_nrMinOff ? 0.0f : 0.45098039507865906f;
        PB_BAR(0)->value = (float)g_5fcdfc / g_CrewData.modes[mode].m_nrMaxOff;
        PB_BAR(1)->value = (float)g_5fce00 / g_CrewData.modes[mode].m_nrMaxPO;
        PB_BAR(1)->r = g_5fce00 < g_CrewData.modes[mode].m_nrMinPO ? 1.0f : 0.30588236451148987f;
        PB_BAR(1)->g = g_5fce00 < g_CrewData.modes[mode].m_nrMinPO ? 0.0f : 0.6901960968971252f;
        PB_BAR(1)->b = g_5fce00 < g_CrewData.modes[mode].m_nrMinPO ? 0.0f : 0.45098039507865906f;
        PB_BAR(2)->value = (float)g_5fce04 / g_CrewData.modes[mode].m_nrMaxSeamen;
        PB_BAR(2)->r = g_5fce04 < g_CrewData.modes[mode].m_nrMinSeamen ? 1.0f : 0.30588236451148987f;
        PB_BAR(2)->g = g_5fce04 < g_CrewData.modes[mode].m_nrMinSeamen ? 0.0f : 0.6901960968971252f;
        PB_BAR(2)->b = g_5fce04 < g_CrewData.modes[mode].m_nrMinSeamen ? 0.0f : 0.45098039507865906f;
        STAB_DO(StabFmtCut(m_314, sizeof(m_314), MenuStr(0x56), "f", 0, (double)g_5f5fac)) STAB_ORIG(sprintf((char*)this + 0x314, MenuStr(0x56), g_5f5fac))   // UI-12
    }
    if (m_state != 1)
        return;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        char buf[20];                                   // 20: the original frame (counts[] at +0x8c)
        sprintf(buf, "%d %%", (int)(g_lastHull / CareerB()->m_hull * 100.0f));
        STAB_DO(StabFmtCut(m_2790, sizeof(m_2790), MenuStr(0x24d), "s", StabSLen(buf), buf)) STAB_ORIG(sprintf((char*)this + 0x2790, MenuStr(0x24d), buf))   // UI-12
        bool sort = CareerB()->m_1da484 && m_1404[0]->m_state == 1;
        if (sort != s_547088)
            SetSortMode(sort);
    } else if (CareerB()->m_1fea64) {
        for (i = 0; i < 3; i++) {
            if (m_1354 == i) {
                PB_AT(MenuCheckBox*, 0x13e8 + i * 4)->m_checked = true;
                PB_AT(MenuCheckBox*, 0x13e8 + i * 4)->m_focusable = 3;
            } else
                PB_AT(MenuCheckBox*, 0x13e8 + i * 4)->m_focusable = 1;
        }
        for (i = 0; i < 7; i++) {
            if (m_3d4 == i) {
                if (CareerB()->m_medalsInPatrol[i] != 0) {
                    ((MenuCheckBox*)m_1248[i])->m_checked = true;
                    m_1248[i]->m_focusable = 3;
                }
            } else if (CareerB()->m_medalsInPatrol[i] == 0)
                m_1248[i]->m_focusable = 0;
            else
                m_1248[i]->m_focusable = 1;
        }
        for (i = 0; i < 9; i++) {
            if (m_3d8 == i) {
                ((MenuCheckBox*)m_ad4[i])->m_checked = true;
                m_ad4[i]->m_focusable = 3;
            } else if (m_3d8 == -1 && !CareerB()->m_1feb00)
                m_ad4[i]->m_focusable = 0;
            else
                m_ad4[i]->m_focusable = 1;
        }
    } else {
        int n[3];
        n[0] = g_CrewPools[g_CrewPoolSel].m_0;
        n[1] = g_CrewPools[g_CrewPoolSel].nA;
        n[2] = g_CrewPools[g_CrewPoolSel].nB;
        ShowPoolRange(n[m_1350], m_1330[m_1350], m_1350);
        s_547088 = true;
        g_crewSkillsLoaded = 0;
        for (i = 0; i < 3; i++) {
            if (m_1350 == i) {
                PB_AT(MenuCheckBox*, 0x13dc + i * 4)->m_checked = true;
                PB_AT(MenuCheckBox*, 0x13dc + i * 4)->m_focusable = 3;
            } else
                PB_AT(MenuCheckBox*, 0x13dc + i * 4)->m_focusable = 1;
        }
    }
    if (m_744 != -1 || m_133c != -1)
        BarracksShowSel(this, m_133c, true);
    else if (m_748 != -1)
        BarracksShowSel(this, m_1330[1] + m_748 + 0x20, false);
    else if (m_1340 != -1)
        BarracksShowSel(this, m_1340 + 0xd, false);
    else if (m_74c != -1)
        BarracksShowSel(this, m_1330[2] + m_74c + 0x3e, false);
    else if (m_1344 != -1)
        BarracksShowSel(this, m_1344 + 0xd, false);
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
{ PB_Late2();
    int i;
    int n = g_CrewPools[g_CrewPoolSel].m_0;
    int row = 0;
    int col = 0;
    m_1348 = 5;
    m_134c = 12;
    m_3d8 = -1;
    m_3d4 = -1;
    m_1f9 = false;
    m_1f8 = false;
    m_5dc = FindByID(0x67000011, NULL, false);
    PB_AT(MenuItem*, 0x265c) = FindByID(0x67000024, NULL, false);
    PB_AT(MenuItem*, 0x39c) = FindByID(0x67000021, NULL, false);
    PB_AT(char, 0x3a0) = 0;
    PB_AT(MenuItem*, 0x39c)->m_text = (char*)this + 0x3a0;
    m_5ec[3] = FindByID(0x67000022, NULL, false);
    m_5ec[4] = FindByID(0x67000023, NULL, false);
    m_5ec[5] = FindByID(0x67000025, NULL, false);
    m_5ec[6] = FindByID(0x67000026, NULL, false);
    PB_AT(MenuItem*, 0x3ec) = FindByID(0x6700002d, NULL, false);
    m_5ec[7] = FindByID(0x6700002a, NULL, false);
    m_5ec[8] = FindByID(0x6700002b, NULL, false);
    m_5ec[9] = FindByID(0x6700002c, NULL, false);
    PB_AT(MenuItem*, 0x3dc) = FindByID(0x67000027, NULL, false);
    PB_AT(MenuItem*, 0x3e0) = FindByID(0x67000028, NULL, false);
    PB_AT(MenuItem*, 0x3e4) = FindByID(0x67000029, NULL, false);
    PB_AT(MenuItem*, 0x3e8) = FindByID(0x67000130, NULL, false);
    PB_AT(MenuItem*, 0x3f0) = FindByID(0x67000131, NULL, false);
    PB_AT(MenuItem*, 0x3f4) = FindByID(0x67000130, NULL, false);
    for (i = 0; i < 3; i++)
        m_724[i] = FindByID(0x67000900 + i, NULL, false);
    m_754[0] = 165.0f;
    m_754[1] = 165.0f;
    m_754[2] = 165.0f;
    m_7d4[0] = 220.0f;
    m_7d4[1] = 175.0f;
    m_7d4[2] = 130.0f;
    for (i = 3; i < 32; i++) {
        m_754[i] = -1.0f;
        m_7d4[i] = -1.0f;
    }
    for (i = 0; i < 3; i++) {
        m_5e0[i] = FindByID(0x6700b001 + i, NULL, false);
        m_5e0[i]->m_state = 0;
        m_bc8[i][0] = 0;
        m_5e0[i]->m_text = m_bc8[i];
        m_5ec[i] = FindByID(0x6700b004 + i, NULL, false);
        m_5ec[i]->m_state = 0;
    }
    for (i = 0; i < 9; i++) {
        PB_AT(MenuItem*, 0x1208 + i * 4) = FindByID(0x27066001 + i, NULL, false);
        PB_AT(MenuItem*, 0x1208 + i * 4)->m_state = 0;
        PB_AT(MenuItem*, 0x1208 + i * 4)->MoveTo((int)((unsigned)i % 3 * 16) + m_754[(unsigned)i / 3] + 214.0f,
                                                 m_7d4[(unsigned)i / 3] - 5.0f, 16.0f, 16.0f, 0.0f);
    }
    PB_AT(MenuItem*, 0x2618) = FindByID(0x27800001, NULL, false);
    for (i = 0; i < 32; i++) {
        int left, right, up, down;
        m_614[i] = (MenuStatBmpArray*)FindByID(0x24050002 + i, NULL, false);
        m_614[i]->m_current = i < n ? 0 : -1;
        m_614[i]->m_state = 0;
        m_614[i]->m_wheel = true;
        left = col == 0 ? 0 : 0x2404ffff + i;
        right = col == 1 ? 0 : 0x24050005 + i;
        up = row == 0 ? 0x24050004 + i : 0x24050001 + i;
        down = row == 2 ? 0x24050000 + i : 0x24050003 + i;
        m_614[i]->SetNavigation(left, right, up, down);
        row++;
        if (row == 3 || row == 6 || row == 9 || row == 12 || row == 15)
            col++;
    }
    for (i = 0; i < 12; i++) {
        m_694[i] = (MenuStatBmpArray*)FindByID(0x27100001 + i, NULL, false);
        m_614[i]->m_state = 0;
        m_694[i]->m_current = 1;
        m_694[i]->m_state = 0;
        m_9dc[i] = (MenuStatBmpArray*)FindByID(0x27400001 + i, NULL, false);
        m_9dc[i]->m_current = 1;
        m_9dc[i]->m_state = 0;
        m_a0c[i] = (MenuStatBmpArray*)FindByID(0x67001001 + i, NULL, false);
        m_a0c[i]->m_current = 1;
        m_a0c[i]->m_state = 0;
        m_a0c[i]->MoveTo(m_754[i] + 32.0f, m_7d4[i] - 8.0f, 12.0f, 32.0f, 0.0f);
        m_95c[i] = (MenuStatBmpArray*)FindByID(0x27300001 + i, NULL, false);
        m_95c[i]->m_wheel = true;
        m_694[12 + i] = (MenuStatBmpArray*)FindByID(0x67000066 + i, NULL, false);
        m_694[24 + i] = (MenuStatBmpArray*)FindByID(0x67000096 + i, NULL, false);
        m_694[i]->MoveTo(m_754[i] + 32.0f, m_7d4[i] - 8.0f, 12.0f, 32.0f, 0.0f);
        m_9dc[i]->MoveTo(m_754[i] + 214.0f, m_7d4[i] - 5.0f, 15.0f, 16.0f, 0.0f);
        m_95c[i]->MoveTo(m_754[i] + 10.0f, m_7d4[i], 16.0f, 40.0f, 0.0f);
        m_694[12 + i]->MoveTo(m_754[i] - 17.0f, m_7d4[i], 8.0f, 39.0f, 0.0f);
        m_694[24 + i]->MoveTo(m_754[i] - 11.0f, m_7d4[i], 8.0f, 39.0f, 0.0f);
        m_694[12 + i]->m_state = 0;
        m_694[24 + i]->m_state = 0;
    }
    m_750 = (n - 3) / 3 + 1;
    m_730 = (MenuSlider*)FindByID(0x67000006, NULL, false);
    m_730->m_focusable = 0;
    PB_AT(int, 0x740) = m_750;
    m_734 = (MenuSlider*)FindByID(0x67000004, NULL, false);
    m_738 = (MenuSlider*)FindByID(0x67000005, NULL, false);
    PB_AT(MenuItem*, 0x73c) = FindByID(0x67000416, NULL, false);
    PB_AT(MenuItem*, 0x73c)->m_state = 0;
    m_730->m_state = 1;
    m_734->m_state = 1;
    m_738->m_state = 1;
    for (i = 0; i < 3; i++) {
        PB_AT(MenuRadio*, 0x13dc + i * 4) = (MenuRadio*)FindByID(0x67000001 + i, NULL, false);
        PB_AT(MenuRadio*, 0x13dc + i * 4)->m_13c = 0;
    }
    PB_AT(MenuRadio*, 0x13dc)->Check();
    LinkMenuItemsV(3, true, PB_AT(MenuItem*, 0x13dc), PB_AT(MenuItem*, 0x13e0), PB_AT(MenuItem*, 0x13e4));
    PB_AT(MenuStatBmpArray*, 0x13f4) = (MenuStatBmpArray*)FindByID(0x27050001, NULL, false);
    PB_AT(MenuStatBmpArray*, 0x13f4)->m_current = 0;
    PB_AT(MenuStatBmpArray*, 0x13f4)->m_state = 1;
    for (i = 0; i < 3; i++) {
        PB_AT(MenuRadio*, 0x13e8 + i * 4) = (MenuRadio*)FindByID(0x67000541 + i, NULL, false);
        PB_AT(MenuRadio*, 0x13e8 + i * 4)->m_13c = 0;
    }
    PB_AT(MenuRadio*, 0x13e8)->Check();
    LinkMenuItemsV(3, true, PB_AT(MenuItem*, 0x13e8), PB_AT(MenuItem*, 0x13ec), PB_AT(MenuItem*, 0x13f0));
    m_10e4[0] = FindByID(0x6700001d, NULL, false);
    PB_AT(char, 0x314) = 0;
    m_10e4[1] = FindByID(0x6700001e, NULL, false);
    m_10e4[1]->m_text = (char*)this + 0x314;
    m_10e4[1]->MoveTo(350.0f, 68.0f, 75.0f, 62.0f, 0.0f);
    m_10e4[2] = FindByID(0x6700001b, NULL, false);
    ((MenuButton*)m_10e4[2])->m_stateFrame2[0] = 2;
    ((MenuButton*)m_10e4[2])->m_stateFrame2[1] = 2;
    ((MenuButton*)m_10e4[2])->m_stateFrame2[2] = 2;
    ((MenuButton*)m_10e4[2])->m_stateFrame2[3] = 2;
    m_10e4[2]->m_state = 0;
    m_af8 = FindByID(0x6700000f, NULL, false);
    PB_AT(char, 0xb00) = 0;
    m_af8->m_text = (char*)this + 0xb00;
    m_f4c = FindByID(0x67000010, NULL, false);
    m_f4c->m_text = (char*)this + 0xf50;
    m_f4c->MoveTo(156.0f, 670.0f, 200.0f, 140.0f, 0.0f);
    PB_AT(char, 0xf50) = 0;
    PB_AT(MenuItem*, 0xafc) = FindByID(0x6700001c, NULL, false);
    PB_AT(MenuItem*, 0xafc)->m_state = 0;
    PB_AT(MenuItem*, 0x2c30) = FindByID(0x67000325, NULL, false);
    PB_AT(MenuItem*, 0x284c) = FindByID(0x67000326, NULL, false);
    PB_AT(MenuItem*, 0x2884) = FindByID(0x67000328, NULL, false);
    PB_AT(MenuItem*, 0x2884)->m_text = m_2850;
    m_2850[0] = 0;
    PB_AT(MenuItem*, 0x2888) = FindByID(0x67000329, NULL, false);
    for (i = 0; i < 5; i++) {
        PB_AT(MenuItem*, 0x10f0 + i * 4) = FindByID(0x67000007 + i, NULL, false);
        PB_AT(MenuItem*, 0x10f0 + i * 4)->m_state = 0;
    }
    PB_AT(MenuItem*, 0x1104) = FindByID(0x6700aaaf, NULL, false);
    PB_AT(MenuItem*, 0x1104)->m_state = 0;
    for (i = 0; i < 3; i++) {
        PB_AT(MenuItem*, 0x1108 + i * 4) = FindByID(0x6700000c + i, NULL, false);
        PB_AT(MenuStatBmpArray*, 0x1114 + i * 4) = (MenuStatBmpArray*)FindByID(0x27060001 + i, NULL, false);
        PB_AT(MenuStatBmpArray*, 0x1114 + i * 4)->m_current = i;
        PB_AT(MenuStatBmpArray*, 0x1114 + i * 4)->m_state = 0;
        PB_AT(MenuItem*, 0x13f8 + i * 4) = FindByID(0x67000042 + i, NULL, false);
    }
    m_13fc->m_state = 0;
    PB_AT(MenuItem*, 0x390) = FindByID(0x67000888, NULL, false);
    PB_AT(MenuItem*, 0x390)->m_state = 0;
    PB_AT(MenuItem*, 0x394) = FindByID(0x67000889, NULL, false);
    PB_AT(MenuItem*, 0x394)->m_state = 0;
    PB_AT(MenuItem*, 0x398) = FindByID(0x67000890, NULL, false);
    PB_AT(MenuItem*, 0x398)->m_state = 0;
    for (i = 0; i < 9; i++) {
        m_1120[i] = (MenuControl*)FindByID(0x67000012 + i, NULL, false);
        PB_AT(float, 0x854 + i * 4) = m_1120[i]->m_x;
        PB_AT(float, 0x878 + i * 4) = m_1120[i]->m_y;
        m_1120[i]->m_state = 0;
    }
    for (i = 0; i < 7; i++) {
        m_122c[i] = (MenuStatBmpArray*)FindByID(0x67000612 + i, NULL, false);
        m_122c[i]->m_state = 0;
        m_1264[i] = FindByID(0x6700061b + i, NULL, false);
        m_1264[i]->m_state = 0;
        m_1264[i]->m_text = m_1280[i];
        m_1280[i][0] = 0;
        m_12c8[i] = m_122c[i]->m_x;
        m_12e4[i] = m_122c[i]->m_y;
        m_1248[i] = (MenuControl*)FindByID(0x67001613 + i, NULL, false);
        m_1248[i]->m_state = 0;
        ((MenuRadio*)m_1248[i])->m_13c = 0;
    }
    LinkMenuItemsV(7, true, m_1248[0], m_1248[1], m_1248[2], m_1248[3], m_1248[4], m_1248[5], m_1248[6]);
    m_a44 = (MenuStatBmpArray*)FindByID(0x67000640, NULL, false);
    m_a44->m_state = 0;
    m_a48 = FindByID(0x67000641, NULL, false);
    m_a48->m_state = 0;
    m_a48->m_text = m_a4c;
    m_a4c[0] = 0;
    m_a58 = m_a44->m_x;
    m_a5c = m_a44->m_y;
    m_a60 = m_a44->m_w;
    m_a64 = m_a44->m_h;
    for (i = 0; i < 9; i++) {
        m_a68[i] = (MenuStatBmpArray*)FindByID(0x67000642 + i, NULL, false);
        m_a68[i]->m_state = 0;
        m_a8c[i] = m_a68[i]->m_x;
        m_ab0[i] = m_a68[i]->m_y;
        m_ad4[i] = (MenuControl*)FindByID(0x67001642 + i, NULL, false);
        m_ad4[i]->m_state = 0;
        ((MenuRadio*)m_ad4[i])->m_13c = 0;
    }
    LinkMenuItemsV(9, true, m_ad4[0], m_ad4[1], m_ad4[2], m_ad4[3], m_ad4[4], m_ad4[5], m_ad4[6], m_ad4[7], m_ad4[8]);
    PB_AT(MenuItem*, 0x114c) = FindByID(0x67000031, NULL, false);
    PB_AT(MenuItem*, 0x114c)->m_state = 0;
    PB_AT(MenuItem*, 0x1150) = FindByID(0x67000032, NULL, false);
    PB_AT(MenuItem*, 0x1150)->m_state = 0;
    PB_AT(MenuItem*, 0x1144) = FindByID(0x67000030, NULL, false);
    PB_AT(MenuItem*, 0x1144)->m_state = 0;
    PB_AT(MenuItem*, 0x1148) = FindByID(0x6700001f, NULL, false);
    PB_AT(MenuItem*, 0x1158) = FindByID(0x67000034, NULL, false);
    PB_AT(MenuItem*, 0x1158)->m_state = 0;
    PB_AT(MenuItem*, 0x115c) = FindByID(0x67000630, NULL, false);
    PB_AT(MenuItem*, 0x115c)->m_state = 0;
    PB_AT(MenuItem*, 0x1154) = FindByID(0x67000033, NULL, false);
    PB_AT(MenuItem*, 0x1154)->m_state = 0;
    m_74c = -1;
    m_748 = -1;
    m_744 = -1;
    m_1160 = (MenuControl*)FindByID(0x27070001, NULL, false);
    ((MenuStatBmpArray*)m_1160)->m_current = 0;
    m_1160->m_state = 0;
    PB_AT(MenuStatBmpArray*, 0x1164) = (MenuStatBmpArray*)FindByID(0x27080001, NULL, false);
    PB_AT(MenuStatBmpArray*, 0x1164)->m_current = 0;
    PB_AT(MenuStatBmpArray*, 0x1164)->m_state = 0;
    PB_AT(MenuStatBmpArray*, 0xa3c) = (MenuStatBmpArray*)FindByID(0x27500001, NULL, false);
    PB_AT(MenuStatBmpArray*, 0xa3c)->m_current = 0;
    PB_AT(MenuStatBmpArray*, 0xa3c)->m_state = 0;
    PB_AT(MenuStatBmpArray*, 0xa40) = (MenuStatBmpArray*)FindByID(0x27550001, NULL, false);
    PB_AT(MenuStatBmpArray*, 0xa40)->m_current = 0;
    PB_AT(MenuStatBmpArray*, 0xa40)->m_state = 0;
    PB_AT(MenuItem*, 0x1168) = FindByID(0x67000073, NULL, false);
    PB_AT(MenuItem*, 0x1168)->m_state = 0;
    PB_AT(MenuItem*, 0x116c) = FindByID(0x670000a3, NULL, false);
    PB_AT(MenuItem*, 0x116c)->m_state = 0;
    for (i = 0; i < 13; i++) {
        m_1358[i] = (MenuStatBmpArray*)FindByID(0x26550001 + i, NULL, false);
        m_1358[i]->m_current = -1;
        m_1358[i]->m_state = 0;
        m_138c[i] = FindByID(0x67000110 + i, NULL, false);
    }
    for (i = 0; i < 108; i++) {
        m_2468[i] = (MenuStatBmpArray*)FindByID(0x27600001 + i, NULL, false);
        m_2468[i]->m_current = -1;
        m_2468[i]->m_state = 0;
        m_2108[i] = (MenuStatBmpArray*)FindByID(0x27700001 + i, NULL, false);
        m_2108[i]->m_state = 0;
        m_22b8[i] = (MenuStatBmpArray*)FindByID(0x67000210 + i, NULL, false);
    }
    m_388 = FindByID(0x27a90001, NULL, false);
    PB_AT(MenuItem*, 0x38c) = FindByID(0x67000020, NULL, false);
    PB_AT(MenuItem*, 0x38c)->m_state = 0;
    for (i = 0; i < 3; i++) {
        (&m_2c38)[i] = (MenuScrollText*)FindByID(0x67000389 + i, NULL, false);
        (&m_2c38)[i]->m_state = 0;
        (&m_2c38)[i]->m_text = m_2c44 + i * 512;
        m_2c44[i * 512] = 0;
        (&m_2c38)[i]->m_124 = true;
    }
    m_2c40->m_124 = false;
    for (i = 0; i < 12; i++) {
        m_1404[i] = FindByID(0x67000036 + i, NULL, false);
        m_1d38[i] = FindByID(0x67000046 + i, NULL, false);
        m_20ac[i] = (MenuCheckBox*)FindByID(0x67000056 + i, NULL, false);
        m_20ac[i]->m_134 = true;
        m_1300[i] = (CBarracksBar*)FindByID(0x670000c6 + i, NULL, false);
        m_1300[i]->m_state = 1;
        m_2628[i] = FindByID(0x67000310 + i, NULL, false);
    }
    m_1300[6]->m_state = 0;
    m_1300[7]->m_state = 0;
    m_2628[9]->m_state = 0;
    m_1d38[12] = FindByID(0x67000052, NULL, false);
    for (i = 0; i < 6; i++)
        m_13c0[i] = (MenuStatBmpArray*)FindByID(0x67000300 + i, NULL, false);
    PB_AT(MenuStatBmpArray*, 0x2660) = (MenuStatBmpArray*)FindByID(0x27a10001, NULL, false);
    PB_AT(MenuStatBmpArray*, 0x2660)->m_current = 0;
    PB_AT(MenuStatBmpArray*, 0x2660)->m_state = 1;
    for (i = 0; i < 7; i++)
        PB_AT(MenuItem*, 0x2810 + i * 4) = FindByID(0x67000417 + i, NULL, false);
    for (i = 0; i < 8; i++)
        PB_AT(MenuItem*, 0x282c + i * 4) = FindByID(0x6700041e + i, NULL, false);
    for (i = 0; i < 11; i++) {
        m_2714[i] = (MenuStatBmpArray*)FindByID(0x27a50001 + i, NULL, false);
        m_2714[i]->m_state = 1;
        m_2714[i]->m_current = -1;
        m_2714[i]->m_frame = 2;
        m_2760[i] = (MenuStatBmpArray*)FindByID(0x27a60001 + i, NULL, false);
        m_2760[i]->m_frame = 2;
        m_2760[i]->m_state = 1;
        m_2760[i]->m_current = -1;
    }
    for (i = 0; i < 8; i++) {
        m_2714[11 + i] = (MenuStatBmpArray*)FindByID(0x27a70001 + i, NULL, false);
        m_2714[11 + i]->m_state = 0;
        m_2714[11 + i]->m_frame = 2;
        m_2890[i] = FindByID(0x67000349 + i, NULL, false);
        m_2890[i]->m_text = m_28b0[i];
        m_28b0[i][0] = 0;
        m_2a60[i] = FindByID(0x67000359 + i, NULL, false);
        m_2a60[i]->m_text = m_2a80[i];
        m_2a80[i][0] = 0;
        m_2a40[i] = FindByID(0x67000369 + i, NULL, false);
        m_2c10[i] = FindByID(0x67000379 + i, NULL, false);
    }
    for (i = 0; i < 44; i++) {
        m_2664[i] = FindByID(0x27a80001 + i, NULL, false);
        m_2664[i]->m_state = 0;
        m_2664[i]->m_frame = 2;
    }
    PB_AT(MenuItem*, 0x278c) = FindByID(0x67000404, NULL, false);
    PB_AT(MenuItem*, 0x278c)->m_state = 0;
    PB_AT(MenuItem*, 0x278c)->m_text = (char*)this + 0x2790;
    PB_AT(char, 0x2790) = 0;
    for (i = 0; i < 2; i++) {
        PB_AT(MenuItem*, 0x27fc + i * 4) = FindByID(0x67000320 + i, NULL, false);
        PB_AT(MenuItem*, 0x2804 + i * 4) = FindByID(0x67000399 + i, NULL, false);
    }
    PB_AT(MenuItem*, 0x280c) = FindByID(0x6700039b, NULL, false);
    m_27f4 = (MenuStatBmpArray*)FindByID(0x67000415, NULL, false);
    m_27f4->m_current = 1;
    SetCampaignMode(g_CampaignMode);
    m_30c = 545.0f;
    m_310 = 280.0f;
    SetPoolOrigin(m_30c, 280.0f);
    Show(true, 0.0f, true);
    m_state = 0;
} inline void PB_Late3() { PB_LateB(); } inline void PB_LateB() { PB_Late(); } inline void PB_Late() {}   // FITTED: the late chain of pb20; PB_Late2 (two levels) is defined behind Serialize 0x42b060, the functions behind it use the three levels of this line (PB_Late2 is a macro for PB_Late3 there; fableS14)
// ---------------------------------------------------------------- the page's data
// PageBarracks.obj's .data 0x53bbb0-0x53cab0 (the crew name tables GenerateCrew draws from) and the rest of its .bss
// 0x547080-0x5471b8 (sh3exe-link.md, fableL3; the first three variables are defined on line 7).  .bss: FITTED (layout only): the
// explicit zero initialisers keep the definition order (cl-data-order.md).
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
// 11 and 12 entries indexed by compartment / category, 52 by equipment type (g_566960 value).
float g_officerTrainTime[11] = {0};                 // 0x54708c
float g_skillTrainTime[12] = {0};                   // 0x5470b8
float g_itemTrainTime[52] = {0};                    // 0x5470e8
