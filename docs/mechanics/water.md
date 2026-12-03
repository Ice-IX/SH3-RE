# Water: FFT waves, sea surface rendering, foam, under-water view and the sun halo (sh3.exe)

How the sea surface of Silent Hunter III is generated and drawn, as implemented in the
reconstructed sh3.exe game library. The wave parameters that follow the wind are set by EnvSim.act
([envsim.md](envsim.md)).

Source: `src/silenthunter_root/silenthunter3/src/game/` (files below):

| File | Contents |
|------|----------|
| `Sea.h`, `Sea.cpp` | `CSeaWaves`: the statistical wave model (spectrum, animation, mesh output) |
| `SeaFFT.cpp` | the 64 x 64 FFT kernels (scalar and SSE) and their tables |
| `SeaFoam.cpp` | `CSeaFoam`: crest foam |
| `WaterObject.h/.cpp` | `CWaterObject`: the sea surface object (tiles, LOD, shaders, reflection, horizon), `CSkyController` |
| `SunHalo.h/.cpp` | `CSunHalo` (occlusion-queried sun glow) and the full-screen post effects |
| `scene.cpp` (`CGameSim::SetupSky`, `DrawMuseum`) | where the water parameters come from and how the passes are ordered |

Names of files, classes and members are reconstructions; *(uncertain)* marks interpretations.
Scene positions are in 10 m units (see [terrain.md](terrain.md)).

## Wave model (`CSeaWaves`)

The waves follow Tessendorf's FFT ocean model on a 64 x 64 grid.

**Spectrum (`Init`).** For each wave vector k = 2 pi (x, z), x, z in -32..32, with L = V^2 / g
(V = `m_windSpeed`, g = 9.8) and l = L * `m_smallWaves`:

    |h0(k)| = sqrt( A/2 * exp(-1/(kL)^2 - (kl)^2) * (k^ . w)^2 / k^4 )

(A = `m_amplitude`, w = `m_windDir`, k^ the unit vector), multiplied by two independent Gaussian
random numbers (Box-Muller) for the real and imaginary part. Wave vectors with |x| and |z| <=
`m_cutoff` are scaled by `max(|x|, |z|) * m_cutoffScale / m_cutoff` (with the default
`m_cutoffScale` = 0 the longest waves are removed). The angular frequency is
w(k) = sqrt(g k) * `m_dispersion`, rounded to a multiple of pi / 10 rad/s, so the whole
animation repeats exactly every `m_period` = 20 s.

**Animation (`Update(dt)`).** Time advances by `dt * m_timeScale` modulo 20 s. Per frame:
h(k, t) = h0(k) e^(iwt) + conj(h0(-k)) e^(-iwt), the slope i k h, and the horizontal displacement
from the choppiness-scaled wave vectors; three inverse 2D FFTs (`SeaFFT2D`: columns, then rows;
the radix-2 kernels leave results in bit-reversed order, read back through a table). The result is
written to the 65 x 65 vertex mesh of the water object: positions on [-1.5, 1.5] x [-1.5, 1.5]
(0.046875 per cell) plus the displacement, height in y (negated), normals from the slopes; the
normals' x and z are also packed into the 64 x 64 water bump map (`* 1275 + 127.55`). The patch is
periodic and is drawn repeatedly as tiles.

`InitSeaFFT` (a static initialiser) builds the twiddle and bit-reversal tables and switches to
the SSE kernels when `cpuid` reports SSE.

### Where the parameters come from

`CSeaWaves::SetDefaults` holds built-in defaults (`m_windSpeed` 10, `m_amplitude` 256,
`m_dispersion` 0.08, `m_choppiness` 0.01, wind direction (0.7, 0, 0.7), ...). When the scene is set
up, `CGameSim::SetupSky` finds the `Sky` object and, if it carries the environment data
(sub-object id {0, 0x2c913c15}, `SSkyEnvironment` in `scene_decls.h`), copies from it: the tile
scales, bump tiling, normal scale, the distance-drop constant, the two water colours, amplitude,
wind speed and direction, small-wave factor, dispersion, choppiness, specular exponents, cutoff,
bump-env parameters, the LOD factor and tile count of the water object, the fog distance, the
above- and under-water fog ranges and colours, and the under-water colour gradient. Without that
data it uses fixed fogs (above 0.7..1.0, colour 0xa0c0df00; under -0.004..0.014; distance 1000)
and `CWaterObject::SetDefaults`. So the look of an environment is data of the sky scene file, not
of a config file. `CSeaEnv` (Env.cpp) selects the colour-table files `Data/Env/EnvColorsNN.dat`
and `SkyColorsNN.dat` by the mission's sea type (see `scene.md`).

Important members (see `Sea.h`): `m_heightScale` (+0x10) is, despite its name, the x size factor
of a tile (tile width = 3 * it, scene units), `m_18` the z factor, `m_14` the vertical scale of the
wave heights.

## Drawing the sea (`CWaterObject`)

The water object is embedded in the scene (`CGameSim` +0x2a8); its geometry is the wave mesh with
5 LOD triangle lists over the same 65 x 65 vertices (quad steps 1, 2, 4, 8, 16).

`Render`:

* tiles are drawn on a grid around the camera: `m_334` tiles in each direction (default 4; only
  1 when the camera is under water);
* each tile's LOD value is roughly `max(1, |dy|) * projection / distance^3 * lodScale`
  (`lodScale = m_330 * tile x * tile z factors * 1080`, fast inverse-sqrt / reciprocal bit tricks);
  `RenderTile` picks the first level l = 1..5 with `l * lod > 1`; very close tiles are stretched by
  1.3 in x and z *(purpose uncertain)*. Tiles behind the camera are skipped;
* above water, the fog range while drawing the sea is `m_338 .. m_33c` times the far plane
  (`Reset` sets 0 .. 0.3);
* `SetupShaders` loads the constants: view-projection, fog, camera position, bump tiling and
  scroll, foam tiling and scroll, specular exponent (above / under water). The vertex program
  also lowers vertices by d^2 / (2 * `m_5c`) with horizontal distance d from the camera
  *(presumably the earth's curvature)* and computes projected reflection texture coordinates.
  The pixel shader (ps 1.1) blends the two water colours by the view angle and mixes in the
  bump-mapped reflection texture; the foam variant adds the foam textures. Under water the two
  colours swap.

**Reflection.** `RenderReflection` renders the scene into the 256 x 256 `WaterEnvironment`
texture with the main camera mirrored in the water plane (y negated; not mirrored when under
water). Only objects whose reflection controller (id 0x2f4496d7) agrees are drawn (scene message
1000). Terrain sectors carry such a controller (`WaterReflection`).

**Bump scrolling.** `Action` scrolls the bump map with the wind: per second
`windDir * windSpeed * m_6c / (bump tiling * tile size)` in x and z, wrapped to -1..1.

**Wave height query.** `GetHeight(x, z)` (virtual, used by other code for floating objects and
camera effects) wraps the position into one tile and returns the nearest vertex height times
`m_14`.

### Under water and the horizon line

`ComputeHorizon` runs before the frame is drawn. If the camera is more than 0.5 scene units
(5 m) from the mean surface, under-water is simply `y < 0`. Otherwise it compares the camera
height with the wave height at its position, then intersects the wave triangles of the 5 x 5
grid quads around the camera with the near plane, collecting the crossing segments in screen
space. If a crossing is visible, the camera is treated as under water and `DrawMuseum` (the
scene render, scene.cpp) draws two passes: the under-water pass with the under-water fog and a
colour gradient overlay (from `m_waterColor0/1` and `m_waterAlpha0/1` by the view's world
height), then `RenderHorizon` fills the depth buffer below the water line and the above-water
pass is drawn over the rest. The scene message 10 answers "camera under water" to other code.

### Foam (`CSeaFoam`)

Per vertex, the height times the local curvature (mean of the four height differences over
the horizontal distances) is compared with 1.5: above it foam builds up at
`0.8 * m_04 * dt` (ramped between `m_minSlope` and `m_maxSlope` times 1.5), below it foam fades by
`0.25 * dt`. The amount (clamped at 0) becomes the vertex alpha; the material's texture slots 2 /
3 get `data/Misc/Peak.tga` and the current frame of the 12-frame animation
`data/Misc/SeaFoam01..12.tga` at 9 frames per second. Below `m_minWind` (default 9) the foam is
off and the alphas are cleared. The foam colour has a day and a night value. *(The wind value
`m_wind` is set by code outside these files.)*

## Sun halo and post effects (`SunHalo.cpp`)

`CSunHalo` draws `data/misc/sunhalo.tga` as a camera-facing quad over the projected sun, rotated
with the sun's horizontal screen position, additive, coloured by the sun's material colour times
`m_intensity`. `Update` measures how much of the sun is visible: the 32 x 32 screen patch around
the sun is copied into `SunBackBuffer` and redrawn three times with alpha thresholds 0.4 / 0.2 /
0.1 inside an occlusion query; the visible pixel count / 3072 times the sun's alpha is the target,
and `m_intensity` moves 20 % of the way per update (fades out at 10 % per update when the sun is
off screen). Without occlusion-query support the intensity is the sun material's alpha.

**The "golf ball sun" (measured 2026-12-02, GWX's data, AMD RX 9070 XT).** With a correct count the halo is as
bright as `SunHaloColor` asks (0.32 at 23 degrees of sun height, 0.15 to 0.22 at 5 degrees): a small, faint glow.
The original game with AMD's own Direct3D 9 driver shows it 4 times as bright (4.1 to 4.2 in each colour, measured in
a screenshot with the sun at 4.8 degrees; at 22 degrees it is at its maximum). With DXVK the original shows the faint
one too. So the driver presumably counts 4 samples per pixel there; why is not known (no antialiasing was set, and
changing the exe's hash or version data made no difference). `[Display] SunHaloBrightness` multiplies the count:
4 gives the original's look on that card, 1 the data's.

The post effects render the frame into a 1024 x 1024 `GameRenderTarget` and draw it back as a
full-screen quad (`CGameSim::RenderPostEffect`), selected by `CGameSim` +0x900 with strength
+0x904; these are set by the CameraEffects camera behaviour (`camera/CameraBehavior/`):

| Effect | Implementation | `data\cfg\effects.cfg` keys (defaults) |
|--------|----------------|------------------------------------------|
| 1 water droplets | `data\misc\waterdroplets.tga` as a bump-env texture over the image, scrolling down | `[WaterDroplets] DifractionCoef` (0.03), `WaterSpeed` (3), `MaxBlurMipMap` (4) |
| 2 blur | mip-map LOD bias of the copy | `[BlurEffect] MaxBlurMipMap` (4) |
| 3 glare | blend with a blurred mip level | `[Glare] LOD0Factor` (0.7), `LOD1` (3), `LOD1Factor` (0.7) |

## Open points

* Several `CSeaWaves` members (`m_14`, `m_1c`, `m_2c`, `m_60`..`m_68`) are only known by how
  they are used; their names in the environment data are not known.
* The 1.3 stretch of close tiles and the meaning of `m_5c` are interpretations.
