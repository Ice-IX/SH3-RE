/* sh3mod.h -- the SH3-RE mod API: the one header a mod author needs.
 *
 * Design: docs/modernization/MOD_API_DESIGN.md.  Status: API 0.12; until 1.0 the table may
 * still change between minor versions.  Licence: MIT No Attribution, like the rest of the project, so a mod may
 * use any licence of its own.
 *
 * A mod is a DLL named <name>.sh3mod.dll, placed next to sh3.exe; its other files go into the folder <name>\ next
 * to it.  It exports
 *
 *     SH3MOD_EXPORT int SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info);     required
 *     SH3MOD_EXPORT void SH3Mod_Shutdown(void);                                    optional
 *
 * SH3Mod_Init fills in `info` and registers the mod's callbacks through `api`; it returns SH3MOD_OK, or anything
 * else to be unloaded again.  The x86 build of the game loads only 32-bit mods, the x64 build only 64-bit ones.
 *
 * Rules (design section 5.6):
 *  - Plain C, __cdecl, fixed-width types.  No C++ exceptions across the boundary, no CRT objects passed across.
 *    Strings are UTF-8 and valid for the duration of the call only.
 *  - One thread: every callback runs on the game's main thread, in load order.  An API call from another thread
 *    fails with SH3MOD_E_THREAD.  API calls are valid inside the mod's own callbacks and in SH3Mod_Init.
 *  - Every struct passed in either direction starts with its size; set it to sizeof before passing a struct in.
 *  - The table only grows: check api->size before calling a function newer than the version you need
 *    (SH3MOD_HAS(api, Function)).
 */
#ifndef SH3MOD_H
#define SH3MOD_H

#include <stddef.h>

#if defined(_MSC_VER) && _MSC_VER < 1600
typedef unsigned __int8  sh3u8;
typedef signed   __int32 sh3i32;
typedef unsigned __int32 sh3u32;
typedef signed   __int64 sh3i64;
typedef unsigned __int64 sh3u64;
typedef signed   __int32 sh3iptr;   /* (VC7.1 builds only x86) */
#else
#include <stdint.h>
typedef uint8_t  sh3u8;
typedef int32_t  sh3i32;
typedef uint32_t sh3u32;
typedef int64_t  sh3i64;
typedef uint64_t sh3u64;
typedef intptr_t sh3iptr;           /* pointer-sized: 32 bits in the x86 game, 64 in the x64 game */
#endif

#ifdef __cplusplus
#define SH3MOD_EXTERN_C extern "C"
#else
#define SH3MOD_EXTERN_C
#endif
#define SH3MOD_EXPORT SH3MOD_EXTERN_C __declspec(dllexport)
#define SH3MOD_CALL __cdecl

/* ------------------------------------------------------------------------------------------------ versions */
#define SH3MOD_API_VERSION_MAJOR 0
#define SH3MOD_API_VERSION_MINOR 13
#define SH3MOD_API_VERSION ((SH3MOD_API_VERSION_MAJOR << 16) | SH3MOD_API_VERSION_MINOR)

/* ------------------------------------------------------------------------------------------------ results */
#define SH3MOD_OK             0
#define SH3MOD_DEFAULT        1     /* a provider or filter: let the game's own logic decide this call */
#define SH3MOD_SUPPRESS       2     /* a provider or filter: drop this one (a message, a strike); only where its hook
                                     * says it takes it (0.4), elsewhere it counts as SH3MOD_DEFAULT */
#define SH3MOD_E_INVALID     -1     /* a bad argument: null pointer, unknown id, size too small */
#define SH3MOD_E_THREAD      -2     /* called from a thread other than the game's main thread */
#define SH3MOD_E_STATE       -3     /* not allowed here (outside the mod's callbacks, drawing outside SH3EV_RENDER) */
#define SH3MOD_E_REFUSED     -4     /* a claim or registration the host refused (see the mods log) */
#define SH3MOD_E_NOTFOUND    -5     /* a handle that no longer resolves, a name that doesn't exist */
#define SH3MOD_E_UNSUPPORTED -6     /* known id, not implemented in this build yet */
#define SH3MOD_E_PRESENTATION -7    /* a simulation call from a mod without SH3MOD_AFFECTS_SIM */

/* ------------------------------------------------------------------------------------------------ the mod */
#define SH3MOD_AFFECTS_SIM 0x1u     /* the mod changes the simulation: recorded in saves (design section 13) */

typedef struct SH3ModInfo {
    sh3u32 size;                    /* set by the game: sizeof(SH3ModInfo) as the game knows it */
    const char *name;               /* display name; the mod's id is its file name (<name>.sh3mod.dll) */
    const char *author;
    sh3u32 version;                 /* the mod's own version, recorded in saves for simulation mods */
    sh3u32 apiVersion;              /* set to SH3MOD_API_VERSION: a game of the same major runs the mod (an older
                                     * minor too: check newer functions with SH3MOD_HAS) */
    sh3u32 flags;                   /* SH3MOD_AFFECTS_SIM, ... */
    const char *const *after;       /* optional, null-terminated: mod ids this one must run after */
    const char *const *conflicts;   /* optional, null-terminated: mod ids that must not run together with it */
    const char *const *requiresOff; /* optional, null-terminated: game switches that must be off, "[Section] Key" */
} SH3ModInfo;

/* ------------------------------------------------------------------------------------------------ callbacks */
/* An event callback gets the payload of its event; the payload starts with its size (sh3u32). */
typedef void (SH3MOD_CALL *SH3EventFn)(void *user, const void *payload);

/* ------------------------------------------------------------------------------------------------ events */
/* Payload structs: see the SH3Ev* types below.  "(WP2)" = defined, not raised yet in this build. */
enum {
    SH3EV_FRAME = 1,                /* once per rendered frame, after the simulation           SH3EvFrame */
    SH3EV_SIM_STEP = 2,             /* once per simulation sub-step (CGameSim::Action)          SH3EvSimStep */
    SH3EV_LOGIC_STEP = 3,           /* once per mission-logic step                              SH3EvLogicStep */
    SH3EV_RENDER = 4,               /* during drawing, per layer                                SH3EvRender */
    SH3EV_DEVICE_LOST = 5,          /* the graphics device was lost (API 0.2; Alt+Tab in full screen) SH3EvHeader */
    SH3EV_DEVICE_RESET = 6,         /* the graphics device is back                              SH3EvHeader */
    SH3EV_MISSION_START = 7,        /* a mission, patrol or career start                        SH3EvMission */
    SH3EV_MISSION_END = 8,          /* the player left the mission                              SH3EvMission */
    SH3EV_SAVE_LOADED = 9,          /* a save was loaded (after SH3EV_MISSION_START)            SH3EvSave */
    SH3EV_SAVE_WRITTEN = 10,        /* a save was written                                       SH3EvSave */
    SH3EV_COMMAND = 11,             /* a game command was executed                              SH3EvCommand */
    SH3EV_KEY = 12,                 /* a key binding of this mod was pressed                    SH3EvKey */
    SH3EV_SHUTDOWN = 13,            /* the game is closing (before SH3Mod_Shutdown)             SH3EvHeader */
    SH3EV_SAVE_BEGIN = 14,          /* a save is about to be written: PutSaveData now           SH3EvSave */
    SH3EV_WEAPON_FIRED = 15,        /* a weapon was ordered to fire (also with nothing left)    SH3EvWeaponFired */
    SH3EV_EXPLOSION = 16,           /* a depth charge, bomb, shell or torpedo exploded          SH3EvExplosion */
    SH3EV_GROUP_ARRANGED = 17,      /* a group (convoy, column) was put in formation            SH3EvGroupArranged */
    SH3EV_WEATHER_CHANGED = 18,     /* the environment took new weather targets                 SH3EvWeatherChanged */
    SH3EV_ENV_INIT = 19,            /* the environment started: a new mission or a loaded save (0.2) SH3EvEnvInit */
    SH3EV_SHELL_IMPACT = 20,        /* a shell or bomb entered the water or struck something (0.3) SH3EvShellImpact */
    SH3EV_UI = 21,                  /* a mod's UI control was used (0.3; to its mod only)        SH3EvUi */
    SH3EV_UNIT_CONTROL_ENDED = 22,  /* the game ended a mod's control of a unit (0.3; to the owner) SH3EvUnitControlEnded */
    SH3EV_ROUND_LAUNCHED = 23,      /* a torpedo, depth charge, bomb or hedgehog bomb set off (0.4) SH3EvRoundLaunched */
    SH3EV_VIEW_CHANGED = 24,        /* the camera type or the 3D scene's showing changed (0.5)  SH3EvViewChanged */
    SH3EV_MAST_MOVED = 25,          /* a periscope or the snorkel started, stopped, broke the surface (0.5) SH3EvMastMoved */
    SH3EV_LIGHTNING = 26,           /* a lightning strike was placed in the scene (0.5)         SH3EvLightning */
    SH3EV_TORPEDO_HIT = 27,         /* a torpedo detonated, or struck a hull and failed (0.7)  SH3EvTorpedoHit */
    SH3EV_AIRSTRIKE = 28,           /* aircraft set out to attack a target (0.7; the server)    SH3EvAirStrike */
    SH3EV_AI_STATE = 29,            /* an AI ship's or aircraft's state changed (0.8)          SH3EvAIState */
    SH3EV_DAMAGE = 30,              /* a ship took a hit's or a collision's damage (0.8)        SH3EvDamage */
    SH3EV_CAMPAIGN_ACTION = 31,     /* a SpawnGroup, RemoveGroup or SetRoute was carried out (0.9) SH3EvCampaignAction */
    SH3EV_CREW_TICK = 32,           /* the crew's watch tick (every 600 game seconds) (0.10)     SH3CrewTick */
    SH3EV_CREW_CASUALTY = 33,       /* a crew member was wounded or lost (0.10)                 SH3EvCrewCasualty */
    SH3EV_REPAIRED = 34,            /* a compartment or an item was repaired (0.10)             SH3EvRepaired */
    SH3EV_PATROL_START = 35,        /* a career patrol starts from its base (0.10)              SH3EvPatrolStart */
    SH3EV_PATROL_END = 36,          /* the player ended a career patrol (0.10)                  SH3CareerPatrol */
    SH3EV_CAREER_SAVED = 37,        /* the career's files were written (0.10)                   SH3EvCareerSaved */
    SH3EV_RADIO_MESSAGE = 38,       /* a radio message went into the radio log (0.11)           SH3RadioIncoming */
    SH3EV_TC_CHANGED = 39,          /* the time compression changed (0.11)                      SH3EvTcChanged */
    SH3EV_MUSIC_CHANGED = 40,       /* a music track started (0.12)                             SH3EvMusicChanged */
    SH3EV_CAMERA_EVENT = 41,        /* the event camera started or ended an event view (0.12)   SH3EvCameraEvent */
    SH3EV_COUNT_ = 64               /* ids below this are reserved for events */
};

typedef struct SH3EvHeader { sh3u32 size; } SH3EvHeader;

typedef struct SH3EvFrame {
    sh3u32 size;
    float realDt;                   /* real seconds of this frame (the game clamps it to 1/6 s) */
    float timeCompression;          /* the current time compression */
    sh3i32 paused;
    sh3i32 windowActive;
} SH3EvFrame;

typedef struct SH3EvSimStep {
    sh3u32 size;
    float gameDt;                   /* game seconds of this sub-step: at most 1 (0 for the first step after loading) */
} SH3EvSimStep;

/* SH3EV_LOGIC_STEP: the mission logic (objectives, triggers, campaign traffic, air strikes, radio reports) runs once
 * every 91 game seconds, on every machine with the same random seed.  Raised after the step.
 * Loading a save rebuilds the mission by replaying its recorded history, and that runs every logic step since the
 * mission started again, during the load (before SH3EV_MISSION_START), with `replaying` set.  A simulation mod must
 * handle them as it did live (determinism); a presentation mod (a HUD, a logger) will usually skip them. */
typedef struct SH3EvLogicStep {
    sh3u32 size;
    float gameDt;                   /* game seconds the step covers (91) */
    sh3i32 date;                    /* mission date after the step, yyyymmdd */
    sh3i32 time;                    /* mission time after the step, hhmm */
    sh3i32 replaying;               /* 1: a step of a save's history, replayed while the save loads; 0: live */
} SH3EvLogicStep;

/* SH3EV_RENDER: one call per layer and rendered frame; the drawing calls are valid only inside it: the 2D ones
 * (DrawString, DrawRect, DrawLine, DrawImage) in the 2D layers, the 3D ones (Draw3DLines, Draw3DQuads,
 * Draw3DSprites) in the 3D layers (API 0.2).
 * 2D coordinates: pixels from the top left corner, x right, y down, in the layer's space of width x height:
 *   SH3RL_2D_HUD: the interface's layout (the size the game's menus are laid out in; with the Resolution options'
 *                 interface scaling it differs from the screen), so a mod's drawing scales and moves with the HUD;
 *   SH3RL_TOP:    the screen (the game's viewport).
 * The 3D layers come wherever the game draws its 3D scene (a mission's views, the museum, the event camera):
 *   SH3RL_3D_WORLD:   right after the scene's objects, the sea and the transparent ones, with the scene's camera,
 *                     its depth buffer and its fog; when the camera is at the water line the scene is drawn in two
 *                     passes (under the water, then above it) and the layer comes once in each (`underwater`);
 *   SH3RL_3D_OVERLAY: once, after the scene and its screen effects (night vision, fades excepted), before the
 *                     interface: over the scene, no depth test, no fog;
 *   SH3RL_3D_SKY:     the sky (API 0.7; only to mods built for 0.7 or later): right after the sky dome, before the
 *                     sun, the moon and the clouds (the transparent ones blend over it), with the camera that draws
 *                     the dome: the scene's, and the water's reflection's (`reflection`).  Depth-tested against what
 *                     is drawn before it, no depth write, no fog (only SH3D3_ADDITIVE has an effect); what is nearer
 *                     and drawn later covers it.  Points up to `skyRadius` metres from the camera are in front of the
 *                     dome; farther ones are hidden by it.  Not when the game does not draw the dome. */
enum SH3RenderLayer {
    SH3RL_3D_WORLD = 1,             /* in the scene, with its camera, depth and fog (API 0.2) */
    SH3RL_3D_OVERLAY = 2,           /* after the scene, before the interface (API 0.2) */
    SH3RL_2D_HUD = 3,               /* over the game's interface, under the mouse cursor */
    SH3RL_TOP = 4,                  /* over everything, the cursor included */
    SH3RL_3D_SKY = 5                /* the sky, after the dome (API 0.7; mods built for 0.7 or later) */
};
typedef struct SH3EvRender {
    sh3u32 size;
    sh3i32 layer;                   /* SH3RenderLayer */
    sh3i32 width, height;           /* the layer's 2D space: the interface layout (2D_HUD) or the screen (TOP); the
                                     * 3D layers: the viewport */
    /* ---- 0.2 */
    sh3i32 underwater;              /* SH3RL_3D_WORLD: 1 in the pass under the water line */
    /* ---- 0.7 */
    sh3i32 reflection;              /* SH3RL_3D_SKY: 1 in the water's reflection (a mirrored camera; its own picture) */
    float skyRadius;                /* SH3RL_3D_SKY: metres from the camera up to which points are in front of the
                                     * dome (and inside the camera's far plane) */
} SH3EvRender;

/* SH3EV_MISSION_START / SH3EV_MISSION_END.  START: the mission is loaded, a save's state included, and the first
 * frame is about to run.  END: the player leaves it for the menus (mission over, Escape, or a new load); the
 * simulation still exists during the call, and the queries, GetSaveData and GetUnitData still answer; the mission's
 * save data, unit controls, unit data and props go after it. */
enum SH3GameMode {
    SH3GM_SINGLE_MISSION = 0,       /* also a multiplayer game */
    SH3GM_CAREER = 1,
    SH3GM_ACADEMY = 2,
    SH3GM_MUSEUM = 3,
    SH3GM_REPLAY = 4,               /* a replay of a single mission */
    SH3GM_CAREER_REPLAY = 5,
    SH3GM_SINGLE_MISSION_SAVE = 6,  /* a single mission loaded from a save */
    SH3GM_CAREER_SAVE = 7           /* a career patrol loaded from a save */
};
typedef struct SH3EvMission {
    sh3u32 size;
    sh3i32 gameMode;                /* SH3GameMode */
    sh3i32 multiplayer;             /* 1 in a multiplayer game */
} SH3EvMission;

/* SH3EV_SAVE_BEGIN, SH3EV_SAVE_WRITTEN, SH3EV_SAVE_LOADED: an in-mission save (career patrol or single mission).
 * The game writes a save as <folder>\<name>.sav and companion files; the mods' save data and the list of
 * simulation mods go into <folder>\<name>.sh3mods next to them (design section 13).
 * SAVE_BEGIN comes right before the game writes the save: a mod puts its current state with PutSaveData then.
 * SAVE_WRITTEN comes after a successful save (nothing after a failed one).  SAVE_LOADED comes after
 * SH3EV_MISSION_START of a mission loaded from a save; GetSaveData returns the saved data from then on (and already
 * in that SH3EV_MISSION_START). */
#define SH3SAVE_MODS_DIFFER 0x1u    /* SAVE_LOADED: the save was made with other simulation mods, versions or tunables (the
                                       player was told once; the list is in SH3Mods.log) */
#define SH3SAVE_NO_RECORD   0x2u    /* SAVE_LOADED: the save has no readable mods file (saved without mods, by
                                       another build, or the file is damaged) */
typedef struct SH3EvSave {
    sh3u32 size;
    const char *folder;             /* the save's folder (the patrol folder of a career, or SingleMissions) */
    const char *name;               /* the save's name, without extension */
    sh3u32 flags;                   /* SH3SAVE_* */
} SH3EvSave;

/* SH3EV_COMMAND: after the game executed one command (from a key, the interface, a voice order, or a mod).
 * The ids and names are those of the game's command list (data/cfg/Commands_<language>.cfg). */
typedef struct SH3EvCommand {
    sh3u32 size;
    sh3i32 command;                 /* the command id */
    const char *name;               /* its name, e.g. "Periscope camera", or 0; valid during the call */
    sh3iptr param[3];               /* the command's parameters as posted */
} SH3EvCommand;

/* ------------------------------------------------------------------------------------------------ queries (0.1)
 * Positions: x / z are the game's map coordinates in metres (x east, z north), lon / lat in degrees (the game's
 * map has 120000 units to the degree in both directions); y is the height in metres, negative below the surface.
 * Queries about the mission (time, units, contacts) return SH3MOD_E_STATE outside a mission (before
 * SH3EV_MISSION_START, after SH3EV_MISSION_END). */

typedef sh3u32 SH3Unit;             /* a mission unit; 0 = none.  Stable for the mission, and across a save and load */
#define SH3_NO_UNIT 0u
typedef sh3u32 SH3Round;            /* a torpedo, depth charge, bomb or hedgehog bomb on its way (0.4); 0 = none.  Valid
                                     * while the round exists; never used again in the run */
#define SH3_NO_ROUND 0u

typedef struct SH3Time {
    sh3u32 size;
    sh3i32 year, month, day, hour, minute, second;   /* the game's date and time */
    double missionSeconds;          /* game seconds since the mission started */
    float timeCompression;          /* the current time compression (1 = real time) */
    sh3i32 paused;
    sh3i32 windowActive;
} SH3Time;

enum SH3UnitFlags {
    SH3UF_SPAWNED = 0x1,            /* the unit is in the 3D scene near the player (otherwise only a moving map point) */
    SH3UF_SUNK = 0x2,               /* booked as sunk */
    SH3UF_PLAYER = 0x4,             /* the player's own boat */
    SH3UF_HUMAN = 0x8,              /* a human player's boat (multiplayer) */
    SH3UF_SUBMARINE = 0x10,
    SH3UF_GROUP_LEADER = 0x20
};
typedef struct SH3UnitInfo {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 type;                    /* the game's unit type: 0..13 warships, 100..104 merchants (and more in some
                                     * mods' data), 200..203 submarines, 300..306 aircraft, 400..408 land units */
    sh3i32 side;                    /* 0 neutral, 1 Allies, 2 Axis (the mission file's values) */
    sh3u32 flags;                   /* SH3UnitFlags */
    char className[48];             /* e.g. "NKSClemson" */
    char name[48];                  /* the unit's name in the mission */
    char country[16];
    double x, z;                    /* map metres */
    double lon, lat;
    float y;                        /* height of the unit's origin */
    float heading;                  /* degrees, 0 = north, clockwise */
    float speed;                    /* knots: in the 3D scene (SH3UF_SPAWNED) the speed through the water, as
                                     * the game measures it; otherwise the ordered speed of the map point */
    SH3Unit groupLeader;            /* SH3_NO_UNIT when the unit is not in a group */
} SH3UnitInfo;

/* GetContact lists the player's current contacts (units the mission destroyed or removed are not listed, though the
 * map keeps a marker for them).  A group (a convoy, a task force) is one SH3CK_GROUP contact plus one
 * SH3CK_GROUP_MEMBER contact per unit seen; count kinds 1 and 2 for the units. */
enum SH3ContactKind {               /* the game's contact kinds */
    SH3CK_GROUP = 0, SH3CK_GROUP_MEMBER = 1, SH3CK_LOOSE_UNIT = 2, SH3CK_REPORTED_GROUP = 3
};
typedef struct SH3Contact {
    sh3u32 size;
    SH3Unit unit;                   /* the contacted unit, or SH3_NO_UNIT (a group, or the contact was lost) */
    sh3i32 kind;                    /* SH3ContactKind */
    sh3i32 side;
    sh3u32 sensorFlags;             /* the game's sensor flags of the last report */
    double x, z, lon, lat;          /* the last reported position */
    float heading, speed;           /* degrees, knots; -1000 = not measured */
    float age;                      /* game seconds since the last report */
} SH3Contact;

/* A weather state: the targets the environment moves to (clouds and fog blend over minutes, the wind drifts). */
typedef struct SH3Weather {
    sh3i32 clouds;                  /* 0 clear, 1 overcast, 2 rain clouds */
    sh3i32 precipitation;           /* 0 none, 1 light, 2 heavy (only under rain clouds) */
    sh3i32 fog;                     /* 0 none .. 3 heaviest (0..1 under clear or overcast skies, 1..3 under rain clouds,
                                     * 3 while it rains; 0.5: a provider with SH3WS_FOG_IN_RAIN, 0..3 under rain
                                     * clouds) */
    float windSpeed;                /* m/s */
    float windHeading;              /* degrees, 0..360 */
} SH3Weather;

/* The environment (step 2): the light, the sky and the weather as the game computed them this frame, after the mods'
 * filters. */
typedef struct SH3Environment {
    sh3u32 size;
    float lightLevel;               /* the simulation's light level, 0..about 1: the mean luminance of the scene's
                                     * ambient and sun lights (the AI treats below 0.21 as night); SH3F_AMBIENT_LIGHT */
    float sunAltitude;              /* degrees above the horizon, as the environment uses it (above the horizon
                                     * scaled by the environment's SunAltitudeAngleScale) */
    float moonAltitude;             /* degrees above the horizon */
    float moonPhase;                /* the lunation, 0..1: 0 new moon, 0.5 full moon; SH3F_MOON_PHASE */
    float moonIllumination;         /* the lit fraction of the disc, 0..1, from moonPhase */
    sh3i32 clouds;                  /* the cloud type drawn now (0..2; while it changes, the one it changes from) */
    float cloudWeather;             /* the cloud weather the colours use: 0..2, fractional while the clouds change */
    sh3i32 fog;                     /* the fog type blended from now (0..3) */
    float rainIntensity;            /* 0..1 */
    float windSpeed;                /* the wind now, m/s */
    float windHeading;              /* degrees */
    float stormFactor;              /* the season's storm value (0..1); lightning needs more than 0.5 and rain clouds */
    sh3i32 lightning;               /* 1 while the lightning effect is on (after SH3F_LIGHTNING) */
    SH3Weather target;              /* the weather it moves to (SH3EV_WEATHER_CHANGED) */
    /* ---- 0.2 (step 3); a mod built for 0.1 passes the smaller struct and gets the fields above */
    sh3i32 nearLand;                /* a land location with its own file (a harbour) is in the loaded terrain: the
                                     * game caps the target wind at 6 m/s while it is */
    sh3i32 weatherProvider;         /* 1 while a mod's weather provider (SH3OV_WEATHER) owns the weather */
    sh3u32 reportMask;              /* SH3WS_REPORT when the provider gave the three values below, else 0 */
    float airTemperature;           /* degrees Celsius (the game has no temperature: the provider's value) */
    float waterTemperature;         /* degrees Celsius */
    float pressure;                 /* hPa */
    /* ---- 0.5 (step 5B); a mod built for 0.2 to 0.4 gets the fields above */
    float sunAzimuth;               /* compass bearing of the sun, degrees (0 north, 90 east) */
    float moonAzimuth;
    float sunDirection[3];          /* unit vector towards the drawn sun (x east, y up, z north): the direction the sun
                                     * light comes from (at night held at the environment's lowest underwater angle) */
    float moonDirection[3];         /* unit vector towards the moon */
    /* ---- 0.13 (step 8); a mod built for 0.5 to 0.12 gets the fields above */
    float sunPosition[3];           /* the sky positions the environment places the sun and the moon at (scene units,
                                     * relative to the camera; their lengths are the environment's SunRadius and
                                     * MoonRadius): sunDirection and moonDirection are these normalised */
    float moonPosition[3];
    float sunLightHeight;           /* the y of the sun light's direction as the scene has it (the game's own "sun
                                     * height": the terrain copies it each frame), 1 without the light */
    sh3i32 cloudsFrom;              /* the cloud type the last cloud change started from (0 before the first; `clouds`
                                     * and target.clouds name the others) */
    float cloudTransition;          /* the cloud change's own progress, unclamped: -0.5 when a change starts, 1.5 and
                                     * above when it ends; it keeps its last value between changes (0 before the first
                                     * change of the mission).  cloudWeather is this clamped to 0..1, blended */
} SH3Environment;

typedef struct SH3CameraState {
    sh3u32 size;
    double x, z, lon, lat;          /* map position */
    float y;                        /* height */
    float rotation[9];              /* the engine's rotation matrix, row-major (Kernel Transform3D::m) */
    sh3i32 viewportWidth, viewportHeight;
} SH3CameraState;

/* SH3EV_KEY: delivered only to the mod that bound the key (BindKey), when the key goes down with exactly the bound
 * modifiers, while the game window is active and no text field has the keyboard. */
typedef struct SH3EvKey {
    sh3u32 size;
    sh3i32 binding;                 /* what BindKey returned */
    const char *name;               /* the binding's name as the mod gave it; valid during the call */
    sh3i32 key;                     /* the Windows virtual-key code */
    sh3u32 modifiers;               /* SH3KEY_CTRL | SH3KEY_SHIFT */
} SH3EvKey;

/* SH3EV_WEAPON_FIRED, SH3EV_EXPLOSION (step 2): raised by the simulation where the weapon runs (every unit, the
 * player's included).  Positions as the queries' (map metres; y the height, negative under water). */
enum SH3WeaponKind {
    SH3WK_DEPTH_CHARGE_RACK = 1,    /* a stern rack's drop order */
    SH3WK_DEPTH_CHARGE_THROWER = 2, /* a K-gun's throw order */
    SH3WK_HEDGEHOG = 3,             /* a hedgehog's salvo order */
    SH3WK_GUN = 4,                  /* a gun's salvo order (deck and flak guns, a ship's guns, star shells) */
    SH3WK_TORPEDO = 5,              /* a torpedo leaves its tube */
    SH3WK_BOMB = 6                  /* a bomb leaves its aircraft */
};
typedef struct SH3EvWeaponFired {
    sh3u32 size;
    sh3i32 kind;                    /* SH3WeaponKind */
    SH3Unit owner;                  /* the firing unit, or SH3_NO_UNIT (no mission record) */
    sh3i32 count;                   /* what the order fires (charges, rounds, salvos; 1 for a torpedo or bomb), after the
                                     * game limited it to the stock; 0: an attempt with nothing left (racks, K-guns, guns) */
    sh3i32 left;                    /* that ammunition's stock before the order, or -1 where the weapon counts none */
    SH3Round round;                 /* 0.4: the torpedo or bomb it set off; 0 for the other weapons (their rounds leave
                                     * one by one later: SH3EV_ROUND_LAUNCHED) and before 0.4 */
    double x, z;                    /* the firing unit's position */
    float y;
    float reserved2;                /* 0 */
} SH3EvWeaponFired;
enum SH3ExplosionKind { SH3XK_DEPTH_CHARGE = 1, SH3XK_BOMB = 2, SH3XK_SHELL = 3, SH3XK_TORPEDO = 4 };
typedef struct SH3EvExplosion {     /* a real detonation (a hedgehog's charges are depth charges; a torpedo that runs out
                                     * or a dud raises nothing) */
    sh3u32 size;
    sh3i32 kind;                    /* SH3ExplosionKind */
    SH3Unit owner;                  /* the unit that fired it, or SH3_NO_UNIT */
    SH3Unit hit;                    /* the unit it struck (contact or impact), or SH3_NO_UNIT */
    double x, z;                    /* where it exploded */
    float y;
    float radius;                   /* metres in which it damages units; 0: a shell (only what it struck) */
} SH3EvExplosion;

/* SH3EV_GROUP_ARRANGED, SH3F_GROUP_SPACING, SH3F_GROUP_SLOT (step 2): a group's formation is built when the mission or
 * the campaign places the group (when a mission starts or a save loads, and for campaign traffic later). */
enum SH3GroupRole {
    SH3GR_COLUMN = 1,               /* a unit of a column formation (formation 1 or 2) */
    SH3GR_CONVOY = 2,               /* a convoy's merchant (formation 0), in the grid */
    SH3GR_ESCORT = 3,               /* a convoy's escort, on the ring around the grid */
    SH3GR_AIR = 4                   /* a convoy's aircraft (unit types 300..306), on the outer ring */
};
typedef struct SH3GroupMember {
    SH3Unit unit;
    sh3i32 role;                    /* SH3GroupRole, 0: not placed by the formation */
    double x, z;                    /* map metres, after the formation */
} SH3GroupMember;
/* SH3EV_WEATHER_CHANGED (step 2): after the weather step, or the weather taken from the multiplayer host or from a
 * save being loaded (SH3Weather: with the environment query above). */
typedef struct SH3EvWeatherChanged {
    sh3u32 size;
    SH3Weather previous;            /* the targets before */
    SH3Weather weather;             /* the new targets (after SH3F_WEATHER_TRANSITION) */
    sh3i32 received;                /* 1: taken from the host or the save, 0: this machine's weather step */
} SH3EvWeatherChanged;
/* SH3EV_ENV_INIT (0.2): the environment has its start weather, at the first environment update of a mission: a new
 * mission's (from the mission), or a save's (the weather it was saved with).  After the weather provider's Init. */
typedef struct SH3EvEnvInit {
    sh3u32 size;
    sh3i32 load;                    /* 1: a save was loaded, 0: a new mission */
    sh3i32 date, time;              /* the environment's clock (GMT): yyyymmdd, hhmmss */
    double lon, lat;                /* the player's position, degrees */
    SH3Weather weather;             /* the targets now (after the provider's Init) */
    sh3i32 provider;                /* 1: a weather provider set the start weather */
} SH3EvEnvInit;
typedef struct SH3EvGroupArranged {
    sh3u32 size;
    SH3Unit leader;                 /* the group's leading unit (SH3UnitInfo.groupLeader of its members) */
    sh3i32 formation;               /* the group's category in the mission: 0 convoy, 1 and 2 columns */
    sh3i32 columns;
    float spacing;                  /* metres, after SH3F_GROUP_SPACING */
    sh3u32 count;
    const SH3GroupMember *members;  /* count entries, the leader's included; valid during the call */
} SH3EvGroupArranged;

/* ------------------------------------------------------------------------------------------------ actions (0.1)
 * (No member is named after a Windows macro, DrawText, LoadImage or PlaySound, so a mod may include windows.h.)
 * Colours are the game's own form, 0xRRGGBBAA (as in its menu and cfg files): SH3_RGBA(255, 255, 255, 255) is opaque
 * white. */
#define SH3_RGBA(r, g, b, a) ((sh3u32)(((sh3u32)(r) << 24) | ((sh3u32)(g) << 16) | ((sh3u32)(b) << 8) | (sh3u32)(a)))

typedef sh3u32 SH3Image;            /* an image loaded by LoadImageFile; 0 = none */

/* 3D drawing (API 0.2), inside SH3EV_RENDER's 3D layers.  A call's points are offsets in metres from an origin given
 * in map coordinates (x east, y up, z north: GetCamera's and the units' x / y / z), so a batch around the camera or a
 * unit keeps float precision anywhere on the map.  A colour's alpha blends (0: not drawn).  At most
 * SH3_DRAW3D_MAX vertices or sprites a call. */
typedef struct SH3Vertex3D {
    float x, y, z;                  /* metres from the origin */
    sh3u32 color;                   /* 0xRRGGBBAA */
    float u, v;                     /* texture coordinates (quads with an image: 0..1 over the image) */
} SH3Vertex3D;
typedef struct SH3Sprite3D {        /* a square facing the camera */
    float x, y, z;                  /* its centre, metres from the origin */
    float size;                     /* its side, metres */
    sh3u32 color;
} SH3Sprite3D;
enum SH3Draw3DFlags {
    SH3D3_FOG = 1,                  /* SH3RL_3D_WORLD: the scene's fog fades it with the distance (else none) */
                                    /* (SH3RL_3D_SKY: depth-tested, no depth write, no fog, whatever the flags) */
    SH3D3_NO_DEPTH_TEST = 2,        /* SH3RL_3D_WORLD: drawn over the scene (else hidden behind what is nearer) */
    SH3D3_DEPTH_WRITE = 4,          /* SH3RL_3D_WORLD: what it draws hides what a later call draws behind it */
    SH3D3_ADDITIVE = 8              /* added to the picture (light, glow) rather than blended over it */
};
#define SH3_DRAW3D_MAX 65536

enum SH3TextAlign { SH3TA_LEFT = 0, SH3TA_CENTER = 1, SH3TA_RIGHT = 2 };   /* about x */
#define SH3_DEFAULT_FONT (-1)       /* the font of the game's map labels */

enum SH3RadioFlags {
    SH3RADIO_SOUND = 0x1,           /* play the game's notice for a new radio message */
    SH3RADIO_DEFERRED = 0x2         /* (0.11) while the radio hears nothing (CanReceive), kept and delivered at the
                                     * first logic step it does; dropped at the mission's end, not saved */
};

enum SH3CrewStation {               /* who says a message-log line: the game's six message categories */
    SH3CREW_NONE = -1,              /* no crew member: always written */
    SH3CREW_HELM = 0, SH3CREW_NAVIGATION = 1, SH3CREW_WEAPONS = 2, SH3CREW_RADIO = 3, SH3CREW_SONAR = 4,
    SH3CREW_WATCH = 5
};

/* key modifiers of a binding (the game's own key bindings know Ctrl and Shift only) */
#define SH3KEY_CTRL  0x1u
#define SH3KEY_SHIFT 0x2u

enum SH3GameOption {                /* options the player sets in the game's own menus; values as there */
    SH3OPT_VOLUME_MASTER = 1,       /* 0..100: the audio settings' four volumes */
    SH3OPT_VOLUME_MUSIC = 2,
    SH3OPT_VOLUME_EFFECTS = 3,
    SH3OPT_VOLUME_SPEECH = 4,
    SH3OPT_VOLUME_HYDROPHONE = 5    /* 80..100: the hydrophone's gain in percent (the game keeps 0.8..1.0; the player's
                                     * keys change it by 1).  The game starts each patrol at 90 (when the boat's sonar
                                     * station first updates); a value a mod set is used there instead, for the rest of
                                     * the run.  Get: E_STATE without the player's submarine.  Set: also without one
                                     * (for the next mission) */
};

/* ------------------------------------------------------------------------------------------------ filters */
/* A filter adjusts one value the game computed (design 5.2).  Several mods on one filter are combined by the filter's
 * rule (design 10.2), never by passing values around in an order that depends on luck:
 *   MULTIPLY  each mod returns a factor (1 = no change); the factors multiply the game's value (order-free)
 *   MIN, MAX  each mod proposes a value; the lowest / highest proposal wins (order-free)
 *   CHAIN     each mod gets the value after the earlier mods, in load order
 *   REPLACE   one mod only: a second registration is refused
 * Simulation filters are refused to presentation mods (SH3MOD_E_PRESENTATION).  A filter whose hook is not in this
 * build yet answers SH3MOD_E_UNSUPPORTED (step 1 builds the machinery; the hooks come with the moon-mod filters). */
enum SH3FilterRule { SH3FR_MULTIPLY = 1, SH3FR_MIN = 2, SH3FR_MAX = 3, SH3FR_CHAIN = 4, SH3FR_REPLACE = 5 };
enum SH3FilterId {                  /* rule; "pres." = presentation (any mod may use it) */
    SH3F_AMBIENT_LIGHT = 1,         /* multiply: the light level the environment computed */
    SH3F_LIGHT_COLOR = 2,           /* chain: the scene lights' colour (ambient, sun / moon, sun reflection): they
                                     * light the 3D objects; the sky, clouds and sea take the colour tables'
                                     * colours (SH3F_ENV_COLOR) */
    SH3F_MOON_PHASE = 3,            /* replace: the moon phase for the sky and the light */
    SH3F_ENV_COLOR = 4,             /* chain: a colour of the environment's table (water, wake, fog, sky) */
    SH3F_CREW_FOG_DISTANCE_OBJECT = 5,  /* multiply: the visibility distance for objects */
    SH3F_CREW_FOG_DISTANCE_SEA = 6, /* multiply: the visibility distance at sea */
    SH3F_SENSOR_RANGE = 7,          /* multiply: one sensor check's range (the context names the sensor) */
    SH3F_CRASH_DIVE_DEPTH = 8,      /* min: the depth the player's crash dive goes to */
    SH3F_GROUP_SPACING = 9,         /* multiply: the spacing when a group arranges */
    SH3F_GROUP_SLOT = 10,           /* chain: one unit's slot in its group */
    SH3F_WEATHER_TRANSITION = 11,   /* chain: the weather step (when no weather provider owns the weather) */
    SH3F_LIGHTNING = 12,            /* chain: the lightning effect on or off */
    SH3F_CLOUD_TEXTURE = 13,        /* chain, pres.: the cloud texture of a weather type */
    SH3F_ENV_PROFILE = 14,          /* replace: the environment set (the sea type whose colour tables load) */
    SH3F_PRECIP_RENDER = 15,        /* chain, pres.: the rain drawing (on / off, colours, streak length) */
    SH3F_REPORT_TEXT = 16,          /* chain, pres.: a report's text before it is shown (weather, patrol, contact) */
    SH3F_AMBIENT_VOLUME = 17,       /* multiply, pres.: the ambient loops' level (sea, underwater, interior, ...) */
    SH3F_TEXTURE_LOAD = 18,         /* chain, pres.: the format a texture is loaded with */
    SH3F_FILE_OPEN = 19,            /* chain, pres.: the path a game file is opened from */
    SH3F_WAVE_PARAMS = 20,          /* chain (0.5): the sea's wave parameters, interpolated from the wave sets */
    SH3F_GAME_LENS_EFFECT = 21,     /* chain, pres. (0.5): the game's lens effect of this frame (drops, blur, glare) */
    SH3F_STARS = 22,                /* chain, pres. (0.5): the stars' brightness (f32; 0 none) */
    SH3F_CLOUD_LIGHT = 23,          /* chain, pres. (0.5): the light on the clouds (direction, colours) */
    SH3F_SUN_VISIBILITY = 24,       /* chain, pres. (0.5): the sun's disc and its halo glare this frame */
    SH3F_LIGHTNING_STRIKE = 25,     /* chain, pres. (0.5): one lightning strike: whether, where, which effect */
    SH3F_SENSOR_AVAILABLE = 26,     /* chain (0.7): whether a sensor can be used now (sh3i32: 1 yes, 0 no) */
    SH3F_SONAR_PING = 27,           /* chain, pres. (0.7): one escort's sonar ping heard aboard the player's boat */
    SH3F_CONTACT_REPORT = 28,       /* chain (0.7): the bearing and range the crew gives for a contact, the TDC's */
    SH3F_TORPEDO_FAILURE = 29,      /* chain (0.7): a torpedo's pistol as it is launched: arming, duds, prematures */
    SH3F_RELOAD_TIME = 30,          /* chain (0.7): the seconds a tube's load, a torpedo transfer, a gun's reload take */
    SH3F_AIRSTRIKE_ODDS = 31,       /* chain (0.7): the air strike odds: a side's level, a base and target's chance */
    SH3F_AIRSTRIKE_SIZE = 32,       /* chain (0.7): the aircraft of an air strike (sh3i32) */
    SH3F_AI_ORDER = 33,             /* chain (0.8): an AI ship's current order as it steers by it (SH3AIOrderEntry) */
    SH3F_UNIT_MAX_SPEED = 34,       /* min (0.8): an AI ship's top speed, knots (f32; only a lower one counts) */
    SH3F_DAMAGE = 35,               /* multiply (0.8): the damage a ship takes from a hit, a collision, the pressure */
    SH3F_COLLISION_DAMAGE = 36,     /* multiply (0.8): the force a collision or a grounding gives a ship */
    SH3F_SPAWN = 37,                /* chain (0.9): whether a unit or group comes into the 3D world now (sh3i32) */
    SH3F_CREW_FATIGUE = 38,         /* multiply (0.10): a crew member's fatigue change at the watch tick */
    SH3F_CREW_MORALE = 39,          /* multiply (0.10): a crew member's morale change from the boat's events */
    SH3F_CREW_EFFICIENCY = 40,      /* multiply (0.10): a crew category's strength (its work rate, 0..1) */
    SH3F_REPAIR_TIME = 41,          /* multiply (0.10): the time a repair takes (a factor, 1 the game's) */
    SH3F_RENOWN = 42,               /* multiply (0.10): the renown of a unit sunk or a patrol's bonus */
    SH3F_PROMOTION = 43,            /* chain (0.10): the crew's promotions a patrol earns (sh3i32) */
    SH3F_MEDAL = 44,                /* chain (0.10): the crew medals of one kind a patrol earns (sh3i32) */
    SH3F_PATROL_ORDERS = 45,        /* chain (0.10): which of the flotilla's five areas the next patrol gets (sh3i32) */
    SH3F_REFIT_TIME = 46,           /* multiply (0.10): the days in base between two patrols */
    SH3F_RADIO_MESSAGE = 47,        /* chain (0.11): a radio message's text before it goes into the radio log */
    SH3F_PLAYER_REPORT = 48,        /* chain (0.11): the BdU's answer to the player's patrol report (sh3i32) */
    SH3F_TC_CAUSE = 49,             /* min (0.11): the limit one of the game's causes puts on time compression (float) */
    SH3F_CAMERA = 50,               /* chain, pres. (0.12): a camera's field of view and depth when it is activated */
    SH3F_SEA_TILE_SCALE = 51,       /* chain, pres. (0.13): the size of the sea's wave tiles for the rest of a frame */
    SH3F_SCENE_LIGHT = 52,          /* chain, pres. (0.13): a scene light's colour and intensity as it is drawn */
    SH3F_PARTICLE_OPACITY = 53,     /* chain, pres. (0.13): the opacity a particle generator gives its new particles */
    SH3F_DETECTION_PARAMS = 54,     /* chain (0.13): an AI sensor's detection parameters (sim.cfg) in one check */
    SH3F_CREW_SENSOR_PARAMS = 55,   /* chain (0.13): a crew sensor's detection parameters (sensors.cfg) in one check */
    SH3F_UNIT_STEP = 56,            /* chain (0.13): how far a unit moves in one step of the simulation's integrator */
    SH3F_CRUSH_DEPTH = 57,          /* chain (0.13): the depth at which a ship's hull fails (float, metres) */
    SH3F_RAIN_FALL_SPEED = 58,      /* chain, pres. (0.13): the fall speed of the rain's drops (float) */
    SH3F_WEATHER_DUE = 59,          /* chain (0.13): whether a weather change starts this frame (sh3i32 0 / 1) */
    SH3F_WEATHER_START = 60,        /* chain (0.13): the targets a weather change starts from (SH3Weather) */
    SH3F_WIND_TARGET = 61,          /* chain (0.13): a weather change's wind target at the game's maximum clamp */
    SH3F_COUNT_ = 256               /* ids below this are reserved for filters */
};
/* The value and context types of the hooked filters (the hook table lists them per filter). */
typedef struct SH3LightColor {      /* SH3F_LIGHT_COLOR's value: a scene light's colour (0..1 per channel) */
    float r, g, b;
    float intensity;                /* the light's multiplier (the sun's "SunLightMultiplication") */
} SH3LightColor;
enum SH3LightKind { SH3LIGHT_AMBIENT = 0, SH3LIGHT_SUN = 1, SH3LIGHT_SUN_REFLECTION = 2 };
typedef struct SH3CtxLight {        /* SH3F_LIGHT_COLOR: set by the environment each update; the drawing and the
                                     * simulation (the light level, the visual sensors) use the result */
    sh3u32 size;
    sh3i32 light;                   /* SH3LightKind */
    float weather;                  /* the cloud weather the colour table was read for (0..; 2 and above: rain clouds) */
    float sunAltitude;              /* degrees, as SH3Environment */
} SH3CtxLight;
typedef struct SH3CtxMoon {         /* SH3F_MOON_PHASE (value: float, the lunation 0..1; a result outside 0..1 is
                                     * wrapped into it): asked when the environment recomputes the sky */
    sh3u32 size;
    sh3i32 year, month, day, hour, minute, second;  /* the environment's clock (GMT) */
} SH3CtxMoon;
enum SH3EnvColorSlot {              /* the colours of the environment's table (EnvColors, per weather and sun altitude) */
    SH3EC_CLOUDS = 1, SH3EC_FOG = 2, SH3EC_UNDERWATER_FOG = 3, SH3EC_WATER_LIGHT = 4, SH3EC_WATER_DARK = 5,
    SH3EC_UNDERWATER_UP = 6, SH3EC_UNDERWATER_DOWN = 8, SH3EC_SUN_LIGHT = 10, SH3EC_SUN_REFLECTION = 11,
    SH3EC_AMBIENT_LIGHT = 12, SH3EC_SUN = 13, SH3EC_SUN_HALO = 14, SH3EC_WAKE_ABOVE = 15, SH3EC_WAKE_UNDER = 16
};
typedef struct SH3CtxEnvColor {     /* SH3F_ENV_COLOR (value: sh3u32, the colour 0xRRGGBBAA): every read of the table */
    sh3u32 size;
    sh3i32 slot;                    /* SH3EnvColorSlot */
    float weather;                  /* as SH3CtxLight */
    float sunAltitude;              /* degrees */
} SH3CtxEnvColor;
typedef struct SH3CtxFog {          /* SH3F_CREW_FOG_DISTANCE_OBJECT / _SEA (value: float, the distance where the fog
                                     * is full, in the game's fog units; multiply by metresPerUnit for metres).  OBJECT:
                                     * the fog over objects, which the simulation's visual range follows (the AI's fog
                                     * term, the player's lookouts); SEA: the fog over the water surface (drawing).  Asked
                                     * at each environment update, after the game's own options (H.sie night vision) */
    sh3u32 size;
    float start;                    /* where the fog begins, same units; kept at most the distance a mod returns */
    float metresPerUnit;            /* 0 when not known (SEA without a camera) */
    sh3i32 fogType;                 /* (0.13) the fog type the environment's fog table blends from (0..3, as
                                     * SH3Environment.fog), read at this update */
} SH3CtxFog;
enum SH3SensorKind { SH3SK_VISUAL = 1, SH3SK_RADAR = 2, SH3SK_HYDROPHONE = 3, SH3SK_SONAR = 4, SH3SK_RADAR_WARNING = 5,
                     SH3SK_RADIO_DF = 6 /* (0.7: GetSensor only; the player's radio direction finder detects nothing) */ };
typedef struct SH3CtxSensor {       /* SH3F_SENSOR_RANGE (value: float, the sensor's maximum range in metres): once
                                     * per sensor and target in each detection check; the range test and the range
                                     * terms of the detection chance use the result */
    sh3u32 size;
    sh3i32 kind;                    /* SH3SensorKind */
    sh3i32 player;                  /* 1: a sensor of the player's boat (its crew), 0: an AI unit's */
    SH3Unit observer;               /* the unit that has the sensor */
    SH3Unit target;
    float distance;                 /* metres */
} SH3CtxSensor;
typedef struct SH3CtxSensorAvailable {  /* SH3F_SENSOR_AVAILABLE (simulation, 0.7; value: sh3i32, 1 the sensor can be
                                     * used now, 0 not).  The player's boat: once per frame for each sensor, the game's
                                     * value whether it works where it is now (an air sensor out of the water, the
                                     * hydrophone and the sonar in it, the sensor inside its mounting height window);
                                     * the crew, the damage and the station's switch still apply after it.  The result
                                     * decides the crew's detections with it and, for the hydrophone, whether the
                                     * player hears through it.  An AI unit: in each detection check (for each target),
                                     * the game's value whether the sensor is switched on; its arcs and the hull's
                                     * depth still apply after it.  A mod makes a sensor deaf (the hydrophone at speed)
                                     * or, for the AI, uses one the game has switched off */
    sh3u32 size;
    sh3i32 kind;                    /* SH3SensorKind */
    sh3i32 player;                  /* 1: a sensor of the player's boat, 0: an AI unit's */
    SH3Unit observer;               /* the unit with the sensor */
    sh3i32 slot;                    /* the sensor's slot, as SH3SensorInfo.slot */
    float height;                   /* the player: the sensor's height above the sea's mean level, metres (negative
                                     * under it); the AI: 0 */
    sh3i32 aboveWater;              /* the player: 1 while the sensor is above the waves at its place; the AI: 0 */
} SH3CtxSensorAvailable;
typedef struct SH3CtxCrashDive {    /* SH3F_CRASH_DIVE_DEPTH (value: float, the keel depth in metres the crash dive goes
                                     * to; the game's is the boat's CrashDepth setting): asked when the player's boat
                                     * is ordered to crash dive (by the player or the crew); the boat ignores the order
                                     * when its keel is already at or below the result.  (The AI's units never dive.) */
    sh3u32 size;
    float keelDepth;                /* the keel's depth now, metres */
    float seaFloorDepth;            /* the sea floor's depth under the boat, metres */
    float periscopeDepth;           /* (0.13) the boat's PeriscopeDepth setting, metres (the game's 12 without one) */
} SH3CtxCrashDive;
typedef struct SH3CtxGroup {        /* SH3F_GROUP_SPACING (value: float, metres between the formation's columns and rows;
                                     * the game's default formations use 500 for a convoy and 300 for a column group, a
                                     * mission's random group its own value): once per formation built */
    sh3u32 size;
    SH3Unit leader;
    sh3i32 formation;               /* as SH3EvGroupArranged */
    sh3i32 columns;
    sh3i32 units;                   /* units in the group */
    sh3i32 gameDefault;             /* (0.13) 1: the game's own default formation (a convoy's 500 m, a column group's
                                     * 300 m), 0: a mission's or a random group's spacing */
} SH3CtxGroup;
typedef struct SH3GroupSlot {       /* SH3F_GROUP_SLOT's value: metres from the leader, x to starboard, z ahead (the
                                     * formation before the game turns it to the leader's heading) */
    double x, z;
} SH3GroupSlot;
typedef struct SH3CtxGroupSlot {    /* SH3F_GROUP_SLOT: once per unit the formation places */
    sh3u32 size;
    SH3Unit leader;
    SH3Unit unit;
    sh3i32 formation;
    sh3i32 role;                    /* SH3GroupRole */
    sh3i32 column, row;             /* COLUMN, CONVOY: the unit's place in the grid; ESCORT, AIR: its place on the
                                     * ring (0..) and -1 */
    sh3i32 columns, rows;           /* the grid */
    float spacing;                  /* metres, after SH3F_GROUP_SPACING */
    /* ---- 0.13 */
    sh3i32 listIndex;               /* the unit's index in the list the game places from: CONVOY the merchants (the
                                     * leader first), COLUMN the group's units */
    sh3i32 listSize;                /* that list's size */
    sh3i32 unitType;                /* the unit's type as the mission lists it (SH3UnitInfo.type) */
    sh3i32 gameDefault;             /* as SH3CtxGroup */
    const char *unitName;           /* the unit's name in the mission (SH3UnitInfo.name, whole): valid during the
                                     * call, also while the mission loads, when GetUnit does not answer yet */
} SH3CtxGroupSlot;
typedef struct SH3CtxWeather {      /* SH3F_WEATHER_TRANSITION (value: SH3Weather, the new targets after the game's random
                                     * step and our native weather options): once per weather period, on the machine
                                     * that runs the weather (in multiplayer the host); the game's rules are applied to a
                                     * changed result (the ranges of SH3Weather; the wind at least 0) */
    sh3u32 size;
    SH3Weather previous;            /* the targets before the step */
    float minWindSpeed, maxWindSpeed;   /* the game's limits for its own step, m/s */
    float stormFactor;              /* as SH3Environment */
    float periodHours;              /* the weather period */
} SH3CtxWeather;
typedef struct SH3CtxLightning {    /* SH3F_LIGHTNING (value: sh3i32, 1 on, 0 off; the game's: rain clouds and a storm
                                     * factor above 0.5): at each environment update (the effect's flashes follow) */
    sh3u32 size;
    float cloudWeather;             /* as SH3Environment */
    float stormFactor;
} SH3CtxLightning;
typedef struct SH3CtxCloudTexture { /* SH3F_CLOUD_TEXTURE (presentation; value: char[128], the file the game loads,
                                     * e.g. "data/Misc/<name>.tga"): asked once per texture when the sky's clouds load
                                     * (each mission); a changed file is loaded under its own name */
    sh3u32 size;
    sh3i32 weather;                 /* the cloud type the texture is for (0..2), 3: the transition texture */
    const char *gameName;           /* the name in the scene's data; valid during the call */
    sh3i32 reason;                  /* 0.13: 0 the clouds' load; 1 a weather transition's end, asked for the two
                                     * weather types not shown then (0..2; the value is the file or loaded texture
                                     * of the type now, the game's own when unchanged since the load) */
} SH3CtxCloudTexture;
typedef struct SH3CtxEnvProfile {   /* SH3F_ENV_PROFILE (value: sh3i32, the sea type 0..255 whose sea and sky colour
                                     * tables load: Data/Env/Env.cfg [EnvColors] / [SkyColors] SeaTypeNN, sparse ids
                                     * (GWX and OneAlex: 00, 80, 150); a type whose two files are not there (no key, or a
                                     * missing file) is refused and the game's kept (SH3Mods.log says so); the game's:
                                     * the mission's SeaType, 0 in a career
                                     * patrol): once when a mission's scene loads (a new mission, a save, the museum),
                                     * so a change takes effect with the next load.  A simulation filter: the colour
                                     * tables set the scene's lights, which the AI's light level and the visual sensors
                                     * read */
    sh3u32 size;
    sh3i32 seaTypes;                /* Env.cfg's [Environment] SeaTypesNo (the sea-type map's count, not the colour
                                     * types: GWX's and OneAlex's say 1 and have 00, 80, 150) */
    double lon, lat;                /* the player's position, degrees */
    sh3i32 year, month, day;        /* the mission's date */
    sh3i32 reserved;                /* 0 */
} SH3CtxEnvProfile;
typedef struct SH3PrecipRender {    /* SH3F_PRECIP_RENDER's value (API 0.2) */
    sh3i32 draw;                    /* 1: the game draws its rain streaks, 0: none this frame (a mod drawing its own) */
    sh3u32 headColor, tailColor;    /* a streak's colour at its lower and upper end, 0xRRGGBBAA (Env.cfg [Rain]) */
    float lengthFactor;             /* times the drops' length (1: the game's; 0..; a value that is not finite: 1) */
    /* ---- 0.5 (step 5B); a handler built for 0.2 to 0.4 sees and changes the fields above, the kind stays */
    sh3i32 kind;                    /* SH3PrecipKind (the game's: rain) */
} SH3PrecipRender;
typedef struct SH3WaveParams {      /* SH3F_WAVE_PARAMS' value (0.5): the sea's parameters for the wind now, as the
                                     * environment interpolates them from its four wave sets (SH3WaveSet) */
    float scale[4];                 /* the waves' x, y (height), z and normal scale; x and z above 0 */
    float bumpAmplitude;            /* the bump map's amplitude */
    float fresnel;                  /* times the clouds' fresnel factor already */
    float largeWavesHarmonics;      /* 0..32; a change of more than 0.1 from the sea's count rebuilds its waves */
    float largeWavesCoef;
    float seaSpeed;
    float reflIntensity;            /* times the clouds' reflection factor already */
    float reflBias;
    float windCoef;                 /* the bump map's scroll speed per wind */
} SH3WaveParams;
typedef struct SH3CtxWaveParams {   /* SH3F_WAVE_PARAMS (simulation, 0.5): whenever the environment sets the sea's
                                     * parameters: while the wind now changes, when a provider sets the wind now or the
                                     * wave sets, and at a scene's load.  A simulation filter: the sea's heights are read
                                     * by the sensors (a periscope hidden by the waves) and the torpedoes (broaching).  A
                                     * result with a value that is not finite, a scale x or z not above 0, or harmonics
                                     * outside 0..32 is ignored */
    sh3u32 size;
    float windSpeed;                /* the wind now, m/s */
    sh3i32 lower, upper;            /* the two wave sets (0..3) interpolated */
    float t;                        /* 0 the lower set .. 1 the upper */
} SH3CtxWaveParams;
enum SH3LensEffectKind {            /* the game's post effect over the scene (CGameSim's; Env/effects.cfg) */
    SH3LE_NONE = 0, SH3LE_DROPLETS = 1 /* water on the lens after it broke the surface */, SH3LE_BLUR = 2 /* the blur of
    diving under */, SH3LE_GLARE = 3 /* the glare (Shift+PgUp / PgDn) */
};
typedef struct SH3LensEffect {      /* SH3F_GAME_LENS_EFFECT's value (0.5) */
    sh3i32 effect;                  /* SH3LensEffectKind; SH3LE_NONE: none this frame */
    float amount;                   /* 0..1 (the drops and the blur fade from 1 to 0) */
} SH3LensEffect;
typedef struct SH3CtxLensEffect {   /* SH3F_GAME_LENS_EFFECT (presentation, 0.5): once per drawn frame, before the scene is
                                     * drawn.  The result is drawn in this frame only: the camera's own effect timers go
                                     * on as the game's (the host puts the game's values back after the drawing).  A
                                     * result with an effect outside 0..3 or an amount that is not finite is ignored; the
                                     * amount is clamped to 0..1 */
    sh3u32 size;
    sh3i32 camera;                  /* SH3CameraType */
    sh3i32 underwater;              /* 1 when the eye is under water */
} SH3CtxLensEffect;
typedef struct SH3CtxStars {        /* SH3F_STARS (presentation, 0.5): the value is the stars' brightness, 1 - the sun's
                                     * light (0 by day, 1 at night): it scales their size.  0 draws none; up to 4.  By day
                                     * the game draws none: a value above 0 then draws them (their twinkle from the host's
                                     * own random numbers, not the game's) */
    sh3u32 size;
    float sunAltitude;              /* degrees, as SH3Environment */
    float moonAltitude;
    float moonPhase;                /* 0..1, as SH3Environment (the lit fraction: (1 - cos(2 pi phase)) / 2) */
} SH3CtxStars;
typedef struct SH3CloudLight {      /* SH3F_CLOUD_LIGHT's value: what the clouds' shader gets */
    float lightColor[3];            /* the directional light's colour, 0..1 (the game's: the sun light's) */
    float ambientColor[3];          /* added to it (the game's: the sky's cloud colour) */
    float lightScale;               /* the directional light's factor (the clouds' SunLightScale) */
    float direction[3];             /* towards the light (x east, y up, z north; the game's: the sun light's); the host
                                     * normalizes it */
} SH3CloudLight;
typedef struct SH3CtxCloudLight {   /* SH3F_CLOUD_LIGHT (presentation, 0.5): each time the clouds are drawn, in the scene
                                     * and in the water's reflection.  A result that is not finite or has no direction is
                                     * ignored */
    sh3u32 size;
    sh3i32 reflection;              /* 1 in the water's reflection */
    sh3i32 clouds;                  /* the cloud type drawn (0..2) */
} SH3CtxCloudLight;
typedef struct SH3SunVisibility {   /* SH3F_SUN_VISIBILITY's value */
    sh3i32 disc;                    /* 1 the disc is drawn (when above the horizon), 0 not */
    float halo;                     /* the halo glare's strength factor, 0..1 (the game: 1 times what shows of the sun) */
} SH3SunVisibility;
typedef struct SH3CtxSunVisibility {    /* SH3F_SUN_VISIBILITY (presentation, 0.5): once per drawn frame.  Without the disc
                                     * the glare fades out, as when something hides the sun */
    sh3u32 size;
    sh3i32 camera;                  /* SH3CameraType */
    float zoom;                     /* the camera's optical zoom (1 none) */
    sh3i32 underwater;              /* 1 when the eye is under water */
} SH3CtxSunVisibility;
typedef struct SH3LightningStrike { /* SH3F_LIGHTNING_STRIKE's value */
    float distance;                 /* metres from the player (the scene's origin) */
    float bearing;                  /* compass degrees (0 north, 90 east) */
    float height;                   /* metres */
    sh3i32 effect;                  /* the index of the effect object in the Flash controller's EffectNames */
    sh3i32 strike;                  /* 1 it is placed, 0 not (the game drops 70% of those outside the view) */
} SH3LightningStrike;
typedef struct SH3CtxLightningStrike {  /* SH3F_LIGHTNING_STRIKE (presentation, 0.5): after the game drew all its random
                                     * numbers for a strike (the time to the next, the effect, the distance, the
                                     * direction, the roll for one outside the view), also for one the game drops.  A
                                     * result that is not finite, farther than 100 km or with an effect outside the
                                     * list keeps the game's field.  The times and distances themselves are the tunables
                                     * Lightning.MinTime, MaxTime, MinDistance, MaxDistance, Height (simulation: they
                                     * change how often the game's random numbers are drawn) */
    sh3u32 size;
    sh3i32 effectCount;             /* the effects to choose from */
    sh3i32 inView;                  /* 1 when the game's position is in the camera's view */
    sh3i32 debugKey;                /* 1 for the Flash controller's debug key strike (straight north) */
} SH3CtxLightningStrike;
typedef struct SH3SonarPing {       /* SH3F_SONAR_PING's value */
    float volume;                   /* 0..100: the game's is 100 - 21 * distance / range (times 0.88..0.94 at random
                                     * when the escort is not "active"), +3 on the hydrophone */
    float interval;                 /* seconds to this escort's next ping: the game's is distance * 2 / 1482 + 1 (+2
                                     * when not active) */
    sh3i32 play;                    /* 1 the ping is heard, 0 not.  The game plays it only inside the boat and on the
                                     * hydrophone; a mod can silence a ping, not add one the game would not play */
} SH3SonarPing;
typedef struct SH3CtxSonarPing {    /* SH3F_SONAR_PING (presentation, 0.7): each time the one escort the player hears
                                     * pings (the game lets one pinging ship be heard: active pingers first, then the
                                     * nearest), after the game's random number for the volume.  A volume that is not
                                     * finite keeps the game's (others are clamped to 0..100); an interval that is not
                                     * finite or below 0.1 s keeps the game's.  The first ping after the escort finds
                                     * the boat comes at the game's interval */
    sh3u32 size;
    SH3Unit observer;               /* the pinging ship (its target is the player's boat) */
    float distance;                 /* metres */
    float range;                    /* the sonar's range, metres */
    sh3i32 active;                  /* the escort's contact flag the game's interval and volume use (1: no random dip,
                                     * 2 s sooner) */
    sh3i32 place;                   /* where the player listens: 3 inside the boat (or at the periscope), 4 on the
                                     * hydrophone; 1 / 2 outside (above / below the water: the game plays nothing) */
} SH3CtxSonarPing;
typedef struct SH3ContactReport {   /* SH3F_CONTACT_REPORT's value: the game's are the true values (the game adds no
                                     * error of its own).  A field not finite, a range beyond 1e7 m, an angle on the
                                     * bow past +-360 or a speed outside 0..100 keeps the game's */
    float bearing;                  /* degrees from the boat's bow, 0..360 */
    float range;                    /* metres */
    float angleOnBow;               /* the TDC only: degrees, as the game's TDC holds it */
    float speed;                    /* the TDC only: the contact's speed, as the TDC holds it */
} SH3ContactReport;
enum SH3ContactReportSite {
    SH3CR_NEW_CONTACT = 1,          /* the crew's report of a new contact (or a new sensor on one): the message log */
    SH3CR_WATCH_REPORT = 2,         /* the watch officer's report of the nearest contact, on the player's order */
    SH3CR_TDC = 3                   /* the TDC's observation of the target (the bearing; with the manual targeting off
                                     * or on the player's "send" order, the range, the angle on the bow and the speed) */
};
enum SH3ContactReportFields { SH3CRF_BEARING = 1, SH3CRF_RANGE = 2, SH3CRF_AOB = 4, SH3CRF_SPEED = 8 };
typedef struct SH3CtxContactReport {    /* SH3F_CONTACT_REPORT (simulation, 0.7): asked where the game gives the crew's
                                     * bearing and range for a contact (the TDC's values aim the torpedoes).  Only the
                                     * fields in `fields` are used; a field that is not finite keeps the game's, the
                                     * bearing is brought into 0..360, a range below 0 becomes 0.  At SH3CR_NEW_CONTACT
                                     * it is asked for each contact update the game looks at, before it decides whether
                                     * a report goes out */
    sh3u32 size;
    sh3i32 site;                    /* SH3ContactReportSite */
    sh3u32 fields;                  /* SH3CRF_* the game sets here */
    SH3Unit target;                 /* the contact's unit (SH3_NO_UNIT for a group or a random group) */
    sh3u32 sensorFlags;             /* the contact's sensor flags (SH3Contact.sensorFlags) */
} SH3CtxContactReport;
typedef struct SH3EvLightning {     /* SH3EV_LIGHTNING (0.5): once a strike is placed (a thunder sound may follow its
                                     * distance: sound covers about 343 m a second) */
    sh3u32 size;
    float distance, bearing, height;    /* as SH3LightningStrike */
    sh3i32 effect;
    sh3i32 inView;                  /* 1 when it is in the camera's view */
} SH3EvLightning;
/* SH3EV_TORPEDO_HIT (0.7): a torpedo detonated (its contact pistol on a hull, or the magnetic pistol: under a keel or
 * a premature), or it struck a hull and did not: the pistol failed (a dud) or it had not run its arming distance.
 * Raised on the machine that runs the torpedo (the host in a multiplayer mission), after the game's damage.  A failed
 * contact is raised for each 0.05 s step the torpedo touches the hull (a hard hit stops it: one). */
enum SH3TorpedoHitKind { SH3TH_DETONATED = 1, SH3TH_DUD = 2, SH3TH_UNARMED = 3 };
enum SH3TorpedoHitCause { SH3TC_CONTACT = 1, SH3TC_MAGNETIC = 2 };
typedef struct SH3EvTorpedoHit {
    sh3u32 size;
    sh3i32 kind;                    /* SH3TorpedoHitKind */
    sh3i32 cause;                   /* SH3TorpedoHitCause (a failed contact: CONTACT) */
    SH3Round round;
    SH3Unit owner;                  /* the unit that fired it, or SH3_NO_UNIT */
    SH3Unit target;                 /* the unit struck (the magnetic pistol: the one under it), or SH3_NO_UNIT */
    double x, z;                    /* where, map metres */
    float y;
    float damageBefore;             /* DETONATED on a unit: its damage 0..1 before and after; -1 when not known */
    float damageAfter;
    float impactCos;                /* a contact: the cosine of the angle between the torpedo's course and the hull's
                                     * normal (1 straight on, 0 a graze; the game's dud table goes by it); 0 magnetic */
} SH3EvTorpedoHit;
typedef struct SH3TorpedoPistol {   /* SH3F_TORPEDO_FAILURE's value: the game's pistol record */
    float armDistance;              /* metres run before the pistols are armed (the game's 150..400 by type) */
    float dudCos[4];                /* the dud table (-1..1): the first row whose dudCos is at or above the impact's cosine */
    float dudChance[4];             /* (SH3EvTorpedoHit.impactCos) gives the chance of a dud for that contact */
    float prematureRate;            /* the magnetic pistol's premature rate: per second the chance is about
                                     * rate * sea state (0..) * speed / range (knots, metres of the speed setting) */
    sh3i32 magnetic;                /* 1 the magnetic pistol (the player's pistol switch), 0 contact only */
} SH3TorpedoPistol;
typedef struct SH3CtxTorpedoFailure {   /* SH3F_TORPEDO_FAILURE (simulation, 0.7): once, as the torpedo starts its run
                                     * (it left the tube).  The game's record comes from the torpedo's type and the
                                     * date (the July 1943 pistol); with the realism option "dud torpedoes" off its
                                     * dud and premature chances are a quarter.  A field that is not finite, or a
                                     * chance outside 0..1, keeps the game's */
    sh3u32 size;
    SH3Round round;
    SH3Unit owner;                  /* the unit that fired it */
    sh3i32 torpedoType;             /* the game's type: 0 T I, 1 T I FaT, 2 T I LuT, 3 T II, 4 T III, 5 T III FaT,
                                     * 6 T III LuT, 7 T IV, 8 T V, 9 T XI, 10 T VII (as its .sim file) */
    sh3i32 dudTorpedoes;            /* 1 the realism option is on */
} SH3CtxTorpedoFailure;
enum SH3ReloadStage { SH3RS_TUBE = 1, SH3RS_TRANSFER = 2, SH3RS_GUN = 3, SH3RS_THROWER = 4, SH3RS_HEDGEHOG = 5 };
typedef struct SH3CtxReloadTime {   /* SH3F_RELOAD_TIME (simulation, 0.7; value: float, seconds at a full crew factor
                                     * of 1; the crew factor divides it after).  TUBE and TRANSFER (the player's
                                     * boat): asked each frame the load of a tube, or the move of a torpedo from the
                                     * outside store into the boat, runs on (the game's value: the boat's .sim load
                                     * times, x6 with the realism option "realistic reload"); GUN, THROWER, HEDGEHOG
                                     * (every unit): once as the reload starts.  A result that is not finite or below
                                     * 0 keeps the game's */
    sh3u32 size;
    sh3i32 stage;                   /* SH3ReloadStage */
    sh3i32 weapon;                  /* SH3WeaponKind */
    SH3Unit owner;
    sh3i32 index;                   /* TUBE, TRANSFER: 0 the bow room, 1 the stern; GUN: the ammunition (0 AP, 1 HE,
                                     * 2 AA, 3 star shell); else 0 */
    float crew;                     /* the crew factor now (0 none: the reload stalls) */
} SH3CtxReloadTime;

/* Air strikes (0.7).  The server runs them in the mission logic step (SH3EV_LOGIC_STEP's): every "Logic Steps Between
 * Air Sessions" steps (Data/Cfg/AirStrike.cfg) an air session, not in fog above AirStrike.FogLimit.  Two odds levels,
 * against the player's side ("enemy") and for it ("friendly"), fall by the attenuation each session (not below the
 * default probability) and rise to at least default + an increase while the player's boat is detected, when it sends
 * a radio message (enemy) or a contact report (friendly).  In a session each air base or carrier in range rolls once
 * for each enemy target within AirStrike.TargetRadius of a player: the chance is the level by the target's side times
 * the reach of the base's squadrons in range (planes, crew, distance), the base side's share of the bases, the night
 * modifier.  Within AirStrike.SubGroupRadius of a submarine group only type-301 squadrons fly, 8 to 12 planes; else
 * a random count up to half the target's group scaled by the distance and the crew.  The aircraft start
 * AirStrike.StartDistance out from the target towards the base. */
enum SH3AirOddsSite {               /* SH3CtxAirStrikeOdds.site */
    SH3AO_PAIR = 1,                 /* a base and a target's chance this session (value 0..: compared with a uniform
                                     * random number 0..1; with no squadron in range, kind and time, the game's 0
                                     * stays) */
    SH3AO_DECAY = 2,                /* a level after the session's attenuation (each session, both levels) */
    SH3AO_DETECTED = 3,             /* the enemy level, each logic step the player's boat is detected */
    SH3AO_RADIO = 4,                /* the enemy level, a radio message sent */
    SH3AO_REPORT = 5                /* the friendly level, a contact report sent */
};
enum SH3AirOddsLevel { SH3AL_ENEMY = 1, SH3AL_FRIENDLY = 2 };
typedef struct SH3CtxAirStrikeOdds {    /* SH3F_AIRSTRIKE_ODDS (simulation; value: float, 0 or above: a result below 0
                                         * or not finite keeps the game's) */
    sh3u32 size;
    sh3i32 site;                    /* SH3AirOddsSite */
    sh3i32 level;                   /* the level's SH3AirOddsLevel (PAIR: the target's: 0 for a target of neither
                                     * side, which takes the default probability) */
    SH3Unit base;                   /* PAIR: the air base or carrier; else SH3_NO_UNIT */
    SH3Unit target;                 /* PAIR: the target; else SH3_NO_UNIT */
    float before;                   /* the level before the change (PAIR: the level the chance used) */
    float floor;                    /* the default probability; DETECTED, RADIO, REPORT: default + the increase */
} SH3CtxAirStrikeOdds;
typedef struct SH3AirPair {         /* SH3OV_AIRSTRIKE's Pair and SH3F_AIRSTRIKE_SIZE's context */
    sh3u32 size;
    SH3Unit base;                   /* the air base or carrier */
    SH3Unit target;
    float distance;                 /* metres */
    float chance;                   /* this session's chance (after SH3F_AIRSTRIKE_ODDS) */
    float roll;                     /* the game's uniform random number 0..1 (a strike when below the chance) */
    sh3i32 squadrons;               /* the base's air group's squadrons now */
    sh3i32 inRange;                 /* those that reach the target and may fly */
    sh3i32 dark;                    /* 1 at night (the night modifier applied) */
    sh3i32 subGroupNear;            /* 1 a submarine group within AirStrike.SubGroupRadius of the target */
    sh3i32 gameStrike;              /* 1 the game's roll made a strike */
    sh3i32 squadron;                /* the game's squadron (an index into the air group), or -1 */
    sh3i32 planes;                  /* the game's aircraft count (Pair: after SH3F_AIRSTRIKE_SIZE), or 0 */
    sh3i32 squadronPlanes;          /* the game's squadron's aircraft, or 0 */
} SH3AirPair;
typedef struct SH3AirDecision {     /* Pair's answer, the game's in it */
    sh3i32 strike;                  /* 1 an air strike */
    sh3i32 squadron;                /* an index into the base's air group (-1: the first squadron in range; none, or
                                     * one without an aircraft class: no strike) */
    sh3i32 planes;                  /* 1..SH3_AIRSTRIKE_PLANES_MAX (outside: no strike) */
} SH3AirDecision;
#define SH3_AIRSTRIKE_PLANES_MAX 64
typedef struct SH3AirSession {      /* SH3OV_AIRSTRIKE's Session context */
    sh3u32 size;
    sh3i32 fog;                     /* the mission's fog (0..3 as the game rolls it) */
    sh3i32 fogLimit;                /* AirStrike.FogLimit: no session in more fog */
    sh3i32 stepsLeft;               /* logic steps to the game's next session, this one counted (0 or less: due; the
                                     * game counts no step in fog) */
    sh3i32 stepsBetween;            /* the configured steps between sessions */
    float enemyOdds, friendlyOdds;  /* the levels before this session's attenuation */
    float defaultOdds;              /* the default probability */
} SH3AirSession;
enum SH3AirStrikeSource { SH3AS_GAME = 1, SH3AS_OWNER = 2, SH3AS_SPAWN = 3 };
typedef struct SH3EvAirStrike {     /* SH3EV_AIRSTRIKE (0.7): on the server, as the aircraft are created */
    sh3u32 size;
    sh3i32 source;                  /* SH3AirStrikeSource: the game's roll, SH3OV_AIRSTRIKE's owner (it changed or made
                                     * the strike), SpawnAirStrike */
    SH3Unit base;
    SH3Unit target;
    sh3i32 squadron;
    sh3i32 planes;                  /* asked (fewer fly when the roster runs out of names) */
    sh3u32 seed;                    /* the strike's random seed (the clients build the same strike from it) */
    float distance;                 /* base to target, metres */
} SH3EvAirStrike;
enum SH3PrecipKind {                /* SH3PrecipRender.kind (0.5).  Only the drawing changes: the drops fall as the rain's
                                     * (their motion draws the game's random numbers, which a presentation filter must not
                                     * change) */
    SH3PK_RAIN = 0,                 /* streaks, head colour to tail colour */
    SH3PK_SNOW = 1,                 /* flakes: each drop a tenth of a streak long, in the head colour */
    SH3PK_OFF = 2                   /* none drawn (as draw 0) */
};
typedef struct SH3CtxPrecipRender { /* SH3F_PRECIP_RENDER (presentation, API 0.2): once per frame the rain is drawn
                                     * (rain clouds and a rain intensity above 0; not in the water's reflection) */
    sh3u32 size;
    float intensity;                /* the rain's intensity now, 0..1 (it fades in and out over the weather change) */
    sh3i32 drops;                   /* the streaks drawn this frame (intensity x Env.cfg DropsNumber) */
    float windSpeed;                /* the wind at sea, m/s */
    float windDirX, windDirZ;       /* the direction it blows towards (x east, z north) */
} SH3CtxPrecipRender;
enum SH3ReportKind {
    SH3RK_WEATHER = 1,              /* the watch officer's weather report (the message log; the "report weather" order) */
    SH3RK_PATROL = 2,               /* the patrol report the player sends (the radio log: date, position, torpedoes,
                                     * the sinkings) */
    SH3RK_CONTACT = 3               /* the crew's report on the current target (type, bearing, speed, aspect) */
};
typedef struct SH3CtxReport {       /* SH3F_REPORT_TEXT (presentation, API 0.2; value: char[4096], the text, lines
                                     * separated by '\n'): once per report, before it is shown; the result is cut to
                                     * maxLength characters (the game's buffer) */
    sh3u32 size;
    sh3i32 kind;                    /* SH3ReportKind */
    sh3i32 maxLength;
    /* WEATHER: the game's values behind the sentence (SEnvMgr::GetWeather; the first three are the indices of its
     * strings: fog 0 none .. 3 heavy, clouds 0 clear .. 2 overcast, precipitation 0 none .. 2 heavy) */
    sh3i32 fog, clouds, precipitation;
    sh3i32 windHeading;             /* degrees, where the wind comes from */
    float windSpeed;                /* m/s */
    /* PATROL */
    sh3i32 torpedoes;               /* aboard */
    sh3i32 tonnage;                 /* sunk this patrol, GRT */
    /* CONTACT */
    sh3i32 contactType;             /* 0 a ship, 1 a submarine */
    sh3i32 aspect;                  /* 0 broadside, 1 bow, 2 stern */
    sh3i32 bearing;                 /* degrees, relative to the player's bow */
} SH3CtxReport;
enum SH3AmbientSound {              /* SH3CtxAmbientVolume.sound: the player's ambient loops (SH3Sound's AmbientSound) */
    SH3AMB_SEA = 1,                 /* Ambient.OceanSkyline: outside above water (grows with the wind) */
    SH3AMB_UNDERWATER = 2,          /* Ambient.Underwater: outside below water */
    SH3AMB_INTERIOR = 3,            /* Ambient.Interior: inside the boat (and the periscope view) */
    SH3AMB_HYDROPHONE = 4,          /* Ambient.Hydrophone: listening on the hydrophone (falls with the depth) */
    SH3AMB_RADIO_ROOM = 5,          /* Ambient.RadioRoom (1.4b never sets its level) */
    SH3AMB_WIND = 6                 /* Ambient.Wind: the wind gusts (outside above water, wind over 5 m/s) */
};
typedef struct SH3CtxAmbientVolume {    /* SH3F_AMBIENT_VOLUME (value: float, the loop's level in percent, 100 normal):
                                     * when the game sets a loop's level (the cross-fade between the listening places
                                     * over four updates; the hydrophone's and the wind's every update), and at each
                                     * update while the level stands, so a factor that changes (with the depth, say)
                                     * takes effect without the game's next change.  The result is clamped to 0 and
                                     * up; the sound system clamps the final level to 100 */
    sh3u32 size;
    sh3i32 sound;                   /* SH3AMB_* */
    sh3i32 place;                   /* where the player listens: SH3AMB_SEA, _UNDERWATER, _INTERIOR or _HYDROPHONE */
    sh3i32 interior;                /* the camera is not an outside camera */
    float cameraHeight;             /* the camera's height above the sea's mean surface, metres (below 0: under water) */
    float depth;                    /* the player submarine's depth as the sound system has it, metres */
    float dataVolume;               /* (0.13) the loop's Volume in the sound data (percent; 0 without the loop): the
                                     * game's level is a factor on it */
} SH3CtxAmbientVolume;
/* SH3F_AMBIENT_LIGHT (value: float, the light level of SH3Environment; no context): once per frame.  It changes what
 * the AI's night rules see; the visual sensors read the scene's lights themselves (SH3F_LIGHT_COLOR). */

/* What a filter callback gets.  For MULTIPLY, *value is the mod's factor (a float or double as the filter's value,
 * starting at 1); for MIN / MAX the mod's proposal (starting at *current); for CHAIN / REPLACE the value itself
 * (starting at *current).  The value and context types of each filter are in the hook table (MOD_API_HOOKS.md). */
typedef struct SH3FilterArgs {
    sh3u32 size;
    sh3i32 filter;                  /* SH3FilterId */
    const void *context;            /* the filter's context struct */
    const void *original;           /* the game's value */
    const void *current;            /* the value after the earlier mods (MULTIPLY: the game's value times their factors) */
    void *value;                    /* in/out, see above */
} SH3FilterArgs;
/* returns SH3MOD_OK when *value applies, SH3MOD_DEFAULT to change nothing */
typedef int (SH3MOD_CALL *SH3FilterFn)(void *user, const SH3FilterArgs *args);

/* ------------------------------------------------------------------------------------------------ overrides */
/* An override hands a whole decision to one mod (design 5.3): one owner per role and scope, the first in load order
 * that claims it; a claim that overlaps an existing one is refused (logged: the user picks the owner by the order in
 * [Mods] Order).  The owner's callbacks may return SH3MOD_DEFAULT for a call, and the game's own logic runs for it.
 * The callbacks struct of each role is in the hook table; a role whose hook is not in this build yet answers
 * SH3MOD_E_UNSUPPORTED.  Roles affect the simulation unless marked "pres.".
 * The game draws first (0.4): where the decision a role takes over draws the game's random numbers, the game's own
 * code still runs with its draws and its result is in the callback's context; the owner's answer applies over it.
 * So the rest of the game sees the random sequence it would see without the mod, presentation roles included.  An
 * owner that needs random numbers of its own draws them with GetRandom, never through anything of the game's. */
enum SH3OverrideRole {              /* the scope fields a claim may use */
    SH3OV_WEATHER = 1,              /* -                     the weather generation */
    SH3OV_CAMPAIGN = 2,             /* -                     campaign traffic and events */
    SH3OV_UNIT_AI = 3,              /* side, class, units    an AI unit's decisions */
    SH3OV_WEAPON_GUIDANCE = 4,      /* weapon, side, units   how a torpedo, shell or bomb steers and arms */
    SH3OV_SENSOR = 5,               /* sensor, side, class   one sensor check's detection decision */
    SH3OV_DAMAGE = 6,               /* side, class           what a hit, explosion or collision does */
    SH3OV_CREW = 7,                 /* -                     the player's crew: fatigue, morale, qualifications */
    SH3OV_CAREER = 8,               /* -                     renown, promotions, medals, assignments */
    SH3OV_RADIO = 9,                /* -                     the radio traffic to the player */
    SH3OV_AIRSTRIKE = 10,           /* -                     when and how aircraft attack */
    SH3OV_TC_POLICY = 11,           /* -                     when and why time compression drops or is capped */
    SH3OV_MUSIC = 12,               /* - (pres.)             which music plays when */
    SH3OV_CAMERA_DIRECTOR = 13,     /* - (pres.)             event and cinematic cameras */
    SH3OV_COUNT_ = 256
};
#define SH3SCOPE_SIDE    0x1u
#define SH3SCOPE_CLASS   0x2u
#define SH3SCOPE_UNITS   0x4u
#define SH3SCOPE_WEAPON  0x8u
#define SH3SCOPE_SENSOR  0x10u
/* Part of the game a claim covers; a zero mask (or no scope at all) is everything.  Two scopes overlap unless a
 * field both restrict has different values (different sides, classes, weapons, sensors, or no unit in common). */
typedef struct SH3Scope {
    sh3u32 size;
    sh3u32 mask;                    /* SH3SCOPE_* */
    sh3i32 side;                    /* as SH3UnitInfo.side */
    const char *unitClass;          /* a unit class or type name, case-insensitive (copied by the host) */
    const SH3Unit *units;           /* a list of unit handles (copied by the host) */
    sh3u32 unitCount;
    sh3i32 weapon;                  /* a weapon type (hook table) */
    sh3i32 sensor;                  /* a sensor kind (hook table) */
} SH3Scope;

/* SH3OV_WEATHER (0.2): the weather provider.  The owner supplies the weather.  The game's own weather step still runs
 * (its random numbers are drawn, so the rest of the game sees the random sequence it would see without the mod) and
 * its result is offered in the context, but the provider's state is applied over it in the same frame, and its last
 * state again after every game step, so the game's targets never show.  SH3F_WEATHER_TRANSITION is not asked while a
 * provider owns the weather; SH3EV_WEATHER_CHANGED comes when the provider's state changes the targets.  The filters
 * on the weather's effects (the light, the fog distances, the sensors, the lightning) run on the provider's weather.
 * The game's rules still hold: the ranges of SH3Weather, the wind now within its limits, the target wind capped at
 * 6 m/s near a harbour (SH3WeatherCtx.nearLand).  Not in a multiplayer mission (the game's weather runs there).
 *   static SH3WeatherProvider p = { sizeof(p), 0, MyInit, MyUpdate, MyRelease };
 *   api->ClaimOverride(SH3OV_WEATHER, 0, &p, sizeof(p));          (in SH3Mod_Init) */
enum SH3WeatherStateMask {          /* SH3WeatherState.mask: the fields that apply */
    SH3WS_CLOUDS = 0x1,             /* weather.clouds */
    SH3WS_PRECIPITATION = 0x2,      /* weather.precipitation */
    SH3WS_FOG = 0x4,                /* weather.fog */
    SH3WS_WIND = 0x8,               /* weather.windSpeed, weather.windHeading: the target wind (the wind now turns and
                                     * changes towards it at the environment's WindHeadingChangeSpeed and
                                     * WindSpeedChangeSpeed) */
    SH3WS_WIND_NOW = 0x10,          /* windSpeedNow, windHeadingNow: the wind now, at once (the sea, the clouds, the
                                     * flags and the sound follow it) */
    SH3WS_WIND_LIMITS = 0x20,       /* minWindSpeed, maxWindSpeed: the wind now's limits (the game's: 0.45 m/s, 7.5
                                     * beyond 60 degrees latitude, and 15 m/s, set again every frame); kept until the
                                     * provider sets them again or the claim ends */
    SH3WS_LIGHTNING = 0x40,         /* lightning: the effect on (1) or off (0) instead of the game's rule (rain clouds
                                     * and a storm factor above 0.5); kept like the limits; SH3F_LIGHTNING runs after */
    SH3WS_WAVES = 0x80,             /* waves: the environment's four wave sets (read from Data/Env at each scene load,
                                     * so a provider sets them again in Init).  All four or none: every field finite,
                                     * the wind speeds strictly rising, the first set's scale[0] above 0, the
                                     * harmonics 0..32; else the sets are ignored (SetWeather: E_INVALID) */
    SH3WS_REPORT = 0x100,           /* airTemperature, waterTemperature, pressure: for the query and the reports only */
    /* ---- 0.5 (step 5B) */
    SH3WS_FOG_IN_RAIN = 0x200,      /* with SH3WS_FOG: the fog applies as given while it rains, 0..3 under rain clouds
                                     * (the game: 1..3, and 3 while it rains).  Without it the game's rule holds.  It goes
                                     * with the fog: a later SH3WS_FOG without it ends it; a claim's end or a new
                                     * mission too (after a load, give it again in Init).  The game's readers of the
                                     * fog then see the lower fog: aircraft fly in rain at fog 0 or 1 (the mission's air
                                     * patrols stay down above fog 1), and the community patches' fog readers (the
                                     * wolfpack sensor, the fog warnings, the weather meter) read it too */
    SH3WS_PRECIP_INTENSITY = 0x400  /* precipIntensity: the rain's target intensity 0..1 (the rain fades to it at the
                                     * environment's IntensityChangeSpeed), instead of the precipitation level's 0, 0.5
                                     * or 1.  The level follows it (0 at 0, 1 below 0.75, else 2; the reports, the fog
                                     * rule and the saves use the level).  Only under rain clouds; it wins over
                                     * SH3WS_PRECIPITATION, and a later SH3WS_PRECIPITATION without it ends it */
};
typedef struct SH3WaveSet {         /* one of the environment's wave sets (Env data "WavesProperties"); the sea takes
                                     * the two sets around the wind now and interpolates by the wind speed */
    float windSpeed;                /* m/s where this set applies fully; the four sets in rising order */
    float scale[4];                 /* the waves' x, y (height), z and normal scale */
    float bumpScale[3];             /* the bump map's u, v and amplitude */
    float fresnel;
    sh3i32 largeWavesHarmonics;     /* a change of the interpolated count rebuilds the sea's waves */
    float largeWavesCoef;
    float seaSpeed;
    float reflIntensity, reflBias;
    float windCoef;                 /* the bump map's scroll speed per wind */
} SH3WaveSet;
typedef struct SH3WeatherState {    /* what a provider's Init / Update fills in, and SetWeather's argument.  The host
                                     * fills it with the environment's values before a callback (mask 0) */
    sh3u32 size;
    sh3u32 mask;                    /* SH3WS_* */
    SH3Weather weather;             /* the targets; the game's rules apply (as SH3Weather) */
    float windSpeedNow;             /* m/s */
    float windHeadingNow;           /* degrees, 0..360 */
    float minWindSpeed, maxWindSpeed;   /* m/s */
    sh3i32 lightning;               /* 1 on, 0 off */
    float airTemperature;           /* degrees Celsius */
    float waterTemperature;         /* degrees Celsius */
    float pressure;                 /* hPa */
    SH3WaveSet waves[4];
    /* ---- 0.5 (step 5B); SetWeather takes the 0.2 struct too (without the fields below) */
    float precipIntensity;          /* 0..1, SH3WS_PRECIP_INTENSITY; the host fills in the rain's target intensity */
} SH3WeatherState;
typedef struct SH3WeatherCtx {
    sh3u32 size;
    sh3i32 load;                    /* Init: 1 a save was loaded (its weather is the save's), 0 a new mission */
    float gameDt;                   /* Update: game seconds since the last update (0 while paused) */
    sh3i32 gameStep;                /* Update: 1 when the game's own weather step ran in this frame */
    SH3Weather game;                /* Init: the start weather (the mission's or the save's); Update: the game's
                                     * targets after its step (gameStep), else the targets now */
    sh3i32 date, time;              /* the environment's clock (GMT): yyyymmdd, hhmmss */
    double lon, lat;                /* the player's position, degrees */
    float minWindSpeed, maxWindSpeed;   /* the game's limits of the wind now, this frame */
    float stormFactor;              /* as SH3Environment */
    sh3i32 nearLand;                /* as SH3Environment */
    /* ---- 0.5 (step 5B) */
    float gamePrecipIntensity;      /* the rain's target intensity (0..1) that goes with `game` */
} SH3WeatherCtx;
typedef struct SH3WeatherProvider { /* ClaimOverride(SH3OV_WEATHER, ...)'s callbacks; each returns SH3MOD_OK when the
                                     * state's masked fields apply, SH3MOD_DEFAULT to change nothing */
    sh3u32 size;
    void *user;                     /* passed to the callbacks */
    /* the start weather, at the environment's first update of a mission (before SH3EV_ENV_INIT) */
    int  (SH3MOD_CALL *Init)(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *state);
    /* at every environment update (once per frame in a mission) */
    int  (SH3MOD_CALL *Update)(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *state);
    /* the claim ended (ReleaseOverride, or the game is closing); may be 0 */
    void (SH3MOD_CALL *Release)(void *user);
} SH3WeatherProvider;

/* SH3OV_SENSOR (0.6): a sensor model.  The owner decides each sensor check: one sensor of one unit (the player's boat
 * or an AI unit with a commander) looking for one target.  Scope: SH3SCOPE_SENSOR (an SH3SensorKind), SH3SCOPE_SIDE
 * and SH3SCOPE_CLASS (the observer's); one claim per sensor kind covers both the player's and the AI's checks.
 *
 * The game's check runs first, its random numbers drawn as always (so a provider that gives the game's answer back
 * changes nothing); then Check gets the game's result and returns its own:
 *   - the AI (cmdr_AIFight::Detect, at each of the unit's scans): `rate` is what the contact keeps as the sensor's
 *     detection rate (SH3AIContact.rate: the escorts' hunt, the "pinging us" flag, the air strike odds follow it),
 *     `detected` sets or clears the sensor's bit of the contact in this scan;
 *   - the player's boat (CSensorsCtl::Detect, once per rendered frame for each target, as 1.4b): `detected` is
 *     whether the crew detects the target with this sensor in this check; `rate` is not used.
 * After the checks the game's own rules go on: other ships in the line of sight still hide a target from the lookouts
 * (both sides) and, for the player, the terrain and the contact's reporting.  A check the game's gates rejected
 * (out of range, out of the sensor's arcs, nothing of the target in its height window, no chance) reaches Check only
 * when the provider sets SH3SP_ASK_REJECTED, with `gate` SH3SG_REJECTED.  A provider decides from the context, its own
 * state and its own random stream (GetRandom), never from the game's: SH3MOD_AFFECTS_SIM. */
enum SH3SensorGate {
    SH3SG_PASSED = 0,               /* the game's gates passed: gameRate and gameDetected are the game's answer */
    SH3SG_REJECTED = 1              /* a gate rejected it (only with SH3SP_ASK_REJECTED): gameRate 0, gameDetected 0 */
};
typedef struct SH3SensorCheck {
    sh3u32 size;
    sh3i32 kind;                    /* SH3SensorKind */
    sh3i32 player;                  /* 1: a sensor of the player's boat (its crew), 0: an AI unit's */
    SH3Unit observer;               /* the unit with the sensor */
    SH3Unit target;
    float distance;                 /* metres */
    float bearing;                  /* degrees from the observer's bow, clockwise, 0..360 */
    float elevation;                /* degrees above the observer's horizontal plane (the AI: from the observer's centre;
                                     * the player: as the game's sensors measure it) */
    float maxRange;                 /* the sensor's range for this target, metres: after SH3F_SENSOR_RANGE for a passed
                                       check, the sensor's own (unfiltered) range for a rejected one */
    sh3i32 gate;                    /* SH3SensorGate */
    float gameRate;                 /* the AI: the game's detection rate, per second; the player: the game's chance per
                                     * second (the roll compares it times dt) */
    sh3i32 gameDetected;            /* 1 when the game's roll detected the target in this check */
    sh3i32 held;                    /* 1 when this sensor held the target at the observer's last check */
    float dt;                       /* seconds the check covers (the AI's scan interval, the player's frame time) */
} SH3SensorCheck;
/* GetSensor (0.7): one of a unit's sensors.  The player's boat: the crew's sensors (up to 10 slots); an AI unit:
 * its lookout, radar, hydrophone and sonar (slots 0..3, by kind).  Fields a side does not have are 0. */
typedef struct SH3SensorInfo {
    sh3u32 size;                    /* in: sizeof(SH3SensorInfo) */
    sh3i32 kind;                    /* SH3SensorKind */
    sh3i32 player;                  /* 1: the player's boat */
    sh3i32 slot;                    /* the game's slot of the sensor (SH3CtxSensorAvailable.slot) */
    sh3i32 on;                      /* switched on: the AI's switch; the player: the station manned and switched on */
    sh3i32 available;               /* the player: usable where it is this frame (after SH3F_SENSOR_AVAILABLE); the
                                     * AI: as `on` (its filter is asked in each check) */
    float minRange, maxRange;       /* metres (unfiltered: SH3F_SENSOR_RANGE acts per check) */
    float preciseRange;             /* the player: within it the contact's position is exact, metres */
    float minHeight, maxHeight;     /* the height window of a target's part it can see, metres */
    float height;                   /* the player: its height above the sea's surface now, metres */
    float minMountHeight, maxMountHeight;   /* the player: the heights it works between (a mast's, a periscope's) */
    float minBearing, maxBearing;   /* the AI: its arc as degrees off the bow, either side (0 ahead, 180 astern) */
    float minElevation, maxElevation;   /* the AI: degrees from straight up (90 the horizon), as its file and the
                                     * game's test have them */
    float sensitivity;              /* the AI: its sensitivity (0: the game's default for the kind) */
    float efficiency;               /* the player: its crew's efficiency, 0..1 */
    float damage;                   /* the player: its damage, 0..1 (0.6 or more: it does not work) */
    float sweepPeriod, sweepArc;    /* the player: a revolving sensor's period (s) and arc (degrees) */
} SH3SensorInfo;
typedef struct SH3SensorResult {    /* filled with the game's answer before Check */
    sh3i32 detected;                /* 1: detected in this check */
    float rate;                     /* the AI: the detection rate kept with the contact, per second (at least 0) */
} SH3SensorResult;
#define SH3SP_ASK_REJECTED  0x1u    /* SH3SensorProvider.flags: Check also for the checks the game's gates rejected */
typedef struct SH3SensorProvider {  /* ClaimOverride(SH3OV_SENSOR, scope, ...)'s callbacks */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* SH3SP_* */
    /* one check: SH3MOD_OK when *result applies, SH3MOD_DEFAULT to keep the game's answer */
    int  (SH3MOD_CALL *Check)(void *user, const SH3SensorCheck *check, SH3SensorResult *result);
    /* the claim ended; may be 0 */
    void (SH3MOD_CALL *Release)(void *user);
} SH3SensorProvider;

/* SH3OV_WEAPON_GUIDANCE (0.7): how a torpedo runs and when a torpedo, depth charge or bomb goes off.  The scope takes
 * the weapon (SH3SCOPE_WEAPON: SH3WK_TORPEDO; SH3WK_DEPTH_CHARGE_RACK for every depth charge, a rack's, a K-gun's or
 * a hedgehog's; SH3WK_BOMB; SH3WK_GUN for shells), the firing unit's side (SH3SCOPE_SIDE) and its units
 * (SH3SCOPE_UNITS).  A simulation role: claim it in SH3Mod_Init or between missions; not in a multiplayer mission.
 * Each call gets the game's answer first (its random numbers are drawn) and returns SH3MOD_OK to put its own in its
 * place, SH3MOD_DEFAULT to keep the game's; only the fields of the order that changed apply.
 *   Launch  once as the round starts: a torpedo when it leaves the tube (course, depth, speed, turn rate), a depth
 *           charge or bomb as it starts to sink (its detonation depth, the game's random error added), a shell as it
 *           leaves the gun (its time fuse distance).
 *   Steer   a torpedo, each 0.05 s step, after the game's own steering (the pattern runs, the acoustic homing): the
 *           order holds what it steers to now; a change stands until the game's steering changes it again (a pattern
 *           torpedo's next leg), so a mod that steers keeps answering.
 *   Fuse    a torpedo: each step it touches a hull (after the game's dud roll; before its arming distance too) and
 *           each step its magnetic pistol is armed (the game's answer: whether the signal under it peaked); a depth
 *           charge or bomb: each step it falls (the game's: at its depth or on a hull).  *detonate is the game's. */
enum SH3GuidanceFields {            /* SH3GuidanceState.fields: the order's fields a weapon uses */
    SH3GO_COURSE = 0x1, SH3GO_DEPTH = 0x2, SH3GO_SPEED = 0x4, SH3GO_TURN_RATE = 0x8, SH3GO_FUSE_RANGE = 0x10
};
typedef struct SH3GuidanceOrder {
    float course;                   /* a torpedo: the compass course it steers to, degrees */
    float depth;                    /* a torpedo: its running depth, metres (0.5..100; the game's settings 1..25); a
                                     * depth charge or bomb: the depth it goes off at, metres (2..11000) */
    float speed;                    /* a torpedo: knots (0 stops the engine: it sinks; at most 60) */
    float turnRate;                 /* a torpedo: degrees per second (0..90) */
    float fuseRange;                /* a shell: metres before its time fuse goes off (above 0) */
} SH3GuidanceOrder;
typedef struct SH3GuidanceState {   /* Launch's and Steer's context */
    sh3u32 size;
    sh3i32 weapon;                  /* SH3WeaponKind of the round (as the scope) */
    SH3Round round;
    SH3Unit owner;                  /* the unit that fired it, or SH3_NO_UNIT */
    sh3i32 torpedoType;             /* a torpedo: as SH3CtxTorpedoFailure.torpedoType; else -1 */
    sh3u32 fields;                  /* SH3GuidanceFields the weapon uses */
    double x, z;                    /* the round's position, map metres */
    float y;                        /* its height, metres (negative under the water) */
    float heading;                  /* a torpedo: its compass heading now, degrees */
    float pitch;                    /* a torpedo: degrees, nose up positive */
    float speed;                    /* a torpedo: knots through the water now */
    float distanceRun;              /* a torpedo: metres run */
    float range;                    /* a torpedo: the length of its run at this speed setting, metres */
    float dt;                       /* Steer: the step, seconds; Launch: 0 */
    float reserved;                 /* 0 */
} SH3GuidanceState;
enum SH3FuseCause {
    SH3FC_CONTACT = 1,              /* a torpedo touches a hull, armed */
    SH3FC_UNARMED = 2,              /* a torpedo touches a hull before its arming distance */
    SH3FC_MAGNETIC = 3,             /* a torpedo's armed magnetic pistol, a step */
    SH3FC_FALLING = 4               /* a depth charge or bomb, a step (the game's: at its depth or on a hull) */
};
typedef struct SH3GuidanceFuse {
    sh3u32 size;
    sh3i32 weapon;
    SH3Round round;
    SH3Unit owner;
    sh3i32 cause;                   /* SH3FuseCause */
    SH3Unit target;                 /* the hull touched (MAGNETIC: under it), or SH3_NO_UNIT */
    double x, z;                    /* where, map metres */
    float y;
    float impactCos;                /* CONTACT, UNARMED: the cosine of the course against the hull's normal (1 straight
                                     * on); else 0 */
    float signal;                   /* MAGNETIC: the signal of the hull under it now, 0..1 (0 none) */
    float depthLeft;                /* FALLING: metres above its detonation depth (0 or less: there) */
} SH3GuidanceFuse;
typedef struct SH3GuidanceProvider {    /* ClaimOverride(SH3OV_WEAPON_GUIDANCE, scope, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Launch)(void *user, const SH3GuidanceState *state, SH3GuidanceOrder *order);
    int  (SH3MOD_CALL *Steer)(void *user, const SH3GuidanceState *state, SH3GuidanceOrder *order);
    int  (SH3MOD_CALL *Fuse)(void *user, const SH3GuidanceFuse *fuse, sh3i32 *detonate);
    void (SH3MOD_CALL *Release)(void *user);
} SH3GuidanceProvider;

/* SH3OV_AIRSTRIKE (0.7): the air sessions and the strikes (see SH3AirSession).  No scope; a simulation role: claim it
 * in SH3Mod_Init or between missions; not owned in a multiplayer mission.  Each call gets the game's answer first (its
 * random numbers are drawn) and returns SH3MOD_OK to put its own in its place, SH3MOD_DEFAULT to keep the game's.
 *   Session  each logic step on the server: *run is the game's (1 when a session is due and the fog allows it).  A
 *            refused session that was due is asked again at the next step; a session run resets the count.
 *   Pair     in a session, for each base and enemy target in range of the base's air group, after the game's roll
 *            (SH3F_AIRSTRIKE_ODDS and SH3F_AIRSTRIKE_SIZE applied). */
typedef struct SH3AirStrikeProvider {
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Session)(void *user, const SH3AirSession *session, sh3i32 *run);
    int  (SH3MOD_CALL *Pair)(void *user, const SH3AirPair *pair, SH3AirDecision *decision);
    void (SH3MOD_CALL *Release)(void *user);
} SH3AirStrikeProvider;

/* SH3OV_UNIT_AI (0.8): the AI ships' decisions.  Scope: the unit's side, class, units (SH3SCOPE_SIDE, SH3SCOPE_CLASS,
 * SH3SCOPE_UNITS).  A simulation role: claim it in SH3Mod_Init or between missions; not owned in a multiplayer
 * mission.  For the ships in its scope (an AI ship commander in the 3D scene):
 *   Think   once per contact scan of the ship (about once a second), before the ship chooses its target: what it
 *           sees now (GetAIState and GetAIContact give the rest).
 *   Decide  at the decision points the provider asks for in `flags` (SH3AD_BIT(kind)), with the game's choice in the
 *           context and in *choice; SH3MOD_OK puts the owner's in its place, SH3MOD_DEFAULT keeps the game's.  The
 *           game's rolls that lead to a decision are drawn either way.
 * The aircraft are in the role too (an airplane's commander is a ship's): Think, TARGET, and their own AIR_ATTACK and
 * BOMB_RELEASE. */
enum SH3AIDecisionKind {
    SH3AD_TARGET = 1,               /* the target the ship attacks, chosen after a scan from its contacts (choice.target:
                                     * a unit among the ship's contacts, or SH3_NO_UNIT for none; another unit keeps the
                                     * game's) */
    SH3AD_LEAVE_FORMATION = 2,      /* its first damage: it leaves its formation and drops its orders and the groups it
                                     * leads or follows (choice.choice 1 leave, 0 stay; asked only when the game leaves) */
    SH3AD_RETIRE = 3,               /* each damage check (about once a second) once damaged: it stops and leaves the
                                     * fight (the game: flooding weight 0.8 or more, or rolled past 60 degrees);
                                     * choice.choice 1 retire, 0 not */
    SH3AD_ESCORT_TASK = 4,          /* a formation's leader has a new submarine contact (gameTarget: its unit, or
                                     * SH3_NO_UNIT for an unknown one) and free escorts: the task it gives them
                                     * (choice.choice, SH3AT_*; a task without escorts for it, or out of range, keeps the
                                     * game's) */
    SH3AD_GIVE_UP = 5,              /* each frame, for each hunting group the ship leads that still runs (time left,
                                     * members): the game's choice is 1 when it drops the group now (one member left,
                                     * its contact confirmed, a night search's contact above level 2 or daylight);
                                     * choice.choice 1 drop it, 0 keep it hunting (gameTarget: its contact).  A group
                                     * whose time ran out ends without asking */
    SH3AD_ASW_RELEASE = 6,          /* in an attack run, over the contact: the depth charges, side throwers and the
                                     * ahead-thrower may go this frame (1, the game's), or hold (0); asked every frame
                                     * of the release window (gameTarget: the contact) */
    SH3AD_GUN_FIRE = 7,             /* a round from an unseen attacker hit near the ship (gameTarget: the attacker):
                                     * a gun fires a star shell over its estimated position at once (1) or not (0);
                                     * the game fires at night only */
    SH3AD_STAR_SHELL = 8,           /* at night a hunting ship fires a star shell towards its group's contact (asked
                                     * only when the game fires one; 0 holds it) */
    SH3AD_AIR_ATTACK = 9,           /* an aircraft with a target and bombs: attack it (1, the game's) or fly its
                                     * waypoints this frame (0); asked every frame (gameTarget: the target) */
    SH3AD_BOMB_RELEASE = 10         /* an aircraft at its release point (asked only when the game releases: a level
                                     * bomber's whole stick, a dive bomber's one bomb); 0 holds them */
};
enum SH3AIEscortTask {              /* SH3AD_ESCORT_TASK's choices */
    SH3AT_NONE = 0,                 /* no task: the escorts stay on station */
    SH3AT_HUNT = 1,                 /* up to 3 escorts run at a confirmed contact */
    SH3AT_HUNT_WAIT = 2,            /* one escort holds and listens, the others run in (a confirmed contact, 2 or
                                     * more escorts) */
    SH3AT_SEARCH = 3,               /* the nearest escort searches an unconfirmed contact for 20 minutes */
    SH3AT_NIGHT_SEARCH = 4          /* at night, a contact within 5 km ahead of the convoy: the escorts ahead sweep
                                     * out to it */
};
#define SH3AD_BIT(kind) (1u << (kind))
typedef struct SH3AIThink {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 kind;                    /* SH3AIKind */
    sh3i32 contacts;                /* its contacts now */
    SH3Unit target;                 /* its target before this scan's choice, or SH3_NO_UNIT */
} SH3AIThink;
typedef struct SH3AIDecide {
    sh3u32 size;
    sh3i32 decision;                /* SH3AIDecisionKind */
    SH3Unit unit;
    sh3i32 kind;                    /* SH3AIKind */
    sh3i32 game;                    /* the game's choice (as choice.choice) */
    SH3Unit gameTarget;             /* TARGET: the game's target, or SH3_NO_UNIT (none, or a contact of a group); the
                                     * other decisions: the unit they concern (see SH3AIDecisionKind) */
    sh3i32 contacts;                /* its contacts now */
    float damage;                   /* LEAVE_FORMATION, RETIRE: the AI's damage measure (the rudders', the propellers',
                                     * the flooded compartments' shares added: 0 undamaged) */
    float flooding;                 /* the flooded compartments' weight, 0..1 */
} SH3AIDecide;
typedef struct SH3AIChoice {        /* Decide's answer, the game's in it */
    sh3i32 choice;
    SH3Unit target;
} SH3AIChoice;
typedef struct SH3UnitAIProvider {  /* ClaimOverride(SH3OV_UNIT_AI, scope, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* SH3AD_BIT of each decision Decide is asked for */
    void (SH3MOD_CALL *Think)(void *user, const SH3AIThink *think);
    int  (SH3MOD_CALL *Decide)(void *user, const SH3AIDecide *decide, SH3AIChoice *choice);
    void (SH3MOD_CALL *Release)(void *user);
} SH3UnitAIProvider;

/* ------------------------------------------------------------------------------------------------ AI units (0.3)
 * A simulation mod can take parts of an AI ship's driving over (design 8.4): hold its throttle and rudder
 * (UnitHold), keep its guns silent (UnitWeaponsHold), send it to a point (UnitOrder), make it its group's leader
 * (GroupSetLeader).  A control stands until the mod releases it (UnitRelease), the unit sinks or leaves the mission
 * (SH3EV_UNIT_CONTROL_ENDED tells the owner), or the mission ends.  The first mod that controls a unit owns it:
 * another mod's control of that unit is refused (E_REFUSED, logged) until the owner has released every control of
 * it.  The host writes the controls into the save's side file and restores them when that save is loaded, before
 * the simulation runs; a control whose owner is not loaded then is dropped (logged).
 * The unit actions: in a mission only, not while a save loads (its controls come from the save) and not in a
 * multiplayer mission (E_STATE); only for SH3MOD_AFFECTS_SIM mods (E_PRESENTATION); ships only (a submarine, an
 * aircraft, a land unit and the player's boat: E_UNSUPPORTED); E_NOTFOUND for a unit that is not in the mission or
 * is sunk.  A unit that is not spawned keeps its controls; they act once it is in the 3D scene. */
enum SH3UnitControlFlags {
    SH3UC_HOLD = 0x1,               /* throttle and rudder held (UnitHold); the collision avoidance is held too */
    SH3UC_WEAPONS_HOLD = 0x2,       /* the unit's guns don't fire and it chooses no target */
    SH3UC_ORDER = 0x4,              /* the unit steers to a mod's point (UnitOrder); it still avoids collisions */
    SH3UC_LEADER = 0x8,             /* the unit was made its group's leader (GroupSetLeader) */
    SH3UC_GUNS = 0x10,              /* 0.8: the unit's guns fire at one target only (UnitFireGuns) */
    SH3UC_FLY = 0x20                /* 0.8: an aircraft flies to a mod's point (UnitFlyTo) */
};
typedef struct SH3UnitControl {     /* GetUnitControl */
    sh3u32 size;
    sh3u32 flags;                   /* SH3UC_* in force; 0: the game's AI drives the unit */
    float throttle;                 /* HOLD: -1 full astern .. 1 full ahead (a share of the unit's maximum speed) */
    float rudder;                   /* HOLD: -1 hard to port .. 1 hard to starboard */
    double orderX, orderZ;          /* ORDER: the point, map metres */
    float orderSpeed;               /* ORDER: knots */
    float orderRadius;              /* ORDER: metres; the order ends within it (SH3CE_ARRIVED) */
    SH3Unit previousLeader;         /* LEADER: the group's leader before (UnitRelease of SH3UC_LEADER gives it back) */
    char owner[64];                 /* the id of the mod that controls the unit, "" for none */
    SH3Unit gunTarget;              /* 0.8, GUNS: the guns' target (written when size reaches it; a 0.3 struct
                                     * has room for it) */
    float orderAltitude;            /* 0.8, FLY: metres above the sea (orderX, orderZ, orderSpeed, orderRadius the rest;
                                     * written when size reaches it) */
} SH3UnitControl;
enum SH3ControlEndReason {
    SH3CE_ARRIVED = 1,              /* an order reached its point */
    SH3CE_SUNK = 2,                 /* the unit sank: every control ended */
    SH3CE_REMOVED = 3,              /* the unit left the mission: every control ended */
    SH3CE_TARGET_GONE = 4           /* 0.8: the guns' target (SH3UC_GUNS) sank or left the mission */
};
/* SH3EV_UNIT_CONTROL_ENDED (0.3): delivered to the owner only, when the game ended controls of one of its units. */
typedef struct SH3EvUnitControlEnded {
    sh3u32 size;
    SH3Unit unit;
    sh3u32 flags;                   /* the controls that ended (SH3UC_*) */
    sh3i32 reason;                  /* SH3ControlEndReason */
} SH3EvUnitControlEnded;
/* UnitOrders (0.8): the orders of an AI ship's own order list, which its AI steers by one after another (the game
 * writes the same orders when it tasks its escorts).  An order that needs what the ship does not have when it
 * comes up (ATTACK_RUN and STATION a target, ATTACK_RUN and FOLLOW a group it follows) is dropped then, as the game
 * drops its own. */
enum SH3AIOrderKind {
    SH3AO_GO = 1,                   /* steer to (x, z) at speed knots; done within value metres (at least 50);
                                     * side 0 turns by the bearing, else the rudder is held hard to side's sign until
                                     * the bearing is less than |side| (-1..1) the other way */
    SH3AO_STAR_SHELL = 2,           /* a star shell over (x, z) when the order comes up (then the next order) */
    SH3AO_ATTACK_RUN = 3,           /* an attack run on the ship's target (racks, K-guns, the Hedgehog as its AI uses
                                     * them); value -1..1: 0 straight in, else it weaves between 0.5 and 3 km as GO's
                                     * side.  Only for a ship in one of its formation's groups (GroupTask), as the
                                     * game's runs are */
    SH3AO_STATION = 4,              /* hold station on the target and listen for value seconds (> 0) */
    SH3AO_ZIGZAG = 5,               /* a leg at speed knots with the rudder at side (-1..1, not 0), easing to amidships
                                     * over value seconds (> 0) */
    SH3AO_FOLLOW = 6                /* keep station on the guide of the group the ship follows, at its formation
                                     * station's offset (the game ends it with the group) */
};
enum SH3AIOrderFlags {
    SH3AO_APPEND = 0x1              /* add after the ship's orders (default: the orders replace them) */
};
typedef struct SH3AIOrderEntry {
    sh3i32 kind;                    /* SH3AIOrderKind */
    float speed;                    /* GO, ZIGZAG: knots (> 0, at most 100) */
    float value;                    /* GO: metres; ATTACK_RUN: the turn; STATION, ZIGZAG: seconds */
    float side;                     /* GO, ZIGZAG: -1..1 */
    double x, z;                    /* GO, STAR_SHELL: map metres */
} SH3AIOrderEntry;
/* SH3F_AI_ORDER (0.8): asked each frame an AI ship steers by its current order (the head of its order list, the
 * game's or a mod's), before it steers.  The value is the order as SH3AIOrderEntry gives it (FOLLOW has no values);
 * a handler may change its values (a value outside what UnitOrders takes is ignored; the kind stays) or set kind to
 * 0 to drop the order: the ship takes its next one in the same frame.  A change stays in the order. */
typedef struct SH3CtxAIOrder {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 orders;                  /* the orders queued, this one included (counted up to 1000) */
} SH3CtxAIOrder;
/* SH3F_UNIT_MAX_SPEED (0.8): asked each frame an AI ship steers, with its engines' top speed in knots.  A lower value
 * caps the propeller order (a mod's hold too; ahead and astern), a higher one changes nothing; the flooding slows
 * the ship from the capped order as before.  Aircraft are not asked. */
typedef struct SH3CtxUnitMaxSpeed {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 kind;                    /* SH3AIKind */
    float damage;                   /* as SH3AIState: the rudder and propeller damage its commander reacts to */
    float flooding;                 /* its weighted flooding */
} SH3CtxUnitMaxSpeed;
/* SH3EV_AI_STATE (0.8): an AI ship's or aircraft's state, raised when it changes, and the first time the host sees
 * the unit in a mission (previous 0; again after a save loads).  The states, highest first: */
enum SH3AIStateKind {
    SH3AIST_PATROL = 1,             /* no contact: its waypoints, its formation station */
    SH3AIST_ALERT = 2,              /* holds contacts, no target and no group */
    SH3AIST_SEARCH = 3,             /* in a search group (the game's group kinds 3 and up) */
    SH3AIST_ATTACK = 4,             /* has chosen a target, or is in a hunt group (kinds 1, 2) */
    SH3AIST_EVADE = 5               /* evades a torpedo it saw */
};
typedef struct SH3EvAIState {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 state;                   /* SH3AIStateKind */
    sh3i32 previous;                /* the state before, 0 the first time */
    SH3Unit target;                 /* the contact it chose to attack, SH3_NO_UNIT for none */
    sh3i32 groupKind;               /* the hunt group it leads or follows: the game's kind 1..5, 0 for none */
    sh3i32 order;                   /* SH3AIOrder: the order it carries out */
} SH3EvAIState;
/* SH3F_DAMAGE (0.8): the damage a ship (or any object with hit points and zones) takes, as a factor (the value
 * starts at 1): asked once per hit (a shell, a torpedo, a depth charge, a bomb, after the game's armour) and per
 * collision, and once per frame while the ship is below a crash depth (the first pressure damage of the frame).
 * The factor scales the hull's hit points and every zone's damage of that hit or frame; the game's flooding, fires
 * and sinking follow from them as before.  The Zones.cfg values a mod may want to scale for good stay the game's. */
enum SH3DamageKind {
    SH3DK_HIT = 1,                  /* a shell, a torpedo, a depth charge, a bomb, a hedgehog bomb */
    SH3DK_COLLISION = 3,            /* a ship struck another, or the ground (SH3F_COLLISION_DAMAGE comes first) */
    SH3DK_PRESSURE = 4              /* below a crash depth */
};
typedef struct SH3CtxDamage {
    sh3u32 size;
    SH3Unit unit;                   /* SH3_NO_UNIT for an object of no unit */
    sh3i32 kind;                    /* SH3DamageKind */
    float hull;                     /* the hull's damage before, 0..1 (1 - its hit points left / its hit points) */
    float amount;                   /* HIT, COLLISION: the hull hit points it takes before the factor (0: zones only);
                                     * PRESSURE: the frame's first damage, a zone's or the hull's hit points */
} SH3CtxDamage;
/* SH3F_COLLISION_DAMAGE (0.8): asked for each collision the game counts, per ship that takes damage, with the
 * force the collision gives it: the impact energy (both ships', times the Zones.cfg collision factor; a grounding's
 * ten times its own) times the ship's rigid body mass value.  The factor scales that force, and with it the damage
 * (the armour takes its share, so not in proportion); SH3F_DAMAGE then sees the hit as a COLLISION. */
enum SH3CollisionKind { SH3CK_SHIP = 1, SH3CK_GROUND = 2 };
typedef struct SH3CtxCollision {
    sh3u32 size;
    SH3Unit unit;                   /* the ship that takes the damage */
    SH3Unit other;                  /* SHIP: the other ship, SH3_NO_UNIT if it is no unit; GROUND: SH3_NO_UNIT */
    sh3i32 kind;                    /* SH3CollisionKind: GROUND for the terrain, the sea bed, a static object */
    float energy;                   /* the impact energy before the ship's mass (see above) */
} SH3CtxCollision;
/* SH3EV_DAMAGE (0.8): a ship (or an object with hit points) took a hit's or a collision's damage, after the game
 * dealt it to the hull and the zones (raised on every machine that deals it; the pressure raises none). */
typedef struct SH3EvDamage {
    sh3u32 size;
    SH3Unit unit;                   /* SH3_NO_UNIT for an object of no unit */
    sh3i32 kind;                    /* SH3DamageKind: HIT or COLLISION */
    float hullBefore;               /* the hull's damage 0..1 before the hit and after it (1: no hit points left) */
    float hullAfter;
    float hitPoints;                /* the hull hit points it took (after SH3F_DAMAGE; 0: the zones only) */
} SH3EvDamage;
/* SH3OV_DAMAGE (0.8): what a hit does to a ship, whether its hull's failure sinks it, how its compartments flood.
 * Scope: the unit's side and class (SH3SCOPE_SIDE, SH3SCOPE_CLASS); objects of no unit stay the game's.  A simulation
 * role: claim it in SH3Mod_Init or between missions; not owned in a multiplayer mission.  For the ships in its scope:
 *   Hit    each hit and collision, after SH3F_DAMAGE (the pressure is not asked): the hull hit points it takes and
 *          the factor of its zones' damage, the game's in *out (the hull's hit points, 1).  The zones' factor scales
 *          every zone the hit damages (the directly hit zone from the game's hull damage, not the owner's).
 *   Sink   the hull has no hit points left: it breaks up and sinks (*sink 1, the game's) or stays afloat (0; asked
 *          again each frame while it has none).  A ship also sinks when its flooding takes its buoyancy (Flood).
 *   Flood  only with SH3DMG_FLOOD in flags: each frame, for each damage zone of each ship: the zone's flooding 0..1,
 *          the game's in *flood (the game adds its own step, the zone type's flood rate times how open the zone is,
 *          each frame).  The ship's buoyancy follows the flooding; a zone's index is the same in each mission (the
 *          model's zones in their order). */
enum SH3DamageFlags { SH3DMG_FLOOD = 0x1 };
typedef struct SH3DamageHit {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 kind;                    /* SH3DamageKind: HIT or COLLISION */
    float hull;                     /* the hull's damage before, 0..1 */
    float amount;                   /* the hull hit points the game takes (after SH3F_DAMAGE) */
    float hitPointsLeft;            /* the hull's hit points before the hit, and its full hit points */
    float hitPoints;
    sh3i32 direct;                  /* 1: the hit struck one zone (its damage follows the hull's), 0: a blast */
} SH3DamageHit;
typedef struct SH3DamageOutcome {   /* Hit's answer, the game's in it */
    float hullHitPoints;            /* >= 0 */
    float zoneFactor;               /* >= 0 */
} SH3DamageOutcome;
typedef struct SH3DamageSink {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 kind;                    /* SH3DamageKind of the last damage to the hull */
} SH3DamageSink;
typedef struct SH3ZoneFlood {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 zone;                    /* the zone's index in the ship's model */
    sh3i32 type;                    /* its Zones.cfg type index */
    sh3i32 category;                /* its type's compartment (Zones.cfg "Category"), -1 none */
    float level;                    /* its damage 0..1 (1 destroyed) */
    float water;                    /* how open it is to the sea 0..1 (the game: 1 once destroyed) */
    float flood;                    /* its flooding 0..1 */
    float dt;                       /* the frame's step, seconds */
    sh3i32 reserved;                /* 0 */
} SH3ZoneFlood;
typedef struct SH3DamageProvider {  /* ClaimOverride(SH3OV_DAMAGE, scope, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* SH3DamageFlags */
    int  (SH3MOD_CALL *Hit)(void *user, const SH3DamageHit *hit, SH3DamageOutcome *out);
    int  (SH3MOD_CALL *Sink)(void *user, const SH3DamageSink *sink, sh3i32 *sinks);
    int  (SH3MOD_CALL *Flood)(void *user, const SH3ZoneFlood *zone, float *flood);
    void (SH3MOD_CALL *Release)(void *user);
} SH3DamageProvider;
/* GetZone (0.8): a damage zone of a ship (the model's zones in their order, as SH3ZoneFlood.zone counts them) and its
 * Zones.cfg type.  E_UNSUPPORTED: the unit has no damage zones (not in the 3D scene, or a model without them). */
enum SH3ZoneFlags {
    SH3ZF_CRITICAL = 0x1,           /* Zones.cfg "Critical" */
    SH3ZF_DESTRUCTIBLE = 0x2        /* "Destructible" */
};
typedef struct SH3ZoneInfo {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 index;
    sh3i32 count;                   /* the ship's zones */
    sh3i32 type;                    /* the Zones.cfg type index, -1 none */
    sh3i32 category;                /* the type's compartment ("Category"), -1 none */
    float level;                    /* the zone's damage 0..1 (1 destroyed) */
    float water;                    /* how open it is to the sea 0..1 */
    float flood;                    /* its flooding 0..1 */
    sh3i32 hitPoints;               /* the type's "HitPoints" (0 without a type) */
    float floodRate;                /* the type's flooding a second (1 / "FloodingTime") */
    float flotability;              /* the type's "Flotability" */
    float criticFlotation;          /* the type's "Critic Flotation" */
    sh3u32 flags;                   /* SH3ZoneFlags */
    char typeName[32];              /* the type's name, "" without one (cut to 31 characters) */
    char compartment[32];           /* the compartment's name ("Engines Room", ...), "" for none */
} SH3ZoneInfo;
/* SH3OV_CAMPAIGN (0.9): the campaign's traffic: which layers' units the mission holds, how the mission engine spawns
 * the random groups' instances and which units come into the 3D scene.  No scope.  A simulation role: claim it in
 * SH3Mod_Init or between missions; not owned in a multiplayer mission, nor while one loads.  The mission engine runs
 * on a random sequence of its own; an owner that decides from what the calls give decides alike on each load.
 *   Load         once as a mission with the campaign's layers loads (a career patrol, a single mission), after the
 *                layers (RND, SCR, LND) and the mission's own file are read and before they are cut to the date
 *                window: the window in days before and after the start date (the game's 180 and 120 in *layers), and
 *                one more layer file of the mod's (layer: a .mis file under data\, as "data\Campaigns\MyMod.mis";
 *                read like the game's layers and cut to the window with them; "" none).  A save's load asks again:
 *                answer the same way, or the save's units and the layers part.
 *   Init         once the engine has moved the mission's units to the start time (the initial evolve).
 *   Evolve       each step of the mission engine, after it moved the units and made the random groups' instances.
 *   RandomSpawn  each spawn attempt of a random group (every SpawnInterval minutes after its entry time, in the initial
 *                evolve too): *spawn 1 makes an instance, 0 none; the game's (roll < chance) in it.  The game draws the
 *                roll either way.
 *   Materialize  a unit or a group (by its leader) the game puts into the 3D scene (within 34 km of the player), takes
 *                out of it (beyond 36 km), or a random group's instance it makes a group of (within 45 km): *now 1 (the
 *                game's) or 0, not now (asked again at the next step).  The player's boats are not asked. */
enum SH3CampaignWhat { SH3CM_SPAWN = 1, SH3CM_RELEASE = 2, SH3CM_RANDOM_GROUP = 3 };
typedef struct SH3CampaignLoad {
    sh3u32 size;
    sh3i32 mode;                    /* SH3GameMode */
    sh3i32 date;                    /* the start date the window is around, yyyymmdd */
} SH3CampaignLoad;
typedef struct SH3CampaignLayers {  /* Load's answer, the game's in it */
    sh3i32 daysBefore;              /* 0..3650 */
    sh3i32 daysAfter;               /* 0..3650 */
    char layer[128];                /* "" or a .mis file under data\ (game folder relative); another answer keeps the
                                     * game's whole answer */
} SH3CampaignLayers;
typedef struct SH3CampaignInit {
    sh3u32 size;
    sh3i32 date, time;              /* the mission's start, yyyymmdd and hhmm */
    sh3i32 units, groups, randomGroups;    /* the mission's after the initial evolve */
} SH3CampaignInit;
typedef struct SH3CampaignStep {
    sh3u32 size;
    float dt;                       /* game seconds */
    sh3i32 date, time;              /* after the step */
    sh3i32 dateChanged;             /* 1: the step crossed midnight (the game updated the sides) */
} SH3CampaignStep;
typedef struct SH3CampaignSpawn {
    sh3u32 size;
    const char *group;              /* the random group's name (the layer's GroupName; may be "") */
    sh3i32 category;
    sh3i32 attempt;                 /* the attempt's number since the group's entry time */
    sh3i32 chance;                  /* the group's SpawnProbability, percent */
    sh3i32 roll;                    /* the game's roll 0..99 */
    sh3i32 instances;               /* its instances now */
    sh3i32 date, time;              /* the engine's clock */
    sh3i32 reserved;                /* 0 */
    double x, z;                    /* the group's start position (map metres), before the scatter */
} SH3CampaignSpawn;
typedef struct SH3CampaignMaterialize {
    sh3u32 size;
    sh3i32 what;                    /* SH3CampaignWhat */
    SH3Unit unit;                   /* the unit, or the group's leader (SH3_NO_UNIT for a random group's instance) */
    const char *group;              /* SH3CM_RANDOM_GROUP: the random group's name, else 0 */
    float distance;                 /* to the nearest player's boat, metres */
    sh3i32 reserved;                /* 0 */
} SH3CampaignMaterialize;
typedef struct SH3CampaignProvider {    /* ClaimOverride(SH3OV_CAMPAIGN, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Load)(void *user, const SH3CampaignLoad *load, SH3CampaignLayers *layers);
    void (SH3MOD_CALL *Init)(void *user, const SH3CampaignInit *init);
    void (SH3MOD_CALL *Evolve)(void *user, const SH3CampaignStep *step);
    int  (SH3MOD_CALL *RandomSpawn)(void *user, const SH3CampaignSpawn *spawn, sh3i32 *spawns);
    int  (SH3MOD_CALL *Materialize)(void *user, const SH3CampaignMaterialize *unit, sh3i32 *now);
    void (SH3MOD_CALL *Release)(void *user);
} SH3CampaignProvider;
/* SpawnGroup, RemoveGroup, SetRoute (0.9): the campaign's units changed by a mod.  Each call checks what it can at once
 * and queues the change; the game carries it out at the next logic step of the mission (every 91 game seconds, before
 * it brings the units near the player into the 3D world), and SH3EV_CAMPAIGN_ACTION reports it with the call's
 * ticket.  A spawned group is a mission group as a .mis file's: the mission engine moves it along its route while it
 * is far, the game brings it into the 3D world within the spawn range (34 km, Campaign.SpawnRange) and a career save
 * keeps it. */
enum SH3Formation {                 /* SH3SpawnGroup.formation */
    SH3FM_NONE = -1,                /* each unit at its own offset from the leader (SH3SpawnUnit.dx, dz) */
    SH3FM_CONVOY = 0,               /* the game's convoy: the merchants in columns, the warships (types 0..4) around */
    SH3FM_COLUMNS = 2               /* the units in columns astern of the leader */
};
typedef struct SH3SpawnUnit {       /* one unit of SpawnGroup's group (the first is the leader) */
    sh3u32 size;
    const char *className;          /* a ship class of the group's country's roster (Data\Roster), in service on the
                                     * date; 0: one of `type`'s classes in service */
    sh3i32 type;                    /* with className 0: the unit type (the roster's UnitType: warships 0..13,
                                     * merchants 100..104; submarines and aircraft are not spawned); with a class: -1
                                     * (or the class's type) */
    sh3i32 crew;                    /* the crew rating 0..4 (as a .mis file's); -1: 2 */
    float dx, dz;                   /* SH3FM_NONE: metres right of and ahead of the leader as it heads north (the
                                     * group is turned to its heading); otherwise 0 */
} SH3SpawnUnit;
typedef struct SH3RoutePoint {      /* a waypoint (SpawnGroup, SetRoute) */
    double x, z;                    /* map metres */
    float speed;                    /* knots from this point on: 0..60 */
    float radius;                   /* metres (a .mis file's waypoint Radius; 0 as the game's default) */
} SH3RoutePoint;
enum SH3SpawnFlags {                /* SH3SpawnGroup.flags */
    SH3SG_KEEP_AT_END = 1           /* the group stays at its last waypoint (the game's default removes it there) */
};
typedef struct SH3SpawnGroup {      /* SpawnGroup's definition */
    sh3u32 size;
    const char *name;               /* the group's name (at most 63 characters, unique in the mission); 0: the host
                                     * names it "ModGroup<ticket>" */
    const char *country;            /* a country of the roster (Data\Roster\<country>) */
    sh3i32 side;                    /* 0 neutral, 1 Allied, 2 Axis, 3 unknown (a .mis file's Side) */
    sh3i32 formation;               /* SH3Formation */
    sh3i32 columns;                 /* SH3FM_CONVOY, SH3FM_COLUMNS: 1..16; 0: the game's (a convoy: 1.5 * sqrt(merchants),
                                     * columns: half the units) */
    sh3i32 spacing;                 /* metres between columns and rows, 20..5000; 0: the game's (500 a convoy, 300
                                     * columns) */
    double x, z;                    /* the leader's position, map metres */
    float heading;                  /* degrees, 0 north */
    float speed;                    /* knots, 0..60 (the speed until the first waypoint) */
    sh3i32 unitCount;               /* 1..SH3_SPAWN_UNITS_MAX */
    const SH3SpawnUnit *units;
    sh3i32 pointCount;              /* 0..SH3_ROUTE_POINTS_MAX (0: straight on along the heading) */
    const SH3RoutePoint *route;
    sh3u32 flags;                   /* SH3SpawnFlags */
    sh3i32 reserved;                /* 0 */
} SH3SpawnGroup;
#define SH3_SPAWN_UNITS_MAX 64
#define SH3_ROUTE_POINTS_MAX 64
enum SH3RouteFlags {                /* SetRoute's flags */
    SH3RT_KEEP_AT_END = 1,          /* the unit or group stays at its last waypoint from now on */
    SH3RT_DELETE_AT_END = 2         /* it leaves the mission at its last waypoint (neither flag: as it was) */
};
enum SH3CampaignActionKind { SH3CA_SPAWN = 1, SH3CA_REMOVE = 2, SH3CA_ROUTE = 3 };
typedef struct SH3EvCampaignAction {    /* SH3EV_CAMPAIGN_ACTION (0.9): a queued change was carried out, or failed */
    sh3u32 size;
    sh3u32 ticket;                  /* the call's */
    sh3i32 kind;                    /* SH3CampaignActionKind */
    sh3i32 result;                  /* SH3MOD_OK, or why it failed now (E_NOTFOUND: the unit left the mission;
                                     * E_INVALID: a class or the name is no longer free; E_STATE: the mission ended) */
    SH3Unit unit;                   /* SPAWN: the new group's leader; REMOVE, ROUTE: the unit asked (SH3_NO_UNIT when
                                     * it failed) */
    sh3i32 units;                   /* the units spawned, removed or rerouted */
} SH3EvCampaignAction;
typedef struct SH3RandomGroupInfo { /* GetRandomGroup (0.9): a random group of the mission (a campaign layer's RndGroup)
                                     * as the mission engine has it now */
    sh3u32 size;
    sh3i32 index;
    sh3i32 count;                   /* the mission's random groups */
    sh3i32 category;                /* -1, 0 convoy, 1 aircraft, 2 columns */
    char name[64];
    sh3i32 spawnChance;             /* percent per attempt */
    sh3i32 spawnInterval;           /* minutes between attempts */
    sh3i32 lastAttempt;             /* the index of the last attempt made */
    sh3i32 instances;               /* its instances on the move now (each becomes a group within 45 km) */
    sh3i32 templates;               /* its unit entries */
    sh3i32 entryDate, entryTime;    /* yyyymmdd, hhmm */
    sh3i32 exitDate, exitTime;
    sh3i32 points;                  /* its waypoints */
    double x, z;                    /* where its instances start, map metres */
    float heading;                  /* degrees */
    float speed;                    /* knots */
} SH3RandomGroupInfo;
typedef struct SH3CtxSpawn {        /* SH3F_SPAWN (simulation, 0.9; value: sh3i32, 1 now, 0 not yet): asked when the game
                                     * is about to bring a unit or a group (by its leader) into the 3D world, within the
                                     * spawn range of a player and inside its time window, after SH3OV_CAMPAIGN's
                                     * Materialize; it is asked again at each logic step while it waits.  Only a 0 counts
                                     * (a mod holds a unit back; it cannot bring one from farther).  The players' boats
                                     * are not asked */
    sh3u32 size;
    SH3Unit unit;                   /* the unit, or the group's leader */
    sh3i32 units;                   /* 1, or the group's units */
    float distance;                 /* to the nearest player, metres */
    const char *group;              /* the group's name, or 0 for a unit on its own */
} SH3CtxSpawn;
/* SH3OV_CREW (0.10): the player's crew, as the barracks page runs it in a career or single mission (not in
 * multiplayer).  No scope.  A simulation role: claim it in SH3Mod_Init or between missions.
 * A crew member is SH3CrewMember: the index of his record, 0..12 the officers' posts, 13.. the crew's slots.  A crew
 * category (SH3CrewCategory) is a compartment of the page: its crew works there and its skill drives the work.
 *   Tick         every 600 game seconds (the watch tick: fatigue, oxygen, skills, healing, after the game's work).
 *   Efficiency   a category's skill (CPageBarracks::GetSkill, whenever the game computes it): the game's level
 *                (0, 0.33, 0.66 or 1: what the game's systems test) and strength (0..1: the work rate of repairs and
 *                the crew's share of the boat's sensors) in *skill; the owner may set both (0..1).  A compartment
 *                destroyed or flooded (0.99) and the quarters are not asked (0, 0).
 *   Casualties   a compartment's damage rose: the game gives its hits to the crew working there (and the damage
 *                control team in it), one hit takes 1 of a member's hit points; a fit member at 0 or less is wounded,
 *                at -1 he is lost.  Asked before the game shares the hits out: hits[i] comes as -1 (the game's
 *                share); the owner may give every member's count instead (0..8 each, all of them: a -1 left among
 *                them is out of range).  The game's random draws are made either way.  A compartment destroyed or
 *                flooded outright loses everybody in it (not asked).
 *   Repair       each minute of work on a damaged compartment, item or a flooded compartment's water: *strength is
 *                the crew's (the category's strength, plus the damage control team's when it works there); the
 *                damage falls by strength * 0.2 (0.4 on the easier repair setting) per hour.  0..4.  Silent running
 *                stops the work whatever the strength.
 *   Heal         each watch tick, for each wounded member in quarters with a medic: *gain (the game's 1) hit points
 *                (0..10; the game raises a wounded member to at least 1); he is fit again at full hit points. */
typedef sh3i32 SH3CrewMember;
enum SH3CrewCategory {
    SH3CC_BRIDGE = 0, SH3CC_RADIO_SONAR = 1, SH3CC_COMMAND = 2, SH3CC_DIESEL = 3, SH3CC_ELECTRIC = 4,
    SH3CC_BOW_TORPEDO = 5, SH3CC_QUARTERS_FORE = 6, SH3CC_QUARTERS_AFT = 7, SH3CC_AFT_TORPEDO = 8, SH3CC_DECK_GUN = 9,
    SH3CC_FLAK = 10, SH3CC_DAMAGE_CONTROL = 11, SH3CC_COUNT = 12
};
typedef struct SH3CrewTick {        /* Tick, SH3EV_CREW_TICK */
    sh3u32 size;
    sh3i32 date, time;              /* yyyymmdd, hhmm */
    sh3i32 surfaced;                /* 1 on the surface (the boat's last watch change) */
    float oxygen;                   /* the air used submerged, 0..1 (1: the crew is lost; with the oxygen setting) */
    sh3i32 wounded, lost;           /* the crew's counts */
    float level[SH3CC_COUNT];       /* each category's skill level and strength as the tick left them */
    float strength[SH3CC_COUNT];
} SH3CrewTick;
typedef struct SH3CrewEfficiency {  /* Efficiency */
    sh3u32 size;
    sh3i32 category;                /* SH3CrewCategory (not 6, 7) */
    float sum;                      /* the summed skill of the fit crew and officers there (fatigue, morale, grade,
                                     * qualifications, the officers' bonuses) */
    float quota[3];                 /* the sums for the levels 0.33, 0.66 and 1 (the boat's crew numbers) */
} SH3CrewEfficiency;
typedef struct SH3CrewSkill {       /* Efficiency's answer: in, the game's */
    float level;
    float strength;
} SH3CrewSkill;
#define SH3_CREW_CASUALTIES_MAX 25
typedef struct SH3CrewCasualties {  /* Casualties */
    sh3u32 size;
    sh3i32 category;                /* SH3CrewCategory */
    float hits;                     /* the damage's hits (the rise of the compartment's damage times its hit points) */
    sh3i32 count;                   /* members hit, 1..SH3_CREW_CASUALTIES_MAX */
    SH3CrewMember member[SH3_CREW_CASUALTIES_MAX];
    float hitPoints[SH3_CREW_CASUALTIES_MAX];   /* before the hits */
} SH3CrewCasualties;
enum SH3RepairKind { SH3RK_COMPARTMENT = 0, SH3RK_ITEM = 1, SH3RK_FLOODING = 2 };
typedef struct SH3CrewRepair {      /* Repair */
    sh3u32 size;
    sh3i32 kind;                    /* SH3RepairKind */
    sh3i32 category;                /* SH3CrewCategory: where the work is */
    sh3i32 item;                    /* SH3RK_ITEM: the item's index in the boat's equipment list, or -1 */
    float damage;                   /* 0..1 before this minute's work (FLOODING: the water) */
} SH3CrewRepair;
typedef struct SH3CrewHeal {        /* Heal */
    sh3u32 size;
    SH3CrewMember member;
    sh3i32 category;                /* SH3CC_QUARTERS_FORE or _AFT */
    float hitPoints;                /* before the tick */
    float full;                     /* the member's full hit points */
} SH3CrewHeal;
typedef struct SH3CrewProvider {    /* ClaimOverride(SH3OV_CREW, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    void (SH3MOD_CALL *Tick)(void *user, const SH3CrewTick *tick);
    int  (SH3MOD_CALL *Efficiency)(void *user, const SH3CrewEfficiency *e, SH3CrewSkill *skill);
    int  (SH3MOD_CALL *Casualties)(void *user, const SH3CrewCasualties *c, sh3i32 *hits);
    int  (SH3MOD_CALL *Repair)(void *user, const SH3CrewRepair *r, float *strength);
    int  (SH3MOD_CALL *Heal)(void *user, const SH3CrewHeal *h, float *gain);
    void (SH3MOD_CALL *Release)(void *user);
} SH3CrewProvider;
typedef struct SH3EvCrewCasualty {  /* SH3EV_CREW_CASUALTY (0.10) */
    sh3u32 size;
    SH3CrewMember member;
    sh3i32 category;                /* where he was (SH3CrewCategory) */
    sh3i32 state;                   /* 1 wounded, 2 lost */
    float hitPoints;                /* after the hit */
} SH3EvCrewCasualty;
typedef struct SH3EvRepaired {      /* SH3EV_REPAIRED (0.10): a damaged compartment or item is whole again */
    sh3u32 size;
    sh3i32 kind;                    /* SH3RK_COMPARTMENT or SH3RK_ITEM */
    sh3i32 category;
    sh3i32 item;                    /* SH3RK_ITEM: as SH3CrewRepair's */
} SH3EvRepaired;
/* The crew's records and compartments (0.10): GetCrewMember, GetCrewCompartment, GetCrewItem.  The boat's crew table
 * has SH3_CREW_RECORDS records: 0..12 the officers' posts (SH3_CREW_OFFICERS), the rest the crew by compartment. */
#define SH3_CREW_RECORDS 121
#define SH3_CREW_OFFICERS 13
#define SH3_CREW_ITEMS 44
typedef struct SH3CrewMemberInfo {  /* GetCrewMember: an occupied record */
    sh3u32 size;
    SH3CrewMember member;           /* 0..SH3_CREW_RECORDS-1 */
    sh3i32 category;                /* SH3CrewCategory: where he works (an officer: his post's) */
    sh3i32 grade;                   /* 0..8: 0..2 seamen, 3..5 petty officers, 6..8 officers */
    sh3i32 rank;
    sh3i32 health;                  /* 0 fit, 1 wounded, 2 lost (the record stays, kept by the game) */
    float hitPoints;
    float fullHitPoints;            /* a fit man's (his grade's, with his medals') */
    float fatigue;
    float fatigueMax;               /* his grade's, with his medals' */
    float morale;
    float moraleMin, moraleMax;     /* his grade's range, with his medals' */
    float experience;
    float renown;
    sh3i32 patrols;
    sh3u32 qualifications;          /* bit n: qualification n (0..8) */
    sh3u32 medals;                  /* bit n: medal n (0..8) */
    sh3i32 special;                 /* his special ability (the career files' SpecialAbility) */
    sh3i32 needsRest;               /* 1: marked for rest */
    char name[52];
} SH3CrewMemberInfo;
typedef struct SH3CrewCompartmentInfo { /* GetCrewCompartment: a category's compartment */
    sh3u32 size;
    sh3i32 category;                /* SH3CrewCategory */
    float level;                    /* the crew's level: 0, 0.33, 0.66 or 1 (what the game's systems test) */
    float strength;                 /* 0..1: the work rate of repairs, the crew's share of the sensors */
    float damage;                   /* 0..1 (0.99: destroyed) */
    float flooding;                 /* 0..1 (0.99: flooded) */
    sh3i32 members;                 /* the records working there */
    sh3i32 capacity;                /* the boat's places there */
    SH3CrewMember officer;          /* the post of its officer (-1: none) */
    sh3i32 items;                   /* the items in it (GetCrewItem's category) */
} SH3CrewCompartmentInfo;
typedef struct SH3CrewItemInfo {    /* GetCrewItem: an item of the boat (the damage view's) */
    sh3u32 size;
    sh3i32 item;                    /* 0..SH3_CREW_ITEMS-1: as SH3CrewRepair.item */
    sh3i32 category;                /* the compartment it is in (-1: none) */
    float damage;                   /* 0..1 */
    sh3i32 fitted;                  /* 1: the boat has it */
    char name[32];                  /* the career files' key ("AttackPeriscope", ...) */
} SH3CrewItemInfo;
/* The crew's filters (0.10): simulation filters, asked in a career or a single mission (not in multiplayer). */
typedef struct SH3CtxCrewFatigue {  /* SH3F_CREW_FATIGUE (value: float, the change of a fit man's fatigue at this
                                     * watch tick: > 0 at work, < 0 at rest in the quarters; a 0 is not asked, nor
                                     * above the watch's time compression, where the game skips the step).  The game
                                     * then keeps his fatigue in his range */
    sh3u32 size;
    SH3CrewMember member;
    sh3i32 category;                /* SH3CrewCategory: where he is (an officer: his post's) */
    sh3i32 resting;                 /* 1: in the quarters (the change is his grade's rest step) */
} SH3CtxCrewFatigue;
typedef struct SH3CtxCrewMorale {   /* SH3F_CREW_MORALE (value: float, the change of a fit man's morale from the
                                     * boat's events since the last update; a 0 is not asked).  The game then keeps
                                     * his morale in his range */
    sh3u32 size;
    SH3CrewMember member;
    sh3i32 wounded, lost;           /* the crew wounded and lost since the last update */
    sh3i32 sunk, torpedoHits;       /* the ships sunk and the torpedo hits taken since then */
} SH3CtxCrewMorale;
typedef struct SH3CtxCrewEfficiency { /* SH3F_CREW_EFFICIENCY (value: float, a category's strength: the work rate of
                                     * repairs and the crew's share of the boat's sensors; the result is kept in
                                     * 0..1): asked whenever the game computes it, after SH3OV_CREW's Efficiency.  The
                                     * level stays.  A compartment destroyed or flooded and the quarters are not
                                     * asked */
    sh3u32 size;
    sh3i32 category;                /* SH3CrewCategory */
    float level;                    /* 0, 0.33, 0.66 or 1: what the game's systems test */
} SH3CtxCrewEfficiency;
typedef struct SH3CtxRepairTime {   /* SH3F_REPAIR_TIME (value: float, a factor of the time a repair takes, 1 the
                                     * game's; kept in 0.01..100; the crew's strength is divided by it): asked at each
                                     * minute of work, after SH3OV_CREW's Repair, and for the time the damage view
                                     * shows (a compartment's, an item's) */
    sh3u32 size;
    sh3i32 kind;                    /* SH3RepairKind */
    sh3i32 category;                /* SH3CrewCategory: where the work is */
    sh3i32 item;                    /* as SH3CrewRepair's */
    float damage;                   /* 0..1 (FLOODING: the water) */
    float strength;                 /* the crew's (after the Repair owner's) */
    sh3i32 shown;                   /* 1: the time the damage view shows, not the work */
} SH3CtxRepairTime;
/* SH3OV_CAREER (0.10): the career, as the game ends a patrol and readies the next (career patrols only).  No scope.
 * A simulation role: claim it in SH3Mod_Init or between missions.  Its calls come in the game's menus, after the
 * patrol's mission (the mission queries do not answer there).
 *   PatrolResult  the patrol just ended (the end patrol button): the game counted its sinkings and renown and gave
 *                 the crew its medals and promotions; *awards holds the game's.  The owner may set the patrol's
 *                 renown (the career's renown moves with it), each crew medal (0..the crew members who may have
 *                 it) and the promotions (0..the members the game marked).  Asked before the game writes the
 *                 patrol's record.
 *   CareerEnd     whether the career ends with this patrol: *end holds the game's (1 ends it), the context its
 *                 reasons.  The owner may end it (1), or keep it going (0) unless the boat or the war's end is a
 *                 reason.
 *   CareerAwards  the captain's rank and medals after the patrol, the game's in *awards.  The owner may set the rank
 *                 (10..13; the game only raises it from the renown) and the medals; the game gives the medals again
 *                 by its rules at each patrol's end, so an owner answers each time.
 *   PatrolOrders  the next patrol's area: the game drew one of its flotilla's five for the month; *area holds it.
 *                 The owner may give another (1..9 letters and digits, a grid of the campaign, e.g. "AN45").  Not
 *                 asked when the boat lies in a port that is not its flotilla's (the game gives no area then).
 *   CanTransfer   whether the captain may change his flotilla now (the transfer page's button): *allow comes as -1
 *                 (the game decides, with its own messages); 1 allows it, 0 refuses it without a message (the mod
 *                 tells the player). */
enum SH3CareerEndReason {
    SH3CE_BOAT = 1,                 /* the boat's state (lost, or as good as) */
    SH3CE_RENOWN = 2,               /* the patrol's renown below the campaign's least (basic.cfg [RENOWN] EndCampaign) */
    SH3CE_WAR_OVER = 4,
    SH3CE_NO_BASE = 8               /* no friendly base in reach at the end, at 100% realism (the career is marked
                                     * finished whatever the owner answers) */
};
typedef struct SH3CareerPatrol {    /* PatrolResult, SH3EV_PATROL_END */
    sh3u32 size;
    sh3i32 patrol;                  /* the patrol's number, 1 for the career's first */
    sh3i32 flotilla;                /* the flotilla's id (the game's menu string of its name) */
    char area[12];                  /* its patrol area */
    float tonnage;                  /* GRT sunk */
    float merchantTonnage, warshipTonnage;
    sh3i32 ships, merchants, warships, aircraft;
    sh3i32 completed;               /* 1: the game's "completed patrol" */
    sh3i32 gridReached, gridPatrolled;
    float hull;                     /* the hull's state at the end, percent */
    sh3i32 crewLost, crewWounded;
    float renown;                   /* the patrol's (SH3EV_PATROL_END: after PatrolResult) */
    float careerRenown;             /* the career's, this patrol's included */
    sh3i32 crewMedals[7];           /* given: 2nd class cross, 1st class cross, German cross, Knight's cross, front
                                     * clasp, U-boat badge, wound badge */
    sh3i32 crewMedalsMax[7];        /* the crew members who may have each (PatrolResult; 0 in SH3EV_PATROL_END) */
    sh3i32 promotions;
    sh3i32 promotionsMax;           /* the members the game marked for promotion (PatrolResult; 0 in the event) */
    sh3i32 finished;                /* SH3EV_PATROL_END: 1 the career ended with it (PatrolResult: 0) */
} SH3CareerPatrol;
typedef struct SH3CareerAwards {    /* PatrolResult's answer */
    float renown;                   /* the patrol's: finite, -100000..1000000 */
    sh3i32 crewMedals[7];
    sh3i32 promotions;
} SH3CareerAwards;
typedef struct SH3CareerEnd {       /* CareerEnd */
    sh3u32 size;
    sh3i32 patrol;
    sh3i32 reasons;                 /* SH3CareerEndReason bits: the game's (0: the career goes on) */
    float renown;                   /* the patrol's */
    float renownLeast;              /* the least that keeps the career going */
} SH3CareerEnd;
typedef struct SH3CaptainAwards {   /* CareerAwards' answer */
    sh3i32 rank;                    /* 10..13 */
    sh3u32 medals;                  /* bit n: the medal of the career's slot n (0..9: 0..6 by the career's score,
                                     * 7..9 by its patrols; the career files' Medal0..9) */
} SH3CaptainAwards;
typedef struct SH3CareerCaptain {   /* CareerAwards */
    sh3u32 size;
    sh3i32 patrol;
    float careerRenown;
    sh3i32 rankBefore;              /* the rank before this patrol's end */
} SH3CareerCaptain;
typedef struct SH3PatrolOrders {    /* PatrolOrders */
    sh3u32 size;
    sh3i32 patrol;                  /* the coming patrol's number */
    sh3i32 flotilla;
    sh3i32 year, month;             /* the coming patrol's start */
    char choices[5][12];            /* the flotilla's areas for the month (the game drew one) */
} SH3PatrolOrders;
typedef struct SH3PatrolArea {      /* PatrolOrders' answer */
    char name[12];
} SH3PatrolArea;
typedef struct SH3CareerTransfer {  /* CanTransfer */
    sh3u32 size;
    sh3i32 patrols;                 /* the career's patrols so far */
    sh3i32 rank;
    sh3i32 flotilla;                /* the current one */
} SH3CareerTransfer;
typedef struct SH3CareerProvider {  /* ClaimOverride(SH3OV_CAREER, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *PatrolResult)(void *user, const SH3CareerPatrol *p, SH3CareerAwards *awards);
    int  (SH3MOD_CALL *CareerEnd)(void *user, const SH3CareerEnd *e, sh3i32 *end);
    int  (SH3MOD_CALL *CareerAwards)(void *user, const SH3CareerCaptain *c, SH3CaptainAwards *awards);
    int  (SH3MOD_CALL *PatrolOrders)(void *user, const SH3PatrolOrders *o, SH3PatrolArea *area);
    int  (SH3MOD_CALL *CanTransfer)(void *user, const SH3CareerTransfer *t, sh3i32 *allow);
    void (SH3MOD_CALL *Release)(void *user);
} SH3CareerProvider;
typedef struct SH3EvPatrolStart {   /* SH3EV_PATROL_START (0.10): raised after SH3EV_MISSION_START in a career patrol
                                     * started from its base (not one loaded from a save) */
    sh3u32 size;
    sh3i32 patrol;                  /* the patrol's number, as GetCareer's */
    char area[12];                  /* its patrol area ("NULL": none) */
} SH3EvPatrolStart;
typedef struct SH3EvCareerSaved {   /* SH3EV_CAREER_SAVED (0.10): the game wrote the career's files for the coming
                                     * patrol (after a patrol's end, a new career, a new flotilla) */
    sh3u32 size;
    sh3i32 patrol;                  /* the coming patrol's number */
} SH3EvCareerSaved;
/* The career's records (0.10): GetCareerPatrol (an SH3CareerPatrol), GetSunkShip, GetDestroyedUnit. */
typedef struct SH3SunkShip {        /* GetSunkShip: a ship of a finished patrol's record */
    sh3u32 size;
    char name[32];
    char shipClass[32];
    float tonnage;                  /* GRT */
} SH3SunkShip;
typedef struct SH3DestroyedUnit {   /* GetDestroyedUnit: a unit in the running mission's tally of the destroyed */
    sh3u32 size;
    char name[32];
    char unitClass[32];
    sh3i32 type;                    /* the game's unit type: 0..13 warships, 100..104 merchants, 300..306 aircraft */
    sh3i32 side;                    /* 0 neutral, 1 allied, 2 axis */
    sh3i32 tonnage;
    sh3i32 date, time;              /* yyyymmdd, hhmm */
} SH3DestroyedUnit;
/* The career's filters (0.10): simulation filters, asked as a career patrol ends (the game's menus). */
enum SH3RenownKind { SH3RN_UNIT = 0, SH3RN_GRID_REACHED = 1, SH3RN_GRID_PATROLLED = 2, SH3RN_COMPLETED = 3 };
typedef struct SH3CtxRenown {       /* SH3F_RENOWN (value: float, the renown, after the realism's factor): asked for
                                     * each unit of the patrol's tally of the destroyed and for each bonus the patrol
                                     * earned; the patrol's renown is their sum (SH3OV_CAREER's PatrolResult after) */
    sh3u32 size;
    sh3i32 kind;                    /* SH3RenownKind */
    sh3i32 type, side, tonnage;     /* SH3RN_UNIT: as SH3DestroyedUnit's (else 0) */
    const char *name;               /* SH3RN_UNIT: the unit's name and class (else 0) */
    const char *unitClass;
} SH3CtxRenown;
typedef struct SH3CtxPromotion {    /* SH3F_PROMOTION (value: sh3i32, the promotions the patrol's renown gives by the
                                     * campaign's steps, 0..4; the result is kept at 0 or more): the game then gives
                                     * at most as many as it finds men for */
    sh3u32 size;
    sh3i32 patrol;                  /* the patrol's number */
    float renown;                   /* the patrol's */
} SH3CtxPromotion;
typedef struct SH3CtxCrewMedal {    /* SH3F_MEDAL (value: sh3i32, how many of one crew medal the patrol earns by the
                                     * campaign's renown and tonnage steps; kept at 0 or more): the game then gives at
                                     * most as many as it finds men for */
    sh3u32 size;
    sh3i32 patrol;
    sh3i32 medal;                   /* 0..6: as SH3CareerPatrol.crewMedals */
    float renown;                   /* the patrol's */
    float tonnage;                  /* GRT sunk in the patrol */
} SH3CtxCrewMedal;
/* SH3F_PATROL_ORDERS (value: sh3i32, the index 0..4 the game drew in SH3PatrolOrders.choices; another answer is
 * ignored; context: SH3PatrolOrders): asked before SH3OV_CAREER's PatrolOrders. */
typedef struct SH3CtxRefit {        /* SH3F_REFIT_TIME (value: float, the days the boat stays in base after a patrol,
                                     * the campaign's; the result is rounded and kept in 0..3650) */
    sh3u32 size;
    sh3i32 patrol;                  /* the finished patrol's number */
    float hull;                     /* its hull's state at the end, percent */
} SH3CtxRefit;

/* SH3OV_RADIO (0.11): the radio traffic to the player.  Every message the player receives goes through one place (the
 * game's radio log), whatever sends it: Message asks the owner whether it is delivered.  CanReceive decides whether
 * the radio hears anything now (the game: the radio room manned, the radio and the antenna under 60% damage, the boat
 * no deeper than 20 m); Step whether the campaign's due messages are played at this logic step; ContactReport whether
 * a unit's radio contact report reaches the player.  A simulation role (not owned in multiplayer). */
enum SH3RadioSource {               /* where a message to the player comes from */
    SH3RS_OTHER = 0,
    SH3RS_CAMPAIGN = 1,             /* the campaign's radio messages (the BdU's orders, the news; the campaign's list) */
    SH3RS_MISSION = 2,              /* a mission's event (its triggers) */
    SH3RS_CONTACT_REPLY = 3,        /* the BdU's acknowledgement of the player's contact report */
    SH3RS_PATROL_REPLY = 4,         /* the BdU's answer to the player's patrol report */
    SH3RS_CAREER = 5,               /* the flotilla's notices (disbanded, a new base) */
    SH3RS_PATCH = 6,                /* a community patch's message */
    SH3RS_MOD = 7                   /* a mod's RadioMessage */
};
typedef struct SH3RadioIncoming {   /* Message's context and SH3EV_RADIO_MESSAGE's payload */
    sh3u32 size;
    sh3i32 source;                  /* SH3RadioSource */
    const char *from;               /* the sender and the addressee as the log shows them (the game's defaults: the */
    const char *title;              /* BdU, the player's boat) */
    const char *text;               /* after SH3F_RADIO_MESSAGE */
    sh3i32 sound;                   /* the game plays its notice for it */
    sh3i32 dropsTimeCompression;    /* the caller drops the time compression to 1 after it (the campaign's messages) */
} SH3RadioIncoming;
typedef struct SH3RadioDelivery {   /* Message's answer, the game's filled in */
    sh3i32 deliver;                 /* 1 into the radio log; 0 dropped (no log entry, no notice, no event, no drop of
                                     * time compression) */
    sh3i32 sound;                   /* 0 / 1 */
    sh3i32 dropTimeCompression;     /* 0 / 1; only where the caller drops it (dropsTimeCompression 1) */
} SH3RadioDelivery;
typedef struct SH3RadioReception {  /* CanReceive's context (answer: sh3i32 1 hears, 0 not; the game's filled in) */
    sh3u32 size;
    sh3i32 radioman;                /* the radio room's crew slot is filled */
    sh3i32 damaged;                 /* the radio or the antenna is damaged 60% or more */
    float depth;                    /* the boat's depth, metres (0 without a boat) */
} SH3RadioReception;
typedef struct SH3RadioStep {       /* Step's context (answer: sh3i32 1 the game plays its due campaign messages now, 0
                                     * it skips them at this step: the game plays them at a later step while they are
                                     * at most 5 minutes late, as its own rule for late messages, else they are gone) */
    sh3u32 size;
    sh3i32 date, time;              /* yyyymmdd, hhmm */
    sh3i32 canReceive;              /* the radio hears now (after CanReceive) */
    sh3i32 waiting;                 /* messages waiting for the radio (the game's repeat queue) */
} SH3RadioStep;
enum SH3RadioReportKind { SH3RR_UNIT = 0, SH3RR_GROUP = 1, SH3RR_RANDOM_GROUP = 2 };
typedef struct SH3RadioContact {    /* ContactReport's context (answer: sh3i32 1 reported, 0 not; the game's roll and
                                     * radio filled in): a unit's report timer ran out */
    sh3u32 size;
    sh3i32 kind;                    /* SH3RadioReportKind */
    SH3Unit unit;                   /* the unit or the group's leader (SH3_NO_UNIT for a random group's ship) */
    sh3i32 type, side;              /* as SH3DestroyedUnit's */
    sh3i32 chance;                  /* the report's chance, percent (the mission's) */
    sh3i32 canReceive;              /* the radio hears now */
} SH3RadioContact;
typedef struct SH3RadioProvider {   /* ClaimOverride(SH3OV_RADIO, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Message)(void *user, const SH3RadioIncoming *m, SH3RadioDelivery *out);
    int  (SH3MOD_CALL *CanReceive)(void *user, const SH3RadioReception *r, sh3i32 *receive);
    int  (SH3MOD_CALL *Step)(void *user, const SH3RadioStep *s, sh3i32 *play);
    int  (SH3MOD_CALL *ContactReport)(void *user, const SH3RadioContact *c, sh3i32 *report);
    void (SH3MOD_CALL *Release)(void *user);
} SH3RadioProvider;
typedef struct SH3CtxRadioMessage { /* SH3F_RADIO_MESSAGE (value: char[4096], the text; the result is cut to
                                     * maxLength): before Message */
    sh3u32 size;
    sh3i32 source;                  /* SH3RadioSource */
    const char *from, *title;       /* as SH3RadioIncoming's */
    sh3i32 maxLength;
} SH3CtxRadioMessage;
/* SH3F_PLAYER_REPORT (value: sh3i32, the answer the BdU sends about an hour later: 0 go on with the patrol (no
 * tonnage sunk), 1 well done (tonnage sunk), 2 come home (no torpedoes left); another value is ignored).  The
 * report's text is SH3F_REPORT_TEXT's (SH3RK_PATROL). */
typedef struct SH3CtxPlayerReport {
    sh3u32 size;
    sh3i32 torpedoes;               /* aboard, as the report gives them */
    sh3i32 tonnage;                 /* GRT sunk in the mission, as the report gives it */
    sh3i32 reports;                 /* the patrol reports sent in this mission, this one included */
} SH3CtxPlayerReport;
typedef struct SH3RadioState {      /* GetRadioState (0.11) */
    sh3u32 size;
    sh3i32 canReceive;              /* the radio hears now (the game's rule, or SH3OV_RADIO's CanReceive) */
    sh3i32 contactReports;          /* contact reports the player sent in this mission */
    sh3i32 contactReportsAnswered;  /* ... the BdU acknowledged */
    sh3i32 patrolReports;           /* patrol reports the player sent in this mission */
    sh3i32 patrolReportsAnswered;   /* ... the BdU answered */
    sh3i32 patrolAnswer;            /* the answer of the last (as SH3F_PLAYER_REPORT's) */
    sh3i32 logEntries;              /* the radio log's entries (GetRadioLog) */
    sh3i32 deferred;                /* messages of all mods waiting for the radio (SH3RADIO_DEFERRED) */
} SH3RadioState;
typedef struct SH3RadioLogEntry {   /* GetRadioLog (0.11): one entry of the radio log, 0 the oldest */
    sh3u32 size;
    sh3i32 date, time;              /* yyyymmdd, hhmm */
    char title[64];                 /* as the log shows them (cut to fit) */
    char text[1024];
} SH3RadioLogEntry;

/* Time compression (0.11, 5H H2).  The game limits it through causes: each one, while it stands, holds the compression
 * at or below its own limit (the configuration's [TIME COMPRESSION] values; 1 = real time), the lowest of the frame's causes
 * winning; the limit goes back to Maximum's every frame. */
enum SH3TcCauseId {
    SH3TCC_NONE = -1,               /* (SH3EvTcChanged: the player's command, or a cause the API does not see) */
    SH3TCC_TIME_STOP = 0, SH3TCC_REAL_TIME = 1, SH3TCC_SOUND_EFFECTS = 2, SH3TCC_PARTICLES = 3, SH3TCC_RENDER_3D = 4,
    SH3TCC_LAND_PROXIMITY = 5, SH3TCC_CRITICAL_DAMAGE = 6, SH3TCC_CREW_EFFICIENCY = 7, SH3TCC_HUNTER_STATE = 8,
    SH3TCC_PRAY_STATE = 9, SH3TCC_RADIO_REPORT = 10, SH3TCC_ENEMY_DETECTED = 11, SH3TCC_AIR_ENEMY_DETECTED = 12,
    SH3TCC_CHARACTER_ANIM = 13, SH3TCC_MAXIMUM = 14
};
enum SH3TcSite {                    /* where the game raised the cause */
    SH3TC_OTHER = 0,
    SH3TC_CREW_REPORT = 1,          /* a crew report that stops time compression (REAL_TIME) */
    SH3TC_REPORT_STATE = 2,         /* the crew's report state: hunted, attacking (HUNTER_STATE, PRAY_STATE) */
    SH3TC_CAMPAIGN_MESSAGE = 3,     /* a campaign radio message (REAL_TIME; SH3OV_RADIO's Message may keep it) */
    SH3TC_MISSION_MESSAGE = 4,      /* a mission's message event (REAL_TIME) */
    SH3TC_NEW_CONTACT = 5,          /* a new contact: visual within 100 km (RADIO_REPORT), by a sensor (ENEMY_DETECTED,
                                     * AIR_ENEMY_DETECTED); unit: the contact's */
    SH3TC_LAND = 6,                 /* land in sight (LAND_PROXIMITY) */
    SH3TC_HIT = 7,                  /* an explosion that hit the player's boat (CRITICAL_DAMAGE) */
    SH3TC_CAMERA = 8,               /* the player changed the camera (REAL_TIME) */
    SH3TC_CLOSEST_CONTACT = 9,      /* a new closest ship, sub, land or base contact (REAL_TIME); unit: the contact's */
    SH3TC_WEATHER = 10,             /* the weather report (REAL_TIME) */
    SH3TC_POLICY = 11               /* (SH3EvTcChanged) SH3OV_TC_POLICY's Frame cap */
};
typedef struct SH3CtxTcCause {      /* SH3F_TC_CAUSE (value: float, the cause's limit; a value at or above Maximum's
                                     * lifts the cause, 0 stops time; NaN, below 0 or between 0 and 1 is ignored)
                                     * and SH3OV_TC_POLICY's Cause */
    sh3u32 size;
    sh3i32 cause;                   /* SH3TcCauseId */
    sh3i32 site;                    /* SH3TcSite */
    SH3Unit unit;                   /* SH3_NO_UNIT unless the site names one */
    float  limit;                   /* the game's limit of this cause */
    float  compression;             /* the compression now */
    float  maximum;                 /* Maximum's limit */
} SH3CtxTcCause;
typedef struct SH3TcFrame {         /* SH3OV_TC_POLICY's Frame: after the game's causes of this frame and the mods' caps */
    sh3u32 size;
    float  compression;             /* the compression the player asks for */
    float  limit;                   /* this frame's limit so far */
    float  maximum;
    sh3i32 mapOpen;                 /* the navigation map is shown */
} SH3TcFrame;
/* SH3OV_TC_POLICY (0.11): when and why time compression drops or is capped (a simulation role).  Cause(c, &limit):
 * one of the game's causes, *limit prefilled with the game's (after SH3F_TC_CAUSE): a value at or above c->maximum
 * lifts it.  Frame(f, &cap): a cap for this frame, *cap prefilled with f->limit; only a lower cap applies.  An answer
 * that is NaN, below 0 or between 0 and 1 (no slow motion; 0 stops time) keeps the game's (logged once).  Not asked during a save's replay or in multiplayer. */
typedef struct SH3TcPolicyProvider {
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Cause)(void *user, const SH3CtxTcCause *c, float *limit);
    int  (SH3MOD_CALL *Frame)(void *user, const SH3TcFrame *f, float *cap);
    void (SH3MOD_CALL *Release)(void *user);
} SH3TcPolicyProvider;
typedef struct SH3TimeCompression { /* GetTimeCompression (0.11) */
    sh3u32 size;
    float  compression;             /* the compression the player asks for (0 time stopped) */
    float  current;                 /* the one of the last frame */
    float  limit;                   /* the last frame's limit (the lowest cause, the mods' caps) */
    float  maximum;
    float  causes[15];              /* each cause's limit, by SH3TcCauseId */
} SH3TimeCompression;
typedef struct SH3EvTcChanged {     /* SH3EV_TC_CHANGED: the last frame's compression differs from the frame before */
    sh3u32 size;
    float  from, to;
    sh3i32 cause;                   /* a drop: the cause whose limit set it (SH3TcCauseId), else SH3TCC_NONE */
    sh3i32 site;                    /* SH3TcSite */
    SH3Unit unit;
} SH3EvTcChanged;
/* Music (0.12, 5I I1).  The game's music (SH3Sound's "Music") follows the situation: each frame its rule maps the crew
 * report state (SH3Situation) to a state of data/sound/music/music.cfg ([STATES]; State1 is state 0).  A state change
 * cross-fades to a track of the new state once the playing track has run MinDuration; near a track's end the next one
 * of the same state is drawn.  The gramophone is a playlist of its own, not part of this.
 * SH3OV_MUSIC (a presentation role): State(s, &state) each frame, *state prefilled with the state the game's rule
 * picks; an answer outside 0..s->states - 1 keeps the game's.  Track(p, &t) when a track is drawn (the game's random
 * draw is made first), t prefilled with the game's pick: another track of the state, or another file (relative to the
 * game folder as music.cfg's tracks are, e.g. "MyMod/music/calm.wav": a mod's own folder; not absolute, no "..").  A
 * file that cannot be read is handled as a missing track of music.cfg. */
typedef struct SH3MusicSituation {  /* SH3OV_MUSIC's State context */
    sh3u32 size;
    sh3i32 situation;               /* the crew report state, as SH3Situation's */
    sh3i32 deep;                    /* as SH3Situation's */
    sh3i32 state;                   /* the state the game's rule picks */
    sh3i32 playing;                 /* the playing track's state, -1 before the first */
    sh3i32 states;                  /* music.cfg's number of states */
} SH3MusicSituation;
typedef struct SH3MusicPick {       /* SH3OV_MUSIC's Track context */
    sh3u32 size;
    sh3i32 state;                   /* the state a track is drawn for */
    sh3i32 tracks;                  /* its number of tracks */
    char   stateName[64];           /* music.cfg's name of the state */
} SH3MusicPick;
typedef struct SH3MusicTrack {      /* SH3OV_MUSIC's Track answer, the game's pick prefilled */
    sh3u32 size;
    sh3i32 track;                   /* 0..tracks - 1: that track of the state */
    char   file[256];               /* the pick's file; another file plays instead of the track (its index then unused) */
} SH3MusicTrack;
typedef struct SH3MusicProvider {   /* ClaimOverride(SH3OV_MUSIC, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *State)(void *user, const SH3MusicSituation *s, sh3i32 *state);
    int  (SH3MOD_CALL *Track)(void *user, const SH3MusicPick *p, SH3MusicTrack *t);
    void (SH3MOD_CALL *Release)(void *user);
} SH3MusicProvider;
typedef struct SH3EvMusicChanged {  /* SH3EV_MUSIC_CHANGED: a new track started (the next of a state, or another state's) */
    sh3u32 size;
    sh3i32 from;                    /* the state of the track before, -1 none */
    sh3i32 to;                      /* the new track's state */
    sh3i32 track;                   /* its track of the state, -1 for a mod's file */
    char   stateName[64];
    char   file[256];
} SH3EvMusicChanged;
typedef struct SH3Situation {       /* GetSituation (0.12): the situation as the game's music follows it */
    sh3u32 size;                    /* in: sizeof(SH3Situation) */
    sh3i32 situation;               /* the crew report state (picked by the crew's reports every 10 s of game time);
                                     * the game's music rule: 1-6 state 1, 7-21 and 27-31 state 2, 22-26 state 7,
                                     * 57-61 state 3 (4 when deep), 62, 64, 66 state 2, 63, 65 state 3 (4 when deep),
                                     * 77 state 5, 78-85 state 6, others the state before */
    sh3i32 deep;                    /* 1: the player's boat below -15 scene units (150 m), the rule's "deep" */
    sh3i32 musicState;              /* the state of the last track that started, -1 none yet */
    sh3i32 musicTrack;              /* as SH3EvMusicChanged's */
    char   musicStateName[64];
    char   musicFile[256];
} SH3Situation;
/* The event camera (0.12, 5I I2).  The game shows its event view (in the corner, or as the main view) when an event
 * happens: a torpedo leaves its tube, runs, hits; a ship sinks; ... (SH3CameraEventId).  Each event moves a camera
 * along the paths of data's "EventCamera_Waypoints" from its source object to its target object for the event's
 * lifetime; a running event gives way only to one of a higher priority.  Its shake and blur on a hit are the game's.
 * SH3OV_CAMERA_DIRECTOR (a presentation role): Event(e, &direct) when an event view starts (the game's view starts
 * as always), *direct prefilled 0: 1 directs this view.  Frame(f, &pose) each frame of a directed view (its time
 * runs on game time), pose prefilled with the game's pose (its shake included): the answer is the view's
 * pose for this frame.  Positions as GetCamera's (map metres, y the height); rotation the engine's row-major matrix
 * as GetCamera's (orthonormal: a matrix that is not is refused for that frame). */
enum SH3CameraEventId {
    SH3CE_TORPEDO_LAUNCH_LEFT = 2, SH3CE_TORPEDO_LAUNCH_RIGHT = 3, SH3CE_TORPEDO_CRUISE = 4, SH3CE_TORPEDO_TARGET = 5,
    SH3CE_TORPEDO_IMPACT_FL = 6, SH3CE_TORPEDO_IMPACT_FR = 7, SH3CE_TORPEDO_IMPACT_BL = 8, SH3CE_TORPEDO_IMPACT_BR = 9,
    SH3CE_DEPTH_CHARGE = 10, SH3CE_SHIP_SINK = 11, SH3CE_PLANE_TORPEDO = 12, SH3CE_PLANE_SINK = 13,
    SH3CE_PLANE_EXPLOSION = 14, SH3CE_END_UNDERWATER = 15, SH3CE_END_SURFACE = 16, SH3CE_DEPTH_CHARGES_LAUNCH = 17
};
typedef struct SH3CameraPose {
    sh3u32 size;
    float  y;
    double x, z;
    float  rotation[9];
} SH3CameraPose;
typedef struct SH3CameraEvent {    /* SH3OV_CAMERA_DIRECTOR's Event context */
    sh3u32 size;
    sh3i32 event;                   /* SH3CameraEventId */
    sh3i32 priority;                /* the event's (data's EventProps) */
    sh3i32 hasSource, hasTarget;    /* 1: the object is there (the position below holds) */
    float  lifeTime;                /* seconds the view lasts */
    char   name[32];                /* the game's name of the event ("Torpedo Launch Left", ...) */
    double sourceX, sourceZ;        /* the object the camera's path starts at (a torpedo, the player's boat, ...) */
    double targetX, targetZ;        /* the object the view looks at */
    float  sourceY, targetY;
} SH3CameraEvent;
typedef struct SH3CameraFrame {    /* SH3OV_CAMERA_DIRECTOR's Frame context */
    sh3u32 size;
    sh3i32 event;
    float  timeLeft, lifeTime;      /* seconds */
    sh3i32 hasSource, hasTarget;
    double sourceX, sourceZ;        /* as SH3CameraEvent's, now */
    double targetX, targetZ;
    float  sourceY, targetY;
    SH3CameraPose game;             /* the game's pose this frame */
} SH3CameraFrame;
typedef struct SH3CameraDirector { /* ClaimOverride(SH3OV_CAMERA_DIRECTOR, 0, ...)'s callbacks (each may be 0) */
    sh3u32 size;
    void *user;
    sh3u32 flags;                   /* 0 */
    int  (SH3MOD_CALL *Event)(void *user, const SH3CameraEvent *e, sh3i32 *direct);
    /* Frame: a pose not finite, more than 1000 km from the game's (100 km in height) or whose matrix is not a rotation
     * (a reflection included) keeps the game's for that frame */
    int  (SH3MOD_CALL *Frame)(void *user, const SH3CameraFrame *f, SH3CameraPose *pose);
    void (SH3MOD_CALL *Release)(void *user);
} SH3CameraDirector;
enum SH3CameraEventKind { SH3CEK_STARTED = 1, SH3CEK_ENDED = 2 };
typedef struct SH3EvCameraEvent {  /* SH3EV_CAMERA_EVENT */
    sh3u32 size;
    sh3i32 kind;                    /* SH3CameraEventKind (ENDED: its time ran out, a higher one replaced it, or its
                                     * objects went) */
    sh3i32 event;                   /* SH3CameraEventId */
    sh3i32 directed;                /* 1: SH3OV_CAMERA_DIRECTOR's owner directs it */
    char   name[32];
} SH3EvCameraEvent;
typedef struct SH3EventView {      /* GetEventView (0.12) */
    sh3u32 size;                    /* in: sizeof(SH3EventView) */
    sh3i32 active;                  /* 1: an event view runs (the rest below holds only then) */
    sh3i32 event;                   /* SH3CameraEventId */
    sh3i32 directed;
    sh3i32 mainView;                /* 1: the player shows it as the main view, else in its corner */
    sh3i32 shown;                   /* 1: the corner view is on (the player's option) */
    float  timeLeft;
    float  blur;                    /* the hit's blur now, 0..1 */
    char   name[32];
    SH3CameraPose pose;             /* the view's pose (the director's while it directs) */
} SH3EventView;
typedef struct SH3CameraParams {    /* SH3F_CAMERA's value */
    float fov;                      /* the full horizontal field of view, degrees (cameras.dat's AngularAngle) */
    float nearDistance;             /* metres (ClipDistance) */
    float farDistance;              /* metres (FarDistance) */
} SH3CameraParams;
typedef struct SH3CtxCamera {       /* SH3F_CAMERA (presentation, 0.12): when one of the game's cameras is activated (a
                                     * view change), its projection from the data; the zoom keys change the field of
                                     * view from there.  A result that is not finite, a field of view outside 1..179
                                     * degrees or a far distance not beyond the near one (above 0) keeps the game's */
    sh3u32 size;
    sh3i32 environment;             /* the camera's: 1 interior, 2 periscope, 3 exterior (cameras.dat's Environment) */
    sh3i32 freeMode;                /* 1: the camera keeps running while the game is paused */
    char   name[64];                /* the camera object's name ("" when unknown) */
} SH3CtxCamera;
typedef struct SH3SeaTileScale {    /* SH3F_SEA_TILE_SCALE's value (0.13) */
    float x, z;                     /* the size factors of one tile of the sea's wave grid (a tile is 3 x this scene
                                     * units, 30 x this metres, across and along): the environment's ScaleX and ScaleZ
                                     * times the optical zoom (the periscope's and the binoculars' magnification) */
} SH3SeaTileScale;
typedef struct SH3CtxSeaTileScale { /* SH3F_SEA_TILE_SCALE (presentation, 0.13): once per frame the sea is drawn, when
                                     * its reflection is drawn (before the sea itself); the result holds for the rest
                                     * of the frame (the reflection, the sea, the foam).  A result that is not finite or
                                     * not above 0 keeps the game's */
    sh3u32 size;
    sh3i32 underwater;              /* 1: the camera is under water (the reflection is not mirrored) */
    float cameraUpY;                /* the y of the reflection camera's up axis: the camera's own above water negated
                                     * (the mirror image), the camera's own under water; at or above 0 for a camera
                                     * under water that is not pitched past the vertical */
} SH3CtxSeaTileScale;
typedef struct SH3SceneLight {      /* SH3F_SCENE_LIGHT's value (0.13): the light's own values, as the engine keeps them */
    float lit[3];                   /* the colour the light shines with (the engine's colour x intensity), 0..1 */
    float specular[3];              /* the specular colour (the engine's "diffuse", the light's own colour) */
    float intensity;                /* the light's intensity */
} SH3SceneLight;
enum SH3SceneLightKind { SH3SL_AMBIENT = 0xd, SH3SL_PARALLEL = 0xe, SH3SL_POINT = 0xf, SH3SL_SPOT = 0x10 };
typedef struct SH3CtxSceneLight {   /* SH3F_SCENE_LIGHT (presentation, 0.13): once per drawing pass for each light that
                                     * lights something (Kernel's light table; the sea's reflection is a pass of its
                                     * own), after the environment's colours (SH3F_LIGHT_COLOR).  The value starts from
                                     * the light's values now: a mod's earlier result stays in the light until the game
                                     * sets it again.  A changed result is written to the light and sent to the device
                                     * at once; one with a value that is not finite keeps the light's */
    sh3u32 size;
    sh3u32 id[2];                   /* the light object's ID as the scene file gives it (the second word is drawn anew
                                     * for a copy) */
    sh3i32 kind;                    /* SH3SceneLightKind */
    float color[3];                 /* the light's colour from the scene file (or the environment's) */
    char name[32];                  /* the light object's name ("" when none) */
} SH3CtxSceneLight;
typedef struct SH3CtxParticleOpacity {  /* SH3F_PARTICLE_OPACITY (value: float, the opacity 0..1 of the particles
                                     * the generator creates from now on, before their random variation and their
                                     * fade over their life; presentation, 0.13): once per frame for each bitmap
                                     * particle kind of a particle generator, at its update.  The value starts from
                                     * the generator's now (a mod's earlier result stays); a result that is not
                                     * finite keeps it */
    sh3u32 size;
    sh3u32 id[2];                   /* the ID of the object the generator belongs to, as the scene file gives it */
    sh3i32 index;                   /* the particle kind (the generator's BitmapParticles entry, 0..) */
    sh3i32 count;                   /* the generator's bitmap particle kinds */
    char name[32];                  /* the object's name ("" when none) */
} SH3CtxParticleOpacity;
typedef struct SH3DetectionParams { /* SH3F_DETECTION_PARAMS's value (0.13): the sim.cfg [Detection] row of the sensor's
                                     * kind (Visual, Radar, Hydrophone, Sonar) as the game keeps it: the fields marked
                                     * "1/" hold 1 / the file's value, the speed factors 1.94175 / the file's value (knots
                                     * to m/s); 0 switches a term off.  Context: SH3CtxSensor (player 0).  Asked once per
                                     * sensor and target in each AI detection check, after SH3F_SENSOR_RANGE; the check
                                     * uses the result (the table itself is not changed).  A result with a value that
                                     * is not finite keeps the game's */
    float detectionTime;            /* 1/ Detection time */
    float loseTime;                 /* 1/ Lose time */
    float sensitivity;              /* used by a sensor whose own Sensitivity is 0 */
    float heightFactor;             /* 1/ */
    float fogFactor;                /* 1/ */
    float lightFactor;              /* 1/ */
    float wavesFactor;              /* 1/ */
    float enemySurfaceFactor;       /* 1/ */
    float enemySpeedFactor;         /* 1.94175 / */
    float speedFactor;              /* 1.94175 / */
    float noiseFactor;              /* 1/ */
} SH3DetectionParams;
typedef struct SH3CrewSensorParams {    /* SH3F_CREW_SENSOR_PARAMS's value (0.13): the sensors.cfg
                                     * [SensorParameters] entry of one of the player's sensors as the game reads it.
                                     * Context: SH3CtxSensor (player 1).  Asked once per sensor and target in each of
                                     * the crew's detection checks, after SH3F_SENSOR_RANGE; the check uses the result.
                                     * A result with a value that is not finite keeps the game's; decayTime is at least
                                     * 0.001, as the game's reader keeps it */
    float rangeFactor;
    float fogFactor;
    float lightFactor;
    float wavesFactor;
    float speedFactor;
    float aspect;
    float enemySpeed;
    float noiseFactor;
    float sensorHeightFactor;
    float trackingModifier;
    float decayTime;
} SH3CrewSensorParams;
typedef struct SH3UnitStep {        /* SH3F_UNIT_STEP's value (0.13): the unit's move in this sub-step, metres (x east, y
                                     * up, z north): its velocity times the sub-step's time */
    float x, y, z;
} SH3UnitStep;
typedef struct SH3CtxUnitStep {     /* SH3F_UNIT_STEP (simulation, 0.13): once per sub-step of the rigid-body integrator
                                     * (at most 1/30 s of game time) for every unit with a mission record (ships,
                                     * submarines, aircraft), the player's boat too.  The unit's position moves by the
                                     * result; its velocity and momentum stay (so the next sub-step moves it as fast
                                     * again).  A result with a value that is not finite keeps the game's */
    sh3u32 size;
    SH3Unit unit;
    float dt;                       /* the sub-step, seconds of game time */
    float speed;                    /* the unit's speed as its record has it (knots; SH3UnitInfo.speed) */
    sh3i32 player;                  /* 1: the player's unit */
    double x, z;                    /* (0.13) the unit's position as SH3UnitInfo has it, so a handler need not call
                                     * GetUnit in this, the most frequent filter */
} SH3CtxUnitStep;
typedef struct SH3CtxCrushDepth {   /* SH3F_CRUSH_DEPTH (value: float, metres: the hull's CrashDepth from the unit's
                                     * data, the depth at which its hull fails; simulation, 0.13): in each pressure check
                                     * of a ship with damage zones (every frame), before the damage already taken
                                     * shortens it.  The hull's own damage starts at 70% of the result; the zones keep
                                     * their own depths.  A result not above 0 or not finite keeps the game's */
    sh3u32 size;
    SH3Unit unit;
} SH3CtxCrushDepth;
typedef struct SH3BoatState {       /* GetBoatState (0.13): the player's submarine now */
    sh3u32 size;                    /* in: sizeof(SH3BoatState) */
    float keelDepth;                /* the keel's depth, metres (as SH3CtxCrashDive's) */
    float seaFloorDepth;            /* the sea floor's depth under the boat, metres */
    float gaugeDepth;               /* the depth gauge's value (the interface's dial), metres */
    float periscopeDepth;           /* the boat's settings (Data/Submarine/<class>.cfg), metres; 0 without them */
    float snorkelDepth;
    float surfaceDepth;
    float maxDepth;
    float crashDepth;               /* the crash dive's (CrashDepth), before SH3F_CRASH_DIVE_DEPTH */
    float torpedoLaunchMaxDepth;
} SH3BoatState;
enum SH3CrewOrderFlags { SH3CO_HEAD = 1 };   /* QueueCrewOrder (0.13) */
typedef struct SH3CtxTextureLoad {  /* SH3F_TEXTURE_LOAD (value: sh3u32, the Direct3D 9 format the texture is made
                                     * with: 21 A8R8G8B8, 22 X8R8G8B8, 0x31545844 DXT1, 0x35545844 DXT5 ...;
                                     * presentation, 0.13): once per texture loaded from an image (TGA, DDS, ...;
                                     * not render targets), after the game chose the format.  A result the device
                                     * cannot make (or a DXT format for a size not a multiple of 4) keeps the game's;
                                     * 0 keeps it too.  An uncompressed format lets UpdateTexture write it */
    sh3u32 size;
    const char *name;               /* the texture's name as the game knows it (e.g. "tex/Sky_atl1.tga"); valid
                                     * during the call */
    sh3i32 width, height;           /* the size it is made with (after the game's power-of-two rounding) */
    sh3u32 gameFormat;              /* the game's choice */
    sh3i32 cube;                    /* 1: a cube texture */
} SH3CtxTextureLoad;
typedef struct SH3CtxRainFallSpeed { /* SH3F_RAIN_FALL_SPEED (value: float, the rain's FallSpeed, 0.8 in the game's
                                     * data; presentation, 0.13): once per frame the rain moves; a drop that starts
                                     * again at the top falls at sqrt(size * 12.81) times the result (drops already
                                     * falling keep theirs).  A result not above 0 or not finite keeps the game's */
    sh3u32 size;
    float intensity;                /* the rain's intensity now, 0..1 */
} SH3CtxRainFallSpeed;
/* The weather step's inner places (0.13), on the machine that runs the weather (in multiplayer the host), only while
 * no weather provider (SH3OV_WEATHER) owns it.  Simulation.  Order in a frame: SH3F_WEATHER_DUE; when it starts a
 * change: SH3F_WEATHER_START, the game's draws (the wind change, then SH3F_WIND_TARGET at the maximum clamp, the
 * heading, the clouds, the rain, the fog), SH3F_WEATHER_TRANSITION, SH3EV_WEATHER_CHANGED. */
typedef struct SH3CtxWeatherDue {   /* SH3F_WEATHER_DUE (value: sh3i32, 1 = a weather change starts this frame): every
                                     * frame.  The game's answer is its weather timer test (timer above the period;
                                     * with [HSie] RandomFirstWeatherPeriod a timer of exactly 0 starts at a random part
                                     * of it).  The timer is the game's either way: it loses one period when the
                                     * game's own test passes, whatever the result */
    sh3u32 size;
    float timer;                    /* the weather timer after this frame's step, s */
    float periodSeconds;            /* the mission's weather period, s */
    float dt;                       /* this frame's game time, s */
} SH3CtxWeatherDue;
/* SH3F_WEATHER_START (value: SH3Weather, the current targets; context: SH3CtxWeather): at the start of a weather
 * change, before the game's draws, which start from the result: the wind change is added to windSpeed, the heading
 * change to windHeading, the fog change to fog.  clouds sets the environment's cloud type, which the game's cloud
 * roll replaces when the scene has a cloud object (it rolls from the clouds' own state); precipitation is the game's
 * start value when the scene has no rain object.  Clouds and precipitation 0..2, fog 0..3, a wind speed of at least
 * 0 and a heading in 0..360; a value that is not finite keeps the game's.  An unchanged result changes nothing. */
typedef struct SH3CtxWindTarget {   /* SH3F_WIND_TARGET (value: float, m/s: the wind target after the game's maximum
                                     * clamp, or after [Stiebler] FoggyStormsWeather's rule): once per weather change.
                                     * The result is used as it is (at least 0; not finite keeps the game's); the rain
                                     * of the change may still add to it and clamp it at the maximum */
    sh3u32 size;
    float rolled;                   /* the target the wind change gave, after the minimum clamp, before the maximum */
    float minWindSpeed, maxWindSpeed;   /* the game's limits, m/s */
} SH3CtxWindTarget;
typedef struct SH3EnvColorSet {     /* GetEnvColorTable / SetEnvColorTable (0.13): one set of a weather type's colour
                                     * table (data/Env/EnvColors*.dat), the colours as 0xAARRGGBB */
    float  sunAltitude;             /* SunAltitudeAngle, degrees: the set applies at this sun height */
    sh3u32 clouds, fog, underwaterFog, waterLight, waterDark;
    sh3u32 underwaterUp;            /* UnderwaterUpColor */
    float  underwaterUpIntensity;
    sh3u32 underwaterDown;
    float  underwaterDownIntensity;
    sh3u32 sunLight, sunReflect, ambientLight, sun, sunHalo, shipWakeAbove, shipWakeUnder;
    float  sunLightMultiplication;
} SH3EnvColorSet;
/* SH3EV_SHELL_IMPACT (0.3): a shell or a bomb entered the water, or struck a unit or an object (raised after the
 * game dealt the hit's damage).  A shell whose fuse runs out in the air raises SH3EV_EXPLOSION only; a hit raises
 * both, SH3EV_EXPLOSION first. */
enum SH3ImpactKind { SH3IK_WATER = 1, SH3IK_HIT = 2 };
typedef struct SH3EvShellImpact {
    sh3u32 size;
    sh3i32 kind;                    /* SH3ImpactKind */
    sh3i32 weapon;                  /* SH3ExplosionKind: SH3XK_SHELL or SH3XK_BOMB */
    SH3Unit owner;                  /* the unit that fired it, or SH3_NO_UNIT */
    SH3Unit hit;                    /* HIT: the unit struck, or SH3_NO_UNIT (the terrain, an object of no unit) */
    sh3i32 reserved;                /* 0 */
    double x, z;                    /* where, map metres */
    float y;
    float damageBefore;             /* HIT on a unit: its damage 0..1 before the hit and after it; -1 when not known */
    float damageAfter;
    float reserved2;                /* 0 */
} SH3EvShellImpact;
/* SH3EV_ROUND_LAUNCHED (0.4): a round left its weapon: a torpedo its tube, a depth charge its rack or thrower, a bomb
 * its aircraft, a hedgehog bomb its spigot (each one; a gun's shells raise nothing).  Raised where the round is
 * made, on every unit; the round already exists (GetRound answers). */
typedef struct SH3EvRoundLaunched {
    sh3u32 size;
    sh3i32 kind;                    /* SH3WeaponKind of the weapon that set it off */
    SH3Round round;
    SH3Unit owner;                  /* the unit it belongs to, or SH3_NO_UNIT */
    double x, z;                    /* the round's position, map metres */
    float y;
    float reserved;                 /* 0 */
} SH3EvRoundLaunched;
/* GetRound (0.4) */
typedef struct SH3RoundInfo {
    sh3u32 size;                    /* in: sizeof(SH3RoundInfo) */
    SH3Round round;
    sh3i32 kind;                    /* SH3WeaponKind of the weapon that set it off */
    SH3Unit owner;                  /* as SH3EvRoundLaunched */
} SH3RoundInfo;
/* GetCareer (0.4): the career of the running patrol.  The names are the game's own (its menu strings in the game's
 * language); a text that does not fit is cut. */
typedef struct SH3CareerInfo {
    sh3u32 size;                    /* in: sizeof(SH3CareerInfo) */
    char captain[52];               /* the captain's name, also the name of the career's folder */
    char boat[16];                  /* the boat's name, e.g. "U-48" */
    char boatClass[28];             /* the boat's class as the game names it */
    sh3i32 boatNumber;              /* the number in the boat's name (48), 0 when it has none */
    sh3i32 boatType;                /* the career's boat type: 0 type II, 1 VII, 2 IX, 3 XXI */
    sh3i32 flotilla;                /* the flotilla's id (the game's menu string of its name) */
    char flotillaName[64];
    sh3i32 base;                    /* the home base's id (the game's menu string of its name) */
    char baseName[64];
    sh3i32 rank;                    /* the game's rank: 10 at the start, 11 to 13 as the renown grows */
    float renown;                   /* the career's renown */
    sh3i32 patrol;                  /* the patrol's number, 1 for the career's first */
    char folder[260];               /* the career's folder (where Careers.cfg is), ending in a backslash */
} SH3CareerInfo;
/* GetOptics, SH3EV_VIEW_CHANGED, SH3EV_MAST_MOVED (0.5): what the player looks through.  The camera types are the
 * game's (camera/GameCameras.h; data/Library cameras.dat ties a behaviour to each); mods like GWX may change what
 * a type shows, not its number. */
enum SH3CameraType {
    SH3CAM_NONE = -1, SH3CAM_COMMAND_ROOM_FREE = 0, SH3CAM_FREE = 1, SH3CAM_PERISCOPE = 2, SH3CAM_INTERIOR_FORE = 3,
    SH3CAM_INTERIOR_AFT = 4, SH3CAM_CONNING_DECK = 5, SH3CAM_BINOCULAR = 6, SH3CAM_DECK_GUN = 7,
    SH3CAM_RADIO_SONAR_ROOM = 8, SH3CAM_FLAK_GUN = 9, SH3CAM_A01_GUN = 10, SH3CAM_A02_GUN = 11, SH3CAM_NAVIGATOR = 12,
    SH3CAM_WEAPONS_OFFICER = 13, SH3CAM_OBJECT = 14, SH3CAM_CONNING_TOWER = 15, SH3CAM_CONNING_PERISCOPE = 16,
    SH3CAM_DECK_GUN_ZOOM = 17, SH3CAM_UZO = 18, SH3CAM_RADIO_ROOM_FREE = 19, SH3CAM_CONNING_TOWER_FREE = 20,
    SH3CAM_HELMSMAN = 21, SH3CAM_HYDROPHONE = 22, SH3CAM_RADIO = 23, SH3CAM_CAPTAINS_BED = 24, SH3CAM_WATCH = 25,
    SH3CAM_MUSEUM = 26, SH3CAM_OBSERVATION_PERISCOPE = 27
};
enum SH3Mast { SH3MAST_ATTACK_PERISCOPE = 0, SH3MAST_OBSERVATION_PERISCOPE = 1, SH3MAST_SNORKEL = 2 };
typedef struct SH3Optics {
    sh3u32 size;                    /* in: sizeof(SH3Optics) */
    sh3i32 camera;                  /* SH3CameraType of the active camera */
    sh3i32 scene;                   /* 1 when the game drew the 3D scene in the last frame; 0 a full-screen page (the
                                     * maps, the crew, the logs) */
    float zoom;                     /* the active camera's optical zoom (1: none; the periscopes' and binoculars' power) */
    float eyeAboveWater;            /* metres from the sea's surface at the eye up to the eye (negative under water) */
    float mastRaised[3];            /* SH3Mast: how far raised, 0..1 (the game's own fraction); -1 when the boat has none */
    float mastHead[3];              /* metres from the sea's surface at the mast up to its head (negative under water);
                                     * 0 when the boat has none */
    sh3i32 lensEffect;              /* SH3LensEffectKind drawn in the last frame (after SH3F_GAME_LENS_EFFECT) */
    float lensAmount;               /* its amount, 0..1 */
} SH3Optics;

/* The scene's picture (API 0.7, 5C): while a mod asks (RequestSceneTexture), the game copies the 3D scene once a
 * frame, after the scene and its screen effects and before SH3RL_3D_OVERLAY (the copy has no interface on it).  The
 * copy is an image like LoadImageFile's: DrawImage shows it whole, and Draw3DQuads / Draw3DSprites map their 0..1
 * texture coordinates over it.  The copy is the 3D view's rectangle (its viewport: without letterbox bars, the
 * whole of a wide view); a multisampled scene is resolved.  No depth. */
typedef struct SH3SceneTexture {
    sh3u32 size;                    /* set by the caller: sizeof(SH3SceneTexture) */
    SH3Image image;                 /* the copy (the same handle every frame) */
    sh3i32 width, height;           /* its pixels: the 3D view's size */
    float u0, v0, u1, v1;           /* where the picture lies in the device texture (a card that needs power-of-two
                                     * sizes: a part of it; else 0, 0, 1, 1); the host applies it for the drawing
                                     * calls, a shader (later) needs it */
} SH3SceneTexture;

/* Mod shaders (API 0.7, 5C): Direct3D 9 shader assembly, as the game's own (its terrain, its sun halo): the text
 * fxc writes with /Fc from HLSL, or written by hand.  The host assembles it with the game's engine, so the error a
 * shader has goes to the mods log.  A vertex shader gets each vertex of DrawShaded as
 *   v (dcl_position): the point in the camera's space, in the scene's units (10 m; x right, y up, z ahead),
 *   dcl_color0: its colour, dcl_texcoord0..3: its u, v (mapped into each image's part of its texture),
 * and these constants, filled by the host (c16 on are the mod's, SetShaderConstants):
 *   c0..c3   the projection: dp4 oPos.x, v0, c0 ... dp4 oPos.w, v0, c3
 *   c4..c6   the camera's axes x, y, z in map directions (x east, y up, z north)
 *   c7       the view: width, height in pixels, 1 / width, 1 / height
 *   c8       x: seconds of real time (wrapping every 1024 s); y, z, w 0
 *   c9       the scene's fog colour (r, g, b, 1); c10 its start and end (scene units), 1 / (end - start), 1 if on
 *   c11      x: 1 under water; y, z: the camera's near and far planes (scene units); w: 0.1 (scene units a metre)
 *   c12..c15 0 (kept for later)
 * The fixed function's fog is off while it draws: a shader fogs with c9, c10.  A pixel shader's constants are all
 * the mod's; its samplers s0..s3 hold DrawShaded's images (a sampler without an image: undefined).  Either shader
 * may be left out (0): the game's own transform, or the plain blend of image 0 and the colour; vs_3_0 needs ps_3_0
 * and the other way round.  At most SH3_SHADER_TEXT_MAX bytes a text, SH3_SHADERS_MAX shaders a mod. */
typedef sh3u32 SH3Shader;           /* 0 = none */
enum SH3ShaderStage { SH3SH_VERTEX = 0, SH3SH_PIXEL = 1 };
#define SH3_SHADER_TEXT_MAX 65536
#define SH3_SHADERS_MAX 64
#define SH3_SHADER_MOD_CONSTANT 16  /* the vertex shader's first constant for the mod */
typedef struct SH3ShadedDraw {
    sh3u32 size;                    /* set by the caller: sizeof(SH3ShadedDraw) */
    SH3Shader shader;
    double originX, originY, originZ;   /* map metres, as Draw3DQuads' */
    const SH3Vertex3D *vertices;    /* metres from the origin; colour (its alpha 0 still draws), u, v */
    sh3i32 count;                   /* vertices, three a triangle (both sides drawn), at most SH3_DRAW3D_MAX */
    SH3Image images[4];             /* stages 0..3 (0: none) */
    sh3u32 flags;                   /* SH3D3_NO_DEPTH_TEST, SH3D3_DEPTH_WRITE, SH3D3_ADDITIVE as Draw3DQuads'; else
                                     * the shader's alpha blends.  SH3D3_FOG: E_INVALID (the shader fogs) */
} SH3ShadedDraw;

/* The sky's visibility (API 0.7, 5C): how much of a small disc of the sky the scene hides, counted by the card (an
 * occlusion query, as the game's sun halo).  The host draws the disc, unseen, in the direction asked from the
 * scene's camera just in front of the sky's dome, at the end of the 3D scene (after SH3RL_3D_WORLD, in the pass
 * above the water), and counts its pixels with nothing nearer drawn over them with depth: the units, the boat, the
 * sea, the land, what mods drew with SH3D3_DEPTH_WRITE.  Transparent faces hide it only where the game writes their
 * depth (an object's own setting: the clouds may not; their cover is in GetEnvironment).  The card answers a frame
 * or more later. */
#define SH3_SKY_QUERIES_MAX 16
typedef struct SH3EvViewChanged {   /* polled once per frame: a frame late at most */
    sh3u32 size;
    sh3i32 previousCamera, camera;  /* SH3CameraType */
    sh3i32 previousScene, scene;    /* as SH3Optics.scene */
} SH3EvViewChanged;
enum SH3MastChange {
    SH3MC_START = 1,                /* it began to move (raised or lowered) */
    SH3MC_STOP = 2,                 /* it stopped (fully raised, fully lowered, or halted on the way) */
    SH3MC_HEAD_UP = 3,              /* its head came out of the water */
    SH3MC_HEAD_DOWN = 4             /* its head went under */
};
typedef struct SH3EvMastMoved {     /* polled once per frame, for the player's boat */
    sh3u32 size;
    sh3i32 mast;                    /* SH3Mast */
    sh3i32 change;                  /* SH3MastChange */
    float raised;                   /* 0..1 now */
    float head;                     /* metres above the water now, as SH3Optics.mastHead */
} SH3EvMastMoved;
/* SeaHeight, GetSeaPatch (0.5) */
#define SH3SEA_BILINEAR     0x1u    /* SeaHeight: between the four vertices around, else the nearest vertex */
#define SH3_SEA_GRID        65      /* the wave mesh's vertices per side; the last row and column repeat the first */
typedef struct SH3SeaPatch {
    sh3u32 size;                    /* in: sizeof(SH3SeaPatch) */
    sh3u32 reserved;                /* 0 */
    double originX, originZ;        /* the map position of the patch's centre (vertex 32, 32); the patch repeats every
                                     * period in x and z from there.  It moves with the game's floating origin */
    float periodX, periodZ;         /* metres */
    float heights[SH3_SEA_GRID * SH3_SEA_GRID];     /* metres above the mean level, row by row in z: vertex (ix, iz)
                                     * at [iz * 65 + ix], at map x = originX + (ix / 64 - 0.5) * periodX (z alike) */
} SH3SeaPatch;
/* GetAIContact, GetAIState (0.4): what an AI unit's commander knows and does, as the game's AI holds it.  Only a unit
 * in the 3D scene (SH3UF_SPAWNED) has a commander; the player's boat has one too (its contacts are those the game's
 * AI keeps for it, not the crew's). */
enum SH3AISensor {                  /* the sensor types, the index of SH3AIContact.rate */
    SH3AIS_LOOKOUT = 0, SH3AIS_RADAR = 1, SH3AIS_HYDROPHONE = 2, SH3AIS_SONAR = 3
};
#define SH3AIC_LOOKOUT      0x01u   /* detected by the lookouts in the last scan */
#define SH3AIC_RADAR        0x02u   /* by radar */
#define SH3AIC_HYDROPHONE   0x04u   /* by the hydrophone */
#define SH3AIC_SONAR        0x08u   /* by the active sonar */
#define SH3AIC_LOST         0x10u   /* no longer detected (the position is dead-reckoned) */
#define SH3AIC_NEW          0x20u   /* new in the last scan */
#define SH3AIC_GROUPED      0x40u   /* a hunt group was formed against it */
typedef struct SH3AIContact {
    sh3u32 size;                    /* in: sizeof(SH3AIContact) */
    SH3Unit unit;                   /* the unit that holds the contact */
    SH3Unit target;                 /* the contact's unit, SH3_NO_UNIT when it has left the mission */
    sh3u32 flags;                   /* SH3AIC_* */
    sh3i32 level;                   /* 3 seen (lookouts, sonar), 2 heard or on radar (hydrophone, radar), 1 lost, 0 none */
    float unseenTime;               /* seconds since it was last detected */
    float rate[4];                  /* the detection rate per sensor type (SH3AISensor), 0 when that sensor has none */
    double x, z;                    /* where the unit believes the contact is, map metres */
    float y;
    float range;                    /* metres from the unit */
    float speed;                    /* m/s, along the contact's heading */
    float reserved;                 /* 0 */
} SH3AIContact;
enum SH3AIKind {                    /* the AI's unit kind, from the unit's type */
    SH3AIK_OTHER = 0, SH3AIK_SUBMARINE = 1, SH3AIK_ESCORT = 2 /* warship types 0-4 */, SH3AIK_MERCHANT = 3,
    SH3AIK_WARSHIP = 4 /* warship types 5-13 */, SH3AIK_AIRCRAFT = 5, SH3AIK_LAND = 6
};
enum SH3AIOrder {                   /* a ship commander's current order */
    SH3AIO_NONE = 0, SH3AIO_GO = 1, SH3AIO_SEARCH = 2 /* hold a position and search */, SH3AIO_TURN_AWAY = 3,
    SH3AIO_WAIT = 4, SH3AIO_ZIGZAG = 5
};
typedef struct SH3AIState {
    sh3u32 size;                    /* in: sizeof(SH3AIState) */
    SH3Unit unit;
    sh3i32 kind;                    /* SH3AIKind */
    float skill;                    /* the crew's skill: 0.2, 0.4, 0.6, 0.8 or 1 (the mission's crew rating) */
    sh3i32 contacts;                /* the contacts it holds (GetAIContact's indices 0 .. contacts - 1) */
    float hostileTime;              /* seconds a neutral still treats an attacker as hostile, else 0 */
    sh3i32 attackers;               /* the ships attacking it */
    /* the rest: a ship's commander only (also the aircraft's); 0 and SH3_NO_UNIT for the others */
    SH3Unit target;                 /* the contact it chose to attack */
    sh3i32 order;                   /* SH3AIOrder: the order it carries out */
    sh3i32 orders;                  /* the orders queued, the current one included */
    sh3i32 groupKind;               /* the hunt group it leads or follows: the game's kind 1..5, 0 for none */
    sh3i32 groupLeader;             /* 1 when it leads that group */
    float groupTime;                /* the seconds the group still has */
    float damage;                   /* the rudder and propeller damage its commander reacts to (0 none) */
    float flooding;                 /* its weighted flooding (0 none) */
    sh3i32 evading;                 /* 1 while it evades a torpedo it saw */
    /* a ship's weapons */
    sh3i32 guns;                    /* deck and flak guns */
    sh3i32 depthCharges;            /* the charges left in its racks and K-guns */
    sh3i32 hedgehogSalvos;          /* the hedgehog salvos left */
} SH3AIState;
/* GetUnitDetails (0.3): what a unit is, beyond SH3UnitInfo.  Fields marked 3D are known only while the unit is in
 * the 3D scene (SH3UF_SPAWNED); else -1. */
enum SH3UnitCategory {
    SH3CAT_OTHER = 0, SH3CAT_MERCHANT = 1, SH3CAT_WARSHIP = 2, SH3CAT_SUBMARINE = 3, SH3CAT_AIRCRAFT = 4,
    SH3CAT_LAND = 5                 /* a coastal gun, a harbour unit */
};
typedef struct SH3UnitDetails {
    sh3u32 size;
    SH3Unit unit;
    sh3i32 category;                /* SH3UnitCategory, from the game's unit type */
    sh3i32 guns;                    /* 3D: the guns aboard (deck and flak guns; not depth-charge weapons) */
    sh3i32 groupSize;               /* the units of its group, the leader's included; 0 when not in a group */
    float hitPoints;                /* the class's hit points (its .cfg), 0 when not known */
    float damage;                   /* 3D: 0 intact .. 1 destroyed */
    float flooding;                 /* 3D: 0 .. 1 */
    float tonnage;                  /* GRT (the class data), 0 when not known */
    float maxSpeed;                 /* knots (the class data), 0 when not known */
    float length, beam;             /* metres (the class data), 0 when not known */
} SH3UnitDetails;

/* ------------------------------------------------------------------------------------------------ UI controls (0.3)
 * A mod adds buttons and check boxes to the game's existing pages in the menu ini (data/Menu/menu_1024_768.ini and
 * the other resolutions), with item ids of its own, and registers those ids (RegisterUiControl): their clicks then
 * come to it as SH3EV_UI.  The first mod that registers an id keeps it (a later one: E_REFUSED, logged).  A game
 * control's id may be registered too: the game still does what the control does, the mod is told after. */
enum SH3UiAction {
    SH3UIA_CLICK = 1,               /* a button was clicked (released over it) or its hot key released */
    SH3UIA_CHECK = 2                /* a check box changed; value: its new state (1 checked, 0 not) */
};
typedef struct SH3EvUi {            /* SH3EV_UI: delivered to the mod that registered the control only */
    sh3u32 size;
    sh3u32 control;                 /* the item id */
    sh3i32 action;                  /* SH3UiAction */
    sh3i32 value;
} SH3EvUi;
enum SH3UiControlFlags {            /* SetUiControl: the control's whole look, unless SH3UIF_TEXT_ONLY */
    SH3UIF_HIDDEN = 0x1,            /* not drawn, takes no clicks */
    SH3UIF_DISABLED = 0x2,          /* drawn, takes no clicks and no hot key */
    SH3UIF_CHECKED = 0x4,           /* a check box's state (buttons: no effect) */
    SH3UIF_TEXT_ONLY = 0x8          /* only the text changes; the other flags are ignored */
};

/* ------------------------------------------------------------------------------------------------ props (0.3)
 * A prop is a model of the game's object library (the objects of data/Library, by name) attached to a unit in the
 * 3D scene: drawn with it, moving and rolling with it.  Only the model's geometry is cloned, never its controllers,
 * so a prop cannot change the simulation; any mod may spawn props.  A prop goes with its unit (when the unit leaves
 * the 3D scene or sinks), at the mission's end, or by RemoveProp; it is not saved (spawn it again after a load). */
typedef sh3i32 SH3Prop;             /* > 0; 0 = none */

/* ------------------------------------------------------------------------------------------------ the API table */
typedef struct SH3ModApi {
    sh3u32 size;                    /* sizeof(SH3ModApi) in this game build */
    sh3u32 version;                 /* SH3MOD_API_VERSION of this game build */
    const char *gameBuild;          /* e.g. "SH3-RE x64"; informational */

    /* --- 0.1: registration and basics */
    /* a handler registered from inside a handler (any event) is called from the next raise on */
    int  (SH3MOD_CALL *OnEvent)(int eventId, SH3EventFn fn, void *user);
    int  (SH3MOD_CALL *Log)(const char *text);                     /* one line into the mod's section of the log */
    int  (SH3MOD_CALL *GetModFolder)(char *buffer, sh3u32 bufferSize);  /* "<game folder>\<name>\" */
    int  (SH3MOD_CALL *GetGameFolder)(char *buffer, sh3u32 bufferSize);
    int  (SH3MOD_CALL *IsMainThread)(void);

    /* --- 0.1: queries (WP3) */
    int  (SH3MOD_CALL *GetTime)(SH3Time *out);
    SH3Unit (SH3MOD_CALL *GetPlayerUnit)(void);
    SH3Unit (SH3MOD_CALL *UnitFirst)(void);                         /* every mission unit, spawned or not */
    SH3Unit (SH3MOD_CALL *UnitNext)(SH3Unit unit);                  /* SH3_NO_UNIT after the last */
    int  (SH3MOD_CALL *GetUnit)(SH3Unit unit, SH3UnitInfo *out);
    int  (SH3MOD_CALL *GetContact)(sh3i32 index, SH3Contact *out);  /* the player's contacts, 0..; E_NOTFOUND past the end */
    int  (SH3MOD_CALL *GetCamera)(SH3CameraState *out);
    int  (SH3MOD_CALL *GetGridName)(double lon, double lat, char *buffer, sh3u32 bufferSize);  /* e.g. "AN45"; E_NOTFOUND outside the grid */
    int  (SH3MOD_CALL *GetUserFolder)(char *buffer, sh3u32 bufferSize);     /* the game's user folder (SH3 in Documents) */
    int  (SH3MOD_CALL *GetProfileFolder)(char *buffer, sh3u32 bufferSize);  /* the active player profile's folder */
    /* a value of an ini-style file of the game folder; path relative to it ("data/Cfg/main.cfg"); def when missing */
    int  (SH3MOD_CALL *ReadConfig)(const char *path, const char *section, const char *key, const char *def,
                                   char *buffer, sh3u32 bufferSize);

    /* --- 0.1: actions (WP4) */
    /* a game command, as the player's keys and the interface post it (it goes through the game's command queue and
     * its context rules); E_REFUSED when the game does not take it now (not in the current context, queue full) */
    int  (SH3MOD_CALL *PostCommand)(sh3i32 command, sh3iptr param1, sh3iptr param2, sh3iptr param3);
    sh3i32 (SH3MOD_CALL *GetCommandId)(const char *name);          /* a command's id by name ("Periscope camera"); 0 when unknown */
    /* a standing cap on the time compression, kept until changed (0 removes it); the lowest cap of all mods and of
     * the game's own causes applies, as with the game's causes.  At least 1.  Not in multiplayer games (E_STATE) */
    int  (SH3MOD_CALL *CapTimeCompression)(float maxCompression);
    /* a received radio message (the radio log, the "new radio message" line); from / title 0: the game's defaults
     * (the BdU, the player's boat); flags SH3RadioFlags.  Sent while a message is delivered (from SH3F_RADIO_MESSAGE,
     * SH3OV_RADIO's Message or an SH3EV_RADIO_MESSAGE handler) it waits for the next logic step, as a deferred one.
     * In a mission only */
    int  (SH3MOD_CALL *RadioMessage)(const char *from, const char *title, const char *text, sh3u32 flags);
    /* a line in the message log, said by a crew station (SH3CrewStation); E_NOTFOUND when nobody mans it */
    int  (SH3MOD_CALL *CrewMessage)(sh3i32 station, const char *text);
    /* 2D drawing, only inside SH3EV_RENDER (else E_STATE), in the layer's coordinates (see SH3EvRender) */
    int  (SH3MOD_CALL *DrawString)(float x, float y, const char *text, sh3u32 color, sh3i32 font, sh3i32 align);
    int  (SH3MOD_CALL *DrawRect)(float x, float y, float width, float height, sh3u32 color);    /* filled */
    int  (SH3MOD_CALL *DrawLine)(float x0, float y0, float x1, float y1, sh3u32 color);
    /* a .tga image of the game folder (path relative to it, e.g. "MyMod/compass.tga"); only inside SH3EV_RENDER (the
     * graphics device must exist): load on first use.  Kept until the game closes; the same path gives the same image */
    SH3Image (SH3MOD_CALL *LoadImageFile)(const char *path);
    /* the image stretched over the rectangle (width / height 0: its own size), tinted by color (white: unchanged) */
    int  (SH3MOD_CALL *DrawImage)(SH3Image image, float x, float y, float width, float height, sh3u32 color);
    /* binds a key: defaultKeys e.g. "Ctrl+Shift+F9", "K", "Numpad5", "0x6B" (a virtual-key code) or "" (unbound);
     * the user's [ModKeys] <modid>.<name>= in communitypatches.ini replaces it.  Returns the binding (> 0, also in
     * SH3EvKey) or an error; a key an earlier mod has bound stays with that mod (logged) */
    sh3i32 (SH3MOD_CALL *BindKey)(const char *name, const char *defaultKeys);
    /* plays a .wav file (PCM) of the game folder once, at volume 0..1 times the game's master and effects volumes */
    int  (SH3MOD_CALL *PlaySoundFile)(const char *path, float volume);
    /* a game option (SH3GameOption) as the player sets it in the menus; not written to the game's ini.  When two mods
     * set one option, the last in load order wins (logged) */
    int  (SH3MOD_CALL *SetGameOption)(sh3i32 option, sh3i32 value);
    int  (SH3MOD_CALL *GetGameOption)(sh3i32 option, sh3i32 *value);
    /* one line into the mod's own log, "<game folder>\<mod id>\<mod id>.log" (started anew each run) */
    int  (SH3MOD_CALL *LogFile)(const char *text);
    /* the contact the player has locked (periscope, UZO, binoculars); E_NOTFOUND when none.  In a mission only */
    int  (SH3MOD_CALL *GetLockedTarget)(SH3Contact *out);

    /* ---- mod save data (WP5).  A mod's save data is a set of named byte blocks that belongs to the running mission:
     * written with every save (into <save>.sh3mods), restored when that save is loaded, dropped when the mission
     * ends.  Keys: 1..63 characters of letters, digits, '_', '-' and '.'.  At most 1 MiB per block and 4 MiB per mod.
     * In a mission only.  Data of a mod that is not loaded when a save is loaded is not carried on. */
    /* sets (or with size 0 removes) the block `key` */
    int  (SH3MOD_CALL *PutSaveData)(const char *key, const void *data, sh3u32 size);
    /* copies the block `key` into buffer and sets *size to its length; buffer 0 asks only for the length;
     * E_NOTFOUND when the mod has no such block, E_INVALID when bufferSize is too small (*size is set) */
    int  (SH3MOD_CALL *GetSaveData)(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);

    /* ---- filters, overrides, tunables (WP6).  Simulation changes (a simulation filter, override or tunable) are
     * made in SH3Mod_Init, outside a mission or in SH3EV_MISSION_START (else E_STATE), never in a multiplayer
     * mission, and only by a mod with SH3MOD_AFFECTS_SIM (else E_PRESENTATION). */
    /* adds fn to a filter (SH3FilterId); E_REFUSED for a second mod on a REPLACE filter */
    int  (SH3MOD_CALL *OnFilter)(sh3i32 filter, SH3FilterFn fn, void *user);
    /* claims an override role (SH3OverrideRole) for scope (0 = everything); callbacks points to the role's struct
     * (kept by the host, not copied: it must stay valid until released).  Returns the claim (> 0) or an error;
     * E_REFUSED when another mod's claim overlaps.  Neither a claim nor a release from inside a role's callback
     * (E_STATE) */
    sh3i32 (SH3MOD_CALL *ClaimOverride)(sh3i32 role, const SH3Scope *scope, const void *callbacks, sh3u32 callbacksSize);
    int  (SH3MOD_CALL *ReleaseOverride)(sh3i32 claim);
    /* a named constant of the game (the tunables registry, hook table: name, default, range, class).  The player's
     * [ModTunables] <name>= in communitypatches.ini wins over mods (E_REFUSED); of two mods, the last set wins
     * (logged).  Simulation tunables that differ from their default are recorded in saves like simulation mods */
    int  (SH3MOD_CALL *SetTunable)(const char *name, double value);
    int  (SH3MOD_CALL *GetTunable)(const char *name, double *value);

    /* ---- step 2 */
    /* the light and the sky (in a mission, once the 3D scene exists; E_STATE before) */
    int  (SH3MOD_CALL *GetEnvironment)(SH3Environment *out);

    /* ---- 0.2 (step 3) */
    /* the weather provider's state, also outside its callbacks (after the mod reread its settings, say): applied at
     * the environment's next update.  Only for the mod that owns SH3OV_WEATHER (else E_REFUSED); in a mission only */
    int  (SH3MOD_CALL *SetWeather)(const SH3WeatherState *state);
    /* 3D drawing, only inside SH3EV_RENDER's 3D layers (else E_STATE); see SH3Vertex3D.  E_INVALID: a count that is
     * negative, above SH3_DRAW3D_MAX or not a whole number of primitives, an origin or a point that is not finite, an
     * unknown image.  Lines: count vertices, two a line.  Quads: four vertices a quad, in order round it; image 0: plain
     * colour, else an image of LoadImageFile (its alpha blends).  Sprites: count sprites, the image over each */
    int  (SH3MOD_CALL *Draw3DLines)(double originX, double originY, double originZ, const SH3Vertex3D *vertices,
                                    sh3i32 count, sh3u32 flags);
    int  (SH3MOD_CALL *Draw3DQuads)(double originX, double originY, double originZ, const SH3Vertex3D *vertices,
                                    sh3i32 count, SH3Image image, sh3u32 flags);
    int  (SH3MOD_CALL *Draw3DSprites)(double originX, double originY, double originZ, const SH3Sprite3D *sprites,
                                      sh3i32 count, SH3Image image, sh3u32 flags);

    /* ---- 0.3 (step 7) */
    /* AI units (see SH3UnitControl for the rules).  UnitHold: throttle and rudder -1..1 (E_INVALID outside it or not
     * finite).  UnitOrder: steer to the point (map metres) at speed knots (> 0), ending within radius metres (at least
     * 50).  UnitRelease: ends the controls in flags (SH3UC_*; 0: all of them); releasing SH3UC_LEADER makes the
     * previous leader lead again if it can.  GroupSetLeader: the unit leads its group (E_INVALID when it is in no
     * group); the group re-forms on it */
    int  (SH3MOD_CALL *UnitHold)(SH3Unit unit, float throttle, float rudder);
    int  (SH3MOD_CALL *UnitWeaponsHold)(SH3Unit unit, sh3i32 on);
    int  (SH3MOD_CALL *UnitOrder)(SH3Unit unit, double x, double z, float speed, float radius);
    int  (SH3MOD_CALL *UnitRelease)(SH3Unit unit, sh3u32 flags);
    int  (SH3MOD_CALL *GroupSetLeader)(SH3Unit unit);
    /* any mod; flags 0 and owner "" when no mod controls the unit */
    int  (SH3MOD_CALL *GetUnitControl)(SH3Unit unit, SH3UnitControl *out);
    int  (SH3MOD_CALL *GetUnitDetails)(SH3Unit unit, SH3UnitDetails *out);
    /* the members of the unit's group, index 0 the leader; SH3_NO_UNIT past the last or when it is in no group */
    SH3Unit (SH3MOD_CALL *GroupMember)(SH3Unit unit, sh3i32 index);
    /* UI controls: an item id of the menu ini; any time from SH3Mod_Init on */
    int  (SH3MOD_CALL *RegisterUiControl)(sh3u32 control);
    /* a registered control's look (SH3UiControlFlags) and, unless text is 0, its text; E_REFUSED for a control the mod
     * did not register, E_NOTFOUND while no loaded page has it */
    int  (SH3MOD_CALL *SetUiControl)(sh3u32 control, sh3u32 flags, const char *text);
    /* props: model, an object name of data/Library; offset (3 floats) metres in the unit's frame (x to starboard, y up,
     * z ahead), heading degrees from its bow.  Returns the prop (> 0) or an error: E_NOTFOUND (no such model, or the
     * unit is not in the 3D scene), E_STATE outside a mission */
    SH3Prop (SH3MOD_CALL *SpawnProp)(const char *model, SH3Unit unit, const float *offset, float heading);
    int  (SH3MOD_CALL *MoveProp)(SH3Prop prop, const float *offset, float heading);   /* E_NOTFOUND: gone with its unit */
    int  (SH3MOD_CALL *RemoveProp)(SH3Prop prop);
    /* per-unit data: a mod's named bytes kept with a unit (keys as PutSaveData's; at most 4096 bytes a value and
     * 256 KiB a mod), saved with the game's save like the save data, dropped when the unit leaves the mission; size
     * 0 removes.  GetUnitData as GetSaveData.  In a mission only */
    int  (SH3MOD_CALL *SetUnitData)(SH3Unit unit, const char *key, const void *data, sh3u32 size);
    int  (SH3MOD_CALL *GetUnitData)(SH3Unit unit, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);

    /* ---- 0.4 (step 5A) */
    /* the mod's own random numbers: 32 uniformly distributed bits from the mod's stream `stream` (any number; streams
     * are independent).  Each mission seeds the streams afresh from the game's random state at its start (without
     * drawing from it) and the mod's id; a save keeps them and its load gives them back, so a simulation mod that draws
     * only from here stays deterministic (the same on x86 and x64).  In the mod's callbacks on the game's thread (0
     * elsewhere); outside a mission the streams start from a seed of 0 */
    sh3u32 (SH3MOD_CALL *GetRandom)(sh3u32 stream);
#define SH3_STREAM_AIRSTRIKE 0xFFFFFF01u    /* (0.7) the host draws SpawnAirStrike's seeds from this stream of the mod's;
                                             * streams 0xFFFFFF00 and up are the host's */
    /* rounds: GetRound fills *info (info->size set by the caller) while the round exists; SH3MOD_E_NOTFOUND once it
     * exploded, sank or went with the mission.  SetRoundData / GetRoundData as SetUnitData / GetUnitData (keys, at
     * most 4096 bytes a value, 64 KiB a mod), dropped when the round ends.  Not saved: a loaded save starts with no
     * rounds known.  In a mission only */
    int  (SH3MOD_CALL *GetRound)(SH3Round round, SH3RoundInfo *info);
    int  (SH3MOD_CALL *SetRoundData)(SH3Round round, const char *key, const void *data, sh3u32 size);
    int  (SH3MOD_CALL *GetRoundData)(SH3Round round, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
    /* the career: GetCareer fills *info (info->size set by the caller).  Career data: a mod's named bytes kept with
     * the career (keys as PutSaveData's; at most 64 KiB a value and 1 MiB a mod; size 0 removes), in the file
     * Careers.sh3mods of the career's folder.  The host reads it at the patrol's start and writes it when the patrol
     * ends (after SH3EV_MISSION_END) or the game closes; a loaded save does not take it back (use PutSaveData for
     * what must follow the saves), and a career's deletion removes it.  The data of mods not loaded stays in the
     * file.  GetCareerData as GetSaveData.  In a career patrol only (SH3GM_CAREER, SH3GM_CAREER_SAVE), else
     * SH3MOD_E_STATE */
    int  (SH3MOD_CALL *GetCareer)(SH3CareerInfo *info);
    int  (SH3MOD_CALL *PutCareerData)(const char *key, const void *data, sh3u32 size);
    int  (SH3MOD_CALL *GetCareerData)(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
    /* the AI: GetAIContact fills *out (out->size set by the caller) with contact `index` (0 first) of the unit's
     * commander; SH3MOD_E_NOTFOUND past the last one, or for a unit not in the mission.  GetAIState fills *out with
     * what its commander does.  Both SH3MOD_E_UNSUPPORTED for a unit without a commander (not in the 3D scene, or one
     * the AI has left: a wreck).  The contact list changes with every scan; read it within one callback.  In a mission
     * only */
    int  (SH3MOD_CALL *GetAIContact)(SH3Unit unit, sh3i32 index, SH3AIContact *out);
    int  (SH3MOD_CALL *GetAIState)(SH3Unit unit, SH3AIState *out);

    /* ---- 0.5 (step 5B) */
    /* the sea: SeaHeight gives the sea's height in metres above its mean level at the map position (x, z), as the
     * game's wave mesh has it this frame: SH3SEA_BILINEAR interpolates between the four vertices around (as the
     * game's floating objects), else the nearest vertex (as the sensors and the torpedoes).  GetSeaPatch copies the
     * whole mesh (out->size set by the caller).  Both use the sea's own scale, not the periscope's zoom (the game
     * stretches the drawn sea by the optical zoom while it draws).  E_INVALID: a position not finite or farther than
     * 1e9 m from the map's origin.  In a mission only (else E_STATE) */
    int  (SH3MOD_CALL *SeaHeight)(double x, double z, sh3u32 flags, float *height);
    int  (SH3MOD_CALL *GetSeaPatch)(SH3SeaPatch *out);
    /* the optics: GetOptics fills *out (out->size set by the caller).  The first call turns the host's watch on (the
     * scene and lens fields are from the frames after it).  In a mission only (else E_STATE) */
    int  (SH3MOD_CALL *GetOptics)(SH3Optics *out);

    /* ---- 0.7 (5C) */
    /* the scene's picture: on 1 asks the game to copy it every frame (the copy costs a little each frame: ask only
     * while you use it), 0 stops asking.  Valid at any time */
    int  (SH3MOD_CALL *RequestSceneTexture)(sh3i32 on);
    /* the copy of this frame: inside SH3EV_RENDER's SH3RL_3D_OVERLAY and SH3RL_TOP layers only (else E_STATE);
     * E_NOTFOUND when no copy was made this frame (nobody asked, no 3D scene, the device could not make it) */
    int  (SH3MOD_CALL *GetSceneTexture)(SH3SceneTexture *out);
    /* mod shaders (see SH3ShadedDraw).  CreateShader: either text may be 0, not both.  E_INVALID: a text too long or
     * not a vs / ps of its kind, vs_3_0 without ps_3_0, an error in the assembly (logged); E_UNSUPPORTED: the card has
     * no pixel shaders or not that version; E_REFUSED: the mod has SH3_SHADERS_MAX.  Before the game's 3D engine
     * starts (a mod's init) the texts are kept and assembled at the first DrawShaded, which then answers these.
     * Valid at any time */
    int  (SH3MOD_CALL *CreateShader)(const char *vertexAsm, const char *pixelAsm, SH3Shader *out);
    int  (SH3MOD_CALL *DestroyShader)(SH3Shader shader);
    /* count registers of 4 floats from first: SH3SH_VERTEX from SH3_SHADER_MOD_CONSTANT to 255, SH3SH_PIXEL 0 to 223.
     * Kept with the shader, sent before each of its draws */
    int  (SH3MOD_CALL *SetShaderConstants)(SH3Shader shader, sh3i32 stage, sh3i32 first, sh3i32 count,
                                           const float *values);
    /* triangles with the shader, inside SH3EV_RENDER's 3D layers (else E_STATE).  E_INVALID as Draw3DQuads', and an
     * unknown shader (E_NOTFOUND: destroyed, or another mod's) */
    int  (SH3MOD_CALL *DrawShaded)(const SH3ShadedDraw *draw);
    /* the sky's visibility: slot 0 .. SH3_SKY_QUERIES_MAX - 1 (the mod's own); the disc's centre as a compass bearing
     * and an elevation above the horizontal (-90..90), degrees, seen from the camera; radius its angular radius in
     * degrees (above 0, at most 10).  Asks the slot to measure this frame (a slot still waiting for the card measures
     * again after its answer) and gives the slot's last answer in *visible: the fraction of the disc's part on the
     * screen that nothing hides, 0..1, or -1 when none of it was on the screen.  E_NOTFOUND (and -1) before the
     * slot's first answer.  Inside SH3EV_RENDER only (else E_STATE); E_UNSUPPORTED on a card without occlusion
     * queries.  The camera under water measures nothing (no pass above the water) */
    int  (SH3MOD_CALL *QuerySkyVisibility)(sh3u32 slot, float bearing, float elevation, float radius,
                                           float *visible);
    /* the sensors (5D D1): GetSensor fills *out (out->size set by the caller) with the unit's sensor `index` (0 first);
     * E_NOTFOUND past the last one or for a unit not in the mission; E_UNSUPPORTED for a unit without sensors the
     * game knows (no AI commander: a wreck, a unit outside the 3D scene).  In a mission only (else E_STATE) */
    int  (SH3MOD_CALL *GetSensor)(SH3Unit unit, sh3i32 index, SH3SensorInfo *out);
    /* an air strike (5D D3): `planes` (1..SH3_AIRSTRIKE_PLANES_MAX) aircraft of squadron `squadron` (an index into the
     * base's air group now) of the air base or carrier `base` attack `target`, as the game's own strikes (their seed
     * from the mod's GetRandom stream SH3_STREAM_AIRSTRIKE).  Queued: the aircraft are created at the next logic step
     * (SH3EV_AIRSTRIKE then).  A simulation mod only (else E_PRESENTATION).  E_STATE outside a mission, in a
     * multiplayer mission or while a save's history is replayed; E_NOTFOUND: either unit not in
     * the mission; E_UNSUPPORTED: the base has no air group now (not an air base or carrier, or none at this date);
     * E_INVALID: the squadron (none, or no aircraft class), planes, the base as the target */
    int  (SH3MOD_CALL *SpawnAirStrike)(SH3Unit base, sh3i32 squadron, sh3i32 planes, SH3Unit target);

    /* ---- 0.8 (5E) */
    /* AI actions: one-shot commands an AI unit carries out at its next simulation step, as its own AI would (the same
     * weapons, their stocks, reloads and damage).  The rules of the unit actions (see SH3UnitControl: in a mission,
     * SH3MOD_AFFECTS_SIM, not multiplayer, not a unit another mod controls), and the unit must be in the 3D scene
     * then: a command the unit could not take within a few frames (not spawned) is dropped (logged).  SH3MOD_OK says
     * the command is queued, not that the weapon could fire (a rack still dropping, an empty thrower, a damaged
     * mount: nothing happens).  Ships, except UnitReleaseBombs (aircraft); E_UNSUPPORTED for the other kind.
     * UnitSetTarget: the ship's target now, one of its contacts (E_INVALID for itself); a contact it does not have
     * leaves its target as it is.  Its next contact scan chooses again (about a second): hold a target with
     * SH3OV_UNIT_AI's SH3AD_TARGET.  UnitDropCharges: every depth-charge rack drops one charge set to depth metres
     * (limited to the ship's deepest setting).  UnitThrowCharges: every side thrower throws one, its range table entry
     * nearest range metres.  UnitFireHedgehog: the ahead-thrower fires a salvo.  UnitStarShell: a gun that bears and
     * has star shells fires one over the map point (x, z), at the game's height.  UnitLeaveFormation: the ship leaves
     * its formation and drops its orders and groups, as at its first damage (E_INVALID: in no group).
     * UnitReleaseBombs: the aircraft releases count bombs (0: all), a quarter second apart */
    int  (SH3MOD_CALL *UnitSetTarget)(SH3Unit unit, SH3Unit target);
    int  (SH3MOD_CALL *UnitDropCharges)(SH3Unit unit, float depth);
    int  (SH3MOD_CALL *UnitThrowCharges)(SH3Unit unit, float depth, float range);
    int  (SH3MOD_CALL *UnitFireHedgehog)(SH3Unit unit);
    int  (SH3MOD_CALL *UnitStarShell)(SH3Unit unit, double x, double z);
    int  (SH3MOD_CALL *UnitLeaveFormation)(SH3Unit unit);
    int  (SH3MOD_CALL *UnitReleaseBombs)(SH3Unit unit, sh3i32 count);
    /* The AI's orders.  UnitOrders, GroupTask: queued as the AI actions above (ships; the same rules).  UnitOrders:
     * count orders (0..16; E_INVALID for a bad one, and nothing is queued) replace the ship's order list, or follow it
     * with SH3AO_APPEND; replacing with count 0 clears it (the ship takes its waypoints or its formation station
     * again).  A mod's UnitOrder or UnitHold steers over the list.  GroupTask: the ship's formation forms a group of
     * escorts for task (SH3AT_HUNT .. SH3AT_NIGHT_SEARCH; E_INVALID otherwise) on contact, a submarine the ship has as
     * a contact, as the formation's leader does at a contact report: the game picks the escorts the task can take and
     * gives them their orders; nothing happens when no escort can take it, the contact is not one of the ship's or a
     * group already has it.
     * UnitFireGuns, UnitFlyTo: controls (see SH3UnitControl; UnitRelease ends them).  UnitFireGuns: the ship's guns
     * engage target only, when a lookout sees it and a gun bears (ships; E_INVALID for itself or none, E_NOTFOUND for a
     * target not in the mission); the control ends when the target sinks or leaves (SH3CE_TARGET_GONE).  A weapons hold
     * wins over it.  UnitFlyTo: an aircraft flies to (x, z) at altitude metres (1..15000) and speed knots (> 0, at most
     * 1000), over its waypoints and its attack, until it is within radius metres (at least 50; SH3CE_ARRIVED); aircraft
     * only (E_UNSUPPORTED for the other units), any aircraft */
    int  (SH3MOD_CALL *UnitOrders)(SH3Unit unit, const SH3AIOrderEntry *orders, sh3i32 count, sh3u32 flags);
    int  (SH3MOD_CALL *GroupTask)(SH3Unit unit, SH3Unit contact, sh3i32 task);
    int  (SH3MOD_CALL *UnitFireGuns)(SH3Unit unit, SH3Unit target);
    int  (SH3MOD_CALL *UnitFlyTo)(SH3Unit unit, double x, double z, float altitude, float speed, float radius);
    /* The damage zones (0.8).  GetZone: any mod, in a mission (see SH3ZoneInfo); E_NOTFOUND for an index past the
     * last (index 0 gives the count).  SetZoneState: a simulation mod's change of a zone's damage, openness and
     * flooding (each 0..1; a negative value keeps the zone's): the state only, as a save holds it (no explosion, fire
     * or crew report; the flooding and the buoyancy follow from the next frame).  SinkUnit: the ship's hull has no hit
     * points left: it breaks up and sinks from the next frame, as when a hit takes them (SH3OV_DAMAGE's Sink is
     * asked); E_UNSUPPORTED for a ship the game keeps from sinking (an invulnerable or unbreakable one), SH3MOD_DEFAULT
     * when it is sinking already.  Both: in a mission, not while a save loads, not in multiplayer (E_STATE). */
    int  (SH3MOD_CALL *GetZone)(SH3Unit unit, sh3i32 index, SH3ZoneInfo *out);
    int  (SH3MOD_CALL *SetZoneState)(SH3Unit unit, sh3i32 index, float level, float water, float flood);
    int  (SH3MOD_CALL *SinkUnit)(SH3Unit unit);
    /* The campaign's units (0.9; see SH3SpawnGroup).  SpawnGroup, RemoveGroup, SetRoute: a simulation mod, in a mission,
     * not while a save loads, not in multiplayer (E_STATE); queued (at most 64 waiting: E_REFUSED) and carried out at
     * the next logic step, reported by SH3EV_CAMPAIGN_ACTION with *ticket.  SpawnGroup: E_INVALID for a bad definition
     * (a field out of range, a name in use, an unknown country, a class not of the country's ships, no
     * class of `type` in service; the mods log says which).  RemoveGroup: the unit's group (or the unit on its own)
     * leaves the mission, from the 3D world as when it goes out of range; E_INVALID for a player's boat, E_NOTFOUND.
     * SetRoute: the route of the unit's group (its leader's waypoints) or of the unit on its own is replaced by count
     * points (0..SH3_ROUTE_POINTS_MAX; 0: straight on), from the first; the group's units in the 3D world take the new
     * waypoints too.  GetRandomGroup: any mod, in a mission (out->size set by the caller); E_NOTFOUND for an index
     * past the last (index 0 gives the count) */
    int  (SH3MOD_CALL *SpawnGroup)(const SH3SpawnGroup *group, sh3u32 *ticket);
    int  (SH3MOD_CALL *RemoveGroup)(SH3Unit unit, sh3u32 *ticket);
    int  (SH3MOD_CALL *SetRoute)(SH3Unit unit, const SH3RoutePoint *points, sh3i32 count, sh3u32 flags, sh3u32 *ticket);
    int  (SH3MOD_CALL *GetRandomGroup)(sh3i32 index, SH3RandomGroupInfo *out);
    /* The crew (0.10; see SH3CrewMemberInfo).  GetCrewMember, GetCrewCompartment, GetCrewItem: any mod, in a mission;
     * E_NOTFOUND for an empty record.  The changes: a simulation mod, in a mission, not while a save loads, not in
     * multiplayer (E_STATE); carried out at once.  SetCrewState: a record's fatigue and morale (a negative value
     * keeps it), held to his range (SH3CrewMemberInfo's); E_REFUSED for a lost man, here and below.  SetCrewHealth: a record's hit points (above -1; at most
     * his full ones): a fit man at 0 or below is wounded (SH3EV_CREW_CASUALTY), a wounded man at his full hit points
     * is fit again, as the game does.  SetOxygen: the air used while submerged, 0..1 (SH3CrewTick.oxygen; the
     * game's watch tick adds to it under water with its realism setting on; at 1 the game logs the air's end and the
     * whole crew is lost; it is cleared with the air intake open).
     * MoveCrew: a crew record (not an officer's post) to another compartment, as the page's own transfer does it
     * (the places, the fatigue of leaving the quarters, the levels and the page's bars); E_REFUSED when the
     * compartment is destroyed, flooded or full, or takes no wounded man (damage control); E_INVALID for an
     * officer's post */
    int  (SH3MOD_CALL *GetCrewMember)(SH3CrewMember member, SH3CrewMemberInfo *out);
    int  (SH3MOD_CALL *GetCrewCompartment)(sh3i32 category, SH3CrewCompartmentInfo *out);
    int  (SH3MOD_CALL *GetCrewItem)(sh3i32 item, SH3CrewItemInfo *out);
    int  (SH3MOD_CALL *SetCrewState)(SH3CrewMember member, float fatigue, float morale);
    int  (SH3MOD_CALL *SetCrewHealth)(SH3CrewMember member, float hitPoints);
    int  (SH3MOD_CALL *SetOxygen)(float used);
    int  (SH3MOD_CALL *MoveCrew)(SH3CrewMember member, sh3i32 category);
    /* the career's records (0.10): any mod, with a career loaded (else SH3MOD_E_STATE).  GetCareerPatrol fills a
     * finished patrol's record (patrol 1..the patrols done, SH3MOD_E_NOTFOUND past them; careerRenown is the career's
     * now, crewMedalsMax and promotionsMax 0); GetSunkShip one of its sunk ships (index from 0, at most 100 kept);
     * GetDestroyedUnit one unit of the running mission's tally (in a mission; index from 0). */
    int  (SH3MOD_CALL *GetCareerPatrol)(sh3i32 patrol, SH3CareerPatrol *out);
    int  (SH3MOD_CALL *GetSunkShip)(sh3i32 patrol, sh3i32 index, SH3SunkShip *out);
    int  (SH3MOD_CALL *GetDestroyedUnit)(sh3i32 index, SH3DestroyedUnit *out);
    /* the career's changes (0.10): a simulation mod, with a career loaded, not in a multiplayer mission or a save's
     * replay.  SetRenown sets the career's renown (finite, -1000000..10000000); AwardMedal gives (1) or takes (0) the
     * captain's medal of slot 0..9 (SH3CaptainAwards' slots; the game sets them again by its rules at each patrol's
     * end, where SH3OV_CAREER's CareerAwards keeps them).  Between patrols only (in a mission SH3MOD_E_STATE):
     * SetPatrolGrid sets the coming patrol's area (1..9 letters and digits); SetFlotilla moves the career to a
     * flotilla (its id, as GetCareer's) active at the career's date as the transfer page does: the transfer's days
     * pass, the boat goes to the flotilla's base, a new area is drawn (SH3MOD_E_NOTFOUND: no such flotilla now). */
    int  (SH3MOD_CALL *SetRenown)(float renown);
    int  (SH3MOD_CALL *AwardMedal)(sh3i32 slot, sh3i32 awarded);
    int  (SH3MOD_CALL *SetPatrolGrid)(const char *area);
    int  (SH3MOD_CALL *SetFlotilla)(sh3i32 flotilla);
    /* the radio (0.11), in a mission (else SH3MOD_E_STATE): GetRadioState, GetRadioLog (index 0 the oldest entry,
     * SH3MOD_E_NOTFOUND past the last); ReportContact: the unit's radio contact report to the player now, as the
     * game's own (a simulation mod, not in a multiplayer mission or a save's replay; reported only within the
     * report range of Contacts.cfg, as the game's: SH3MOD_E_REFUSED beyond it) */
    int  (SH3MOD_CALL *GetRadioState)(SH3RadioState *out);
    int  (SH3MOD_CALL *GetRadioLog)(sh3i32 index, SH3RadioLogEntry *out);
    int  (SH3MOD_CALL *ReportContact)(SH3Unit unit);
    /* the time compression now and the causes' limits (0.11); any time */
    int  (SH3MOD_CALL *GetTimeCompression)(SH3TimeCompression *out);
    /* the crew report state and the music (0.12), in a mission (else SH3MOD_E_STATE) */
    int  (SH3MOD_CALL *GetSituation)(SH3Situation *out);
    /* the event camera's view (0.12), in a mission (else SH3MOD_E_STATE) */
    int  (SH3MOD_CALL *GetEventView)(SH3EventView *out);
    /* the player's submarine (0.13), in a mission (else SH3MOD_E_STATE; SH3MOD_E_NOTFOUND without the boat) */
    int  (SH3MOD_CALL *GetBoatState)(SH3BoatState *out);
    /* one of the game's menu strings (0.13; the language's menu text file, by its id), any time: SH3MOD_E_NOTFOUND
     * for a missing id, SH3MOD_E_INVALID when the buffer cannot take the text and its 0 */
    int  (SH3MOD_CALL *GetMenuString)(sh3i32 id, char *buffer, sh3u32 size);
    /* an order into the crew's order queue (0.13; a simulation mod, in a mission, not in a multiplayer mission or a
     * save's replay): command is the game's command id (CommandId), carried out by the crew member it belongs to as
     * one the player gave.  As the game's queue: SH3MOD_E_REFUSED when it is full or its last order is the same.
     * flags SH3CO_HEAD: into the queue's first entry, replacing the order there, without those checks */
    int  (SH3MOD_CALL *QueueCrewOrder)(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3, sh3u32 flags);
    /* (0.13) writes a loaded texture's pixels (level 0; the smaller levels made again from it): width x height
     * pixels 0xAARRGGBB, rows top down, the texture's own size; at once (call it from a frame or render event).
     * SH3MOD_E_NOTFOUND: no texture of that name; SH3MOD_E_STATE: not an uncompressed 32-bit 2D texture (see
     * SH3F_TEXTURE_LOAD) or it cannot be locked; SH3MOD_E_INVALID: another size.  Presentation; the texture keeps
     * the pixels until it is loaded again */
    int  (SH3MOD_CALL *UpdateTexture)(const char *name, const sh3u32 *argb, sh3i32 width, sh3i32 height);
    /* (0.13) a weather type's environment colour table (0 clear, 1 overcast, 2 rain), in a mission: copies up to
     * max sets, *count is the table's number of sets (sets may be 0 with max 0) */
    int  (SH3MOD_CALL *GetEnvColorTable)(sh3i32 weatherType, SH3EnvColorSet *sets, sh3i32 max, sh3i32 *count);
    /* (0.13) replaces a weather type's table (count must be its number of sets; SH3MOD_E_INVALID otherwise): the
     * colours read from the next frame on, until the mission ends.  A simulation action (in a mission, not in a
     * multiplayer mission or a save's replay; SH3F_ENV_COLOR still filters the colours read) */
    int  (SH3MOD_CALL *SetEnvColorTable)(sh3i32 weatherType, const SH3EnvColorSet *sets, sh3i32 count);
    /* new functions are appended here */
} SH3ModApi;

/* true when `api` has the member `fn` (a function added after the version the mod needs) */
#define SH3MOD_HAS(api, fn) ((api)->size >= offsetof(SH3ModApi, fn) + sizeof((api)->fn) && (api)->fn != 0)

typedef int  (SH3MOD_CALL *SH3ModInitFn)(const SH3ModApi *api, SH3ModInfo *info);
typedef void (SH3MOD_CALL *SH3ModShutdownFn)(void);

#endif /* SH3MOD_H */
