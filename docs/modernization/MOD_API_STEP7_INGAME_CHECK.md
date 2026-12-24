# Mod API step 7: the in-game check

Step 7 added control of AI units (`UnitHold`, `UnitWeaponsHold`, `UnitOrder`, `UnitRelease`, `GroupSetLeader`, kept in
the save), `SH3EV_SHELL_IMPACT`, `GetUnitDetails` and `GroupMember`, UI controls (`RegisterUiControl`, `SH3EV_UI`,
`SetUiControl`), props and per-unit data (MOD_API_STEP7_WORKPLAN.md). The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host, the test mods and the sample mods
  against a fake game: the controls and their owners, the save's blocks byte for byte, the restore at load;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, also `--teeth` and `--effects`) runs every
  hooked function of the x86 build in an emulator, without the host and with pass-through handlers, and requires
  the same result.

This check covers what only the game can show. Part A: a state dump with the new sample loaded but controlling
nothing is bit-identical to one without mods. Part B: the controls work on the game's ships and survive a save.
Part C: the UI control and the prop.

Do parts A and B on the x86 and the x64 build; part C on one of them. Results go into MOD_API_STEP7_WORKPLAN.md's
WP6 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  `<out>` now also holds `prize_sample.sh3mod.dll` and the folder `prize_sample\` (its `settings.ini`).
* **`communitypatches.ini`** with the state dump switches, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).

## Part A: the state dump with the sample loaded

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `prize_sample.sh3mod.dll` + `prize_sample\` (settings unchanged), no key pressed | `A3.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

Both must give 0 differences: a simulation mod that controls no unit leaves every ship running the game's own code.

## Part B: the controls on the game's ships

A3's folder, `StateDump=0`. A single mission or a patrol with AI ships within 8 km of the boat (a convoy is best:
escorts and merchants, a group).

1. **Stop.** Surfaced or at periscope depth, press **Ctrl+Shift+1**. The nearest AI ship stops (it loses way over a
   minute or two, the rudder amidships) and does not fire at you, even surfaced and close (its guns may finish the
   rounds already ordered). In `SH3Mods.log`: `stop XXXXXXXX: hold 0, weapons hold 0` and a line with its category,
   guns, group, tonnage, length and damage.
2. **Shells.** If another ship fires at you or at it: lines `shell from ... hit ...: damage A -> B` when a shell hits
   (B above A).
3. **Save and load.** Save with the ship stopped, quit to the menu, load the save. The ship is still stopped and
   still holds its fire; the log shows `save: 1 unit control(s) of 'prize_sample' restored` and
   `loaded: XXXXXXXX is our prize, controls 3`.
4. **Escort.** Press **Ctrl+Shift+2**: the ship gets under way at about 6 knots towards a point 3 km ahead of the
   boat (`escort ...: order 0, hold released 0`). Follow it (time compression is fine): near the point the order
   ends (`control of XXXXXXXX ended: flags 4, reason 1`) and the ship goes on as the game steers it.
5. **Lead.** With a ship of a group stopped (step 1 on a convoy's merchant or an escort), press **Ctrl+Shift+3**
   (`lead ...: 0`): the group re-forms on that ship (on the map the group's leader changes; the others take their
   stations around it). Save, quit to the menu, load: the group is still led by that ship (the host asks for it
   again at load when the game's save did not keep it); say what you see.
6. **Release.** Press **Ctrl+Shift+4** (`release ...: 0`): the ship sails and fights as before.
7. **Sinking.** Stop a ship, then sink it: `control of XXXXXXXX ended: flags ..., reason 2`.

Report what you saw per step and `SH3Mods.log`.

## Part C: the UI control and the prop

`StateDump=0`, the sample only.

* **Prop.** In `prize_sample\settings.ini` set `Prop=` to an object name of the game's library (an object of a file
  in `data\Library`, e.g. a piece of deck equipment). Stop a ship (Ctrl+Shift+1): the model appears on its deck
  amidships, 6 m up, and rolls with the ship. Save and load: the model is back on the ship. Release: it goes.
* **UI control.** Add a button of your own to a page of a copy of `data\Menu\menu_1024_768.ini` (an item with a new
  id, e.g. `0x5f000001`, copied from a button of the same page) and set `UiControl=0x5f000001` in the settings.
  Clicking the button stops the nearest ship and logs `UI control 5f000001: action 1`. Or register an id of a game
  button instead: the game still does what the button does, and the log shows the click.

Report: seen / not seen, with a screenshot of the prop, and `SH3Mods.log`.

## Part D: the audit fixes

* **Visibility under a weather provider.** `weather_sample` set to the storm: the watch officer's weather report
  and the weather meter (GWX's visibility readout) say the same fog. Before the fix the meter kept the mission's
  fog.
* **Weapons hold.** Stop a warship that is firing at the boat (Ctrl+Shift+1): it finishes the rounds in the air,
  then fires no more (it dropped its target). Release: it engages again.
* **A second stop.** Stop one ship, then another (Ctrl+Shift+1 twice near two ships): the first one sails on
  (`release ...: 0`), the second is held.
* **Prop after a load far away.** Stop a ship with a prop, sail until the ship is off the 3D scene (more than about
  15 km), save, load, come back: the prop is on the ship again when it appears (`the prop comes back when the
  ship is in the 3D scene` in the log after the load).
