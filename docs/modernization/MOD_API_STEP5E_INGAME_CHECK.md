# Mod API step 5E: the in-game check

Step 5E (API 0.8) added the AI ships' decisions, the AI actions and the damage (MOD_API_STEP5_WORKPLAN.md):

* the unit AI role `SH3OV_UNIT_AI` (`Think`, `Decide` at ten decision points) (E1);
* the AI actions (`UnitSetTarget`, `UnitOrders`, `GroupTask`, `UnitFireGuns`, `UnitFlyTo`, ...), `SH3EV_AI_STATE`,
  `SH3F_AI_ORDER`, `SH3F_UNIT_MAX_SPEED` and the AI's tunables (E2);
* `SH3F_DAMAGE`, `SH3F_COLLISION_DAMAGE`, `SH3EV_DAMAGE`, the damage role `SH3OV_DAMAGE` (`Hit`, `Sink`, `Flood`)
  and the zone functions `GetZone`, `SetZoneState`, `SinkUnit` (E3).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  every new filter, event, role call and API function, and the new sample `fleet_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function in an emulator with and without a mod. The emulator's random inputs seldom get past
  `ColisionableObject::HitDamage`'s early tests (1 input in 200) and never reach the collision effects
  (`SH3CollisionEffects::OnCollision` needs Zones.cfg's properties); this check is where they run.

What has not been seen yet: the hooks in a running game, an escort group that takes turns (`SH3AT_HUNT_WAIT`) because a
mod chose it, a damaged escort that stays in the fight, and the flooding that a mod speeds up or pumps out.

This check uses one sample:

* `fleet_sample` (simulation): an escort doctrine and progressive flooding. A formation's leader with a confirmed
  submarine contact sends a pair of escorts that take turns (one listens, one runs in) where the game would send
  them in together. A hunting group that is due keeps hunting once more. A damaged escort fights on until its
  flooding weight is 0.9 (the game: 0.8). Every ship's destroyed zones flood a further 1% a minute, and its damaged
  zones are pumped out at 1% a minute. **Ctrl+Shift+Z** logs its counts and the zones of the locked target.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample repeats itself.
* Part B: the escort doctrine.
* Part C: the flooding and the zones.
* Part D: the damage filters and event with a second mod (optional: needs a mod of your own, or the test mod).
* Part E: a save and its load.

Do parts A and C on the x86 and the x64 build, the others on one of them. Results go into
MOD_API_STEP5_WORKPLAN.md's E4 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `fleet_sample.sh3mod.dll` next to `sh3.exe` when a part says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A single mission with a convoy and two or more escorts near the start**, and a merchant or a warship you can
  torpedo.

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `fleet_sample.sh3mod.dll`, no key pressed | `A3.txt` |
| A4 | the same (a second time) | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A3.txt A4.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

The first two must give 0 differences: the build and the sample each repeat themselves (the sample decides from the
game's state only). The third must give 0 as well when no escort has a contact and no ship is damaged in the first
minute (the sample then changes nothing); note any difference and where.

## Part B: the escort doctrine

In the convoy mission, `fleet_sample` loaded.

1. The mods log says `claims: unit AI ok, damage ok`.
2. Let the convoy's escorts detect you (at periscope depth, within 2 km of the convoy, or fire at a merchant). Once a
   formation's leader has a confirmed contact, **Ctrl+Shift+Z** says `1 hunting pair(s)` or more.
3. Watch the escorts on the map (or the external camera): of the pair, one slows down and holds while the other runs
   in; after a run they change roles. Without the sample (a run from the same start) two or three escorts run in
   together.
4. Stay deep and quiet until the hunt times out. With the sample it goes on once more before the escorts give up:
   `hunt(s) extended` counts it.
5. Optional: damage an escort with a torpedo so that it floods but does not sink. Without the sample it stops and
   leaves the fight once its flooding is heavy; with it the escort keeps fighting longer (`escort(s) fought on`).

## Part C: the flooding and the zones

1. Torpedo a merchant so that it floods but does not sink at once. Lock it as the target (the periscope's lock key).
2. **Ctrl+Shift+Z**: `zones: target ...: N zone(s), M flooded, most zone K '<type>' (<compartment>) P%`. N is the
   ship's zone count (tens of zones), the type and compartment names are Zones.cfg's (for example `Engines Room`).
   Press it again after a minute: the most flooded zone's percentage grows.
3. The counts `flooding F faster, P pumped` grow while a damaged ship is in the scene (one count per zone and frame).
4. A ship with destroyed zones sinks somewhat sooner than without the sample; one with damaged zones only may not
   sink at all. Note the times from the same start with and without the sample if you can.
5. Lock a ship that has not been hit: `none flooded`. Lock a target out of the 3D scene, or with no lock:
   `none (-6)` or `no locked target`.

## Part D: the damage filters and event (optional)

`SH3F_DAMAGE`, `SH3F_COLLISION_DAMAGE` and `SH3EV_DAMAGE` have no sample. With a mod of your own that halves
`SH3F_DAMAGE` for `SH3DK_HIT`, a merchant takes about twice as many torpedoes; with one that triples
`SH3F_COLLISION_DAMAGE` for `SH3CK_GROUND`, a grounding hurts much more. A listener to `SH3EV_DAMAGE` sees each hit
with the hull's damage before and after.

## Part E: a save and its load

1. In the convoy mission with a damaged, flooding ship, save.
2. Load the save: the ship's zones hold the flooding they had (**Ctrl+Shift+Z** on it), and the flooding goes on.
   The sample's counts start again from 0 (they are not saved).
3. Exit to the menu: the log has the `mission end:` line with the counts.
