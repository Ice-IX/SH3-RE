// ModInternal.h -- what the host's own files share (ModHost.cpp, ModLoader.cpp, later the queries, actions, the
// save side file).  Not for the game's code (ModHooks.h) and not for mods (sh3mod.h).
#ifndef MODINTERNAL_H
#define MODINTERNAL_H

#include <windows.h>
#include <stdio.h>
#include "ModHost.h"

namespace CommunityPatches                  // (CommunityPatches.h: ModGame.cpp's ForceSwitchOff)
{
int  ForceOff(const char* section, const char* key);
void RefreshPluginOptions();
}

namespace sh3mod
{
enum { kMaxMods = 64, kIdLen = 64, kTextLen = 96 };

struct ModRecord {
    int index;                      // position in s_mods = load order
    char id[kIdLen];                // the file name without ".sh3mod.dll"
    char path[MAX_PATH];
    HMODULE dll;
    SH3ModShutdownFn shutdown;
    SH3ModInfo info;                // as the mod filled it in (the string pointers point into the mod's DLL)
    char name[kTextLen];            // copies of info.name / info.author
    char author[kTextLen];
    bool active;                    // initialized and not refused
    int errors;                     // API errors logged for this mod (logged once per kind and call site)
};

// ---- ModHost.cpp
extern ModRecord g_mods[kMaxMods];
extern int g_modCount;
extern char g_exeDir[MAX_PATH];
extern DWORD g_mainThread;
extern const SH3ModApi g_api;

// Runs `fn` with `mod` as the current mod (crash attribution, API calls' owner); restores the previous one.
struct CurrentScope {
    ModRecord *saved;
    explicit CurrentScope(ModRecord *mod);
    ~CurrentScope();
};
void RemoveHandlersOf(ModRecord *mod);      // a refused or failed mod: drop everything it registered
void InstallCrashNote();                    // the unhandled-exception filter that names the running mod
void RemoveCrashNote();
void OpenLog();                             // SH3Mods.log, started anew
void ModLog(ModRecord *mod, const char *text);
// The calling mod of an API function (main thread, inside one of its callbacks), or 0 with the reason in *err.
ModRecord *Caller(int *err);
int ApiError(ModRecord *mod, const char *function, int err);        // logs (bounded) and returns err
int CopyString(char *buffer, sh3u32 size, const char *text);
bool SafeRelativePath(const char *path);    // relative, no drive, no ".." component
void GamePath(char *out, size_t size, const char *relative);       // g_exeDir + relative, '/' -> '\'
void RaiseTo(ModRecord *mod, int eventId, const void *payload);    // only `mod`'s handlers (SH3EV_KEY)
void RaiseFromMinor(int eventId, const void *payload, unsigned minor);  // only mods built for that minor or later
extern bool g_multiplayer;                  // the running mission is a multiplayer game (set by the mission hooks)
extern bool g_replaying;                    // a save is loading: its history is being replayed (SaveLoading to EvMission)

// ---- a tunable of the game's table (WP6): GameAdapter::Tunables
enum { kTunableFloat = 0, kTunableInt = 1 };
struct TunableDef {
    const char *name;                       // e.g. "Mission.SpawnRadius"
    int type;                               // kTunableFloat / kTunableInt
    double def, minimum, maximum;           // the 1.4b value and the allowed range
    bool presentation;                      // false: a simulation constant (recorded in saves)
    const char *meaning;                    // one line for the hook table
};

// ---- the game's side of the queries (WP3): ModGame.cpp in sh3.exe, a fake in the host test.  Called only on the
// main thread from an API call of a mod; the mission queries only while g_inMission.
// One 3D drawing call, checked (ModActions.cpp), for the game to draw (step 3).
struct Draw3DCall {
    enum Kind { kLines = 1, kQuads = 2, kSprites = 3, kTriangles = 4 };   // kTriangles: DrawShaded (5C C3)
    int kind;
    int layer;                              // SH3RL_3D_WORLD / SH3RL_3D_OVERLAY / SH3RL_3D_SKY
    double origin[3];                       // map metres
    const void *items;                      // SH3Vertex3D (lines, quads) or SH3Sprite3D
    int count;
    void *image;                            // the game's material of LoadImage; 0: plain colour
    const float *uv;                        // the image's u0, v0, u1, v1 in its texture (the scene's copy), or 0: whole
    unsigned flags;                         // SH3Draw3DFlags
    void *camera;                           // the scene's sCamera (SH3RL_3D_SKY: the camera drawing the dome)
    unsigned fogColor;                      // the scene's fog (3D_WORLD), scene units
    float fogStart, fogEnd;
    // kTriangles: the shader (ShaderCreate's), images[1..3] after image (stage 0) with their uv, the mod's constants
    void *shader;
    void *images[3];
    const float *uvs[3];
    const float *vsConst;                   // registers SH3_SHADER_MOD_CONSTANT.. (4 floats each), vsCount of them
    int vsCount;
    const float *psConst;                   // registers 0.., psCount
    int psCount;
    bool underwater;
};

// The sky layer's frame (5C C1): what SkyBegin found; SkyBegin also turns the fog off until SkyEnd.
struct SkyLayerInfo {
    int width, height;                      // the camera's viewport
    bool reflection;                        // not the main camera: the water's reflection
    float radius;                           // metres up to which a point is in front of the dome
};

struct GameAdapter {
    int (*GetTime)(SH3Time *out);
    SH3Unit (*PlayerUnit)();
    SH3Unit (*UnitFirst)();
    SH3Unit (*UnitNext)(SH3Unit unit);
    int (*GetUnit)(SH3Unit unit, SH3UnitInfo *out);
    int (*GetContact)(int index, SH3Contact *out);
    int (*GetCamera)(SH3CameraState *out);
    int (*GridName)(double lon, double lat, char *buffer, sh3u32 size);
    const char *(*UserFolder)();
    const char *(*ProfileFolder)();
    // ---- the actions (WP4); ModActions.cpp has checked the caller, the arguments and the state
    int (*PostCommand)(int command, sh3iptr p1, sh3iptr p2, sh3iptr p3);    // SH3MOD_OK / E_REFUSED
    int (*CommandId)(const char *name);
    void (*CapTimeCompression)(float cap);  // this frame (the host calls it every frame while a cap stands)
    int (*RadioMessage)(const char *from, const char *title, const char *text, bool sound);
    int (*CrewMessage)(int station, const char *text);
    int (*FontCount)();
    // 2D drawing in the game's own coordinates: y up from the bottom of the layer, (x, yTop) the top left corner
    void (*DrawString)(float x, float yTop, const char *text, sh3u32 color, int font, int align);
    void (*DrawRect)(float x, float yTop, float w, float h, sh3u32 color);
    void (*DrawLine)(float x0, float y0, float x1, float y1, sh3u32 color);
    void *(*LoadImage)(const char *gamePath, int *width, int *height);   // 0 when it can't be loaded
    void (*DrawImage)(void *image, float x, float yTop, float w, float h, sh3u32 color, const float *uv);   // uv: Draw3DCall's
    int (*KeyState)(int vk);                // bit 0: down this frame, bit 1: down the frame before
    bool (*KeyboardFree)();                 // the game window is active and no text field has the keyboard
    int (*PlaySound)(const char *gamePath, float volume);
    int (*GetVolume)(int option);           // SH3OPT_VOLUME_*: 0..100 (the hydrophone 80..100), or -1 when the sound
                                            // system (the hydrophone: the player's submarine) is missing
    void (*SetVolume)(int option, int value);
    int (*LockedTarget)(SH3Contact *out);
    // ---- the save side file (WP5)
    void (*ShowMessage)(const char *text);  // the game's OK box (modal; the load pages)
    // ---- conflicts and tunables (WP6)
    void (*StartupMessage)(const char *text);   // a Windows message box at startup, before the game window exists
    const TunableDef *(*Tunables)(int *count);  // the game's table of tunables
    // ---- step 2
    int (*GetEnvironment)(SH3Environment *out);    // E_STATE without the 3D scene
    // ---- step 3
    void (*Draw3D)(const Draw3DCall &call);
    // ---- step 7
    // SH3MOD_OK: an AI ship the unit controls act on; E_NOTFOUND: not in the mission or sunk; E_UNSUPPORTED: not a
    // ship, or the player's boat
    int (*ControlCheck)(SH3Unit unit);
    // the unit to lead its group; *previous: the leader before.  SH3MOD_OK: done (the unit is not in the 3D scene: the
    // mission's leader changed); SH3MOD_DEFAULT: the simulation makes the change (SH3MOD_UC_LEADER_NOW); E_INVALID: the
    // unit is in no group
    int (*SetGroupLeader)(SH3Unit unit, SH3Unit *previous);
    int (*UnitDetails)(SH3Unit unit, SH3UnitDetails *out);
    SH3Unit (*GroupMember)(SH3Unit unit, int index);
    int (*UiControl)(unsigned control, unsigned flags, const char *text);  // E_NOTFOUND: no loaded page has it
    // a prop: the game's object (0 and *err: E_NOTFOUND / E_STATE); MoveProp E_NOTFOUND once it went with its unit
    void *(*SpawnProp)(const char *model, SH3Unit unit, const float *offset, float heading, int *err);
    int (*MoveProp)(void *prop, const float *offset, float heading);
    void (*RemoveProp)(void *prop);         // also for a prop that went with its unit (the game keeps a stub)
    // ---- step 5A
    unsigned (*RandomState)();              // the game's random state, read without drawing (GetRandom's seed)
    int (*GetCareer)(SH3CareerInfo *out);   // the running career (A4): SH3MOD_OK, or E_STATE when the game has none
    // the AI (A5); unit and size filled, the rest 0: SH3MOD_OK, E_NOTFOUND (no such unit or contact), E_UNSUPPORTED
    // (no commander)
    int (*AIContact)(SH3Unit unit, int index, SH3AIContact *out);
    int (*AIState)(SH3Unit unit, SH3AIState *out);
    // ---- step 5B
    // the sea (B4), with its own scale: `drawing` while the game draws the 3D scene (the sea's scales are stretched
    // by the optical zoom then).  SH3MOD_OK, or E_STATE without a sea
    int (*SeaHeight)(double x, double z, bool bilinear, bool drawing, float *height);
    int (*SeaPatch)(SH3SeaPatch *out, bool drawing);
    // the optics (B3): the active camera's type (SH3CAM_NONE without one), and SH3Optics' camera, zoom, eye and mast
    // fields for the player's boat (the host fills the rest).  SH3MOD_OK, or E_STATE outside a mission's scene
    int (*CameraType)();
    int (*Optics)(SH3Optics *out);
    // the sky layer (5C C1): false when there is nothing to draw in (no dome geometry); SkyEnd only after a true
    bool (*SkyBegin)(void *camera, void *dome, const void *transform, SkyLayerInfo *out);
    void (*SkyEnd)();
    // the scene's picture (5C C2): copies the camera's viewport into the host's texture; false when it can't (no
    // viewport, the device refused); *image the material (the same each time), uv where the copy lies in it
    bool (*CopyScene)(void *camera, void **image, int *width, int *height, float uv[4]);
    // mod shaders (5C C3): ShaderCreate keeps copies of the texts (either 0) and makes the engine's shader objects;
    // ShaderCheck assembles them once the 3D engine runs: SH3MOD_OK, 1 (the engine has not started), E_INVALID (the
    // assembler's message in err), E_UNSUPPORTED (the card refused it)
    void *(*ShaderCreate)(const char *vertexAsm, const char *pixelAsm);
    int (*ShaderCheck)(void *shader, char *err, int errSize);
    void (*ShaderDestroy)(void *shader);
    // the sky's visibility (5C C4): QueryCreate makes an occlusion query (0: the card has none); QueryResult gives
    // its pixels, -1 while the card has not answered; SkyQuery draws the disc (bearing, elevation, angular radius in
    // degrees) unseen with the scene's camera, under `total` with no depth test and under `visible` with it
    void *(*QueryCreate)();
    void (*QueryDestroy)(void *query);
    int (*QueryResult)(void *query);
    void (*SkyQuery)(void *camera, void *total, void *visible, float bearing, float elevation, float radius);
    // the sensors (5D D1): the unit's sensor `index` (0 first) into *out (zeroed, its size and unit set): SH3MOD_OK,
    // E_NOTFOUND (no such unit or index), E_UNSUPPORTED (an AI unit without a commander)
    int (*Sensor)(SH3Unit unit, int index, SH3SensorInfo *out);
    SH3Unit (*ContactUnitOf)(const void *contact);      // an sUnitContact's unit (SH3_NO_UNIT: a group)
    sh3u32 (*ContactFlags)(const void *contact);        // its sensor flags
    // an air strike (5D D3): `create` false checks only (SH3MOD_OK, E_STATE: not the server, E_NOTFOUND, E_UNSUPPORTED:
    // the base has no air group now, E_INVALID: the squadron); true creates it as the game's (posted to the clients)
    int (*AirStrike)(SH3Unit base, int squadron, int planes, SH3Unit target, sh3u32 seed, bool create, float *distance);
    // the damage zones (5E E3): Zone fills *out (zeroed, size, unit and index set; E_NOTFOUND: no such unit or index,
    // E_UNSUPPORTED: no zones); SetZone writes a zone's state (a negative value keeps it); Sink takes the hull's hit
    // points (SH3MOD_DEFAULT: sinking already, E_UNSUPPORTED: invulnerable or unbreakable, or no hull)
    int (*Zone)(SH3Unit unit, int index, SH3ZoneInfo *out);
    int (*SetZone)(SH3Unit unit, int index, float level, float water, float flood);
    int (*Sink)(SH3Unit unit);
    // the campaign's units (5F F2).  apply / create false checks only (SH3MOD_OK, E_INVALID: a bad class, country or
    // name, a player's boat, E_NOTFOUND: no such unit, E_STATE: not the server); true makes the change and sets the
    // units it touched (SpawnGroup: and the new leader).  RandomGroup fills *out (E_NOTFOUND past the last)
    int (*SpawnGroup)(const SH3SpawnGroup *group, bool create, SH3Unit *leader, int *units);
    int (*RemoveGroup)(SH3Unit unit, bool apply, int *units);
    int (*SetRoute)(SH3Unit unit, const SH3RoutePoint *points, int count, sh3u32 flags, bool apply, int *units);
    int (*RandomGroup)(int index, SH3RandomGroupInfo *out);
    // the crew (5G G1; sh3.exe's side in PageBarracks.cpp).  CrewMember, CrewCompartment, CrewItem fill *out (zeroed,
    // size set; E_NOTFOUND: an empty record, E_UNSUPPORTED: no crew page); the changes are carried out at once
    // (CrewState: a negative value keeps; CrewHealth: above -1; CrewMove: E_REFUSED, E_INVALID as MoveCrew's)
    int (*CrewMember)(int member, SH3CrewMemberInfo *out);
    int (*CrewCompartment)(int category, SH3CrewCompartmentInfo *out);
    int (*CrewItem)(int item, SH3CrewItemInfo *out);
    int (*CrewState)(int member, float fatigue, float morale);
    int (*CrewHealth)(int member, float hitPoints);
    int (*CrewOxygen)(float used);
    int (*CrewMove)(int member, int category);
    // the career (5G G2): the current patrol's area into out (E_STATE: no career)
    int (*CareerArea)(char *out, int size);
    // (5G G2 part 2) the records and the changes, the host checked the values: E_STATE without a career (or, for
    // DestroyedUnit, a mission), E_NOTFOUND past the last; Flotilla E_NOTFOUND: not a flotilla active now
    int (*CareerPatrol)(int patrol, SH3CareerPatrol *out);
    int (*SunkShip)(int patrol, int index, SH3SunkShip *out);
    int (*DestroyedUnit)(int index, SH3DestroyedUnit *out);
    int (*CareerRenown)(float renown);
    int (*CaptainMedal)(int slot, bool awarded);
    int (*PatrolGrid)(const char *area);
    int (*Flotilla)(int flotilla);
    // (5H H1 part 3) the radio: whether it hears now, its state (without the deferred count), a log entry, a unit's
    // contact report (E_NOTFOUND: no such unit; E_REFUSED: beyond the report range)
    bool (*RadioCanReceive)();
    int (*RadioState)(SH3RadioState *out);
    int (*RadioLog)(int index, SH3RadioLogEntry *out);
    int (*RadioReport)(SH3Unit unit);
    // (5H H2) the time compression manager's state (false: none)
    bool (*TcState)(SH3TimeCompression *out);
    bool (*TcFrameState)(SH3TcFrame *out);
    // (5I I1) the crew report state and the rule's "deep" (false: no game scene)
    bool (*Situation)(sh3i32 *situation, sh3i32 *deep);
    // (5I I2) the scene's floating origin (scene units; 0 without a scene), and the event view: active, event, name,
    // time left, blur, the page's main / corner view, its world transform (false: no event camera page)
    void (*SceneOrigin)(float origin[3]);
    bool (*EventView)(SH3EventView *out, float rotation[9], float position[3]);
    // (8 WP6) the player's submarine (false: no boat), a menu string (0: none), a crew order (false: refused)
    bool (*BoatState)(SH3BoatState *out);
    const char *(*MenuString)(int id);
    bool (*CrewOrder)(int command, sh3iptr p1, sh3iptr p2, sh3iptr p3, bool head);
    // (8 WP7) a texture's pixels (an SH3MOD_* code), a weather type's colour table (read, or written: count = max)
    int (*WriteTexture)(const char *name, const sh3u32 *argb, int width, int height);
    int (*EnvColorTable)(int weatherType, SH3EnvColorSet *sets, int max, int *count, bool write);
    // (requiresOff) a communitypatches.ini on/off switch turned off for this session, the plugins' options
    // refreshed: CommunityPatches::ForceOff's codes (1 turned off, 0 was off, -1 not an option of the table, -2 not
    // an on/off switch, -3 not a mod's to change)
    int (*ForceSwitchOff)(const char *section, const char *key);
};
const GameAdapter &Game();

// ---- ModActions.cpp: the WP4 functions of the API table, and the host's per-frame work for them
int SH3MOD_CALL Api_PostCommand(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3);
sh3i32 SH3MOD_CALL Api_GetCommandId(const char *name);
int SH3MOD_CALL Api_CapTimeCompression(float cap);
int SH3MOD_CALL Api_RadioMessage(const char *from, const char *title, const char *text, sh3u32 flags);
int SH3MOD_CALL Api_CrewMessage(sh3i32 station, const char *text);
int SH3MOD_CALL Api_DrawString(float x, float y, const char *text, sh3u32 color, sh3i32 font, sh3i32 align);
int SH3MOD_CALL Api_DrawRect(float x, float y, float w, float h, sh3u32 color);
int SH3MOD_CALL Api_DrawLine(float x0, float y0, float x1, float y1, sh3u32 color);
SH3Image SH3MOD_CALL Api_LoadImageFile(const char *path);
int SH3MOD_CALL Api_DrawImage(SH3Image image, float x, float y, float w, float h, sh3u32 color);
sh3i32 SH3MOD_CALL Api_BindKey(const char *name, const char *defaultKeys);
int SH3MOD_CALL Api_PlaySoundFile(const char *path, float volume);
int SH3MOD_CALL Api_SetGameOption(sh3i32 option, sh3i32 value);
int SH3MOD_CALL Api_GetGameOption(sh3i32 option, sh3i32 *value);
int SH3MOD_CALL Api_LogFile(const char *text);
int SH3MOD_CALL Api_GetLockedTarget(SH3Contact *out);
void BeginRenderLayer(int layer, int width, int height);  // EvRender: drawing is allowed until EndRenderLayer
void BeginRender3D(int layer, void *camera, unsigned fogColor, float fogStart, float fogEnd,
                   bool underwater = false);   // EvRender3D
int SH3MOD_CALL Api_Draw3DLines(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, sh3u32 flags);
int SH3MOD_CALL Api_Draw3DQuads(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, SH3Image image,
                                sh3u32 flags);
int SH3MOD_CALL Api_Draw3DSprites(double ox, double oy, double oz, const SH3Sprite3D *s, sh3i32 count, SH3Image image,
                                  sh3u32 flags);
void EndRenderLayer();
bool InRender3D();                          // inside a 3D layer (the game is drawing the scene: 5B's sea queries)
void OpticsFrame();                         // EvFrame (5B): polls the view and the masts, raises their events
void OpticsMissionEnd();                    // EvMission: forget the last view
int SH3MOD_CALL Api_GetOptics(SH3Optics *out);
int SH3MOD_CALL Api_RequestSceneTexture(sh3i32 on);    // 5C C2: the scene's picture
int SH3MOD_CALL Api_GetSceneTexture(SH3SceneTexture *out);
int SH3MOD_CALL Api_CreateShader(const char *vertexAsm, const char *pixelAsm, SH3Shader *out);   // 5C C3
int SH3MOD_CALL Api_DestroyShader(SH3Shader shader);
int SH3MOD_CALL Api_SetShaderConstants(SH3Shader shader, sh3i32 stage, sh3i32 first, sh3i32 count,
                                       const float *values);
int SH3MOD_CALL Api_DrawShaded(const SH3ShadedDraw *draw);
int SH3MOD_CALL Api_QuerySkyVisibility(sh3u32 slot, float bearing, float elevation, float radius, float *visible);
void SceneCopy(void *camera);               // EvRender3D before SH3RL_3D_OVERLAY: the copy, while a mod asks
void SceneFrame();                          // EvRender after SH3RL_TOP (the frame's last layer): the copy is old now
extern int g_sceneAsked;                    // mods asking for the scene's picture
void SkyQueryPoll();                        // EvRender3D, SH3RL_3D_WORLD above the water: the card's answers, before
void SkyQueryIssue(void *camera);           // the mods; after them the slots asked are measured (5C C4)
extern int g_skyQueries;                    // slots made (by every mod)
void PollKeys();                            // EvFrame: raises SH3EV_KEY for the bindings pressed this frame
void ReleaseActionsOf(ModRecord *mod);      // a refused mod: its caps, bindings and log file go
void ShutdownActions();                     // Shutdown: closes the mods' log files, drops everything

// ---- ModSave.cpp: the WP5 functions of the API table and the mission's save data
int SH3MOD_CALL Api_PutSaveData(const char *key, const void *data, sh3u32 size);
int SH3MOD_CALL Api_GetSaveData(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
// EvMission, after g_inMission is set: at a start, the pending load's data becomes the mission's (true: a save
// was loaded, RaiseSaveLoaded follows the start event) or the data is cleared; at an end the data goes.
bool MissionSaveData(int gameMode);
void RaiseSaveLoaded();
void ReleaseSaveDataOf(ModRecord *mod);     // a refused mod
void ShutdownSaveData();

// ---- ModConflicts.cpp / ModTunables.cpp: the WP6 functions of the API table, the declarations and the report
int SH3MOD_CALL Api_OnFilter(sh3i32 filter, SH3FilterFn fn, void *user);
sh3i32 SH3MOD_CALL Api_ClaimOverride(sh3i32 role, const SH3Scope *scope, const void *callbacks, sh3u32 callbacksSize);
int SH3MOD_CALL Api_ReleaseOverride(sh3i32 claim);
int SH3MOD_CALL Api_SetTunable(const char *name, double value);
int SH3MOD_CALL Api_GetTunable(const char *name, double *value);
extern bool g_inMissionStart;               // SH3EV_MISSION_START is being raised (EvMission)
bool SimChangeAllowed();                    // a simulation filter, claim or tunable may change now
void ReportNote(const char *fmt, ...);      // a line of the startup conflict report
void StartupWarning(const char *fmt, ...);  // a report line that is also shown in the startup message
const char *DeclaredConflict(ModRecord *mod, bool *declaredByNew);  // an active mod `mod` conflicts with, or 0
void CheckDeclarations(const char *ini);    // after and requiresOff, once every mod is loaded
void WriteReport();
void ShowStartupWarnings();
void ReleaseConflictsOf(ModRecord *mod);    // a refused mod: its filters, claims and tunable values
void UpdateRoleOwned();                     // g_roleOwned after a claim, a release, a mission start or end
const OverrideClaim *OwnerOf(int role);     // the claim that owns a role now (g_roleOwned), or 0
void EndClaims();                           // Shutdown: every claim ends, before SH3Mod_Shutdown
void ShutdownConflicts();
void InitTunables(const char *ini);         // the game's table and the player's [ModTunables]
bool TunablesFromIni(const char *ini);      // [ModTunables] has an entry (the log is opened for it)
void SimTunableRecord(std::vector<std::pair<std::string, double> > *out);   // for a save: non-default simulation ones
bool CurrentSimTunable(const std::string &name, double *value);
void ReportTunables();
void ReleaseTunablesOf(ModRecord *mod);
void ShutdownTunables();

// ---- ModWeather.cpp: the weather provider (step 3)
int SH3MOD_CALL Api_SetWeather(const SH3WeatherState *state);
int WeatherCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_WEATHER_*
void WeatherClaimEnded(const OverrideClaim &claim);    // ClaimEnded's for the weather: the provider's Release
void ClaimEnded(const OverrideClaim &claim);    // ModConflicts.cpp: a released claim, the role's Release callback
// ---- ModSensor.cpp: the sensor model (5D D1)
int SensorCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_SENSOR_CHECK
void SensorClaimEnded(const OverrideClaim &claim);
// ---- ModGuidance.cpp: the weapons' guidance (5D D2)
int GuidanceCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_GUIDANCE_*
void GuidanceClaimEnded(const OverrideClaim &claim);
// ---- ModAirStrike.cpp: the air strikes (5D D3)
int AirStrikeCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_AIR_*
void AirStrikeClaimEnded(const OverrideClaim &claim);
int SH3MOD_CALL Api_SpawnAirStrike(SH3Unit base, sh3i32 squadron, sh3i32 planes, SH3Unit target);
// 5E E2 (ModUnits.cpp): the AI actions
int SH3MOD_CALL Api_UnitSetTarget(SH3Unit unit, SH3Unit target);
int SH3MOD_CALL Api_UnitDropCharges(SH3Unit unit, float depth);
int SH3MOD_CALL Api_UnitThrowCharges(SH3Unit unit, float depth, float range);
int SH3MOD_CALL Api_UnitFireHedgehog(SH3Unit unit);
int SH3MOD_CALL Api_UnitStarShell(SH3Unit unit, double x, double z);
int SH3MOD_CALL Api_UnitLeaveFormation(SH3Unit unit);
int SH3MOD_CALL Api_UnitReleaseBombs(SH3Unit unit, sh3i32 count);
int SH3MOD_CALL Api_UnitOrders(SH3Unit unit, const SH3AIOrderEntry *orders, sh3i32 count, sh3u32 flags);
int SH3MOD_CALL Api_GroupTask(SH3Unit unit, SH3Unit contact, sh3i32 task);
int SH3MOD_CALL Api_UnitFireGuns(SH3Unit unit, SH3Unit target);
int SH3MOD_CALL Api_UnitFlyTo(SH3Unit unit, double x, double z, float altitude, float speed, float radius);
int SH3MOD_CALL Api_GetZone(SH3Unit unit, sh3i32 index, SH3ZoneInfo *out);
int SH3MOD_CALL Api_SetZoneState(SH3Unit unit, sh3i32 index, float level, float water, float flood);
int SH3MOD_CALL Api_SinkUnit(SH3Unit unit);
int SH3MOD_CALL Api_SpawnGroup(const SH3SpawnGroup *group, sh3u32 *ticket);     // (5F F2, ModCampaign.cpp)
int SH3MOD_CALL Api_RemoveGroup(SH3Unit unit, sh3u32 *ticket);
int SH3MOD_CALL Api_SetRoute(SH3Unit unit, const SH3RoutePoint *points, sh3i32 count, sh3u32 flags, sh3u32 *ticket);
int SH3MOD_CALL Api_GetRandomGroup(sh3i32 index, SH3RandomGroupInfo *out);
void CampaignActionsMission();              // EvMission: the queue dropped (reported as E_STATE) at a start and an end
void AirStrikesMission();                   // EvMission: the queue dropped at a start and an end
// ---- ModUnitAI.cpp: the AI ships' decisions (5E E1)
int UnitAICall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_AI_*
void UnitAIClaimEnded(const OverrideClaim &claim);
int DamageCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_DAMAGE_* (ModDamage.cpp)
void DamageClaimEnded(const OverrideClaim &claim);
int CampaignCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_CAMPAIGN_* (ModCampaign.cpp)
void CampaignClaimEnded(const OverrideClaim &claim);
int CrewCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_CREW_* (ModCrew.cpp)
void CrewClaimEnded(const OverrideClaim &claim);
int CareerCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_CAREER_* (ModCareer.cpp)
void CareerClaimEnded(const OverrideClaim &claim);
int RadioCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_RADIO_* (ModRadio.cpp)
void RadioClaimEnded(const OverrideClaim &claim);
int TcPolicyCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_TCP_* (ModTime.cpp)
void TcClaimEnded(const OverrideClaim &claim);
void TcFrameEvent(float compression);       // EvFrame: SH3EV_TC_CHANGED
void TcMission();                           // EvMission
int SH3MOD_CALL Api_GetTimeCompression(SH3TimeCompression *out);
int MusicCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_MUSIC_* (ModMusic.cpp)
void MusicClaimEnded(const OverrideClaim &claim);
void MusicStarted(const SH3EvMusicChanged *started);   // the link's Raise of SH3EV_MUSIC_CHANGED (SdMusic::Switch)
int SH3MOD_CALL Api_GetSituation(SH3Situation *out);
int CameraCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_CAMDIR_* (ModCamera.cpp)
void CameraClaimEnded(const OverrideClaim &claim);
int SH3MOD_CALL Api_GetEventView(SH3EventView *out);
int SH3MOD_CALL Api_GetBoatState(SH3BoatState *out);   // (step 8 WP6, ModActions.cpp)
int SH3MOD_CALL Api_GetMenuString(sh3i32 id, char *buffer, sh3u32 size);
int SH3MOD_CALL Api_QueueCrewOrder(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3, sh3u32 flags);
int SH3MOD_CALL Api_UpdateTexture(const char *name, const sh3u32 *argb, sh3i32 width, sh3i32 height);   // (8 WP7)
int SH3MOD_CALL Api_GetEnvColorTable(sh3i32 weatherType, SH3EnvColorSet *sets, sh3i32 max, sh3i32 *count);
int SH3MOD_CALL Api_SetEnvColorTable(sh3i32 weatherType, const SH3EnvColorSet *sets, sh3i32 count);
int SH3MOD_CALL Api_GetRadioState(SH3RadioState *out);   // (5H H1 part 3, ModRadio.cpp)
int SH3MOD_CALL Api_GetRadioLog(sh3i32 index, SH3RadioLogEntry *out);
int SH3MOD_CALL Api_ReportContact(SH3Unit unit);
int RadioDefer(const char *from, const char *title, const char *text, bool sound);   // SH3RADIO_DEFERRED's queue
void RadioDeferredStep();                   // EvLogicStep: delivered once the radio hears
void RadioMission();                        // EvMission: the queue goes with the mission
void WeatherMissionEnd();                   // EvMission (end): SetWeather's pending state and the last report go
void MusicMissionEnd();                     // EvMission (end): the last track goes
int SH3MOD_CALL Api_GetCrewMember(SH3CrewMember member, SH3CrewMemberInfo *out);     // (ModCrew.cpp)
int SH3MOD_CALL Api_GetCrewCompartment(sh3i32 category, SH3CrewCompartmentInfo *out);
int SH3MOD_CALL Api_GetCrewItem(sh3i32 item, SH3CrewItemInfo *out);
int SH3MOD_CALL Api_SetCrewState(SH3CrewMember member, float fatigue, float morale);
int SH3MOD_CALL Api_SetCrewHealth(SH3CrewMember member, float hitPoints);
int SH3MOD_CALL Api_SetOxygen(float used);
int SH3MOD_CALL Api_MoveCrew(SH3CrewMember member, sh3i32 category);
// the provider's report values (SH3WS_REPORT), for the environment query; false: none
bool WeatherReport(float *air, float *water, float *pressure);

const char *EventName(int id);              // ModHost.cpp: "FRAME", ...; 0 for an unknown id
void DumpHookTable(FILE *f);                // ModConflicts.cpp: the filters and roles (MOD_API_HOOKS.md)

// ---- ModSave.cpp: the host's own blocks in a mod's record of the side file (keys starting with '@', which a mod's
// key can't); step 7 keeps the unit controls and the unit data there
void PutHostBlock(ModRecord *mod, const char *key, const std::vector<unsigned char> &bytes);   // empty: removed
bool TakeHostBlock(ModRecord *mod, const char *key, std::vector<unsigned char> *out);     // and removes it
void PutU16(std::vector<unsigned char> &out, unsigned v);  // little-endian helpers of the file format
void PutU32(std::vector<unsigned char> &out, unsigned v);
void PutF32(std::vector<unsigned char> &out, float v);
void PutF64Le(std::vector<unsigned char> &out, double v);
struct ByteReader {                         // bounds-checked; ok goes false at the first read past the end
    const unsigned char *p, *end;
    bool ok;
    unsigned U16();
    unsigned U32();
    float F32();
    double F64();
    bool Bytes(void *out, size_t n);
};

// ---- ModUnits.cpp: AI unit control, the details query, unit data (step 7)
int SH3MOD_CALL Api_UnitHold(SH3Unit unit, float throttle, float rudder);
int SH3MOD_CALL Api_UnitWeaponsHold(SH3Unit unit, sh3i32 on);
int SH3MOD_CALL Api_UnitOrder(SH3Unit unit, double x, double z, float speed, float radius);
int SH3MOD_CALL Api_UnitRelease(SH3Unit unit, sh3u32 flags);
int SH3MOD_CALL Api_GroupSetLeader(SH3Unit unit);
int SH3MOD_CALL Api_GetUnitControl(SH3Unit unit, SH3UnitControl *out);
int SH3MOD_CALL Api_GetUnitDetails(SH3Unit unit, SH3UnitDetails *out);
SH3Unit SH3MOD_CALL Api_GroupMember(SH3Unit unit, sh3i32 index);
int SH3MOD_CALL Api_SetUnitData(SH3Unit unit, const char *key, const void *data, sh3u32 size);
int SH3MOD_CALL Api_GetUnitData(SH3Unit unit, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
void UnitsMission(bool start, bool loaded); // EvMission, after MissionSaveData: a load's controls and data come back;
                                            // an end drops them
void UnitsSaveBegin();                      // SaveBegin, before the file is built: the controls and data as blocks
void AIStateReport(const SH3EvAIState *ev); // the sim's SH3EV_AI_STATE (each frame): raised when the state changed
void ReleaseUnitsOf(ModRecord *mod);        // a refused mod
void ShutdownUnits();

// ---- ModRandom.cpp: GetRandom's streams (step 5A)
sh3u32 SH3MOD_CALL Api_GetRandom(sh3u32 stream);
sh3u32 RandomOf(ModRecord *mod, sh3u32 stream);     // GetRandom for that mod (the host's own streams)
void RandomMission(bool start, bool loaded);    // EvMission, after MissionSaveData: seeded, or a load's streams back
void RandomSaveBegin();                     // SaveBegin: the streams as each mod's "@random" block
void ReleaseRandomOf(ModRecord *mod);
void ShutdownRandom();

// ---- ModRounds.cpp: the rounds' handles and data (step 5A, A3; the game's side is in ModHost.h)
int SH3MOD_CALL Api_GetRound(SH3Round round, SH3RoundInfo *info);
int SH3MOD_CALL Api_SetRoundData(SH3Round round, const char *key, const void *data, sh3u32 size);
int SH3MOD_CALL Api_GetRoundData(SH3Round round, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
void RoundsMission();                       // EvMission: a start or an end forgets every round
void ReleaseRoundsOf(ModRecord *mod);
void ShutdownRounds();

// ---- ModCareer.cpp: GetCareer and the career data (step 5A, A4; the game's side is in ModHost.h)
int SH3MOD_CALL Api_GetAIContact(SH3Unit unit, sh3i32 index, SH3AIContact *out);    // (ModUnits.cpp, A5)
int SH3MOD_CALL Api_GetAIState(SH3Unit unit, SH3AIState *out);
int SH3MOD_CALL Api_GetSensor(SH3Unit unit, sh3i32 index, SH3SensorInfo *out);
int SH3MOD_CALL Api_SeaHeight(double x, double z, sh3u32 flags, float *height);    // (ModWeather.cpp, 5B)
int SH3MOD_CALL Api_GetSeaPatch(SH3SeaPatch *out);
int SH3MOD_CALL Api_GetCareer(SH3CareerInfo *info);
int SH3MOD_CALL Api_PutCareerData(const char *key, const void *data, sh3u32 size);
int SH3MOD_CALL Api_GetCareerData(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
void CareerMission(bool start, int gameMode);   // EvMission: a career patrol's start reads the file, its end writes it
void ShutdownCareer();                      // the host's end: written if the patrol is still running
int SH3MOD_CALL Api_GetCareerPatrol(sh3i32 patrol, SH3CareerPatrol *out);   // (5G G2 part 2)
int SH3MOD_CALL Api_GetSunkShip(sh3i32 patrol, sh3i32 index, SH3SunkShip *out);
int SH3MOD_CALL Api_GetDestroyedUnit(sh3i32 index, SH3DestroyedUnit *out);
int SH3MOD_CALL Api_SetRenown(float renown);
int SH3MOD_CALL Api_AwardMedal(sh3i32 slot, sh3i32 awarded);
int SH3MOD_CALL Api_SetPatrolGrid(const char *area);
int SH3MOD_CALL Api_SetFlotilla(sh3i32 flotilla);
void RaisePatrolStart();                    // EvMission: SH3EV_PATROL_START after a career patrol's SH3EV_MISSION_START (5G G2)

// ---- ModPresent.cpp: UI controls and props (step 7)
int SH3MOD_CALL Api_RegisterUiControl(sh3u32 control);
int SH3MOD_CALL Api_SetUiControl(sh3u32 control, sh3u32 flags, const char *text);
SH3Prop SH3MOD_CALL Api_SpawnProp(const char *model, SH3Unit unit, const float *offset, float heading);
int SH3MOD_CALL Api_MoveProp(SH3Prop prop, const float *offset, float heading);
int SH3MOD_CALL Api_RemoveProp(SH3Prop prop);
void PresentMissionEnd();                   // EvMission's end: every prop goes
void ReleasePresentOf(ModRecord *mod);
void ShutdownPresent();

// ---- ModLoader.cpp
bool ReadPeMachine(const char *path, unsigned short *machine);
}

#endif // MODINTERNAL_H
