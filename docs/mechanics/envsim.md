# Environment: time, sky, weather, sea and wakes (EnvSim.act)

`EnvSim.act` is the plug-in DLL that runs the game's environment:

* the clock and calendar;
* the positions of the sun, moon and stars for the player's place on the map;
* the sky, cloud and fog appearance;
* weather changes (clouds, fog, rain, lightning) and the wind;
* the sea's wave parameters, which follow the wind;
* ship wakes and damage decals on hulls.

It talks to `sh3.exe` through the game's scene root object (fields at fixed offsets, read and
written with `ENV_AT`).

* Source: `src/silenthunter_root/silenthunter3/src/EnvSim/`.
* Reverse-engineering notes: `re/archive/docs/envsim.md`.
* Class and member names are mostly reconstructions (FITTED). The editor names and help texts of
  the properties are original, and the property names below are those strings.

## Units

* Time: seconds of game time. `EnvSim::Action` multiplies the frame time by the time compression
  (`m_nTimeScale`).
* Angles: radians inside the code. Editor values are in degrees where the help text says so.
* Wind: heading in degrees, the direction the wind comes from (0 = north). Speed in m/s.
* Positions: the scene's units are 10 m. Longitude and latitude are derived as
  `x * 0.01 / 120` degrees (the map has 120 km per degree, see `simdata.md`).

## The pieces

| Runtime class (editor name) | Source | Role |
|---|---|---|
| `EnvSim` (render controller) | SEnvMgr.cpp / .h | Owns `SEnvMgr`, the environment manager: clock, astronomy, weather, wind, waves, colours, multiplayer sync. |
| `Sky` | Sky.cpp | Sky dome. It blends two 128x128 tiles of a sky texture atlas, chosen by sun altitude. |
| `Sun`, `Moon` | Sun.cpp, Moon.cpp | Sun disc and halo, moon disc. The moon fades in as the sun sets below +10 degrees and is full at -10. |
| `Clouds` | Clouds.cpp | Cloud layer: one texture per weather type (clear, overcast, rain), cross-fades and scrolls with the wind. |
| `EnvColors` (user data) | EnvColors.cpp | Colour table by weather type and sun altitude. |
| `Rain` | Rain.cpp | Rain streaks around the camera. |
| `Flash` | Flash.cpp | Lightning strikes in storms. |
| `GlobalWind` | GlobalWind.cpp | Hands the wind vector to the wind-receiver controllers of an object. |
| `Float` | Float.cpp | Keeps an object on the wave surface. |
| `FogDistance`, `RangeFog`, `DisableTransparentSorting` | own .cpp | Per-object render tweaks: own fog range, range-based fog, no transparent sorting. |
| `FastGenHeightControl`, `FastGenSpeedControl` | GeneratorControl.cpp | Switch or scale particle generators (spray, foam, smoke) by height or speed. |
| `ShipWake`, `ShipWakeRender` | ShipWake.cpp, ShipWakeRender.cpp | The foam wake behind ships and how it is drawn. |
| `VisualDamage`, `VisualDamageManager` | VisualDamage*.cpp | Explosion traces painted on hulls. |

Every one of these is configured through properties in the scene's `.sim`/`.dat` data; this DLL
reads no ini file of its own. Textures are loaded from `data/Misc/` by name.

## Clock and astronomy (`SEnvMgr::UpdateTime`, `UpdateSun`, `UpdateMoon`)

* The clock is GMT. `EnvDate` is a calendar date with a time of day, a time zone, the Julian day
  and leap years. A local date is derived by moving to the camera's longitude.
* Sun and moon positions come from standard astronomical formulas: Greenwich sidereal time, Delta
  T, nutation, the lunar longitude/latitude series, horizontal coordinates. They are recomputed
  every `m_fUpdateTime` seconds or when the camera has moved more than 0.01 degree.
* The stars are a catalogue of 500 stars (right ascension, declination, magnitude).
* `SunAltitudeAngleScale` scales the sun's altitude above the horizon.
* `MaxUnderwaterSunLightAngle` keeps the sun light from going lower than that angle at night.
* Sun light (`UpdateSun`) is 1 above `OverHorizon`, 0 below `UnderHorizon`, and linear in
  between, with a step of `LightOverHorizon` at the horizon.
* The sun's disc and halo colour, the halo fade (`SunHaloStartFade` to `SunHaloEndFade`), the
  reflection fade and the disc size (`SunRelativeSize` in the 13-entry "Sky" table, 15-degree steps
  from +90 to -90) all follow the sun altitude.
* The moon's phase picks one of the 16 tiles of a 4x4 phase texture from the day fraction.

## Colours (`SEnvMgr::Update`, `EnvColors`)

Each environment update reads every scene colour from `EnvColors`. The table holds one list per
weather type, each list keyed by sun altitude, and a colour is interpolated in both. The colours
are:

* cloud colour;
* fog colour and underwater fog colour;
* sun, sun halo, sun light, sun reflection and ambient light;
* light and dark water;
* underwater up and down light;
* ship wake above and under water;
* a sun light multiplier.

## Weather (`SetWeather`, `RandomWeather`, `Animate`)

* **Types.** Clouds are 0 clear, 1 overcast, 2 rain clouds. Fog is 0 none, 1 light, 2 medium,
  3 heavy. Precipitation (0..2) exists only under rain clouds.
* **Rules.** Fog is limited to 0..1 under clear or overcast skies and 1..3 under rain clouds, and
  it is 3 while it rains.
* **Mission weather.** The mission file gives `Fog`, `Clouds`, `Precip`, the wind, `*Rand`
  variations (0..2) and `WeatherRndInterval` (hours between changes).
* **Weather changes.** At each change (on the master machine), with var = mission variation / 2:
  * the wind speed target changes by random(-1..1) x MaxWind x var, within [MinWind, MaxWind];
    after two rises in a row the next rise is turned into a drop;
  * the wind heading changes by up to var x 180 degrees;
  * the cloud type changes by random(-4..4) x var, within 0..2;
  * under rain clouds the rain level changes the same way and the wind target rises by 7.5 m/s;
  * the fog changes the same way, within the limits above.
* **Random weather.** The master (in single player always this machine; in multiplayer the host)
  generates a seasonal weather from the date and the ships' mean position (`RandomWeather`). In
  practice it runs every frame and replaces the mission's variation values, period, base clouds and
  base precipitation (the "moved 10 km" test always passes; BUG_AUDIT GC-01, probably intended: the
  stock career missions set every variation to 0 and rely on this for changing weather):
  * the season value is 0 at the solstices and 1 at the equinoxes;
  * the weather period is about 96 h in midwinter and 9.6 h in midsummer;
  * the minimum wind is 0.45 m/s, or 7.5 m/s beyond 60 degrees latitude; the maximum is 15 m/s;
  * within 20 degrees of the equator the seasons matter less.
* **Wind drift.** The current wind turns toward its target at `WindHeadingChangeSpeed` (taking the
  short way round) and changes speed at `WindSpeedChangeSpeed`. While an active ship entry is
  found, the target wind is capped at 6 m/s; what that entry is exactly is uncertain. The heading
  goes to the clouds and to GlobalWind at every change; the sea's wind direction (which the sea's
  ripples, the rain and the flags use) is written by `UpdateWaves`, which runs only while the wind
  speed changes, so in 1.4b it stays behind while the speed sits at MaxWind / MinWind (GC-18; with
  `[Stability] FixSeaWindDirection` it is written at every heading change).
* **Clouds.** The cloud textures scroll at time compression x wind speed x 0.0005 texture widths
  per second. In 1.4b they scroll toward the direction the wind comes FROM, and a weather change's
  front (the transition texture, turned by heading + 90 degrees) appears downwind and sweeps upwind
  (GC-17; the dome's texture coordinates run u = east, v = south and the vertex program adds the
  scroll offset, so the picture moves against the offset). With `[Stability] FixCloudDriftDirection`
  the clouds drift downwind and the front comes from upwind.
* **Lightning.** `Flash` runs under rain clouds when the storm factor (`m_f3d8`) exceeds 0.5. Every
  `MinTime` to `MaxTime` seconds it places a strike effect at `Height`, between `MinDistance` and
  `MaxDistance` from the camera. A strike outside the view is kept with a 30% chance.
* **Fog blending.** `FogChangeSpeed` sets how fast the fog blends to its new type. The
  "FogDistances" table holds per-type relative near and far distances for objects, underwater
  objects, clouds, sky and sea.

## Rain

`DropsNumber` streaks fill a small cylinder in front of the camera.

* Each drop gets a random size between `MinSize` and `MaxSize` and a fall speed of `FallSpeed` x
  sqrt(12.8 x size).
* Drops are blown by the sea's wind (its direction and speed, scaled) plus a random gust wind (the
  "RandomWind" group: a new gust every `ChangeTimeMin` to `ChangeTimeMax` s).
* The rain intensity follows its target at `RainIntensityChangeSpeed`. Intensity x DropsNumber
  drops are drawn as lines from `HeadColor` to `TailColor`.
* Rain is not drawn in the water reflection pass.

## Sea and waves (`SEnvMgr::UpdateWaves`)

The four "WavesProperties" entries are keyed by wind speed. Their values are interpolated by the
current wind and written into the game's sea:

* Scale X/Y/Z/Normal;
* BumpScale U/V (changing by at most 0.1 per second) and Amplitude;
* FresnelCoef (times the clouds' Fresnel);
* LargeWavesArmonics (the wave surface is rebuilt only when this changes by more than 0.1);
* LargeWavesCoef, SeaSpeed;
* ReflIntensity (times the clouds' reflection intensity), ReflBias, WindCoef.

The waves run downwind (heading + 180 degrees): `UpdateWaves` writes that direction into the sea,
where the ripple scroll, the rain and the flags read it; the large waves take it only when the
wave surface is rebuilt. `UpdateWaves` runs only while the wind speed changes (see Wind drift above,
GC-18). The "SeaFoam" group (`UseSlope`, increase and
decrease speeds, angle limits, texture scales, animation speed, foam wind speed) is passed to the
game's foam.

## Ship wake

A strip of up to `MaxWakeQuads` quads is emitted at the stern dummy while the ship's height is
within `MinHeight` to `MaxHeight`.

* The two new vertices start at the Left/RightVertex `StartPosition` and drift outward.
* Each vertex fades out over `TotalWakeTime`.
* Four foam texture layers scroll at speeds interpolated by ship speed in the "Speed" table, and
  cycle through `LayerAnimation` texture keys at `Layer<n>Speed` keys per second.
* The wake's opacity goes from 0 at `MinOpacitySpeed` to 1 at `FullOpacitySpeed`, with
  `FadeInSpeed` and `FadeOutSpeed` when the wake starts and stops.
* `ShipWakeRender` draws the layers in world x/z, so the foam stays put on the water.

## Damage decals

`VisualDamageManager` registers with the game's hit-event source. On each hit it passes the shell
effect's hit level to the `VisualDamage` controller of the hit object.

* A hit of at least `MinDamage` copies the hull triangles within the damage radius into a decal
  mesh. The radius goes linearly from `MinDamageRange` to `MaxDamageRange` (at `MaxDamage`).
* The decal uses a tiled dirt texture (`DirtTileFactor` tiles per 10 m) masked by the decal shape
  (`MaskTextureName`).
* It fades in up to its alpha; the weakest hits get `MinDamageAlpha`.

## Particle generator controls

* **`FastGenHeightControl`** stops its object's fast particle generators while the object's height
  is outside [Min, Max].
* **`FastGenSpeedControl`** blends the generators between `MinParameters` (velocity, weight, size,
  opacity, life, density and a local wind) at the minimum speed and their own values at the
  maximum speed. The forward speed is smoothed by 1% per tick. Below the minimum speed the opacity
  fades to 0 toward speed 0.05.

## Multiplayer

The master machine posts three messages (`SEnvMgr.h`):

* `CNSEnvMgrMsg`: the full weather state, the rain and cloud animation state, the fog and the time
  of day, with a random seed;
* `CNSEnvMgrTimeMsg`: the time compression;
* `CNSEnvMgrDateTimeMsg`: the date and time, every 20 s.

The other machines copy what they receive. In the original, the rain camera z is copied into x,
and this is kept.

## Open points

* Several `SEnvMgr` fields keep offset names (`m_f3d8`, `m_p398`). The game-root offsets that
  EnvSim writes are named only by their use.
* What the ship entry that caps the wind at 6 m/s represents.
