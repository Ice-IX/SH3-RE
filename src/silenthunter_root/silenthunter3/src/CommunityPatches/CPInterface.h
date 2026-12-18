// CPInterface.h -- the interface between sh3.exe (community-patch builds) and our own plugins
// (CameraBehavior.act, EnvSim.act, SH3Collisions.act, SH3Sim.act, SH3Sound.act, FileManager.dll), which carry
// the plugin-side halves of H.sie's, Stiebler's and GWX's changes.  Spec: docs/community-patches/NATIVE_DLLS.md.
//
// sh3.exe (build_exe.py, every mode with CP_ENABLED) exports CP_GetInterface.  A plugin finds it with
//     GetProcAddress(GetModuleHandle(NULL), CP_INTERFACE_EXPORT)
// (GetModuleHandle(NULL) is the exe).  No export (the Steam / vanilla exe), a NULL result, a
// version the plugin does not know or a smaller size: every community-patch feature of the plugin stays off
// and the plugin is the original.  The exe reads communitypatches.ini once, at the start of WinMain, before it
// calls SetUserPath (FileManager) and before the .act plugins load; the plugins never read the ini themselves.
//
// The header is plain C / C++ (no exe or engine types) so that every plugin TU can include it.
#ifndef CPINTERFACE_H
#define CPINTERFACE_H

#define CP_INTERFACE_EXPORT  "CP_GetInterface"
#define CP_INTERFACE_VERSION 1

// The size checks below: Kernel.h's ENG_STATIC_ASSERT (repeated here: plain C / C++), which the layout probe (src/tests/layout) defines empty to read the sizes another target gives.
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif

#pragma pack(push, 4)
// The plugin-side options: the communitypatches.ini keys marked "(plugin)", as the exe parsed them (ini
// missing: all off, as vanilla).  Read-only for the plugins; valid for the whole run.  A switch is 0 or 1.
// New fields are added at the end only (the plugin checks `size`).
struct CPPluginOptions {
    unsigned size;                          // sizeof(CPPluginOptions) of the exe
    // ---- CameraBehavior.act: periscope vibration has no option of its own; the exe sets
    //      CPLiveState::periscopeVibration only when [HSie] PeriscopesFix is on
    // ---- EnvSim.act
    unsigned char nightVisionFix;           // [HSie] NightVisionFix && !NightVisionInExe
    unsigned char badWeatherFix;            // [HSie] BadWeatherFix
    unsigned char randomFirstWeatherPeriod; // [HSie] RandomFirstWeatherPeriod
    unsigned char foggyStormsWeather;       // [Stiebler] FoggyStormsWeather
    float nightVisionFactor;                // [HSie] NightVisionFactor
    float badWeatherMaxFogPeriods;          // [HSie] BadWeatherMaxFogPeriods
    float badWeatherMaxStormPeriods;        // [HSie] BadWeatherMaxStormPeriods
    // ---- SH3Collisions.act
    float collisionDamageFactor;            // [HSie] CollisionDamageFactor (1.0 = vanilla)
    // ---- SH3Sim.act
    unsigned char externalTorpedoReload;    // [HSie] ExternalTorpedoReload
    unsigned char internalTorpedoReload;    // [HSie] InternalTorpedoReload
    unsigned char wolfpackSensor;           // [HSie] WolfpackMod (the AI sensor part)
    unsigned char batteryFullDrain;         // [HSie] BatteryFullDrain
    unsigned char shipSpeedWind;            // [Stiebler] ShipSpeedWind
    unsigned char shallowWaterAsdic;        // [Stiebler] ShallowWaterAsdic (the exe also writes
                                            //   CPLiveState::asdicMinSurface only when it is on)
    unsigned char _padSim[2];
    float internalReloadMinDepth;           // [HSie] InternalReloadMinDepth (m)
    float batteryMinDrainW;                 // [HSie] BatteryMinDrainW (W)
    // ---- SH3Sound.act: the speech requests are live flags the exe sets only when the feature is on
    unsigned char smokeOnHorizonSpeech;     // [Stiebler] SmokeOnHorizon
    unsigned char fidoSpeech;               // [Stiebler] AirTorpedoFido
    // ---- FileManager.dll
    unsigned char _reservedFm;              // unused, always 0 (was [GWX] IniNewSectionFix / IniParserFix; since
                                            //   2026-11-29 [Stability] IniParserFix, read by the DLLs through the
                                            //   exe's SH3_StabilitySwitch): kept so that the layout stays
    unsigned char _padFm;
    char userFolderName[16];                // [Misc] UserFolderName ("" = the original "SH3"; the exe rejects
                                            //   names that would leave My Documents: then "")
    // ---- added 2026-11-26 (user decisions)
    unsigned char fixSpeechRepeat;          // [Stiebler] FixSpeechRepeat (SH3Sound: the line after a smoke / Fido
                                            //   substitution plays normally instead of the missing "WaO_K_Repeat")
    unsigned char fixReloadDepthOwnBoat;    // [HSie] FixReloadDepthOwnBoat (SH3Sim internal reload: 1 = each boat's
                                            //   own depth; 0 = H.sie / GWX: every boat uses the player's depth gauge,
                                            //   CPLiveState::guiDials)
    unsigned char fixSpeechVoicePrefix;     // [Stiebler] FixSpeechVoicePrefix (KRN-61, SH3Sound: the smoke / Fido
                                            //   substitution also for voice folders 10..100; added 2026-11-27 in
                                            //   the first pad byte, so the size stays 0x40)
    unsigned char fixFoggyStormsMonthWrap;  // [Stiebler] FixFoggyStormsMonthWrap (COL-29, EnvSim: Stiebler's 72-hour
                                            //   rain-fog window in real game hours; added 2026-11-27 in the last pad
                                            //   byte, so the size stays 0x40)
    // ---- added 2026-11-27 (the block grows to 0x44).  A2-CPK-14: CPFindInterface (below) refuses an options block
    // smaller than this struct, so with an older exe (its 0x40 block) a plugin built from this header finds no
    // interface at all and turns every community-patch feature off, not only this field.  (Every image of this
    // branch is built together, so both sides always agree.)
    unsigned char fixFoggyStormsRainTime;   // [Stiebler] FixFoggyStormsRainTime (COL-29 second part, EnvSim: the
                                            //   rain-fog start is stamped with the current game time)
    // ---- added 2026-11-28 (the block grows to 0x64): the parameters of [Stiebler] FoggyStormsWeather (EnvSim;
    // docs/community-patches/N3.md "Weather variants").  The exe passes them on as parsed (clamped to the ini ranges);
    // the defaults are Stiebler's / GWX's weather.  Unused while foggyStormsWeather is 0.
    unsigned char foggyStormsVariant;       // [Stiebler] FoggyStormsVariant: 0 = Stiebler's rules, 1 = OneAlex's
                                            //   (in the first of the three pad bytes)
    unsigned char fixFoggyStormsCycleRewind; // [Stiebler] FixFoggyStormsCycleRewind (EnvSim: a game time earlier than
                                            //   the cycle's last change, i.e. an older save loaded, makes a change due;
                                            //   added 2026-11-28 in the second pad byte, so the size stays 0x64)
    unsigned char _padEnd[1];
    int   foggyStormsChangeHours;           // [Stiebler] FoggyStormsChangeHours (0 = the mission's weather period)
    float foggyStormsMinWind;               // [Stiebler] FoggyStormsMinWind (m/s; 0 = not forced)
    float foggyStormsPolarMinWind;          // [Stiebler] FoggyStormsPolarMinWind (m/s)
    int   foggyStormsRainFogHours;          // [Stiebler] FoggyStormsRainFogHours (variant 0)
    float foggyStormsResetWind;             // [Stiebler] FoggyStormsResetWind (m/s; variant 0)
    int   foggyStormsRainFogChanges;        // [Stiebler] FoggyStormsRainFogChanges (variant 1; 1..100)
    int   foggyStormsCalmWindMax;           // [Stiebler] FoggyStormsCalmWindMax (m/s; variant 1; 0..15)
    int   foggyStormsRerollWindMax;         // [Stiebler] FoggyStormsRerollWindMax (m/s; variant 1; 0..15)
};
ENG_ASSERT_ARCH(sizeof(CPPluginOptions), 0x64, 0x64);   // (ints and floats: the same on both architectures)
#pragma pack(pop)

// The live state the exe and the plugins exchange (the exe reaches it as CP_SHARED, CPShared.h).  Its
// layout is that of H.sie's .pdata block (0x63e000 in GWX's sh3.exe; + the offset in the comments = H.sie's
// address).  The layout is kept although nothing reads the fixed addresses any more (the GWX-compatible
// build, which placed the block there for GWX's patched plugins, was dropped on 2026-11-27 and is on tag
// v1.3): our plugins and the exe agree on these offsets.  Fields marked NEW are ours.
#pragma pack(push, 1)
struct CPLiveState {
    unsigned _reserved000;          // 0x000 unused (GWX's SH3Sim.act wrote its image base here; v1.3 only)
    void**   sh3simTorpedoes;       // 0x004 NEW: our SH3Sim.act writes &g_apSimTorpedoes[0] (the exe's
                                    //   U-tanker check)
    void* const* guiDials;          // 0x008 NEW: the exe writes &g_pGuiDials (0x5543dc in 1.4b) at start-up;
                                    //   *guiDials + 0x10 = the player's depth gauge (m), what H.sie's SH3Sim read
    char  _pad00c[0x100 - 0x00c];
    char  _sceneStart[0x104 - 0x100];   // 0x100 the per-scene part starts here: 0x100..0x1eff are zeroed at
                                        //   every scene load (ResetSceneState, H.sie's state_init)
    int   windSpeed;                // 0x104 exe: sea wind m/s, rounded (SH3Sim ship speed)
    char  _pad108[0x110 - 0x108];
    int   extReloadWeatherBlocked;  // 0x110 exe: weather blocks the external reload (SH3Sim)
    int   intReloadWeatherBlocked;  // 0x114 exe: wind blocks the internal reload (SH3Sim)
    int   missionFog;               // 0x118 exe: mission fog 0..3 (SH3Sim wolfpack sensor)
    char  _pad11c[0x138 - 0x11c];
    int   periscopeVibration;       // 0x138 exe: 1 = vibration on (CameraBehavior)
    char  _pad13c[0x140 - 0x13c];
    int   extReloadAbort;           // 0x140 exe: 2 = abort the current transfer (SH3Sim)
    int   extTransferState;         // 0x144 SH3Sim: 1 in progress, 3 held; exe clears it
    char  _pad148[0x158 - 0x148];
    int   intReloadState;           // 0x158 SH3Sim: 1 running, 2 paused
    char  _pad15c[0x174 - 0x15c];
    void* wolfpackTargets[2];       // 0x174 SH3Sim only (exe clears them at LoadScene)
    char  _pad17c[0x1002 - 0x17c];
    unsigned char smokeSpeechPending;   // 0x1002 exe sets, SH3Sound reads / clears
    char  _pad1003[0x103b - 0x1003];
    float asdicMinSurface;          // 0x103b (unaligned) exe: MinSurface for the sea depth, 0 = off (SH3Sim)
    char  _pad103f[0x1082 - 0x103f];
    unsigned char playerSpeedOrder; // 0x1082 exe: 1 = engine order from the player (SH3Sim)
    char  _pad1083[0x108a - 0x1083];
    unsigned char fidoSpeechPending;    // 0x108a exe sets, SH3Sound reads / clears
    char  _pad108b[0x1f00 - 0x108b];
    char  _sceneEnd[0x2000 - 0x1f00];   // 0x1f00 end of the per-scene part: Stiebler's persistent words (kept)
};
#pragma pack(pop)
ENG_ASSERT_ARCH(sizeof(CPLiveState), 0x2000, 0x2010);   // (per architecture, D10: on x64 the pointers before 0x00c move every later field by 8, by 0x10 after wolfpackTargets: LAYOUT_TABLE.tsv)

struct CPInterface {
    unsigned version;                       // CP_INTERFACE_VERSION
    unsigned size;                          // sizeof(CPInterface) of the exe
    const CPPluginOptions* options;         // never NULL
    CPLiveState* live;                      // never NULL; zeroed at start-up, fields cleared at LoadScene
};
ENG_ASSERT_ARCH(sizeof(CPInterface), 0x10, 0x18);   // (per architecture, D10: two pointers)
typedef const CPInterface* (__cdecl* CPGetInterfaceFn)(void);

#ifdef __cplusplus
// For the plugins: the exe's interface, or NULL.  An exe without the export (Steam / vanilla) is remembered
// after the first call.  An exe with the export returns NULL until its start-up has read the ini
// (FileManager.dll is loaded before that: a static import of the exe), so a NULL from the export is asked again
// on the next call; a valid interface is kept (the exe never unloads).  An options block smaller than this
// header's CPPluginOptions (an older exe) is refused as a whole (A2-CPK-14): per-field size tests on the result
// cannot fail.
#include <windows.h>
inline const CPInterface* CPFindInterface()
{
    static const CPInterface* s_cp = 0;
    static CPGetInterfaceFn s_fn = 0;
    static bool s_looked = false;
    if (s_cp)
        return s_cp;
    if (!s_looked) {
        s_looked = true;
        s_fn = (CPGetInterfaceFn)GetProcAddress(GetModuleHandleA(NULL), CP_INTERFACE_EXPORT);
    }
    if (!s_fn)
        return 0;
    const CPInterface* cp = s_fn();
    if (cp && cp->version == CP_INTERFACE_VERSION && cp->size >= sizeof(CPInterface) && cp->options &&
        cp->live && cp->options->size >= sizeof(CPPluginOptions))
        s_cp = cp;
    return s_cp;
}
#endif

#endif  // CPINTERFACE_H
