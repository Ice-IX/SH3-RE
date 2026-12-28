# The mod API self-test (selftest_sample)

`selftest_sample` checks, while you play, that what the game hands to mods keeps the promises of `sh3mod.h`. Each
check counts its passes and failures, and the tally is kept over the game's runs. You play; the mod does the judging
and writes a summary. It is a presentation mod and changes nothing: every filter it registers passes the game's
value through.

It does not replace the in-game checks of the steps. It takes over their "is this value right, does this event come
at the right moment" questions. What it cannot see stays with you (see the end).

## Install

Build the samples (`python -I src\mods\samples\build_samples.py <out>`, `--x64` for the x64 game) and copy
`selftest_sample.sh3mod.dll` and the folder `selftest_sample\` next to `sh3.exe`. It runs with any other mods. With
simulation mods loaded, what it sees is what those mods made of the game. That is fine to check, but report which
mods were loaded.

## Use

Play normally: a career patrol, a single mission, a loaded save. Every situation you meet adds to the tally.

* **Ctrl+Shift+T** shows the summary on the screen for 15 seconds and writes it into `SH3Mods.log`, for example:

  ```
  [selftest_sample] summary: 71 checks: 52 passed, 1 FAILED, 18 not seen yet (this run: 18342 evaluations, 2 failure(s))
  [selftest_sample]   FAILED ev.music (2 of 40): a music change follows the last and is GetSituation's music; first: ...
  [selftest_sample]   not seen yet: ev.torpedo ev.casualty ...
  ```

* Each mission's end and the game's close write the summary too.
* The first three failures of a check go into `SH3Mods.log` as `FAIL <check>: <what was seen>`. All failures (up to
  2000 a run) go into `selftest_sample\selftest_sample.log`.
* **passed**: the check ran and never failed. **FAILED**: it failed at least once, in any run. **not seen yet**: its
  situation never came up.
* The tally is `selftest_sample\selftest_tally.txt`. Delete it, and `selftest_sample\selftest_saves.txt`, to start
  over (after a fix, say).

## Part A: it changes nothing

Do the state dump of MOD_API_INGAME_CHECK.md part A once with only `selftest_sample` loaded. The dump must be
bit-identical to one without mods. The mod listens to every event and registers the presentation filters, so this
also shows that their hooks change nothing while a mod only watches.

## What to play for each check

The sweeps (every 2 seconds of a mission; the crew and zones every 10) need only a mission: `time`, `units.*`,
`contacts`, `camera`, `optics`, `tc`, `situation`, `event.view`, `radio`, `crew.*`, `zones`. The scene's checks
(`environment`, `moon.light`, `sea.patch`, `sea.height`) need the 3D view on screen for a few seconds.

| Situation | Checks it feeds |
|---|---|
| start a career patrol from base; end it in base | `mission.*`, `career`, `career.data`, `ev.patrol` (start, end, the career's save) |
| save, then load that save | `save.order`, `save.names`, `save.data`, `save.random` |
| change views: bridge, periscope, UZO, map, crew page | `ev.view`, `ev.view.optics`, `f.camera`, `f.lens`, `f.sun` |
| raise and lower a periscope, run the snorkel | `ev.mast` |
| time compression up and down; a contact that drops it | `ev.tc`, `tc` |
| listen to the music change (a contact, an attack, deep) | `ev.music`, `situation` |
| a torpedo hit or a sinking with the event camera on | `ev.camera`, `event.view`, `ev.torpedo` |
| radio traffic, a contact or patrol report sent | `ev.radio`, `radio`, `f.report` |
| fire torpedoes, the deck gun, flak | `ev.weapon`, `ev.round`, `ev.impact`, `ev.explosion` |
| a depth charge attack, damage, flooding, repairs | `ev.damage`, `ev.ai`, `ev.casualty`, `ev.repaired`, `zones` |
| a convoy, an escort group | `ev.group`, `units.groups`, `ev.ai`, `f.sonar` |
| aircraft attacking | `ev.airstrike` |
| night, rain, a storm with lightning | `f.stars`, `f.precip`, `f.cloud.light`, `ev.lightning`, `f.lightning`, `ev.weather` |
| a mission's start and a load (the sky's textures load, the environment starts) | `f.cloud.texture`, `ev.env.init` |
| outside, under water, inside the boat, on the hydrophone | `f.ambient` |
| a watch change (10 game minutes) | `ev.crew.tick` |
| Ctrl+Shift+T | `key` |

`own.only` should stay "not seen" forever: it fails if events meant for another mod's controls or units reach this
mod.

## What to send back

The summary lines from `SH3Mods.log`, `selftest_sample\selftest_tally.txt` and `selftest_sample\selftest_sample.log`,
and which build (x86 or x64) and mods ran. A failure names the check and what was seen. It is either a host bug or a
promise of the header that the game does not keep, and both are worth fixing.

## What it cannot check

* **Anything you see or hear:** the scene's picture the right way up (5C), the stars, the shaders, the crane shot, the
  music sounding right. A mod cannot read pixels or sound back, so those stay manual items of the step checks.
* **Situations that never come up:** those stay "not seen yet". They never count as passed.
* **What a simulation mod changes:** this is an observer. Checking that a mod's order is carried out (a ship held, a
  torpedo steered, a group re-routed) needs a mod that acts. That is the planned second part, a self-testing actor
  for a test mission.
* **Performance.**

## How it is tested

The ModApi test (`src/tests/ModApi/run_tests.py`) builds it with the other samples and runs it through the scripted
samples session against the fake game. The fake is not one consistent game: its scripted events and its data
disagree in a few places (a clock that does not move, a camera matrix of zeros, a sea patch that does not repeat). The
test pins exactly which checks fail there, and which have no situation in the session. So a check that stops
catching a mismatch, or one that fails where the fake is consistent, fails the test. None of those fake-only failures
should appear in the game.
