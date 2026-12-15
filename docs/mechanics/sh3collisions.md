# Collisions and damage (SH3Collisions.act)

How Silent Hunter III decides what a hit, a collision or the sea pressure does to a ship, and how a
damaged ship floods, breaks, sinks and leaves debris. Everything here lives in the plug-in DLL
`SH3Collisions.act`. The game (`sh3.exe`) and other plug-ins (the hydrodynamics/rigid-body code,
the weapons) call into it through runtime classes and messages.

Source: `src/silenthunter_root/silenthunter3/src/SH3Collisions/`. Reverse-engineering notes:
`re/archive/docs/sh3collisions.md`. The image has no `__FILE__` strings, so every file name and most member
names are reconstructions. Where this text names a member, it uses the name in the source.

## Units

Two scales appear in the code, and this text keeps them apart:

* Values entered in metres in the editor or in `Data\Zones.cfg` are divided by 10 on load and
  multiplied by 10 on save. This applies to the AmmoDamageInfo radii, `Crash Depth`,
  `CargoExplosionRange`, StaticObject `SquareLength` and ColisionableObject `CrashDepth`. The
  collision code therefore works in units of 10 m. TerrainCollider's help text says "[0.1m]"
  instead, so treat the unit as uncertain.
* Contact points are multiplied by 10 again before they go to the rigid body (`ApplyImpulse`), so
  the hydrodynamics code works at the editor scale.

Time is in seconds (`dt` of `Action`). Damage is in hit points. A zone's damage level runs from 0
to 1, where 1 means destroyed.

## The pieces

| Runtime class (editor name) | Source | Attached to | Role |
|---|---|---|---|
| `SH3ColManager` | SH3ColManager.cpp | the game's scene root | The collision pass of every frame. Ray, terrain and explosion queries. The hit-listener registry. |
| `ColisionableObject` | ColisionableObject.cpp / .h | every ship or unit that can be hit | Hull hit points and armor, crash depth, breaking in two, sinking, network replication. |
| `SH3ZonesCtrl` | SH3ZonesCtrl.cpp / .h | a ship model and its parts | The damage zones (spheres and boxes) and their run-time damage states. |
| `SH3ZonesProps` | SH3ZonesProps.cpp | the world (one shared instance) | The zone types, compartments and global factors of `Data\Zones.cfg`. |
| `DamageEffects` | DamageEffects.cpp | a damaged object (created on demand) | Per-zone flooding, cargo explosions, damage effects, parts that break off or sink. |
| `AmmoDamageInfo` | AmmoDamageInfo.cpp / .h | an ammunition object | The damage a shot does: EF, AP and splash radii. |
| `Explossive` | Explossive.cpp | an object that explodes when hit | AmmoDamageInfo plus explosion and water-column effects. |
| `SH3CollisionEffects` | SH3CollisionEffects.cpp | the scene (created by SH3ColManager) | Collision and grounding damage, and the collision and dust effects. |
| `ShipDamageState` | ShipDamageState.cpp | the player's submarine | Answers the interior state machine: collided, hit level, compartment flooded or damaged. |
| `ObjectRemains` | ObjectRemains.cpp | a destructible part | Swaps a "remains" model in when the part is destroyed. |
| `Debris`, `SinkingEffects` | Debris.cpp, SinkingEffects.cpp | wreckage templates, ships | Floating wreckage along the waterline of a sinking ship. |
| `StaticObject` | StaticObject.cpp | large fixed scene objects | A horizontal cell grid over the object's parts for fast collision queries. |
| `TerrainCollider` | TerrainCollider.cpp | a small moving object | Keeps a sphere out of the terrain, the static objects and the ships. |
| `RestrictMovement` | RestrictMovement.cpp | a moving object | Keeps a sphere out of a named collision mesh. |
| `ScalableParticleEffect` | ScalableParticleEffect.cpp | a particle emitter | Blends the emitter's parameters by a 0..1 scale, optionally driven by another value. |

## Data\Zones.cfg (SH3ZonesProps)

The first SH3ZonesProps instance reads the file. All later instances share the same object
(`g_pZonesProps`). The file is an ini file:

* `[Zones List]`: `0=<type name>`, `1=...` and so on, until the first missing number. `Default=<index>`
  names the type used when a hit falls in no zone.
* `[<type name>]`, with the in-code default in brackets:
  * `Category`: one of the 14 submarine compartments (Engines Room, Propulsion, Keel, Fuel Bunkers,
    Fore/Aft Ammo Bunker, Command Room, Batteries, Compressor, Command Deck, Heavy Weapons, Radio,
    ASW Weapons, Light Weapons).
  * `Multiplier` (1): the damage multiplier for a shot that "finds" this zone.
  * `Flotability` (0): above 0, the zone can flood.
  * `FloodingTime` (60 s): stored as a rate, 1/FloodingTime per second.
  * `Critic Flotation` (25), `Exploding Time` (2.5).
  * `Armor Level` (-1, which means use the category or the ship's armor).
  * `HitPoints` (100): a zone takes damage / HitPoints per hit.
  * `Crash Depth` (metres, -1 = none).
  * `Destructible`, `Critical` and `Critical Chance`.
  * `CargoType`: None, Ammo, Fuel or Custom.
  * `Effect1..Effect99` = `<effect object>, <damage percent>`.
  * `Father`: the index of a parent zone type.
* `[Global Params]`:
  * `CargoExplosionRange` (metres, default 15).
  * `<cargo>Explosion`: the effect object, default `#Splinter_explosion`.
  * `<cargo>ForceMultiplyer`: Ammo 2, Fuel 1, Custom 1.
  * `Penetration Threshold` (0.2): the random spread of AP.
  * `Armor Level Factor` (4).
  * `Collision Factor` (10).

Effect objects are looked up by name in the scene's object library. The zones editor can write the
file back (message 7001).

## Damage zones (SH3ZonesCtrl)

A model's zones are spheres ("Spheres": Center, Radius) and boxes ("Boxes": Min, Max) in model
space. Each zone has a `Type` (an index into the Zones.cfg types), `ArmorLevel` (-1 means the
type's armor), `Collision` (spheres only: the sphere is also part of the ship's collision hull)
and `LinkTo` (an object the zone carries). Each zone gets a run-time `CZoneState`, which holds:

* `m_fLevel`: damage, 0..1.
* `m_fWater`: the leak size, 0..1.
* `m_fFlood`: the flooding, 0..1.
* queued damage and leaks with timers, for delayed explosion damage.
* links to touching zones of the parent objects (`LinkZones`): a destroyed zone also destroys the
  zones linked to it.

When the game (not the editor) loads the zones, zones with no type or with coordinates outside
+-1e6 are removed with a log entry, and a stopped `DamageEffects` controller is attached.

## How a shot does damage

1. The weapon code asks `SH3ColManager` for a ray hit (`RayCollide`), or the projectile explodes
   (`Explode`).
2. `ColisionableObject::ApplyDamage` finds the zone that contains the hit point. The zone type can
   change the shot: unless the shooter aims at exactly that zone type of that ship, the zone's
   `Multiplier` applies only if a roll against the type's chance succeeds and the shot penetrates
   (`Penetrates`). In that case EF and the splash radii are multiplied.
3. `AmmoDamageInfo::Randomize` rolls each shot: EF is uniform in [MinEF, MaxEF], and the AP factor
   is 1 +- `Penetration Threshold`.
4. Penetration: the shot penetrates when factor * AP >= the zone's armor. A zone's armor is its own
   `ArmorLevel`, else the type's, else the ship's armor (as a factor).
5. Damage at distance d (`GetDamage`):
   * full EF up to MinRadius,
   * nothing beyond MaxRadius,
   * EF / t^2 in between, where t runs linearly from 1 to 4, so EF/16 at MaxRadius,
   * then the armor test: in mode 0, EF must be >= 4 * armor; in mode 1, EF must be >= 4 * (armor -
     the randomized AP).
6. `HitDamage` subtracts the damage from the hull's remaining hit points (`m_fMaxHitPoints`, which
   holds the remaining hit points despite its name). A direct zone hit adds damage x
   (1/HitPoints) to that zone. A shot with a splash radius damages every zone in range
   (`ZoneDamage`) and queues the damage with a delay that grows with distance.
7. Breaking in two (`CanBreak`):
   * The ship needs two child objects named like the ship plus two characters (its halves).
   * The damage must be at least 10, the hit must be at or below the waterline, and it must land
     within 10% of the hull length of the break line.
   * The chance in percent is (1 - 10 * relative distance) * normalized damage.
   * The halves then replace the ship, get the children above them and an impulse each.
8. In multiplayer, the hit is posted as `CAmmoDamageMessage` with the random seed, and the other
   machines replay it exactly (`HandleMessage`).

The default damage for objects without their own info is EF 20-25, AP 100 and radii 0.025-0.1.

## Pressure, flooding and sinking

* **Crash depth** (`CrashDamage`, every frame). The usable depth shrinks with the remaining/full
  hit-point ratio. Zones start taking damage at 80% of their type's crash depth and the hull at 70%
  of `CrashDepth`. The damage grows linearly to `CrashSpeed` hit points per second at the limit.
  This damage counts as type 4 (pressure).
* **Flooding** (`CZoneState::Update`). A zone whose type has flotability floods at
  (1/FloodingTime) x leak per second while its lowest point is under water. A destroyed zone has
  a leak of 1. The buoyancy effect is computed by the hydrodynamics plug-in from these values.
* **Cargo explosions** (`DamageEffects::Explode`). A destroyed zone with Ammo or Fuel cargo
  explodes:
  * EF = 0.5 x zone volume x 1000 x the cargo multiplier, randomized between 60% and 140%;
  * AP 100;
  * splash radius = `CargoExplosionRange` x multiplier x sqrt(EF/100).

  The explosion goes through `SH3ColManager::Explode`, so it also damages nearby ships.
* **Destroyed parts**. When a critical zone, or a zone of a part with ObjectRemains, is destroyed,
  the part either breaks off or sinks in place:
  * Broken-off parts get floating physics, are thrown up by an impulse of 2500 to 5000 plus the hit
    direction (capped at 6000), raise splashes when they cross the surface, and fade out after 20
    to 30 s.
  * Parts that sink in place slide down by half their height and leave their remains model.
* **Ship sinking** (`ColisionableObject::Action`). When the hit points reach 0, the ship sinks
  (`Sink`): every zone is damaged from a random point of the bounding box. A `CShipDiedMessage`
  carries the seed. After 30 s of the sink timer, the ship is removed and its parts are handed to
  the scene.
* **Wreckage** (`SinkingEffects` and `Debris`). While a ship's deck line crosses the water, one
  piece of debris per unit of submerged deck length is cloned from the Debris library. Each piece
  rises, floats for 10 to 20 s, then sinks to 0.5 to 3 units under water and fades out in 1 s.

## Collisions and grounding (SH3ColManager::Action)

1. **Grounding.** Each moving ship whose bounding sphere touches the terrain tests its collision
   spheres against the terrain height field (200 m cells), and its bounding sphere against the
   static objects. The deepest contact pushes the ship out, and an impulse with restitution 0.4
   is applied.

   SH3CollisionEffects turns the lost kinetic energy into hull and zone damage:
   * damage = 10 x energy x mass value;
   * AP one above the ship's armor, so grounding always penetrates.

   Above an energy of 1e5, it also spawns underwater dust (a different effect for the player's
   ship).
2. **Ship against ship.** Pairs whose bounding spheres overlap are swept from the start-of-frame
   transforms. The impulse uses the lower of the two `Rebound` values (default 0.45), both bodies
   advance half a step, and each ship takes damage = (sum of both energy losses) x `Collision
   Factor` x its mass value. The `#Ship_Collision` effect is spawned at the contact. Effects
   re-trigger only after half their duration.

## The submarine's damage state (ShipDamageState)

The interior state machine queries it each frame for:

* `HasCollision`;
* `HitAbove(level)`: the strongest hit of the frame;
* `HasFloodIn(compartment)` and `HasDamageOn(compartment)`, where the compartment names are those
  of Zones.cfg;
* `SetHitPoints(threshold)`: true once when the hull drops below a new threshold.

`HasFlooding` always returns false while zones exist, because the original tests the wrong
condition.

## Network messages

These are MessageNet net types; see `SH3ColMessages.h`:

| Type | Name | Meaning |
|---|---|---|
| 0x4A | CDamageMessage | Zone damage and flooding (3 bytes per zone, every 5 s). |
| 0x4B | CDamageObjMessage | A part breaks off. |
| 0x4C | CDamageObjMessage2 | A part sinks in place. |
| 0x4D | CShipDiedMessage | Sink with this seed. |
| 0x4E | CObjectDestroyedMessage | Remove the ship. |
| 0x4F | CShipBrakeMessage | The ship breaks at a point. |
| 0x50 | CAmmoDamageMessage | Replay a hit. |
| 0x52 | CExplosionMessage | The cargo of zone n explodes. |
| 0x53 | CSaveDamageMessage | The damage state in a save game. |

## Open points

* The exact meaning of several ColisionableObject members (`m_n1C0`, `m_b1BD`, `m_b1C4`) and of the
  CZoneType fields at +0x14/+0x18 (they are read as the zone flood depth and the water limit).
* Who sets `m_nSinkFrames` (it is written outside this DLL).
* The rigid-body (hydro) controller belongs to another plug-in. Its mass and energy values are used
  here but defined there.
