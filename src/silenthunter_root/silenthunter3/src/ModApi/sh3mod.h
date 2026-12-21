/* sh3mod.h -- the SH3-RE mod API: the one header a mod author needs.
 *
 * Design: docs/modernization/MOD_API_DESIGN.md.  Status: API 0.1 (step 1 in progress); until 1.0 the table may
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
#else
#include <stdint.h>
typedef uint8_t  sh3u8;
typedef int32_t  sh3i32;
typedef uint32_t sh3u32;
typedef int64_t  sh3i64;
typedef uint64_t sh3u64;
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
#define SH3MOD_API_VERSION_MINOR 1
#define SH3MOD_API_VERSION ((SH3MOD_API_VERSION_MAJOR << 16) | SH3MOD_API_VERSION_MINOR)

/* ------------------------------------------------------------------------------------------------ results */
#define SH3MOD_OK             0
#define SH3MOD_DEFAULT        1     /* a provider or filter: let the game's own logic decide this call */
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
    sh3u32 apiVersion;              /* set to SH3MOD_API_VERSION */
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
    SH3EV_DEVICE_LOST = 5,          /* the graphics device was lost                             SH3EvHeader */
    SH3EV_DEVICE_RESET = 6,         /* the graphics device is back                              SH3EvHeader */
    SH3EV_MISSION_START = 7,        /* a mission, patrol or career start                        SH3EvMission */
    SH3EV_MISSION_END = 8,          /* the player left the mission                              SH3EvMission */
    SH3EV_SAVE_LOADED = 9,          /* a save was loaded                                        SH3EvSave */
    SH3EV_SAVE_WRITTEN = 10,        /* a save was written                                       SH3EvSave */
    SH3EV_COMMAND = 11,             /* a game command was executed                              SH3EvCommand */
    SH3EV_KEY = 12,                 /* a key binding of this mod was pressed                    SH3EvKey */
    SH3EV_SHUTDOWN = 13,            /* the game is closing (before SH3Mod_Shutdown)             SH3EvHeader */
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
    float gameDt;                   /* game seconds of this sub-step (at most 1) */
} SH3EvSimStep;

/* ------------------------------------------------------------------------------------------------ the API table */
typedef struct SH3ModApi {
    sh3u32 size;                    /* sizeof(SH3ModApi) in this game build */
    sh3u32 version;                 /* SH3MOD_API_VERSION of this game build */
    const char *gameBuild;          /* e.g. "SH3-RE x64"; informational */

    /* --- 0.1: registration and basics */
    int  (SH3MOD_CALL *OnEvent)(int eventId, SH3EventFn fn, void *user);
    int  (SH3MOD_CALL *Log)(const char *text);                     /* one line into the mod's section of the log */
    int  (SH3MOD_CALL *GetModFolder)(char *buffer, sh3u32 bufferSize);  /* "<game folder>\<name>\" */
    int  (SH3MOD_CALL *GetGameFolder)(char *buffer, sh3u32 bufferSize);
    int  (SH3MOD_CALL *IsMainThread)(void);
    /* new functions are appended here */
} SH3ModApi;

/* true when `api` has the member `fn` (a function added after the version the mod needs) */
#define SH3MOD_HAS(api, fn) ((api)->size >= offsetof(SH3ModApi, fn) + sizeof((api)->fn) && (api)->fn != 0)

typedef int  (SH3MOD_CALL *SH3ModInitFn)(const SH3ModApi *api, SH3ModInfo *info);
typedef void (SH3MOD_CALL *SH3ModShutdownFn)(void);

#endif /* SH3MOD_H */
