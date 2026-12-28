# Mod API samples

Ten sample mods for the Silent Hunter III mod API (API 0.1, steps 1 and 2; API 0.2, step 3; API 0.3, step 7; API 0.4, step 5A; API 0.5, step 5B; API 0.7, steps 5C and 5D). They are the starting point of the mod
author's guide ([docs/modernization/MOD_API_GUIDE.md](../../../docs/modernization/MOD_API_GUIDE.md)) and the mods
of the in-game checks ([docs/modernization/MOD_API_INGAME_CHECK.md](../../../docs/modernization/MOD_API_INGAME_CHECK.md)).

| Sample | Class | What it shows |
|---|---|---|
| `hud_sample/` | presentation | every step-1 call: a status panel in the HUD (time, the boat, units and contacts, the locked target, the camera, the last command), an image, keys, a sound, a radio and a crew message, a game command, a time compression cap and the music volume from its own settings file, its own log, save data, and the filter / override / tunable calls that this build answers with an error |
| `sim_sample/` | simulation | the smallest simulation mod: `SH3MOD_AFFECTS_SIM`, its state in the save, pass-through handlers on every hooked simulation filter and counts of the simulation's events. It changes nothing, so a state dump with it is bit-identical to one without it |
| `weather_sample/` | simulation | a weather provider (API 0.2, `SH3OV_WEATHER`) in four modes from `weather_sample\settings.ini`: `game` (the default) passes the game's weather of each frame through the provider unchanged, so a state dump with it is bit-identical to one without it; `calm`, `storm` and `drizzle` fix the weather from the mission start (`drizzle`, API 0.5: a light rain at intensity 0.25 under fog 1, with `SH3WS_PRECIP_INTENSITY` and `SH3WS_FOG_IN_RAIN`). The mod of step 3's in-game check ([MOD_API_STEP3_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP3_INGAME_CHECK.md)) |
| `world_sample/` | presentation | 3D drawing (API 0.2): a coloured mast over every ship in `SH3RL_3D_WORLD` (lines and sprites); the rain's look (`SH3F_PRECIP_RENDER`: snow, or off) and a line added to the weather, patrol and contact reports (`SH3F_REPORT_TEXT`), chosen in `world_sample\settings.ini` |
| `prize_sample/` | simulation | AI unit control (API 0.3) by keys: the nearest ship stops and holds its fire (`UnitHold`, `UnitWeaponsHold`), sails to a point ahead of the boat (`UnitOrder`), leads its group (`GroupSetLeader`), is released; the hits with their damage (`SH3EV_SHELL_IMPACT`), what the ship is (`GetUnitDetails`, `GroupMember`), its mark in the unit data found again after a load, and from `prize_sample\settings.ini` a library model on its deck (`SpawnProp`) and a UI control's clicks (`RegisterUiControl`). The mod of step 7's in-game check ([MOD_API_STEP7_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP7_INGAME_CHECK.md)) |
| `probe_sample/` | presentation | the step 5A calls (API 0.4), read and logged, changing nothing: the career (`GetCareer`) and a count kept in the career data (`GetCareerData`, `PutCareerData`), the first numbers of its random stream at each mission start and after a load (`GetRandom`), every round launched (`SH3EV_ROUND_LAUNCHED`, `GetRound`, round data), and by Ctrl+Shift+5 what the nearest AI ship's AI holds (`GetAIState`, `GetAIContact`). The mod of step 5A's in-game check ([MOD_API_STEP5A_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5A_INGAME_CHECK.md)) |
| `sky_sample/` | presentation | the step 5B calls (API 0.5): by Ctrl+Shift+6 what the player looks through (`GetOptics`), the sea under the camera (`SeaHeight`, `GetSeaPatch`) and the sun's and moon's bearings; by Ctrl+Shift+7 a sky demo (larger stars, moonlit clouds, no sun or glare in the optics under rain clouds, no drops on the lens: `SH3F_STARS`, `SH3F_CLOUD_LIGHT`, `SH3F_SUN_VISIBILITY`, `SH3F_GAME_LENS_EFFECT`); the view changes, the masts and the lightning strikes logged (`SH3EV_VIEW_CHANGED`, `SH3EV_MAST_MOVED`, `SH3EV_LIGHTNING`). The mod of step 5B's in-game check ([MOD_API_STEP5B_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5B_INGAME_CHECK.md)) |
| `graphics_sample/` | presentation | the step 5C calls (API 0.7), by Ctrl+Shift+8 (off at the start): 600 stars of its own in the sky layer at night (`SH3RL_3D_SKY`, at the layer's `skyRadius`, in the sky and in the water's reflection), water drops on the lens (the scene's picture, `RequestSceneTexture` / `GetSceneTexture`, drawn through a drop map by a shader of its own in Direct3D 9 assembly: `CreateShader`, `SetShaderConstants`, `DrawShaded`), a glow around the moon that fades when something hides it (`QuerySkyVisibility`); Ctrl+Shift+9 logs its state; the device's loss and reset logged. The mod of step 5C's in-game check ([MOD_API_STEP5C_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5C_INGAME_CHECK.md)) |
| `combat_sample/` | simulation | the step 5D roles (API 0.7), claimed in its init: an escort's active sonar finds a new target only as the echo of its ping comes back (`SH3OV_SENSOR`), the player's torpedoes run a pattern of 800 m legs when Ctrl+Shift+F has turned it on (`SH3OV_WEAPON_GUIDANCE`, the course in the round's data), air strikes more or less likely by the date (`SH3OV_AIRSTRIKE`); Ctrl+Shift+4 logs its counts. The mod of step 5D's in-game check ([MOD_API_STEP5D_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5D_INGAME_CHECK.md)) |
| `fleet_sample/` | simulation | the step 5E roles (API 0.8), claimed in its init: an escort doctrine (`SH3OV_UNIT_AI`: a confirmed contact gets a hunting pair that takes turns, a due hunt goes on once more, an escort fights on until its flooding weight is 0.9), progressive flooding (`SH3OV_DAMAGE` with `SH3DMG_FLOOD`: destroyed zones flood faster, damaged ones are pumped out); Ctrl+Shift+Z logs its counts and the locked target's zones (`GetZone`). The mod of step 5E's in-game check ([MOD_API_STEP5E_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5E_INGAME_CHECK.md)) |
| `campaign_sample/` | simulation | the step 5F calls (API 0.9): in a career patrol, a convoy on a schedule kept in the career data (`GetCareerData` / `PutCareerData`): 6 game hours after its first logic step and then every 72 hours, a convoy of `campaign_sample\settings.ini`'s country and unit types (`SpawnGroup`, `SH3FM_CONVOY`) from 38 km away on a route that passes 3 km from the boat, reported by `SH3EV_CAMPAIGN_ACTION`; Ctrl+Shift+V logs the schedule and the random groups (`GetRandomGroup`), Ctrl+Shift+B turns the convoy towards the boat (`SetRoute`), Ctrl+Shift+N removes it (`RemoveGroup`). The mod of step 5F's in-game check ([MOD_API_STEP5F_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5F_INGAME_CHECK.md)) |
| `career_sample/` | simulation | the step 5G calls (API 0.10): fatigue by a watch system (`SH3F_CREW_FATIGUE`: with `career_sample\settings.ini`'s 4 watches a man at work tires 0.75 times as fast, with 2 watches 1.5 times), renown by tonnage class (`SH3F_RENOWN`: below 2000 GRT half, from 10000 GRT 1.5 times), the career's events (`SH3EV_PATROL_START`, `SH3EV_PATROL_END`, `SH3EV_CAREER_SAVED`) logged; Ctrl+Shift+J logs the last patrol's record (`GetCareerPatrol`, `GetSunkShip`). The mod of step 5G's in-game check ([MOD_API_STEP5G_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5G_INGAME_CHECK.md)) |
| `radio_sample/` | simulation | the step 5H calls (API 0.11): the BdU's traffic rewritten (`SH3F_RADIO_MESSAGE`: the campaign's messages and the replies to the player's reports get `radio_sample\settings.ini`'s prefix), far contacts keep time compression (`SH3OV_TC_POLICY`'s `Cause`: a new contact beyond 20 km lifts its cause), `SH3EV_RADIO_MESSAGE` counted and `SH3EV_TC_CHANGED`'s drops logged with their cause; Ctrl+Shift+K logs `GetRadioState`, the radio log's last entry (`GetRadioLog`) and `GetTimeCompression`. The mod of step 5H's in-game check ([MOD_API_STEP5H_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP5H_INGAME_CHECK.md)) |
| `filter_demo/` | simulation | every hooked filter of step 2 with a change you can see (the boat lit red, magenta fog, a 30 m crash dive, a storm, ...), chosen in `filter_demo\settings.ini` (`Filters=none` by default: then it changes nothing); the mod of step 2's in-game check ([MOD_API_STEP2_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP2_INGAME_CHECK.md)) |

## Building

From a VS2022 developer prompt, or with the repository's tools:

```
python -I src\mods\samples\build_samples.py <out>            x86, for the x86 game
python -I src\mods\samples\build_samples.py <out> --x64      for the x64 game
```

`<out>` then holds what goes next to `sh3.exe`: `hud_sample.sh3mod.dll`, `sim_sample.sh3mod.dll`,
`filter_demo.sh3mod.dll`, `weather_sample.sh3mod.dll`, `world_sample.sh3mod.dll`, `prize_sample.sh3mod.dll`,
`probe_sample.sh3mod.dll`, `sky_sample.sh3mod.dll`, `graphics_sample.sh3mod.dll`, `combat_sample.sh3mod.dll`,
`fleet_sample.sh3mod.dll`, `campaign_sample.sh3mod.dll`, `career_sample.sh3mod.dll`, `radio_sample.sh3mod.dll`, the folder `hud_sample\` (its `settings.ini`, a compass
image and a ping sound, both made by the script) and the folders `filter_demo\`, `weather_sample\`, `world_sample\`,
`prize_sample\`, `campaign_sample\`, `career_sample\` and `radio_sample\` (each with its `settings.ini`) and
`graphics_sample\` (its drop map `drops.tga`, made by the script). By hand:

```
cl /nologo /LD /O2 /W4 /I<repo>\src\silenthunter_root\silenthunter3\src\ModApi hud_sample.c /Fehud_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
```

A mod must match the game: the x86 game loads only 32-bit mods, the x64 game only 64-bit ones. The ModApi test
(`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) builds every sample at `/W4 /WX` and runs them through a
scripted session against the host.

## Licence

MIT No Attribution, like the rest of the project: copy them into a mod of your own under any licence.
