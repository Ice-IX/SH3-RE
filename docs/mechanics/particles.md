# Particles (Particles.act)

Silent Hunter III draws smoke, spray, wakes, fire and similar effects with two render controllers of
the plugin `Particles.act` (no exports; it registers its runtime classes with the engine when it is
loaded). An effect is an object in a scene/model file that carries one of these controllers; the
controller's parameters come from its property tree (shown and saved by the engine's editor
tooling, loaded through `sRuntimeInstance::Load`).

Source: `src/silenthunter_root/silenthunter3/src/Particles/` -
`ParticleGenerator.h/.cpp` (base class and the CPU generator), `FastParticleGenerator.h/.cpp`
(the vertex-program generator). Reverse-engineering notes: `re/archive/docs/particles.md`.

## Classes

| runtime class | C++ class | how particles are simulated |
|---|---|---|
| (abstract, id 0xb056fa34) | `ParticleGeneratorBase` | shared generator state: run mode, life, global scales, wind, emission area, density modifier |
| "ParticleGenerator" (category 1001) | `ParticleGenerator` | on the CPU every frame; bitmap particles (camera-facing or oriented quads) and object particles (clones of a 3D object) |
| "FastParticleGenerator" (category 1001) | `FastParticleGenerator` | written once at creation into a point-sprite vertex buffer; motion, size and colour are computed by the `ParticlesProgram` vertex shader (vs 1.1) |

Other plugins recognise a generator by the base class id 0xb056fa34 (for example
EffectManagers.act's InteriorEffectsManager restarts or stops interior effects through it).

## The generator (both classes)

Properties (seconds, engine units, degrees):

* `RunMode` - `RUN_STOP` (emission stops when the generator's age reaches its `LifeTime`),
  `RUN_LOOP` (age restarts at 0), `RUN_INFINITY` (age stays at 1, keys at their end values).
* `LifeTime` - generator life in seconds. The generator's age `m_fAge` goes from 0 to 1 over it;
  the creation-rate keys (`Creation.OverLife`) are evaluated at this age.
* When the age is past 1 and no particle is alive, the generator object is removed from its parent
  (with `NoDeleteChildren`, its children are re-parented to the generator's parent first).
* `EmissionArea {Radius, SolidAngle}` - particles start on a disc of the given radius around the
  generator (uniform random angle; radius `r * Radius` with `r` uniform in 0..1) and their initial
  direction is tilted from `SpeedDirection` by `r * SolidAngle` degrees towards the outside. The
  emission axis is the generator's Y axis.
* `LocalWind`, `GlobalWind` - wind velocity (units/second) in generator space and in world space;
  both are combined each frame. Each particle description scales it by its `WindCoef`.
* `GlobalScale` group - `LifeScale`, `DensityScale`, `VelocityScale`, `WeightScale`, `SizeScale`,
  `SpinScale` (and an opacity scale) multiply every description's values.
* `IsDensityModifierActive` - when set, the emission rate is also multiplied by a density factor
  the owner object supplies: the base constructor sends the owner `Message(0xd, &m_fDensity)`; the
  property help calls it the game-menu density modifier (particle density option).
* `Transparent`, `DepthBias` - transparency sorting of the generator object.

Generator motion: each frame the generator's velocity is estimated from its displacement,
`v = (pos - lastPos) / dt`, and smoothed: `m_Velocity += (v - m_Velocity) * min(10 * dt, 1.5)`.
Particles inherit `InertiaCoef * m_Velocity`. New particles are created at positions interpolated
between the previous and current generator position, so fast generators leave even trails.

The owner can pause a generator: when the owner answers `Message(0xc)` with non-zero, the
generator does not update (ParticleGenerator keeps updating live particles but emits nothing).
The meaning of message 0xc on the owner side is not identified.

Messages the generator handles:

| message | effect |
|---|---|
| 1000 | returns the number of live (bitmap) particles |
| 1001 | ends the generator: age = 1, RunMode = RUN_STOP |
| 0x4a342cbd | p2 points to a vector; every world-space particle and the last position are shifted by minus that vector (presumably used when the world origin is moved; uncertain) |
| 0xb858fe17 | FastParticleGenerator only: ship-wake flag (p1 != 0); while set, the generator also pauses when its owner answers `Message(0xe)` |

## Particle descriptions

Each generator has a list of descriptions ("BitmapParticles", and for ParticleGenerator also
"ObjectParticles"). Common parameters:

* `MaxParticles` - pool size. ParticleGenerator sizes its pool on the first frame as
  `Life * Rate * DensityScale * LifeScale * max(Creation.OverLife.Scale) (* density) + 5`, capped by
  `MaxParticles` when that is positive. FastParticleGenerator uses `MaxParticles` (at least 1) as
  the size of its vertex ring.
* `Life {Life, Variation}` - particle life in seconds, `Life +- Variation` (uniform), times
  `LifeScale`.
* `Creation`: `Rate` particles per second, `Variation` 0..1 (random jitter of each interval, as a
  fraction of the current interval), `OverLife` keys scaling the rate over the generator's age.
* `Velocity` (units/second along `SpeedDirection`), `Weight` ("Kg" in the help text; integrated as
  a downward acceleration: `fall += Weight * OverLife * dt`, velocity y -= fall), `Spin` (degrees
  around `SpinAxis`), `Size` (width in units, `AspectRatio` = height/width), `Opacity` (0..1). Each
  has `Value`, `Variation` (uniform +-) and `OverLife` keys.
* `OverLife` keys are `{LifeTime 0..1, Scale}` pairs, linearly interpolated over the particle's
  life (6 keys in ParticleGenerator, 5 in FastParticleGenerator). If the first key's LifeTime is
  >= 1 the first Scale is used throughout. Before the first key the curve starts from scale 1.
* `Color` keys `{LifeTime, Color}` (FastParticleGenerator: plus an opacity per key).
* `Blending` - `BLEND_ALPHA`, `BLEND_ADD`, `BLEND_MULTIPLY`; with add/multiply the colour is
  premultiplied by the opacity.
* `GlobalColorScale` / `GlobalColorFactor` - mixing with the scene light: the ambient term is the
  sum of the camera's light colours of two light classes (0xd and 0xe; white when there are no
  lights), and the colour factor is `I = ((Factor + 1) * Light - 1) * Scale + 1`.
* `LocalMovement` - particles move in generator space (follow the generator) instead of world
  space.

ParticleGenerator only:

* `Alignement` - `LOOKATCAMERA` (screen-aligned quads with Z spin), `MOTIONALIGNED` (-Z along the
  velocity), `WORLDALIGNED` (-Z along `Direction`), `RANDOM` (random orientation at creation).
* `InitialRot` - initial rotation in degrees (not for LOOKATCAMERA).
* `RandomMotion`: every `RandomInterval {min,max}` seconds a random vector of size
  `Dispersion {min,max}` is added to the direction (`Renormalize`: renormalised afterwards).
* Bitmap sequences: `Frames` frames in an `XTiles x YTiles` texture, `FPS` (times LifeScale),
  `StartFrame`, `Forward`, `Run` = loop, reflect (ping-pong) or stop at the last frame.
* `RefPoint` - pivot of the quad in the bitmap, (0,0) = bottom left.
* Object particles: `Object` is cloned (whole hierarchy) for each particle and parented to the
  generator's sector object (the first ancestor of engine class 9, located on the first frame);
  the clone is removed at the end of its life.
* `Report` - on destruction, the peak number of particles used is written to the log
  (`Generator:<name>, Particle:<name>, MaxParticles:<n>`).

FastParticleGenerator only:

* `SphereRadius` - fixed bounding sphere (frustum culling), default 2.
* `MaxParticleSize` - largest on-screen point size in pixels (0: the engine default; never above
  256).
* `UseShipWakeColor` - the colour is the global ship-wake colour instead of the scene light. The
  colour is set through the runtime class: `FastParticleGeneratorClass::Message(0, colour)`.

## FastParticleGenerator details

* Per particle, only the start values are stored: position, colour/opacity, `(creation time,
  1/life, size, weight)` and the initial velocity vector, in the vertex and texture-coordinate
  arrays of the object's `sPointSpriteGeometry`. The ring of each description is
  `[m_nFirst, m_nLast)`; the oldest particle is dropped once `(time - created) / life >= 1`, so a
  particle is recycled only after every older one has expired.
* `BeforeRender` loads 44 shader constants: c0-c3 view projection, c4-c6 the generator transform
  (identity for world-space particles), c7 (fog scale, fog bias, generator time, size scale), c9-c18
  key times and inverse durations, c20-c30 key colours and sizes, c32-c39 velocity and weight key
  integrals, c42/c43 local and global wind times WindCoef. Velocity keys are integrated once and
  weight keys twice in closed form (the `d*d/2` and `w*w*w/6` terms), so motion is exact for
  piecewise-linear keys.
* The generator clock starts at a random 0..5000 s and is rebased when it passes 10000 s (all
  stored creation times are shifted) to keep float precision.

## Open points

* The owner messages 0xc and 0xe and the exact origin-shift use of 0x4a342cbd are inferred from
  the code paths only.
* The fields of the engine classes used here (`sObject` +0xa4, +0xa8, +0xae, +0xb1) are only
  partly named in Kernel.h.
