# Mod API samples

Five sample mods for the Silent Hunter III mod API (API 0.1, steps 1 and 2; API 0.2, step 3). They are the starting point of the mod
author's guide ([docs/modernization/MOD_API_GUIDE.md](../../../docs/modernization/MOD_API_GUIDE.md)) and the mods
of the in-game checks ([docs/modernization/MOD_API_INGAME_CHECK.md](../../../docs/modernization/MOD_API_INGAME_CHECK.md)).

| Sample | Class | What it shows |
|---|---|---|
| `hud_sample/` | presentation | every step-1 call: a status panel in the HUD (time, the boat, units and contacts, the locked target, the camera, the last command), an image, keys, a sound, a radio and a crew message, a game command, a time compression cap and the music volume from its own settings file, its own log, save data, and the filter / override / tunable calls that this build answers with an error |
| `sim_sample/` | simulation | the smallest simulation mod: `SH3MOD_AFFECTS_SIM`, its state in the save, pass-through handlers on every hooked simulation filter and counts of the simulation's events. It changes nothing, so a state dump with it is bit-identical to one without it |
| `weather_sample/` | simulation | a weather provider (API 0.2, `SH3OV_WEATHER`) in three modes from `weather_sample\settings.ini`: `game` (the default) passes the game's weather of each frame through the provider unchanged, so a state dump with it is bit-identical to one without it; `calm` and `storm` fix the weather from the mission start. The mod of step 3's in-game check ([MOD_API_STEP3_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP3_INGAME_CHECK.md)) |
| `world_sample/` | presentation | 3D drawing (API 0.2): a coloured mast over every ship in `SH3RL_3D_WORLD` (lines and sprites); the rain's look (`SH3F_PRECIP_RENDER`: snow, or off) and a line added to the weather, patrol and contact reports (`SH3F_REPORT_TEXT`), chosen in `world_sample\settings.ini` |
| `filter_demo/` | simulation | every hooked filter of step 2 with a change you can see (the boat lit red, magenta fog, a 30 m crash dive, a storm, ...), chosen in `filter_demo\settings.ini` (`Filters=none` by default: then it changes nothing); the mod of step 2's in-game check ([MOD_API_STEP2_INGAME_CHECK.md](../../../docs/modernization/MOD_API_STEP2_INGAME_CHECK.md)) |

## Building

From a VS2022 developer prompt, or with the repository's tools:

```
python -I src\mods\samples\build_samples.py <out>            x86, for the x86 game
python -I src\mods\samples\build_samples.py <out> --x64      for the x64 game
```

`<out>` then holds what goes next to `sh3.exe`: `hud_sample.sh3mod.dll`, `sim_sample.sh3mod.dll`,
`filter_demo.sh3mod.dll`, `weather_sample.sh3mod.dll`, `world_sample.sh3mod.dll`, the folder `hud_sample\` (its
`settings.ini`, a compass image and a ping sound, both made by the script) and the folders `filter_demo\`,
`weather_sample\` and `world_sample\` (each with its `settings.ini`). By hand:

```
cl /nologo /LD /O2 /W4 /I<repo>\src\silenthunter_root\silenthunter3\src\ModApi hud_sample.c /Fehud_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
```

A mod must match the game: the x86 game loads only 32-bit mods, the x64 game only 64-bit ones. The ModApi test
(`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) builds every sample at `/W4 /WX` and runs them through a
scripted session against the host.

## Licence

MIT No Attribution, like the rest of the project: copy them into a mod of your own under any licence.
