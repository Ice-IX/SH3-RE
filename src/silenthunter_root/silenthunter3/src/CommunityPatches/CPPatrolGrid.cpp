// CPPatrolGrid.cpp -- Stiebler 4C patrol-grid features (work package WP7, docs/community-patches/PLAN.md
// section 2): stiebler.change_patrol_grid (request, reply timer) and stiebler.null_grid_fix.
//
// Created by WP3 with stub bodies (each keeps the vanilla behaviour); owned and filled in by WP7.
#ifdef CP_ENABLED
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"

namespace cp
{
namespace hooks
{
// STUB (WP3): filled in by WP7 (CPHooks.h).
void StieblerPatrolGridReply() {}
bool NullGridName(char*) { return false; }
} // namespace hooks
} // namespace cp
#endif
