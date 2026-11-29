// CPInterface.cpp -- the exe side of CPInterface.h: the exported CP_GetInterface and the plugin options
// (CPPluginOptions) filled from communitypatches.ini at start-up.  Spec: docs/community-patches/NATIVE_DLLS.md;
// notes and tests: docs/community-patches/N1.md, src/tests/CommunityPatches/test_cp_interface.cpp.
//
// The export is the only change outside the community-patch sections: link writes the export directory at
// the end of .rdata, inside the section's slack (build_cp.py checks that no reference symbol moves and that the
// export resolves to CP_GetInterface).  The live state is CP_SHARED (CPShared.h), defined here.
#ifdef CP_ENABLED
#include <string.h>
#include "CommunityPatches.h"
#include "CPShared.h"
#include "CPInterface.h"

// sh3.exe's player dials (Menu/Gui/GuiDials.h; 0x5543dc in 1.4b): only its address is used here
struct CGuiDials;
extern CGuiDials* g_pGuiDials;

// No dynamic initializers (CommunityPatches.cpp): all three are zero until InterfaceStartup runs, and
// CP_GetInterface returns NULL until then.
CPLiveState g_cpLive;
static CPPluginOptions s_pluginOptions;
static CPInterface s_interface;

namespace CommunityPatches
{

static unsigned char Flag(bool on) { return on ? 1 : 0; }

void PluginOptionsOf(const CommunityPatchOptions& o, CPPluginOptions* p)
{
    memset(p, 0, sizeof(*p));
    p->size = sizeof(*p);
    p->collisionDamageFactor = 1.0f;        // the vanilla factor (CPInterface.h: 1.0 = vanilla)
    // FileManager.dll, SH3Collisions.act, SimData.dll: [GWX] IniParserFix, a fix of 1.4b's ini parser that is on
    // in every profile (its vanilla value is 1), so it is passed on also without the file or with Enabled=0
    p->iniParserFix = Flag(o.gwx.iniParserFix);
    if (!o.general.enabled)
        return;                             // no communitypatches.ini or [General] Enabled=0: every feature off
    const CommunityPatchOptions::Hsie& h = o.hsie;
    const CommunityPatchOptions::Stiebler& s = o.stiebler;
    // EnvSim.act: the night factor only when the exe does not apply it itself ([HSie] NightVisionInExe=0)
    p->nightVisionFix = Flag(h.nightVisionFix && !h.nightVisionInExe);
    p->badWeatherFix = Flag(h.badWeatherFix);
    p->randomFirstWeatherPeriod = Flag(h.randomFirstWeatherPeriod);
    p->foggyStormsWeather = Flag(s.foggyStormsWeather);
    p->nightVisionFactor = h.nightVisionFactor;
    p->badWeatherMaxFogPeriods = h.badWeatherMaxFogPeriods;
    p->badWeatherMaxStormPeriods = h.badWeatherMaxStormPeriods;
    // SH3Collisions.act
    p->collisionDamageFactor = h.collisionDamageFactor;
    // SH3Sim.act
    p->externalTorpedoReload = Flag(h.externalTorpedoReload);
    p->internalTorpedoReload = Flag(h.internalTorpedoReload);
    p->wolfpackSensor = Flag(h.wolfpackMod);
    p->batteryFullDrain = Flag(h.batteryFullDrain);
    p->shipSpeedWind = Flag(s.shipSpeedWind);
    p->shallowWaterAsdic = Flag(s.shallowWaterAsdic);
    p->fixReloadDepthOwnBoat = Flag(h.fixReloadDepthOwnBoat);
    p->internalReloadMinDepth = h.internalReloadMinDepth;
    p->batteryMinDrainW = h.batteryMinDrainW;
    // SH3Sound.act
    p->smokeOnHorizonSpeech = Flag(s.smokeOnHorizon);
    p->fidoSpeech = Flag(s.airTorpedoFido);
    p->fixSpeechRepeat = Flag(s.fixSpeechRepeat);
    p->fixSpeechVoicePrefix = Flag(s.fixSpeechVoicePrefix);     // KRN-61
    // EnvSim.act (COL-29)
    p->fixFoggyStormsMonthWrap = Flag(s.fixFoggyStormsMonthWrap);
    p->fixFoggyStormsRainTime = Flag(s.fixFoggyStormsRainTime);     // COL-29 part 2
    p->fixFoggyStormsCycleRewind = Flag(s.fixFoggyStormsCycleRewind);   // the cycle after loading an older save
    // EnvSim.act: the parameters of FoggyStormsWeather (passed on as parsed, like the bad-weather numbers: unused
    // while the switch is off; Load has clamped them to the ini ranges)
    p->foggyStormsVariant = (unsigned char)(s.foggyStormsVariant == 1 ? 1 : 0);
    p->foggyStormsChangeHours = s.foggyStormsChangeHours;
    p->foggyStormsMinWind = s.foggyStormsMinWind;
    p->foggyStormsPolarMinWind = s.foggyStormsPolarMinWind;
    p->foggyStormsRainFogHours = s.foggyStormsRainFogHours;
    p->foggyStormsResetWind = s.foggyStormsResetWind;
    p->foggyStormsRainFogChanges = s.foggyStormsRainFogChanges;
    p->foggyStormsCalmWindMax = s.foggyStormsCalmWindMax;
    p->foggyStormsRerollWindMax = s.foggyStormsRerollWindMax;
    // FileManager.dll: "" = the original "SH3", also for a name Load rejected (it holds "SH3" then) and,
    // defensively, for any value that is no valid single folder name
    typedef char NameFits[sizeof(p->userFolderName) == sizeof(o.gwx.userFolderName) ? 1 : -1];
    const char* name = o.gwx.userFolderName;
    bool terminated = false;                // (a loop: memchr is not among sh3.exe's imports)
    for (int i = 0; i < (int)sizeof(o.gwx.userFolderName); i++)
        terminated = terminated || !name[i];
    if (terminated && ValidUserFolderName(name) && strcmp(name, "SH3") != 0)
        strcpy(p->userFolderName, name);
}

void InterfaceStartup()
{
    PluginOptionsOf(g_cp, &s_pluginOptions);
    memset(&CP_SHARED, 0, sizeof(CP_SHARED));   // no transfer, no request, asdic MinSurface 0 = off
    s_interface.size = sizeof(s_interface);
    s_interface.options = &s_pluginOptions;
    s_interface.live = &CP_SHARED;
    // the exe's own globals a plugin needs (live bytes 0x000-0x0ff: never cleared after start-up): the
    // player's dials, whose +0x10 is the depth gauge our SH3Sim reads (H.sie's SH3Sim: at 0x5543dc)
    CP_SHARED.guiDials = (void* const*)&g_pGuiDials;
    s_interface.version = CP_INTERFACE_VERSION;
}

}   // namespace CommunityPatches

// The export our plugins look up (CPFindInterface, CPInterface.h).  NULL before Startup.
extern "C" __declspec(dllexport) const CPInterface* __cdecl CP_GetInterface()
{
    return s_interface.version ? &s_interface : 0;
}
#endif  // CP_ENABLED
