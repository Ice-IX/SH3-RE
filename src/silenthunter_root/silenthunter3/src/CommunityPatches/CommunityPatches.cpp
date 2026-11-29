// CommunityPatches.cpp -- communitypatches.ini loader (see CommunityPatches.h).
//
// Credits for every option: H.sie (V16B1 hardcode fixes; LGN1, Stiebler, Makman94, Rubini, SquareSteelBar,
// reaper7, FaderBerg, Sergbuto), Stiebler (4C add-on; icons by SquareSteelBar, ship-speed idea by Hitman,
// CAM ship by IABL), Tycho (Sh3 Patch v3), the GWX team.  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md); no patch code is copied.
//
// Only Windows / CRT functions sh3.exe already imports are used (GetPrivateProfileStringA,
// GetFileAttributesA, OutputDebugStringA, LoadLibraryA, _stricmp, fopen / fwrite / fclose, strncpy):
// a new import would grow the import table in .rdata and move the original data (build_cp.py checks it).
// The number parsers are our own for the same reason (no strtod) and to be locale independent.
#ifdef CP_ENABLED
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "CommunityPatches.h"

// All data and code of this TU go to the community-patch sections (build_cp.py renames them), so nothing
// here moves sh3.exe's original .text / .rdata / .data.  No dynamic initializers (they would add
// .CRT$XCU entries in the original .data): g_cp is zero (= everything off) until Startup runs.
CommunityPatchOptions g_cp;
void CP_ReloadSensorParams();       // Sensors/SensorParams.cpp: reads Data/Cfg/Sensors.cfg again

namespace CommunityPatches
{

#define CP_OPT(sec, key, type, cnt, field, gwx, van, lo, hi) \
    { sec, key, type, cnt, (unsigned short)sizeof(((CommunityPatchOptions*)0)->field), \
      (unsigned)offsetof(CommunityPatchOptions, field), gwx, van, lo, hi }
#define NR 1.0f, 0.0f          // no range

// The option table: every key of docs/community-patches/communitypatches.ini.md.  Column "gwx" = the value
// when the file exists and the key is missing (GWX's effective setting), "vanilla" = the value with the
// file missing or [General] Enabled=0 (for a parameter of a feature that is then off, GWX's value: it is
// unused).  Fix keys: 1 = the bug in the patch is fixed, 0 = the patch's original behaviour.
static const OptionDesc s_options[] = {
    CP_OPT("General", "Enabled", kBool, 1, general.enabled, "1", "0", NR),
    CP_OPT("General", "SkipActs", kString, 1, general.skipActs, "hsie.act", "", NR),
    CP_OPT("General", "ReloadOnMissionLoad", kBool, 1, general.reloadOnMissionLoad, "0", "0", NR),
    CP_OPT("General", "LogFile", kString, 1, general.logFile, "", "", NR),

    CP_OPT("HSie", "RealisticRepair", kBool, 1, hsie.realisticRepair, "1", "0", NR),
    CP_OPT("HSie", "RepairFactor", kFloat, 1, hsie.repairFactor, "60.0", "1.0", 10.0f, 300.0f),
    CP_OPT("HSie", "WORangeInaccuracy", kBool, 1, hsie.woRangeInaccuracy, "1", "0", NR),
    CP_OPT("HSie", "WPRangeInaccuracy", kBool, 1, hsie.wpRangeInaccuracy, "1", "0", NR),
    CP_OPT("HSie", "SnorkellingFix", kBool, 1, hsie.snorkellingFix, "0", "0", NR),
    CP_OPT("HSie", "SnorkelSlowWind", kFloat, 1, hsie.snorkelSlowWind, "10.0", "10.0", 1.0f, 10.0f),
    CP_OPT("HSie", "SnorkelStopWind", kFloat, 1, hsie.snorkelStopWind, "15.0", "15.0", 2.0f, 15.0f),
    CP_OPT("HSie", "SnorkelDelaySeconds", kInt, 1, hsie.snorkelDelaySeconds, "20", "20", 0.0f, 120.0f),
    CP_OPT("HSie", "PeriscopesFix", kBool, 1, hsie.periscopesFix, "0", "0", NR),
    CP_OPT("HSie", "PeriscopeBlurKnots", kFloat, 1, hsie.periscopeBlurKnots, "4.5", "4.5", 1.0f, 20.0f),
    CP_OPT("HSie", "PeriscopeLowerKnots", kFloat, 1, hsie.periscopeLowerKnots, "7.0", "7.0", 1.0f, 20.0f),
    CP_OPT("HSie", "HydrophoneFix", kBool, 1, hsie.hydrophoneFix, "0", "0", NR),
    CP_OPT("HSie", "FogWarning", kBool, 1, hsie.fogWarning, "1", "0", NR),
    CP_OPT("HSie", "FogWarningMaxTC", kFloat, 1, hsie.fogWarningMaxTC, "16.0", "16.0", 1.0f, 1024.0f),
    CP_OPT("HSie", "CrashDiveBluesFix", kBool, 1, hsie.crashDiveBluesFix, "1", "0", NR),
    CP_OPT("HSie", "ExternalTorpedoReload", kBool, 1, hsie.externalTorpedoReload, "1", "0", NR),
    CP_OPT("HSie", "ExtReloadSpeedCap", kFloat, 1, hsie.extReloadSpeedCap, "0.25", "0.25", 0.0f, 1.0f),
    CP_OPT("HSie", "InternalTorpedoReload", kBool, 1, hsie.internalTorpedoReload, "1", "0", NR),
    CP_OPT("HSie", "InternalReloadMinDepth", kFloat, 1, hsie.internalReloadMinDepth, "16.0", "16.0", 1.0f, 50.0f),
    CP_OPT("HSie", "Move1WOToBridge", kBool, 1, hsie.move1WOToBridge, "1", "0", NR),
    CP_OPT("HSie", "OxygenSupply", kBool, 1, hsie.oxygenSupply, "1", "0", NR),
    CP_OPT("HSie", "O2RenewableFactor", kFloat, 1, hsie.o2RenewableFactor, "2.0", "2.0", 0.5f, 5.0f),
    CP_OPT("HSie", "O2BottledFactor", kFloat, 1, hsie.o2BottledFactor, "2.5", "2.5", 0.5f, 5.0f),
    CP_OPT("HSie", "UTankerResupply", kBool, 1, hsie.uTankerResupply, "1", "0", NR),
    CP_OPT("HSie", "UTankerMinDays", kInt, 1, hsie.uTankerMinDays, "14", "14", 0.0f, 60.0f),
    CP_OPT("HSie", "UTankerFuelFraction", kFloat, 1, hsie.uTankerFuelFraction, "0.3", "0.3", 0.0f, 1.0f),
    CP_OPT("HSie", "UTankerMaxTorpedoes", kInt, 1, hsie.uTankerMaxTorpedoes, "4", "4", 0.0f, 4.0f),
    CP_OPT("HSie", "BdUMessages", kBool, 1, hsie.bduMessages, "1", "0", NR),
    CP_OPT("HSie", "BdUHullMessageId", kInt, 1, hsie.bduHullMessageId, "4834", "4834", 0.0f, 65535.0f),
    CP_OPT("HSie", "WarNewsNoTCDrop", kBool, 1, hsie.warNewsNoTCDrop, "1", "0", NR),
    CP_OPT("HSie", "RadarFix", kBool, 1, hsie.radarFix, "1", "0", NR),
    CP_OPT("HSie", "WolfpackMod", kBool, 1, hsie.wolfpackMod, "1", "0", NR),
    CP_OPT("HSie", "WolfpackLessReports", kBool, 1, hsie.wolfpackLessReports, "1", "0", NR),
    CP_OPT("HSie", "TorpedoFailure", kBool, 1, hsie.torpedoFailure, "0", "0", NR),
    CP_OPT("HSie", "DudImpactPre1940", kFloat, 1, hsie.dudImpact[0], "0.25", "0.25", 0.0f, 0.99f),
    CP_OPT("HSie", "DudImpactPre1942", kFloat, 1, hsie.dudImpact[1], "0.10", "0.10", 0.0f, 0.99f),
    CP_OPT("HSie", "DudImpactLate", kFloat, 1, hsie.dudImpact[2], "0.03", "0.03", 0.0f, 0.99f),
    CP_OPT("HSie", "DudMagneticPre1940", kFloat, 1, hsie.dudMagnetic[0], "0.15", "0.15", 0.0f, 0.99f),
    CP_OPT("HSie", "DudMagneticPre1942", kFloat, 1, hsie.dudMagnetic[1], "0.10", "0.10", 0.0f, 0.99f),
    CP_OPT("HSie", "DudMagneticLate", kFloat, 1, hsie.dudMagnetic[2], "0.02", "0.02", 0.0f, 0.99f),
    CP_OPT("HSie", "DudShowMessage", kBool, 1, hsie.dudShowMessage, "0", "0", NR),
    CP_OPT("HSie", "DieselDamageFix", kBool, 1, hsie.dieselDamageFix, "0", "0", NR),
    CP_OPT("HSie", "DieselPdso", kFloat, 1, hsie.dieselPdso, "2e-4", "2e-4", 0.0f, 0.01f),
    CP_OPT("HSie", "DieselPThreshold", kFloat, 1, hsie.dieselPThreshold, "1e-6", "1e-6", 0.0f, 1.0f),
    CP_OPT("HSie", "DieselFactor0", kFloat, 1, hsie.dieselFactor[0], "1.0", "1.0", 0.0f, 1000.0f),
    CP_OPT("HSie", "DieselFactor1", kFloat, 1, hsie.dieselFactor[1], "4.0", "4.0", 0.0f, 1000.0f),
    CP_OPT("HSie", "DieselFactor2", kFloat, 1, hsie.dieselFactor[2], "8.0", "8.0", 0.0f, 1000.0f),
    CP_OPT("HSie", "DieselExponent0", kFloat, 1, hsie.dieselExponent[0], "200.0", "200.0", 0.0f, 10000.0f),
    CP_OPT("HSie", "DieselExponent1", kFloat, 1, hsie.dieselExponent[1], "20.0", "20.0", 0.0f, 10000.0f),
    CP_OPT("HSie", "DieselExponent2", kFloat, 1, hsie.dieselExponent[2], "10.0", "10.0", 0.0f, 10000.0f),
    CP_OPT("HSie", "NightVisionFix", kBool, 1, hsie.nightVisionFix, "0", "0", NR),
    CP_OPT("HSie", "NightVisionFactor", kFloat, 1, hsie.nightVisionFactor, "0.5", "0.5", 0.2f, 1.0f),
    CP_OPT("HSie", "NightVisionInExe", kBool, 1, hsie.nightVisionInExe, "0", "0", NR),
    CP_OPT("HSie", "BadWeatherFix", kBool, 1, hsie.badWeatherFix, "0", "0", NR),
    CP_OPT("HSie", "BadWeatherMaxFogPeriods", kFloat, 1, hsie.badWeatherMaxFogPeriods, "3.0", "3.0", 1.0f, 10.0f),
    CP_OPT("HSie", "BadWeatherMaxStormPeriods", kFloat, 1, hsie.badWeatherMaxStormPeriods, "5.0", "5.0", 1.0f, 15.0f),
    CP_OPT("HSie", "RandomFirstWeatherPeriod", kBool, 1, hsie.randomFirstWeatherPeriod, "1", "0", NR),
    CP_OPT("HSie", "CollisionDamageFactor", kFloat, 1, hsie.collisionDamageFactor, "8.0", "1.0", 1.0f, 16.0f),
    CP_OPT("HSie", "BatteryFullDrain", kBool, 1, hsie.batteryFullDrain, "1", "0", NR),
    CP_OPT("HSie", "BatteryMinDrainW", kFloat, 1, hsie.batteryMinDrainW, "22000.0", "22000.0", 0.0f, 1000000.0f),
    CP_OPT("HSie", "PistolSwitchAllTubes", kBool, 1, hsie.pistolSwitchAllTubes, "1", "0", NR),
    CP_OPT("HSie", "VersionLabel", kString, 1, hsie.versionLabel, "", "", NR),
    CP_OPT("HSie", "VersionLabelSuffix", kString, 1, hsie.versionLabelSuffix, "+ Community Patches", "", NR),
    CP_OPT("HSie", "FixWOKmRounding", kBool, 1, hsie.fixWOKmRounding, "1", "0", NR),
    CP_OPT("HSie", "FixReloadLockoutIndex", kBool, 1, hsie.fixReloadLockoutIndex, "1", "0", NR),
    CP_OPT("HSie", "FixWolfpackDuplicateMarkers", kBool, 1, hsie.fixWolfpackDuplicateMarkers, "1", "0", NR),
    CP_OPT("HSie", "FixBdUHullMessage", kBool, 1, hsie.fixBdUHullMessage, "1", "0", NR),
    CP_OPT("HSie", "FixUTankerDockText", kBool, 1, hsie.fixUTankerDockText, "1", "0", NR),
    CP_OPT("HSie", "FixWolfpackForcedLaunch", kBool, 1, hsie.fixWolfpackForcedLaunch, "1", "0", NR),
    // H.sie's V16B1 readme ties the report-gap penalty to shadowing (regular hourly reports) and calls wolfpack
    // availability "very high" in 1942: the penalty on an episode's first report contradicts it, so it is fixed
    CP_OPT("HSie", "FixWolfpackFirstReportAbort", kBool, 1, hsie.fixWolfpackFirstReportAbort, "1", "0", NR),
    CP_OPT("HSie", "FixReloadDepthOwnBoat", kBool, 1, hsie.fixReloadDepthOwnBoat, "1", "0", NR),

    CP_OPT("Stiebler", "CAMShip", kBool, 1, stiebler.camShip, "1", "0", NR),
    CP_OPT("Stiebler", "CAMShipFreeStrikes", kInt, 1, stiebler.camShipFreeStrikes, "5", "5", 0.0f, 20.0f),
    CP_OPT("Stiebler", "CAMShipRangeMarkerKm", kFloat, 1, stiebler.camShipRangeMarkerKm, "232.55", "232.55", 0.0f, 10000.0f),
    CP_OPT("Stiebler", "SurrenderOption", kBool, 1, stiebler.surrenderOption, "1", "0", NR),
    CP_OPT("Stiebler", "SurrenderScuttleMinutes", kInt, 1, stiebler.surrenderScuttleMinutes, "10", "10", 1.0f, 60.0f),
    CP_OPT("Stiebler", "SmokeOnHorizon", kBool, 1, stiebler.smokeOnHorizon, "1", "0", NR),
    CP_OPT("Stiebler", "SmokeOnHorizonIntervalHours", kInt, 1, stiebler.smokeOnHorizonIntervalHours, "12", "12", 1.0f, 48.0f),
    CP_OPT("Stiebler", "SilentRunningSink", kBool, 1, stiebler.silentRunningSink, "0", "0", NR),
    CP_OPT("Stiebler", "ShallowWaterAsdic", kBool, 1, stiebler.shallowWaterAsdic, "0", "0", NR),
    CP_OPT("Stiebler", "AsdicDepthBands", kFloats, 3, stiebler.asdicDepthBands, "150,100,50", "150,100,50", 0.0f, 10000.0f),
    CP_OPT("Stiebler", "AsdicMinSurface", kFloats, 4, stiebler.asdicMinSurface, "100,150,200,300", "100,150,200,300", 0.0f, 10000.0f),
    CP_OPT("Stiebler", "ReduceShipSighted", kBool, 1, stiebler.reduceShipSighted, "1", "0", NR),
    CP_OPT("Stiebler", "ReduceShipSightedHours", kInt, 1, stiebler.reduceShipSightedHours, "6", "6", 0.0f, 48.0f),
    CP_OPT("Stiebler", "ChangePatrolGrid", kBool, 1, stiebler.changePatrolGrid, "1", "0", NR),
    CP_OPT("Stiebler", "ChangePatrolGridMaxDepth", kFloat, 1, stiebler.changePatrolGridMaxDepth, "10.0", "10.0", 0.0f, 50.0f),
    CP_OPT("Stiebler", "ChangePatrolGridMinFuel", kFloat, 1, stiebler.changePatrolGridMinFuel, "0.5", "0.5", 0.0f, 1.0f),
    CP_OPT("Stiebler", "ChangePatrolGridDenyChance", kFloat, 1, stiebler.changePatrolGridDenyChance, "0.25", "0.25", 0.0f, 1.0f),
    CP_OPT("Stiebler", "ChangePatrolGridReplyHours", kInt, 1, stiebler.changePatrolGridReplyHours, "2", "2", 0.0f, 24.0f),
    CP_OPT("Stiebler", "MinimumTC", kBool, 1, stiebler.minimumTC, "1", "0", NR),
    CP_OPT("Stiebler", "MinimumTCValue", kFloat, 1, stiebler.minimumTCValue, "128", "128", 1.0f, 1024.0f),
    CP_OPT("Stiebler", "BdUMessageImprovement", kBool, 1, stiebler.bduMessageImprovement, "1", "0", NR),
    CP_OPT("Stiebler", "NullGridFix", kBool, 1, stiebler.nullGridFix, "1", "0", NR),
    CP_OPT("Stiebler", "WeatherMeter", kBool, 1, stiebler.weatherMeter, "1", "0", NR),
    CP_OPT("Stiebler", "AirTorpedoFido", kBool, 1, stiebler.airTorpedoFido, "0", "0", NR),
    CP_OPT("Stiebler", "RadarOnTurms", kBool, 1, stiebler.radarOnTurms, "0", "0", NR),
    CP_OPT("Stiebler", "ShipSpeedWind", kBool, 1, stiebler.shipSpeedWind, "1", "0", NR),
    CP_OPT("Stiebler", "FoggyStormsWeather", kBool, 1, stiebler.foggyStormsWeather, "1", "0", NR),
    // the parameters of FoggyStormsWeather (EnvSim.act; N3.md "Weather variants"): the defaults = Stiebler's / GWX's
    // weather, unused in vanilla (the feature is off there)
    CP_OPT("Stiebler", "FoggyStormsVariant", kInt, 1, stiebler.foggyStormsVariant, "0", "0", 0.0f, 1.0f),
    CP_OPT("Stiebler", "FoggyStormsChangeHours", kInt, 1, stiebler.foggyStormsChangeHours, "0", "0", 0.0f, 240.0f),
    CP_OPT("Stiebler", "FoggyStormsMinWind", kFloat, 1, stiebler.foggyStormsMinWind, "3.0", "3.0", 0.0f, 15.0f),
    CP_OPT("Stiebler", "FoggyStormsPolarMinWind", kFloat, 1, stiebler.foggyStormsPolarMinWind, "7.5", "7.5", 0.0f, 15.0f),
    CP_OPT("Stiebler", "FoggyStormsRainFogHours", kInt, 1, stiebler.foggyStormsRainFogHours, "72", "72", 0.0f, 720.0f),
    CP_OPT("Stiebler", "FoggyStormsResetWind", kFloat, 1, stiebler.foggyStormsResetWind, "3.0", "3.0", 0.0f, 15.0f),
    CP_OPT("Stiebler", "FoggyStormsRainFogChanges", kInt, 1, stiebler.foggyStormsRainFogChanges, "2", "2", 1.0f, 100.0f),
    CP_OPT("Stiebler", "FoggyStormsCalmWindMax", kInt, 1, stiebler.foggyStormsCalmWindMax, "3", "3", 0.0f, 15.0f),
    CP_OPT("Stiebler", "FoggyStormsRerollWindMax", kInt, 1, stiebler.foggyStormsRerollWindMax, "15", "15", 0.0f, 15.0f),
    CP_OPT("Stiebler", "FixPatrolGridReplyTiming", kBool, 1, stiebler.fixPatrolGridReplyTiming, "1", "0", NR),
    CP_OPT("Stiebler", "FixPatrolGridOncePerPatrol", kBool, 1, stiebler.fixPatrolGridOncePerPatrol, "1", "0", NR),
    CP_OPT("Stiebler", "FixPatrolGridDialogTitle", kBool, 1, stiebler.fixPatrolGridDialogTitle, "1", "0", NR),
    CP_OPT("Stiebler", "FixMinimumTCGate", kBool, 1, stiebler.fixMinimumTCGate, "1", "0", NR),
    CP_OPT("Stiebler", "FixRadarOnTurmsPointer", kBool, 1, stiebler.fixRadarOnTurmsPointer, "1", "0", NR),
    CP_OPT("Stiebler", "FixSurrenderCrewTest", kBool, 1, stiebler.fixSurrenderCrewTest, "1", "0", NR),
    CP_OPT("Stiebler", "FixHotKeysInTextEntry", kBool, 1, stiebler.fixHotKeysInTextEntry, "1", "0", NR),
    CP_OPT("Stiebler", "FixLanguageIndependentText", kBool, 1, stiebler.fixLanguageIndependentText, "1", "0", NR),
    CP_OPT("Stiebler", "FixPatrolGridTableTypo", kBool, 1, stiebler.fixPatrolGridTableTypo, "1", "0", NR),
    CP_OPT("Stiebler", "FixNullGridPatrolData", kBool, 1, stiebler.fixNullGridPatrolData, "1", "0", NR),
    CP_OPT("Stiebler", "FixSurrenderTimer", kBool, 1, stiebler.fixSurrenderTimer, "1", "0", NR),
    CP_OPT("Stiebler", "FixFidoMidnightWindow", kBool, 1, stiebler.fixFidoMidnightWindow, "1", "0", NR),
    CP_OPT("Stiebler", "FixSpeechRepeat", kBool, 1, stiebler.fixSpeechRepeat, "1", "0", NR),
    CP_OPT("Stiebler", "FixSpeechVoicePrefix", kBool, 1, stiebler.fixSpeechVoicePrefix, "1", "0", NR),   // KRN-61
    CP_OPT("Stiebler", "FixFoggyStormsMonthWrap", kBool, 1, stiebler.fixFoggyStormsMonthWrap, "1", "0", NR),   // COL-29
    CP_OPT("Stiebler", "FixFoggyStormsRainTime", kBool, 1, stiebler.fixFoggyStormsRainTime, "0", "0", NR),   // COL-29 part 2 (default off: changes how often foggy storms last)
    CP_OPT("Stiebler", "FixFoggyStormsCycleRewind", kBool, 1, stiebler.fixFoggyStormsCycleRewind, "1", "0", NR),   // the FoggyStormsChangeHours cycle after loading an older save

    CP_OPT("Tycho", "MapBorderColor", kColor, 1, tycho.mapBorderColor, "0x222222f0", "0x222222f0", NR),
    CP_OPT("Tycho", "MapScaleLineColors", kColors, 4, tycho.mapScaleLineColors,
           "0x11111177,0x11111177,0x11111133,0x11111133", "0x11111177,0x11111177,0x11111133,0x11111133", NR),
    CP_OPT("Tycho", "MapScaleTextColors", kColors, 4, tycho.mapScaleTextColors,
           "0x222222ff,0x222222ff,0x222222ff,0x222222ff", "0x222222ff,0x222222ff,0x222222ff,0x222222ff", NR),
    CP_OPT("Tycho", "EquatorColor", kColor, 1, tycho.equatorColor, "0xbf1c1cff", "0xa0111177", NR),
    CP_OPT("Tycho", "GreenwichColor", kColor, 1, tycho.greenwichColor, "0x1c1cbfff", "0x1111a077", NR),
    CP_OPT("Tycho", "GridLineColors", kColors, 4, tycho.gridLineColors,
           "0x286c50ff,0x32805a8c,0x3c8a6450,0x32805a8c", "0x286c50ff,0x32805a8c,0x3c8a6450,0x32805a8c", NR),
    CP_OPT("Tycho", "GridLabelColors", kColors, 3, tycho.gridLabelColors,
           "0x111111ff,0x333333aa,0x333333aa", "0x111111ff,0x333333aa,0x333333aa", NR),
    CP_OPT("Tycho", "ToolDrawColors", kColors, 6, tycho.toolDrawColors,
           "0x881111fe,0x881111fe,0x881111fe,0x881111fe,0x881111fe,0x33333322",
           "0x881111fe,0x881111fe,0x881111fe,0x881111fe,0x881111fe,0x33333322", NR),
    CP_OPT("Tycho", "ToolDrawnColors", kColors, 4, tycho.toolDrawnColors,
           "0x55555588,0x55555588,0x55555588,0x55555588", "0x55555588,0x55555588,0x55555588,0x55555588", NR),
    CP_OPT("Tycho", "ToolHighlightColor", kColor, 1, tycho.toolHighlightColor, "0x333333dd", "0x333333dd", NR),
    CP_OPT("Tycho", "CourseHighlightColor", kColor, 1, tycho.courseHighlightColor, "0x114411fe", "0x114411fe", NR),
    CP_OPT("Tycho", "MapPaperOpacity", kInts, 2, tycho.mapPaperOpacity, "0x80,0x80", "0x80,0x80", 128.0f, 255.0f),
    CP_OPT("Tycho", "LongLabelColor", kColor, 1, tycho.longLabelColor, "0x1c1cbfff", "0x000000ee", NR),
    CP_OPT("Tycho", "LongLabelPos", kFloat, 1, tycho.longLabelPos, "30.0", "12.0", 0.0f, 1000.0f),
    CP_OPT("Tycho", "LatLabelColor", kColor, 1, tycho.latLabelColor, "0xbf1c1cff", "0x000000ee", NR),
    CP_OPT("Tycho", "LatLabelSetup", kInt, 1, tycho.latLabelSetup, "9", "6", 0.0f, 100.0f),
    CP_OPT("Tycho", "LatLabelPos", kFloat, 1, tycho.latLabelPos, "63.0", "20.0", 0.0f, 1000.0f),
    CP_OPT("Tycho", "ToolDecimals", kInts, 5, tycho.toolDecimals, "1,1,1,1,0", "1,1,1,1,0", 0.0f, 3.0f),
    CP_OPT("Tycho", "RulerRhombs", kBool, 1, tycho.rulerRhombs, "1", "1", NR),
    CP_OPT("Tycho", "ToolMarkSizes", kFloats, 6, tycho.toolMarkSizes, "8,5,5,12,8,12", "8,5,5,12,8,12", 0.0f, 100.0f),
    CP_OPT("Tycho", "MapRenderLimit", kInt, 1, tycho.mapRenderLimit, "2048", "1024", 1024.0f, 2048.0f),
    CP_OPT("Tycho", "NavMapNeedlessElement", kBool, 1, tycho.navMapNeedlessElement, "0", "1", NR),
    CP_OPT("Tycho", "ScopeReticleWidths", kFloats, 7, tycho.scopeReticleWidths, "1,0,1,0,1,0,0", "1,1,1,1,1,2,1", 0.0f, 10.0f),
    CP_OPT("Tycho", "SeaFoamMinWind", kFloat, 1, tycho.seaFoamMinWind, "5.0", "9.0", 0.0f, 9.0f),
    CP_OPT("Tycho", "UpgradeNoneStringId", kInt, 1, tycho.upgradeNoneStringId, "4100", "4100", 0.0f, 65535.0f),
    CP_OPT("Tycho", "MouseSlowdown", kFloat, 1, tycho.mouseSlowdown, "2.0", "1.0", 1.0f, 9.0f),

    CP_OPT("GWX", "ScreenshotFolder", kString, 1, gwx.screenshotFolder, "Screenshots\\", "", NR),
    CP_OPT("GWX", "LoadingPathDefault", kInts, 6, gwx.loadingPathDefault, "59,999,250,999,550,999", "59,690,250,690,550,690", NR),
    CP_OPT("GWX", "StopwatchActivationId", kInt, 1, gwx.stopwatchActivationId, "0x3F310005", "0", NR),
    CP_OPT("GWX", "UserFolderName", kString, 1, gwx.userFolderName, "KC", "SH3", NR),
    // IniParserFix: 1.4b's ini parser fixes (FileManager.dll, CPInterface.h); a file without the key reads its old name
    // IniNewSectionFix (Load).  On in every profile, also without the file or with [General] Enabled=0
    CP_OPT("GWX", "IniParserFix", kBool, 1, gwx.iniParserFix, "1", "1", NR),
};

const OptionDesc* Options(int* count)
{
    if (count)
        *count = sizeof(s_options) / sizeof(s_options[0]);
    return s_options;
}

// ---- warnings (kept, never shown in a message box: startup must not block) ----
enum { kMaxWarnings = 32 };
static char s_warnings[kMaxWarnings][160];
static int s_warningCount;

static void Warn(const char* section, const char* key, const char* what, const char* text)
{
    if (s_warningCount >= kMaxWarnings)
        return;
    char* w = s_warnings[s_warningCount++];
    // (sprintf with bounded fields: _snprintf is not among sh3.exe's imports) 21 + 16 + 32 + 32 + 40 < 160
    sprintf(w, "communitypatches.ini [%.16s] %.32s: %.32s (\"%.40s\")", section, key, what, text);
}

int WarningCount() { return s_warningCount; }
const char* Warning(int i) { return i >= 0 && i < s_warningCount ? s_warnings[i] : ""; }

// ---- parsers ----
static bool IsBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static char Lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

// Copy s without leading / trailing blanks into buf (and, if cutComment, without a `;` comment).
static void Trim(const char* s, char* buf, int size, bool cutComment)
{
    while (IsBlank(*s))
        s++;
    int n = 0;
    while (s[n] && !(cutComment && s[n] == ';') && n < size - 1)
        n++;
    while (n > 0 && IsBlank(s[n - 1]))
        n--;
    memcpy(buf, s, n);
    buf[n] = 0;
}

static bool EqualNoCase(const char* a, const char* b)
{
    while (*a && Lower(*a) == Lower(*b)) {
        a++;
        b++;
    }
    return Lower(*a) == Lower(*b);
}

bool ParseBool(const char* s, bool* out)
{
    static const char* const on[] = { "1", "true", "on", "yes" };
    static const char* const off[] = { "0", "false", "off", "no" };
    for (int i = 0; i < 4; i++) {
        if (EqualNoCase(s, on[i])) { *out = true; return true; }
        if (EqualNoCase(s, off[i])) { *out = false; return true; }
    }
    return false;
}

// unsigned digits in base 10 or 16 ("0x"); false on overflow past 32 bits or no digit
static bool ParseUnsigned(const char*& s, unsigned* out)
{
    unsigned base = 10, v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s += 2;
    }
    const char* start = s;
    for (;; s++) {
        unsigned d;
        char c = Lower(*s);
        if (c >= '0' && c <= '9') d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else break;
        if (v > (0xffffffffu - d) / base)
            return false;
        v = v * base + d;
    }
    *out = v;
    return s != start;
}

bool ParseInt(const char* s, int* out)
{
    bool neg = false;
    if (*s == '+' || *s == '-')
        neg = *s++ == '-';
    unsigned v;
    if (!ParseUnsigned(s, &v) || *s)
        return false;
    if (v > (neg ? 0x80000000u : 0x7fffffffu)) {
        if (neg || v > 0xffffffffu)
            return false;
        // a hex value with the top bit set (e.g. an id 0x8xxxxxxx) keeps its bit pattern
    }
    *out = neg ? -(int)v : (int)v;
    return true;
}

bool ParseColor(const char* s, unsigned* out)
{
    unsigned v;
    if (!ParseUnsigned(s, &v) || *s)
        return false;
    *out = v;
    return true;
}

bool ParseFloat(const char* s, float* out)
{
    bool neg = false;
    if (*s == '+' || *s == '-')
        neg = *s++ == '-';
    double v = 0.0;
    int digits = 0;
    for (; *s >= '0' && *s <= '9'; s++, digits++)
        v = v * 10.0 + (*s - '0');
    if (*s == '.') {
        double f = 0.1;
        for (s++; *s >= '0' && *s <= '9'; s++, digits++, f *= 0.1)
            v += (*s - '0') * f;
    }
    if (!digits)
        return false;
    if (*s == 'e' || *s == 'E') {
        s++;
        bool eneg = false;
        if (*s == '+' || *s == '-')
            eneg = *s++ == '-';
        int e = 0, ed = 0;
        for (; *s >= '0' && *s <= '9'; s++, ed++)
            if (e < 1000)
                e = e * 10 + (*s - '0');
        if (!ed)
            return false;
        for (; e > 0; e--)
            v = eneg ? v / 10.0 : v * 10.0;
    }
    if (*s)
        return false;
    if (v > 3.0e38)
        return false;
    *out = (float)(neg ? -v : v);
    return true;
}

int ParseList(int type, const char* s, void* out, int count)
{
    char item[64];
    int n = 0;
    for (;;) {
        const char* e = s;
        while (*e && *e != ',')
            e++;
        int len = (int)(e - s);
        if (len >= (int)sizeof(item) || n >= count)
            return -1;
        memcpy(item, s, len);
        item[len] = 0;
        char t[64];
        Trim(item, t, sizeof(t), false);
        bool ok;
        if (type == kFloats) ok = ParseFloat(t, (float*)out + n);
        else if (type == kInts) ok = ParseInt(t, (int*)out + n);
        else ok = ParseColor(t, (unsigned*)out + n);
        if (!ok)
            return -1;
        n++;
        if (!*e)
            break;
        s = e + 1;
    }
    return n;
}

// ---- applying values ----
// clamped == NULL: no clamping (the built-in defaults, e.g. the vanilla RepairFactor 1.0 below the ini range)
static float Clamp(float v, const OptionDesc& d, bool* clamped)
{
    if (clamped && d.lo <= d.hi) {
        if (v < d.lo) { *clamped = true; return d.lo; }
        if (v > d.hi) { *clamped = true; return d.hi; }
    }
    return v;
}

// Parse `text` into the option's field.  Returns false (field unchanged) on a malformed value; a value
// outside the range is clamped (and reported through *clamped; NULL: not clamped).
static bool Apply(const OptionDesc& d, const char* raw, CommunityPatchOptions& o, bool* clamped)
{
    char* field = (char*)&o + d.offset;
    char text[256];
    if (clamped)
        *clamped = false;
    if (d.type == kString) {
        Trim(raw, text, sizeof(text), false);
        if ((int)strlen(text) >= d.size && clamped)
            *clamped = true;
        strncpy(field, text, d.size - 1);
        field[d.size - 1] = 0;
        return true;
    }
    Trim(raw, text, sizeof(text), true);
    switch (d.type) {
    case kBool: {
        bool b;
        if (!ParseBool(text, &b))
            return false;
        *(bool*)field = b;
        return true;
    }
    case kInt: {
        int v;
        if (!ParseInt(text, &v))
            return false;
        if (d.lo <= d.hi)
            v = (int)Clamp((float)v, d, clamped);
        *(int*)field = v;
        return true;
    }
    case kFloat: {
        float v;
        if (!ParseFloat(text, &v))
            return false;
        *(float*)field = Clamp(v, d, clamped);
        return true;
    }
    case kColor: {
        unsigned v;
        if (!ParseColor(text, &v))
            return false;
        *(unsigned*)field = v;
        return true;
    }
    default: {          // lists: all elements or nothing
        unsigned tmp[16];
        if (d.count > 16 || ParseList(d.type, text, tmp, d.count) != d.count)
            return false;
        for (int i = 0; i < d.count; i++) {
            if (d.type == kFloats) ((float*)tmp)[i] = Clamp(((float*)tmp)[i], d, clamped);
            else if (d.type == kInts && d.lo <= d.hi) ((int*)tmp)[i] = (int)Clamp((float)((int*)tmp)[i], d, clamped);
        }
        memcpy(field, tmp, d.count * 4);
        return true;
    }
    }
}

static void SetAll(CommunityPatchOptions& o, bool gwx)
{
    memset(&o, 0, sizeof(o));
    for (int i = 0; i < (int)(sizeof(s_options) / sizeof(s_options[0])); i++)
        Apply(s_options[i], gwx ? s_options[i].gwx : s_options[i].vanilla, o, NULL);
}

void SetVanilla(CommunityPatchOptions& o) { SetAll(o, false); }
void SetGwxDefaults(CommunityPatchOptions& o) { SetAll(o, true); }

int Load(const char* iniPath, CommunityPatchOptions& o)
{
    s_warningCount = 0;
    SetVanilla(o);
    DWORD attr = GetFileAttributesA(iniPath);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
        return kFileMissing;
    SetGwxDefaults(o);
    static const char kMissing[] = "\x01";
    for (int i = 0; i < (int)(sizeof(s_options) / sizeof(s_options[0])); i++) {
        const OptionDesc& d = s_options[i];
        char buf[512];
        GetPrivateProfileStringA(d.section, d.key, kMissing, buf, sizeof(buf), iniPath);
        if (strcmp(buf, kMissing) == 0 && d.offset == offsetof(CommunityPatchOptions, gwx.iniParserFix))
            GetPrivateProfileStringA(d.section, "IniNewSectionFix", kMissing, buf, sizeof(buf), iniPath);   // its old name
        if (strcmp(buf, kMissing) == 0)
            continue;                       // key missing: GWX default stays
        if (d.offset == offsetof(CommunityPatchOptions, gwx.userFolderName) && !ValidUserFolderName(buf)) {
            // a name that is no single folder inside My Documents (or does not fit): the vanilla folder
            Warn(d.section, d.key, "invalid folder name, SH3 used", buf);
            strcpy(o.gwx.userFolderName, "SH3");
            continue;
        }
        bool clamped;
        if (!Apply(d, buf, o, &clamped))
            Warn(d.section, d.key, "malformed value, default kept", buf);
        else if (clamped)
            Warn(d.section, d.key, "value out of range, clamped", buf);
    }
    if (!o.general.enabled) {
        char logFile[sizeof(o.general.logFile)];
        memcpy(logFile, o.general.logFile, sizeof(logFile));
        SetVanilla(o);                      // Enabled=0: vanilla, but the log setting stays
        memcpy(o.general.logFile, logFile, sizeof(logFile));
        o.general.fileFound = true;
        return kDisabled;
    }
    o.general.fileFound = true;
    return kLoaded;
}

bool IsActSkipped(const char* fileName)
{
    const char* s = g_cp.general.skipActs;
    while (*s) {
        const char* e = s;
        while (*e && *e != ',')
            e++;
        char item[260], name[260];
        int len = (int)(e - s);
        if (len >= (int)sizeof(item))
            len = sizeof(item) - 1;
        memcpy(item, s, len);
        item[len] = 0;
        Trim(item, name, sizeof(name), false);
        if (name[0] && _stricmp(name, fileName) == 0)
            return true;
        if (!*e)
            break;
        s = e + 1;
    }
    return false;
}

bool ValidUserFolderName(const char* raw)
{
    char name[256];
    Trim(raw, name, sizeof(name), false);       // as Apply trims a string value
    int n = (int)strlen(name);
    if (n == 0 || n >= (int)sizeof(((CommunityPatchOptions*)0)->gwx.userFolderName))
        return false;                           // empty, or longer than the field holds (15 + 0)
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || strchr("\\/:*?\"<>|", c))
            return false;                       // a path separator, a drive, a wildcard, a control character
    }
    if (strcmp(name, ".") == 0 || strstr(name, ".."))
        return false;                           // ".", "..", or anything with ".." in it
    return true;
}

char* TrimIniName(char* s)
{
    if (!s || !g_cp.gwx.iniParserFix)
        return s;
    char* b = s;
    while (*b == ' ' || *b == '\t')
        b++;
    int n = (int)strlen(b);
    while (n > 0 && (b[n - 1] == ' ' || b[n - 1] == '\t'))
        n--;
    memmove(s, b, n);
    s[n] = 0;
    return s;
}

void* LoadAct(const char* fileName)
{
    if (IsActSkipped(fileName))
        return NULL;                        // CActLoader keeps NULL as it does for a failed load
    return LoadLibraryA(fileName);
}

static void WriteLog(const char* exeDir, int result)
{
    static const char* const kResult[] = { "communitypatches.ini not found: vanilla game",
                                           "communitypatches.ini: [General] Enabled=0: vanilla game",
                                           "communitypatches.ini loaded" };
    OutputDebugStringA(kResult[result]);
    OutputDebugStringA("\n");
    for (int i = 0; i < s_warningCount; i++) {
        OutputDebugStringA(s_warnings[i]);
        OutputDebugStringA("\n");
    }
    if (!g_cp.general.logFile[0])
        return;
    char path[MAX_PATH + 300];
    sprintf(path, "%.*s%.259s", MAX_PATH + 1, exeDir, g_cp.general.logFile);
    FILE* f = fopen(path, "w");
    if (!f)
        return;
    fwrite(kResult[result], 1, strlen(kResult[result]), f);
    fwrite("\n", 1, 1, f);
    for (int k = 0; k < s_warningCount; k++) {
        fwrite(s_warnings[k], 1, strlen(s_warnings[k]), f);
        fwrite("\n", 1, 1, f);
    }
    fclose(f);
}

void Startup(const char* exeDir)
{
    char dir[MAX_PATH + 2], path[MAX_PATH + 40];
    int n = (int)strlen(exeDir);
    if (n > MAX_PATH)
        n = MAX_PATH;
    memcpy(dir, exeDir, n);
    if (n && dir[n - 1] != '\\' && dir[n - 1] != '/')
        dir[n++] = '\\';
    dir[n] = 0;
    sprintf(path, "%scommunitypatches.ini", dir);  // dir <= MAX_PATH + 1 characters
    int result = Load(path, g_cp);
    WriteLog(dir, result);
    InterfaceStartup();         // our plugins' options, the cleared live state and the exported interface
                                // (CPInterface.cpp)
    // [GWX] IniParserFix: Data/Cfg/Sensors.cfg was read by a static constructor before WinMain, when FileManager
    // could not see the switch yet (no interface): read it again now that it can (Sensors/SensorParams.cpp)
    if (g_cp.gwx.iniParserFix)
        CP_ReloadSensorParams();
}

}   // namespace CommunityPatches
#endif  // CP_ENABLED
