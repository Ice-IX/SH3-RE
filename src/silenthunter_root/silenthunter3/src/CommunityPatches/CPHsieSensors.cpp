// CPHsieSensors.cpp -- H.sie V16B1 sensors / weapons / dive features (work package WP5,
// docs/community-patches/PLAN.md section 2): the dispatcher entries of hsie.diesel_damage,
// hsie.hydrophone_fix, hsie.crashdive_blues, hsie.fog_warning, hsie.periscopes and hsie.snorkelling, the
// exe parts of hsie.night_vision and hsie.periscope_vibration, and WP5's other feature logic.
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
void HsieDieselDamage() {}
void HsieHydrophone() {}
void HsieCrashDiveBlues() {}
void HsieFogWarning() {}
void HsiePeriscopes() {}
void HsieSnorkelling() {}
// STUB (WP3): hsie.night_vision factor of the fog far value; 1.0 = vanilla.
float NightFogFactor() { return 1.0f; }
// STUB (WP3): hsie.periscope_vibration; false = vanilla.
bool PeriscopeVibrationActive() { return false; }
// STUB (WP3): WP5's own per-scene state.
void SensorsOnSceneLoad() {}
} // namespace hooks
} // namespace cp
#endif
