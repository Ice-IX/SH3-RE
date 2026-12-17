# WP8 items 4, 5 and 7: the state dump, the save comparison and the ini dump

Stage 3a must behave as v2.0 (the VC7.1 build of branch SH3-Premodernization) within float tolerance
([STAGE3A_WORKPLAN.md](STAGE3A_WORKPLAN.md) section 6, items 4, 5 and 7). One way to check this: load the same save
in both builds, let the world run for a minute in exactly the same way, and compare what is in it afterwards. Both
builds have the same switch for that, `communitypatches.ini` `[Debug] StateDump`, off by default.

## What was built

* **The switch, in both builds.** The code is the same file in both: `Stability/StateDump.cpp` and five one-line
  hooks.
  * In 3a: branch SH3-Modernization.
  * In v2.0: one commit on SH3-Premodernization after the stage-2 tag (5249a30, on top of 3f4b860), reverted on
    that branch later (3c71e1a0): build v2.0 from 5249a30. Its dumps use the keys from before the renames below.
* **The keys** (all in `[Debug]`, read once at start by sh3.exe, StabSwitchValue's value rules: 1/0, on/off, yes/no):

  | key | default | what it does |
  |---|---|---|
  | `StateDump` | 0 | 1 = the ini dump at start and the state dump after each start of a single-player game (below) |
  | `StateDumpSeconds` | 60 | game seconds from the end of the load to the dump, 1..3600 |
  | `StateDumpPause` | 1 | 1 = the game is paused after the dump (as with the pause key), so a save made then holds the dumped state |

* **With `StateDump=0`** (or no key, or no file) every hook returns at once. No file is written, the clock, the
  input and the random generators are not touched.
* **With `StateDump=1`:**
  1. **At start**, `statedump_ini.txt` in the game folder (item 7). It holds the value the game uses for every
     key:
     * every community-patch option as the game uses it (after defaults, clamping and `[General] Enabled`);
     * `[Stability] Enabled`, and for each of the 144 switches its own value and whether the fix is on;
     * `[Display]` as the modernization parses it;
     * the `[Debug]` keys of this module;
     * every `key=value` of the file as it is (`raw.*`), which also covers keys other modules read, such as
       `MessageLog`.
  2. **When a single-player game enters the 3D world.** This is either a save loaded (mode 3) or a new mission or
     patrol started (mode 0), at `CPageGame::ResetAlpha`. From then on:
     * the random generators are re-seeded to a fixed value, both at the start of the load and at its end: Kernel's
       `Random32` and the shared C runtime's `rand`;
     * from the end of the load, every frame is 0.01 s long. This is the fixed clock of the sequence capture
       (`g_bRecord`, Main.cpp DoFrame), whatever the real frame rate;
     * the keyboard, the mouse buttons and the wheel are ignored. The Alt keys and mouse movement are not blocked:
       don't touch them;
     * after `StateDumpSeconds` of game time, `statedump_<n>.txt` is written in the game folder. `<n>` counts the
       runs since the game started: the first load is `statedump_1.txt`. Then the game is paused
       (`StateDumpPause=1`). Press the pause key to play on, now on the real clock and with input.

## What a dump contains

One value per line, in a stable order: `<key> <type> <value> [<hex bits>]`.

* Types:
  * `i` integer, `u` hex, `b` bool, `s` string;
  * `f` float and `d` double. These are printed `%.9g` / `%.17g` followed by their exact bits. The compare tool
    reads the bits, because MSVCR71 and the UCRT print some values differently: NaN, infinity, -0.0, ties.
* No pointer is printed (addresses differ between runs), only whether it is set.
* `meta.*` keys (compiler, time written, ...) are not compared.

| group | keys | from |
|---|---|---|
| run | `run.time`, `run.steps`, `run.frames` | game seconds, simulation steps and frames since the end of the load |
| environment | `env.time.*` (the game's date and time), `env.sim.*` (seconds and hours of the scene clock, the rain intensity `precipitation`, the colour fade countdown `fadeTime`), `env.tc`, `env.fog.*`, `env.sea.windSpeed` / `windDir[]` (the wind the sea uses) | CGameSim |
| | `env.mission.*`: fog, clouds, precipitation, wind heading / speed / random, weather interval, sea type | the mission's weather (CMission) |
| | `mission.*`: date, time, logic timer, the crew counts by health `crewFit` / `crewWounded` / `crewLost` (CountCrewGrades, sh3 0x440180, at +0x6c / +0x70 / +0x74; labelled `campaignDay` / `campaignMonth` / `campaignYear` until 2026-12-16, TEST_DECISIONS.md item 8), server flag | CMisUnitsConfig |
| | `env.envsim.*`: EnvSim.act's own time, date, sun / moon, fog / clouds / precipitation type, the current and target wind, season, position, generator timer | EnvSim's SEnvMgr, found in the scene by its class id |
| | `env.random.next` | the next value of Kernel's `Random32` (the generator is put back) |
| player's boat | `boat.pos.*` | the 3D object |
| | `boat.dial[0..63]`, `boat.dialExtra[0..11]` | CGuiDials' value table. 0 depth, 1 speed, 2 / 3 shaft rpm, 12 heading, 34 fuel fraction, 36..38 battery, 48..53 tube doors; extra 0..5 the tube states. The slots are listed in `Menu/Gui/Dials.cpp` |
| | `boat.sub.*`: pitch, speed, fuel and capacity, the two propellers' `engineMode[0..1]` (0 diesel, 1 diesel charging, 2 charging only), battery and capacity, the two battery damage values, the compressed air's `airPressure` | the Submarine object (unit_Submarine) |
| units | `unit.L<i>.*` (the mission's loose units) and `unit.G<g>.<k>.*` (member k of group g), in the engine's order | |
| | per unit: name, class, country, type, side, commander, player, flags, spawned, in3d, grouped, waypoints / current waypoint | the CUnit record |
| | per unit: `rec.x` / `rec.z` / `rec.y` (metres), `rec.heading`, `rec.speed` | the CUnit record |
| | when the unit is in the 3D world: `obj.name`, `pos.*` / `local.*` (scene units of 10 m), the world matrix `m00..m22`, `heading` (degrees, of the forward axis) | its 3D object |
| | `speed` and `speed.vertical`: scene units per second over the last second | measured from the positions one second before the end |
| | `hull.max` (the full hit points), `hull.value` (the remaining ones), `hull.damageType` (the last damage: 1 hit, 3 collision, 4 pressure) | the damage model's controller, class 0x3420f55b (ColisionableObject) |
| crew, career | `career.campaignMode`; `crew<i>.*` for every used crew record: name, index, compartment, renown, patrols, type, grade, morale, fatigue, health, wounded, experience, rank, qualifications, hit points | `g_crew` |

Not in it (open): torpedoes, shells, depth charges and aircraft in flight (they are not mission units); the AI
commanders' own state (orders, targets); the career totals (renown, tonnage) of CGameInfo; the C runtime's `rand`
state. EnvSim is found by a search of the scene for its class id: `env.envsim b 0` means it was not found there.

## What you need

* **Two game folders**, copies of the game, each with one complete build:
  * **v2.0:** the VC7.1 build of SH3-Premodernization with the switch, built here into
    `E:\SH3\build\wp8_dump_v20\`. On your desktop: `build.cmd` of that branch, as always (docs/BUILDING.md).
  * **3a:** the VS2022 build of SH3-Modernization, built here into `E:\SH3\build\wp8_dump_vs\` (`build_vs.cmd`).

  Use the complete set of images of each build, not a mix.
* **The same `communitypatches.ini` in both**, with:

  ```
  [Debug]
  StateDump=1
  StateDumpSeconds=60
  StateDumpPause=1
  ```

  The other keys must be the same in both files. Compare the two `statedump_ini.txt` first (see below).
> **Changed 2026-11-29 (STAGE3A_WORKPLAN.md decision 1, section 6.4): the VS2022 build does not load v2.0 saves**
> (a load re-runs the mission engine, which must decide bit for bit as the saving build did). Compare the two
> builds from a **new single mission or a new patrol**, started the same way in both (mode 0: the random generators
> are re-seeded). Item 5 (saves made from the dumped state, cross-loading) is dropped. A save made by 3a must load in
> 3a: check that once by hand. The save list below applies only to repeat runs within one build.

* **Saves.** Both builds read the same save folder (`Documents\SH3`, or with GWX's `UserFolderName=KC`,
  `Documents\KC`), so one save serves both. Don't save over the test saves while testing. In-mission saves:
  * your own saves;
  * one per campaign phase: 1939-40 surface patrol, a convoy attack with escorts in range in 1941-42, aircraft over
    the boat in 1943, a Type XXI or snorkel boat submerged in 1944-45;
  * a save near a harbour with shore batteries and ships in port (the AI-after-load fixes act there,
    docs/stability/AI_AFTER_LOAD.md);
  * a save with the boat submerged and one at periscope depth.

  A new single mission also works (mode 0, re-seeded the same way). Multiplayer and replays are not dumped.

## How to run it

For each save, and for each build:

1. Start the game, load the save, and don't touch anything: no keys, and don't move the mouse. Keep the game
   window in front.
2. The fixed clock runs the game at 100 frames per game second. At 50 frames per second on the screen, a minute of
   game time takes two minutes. When `statedump_1.txt` appears in the game folder and the game pauses, the run is
   done.
3. For the save comparison (item 5), save now, under a new name (e.g. `X_v20` / `X_3a`). Else quit to the desktop.
4. Rename the dump, e.g. to `<save>_v20.txt` / `<save>_3a.txt`. A second load in the same session writes
   `statedump_2.txt`, but quitting in between is cleaner: one game start per run.

**First check that one build repeats itself.** Run the same build twice on the same save. The two dumps must
compare with 0 differences and normally bit-equal:

```
python re\tools\statedump_compare.py X_3a_run1.txt X_3a_run2.txt
```

If they differ, something in the simulation does not repeat even in one build: a timer of the real clock, a
thread, a random generator that is not re-seeded. The comparison between the builds then means little: send
both dumps.

## Renamed keys

On 2026-12-17 (cleanup C12 phase 2) StateDump.cpp stopped reading the game objects through offset views and reads
the classes' members; the keys that were named after an offset or a placeholder follow the members since. The field,
the type and the place in the file are the same; only the key changed:

| key before | key since | member |
|---|---|---|
| `env.sim.m820` | `env.sim.precipitation` | CGameSim::m_precipitation (+0x820) |
| `env.sim.m848` | `env.sim.fadeTime` | CGameSim::m_fadeTime (+0x848) |
| `boat.sub.state390` | `boat.sub.engineMode[0]` | unit_Submarine::m_Motors.m_nMode[0] (+0x390) |
| `boat.sub.state394` | `boat.sub.engineMode[1]` | unit_Submarine::m_Motors.m_nMode[1] (+0x394) |
| `boat.sub.m480` | `boat.sub.airPressure` | unit_Submarine::m_Air.m_fPressure (+0x480) |
| `unit.<u>.hull.state` | `unit.<u>.hull.damageType` | ColisionableObject::m_nDamageType (+0x170) |

The map is `RENAMES` in `re\tools\statedump_rules.py`. `statedump_compare.py` reads every dump through it (it says
so: `A: <n> key(s) of an older build renamed`), so a dump of a build before the change (v2.0 included) compares with
one after it key by key; `src\tests\cleanup\v3_compare.py` compares the dumps through `statedump_compare.py`.
Checked by `src\tests\invariants\run_fields.py` (the sane fixture written with the old keys compares with no
difference, and differs without the map) and `re\tests\test_statedump.py`; `src\tests\cleanup\statedump_emu.py` ran
both builds' dump code on one synthetic world and found every value read from the same field. A later rename adds
its keys to the map.

## How to compare

```
python re\tools\statedump_compare.py <save>_v20.txt <save>_3a.txt
python re\tools\statedump_compare.py statedump_ini_v20.txt statedump_ini_3a.txt       (item 7: must be equal)
```

* Integers, flags and strings must be equal.
* Floats must be within the tolerance. The first matching rule wins:

  | keys | tolerance |
  |---|---|
  | positions in scene units (`*.pos.*`, `*.local.*`, `boat.pos.*`) | 0.001 absolute (= 0.01 m) |
  | `*.rec.x/z/y` (metres) | 0.01 absolute |
  | the measured speeds | 1e-4 relative or 0.001 absolute |
  | everything else | 1e-4 relative or 1e-6 absolute |

  `--tol "GLOB=REL,ABS"` adds a rule in front of these, e.g. `--tol "unit.*.heading=0,0.01"`.
* `--ignore GLOB` skips keys. It replaces the default `meta.*`, so give `--ignore "meta.*"` again.
* `--all` also lists the floats within tolerance whose bits differ.
* `--max N` limits the output.
* Exit code: 0 equal within tolerance, 1 a difference.

**Reading the result.**

* Only `near` floats (or nothing): the builds agree on this save.
* A `DIFF` in a discrete field means the two worlds went different ways: a unit spawned in one build only, a
  waypoint index, a crew value. Common causes are a branch on a float that came out the other way, or a random
  draw in a different order. Send both dumps and the save.
* Large position differences of every unit together mean the same thing, one level up.

**The `[Stability]` switches** (workplan item 4, last line): run the same saves with `[Stability] Enabled=0` and
`=1` in one build and compare the dumps the same way. Here differences are expected where a fix acts: they show
what the fixes change in the first minute.

## Item 5: the save bytes

The saves made in step 3 (`StateDumpPause=1`: both are made from the same dumped state) are compared file by
file:

```
python re\tools\savecmp.py "<save folder>\X_v20" "<save folder>\X_3a"     (two save folders, or two files)
```

* Text files (the crew file, the message lists, the `.cfg` files): compared line by line. A line that differs only
  in numbers within `--rel` (default 1e-6) is `near`. The expected case is a float printed with `%f` by the two C
  runtimes: `CIniFile::SetPrivateProfileFloat` in FileManager.dll does not yet use `Crt71FormatFixed`
  (STAGE3A_WORKPLAN.md section 5.5, CRT audits).
* Binary files (`.sav`, `.isf`, `.rsf`, `.psc`): the differing byte ranges. A range of at most 8 bytes that reads
  as two close float32 / float64 values is `float-near`; anything else is `DIFF`, with both byte strings.

How far the format is known (2026-11-29):

* The in-mission save set is `<name>.sav`, the recorded message log, which a load replays as a network client
  (docs/stability/AI_AFTER_LOAD.md).
* `<name>.isf` holds the instant-save messages of every ISaveLoad object (destination 2).
* Then `.rsf` / `.psc`, the mission copy `.msf` (single missions), and the text side files.
* The binary files are MessageNet streams. `savecmp.py` does not split them into messages, so a different length
  of one message shifts every later byte. Then only the first ranges mean anything.
* The per-type field layouts are in `re\tools\msglog_compare.py` (WP8 item 6, [WP8_MESSAGELOG.md](WP8_MESSAGELOG.md)).
  A decoder that walks a `.sav` / `.isf` message by message with those layouts is the next step.

**Cross-load.** Load `X_3a` in v2.0 and `X_v20` in 3a. Each must load. With `StateDump=1`, compare the dump of
each with the dump of the original save in the same build.

## Files

| file | what |
|---|---|
| `src\...\Stability\StateDump.cpp`, `StateDump.h` | the module (the game objects read through their classes' members; every read inside `__try`) |
| `SH3\Main.cpp` | `StateDumpStartup` after `CP_STARTUP`; `StateDumpFrame` on the `g_bRecord` line of DoFrame (the clock, the input) |
| `game\scene.cpp` | `StateDumpScene(this, done)` at the end of `CGameSim::Action` |
| `SH3\Pages\PageGame.cpp` | `StateDumpLoadBegin` / `StateDumpLoadEnd` in `CPageGame::ResetAlpha` |
| `dist\communitypatches.ini`, `docs\community-patches\communitypatches.ini.md` | the three keys |
| `re\tools\statedump_compare.py`, `re\tools\savecmp.py` | the comparisons |
| `re\tests\test_statedump.py` | StateDump.cpp's switch list = the code's `STAB_SWITCH`es, the ini keys and the schema, the hooks, both tools |

The hooks sit on existing lines, or on lines that were empty or in front of a `#line` directive, so no
`__LINE__` after them moves. The header is included by `.cpp` files only. The VC7.1 objects of Main, scene,
PageGame and the new TU change, which is expected: this is a new feature in both builds.
