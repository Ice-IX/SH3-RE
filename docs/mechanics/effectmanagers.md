# Interior and object effects (EffectManagers.act)

`EffectManagers.act` holds the effect controllers of the submarine interior (the `$Gen*` effect
objects - particles, sounds, animated objects -, light effects and timers, driven by the interior
state machine and the boat's damage state) and two general helpers. It has no source file names;
the names below are reconstructions.

Source: `src/silenthunter_root/silenthunter3/src/EffectManagers/` - `EffectManagers.h` (shared
classes), `EffectLauncher.cpp`, `InteriorEffectsManager.cpp`, `InteriorActions.cpp`,
`InteriorSMProxy.cpp`, `LightEffect.cpp`, `TextureChanger.cpp`, `Timers.cpp`. Notes:
`re/archive/docs/effectmanagers.md`.

The interior is driven by a state machine (StateMachine.dll); this DLL registers state machine
actions (commands, type 1) and conditions (type 0) that the state machine scripts can use. The
actions find their controllers through the state machine's user data object.

## Controllers

| runtime class | id | role |
|---|---|---|
| EffectLauncher | 0x38B464A5 | after `Delay` seconds (default 15) clones `Object` below its target at `Position`, oriented along `Direction`; then deletes itself |
| InteriorEffectsManager | 0x38978F5F | owns the interior's `$Gen*` effect objects; start/stop by name, random plays by category, named timers |
| InteriorSMProxy | 0x14AF3495 | gives the damage conditions access to the player boat's damage state and the interior's LightEffect |
| LightEffect | 0x05AFFDE2 | plays sets of timed intensity steps on a light |
| TextureChanger | 0x714CA7A1 | render controller: offsets the texture coordinates of one texture channel while its object is drawn |

### EffectLauncher

Properties: `Delay` (s), `Direction`, `Position` (in the target's local space), `Object`. On the
first frame it records the target's local y. When the delay has run out: if the target has not
dropped by 0.2 units or more meanwhile, a clone of `Object` (with its hierarchy) is attached to the
target at `Position`, its axis built from `Direction`; in every case the launcher then removes
itself.

### InteriorEffectsManager

* On its first frame it walks the hierarchy below its target and collects up to **30** objects
  whose name starts with `$Gen` (case-insensitive), indexes them by name (names must be unique;
  duplicates are logged) and puts every effect into its stopped state.
* Playing an effect object (mode start / stop / init) acts on its whole hierarchy:
  * particle generators (Particles.act, base class 0xB056FA34): start = reset age and emission,
    stop = stop emitting (live particles finish), init = stop at once;
  * sound controllers (0xAB65A3D0): enabled on start, disabled otherwise (loop flag kept);
  * controllers of engine class 0x17 and TextureChangers: reset on start, stopped otherwise;
  * an object with a TextureChanger is re-parented under the root effect's parent when started.
* Properties: `Categories` (each: `Objects` list and `ToPlay`, default 1), `TotalToPlay` (default
  10). Random selection draws without repetition.
* Timers: a map name -> seconds left; every frame each running timer counts down by dt.

State machine actions (InteriorActions.cpp):

| action | type | arguments | effect |
|---|---|---|---|
| StartEffect | command | name | start the `$Gen` object of that name |
| StopEffect | command | name | stop it |
| PlayRandomEffects | command | category, count | start `count` random effects of the 1-based category (only objects that are referenced elsewhere too, refcount > 1) |
| StopEffects | command | - | stop every collected effect |
| StartTimer | command | name, seconds | start or restart a named timer (name and non-zero time required) |
| TimerElapsed | condition | name | true once the timer has reached 0; the timer is then removed |

### InteriorSMProxy and the damage conditions

The proxy runs once. If its owner is the player's submarine (class 0x775ABC28), it finds the
boat's controller 0x3420F55B and the damage state of the boat's unit (`ShipDamageState`, class
0x91CCD685, SH3Sim.act; created if missing). Both are kept in shared static pointers that are
cleared automatically when the controllers die. It also finds the interior's LightEffect, then
moves itself to the target's sub-object list.

Conditions (InteriorSMProxy.cpp; compartment names use `_` for spaces):

| condition | argument | true when |
|---|---|---|
| HitPointsLostGreaterThan | hp | the damage state's HitPointsLost(current hit points - hp) says so |
| HullIntegrity | percent | hull current / maximum <= percent / 100 |
| HasFlood / NoFlood | - | some compartment is (not) flooding |
| HasFloodIn | compartment | that compartment floods |
| NoFloodIn | compartment | the compartment has **no damage** - the original binary tests damage here, like NoDamageOn (both names map to one function) |
| HasDamageOn / NoDamageOn | compartment | the compartment is (not) damaged |
| OnCollision | - | the damage state reports a collision |
| OnHitGreaterThan | value | the damage state reports a hit stronger than value |

Command `PlayLightEffect [set]` plays the given 1-based set of the interior's LightEffect, or a
random set when no argument is given.

### LightEffect

Properties: `Categories` (sets), each a list of `Effects` steps `{Value, Time}`, and `SetToPlay`
(1-based, 0 = none). While a set plays, each step's `Value` is written as the light's intensity for
`Time` seconds (the help text calls it a multiplier, but it replaces the intensity); after the last
step the intensity saved at the start is restored. A new request is ignored while a set is
playing. It only works on lights (engine class 0xB); on another object it logs an error and
deletes itself.

### TextureChanger

Properties: `Channel` (texture stage), `OffsetX`, `OffsetY` (default 0.5 each). On its first
frame it moves itself to the object's render controller list; before the object is drawn it turns
on texture-coordinate generation on that channel with a translation by the offsets, and turns it off
again afterwards.

## Open points

* What engine class 0x17 and the submarine's controller 0x3420F55B are is not identified here.
* Which interior state machine files use these actions is not visible in this DLL.
