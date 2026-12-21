# Mod API step 1: the in-game check

The ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host, the two sample mods and a
crashing mod against a fake game. This check covers what only the game can show. Part A: a state dump with and
without mods must be bit-identical (MOD_API_STEP1_WORKPLAN.md section 1, "Determinism"). Part B: the game side of
WP4 to WP6 (drawing, sounds, keys, options, saves, the message boxes), which has not run in the game yet.

Do both parts on the x86 and the x64 build. Results go into MOD_API_STEP1_WORKPLAN.md's WP7 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build). Mods exist only in this build; in the VC7.1 build the hooks are empty.
* **The sample mods of the same machine type:**

  ```
  python -I src\mods\samples\build_samples.py <out>            for the x86 game
  python -I src\mods\samples\build_samples.py <out> --x64      for the x64 game
  ```

  `<out>` holds `hud_sample.sh3mod.dll`, `sim_sample.sh3mod.dll` and the folder `hud_sample\`. Copy them next to
  `sh3.exe` when a step says so, and remove them when it says so.
* **`communitypatches.ini`** with the state dump switches (docs/modernization/WP8_STATEDUMP.md):

  ```
  [Debug]
  StateDump=1
  StateDumpSeconds=60
  StateDumpPause=1
  ```

After every game start, `SH3Mods.log` in the game folder says what the host did. Without mod files it has only a
few lines, or none at all.

## Part A: the state dump with and without mods

Use a **new single mission**, started the same way in every run (same mission, same options). Mode 0 re-seeds the
random generators, so every run starts from the same state. For each run: start the game, start the mission, and
don't touch anything (no keys, no mouse) until `statedump_1.txt` appears and the game pauses. Then quit to the
desktop and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `hud_sample.sh3mod.dll` + `hud_sample\` | `A3.txt` |
| A4 | both samples | `A4.txt` |

Compare:

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

Each comparison must give 0 differences, and the files should be byte-equal (`fc /b A1.txt A3.txt`). If A1 and A2
already differ, the mission does not repeat even without mods, and the other comparisons mean little: send all
four dumps. In A3 and A4 the HUD panel is on the screen during the run. That is expected: drawing is not
simulation.

## Part B: the game side

Copy both samples next to `sh3.exe`. Set `StateDump=0` (or remove the `[Debug]` lines). Start a career patrol or a
single mission.

1. **Startup.** No message box at startup. `SH3Mods.log` lists both mods, `hud_sample` as presentation only and
   `sim_sample` as affecting the simulation. Then comes the conflict report, with nothing refused.
2. **The panel (drawing).** At the top left of the HUD there is a dark half-transparent box with a light line
   along its top. In it are the date and time with the time compression, the boat's name, heading, speed and grid
   square, the number of units and contacts, the target line, the camera height, and the last command. At its
   bottom right is "Ctrl+Shift+H" in grey, and at the right a compass ring with a red north mark and a red needle
   pointing to the boat's heading. Check:
   * the text is readable and in the panel; the colours are cream text on a dark box (not blue or swapped);
   * the panel stays in place and scales when you change the interface size or resolution in the options;
   * the values change as they should: heading and speed while you steer, the time compression when you change
     it, "last command" when you press a game key;
   * the target line shows bearing and range when you lock a target in the periscope or UZO, and "none" otherwise.
3. **Keys.**
   * Ctrl+Shift+H hides and shows the panel.
   * Ctrl+Shift+P plays a short ping and puts "Sample HUD: ping!" in the message log, said by the watch officer.
   * Ctrl+Shift+R gives a radio message "Position report" with the grid square, plus a line in
     `hud_sample\hud_sample.log`.
   * Ctrl+Shift+C switches to the periscope. That needs the command name "Periscope camera" in the language's
     command list; the log line `periscope command <id>: <result>` shows what happened. With a non-English
     command list, nothing happening is expected.
   * The keys do nothing while you type in a text field, e.g. a save name.
   * Rebinding works: add `[ModKeys]` `hud_sample.ping=Ctrl+Shift+F9` to `communitypatches.ini`, restart, and the
     ping is on Ctrl+Shift+F9.
4. **Sound volume.** The ping follows the game's master and effects volumes: turn the effects volume down in the
   options and the ping gets quieter.
5. **Options.** In `hud_sample\settings.ini`, set `MusicVolume=20` and `MaxCompression=128` and restart. At the
   mission start the music volume option shows 20 (it is not written to the game's ini: after the game it is back
   to yours), and the time compression does not go above 128.
6. **Save and load.**
   * Hide the panel (Ctrl+Shift+H) and save in the mission. Next to the save's `.sav` there is now a
     `<name>.sh3mods` file.
   * Load that save: the panel stays hidden. `SH3Mods.log` has the `sim_sample` line `save '<name>' loaded
     (flags 0)`, with its step count carried on from the save.
   * Remove `sim_sample.sh3mod.dll`, start the game, and load the same save. One message box says the save was made
     with a different set of simulation mods, and the game goes on after OK. `SH3Mods.log` lists the difference.
   * Delete the save in the game's load menu: the `.sh3mods` file goes with it.
7. **The startup message box.** Copy `hud_sample.sh3mod.dll` to `hud_copy.sh3mod.dll` (the copy loads first and
   gets the keys) and start the game. Before the game window appears, a Windows message box lists the key
   collisions of `hud_sample`. After OK the game starts normally. Remove the copy afterwards.
8. **Shutdown.** Quit the game. `SH3Mods.log` has `hud_sample`'s "the game is closing" and "shut down" near its end, and
   no CRASH line.

Report: for each step, done / what differed. For the panel, a screenshot. For Part A, the four dumps, if anything
differed.
