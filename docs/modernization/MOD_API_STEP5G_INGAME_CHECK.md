# Mod API step 5G: the in-game check

Step 5G (API 0.10) added the crew and the career to the mod API (MOD_API_STEP5_WORKPLAN.md):

* the crew role `SH3OV_CREW` (`Tick`, `Efficiency`, `Casualties`, `Repair`, `Heal`), the crew events
  `SH3EV_CREW_TICK`, `SH3EV_CREW_CASUALTY`, `SH3EV_REPAIRED`, the crew queries and changes (`GetCrewMember`,
  `GetCrewCompartment`, `GetCrewItem`, `SetCrewState`, `SetCrewHealth`, `SetOxygen`, `MoveCrew`), the filters
  `SH3F_CREW_FATIGUE`, `SH3F_CREW_MORALE`, `SH3F_CREW_EFFICIENCY`, `SH3F_REPAIR_TIME` and the tunable
  `Crew.TickSeconds` (G1);
* the career role `SH3OV_CAREER` (`PatrolResult`, `CareerEnd`, `CareerAwards`, `PatrolOrders`, `CanTransfer`), the
  events `SH3EV_PATROL_START`, `SH3EV_PATROL_END`, `SH3EV_CAREER_SAVED`, the records (`GetCareerPatrol`,
  `GetSunkShip`, `GetDestroyedUnit`), the changes (`SetRenown`, `AwardMedal`, `SetPatrolGrid`, `SetFlotilla`) and the
  filters `SH3F_RENOWN`, `SH3F_PROMOTION`, `SH3F_MEDAL`, `SH3F_PATROL_ORDERS`, `SH3F_REFIT_TIME` (G2).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  each call's checks and refusals, the roles' validation, and the new sample `career_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function of the crew page and of the career in an emulator with and without a mod. With
  `--provider` a stub owns both roles and answers with the game's own values: the career's records and the calls
  that write its files stay as the game's (the "byte-identical on DEFAULT" check of the workplan).

What has not been seen yet: the filters working in a running game (a crew that tires at another rate, a patrol's
renown made of the changed values), the career's events at the right moments, and the records read back from a real
career.

This check uses one sample:

* `career_sample` (simulation): a **watch system** (`SH3F_CREW_FATIGUE`: with 4 watches, the default, a man at work
  tires 0.75 times as fast as in the game; with 2 watches 1.5 times; 3 is the game's; the rest in the quarters is the
  game's) and **renown by tonnage class** (`SH3F_RENOWN`: a ship of less than 2000 GRT gives half the game's renown,
  one of 10000 GRT or more 1.5 times; the patrol's bonuses are the game's). It logs the career's events.
  **Ctrl+Shift+J** logs the mission's counts, the last finished patrol's record and its first sunk ship.
  `career_sample\settings.ini` holds the numbers.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample with 3 watches changes nothing.
* Part B: the watch system.
* Part C: renown by tonnage class.
* Part D: the career's events and records.
* Part E: the roles, the other filters and the changes with a mod of your own (optional).

Do parts A and B on the x86 and the x64 build, the others on one of them. Results go into
MOD_API_STEP5_WORKPLAN.md's G3 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `career_sample.sh3mod.dll` and the folder `career_sample\` (its `settings.ini`) next to `sh3.exe` when a part
  says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A career** with a patrol under way or about to start, with **realistic crew fatigue** on in the realism settings
  (otherwise the game asks no fatigue at all).

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `career_sample.sh3mod.dll` and `career_sample\` with `Watches=3` in its `settings.ini` | `A3.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

Both must give 0 differences: with 3 watches the sample leaves the fatigue as it is, nothing is sunk, and the
hooks with a mod loaded leave the game as it was. Set `Watches=4` again afterwards.

## Part B: the watch system

1. Start (or load) a career patrol at sea **without** the sample. Note the time, and on the crew page the fatigue
   bars of three or four men on watch (the bridge watch, the diesel room) and of one man in the quarters.
2. Run at a time compression the crew page still follows (the game's watch tick is 600 game seconds; above the
   watch's own limit the game skips the fatigue) for 2 game hours. Note the same bars.
3. Load the same save **with** `career_sample` (`Watches=4`) and repeat the same 2 hours. The mods log says
   `settings: 4 watches; ...`. The men at work have about three quarters of the fatigue they gained in step 2; the
   man in the quarters rests as in step 2. **Ctrl+Shift+J**: `this mission: N fatigue change(s) by the watch system
   (4 watches), ...` with N above 0.
4. With `Watches=2` (and the game restarted) the men at work tire about 1.5 times as fast as in step 2, and reach
   the red sooner.

## Part C: renown by tonnage class

With `career_sample` loaded and the default settings, in a career patrol:

1. Sink a small ship (a coaster, a trawler: less than 2000 GRT) and a large one (10000 GRT or more) if you can, and
   any other. Then end the patrol in port.
2. As the patrol ends, the mods log has one line per weighed ship:
   `renown: '<name>' (<tonnage> GRT) <game's> -> <the sample's>` (half for the small one, 1.5 times for the large
   one). Ships between the classes have no line.
3. The patrol's renown on the game's results page is the sum of the changed values and the game's bonuses (compare
   with a run without the sample from the same save, if you have one: it differs by the changes in the lines).

## Part D: the career's events and records

With `career_sample` loaded:

1. Start a career patrol **from its base** (not from a save): `patrol P starts: area <the orders' grid>`, the grid
   the game's orders give. A patrol loaded from a save has no such line.
2. End the patrol in port: `patrol P ended: S ship(s), T GRT, renown R (career C)`, with the numbers of the game's
   results page (`, the career is over` if the game ends the career), then `career saved for patrol P+1`.
3. Start the next patrol and press **Ctrl+Shift+J**: `patrol P: area ..., S ship(s), T GRT, renown R` as in step 2,
   and, if it sank one, `patrol P's first ship: '<name>' (<class>), <tonnage> GRT`, the first ship of the patrol's
   page in the career's log.
4. Press **Ctrl+Shift+J** in a single mission: `patrol 1: no record (-3)` (no career).

## Part E: the roles, the other filters and the changes (optional)

They have no sample. With a mod of your own (a simulation mod):

* `SH3OV_CAREER`: a `PatrolResult` that adds 100 to `renown` shows 100 more on the results page and in the career;
  a `CareerAwards` that keeps a medal bit keeps the captain's medal after the patrol; a `CanTransfer` that answers 0
  refuses every transfer without the game's message box; a `PatrolOrders` that writes `AN45` sends the next patrol
  there.
* `SH3F_PATROL_ORDERS` answering 0 always gives the first of the flotilla's five areas; `SH3F_REFIT_TIME` with a
  factor of 2 doubles the days between the patrols (the next patrol's date); `SH3F_PROMOTION` and `SH3F_MEDAL`
  answering 0 give no promotions or crew medals.
* `SetPatrolGrid("AN45")` and `SetFlotilla(<another flotilla's id>)` called from `SH3EV_CAREER_SAVED` (between the
  patrols): the next patrol starts in AN45, or from the other flotilla's base with a new area; in a mission both give
  `-3`.
* The crew: a filter on `SH3F_REPAIR_TIME` with a factor of 0.5 halves the repair times the damage page shows and
  the repairs themselves; `SetCrewHealth` on a man shows on the crew page at the next tick; an `SH3OV_CREW` owner's
  `Tick` sees the 600 s tick (`Crew.TickSeconds` changes it).
