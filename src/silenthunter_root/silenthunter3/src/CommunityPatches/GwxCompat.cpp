// GwxCompat.cpp -- TEMPORARY (GWX-DLL compatibility): fills the 0x63c000 block (GwxCompat.h) from the
// options, replacing what H.sie's hsie.act did with hsie.ini.  Remove when our own DLLs implement the
// DLL-side features; see docs/community-patches/PLAN.md "Temporary GWX-DLL compatibility and the
// native-DLL plan".
#ifdef CP_ENABLED
#include <string.h>
#include "GwxCompat.h"

#ifdef CP_GWX_COMPAT
#pragma data_seg(".gwx$b")          // image section .gwx; build_cp.py's pad (.gwx$a) in front puts it at 0x63c000
#endif
GwxBlock g_gwxBlock = { { 1.0f } }; // (initialised data; Fill writes the real values before any plugin loads)
#ifdef CP_GWX_COMPAT
#pragma data_seg()
#endif

namespace GwxCompat
{

static unsigned char Switch(bool on) { return on ? 0xFF : 0x00; }

void Fill(const CommunityPatchOptions& o)
{
    GwxPconst& c = g_gwxBlock.c;
    const CommunityPatchOptions::Hsie& h = o.hsie;
    const CommunityPatchOptions::Stiebler& s = o.stiebler;
    memset(&g_gwxBlock, 0, sizeof(g_gwxBlock));
    c.repairFactor = h.repairFactor;
    c.o2RenewableFactor = h.o2RenewableFactor;
    c.o2BottledFactor = h.o2BottledFactor;
    for (int i = 0; i < 3; i++) {
        c.dudImpact[i] = h.dudImpact[i];
        c.dudMagnetic[i] = h.dudMagnetic[i];
        c.dieselFactor[i] = h.dieselFactor[i];
        c.dieselExponent[i] = h.dieselExponent[i];
    }
    c.const098 = 0.98f;
    c.dudShowMessage = h.dudShowMessage ? 1 : 0;
    c.dieselPdso = h.dieselPdso;
    c.dieselPThreshold = h.dieselPThreshold;
    // SH3Collisions multiplies the player's collision damage by this whenever it is loaded: 1.0 = vanilla
    c.collisionDamageFactor = h.collisionDamageFactor;
    c.periscopeBlurKnots = h.periscopeBlurKnots;
    c.periscopeLowerKnots = h.periscopeLowerKnots;
    c.snorkelSlowWind = h.snorkelSlowWind;
    c.snorkelStopWind = h.snorkelStopWind;
    c.badWeatherMaxFogPeriods = h.badWeatherMaxFogPeriods;
    c.badWeatherMaxStormPeriods = h.badWeatherMaxStormPeriods;
    c.cloudRollMax = 1.9f;
    c.internalReloadMinDepth = h.internalReloadMinDepth;
    c.nightVisionFactor = h.nightVisionFactor;
    c.sunHigh = 0.0f;
    c.sunLow = -0.2588f;
    c.minusOne = -1.0f;
    c.extReloadFraction = 0.25f;
    c.heldMarker = 0x3f800001;
    c.wolfpackNear = 1000.0f;
    c.wolfpackFar = 6000.0f;
    c.wolfpackCertain = 10000.0f;
    // The version text H.sie's hsie.act checks (0x63cc00 "v 1.6B1") is deliberately absent: hsie.act must
    // never load into this exe (it would write hsie.ini values over these); [General] SkipActs skips it.
    const bool hs[22] = { h.realisticRepair, h.woRangeInaccuracy, h.wpRangeInaccuracy, h.snorkellingFix,
                          h.periscopesFix, h.hydrophoneFix, h.fogWarning, h.crashDiveBluesFix,
                          h.externalTorpedoReload, h.internalTorpedoReload, h.move1WOToBridge, h.oxygenSupply,
                          h.uTankerResupply, h.bduMessages, h.warNewsNoTCDrop, h.radarFix, h.wolfpackMod,
                          h.wolfpackLessReports, h.torpedoFailure, h.dieselDamageFix,
                          h.nightVisionFix && !h.nightVisionInExe,   // EnvSim scales the fog only if the exe does not
                          h.badWeatherFix };
    for (int k = 0; k < 22; k++)
        c.hsieSwitch[k] = Switch(hs[k]);
    c.minimumTCValue = s.minimumTCValue;
    c.stieblerSlider2 = 1.0f;
    const bool ss[13] = { s.camShip, s.surrenderOption, s.smokeOnHorizon, s.silentRunningSink,
                          s.shallowWaterAsdic, s.reduceShipSighted, s.changePatrolGrid, s.minimumTC,
                          s.bduMessageImprovement, s.nullGridFix, s.weatherMeter, s.airTorpedoFido,
                          s.radarOnTurms };
    for (int j = 0; j < 13; j++)
        c.stieblerSwitch[j] = Switch(ss[j]);
    // .pdata: all zero (no transfer, no request, asdic MinSurface 0 = off); SH3Sim writes its base itself
}

}   // namespace GwxCompat
#endif  // CP_ENABLED
