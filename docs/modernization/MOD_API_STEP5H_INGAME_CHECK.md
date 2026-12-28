# Mod API step 5H: the in-game check

Step 5H (API 0.11) added the radio and time compression to the mod API (MOD_API_STEP5_WORKPLAN.md):

* the radio role `SH3OV_RADIO` (`Message`, `CanReceive`, `Step`, `ContactReport`), the radio message's source, the
  filters `SH3F_RADIO_MESSAGE` and `SH3F_PLAYER_REPORT`, the event `SH3EV_RADIO_MESSAGE`, the queries
  `GetRadioState` and `GetRadioLog`, `RadioMessage`'s `SH3RADIO_DEFERRED` and `ReportContact` (H1);
* the time compression role `SH3OV_TC_POLICY` (`Cause`, `Frame`), the filter `SH3F_TC_CAUSE` on each of the game's
  causes, `GetTimeCompression` and the event `SH3EV_TC_CHANGED` (H2).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  the roles' answers and refusals, the deferred messages, the event's cause, and the new sample `radio_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function of the radio and of the time compression causes in an emulator with and without a mod;
  with `--provider` a stub owns both roles and answers with the game's own values.

What has not been seen yet: the messages changed in the radio log of a running game, the time compression going on
past a far contact, the event's causes at the right moments, and the queries read from a real mission. Three hook
sites are not reached by the emulator's inputs at all (`Step` at the campaign's messages, `ContactReport` at the
units' timed reports, `SH3F_PLAYER_REPORT`): parts E and F see them.

This check uses one sample:

* `radio_sample` (simulation): **the BdU's traffic rewritten** (`SH3F_RADIO_MESSAGE`: the campaign's messages and
  the BdU's replies to the player's reports get `Decoded:` and a space before their text; a mission's own messages
  and the crew's do not), **far contacts keep time compression** (`SH3OV_TC_POLICY`'s `Cause`: a new contact more
  than 20 km from the boat does not stop time compression; nearer ones, land, the crew's reports and the rest do, as
  in the game). It counts the messages (`SH3EV_RADIO_MESSAGE`) and logs each drop of time compression with its cause
  (`SH3EV_TC_CHANGED`). **Ctrl+Shift+K** logs the radio's state, the radio log's last entry and the time
  compression. `radio_sample\settings.ini` holds the prefix and the range.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample with its effects off changes
  nothing.
* Part B: the BdU's traffic.
* Part C: far contacts and time compression.
* Part D: the events and the queries.
* Part E: the radio role and the other calls with a mod of your own (optional).
* Part F: the time compression role's `Frame` and the filter (optional).

Do parts A and C on the x86 and the x64 build, the others on one of them. Results go into
MOD_API_STEP5_WORKPLAN.md's H3 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `radio_sample.sh3mod.dll` and the folder `radio_sample\` (its `settings.ini`) next to `sh3.exe` when a part
  says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A career** with a patrol under way in the first weeks of the war (the campaign's radio traffic is dense then),
  or a save at sea where a convoy or a warship is reported soon.

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `radio_sample.sh3mod.dll` and `radio_sample\` with `Prefix=` (empty) and `FarContactKm=100000` | `A3.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

Both must give 0 differences: with no prefix and a range no contact reaches, the sample changes nothing, and the
hooks with a mod loaded (the role owned, every cause asked) leave the game as it was. Set `Prefix=Decoded:` and
`FarContactKm=20` again afterwards.

## Part B: the BdU's traffic

With `radio_sample` loaded, in a career patrol:

1. Run at time compression until the campaign sends a message (a news message, the BdU's orders). In the radio log
   (the radio page) its text begins with `Decoded: `; the time compression drops for it as in the game.
2. Send a contact report and a patrol report (the radioman's orders). About an hour later the BdU's replies are in
   the radio log, each beginning with `Decoded: `.
3. A single mission's own messages (a mission with message events) and the crew's reports have no prefix.
4. **Ctrl+Shift+K**: `this mission: N message(s) received, M rewritten, ...` with N at least M and M the messages of
   steps 1 and 2.

## Part C: far contacts and time compression

From the same save at sea, twice (as in step 3's checks: the start's random time differs between new patrols):

1. **Without** the sample: run at a high time compression (256 or more) until a ship is reported or sighted; note
   where the compression dropped, and how far the ship was (the map, or the watch officer's report).
2. **With** `radio_sample` (`FarContactKm=20`): the same. A contact more than 20 km away gives the line
   `far contact: '<name>' at <km> km, <cause> lifted` and the compression goes on; once the ship comes within 20 km
   (or a nearer one appears) it drops as in step 1, with
   `time compression <from> -> <to>: <cause>` naming the cause (`radio report`, `enemy detected`,
   `aircraft detected`).
3. Land in sight, a crew report and a hit still drop the compression with the sample (their lines name `land`,
   `real time`, `critical damage`, or `none seen` for the game's own per-frame causes and the player's keys).

## Part D: the events and the queries

With `radio_sample` loaded:

1. **Ctrl+Shift+K** at sea: `radio: receiving; contact reports C (A answered), patrol reports P (Q answered), L log
   entries`, with the counts of this mission's reports, then `radio log's last: <title>: <text>`, the last entry of
   the radio page, and `time compression: <asked> asked, <last> last frame, limit <limit> (maximum <max>)` (the
   maximum is the game's configured Maximum limit).
2. Dive deeper than 20 m (the game's limit for the radio) and press **Ctrl+Shift+K** again: `radio: nothing
   heard`.
3. At the mission's end the mods log has `mission end: ...` with the counts.

## Part E: the radio role and the other calls (optional)

They have no sample. With a mod of your own (a simulation mod):

* `SH3OV_RADIO`'s `Message` answering `deliver = 0` for `SH3RS_CAMPAIGN` keeps the campaign's messages out of the
  radio log, and the time compression does not drop for them; `dropTimeCompression = 0` with `deliver = 1` shows
  them and keeps the compression.
* `CanReceive` answering 1 lets the boat hear the radio deep down (the campaign's messages arrive submerged);
  answering 0 near the surface keeps them away until it answers 1.
* `Step` answering 0 at a time holds the campaign's due messages; they come at a later step if no more than 5
  minutes late, else not at all.
* `ContactReport` answering 0 keeps the units' timed contact reports (the mission's report chance) off the map.
* `SH3F_PLAYER_REPORT` answering 2 makes the BdU's answer to any patrol report "come home".
* `RadioMessage(0, 0, "test", SH3RADIO_DEFERRED)` sent deeper than 20 m arrives when the boat comes up to 20 m;
  `ReportContact(unit)` puts a unit within the report range on the map at once, one beyond it gives `-4`.

## Part F: the time compression role's Frame and the filter (optional)

* `SH3OV_TC_POLICY`'s `Frame` answering 64 with `f->mapOpen` keeps the compression at 64 or below while the map is
  shown; closed, the game's limit.
* `SH3F_TC_CAUSE` answering `c->maximum` for `SH3TCC_LAND_PROXIMITY` lets the compression go on near land; two mods
  answering 32 and 1024 for the same cause: 32 wins (the lower).
* `GetTimeCompression`'s `causes[]` are the game's configured limits, one per cause.
