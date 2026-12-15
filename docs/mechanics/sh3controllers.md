# The game's object controllers (SH3Controllers.act)

`SH3Controllers.act` is a plugin DLL of controllers. Each controller is a small runtime class
that the 3D data files attach to objects or materials. The game's `.dat` / `.sim` / `.cam`
files list each controller with its properties; property names below are as the editor shows
them. The plugin also contains a few *user data* classes, which only carry parameters that other
code reads.

**Source:** `src/silenthunter_root/silenthunter3/src/SH3Controllers/` (one `.cpp` per controller,
with a header). See `re/archive/docs/sh3controllers.md` for the reconstruction status. Several
functions are still DIFF or STUB quality there, but their behaviour is as written in the
source.

## How these controllers are attached

The engine's runtime categories (from the `ExportClass` calls) say which list of an object a
class lives in:

| Category | Attached as | Runs |
|---|---|---|
| 1000 | action controller | every frame |
| 1001 | render controller | every frame, plus BeforeRender/AfterRender around the object's draw |
| 1002 | user data | data only |
| 1004 / 1005 | controller on a material / on a light | as an action controller |

The *creation id* passed to `CreateInstance` is usually the game root or the sea object.
Several controllers keep it:
* **The sea object** (class 0x775ABC28). Its wave field at +0x2A8 gives the water height at x, z.
* **The game root.** At +0x7F8 it holds the player's unit.

Unless noted otherwise, the angles in properties are degrees, and the code converts them to
radians on the first Action. Some properties are documented as "[0.1 m]" and are scaled by 0.1
in the code. For the others, the units are as the editor text states them; the code does not
say more.

## Water and sea

* **FloatingObject**: keeps the object's world height on the wave surface. It has no
  properties.
* **UnderWaterFloatingObject**: keeps the object at its initial height offset relative to the
  wave surface.
* **WaterInteraction**: acts when the object crosses the water surface. The surface is tested at
  `Depth` below the object.
  * `StopAllParticles` stops the particle generators.
  * `CreateObject` clones an object at the crossing point, such as a splash. With `WorldLink`
    the clone goes under the scene level.
  * `DeleteMe` removes the object.
* **WaterReflection**: controls how the object appears in the water reflection and refraction
  passes.
  * `ClipHeight` clips the object at that height above the sea; below -20 means no clipping.
  * `Reflection` and `Refraction` turn the two passes on or off.
  * `FrustumTest` skips the reflection when the unit is not visible.
  * `MinVisDim` and `MaxVisDim` fade the reflection in by the object's on-screen size, as a
    fraction of the screen.
* **VisibleUnderWater**: draws the object (and the render controllers after it) only while the
  main camera is under water (`Under` = YES) or only while it is above water (NO).
* **Caustics**: puts animated underwater light patterns on the object's materials.
  * The pattern is 32 frames read from `data/misc/caustics.tga`, played at `FPS` frames per
    second.
  * It is projected with `ScaleX/Y/Z` and `OffsetY`.
  * It is active only while the owner reports "under water".
* **Flag**: a cloth flag.
  * All flags share one animation, stepped once per frame.
  * The object turns to the apparent wind: its own motion plus the sea's wind vector.
* **EffectChoices**: a one-shot switch on an effect object. When the object is under (or above)
  `Height`, it is replaced by a clone of `Alternative`. Use it, for example, to choose an
  underwater variant of an explosion.

## Light, materials and rendering helpers

* **CityLights** (on a material): the material's alpha follows the darkness of the scene light,
  so harbour and city windows light up at night. The light's luminance is
  0.3 R + 0.6 G + 0.1 B; `NightIntensity` (0.2) gives full lights and `DayIntensity` (0.5) none.
* **InteriorLight** (on a light): switches the light between `DayLightColor` and
  `NightLightColor` when the sun goes below the horizon. The night colour is the red night
  lighting of the boat.
* **InsertLight**: moves a light into the controllers of its interior sector.
* **SelfColor**: an indicator lamp.
  * `Variable` names the game light variable, from LI_TUBE1..6 to LI_AUTO_TGT.
  * The variable's value selects an entry of `ColorsList` (RGBA plus self-illumination
    `Strength`) for the first material.
* **Fog**: draws the object without fog. The interior uses it.
* **FogParameters** (user data): the fog of an interior sector: near and far distance in metres,
  and a colour.
* **EnvMap**: sphere-map reflection coordinates on texture stage 1.
* **BumpMap**: dot3 bump mapping with its own vertex program and pixel shader.
  * Texture 0 is the normal map and texture 1 the colour texture.
  * Parameters: light direction (degrees), ambient and parallel colours with their scales,
    specular intensity and exponent, back light, `Inverse`, `UTangent`.
* **ConfigureBumpMap** (user data): four BumpMap parameter sets, for the body, head, eyes and
  helmet of crew figures.
* **SpecularMask** (on a material): a pixel shader that uses the texture alpha as the specular
  mask.
* **MipMapBias** (on a material): sets the mipmap LOD bias once.
* **ShiftTexture**: scrolls the texture coordinates of `TexUnit` by `USpeed` and `VSpeed`, in
  repeats per second.
* **Blend**: additive blending while the object draws.
* **ClipPlane**: hides the part of the object below a plane, by alpha texture.
* **FadeObject**: fades the object out over `Time` seconds and then deletes it (`DeleteMe`).
* **Lod**: an impostor. The object is drawn once into a 128x64 texture and shown as a
  screen-aligned quad. The image is re-rendered when the viewing direction changes by more than
  about one degree.
* **LookAt**: draws the object without rotation, so it keeps a fixed orientation to the view.
* **MinRenderDim**: sets the bounding-sphere diameter, in pixels, below which the object is not
  drawn. The default is 40.
* **MeshAnimation**: gives a vertex-animated clone private vertex data and recomputes its
  normals when it changes.
* **SynchroMesh**: all clones share one draw list and one animation, so a crowd moves in step.
* **RayTracedHalo**: makes light halos disappear behind obstacles. The object is either a halo
  (`Halo` = true) or an obstacle; a ray from the camera decides whether the halo's light is
  shown.
* **SearchLightEffect**: a ship's searchlight on the water.
  * Properties: cone `Angle`, `Color`, `Range` in metres, attenuation
    1 / (A + B x distance), and `HaloSize`.
  * It draws a lit patch where the cone meets the sea and a halo sprite when the camera looks
    into the cone. It also adds a cone light.
  * It uses `data/misc/LightSpot.tga` and `data/misc/lighthalo.tga`.
* **Environment**: shrinks a sky sphere to fit inside the far distance of secondary cameras.
* **EnvData** (user data): the sea and environment parameters that the game's sea code reads:
  * water scale and bump scale;
  * earth radius, in metres/10;
  * water colours and opacity, Fresnel and reflection terms;
  * wave height, wind speed and direction, wave suppression, sea speed, choppiness;
  * above-water and under-water fog, camera near/far/angle, LOD factor;
  * the light near the surface and at the bottom.

## Particles and effects

* **GenHeightControl**: runs the object's particle generators only while the object's height
  (in its grandparent's frame) is within [`Min`, `Max`].
* **GenSpeedControl**: scales up to six generators' parameters with their speed.
  * The parameters are wind speed, velocity, weight, size and opacity.
  * The factor is x (2 - x), with x = (v - Min) / (Max - Min) clamped to 0..1.
  * Typical use: bow waves and wakes.
* **GenInvisibleControl**: acts when the object becomes invisible.
  * `stop_particles` stops the generators.
  * `make_global` re-attaches the object to the scene so that its smoke stays.
* **DataType** (user data): `type` and `applies_on` strings that identify an effect object.

## Interior, crew and instruments

* **Dial**: a cockpit needle or slider bound to one entry of the game's dial value table.
  * `Type` selects the entry, from DIAL_DEPTH and DIAL_SPEED to DIAL_HYDROPHONE_VOL.
  * `Display` is circular (rotation about local X) or linear (movement along local Y).
  * `DispVal` and `RealVal` give the two ranges, and `LogFactor` a logarithmic scale.
  * The player can drag the dial with the mouse. That sends `Command` (`CmdOnDrag`,
    `RelativeDrag`).
* **Focusable3DObj**: a clickable interior item.
  * Properties: `Tooltip` number, `Command` and `Param`, `Hide`, `AllowSelection`, the `Link`
    target, and the cameras it works in (`CamerasList`).
  * The click is resolved on the largest face of the object's bounding box.
* **Label**: applies a named recipe from `Data/Cfg/Label.cfg`. The section named by `Label` lists
  runtime classes to add (`AddNo`, `Add<i>`) and classes that must already be there (`CheckNo`,
  `Check<i>`).
* **WatchMan**: a lookout figure.
  * It sweeps its head between `LeftLimit` and `RightLimit` (degrees) at `RotSpeed` (degrees per
    second), starting at `IniAngle`, and only while `Active`.
  * It can turn to the object's `ContactBearing` variable.
  * The crew state machines drive it (`SM_WatchMan.cpp`):
    * actions `SetSector from to`, `StartRotate speed flag`, `StopRotate`, `RotateToTarget`,
      `RotateToRest`;
    * conditions `IsAtMargin`, `IsWatchActive`, `IsWatchNotActive`.
* **WatchOfficer**: holds two object links (`SocleUZO`, `SpeakingTrumpet`). Its watch interface
  does nothing.
* **BirdCtrl**: a flock of ten seagulls (scene object "Pescarus").
  * It appears when other units are near the player.
  * It follows the player's boat, circles it, or follows another unit, switching every 150 s.
  * The flight is a boids model: separation, alignment, the goal, unit avoidance, a minimum
    height.

## Guns and shells

* **AimCannon**: turns the gun controller (class 0x3657B05F) found in the object's parents to
  follow the object's view direction.
* **MoveCannon**: player control of a deck gun or flak gun.
  * Turn input changes a traverse rate that decays, scaled by `TravInert`.
  * The range input changes the range by `RangeStep` within [`MinRange`, `MaxRange`] (metres).
    The gun's ballistics give the elevation for that range.
  * `LookAtHorizon` keeps the sight level.
  * Message 0x790E9087 returns the current range.
* **ShellUserData** (user data): marks a gun position (`GunPos`: DeckGun, PortGun, StarbGun,
  MainFlak, MainFlak1, MainFlak2). Its configurator is the exported `ShellUserDataCfg`.
* **ShellCounter** (on shells): updates gunfire counters in the game root's statistics block.
  The meaning of those fields is not known.

## Sensors

* **SensorData** (render controller, class 0xDF28478D) holds a sensor's parameters. sh3.exe's
  detection code reads them; `docs/mechanics/sensors.md` describes that code.
  * `SensorType`: Visual, Radar, Sonar, Hydrophone, RadarWarning or RadioDF.
  * Ranges in metres: `PreciseRange`, `MaxRange`.
  * Detection heights and sensor working heights, in metres.
  * `Surface`: the standard detectable surface at maximum range, in square metres.
  * `RPMDetLevel`.
  * `SweepPeriod` (seconds), `SweepArc` (degrees), `ProbInsideArc`, `Revolving`, `SkipSweep`.
  * Bearing and elevation sector lists, in degrees.

  The controller also runs the sweep. The bearing advances by
  (total sector width / SweepPeriod) x dt and skips the gaps between sectors when `SkipSweep`
  is set. A `Revolving` sensor object turns with the sweep.
* **SensorStation**: removes its object (a crew station or equipment model) when the unit has no
  sensor of its `SensorType`.
* **RadarView**: draws the radar screen into the render-target texture
  `$$$Radar_screen_texture$$$`.
  * Properties: `Tga_file`, `Tex_dim`, `Border`, `RangeSteps`, and the `Ranges` list (Min and
    Step in metres), with an optional log scale (`LogFactor`).
  * The game feeds it contacts (distance and strength). It draws them as the echo profile with
    noise, next to range scales labelled in hundreds of metres.
* **UnitMark**: a marker picture (`Tga_file`, `XDim`/`YDim` in metres) drawn on the water above a
  unit while the unit is deeper than `Depth`. For the player's unit a key toggles it.

## Open points

* The meaning of several engine fields is not known; the source comments mark them. Examples:
  object flags at +0xB1, the generator fields, the statistics counters.
* `SensorStation` indexes the per-type sensor count with the raw type, while `CSensorData` uses
  the bit mask. This looks like a bug of the original.
* The key behind UnitMark's toggle is not identified.
