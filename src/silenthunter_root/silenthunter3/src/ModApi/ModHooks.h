// ModHooks.h -- the mod API's hook macros for the game's own source (docs/modernization/MOD_API_DESIGN.md 4.5).
//
// Only the VS2022 sh3.exe defines SH3MOD_ENABLED (vs/gen_projects.py EXE_DEFINES).  Without it every macro expands
// to nothing or to the plain value, like the community-patch macros, so the other builds are unchanged.
//
//   SH3MOD_STARTUP(exeDir)          WinMain, after communitypatches.ini is read
//   SH3MOD_SHUTDOWN()               WinMain, before it returns
//   SH3MOD_RAISE(id, payloadPtr)    raise an event; payloadPtr is evaluated only when a mod listens
//   SH3MOD_LISTENING(id)            true when a mod listens (to skip building an expensive payload)
//
// The game's events (WP2; the arguments are evaluated only when a mod listens to the event):
//   SH3MOD_EV_FRAME(dt, tc, paused, active)       CGame::Update, after the simulation, before drawing; also runs while
//                                                 a mod has a key binding (SH3EV_KEY is polled there)
//   SH3MOD_EV_SIM_STEP(gameDt)                    CGameSim::Action, after each simulation sub-step
//   SH3MOD_EV_LOGIC_STEP(dt, date, time)          CMisUnitsConfig::ApplyLogicUpdate, after the step
//   SH3MOD_EV_RENDER(layer, w, h)                 CGame::RenderMenus: SH3RL_2D_HUD before the cursor, SH3RL_TOP after
//   SH3MOD_EV_RENDER3D(layer, cam, uw, fc, fs, fe) CGameSim::DrawMuseum (the 3D scene): SH3RL_3D_WORLD after each
//                                                 pass's sCamera::Render (uw: the pass under the water line; fc, fs,
//                                                 fe: the scene's fog), SH3RL_3D_OVERLAY after the screen effects
//   SH3MOD_EV_DEVICE_RESET()                      WinMain, when Idle() reports a device reset
//   SH3MOD_EV_MISSION(id, gameMode, mp)           CPageGame::ResetAlpha's end (START), CGame::LeaveGame (END); always
//                                                 runs: sets sh3mod::g_inMission (the mission queries need it),
//                                                 restores a loaded save's mod data (START) or drops it (END)
//   SH3MOD_EV_COMMAND(cmd, name, p1, p2, p3)      SH3Commands::Action, after the handlers ran the command
//
// The host's own per-frame work (WP4):
//   SH3MOD_TIME_CAPS()                            CGame::Action, after the game's own time compression cause
//   SH3MOD_TC_CAUSE(cause, site, unit)            every other SetTimeCompr(cause, 1.0f) of sh3.exe (5H H2)
//   SH3MOD_TC_FRAME(mapOpen)                      CGame::Action, after SH3MOD_TIME_CAPS (SH3OV_TC_POLICY's Frame)
//
// The tunables (WP6): a constant of the game read through the registry (its index in ModGame.cpp's table):
//   SH3MOD_TUNABLE(index, def)                    the value a mod or the player set, else def; def without the API
//
// Game options (step 2 WP6):
//   SH3MOD_HYDROPHONE_START(v)                    CSonarStation::FindSensors, after the game's start gain (0.9): a
//                                                 mod's SH3OPT_VOLUME_HYDROPHONE instead
//
// AI units and UI controls (step 7):
//   SH3MOD_UNITS_FRAME()                          CGame::Action: ends the controls of units that sank or left
//   SH3MOD_UI_CLICK(id)                           MenuButton::Action, when a click (or the hot key) is released
//   SH3MOD_UI_CHECK(id, value)                    a check box changed
//
// The save side file (WP5; always run, a save or a load is rare):
//   SH3MOD_SAVE_BEGIN(folder, name)               CPageSaveInGame, right before the save command (0x12f)
//   SH3MOD_SAVE_END(folder, name, saved)          right after it, with its result
//   SH3MOD_SAVE_LOADING(folder, name)             the load pages, after the load command (0xc9) succeeded
//
// The career data (step 5A A4; always run, a deletion is rare):
//   SH3MOD_CAREER_DELETED(careersCfg)             CGameInfo::DeleteCurrentCareer, after Careers.cfg went: the mods'
//                                                 Careers.sh3mods next to it goes too
#ifndef MODHOOKS_H
#define MODHOOKS_H

#ifdef SH3MOD_ENABLED
#include "ModHost.h"
#define SH3MOD_STARTUP(exeDir)          sh3mod::Startup(exeDir);
#define SH3MOD_SHUTDOWN()               sh3mod::Shutdown();
#define SH3MOD_LISTENING(id)            (sh3mod::g_eventHandlers[id] != 0)
#define SH3MOD_RAISE(id, payloadPtr)    if (sh3mod::g_eventHandlers[id]) sh3mod::Raise(id, payloadPtr);
#define SH3MOD_EV_FRAME(dt, tc, paused, active)     if (sh3mod::g_eventHandlers[SH3EV_FRAME] || sh3mod::g_keyBindings || SH3MOD_OPTICS_WATCHED() || sh3mod::g_eventHandlers[SH3EV_TC_CHANGED]) sh3mod::EvFrame(dt, tc, paused, active);
#define SH3MOD_EV_SIM_STEP(gameDt)                  if (sh3mod::g_eventHandlers[SH3EV_SIM_STEP]) sh3mod::EvSimStep(gameDt);
#define SH3MOD_EV_LOGIC_STEP(dt, date, time)        if (sh3mod::g_eventHandlers[SH3EV_LOGIC_STEP] || sh3mod::g_radioDeferred) sh3mod::EvLogicStep(dt, date, time);
#define SH3MOD_EV_RENDER(layer, w, h)               if (sh3mod::g_eventHandlers[SH3EV_RENDER]) sh3mod::EvRender(layer, w, h);
#define SH3MOD_EV_RENDER3D(layer, cam, uw, fogColor, fogStart, fogEnd) if (sh3mod::g_eventHandlers[SH3EV_RENDER]) sh3mod::EvRender3D(layer, cam, (cam)->viewportRight - (cam)->viewportLeft, (cam)->viewportBottom - (cam)->viewportTop, uw, fogColor, fogStart, fogEnd);
#define SH3MOD_EV_DEVICE_RESET()                    if (sh3mod::g_eventHandlers[SH3EV_DEVICE_RESET]) sh3mod::EvHeader(SH3EV_DEVICE_RESET);
#define SH3MOD_EV_MISSION(id, gameMode, mp)         sh3mod::EvMission(id, gameMode, mp);
#define SH3MOD_EV_COMMAND(cmd, name, p1, p2, p3)    if (sh3mod::g_eventHandlers[SH3EV_COMMAND]) sh3mod::EvCommand(cmd, name, p1, p2, p3);
#define SH3MOD_TIME_CAPS()                          if (sh3mod::g_timeCapActive) sh3mod::ApplyTimeCaps();
// 5H H2: one of the game's time compression causes, each caller's SetTimeCompr(cause, 1.0f) (unit: a handle
// expression, evaluated only when a mod asks).  ModTcCause (Game.cpp): 0 the game's call, 1 none (lifted), 2 the limit
// given.  Then SH3OV_TC_POLICY's Frame, after the mods' caps.
__declspec(noinline) int ModTcCause(int cause, int site, sh3u32 unit, float *limit);
#define SH3MOD_TC_ASKED()                           (sh3mod::g_filterCount[SH3F_TC_CAUSE] || sh3mod::g_roleOwned[SH3OV_TC_POLICY] || sh3mod::g_eventHandlers[SH3EV_TC_CHANGED])
#define SH3MOD_TC_CAUSE(cause, site, unit)          do { int tcCause_ = (cause); float tcLimit_ = 0.0f; int tcAsk_ = SH3MOD_TC_ASKED() ? ModTcCause(tcCause_, site, unit, &tcLimit_) : 0; if (tcAsk_ == 0) GetTimeComprManager()->SetTimeCompr(tcCause_, 1.0f); else if (tcAsk_ == 2) GetTimeComprManager()->SetTimeCompr(18, tcLimit_); } while (0)
#define SH3MOD_TC_FRAME(mapOpen)                    if (sh3mod::g_roleOwned[SH3OV_TC_POLICY]) sh3mod::TcFrame(mapOpen);
#define SH3MOD_SAVE_BEGIN(folder, name)             sh3mod::SaveBegin(folder, name);
#define SH3MOD_SAVE_END(folder, name, saved)        sh3mod::SaveEnd(folder, name, saved);
#define SH3MOD_SAVE_LOADING(folder, name)           sh3mod::SaveLoading(folder, name);
#define SH3MOD_CAREER_DELETED(careersCfg)           sh3mod::CareerDeleted(careersCfg);
#define SH3MOD_TUNABLE(index, def)                  sh3mod::TunableValue(index, def)
#define SH3MOD_HYDROPHONE_START(v)                  if (sh3mod::g_hydrophoneSet) (v) = sh3mod::HydrophoneStartVolume();
#define SH3MOD_UNITS_FRAME()                        if (sh3mod::g_unitControls || sh3mod::g_unitCommands) sh3mod::UnitsFrame();
#define SH3MOD_UI_CLICK(id)                         if (sh3mod::g_uiControls) sh3mod::UiEvent(id, SH3UIA_CLICK, 0);
#define SH3MOD_UI_CHECK(id, value)                  if (sh3mod::g_uiControls) sh3mod::UiEvent(id, SH3UIA_CHECK, value);
#define SH3MOD_SCENE_LENS(mode, amount, uw, tex)    if (sh3mod::g_filterCount[SH3F_GAME_LENS_EFFECT] || SH3MOD_OPTICS_WATCHED()) sh3mod::SceneLens(mode, amount, uw, tex);
#define SH3MOD_SCENE_LENS_END(mode, amount, tex)    if (sh3mod::g_lensChanged) sh3mod::SceneLensEnd(mode, amount, tex);
#define SH3MOD_SCENE_SUN(sun, uw)                   if (sh3mod::g_filterCount[SH3F_SUN_VISIBILITY] && (sun)) sh3mod::SceneSun(&(sun)->visible, uw);
#define SH3MOD_SCENE_SUN_END()                      if (sh3mod::g_sunHidden) sh3mod::SceneSunEnd();
#define SH3MOD_SUN_HALO(halo)                       if (sh3mod::g_filterCount[SH3F_SUN_VISIBILITY] && (halo)) sh3mod::SunHaloScale(&(halo)->m_intensity);
#define SH3MOD_SUN_HALO_END()                       if (sh3mod::g_sunHaloScaled) sh3mod::SunHaloBack();
#define SH3MOD_SEA_TILE_SCALE(sea, upY, uw)         if (sh3mod::g_filterCount[SH3F_SEA_TILE_SCALE]) sh3mod::SeaTileScale(&(sea).m_heightScale, &(sea).m_scaleZ, upY, uw);
#else
#define SH3MOD_STARTUP(exeDir)
#define SH3MOD_SHUTDOWN()
#define SH3MOD_LISTENING(id)            false
#define SH3MOD_RAISE(id, payloadPtr)
#define SH3MOD_EV_FRAME(dt, tc, paused, active)
#define SH3MOD_EV_SIM_STEP(gameDt)
#define SH3MOD_EV_LOGIC_STEP(dt, date, time)
#define SH3MOD_EV_RENDER(layer, w, h)
#define SH3MOD_EV_RENDER3D(layer, cam, uw, fogColor, fogStart, fogEnd)
#define SH3MOD_EV_DEVICE_RESET()
#define SH3MOD_EV_MISSION(id, gameMode, mp)
#define SH3MOD_EV_COMMAND(cmd, name, p1, p2, p3)
#define SH3MOD_TIME_CAPS()
#define SH3MOD_TC_CAUSE(cause, site, unit)          GetTimeComprManager()->SetTimeCompr(cause, 1.0f)
#define SH3MOD_TC_FRAME(mapOpen)
#define SH3MOD_SAVE_BEGIN(folder, name)
#define SH3MOD_SAVE_END(folder, name, saved)
#define SH3MOD_SAVE_LOADING(folder, name)
#define SH3MOD_CAREER_DELETED(careersCfg)
#define SH3MOD_TUNABLE(index, def)                  (def)
#define SH3MOD_HYDROPHONE_START(v)
#define SH3MOD_UNITS_FRAME()
#define SH3MOD_UI_CLICK(id)
#define SH3MOD_UI_CHECK(id, value)
#define SH3MOD_SCENE_LENS(mode, amount, uw, tex)
#define SH3MOD_SCENE_LENS_END(mode, amount, tex)
#define SH3MOD_SCENE_SUN(sun, uw)
#define SH3MOD_SCENE_SUN_END()
#define SH3MOD_SUN_HALO(halo)
#define SH3MOD_SUN_HALO_END()
#define SH3MOD_SEA_TILE_SCALE(sea, upY, uw)
#endif

#endif // MODHOOKS_H
