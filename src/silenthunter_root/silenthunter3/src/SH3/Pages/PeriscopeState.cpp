// PeriscopeState.cpp -- IsSunUp, a helper of its own object between PageHelp and
// PageNavigationMap.  TU name invented (no __FILE__ or data survives); code 0x473850-0x47388f,
// no .rdata/.data of its own.  Its only caller is CPageNavigationMap::Draw 0x4739b0, which tests the
// low byte only (it saw another declaration); PeriscopeView inlines the same body three times.
// Evidence: re/archive/docs/sh3exe-link.md (IsPeriscopeRaised 0x473850, its former name), TU_MAP_473d00-47f800.md.
// (The TU name came from the old reading of the function; the function is the sun test.)
#include "../Game.h"
#include "../../game/GameSim.h"

// Returns an int, but the callers test only its low byte (char).
// True when the sun is above the horizon: the sim's Sun object (CGameSim::m_sun +0x80c, the
// light named "Sun" that sh3.exe 0x4d6e52 finds and gives its CSunHalo) has a non-negative
// world y (its height; world.t[1], +0x94).  Part of sh3.exe.
// FUNCTION: SH3 0x00473850
int IsSunUp()
{
    if (g_pGame->m_sim) {
        sObject* sun = g_pGame->m_sim->m_sun;
        if (sun && sun->world.t[1] >= 0.0f)
            return 1;
    }
    return 0;
}
