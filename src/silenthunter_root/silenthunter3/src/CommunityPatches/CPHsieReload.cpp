// CPHsieReload.cpp -- H.sie V16B1 internal / external torpedo reload, exe parts (work package WP5,
// docs/community-patches/PLAN.md section 2): the dispatcher entries of hsie.internal_torpedo_reload
// (messages) and hsie.external_torpedo_reload (state machine), and the command lockout.
//
// Created by WP3 with stub bodies (each keeps the vanilla behaviour); owned and filled in by WP5.
#ifdef CP_ENABLED
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"

namespace cp
{
namespace hooks
{
// STUB (WP3): filled in by WP5.  Per-second dispatcher entries (CPHooks.h).
void HsieInternalReloadMessages() {}
void HsieExternalReload() {}
} // namespace hooks
} // namespace cp
#endif
