// GwxCompat.h -- TEMPORARY (GWX-DLL compatibility): the data block 0x63c000-0x63ffff that the GWX-patched
// plugins (SH3Sim.act, EnvSim.act, CameraBehavior.act, SH3Collisions.act, SH3Sound.act; built against
// H.sie's sh3.exe sections .pconst 0x63c000 / .pdata 0x63e000) read and write at fixed addresses.
// Remove when our own DLLs implement the DLL-side features through a real exported interface; see
// docs/community-patches/PLAN.md "Temporary GWX-DLL compatibility and the native-DLL plan".
//
// With CP_GWX_COMPAT (build_cp.py defines it unless --no-gwx-compat) the block is in the image section
// ".gwx" (.gwx$b behind build_cp.py's pad .gwx$a), which build_cp.py places so that the block is at
// VA 0x63c000 (it checks every field address below against the map).  Without it the block
// is ordinary data of the community-patch sections: the exe features keep working through CP_SHARED,
// the GWX-patched DLLs do not (use the Steam DLLs then).
// Layout and meaning: docs/community-patches/INVENTORY.md "The exe<->DLL interface".
#ifndef GWXCOMPAT_H
#define GWXCOMPAT_H

#include "CommunityPatches.h"

#pragma pack(push, 1)
// .pconst (0x63c000): H.sie's constants, the hsie.ini values (hsie.act used to write them), the option
// switches (0xFF on, 0x00 off) and sliders.  Written by GwxCompat::Fill at startup, read-only afterwards.
struct GwxPconst {
    float repairFactor;             // 0x63c000 Val1
    char  _pad004[0x074 - 0x004];
    float o2RenewableFactor;        // 0x63c074 H.sie slider 1
    float o2BottledFactor;          // 0x63c078 H.sie slider 2
    char  _pad07c[0x084 - 0x07c];
    float dudImpact[3];             // 0x63c084 Val3-5
    float dudMagnetic[3];           // 0x63c090 Val6-8
    float const098;                 // 0x63c09c 0.98 (exe constant)
    unsigned dudShowMessage;        // 0x63c0a0
    float dieselPdso;               // 0x63c0a4 Val9
    float dieselPThreshold;         // 0x63c0a8 Val10
    float dieselFactor[3];          // 0x63c0ac Val11-13
    float dieselExponent[3];        // 0x63c0b8 Val14-16
    float collisionDamageFactor;    // 0x63c0c4 Val17 (SH3Collisions)
    float periscopeBlurKnots;       // 0x63c0c8 Val18
    float periscopeLowerKnots;      // 0x63c0cc Val19
    float snorkelSlowWind;          // 0x63c0d0 Val20
    float snorkelStopWind;          // 0x63c0d4 Val21
    float badWeatherMaxFogPeriods;  // 0x63c0d8 Val22 (EnvSim)
    float badWeatherMaxStormPeriods;// 0x63c0dc Val23 (EnvSim)
    float cloudRollMax;             // 0x63c0e0 1.9 (EnvSim)
    float internalReloadMinDepth;   // 0x63c0e4 Val24 (SH3Sim)
    float nightVisionFactor;        // 0x63c0e8 Val2 (EnvSim)
    float sunHigh;                  // 0x63c0ec 0.0 (EnvSim)
    float sunLow;                   // 0x63c0f0 -0.2588 = sin(-15 deg) (EnvSim)
    char  _pad0f4[0x400 - 0x0f4];
    float minusOne;                 // 0x63c400 -1.0 (SH3Sim)
    char  _pad404[0x40c - 0x404];
    float extReloadFraction;        // 0x63c40c 0.25 (SH3Sim)
    char  _pad410[0x424 - 0x410];
    unsigned heldMarker;            // 0x63c424 0x3f800001 (SH3Sim: "transfer held by weather")
    char  _pad428[0x458 - 0x428];
    float wolfpackNear;             // 0x63c458 1000 (SH3Sim)
    float wolfpackFar;              // 0x63c45c 6000
    float wolfpackCertain;          // 0x63c460 10000
    char  _pad464[0xf00 - 0x464];
    unsigned char hsieSwitch[22];   // 0x63cf00 H.sie options selector (8/9: SH3Sim, 20/21: EnvSim)
    char  _padf16[0x1ef8 - 0xf16];
    float minimumTCValue;           // 0x63def8 Stiebler slider 1
    float stieblerSlider2;          // 0x63defc (read by nothing; 1.0)
    unsigned char stieblerSwitch[13];   // 0x63df00 Stiebler selector
    char  _pad1f0d[0x2000 - 0x1f0d];
};

// .pdata (0x63e000): live state exchanged between the exe and the patched DLLs.  Feature code reaches it
// through CP_SHARED (below), so the address dependency stays in this file.
struct GwxPdata {
    unsigned sh3simBase;            // 0x63e000 written by SH3Sim.act's entry hook
    char  _pad004[0x104 - 0x004];
    int   windSpeed;                // 0x63e104 exe: sea wind m/s, rounded (SH3Sim ship speed)
    char  _pad108[0x110 - 0x108];
    int   extReloadWeatherBlocked;  // 0x63e110 exe: weather blocks the external reload (SH3Sim)
    int   intReloadWeatherBlocked;  // 0x63e114 exe: wind blocks the internal reload (SH3Sim)
    int   missionFog;               // 0x63e118 exe: mission fog 0..3 (SH3Sim wolfpack sensor)
    char  _pad11c[0x138 - 0x11c];
    int   periscopeVibration;       // 0x63e138 exe: 1 = vibration on (CameraBehavior)
    char  _pad13c[0x140 - 0x13c];
    int   extReloadAbort;           // 0x63e140 exe: 2 = abort the current transfer (SH3Sim)
    int   extTransferState;         // 0x63e144 SH3Sim: 1 in progress, 3 held; exe clears it
    char  _pad148[0x158 - 0x148];
    int   intReloadState;           // 0x63e158 SH3Sim: 1 running, 2 paused
    char  _pad15c[0x174 - 0x15c];
    void* wolfpackTargets[2];       // 0x63e174 SH3Sim only (exe clears them at LoadScene)
    char  _pad17c[0x1002 - 0x17c];
    unsigned char smokeSpeechPending;   // 0x63f002 exe sets, SH3Sound reads / clears
    char  _pad1003[0x103b - 0x1003];
    float asdicMinSurface;          // 0x63f03b (unaligned) exe: MinSurface for the sea depth, 0 = off (SH3Sim)
    char  _pad103f[0x1082 - 0x103f];
    unsigned char playerSpeedOrder; // 0x63f082 exe: 1 = engine order from the player (SH3Sim)
    char  _pad1083[0x108a - 0x1083];
    unsigned char fidoSpeechPending;    // 0x63f08a exe sets, SH3Sound reads / clears
    char  _pad108b[0x2000 - 0x108b];
};

struct GwxBlock {
    GwxPconst c;                    // 0x63c000
    GwxPdata  d;                    // 0x63e000
};
#pragma pack(pop)

typedef char GwxPconstSize[sizeof(GwxPconst) == 0x2000 ? 1 : -1];
typedef char GwxPdataSize[sizeof(GwxPdata) == 0x2000 ? 1 : -1];

#define GWX_BLOCK_VA 0x63c000u      // checked by build_cp.py against the map

namespace GwxCompat
{
    void Fill(const CommunityPatchOptions& o);  // .pconst from the options (Startup); clears .pdata
}

extern GwxBlock g_gwxBlock;
#define CP_SHARED (g_gwxBlock.d)    // TEMPORARY (GWX-DLL compatibility): live exe<->DLL state

#endif
