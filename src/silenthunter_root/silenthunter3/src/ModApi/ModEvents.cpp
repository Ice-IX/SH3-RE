// ModEvents.cpp -- the payloads of the events the game raises (MOD_API_STEP1_WORKPLAN.md WP2).  The game's code calls
// these through the SH3MOD_EV_* macros of ModHooks.h, which test the event's handler count first, so nothing here
// runs (and no argument is evaluated) while no mod listens (the frame hook also runs for key bindings, WP4).  Only
// plain values cross from the game: this file needs no game header, so the host test compiles it as it is.
#include "ModInternal.h"

namespace sh3mod
{
void EvFrame(float dt, float timeCompression, bool paused, bool windowActive)
{
    if (g_eventHandlers[SH3EV_TC_CHANGED])
        TcFrameEvent(timeCompression);      // 5H H2
    if (g_keyBindings)
        PollKeys();
    if (SH3MOD_OPTICS_WATCHED())
        OpticsFrame();
    if (!g_eventHandlers[SH3EV_FRAME])
        return;
    SH3EvFrame ev = { sizeof(SH3EvFrame), dt, timeCompression, paused ? 1 : 0, windowActive ? 1 : 0 };
    Raise(SH3EV_FRAME, &ev);
}

void EvSimStep(float gameDt)
{
    SH3EvSimStep ev = { sizeof(SH3EvSimStep), gameDt };
    Raise(SH3EV_SIM_STEP, &ev);
}

void EvLogicStep(float gameDt, long date, long time)
{
    SH3EvLogicStep ev = { sizeof(SH3EvLogicStep), gameDt, (sh3i32)date, (sh3i32)time, g_replaying ? 1 : 0 };
    if (g_eventHandlers[SH3EV_LOGIC_STEP])
        Raise(SH3EV_LOGIC_STEP, &ev);
    RadioDeferredStep();                    // 5H H1: SH3RADIO_DEFERRED's messages, once the radio hears (also with no
                                            // listener: g_radioDeferred runs the hook for them)
}

void EvRender(int layer, int width, int height)
{
    SH3EvRender ev = { sizeof(SH3EvRender), layer, width, height, 0 };
    BeginRenderLayer(layer, width, height);
    Raise(SH3EV_RENDER, &ev);
    EndRenderLayer();
    if (layer == SH3RL_TOP)
        SceneFrame();
}

void EvRender3D(int layer, void *camera, int width, int height, bool underwater, unsigned fogColor, float fogStart,
                float fogEnd)
{
    SH3EvRender ev = { sizeof(SH3EvRender), layer, width, height, underwater ? 1 : 0 };
    if (layer == SH3RL_3D_OVERLAY && g_sceneAsked)
        SceneCopy(camera);                  // (5C C2: before the overlay, the scene and its effects drawn)
    bool above = layer == SH3RL_3D_WORLD && !underwater;   // (5C C4: the sky's visibility, in the pass above water)
    if (above && g_skyQueries)
        SkyQueryPoll();
    BeginRender3D(layer, camera, fogColor, fogStart, fogEnd, underwater);
    Raise(SH3EV_RENDER, &ev);
    EndRenderLayer();
    if (above && g_skyQueries)
        SkyQueryIssue(camera);
}

// SH3RL_3D_SKY (5C C1): from Sky::AfterRender, after the dome; the fog is off while the mods draw.  Only mods built
// for 0.7 or later get it (an older mod's 3D drawing for "a layer that is not 2D" would land in it).
void SkyLayer(void *camera, void *dome, const void *transform)
{
    SkyLayerInfo info;
    if (!camera || !dome || !Game().SkyBegin(camera, dome, transform, &info))
        return;
    SH3EvRender ev = { sizeof(SH3EvRender), SH3RL_3D_SKY, info.width, info.height, 0, info.reflection ? 1 : 0,
                       info.radius };
    BeginRender3D(SH3RL_3D_SKY, camera, 0, 0.0f, 0.0f);
    RaiseFromMinor(SH3EV_RENDER, &ev, 7);
    EndRenderLayer();
    Game().SkyEnd();
}

void EvHeader(int eventId)
{
    SH3EvHeader ev = { sizeof(SH3EvHeader) };
    Raise(eventId, &ev);
}

// Runs at every mission start and end (the macro does not test for handlers): the mission state, then the save data
// (a mission loaded from a save gets that save's data before its SH3EV_MISSION_START, then SH3EV_SAVE_LOADED).
// SH3EV_MISSION_END is raised first, while the mission's state is still there (CGame::LeaveGame's start: the
// simulation exists, and the queries, GetSaveData and GetUnitData answer); the host's mission state goes after it.
void EvMission(int eventId, int gameMode, bool multiplayer)
{
    SH3EvMission ev = { sizeof(SH3EvMission), gameMode, multiplayer ? 1 : 0 };
    if (eventId == SH3EV_MISSION_END && g_eventHandlers[eventId])
        Raise(eventId, &ev);
    g_inMission = eventId == SH3EV_MISSION_START;
    OpticsMissionEnd();                     // (a new mission starts from no view as well)
    g_replaying = false;                    // (a load's replay ends with its mission start; an end also clears it)
    g_multiplayer = g_inMission && multiplayer;
    UpdateRoleOwned();                      // a simulation role is not owned in a multiplayer mission (step 3)
    bool loaded = MissionSaveData(gameMode);
    UnitsMission(g_inMission, loaded);      // step 7: a load's unit controls and data are back before the start event
    RandomMission(g_inMission, loaded);     // step 5A: GetRandom's streams seeded, or the save's back
    RoundsMission();                        // step 5A: no round is known across a mission's start or end
    AirStrikesMission();                    // 5D D3: SpawnAirStrike's queue goes with the mission
    CampaignActionsMission();               // 5F F2: and SpawnGroup's, RemoveGroup's, SetRoute's
    RadioMission();                         // 5H H1: and RadioMessage's deferred ones
    TcMission();                            // 5H H2: SH3EV_TC_CHANGED starts again
    CareerMission(g_inMission, gameMode);   // step 5A: a career patrol's data read (start) or written (end)
    if (!g_inMission) {
        PresentMissionEnd();                // (the props go with the mission)
        MusicMissionEnd();                  // (the last track)
        WeatherMissionEnd();                // (and SetWeather's pending state, the provider's report: after the end
    }                                       // event, so a SetWeather from its handler does not reach the next one)
    if (eventId == SH3EV_MISSION_START && g_eventHandlers[eventId]) {
        g_inMissionStart = true;            // simulation changes are allowed in it (WP6)
        Raise(eventId, &ev);
        g_inMissionStart = false;
    }
    if (eventId == SH3EV_MISSION_START && gameMode == SH3GM_CAREER && !multiplayer)
        RaisePatrolStart();                 // 5G G2: a career patrol from its base (a save's is SH3GM_CAREER_SAVE)
    if (loaded)
        RaiseSaveLoaded();
}

void EvCommand(int command, const char *name, intptr_t p1, intptr_t p2, intptr_t p3)
{
    SH3EvCommand ev = { sizeof(SH3EvCommand), command, name, { p1, p2, p3 } };
    Raise(SH3EV_COMMAND, &ev);
}
}
