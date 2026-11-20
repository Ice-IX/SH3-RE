// CPStieblerSim.cpp -- Stiebler 4C sim / sensor features (work package WP8, docs/community-patches/PLAN.md
// section 2): stiebler.smoke_on_horizon, stiebler.reduce_ship_sighted, stiebler.cam_ship,
// stiebler.weather_meter, stiebler.radar_on_turms, stiebler.silent_running, stiebler.shallow_water_asdic
// (exe part), the ship-speed guard, stiebler.air_torpedo_fido.
//
// Created by WP3 with stub bodies (each keeps the vanilla behaviour); owned and filled in by WP8.
#ifdef CP_ENABLED
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"

namespace cp
{
namespace hooks
{
// STUB (WP3): filled in by WP8 (CPHooks.h).
void StieblerSilentRunning() {}
void StieblerSimSceneFrame(float) {}
void StieblerSimOnSceneLoad() {}
void StieblerSimOnEnterGame() {}
int ReduceShipSightedMode(int) { return 1; }
void PlayerSpeedOrder(bool) {}
const char* SmokeOnHorizonFormat(const char* fmt, int) { return fmt; }
const char* FidoHullReportText(const char* text) { return text; }
void FidoDamageReportKind(int) {}
void FidoAfterContactsInRange() {}
} // namespace hooks
} // namespace cp
#endif
