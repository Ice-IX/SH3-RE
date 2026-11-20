# Unit simulation (SH3Sim.act)

How ships, submarines, airplanes and coastal batteries move, float, take on water and are kept
in step between machines. All of this lives in the plug-in **SH3Sim.act** (a DLL loaded by
sh3.exe's engine); the game itself (sh3.exe) owns the scene, the damage model's values and the
player interface. Everything below is read from the reconstructed source; uncertain points are
marked *(unverified)*. Class and member names are mostly reconstruction names (FITTED); the
runtime class names (`unit_Ship`, `obj_Hydro`, ...) and the property names are the original ones.

Source: `src/silenthunter_root/silenthunter3/src/SH3Sim/` and the headers in `.../src/Sim/`.

| File | Contents |
|------|----------|
| `Sim/Sim.h`, `SH3Sim/Sim.cpp` | controller base classes, the simulation manager `_SimMan`, Sim.cfg, scene-graph helpers |
| `Sim/SimUnit.h`, `SH3Sim/SimUnit.cpp` | the rigid body `CSimUnitBase`, the boxed body `CSimUnit`, delayed impulses |
| `Sim/Hydro.h`, `SH3Sim/Hydro.cpp` | `obj_Hydro`, the floating body (buoyancy, drag, flooding) |
| `SH3Sim/Ship.cpp` | `unit_Ship`: engine, propellers, rudders |
| `SH3Sim/Submarine.cpp` | `unit_Submarine`: diesel/electric, fuel, battery, tanks, air, depth keeping |
| `SH3Sim/Airplane.cpp` | `unit_Airplane`: wings and autopilot |
| `SH3Sim/CostalDefense.cpp` | `unit_CostalDefense`, the static coastal battery |
| `Sim/SimAttached.h`, `SH3Sim/SimLabel.cpp` | `CSimAttached` (base of parts and weapons), `_SimLabel` |
| `Sim/Extensible.h`, `SH3Sim/Extensible.cpp` | periscopes, antennas, snorkel, conning tower, pendulum |
| `SH3Sim/Funnel.cpp` | `obj_Funnel`, funnel smoke |
| `Sim/Sensor.h`, `SH3Sim/Sensor.cpp` | `obj_Sensor`, a sensor's coverage (see the last section) |
| `SH3Sim/SimMessages.h/.cpp` | the 21 network messages |
| `Sim/SimUnitNet.h`, `SH3Sim/SimNet.cpp`, `SH3Sim/SimNetEx.cpp`, `Sim/SimSer.h` | network replication |

The weapons, ammunition and AI commanders (`wpn_*`, `amun_*`, `cmdr_*`) are in the same DLL but
are described separately; this page only touches them where the units interact with them.

## Units and conventions

* Simulation positions are **metres**; the render scene is at **1/10** scale (scene unit = 10 m),
  so the code converts with x10 / x0.1 everywhere.
* **y is up.** The sea surface is y = 0 plus the wave height.
* Time in **seconds**; velocities m/s; angles in radians inside the code (degrees in property
  files where the description says so).
* Unit conversions used: 1 knot = 0.51499933 m/s (and 1.94175 knots per m/s); 1 ton = 1016.047 kg
  (long ton); 1 nautical mile = 1853.9948 m; 1 hp = 746 W; rpm x 0.10471975 = rad/s;
  pressure = 1 + depth x 0.09677637 atm (10.33 m of sea water per atmosphere); g = 9.81 m/s^2.
* The world wraps: x spans 43,200 km and z 21,600 km around 0 (`CSimController::SimWrapPos`).
  Geodetic positions travel as doubles (`SSimPos`).
* The scene uses a **floating origin**: the world root is shifted with the camera, and units get
  `SIMMSG_MOVEBY` to move their stored positions back by the same amount.

## Controllers and the update loop

Every behaviour is a *controller* (`CSimController`, a render controller of the engine) attached
to an object of the game's scene (`CGameSim`, sh3.exe's scene root). The engine calls each
controller's `Action(dt)` every frame:

1. Until it has started, `Action` calls `Init()`. Return 0 = started; 1 = "cannot run here"
   (e.g. no game scene, no target, a part that finds no submarine): the controller deletes itself.
2. Once started, `Action` calls `Update(dt)` and then the engine's own render-controller step.

Controllers find each other through the scene graph: `CSimLinked::FindController` walks up from
an object to its ancestors and links to the first controller of a class (a weapon finds the unit it
is mounted on, a mast finds its submarine). The link is a `CSimLink` hooked into the target's
sub-object list, so when the target dies the linked controller is told (`SIMMSG_LINKDELETED`) and
by default deletes itself too.

Runtime classes are exported with `ExportClass(name, description, category, properties)`; the
property tree (`CCopyProp`, `CGroupProp`, ...) is what the editor and the object files fill in.

### The simulation manager `_SimMan`

One per scene. Each frame (`_SimMan::Update`) it:

* re-collects the scene's lights when the camera's light state changed and computes `m_fLight`,
  the mean luminance (0.3 R + 0.59 G + 0.11 B times intensity) of the ambient and parallel lights;
  `m_bDBC` flags the frame in which it crosses 0.21 (the AI's night threshold);
* copies two scene ranges from `CGameSim` into `m_fDB0` / `m_fDB4` (x10 to metres); `m_fDB4` is
  the fog range the sensor model uses (*the exact source in CGameSim is unverified*);
* samples the game's 65 x 65 sea grid: the vertical speed of every grid vertex (difference to the
  last frame / dt) and the sea state `m_fWaves` = mean absolute height x 10 x the sea's scale
  (sum / 422.5).

`_SimMan::WaveHeight(x, z, &v)` gives the sea surface at a world point: the grid is tiled with a
period of 30 m x the sea's scale factors, the height is scaled by Sim.cfg's
`Waves amplitude`; through `v` it returns the surface's vertical speed there, damped by
`1 / (1.85 (attenuation x v_in)^2 + 1)` (`Waves attenuation`). The floating bodies use both.

## Configuration: Data/Cfg/Sim.cfg

Read once when the DLL loads (`SSimCfgLoader`, Sim.cpp). Missing keys keep the defaults in the
table below.

| Section / key | Default | Stored as | Used by |
|---|---|---|---|
| `[Mech] Waves amplitude` | 1 | factor | WaveHeight |
| `[Mech] Waves attenuation` | 0.1 | factor | WaveHeight's vertical speed |
| `[AI Cannons]` / `[AI AA guns]` `Max fire range` | 4000 / 500 | m | AI gunners |
| ... `Max error angle` | 2 / 4 | degrees -> radians | AI gunners |
| ... `Max fire wait` | 10 / 6 | s | AI gunners |
| `[AI detection] Lost contact time` | 15 | minutes -> s (x60; also applied to the default: 900 s) | contact memory |
| `[Visual] [Radar] [Hydrophone] [Sonar]` `Detection time` | 1 (visual), else 0 | 1 / max(x, 0.001) | detection rate |
| ... `Lose time` | 0 | 1 / x (0 = off) | losing a contact |
| ... `Sensitivity` | 0.01 (visual) | clamped to (1e-6, 0.999999) | range fall-off |
| ... `Height factor`, `Fog factor`, `Light factor`, `Waves factor`, `Enemy surface factor`, `Noise factor` | see source | 1 / x (0 = term off) | detection terms |
| ... `Enemy speed factor`, `Speed factor` | 0 | 1.94175 / x (x in knots) | detection terms |

How the detection values are used: "Sensors in SH3Sim" below.

## The rigid body (`CSimUnitBase`, `CSimUnit`)

Every moving unit is a rigid body with position, rotation, linear momentum `p`, angular momentum
`L`, and per-frame accumulated force `F` and torque `T` (both in the body frame).

* `m_fMass` holds the **inverse** mass; `m_I` the inverse inertia per unit mass (diagonal, from a
  solid box: `12 / (b^2 + c^2)` about each axis, b and c the other two edge lengths of the
  geometry's bounding box).
* `AddForce(f, r)`: F += f, T += r x f. `ApplyImpulse(j, r)`: p += j, L += (R r) x j at once.
  `AddDelayedImpulse` queues an impulse for later (a small controller, `CSimImpulse`).
* `GetImpulseFactor(n, r)` / `vf27`: the effective mass along a contact normal for one body / two
  bodies (collision impulses).
* **Integrator** (`CSimUnitBase::Update`): sub-steps of at most 1/30 s (a remainder under 0.5 ms
  is dropped). Each sub-step: the unit adds its forces (`vf35(dt)`), then p += F dt, v = p / m,
  L += T dt, w = R I^-1 R^T L / m, x += v dt, R updated by w dt and re-orthonormalised; F and T are
  cleared. Afterwards the scene object gets the new pose (`ToTarget`; the object's origin is offset
  from the centre of mass by `m_vCenter`).
* `GetWetArea(dir, lo, hi)`: the box area seen along `dir` for the slice of heights lo..hi; each
  face area is weighted by `1 - |dir component|` (an approximation). Ships and submarines add their
  superstructure / conning tower and masts.
* `GetLight(dir)`: the light falling on the side `dir`: ambient lights fully, directional, point
  and spot lights weighted by `(1 - light_dir . dir) / 2`, point/spot lights only within range,
  spot lights only inside their cone.

## Floating units (`obj_Hydro`)

The base of ships, submarines, airplanes and the `amun_Bold` decoy.

Properties (`obj_Hydro` runtime class): debug toggles `params`, `GC`, `SD`; `mass` [tons; 0 =
the surfaced displacement]; `gc_height` [m above the keel; 0 = half the box height];
`fr_ratio` (gravity centre along the hull, 1 front .. 0 rear); `put_on_water`; and two groups
`Surfaced` / `Submerged` with `displacement` [tons], `draught` [m] and `drag` `LR`/`UD`/`FR`
(F = C v^2). Derived classes may hide some (unit_Ship deletes the `FR` drag entry: it is computed
from the engine).

**Init**: the length and beam come from the geometry's box, missing draughts from the object's
position or box height, displacements are converted to kg, the drag coefficients are multiplied by
the mass. The body gets 1 hydro point, or an even number (ships default 6) spread in pairs along
the hull at +-beam/4, each with a share of the displacement weighted by `fr_ratio`. Flooding
compartments are taken from the damage model's value source on the object (class 0x1D477B17) for
every gauge (class 0x346F3CD1 of the game) with a non-zero capacity *(roles of these engine classes
unverified)*. A unit starting at speed takes it from the game's record of the object (in knots).

**Forces per sub-step** (`obj_Hydro::vf35`):

* gravity: mass x 9.81, plus for each flooded part (submerged - surfaced displacement) x flood
  level x its share, added to the mass and applied at the part's position;
* per hydro point, immersion `h` = water height (WaveHeight) above the point's keel:
  * `h <= surfaced draught`: displacement = surfaced displacement x h / draught; drag blended from
    the air value (C x 0.00123, the air/water density ratio) to the surfaced C;
  * `h < point height`: displacement and drag blended from surfaced to submerged;
  * fully submerged: the submerged values;
  * drag per body axis `F = -(|v| + 1) C s v` with v the point's velocity relative to the moving
    water surface, clamped so that it cannot reverse the motion within one step;
  * buoyancy = displacement x share x 9.81 along world up, applied half-way up the immersed part;
* a point out of the water gets only air drag (C x 0.00123).

**Update**: after integrating, the game's record of the object receives the world position and the
heading in degrees. A master unit that sinks below 500 m is destroyed.

**Break-up** (`vf32`): the unit is replaced by several floating pieces (new `obj_Hydro` controllers
on the given objects), each with 4 hydro points, the displacement scaled by its share of the hull
length, carrying on with that share of the momentum *(presumably the break-up of a sinking ship)*.

## Ships (`unit_Ship`)

Properties: `Propulsion` - `Propellers` (visual objects), `max_speed` [kt], `max_force` [documented
as tons; used as a fraction of the weight, see below], `eng_power` [bhp], `eng_rpm`; `Rudders` -
`Objects`, `drag` (efficiency), `prop_fact` (propeller wash factor). Defaults: 2000 hp, 500 rpm,
10 kt, gravity centre 5 m, 6 hydro points.

* **Engine** (`SShip300::Init`): power to W, rpm to rad/s, speed to m/s, and the hull's front-rear
  drag coefficient `C = P / ((v + 1) v^2)` so that full power exactly balances the drag at
  `max_speed`.
* **Propeller order** (`vf41(order, prop)`, order -1..1, prop -1 = all not declutched): target
  shaft rate = `sign(v) rpm_max cbrt((|v| + 1) v^2 C / P)` with `v = order x max_speed` - the rate
  whose cubic power curve gives the drag power at that speed. Returns 2 if the engine is stopped.
* **Engine step** (`vf42`): damage `k = max(propeller damage, clamp((engine damage - 0.2) x 2))`
  scales the order by `1 - k`; the shaft rate follows the order with a first-order lag
  (`rate += (order - rate) dt`); power `P/n (rate/rpm_max)^3`; thrust = power x (1 - propeller part
  damage) / max(|forward speed|, 0.1 m/s), x -0.9 astern, capped at `max_force x mass x 9.81 / n`
  per propeller; a ship's propeller above the water gives no thrust. The shaft angle drives the
  visual propeller; the game's `@helix_bubbles` effect is attached under each propeller (not for
  airplanes).
* **Rudders** (a control surface, `SAirWing`): message 0 sets the order (radians, +-40 deg); the
  rudder turns at 10 deg/s. Its force along its normal = `(1 - damage) ((|vn| + 1) vn C + thrust x
  prop_fact x sin(angle))`, C x 0.00123 above water, limited so it cannot reverse the flow in one
  step; applied at the rudder's position.
* **Noise** (`vf39`): sum over propellers of `(rate/rpm_max)^3 x power`, divided by `n x 2,238,000 W`
  (the reference power `m_f33C`), + 1e-6. This is what the AI hydrophones hear.
* **Light** (`GetLight`): the base light plus an extra value on the unit that fades at 0.1 / s
  *(its source is outside these files)*.

## Submarines (`unit_Submarine`)

Properties: `Front_diveplane` / `Rear_diveplane` (objects, `drag`, `prop_fact`), `E_propulsion`
(`max_speed` submerged [kt], `eng_power` [shp], `eng_rpm`), `Ranges` (`Surfaced` / `Submerged`:
`miles` at `knots`), `Ballast` (`ManBT_flood_speed`). Defaults: surfaced 1144 t / 4.7 m draught,
submerged 1257 t / 6.4 m; electric 500 hp 296 rpm 7.3 kt; ranges 8500 nm at 10 kt surfaced, 80 nm
at 4 kt submerged; crush depth 180 m; compressed air 80 (volume) at 205 atm.

* **Energy stores**: fuel and battery are stored as energy (doubles): drag force at the given range
  speed x range in metres, so the `Ranges` settings come out of the physics. Fuel use is the diesel
  power used (at least 10% of the diesels' power per turning diesel shaft); a damaged fuel tank
  leaks: fuel above (1 - damage) of the capacity drains at 10% of the excess per second; the battery is
  drained by the electric motors and charged by diesels in charging mode; the usable battery
  capacity is reduced by two battery damage values.
* **Engines**: the diesels need air: the air intake (0..1, ramps at 1/8 per second) is open while
  the keel is shallower than the air depth (submerged draught + 1.5 m; with the snorkel fully
  raised, the snorkel head's height if that is more). When the intake closes, the boat switches to the electric motors after 5 s; when it
  opens fully it switches back. Per propeller the mode is diesel, diesel-and-charge, or charge only
  (the last undamaged diesel shaft charges, the one before it is declutched). Thrust astern x -0.6.
* **Tanks** (`SSub41C`: volume in kg of water, level 0..1, ordered level): main ballast, dive tank,
  two trim tanks. Venting floods at `(p - 1) / p x rate` (nothing at the surface, p = pressure);
  blowing uses compressed air at most down to the bottle pressure (and the diesels' exhaust can blow
  the main ballast near the surface); the pump moves water at `(1 - p / crush pressure) x (1 -
  pump damage) x rate` and fails below crush depth. The compressor refills the air while the intake
  is open.
* **Depth keeping** (`DepthCtl`, active when an ordered depth is set by message 2): the dive tank is
  ordered from the depth error and the vertical speed (fast dive: `0.5 + 0.5 clamp(e/20 + 0.97 v_y)`;
  normal: `clamp((e/12 + 0.194 v_y) 10 / max(depth, 10)) / (1 + 3.88 speed)`), the planes (+-30 deg,
  turning at 3 deg/s) from the error, the dive speed and the pitch; front and rear planes swap
  roles going astern. At periscope depth or above the main ballast is left as it is. The front
  planes fold (to 81 deg, at 10 deg/s) when surfaced with the planes at zero.
* **Alarms**: a controller on the boat gets message 4 or 5 when a hull end goes below the
  submerged draught while the ballast is flooded, and 6 on each engine switch *(their handling is in
  sh3.exe)*.
* **Masts** (`obj_Extensible`): attack / observation / sky periscope, radio and radar antenna,
  snorkel; each raises over `ext_time` seconds x 1 / (1 - damage) and counts in the boat's
  `GetWetArea` up to its current height. A destroyed mast drops and is hidden.
* **Realism**: `GameplaySettings` switch 0 off keeps the battery full, switch 1 off the compressed
  air, switch 3 off the fuel.
* **Noise**: the ship's propeller noise plus an extra term set from the hydrophone sensitivity
  (AIHumanSub.cpp) unless message 0x900FDE93 turned it off.

Controller messages: 1 diveplanes (p1 0 front / 1 rear, p2 float angle), 2 ordered depth (p1 float
depth in m, p2 fast dive), 3 impulse on hull part p1.

## Airplanes (`unit_Airplane`)

A `unit_Ship` with three wings (left, right, back) and air-density drag. Init derives the drag
coefficients from the engine force needed for a 5 deg climb at full speed, and the wings'
efficiency so that lift equals weight at that speed. The autopilot (message 2: target point and
speed; 0 = off) flies towards the point, keeps a minimum height (pulling up within 90% of it),
limits the turn when the point is behind, keeps at least 45% of full throttle, and drives rudder,
ailerons (the two front wings, 5 deg +- 2 deg) and elevator (back wing, +-10 deg) through
messages 0 and 1.

## Coastal batteries (`unit_CostalDefense`)

A static `CSimUnit` (no movement, no network side) with the game-record link and the armament
interface; presumably the unit its guns and AI commander attach to.

## Parts, damage and labels

* `CSimAttached` is the base of everything mounted on a unit: weapons, masts, funnels, sensors,
  the visual rudder/plane/propeller parts. It links to its host unit and reads its **damage value**
  (0 intact .. 1 destroyed) from the damage model's value source on its object; users scale their
  effect by `1 - damage`. When a bound part's object is deleted while the unit lives on, the part
  controller survives with damage 1.
* The unit's **armament interface** (query id 0xBEFC9973; `SSimArmament` in AICmdr.h) lists its
  guns, searchlights and four sensors.
* Engine damage, propeller damage, battery and fuel-tank damage, pump and compressor damage are
  game values bound in `Init` by gauge kind; the damage model that sets them is not in SH3Sim
  *(unverified where it lives)*.
* `obj_Funnel` attaches the smoke effect to the funnel top and drives it with the shaft's rpm ratio;
  removing the funnel lowers the emitter by the funnel height.
* `obj_Pendulum` swings a hanging object with the hull's acceleration (damped, stiffness from a
  random factor and the object's length).
* `_SimLabel` is editor user data (`label`, only value "Crue"); `SimSetVisibleIf` shows or hides
  the sub-trees carrying a given label.

## Network replication

Each simulated object has a **master** machine (`m_bMaster`); `SIMMSG_SETNET` creates or removes
an object's network side (`CSimNetCtl`, a controller and a MessageNet message at once). The master
posts state messages; other machines run the same physics and correct towards the master:

* Periodic messages have a long period (position 4-5 s, turrets 60 s) and a burst of short-period
  (0.25 s) resends when something changes noticeably: rudder > 3 deg, shaft rate > 60 deg/s,
  mass > 1% (flooding), ordered depth > 5 m, airplane speed > 5 kt / height > 5 m / target > 10 m,
  any change of turret angles, mast position or torpedo steering.
* On a position message (`sObjPosMsg`: geodetic position, angles, momentum, angular momentum) the
  copy takes the master's state, integrates it forward by the message's age (network clock), keeps
  the difference to its own state as a correction and blends it in at `min(dt, 1)` of the remainder
  per frame (about one second). Out-of-order messages are dropped by post time.
* One-shot messages: destruction (`sObjDestroyMsg`), weapon fire, bomb release, torpedo
  explosion (so every machine explodes the torpedo at the master's point).
* `SerializeState` writes the full state for a joining machine / save; `CSimManNet` also carries
  the flying shells and depth charges of the world in sized blocks.
* Wire format: big-endian dwords, doubles high word first (Sim/SimSer.h).

| Net type | Message | Content |
|---|---|---|
| 0x96C | sObjDestroyMsg | destroy (with detach flag) |
| 0x96D | sObjPosMsg | unit position/attitude/momenta |
| 0x96E | sHydroStatMsg | floating unit's mass |
| 0x96F | sShipCmdMsg | rudder order, shaft rates, declutch bits |
| 0x970 | sAirplaneCmdMsg | autopilot speed, height, target |
| 0x971 | sSubDepthMsg | ordered depth, main ballast / dive tank state |
| 0x972 | sTurretAnglesMsg | turret yaw/pitch |
| 0x973-0x97C | weapon messages | gun salvo, searchlight, DC rack, K-gun, hedgehog, tube open/fire/end, Bold, bomb |
| 0x97D / 0x97F | sTorpedoPosMsg / sTorpedoExplMsg | torpedo state / explosion point |
| 0x980 | sExtensiblePosMsg | mast position |
| 0x981 | sContactMsg | AI ship's current contact |

## Controller messages (sVirtual::Message ids)

| Id | Receiver | Meaning |
|---|---|---|
| 0x9B191BF3 `SIMMSG_QUERYKIND` | any | "are you / do you have class p1?" (returns the object) |
| 0xF2127783 `SIMMSG_SETNET` | any | p1 -> {master, create}: network side on/off |
| 0x3FD9A7C3 `SIMMSG_LINKDELETED` | linked controllers | the linked controller died |
| 0xF235 `SIMMSG_LIGHT` | `_SimMan` | a light of the scene (light collection) |
| 0x4A342CBD `SIMMSG_MOVEBY` | units | floating origin moved by p2 (scene units) |
| 0 | unit_Ship | rudder order (float radians) |
| 1, 2, 3 | unit_Submarine | planes, depth, part impulse |
| 1, 2 | unit_Airplane | wing angle, autopilot |

## Sensors in SH3Sim

This is the **AI's** detection of other units (an AI ship's lookouts and hydrophones finding the
player, for instance). The player's own sensor model is in sh3.exe: see [sensors.md](sensors.md).

**`obj_Sensor`** (Sensor.cpp) is only a coverage description mounted on a unit: `Type` (LOOKOUT,
RADAR, HYDROPHONE, SONAR), `MinRange`/`MaxRange` [m], `MinHeight`/`MaxHeight` [m: the height band
of the target that counts; a negative band means an underwater sensor], `MinBearing`/`MaxBearing`
[deg off the bow, both sides], `MinElevation`/`MaxElevation` [deg, measured from straight up as the
code compares the direction's vertical component], `MinSurface` [m^2 of target area],
`Sensitivity` [(0..1]; 0 = Sim.cfg's]. Init stores the angle limits as cosines and registers the
sensor in its unit's armament.

**Detection** (`cmdr_AIFight::Detect`, AIFight.cpp, run for each known or candidate enemy every
scan period). For each of the unit's sensors:

1. Gates: range, elevation and bearing within the limits; the target's visible area
   `A = GetWetArea(dir, MinHeight, MaxHeight) - MinSurface > 0`; the observer's hull top above the
   water (above-water sensors) or its keel below it (underwater sensors).
2. Base chance from range: `f = (d - MinRange) / (MaxRange - MinRange)`,
   `P = 1 / ((1/S - 1) f^2 + 1)` with S the sensitivity (P = 1 at MinRange, S at MaxRange).
3. Multiplied by each term whose Sim.cfg factor is non-zero (factors stored inverted):
   * height: `1 - 1 / (k^2 + 1)`, `k = (target top (or bottom) clamped to the band - band edge) x HF`;
   * fog (when the fog range `R_fog` < MaxRange): `max(1 - (1 - S) (d / R_fog) (1 - (R_fog/MaxRange)^2), 0)`
     (the factor's value itself only switches the term on);
   * light: `min(target GetLight x LF, 1)`;
   * waves: `1 / ((sea state x WF)^2 + 1)`;
   * enemy surface: `min(sqrt(A x ESF), 5)`;
   * enemy speed: `2 - 1 / ((v_target[kt] / x)^2 + 1)` (a moving target is up to twice as easy);
   * own speed: `1 / ((v_own[kt] / x)^2 + 1)`;
   * noise: `clamp(target noise (vf39) x NF, 0, 1)`.
4. `P = (min(P, 1) - S) / (1 - S)`; nothing if <= 0.
5. Rate `r = 1 / Detection time`, raised x200 (at least 50 / s) for a target this sensor already
   tracks (unless a random "lose" test with `Lose time` fires), x200 if another sensor tracks it,
   and up to x10 near the last known position (within 150 m, fading with the time since the
   contact was last seen). The sensor detects when an
   exponential random draw is below `scan interval x r x P` - a Poisson process with rate r x P
   *(SimRandExp is taken to be an exponential variate; unverified)*.
6. Lookouts lose the target when another floating unit stands between observer and target and is
   both wide and tall enough to hide it.

How the commanders scan, keep and share the resulting contacts is described in
[ai.md](ai.md#detection-cmdr_aifightdetect-vf30).

## Open points

* The engine classes 0x1D477B17 (value source) and 0x346F3CD1 (gauges), the controllers found by
  class 0x2FF3EF98, 0x37C60C06, 0x2F93727A, and the meaning of several unit fields are not decoded.
* Which CGameSim values feed `_SimMan`'s two ranges and the sea scale is read by offset only.
* Many submarine and ship members are named by offset; the descriptions above follow the code,
  not original names.
