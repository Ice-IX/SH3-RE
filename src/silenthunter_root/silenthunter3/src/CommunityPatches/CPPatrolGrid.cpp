// CPPatrolGrid.cpp -- Stiebler 4C patrol-grid features (work package WP7, docs/community-patches/PLAN.md
// section 2): stiebler.change_patrol_grid (request, reply timer, BdU radio helper) and stiebler.null_grid_fix
// (ReadPatrolsFile reads, the grid in UpdateCareerStatus, the UpdatePatrolOrders fallback).
//
// Credit: Stiebler (4C "Change Patrol Grid", "Null Grid Fix").  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md, "Stiebler A"); no patch code is copied.  The pure parts are in
// CPPatrolGridCalc.cpp.
#ifdef CP_ENABLED
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "../Kernel/Kernel.h"               // Random32, EngAlloc
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPStieblerCmd.h"
#include "../Stability/Stability.h"       // StabOn (A2-CPK-09)

namespace
{
// CMisUnitsConfig (Mission/MisEvTrigObj.h view; Mission/MisUnitsConfig.h), the members used here.
struct CpUnitsView
{
    char _pad00[0x31];
    bool m_bReached;                        // +0x31 patrol grid reached
    bool m_bDone;                           // +0x32 24 h spent in it
    char _pad33[0x64 - 0x33];
    const char* m_pszGrid;                  // +0x64 the patrol order (m_pszPatrolArea)
};
typedef char CpUnitsViewGrid[offsetof(CpUnitsView, m_pszGrid) == 0x64 ? 1 : -1];
// The player boat's fuel (Menu/Gui/Dials.cpp SDialsSubV: capacity +0x358, remaining +0x360, doubles).
struct CpBoatFuelView
{
    char _pad[0x358];
    double m_capacity;                      // +0x358
    double m_fuel;                          // +0x360
};
typedef char CpBoatFuelViewFuel[offsetof(CpBoatFuelView, m_fuel) == 0x360 ? 1 : -1];
// CGameInfo (game/gameinfo.h): the flotilla of the career (FixNullGridPatrolData).
struct CpCareerView
{
    char _pad000[0x1d9e3c];
    int m_flotSel;                          // +0x1d9e3c index in m_flotList
    char _pad1d9e40[0x1fe9dc - 0x1d9e40];
    int m_flotList[10];                     // +0x1fe9dc flotilla menu ids of the campaign (902..)
};
typedef char CpCareerViewList[offsetof(CpCareerView, m_flotList) == 0x1fe9dc ? 1 : -1];

inline CpUnitsView* Units() { return (CpUnitsView*)cp::stiebler::MissionUnits(); }

// Stiebler 4C: the reply (0x638d6f, shared helper stiebler.helper.bdu_radio_message, plus the dialog of the
// timer).  For 2923 the new grid replaces "XXXX" in a copy (the patch wrote it into the global string table).
void FormatReply(char* buf, int n, int id)
{
    const char* text = cp::stiebler::MenuString(id);
    if (id == 2923)
        cp::stiebler::GridTextOf(buf, n, text, g_cps.stiebler.gridName, g_cp.stiebler.fixLanguageIndependentText);
    else
        cp::stiebler::GridTextOf(buf, n, text, 0, false);
}

void Reply(int id)
{
    g_cps.stiebler.gridReplyId = id;
    g_cps.stiebler.gridReplyPending = 1;
}
} // namespace

namespace cp
{
namespace hooks
{

// Stiebler 4C: RequestNewGrid (0x638b12), from Shift+M (StieblerHotKey) or the RO button 0x3F290006
// (MenuButtonReleased).  The answer comes from the reply timer ChangePatrolGridReplyHours later.
void RequestNewGrid()
{
    if (!g_cp.stiebler.changePatrolGrid || !g_pGuiDials)
        return;
    if (core::Depth() > g_cp.stiebler.changePatrolGridMaxDepth)
        return;                                         // deeper than the radio depth: nothing happens
    g_cps.stiebler.gridRequestKey = core::GameHourKey();
    char buf[512];
    FormatReply(buf, sizeof(buf), 2925);                // "Request ... acknowledged"
    stiebler::BdURadio(buf);
    CpUnitsView* u = Units();
    CpBoatFuelView* boat = (CpBoatFuelView*)core::PlayerSub();
    if (g_cps.stiebler.gridRequestUsed == 1) {
        Reply(2921);
        return;
    }
    if (!u || !boat)
        return;
    bool denied = false;
    int id = stiebler::GridRequestOf(false, u->m_bDone, boat->m_fuel, boat->m_capacity,
                                     g_cp.stiebler.changePatrolGridMinFuel, false);
    if (id == 2923) {
        g_cps.stiebler.gridRequestUsed = 1;             // a denial below uses the request up too (as the patch)
        denied = stiebler::GridDenyOf(Random32(), g_cp.stiebler.changePatrolGridDenyChance);
        if (denied)
            id = 2922;
    }
    if (id == 2923) {
        const char* cur = u->m_pszGrid;
        const char* g = stiebler::PickGridOf(cur, Random32(), g_cp.stiebler.fixPatrolGridTableTypo, StabOn() != 0);     // A2-CPK-09
        memcpy(g_cps.stiebler.gridName, g, 4);
        g_cps.stiebler.gridName[4] = 0;
        // the patch writes the 4 characters over the order string in place; an order shorter than 4
        // characters (the patch would write past its end) gets a new string instead
        if (cur && strlen(cur) >= 4) {
            memcpy((char*)cur, g, 4);
        } else {
            char* p = (char*)EngAlloc(5, __FILE__, __LINE__);
            if (p) {
                memcpy(p, g, 4);
                p[4] = 0;
                u->m_pszGrid = p;                       // (the old string, if any, is left to CMisUnitsConfig)
            }
        }
        u->m_bReached = false;
        u->m_bDone = false;
    }
    Reply(id);
}

// Stiebler 4C: the patrol-grid reply timer (0x638dca + 0x638d2b) on H.sie's once-per-second dispatcher.
void StieblerPatrolGridReply()
{
    if (!g_cp.stiebler.changePatrolGrid || g_cps.stiebler.gridReplyPending != 1)
        return;
    unsigned key = core::GameHourKey();
    if (!stiebler::GridReplyDueOf(key, g_cps.stiebler.gridRequestKey, g_cp.stiebler.changePatrolGridReplyHours,
                                  g_cp.stiebler.fixPatrolGridReplyTiming))
        return;
    g_cps.stiebler.gridReplyPending = 0;
    int id = g_cps.stiebler.gridReplyId;
    char buf[512];
    FormatReply(buf, sizeof(buf), id);
    stiebler::BdURadio(buf);
    // the patch titles every reply with the last assigned grid (empty after a scene load in GWX)
    const char* title = g_cps.stiebler.gridName;
    if (g_cp.stiebler.fixPatrolGridDialogTitle && id != 2923)
        title = 0;
    stiebler::ShowOK(title, buf);
}

// Stiebler 4C: the ReadPatrolsFile caves 0x639003 (EndYear) / 0x639052 (Flotilla): the last [PATROL nnn]
// read gives the year class and the flotilla digit.  (Per-scene state, as in GWX.)
void NullGridPatrolRead(int endYear, int flotilla)
{
    if (!g_cp.stiebler.nullGridFix)
        return;
    g_cps.stiebler.nullGridYearClass = (unsigned char)stiebler::NullGridYearClassOf(endYear);
    g_cps.stiebler.nullGridFlotilla = (unsigned char)stiebler::NullGridFlotillaOf(flotilla);
}

// Stiebler 4C: MakeGrid (0x638f4d) into the null-grid buffer of crew record 1 (HsieSaved::nullGrid).
static void MakeNullGrid()
{
    int yearClass = g_cps.stiebler.nullGridYearClass;
    int flotilla = g_cps.stiebler.nullGridFlotilla;
    if (g_cp.stiebler.fixNullGridPatrolData) {
        // GWX reads them at career load and its LoadScene loop zeroes them before the patrol ends; the fix
        // takes the game year and the career's current flotilla when the grid is made
        yearClass = stiebler::NullGridYearClassOf(stiebler::GameYear());
        const CpCareerView* c = (const CpCareerView*)stiebler::Career();
        int id = c && c->m_flotSel >= 0 && c->m_flotSel < 10 ? c->m_flotList[c->m_flotSel] : 0;
        flotilla = stiebler::NullGridFlotillaOf(id);
    }
    unsigned r = Random32();
    int type = core::BoatClass();
    g_cps.stiebler.nullGridType = (unsigned char)(type == 3 ? 2 : type);
    g_cps.stiebler.nullGridOffset = (unsigned char)((r & 7) * 4);
    char* buf = core::Saved()->nullGrid;
    memcpy(buf, stiebler::NullGridPickOf(yearClass, flotilla, type, r), 4);
    buf[4] = 0;
}

// Stiebler 4C: the UpdateCareerStatus cave 0x638f00 at strcpy(m_patrolArea, "NULL").
bool NullGridName(char* baseName)
{
    if (!g_cp.stiebler.nullGridFix || !baseName)
        return false;
    char* buf = core::Saved()->nullGrid;
    if (!buf[0] && !buf[1] && !buf[2] && !buf[3])
        MakeNullGrid();
    memcpy(baseName, buf, 4);
    baseName[4] = 0;
    return true;
}

// Stiebler 4C: the UpdatePatrolOrders cave 0x638f30 (a career patrol without an order).  The patch installs
// the crew-record buffer itself as m_pszPatrolArea, which CMisUnitsConfig::Reset later frees, and does so
// even while the buffer is empty; here a heap copy of a non-empty buffer is installed (INVENTORY "hazards").
// Like the patch, UpdatePatrolOrders returns for this tick (the old, NULL, order is returned).
char* NullGridOrder(const char** grid)
{
    const char* old = *grid;
    if (!old && g_cp.stiebler.nullGridFix) {
        const char* buf = core::Saved()->nullGrid;
        if (buf[0]) {
            char* p = (char*)EngAlloc(5, __FILE__, __LINE__);
            if (p) {
                memcpy(p, buf, 4);
                p[4] = 0;
                *grid = p;
                g_cps.stiebler.nullGridPointer = (char**)grid;
            }
        }
    }
    return (char*)old;
}

} // namespace hooks
} // namespace cp
#endif
