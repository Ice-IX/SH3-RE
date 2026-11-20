// CPStieblerCmd.cpp -- Stiebler 4C commands / UI (work package WP7, docs/community-patches/PLAN.md section 2):
// stiebler.minimum_tc, stiebler.surrender, the OK-dialog / BdU-radio helpers, stiebler.helper.mission_reset.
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
void MinimumTCEnforce() {}
void StieblerCmdSceneFrame(float) {}
void StieblerCmdOnSceneLoad() {}
const char* SurrenderFinalText(int, const char* text) { return text; }
void SurrenderFinalCrew(int*, int*, int*) {}
void SurrenderArm() {}
void SurrenderPatrolReport(char*) {}
} // namespace hooks
} // namespace cp
#endif
