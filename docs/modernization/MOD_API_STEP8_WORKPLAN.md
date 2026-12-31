# Mod API step 8: work plan

Branch SH3-Modding-API. Started 2026-12-30. API 0.13.

Step 8 adds the elements that a large binary-patch mod (one that rewrites the game's memory every step from its own
code) needs to run on the API instead. The list comes from the analysis of such a mod, made outside this
repository; here only the interface is added, as general elements any mod can use. Scope as before: the interface
only, no mod is reproduced in the repository.

## 1. Ground rules (in addition to steps 1 to 7)

- **Pass-through stays identical by construction**: a hook is one test of a count; a result equal to the game's
  changes nothing; appended struct fields are given only to mods built for 0.13 and above.
- **sh3mod.h is append-only** (new ids, new structs, fields appended after the last one with a version comment).
- **Checks**: per part the builds, the ModApi tests and a targeted pass-through; the full checks once at the end.

## 2. Parts

| WP | Elements | State |
|---|---|---|
| 1 | `SH3F_SEA_TILE_SCALE` (51): the sea's wave tile size for a frame, in `CWaterObject::RenderReflection` | done (34275ff1) |
| 2 | small appends: the fog type in `SH3CtxFog`; `moonRadius` in `SH3Environment`; `gameDefault` in `SH3CtxGroup` and `listSize` in `SH3CtxGroupSlot`; the interior ambient loop's data volume in `SH3CtxAmbientVolume`; `periscopeDepth` in `SH3CtxCrashDive`; the sky positions and the sun light's height in `SH3Environment` (the API's sun direction is held at night exactly as the scene's sun light is) | done |
| 3 | `SH3F_SCENE_LIGHT` (52, Kernel `ActivateLight`, once per drawing pass per light) and `SH3F_PARTICLE_OPACITY` (53, Particles `ParticleGenerator::Action`); the "material opacity" the analysis found is a particle generator's bitmap particle opacity | done |
| 4 | `SH3F_DETECTION_PARAMS` (54, SH3Sim `cmdr_AIFight::Detect`) and `SH3F_CREW_SENSOR_PARAMS` (55, sh3.exe `CSensorsCtl::Detect`): the parameter rows a detection check uses, per sensor and target | done |
| 5 | `SH3F_UNIT_STEP` (56, SH3Sim `CSimUnitBase::Update`; `obj_Hydro::Update` names the record) and `SH3F_CRUSH_DEPTH` (57, SH3Collisions `ColisionableObject::CrashDamage`) | done |
| 6 | `GetBoatState`, `GetMenuString`, `QueueCrewOrder` (the crew's order queue, `SH3CO_HEAD` for v1.43's first-entry write). The seconds counter needs no query: v1.43 stores `CCrewAI::Update`'s seconds since the career's start date, which `GetTime`'s date gives; `PostCommand` goes through the command system's context rules, so the crew queue gets its own function (G27) | done |
| 7 | `SH3F_TEXTURE_LOAD` hooked (Kernel `sTexture::Load`, after `ChooseFormat`), `UpdateTexture` (Kernel's `SH3ModKernelWriteTexture`), `GetEnvColorTable` / `SetEnvColorTable`, `SH3F_CLOUD_TEXTURE` asked again at a transition's end (`reason`, loaded textures by name), `SH3F_RAIN_FALL_SPEED` (58, EnvSim `Rain::Action`) | done |
| 8 | full checks, the guide, the hook table | done |
| 9 | (2026-12-31, for the Night Surface Attack port's weather: OneAlex's rework of Stiebler's weather left the native options) `SH3F_WEATHER_DUE` (59), `SH3F_WEATHER_START` (60), `SH3F_WIND_TARGET` (61), all in EnvSim `SEnvMgr::Animate`, and the tunable `Weather.PolarMinWind` (`SEnvMgr::RandomWeather`) | done |

## 3. Full checks (WP8)

- run_all (both toolchains): 105 runs. The first run had 6 failures, five in the tests and one in a hook's helper:
  - `formats` (both): `test_fmt_gameplay` looked for "-3" in the log, and the log's date 2026-12-30 has it; it now
    looks for ",-3,";
  - `Kernel K7` and `Replay T2` (VS2022): Kernel's new export `SH3ModKernelWriteTexture` was not in
    `check_dll.ALLOWED_NEW_EXPORTS`;
  - `ModApi passthrough` and `--provider` (VS2022): run_passthrough did not know the `SH3Mod...` helper names, so
    it tested `SH3ModRainFallSpeed` and `SH3ModParticleOpacity` as game functions. Once they were followed as
    helpers, `ParticleGenerator::Action` timed out in 2 inputs: the helper looped over every particle kind of a
    random count and called `strlen`. It now asks at most the first 256 kinds and copies the name in a bounded
    loop.
- After the fixes: the failed suites again on both toolchains, all PASS. run_passthrough: 133 hooked functions,
  0 differ; `--provider` 0 differ; `--teeth` 40 differ; `--effects` 135 hooked functions, 0 filter results not
  applied.
- VC7.1 (build.ps1 -NoIcon): sh3.exe, Kernel.dll and the 26 other images built; every check_dll check PASS.

## 4. Additions after WP8

- `SH3Environment.cloudsFrom` and `cloudTransition` (still 0.13; layout 168/168): the cloud change as `Clouds` keeps
  it (`m_nFromWeather`, `m_fTransition` unclamped). The night light blend of the analysed mod reads these two and
  the target type (`target.clouds`), and blends with `(cloudTransition + 0.5) / 2` whenever the transition value is
  at most 1.5, which includes the time before the mission's first cloud change (the value starts at 0); `clouds` and
  `cloudWeather` cannot give that. Checks: builds, ModApi x86 and x64 (test_host checks the two fields).
