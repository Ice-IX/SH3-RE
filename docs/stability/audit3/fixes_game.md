# Audit 3 fixes: game/, Mission/, Menu/, menubase/, sh3commands/, CareerUtils.cpp

Log of the fix agent for the "game" slice (2026-11-27). Paths relative to
`src/silenthunter_root/silenthunter3/src/`. Nothing was built or run; no test suite was run. Line numbers are
those of the working tree after the edits. Every change carries its id in a comment.

Rules followed: category A under `[Stability] Enabled` (`StabOn` / `STAB_DO` / `STAB_SEL`), the original kept
as the `Enabled=0` path; category B behind its own `STAB_SWITCH`, off = the original statement; no save or data
format change; no new import in sh3.exe (`MinutesBetweenDates` is already imported by `Menu/RadioReports.cpp`
and `Mission/CampaignRadioMessages.cpp`).

## 1. Category A

### A3-G2-01: Shift+Delete on an unfinished ruler / range / angle
- Checked: `CMapTool::Hide` (`Menu/MapTools.cpp:311` before the edit) frees the points only; `m_40` / `m_44`
  are members of the three derived tools; `Deactivate` / `OnClick` of the same tools already clear them.
  "Not checked" item of verification.md (that Delete reaches `keys[0x2e]` with Shift held): cannot be settled
  without a run; the fix does not depend on it (it is inert when `Hide` is never reached in that state).
- Changed: new overrides `CMapRuler::Hide`, `CMapRange::Hide`, `CMapAngle::Hide`
  (`Menu/MapTools.h:108, 125, 140`; `Menu/MapTools.cpp:322-343`): `STAB_DO(m_40 = 0)` (angle: also
  `m_44 = 0`), then `CMapTool::Hide()`. With `Enabled=0` they are `CMapTool::Hide`. No new vtable slot.

### V-01: silent `exit(0)` when the last flotilla has ended
- Checked (path, by reading): `game/gameinfo.cpp` 10-second tick (`g_gameMode` 1 or 7) -> `UpdateCareerDate`
  (`SH3/Pages/CareerUtils.cpp`). Two ways into the exit of `UpdateCareerAfterDays`:
  1. else branch (date past the selected flotilla's end): the list is cleared, `UpdateCareerAfterDays` finds
     no flotilla, `m_flotList[m_flotSel] == -1` twice, `exit(0)`.
  2. if branch on day 31 of the last month: `UpdateCareerDate` accepts the day (`<=`), the list builder drops
     the flotilla (`<`), the list is empty, `exit(0)`.
- Checked (dates, in the data): stock `Cfg/Flotilla.cfg` last period ends: 902 1944-09, 903 1944-09,
  904 1945-05, 905 1944-09, 906 1945-05, 907 1944-08, 908 1944-08, 909 1945-06. So stock: way 1 on
  1 July 1945 for a 909 boat (June has 30 days; a 904 / 906 boat moves to 909 on 31 May, A3-G1-09). GWX
  `data/Cfg/Flotilla.cfg`: 902, 903, 907, 908 end 1944-08; 904, 905, 906, 909 end 1945-05: way 2 on
  31 May 1945 for every boat. Both as verification.md says.
- Checked: the other callers of `UpdateCareerAfterDays` (`gameinfo.cpp` LoadCareer paths,
  `CampaignUtils.cpp:530`) reach the same `exit(0)` in port; the fix is in the function, so they are covered.
  The second exit (`"No more flotillas available"` box) needs an in-date flotilla that is not in the list while
  the list is empty; with the fixes on it is no longer reachable (the pre-test below uses the list builder's
  own test), left as it is.
- Not settled: whether `sim->m_time` really passes these dates in a running campaign patrol (needs a run;
  nothing in the sources ends a patrol at the war's end, as verification.md found).
- Changed (`SH3/Pages/CareerUtils.cpp`):
  - `:1217-1242` helpers `StabAnyFlotillaAt(date)`, `StabLastFlotilla(sel)` (and `StabFlotillaAt`, shared
    with A3-G1-09).
  - `:1269-1281` `UpdateCareerAfterDays`: when the list is empty and `StabOn()`, the flotilla selected before
    (`sel`), or, when that is no known id, the flotilla that ends last, becomes list entry 0 and stays
    selected; `exit(0)` remains only for `Enabled=0` or no flotilla data at all.
  - `:1315-1318` `UpdateCareerDate`: `else if (StabOn() && !StabAnyFlotillaAt(date))`: the list is not
    cleared, no transfer, no message; the boat keeps flotilla and base. The patrol end then closes the career
    through the existing `WAR_OVER()` test (`PageFinal.cpp`, date >= 8 May 1945: true for both data sets).
  - With mod data whose last flotilla ends before 8 May 1945 the career goes on with the ended flotilla
    (the original left the game there).

### A3-G2-02: Page Down on an empty list box
- Checked: the arm at `menubase/menucontrols.cpp:3128`; Up / Down / Page Up are guarded. The "eleven other
  consumers of 0xaaaa000e" need no reading: with the guard the -1 selection is never produced.
- Changed: `menubase/menucontrols.cpp:3131-3139`: the arm's body is skipped when `StabOn() && m_numItems <= 0`
  (the key release is still consumed, as before). `GetItem(-1)` itself was not touched (`menucontrols.h` is
  included by many TUs; the only producer of -1 is closed).

### A3-G2-11: re-dated crew report copies an uninitialised date
- Checked: `CMsgList::Load` passes `rec->m_date, rec->m_time` as the arguments, so the arguments are right on
  both paths. "How often" (not checked in verification.md) needs a run; irrelevant for the fix.
- Changed: `game/gameinfo.cpp:2200-2203`: `q->m_date = STAB_SEL(date, rec->m_date)`, same for the time.

### A3-G2-17: `NbDaysInBase` read from the wrong ini object
- Changed: `game/gameinfo.cpp:3105-3106`: `STAB_SEL(g_patrolsIni, g_subIni_8).GetPrivateProfileInt(...)`.
  Same key, no format change. No visible effect is expected (verification.md).

### A3-G2-19: `ReInitPatrolsFile` resets the career record instead of the patrol record
- Checked: callers. `ReInitPatrolsFile(0)` is used inside a running career (`PageCampaign.cpp`, `PageFinal.cpp`,
  `gameinfo.cpp` LoadCareer); the named form by `LoadCareerList`, `PageCareerNew.cpp:179`,
  `PageSetPlayerName.cpp:183`. `CGameInfo::Init`'s own else branch does `ResetPatrol(career, 0)`.
- Changed: `game/gameinfo.cpp:2741-2744`: `STAB_DO(if (player != 0) ResetPatrol(career, 0))` after
  `m_curPatrol = 0`. Restricted to the named-profile calls on purpose: for `player == 0` (in-career refresh
  with a missing Patrols.cfg) I could not show that record 0 holds nothing the following code still needs, so
  that path is the original. The original `ResetCareerRecord(career, m_curPatrol)` statement is kept.

### A3-G2-13, category A part
- See 2. (the NULL guard is under the master switch alone).

## 2. Category B (each its own switch)

### A3-G2-13 (+V-03): a save after a load drops the course. Switch `FixSaveKeepsCourse` = 1
- "Not established" items, checked:
  - **Is the navigation map drawn once after a load without the player opening it? Yes, normally.**
    `CPageGame::ResetAlpha` (`SH3/Pages/PageGame.cpp:559-583`): `CreateMapViews`, then for a load
    `Command(0xcb)` = `CPageModeB::Run` (`Multiplayer/PageModes.cpp:338`), whose `Sync` dispatches the save's
    messages synchronously (`CMapTools::OnReceive` -> `Load`), then `PostCommand(m_7fc ? 12 : 9)`
    (CMD_Interior_fore_camera when the boat has an interior, else CMD_Free_camera). Showing the interior page
    runs `CPageInterior::ResetAlpha` -> `SetupScreen` for every map view (`PageInterior.cpp:300-311`,
    `:108-146`), which renders the view once into the chart-table texture: `CNavMapView::Draw` ->
    `CMapTools::Draw` -> `CMapWaypoint::Draw` -> `Attach`. `SetupScreen` needs a `Focusable3DObj` named after
    the view's command in the interior model: stock has `Navigation_map` in the command room `.cam` of all
    four boats (`data/Interior/NSS_Uboat2 / 7 / 9 / 21 *_CR.cam`).
  - So in the stock game the loss is **not** the normal case after a load. It remains when that draw does not
    happen or cannot attach: a boat without an interior (`m_7fc == 0`), a mod interior without the
    `Navigation_map` object, no render-target texture, or `g_pOwnContact` still NULL at that draw (a new
    mission: the contact is created by the first `UpdatePlayerContact`; then the tool is unattached and empty
    until the first real map draw, which is the NULL-read case when the mission gives the boat waypoints).
    Verification.md's "data loss" severity is therefore too high for stock; the fix is still right and
    harmless (it does in `Save` what `Draw` does first).
  - Order "tool constructed / unit created / load message": views (and tools) are created before the load
    message is dispatched (same function, above); the loaded own contact gets `m_pSubObj` in its own load
    (`MisContacts.cpp:952-954`).
  - That the player boat's course following runs through `cmdr_AIUnit::NextWaypoint`: not traced further
    (SH3Sim is not my slice); the fix does not depend on who advances `m_nCurWaypoint`.
- Changed: `Menu/MapTools.cpp:36` (switch), `:1663-1676` `CMapWaypoint::Save`: `if (STAB_FIX(FixSaveKeepsCourse))
  Attach(*m_40);` first; `DropReached` only `if (m_points || !StabOn())` (category A: no `m_points->next`
  through NULL). `CMapTools::Save` (the `.map` writer, A3-FIX-01's) is untouched. The file keeps its form
  (boat-position head + waypoints).

### A3-G2-04: rank. Switch `FixPlayerRankEvolution` = 1
- "Not checked" item (readers of `g_PlayerRank` that index a table with 13): checked, all of them. The global
  and the record's `m_rank` are only used as `MenuStr(rank + 0xa0)` (string 173 exists: stock "Commander",
  GWX "Korvettenkapitaen"; 174 exists too), written to / read from main.cfg, Careers.cfg, the academy file,
  and tested in `PageTransfer.cpp:69` (`== 13`). No array is indexed by it.
- Changed: `game/gameinfo.cpp:1810-1838` `EvolvePlayerRank`: with the switch, rank = 13 above `RankLevel3`,
  12 above `RankLevel2`, 11 above `RankLevel1`, applied only when higher than the current rank (no demotion
  after spending renown); `ChangedRank` set on a promotion. Off: the two original window tests.
- Side effect to know: rank 13 makes `CPageTransfer::CanTransfer`'s "may always transfer" branch live.
  The academy path (`inCareer == false`) still writes the flag to `m_patrols[0][0]` as before.

### A3-G2-03: medals on the sum of running totals. Switch `FixMedalExperienceSum` = 0 (user decision)
- "Not checked" items: the award display reads `m_420` / `g_PlayerMedals`, which this function recomputes
  from scratch for the last patrol record at every patrol end; so switching the fix on in a running career
  takes back medals 4..10 that the sum had already given (they return when the plain total reaches the
  threshold). No stored data changes. `UpdateRenownForTest` is the career-test page's path, not touched.
- Changed: `game/gameinfo.cpp:3148-3154`: with the switch `renown = m_careers[career][last].m_41c`.

### A3-G2-05: mine depth band. Switch `FixMineDepthBand` = 0 (user decision)
- "Not checked" items: GWX mine data, looked up: `Campaign_SCR.mis` has 575 intervals; 251 are -1 / 0 (surface
  objects), then -30 / -15 (32), -12 / -8 (22), -8 / -4 (19), -15 / -6 (18), -12 / -6, -10 / -4 (15 each),
  ... -16 / -1 (8), -10 / -2 (7), -8 / -2 (5). GWX's bands are much shallower than stock's, so with the fix
  on its mines come up into the draught of surface ships and of a surfaced boat (-8 / -4 lies at -10..-6 today,
  -8..-4 fixed). This supports default 0. The mine's trigger radius was not looked up (model / zone data).
- Changed: `game/MineFields.cpp:14-15` (include + switch), `:117-121`: the third draw is kept in `ry`; fixed
  `(ry + 50) * depthRange * 0.01 + minDepth`. Same number of draws, x / z unchanged.

### A3-G2-06: stern aspect. Switch `FixContactAspectStern` = 1
- "Not checked" item (the speech that goes with the string): the same `*aspect` value (0 / 1 / 2) is the
  out-parameter the callers use for everything else, so text and any speech stay in step.
- Changed: `Menu/RadioReports.cpp:232-233` (include + switch), `:248-251`: `to` = `180 + limit` with the
  switch.

### A3-G2-09: generator shallow-water square. Switch `FixMpGeneratorShallowTest` = 1
- "Not checked" item (`CTerrainTiles::GetHeight`'s axes): `game/TerUtils.cpp:735` calls the same
  `GetMapSquare(x, z)` (x east, z north), so the geometry in verification.md holds.
- Changed: `Mission/MissionGenerator.cpp:12`, `:304-327`: with the switch the 20 km square centred on the
  point, 50 x 50 samples at 400 m (east and south from the same snapped corner). Off: the original loops.

### A3-G2-12: crew report timeout. Switch `FixCrewReportTimeout` = 1
- Changed: `game/gameinfo.cpp:273-283` `CMsgList::GetActive`: with the switch and a usable stored date
  (`m_date > 0`, `0 <= m_time < 2400`) the age is `MinutesBetweenDates(m_date, m_time, date, time)`; a record
  without a date (0 in an old message file) keeps the HHMM test. No format change.

### A3-G2-16: sonar range noise. Switch `FixContactRangeNoise` = 1 (as instructed; verification.md suggested 0)
- "Not checked" item (which sensor sets flag 4): the flag letters are V R S H W D M
  (`MisContacts.cpp:260-262`), 0x04 = S, the active sonar; the sensors pass their own bit
  (`Sensors/Sensors.cpp:808`).
- Changed: `Mission/MisContacts.cpp:7`, `:322-337`: with the switch the value is drawn once and halved once
  (when drawn by a 0x04 report). A contact first heard by another imprecise sensor keeps +-10 % when it is
  pinged later (no per-contact state was added). It makes the map slightly less exact than 1.4b, which is why
  verification.md suggested 0: the lead may want to confirm the default.

### A3-G2-18: profile scan overwrites rank / medals. Switch `FixProfileScanKeepsRank` = 1
- "Not checked" items:
  - `LoadCrewFile` with a missing file: it creates the ini object and reads all 121 records with the key
    defaults (empty name, `NrComp` -1, zeros), i.e. it resets the crew globals. Because of that I did **not**
    skip the `LoadCrewFile` of the other profiles: a careerless current player would then keep whatever the
    crew globals held before instead of the reset, and I could not show that this is harmless. The start-up
    cost of reading every profile stays (a point for the load-time work).
  - `PageSetPlayerName` does not run `LoadCareerList` on a player switch (it calls the two `ReInit...File`
    functions for the new name only, and sets the rank to 10 for a new profile).
- Changed: `game/gameinfo.cpp:2812-2831` `LoadCareerList`: the rank the caller had (Init: main.cfg
  `[PLAYER] Rank`) is restored after the loop over the other profiles and `g_PlayerMedals[0..9]` set to -1,
  before the current player's own files are read (which set both again when the player has patrols).
  Medals are set to -1 rather than restored because at Init the global still holds its static zeros.

### A3-G1-17: morale per torpedo hit. Switch `FixTorpedoHitMorale` = 1
- "Not checked" item (does `OnEvent` count only torpedo hits?): not settled by reading (the event comes from
  the hit-event source of EnvSim's visual damage manager; the test is `m_104 < m_100` on the +0x44 object).
  What is certain: the counter is incremented in the same statement that queues crew report 0x255
  ("Torpedo Impact!"), so the morale gain is paid exactly when that report is made.
- The `m_2624` sync: `CPageBarracks::m_2624` is in `SH3/Pages/PageBarracks.cpp`, not my file, so the sync is
  done on the counter's side instead. `CGameInfo::GetValue1feaa0` (its only caller is the barracks morale
  update, `PageBarracks.cpp:11410`) returns, with the switch on, the hits **since the load**:
  `m_1feaa0 - s_stabHitBase`. `s_stabHitBase` (a file static, no class layout change) is set to the counter
  when `Serialize` reads a value that differs from the one in memory (a loaded save) and to 0 in
  `ResetPatrolState`. After a load the page therefore sees 0 (a stale larger `m_2624` gives no gain and is
  set to 0 by the page's own `m_2624 = v`), and every later hit counts once. The saved value is unchanged
  (no format change).
  Not covered: the same jump that exists for "SunkShips" through `m_2620 = 0` (the original's behaviour, in
  PageBarracks.cpp). In multiplayer, should `CGameInfo::Serialize` also be used to stream the state to a
  client, hits that arrive by the stream are not counted for morale there (own events are).
- Changed: `game/gameinfo.cpp:35-39` (switch + `s_stabHitBase`), `:1119` (reset), `:1262`
  (`GetValue1feaa0`), `:4176-4179` (loader: "TorpedoHit" is the default of the "TorpedoImpact" read, so a mod
  that supplies "TorpedoImpact" keeps its value), `:5898` (Serialize).

### A3-G1-09: flotilla's last day. Switch `FixFlotillaLastDay` = 1
- Checked: the only two `date < end` tests in the tree are `UpdateCareerAfterDays` and
  `UpdateAvailableFlotillas` (grep for `* 100 + 31`: the other seven sites, incl. `PageCareerMain.cpp:255 / 283`,
  already use `<=`). The transfer page builds its list from `m_flotList`, i.e. from these two.
- Changed: `SH3/Pages/CareerUtils.cpp:388` (switch), `:1257`, `:1294`: `<=` with the switch (and in the
  helper `StabFlotillaAt` `:1206-1216` used by V-01's pre-test). The stale `flot` local of `UpdateCareerDate`
  that verification.md mentions was not changed.

### Cosmetic ones, each default 1
- **A3-G2-14** `FixScopeTargetPointer`: `Menu/PeriscopeView.cpp:32`, `:698-721`. Side of a contact outside the
  depth range from `v[0]`; edge tests against 0 and `2 * m_hw`; right pointer at `m_cx + m_hw + 1` (mirror of
  the left one at `left - 1`). Checked: `sCamera::ProjectToViewport` (horizontal = p[0], x in 0..width) and
  `DrawMarker` (dir 1: tip at x, base 2 * size to the left). The stock scope viewport rectangle was not looked
  up; with a viewport starting at x = 0 only the first and third point change anything. Not seen running.
- **A3-G2-15** `FixMapGridDarkLines`: `Menu/NavMap.cpp:28`, `:1045-1054`. Line k is dark when `x0 + k` is a
  multiple of `sx` (mathematical modulo, so negative map x is handled). Differs from a literal copy of the y
  form in one point: the y form also darkens the first line of every frame (at or below the bottom edge for
  positive y; inside the view for negative y, i.e. south of the equator); the x fix does not. The y loop was
  left as it is.
- **A3-G2-21** `FixCrashDiveAlarm`: `sh3commands/InOutCmd/SoundCmd.cpp:7-8`, `:85-88`; helper
  `StabCrashDiveRefused()` at `sh3commands/InOutCmd/SubCmd.cpp:1228-1238` (the same boat, settings and test as
  SubCmd's CMD_Crash_dive case; independent of the order of the two handlers). The crew's reaction to the
  order (`CrewAI::OnSubCommand`) was not read and is unchanged.
- **A3-G2-22** `FixToolTipFadeIn`: `menubase/menucontrols.cpp:42`, `:554-555`. `(timer - delay) / fade`.
- **A3-G2-23** `FixMapKeyScrollSpeed`: `Menu/NavMap.cpp:29`, `:697`. 400 px/s for all four directions.
- **A3-G2-25** `FixCrewSoundVariant6`: `Menu/SoundSM.cpp:17`, `:153-157`. State 6 = K. Checked: the lists
  follow K K K P P per block of five from 6 on (7, 8 K / 9, 10 P; 11..13 K / 14, 15 P), so 6 = K; the letters
  are the speech variants of `data/Sound/Speech/<n>/*_K_*.ogg` etc.

## 3. Left alone

| id | why |
|---|---|
| A3-G2-10 | Fix direction still UNSETTLED. Read `EnvSim/SEnvMgr.cpp:2288-2311`: the start time is taken as zone time at `m_fLongitude` only when `m_pRoot` is set and the scene position (root +0xC4 -> +0x2240, camera +0x7F8) already holds the player's place when that init runs; otherwise the longitude is 0 and the time is GMT. Which of the two holds cannot be decided by reading these files (it needs the run or the log line verification.md names). Not implemented, no switch. |
| A3-G2-07, -08 | "No action" (nothing posts the commands; VoiceCommand.dll is in no install). |
| A3-G2-20 | "No fix" (interacts with MIS-60). |
| A3-G2-24 | NOT A BUG. |
| `GetItem(-1)` guard (optional part of A3-G2-02) | header used by many TUs; the producer is fixed. |
| `LoadCrewFile` skip (part of A3-G2-18's proposal) | see A3-G2-18: would change the crew globals of a careerless profile. |
| The y loop of `DrawGrid`, the stale `flot` in `UpdateCareerDate`, `m_flotSel == -1` after a scan that finds nothing | seen while reading, not part of a confirmed finding; unchanged. |
| A3-G1-01, -03 and the other A3-G1 items | not in this slice's list (SH3/Pages files of other agents). |

`Mission/`-, `MissionEngine/`-, `game/`-side save writers of the in-mission side files and
`CMapTools::Save` were not touched (A3-FIX-01).

## 4. New switches (for communitypatches.ini and GAMEPLAY_FIXES.md)

| Name | Default | Findings | File | ini comment |
|---|---|---|---|---|
| `FixSaveKeepsCourse` | 1 | A3-G2-13, V-03 | Menu/MapTools.cpp | `; a save made before the navigation map was drawn keeps the plotted course (1.4b: the course, or its first waypoint, was lost)` |
| `FixPlayerRankEvolution` | 1 | A3-G2-04 | game/gameinfo.cpp | `; the fourth rank is given above RankLevel3 and the rank no longer drops when renown is spent (1.4b: rank followed the unspent renown, never above the third)` |
| `FixMedalExperienceSum` | 0 | A3-G2-03 | game/gameinfo.cpp | `; medals 4-10 on the career experience itself instead of the sum of the per-patrol running totals (off: MedalScore values, GWX's too, are tuned to the sum)` |
| `FixMineDepthBand` | 0 | A3-G2-05 | game/MineFields.cpp | `; mines inside HeightIntervalMin..Max (1.4b: half an interval deeper); off: makes every minefield more dangerous` |
| `FixContactAspectStern` | 1 | A3-G2-06 | Menu/RadioReports.cpp | `; "Moving away!" only for a contact showing its stern (120-240 deg), not also its port beam (1.4b: 120-300)` |
| `FixMpGeneratorShallowTest` | 1 | A3-G2-09 | Mission/MissionGenerator.cpp | `; the quick-mission generator tests the water depth around the chosen point (1.4b: a square 10-20 km to the north-west)` |
| `FixCrewReportTimeout` | 1 | A3-G2-12 | game/gameinfo.cpp | `; a waiting crew report times out after its Timeout in real minutes (1.4b: HHMM numbers subtracted, wrong across the hour and midnight)` |
| `FixContactRangeNoise` | 1 | A3-G2-16 | Mission/MisContacts.cpp | `; a sonar contact's range error is halved once, not again on every report (1.4b: the map line ended on the true position after a few reports)` |
| `FixProfileScanKeepsRank` | 1 | A3-G2-18 | game/gameinfo.cpp | `; reading the other players' careers at start-up no longer leaves their rank / medals on a player without a finished patrol` |
| `FixTorpedoHitMorale` | 1 | A3-G1-17 | game/gameinfo.cpp | `; Basic.cfg's TorpedoHit morale gain per torpedo hit is applied (1.4b read the key "TorpedoImpact", which no file has: always 0)` |
| `FixFlotillaLastDay` | 1 | A3-G1-09 | SH3/Pages/CareerUtils.cpp | `; a flotilla stays available on day 31 of its last month, so the transfer runs on the 1st with its message (1.4b: silent change a day early)` |
| `FixScopeTargetPointer` | 1 | A3-G2-14 | Menu/PeriscopeView.cpp | `; the periscope / UZO edge pointer to a selected contact outside the view is on the correct side` |
| `FixMapGridDarkLines` | 1 | A3-G2-15 | Menu/NavMap.cpp | `; the dark vertical lines of the map's fine grid stay on the map instead of following the screen edge` |
| `FixCrashDiveAlarm` | 1 | A3-G2-21 | sh3commands/InOutCmd/SoundCmd.cpp | `; no dive alarm for a crash dive order the boat ignores (already below the crash depth)` |
| `FixToolTipFadeIn` | 1 | A3-G2-22 | menubase/menucontrols.cpp | `; tool tips fade in from transparent (1.4b: started at about 71 % opacity)` |
| `FixMapKeyScrollSpeed` | 1 | A3-G2-23 | Menu/NavMap.cpp | `; the map scrolls at the same speed in all four key directions (1.4b: 375 / 390 / 405 / 420 px/s)` |
| `FixCrewSoundVariant6` | 1 | A3-G2-25 | Menu/SoundSM.cpp | `; crew speech variant for monitoring state 6 (missing from 1.4b's list: the name kept the caller's variant letter)` |

Category A changes need no key: A3-G2-01, V-01, A3-G2-02, A3-G2-11, A3-G2-17, A3-G2-19, the NULL guard of
A3-G2-13.

## 5. For the lead

1. Nothing was compiled. Points a first build should look at: the new `#include "../Stability/Stability.h"`
   in `game/MineFields.cpp` and the early one in `Menu/RadioReports.cpp` (in front of `IsBowAspect`);
   `STAB_SEL(g_patrolsIni, g_subIni_8).GetPrivateProfileInt(...)` (a conditional of two lvalues of one type);
   `StabCrashDiveRefused()` declared in SoundCmd.cpp and defined at the end of SubCmd.cpp.
2. A3-G2-16's default (1 as instructed, 0 in verification.md) and A3-G2-04's rank 13 (free transfers) are
   gameplay calls.
3. A3-G1-17: the load sync is on the counter side (see there). If the barracks agent also resets `m_2624`
   at a load, both together are still correct (the page then starts from 0 = the value it is given).
4. A3-G2-13's severity in verification.md should be lowered for stock (a hidden map draw does happen after a
   normal load).
5. The working tree was committed by the snapshot loop while I worked (`fc653d8 Snapshot 2026-11-27 19:10`);
   I made no commit myself.


## Default changes after this log (the user, 2026-11-27)

`FixContactRangeNoise`: default 0 (the verifier's suggestion). The code and the ini have 0.
