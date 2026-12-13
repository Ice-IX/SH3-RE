// ShellCounter.cpp - the "ShellCounter" action controller (SH3Controllers.act, 0x100102a0-0x10010590;
// no __FILE__ of its own: the .cpp name is ours, ShellCounter.h is attested by the Clone and
// CreateInstance allocations).  Its runtime class object is 0x1001f6c0 (.text$yc initializer).
#include "ShellCounter.h"
#include "../Stability/Stability.h"
#include "CtlScene.h"          // CtlScene (ours)
#include "../game/gameinfo.h"  // CGameInfo (the statistics)
#include "../Sim/Amun.h"        // CSimAmmo (the shell's launcher controller)
#include "../Sim/Hydro.h"       // obj_Hydro (the units: SSimFound::m_p, their CUnit)
#include "../Sim/AICmdr.h"      // cmdr_AIFight
#include "../Sim/Torpedo.h"     // TORPEDO_CLASSID
#include "../Sim/Shell.h"       // SHELL_CLASSID
// the game root's CGameInfo and the player's unit object (compared as an id)
#define SC_STATS(root)      (CtlScene(root)->m_gameInfo)
#define SC_PLAYERID(root)   ((int)CtlScene(root)->m_player)

// FUNCTION: SH3CONTROLLERS 0x100102a0
inline bool IsHostileSide(int side, int other)     // FITTED inline (not inlined): Action keeps m_pRoot in ebx across the call (codegen-recipes item 39)
{
    if (side == 2 && other == 1
        || side == 1 && other == 2)
        return true;
    // (one test: the false return follows the first compare, as in the original)
    //
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10010540
// ShellCounter::`scalar deleting destructor'
__forceinline ShellCounter::~ShellCounter()      // FITTED __forceinline: the ??_G inlines it
{
    if (m_pRoot && m_nUnitId && m_nUnitId == SC_PLAYERID(m_pRoot))
        SC_STATS(m_pRoot)->m_1fea7c--;
}

ShellCounterClass g_ShellCounterClass;      // 0x1001f6c0

sRuntimeClass *ShellCounter::GetRuntimeClass() { return &g_ShellCounterClass; }

// Career/patrol statistics for gunfire (on each shell object; no properties).  Unless the crew
// report state m_1fea58 is >= 0x4E (the boat lost, the patrol over), the shell's launcher
// controller (CSimAmmo) gives the unit that fired it.  A shell of the player (SHELL_CLASSID)
// increments CGameInfo::m_1fea7c (decremented again when the shell is destroyed: shells in
// flight, presumably) and sets m_bLaunchRequest.  For shells of other units the unit's fight
// commander is checked: if its first point (m_pE8) is the player's unit and the firing unit's
// side is hostile to m_side, m_1fea98 is incremented, and m_1fea9c too for depth charges.
// FUNCTION: SH3CONTROLLERS 0x10010320
void ShellCounter::Action(float dt)
{
    if (!m_pRoot || SC_STATS(m_pRoot)->m_1fea58 >= 0x4E || m_pUnit)
        return;
    sRuntimeInstance *ctl = ((sObject *)target)->HFindByID(0, SIMAMMO_CLASSID, 3, 0);
    if (!ctl || !((CSimAmmo *)ctl)->running || !((CSimAmmo *)ctl)->m_Link.m_pTarget || ctl->IsKindOf(TORPEDO_CLASSID))
        return;
    m_pUnit = ((CSimAmmo *)ctl)->m_Link.m_pTarget;
    m_nUnitId = (int)((obj_Hydro *)m_pUnit)->target;
    if ((int)((obj_Hydro *)m_pUnit)->target == SC_PLAYERID(m_pRoot) && ctl->IsKindOf(SHELL_CLASSID)) {
        SC_STATS(m_pRoot)->m_1fea7c++;
        SC_STATS(m_pRoot)->m_bLaunchRequest = true;
        return;
    }
    STAB_DO(m_nUnitId = 0) sRuntimeInstance *gun = ((sObject *)((obj_Hydro *)m_pUnit)->target)->HFindByID(0, AIFIGHT_CLASSID, 3, 0);   // COL-92: not counted, so the destructor must not decrement (m_nUnitId is read only there)
    if (gun) {
        CAIPoint *a = ((cmdr_AIFight *)gun)->m_pE8;
        sRefTarget *b;
        if (a && (b = a->m_Link.m_pTarget) != 0 && (int)((sController *)b)->target == SC_PLAYERID(m_pRoot)
            && ((obj_Hydro *)m_pUnit)->m_p
            && IsHostileSide(SC_STATS(m_pRoot)->m_side, ((obj_Hydro *)m_pUnit)->m_p->m_nSide)) {
            SC_STATS(m_pRoot)->m_1fea98++;
            if (ctl->IsKindOf(DEPTHCHARGE_CLASSID))
                SC_STATS(m_pRoot)->m_1fea9c++;
        }
        m_pUnit = 0;
        DeleteMe();
    }
}

// Header (ShellCounter.h) functions:
// FUNCTION: SH3CONTROLLERS 0x100102d0
// ShellCounter::GetClassID (folded with ShellCounterClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100102e0
// ShellCounter::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10010310
// ShellCounter::GetRuntimeClass
// FUNCTION: SH3CONTROLLERS 0x100104a0
// ShellCounter::Clone
// FUNCTION: SH3CONTROLLERS 0x100104f0
// ShellCounterClass::CreateInstance
