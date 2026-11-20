// PeriscopeState.cpp -- IsPeriscopeRaised, a helper of its own object between PageHelp and
// PageNavigationMap.  TU name INVENTED (FITTED: no __FILE__ or data survives); code 0x473850-0x47388f,
// no .rdata/.data of its own.  Its only caller is CPageNavigationMap::Draw 0x4739b0, which tests the
// low byte only (it saw another declaration); PeriscopeView inlines the same body three times.
// Evidence: re/docs/sh3exe-link.md (IsPeriscopeRaised 0x473850), TU_MAP_473d00-47f800.md.
#include "../Game.h"

// Returns an int, but the callers test only its low byte (char).
// "Raised" = the object at game sim +0x80c (presumably the periscope's state object) has a
// non-negative value at +0x94.  Part of sh3.exe.
// FUNCTION: SH3 0x00473850
int IsPeriscopeRaised()
{
    if (g_pGame->m_sim) {
        char* p = *(char**)((char*)g_pGame->m_sim + 0x80c);
        if (p && *(float*)(p + 0x94) >= 0.0f)
            return 1;
    }
    return 0;
}
