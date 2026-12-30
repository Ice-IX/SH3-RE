// ModHost.h -- the mod API host inside sh3.exe (docs/modernization/MOD_API_DESIGN.md, MOD_API_STEP1_WORKPLAN.md).
// Internal: the game's code uses ModHooks.h; mods use sh3mod.h.  Compiled only with SH3MOD_ENABLED.
#ifndef MODHOST_H
#define MODHOST_H

#include "sh3mod.h"
#include <stddef.h>
#include <string>
#include <vector>

struct SH3ModUnitControl;                   // ModFilterHooks.h (step 7)
struct SH3ModUnitCommand;                   // ModFilterHooks.h (5E E2)
struct SH3ModOverrideMatch;                 // ModFilterHooks.h (step 5A)

namespace sh3mod
{
// Handlers per event id: the hook macros test this before building a payload, so a hook costs one load and
// one compare when no mod listens.
extern int g_eventHandlers[SH3EV_COUNT_];
extern unsigned char g_filterCount[SH3F_COUNT_];   // handlers per filter (ModFilterHooks.h's SH3MOD_FILTERING)
extern bool g_inMission;                    // between SH3EV_MISSION_START and SH3EV_MISSION_END (set by the hooks)
extern bool g_multiplayer;                  // that mission is a multiplayer game (set by the hooks)
extern bool g_replaying;                    // a save's history is being replayed (5H H2: no time compression cause asked)
void TcRecord(int cause, int site, sh3u32 unit, float limit);   // (5H H2) a cause's limit, for SH3EV_TC_CHANGED
void TcFrame(bool mapOpen);                 // CGame::Action after the mods' caps: SH3OV_TC_POLICY's Frame
sh3u32 TcContactUnit(const void *contact);  // a contact's unit (SH3_NO_UNIT: a group's, or lost)
void TcCauseState(int cause, float *limit, float *compression, float *maximum);   // the manager's, for ModTcCause
extern int g_keyBindings;                   // active key bindings: the frame hook runs for them as well (WP4)
extern int g_radioDeferred;                 // SH3RADIO_DEFERRED messages waiting: the logic step hook runs for them
extern bool g_opticsAsked;                  // a mod called GetOptics: the frame and scene hooks watch the view (5B)
#define SH3MOD_OPTICS_WATCHED() (sh3mod::g_opticsAsked || sh3mod::g_eventHandlers[SH3EV_VIEW_CHANGED] \
                                 || sh3mod::g_eventHandlers[SH3EV_MAST_MOVED])
// The lens effect (5B): CGameSim::DrawMuseum, before the scene (SH3F_GAME_LENS_EFFECT; notes that the scene was
// drawn), and after the post effect (puts the game's values back as its own drawing would have left them).
void SceneLens(int *mode, float *amount, bool underwater, bool hasTexture);
void SceneLensEnd(int *mode, float *amount, bool hasTexture);
extern bool g_lensChanged;
// The sun (5B, SH3F_SUN_VISIBILITY): DrawMuseum before the scene hides the disc for the frame (*visible: the sun
// object's flag) and keeps the halo factor; its end puts the flag back.  Around CSunHalo::Render the glare's intensity
// is scaled and put back.
void SceneSun(bool *visible, bool underwater);
void SceneSunEnd();
void SunHaloScale(float *intensity);
void SunHaloBack();
extern bool g_sunHidden, g_sunHaloScaled;
// The sea's tile size (0.13, SH3F_SEA_TILE_SCALE): CWaterObject::RenderReflection, after the mirroring; the result
// stays in the sea until DrawMuseum puts its own back at the frame's end.
void SeaTileScale(float *x, float *z, float cameraUpY, bool underwater);
extern bool g_timeCapActive;                // a mod's time compression cap stands (WP4)
void ApplyTimeCaps();                       // CGame::Action, next to the game's own causes

// The save side file (ModSave.cpp, WP5): <folder>\<name>.sh3mods next to the game's save files.
void SaveBegin(const char *folder, const char *name);              // SH3EV_SAVE_BEGIN, then the temporary file
void SaveEnd(const char *folder, const char *name, bool saved);    // the temporary in place (or gone); SAVE_WRITTEN
void SaveLoading(const char *folder, const char *name);            // reads the file, compares the simulation mods

void Startup(const char *exeDir);           // WinMain, after communitypatches.ini: find, load and initialize mods
void Shutdown();                            // WinMain's end: SH3EV_SHUTDOWN, SH3Mod_Shutdown, FreeLibrary
void Raise(int eventId, const void *payload);

int  ModCount();                            // loaded mods
const char *CurrentModId();                 // the mod whose code runs now (crash attribution), or 0

// The payload builders of the game's events (ModEvents.cpp; called through ModHooks.h's SH3MOD_EV_* macros).
void EvFrame(float dt, float timeCompression, bool paused, bool windowActive);
void EvSimStep(float gameDt);
void EvLogicStep(float gameDt, long date, long time);
void EvRender(int layer, int width, int height);
// the 3D layers (step 3): camera = the scene's sCamera; fog = the scene's (3D_WORLD; start / end in scene units)
void EvRender3D(int layer, void *camera, int width, int height, bool underwater, unsigned fogColor, float fogStart,
                float fogEnd);
void EvHeader(int eventId);
void EvMission(int eventId, int gameMode, bool multiplayer);
// 5F: a mission is loading (CGameInfo::LoadMission, before SH3EV_MISSION_START): whether it is a multiplayer one
// (the simulation roles are not owned from here; ModCampaign.cpp)
void MissionLoading(bool multiplayer);
void EvCommand(int command, const char *name, intptr_t p1, intptr_t p2, intptr_t p3);

// ---- for the game's filter and override hooks (ModConflicts.cpp, WP6).  A hook marks itself present at startup
// (SetHookPresent), so that mods can register for it, and calls the runner where the game computed the value.
void SetHookPresent(bool filter, int id);   // filter: an SH3FilterId, else an SH3OverrideRole
bool FilterUsed(int filter);                // a mod has the filter (skip building the context otherwise)
void MarkHookSites();                       // Startup: the filters this build hooks (kFilters' value types)
float FilterF32(int filter, const void *context, float value);     // the combined value (MULTIPLY / MIN / MAX / ...)
double FilterF64(int filter, const void *context, double value);
sh3i32 FilterI32(int filter, const void *context, sh3i32 value);
void FilterValue(int filter, const void *context, void *value, size_t size);   // CHAIN / REPLACE on a struct
struct ModRecord;
struct OverrideClaim {                      // one mod's claim of a role
    int id;
    ModRecord *mod;
    int role;
    sh3u32 mask;
    int side;
    std::string unitClass;
    std::vector<SH3Unit> units;
    int weapon, sensor;
    const void *callbacks;                  // the role's callbacks struct (call them with CurrentScope(mod))
    sh3u32 callbacksSize;
    OverrideClaim() : id(0), mod(0), role(0), mask(0), side(0), weapon(0), sensor(0), callbacks(0), callbacksSize(0) {}
};
struct OverrideMatch {                      // what the game knows about the case (SH3SCOPE_* bits in have)
    sh3u32 have;
    int side;
    const char *unitClass;
    SH3Unit unit;
    int weapon, sensor;
};
const OverrideClaim *FindOverride(int role, const OverrideMatch &match);  // the owner, or 0: the game's own logic
// Step 3: the roles with an owner now (a simulation role not in a multiplayer mission), and the owner's callback for
// the game's hook (ModFilterHooks.h's SH3MOD_OWNED / SH3MOD_OVERRIDE; the calls per role are listed there).
extern unsigned char g_roleOwned[SH3OV_COUNT_];
int OverrideCall(int role, int call, const void *context, void *out);
// Step 5A: a scoped role's call (SH3MOD_OVERRIDE_AT): the claim covering the case, cached per unit (and weapon and
// sensor) until a claim changes; SH3MOD_DEFAULT when no claim covers it.
int OverrideCallAt(int role, const SH3ModOverrideMatch *match, int call, const void *context, void *out);
const OverrideClaim *OwnerFor(int role, const OverrideMatch &match);   // the cached FindOverride

// Step 5A, ModRounds.cpp: the rounds' handles (SH3MOD_ROUND, SH3MOD_ROUND_GONE)
extern int g_rounds;                        // handles held now
sh3u32 RoundOf(const void *ammo, int kind, sh3u32 owner);
void RoundGone(const void *ammo);

// 5H H1, ModRadio.cpp: the source of the next radio message (SH3RadioSource, set by its caller through
// SH3MOD_RADIO_SOURCE, taken by ShowRadioMessage) and whether the campaign's caller drops the time compression after
// the last one (SH3MOD_RADIO_TC_DROP)
extern int g_radioSource;
extern bool g_radioTcDrop;
extern int g_radioBusy;                     // a radio message is being delivered (its filter, owner, event): a mod's
                                            // RadioMessage then waits for the next logic step
// Step 5A, ModCareer.cpp: a career deleted (SH3MOD_CAREER_DELETED); careersCfg: the path of its Careers.cfg
void CareerDeleted(const char *careersCfg);
double TunableValue(int index, double def); // the game's table index (ModTunables.cpp); def when nobody set it
// Step 5C, ModEvents.cpp: SH3RL_3D_SKY from Sky::AfterRender (the dome's sObject and its transform to the camera)
void SkyLayer(void *camera, void *dome, const void *transform);
// 5D D1, ModUnits.cpp: SH3F_CONTACT_REPORT at a site (SH3CR_*): v the bearing, range, angle on the bow, speed; only the
// fields (SH3CRF_*) are asked and written back
void ContactReport(int site, const void *contact, float *v, unsigned fields);
// 5D D3, ModAirStrike.cpp: SpawnAirStrike's queue, taken by UpdateAirStrikes on the server at each logic step
extern int g_airQueued;
void AirSpawnRun();
// 5F F2, ModCampaign.cpp: SpawnGroup's, RemoveGroup's and SetRoute's queue, taken by ApplyLogicUpdate on the server
extern int g_campaignQueued;
void CampaignRun();
extern int g_tunablesSet;                   // tunables the player or a mod set (0: the sites ask nothing)
extern bool g_hydrophoneSet;                // a mod set SH3OPT_VOLUME_HYDROPHONE (step 2 WP6)
float HydrophoneStartVolume();              // its gain (0.8..1.0), the patrol's start value instead of the game's

// ---- step 7 (ModUnits.cpp, ModPresent.cpp)
extern int g_unitControls;                  // units a mod controls now (ModFilterHooks.h's SH3MOD_UNITS_CONTROLLED)
int UnitControlOf(sh3u32 unit, SH3ModUnitControl *out);   // SH3MOD_OK / SH3MOD_E_NOTFOUND
void UnitDone(sh3u32 unit, sh3u32 what);    // the simulation: an order arrived (SH3UC_ORDER), a leader took over
void UnitsFrame();                          // CGame::Action: controls of units that sank or left the mission end
extern int g_unitCommands;                  // AI commands queued now (5E E2: SH3MOD_UNIT_COMMANDS)
int UnitCommandOf(sh3u32 unit, SH3ModUnitCommand *out);   // takes the unit's next: SH3MOD_OK / SH3MOD_E_NOTFOUND
extern int g_uiControls;                    // registered UI controls (ModHooks.h's SH3MOD_UI_*)
void UiEvent(unsigned control, int action, int value);    // a click or check of a menu item

// The host's log, SH3Mods.log in the game folder (started anew each run, written only when there is a mod).
void HostLog(const char *fmt, ...);

// ---- internal, shared between the host's files
struct ModRecord;
ModRecord *Current();
}

#endif // MODHOST_H
