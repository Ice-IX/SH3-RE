// CommunityPatchState.h -- the run-time state of the community-patch features (branch SH3-Community-Patches,
// docs/community-patches/PLAN.md, work package WP3).  Compiled only into the community-patch build.
//
// H.sie V16B1 kept his feature state in his `.pdata` section (0x63e100-0x63e1d8) and zeroed it at every
// CGameSim::LoadScene; Stiebler 4C kept his at 0x63f000-0x63f0ff (zeroed by the same loop in GWX, whose
// LoadScene cave clears 0x63e100-0x63feff) and a few persistent words at 0x63ff00.  This header gives that
// state names (INVENTORY.md: hsie.helper.state_init and the feature entries; the address of every field is
// in its comment).  The fields that our plugins read or write are NOT here: they live in CP_SHARED
// (CPShared.h, CPLiveState); the comments below say where (H.sie's / Stiebler's addresses).
//
// Ownership: WP3 owns this header.  Feature packages use the fields of their features; state that a
// package needs beyond these fields goes into the package's own TU (POD, static initialisation only) and
// is reset in the package's OnSceneLoad hook (CPHooks.h), which cp::hooks::SceneLoad calls after zeroing
// g_cps.hsie / g_cps.stiebler.  H.sie's persistent values stay in saved crew record 1 (HsieSaved below).
#ifndef COMMUNITYPATCHSTATE_H
#define COMMUNITYPATCHSTATE_H

struct CommunityPatchState
{
    // ------------------------------------------------------------------ H.sie V16B1 (.pdata 0x63e100..)
    // Zeroed at every CGameSim::LoadScene (hsie.helper.state_init); never saved.
    struct Hsie {
        // hsie.helper.weather_snapshot (CGameSim::IsInRange, WP3).  Also: CP_SHARED.windSpeed (0x63e104, int
        // wind m/s), .extReloadWeatherBlocked (0x63e110, the range test's result), .intReloadWeatherBlocked
        // (0x63e114, true by the wind test), .missionFog (0x63e118, CMission fog 0..3).
        float windSpeed;            // 0x63e100 sea wind m/s (CGameSim m_water.m_sea.m_windSpeed)
        float precipitation;        // 0x63e108 CGameSim::m_precipitation
        int   precipitationX2;      // 0x63e10c round(2 * m_precipitation)
        // hsie.fog_warning (WP5)
        int   fogPrev;              // 0x63e11c previous fog code
        // hsie.oxygen_supply (WP4)
        int   o2Activity;           // 0x63e120 activity level 0..3 (0.7 / 1.0 / 1.3 / 1.5)
        float o2LastPercent;        // 0x63e124 last reported O2 percent
        int   o2BottledLatch;       // 0x63e128 bottled-air message latch
        // hsie.helper.per_second_gate (WP3)
        float perSecondAcc;         // 0x63e12c real seconds since the last dispatcher run
        // hsie.crashdive_blues (WP5)
        unsigned char crashDivePrev;    // 0x63e130 previous Submarine +0x440 byte
        // hsie.move_1wo_to_bridge (WP4)
        unsigned char bridgePrev;       // 0x63e134 previous bridge-button state
        // hsie.periscopes (WP5): the blur flag is CP_SHARED.periscopeVibration (0x63e138)
        // hsie.snorkelling (WP5)
        unsigned snorkelCount;      // 0x63e13c seconds of snorkelling
        // hsie.external_torpedo_reload (WP5): the state S is CP_SHARED.extReloadAbort (0x63e140: 0 idle,
        // 1 reloading, 2 dive alarm wait, 3 held by weather), the event E is CP_SHARED.extTransferState (0x63e144)
        int   extDiveWait;          // 0x63e148 remaining dive wait (game seconds)
        int   extDiveRequest;       // 0x63e14c a dive was ordered during the transfer
        // hsie.internal_torpedo_reload (WP5): the per-tick event is CP_SHARED.intReloadState (0x63e158)
        int   intReloadNow;         // 0x63e150 state of the last second (0 idle, 1 running, 2 paused)
        int   intReloadPrev;        // 0x63e154
        // hsie.hydrophone_fix (WP5)
        int   hydSensorId;          // 0x63e15c id of the hydrophone sensor (recorded in IsHydrophoneOn)
        int   hydCount;             // 0x63e160 quiet seconds
        int   hydDeaf;              // 0x63e164 1 = hydrophone deaf
        // hsie.u_tanker (WP4)
        int   uTankerDockLatch;     // 0x63e168
        // hsie.radar_fix (WP5)
        int   radarInitDone;        // 0x63e16c the initial switch-off was done
        // hsie.wolfpack (WP6); the two SH3Sim targets are CP_SHARED.wolfpackTargets (0x63e174)
        int   wolfpackLaunchNow;    // 0x63e17c "launch now" override (never set by H.sie)
        int   wolfpackReportGap;    // 0x63e180 minutes between the previous and this contact report
        // hsie.helper.marker_units (WP3: cp::hooks::MarkerUnitCandidate; read by the wolfpack, WP6)
        int   markerPhase;          // 0x63e184 0 / 1 collecting / 2 done
        int   markerCount;          // 0x63e188
        void* markers[12];          // 0x63e190 CUnit* at the parking position
        // dispatcher telegraph sampler (WP3) and hsie.diesel_damage (WP5)
        float lastTC;               // 0x63e1d0 requested TC at the last diesel check
        float curTel;               // 0x63e1d4 telegraph of this second (also hydrophone)
        float prevTel;              // 0x63e1d8 telegraph of the second before
    } hsie;

    // ------------------------------------------------------------------ Stiebler 4C (.pdata 0x63f000..)
    // Zeroed at every CGameSim::LoadScene, as GWX's LoadScene loop does (0x63e100-0x63feff); some fields are
    // also reset at CGame::ClearSlots (stiebler.helper.mission_reset, WP7).  Never saved.
    struct Stiebler {
        // stiebler.cam_ship (WP8)
        unsigned char camSquadronSeen;  // 0x63f000
        unsigned char camPlaneCreated;  // 0x63f001
        // stiebler.smoke_on_horizon (WP8); the speech request is CP_SHARED.smokeSpeechPending (0x63f002)
        unsigned short smokeScanCount;  // 0x63f003 (write-only in the patch)
        unsigned smokeNowKey;           // 0x63f005 hour key now
        unsigned smokeLastKey;          // 0x63f009 hour key of the last smoke report
        unsigned short smokeFog;        // 0x63f00d
        // stiebler.surrender (WP7)
        unsigned char surrenderState;       // 0x63f011
        unsigned char surrenderFinalPage;   // 0x63f012
        unsigned short surrenderStartMinute;// 0x63f013
        unsigned char surrenderArmed;       // 0x63f015
        float surrenderHullPercent;         // 0x63f016
        unsigned short surrenderStartTotal; // 0x63f01d
        unsigned short surrenderSurvivors;  // 0x63f01f
        unsigned short surrenderDead;       // 0x63f021
        char* surrenderCrewLine;            // 0x63f023
        int   lastReportCase;               // 0x63f027 MisCmd::ExecuteCmd case of the last ReportContact
        // stiebler.silent_running (WP8)
        float silentRunningDepth;       // 0x63f02f
        // stiebler.shallow_water_asdic (WP8); the MinSurface is CP_SHARED.asdicMinSurface (0x63f03b)
        float asdicLastHeight;          // 0x63f037
        unsigned char asdicBand;        // 0x63f03f
        // stiebler.helper.game_hour_key (cp::core::GameHourKey writes it)
        unsigned hourKey;               // 0x63f040
        // stiebler.reduce_ship_sighted (WP8)
        unsigned shipSightedKey;        // 0x63f044 hour key of the last real TC drop
        // stiebler.change_patrol_grid (WP7)
        unsigned char gridRequestUsed;  // 0x63f048
        unsigned char gridReplyPending; // 0x63f049
        int   gridReplyId;              // 0x63f04a
        unsigned gridRequestKey;        // 0x63f04e
        char  gridName[5];              // 0x63f052 last assigned grid (GWX image "XXXX"; zero after LoadScene)
        // stiebler.minimum_tc (WP7)
        unsigned char minimumTCOn;      // 0x63f057 Shift+N toggle
        // stiebler.null_grid_fix (WP7)
        unsigned char nullGridOffset;   // 0x63f07a
        unsigned char nullGridYearClass;// 0x63f07b
        unsigned char nullGridType;     // 0x63f07c
        unsigned char nullGridFlotilla; // 0x63f07d
        char** nullGridPointer;         // 0x63f07e &CMisUnitsConfig::m_pszGrid
        // stiebler.ship_speed guard (WP8): CP_SHARED.playerSpeedOrder (0x63f082)
        // stiebler.air_torpedo_fido (WP8); the speech request is CP_SHARED.fidoSpeechPending (0x63f08a)
        int   fidoKind;                 // 0x63f083
        unsigned char fidoActive;       // 0x63f087
        unsigned short fidoStartMinute; // 0x63f088
        // stiebler.radar_on_turms (WP8)
        const char* radarTurmsSaved;    // 0x63f08b (GWX image "NULL" bytes; zero after LoadScene)
    } stiebler;

    // Stiebler's persistent words (0x63ff00..): NOT reset at LoadScene.
    struct StieblerKeep {
        unsigned char camCounter;       // 0x63ff00 CAM strike counter (ClearSlots sets 5)
        long* camPlanes;                // 0x63ff04 &squadron->m_nPlanes (SimData CAirSquadron)
        char* surrenderTitle;           // 0x63ff08 patched final-page title text
        char* surrenderHeading;         // 0x63ff0c patched final-page heading text
    } stieblerKeep;
};

extern CommunityPatchState g_cps;      // CPHsieCore.cpp; zero until the first LoadScene

// H.sie's persistent state in saved crew record 1 (hsie.helper.savegame_store): crew record 1 (g_crew[1],
// SCrewRec 0xe4 bytes, SH3/GameShared.h) is officer post 1, which H.sie assumes is never a real crew member;
// vanilla saves its Type / Grad / HealthStatus / Rank / Renown / Patrols fields in the crew file.  Kept so
// that GWX careers and saves stay compatible (user decision, PLAN.md).  cp::core::Saved() returns it.
struct HsieSaved {
    char  _pad00[0x02];
    char  nullGrid[5];              // +0x02 0x5f631e Stiebler's null-grid buffer (4 chars + NUL inside the name)
    char  _pad07[0x3c - 0x07];
    float o2RenewableDeficit;       // +0x3c 0x5f6358 "Renown": renewable-air deficit (hsie.oxygen_supply)
    int   uTankerLastDockDay;       // +0x40 0x5f635c "Patrols": day number of the last tanker docking (hsie.u_tanker)
    int   bduPendingReply;          // +0x44 0x5f6360 "Type": pending BdU reply string id, 0 = none (hsie.bdu_messages / wolfpack)
    int   bduLastTonnage;           // +0x48 0x5f6364 "Grad": tonnage at the last BdU patrol-report reply
    char  _pad4c[0x58 - 0x4c];
    int   wolfpackEpisode;          // +0x58 0x5f6374 "HealthStatus": episode word (count, required, fail bit 16)
    char  _pad5c[0x64 - 0x5c];
    int   wolfpackLastEpisodeDay;   // +0x64 0x5f6380 "Rank": day number of the last episode end
    char  _pad68[0xe4 - 0x68];
};
typedef char HsieSavedSize[sizeof(HsieSaved) == 0xe4 ? 1 : -1];

#endif
