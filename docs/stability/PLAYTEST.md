# Stage 2 playtest list

What to try in the game with the stage-2 builds, because nothing here can be run by the tools: the builds are
compiled and checked against the original DLLs' interfaces, but the game itself is only ever started by you.
Since 2026-11-27 the builds are functional only (WRITING_FIXES.md): sh3.exe is linked freely and every image
is ours, so this list replaces the byte-identity proof as the safety net.

Before anything: **back up `Documents\SH3` (GWX: `Documents\KC`) and the game folder**, and install the build
into a COPY of the game folder (docs/BUILDING.md). Enable WER LocalDumps (GROUNDWORK.md 5.4) so a crash leaves a
dump; with each report say which build (commit), Steam or GWX, the mod list, `[Stability] Enabled`, and what
happened just before.

## 1. Smoke test (every new build)

Per install (a plain Steam / retail 1.4b, and GWX 2.5 with our six plugins in place of GWX's):

- [ ] the game starts, the main menu shows, the options pages open and save
- [ ] a single mission loads; surface, dive, periscope, map, torpedo and deck-gun views; time compression
- [ ] a career starts, the barracks and the boat upgrade pages open, a patrol starts from port
- [ ] save in mission, quit to the menu, load that save; exit the game normally
- [ ] the same with `[Stability] Enabled=0` (the original code paths): any difference from `Enabled=1` in
  normal play is a bug of ours (category A fixes must not show)

## 2. Save compatibility (both directions)

The rule is that no fix changes a save file's format (WRITING_FIXES.md); this checks it. Use copies of a real
career; per row, save with A, load with B. "original" = the unmodified 1.4b game (GWX: GWX's own exe and
plugins).

| Save with | Load with | Check |
|---|---|---|
| original | ours | an old career and an old in-mission save load; crew, renown, patrol log, boat, H.sie's data (GWX) as before |
| ours | original | the career and an in-mission save made with our build load in the original game |
| ours | ours | in-mission save at high time compression, with a torpedo running, submerged near a convoy; load each |

- [ ] note anything that differs: missing contacts after load, changed crew, log entries, failed loads

## 3. The fixed situations (crash and corruption triggers)

From STABILITY_FIXES.md; each used to crash, hang or damage data in the original. A pass is "no crash, nothing
lost", not a changed outcome.

- [ ] many in-mission saves in one patrol (more than 100); delete a save from the list next to a similarly
  named one (`at1` next to `Sat1`)
- [ ] a captain's-log entry with `[x]` and other brackets; a long career folder name (40+ characters)
- [ ] Alt-Tab out of full screen and back, several times; quit while minimised (KRN-70, FixDeviceResetRetry, is off by
  default: the original behaviour)
- [ ] a long Documents path; a crew mod with an empty head folder; a localisation mod with fewer menu strings
- [ ] multiplayer (if you can): host and join on a LAN, a session where one side has a missing mission file,
  leave the lobby repeatedly, a long lobby wait
- [ ] long sessions: several patrols in one run without restarting the game (leaks); note sh3.exe's memory in
  Task Manager late in the session
- [ ] after long sessions with several in-mission saves, look for `MPStability.log` in the game's user folder
  (Documents\SH3, GWX: Documents\KC): lines starting `MP-20` (a message too big to be saved) or `MP-13` mean real
  save data is affected; send the file

### Round 2 (fixes that needed new code)

- [ ] crew order prompt: open it on a contact and leave it open until the contact expires, then answer (GA-09:
  no crash, no order sent)
- [ ] in port with a full crew after a patrol: the barracks opens and nobody is lost; a man who did not fit is now
  in another compartment (SH3A-50); report if the damage-control panel misbehaves
- [ ] a message box during another prompt (e.g. a Stiebler option that shows a box while a question is open):
  both appear and both can be answered (SH3B-41)
- [ ] U-boat page: switch between the equipment and the coating tabs several times; lists stay as in the
  original (SH3B-35)
- [ ] multiplayer host start with a mission that fails to load on one side: the error shows once and the room
  can be left (GB-07); join a stale LAN entry: the freeze is at most ~12 s (MP-206); a load where one machine
  stalls: the session ends after 2 minutes (start) or 15 minutes (load) instead of hanging (MP-106)
- [ ] cameras: torpedo and event cameras at mission exit / reload while torpedoes run (UI-38, GD-24, GD-09);
  ships with searchlights, flags and wakes cloned in big convoys (GC-12, COL-87, COL-88)

## 4. After a category B fix lands

Each B fix has its own switch in `[Stability]` (GAMEPLAY_FIXES.md; the defaults are in its summary table):
try the situation with the switch off (must be today's behaviour) and on (the documented fixed behaviour).
First, with the shipped defaults, the smoke test of section 1 again. Then the ones the implementation could not
settle from the code:

- [ ] SIM-112 (`FixMagneticPistolAxis`, on): magnetic torpedoes fired on northerly and on easterly courses under
  the same target both trigger under the keel, not on one course only
- [ ] COL-13 (`FixCollisionCrewReaction`, on): a normal ramming and a grounding make the crew stumble; resting on
  the sea bed does not repeat it every few seconds
- [ ] KRN-70 (`FixDeviceResetRetry`, off by default; try it on): Alt-Tab out of full screen and back; while
  the window is away the game waits, and comes back; with several drivers if you can
- [ ] GC-06 (`FixSunDeclination`, on): sunrise / sunset times in June and December look right for the latitude
- [ ] the eight switches of the former `?` entries (GAMEPLAY_FIXES.md, Implementation notes; on by default):
  a look at each situation, and with the switch off
- [ ] multiplayer: MIS-18, MIS-28 and GC-06 are computed by every player: try a session with the same settings
- [ ] GD-13 (`FixCrewHoverZoom`, on): in the control room, hover over a crew member (the view narrows a little) and
  switch to another station with its key while still hovering: the new station's view has its normal width
- [ ] MP-20 (`FixLargeMessages`) and MP-13 (`FixSaveWindowMessages`), both off by default, both change saves:
  on a COPY of a career, switch them on, make several in-mission saves (also at high time compression, near a
  convoy) and load each; with FixLargeMessages also check whether MPStability.log had `MP-20` lines before
  (only then is there anything to fix); and try loading one such save in the original game to see what breaks

## 5. After the third audit (2026-11-27)

- [ ] harbour seagulls / ship sirens repeat and the gramophone moves on to its next track (A3-KES-03: the playlist end test restored; if they stall, the x87 precision analysis in audit3/verification.md is wrong)
- [ ] in-mission save over an existing name, then load it: everything as before; then write-protect the crew file (crew_config_<name>.cfg) and save over that name: the save is refused and the old save still loads (A3-FIX-01, A3-REV-07)
- [ ] barracks, U-boat and torpedo pages in port: hiring, awards, coatings, torpedo stock behave normally
- [ ] FixPortTorpedoLoadout=1 on a copy of a career: arrange torpedoes in port, restart the game: the arrangement is still there; load the career in the original game: it loads
- [ ] a map-tool line (ruler / range / angle) started and cleared with Shift+Delete: no crash (A3-G2-01)
- [ ] a long career to the war's end at sea: the game no longer quits to the desktop (V-01)

## 6. AI after loading a save (AI-01, `FixAIAfterLoad`, 2026-11-28)

In a career the bug shows only in saves made in or near the home port at the start of a patrol (and with shore batteries anywhere); a convoy met at sea is expected to work in the original too (AI_AFTER_LOAD.md section 10). Test B checks that.

The fix was made from the code only ([AI_AFTER_LOAD.md](AI_AFTER_LOAD.md)); these runs settle what reading could
not. Do each one with `FixAIAfterLoad=0` first (today's behaviour) and then with `1`.

- [ ] Test A, single mission with ships close at the start (within 34 km, e.g. a convoy mission): start, save at
  once, load. With 0: these ships hold their course or circle, do not zigzag when a torpedo passes, do not fire at
  the surfaced boat, escorts do not hunt. With 1: they react as in the unloaded mission (escorts search and drop
  depth charges, armed ships fire, merchants evade), and the convoy keeps its formation
- [ ] Test A, second part: let a unit that was farther than 34 km at the start come into range, save and load
  again. With 0: that unit still reacts, the first ones do not. With 1: all react
- [ ] Test B, career: meet a convoy at sea, save while it is within 34 km, load. Expected with 0 and with 1: the
  escorts react (they start their search again). If they are passive with 0, the bug is wider than the analysis
  says (AI_AFTER_LOAD.md section 7, item 1); check that 1 cures it and report it
- [ ] Test B, port traffic: save shortly after leaving port in a career, load, watch the ships near the port.
  With 1 they follow their routes and do not run aground or circle
- [ ] Test C, shore battery: save and load within gun range of a defended enemy port by day, surfaced. With 0:
  the battery never fires after the load (it does in a mission played without loading). With 1: it fires
- [ ] a ship that was sinking or dead in the water when the game was saved: after the load with 1 it stays where
  it is and goes down as before (its captain must not "come back" and drive it away)
- [ ] aircraft: save while an aircraft that was present at the mission start attacks, load: with 1 it goes on
  attacking; with 0 it flies straight on
- [ ] save compatibility: a save made with 1 loads in the original 1.4b, and an old save with "dumb" ships loads
  with 1 and the ships steer back to their route
- [ ] multiplayer smoke test with 1 on host and client: AI ships behave as before on both (a client's copies must
  not start acting on their own: no ships that jump or fight the host's position updates)

## 7. Sunk ships that come back (AI-02, `FixSunkShipsReturn`, 2026-11-28)

The fix was made from the code only ([SUNK_SHIPS_AFTER_LOAD.md](SUNK_SHIPS_AFTER_LOAD.md),
[HARBOUR_AND_RESPAWN.md](HARBOUR_AND_RESPAWN.md)). Do each test with `FixSunkShipsReturn=0` first (today's
behaviour) and then with `1`. 36 km is 19.5 nautical miles; use the external camera to look at the place.

- [ ] Test A, harbour: sink a docked or anchored ship in shallow water so that the "ship sunk" message comes and
  part of the wreck stays above the surface. Sail more than 36 km away, wait a few minutes of game time, come back
  to within 30 km. With 0: the ship is at her berth again, intact; sinking her again gives no message and no
  tonnage. With 1: the berth is empty (no ship, no wreck); the ships you did not sink are all there
- [ ] Test A, radio: with radio contact reports on (or the console's "showall"), watch the map over the next hours.
  With 0 the sunk ship can show up as a contact again; with 1 it never does. Other contacts are reported as before
- [ ] Test B, at sea: torpedo a ship in deep water and leave at once while she is going down ("ship sunk" has come).
  Come back later within 34 km of where her route leads. With 0 she can be met again under way; with 1 never
- [ ] Test C, save and load near a wreck: sink a ship in shallow water, save next to the wreck, load. With 0 and
  with 1: the wreck is where it was, the tonnage is booked once, nothing is booked a second time. With 1 also
  check that the wreck does not move off, turn its guns or fire, and that no new map contact appears for it
- [ ] Test C, second part: after that load sail 36 km away and back. With 1 the berth is empty, as in test A
- [ ] Test D, a ship counted as sunk that rights herself (rare; a hit in a storm that rolls a ship beyond 60
  degrees is the usual way): save, load. With 0 she steams and fights on after the load; with 1 she lies stopped
- [ ] Test E, convoy: sink one ship of a convoy ("ship sunk" has come), let the convoy sail more than 36 km away,
  meet it again. With 0 and with 1 the convoy has one ship less and keeps its formation and its leader; with 0 the
  sunk ship can be met again on her own near the convoy's route, with 1 not. Repeat with the convoy's leader
  (usually the first escort or the lead merchant) as the ship sunk: the convoy still sails and still zigzags
- [ ] Test E, the case that is NOT fixed: a merchant that settles slowly without the "ship sunk" message, left
  behind by her convoy by 36 km: she vanishes and the convoy is complete again when met. Expected with 0 and 1
- [ ] next patrol: end the patrol, start the next one, go back to the harbour of test A. With 0 and with 1 the
  ship is there again (if her dates in the campaign still include the day)
- [ ] save compatibility: a save made with 1 after test A loads in the original 1.4b; a save made with 0 in
  which the sunk ship had already come back loads with 1 (she is there, stopped, and gone after the next 36 km)
- [ ] the switch off: with `FixSunkShipsReturn=0` (and again with `[Stability] Enabled=0`) test A gives today's
  behaviour: the intact copy is back
- [ ] multiplayer smoke test with 1 on the host: a ship sunk by a player does not come back for anybody; a
  client's game stays in step with the host's (no ship that exists on one machine only)

## 8. Weather variants (`[Stiebler] FoggyStorms...`, 2026-11-28)

The weather keys were made from the code of GWX's and OneAlex's EnvSim.act and checked in an emulator
([N3.md](../community-patches/N3.md), "Weather variants"); nothing was played. The navigator's weather report
gives the wind speed; use time compression at sea.

- [ ] GWX values (dist\communitypatches.ini as shipped): the weather behaves as before this change. The wind never
  falls below 3 m/s; the weather changes with the mission's weather period (first change after a random part of
  it); a 15 m/s storm ends after at most two more changes unless rain fog began in the last 72 hours; an old
  career save loads and plays on
- [ ] OneAlex values (dist\communitypatches_onealex.ini, or FoggyStormsVariant=1, FoggyStormsChangeHours=18,
  FoggyStormsMinWind=0, FoggyStormsPolarMinWind=5.0 in the shipped file): note the game time of each weather
  change over several days: one change every 18 to 19 game hours, whatever the mission's weather period; the
  first one right after the game starts
- [ ] OneAlex values, rain fog: wait for heavy fog with rain. At the latest at the second weather change that
  finds it, the wind drops to 0..3 m/s plus that change's own roll (it may still rain afterwards, and then the
  fog returns: the code only resets the start values; report what you see)
- [ ] OneAlex values, no minimum wind: over a long patrol the wind can read 0, 1 or 2 m/s (never with the GWX
  values); a wind that would exceed 15 m/s becomes some whole number 0..15 instead of staying at 15
- [ ] OneAlex values with `FixFoggyStormsMonthWrap=0`: the weather also changes in the first hour of a new month
  (OneAlex's original behaviour); with 1 (shipped) it keeps the 18-hour rhythm across the month end
- [ ] OneAlex values, an older save (`FixFoggyStormsCycleRewind`): in one game session, play past a weather
  change, then load a save from before it (in game time). With 1 (shipped): the load does not change the weather;
  the next change comes 18 to 19 hours after the loaded time, then every 18 to 19 hours. With 0 (OneAlex's
  original): no change until the game time has passed that last change again
- [ ] OneAlex values, start the game and load an in-mission save: with `FixFoggyStormsCycleRewind=1` the weather
  stays as saved (no change in the first moments; the next one 18 to 19 hours later); with 0 it changes at once.
  A new mission still gets its first change right at the start
- [ ] fine-tuning: FoggyStormsMinWind=5.0 with the GWX values: the wind never falls below 5 m/s;
  FoggyStormsChangeHours=6 with the GWX values: a change every 6 to 7 hours and Stiebler's storm rule still works
- [ ] a malformed or out-of-range value (FoggyStormsChangeHours=abc, FoggyStormsMinWind=99): the game starts, the
  LogFile names the key, the default (or the clamped value) is used
- [ ] multiplayer smoke test with the same values on host and client: the same wind on both; then a different
  FoggyStormsMinWind on the client: its wind can differ from the host's while it is below the client's minimum
  (expected: all players need the same values)

## 9. The last attacker in a save (AI-03, `FixSaveLastAttacker`, 2026-11-28)

The fix was made from the code only ([audit4/KILL_CREDIT.md](audit4/KILL_CREDIT.md), D1). It is off by default
and changes in-mission saves: work on a COPY of a career or with a single mission, and keep the saves of each test.
A good target is a large merchant hit by one torpedo, which settles for minutes before "ship sunk" comes.

- [ ] Test A, the bug (`FixSaveLastAttacker=0`): at sea, torpedo a ship and save BEFORE the "ship sunk" entry
  appears. Load the save and do not fire again. Expected: the ship goes down, and there is no "ship sunk" entry,
  no tonnage and no objective progress; the map contact goes. This is 1.4b's behaviour
- [ ] Test A with `FixSaveLastAttacker=1` (the save must be made with 1): the same steps. Expected: after the load
  the ship goes down and is credited to you (log entry, tonnage, renown at the patrol's end, objective)
- [ ] Test A, second load: load the same save again, and a save made after the first load but before the sinking:
  credited to you each time, once
- [ ] Test B, an old save with the switch on: load the save of the first test (made with 0) with
  `FixSaveLastAttacker=1`. Expected: it loads as before; the sinking is credited to nobody (the save has no
  entry); a new hit before the ship founders gives the credit
- [ ] Test C, a save made with 1 loaded with 0: load the save of the second test with `FixSaveLastAttacker=0`
  (`Enabled=1`). Expected: it loads and the sinking is still credited to you (the entry is read whatever the
  switch says); a save made now, with 0, loaded again: credited to nobody
- [ ] Test C with `[Stability] Enabled=0`: the save of the second test loads normally; the sinking is credited to
  nobody
- [ ] Test D, the original game: load the save of the second test in the original 1.4b (and in GWX's exe).
  Expected by the code: it loads normally, everything is where it was, the sinking is credited to nobody. Note
  any difference: this case is the reason the switch is off by default
- [ ] Test E, somebody else's hit: let an escort or an aircraft hit a ship you have damaged (or damage one that
  others are firing at), save, load, do not fire. Expected with 1: credited as in a game never loaded, to whoever
  hit last; never to you when the last hit was not yours
- [ ] Test F, start scene: a single mission with ships within 34 km of the start (AI-01's case): hit one, save,
  load, do not fire: with 1 credited to you
- [ ] Test G, a ship already counted: sink a ship ("ship sunk" has come), save, load: with 0 and with 1 the
  tonnage is booked once, nothing is booked again
- [ ] the save itself: with 1, saving and loading several times in a convoy battle (also at high time
  compression) gives no error, no missing ship and no ship in a wrong state; the `.isf` of a save made with 1 is
  a little larger than one made with 0 at the same moment (28 bytes per hit ship), the other files are the same
