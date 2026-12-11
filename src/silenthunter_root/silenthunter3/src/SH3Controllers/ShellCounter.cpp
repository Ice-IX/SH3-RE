// ShellCounter.cpp - the "ShellCounter" action controller (SH3Controllers.act, 0x100102a0-0x10010590;
// no __FILE__ of its own: the .cpp name is ours, ShellCounter.h is attested by the Clone and
// CreateInstance allocations).  Its runtime class object is 0x1001f6c0 (.text$yc initializer).
#include "ShellCounter.h"
#include "../Stability/Stability.h"
#include "CtlScene.h"          // CtlScene (ours)
// the game root's statistics block (+0x83C) and the player's unit id (+0x7F8); FITTED offset names
#define SC_STATS(root)      ((char *)CtlScene(root)->m_gameInfo)   // CGameInfo (game/gameinfo.h: not included here)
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
        FLD(int, SC_STATS(m_pRoot), 0x1FEA7C)--;
}

ShellCounterClass g_ShellCounterClass;      // 0x1001f6c0

sRuntimeClass *ShellCounter::GetRuntimeClass() { return &g_ShellCounterClass; }

// Career/patrol statistics for gunfire (on each shell object; no properties).  While fewer than
// 0x4E shells are tracked (statistics +0x1FEA58; meaning of the limit not known): the shell's
// launcher controller (class 0x3689B344) gives the unit that fired it.  A shell of the player
// (class 0x2F9CF7DC) increments the counter at statistics +0x1FEA7C (decremented again when the
// shell is destroyed: shells in flight, presumably) and sets the flag +0x1FEA75.  For shells of
// other units the attacked unit is checked: if it is the player's and the firing unit is
// hostile (sides 1 / 2), +0x1FEA98 is incremented, and +0x1FEA9C too for depth charges (class
// 0x30022BA9).  The statistics field names are not known; the comments here only follow the
// code.
// FUNCTION: SH3CONTROLLERS 0x10010320
void ShellCounter::Action(float dt)
{
    if (!m_pRoot || FLD(int, SC_STATS(m_pRoot), 0x1FEA58) >= 0x4E || m_pUnit)
        return;
    sRuntimeInstance *ctl = ((sObject *)target)->HFindByID(0, 0x3689B344, 3, 0);
    if (!ctl || !FLD(bool, ctl, 0x3C) || !FLD(void *, ctl, 0x84) || ctl->IsKindOf(0x2F39AE75))
        return;
    m_pUnit = FLD(void *, ctl, 0x84);
    m_nUnitId = FLD(int, m_pUnit, 0x2C);
    if (FLD(int, m_pUnit, 0x2C) == SC_PLAYERID(m_pRoot) && ctl->IsKindOf(0x2F9CF7DC)) {
        FLD(int, SC_STATS(m_pRoot), 0x1FEA7C)++;
        FLD(bool, SC_STATS(m_pRoot), 0x1FEA75) = true;
        return;
    }
    STAB_DO(m_nUnitId = 0) sRuntimeInstance *gun = FLD(sObject *, m_pUnit, 0x2C)->HFindByID(0, 0xE3515253, 3, 0);   // COL-92: not counted, so the destructor must not decrement (m_nUnitId is read only there)
    if (gun) {
        void *a = FLD(void *, gun, 0xE8);
        void *b;
        if (a && (b = FLD(void *, a, 0x4C)) != 0 && FLD(int, b, 0x2C) == SC_PLAYERID(m_pRoot)
            && FLD(void *, m_pUnit, 0x130)
            && IsHostileSide(FLD(int, SC_STATS(m_pRoot), 0x1FEAB8), FLD(int, FLD(void *, m_pUnit, 0x130), 0x5C))) {
            FLD(int, SC_STATS(m_pRoot), 0x1FEA98)++;
            if (ctl->IsKindOf(0x30022BA9))
                FLD(int, SC_STATS(m_pRoot), 0x1FEA9C)++;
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
