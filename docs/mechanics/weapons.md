# Weapons and ammunition (SH3Sim.act)

How torpedoes, guns, depth charges, bombs, decoys and searchlights work in the reconstructed
simulation library `SH3Sim.act`. Everything here is read from the reconstructed source; points
marked *(uncertain)* are inferences from how a value is used. Reverse-engineering details (addresses,
TU map, matching state) are in `re/archive/docs/sh3sim.md`. The player's TDC and targeting in sh3.exe are
in [contacts-targeting.md](contacts-targeting.md); damage is computed by SH3Collisions.act
([sh3collisions.md](sh3collisions.md)).

Source: `src/silenthunter_root/silenthunter3/src/` (files below):

| Area | Files |
|---|---|
| Ammunition base, depth charge, bomb | `Sim/Amun.h`, `SH3Sim/DepthCharge.cpp`, `SH3Sim/Bomb.cpp`, `SH3Sim/Bold.cpp` (also `CSimAmmo`) |
| Shells | `SH3Sim/Shell.cpp` |
| Torpedoes | `Sim/Torpedo.h`, `SH3Sim/Torpedo.cpp`, `SH3Sim/LuTorpedo.cpp`, `SH3Sim/FaTorpedo.cpp`, `SH3Sim/AcousticTorpedo.cpp` |
| Gun mounts and guns | `Sim/Turret.h`, `SH3Sim/Turret.cpp`, `SH3Sim/Cannon.cpp` |
| Anti-submarine weapons | `SH3Sim/DCRack.cpp`, `SH3Sim/KGun.cpp`, `SH3Sim/Hedgehog.cpp` |
| U-boat systems | `SH3Sim/SubTorpedoSys.cpp`, `SH3Sim/BoldsLauncher.cpp` |
| Searchlight | `SH3Sim/Searchlight.cpp` |

## General model

* Every weapon and round is a **controller** attached to a scene object. The designer data
  (the `.sim`/`.zon`-style object files of the game data) set the controller's *properties*; each
  class lists its properties in its `...Class` constructor (`ExportClass(...)` with `CCopyProp`,
  `CInstanceProp`, `CListProp` entries). The property names and their unit hints (`[m]`, `[m/s]`,
  `[kt]`, `[deg]`, `[min]`, `[t*m/s]`) are the ones the game itself uses.
* Firing a weapon clones a **prototype object** (a shell, depth charge or torpedo object named in
  the weapon's properties) and gives the copy its initial state.
* **Units.** The scene works in units of **10 m**; `Init` converts metre values with `x 0.1`, degrees
  to radians, minutes to seconds, and tonnes to kg (`x 1016.047`, the long ton). Gravity is
  `0.981` scene units/s^2. Knots convert to m/s with `x 0.515` (so `x 0.0515` to scene units/s).
  Positive height (`y`) is above the sea surface.
* Rounds are integrated in **sub-steps of at most 0.05 s** per frame. A round that ends (explodes,
  sinks past 300 m) before the frame's time is used up destroys itself.
* **Damage is not computed here.** A round asks the game's hit manager in sh3.exe
  (`CGameSim + 0x818`, `Trace` along its path and `Explode` at a point with a radius); the hit
  manager calls the round's `Hit` for each unit affected, and `Hit` only applies the physical push
  (impulses) and notifies the unit (`SIMMSG_AMMOHIT`).
* **Damage gating.** Weapons are attached parts (`CSimAttached`); `*m_pA4` is a value of the bound
  part, used everywhere as its damage level *(uncertain name)*: most mounts stop working at 0.6
  (racks at 0.5). `*m_pA8` is a crew factor (reload speed multiplier); the AI points it at its crew
  skill.
* Every live round takes one of 1024 global slots (`CSimController::s_ap44988`).
* **Multiplayer.** The master copy of a weapon sends a message for each shot/drop (gun 0x973,
  searchlight 0x974, DC rack 0x975, K-gun 0x976, hedgehog 0x977, tube door/fire/end 0x978-0x97A,
  decoy 0x97B, bomb drop 0x97C, torpedo explosion 0x97F); the clients replay it and advance the new
  round by the message's age.

## Torpedoes

Classes: `amun_Torpedo` (base, straight runner), `amun_LuTorpedo` (LUT pattern runner),
`amun_FaTorpedo` (FAT ladder runner), `amun_AcousticTorpedo`.

Types (property `type`): `T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I,
T_III_LUT_II, T_XI, T_VII` (indices 0..10). Loading a torpedo object registers it as the prototype
of its type (`g_apSimTorpedoes[type]`); the tube system clones these.

Properties: `depth` (m, clamped 1..25), `max_dive_angle` (deg, default 20), `Speeds` (list of
`speed` kt / `range` m pairs), `max_turn_angle` (deg, default 135; the copy uses 95 before May 1941
and 135 after, by the game date), `Detonating/impulse` (t*m/s) and the effects `splash`,
`dud_effect`, `water_explosion`, `under_explosion`, `above_explosion`. Fixed: turn radius 95 m.

**Run** (`amun_Torpedo::Update`):
* Above the water only gravity acts. In the water the sideways/vertical velocity is damped, the
  forward speed approaches the selected speed at 0.515 units/s^2, and a torpedo whose engine has
  stopped sinks towards 3 m/s.
* Depth keeping: pitch approaches `clamp(depth error, +-10 m) / 10 m * max_dive_angle` at 5 deg/s.
* After 10 m run the heading turns towards the gyro course at `speed / 95 m` rad/s. The gyro angle
  is clamped to +-`max_turn_angle` and is relative to the launch heading.
* Past the range of the speed setting: **dud** (engine stops, pistol removed, it sinks).
* Deeper than 300 m: destroyed.

**Pistol** (`STorpSteer`, built in the copy constructor from the type and date):

| Model | Types | Arming distance |
|---|---|---|
| 1 | T_I, T_I FAT, T_I LUT before July 1943; T_II | 250 m |
| 2 | T_III, T_III FAT, T_III LUT | 150 m |
| 3 | T_I family from July 1943 | 150 m |
| 4 | T_IV | 400 m |
| 5 | T_V | 300 m |
| 6 | T_XI, T_VII | 150 m |

* Before the arming distance, any hit is a dud (no detonation); hits on the launching boat are
  ignored for the first 10 m.
* **Contact hit**: the impact angle's cosine `c` (1 = square to the hull) is compared with four
  (threshold, dud probability) pairs in order; the first pair with `c <= threshold` gives the dud
  probability. For every model `c <= 0` is always a dud. Model 1: beyond ~69 deg from the normal
  always a dud, beyond ~40 deg 33%, else 1%. Models 2/3: same angles, 5% / 1%. Models 4-6: beyond
  ~85 deg 50%, else 1%.
  A dud spawns the dud effect, bounces off the hull (restitution 1.3, deflected along the surface)
  and, if the impact was hard, stops the engine.
* **Magnetic pistol** (`m_b24`, set for every model by the constructor): when no contact hit
  occurs, a trace of radius 0.2 units (2 m) at the torpedo's position gives a proximity signal
  (the absolute z component of the direction to the point found, if above 0.7) *(uncertain: the
  geometry of this trace)*; the torpedo detonates when the signal falls 0.05 below the strongest
  value seen, i.e. once it has passed its closest point to the hull.
* **Premature detonations**: a Poisson draw per sub-step with rate
  `waves * m_f2C * speed/range`; `m_f2C` is 0.5 (model 1), 0.15 (models 2/3), 0.05 (4-6).
* With gameplay switch 10 (`DudTorpedoes`, see [utils.md](utils.md#gameplay-realism-settings))
  off the dud and premature probabilities are a quarter.
* Detonation: explosion effects, then the hit manager's explosion with radius 15 m. The unit hit
  gets an upward impulse `impulse` at the hit point, the same again after 1 s, and a 5x downward
  one after 0.3 s.

**LUT** (`amun_LuTorpedo`): runs `straight_run` m (default 2500; 0 = never turn), then turns onto
the base course (`m_f128`, relative to the launch heading) and zig-zags in legs of `m_f12C` m
(default 800) at +-`m_f130` (default 90 deg) to the base course, turning with a 105 m radius. The
first leg counts half, so the pattern is centred on the base course.

**FAT** (`amun_FaTorpedo`): a LUT whose legs are always 90 deg to the base course, whose base course
is +-90 deg (left/right ladder), and whose leg length is snapped to the nearest `Ladder` entry
(default 800 m and 1600 m).

**Acoustic** (`amun_AcousticTorpedo`): only its settings are in the reconstructed code
(`straight_run` at least 400 m; two further values 700 / 0.1 / 0.2 whose roles are not identified).
It does not override the steering hook, so the homing logic is not located *(open point)*.

## U-boat torpedo system (`wpn_SubTorpedoSys`)

Properties: `auto_open`, `eject_time` (s, default 1.2, at least 0.5), `eject_effect`, `Tubes`
(per tube: `door`, `ext_door`, initial `torpedo`), `Rooms/Fore|Aft` (`Storage` list, `load_time`
min) and `External/Fore|Aft` (`Storage`, `xfer_time` min).

* Tubes are fore or aft by their position (z < 0: stern). Each room has internal storage; each
  side has an external (deck) reserve.
* Loading a tube takes `load_time`, transferring one external torpedo inside takes `xfer_time`; both
  are minutes, x6 when gameplay switch 11 (`RealisticReload`) is on. Progress
  runs at the room's crew factor (bound to sh3.exe's crew values for the player's boat), stops while
  the room's damage value is above 0.6 (transfers: 0.5) or the tube is blocked, and while the boat
  flag at `+0x4BC` is set *(meaning not identified)*. A transfer needs a free storage place.
* Automatic reload loads empty tubes from the last stored torpedo. Message `0x13403E63` switches an
  unlimited mode in which loading does not use up stored torpedoes.
* **Torpedo data computer** (`vf33`, `SimTdcSolve`, `SimTdcIntercept`): from target bearing, range,
  course and speed and the torpedo speed (default 15.45 m/s = 30 kt) it computes for each side the
  gyro angle and run time to the intercept point, refined twice for the 95 m turn circle and the
  launch delay.
* **Firing** (`vf32`): needs a loaded tube; opens the door if `auto_open`; with `aim` the TDC
  solution, speed and depth are copied into the torpedo; the tube's own gyro offset is added. The
  torpedo is pushed out over `eject_time` (at least 3 s between launches from one room), then
  released into the world with the boat's velocity and started; the door closes.
* Error codes returned to the caller: 1 no such tube, 2 loaded, 3 empty, 4 loading, 5 firing,
  6 door open, 7 door shut, 8 no torpedo stored, 9 flooded, 11 bad index, 12 no room, 13 being
  loaded.

## Guns (`obj_Turret`, `wpn_Cannon`, `amun_Shell`)

**Mount** (`obj_Turret`): `Train` (yaw) and `Barrel` (pitch) objects, `Traverse` min/max/speed,
`Elevation` min/max/speed (deg, deg/s), optional animation parts, and `Fire` sectors (traverse and
elevation arcs where shooting is allowed). The mount turns towards the ordered angles at its speeds,
the short way round unless a traverse limit is in between. It does not move while it is more than
2 m under water (a submerged deck gun) or damaged. Debug display: `show_restr`, `restr_dist`.

**Gun** (`wpn_Cannon`) properties: `type` (Cannon / AAGun), `shell_speed` (m/s, default 700),
`recoil_time`, `recoil_dist`, `clip_size`, `reload_time` (s per clip), `anm_reload`, `Range`
(`range` m reached at `angle` deg), `ammo_storage` (AP, HE, AA, SS = star shell: a shell prototype
and an amount each), `Fire` (`effect`, `trav_tolerance`, `elev_tolerance`, `barrel`, `Muzzles`).

* **Ballistics**: shells fly with gravity and a **linear air drag** `a = -k v - g`. Init solves `k`
  by bisection so that a shell fired at `Range/angle` with `shell_speed` comes down at
  `Range/range`. Without a `Range` the shell flies in vacuum (maximum range `v^2/g`).
  `vf33` gives the elevation for a target at a distance and height (vacuum: low parabola solution;
  drag: bisection to 0.01 deg); `vf34` the range at an elevation.
* **Aiming** (automatic mode): the target point is led by the target velocity times the flight
  time, minus the own unit's velocity.
* **Firing**: the AI orders salvos (`vf37`: ammo type, rounds, first delay, interval). A round
  leaves only when the gun bears inside a fire sector and within the traverse/elevation tolerance.
  A cannon firing AP/HE fires all muzzles together; AA guns and AA/star shells fire one muzzle per
  shot in turn. Muzzle velocity: `shell_speed` +-20 m/s plus the muzzle's own velocity. Tracers at
  most every 0.5 s. Clips reload in `reload_time` (scaled by the crew factor).
* **Shell** (`amun_Shell`): `trace`, `splash`, `explosion`, `Detonation/range` (m, default
  50 km) and `Detonation/effect`. The shell explodes on a traced hit (explosion effect on the hit
  object) or in the air once it has flown its fuse distance; the gun sets the fuse distance for AA
  fire (`SetTarget`). A shell entering the water splashes and dies 5 m down.

## Depth charges, K-guns, hedgehogs, bombs

**Depth charge** (`amun_DepthCharge`): `fall_speed` (m/s, default 3), `detonate_depth` (m, default
25), `depth_precision` (m, default 5: the set depth gets +-this random error; at least 2 m),
`explosion_range` (m, default 30), `explosion_impulse` (t*m/s, default 2000), effects `splash`,
`bubbles`, `water_explosion`, `under_explosion`, `above_explosion`.
In the air: ballistic. In the water: quadratic-plus-linear drag `v(|v|+1)` on velocity and tumble,
sinking at the fall speed. Explodes below the set depth or when its path hits something. The push
on a unit inside the range falls linearly from full at 0 to none at `explosion_range`, followed by
two delayed opposite impulses (-1.5x after 0.3-0.5 s, +1.5x after 0.6-0.8 s): the hull shakes.

**Rack** (`wpn_DCRack`): `Barrel`, `ammo_storage` (charge prototype, amount). `Drop(type, n, depth)`
rolls `n` charges off, one per cycle of the rack's animation; each leaves with the velocity and
spin of the animation's last keys plus the ship's motion, set to the ordered depth (at least 20 m).

**K-gun** (`wpn_KGun`): `Barrel`, `ammo_storage`, `ranges` (list, m), `reload_time` (s, default 15),
`fire_effect`. Picks the `ranges` entry nearest to the wanted distance and throws at 45 deg with
`v = sqrt(range * g)`.

**Hedgehog** (`wpn_Hedgehog`): `ammo_storage/bomb` (a depth charge prototype), `launches` (salvos),
`fire_effect`, `max_range` (default 172 m), `diameter` (default 61 m), `reload_time` (s, default
180). 24 bombs on 12 spigot pairs, aimed at points of a circle whose far edge is at `max_range`;
one launch speed for all (`sqrt((max_range + 1) g)`), each pair's elevation solved for its point.
The salvo is rippled over the difference in flight time between near and far edge, so the bombs
land together. The bombs keep aligned with their velocity.

**Bomb** (`amun_Bomb`): a depth charge carried in an airplane's bomb bay (the airplane above it in
the scene), released by the airplane AI after a delay; it then leaves with the airplane's velocity
and behaves like a depth charge.

## Decoy (Bold) and launcher

**Bold** (`amun_Bold`, an `obj_Hydro` floating object): `bubbles`, `life_time` (min, default 15),
`surface` (m2, default 300), `noise` (>= 0). While alive, active sonar sees its apparent `surface`
instead of its tiny real area (`GetWetArea`), and hydrophones hear its `noise` (`vf39`). It is a
sonar contact (a `CUnit` of type 200) with a minimal AI commander so the AI sensors treat it as a
unit. At the end of its life it is detached and its mass is raised by 10% *(uncertain: presumably
so it sinks)*.

**Launcher** (`wpn_BoldsLauncher`): `bolds_count` (default 10), `eject_speed` (m/s, default 5),
`eject_effect`. Each fire ejects one decoy along the ejector axis with the boat's velocity.

## Searchlight (`wpn_Searchlight`)

A turret with a `beam` object. The AI switches it on at night and points it at a contact position,
optionally sweeping around it; the beam is visible only while the light is on and inside its
sectors. Whether the light helps detection is not decided here (see `ai.md` and `sensors.md`).

## Open points

* The acoustic torpedo's homing is not located in the reconstructed code.
* The exact meaning of the bound values `*m_pA4` / `*m_pA8` (damage, crew factor) is inferred.
