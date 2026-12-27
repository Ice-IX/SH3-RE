# Mod API step 5F: the in-game check

Step 5F (API 0.9) added the campaign's traffic to the mod API (MOD_API_STEP5_WORKPLAN.md):

* the campaign role `SH3OV_CAMPAIGN` (`Load`, `Init`, `Evolve`, `RandomSpawn`, `Materialize`) (F1);
* `SpawnGroup`, `RemoveGroup`, `SetRoute` (queued to the mission's next logic step, reported by
  `SH3EV_CAMPAIGN_ACTION`), `GetRandomGroup`, the filter `SH3F_SPAWN` and the tunables `Campaign.SpawnRange`,
  `Campaign.ReleaseRange`, `Campaign.RandomGroupRange`, `Campaign.DaysBefore`, `Campaign.DaysAfter` (F2).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  each call's checks, the queue, the event, the drop at a mission's end, the role's calls, and the new sample
  `campaign_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function of the mission engine and of the spawning in an emulator with and without a mod.

What has not been seen yet: a group built by a mod in a running career (its classes, names and formation, the
mission engine moving it, the game bringing it into the 3D world), a group turned or removed by a mod, a career save
that keeps such a group, and the ranges changed by the tunables.

This check uses one sample:

* `campaign_sample` (simulation): a convoy on a schedule kept in the career data. In a career patrol, 6 game hours
  after its first logic step and then every 72 game hours, it sends a British convoy (6 cargo ships, 2 destroyers;
  `campaign_sample\settings.ini`) from 38 km away on a route that passes 3 km from where the boat was and goes on
  38 km beyond. **Ctrl+Shift+V** logs the schedule and the mission's random groups, **Ctrl+Shift+B** turns the last
  convoy towards the boat, **Ctrl+Shift+N** removes it. Outside a career, and in multiplayer, it does nothing.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample changes nothing outside a career.
* Part B: the scheduled convoy.
* Part C: turning and removing it.
* Part D: a save, the patrol's end and the next patrol.
* Part E: the random groups and the spawn range.
* Part F: the role and `SH3F_SPAWN` with a mod of your own (optional).

Do parts A and B on the x86 and the x64 build, the others on one of them. Results go into
MOD_API_STEP5_WORKPLAN.md's F3 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `campaign_sample.sh3mod.dll` and the folder `campaign_sample\` (its `settings.ini`) next to `sh3.exe` when a
  part says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A career** you can start a patrol in (a new one is best: the schedule starts with it). The date should be one
  where the British roster has cargo ships and destroyers in service (any date of the stock roster). With a
  campaign mod whose roster differs, set `MerchantType`, `EscortType` or `Country` in the sample's settings.

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `campaign_sample.sh3mod.dll` and `campaign_sample\` | `A3.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

Both must give 0 differences: a single mission is no career, so the sample sends nothing (its log has the
`settings:` line and no `career:` line), and the hooks with a mod loaded leave the game as it was.

## Part B: the scheduled convoy

Start a **career patrol** with `campaign_sample` loaded.

1. The mods log says `settings: 6 merchant(s) of type 102 and 2 escort(s) of type 4 of British (side 1) every 72
   hours` and, at the patrol's start, `career: no schedule yet (...)`.
2. Leave port and run at time compression for 6 game hours or more. The log then says
   `convoy: 'Sample convoy 1' queued (ticket N): ... from 045 degrees`, at once
   `[host] group 'Sample convoy 1' (8 units, leader ...): spawned by 'campaign_sample' (SpawnGroup)` and
   `convoy 1: spawned, 8 unit(s), ...; the next in 72 hours`.
   If it says `convoy: refused (-1), ...`, the line before it in the mods log says which class or field the game
   refused (note it; a roster without the types: change the settings).
3. Stop where you are and drop to time compression 1 or a little more. The convoy comes from the north-east (045
   degrees, then 142, 239, ... for the next ones) at 7 knots and passes about 3 km from the point where you were when
   it was sent. Once it is within 34 km it is in the 3D world: the hydrophone hears it, then you see it.
4. Look at it: 6 merchants in columns, the 2 destroyers around them (the game's convoy formation), names from the
   roster (as the game's random convoys get them), and a steady course along the route.
5. **Ctrl+Shift+V**: `schedule: on; 1 convoy(s) in this career, the next due in ... minute(s)` (about 4320 less the
   time since it was sent), then up to 8 lines `random group i/N '...'`.
6. Let it pass: beyond 36 km it leaves the 3D world, and at its last waypoint (38 km on) the mission.

## Part C: turning and removing it

With the convoy of part B within a few tens of kilometres:

1. **Ctrl+Shift+B**: `turn: 0 (ticket N), D m to the boat`. Within 91 game seconds (the next logic step) the convoy
   turns towards the boat, merchants and escorts alike, and holds the new course.
2. **Ctrl+Shift+N**: `remove: 0 (ticket N)`, and at the next logic step
   `[host] unit ... (8 units): removed by 'campaign_sample' (RemoveGroup)`. The ships disappear from the 3D world (as
   when they go out of range); they are not sunk and no tonnage is counted.
3. **Ctrl+Shift+B** and **Ctrl+Shift+N** again: `turn: no convoy`, `remove: -5 (ticket 0)`.
4. Optional: sink one merchant of a later convoy, then turn the convoy: the others turn; sink the leader, then turn:
   the game gives the group a new leader or the call says `-5` (note which).

## Part D: a save, the patrol's end and the next patrol

1. With a convoy of the sample on the move (sent, not yet gone), save, and load the save. The convoy is still there
   (a career save keeps the mission's groups) and moves on along its route. The sample has forgotten which convoy was
   its last (**Ctrl+Shift+B**: `turn: no convoy`); its schedule is the career's and goes on.
2. End the patrol in port. The log has `mission end: C convoy(s) spawned, R refused; T in this career`. The career's
   folder now holds `Careers.sh3mods`.
3. Start the next patrol: `career: T convoy(s) so far, the next due in M minute(s)`. M can be negative (the time in
   port counted): then the next convoy comes at the first logic step at sea.

## Part E: the random groups and the spawn range

1. In a career patrol, **Ctrl+Shift+V**: the random groups of the campaign's layers (tens of them; the first 8 are
   logged) with their category, chance and interval. Compare one with its `RndGroup` in the campaign's `.mis` layers
   (`data\Campaigns\Campaign\Campaign_RND.mis`): the name, `SpawnChance`, `SpawnInterval`.
2. Quit, add to `communitypatches.ini`

   ```
   [ModTunables]
   Campaign.SpawnRange=15000
   ```

   and start the game again (`[ModTunables]` is read as the game starts), then a patrol. The mods log says
   `tunable Campaign.SpawnRange = 15000 ([ModTunables]; default 34000)`. A ship now comes into
   the 3D world only within 15 km: the sample's convoy is heard and seen much later than in part B. Remove the line
   afterwards.

## Part F: the role and the spawn filter (optional)

`SH3OV_CAMPAIGN` and `SH3F_SPAWN` have no sample. With a mod of your own:

* an owner whose `Load` asks for a window of 30 days before and after (`SH3CampaignLayers`) starts a career patrol
  with fewer of the layers' groups; one whose `RandomSpawn` returns 0 for every attempt has no random traffic at all
  (**Ctrl+Shift+V** with `campaign_sample`: `0 on the move` for each);
* an owner whose `Materialize` returns 0 for every unit keeps every ship out of the 3D world, so nothing is heard or
  seen;
* a filter on `SH3F_SPAWN` that gives 0 while `distance` is above 10000 keeps ships out of the 3D world until they
  are within 10 km.
