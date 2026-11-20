// CPHsieCrew.cpp -- H.sie V16B1 crew / career features (work package WP4, docs/community-patches/PLAN.md
// section 2): hsie.realistic_repair, hsie.oxygen_supply (with its dispatcher feed), hsie.move_1wo_to_bridge,
// hsie.u_tanker, hsie.version_string.
//
// Created by WP3 with stub bodies (each keeps the vanilla behaviour); owned and filled in by WP4.
#ifdef CP_ENABLED
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"

namespace cp
{
namespace hooks
{
// STUB (WP3): filled in by WP4.  Per-second dispatcher entries (CPHooks.h).
void HsieMove1WOToBridge() {}
void HsieOxygenFeed() {}
// STUB (WP3): WP4's own per-scene state.
void CrewOnSceneLoad() {}
} // namespace hooks
} // namespace cp
#endif
