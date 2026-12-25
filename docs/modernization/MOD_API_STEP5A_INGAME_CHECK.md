# Mod API step 5A: the in-game check

Step 5A (API 0.4) added scoped override claims, `GetRandom`, round handles and `SH3EV_ROUND_LAUNCHED`, the career
(`GetCareer`) and career data, and the AI queries `GetAIContact` / `GetAIState` (MOD_API_STEP5_WORKPLAN.md). The
tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host, the test mods and the sample
  mods against a fake game: the claims by side, class and unit (overlaps refused, the owner cache after each claim
  and release), the random streams across a save and a fresh start, the rounds, the career data file (written at
  a patrol's end, read at the next, removed when empty or with the career, a damaged file kept aside);
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, also `--teeth` and `--effects`) runs every
  hooked function of the x86 build in an emulator, without the host and with pass-through handlers, and requires
  the same result.

The fake game cannot show the real values: the career's names, the rounds the game makes, what the AI holds. This
check does, with the new read-only sample `probe_sample`. Part A: a state dump with it loaded is bit-identical to
one without mods (its random stream is seeded without drawing the game's numbers). Part B: the career and its
data. Part C: the rounds. Part D: the AI. Part E: the random stream across a load.

Do part A on the x86 and the x64 build; parts B to E on one of them (part E's last step on both). Results go into
MOD_API_STEP5_WORKPLAN.md's A6 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  `<out>` now also holds `probe_sample.sh3mod.dll` (no settings file). For this check put only
  `probe_sample.sh3mod.dll` next to `sh3.exe`.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).

## Part A: the state dump with the sample loaded

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `probe_sample.sh3mod.dll`, no key pressed | `A3.txt` |
| A4 | `probe_sample.sh3mod.dll`, **Ctrl+Shift+5** pressed three or four times before the dump | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

All three must give 0 differences: seeding the mod's random stream and reading the AI change nothing in the game.

## Part B: the career and its data

`StateDump=0`. A career (a new one, or one of yours).

1. **Start a patrol.** `SH3Mods.log` shows:
   - `career: captain '...', U-.. (..., number .., type ..), flotilla .. '...', base .. '...', rank .., renown ..,
     patrol ..`. Compare with the game's career page: the captain's name, the boat's name and class, the flotilla's
     and the base's names (in the game's language), the rank (10 at the start, 11 to 13 as it rises), the renown,
     and the patrol's number (1 for the career's first patrol).
   - `career folder: ...\data\cfg\Careers\<captain>\`: the folder that holds the career's `Careers.cfg`.
   - `career data: N earlier mission start(s) in this career` (0 the first time).
2. **End the patrol** (back in base, end it as usual). `Careers.sh3mods` is now in the career folder.
3. **Start the next patrol.** The count is one higher, and the patrol number is one higher.
4. **Delete a test career** in the game's career menu (one you do not need): its `Careers.sh3mods` goes with its
   `Careers.cfg`.

Report what you saw per step, the log lines, and anything in the career line that does not match the game.

## Part C: the rounds

In a patrol or a single mission with escorts or aircraft.

* **Torpedo.** Fire one: `round N (#k): kind 5 from <the boat's unit> at <x> <z>, depth ...; GetRound 0: kind 5,
  owner <the same unit>`. A spread of several torpedoes gives one line each.
* **Depth charges, bombs, hedgehogs.** When escorts attack (or aircraft bomb): one line per charge, bomb or
  hedgehog bomb, with the attacker as the owner and the kind of the weapon: 1 a depth charge rack, 2 a K-gun, 3 a
  hedgehog, 6 a bomb.
* **Mission end:** `mission end: N round(s) launched`.

Report: seen / not seen per weapon, a few lines of each.

## Part D: the AI

Near AI ships, best a convoy with escorts. Press **Ctrl+Shift+5**: the nearest AI ship within 8 km that is in the
3D scene.

* `probe XXXXXXXX at D m: <kind>, skill .., N contact(s), hostile .. s, N attacker(s), target ...`: the kind fits
  the ship (escort, merchant, warship); the distance fits the map.
* `order .. (.. queued), group kind .., .. s left, damage .., flooding .., evading .., .. gun(s), .. depth charge(s),
  .. hedgehog salvo(s)`.
* `contact i: XXXXXXXX (us), flags .., level .., unseen .. s, rates ..., at .. m, .. m/s`: one line per contact
  (the first eight).

Try it at three moments and report what changes:

1. **Unseen**, submerged and quiet, far from the escorts: the escort has no contact on the boat, or a lost one.
2. **Detected**: once an escort turns towards you (heard, or seen at periscope depth): a contact marked `(us)` with
   the hydrophone (04), sonar (08) or lookout (01) bit, the level 2 or 3; the target is the boat; the order and the
   group change (a hunt group forms: `group kind`, `leader`).
3. **Attacked**: after its runs the depth charge count is lower. A ship you torpedoed shows flooding above 0.

## Part E: the random stream across a load

1. In a patrol, note the `mission start (mode ..): random stream 1: ...` line, then save.
2. Load that save: `mission start (mode 7): random stream 1: A B C` and `save loaded: random stream 1 goes on: D`.
3. Load the same save again: the same `A B C` and `D` (the stream comes from the save).
4. If you have both builds: load the same save in the other build: again the same numbers.

Report the lines.
