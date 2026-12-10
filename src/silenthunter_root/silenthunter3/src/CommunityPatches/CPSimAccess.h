// CPSimAccess.h -- Sim(): the game simulation (g_pSim) for the patch code (CPHsieCore, CPStieblerCmd,
// CPStieblerSim). Each file includes it where its own copy stood (every caller follows).
// Needs g_pSim declared first.
#ifndef COMMUNITYPATCHES_CPSIMACCESS_H
#define COMMUNITYPATCHES_CPSIMACCESS_H

inline CGameSim* Sim() { return g_pSim; }

#endif
