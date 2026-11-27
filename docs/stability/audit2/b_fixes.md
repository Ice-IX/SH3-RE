# Second audit, part 5: the 46 category B fixes the first pass missed

2026-11-27, read-only, sources at 7cf6b65 (branch SH3-Premodernization), compared with tag v1.3. Scope: GA-02 GA-03
GA-04 MIS-17 MIS-21 MIS-38 MIS-63 SH3A-08 -09 -10 -11 -19 -20 -21 -22 -25 -31 -33 -34 -35 -39 -41 -42 -43 -44 -47 -48
-52 -53 -54 -55 -56 -57 -59 SH3B-03 -10 -27 -28 -29 -30 -32 -33 -37 SIM-209 SIM-221 SIM-226. Every fix was read in
the code and in its `git diff v1.3 HEAD`, against its entry in GAMEPLAY_FIXES.md. Nothing was built or run. String
lengths for A2-B-01 were taken from one English `en_menu.txt` in the repository folder (a mod's copy), not from the
stock file.

Result: 7 findings (1 crash, 3 wrong behaviour, 1 determinism note, 2 nits). No "switch off differs from v1.3"
finding: in all 46 fixes the original statement is intact in the off path, with the original evaluation order. All
46 switch names and defaults agree between the code (`STAB_SWITCH`), the summary table of GAMEPLAY_FIXES.md and
`dist/communitypatches.ini`. No struct size or offset changed (the one layout edit, `m_694[32]` + 16 bytes of padding
to `m_694[36]` in PageBarracks.h, keeps every offset). No fix changes a save-file format.

## Findings

### A2-B-01 (crash / memory corruption): SH3A-08 fills the career summary past `m_textBuf[0x400]`

- **Where:** SH3/Pages/PageCareerHist.cpp:74 (`CH_SHIPS`), :146 (`sprintf(m_textBuf, ...)`); PageCareerHist.h:18-22.
- **Fix:** SH3A-08, `FixCareerSummaryShips` (default 1).
- **What is wrong:** the fix makes the per-class "ships sunk" list show the career's real totals. That list is
  appended, with the 13 fixed lines and the flotilla list, into `m_textBuf[0x400]` by an unbounded `sprintf`. The
  fixed part alone is about 820 bytes with one flotilla, 870 with two, 920 with three (English strings, an 18-character
  rank, measured with the format strings of the code). Each ship class line adds about 50 bytes
  (`` `T30`<label>`T160``C0xDC6E00FF`<n>\n`C0x00000000` ``). So the buffer holds 3 class lines with one or two
  flotillas, 1 with three. The original read the counts from the wrong record, which is "usually empty"
  (GAMEPLAY_FIXES.md), so the overflow was rare. With the fix a normal long career overflows it.
- **Effect:** the bytes behind the buffer are `m_510`, `m_514`, `m_date` (control pointers) and `m_dateText`.
  `Message` (lines 43-48) writes through `m_514` and reads `m_510` when the mouse moves over the page's button: a
  write through a pointer made of text bytes.
- **Trigger:** `FixCareerSummaryShips=1`, a career that sank 4 or more warship classes (for example destroyers,
  corvettes, frigates, patrol craft), open the career summary (Captain's log, or the page at the career's end), move
  the mouse over the back button. Fewer classes are enough with three flotillas or longer (German, mod) strings.
- **Confidence:** confirmed by reading (the lengths are computed, not observed in the game).
- **Suggested direction:** bound the final `sprintf` (the UI-12 `StabFmtCut` pattern, or build into a larger local
  and cut), under `StabOn()`.

### A2-B-02 (wrong behaviour, can dead-end a career): SH3A-55 refuses recruits that cost nothing when renown is negative

- **Where:** SH3/Pages/PageBarracks.cpp:6843, :6914, :6924, :8519. Zero-cost recruits: :4225 (officers), :4321
  (petty officers), :4376 (three quarters of the seamen), `m_34 = 0.0f`.
- **Fix:** SH3A-55, `FixFreeHiring` (default 1).
- **What is wrong:** the fixed test is `renown < cost` whenever the switch is on. With negative renown and a recruit
  of cost 0 this is `-x < 0`, true, so the hire is refused with "not enough renown". The original skipped the test
  for renown <= 0, so these men could always be hired.
- **Effect:** `CheckCareerStart` (CampaignUtils.cpp:160-173) refuses the patrol while officers, petty officers or
  seamen are below the boat's minimum. A player with negative renown and a crew below the minimum can no longer hire
  the free replacements, cannot sail, and so cannot earn renown: the career cannot continue. GAMEPLAY_FIXES.md says
  only "cannot hire until they earn renown back".
- **Trigger:** renown below 0 (a patrol penalty, the paired flak purchase of SH3B-29 in an older save, or the old
  free-hiring exploit), crew losses below `NrMinSeamen` / `NrMinPO` / `NrMinOff`, then hire a 0-renown man.
- **Confidence:** the refusal is confirmed by reading; the dead-end is plausible (needs both conditions).
- **Suggested direction:** refuse only when `cost > 0 && renown < cost`.

### A2-B-03 (wrong behaviour, mods only): SH3A-19 can write a departure point that was never set

- **Where:** SH3/Pages/CampaignUtils.cpp:473-479 (`LoadPlayerSubmarine`); SH3/Pages/CareerUtils.cpp:1007-1026
  (`UpdateCareerRank`).
- **Fix:** SH3A-19, `FixDepartureBaseLookup` (default 1).
- **What is wrong:** when the home base is not in the flotilla's base list, the fix writes
  `m_1d9e50` / `m_departurePointLat` / `m_1d9e60` to `[PLAYER_SUBMARINE] DeparturePoint*`. These members are only
  set by the lookup that just failed, by a foreign-port docking (PageFinal.cpp:290) or from Careers.cfg (default 0.0,
  gameinfo.cpp:3675). On a new career with such mod data they are 0 / 0 / 0, or what the previously loaded career
  left in memory. The original wrote nothing in this case (the unit lookup failed), so the file kept its last valid
  departure point. The entry's "mod setups that currently work by accident behave the same" does not hold here.
- **Trigger:** a mod whose starting base is missing from the flotilla's `Base%d` list, new career, first patrol:
  the boat starts at 0 N 0 E (or at another career's port).
- **Confidence:** plausible (the write is confirmed; the member values on a new career were not traced to the end).
- **Suggested direction:** write the stored point back only when it was set (non-zero, or a "valid" flag), else
  leave the file alone as the original did.

### A2-B-04 (wrong behaviour, undocumented): GA-04 also blocks manual reloading of fore tubes, it is not display only

- **Where:** SH3/Pages/PageTorpedo.cpp:1012-1013 (fix), :1378 (`m_2f4[h]->m_current == 13`), :731-739 (`IsFull`).
- **Fix:** GA-04, `DamagedRoomTubeIcons` (default 1).
- **What is wrong:** the page uses the icon frame as state: frame 13 means "empty". With the fix, while the fore
  room is more than 60% damaged, every fore tube icon of a VII / IX is set to the placeholder frame 11 / 12 each
  frame, also an empty tube (the loop has no `!= 13` test, unlike the rack loops above it). A reserve dragged onto
  an empty fore tube is then not loaded (`LoadTube` needs frame 13), and the empty tube's icon can be dragged
  (`IsFull` is false), which sends `UnloadTube` for an empty tube. The original did this only on the XXI and for
  the aft tubes; GAMEPLAY_FIXES.md lists the fix as "display only".
- **Trigger:** VII or IX at sea, fore torpedo room above 60% damage, drag a stored torpedo onto an empty fore tube.
- **Confidence:** confirmed by reading that the frame gates the drop; whether the sim would refuse the reload anyway
  in a damaged room was not checked. It matches what the aft tubes always did, so it may be the intended design:
  then only the doc needs the sentence.

### A2-B-05 (determinism note, switch off by default): SH3A-39 changes the number of `Random32` draws

- **Where:** SH3/Pages/PageBarracks.cpp:5626 (fix), :5652 (`Random32`).
- **Fix:** SH3A-39, `FixDamageControlCasualties` (default 0).
- **What:** with the switch on the casualty list of the damage control compartment has up to two more men, so the
  split between "one hit for everybody" and "the rest to random members" changes, and with it the number of draws
  from the kernel's global `Random32` (shared with the mission code). Later random results in that session differ
  from a run with the switch off. Single player only; nothing is written in another format. Listed so that the
  switch is known as one that shifts the random sequence (compare A2-EXE-03).
- **Confidence:** confirmed by reading.

### A2-B-06 (nit, mod data): two new string compares without a NULL test

- **Where:** SH3/Pages/PageFinal.cpp:275 (SH3A-35, default 0); SH3/Pages/PageUboat.cpp:2282 (SH3B-32, default 1).
- **What:** `CMenuStrings::GetString` returns 0 for an id outside the table (menumanagers.cpp:656). SH3A-35 compares
  `base->m_name` with the string of every base of the flotilla (`m_bases[i] > 0` is the only guard), SH3B-32 compares
  each group-0 item name with string 0x4ee. A missing string gives `strcmpi(x, 0)` / `strcmp(x, 0)`. The original
  has the same call for the home base only, and for 0x4ee only in the `g == 0` branch.
- **Trigger:** a mod whose Flotilla.cfg names a base id without a menu string (SH3A-35), or a menu file without
  string 1262 (SH3B-32, unlikely).
- **Confidence:** confirmed by reading.

### A2-B-07 (nit, mod data and custom missions): SH3A-20 keeps another boat's fit

- **Where:** SH3/Pages/CampaignUtils.cpp:574-587, :636-638.
- **Fix:** SH3A-20, `FixMissingAmmoTable` (default 1).
- **What:** with no table row, the engine, hull, equipment, tower type and mounts in `CCareer` are kept. On a boat
  change, a new career, a single mission (PageSingleMission.cpp:193, PageMain.cpp:207) or a multiplayer start
  (PageNetSession.cpp:502) these are the values of the previous boat or session, so a boat can get the tower type
  and guns of another class. The doc states this ("on a new career: what is in memory"). The case also covers a
  mission dated before the boat's `Year0` (row index below 0), not only a missing table. No memory is read past
  the tables any more, which is the point of the fix; a neutral default (no upgrades, the entry's first tower row)
  would be more predictable than stale state.
- **Confidence:** confirmed by reading.

## One row per fix

"Save" = does the fix change what reaches a save, career or crew file (values only: no fix changes a format).
"Det." = simulation results on replay of the message log, or multiplayer lockstep. Per-frame cost is negligible
for every fix (one cached switch test, at most a short loop); the ones that run per frame are named.

| Fix | Verdict | Switch (default) | Save / determinism |
|---|---|---|---|
| GA-02 | ok (all 11 record sites use the control's own index; the dead site too) | PortTorpedoSwapRecord (1) | Save: yes, the career's torpedo loadout now equals the screen. Det.: no |
| GA-03 | ok (`m_6f8 - 2` is 0..1 in this branch; tube test bounded by `m_e0`) | AftReloadDragSlot (1) | Save: no. Det.: the player's LoadTube order names another bank slot; it is an ordinary logged command, single player and multiplayer |
| GA-04 | finding A2-B-04 | DamagedRoomTubeIcons (1) | Save: no. Det.: no. Runs per frame while the room is damaged |
| MIS-17 | ok | FixMpGeneratorScriptedLayer (1) | Save: no. Det.: no (the host's generated mission file is what everybody loads); generation reads one more file |
| MIS-21 | ok (`fgets` still called once per pass; break only on its failure) | FixRadioFileLastLine (1) | Save: no (the list is not serialised). Det.: no |
| MIS-38 | ok (the off path keeps MIS-16's NULL test under Enabled) | FixMpGeneratorServiceDates (1) | Save: no. Det.: no (host-side generation) |
| MIS-63 | ok (bounded loop; stays on `current` when nothing qualifies) | FixCameraCycleSensorOnly (0) | Save: no. Det.: no (camera only) |
| SH3A-08 | finding A2-B-01 | FixCareerSummaryShips (1) | Save: no. Det.: no |
| SH3A-09 | ok (also immune to stale `m_transfers` entries of an earlier rebuild) | FixCareerFlotillaList (1) | Save: yes, Careers.cfg NbFlot / Flotilla%d values. Det.: no |
| SH3A-10 | ok (both tests are the same date comparison, complementary) | FixLateWarQuit (1) | Save: yes, the career is marked finished / war over instead of the game quitting. Det.: no |
| SH3A-11 | ok | FixCalendarLeapDay (1) | Save: no. Det.: no. Runs every 0.1 s on the hub |
| SH3A-19 | finding A2-B-03 | FixDepartureBaseLookup (1) | Save: yes (mods), player submarine file DeparturePoint* and the career's base. Det.: no |
| SH3A-20 | ok, nit A2-B-07 | FixMissingAmmoTable (1) | Save: yes (mods), the kept equipment is saved with the career. Det.: no |
| SH3A-21 | ok ("R01" stays "NULL", written just before) | FixRadarModelLookup (1) | Save: yes (mods), R01 of the player submarine file. Det.: no |
| SH3A-22 | ok (falls back to the original index when no date matches) | FixCareerStartEntry (1) | Save: yes (mods), start date and renown of the new career. Det.: no |
| SH3A-25 | ok (MarkPromotions and ShowQualPage carry the same corrected tests) | FixPromotionMarks (1) | Save: yes, the promotion marks cap the patrol's promotion count (by about one in thin crews). Det.: no |
| SH3A-31 | ok (SetKey has no other caller for these codes; Update writes the slots directly) | FixMediaKeyMouseLook (1) | Save: no. Det.: no. Runs per key message |
| SH3A-33 | ok | FixMenuBarDir (1) | Save: no. Det.: no |
| SH3A-34 | ok | FixRefusedPortDays (0) | Save: yes, `g_daysAtBase` and so the next patrol's date. Det.: no |
| SH3A-35 | ok, nit A2-B-06 | FixFlotillaBaseDocking (0) | Save: yes, the career's base / port record after such a docking. Det.: no |
| SH3A-39 | ok, note A2-B-05 (both sites, RecoverCrew and UpdateCompartment, use `g_CrewRanges[11]`; list bound covered by SH3A-38) | FixDamageControlCasualties (0) | Save: yes, who is hurt. Det.: yes, the count of Random32 draws changes |
| SH3A-41 | ok | FixWatchPlanFlakCheck (1) | Save: crew positions in the patrol's crew file (values). Det.: no |
| SH3A-42 | ok (SwapCrew is always called before the switch is tested; the loops stay bounded; the third caller ignores the result as before) | FixSwapCrewCategory (1) | Save: crew positions (values). Det.: no |
| SH3A-43 | ok (`pos = n - 1` stores at the list's new last slot, inside e[32..61] / e[62..120]) | FixDismissToPool (1) | Save: yes, the pool saved with the career no longer gets the stale copy. Det.: no |
| SH3A-44 | ok (both callers put the icon back) | FixReturnOfficerFull (1) | Save: yes, the officer is kept. Det.: no |
| SH3A-47 | ok (all six scrolled `m_614[]` sites guarded; record reads clamped to e[120] under Enabled) | FixPoolListBounds (1) | Save: no. Det.: no |
| SH3A-48 | ok (portrait frame = face at all four sites; equipment pictures start hidden; the new message only on manual drops) | FixBarracksDisplay (1) | Save: no. Det.: no |
| SH3A-52 | ok | FixWoundedToBunks (1) | Save: crew positions (values). Det.: no. 12 short counts per watch update at high time compression |
| SH3A-53 | ok (`dst` is 0..12 here) | FixOfficerDropCompartment (1) | Save: crew positions (values). Det.: no |
| SH3A-54 | ok (bonus recomputed from `list[5]` / `list[10]`, nothing stored; no double bonus; undecorated men heal on the same tick as before) | FixMedalHitPoints (1) | Save: crew hit point values are higher for decorated men; no new field. Det.: no (crew state is not part of the sim) |
| SH3A-55 | finding A2-B-02 | FixFreeHiring (1) | Save: yes, renown and crew (hires refused). Det.: no |
| SH3A-56 | ok | FixPromotedOfficerPost (1) | Save: yes, the officer's station tag in the crew file is the post's. Det.: no |
| SH3A-57 | ok | FixMedalHighlight (1) | Save: the `quals[]` flag of the awarded medal is cleared (value). Det.: no |
| SH3A-59 | ok (the default argument keeps every other caller on the original body) | FixDuplicateItemRepair (1) | Save: the patrol log names the right unit. Det.: no. Runs per damaged item per frame |
| SH3B-03 | ok | CareerReplayPlayback (0) | Save: a new `<name>.dte` in `<data>/Replays` instead of the patrol folder; no format change. Det.: no. Playback itself is untested, as the doc says |
| SH3B-10 | ok | DeleteWarningText (1) | Save: no. Det.: no |
| SH3B-27 | ok | TowerListHighlight (1) | Save: no. Det.: no |
| SH3B-28 | ok (index bounded to the 13 tower entries, else the original index) | TowerDefaultGuns (1) | Save: yes, the mounts and guns of the career before its first patrol. Det.: no |
| SH3B-29 | ok (same condition as the double deduction below it) | FlakPairRenownCheck (1) | Save: yes, the purchase is refused. Det.: no |
| SH3B-30 | ok | EmblemRenownCheck (1) | Save: yes, the emblem is not changed on a refused purchase. Det.: no |
| SH3B-32 | ok, nit A2-B-06 | SnorkelRefitTime (1) | Save: yes, the career date advances by group 0's refit days. Det.: no |
| SH3B-33 | ok | BoatInfoVariant (1) | Save: no. Det.: no |
| SH3B-37 | ok (the stray `m_228[0]` write is dropped; the loop behind it sets all four frames anyway) | ExtraReservesCaption (1) | Save: no. Det.: no |
| SIM-209 | ok | FixDangerStateTest (0) | Save: no. Det.: no sim result; it changes the situation state (music, voice variant, the time-compression stop). Tested per contact per update |
| SIM-221 | ok (same count as GetLength in an int; the line table closes at index 1023; no repeated break on one glyph) | FixLongOneLineText (1) | Save: no. Det.: no. Runs per drawn text, same cost as before |
| SIM-226 | ok (identical order for a descending list; the insertion stays inside the table) | FixMapZoomSort (1) | Save: no. Det.: no |

## Checked, no issue (per check)

1. **Switch off = v1.3.** Every gate is a `?:`, `STAB_FIX_SEL` or `if / else` with the original expression or
   statement in the off arm. No `STAB_ORIG` or gate macro sits behind a `//` in the 21 files (scanned). Calls with
   side effects keep their place: `fgets` (MIS-21), `SwapCrew` (SH3A-42), `st->Command(0x65)` (SH3B-03 / -04, called
   once in either mode), `HitReserveAt` (GA-03). With `FixWoundedToBunks=0` and `FixSwapCrewCategory=0` the
   original's uninitialised reads remain, as intended ("the original code, not the original memory layout").
2. **No new loop without a bound**, no `sizeof` of a pointer, no new fixed buffer written without a bound except the
   existing one of A2-B-01.
3. **Switches:** 46 of 46 agree in code, table and ini. The four switches declared in two files (FixLateWarQuit,
   FixDepartureBaseLookup, FixPromotionMarks, CareerReplayPlayback) have the same default in both.
4. **Members:** no new data member; `TrainItem` / `TryTrainItem` gained a defaulted parameter, `SwapCrew` a return
   value (all callers are in PageBarracks.cpp).
